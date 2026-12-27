// Convex hulls, and a mesh as convex pieces an engine collides with: src/hull.rs in C.
#pragma once
#include "mesh/mesh.h"

/// The hull's corners, some of the points in the order they had, and its triangles, facing out. False: flat, or fewer than four.
typedef struct { V3s at; Tris tris; } Hull;
bool hull_plain(Mem *mem, V3s points, Hull *out);
bool hull_sound(Mem *mem, V3s points, Hull *out);      // of any points, many or nearly in one plane
bool hull_game(Mem *mem, V3s points, Hull *out);       // its corners thinned, 255 at most as a rule
/// A mesh of triangles.
Mesh *hull_pieces(Mem *mem, const Mesh *m, unsigned threads, size_t *n);
