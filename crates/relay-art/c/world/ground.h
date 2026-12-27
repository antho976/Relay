// Rock and land: what is one skin off a grid, and what is a height for each place.
#pragma once
#include "solid/net.h"
#include "world/in.h"

static inline float noise_facet(V3 p, uint32_t seed) { float o = 0.f; noise_facets((V3s){&p, 1, 0}, seed, (Wrap){0}, (Floats){&o, 1, 0}); return o; }
/// How far the nearest scattered point is, how far the next, and a number of the nearest's own.
typedef struct { float a, b; uint32_t own; } Celled;
static inline Celled noise_cell(V3 p, uint32_t seed) { Celled o = {0}; noise_cells((V3s){&p, 1, 0}, seed, (Wrap){0}, (Floats){&o.a, 1, 0}, (Floats){&o.b, 1, 0}, (Numbers){&o.own, 1, 0}); return o; }
static inline float most3(V3 a) { return mostf(mostf(mostf(0.f, a.c[0]), a.c[1]), a.c[2]); }

// ---- sparse.c: a solid said by how far out of it a place is
void sparse_whole(size_t n[3]);                                  // so many places at least, that the first ones end where it ends
/// `f` at every place of a grid of `n` (`sparse_whole`), `cell` apart from `lo`; off its skin it is what the first places say between them.
Floats sparse_field(Mem *m, const size_t n[3], V3 lo, float cell, float (*f)(const void *of, V3 p, const size_t i[3]), const void *of, unsigned threads);
// ---- rock.c, massif.c
Why rock_mesh(Mem *m, const RRock *s, unsigned threads, Mesh *out);
Why massif_mesh(Mem *m, const RMassif *s, uint8_t level, unsigned threads, Mesh *out);
Why rock_none(void);
void rock_bare(Mem *m, Mesh *o);                                 // with the UVs and the wear every world has: none yet
