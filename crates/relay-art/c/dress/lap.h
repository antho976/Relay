// Hands laid on the body's own thighs (src/rig/lap.rs), in C, to the last bit: the palm on whatever is worn there, not over it nor in it, and
// each finger bent until it touches.
#pragma once
#include "dress/harness.h"

typedef struct { size_t c[3]; } LapArm;                       // upper arm, forearm, hand
/// Fingers of hands that lie on something flat, each `much` of the way at a frame. At most two arms. As all here it changes `frames` in place.
void lap_flat(Mem *m, const Figure *f, Pose rest, Poses frames, const LapArm *arms, size_t many, const Floats much[2]);
/// Hands put on the thighs under them, each `much` of the way at a frame. `fell`: on cloth as it swung, which lies in flaps.
void lap_on_thighs(Mem *m, const Figure *f, Pose rest, Poses frames, const LapArm *arms, size_t many, const Floats much[2], bool fell, float fps, unsigned threads);
/// Arms on their way turned no faster than `most` degrees a frame. `held`: how much a hand rests on something; one that does stays as it is.
void lap_calm(Mem *m, Poses frames, const LapArm *arms, size_t many, const Floats held[2], float most);
/// A clip whose hands lie on its thighs, with those laid where a coat or a skirt that swings came to rest.
typedef struct { size_t clip; Poses frames; } LapLaid;
LIST(LapLaid, LapLaids);
bool lap_lies(const Figure *f);                               // whether any of that is to be done
LapLaids lap_swung(Mem *m, const Figure *f, unsigned threads);
void lap_onto(const LapLaids *of, Figure *f);
