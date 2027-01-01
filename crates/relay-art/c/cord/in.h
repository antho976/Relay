// What the files of cord/ share. Lengths in metres; forces as shares of the pull that draws the lines tight, which is 1.
#pragma once
#include "cord/cord.h"
#include <float.h>

static inline D3 dunit(D3 a) { const double l = dlen(a); return l > 1e-30 ? dmul(a, 1. / l) : d3(0., 0., 0.); }
static inline V3 narrow(D3 a) { return v3((float)a.c[0], (float)a.c[1], (float)a.c[2]); }
static inline D3 dlerp(D3 a, D3 b, double t) { return dadd(a, dmul(dsub(b, a), t)); }
static inline D3 dbeside(D3 a, D3 way) { return dsub(a, dmul(way, ddot(a, way))); }     // what of a goes across a way one long
static inline D3 any_side(D3 t) { return dunit(dcross(t, fabs(t.c[2]) < .8 ? d3(0., 0., 1.) : d3(1., 0., 0.))); }

// ---- things.c
typedef struct { Bvh tree; Winding in; bool solid; Box3 box; uint32_t thing; } CordPiece;
LIST(CordPiece, CordPieces);
typedef struct { CordPieces all; } CordWorld;
CordWorld cord_world(Mem *m, const CordThings *on, Box3 about, unsigned threads);
/// How far `p` is from a piece, below 0 within it, and the way out there; false: farther than `reach`. `outside`: it is known to be.
bool cord_off(const CordPiece *w, D3 p, double reach, bool outside, double *off, D3 *out, D3 *at, uint32_t *tri);

// ---- the lines in the midst of it
enum { CORD_PLANES = 4, CORD_PAIRS = 10 };
/// Whether it presses there, by the last step's sums: what does is held to it until it would pull, what does not is let alone, so that nothing goes to and fro.
typedef enum { CORD_NEW = 0, CORD_LEANS, CORD_FREE } CordLeans;
typedef struct { D3 n, q; double off; uint32_t piece, tri; CordLeans leans; } CordPlane;         // it is to stay out of this one
/// What one place across a line is near to: meshes as planes, and how far all else of them is at least.
typedef struct { CordPlane p[CORD_PLANES]; uint32_t n; double clear, moved; D3 was; bool known; } CordTouch;
typedef struct { uint32_t a, b; double u, k, l, d; D3 n; CordLeans leans; } CordPair;                             // place a's sample l across, turn from b to b + 1 at u and k across
LIST(CordTouch, CordTouches);
LIST(CordPair, CordPairs);
typedef struct { uint32_t from, to, across, dim; bool closed; double r, wide, half; size_t var; } CordLay;      // nodes from..to; half: how far from its middle the last sample lies
LIST(CordLay, CordLays);
typedef struct {
    Mem *m;                                       // for what stays as long as a stage
    const CordWorld *w;
    const CordHow *how;
    CordLays lay;
    Ids of;                                       // of each node its line
    D3s at, dir;                                  // dir: across a strap
    Flags still;                                  // does not move
    Flags pin;
    Reals span, arc, need, apart, held, may;      // span: how long the piece after it is to be; need: how far out of meshes it is to lie; apart: from other turns; held: how hard it presses; may: how far it may go now
    D3s anchor, off_;                             // where it holds on, off_: the way out of what it lies on
    Flags anchored;
    Edges slides;                                 // sideways and along: 0 it holds, 1 it slides that way, 2 the other
    Ids first;                                    // of each node its first sample
    CordTouches touch;
    CordPairs pairs;                              // room for CORD_PAIRS a sample
    Ids many;                                     // how many of them a sample has
    CordPairs before; Ids many_before;            // as they were a step ago
    Reals close;                                  // how near the nearest other turn is, from middle to middle
    double reach;                                 // how far past touching other turns are looked for
} CordSim;
static inline uint32_t cord_next(const CordLay *l, uint32_t i) { return i + 1 < l->to ? i + 1 : l->closed ? l->from : UINT32_MAX; }
static inline uint32_t cord_last(const CordLay *l, uint32_t i) { return i > l->from ? i - 1 : l->closed ? l->to - 1 : UINT32_MAX; }
static inline double cord_across(const CordLay *l, uint32_t k) { return l->across < 2 ? 0. : l->half * (2. * k / (l->across - 1) - 1.); }
/// Every other turn near each sample, and how near the nearest is. near.c
void cord_near(CordSim *s);

// ---- band.c: J'J of a few kinds over nodes of 3 or 6 numbers, solved by conjugate gradients behind each line's own band
typedef struct { uint32_t a[2], b[4]; double ca[2], cb[4], k; D3 n; } CordTie;       // places of numbers, their shares, and the way they are held along: a's against b's; UINT32_MAX: none
LIST(CordTie, CordTies);
typedef struct { size_t from, n, wide; double *all, *cut; } CordBand;
LIST(CordBand, CordBands);
typedef struct { Mem *m; size_t n; CordBands band; Ids of; Flags held; Reals g, all, cut; CordTies ties; } CordSums;
CordSums cord_sums(Mem *m, const CordLays *l);
void cord_sums_clear(CordSums *s);
void cord_even(CordSums *s, size_t a, size_t b, double k);               // k times one, between the three numbers at a and those at b
void cord_along(CordSums *s, size_t a, size_t b, double k, D3 n);        // k n n'
void cord_row(CordSums *s, const size_t *at, const D3 *u, size_t n, double is, double k);      // k/2 (is + the sum of u . x)^2, over n places of three numbers; gradient too
void cord_solve(CordSums *s, Mem *m, unsigned threads, Reals *x);        // H x = -g

// ---- pull.c
CordSim cord_sim(Mem *m, const CordWorld *w, const CordHow *how, const CordLines *as, D3s at, D3s dir, Flags pin, Ids first);
void cord_arcs(CordSim *s);
void cord_out_of_pins(CordSim *s);
/// Draws them tight, or lets them hang where not still; so many steps at most. False: nobody waits any more.
bool cord_pull(CordSim *s, bool hang, size_t steps, double near_enough);
