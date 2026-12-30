// What things are made of, told by the words in a material's name: src/physics/stuff.rs in C (stuff.c).
#pragma once
#include "base/safe.h"

typedef struct { const char *name; double density, friction, bounce, roll, thick; } PhStuff;   // roll: a share of a round thing's own radius; thick: of an open sheet
enum { PHYS_STUFFS = 35 };
extern const PhStuff phys_STUFFS[PHYS_STUFFS], phys_UNKNOWN;
/// What a painted thing's materials became is one with the thing's name: why steel says nothing any more.
static inline const char *phys_painted(const char *mat) { return mat[0] == 'M' && mat[1] == '_' ? ", its materials painted into one" : ""; }
const PhStuff *phys_stuff_named(const char *name);          // NULL for none
const PhStuff *phys_stuff_of(Mem *m, const char *name);     // the stuff a material's name speaks of; NULL for none
