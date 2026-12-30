// What the files of this part share among themselves, on the side of the solids.
#pragma once
#include "solid/in.h"
#include "stages/stages.h"

typedef struct { uint64_t s; } StagesDice;
/// Drawn one after another, never two in one call: which comes first there is left open.
static inline double stages_toss(StagesDice *d) { d->s += 0x9E3779B97F4A7C15u; return (double)(stirred(d->s) >> 11) / 9007199254740992.; }
static inline double stages_span(StagesDice *d, double lo, double hi) { const double t = stages_toss(d); return lo + (hi - lo) * t; }
static inline double stages_both(StagesDice *d) { const double a = stages_toss(d), b = stages_toss(d); return a + b - 1.; }       // -1 to 1, mostly little
static inline D3 stages_long1(D3 a) { const double l = dlen(a); return l > 1e-12 ? dmul(a, 1. / l) : d3(0., 0., 1.); }
static inline V3 stages_thin(D3 a) { return v3((float)a.c[0], (float)a.c[1], (float)a.c[2]); }
/// -1 to 1 by a place in a net, the same each time.
static inline double both_ways(uint64_t seed, size_t i, size_t k) { return (double)(stirred(seed * 31u + i * 1009u + k * 9176u) >> 11) / 4503599627370496. - 1.; }
/// Only the layers all pieces have: what is laid out, and what is told of each face.
void stages_bare(Mem *m, Mesh *of);
/// The first face of a piece that is of the stuff most of it is of: a wall's, not of the beam that goes with it.
size_t stages_face(const StagesOf *of, const StagesBit *b);
/// Each edge longer than `most_` is halved, in all faces it is of, until none is, or where `here` says so, if it is given; what each face is of and its
/// picture stay.
Mesh stages_finer(Mem *m, const Mesh *of, double most_, bool (*here)(const void *how, V3 a, V3 b), const void *how);
/// How far a place goes, where `moved` says it, in flat pieces `cell` wide that meet in creases, as sheet does that is bent past its strength.
D3 stages_creased(D3 p, double cell, D3 (*moved)(const void *of, D3 p), const void *of);
