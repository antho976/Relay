// What the files of c/model share.
#pragma once
#include "model/model.h"
#include "solid/in.h"

static inline double degrees(double radians) { return radians * (180. / 3.14159265358979323846); }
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
