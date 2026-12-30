// Convex hulls, and a mesh as convex pieces an engine collides with: src/hull.rs in C.
#pragma once
#include "mesh/mesh.h"

/// The hull's corners, some of the points in the order they had, and its triangles, facing out. False: flat, or fewer than four.
typedef struct { V3s at; Tris tris; } Hull;
bool hull_plain(Mem *mem, V3s points, Hull *out);
bool hull_sound(Mem *mem, V3s points, Hull *out);      // of any points, many or nearly in one plane
bool hull_game(Mem *mem, V3s points, Hull *out);       // its corners thinned, 255 at most as a rule
double hull_room(const Hull *h);                                             // how much of space it holds
/// A mesh of triangles.
Mesh *hull_pieces(Mem *mem, const Mesh *m, unsigned threads, size_t *n);
/// slab.c: the same for what one goes into, whose faces say so: SLAB_SKIN is 1 where one is in front of it, -1 at its back and 0 on what stands in it.
#define SLAB_SKIN "mark:skin"
Mesh *slab_pieces(Mem *mem, const Mesh *m, size_t *n);
