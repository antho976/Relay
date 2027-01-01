// What goes through what (through.c): of a model's loose pieces, those one of which comes out of another where it has no business.
#pragma once
#include "review/see.h"
#include "mesh/bvh.h"

/// `s`: triangles whose points in one place are one; `piece`: of each of them; `skip`: of each piece, whether it is glass, hair or light, which nothing is said of; `poles`: only poles whose ends stand out of a cloth are looked for, which costs next to nothing where there is none of either.
typedef struct { const Mesh *s; const EdgeMap *edges; const Ids *piece; const Bvh *tree; Flags skip; size_t pieces; float size; bool poles; } ThroughOf;
enum { THROUGH_SPOTS = 40 };
#define THROUGH_TOLD 1.2f
/// `a` goes through `b`. `out`: how far it stands out of it where it should not be seen, `seen`: how large that is, in square metres; `deep`: how far it goes in between; `at`: the
/// middle of what stands out, or of a `sheet` where it is crossed; `worth`: how wrong it is, THROUGH_TOLD and over; `patch`: it comes out through `b`'s face, not at its far side; `sheet`: it is a pole's end that stands out of a cloth; `twin`: the same is on the other side of the model; `from`: the way to it from where it is seen best. `spots`: places of it that are seen, with their ways out, to look at it from.
typedef struct { uint32_t a, b, n; V3 at, from; float out, deep, along, wide, whole, loop, big, worth; double seen, rest; bool patch, twin, sheet; V3 spots[THROUGH_SPOTS], ways[THROUGH_SPOTS]; } Through;
LIST(Through, Throughs);
/// The worst first.
Throughs through_find(Mem *m, const ThroughOf *of, unsigned threads);
/// The two in two colours, `a` orange and `b` blue, the rest pale, from where it is seen best.
SeePhoto through_shown(Mem *m, const ThroughOf *of, const Through *t, size_t side, unsigned threads);
