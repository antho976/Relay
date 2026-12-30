// What the files of this part share among themselves.
#pragma once
#include <stdlib.h>
#include "cloth/cut.h"
#include "tex/vec.h"

// Of solid.h, whose other names clash with recipe.h's.
const char *solid_real(Mem *mem, double x);
double solid_random(const char *asset, uint32_t index, uint32_t which);
#define TAU 6.28318530717958647692528676655900577
#define HALF_PI 1.57079632679489661923132169163975144
#define MOST 1.7976931348623157e308
#define NOT_ONE UINT32_MAX
#define TOO_DEEP 0.002                                // cloth further than this inside what it lies on is a fault, metres
/// Why something cannot be, as printf writes it.
#define cloth_why(m, ...) rig_words(m, __VA_ARGS__)

static inline D3 dunit(D3 a) { double l = dlen(a); return l > 1e-15 ? dmul(a, 1. / l) : d3(0., 0., 0.); }
static inline D2 d2(double x, double y) { return (D2){{x, y}}; }
static inline double apart2(D2 a, D2 b) { double x = a.c[0] - b.c[0], y = a.c[1] - b.c[1]; return sqrt(x * x + y * y); }
static inline double hypot2(D2 a, D2 b) { return hypot(a.c[0] - b.c[0], a.c[1] - b.c[1]); }
static inline double signum(double x) { return x != x ? x : copysign(1., x); }
static inline uint32_t low_of(uint32_t a, uint32_t b) { return a < b ? a : b; }
static inline uint32_t high_of(uint32_t a, uint32_t b) { return a > b ? a : b; }
/// `total_cmp` of two doubles: below 0, 0, above.
static inline int64_t rank64(double x) { int64_t b; memcpy(&b, &x, 8); return b ^ (int64_t)((uint64_t)(b >> 63) >> 1); }
static inline int order64(double a, double b) { int64_t x = rank64(a), y = rank64(b); return (x > y) - (x < y); }
static inline double eased(double x) { x = within(x, 0., 1.); return x * x * (3. - 2. * x); }

/// Two numbers as one key, whichever comes first, and a table of such keys, each with a number: UINT32_MAX where there is none yet.
typedef struct { uint64_t key; uint32_t v; uint32_t used; } BookSlot;
LIST(BookSlot, BookSlots);
typedef struct { BookSlots slot; size_t n; Mem *mem; } Book;
static inline uint64_t side_key(uint32_t a, uint32_t b) { return (uint64_t)low_of(a, b) << 32 | high_of(a, b); }
static inline uint64_t way_key(uint32_t a, uint32_t b) { return (uint64_t)a << 32 | b; }
static inline size_t book_find(const BookSlots *s, uint64_t key) {
    size_t mask = s->n - 1, h = (size_t)((key * 0x9E3779B97F4A7C15u) >> 20) & mask;
    while (AT(*s, h).used && AT(*s, h).key != key) h = (h + 1) & mask;
    return h;
}
static inline void book_room(Book *b, size_t slots) {
    BookSlots to = {0};
    SIZED(b->mem, to, slots);
    memset(to.p, 0, slots * sizeof *to.p);
    for (size_t i = 0; i < b->slot.n; i++) if (AT(b->slot, i).used) AT(to, book_find(&to, AT(b->slot, i).key)) = AT(b->slot, i);
    b->slot = to;
}
/// A table with room for about so many.
static inline Book book_of(Mem *m, size_t about) {
    Book b = {.mem = m};
    size_t n = 16;
    while (n < about * 2) n *= 2;
    book_room(&b, n);
    return b;
}
/// The place of a key's number, to be read and set: UINT32_MAX when it is new. Good until the next is asked for.
static inline uint32_t *book_at(Book *b, uint64_t key) {
    size_t h = book_find(&b->slot, key);
    if (!AT(b->slot, h).used) {
        if ((b->n + 1) * 2 > b->slot.n) { book_room(b, b->slot.n * 2); h = book_find(&b->slot, key); }
        AT(b->slot, h) = (BookSlot){key, UINT32_MAX, 1};
        b->n++;
    }
    return &AT(b->slot, h).v;
}
/// The number of a key, or UINT32_MAX.
static inline uint32_t book_has(const Book *b, uint64_t key) { size_t h = book_find(&b->slot, key); return AT(b->slot, h).used ? AT(b->slot, h).v : UINT32_MAX; }

