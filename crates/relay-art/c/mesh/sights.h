// Triangles as one place sees them, for the rays that go out from there by the hundred: which lie in which direction is written down once.
#pragma once
#include "mesh/bvh.h"

typedef struct { V3 e, f, s, q, lo, hi; float far; } Sight1;
LIST(Sight1, Sight1s);
/// What `bvh_ray` says, to the bit, of rays from `o` alone: for one place out of which many hundred go. The tree must outlive it.
typedef struct { const Bvh *of; V3 o; Sight1s seen; Ids from, which; } Sights;
Sights sights_new(Mem *m, const Bvh *b, V3 o);
bool sights_ray(const Sights *a, V3 d, float far, Hit *out);
