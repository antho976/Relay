// Three floats, eight floats side by side, and Rust's min, max, clamp and casts: what the bottom of the textures counts with.
#pragma once
#include <math.h>
#include "base/safe.h"

typedef struct { float c[3]; } V3;
typedef struct { float c[2]; } V2;
typedef struct { double c[3]; } D3;
typedef struct { double c[2]; } D2;
LIST(V3, V3s);
LIST(V2, V2s);
LIST(D3, D3s);
LIST(D2, D2s);
LIST(float, Floats);
LIST(uint32_t, Numbers);
LIST(uint8_t, Bytes);

static inline V3 v3(float x, float y, float z) { return (V3){{x, y, z}}; }
static inline V3 narrow(D3 a) { return v3((float)a.c[0], (float)a.c[1], (float)a.c[2]); }
static inline V3 v_sub(V3 a, V3 b) { return v3(a.c[0] - b.c[0], a.c[1] - b.c[1], a.c[2] - b.c[2]); }
static inline V3 v_mul(V3 a, float k) { return v3(a.c[0] * k, a.c[1] * k, a.c[2] * k); }
static inline float v_dot(V3 a, V3 b) { return a.c[0] * b.c[0] + a.c[1] * b.c[1] + a.c[2] * b.c[2]; }
static inline float v_len(V3 a) { return sqrtf(v_dot(a, a)); }

/// min and max as the Rust's come out: what is no number loses, and of two noughts (0 and -0) the second is taken.
static inline float fleast(float a, float b) { return a < b || b != b ? a : b; }
static inline float fmost(float a, float b) { return a > b || b != b ? a : b; }
/// The same against a number that is written in the code.
static inline float at_least(float x, float k) { return x > k ? x : k; }
static inline float at_most(float x, float k) { return x < k ? x : k; }
/// Written so that it is two steps of the processor and no branch.
static inline float fwithin(float x, float lo, float hi) { x = lo > x ? lo : x; return hi < x ? hi : x; }

/// Rust's casts: what does not fit is the nearest that does, what is no number is 0.
static inline int32_t to_i32(float x) {
    if (__builtin_expect(x >= -2147483648.f && x < 2147483648.f, 1)) return (int32_t)x;
    return x != x ? 0 : x > 0.f ? INT32_MAX : INT32_MIN;
}
static inline uint32_t to_u32(float x) { return x >= 4294967296.f ? UINT32_MAX : x > 0.f ? (uint32_t)x : 0; }
/// Whole numbers that go round where they do not fit, as the Rust's do in a released build.
static inline int32_t plus(int32_t a, int32_t b) { return (int32_t)((uint32_t)a + (uint32_t)b); }
static inline int32_t times(int32_t a, int32_t b) { return (int32_t)((uint32_t)a * (uint32_t)b); }
/// What is left of `x` over whole `n`s, never under 0; 0 of none.
static inline int32_t rest(int32_t x, int32_t n) {
    if (!n) return 0;
    int64_t r = (int64_t)x % n;
    return (int32_t)(r < 0 ? r + (n < 0 ? -(int64_t)n : n) : r);
}
static inline float frest(float x, float n) { float r = fmodf(x, n); return r < 0.f ? r + fabsf(n) : r; }
