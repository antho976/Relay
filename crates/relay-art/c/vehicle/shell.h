// Bodywork: smooth surfaces told by a few rows of points, and panels cut out of them along drawn lines, each with a rolled lip and
// a gap to the next. Every point of a panel has the surface's own way out, so light runs over it unbroken whatever its triangles
// are. The C of src/vehicle/shell.rs.
//
// D3 is a place or a way in metres, D2 a place on a drawing or an unrolled surface. What is handed over by a function (`Surf` and
// the like) is a function with what it looks at; it may be asked in any order and as often as wanted.
#pragma once
#include "mesh/mesh.h"

LIST(D2s, Outlines);
LIST(D3s, Rings);
LIST(size_t, Spots);
typedef struct { double c[4]; } D4;
LIST(D4, D4s);
typedef struct { D3 at, out; } Edged;          // a place and the way out there
LIST(Edged, Edgeds);
typedef struct { D3 (*f)(const void *of, D2 q); const void *of; } Surf;                    // a surface
typedef struct { D3 (*f)(const void *of, D3 p); const void *of; } Bend3;                   // a place moved
typedef struct { bool (*f)(const void *of, D3 p); const void *of; } Which;                 // whether a place is meant
typedef struct { double (*f)(const void *of, double t); const void *of; } Along;           // a number along a line, 0 to 1
typedef struct { D2s (*f)(const void *of, Mem *mem, double t); const void *of; } Outline;  // an outline along a line, 0 to 1

/// A list written out, for the call it stands in; `KEPT` one that stays.
#define THE(List, ...) ((List){(__typeof__(*(List){0}.p)[]){__VA_ARGS__}, sizeof((__typeof__(*(List){0}.p)[]){__VA_ARGS__}) / sizeof(*(List){0}.p), sizeof((__typeof__(*(List){0}.p)[]){__VA_ARGS__}) / sizeof(*(List){0}.p)})
#define KEPT(mem, List, ...) ({ List kept_ = {0}, said_ = THE(List, __VA_ARGS__); SIZED(mem, kept_, said_.n); copy(kept_.p, said_.p, said_.n * sizeof *said_.p); kept_; })
/// The `i`th of some things written out.
#define PICK(T, i, ...) ({ const T all_[] = {__VA_ARGS__}; const T one_ = SPOT(all_, i); one_; })
/// A copy of a list, to be changed by itself.
#define AGAIN(mem, list) ({ __auto_type was_ = (list); __auto_type new_ = was_; new_.p = NULL; new_.n = new_.cap = 0; SIZED(mem, new_, was_.n); copy(new_.p, was_.p, was_.n * sizeof *was_.p); new_; })
/// A list's places from `from` up to `to`.
#define PART(list, from, to) ({ __auto_type l_ = (list); size_t f_ = (from), t_ = (to); if (f_ > t_ || t_ > l_.n) out_of_list(__FILE__, __LINE__, t_, l_.n); l_.p = f_ ? l_.p + f_ : l_.p; l_.n = l_.cap = t_ - f_; l_; })
#define LAST(list) AT(list, (list).n - 1)
/// Each of some things written out, or of a list, by the name `x`.
#define FOR(T, x, ...) for (size_t x##_i = 0; x##_i < sizeof((T[]){__VA_ARGS__}) / sizeof(T); x##_i++) for (T x = ((T[]){__VA_ARGS__})[x##_i], *x##_o = &x; x##_o; x##_o = NULL)
#define EACH(T, x, list) for (size_t x##_i = 0; x##_i < (list).n; x##_i++) for (T x = AT(list, x##_i), *x##_o = &x; x##_o; x##_o = NULL)
#define APPEND(mem, list, more) do { __auto_type a_ = (more); for (size_t i_ = 0; i_ < a_.n; i_++) PUSH(mem, list, a_.p[i_]); } while (0)
#define TURNED_ROUND(list) do { __auto_type r_ = &(list); for (size_t i_ = 0; i_ < r_->n / 2; i_++) { __auto_type t_ = r_->p[i_]; r_->p[i_] = r_->p[r_->n - 1 - i_]; r_->p[r_->n - 1 - i_] = t_; } } while (0)

#define PI 3.14159265358979323846
#define TAU 6.28318530717958647693

