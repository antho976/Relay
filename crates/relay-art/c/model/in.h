// What the files of c/model share.
#pragma once
#include "model/model.h"
#include "solid/in.h"

static inline D3 dway(D3 a) { double l = dlen(a); return l > 1e-300 ? dmul(a, 1. / l) : d3(0., 0., 0.); }
static inline D3 dbetween(D3 a, D3 b, double t) { return d3(a.c[0] + (b.c[0] - a.c[0]) * t, a.c[1] + (b.c[1] - a.c[1]) * t, a.c[2] + (b.c[2] - a.c[2]) * t); }
static inline V3 small(D3 a) { return v3((float)a.c[0], (float)a.c[1], (float)a.c[2]); }
D3 frame_turned(D3 v, D3 k, double a);                           // `v` turned by `a` radians round the unit axis `k`
D3 frame_upright(D3 t);                                          // any way square to `t`, the most upright one there is
static inline double degrees(double radians) { return radians * (180. / 3.14159265358979323846); }
#define TAU64 6.28318530717958647692
#define PI64 3.14159265358979323846
static inline D2 d2(double x, double y) { return (D2){{x, y}}; }
static inline V2 uv2(float u, float v) { return (V2){{u, v}}; }
static inline size_t lower_n(size_t a, size_t b) { return a < b ? a : b; }
static inline size_t upper_n(size_t a, size_t b) { return a > b ? a : b; }
static inline size_t within_n(size_t x, size_t lo, size_t hi) { return x < lo ? lo : x > hi ? hi : x; }
/// Floats and doubles as numbers that order as `total_cmp` does.
static inline uint64_t rising(double x) { uint64_t b; memcpy(&b, &x, 8); return b >> 63 ? ~b : b | (uint64_t)1 << 63; }
static inline uint32_t risingf(float x) { return (uint32_t)rank(x) ^ 0x80000000u; }
static inline uint64_t pair_of(uint32_t a, uint32_t b) { return a < b ? two(a, b) : two(b, a); }

/// A turned pair of triangles: which two, and what they became.
typedef struct { uint32_t of[2]; Tri to[2]; } Turn;
LIST(Turn, Turns);
Tris skin_turned(Mem *mem, Tris t, D3s at, Turns *done);
/// The system's cosine and sine, asked while it runs: one a compiler works out beforehand is rounded otherwise.
static inline V2 way_f(float a) { __asm__("" : "+x"(a)); return uv2(cosf(a), sinf(a)); }
Mesh finish_cube(Mem *mem, V3s corners);                         // eight, x lowest bit first, as a box of triangles
