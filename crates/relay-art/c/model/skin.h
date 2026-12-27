// Lines and what runs along them, triangles being put together, and numbers drawn from a seed: what whoever builds a mesh corner by corner
// takes of c/model, without the names of the solids' steps (which recipe/recipe.h has too, so model.h and it cannot meet in one file).
#pragma once
#include "mesh/mesh.h"

static inline D3 dway(D3 a) { double l = dlen(a); return l > 1e-300 ? dmul(a, 1. / l) : d3(0., 0., 0.); }
static inline D3 dbetween(D3 a, D3 b, double t) { return d3(a.c[0] + (b.c[0] - a.c[0]) * t, a.c[1] + (b.c[1] - a.c[1]) * t, a.c[2] + (b.c[2] - a.c[2]) * t); }
static inline V3 small(D3 a) { return v3((float)a.c[0], (float)a.c[1], (float)a.c[2]); }
D3 frame_turned(D3 v, D3 k, double a);                           // `v` turned by `a` radians round the unit axis `k`
D3 frame_upright(D3 t);                                          // any way square to `t`, the most upright one there is
#define TAU64 6.28318530717958647692
#define PI64 3.14159265358979323846
static inline D2 d2(double x, double y) { return (D2){{x, y}}; }
static inline size_t lower_n(size_t a, size_t b) { return a < b ? a : b; }
static inline size_t upper_n(size_t a, size_t b) { return a > b ? a : b; }
static inline size_t within_n(size_t x, size_t lo, size_t hi) { return x < lo ? lo : x > hi ? hi : x; }
static inline V2 uv2(float u, float v) { return (V2){{u, v}}; }

// ---- lines, and what runs along them (curve.c). A line is a list of points.
D3s curve_clean(Mem *mem, D3s p);                               // no point on top of the one before
double curve_long(D3s p, bool closed);
D3s curve_even(Mem *mem, D3s p, size_t n, bool closed);         // in `n` equal steps: n + 1 points, or n when closed
D3s curve_spline(Mem *mem, D3s p, bool closed, size_t each);    // smooth through points, `each` steps between two
D3s curve_fair(Mem *mem, D3s p, bool closed, size_t each);      // the same with its bend running on, for what shines
D2s curve_eased(Mem *mem, D2s p, double sharp);                 // an outline's corners up to `sharp` degrees gone round in arcs
D3s curve_hang(Mem *mem, D3 a, D3 b, double slack, size_t n);
D3s curve_helix(Mem *mem, double r, double r2, double turns, double h, size_t each);
/// A place on a line: which way it goes, what is right and what is up there, how far along it is; at a corner which way it turns and
/// how much wider a section is that lies in the mitre.
typedef struct { D3 at, t, x, y; double run; D3 bend; double much; } Frame;
LIST(Frame, Frames);
D3 frame_put(const Frame *f, double x, double y);
/// Frames that turn no more than the line does. `up` (may be NULL): what is up all the way.
Frames curve_frames(Mem *mem, D3s p, bool closed, const D3 *up);
extern const char *const CURVE_SECTIONS[21];
/// A section by name, `w` across and `h` high, counter-clockwise; none for a name that is none.
D2s curve_section(Mem *mem, const char *name, double w, double h, size_t seg);

/// A round bar's rings down a line: where, right and up at each place, and how thick it is there.
typedef struct { D3 at, x, y; } Bar;
LIST(Bar, Bars);

// ---- triangles being put together, each corner with its UV (skin.c)
#define WIND_LAYER "mark:wind"
typedef struct {
    V3s p;
    Tris tris;
    V2s uv;
    Floats wear, wind, softs;               // a triangle; a point, where wind moves any; a triangle
    bool soft, hard;                        // of what is put in now: round however few its sides; each side flat
} Skin;
uint32_t skin_point(Mem *mem, Skin *k, V3 p);
uint32_t skin_blown(Mem *mem, Skin *k, V3 p, float wind);
void skin_tri(Mem *mem, Skin *k, const uint32_t v[3], const V2 uv[3]);
void skin_quad(Mem *mem, Skin *k, const uint32_t v[4], const V2 uv[4]);
/// Loops of equal length joined one to the next; a loop of one point is a tip. `us` along, `vs` round, one more than there are points.
void skin_rings(Mem *mem, Skin *k, const V3s *rings, size_t n, Floats us, Floats vs, bool closed);
void skin_cap(Mem *mem, Skin *k, V3s ring, D2s flat, bool end);
void skin_copy(Mem *mem, Skin *k, const Skin *of, V3 (*at)(void *to, V3 p), void *to);      // `at` NULL: where they are
Mesh skin_mesh(Mem *mem, Skin *k);                               // points on each other made one
void curve_bar(Mem *mem, Skin *k, const Bar *f, const double *r, size_t n, size_t seg, Floats us, float v0, bool caps, bool closed);
/// Triangles of no width given one by turning the line they share with the next.
Mesh skin_unslivered(Mem *mem, const Mesh *m);
/// The same numbers from the same seed.
typedef struct { uint64_t at; } Rolls;
Rolls rolls_new(uint64_t seed, uint64_t k);
double rolls_next(Rolls *r);
double rolls_from(Rolls *r, double a, double b);
double rolls_about(Rolls *r, double a, double by);
size_t rolls_below(Rolls *r, size_t n);
size_t rolls_pick(Rolls *r, Reals sums);                         // each as likely as its share of the running sums