static inline D2 d2(double x, double y) { return (D2){{x, y}}; }
static inline D3 dmad(D3 a, D3 b, double k) { return d3(a.c[0] + b.c[0] * k, a.c[1] + b.c[1] * k, a.c[2] + b.c[2] * k); }
/// `a` made one long; up for none.
static inline D3 dunit(D3 a) { double l = dlen(a); return l > 1e-12 ? dmul(a, 1. / l) : d3(0., 0., 1.); }
static inline D3 dlerp(D3 a, D3 b, double t) { return dmad(a, dsub(b, a), t); }
static inline double mix(double a, double b, double t) { return a + (b - a) * t; }
/// 0 up to `a`, 1 from `b`, smooth between.
static inline double ease(double a, double b, double x) { double t = within((x - a) / (b - a), 0., 1.); return t * t * (3. - 2. * t); }
static inline double radians(double deg) { return deg * (PI / 180.); }
static inline double degrees(double rad) { return rad * (180. / PI); }
static inline double sign_of(double x) { return x != x ? x : copysign(1., x); }
/// Whether it comes first as the Rust's `total_cmp` has it, for which -0 is before 0.
static inline bool before(double a, double b) { int64_t x, y; memcpy(&x, &a, 8); memcpy(&y, &b, 8); return (x ^ (int64_t)((uint64_t)(x >> 63) >> 1)) < (y ^ (int64_t)((uint64_t)(y >> 63) >> 1)); }
/// What is left of `a` when whole `b` are taken from it, never below 0.
static inline double around(double a, double b) { double r = fmod(a, b); return r < 0. ? r + fabs(b) : r; }
/// A whole power, multiplied in the order the Rust's `powi` does.
static inline double power(double a, unsigned n) { double r = 1.; for (;; a *= a) { if (n & 1) r *= a; if (!(n >>= 1)) return r; } }

/// A place and three ways square to each other.
typedef struct { D3 o, x, y, z; } Stand;
#define HERE ((Stand){{{0., 0., 0.}}, {{1., 0., 0.}}, {{0., 1., 0.}}, {{0., 0., 1.}}})
Stand stand_at(D3 o);
Stand stand_along(D3 o, D3 z, D3 x);       // its z along `z`, its x as near `x` as that allows
Stand stand_axle(D3 o);                    // its z out along +x
static inline D3 stand_dir(Stand f, D3 p) { return dadd(dadd(dmul(f.x, p.c[0]), dmul(f.y, p.c[1])), dmul(f.z, p.c[2])); }
static inline D3 stand_of(Stand f, D3 p) { return dadd(f.o, stand_dir(f, p)); }
Stand stand_turn(Stand f, int axis, double degrees);      // about its own axis
Stand stand_move(Stand f, D3 p);

// ---- drawn.c: outlines
double drawn_area(D2s l);
/// An outline whose corners (x, y, radius) are rounded, `n` steps a corner.
D2s drawn_round(Mem *mem, D3s p, size_t n);
D2s drawn_boxed(Mem *mem, double x0, double y0, double x1, double y1, double r);
D2s drawn_disc(Mem *mem, double x, double y, double r, size_t n);
D2s drawn_arc(Mem *mem, double x, double y, double r, double a, double b, size_t n);   // from one angle to another in degrees
D2s drawn_walked(Mem *mem, D2s o, double step);           // its long sides parted, each corner kept
D2s drawn_uncrossed(Mem *mem, D2s o);                      // without the little loops it makes where it goes over itself
bool drawn_within(D2 p, Outlines loops);
D3s drawn_curve(Mem *mem, D3s p, size_t per);             // a line through places with no corners, `per` points between two
D2s drawn_reversed(Mem *mem, D2s l);
/// Outlines cut into triangles, all counter-clockwise, their own points first and others about `step` apart between them. The loops
/// are changed: a side may get points more.
Tris drawn_parted(Mem *mem, Outlines *loops, double step, D2s *all);

