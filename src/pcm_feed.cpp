#include "pcm_feed.h"
#include "song_tags.h"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libswresample/swresample.h>
}

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

static const double KEEP_BEHIND = 0.5;
static const double KEEP_AHEAD = 3.0;

double SmoothClock::update(double reported, double now, bool running, double loopLength) {
    if (value < 0 || !running) {
        value = reported;
        last = now;
        return value;
    }
    value += now - last;
    last = now;
    if (loopLength > 1 && reported - value < -loopLength / 2) {
        value -= loopLength;
    }
    double error = reported - value;
    if (std::fabs(error) > 0.25) {
        value = reported;
    } else {
        value += error * 0.04;
    }
    return value;
}

void SmoothClock::reset() {
    value = -1;
}

PcmFeed::~PcmFeed() {
    close();
}

void PcmFeed::open(const std::string &path) {
    close();
    stopping = false;
    wanted = 0;
    worker = std::thread(&PcmFeed::run, this, path);
}

void PcmFeed::close() {
    stopping = true;
    wake.notify_all();
    if (worker.joinable()) {
        worker.join();
    }
    std::lock_guard<std::mutex> lock(mutex);
    buffer.clear();
    bufferStart = -1;
    lastEnd = -1;
}

size_t PcmFeed::pull(double position, std::vector<int16_t> &stereo) {
    wanted = std::max(0.0, position);
    stereo.clear();
    std::lock_guard<std::mutex> lock(mutex);
    const int64_t end = (int64_t) (position * RATE);
    int64_t start = lastEnd;
    lastEnd = end;
    if (start < 0 || end < start || end - start > RATE / 10) {
        start = end - RATE / 60;
    }
    if (bufferStart < 0) {
        return 0;
    }
    const int64_t bufferEnd = bufferStart + (int64_t) buffer.size() / 2;
    const int64_t from = std::max(start, bufferStart);
    const int64_t to = std::min(end, bufferEnd);
    if (to <= from) {
        return 0;
    }
    stereo.assign(buffer.begin() + (from - bufferStart) * 2, buffer.begin() + (to - bufferStart) * 2);
    return (size_t) (to - from);
}

