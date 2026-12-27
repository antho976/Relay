// What is asked of walls for every cell and every point, inside c/fluid.
#pragma once
#include "fluid/fluid.h"

enum { NEAR_REACH = 5, NEAR_SOLID = 255 };       // as far off a surface as it is told how far it is, in cells
#define NEAR_OFF 0.04f                           // how far from a surface, in cells, a point is kept

/// The cell a place is in, the nearest one for a place outside.
static inline size_t near_cell(const Walls *w, V3 p) {
    size_t i[3];
    for (int k = 0; k < 3; k++) i[k] = p.c[k] > 0.f ? p.c[k] < (float)w->n[k] ? (size_t)p.c[k] : w->n[k] - 1 : 0;
    return i[0] + w->n[0] * (i[1] + w->n[1] * i[2]);
}
static inline V3 near_mid(const Walls *w, size_t cell) { return v3((float)(cell % w->n[0]) + 0.5f, (float)(cell / w->n[0] % w->n[1]) + 0.5f, (float)(cell / (w->n[0] * w->n[1])) + 0.5f); }
/// How far a place is from the middle of its cell.
static inline float near_aside(const Walls *w, size_t cell, V3 p) { return len(sub(p, near_mid(w, cell))); }
/// Whether what goes so fast could come to a surface in a step, from so far off the middle of a cell: a little more than a step, for
/// it does not go straight.
static inline bool near_meets(const Walls *w, size_t cell, float aside, const float v[3]) {
    return AT(w->free, cell) < sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]) * 1.2f + aside + 2.f * NEAR_OFF;
}
static inline bool near_solid(const Walls *w, size_t cell) { return AT(w->near, cell) == NEAR_SOLID; }
/// Whether any of the cells round a place in it has a surface through it.
static inline bool near_beside(const Walls *w, size_t cell) { uint8_t n = AT(w->near, cell); return n < 2 || n == NEAR_SOLID; }
/// The cell a step along a way, if what is between is open at all: what is asked for past a wall is asked of this side.
static inline size_t near_next(const Gate *g, size_t i, int k, bool up) {
    size_t step = k == 0 ? 1 : k == 1 ? g->n[0] : g->n[0] * g->n[1];
    return AT(g->side[k * 2 + up], i) > 0.f ? up ? i + step : i - step : i;
}
