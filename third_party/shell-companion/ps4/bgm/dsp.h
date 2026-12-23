// SPDX-License-Identifier: GPL-3.0-only
// Lava Deck's sound, the same for the app (src/sound_out.cpp) and the player on
// the home screen: equalizer (baked biquad coefficients, eq_coeffs.h), leveling
// that only raises quiet songs, a limiter, volume. No math library, for the shell.

#ifndef SC_PS4_DSP_H
#define SC_PS4_DSP_H

#include <stdint.h>

// preset: 0 flat (EQ off), 1.. an entry of g_eqNames. leveling: 0/1.
void dspSet(int preset, int leveling);

// Clears the filter state (a new track).
void dspReset(void);

// 48 kHz stereo, in place, 5 ms late: 16-bit, or float with full scale 1.
void dspProcess(int16_t* interleaved, int frames);
void dspProcessFloat(float* interleaved, int frames);

// The volume, 0 to 1, after all else (1 until set).
void dspVolume(float volume);

// The leveling's gain now, 1 to 2, handed over with the music.
float dspGain(void);
void dspGainSet(float gain);

int dspPresetCount(void);
const char* dspPresetName(int preset);

#endif
