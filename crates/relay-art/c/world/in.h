// What the files of c/world and c/room share: src/world.
//
// A closure of the Rust that puts a point somewhere is a `Map` here: a function and what it holds. Numbers are drawn from a seed one
// statement at a time, for C does not say in which order what stands between two commas is done.
#pragma once
#include "model/skin.h"
#include "recipe/recipe.h"
#include "solid/layers.h"
#include "tex/noise.h"
#include "world/world.h"

#define COUNT(a) (sizeof(a) / sizeof *(a))
#define IS(text, word) recipe_is(text, word)
#define NEXT(d) rolls_next(&(d))
#define FROM(d, a, b) rolls_from(&(d), a, b)
#define HALF_PI 1.57079632679489661923
/// `x as usize`, for a count.
static inline size_t many_of(double x) { return x >= 4294967296. ? (size_t)4294967296 : x > 0. ? (size_t)x : 0; }
static inline double square(double x) { return x * x; }
static inline float squaref(float x) { return x * x; }
static inline double fract(double x) { return x - trunc(x); }
static inline float fractf(float x) { return x - truncf(x); }
/// What is left over whole `n`s, never under 0: rem_euclid.
static inline double rest64(double x, double n) { double r = fmod(x, n); return r < 0. ? r + fabs(n) : r; }
static inline float rest32(float x, float n) { float r = fmodf(x, n); return r < 0.f ? r + fabsf(n) : r; }
static inline double radians(double degrees) { return degrees * (PI64 / 180.); }
/// `powi`, as the Rust's compiler multiplies it out.
static inline double raised(double x, uint32_t n) { double o = 1.; for (;; x *= x) { if (n & 1) o *= x; if (!(n >>= 1)) return o; } }
static inline float raisedf(float x, uint32_t n) { float o = 1.f; for (;; x *= x) { if (n & 1) o *= x; if (!(n >>= 1)) return o; } }
/// The seed of what is drawn of 32 bits: both halves of it.
static inline uint32_t folded(uint64_t seed) { return (uint32_t)seed ^ (uint32_t)(seed >> 32); }
/// Noise at a place that need not meet itself.
static inline double noise3(double x, double y, double z, uint32_t seed) { return (double)noise_smooth(v3((float)x, (float)y, (float)z), seed, (Wrap){0}); }
LIST(V3s, V3Rows);
static inline V3s v3s_of(Mem *m, size_t n) { V3s l = {0}; SIZED(m, l, n); return l; }
#define ALL_OF(...) ((D2s){(D2[]){__VA_ARGS__}, sizeof((D2[]){__VA_ARGS__}) / sizeof(D2), 0})
#define D2S(...) D2s_of(m, (const D2[]){__VA_ARGS__}, sizeof((const D2[]){__VA_ARGS__}) / sizeof(D2))
static inline D2s D2s_of(Mem *m, const D2 *p, size_t n) { D2s l = {0}; SIZED(m, l, n); copy(l.p, p, n * sizeof *p); return l; }
#define D3S(...) D3s_of(m, (const D3[]){__VA_ARGS__}, sizeof((const D3[]){__VA_ARGS__}) / sizeof(D3))
static inline D3s D3s_of(Mem *m, const D3 *p, size_t n) { D3s l = {0}; SIZED(m, l, n); copy(l.p, p, n * sizeof *p); return l; }
static inline void floats_to(Mem *m, Floats *l, size_t n, float x) { while (l->n < n) PUSH(m, *l, x); l->n = n; }
/// Written as printf does.
Why wild_why(Mem *m, const char *how, ...) __attribute__((format(printf, 2, 3)));
#define WHY_TEXT(t) (int)(t).n, (t).p         // for "%.*s"
/// The last of a list that has one.
#define LAST(list) AT(list, (list).n - 1)
/// Smallest first, as `total_cmp` has them.
void wild_sorted(Reals l);
static inline bool before64(double a, double b) { int64_t x, y; memcpy(&x, &a, 8); memcpy(&y, &b, 8); x ^= (int64_t)((uint64_t)(x >> 63) >> 1); y ^= (int64_t)((uint64_t)(y >> 63) >> 1); return x < y; }
D2s wild_dedup(D2s l, double near);                             // neighbours nearer than that, either way, made one
D2s wild_split(Mem *m, D2s runs, double a, double b, double least_);    // what a gap from a to b leaves of them, longer than `least_`

typedef struct { D3 (*f)(const void *of, D3 p); const void *of; } Map;
#define FLAT_ ((Map){0})
#define MAP(fn, ...) ((Map){fn, &(__VA_ARGS__)})
static inline D3 map_at(Map m, D3 p) { return m.f ? m.f(m.of, p) : p; }
typedef struct { double (*f)(const void *of, double angle, size_t row); const void *of; } Swell;      // how much farther out; none: 1

/// How one stone or board is cut: its edges, how far its corners are off, how far its faces stand out in their middle, the axis its grain
/// runs along, how likely a corner of it is to be broken off. `joined`: the axes (1 x, 2 y, 4 z) at whose two ends it lies close to the next, where
/// nobody sees how far a face stands out: it is flat there.
typedef struct { double bevel, rough, bulge; int grain; double knock; int joined; } Cut;
#define BOARD ((Cut){.bevel = 0.004, .rough = 0.0015, .knock = 0.02})
#define CUT(b, r, u, g, k) ((Cut){.bevel = b, .rough = r, .bulge = u, .grain = g, .knock = k})
static inline Cut cut_knock(Cut c, double knock) { c.knock = knock; return c; }
static inline Cut cut_grain(Cut c, int grain) { c.grain = grain; return c; }
static inline Cut cut_bevel(Cut c, double bevel) { c.bevel = bevel; return c; }

/// What is being built, a skin for each material.
typedef struct {
    Mem *m;
    Rolls d, cut;                           // where things are, the same from any distance; how each is cut
    Skin *parts;
    Floats *own;
    size_t *seen, n;
    uint8_t level;
    double apart;                           // how far each piece is moved so that it shares no edge with the next
} Works;
Works mason_new(Mem *m, uint64_t seed, uint64_t k, uint8_t level, size_t parts);
Skin *mason_part(Works *w, size_t part);
void mason_one(Works *w, size_t part);                           // what was put there since is one piece: a number of its own
void mason_settle(Works *w, size_t part, size_t from, D3 about, Map at);
void mason_pane(Works *w, size_t part, D2 lo, D2 hi, double y, Map at);
void mason_block(Works *w, size_t part, D3 lo, D3 hi, const Cut *c, Map at);
void mason_slab(Works *w, size_t part, const D2s *loops, size_t n, double y0, double y1, Map at);
typedef struct { D3 p[4]; } Section;
LIST(Section, Sections);
void mason_strap(Works *w, size_t part, Sections at, Reals u);
void mason_turned(Works *w, size_t part, D2s prof, size_t seg, Swell out, Map at);
Mesh mason_lent(Works *w, size_t part);                          // the mesh of a part, which is empty after
Tris mason_whole(Mem *m, D2s points, Ids holes);
Cut mason_cut(Text kind, double age);

// ---- wire.c
void wire_fence(Works *w, const RKit *k);                      // "chainlink" and "barbed"
// ---- kit.c, grime.c
Mesh kit_mesh(Mem *m, const RKit *k, uint8_t part, uint8_t level);
size_t kit_parts(Text what, Text kind);
const char *kit_mat(Text what, Text kind, size_t part);
Mesh grime_lay(Mem *m, Mesh of, const RKit *k, uint8_t part, uint8_t level);
