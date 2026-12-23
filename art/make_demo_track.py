import os
import subprocess
import sys
import wave

import numpy as np

SR = 44100
BPM = 122.0
BEAT = 60.0 / BPM
BARS = 32
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "data", "common", "romfs", "spin-demo.flac")
N = int(round(BARS * 4 * BEAT * SR))
rng = np.random.default_rng(7)

CHORDS = [
    (45, [57, 60, 64, 67]),
    (41, [57, 60, 65, 69]),
    (48, [55, 60, 64, 67]),
    (43, [55, 59, 62, 67]),
]
LEAD = [76, None, 79, 76, None, 74, 72, None, 74, None, 76, 72, None, 69, 67, None]


def hz(note):
    return 440.0 * 2 ** ((note - 69) / 12.0)


def saw(freq, n, detune=0.0):
    t = np.arange(n) / SR
    out = np.zeros(n)
    f = freq * 2 ** (detune / 1200.0)
    for k in range(1, int(min(24, 9000 / f)) + 1):
        out += np.sin(2 * np.pi * k * f * t) / k
    return out * 0.6


def lowpass(x, cutoff):
    cutoff = np.broadcast_to(cutoff, x.shape)
    size = 2048
    hop = size // 2
    win = np.hanning(size + 1)[:-1]
    pad = np.concatenate([np.zeros(hop), x, np.zeros(size)])
    out = np.zeros_like(pad)
    freqs = np.fft.rfftfreq(size, 1 / SR)
    for start in range(0, len(x) + hop, hop):
        c = cutoff[min(len(x) - 1, max(0, start))]
        spec = np.fft.rfft(pad[start:start + size] * win)
        spec *= 1.0 / np.sqrt(1 + (freqs / c) ** 6)
        out[start:start + size] += np.fft.irfft(spec, size)
    return out[hop:hop + len(x)]


def env(n, attack, decay, sustain=0.0, release=0.02):
    t = np.arange(n) / SR
    e = np.minimum(1.0, t / max(attack, 1e-4)) * (sustain + (1 - sustain) * np.exp(-t / decay))
    tail = int(release * SR)
    if tail and n > tail:
        e[-tail:] *= np.linspace(1, 0, tail)
    return e


def put(buf, at, sig, left=1.0, right=1.0):
    start = int(round(at * SR))
    idx = (start + np.arange(len(sig))) % N
    np.add.at(buf[0], idx, sig * left)
    np.add.at(buf[1], idx, sig * right)


def kick():
    n = int(0.34 * SR)
    t = np.arange(n) / SR
    sweep = 46 + 150 * np.exp(-t / 0.028)
    return np.sin(2 * np.pi * np.cumsum(sweep) / SR) * np.exp(-t / 0.13) + 0.25 * rng.normal(size=n) * np.exp(-t / 0.003)


def noise_hit(length, decay, low, high):
    n = int(length * SR)
    spec = np.fft.rfft(rng.normal(size=n))
    f = np.fft.rfftfreq(n, 1 / SR)
    spec[(f < low) | (f > high)] = 0
    x = np.fft.irfft(spec, n)
    return x / (np.abs(x).max() + 1e-9) * np.exp(-np.arange(n) / SR / decay)


