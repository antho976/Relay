// What the files of this part share among themselves.
#pragma once
#include <float.h>
#include "base/sort.h"
#include "onebody/onebody.h"
#include "solid/solid.h"

#define NONE UINT32_MAX
Why onebody_why(Mem *mem, const char *how, ...) __attribute__((format(printf, 2, 3)));

/// All parts as they were handed in: their points and triangles one after another.
typedef struct {
    const OneAsk *ask;
    V3s at; Tris tri; Ids part, first, first_point;      // first: each part's first triangle, and one more
    V3s ways;                                            // by corner, how the skin looks there, smooth where it is
    Ids label, label_part, label_mat;                    // by triangle: stretches that lie in one piece in the picture and have one material; the border of two stays an edge
    Bvh *trees;                                          // of each part
    Bvh *label_trees; Ids label_first, label_tris;       // of each stretch, its triangles
    bool uv; V2s uvs;                                    // by corner
} OneFrom;
/// Joined: a closed skin, and which triangle each of its own came of.
typedef struct { V3s at; Tris tri; Ids from; OneEnds ends; } OneWhole;
Why onebody_from(Mem *mem, const OneAsk *ask, unsigned threads, OneFrom *out);
Why onebody_joined(Mem *mem, const OneFrom *from, unsigned threads, OneWhole *out);
static inline Tri3 one_tri(const OneFrom *f, size_t t) { const Tri x = AT(f->tri, t); return (Tri3){{AT(f->at, x.v[0]), AT(f->at, x.v[1]), AT(f->at, x.v[2])}}; }
V3 onebody_shares(V3 p, const Tri3 *of);

/// Which triangles lie round each point (corners, triangle * 3 + which), and what lies across each edge (from corner k to the next): the corner there, or NONE.
typedef struct { Ids start, corner, twin; } OneRound;
OneRound onebody_round(Mem *mem, size_t points, const Tris *tri);

/// The line of a joint, piece by piece: how round and how deep the crease is there.
typedef struct { V3 a, b; uint32_t joint; float k, fold; } OneBit;
LIST(OneBit, OneBits);
/// A stretch of the skin whose triangles are made even: held points stay, and so do edges between two labels.
typedef struct {
    Mem *mem; const OneFrom *from; unsigned threads;
    V3s p; Tris t; Ids label; Flags held; Floats want;
    Floats fine, lost;                                    // by point: how long the edges were there when it came, and how far the form has gone from what it was
    const Bvh *line; const OneBits *bits; Floats size;    // size: of each joint, how large the parts' own triangles are there
    float detail;
    const Bvh *edges;                                     // the lines there were to begin with
    bool melted;                                          // it lies on the parts no longer: a new point lies between those it is made of
} OneEven;
#define ONE_ROUND 1.75f          // over so many of its radius a corner is rounded: the arc then has that radius in its middle, where two meet square
void onebody_evened(OneEven *e);
void onebody_again(OneEven *e);                           // the same of a melted one, once: what was two slopes is an arc now, and has too many or too few
void onebody_unfolded(OneEven *e);                        // where triangles lie folded over, as where three parts meet in one place, their points go to the middle of those round them
void onebody_turned(OneEven *e, float least_);            // edges turned where that makes better triangles, as far as the skin's form lets it (the cosine)

/// Beginnings of a way along the skin, and all points within `far` of them.
typedef struct { uint32_t point, joint; float k, fold; } OneSeed;
LIST(OneSeed, OneSeeds);
typedef struct { uint32_t point, joint; float far, k, fold; } OneReach;
LIST(OneReach, OneReaches);
/// `far`: of each joint, how far. In the order of joints and in each of how far.
void onebody_reach(Mem *mem, const V3s *p, const Tris *t, const OneRound *round_, const OneSeeds *from, const Floats *far, OneReaches *out);
/// The points of a stretch go to where the parts run into each other; at the last a crease is pressed in.
void onebody_melted(OneEven *e, const OneJoints *joints, const OneReaches *near, bool last);
