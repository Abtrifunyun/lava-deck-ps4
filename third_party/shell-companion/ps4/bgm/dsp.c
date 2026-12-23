// SPDX-License-Identifier: GPL-3.0-only

#include "dsp.h"
#include "eq_coeffs.h"

static int g_preset;                     // 0 flat
static int g_leveling;
static float g_state[EQ_BANDS][2][4];    // [band][channel][x1, x2, y1, y2]
static float g_gain = 1.0f;              // the leveling gain, smoothed
static float g_ms;                       // running mean square (mono)

// Volume leveling that only RAISES quiet songs toward a target and never
// pulls a loud one down (GAIN_MIN 1.0), so nothing is ever made quieter. The
// gain rises slowly (GAIN_UP, ~3 s, no pumping) but falls quickly (GAIN_DOWN,
// ~0.3 s) so a loud section after a quiet one backs the boost off at once
// instead of clipping. Per sample at 48 kHz.
#define LEVEL_TARGET 8230.0f  // ~ -12 dBFS RMS
#define LEVEL_FLOOR 60.0f
#define GAIN_MIN 1.0f
#define GAIN_MAX 2.0f         // at most +6 dB of boost
#define GAIN_UP 0.000006f
#define GAIN_DOWN 0.00006f
#define MS_RATE 0.00008f      // ~ 250 ms loudness window

void dspReset(void) {
    for (int b = 0; b < EQ_BANDS; b++)
        for (int c = 0; c < 2; c++)
            g_state[b][c][0] = g_state[b][c][1] = g_state[b][c][2] = g_state[b][c][3] = 0.0f;
}

void dspSet(int preset, int leveling) {
    if (preset < 0 || preset >= EQ_PRESETS) preset = 0;
    if (preset != g_preset) {
        g_preset = preset;
        dspReset();
    }
    g_leveling = leveling ? 1 : 0;
}

int dspPresetCount(void) {
    return EQ_PRESETS;
}

const char* dspPresetName(int preset) {
    return preset >= 0 && preset < EQ_PRESETS ? g_eqNames[preset] : "";
}

static float fsqrt(float x) {
    if (x <= 0.0f) return 0.0f;
    // Range-reduce to [1, 4) so Newton converges in a few steps, then scale back.
    int k = 0;
    float m = x;
    while (m >= 4.0f) m *= 0.25f, k++;
    while (m < 1.0f) m *= 4.0f, k--;
    float r = m;
    for (int i = 0; i < 6; i++) r = 0.5f * (r + m / r);
    while (k > 0) r *= 2.0f, k--;
    while (k < 0) r *= 0.5f, k++;
    return r;
}

// Direct Form I biquad. c: b0, b1, b2, a1, a2; s: x1, x2, y1, y2.
static float biquad(const float* c, float* s, float in) {
    const float out = c[0] * in + c[1] * s[0] + c[2] * s[1] - c[3] * s[2] - c[4] * s[3];
    s[1] = s[0];
    s[0] = in;
    s[3] = s[2];
    s[2] = out;
    return out;
}

// The limiter, in place of cutting peaks off: the sound plays LOOK - 1 samples
// (5 ms) late, so that the gain is down before a peak arrives. The gain is the
// average over LOOK samples of the lowest gain any of the LOOK samples before
// each needs, which is never more than a peak allows. Sound that never passes
// full scale comes out as it went in.
#define LOOK 240
#define LIMIT 32768.0f
#define RELEASE 0.0002f  // ~100 ms
#define ONE (1 << 24)

static float g_late[LOOK][2];
static int32_t g_low[LOOK];
static int64_t g_sum;
static int g_at;
static float g_hold = 1.0f;
static struct {
    int32_t gain;
    uint32_t when;
} g_min[LOOK];  // a queue of falling candidates for the lowest, oldest first
static int g_first, g_count;
static uint32_t g_now;
static float g_volume = 1.0f, g_volumeNow = 1.0f;

