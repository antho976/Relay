// How far out of a light mesh the detail laid over it lies, by place, and what of a heavy mesh is no detail of it at all but stands beside it.
#pragma once
#include "mesh/bvh.h"
#include "mesh/mesh.h"

/// One of the boxes the light surface goes through: how far over that the detail there is, and how far over or under it.
typedef struct { uint64_t key; float far, any; } WhoseCell;
LIST(WhoseCell, WhoseCells);
/// `other`: for each face of the heavy mesh 1 where its piece is something else's (a collar round a grip that is baked with all of the sword in sight), in `its` memory.
/// `cells`: by their numbers, each `wide` across.
typedef struct { Flags other; WhoseCells cells; float wide, least_; } Whose;
/// Of the faces of the parts from `own` on. `most_`: nothing farther out than this is looked at.
Whose whose_new(Mem *m, Mem *its, const Mesh *high, uint32_t own, const Mesh *low, float most_, unsigned threads);
/// How far out a ray at a place of the light mesh is to begin, and how far out at most where from there it meets nothing: FLT_MAX where nothing is known.
typedef struct { float from, most; } Reach;
Reach whose_reach(const Whose *w, V3 p);
