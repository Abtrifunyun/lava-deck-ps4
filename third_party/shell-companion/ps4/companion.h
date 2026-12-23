/**
 * What the player (bgm) and the watch (mcw) share as one module.
 */
#ifndef SC_COMPANION_H
#define SC_COMPANION_H

// Before a thread does anything: 1 to go on, 0 when another copy of this
// module already runs (its `beat` file keeps moving). A copy started by
// companionSwap waits here until the one before it has let go.
int companionMayStart(const char* beat);
int companionSwapped(void);  // this copy was started by companionSwap

// SC_LIVE_UPDATE builds (tests) only.
// Called by the watch: SC_BGM_DIR/swap-now holds the path of a newer module.
// Loads it, lets go of the shell and returns 1; 0 when there is none, or when
// it would not load (this copy then carries on). Nothing is ever unloaded: the
// shell may still be inside this module's code.
int companionSwap(void);

int mcwRelease(int fromWatch);  // hooks out; 0, or what is still held
void bgmStop(void);

#endif
