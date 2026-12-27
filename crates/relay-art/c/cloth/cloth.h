// The cloth solver of src/cloth/solve.rs, in C: the same steps in the same order, to the last bit.
#pragma once
#include <math.h>
#include "base/safe.h"

typedef struct { double c[3]; } V;
typedef struct { uint32_t v[3]; } Tri;
typedef struct { uint32_t v[2]; } Edge;
typedef struct { uint32_t v[2]; double rest, k; } Tie;
typedef struct { uint32_t v[4]; double w[4], k; } Bend;
typedef struct { uint32_t p, held; double far; } Tether;
LIST(V, Points);
LIST(Tri, Tris);
LIST(Edge, Edges);
LIST(double, Reals);
LIST(uint32_t, Ids);
LIST(uint8_t, Flags);

static inline V vec(double x, double y, double z) { return (V){{x, y, z}}; }
static inline V add(V a, V b) { return vec(a.c[0] + b.c[0], a.c[1] + b.c[1], a.c[2] + b.c[2]); }
static inline V sub(V a, V b) { return vec(a.c[0] - b.c[0], a.c[1] - b.c[1], a.c[2] - b.c[2]); }
static inline V mul(V a, double k) { return vec(a.c[0] * k, a.c[1] * k, a.c[2] * k); }
static inline double dot(V a, V b) { return a.c[0] * b.c[0] + a.c[1] * b.c[1] + a.c[2] * b.c[2]; }
static inline V cross(V a, V b) { return vec(a.c[1] * b.c[2] - a.c[2] * b.c[1], a.c[2] * b.c[0] - a.c[0] * b.c[2], a.c[0] * b.c[1] - a.c[1] * b.c[0]); }
static inline double len(V a) { return sqrt(dot(a, a)); }
static inline double least(double a, double b) { return b < a || a != a ? b : a; }
static inline double most(double a, double b) { return b > a || a != a ? b : a; }
static inline double within(double x, double lo, double hi) { return x < lo ? lo : x > hi ? hi : x; }

/// The nearest place of wall `wall` to `p`, no further than `far`: how far (below zero inside), where, and the way out.
/// Asked from several threads at once.
typedef bool (*Look)(void *of, size_t wall, const V *p, float far, double *d, V *at, V *way);

typedef struct {
    size_t n; V *at;                      // in and out
    size_t n_tris; const Tri *tris;
    size_t n_ties; Tie *ties;             // put in another order
    size_t n_bends; Bend *bends;          // the same
    const double *mass; const uint8_t *held;
    size_t n_seams; const Edge *seams;
    size_t n_tethers; const Tether *tethers;
    size_t n_pull; const V *pull;
    double step, air; bool blown;
} ClothBody;

typedef struct {
    void *of;
    Look look;
    bool (*go_on)(void *of);                          // false: whoever asked no longer waits
    void (*mark)(void *of, const V *at, size_t n);    // where it is, every so often
    size_t walls, every;
    double floor, gap, least, apart, friction, gravity;
    V wind;
    double air, time, from, rate, easy;
    uint32_t threads;
    bool floored;
} ClothRules;

enum { FELL = 0, BURST = 1, TORN = 2, STOPPED = 3, NOT_CLOTH = 4 };
typedef struct { uint32_t what; double seconds, t, by; double speed[2]; V where; size_t steps; } ClothFell;

ClothFell cloth_fall(const ClothBody *b, const ClothRules *r);

// ---- apart.c: cloth that cannot go through itself
typedef struct Apart Apart;
Apart *apart_new(Mem *m, size_t n, Tris tris, Edges seams, double apart, double step, unsigned threads);
bool apart_start(Apart *a, Points x);     // false: it lies too far apart to be looked at
void apart_push(Apart *a, Points was, Points x, Reals w, double rub);
void apart_stop(Apart *a, Points was, Points x);
void weights(V p, V a, V b, V c, double out[3]);
