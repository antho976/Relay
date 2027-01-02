// What the files of this part share: the sweep over whole numbers that cuts and joins rings of points (clipper2-rust's engine), always by
// the rule that inside is where the loops go round more than nought times. It is one `Clip`, made, used once and thrown away with its memory.
#pragma once
#include <float.h>
#include <setjmp.h>
#include "base/vec.h"

#define NONE UINT32_MAX
#define FAR ((int64_t)(INT64_MAX >> 2))          // the farthest a coordinate may be

typedef struct { int64_t x, y; } Pt;
typedef struct { Pt lo, hi; } Rim;               // the box about a ring
typedef struct { int64_t a, b; uint32_t v; } Rank;
LIST(Pt, Pts);
LIST(Rank, Ranks);
/// Loops one after another in one list: ring i is from `end` of the one before it to its own.
typedef struct { Pts at; Ids end; } Loops;

typedef struct { Pt at; uint32_t next, prev; uint8_t is; } Corner;                    // of what goes in
enum { TOP = 4, LOW = 8 };                                                            // `is`: a bound ends here, two begin here
typedef struct { uint32_t at; bool cut; } Low;                                        // `cut`: of what is taken away
enum { ALONE, ON_LEFT, ON_RIGHT };
/// An edge the sweep line is on; the ones to its right are in `Clip.right`, apart, for they are run along at every step.
typedef struct {
    int64_t x;
    double dx;
    Pt bot, top;
    uint32_t at_top, left;
    uint32_t ring, end, low;                     // the ring it draws, the corner it goes to, the corner its bound began at
    int32_t way, own, other;                     // 1 up or -1 down; how often its own kind goes round here, and the other kind
    bool is_left, cut;
    uint8_t joined;
} Act;
typedef struct { Pt at; uint32_t next, prev, ring; bool horz; } Out;                  // a point of what comes out, in a loop
typedef struct { Pts a, b; Ids start, of; int64_t from, high; } Bands;                // a large ring's edges, and which of them come into each of equal bands of height
typedef struct {
    uint32_t owner, front, back, pts, asked, node;
    Ids splits;
    bool has_splits, twist, waits, node_hole, sweep_ring, sweep_outer, as_sweep, joined, gone;
    Rim rim;
    uint32_t from, n;                            // its points in `Clip.drawn`, once its rim is known
    Bands *bands;
} Ring;
typedef struct { Pt at; uint32_t a, b; } Cross;
LIST(uint64_t, Marks64);
typedef struct { Marks64 bits, some, key; Ids at; size_t n, mask; } Nexts;       // of many crossings, which are of two beside each other (sweep.c)
typedef struct { uint32_t l, r; bool ltr; } Level;                                    // a level stretch of a ring
typedef struct { size_t lo, hi; int64_t most; uint32_t first; } Window;               // edges out of order at the top of a step
typedef struct { uint32_t up, first, last, next, ring; } Node;          // of the tree of rings; 0 is the root
typedef struct { int64_t lo, hi; bool small; } Belt;
typedef struct { uint32_t list_of, next, of; bool empty; } Search;
typedef struct { uint32_t ring, step, sweep_owner, chain_end; bool chain; } Seating;
typedef struct Input Input;                      // tidy.c: the edges that went in, by their lines and heights
LIST(Corner, Corners);
LIST(Low, Lows);
LIST(Act, Acts);
LIST(Out, Outs);
LIST(Ring, RingList);
LIST(Cross, Crosses);
LIST(Level, Levels);
LIST(Window, Windows);
LIST(Node, Nodes);
LIST(Belt, Belts);
LIST(Search, Searches);
LIST(Seating, Seatings);
LIST(int64_t, Heap);

