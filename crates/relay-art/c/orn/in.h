// What the files of c/orn share: two floats at a time, words, and a table of what was seen.
#pragma once
#include "base/sort.h"
#include "orn/orn.h"

#define ORN_PI 3.14159265358979323846f
#define ORN_TAU 6.28318530717958647693f

static inline V2 v2(float x, float y) { return (V2){{x, y}}; }
static inline V2 add2(V2 a, V2 b) { return v2(a.c[0] + b.c[0], a.c[1] + b.c[1]); }
static inline V2 sub2(V2 a, V2 b) { return v2(a.c[0] - b.c[0], a.c[1] - b.c[1]); }
static inline V2 mul2(V2 a, float k) { return v2(a.c[0] * k, a.c[1] * k); }
static inline float dot2(V2 a, V2 b) { return a.c[0] * b.c[0] + a.c[1] * b.c[1]; }
static inline float len2(V2 a) { return hypotf(a.c[0], a.c[1]); }
static inline V2 unit2(V2 a) { float l = len2(a); return l > 1e-12f ? mul2(a, 1.f / l) : v2(1.f, 0.f); }
static inline V2 left2(V2 a) { return v2(-a.c[1], a.c[0]); }          // a quarter round to the left
/// The system's sine and cosine, asked while it runs: one a compiler works out beforehand is rounded otherwise, and which it does
/// beforehand is each compiler's own.
static inline V2 way2(float a) { __asm__("" : "+x"(a)); return v2(cosf(a), sinf(a)); }
static inline V2 lerp2(V2 a, V2 b, float t) { return v2(a.c[0] + (b.c[0] - a.c[0]) * t, a.c[1] + (b.c[1] - a.c[1]) * t); }
static inline float sq(float x) { return x * x; }
static inline size_t least_n(size_t a, size_t b) { return a < b ? a : b; }
static inline size_t most_n(size_t a, size_t b) { return a > b ? a : b; }
static inline size_t within_n(size_t x, size_t lo, size_t hi) { return x < lo ? lo : x > hi ? hi : x; }
/// A float as a place, and as an i32: cut off, a NaN 0, no more than there is.
static inline size_t at_f(float x) { return place((double)x); }
static inline int32_t int_f(float x) { return x >= 2147483648.f ? INT32_MAX : x >= -2147483648.f ? (int32_t)x : x < 0.f ? INT32_MIN : 0; }
static inline bool is(const char *a, const char *b) { return !strcmp(a, b); }
/// Sorting by `total_cmp`: a key that rises with the number.
static inline uint32_t rising(float x) { return (uint32_t)rank(x) ^ 0x80000000u; }

// ---- strokes
static inline void dab(Mem *m, Stroke *s, V2 p, float r) { PUSH(m, s->at, (Dab){p, r}); }
void ink_push(Mem *m, Strokes *out, Stroke s);
void ink_even(Mem *m, Strokes *out, const V2 *p, size_t n, float half);
void ink_taper(Mem *m, Strokes *out, const V2 *p, size_t n, float a, float b);     // its width from `a` at its start to `b` at its end
void ink_dot(Mem *m, Strokes *out, V2 at, float r);
void ink_leaf(Mem *m, Strokes *out, V2 from, V2 to, float half, float bend);       // from its stalk to its tip, bent to one side
void ink_twins(Mem *m, Strokes *out, size_t from, float mid);                      // those from `from` on once more, turned over at `mid`

// ---- a table: two whole numbers to a place in a list
typedef struct { uint64_t a, b; uint32_t v, on; } Seen;
LIST(Seen, Seens);
typedef struct { Seens in; size_t many; } Table;
/// The number under a key; where there was none, one that is `fresh`, and `*made` says so.
uint32_t *table_at(Mem *m, Table *t, uint64_t a, uint64_t b, uint32_t fresh, bool *made);
const uint32_t *table_find(const Table *t, uint64_t a, uint64_t b);