void PcmFeed::run(std::string path) {
    AVFormatContext *format = nullptr;
    AVCodecContext *codec = nullptr;
    SwrContext *resampler = nullptr;
    AVPacket *packet = av_packet_alloc();
    AVFrame *frame = av_frame_alloc();
    int stream = -1;
    bool ready = false;

    do {
        format = avformat_alloc_context();
        if (!format) {
            break;
        }
        format->interrupt_callback.callback = interruptedBy;
        format->interrupt_callback.opaque = (void *) &stopping;
        if (avformat_open_input(&format, path.c_str(), nullptr, nullptr) < 0) {
            printf("PcmFeed: cannot open %s\n", path.c_str());
            break;
        }
        if (avformat_find_stream_info(format, nullptr) < 0) {
            break;
        }
        stream = av_find_best_stream(format, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
        if (stream < 0) {
            break;
        }
        AVCodecParameters *params = format->streams[stream]->codecpar;
        const AVCodec *decoder = avcodec_find_decoder(params->codec_id);
        if (!decoder) {
            break;
        }
        codec = avcodec_alloc_context3(decoder);
        codec->thread_count = 1;
        if (avcodec_parameters_to_context(codec, params) < 0 || avcodec_open2(codec, decoder, nullptr) < 0) {
            break;
        }
        for (unsigned i = 0; i < format->nb_streams; i++) {
            format->streams[i]->discard = (int) i == stream ? AVDISCARD_DEFAULT : AVDISCARD_ALL;
        }
        ready = true;
    } while (false);

    if (!ready) {
        printf("PcmFeed: nothing to decode in %s\n", path.c_str());
    }

    const AVRational base = ready ? format->streams[stream]->time_base : AVRational{1, 1};
    const int64_t origin = ready && format->streams[stream]->start_time != AV_NOPTS_VALUE
                           ? format->streams[stream]->start_time : 0;
    int64_t next = 0;
    int inputRate = 0, inputFormat = -1;
    uint64_t inputLayout = 0;
    bool finished = false;
    bool draining = false;
    std::vector<int16_t> converted;

    while (ready && !stopping) {
        const int64_t position = (int64_t) (wanted.load() * RATE);
        int64_t have = -1, haveEnd = -1;
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (bufferStart >= 0) {
                have = bufferStart;
                haveEnd = bufferStart + (int64_t) buffer.size() / 2;
            }
        }
        const bool before = have >= 0 && position < have - RATE / 10;
        const bool after = have >= 0 && !finished && position > haveEnd + RATE * 5;
        if (before || after) {
            const int64_t ts = origin + av_rescale_q(position, AVRational{1, RATE}, base);
            avcodec_flush_buffers(codec);
            if (av_seek_frame(format, stream, ts, AVSEEK_FLAG_BACKWARD) < 0) {
                av_seek_frame(format, stream, origin, AVSEEK_FLAG_BACKWARD | AVSEEK_FLAG_ANY);
            }
            if (resampler) {
                swr_free(&resampler);
            }
            inputRate = 0;
            finished = draining = false;
            next = -1;
            std::lock_guard<std::mutex> lock(mutex);
            buffer.clear();
            bufferStart = -1;
            continue;
        }
        if (finished || (haveEnd >= 0 && haveEnd > position + (int64_t) (KEEP_AHEAD * RATE))) {
            std::unique_lock<std::mutex> lock(mutex);
            wake.wait_for(lock, std::chrono::milliseconds(15));
            continue;
        }

        int got = avcodec_receive_frame(codec, frame);
        if (got == AVERROR(EAGAIN)) {
            if (draining) {
                finished = true;
                continue;
            }
            int read = av_read_frame(format, packet);
            if (read < 0) {
                avcodec_send_packet(codec, nullptr);
                draining = true;
                continue;
            }
            if (packet->stream_index == stream) {
                avcodec_send_packet(codec, packet);
            }
            av_packet_unref(packet);
            continue;
        }
        if (got < 0) {
            finished = true;
            continue;
        }

        uint64_t layout = frame->channel_layout ? frame->channel_layout
                                                : (uint64_t) av_get_default_channel_layout(frame->channels);
        if (!resampler || frame->sample_rate != inputRate || frame->format != inputFormat || layout != inputLayout) {
            swr_free(&resampler);
            resampler = swr_alloc_set_opts(nullptr, AV_CH_LAYOUT_STEREO, AV_SAMPLE_FMT_S16, RATE, (int64_t) layout,
                                           (AVSampleFormat) frame->format, frame->sample_rate, 0, nullptr);
            if (!resampler || swr_init(resampler) < 0) {
                printf("PcmFeed: cannot convert the audio format\n");
                av_frame_unref(frame);
                break;
            }
            inputRate = frame->sample_rate;
            inputFormat = frame->format;
            inputLayout = layout;
        }
        if (next < 0) {
            next = frame->best_effort_timestamp != AV_NOPTS_VALUE
                   ? av_rescale_q(frame->best_effort_timestamp - origin, base, AVRational{1, RATE}) : position;
        }
        const int room = (int) av_rescale_rnd(swr_get_delay(resampler, inputRate) + frame->nb_samples, RATE,
                                              inputRate, AV_ROUND_UP) + 16;
        converted.resize((size_t) room * 2);
        uint8_t *out = (uint8_t *) converted.data();
        const int made = swr_convert(resampler, &out, room, (const uint8_t **) frame->extended_data, frame->nb_samples);
        av_frame_unref(frame);
        if (made <= 0) {
            continue;
        }

        std::lock_guard<std::mutex> lock(mutex);
        if (bufferStart < 0) {
            bufferStart = next;
        }
        buffer.insert(buffer.end(), converted.begin(), converted.begin() + made * 2);
        next += made;
        const int64_t drop = position - (int64_t) (KEEP_BEHIND * RATE) - bufferStart;
        if (drop > RATE) {
            const int64_t count = std::min<int64_t>(drop, (int64_t) buffer.size() / 2);
            buffer.erase(buffer.begin(), buffer.begin() + count * 2);
            bufferStart += count;
        }
    }

    swr_free(&resampler);
    avcodec_free_context(&codec);
    avformat_close_input(&format);
    av_frame_free(&frame);
    av_packet_free(&packet);
}