typedef struct {
    Mem *mem;
    jmp_buf fell;
    bool minus, tree, keeps;                     // cut away, not joined; a tree is wanted; points in a line stay
    Corners corner; Lows low; size_t low_at;
    Acts act; Ids right, spare; uint32_t first;  // the sweep line from its left end
    Ids level;                                   // level edges still to be done
    Outs out; RingList ring;
    Heap ys; int64_t last_y; bool has_last, broken;
    int64_t bot_y;
    Crosses cross, cross2; Nexts nexts;
    Ids order; Windows window; bool sorted; uint32_t tops;
    Levels seg, seg2; Edges join;
    Ranks rank, rank2;
    Pts drawn, clean1, clean2;
    Nodes node; Belts belt; Searches search; Seatings placing;
    Edges near;
    Input *input;
} Clip;

/// A place that is not in a list ends this one sweep, as it would stop the Rust, and not the program: its answer is none.
_Noreturn void flat_fell(Clip *c);
#define OF(list, i) (*({ __auto_type l_ = &(list); size_t i_ = (size_t)(i); if (__builtin_expect(i_ >= l_->n, 0)) flat_fell(c); &l_->p[i_]; }))
#define A(i) OF(c->act, i)
#define O(i) OF(c->out, i)
#define R(i) OF(c->ring, i)
#define V(i) OF(c->corner, i)

// ---- sweep.c
void flat_put(Clip *c, const Loops *of, bool cut);
/// All of it: the rings that come of it in `out`, or as the tree `node` with their points in `drawn`. False: it fell or could not be done.
bool flat_run(Clip *c, Loops *out);
void flat_sort(Clip *c, Ranks *of);              // by a, then b; like ones stay in their order
uint32_t flat_ring(Clip *c);
uint32_t flat_point(Clip *c, Pt at, uint32_t ring);
uint32_t flat_real(Clip *c, uint32_t ring);      // it, or the first of its owners that has points; NONE
bool flat_meet(Pt a, Pt b, Pt c, Pt d, Pt *at);
// ---- nest.c
int flat_inside(const Pt *p, size_t n, Pt at);   // 1 inside, -1 outside, 0 on it
int flat_inside_ring(Clip *c, Pt at, uint32_t op);
/// `b`'s edges put in bands; `a` is left empty where that is no help, and each point is to be held against every edge.
void flat_banded(Mem *mem, Bands *b);
int flat_in_bands(const Bands *b, Pt at);
bool flat_in_ring(Clip *c, uint32_t op, uint32_t about);    // is the first in the second?
bool flat_rim(Clip *c, uint32_t ring);
void flat_placed(Clip *c, uint32_t ring);
/// The ring through `op` as points, none twice in a row. False: it is of less than three.
bool flat_drawn(Clip *c, uint32_t op, Pts *to);
// ---- tidy.c
void flat_tidy(Clip *c, uint32_t ring);          // points in a line, loops that cross themselves, specks
bool flat_speck(Clip *c, uint32_t op);           // three points, two of them nearly one
// ---- grow.c
/// All of it on the grid: `by`, and `arc`, how far a round corner may be from round (0 for corners that are not).
void flat_grow(Mem *mem, const Loops *of, double by, bool round, double miter, double arc, Loops *out);

