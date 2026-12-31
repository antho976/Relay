// A line drawn taut over bodies, and rays (taut.c). Apart from drape.h, whose names clash with forge's.
#pragma once
#include "file/bytes.h"
#include "mesh/bvh.h"
#include "mesh/mesh.h"

enum { DRAPE_BODIES = 64 };                            // so many things one cloth or one line may lie on
typedef const char *DrapeWhy;
/// The places of a line's underside, evenly apart; the way out of what is under it there; how far it is off that; how far along; how long all of it is. `over`: how high it lies over what is
/// under any of its width, INFINITY over nothing; `in`: how deep it lies within something, 0 for not.
typedef struct { V3s at, out; Floats off, along, over, in; float long_; } DrapeTaut;
/// `places`: the first and the last hold it, those between say which way round it goes; `out`: the way out, NULL to find it; `wide`: 0 for a thread; `step` 0: by its width.
DrapeWhy drape_taut(Mem *m, const Mesh *on, size_t many, V3s places, const V3 *out, bool closed, float wide, float gap, float step, unsigned threads, DrapeTaut *to);
/// Each ray's first hit, or without `way` the nearest place: `far` INFINITY and `body` UINT32_MAX for none.
typedef struct { float far; V3 at, way; uint32_t body, face; } DrapeHit;
DrapeHit *drape_rays(Mem *m, const Mesh *on, size_t many, V3s from, V3s way, float far, unsigned threads);
