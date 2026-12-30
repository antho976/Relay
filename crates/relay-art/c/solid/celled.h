// A closed part with a round hole or a bend in it as convex pieces (celled.c).
#pragma once
#include "mesh/bvh.h"
#include "mesh/mesh.h"

/// A part: its triangles, the box round them and the tree over them. `far`: farther than any way through it.
typedef struct { const Tri3s *tris; Box3 box; const Wide *tree; float far; } Celled;
/// How far convex pieces are from being the part: what of it none of them fills, and what they fill in its box that is of none of `all`; as shares of the part.
double celled_wrong(const Celled *part, const Celled *all, size_t n, const Mesh *pieces, size_t many);
/// Its hulls, `most` of them at most, cell by cell where a grid cuts it, and those joined that are one convex piece together.
Mesh *celled_pieces(Mem *mem, const Celled *part, size_t most, size_t *n);