// ---- numbers: differences go round past the ends of 64 bits, as the Rust's do
static inline int64_t less64(int64_t a, int64_t b) { return (int64_t)((uint64_t)a - (uint64_t)b); }
static inline int64_t plus64(int64_t a, int64_t b) { return (int64_t)((uint64_t)a + (uint64_t)b); }
static inline double off(int64_t a, int64_t b) { return (double)less64(a, b); }
static inline int64_t plus_held(int64_t a, int64_t b) { int64_t s; return __builtin_add_overflow(a, b, &s) ? (b < 0 ? INT64_MIN : INT64_MAX) : s; }
static inline int64_t less_held(int64_t a, int64_t b) { int64_t s; return __builtin_sub_overflow(a, b, &s) ? (b > 0 ? INT64_MIN : INT64_MAX) : s; }
static inline int64_t lower64(int64_t a, int64_t b) { return a < b ? a : b; }
static inline int64_t upper64(int64_t a, int64_t b) { return a > b ? a : b; }
static inline int64_t held64(int64_t x, int64_t lo, int64_t hi) { return x < lo ? lo : x > hi ? hi : x; }
static inline uint64_t size64(int64_t x) { return x < 0 ? 0u - (uint64_t)x : (uint64_t)x; }
static inline double sqr(double x) { return x * x; }
static inline bool same(Pt a, Pt b) { return a.x == b.x && a.y == b.y; }
/// To the nearest whole number, a half to the even one.
static inline int64_t near_even(double x) { return fabs(x) < 9e18 ? (int64_t)llrint(x) : whole(x); }
/// The same, a half away from 0.
static inline int64_t near_away(double x) {
    if (!(fabs(x) < 4503599627370496.)) return whole(x);
    int64_t i = (int64_t)x;
    double rest = x - (double)i;
    return rest >= 0.5 ? i + 1 : rest <= -0.5 ? i - 1 : i;
}
/// Which way a, b, c turn: 1, 0 or -1, exactly. `bend_near`: for points whose differences are known to fit.
static inline int bend_near(Pt a, Pt b, Pt c) {
    __int128 p = (__int128)less64(b.x, a.x) * less64(c.y, b.y), q = (__int128)less64(b.y, a.y) * less64(c.x, b.x);
    return (p > q) - (p < q);
}
static inline int bend(Pt a, Pt b, Pt c) {
    int64_t k[4];
    if (!(__builtin_sub_overflow(b.x, a.x, &k[0]) || __builtin_sub_overflow(c.y, b.y, &k[1]) || __builtin_sub_overflow(b.y, a.y, &k[2]) || __builtin_sub_overflow(c.x, b.x, &k[3]))) {
        __int128 p = (__int128)k[0] * k[1], q = (__int128)k[2] * k[3];
        return (p > q) - (p < q);
    }
    unsigned __int128 w[4] = {(unsigned __int128)((__int128)b.x - a.x), (unsigned __int128)((__int128)c.y - b.y), (unsigned __int128)((__int128)b.y - a.y), (unsigned __int128)((__int128)c.x - b.x)};
    __int128 p = (__int128)(w[0] * w[1]), q = (__int128)(w[2] * w[3]);
    return (p > q) - (p < q);
}
static inline bool in_line(Pt a, Pt b, Pt c) { return !bend_near(a, b, c); }
static inline double far_from_line(Pt p, Pt u, Pt v) {      // squared
    double a = off(p.x, u.x), b = off(p.y, u.y), c = off(v.x, u.x), d = off(v.y, u.y);
    return c == 0. && d == 0. ? 0. : sqr(a * d - c * b) / (c * c + d * d);
}
static inline double apart2(Pt a, Pt b) { return sqr(off(a.x, b.x)) + sqr(off(a.y, b.y)); }
static inline bool rim_holds(const Rim *a, const Rim *b) { return b->lo.x >= a->lo.x && b->hi.x <= a->hi.x && b->lo.y >= a->lo.y && b->hi.y <= a->hi.y; }
static inline bool rim_none(const Rim *a) { return a->lo.x >= a->hi.x || a->lo.y >= a->hi.y; }
static inline Rim rim_of(const Pt *p, size_t n) {
    Rim r = {{INT64_MAX, INT64_MAX}, {INT64_MIN, INT64_MIN}};
    for (size_t i = 0; i < n; i++) {
        r.lo.x = lower64(r.lo.x, p[i].x); r.lo.y = lower64(r.lo.y, p[i].y);
        r.hi.x = upper64(r.hi.x, p[i].x); r.hi.y = upper64(r.hi.y, p[i].y);
    }
    return r;
}
static inline double paper2(D2 p, D2 u, D2 v) {              // the same on paper, off the grid
    double a = p.c[0] - u.c[0], b = p.c[1] - u.c[1], c = v.c[0] - u.c[0], d = v.c[1] - u.c[1];
    return c == 0. && d == 0. ? 0. : sqr(a * d - c * b) / (c * c + d * d);
}
static inline size_t ring_from(const Loops *r, size_t i) { return i ? AT(r->end, i - 1) : 0; }
