// Long bodies with many bones along a line: snakes, worms, tentacles, slime, and a bare row of bones with a skin for tails, trunks and hoses.
// New here, no Rust before it. `f.serpent("python")` gives a figure its bones and its parts, `f.row("tail", path)` bones along any line, and
// `c.serpent("slide")` moves any row of bones called name_01, name_02 ..: along a path, round a pole, to a place.
//
//   RSerpent r; serpent_usual("python", &r); serpent_laid(m, &r, 0., NULL);         // its kind's own numbers, straight on the floor
//   SerpentBones b = serpent_bones(m, &r);                                          // where they stand and which way
//   Mesh skin; serpent_mesh(m, &r, SERPENT_SKIN, &skin);                            // one stuff of it
//   serpent_hold(m, &r, SERPENT_SKIN, points, &shares);                             // what holds each point, by the bones' place in `b`
//
// All of it is worked out from the numbers of RSerpent alone: nothing is kept from one call to the next. Metres, Z up.
#pragma once
#include "rig/rig.h"
#include "serpent/line.h"

// ---- hold.c
typedef struct { const char *name, *on; V3 at; Quat turn; bool own; } SerpentBone;      // own: no skin hangs on it by itself
LIST(SerpentBone, SerpentBones);
Quat serpent_framed(V3 way, V3 up);                         // a bone along a way, its z up
SerpentBones serpent_bones(Mem *m, const RSerpent *r);      // the row first, then its head and what is in it
const char *serpent_called(Mem *m, const RSerpent *r, const char *what);            // "head", or "arm_head" of a row that is not called body
/// Weights by a bone's place in `names`; false where one of them is not there.
bool serpent_hold(Mem *m, const RSerpent *r, uint32_t piece, const Joints *names, V3s points, SharesList *out);
/// The same along any row of bones: `row` in order, each point by where it is along them.
SharesList serpent_along(Mem *m, const Figure *f, Ats row, V3s points);
Ats serpent_row(Mem *m, const Joints *j, const char *name); // name_01, name_02 ..; empty: there is none
/// Face shapes it has by itself: a cobra's hood.
void serpent_shapes(Mem *m, const RSerpent *r, V3s at, Ids part, uint32_t own, Morphs *out);

// ---- moves.c
/// How long an act takes that was told no time; under 0: `why` it cannot be.
double serpent_takes(Mem *m, const Figure *f, const RSerpentAct *a, NearAsk near, const char **why);
bool serpent_rounds(Text what, bool path);                  // whether it goes round and round by itself
/// Done to all of a clip, or to its frames from `first` on, which go on from the pose there; or between its own `start` and `end`, over what the clip does.
bool serpent_act(Mem *m, const Figure *f, Clip *c, const RSerpentAct *a, size_t first, NearAsk near, const char **why);
extern const char *const serpent_ACTS[];                    // NULL after the last

