// Which pieces of a model are one shape put there many times (alike.c).
#pragma once
#include "mesh/mesh.h"

/// Of each corner of each face the one whose place on the picture it is to have, UINT32_MAX for one that has its own. Only faces `on`, of a material `wanted` (by `slot`); a mirrored
/// piece is another shape. Answers how many pieces show those of another.
size_t paint_alike(Mem *m, const Mesh *mesh, Flags on, Ids slot, Flags wanted, unsigned threads, Ids *like);