// ---- wrap.c: surfaces
/// A smooth surface through (near) a grid of points, `w` along, row after row; `halves`: its first and its last column lie in the
/// plane x = 0 and the other half is its mirror image.
typedef struct { size_t w, h; D3s p; bool halves[2]; } Lattice;
/// A net unrolled: places on it are metres along it and metres up it, or found by where they are seen from a side.
typedef struct { Lattice net; Reals s, b; } Wrap;
Lattice lattice_new(Mem *mem, Rings rows, bool first, bool last);
D3 lattice_at(const Lattice *k, double u, double v);              // u from 0 to its columns less one, v to its rows less one
Wrap wrap_new(Mem *mem, Lattice net, double u, double v);     // measured along the row `v` and up the column `u`
static inline double wrap_long(const Wrap *k) { return LAST(k->s); }
static inline double wrap_high(const Wrap *k) { return LAST(k->b); }
D3 wrap_at(const Wrap *k, D2 q);
double wrap_col(const Wrap *k, double u);                 // metres along it to column `u`, up it to row `v`
double wrap_row(const Wrap *k, double v);
D3 wrap_out(const Wrap *k, D2 q);
/// Where on it one sees a place, along the two axes `a` and `b`: 1 and 2 from the side. `on` says which part of it is meant.
D2 wrap_seen(const Wrap *k, int a, int b, D2 to, Which on);
D2s wrap_side(Mem *mem, const Wrap *k, D2s l, double step);   // an outline drawn from the left side: (y, z), closed
static inline D3 surf_at(Surf s, D2 q) { return s.f(s.of, q); }
/// The way out of a surface at a place, for one that is counter-clockwise seen from outside.
D3 surf_way(Surf s, D2 q);

/// How a panel is laid: the metres between its points (infinite for what is flat); half of what is left between it and the next, the
/// radius its rim is rolled by, how far that goes in; so far out of the surface, less than 0 for in; whether it has an inside too,
/// `deep` behind its face, with as many points as that; whether the surface is drawn the other way round, its outside where it is
/// clockwise; whether it lies on something shut, so that nobody sees its inside and it has none.
/// So many of its last holes lie flush with what fills them (`flush`): no gap, no rim.
typedef struct { double step, gap, r, deep, out; bool back, flip, shut; size_t flush; } Lay;
#define LAY ((Lay){.step = 0.07, .gap = 0.0022, .r = 0.0025, .deep = 0.018})

/// Triangles of one stuff. A point's own way out is nought where its faces' angles say it.
typedef struct { Mem *mem; D3s p, n; Tris t; Flags soft; } Shell;
uint32_t shell_pt(Shell *k, D3 p);
uint32_t shell_own(Shell *k, D3 p, D3 n);
void shell_add(Shell *k, const Shell *o);
Shell shell_put(const Shell *k, Stand f, D3 s);           // where a frame puts it, `s` times as large along each of its ways
Shell shell_other_side(const Shell *k);
void shell_bent(Shell *k, Bend3 f);                       // every point moved, its way out with it
void shell_panel(Shell *k, Surf s, D2s outer, Outlines holes, Lay l);   // a piece of a surface inside an outline and round holes
void shell_grid(Shell *k, Surf s, size_t nu, size_t nv, bool soft);  // from (0, 0) to (1, 1), outward where that is counter-clockwise
/// Ring after ring of as many points each, counter-clockwise seen from where they go; closed at its ends if said.
void shell_loft(Shell *k, Rings rings, bool shut, bool first, bool last);
/// Turned on a lathe about a frame's z: (out, up) from the lower end to the upper, outward that way.
void shell_turned(Shell *k, Stand f, D2s prof, size_t n);
void shell_part_turned(Shell *k, Stand f, D2s prof, size_t n, double a, double b);
void shell_hoop(Shell *k, Stand f, D2s prof, size_t n);   // the same with nothing at its ends: a tyre, a rim, a ring
void shell_rod(Shell *k, D3 a, D3 b, double r, size_t n);
void shell_tube(Shell *k, D3s line, double r, size_t n);  // a round bar along a line, its ends shut
void shell_tube_by(Shell *k, D3s line, Along r, size_t n);
/// An outline drawn (side, up) taken along a line, its up as near `up` as can be; `round`: it ends where it began.
void shell_swept(Shell *k, D3s line, D2s o, D3 up, bool round);
void shell_swept_by(Shell *k, D3s line, Outline o, D3 up, bool round);
void shell_block(Shell *k, Stand f, D3 lo, D3 hi, double c);              // between two corners of a frame, its edges cut by `c`
void shell_slab(Shell *k, Stand f, D2s o, double z0, double z1, double c);   // of any outline that bulges nowhere inward
void shell_plate(Shell *k, Stand f, D2s outer, Outlines holes, double t, double r);   // with holes through it, its rims rolled
void shell_stud(Shell *k, D3 at, D3 out, double r, size_t n);             // what holds a sheet: `n` 6 for a bolt, more for a rivet
Mesh shell_mesh(Mem *mem, const Shell *k);
