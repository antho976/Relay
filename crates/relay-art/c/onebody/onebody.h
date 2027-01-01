// One skin over the parts of a body, each made by itself: the parts are joined exactly, and only where they meet is the skin worked. There its triangles are
// made even and as fine as the joint is round, and its points go to where the two run into each other. Everywhere else a part's own triangles stay as they
// were, to the bit, so that a thin ear keeps its edge, near fingers stay apart, and what was laid out or painted by triangle goes on.
//
//   OneSkin s; Why why = onebody_made(m, &ask, threads, &s);
//
// How: union_.c joins and knows of each triangle which it came of; even.c has the triangles of a stretch made even, on the parts' own faces; melt.c says how far
// each point is from each joint along the skin, and where the skin goes. A joint is only felt along the skin, never through the air: an arm that hangs beside a
// flank does not grow to it. Where two parts run nearly the same way there is little to round and little is added, so that a finger's links do not swell.
#pragma once
#include "mesh/bvh.h"
#include "mesh/mesh.h"

typedef const char *Why;                    // NULL: nothing is wrong
typedef struct { const char *name; const Mesh *mesh; } OnePart;      // of triangles; its layers "uv" (corner) and "mat" (face), if it has them
LIST(OnePart, OneParts);
LIST(int32_t, OneWhich);
typedef struct {
    OneParts of;
    // Of each two parts, n times n, or none: how round their joint is (metres; 0: they meet in an edge; below 0: by how thick the thinner of them is there),
    // and how deep a crease is left along it. `by`: numbers for each point of all parts, one list after another; `r_by`, `fold_by`: which of them it is, -1 for none.
    Floats r, fold, by;
    OneWhich r_by, fold_by;
    float detail;                           // how long an edge is at a joint, of its `r`
} OneAsk;

typedef struct { uint32_t of[2]; float r, thick, round_; V3 at; size_t rings; } OneJoint;       // thick: half as thick as the thinner is there; round_: how long the joint is all round
LIST(OneJoint, OneJoints);
/// A point, and how it lies to a joint: how far along the skin. One row for each joint that is near.
typedef struct { uint32_t point, joint; float far; } OneNear;
LIST(OneNear, OneNears);
/// The place on a part that lies nearest to a point: a triangle, those of all parts counted through, and its shares. The first of a point is its own part's.
typedef struct { uint32_t point, part, tri; V3 share; } OneRow;
LIST(OneRow, OneRows);
/// An end of part `of[0]` that came out again in a hollow of `of[1]`, as a neck's in the throat of a head: where, and how far. `left_out`: it is not in the skin, and the hollow is whole.
typedef struct { uint32_t of[2]; V3 at; float far; bool left_out; } OneEnd;
LIST(OneEnd, OneEnds);
typedef struct { Mesh mesh; Ids part; OneJoints joints; OneNears nears; OneRows rows; Edges seams; Ids seam_of; size_t own; Ids lone; OneEnds ends; } OneSkin;      // part, and mesh's "mat" and "uv": by face; own: triangles that are still the parts' own; lone: parts that touch no other
#define ONE_MOST 2.f             // a joint is no rounder than so many times as thick as it is there: beyond that the limb is gone
Why onebody_made(Mem *mem, const OneAsk *ask, unsigned threads, OneSkin *out);
