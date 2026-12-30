// A body's skin as triangles: each part meshed as finely as it needs, the parts sewn together, and the whole made anew with even
// triangles. Half a body is made and mirrored, so left and right are the same to the last point. The C of src/rig/human/skin.rs.
#pragma once
#include "human/flesh.h"
#include "human/map.h"

typedef struct { V3s at; Tris tris; } Rind;
/// A box of space to mesh: its corner, its axes (turning right), its size and the grid's step.
typedef struct { V3 at, axes[3], size; float cell; } RindRoom;
/// A number for a place: how far it is over a cut, how long an edge should be there. Asked from many threads at once.
typedef struct { float (*at)(const void *of, V3 p); const void *of; } PlaceNumber;
static inline float number_at(PlaceNumber s, V3 p) { return s.at(s.of, p); }
/// Which edges stay as they are: the ends of one are asked for, or one place twice.
typedef struct { bool (*is)(const void *of, V3 a, V3 b); const void *of; } EdgeStays;

Rind rind_copy(Mem *m, const Rind *r);
Rind rind_of(Mem *m, const FleshField *f, const RindRoom *r, unsigned threads);     // the field's surface in a room
/// Whether a grid of a cell so fine through all of `all` is one there is room for: NULL, or why not. A part that is said to melt in over kilometres is not.
const char *rind_roomy(Mem *m, Box3 all, float cell);
Edges rind_rims(Mem *m, const Rind *r);                             // edges only one triangle has, the way it has them
Ids rind_compact(Mem *m, Rind *r);                                  // only the points its triangles use; where each went, UINT32_MAX for gone
/// Cut along the line where `s` (in metres) is nothing. Points within `snap` of it are moved onto it, so no sliver is left. over: which side
/// of it each triangle is; on: the points on it. Where `s` is not a number the skin is left alone: that is where a cut ends.
void rind_score(Mem *m, Rind *r, PlaceNumber s, float snap, Flags *over, Flags *on, unsigned threads);
void rind_keep(Mem *m, Rind *r, PlaceNumber s, float snap, unsigned threads);       // only what is above the line
void rind_cap_loose(Mem *m, Rind *r, PlaceNumber s, float near);
/// Joins `o` to it: the rims that both have near a plane are sewn to each other. NULL, or why not.
const char *rind_sew(Mem *m, Rind *r, const Rind *o, PlaceNumber s, float near);
float rind_count(const Rind *r, PlaceNumber size);                  // how many triangles edges of `size` would make of it
float rind_count_on(Mem *m, const Rind *r, PlaceNumber size, unsigned threads);  // the same by several threads
/// Triangles made even. Points at x = 0 stay there, and those that lie at the very places of `held` where they are.
void rind_even(Mem *m, Rind *r, const FleshField *f, PlaceNumber size, size_t rounds, const Map3 *held, bool quick, unsigned threads);
void rind_unfold(Rind *r, const FleshField *f, float e, EdgeStays fixed, unsigned threads);
Ids rind_mirror(Mem *m, Rind *r);                                   // the other half added; for each point the one it is the mirror of
Ids rind_mirror_apart(Mem *m, Rind *r);                             // the mirror of a thing that is on one side alone
void rind_largest(Mem *m, Rind *r, V3 near);                        // only the piece that has the point nearest `near`