#define COPY_OF(m, list) ({ __auto_type c_ = (list); __typeof__(c_) o_ = {0}; SIZED(m, o_, c_.n); copy(o_.p, c_.p, c_.n * sizeof *c_.p); o_; })
#define APPEND(m, to, list) do { __auto_type a_ = (list); for (size_t j_ = 0; j_ < a_.n; j_++) PUSH(m, to, AT(a_, j_)); } while (0)
#define ZEROED(m, list, want) do { SIZED(m, list, want); memset((list).p, 0, (list).n * sizeof *(list).p); } while (0)
#define ONE(m, T) ({ size_t c1_ = 0; (T *)mem_grow(m, NULL, &c1_, 1, sizeof(T)); })
#define TURNED(list) do { __auto_type t_ = &(list); for (size_t a_ = 0, b_ = t_->n; a_ + 1 < b_; a_++) { b_--; __auto_type x_ = t_->p[a_]; t_->p[a_] = t_->p[b_]; t_->p[b_] = x_; } } while (0)

static inline D3 dleast(D3 a, D3 b) { return d3(least(a.c[0], b.c[0]), least(a.c[1], b.c[1]), least(a.c[2], b.c[2])); }
static inline D3 dmost(D3 a, D3 b) { return d3(most(a.c[0], b.c[0]), most(a.c[1], b.c[1]), most(a.c[2], b.c[2])); }
static inline void add_line(Mem *m, ClothPattern *p, const char *name, Ids v, bool closed) { PUSH(m, p->lines, (ClothLine){name, v, closed}); }
/// Each side of the triangles, in the order they are met, and the triangles at it: `faces` from `from[e]` up to `from[e + 1]`.
typedef struct { Edges ends; Ids from, faces; } SideList;
SideList cloth_sides_of(Mem *m, Tris tris);

// ---- shell.c: a mesh being cut to a garment's shape
LIST(const char *, RimNames);
typedef struct { const char *name; D3 at, way, past; } CutRing;                 // past: for a shoulder, the elbow
LIST(CutRing, CutRings);
/// `rim`: the edge each point is on, NULL for none. `tails`: how much higher its hem is at the sides than before and behind. `torn`: how
/// ragged its lower edges are, and `seed` which rags of the many it might have.
typedef struct { D3s at; Tris tris; RimNames rim; double tails, torn; uint32_t seed; unsigned threads; } Shell;
extern const char cloth_SHOULDER[], cloth_NECK[];                            // cuts that are still to find their best way
static inline bool named(const char *a, const char *b) { return a == b || (a && b && !strcmp(a, b)); }
static inline D3 garb_centre(const Shell *s, size_t t) {
    Tri v = AT(s->tris, t);
    return dmul(dadd(dadd(dadd(d3(0., 0., 0.), AT(s->at, v.v[0])), AT(s->at, v.v[1])), AT(s->at, v.v[2])), 1. / 3.);
}
static inline D3 middle_of(D3s p) { D3 s = d3(0., 0., 0.); for (size_t i = 0; i < p.n; i++) s = dadd(s, AT(p, i)); return dmul(s, 1. / (double)p.n); }
Shell garb_copy(Mem *m, const Shell *s);
void garb_relax(Mem *m, Shell *s, const ClothWall *wall, double off, size_t times, const Ids *piece, const ClothGaps *gaps);
Why garb_past(Mem *m, Shell *s, const CutRing *c, Ids *piece, Flags *past, Flags *on);
Why garb_neck(Mem *m, const Shell *s, const CutRing *c, double up, ClothWall *wall, double broad, double ease, CutRing *out);
Why garb_shoulder(Mem *m, const Shell *s, const CutRing *c, D3 elbow, CutRing *out);
Why garb_cut(Mem *m, Shell *s, const CutRing *c);
void garb_largest(Mem *m, Shell *s);
void garb_compact(Mem *m, Shell *s);
void garb_split(Mem *m, Shell *s, Reals of, Ids *piece, int64_t only);      // only: below 0 for everywhere
bool garb_bare(const Shell *s, double broad, double out[2]);
typedef struct { double lo; Reals y; } SideSeam;
SideSeam garb_side(Mem *m, const Shell *s, Ids piece, uint32_t one, const double *bare);
double garb_side_at(const SideSeam *s, double z);
void garb_tidy(Mem *m, Shell *s, Ids *piece, double least_);
void garb_open(Mem *m, Shell *s, D3 middle, double wide_, Ids piece, const uint32_t of[2]);
ClothLines cloth_borders(Mem *m, Tris tris, RimNames rim);
/// The outermost surface where `far` goes above zero (see wear.rs): `shut` may be NULL.
typedef struct {
    void *of;
    /// `clear`: how far off the wall is at the least, as known from the place before; and as it is from here on.
    double (*far)(void *of, size_t row, D3 p, double *clear);
    bool (*shut)(void *of, D3 a, D3 b);
    double (*then)(void *of, D3 p, double d);
} OuterAsk;
typedef struct { uint32_t v[4]; } Quad4;
LIST(Quad4, Quad4s);
Why cloth_outer(Mem *m, D3 lo, D3 hi, double step, bool cut, const OuterAsk *ask, unsigned threads, D3s *at, Quad4s *quads);

