// The cloth solver: threads and bends in many small steps, what cloth touches once in a few of them (PLAN.md, "Cloth").
#pragma once
#include "base/vec.h"

typedef struct { uint32_t v[2]; double rest, k; } Tie;
typedef struct { uint32_t v[4]; double w[4], k, crease; } Bend;       // crease: bent further than that it gives like a pressed edge; 0: never
typedef struct { uint32_t p, held; double far; } Tether;

/// The nearest place of wall `wall` to `p`, no further than `far`: how far (below zero inside), where, and the way out.
/// Asked from several threads at once.
typedef bool (*Look)(void *of, size_t wall, const D3 *p, float far, double *d, D3 *at, D3 *way);

/// Which three patches of a cloth a point is of, and how much of each.
typedef struct { uint32_t v[3]; double w[3]; } ClothShare;
/// A held point that is led to a place while the cloth falls, round what is in its way.
typedef struct { uint32_t p; D3 to; } ClothLed;
/// A tie that closes round what is in it: `p` is drawn in to within `to` of the line through `at` along `way`, from `from` of it where that is further.
typedef struct { uint32_t p; D3 at, way; double from, to; } ClothBound;
typedef struct {
    size_t n; D3 *at;                      // in and out
    size_t n_tris; const Tri *tris;
    size_t n_ties; const Tie *ties;
    size_t n_bends; const Bend *bends;
    const double *mass; const uint8_t *held;
    size_t n_seams; const Edge *seams;
    size_t n_tethers; const Tether *tethers;
    size_t n_pull; const D3 *pull;
    size_t n_press; const double *press;   // how hard each point is pushed along the way its cloth faces, N a square metre; none: not at all
    size_t n_hold; const double *hold; const D3 *home;      // how hard each point is drawn back to its home, N a metre; none: not at all
    size_t patches; const ClothShare *of; const double *keep;      // the same of each patch as a whole, so that it stays where it was and may fold: N a metre by point; as many as `home`
    double step, air; bool blown;
    size_t n_set; const double *set; const D3 *laid;       // what share of the bends it has in `laid` were pressed into it, by point; none: it was flat
    size_t n_led; const ClothLed *led;
    size_t n_bound; const ClothBound *bound;
    size_t n_post, n_post_tris; const D3 *post; const Tri *post_tris;     // thin things that stand still, poles and ropes: no side and no face of the cloth goes through any of theirs
} ClothBody;

typedef struct {
    void *of;
    Look look;
    bool (*go_on)(void *of);                          // false: whoever asked no longer waits
    void (*mark)(void *of, const D3 *at, size_t n);    // where it is, every so often
    size_t walls, every;
    double floor, gap, least, apart, friction, gravity;
    D3 wind;
    double air, time, from, rate, easy;
    uint32_t threads;
    bool floored;
    double rub;                                       // how much its threads rub against each other, times a garment's; 0: 1
    double torn;                                      // a thread so many times as long as its rest is torn; 0: 4
    double grip; size_t firm;                         // how the walls from the `firm`-th on and the posts rub; 0: as all does, `friction`
    double led;                                       // in how many seconds what is led is there
    double bound;                                     // and in how many a tie is closed; 0: it is from the first
} ClothRules;

enum { FELL = 0, BURST = 1, TORN = 2, STOPPED = 3, NOT_CLOTH = 4 };
/// `away`: how far from its place what was led still is, the furthest, and which point that is; `own`: it is the cloth itself that lies in its way.
typedef struct { uint32_t what, point, late; double seconds, t, by, away; double speed[2]; D3 where; size_t steps; bool own; } ClothFell;

ClothFell cloth_fall(const ClothBody *b, const ClothRules *r);

// ---- pull.c: threads and bends, eight at a time
typedef struct ClothPull ClothPull;
/// `w`: one over each point's mass. `turns` steps of `dt` are one call of cloth_pulled.
ClothPull *cloth_pull_new(Mem *m, const ClothBody *b, Reals w, D3s pull, double gravity, double dt, size_t turns, unsigned threads);
void cloth_pulled(ClothPull *o, D3s x, D3s v, double slow, double fastest);

// ---- apart.c: cloth that cannot go through itself
typedef struct Apart Apart;
Apart *apart_new(Mem *m, size_t n, Tris tris, Edges seams, double apart, double step, unsigned threads);
/// From face `first` on they stand still, are never looked at against each other, and are kept `off` from the rest, with so much rub.
void apart_posts(Apart *a, size_t first, double off, double rub);
bool apart_start(Apart *a, D3s x);     // false: it lies too far apart to be looked at
void apart_push(Apart *a, D3s was, D3s x, Reals w, double rub);
void apart_stop(Apart *a, D3s was, D3s x);
/// Whether the cloth itself, and no post, held `v` back by more than half in the last apart_stop.
bool apart_held(const Apart *a, uint32_t v);
void cloth_weights(D3 p, D3 a, D3 b, D3 c, double out[3]);
/// Takes the cloth from `x`, which is changed, as far towards `to` as it goes without going through itself, in `times` steps at the most.
void apart_go(Apart *a, D3s x, D3s to, size_t times);
/// Smooths a cloth where it goes through itself. How often it does so then; if that is no less, it is left as it was. `held`: may be empty.
size_t apart_flat(Apart *a, D3s x, Flags held);
/// An edge that goes through a face it has no point of, and how far along the edge.
typedef struct { uint32_t edge, tri; double s; } Pierced;
LIST(Pierced, Pierceds);
Pierceds apart_through(Mem *m, Apart *a, D3s x);      // every one; the list lies in `m`
Edges apart_edges(const Apart *a);                    // each edge once, as it was first met
bool cloth_pierces(D3 p, D3 q, D3 a, D3 b, D3 c, double *s);
