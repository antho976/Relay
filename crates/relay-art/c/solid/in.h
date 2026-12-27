// What the files of this part share among themselves.
#pragma once
#include "solid/solid.h"
#include "solid/sculpt.h"
#include "solid/hull.h"
#include "solid/body.h"
#include "base/sort.h"
#include "mesh/bvh.h"

/// Why something cannot be made, written as printf does, in memory of `mem`; never NULL.
Why solid_why(Mem *mem, const char *how, ...) __attribute__((format(printf, 2, 3)));
/// A number as Rust's `{}` writes it: the shortest that reads back, and never with an exponent.
const char *solid_real(Mem *mem, double x);

/// Numbers seen before, each with a place: the first time a key is asked for it gets `own`, afterwards what it got then.
typedef struct { uint64_t *key; uint32_t *at; size_t cap, n, room; Mem *mem; } Seen;
void seen_open(Seen *s, Mem *mem, size_t about);
/// The place of `key` in the map's own lists: `at[place]` is UINT32_MAX when it is new, and is then to be set.
uint32_t *solid_seen(Seen *s, uint64_t key);
/// The same, only looked for: UINT32_MAX when it is not there.
uint32_t solid_found(const Seen *s, uint64_t key);
/// The same for keys of several numbers, `wide` each: the place among the different ones, in the order they were first met; `n` grows
/// by one when it was new.
typedef struct { Ids words, slot; size_t wide, n; Mem *mem; } Words;
void words_open(Words *w, Mem *mem, size_t wide, size_t about);
uint32_t words_place(Words *w, const uint32_t *key);
static inline uint32_t bits(float x) { uint32_t b; memcpy(&b, &x, 4); return b; }
static inline uint64_t two(uint32_t a, uint32_t b) { return (uint64_t)a << 32 | b; }

static inline float turned_deg(float degrees) { return degrees * (3.14159274101257324219f / 180.f); }   // f32::to_radians
static inline double turned_deg64(double degrees) { return degrees * (3.14159265358979323846 / 180.); }
static inline float rest_of(float x, float n) { float r = fmodf(x, n); return r < 0.f ? r + fabsf(n) : r; }     // rem_euclid
/// Rust's casts to whole numbers: cut off, what does not fit the nearest that does, what is no number 0.
static inline uint32_t u32_of(double x) { return x >= 4294967296. ? UINT32_MAX : x > 0. ? (uint32_t)x : 0; }
static inline int32_t i32_of(double x) { return x >= 2147483648. ? INT32_MAX : x > -2147483649. ? (int32_t)x : x < 0. ? INT32_MIN : 0; }
static inline uint8_t u8_of(float x) { return x >= 255.f ? 255 : x > 0.f ? (uint8_t)x : 0; }
#define TAU32 6.28318530717958647692f
#define PI32 3.14159265358979323846f
static inline uint32_t mixed(uint32_t x) {       // render/sample.rs, `hash`
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    return x ^ x >> 16;
}
/// Splitmix's end, for the numbers drawn here.
static inline uint64_t stirred(uint64_t z) {
    z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9u;
    z = (z ^ z >> 27) * 0x94D049BB133111EBu;
    return z ^ z >> 31;
}

// ---- layers, short
static inline void set_f32(Mem *mem, Mesh *m, const char *name, By by, Floats v) { Data d = {.kind = OF_F32, .f32 = v}; if (!mesh_set(mem, m, name, by, &d)) give_up("a layer that does not fit its mesh"); }
static inline void set_v2(Mem *mem, Mesh *m, const char *name, By by, V2s v) { Data d = {.kind = OF_V2, .v2 = v}; if (!mesh_set(mem, m, name, by, &d)) give_up("a layer that does not fit its mesh"); }
static inline void set_u32(Mem *mem, Mesh *m, const char *name, By by, Ids v) { Data d = {.kind = OF_U32, .u32 = v}; if (!mesh_set(mem, m, name, by, &d)) give_up("a layer that does not fit its mesh"); }
/// A layer's values if it is there and of that kind, whatever it is by (as the Rust's `f32s` and its like); else NULL.
static inline Floats *f32s(const Mesh *m, const char *name) { Layer *l = mesh_layer(m, name); return l && l->data.kind == OF_F32 ? &l->data.f32 : NULL; }
static inline V2s *v2s(const Mesh *m, const char *name) { Layer *l = mesh_layer(m, name); return l && l->data.kind == OF_V2 ? &l->data.v2 : NULL; }
static inline V3s *v3s(const Mesh *m, const char *name) { Layer *l = mesh_layer(m, name); return l && l->data.kind == OF_V3 ? &l->data.v3 : NULL; }
static inline Ids *u32s(const Mesh *m, const char *name) { Layer *l = mesh_layer(m, name); return l && l->data.kind == OF_U32 ? &l->data.u32 : NULL; }
/// Every layer whose name `stays` says no to is dropped.
void solid_layers(Mesh *m, bool (*stays)(const char *name));

static inline V3 corner_at(const Mesh *m, size_t c) { return AT(m->at, AT(m->corners, c)); }
static inline Tri tri_at(const Mesh *m, size_t f) { return (Tri){{AT(m->corners, f * 3), AT(m->corners, f * 3 + 1), AT(m->corners, f * 3 + 2)}}; }
/// Three points of a mesh whose faces are all triangles.
static inline Tri3 tri3_at(const Mesh *m, size_t f) { return (Tri3){{corner_at(m, f * 3), corner_at(m, f * 3 + 1), corner_at(m, f * 3 + 2)}}; }
Bvh solid_tree(Mem *mem, const Mesh *m, unsigned threads);       // Bvh::of
static inline Ids zeroes_u32(Mem *mem, size_t n) { Ids l = {0}; SIZED(mem, l, n); memset(l.p, 0, n * sizeof *l.p); return l; }
static inline Floats zeroes(Mem *mem, size_t n) { Floats l = {0}; SIZED(mem, l, n); memset(l.p, 0, n * sizeof *l.p); return l; }
static inline Flags flags(Mem *mem, size_t n) { Flags l = {0}; SIZED(mem, l, n); memset(l.p, 0, n); return l; }
Why solid_basic(Mem *mem, const Shape *s, Mesh *out);            // shape.c: those made from nothing
size_t solid_side(V3 n);
const char *solid_real32(Mem *mem, float x);
// ---- the steps of a solid, each on a mesh (work.c); `skin.c` has round and dense
Why solid_bevel(Mem *mem, const Mesh *m, const ShapeBevel *b, unsigned threads, Mesh *out);
Mesh solid_thickened(Mem *mem, const Mesh *m, float t, unsigned threads);
Mesh solid_rounded(Mem *mem, const Mesh *m, double sharp, unsigned threads);
Why solid_densed(Mem *mem, const Mesh *m, float edge, unsigned threads, Mesh *out);
/// The simplifier with its lists checked: every corner at a point there is, and as many values as it will read. thin.c
Ids thin_checked(Mem *mem, Ids index, V3s at, Floats wears, Floats weights, Flags held, size_t aim, float error, uint32_t options);
/// The edges of triangles that no other runs back along, each once, by their ends upward. `room` may be used again. hull.c
typedef struct { uint64_t *p; size_t n, cap; } Longs;
void solid_rims(Mem *mem, const Tri *tri, size_t n, Longs *room, Edges *out);