// ---- taut.c
/// Drawn tight over `wall`, `off` it: `much` of the way at each point, 0 not at all. Its edges stay where they are.
void cloth_taut(Mem *m, Shell *s, const ClothWall *wall, double off, size_t times, Reals much, const ClothGaps *gaps);
void cloth_even_out(Mem *m, Shell *s, Ids piece, int times);
void cloth_lifted(Shell *s, const ClothWall *wall, double least);
/// Cloth bunched up along a line of two or three places, metres of it `from` to `to`, `more` metres of it to spare there. `wide`: how far from the line
/// it is still that; `past`: how far past its end the rest of the garment goes on with it; `open`: it ends there; `loose`: of a garment that hangs, whose folds are wider. What `measured` finds: how far off its line it
/// is (`r`), how far apart its folds are and how high.
typedef struct { D3 line[3]; int many; double from, to, more, wide, past; bool open, sleeve, loose; uint32_t seed; double r, apart, high; } GatherAt;
LIST(GatherAt, Gathers);
void cloth_gather_fine(Mem *m, Shell *s, Ids *piece, Gathers *all, Flags *sleeve);       // sleeve: which points are a sleeve's, and grows with them
D3s cloth_gather_long(Mem *m, const Shell *s, const Gathers *all, Flags sleeve);
void cloth_gather_fold(Mem *m, Shell *s, const Gathers *all, Flags sleeve, Flags *loose);

// ---- flat.c
Flat3s garb_lay(Mem *m, const Shell *s, Ids of, const D3 *roll, D2 from);
void cloth_drawn_onto(Flat3s laid, D2s drawn);

/// A number of 0 to 1 by three others: src/groom/mod.rs's `luck`.
static inline float luck(uint32_t seed, uint32_t i, uint32_t k) {
    uint32_t h = seed * 0x9e3779b1u ^ i * 0x85ebca77u ^ k * 0xc2b2ae3du;
    h = (h ^ (h >> 15)) * 0x2c1b3c6du;
    h = (h ^ (h >> 12)) * 0x297a2d39u;
    return (float)(h ^ (h >> 15)) / 4294967296.f;
}

// ---- worn.c, vee.c and what they share
static inline int by_id_(const void *a, const void *b) { uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b; return (x > y) - (x < y); }
/// Numbers in order, each once.
static inline void id_set(Ids *l) {
    if (l->n < 2) return;
    qsort(l->p, l->n, sizeof *l->p, by_id_);
    size_t n = 1;
    for (size_t i = 1; i < l->n; i++) if (AT(*l, i) != AT(*l, n - 1)) { AT(*l, n) = AT(*l, i); n++; }
    l->n = n;
}
static inline double rem_of(double x, double by) { double r = fmod(x, by); return r < 0. ? r + fabs(by) : r; }
static inline bool cloth_known(Text kind) { return recipe_is(kind, "apron") || recipe_is(kind, "shawl") || recipe_is(kind, "neckcloth") || recipe_is(kind, "neckerchief"); }
/// The body as what is tied round it sees it: its bones, and the points of all there is on it but the arms. `k`: against a person of 1.75.
typedef struct { D3 neck, hips, leg[3]; D3s trunk, all; double k; } WornOn;
Why cloth_seen(Mem *m, const Figure *f, WornOn *out);
/// A loop round a body, gone along from its front: how far round, to the wearer's left, and off it by `off`.
typedef struct { D2s at; Reals far; double long_; } WornRound;
bool cloth_ring(Mem *m, D2s l, double x, double off, WornRound *out);
D2 cloth_ring_at(const WornRound *r, double s, D2 *way);
D2s cloth_seen_round(Mem *m, const WornOn *s, double z, double high);
static inline double cloth_waist(const WornOn *s) { return s->hips.c[2] + 0.085 * s->k; }
static inline double cloth_middle(const WornOn *s) { return (s->neck.c[0] + s->hips.c[0]) / 2.; }
static inline V3 thin3(D3 a) { return v3((float)a.c[0], (float)a.c[1], (float)a.c[2]); }
/// How low and how high a coat's lapels go between two heights: src/cloth/trim/lapel.rs's `ends`.
static inline float lapel_ends(float lo, float hi) { return hi - leastf(hi - lo, 0.62f) * 0.48f; }

// ---- lay.c's, for tuck.c
enum { FAIR = 8 };                                           // how often creases are faired out
ClothRule cloth_rules_of(const RClothFall *f, ClothWalls walls, unsigned threads);
Why cloth_falls(Mem *m, const ClothFalls *o, ClothSewn *b, const ClothRule *r, size_t every, ClothRings *way, ClothFell *fell);
