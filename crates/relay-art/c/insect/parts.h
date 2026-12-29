// What the bodies of several kinds share (kit.h).
#pragma once
#include "insect/kit.h"

void insect_eye(Bug *b, const char *on, V3 at, V3 r, V3 way, size_t sides);
/// A jaw that shuts sideways: from its hinge to its point, bowed out by `bow` of its length, with teeth on its inside. As large as jaws= says.
void insect_jaw(Bug *b, V3 at, V3 tip, float r, float bow, size_t teeth);
enum { FEELER_PLAIN, FEELER_CLUB, FEELER_FAN, FEELER_FEATHER };
/// A feeler: a shaft to its elbow, then beads; r at its root, `end` at its tip.
void insect_feeler(Bug *b, V3 at, V3 elbow, V3 mid, V3 tip, float r, float end, size_t beads, int like);
/// A hand that pinches: from its wrist to its points, w wide and h high to either side; the finger that moves is on the side `inner` looks to.
void insect_hand(Bug *b, V3 at, V3 tip, V3 inner, V3 up, float w, float h, const char *parent, int teeth);
void insect_horned(Bug *b, V3 at, V3 way, float long_, float r);
void insect_ridged(Bug *b, Rings r, V3 up, size_t plates, const char *name, float size, Floats cuts);
static inline Floats insect_cuts(Mem *m, const float *c, size_t n) { Floats o = {0}; SIZED(m, o, n); copy(o.p, c, n * sizeof *c); return o; }
#define CUTS(...) ({ const float c_[] = {__VA_ARGS__}; insect_cuts(m, c_, sizeof c_ / sizeof *c_); })
#define UPRIGHT v3(0.f, 0.f, 1.f)
