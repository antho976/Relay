// What the files of c/probe share: what hangs together, and a triangle's corners.
#pragma once
#include "probe/probe.h"

static inline uint32_t top(Ids up, uint32_t v) { while (AT(up, v) != v) { AT(up, v) = AT(up, AT(up, v)); v = AT(up, v); } return v; }
static inline void tied(Ids up, uint32_t a, uint32_t b) { a = top(up, a); b = top(up, b); if (a != b) AT(up, a < b ? b : a) = a < b ? a : b; }
static inline Ids alone(Mem *m, size_t n) { Ids up = {0}; SIZED(m, up, n); for (size_t i = 0; i < n; i++) up.p[i] = (uint32_t)i; return up; }

static inline Tri3 tri_of(const Mesh *s, size_t t) { Tri3 o; for (size_t k = 0; k < 3; k++) o.p[k] = AT(s->at, AT(s->corners, t * 3 + k)); return o; }
static inline V3 mid_of(const Tri3 *t) { return mul(add(add(t->p[0], t->p[1]), t->p[2]), 1.f / 3.f); }
