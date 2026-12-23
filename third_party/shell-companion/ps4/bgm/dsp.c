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

void dspProcess(int16_t* x, int frames) {
    if (!g_preset && !g_leveling) return;
    const float(*coeff)[5] = g_eqCoeffs[g_preset];
    for (int i = 0; i < frames; i++) {
        float ch[2];
        for (int c = 0; c < 2; c++) {
            float v = (float) x[2 * i + c];
            if (g_preset)
                for (int b = 0; b < EQ_BANDS; b++) v = biquad(coeff[b], g_state[b][c], v);
            ch[c] = v;
        }
        if (g_leveling) {
            const float mono = 0.5f * (ch[0] + ch[1]);
            g_ms = g_ms * (1.0f - MS_RATE) + mono * mono * MS_RATE;
            const float rms = fsqrt(g_ms);
            float want = rms > LEVEL_FLOOR ? LEVEL_TARGET / rms : GAIN_MIN;
            if (want > GAIN_MAX) want = GAIN_MAX;
            else if (want < GAIN_MIN) want = GAIN_MIN;
            g_gain += (want - g_gain) * (want < g_gain ? GAIN_DOWN : GAIN_UP);
            ch[0] *= g_gain;
            ch[1] *= g_gain;
        }
        for (int c = 0; c < 2; c++) {
            float v = ch[c];
            if (v > 32767.0f) v = 32767.0f;
            else if (v < -32768.0f) v = -32768.0f;
            x[2 * i + c] = (int16_t) (v >= 0.0f ? v + 0.5f : v - 0.5f);
        }
    }
}
