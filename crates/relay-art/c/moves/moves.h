// What a controller plays: what hands do with what is in them, from outside and through the eyes (wield.c), and whole sets of clips by name (set.c).
#pragma once
#include "act/act.h"

// ---- wield.c: `c.wield("reload")`
/// What is held goes its way as one says, "at the shoulder, kicked back, tipped to its left", and the arms are put to it: so a gun aims where it is
/// told to over any walk, and a hand is on the magazine wherever that goes. It goes on top of what the clip has so far; `first`: through the eyes,
/// the body still, and what a bone "camera" does.
bool wield_lay(Mem *m, const Figure *f, Clip *c, const RWield *w, const char **why);
double wield_long(const RWield *w);                                         // how long it is where nothing else says so
bool wield_loops(const char *what);
const char *wield_stance(const RWield *w);                                  // what the body stands as under it, in a clip of its own
extern const char *const wield_ACTS[21];

// ---- low.c: `c.crouch(.3)`
bool low_lay(Mem *m, const Figure *f, Clip *c, const RLow *l, const char **why);