def main():
    drums = np.zeros((2, N))
    music = np.zeros((2, N))
    k, hat, opened = kick(), noise_hit(0.08, 0.018, 7000, 16000), noise_hit(0.3, 0.09, 6000, 15000)
    clap = noise_hit(0.25, 0.07, 900, 7000)
    duck = np.ones(N)

    for bar in range(BARS):
        section = bar // 8
        root, chord = CHORDS[(bar // 2) % 4]
        t0 = bar * 4 * BEAT
        full = section in (1, 3)
        if section != 2 or bar % 8 >= 6:
            for b in range(4):
                put(drums, t0 + b * BEAT, k, 0.95, 0.95)
                i = int((t0 + b * BEAT) * SR)
                m = int(0.28 * SR)
                ramp = 0.35 + 0.65 * (np.arange(m) / m) ** 0.7
                end = min(N, i + m)
                duck[i:end] = np.minimum(duck[i:end], ramp[:end - i])
        if section >= 1:
            for b in (1, 3):
                put(drums, t0 + b * BEAT, clap, 0.42, 0.48)
        for s in range(16):
            at = t0 + s * BEAT / 4 + (0.012 if s % 2 else 0)
            level = [0.26, 0.12, 0.2, 0.14][s % 4]
            if section == 0 and bar < 4 and s % 4 == 0:
                continue
            put(drums, at, hat * level, 0.7 if s % 4 == 1 else 1.0, 1.0 if s % 4 == 1 else 0.7)
            if s % 4 == 2 and full:
                put(drums, at, opened * 0.2, 0.8, 0.8)

        for s in range(8):
            if section == 0 and bar < 2:
                break
            n = int(BEAT / 2 * 0.92 * SR)
            note = root - 12 + (12 if s in (3, 6) else 0)
            x = saw(hz(note), n) + 0.8 * np.sin(2 * np.pi * hz(note) * np.arange(n) / SR)
            x = lowpass(x * env(n, 0.004, 0.22, 0.35), 260 + (520 if full else 200))
            put(music, t0 + s * BEAT / 2, x * 0.42)

        if bar % 2 == 0:
            n = int(8 * BEAT * SR)
            for i, note in enumerate(chord):
                for d, pan in ((-9, 0.25), (8, 0.75)):
                    x = saw(hz(note), n, d) * env(n, 0.5, 6.0, 0.7, 0.4)
                    sweep = 500 + (2600 if full else 1300) * (0.5 - 0.5 * np.cos(2 * np.pi * np.arange(n) / n))
                    put(music, t0, lowpass(x, sweep) * 0.06, 1 - pan, pan)

        arp = chord + [chord[0] + 12, chord[2] + 12]
        for s in range(16):
            n = int(0.2 * SR)
            f = hz(arp[(s * 5 + bar) % len(arp)] + 12)
            t = np.arange(n) / SR
            x = (np.sin(2 * np.pi * f * t) + 0.3 * np.sin(2 * np.pi * 2 * f * t)) * env(n, 0.002, 0.07)
            pan = 0.5 + 0.45 * np.sin(2 * np.pi * (bar * 16 + s) / 23)
            for echo in range(3):
                put(music, t0 + s * BEAT / 4 + echo * BEAT * 0.75, x * 0.13 * 0.45 ** echo, 1 - pan, pan)

        if full or section == 2:
            for s, note in enumerate(LEAD):
                if note is None:
                    continue
                n = int(BEAT / 4 * 1.7 * SR)
                t = np.arange(n) / SR
                vib = 1 + 0.004 * np.sin(2 * np.pi * 5.5 * t)
                phase = 2 * np.pi * np.cumsum(hz(note) * vib) / SR
                x = (np.sin(phase) + 0.45 * np.sin(2 * phase) + 0.2 * np.sin(3 * phase)) * env(n, 0.01, 0.35, 0.3, 0.05)
                put(music, t0 + s * BEAT / 4, x * (0.17 if full else 0.12), 0.9, 0.9)
                put(music, t0 + s * BEAT / 4 + BEAT * 0.75, x * 0.06, 0.3, 1.0)

    mix = np.tanh((drums * 0.85 + music * duck) * 1.15)
    mix *= 0.89 / np.abs(mix).max()
    pcm = (mix.T * 32767).astype("<i2")
    wav = sys.argv[1] if len(sys.argv) > 1 else OUT + ".wav"
    with wave.open(wav, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm.tobytes())
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", wav, "-compression_level", "8",
                    "-metadata", "title=Spin Demo", "-metadata", "artist=Spin", OUT], check=True)
    if len(sys.argv) < 2:
        os.remove(wav)
    print("wrote", os.path.normpath(OUT), round(N / SR, 2), "s", os.path.getsize(OUT), "bytes")


if __name__ == "__main__":
    main()
