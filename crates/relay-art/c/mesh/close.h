// How far the nearest triangle is from every place of a small lattice, eight places at a time: what a body as numbers on a grid is made of.
// One place after another is asked of `bvh_nearest`; here a block of them shares one short list of the leaves that can matter.
#pragma once
#include "mesh/bvh.h"

/// Up to four triangles: the box round them, and of each its corners and the ways from the first to the other two.
typedef struct { float lo[3], hi[3]; uint32_t many; float a[4][3], b[4][3], c[4][3], ab[4][3], ac[4][3]; } CloseLeaf;
LIST(CloseLeaf, CloseLeafs);
/// By which sums: `nearest_on` and the way there, or human/stand.c's, whose last bits are others.
typedef enum { CLOSE_ON, CLOSE_OFF } CloseHow;
/// The places: every x with every y with every z, x the quickest, each list of ten thousand at most.
typedef struct { const float *x, *y, *z; size_t nx, ny, nz; } CloseAt;
/// Room kept from one block to the next.
typedef struct { Ids near; Floats out; Flags odd; Floats box; } CloseRoom;

void close_leaf(CloseLeaf *to, const Tri3 *tris, uint32_t many, V3 lo, V3 hi);
/// The leaves of a tree, in its order; `leaf`: by node, which of them it is.
void close_of(Mem *mem, const Bvh *b, CloseLeafs *leaves, Ids *leaf);
/// Those of a box's own size or nearer than `far` to it, into `r->near`.
void close_find(Mem *mem, const Bvh *b, const Ids *leaf, V3 lo, V3 hi, float far, Ids *near);
/// Of the leaves in `r->near`, which have to be all that lie within `far` of the lattice's own box: `out`, by place, how far the nearest triangle is,
/// squared, FLT_MAX where none is that near. `odd` is 1 where a last bit hangs on the order a tree is gone through in: such a place is asked
/// of the tree itself. True if there are any such.
bool close_lattice(Mem *mem, CloseLeafs leaves, CloseAt at, float far, CloseHow how, CloseRoom *r);
