// SPDX-License-Identifier: GPL-3.0-only
// Equalizer (baked biquad coefficients, eq_coeffs.h) and a slow loudness AGC
// for the background player's PCM, so it needs no math library in the shell.

#ifndef SC_PS4_DSP_H
#define SC_PS4_DSP_H

#include <stdint.h>

// preset: 0 flat (EQ off), 1.. an entry of g_eqNames. leveling: 0/1.
void dspSet(int preset, int leveling);

// Clears the filter state (a new track).
void dspReset(void);

// 48 kHz 16-bit stereo, in place.
void dspProcess(int16_t* interleaved, int frames);

int dspPresetCount(void);
const char* dspPresetName(int preset);

#endif
