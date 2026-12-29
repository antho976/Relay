// What the files of c/bird say to each other.
#pragma once
#include "bird/bird.h"
#include <stdio.h>
#include "human/make.h"
#include "hide/in.h"

static inline V3 other_side(V3 p) { return v3(-p.c[0], p.c[1], p.c[2]); }
/// One toe: where it leaves the foot, its middle joint, its end.
typedef struct { bool is; V3 root, joint, end, way; float long_; } ToeLine;
ToeLine bird_toe(const BirdPlan *p, int which);
extern const char *const bird_TOES[4][2];
V3 bird_eye(const BirdPlan *p);                                         // the middle of the left ball
/// A tube along a line: at each place how wide to a side, over and under it. Closed, round at its ends as far as the last rings are small.
typedef struct { V3 at; float side, over, under; } TubeRing;
LIST(TubeRing, TubeRings);
void bird_tube(Mem *m, Rind *to, TubeRings rings, V3 over, size_t sides);
/// A chance of its own for a thing `i`, thrown for the `k`th time.
static inline float bird_luck(uint32_t seed, uint32_t i, uint32_t k) { return chance(seed * 7919u + 13u, i * 31u + k); }
