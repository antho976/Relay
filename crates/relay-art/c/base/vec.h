// The points, triangles and vectors every part shares. V3 is three floats and has the short names; D3 is three doubles, its
// names begin with a d. Every sum is in the order of crates/relay-mesh/src/math.rs, which it is the C of.
#pragma once
#include <math.h>
#include <string.h>
#include "base/safe.h"

// Cube roots rounded right, as the Rust has them from its own library. glibc's double one is now and then a last bit off, and a test beside
// the Rust does not show it: linked into one program, the C's `cbrt` is the Rust's too.
double cube_root(double x);
float cube_rootf(float x);
#define cbrt cube_root
#define cbrtf cube_rootf

typedef struct { float c[3]; } V3;
typedef struct { float c[2]; } V2;
typedef struct { double c[3]; } D3;
typedef struct { double c[2]; } D2;
typedef struct { uint32_t v[3]; } Tri;     // three places in a list of points
typedef struct { uint32_t v[2]; } Edge;
typedef struct { V3 p[3]; } Tri3;          // three points themselves
typedef struct { V3 lo, hi; } Box3;
LIST(V3, V3s);
LIST(V2, V2s);
LIST(D3, D3s);
LIST(D2, D2s);
LIST(Tri, Tris);
LIST(Edge, Edges);
LIST(Tri3, Tri3s);
LIST(Box3, Box3s);
LIST(float, Floats);
LIST(double, Reals);
LIST(uint32_t, Ids);
LIST(uint8_t, Flags);

// ---- min, max and clamp as the Rust's: a number wins over a NaN, and of two alike (0 and -0) it is the second,
//      which the Rust leaves open and its compiler (1.100, x86-64) does
static inline double least(double a, double b) { return a < b || b != b ? a : b; }
static inline double most(double a, double b) { return a > b || b != b ? a : b; }
static inline double within(double x, double lo, double hi) { return x < lo ? lo : x > hi ? hi : x; }
static inline float leastf(float a, float b) { return a < b || b != b ? a : b; }
static inline float mostf(float a, float b) { return a > b || b != b ? a : b; }
static inline float withinf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }

/// A number that orders floats as the Rust's `total_cmp`: -NaN, -inf .. -0, 0 .. inf, NaN.
static inline int32_t rank(float x) { int32_t b; memcpy(&b, &x, 4); return b ^ (int32_t)((uint32_t)(b >> 31) >> 1); }
/// The Rust's `as i64`: cut off, a NaN 0, too large the largest there is.
static inline int64_t whole(double x) { return x >= 9223372036854775808. ? INT64_MAX : x >= -9223372036854775808. ? (int64_t)x : x < 0. ? INT64_MIN : 0; }

// ---- three floats
static inline V3 v3(float x, float y, float z) { return (V3){{x, y, z}}; }
static inline V3 add(V3 a, V3 b) { return v3(a.c[0] + b.c[0], a.c[1] + b.c[1], a.c[2] + b.c[2]); }
static inline V3 sub(V3 a, V3 b) { return v3(a.c[0] - b.c[0], a.c[1] - b.c[1], a.c[2] - b.c[2]); }
static inline V3 mul(V3 a, float k) { return v3(a.c[0] * k, a.c[1] * k, a.c[2] * k); }
static inline float dot(V3 a, V3 b) { return a.c[0] * b.c[0] + a.c[1] * b.c[1] + a.c[2] * b.c[2]; }
static inline V3 cross(V3 a, V3 b) { return v3(a.c[1] * b.c[2] - a.c[2] * b.c[1], a.c[2] * b.c[0] - a.c[0] * b.c[2], a.c[0] * b.c[1] - a.c[1] * b.c[0]); }
static inline float len(V3 a) { return sqrtf(dot(a, a)); }
/// `a` made one long; none stays none.
static inline V3 unit(V3 a) { float l = len(a); return l > 1e-30f ? mul(a, 1.f / l) : v3(0.f, 0.f, 0.f); }
static inline V3 lerp(V3 a, V3 b, float t) { return v3(a.c[0] + (b.c[0] - a.c[0]) * t, a.c[1] + (b.c[1] - a.c[1]) * t, a.c[2] + (b.c[2] - a.c[2]) * t); }
static inline V3 lower(V3 a, V3 b) { return v3(leastf(a.c[0], b.c[0]), leastf(a.c[1], b.c[1]), leastf(a.c[2], b.c[2])); }
static inline V3 upper(V3 a, V3 b) { return v3(mostf(a.c[0], b.c[0]), mostf(a.c[1], b.c[1]), mostf(a.c[2], b.c[2])); }

// ---- three doubles
static inline D3 d3(double x, double y, double z) { return (D3){{x, y, z}}; }
static inline D3 dadd(D3 a, D3 b) { return d3(a.c[0] + b.c[0], a.c[1] + b.c[1], a.c[2] + b.c[2]); }
static inline D3 dsub(D3 a, D3 b) { return d3(a.c[0] - b.c[0], a.c[1] - b.c[1], a.c[2] - b.c[2]); }
static inline D3 dmul(D3 a, double k) { return d3(a.c[0] * k, a.c[1] * k, a.c[2] * k); }
static inline double ddot(D3 a, D3 b) { return a.c[0] * b.c[0] + a.c[1] * b.c[1] + a.c[2] * b.c[2]; }
static inline D3 dcross(D3 a, D3 b) { return d3(a.c[1] * b.c[2] - a.c[2] * b.c[1], a.c[2] * b.c[0] - a.c[0] * b.c[2], a.c[0] * b.c[1] - a.c[1] * b.c[0]); }
static inline double dlen(D3 a) { return sqrt(ddot(a, a)); }
static inline D3 wide(V3 a) { return d3((double)a.c[0], (double)a.c[1], (double)a.c[2]); }

// ---- a turn, a size and a move in one: rows first, a last row of 0 0 0 1 understood
typedef struct { double m[3][4]; } Xf;
Xf xf_none(void);
Xf xf_move(D3 by);
Xf xf_scale(D3 by);
Xf xf_turn(int axis, double degrees);          // counter-clockwise, looked at down the axis
Xf xf_at(D3 at, D3 turned);                    // turned round x, then y, then z, then moved
Xf xf_after(const Xf *a, const Xf *first);     // `first` is done first
V3 xf_point(const Xf *a, V3 p);
double xf_size(const Xf *a);                   // the determinant: below 0 it mirrors
void xf_ways(const Xf *a, double out[3][3]);   // for directions such as normals: the inverse, turned over