static void limiter(float* ch) {
    if (!g_sum) {
        for (int i = 0; i < LOOK; i++) g_low[i] = ONE;
        g_sum = (int64_t) LOOK * ONE;
    }
    const float l = ch[0] < 0 ? -ch[0] : ch[0], r = ch[1] < 0 ? -ch[1] : ch[1];
    const float peak = l > r ? l : r;
    const float need = peak > LIMIT ? LIMIT / peak : 1.0f;
    g_hold += (1.0f - g_hold) * RELEASE;
    if (g_hold > 0.9999f) g_hold = 1.0f;
    if (need < g_hold) g_hold = need;

    const int32_t gain = (int32_t) (g_hold * ONE);
    g_now++;
    if (g_count && g_now - g_min[g_first].when >= LOOK) g_first = (g_first + 1) % LOOK, g_count--;
    while (g_count && g_min[(g_first + g_count - 1) % LOOK].gain >= gain) g_count--;
    const int last = (g_first + g_count++) % LOOK;
    g_min[last].gain = gain;
    g_min[last].when = g_now;

    g_sum += g_min[g_first].gain - g_low[g_at];
    g_low[g_at] = g_min[g_first].gain;
    g_late[g_at][0] = ch[0];
    g_late[g_at][1] = ch[1];
    g_at = (g_at + 1) % LOOK;
    const float now = (float) ((double) g_sum / ((double) LOOK * ONE));
    ch[0] = g_late[g_at][0] * now;
    ch[1] = g_late[g_at][1] * now;
}

void dspVolume(float volume) {
    g_volume = volume < 0.0f ? 0.0f : volume > 1.0f ? 1.0f : volume;
}

float dspGain(void) {
    return g_gain;
}

void dspGainSet(float gain) {
    g_gain = gain < GAIN_MIN ? GAIN_MIN : gain > GAIN_MAX ? GAIN_MAX : gain;
}

// One sample of both channels, full scale 32768.
static void step(float* ch) {
    if (g_preset) {
        const float(*coeff)[5] = g_eqCoeffs[g_preset];
        for (int c = 0; c < 2; c++)
            for (int b = 0; b < EQ_BANDS; b++) ch[c] = biquad(coeff[b], g_state[b][c], ch[c]);
    }
    if (g_leveling) {
        const float mono = 0.5f * (ch[0] + ch[1]);
        g_ms = g_ms * (1.0f - MS_RATE) + mono * mono * MS_RATE;
        const float rms = fsqrt(g_ms);
        // Silence, between songs or paused, keeps the gain it finds.
        float want = rms > LEVEL_FLOOR ? LEVEL_TARGET / rms : g_gain;
        if (want > GAIN_MAX) want = GAIN_MAX;
        else if (want < GAIN_MIN) want = GAIN_MIN;
        g_gain += (want - g_gain) * (want < g_gain ? GAIN_DOWN : GAIN_UP);
        ch[0] *= g_gain;
        ch[1] *= g_gain;
    }
    limiter(ch);
    if (g_volumeNow != g_volume) {
        g_volumeNow += (g_volume - g_volumeNow) * 0.002f;
        const float left = g_volume - g_volumeNow;
        if (left < 0.00001f && left > -0.00001f) g_volumeNow = g_volume;
    }
    ch[0] *= g_volumeNow;
    ch[1] *= g_volumeNow;
}

void dspProcess(int16_t* x, int frames) {
    for (int i = 0; i < frames; i++, x += 2) {
        float ch[2] = {(float) x[0], (float) x[1]};
        step(ch);
        for (int c = 0; c < 2; c++) {
            float v = ch[c];
            if (v > 32767.0f) v = 32767.0f;
            else if (v < -32768.0f) v = -32768.0f;
            x[c] = (int16_t) (v >= 0.0f ? v + 0.5f : v - 0.5f);
        }
    }
}

void dspProcessFloat(float* x, int frames) {
    for (int i = 0; i < frames; i++, x += 2) {
        float ch[2] = {x[0] * 32768.0f, x[1] * 32768.0f};
        step(ch);
        x[0] = ch[0] / 32768.0f;
        x[1] = ch[1] / 32768.0f;
    }
}
