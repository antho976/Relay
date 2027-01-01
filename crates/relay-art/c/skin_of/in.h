// What the files of c/skin_of share.
#pragma once
#include "skin_of/skin_of.h"
#include "ask/look.h"
#include "base/sort.h"
#include "review/cut.h"
#include <float.h>
#include <stdio.h>

#define SAY(...) jot_fmt(m, __VA_ARGS__)
/// Which triangle of the stuff each pixel shows, PROBE_NONE for none; one that is laid again and again is all of the first.
typedef struct { size_t w, h; Ids own; } DyedGrid;
typedef struct { Mem *m; const DyedStuff *a; const ProbeFile *f; unsigned threads; Linear line; DyedSpots spots; DyedNumbers *n; ProbeFinds *out; DyedGrid grid; } Dyed;      // grid: the last one made, for the next picture is mostly as large
DyedGrid dyed_grid(Dyed *d, const Picture *p);
static inline Rgba dyed_px(const Picture *p, const DyedGrid *g, size_t x, size_t y) { return p->px[(y * p->high / g->h) * p->wide + x * p->wide / g->w]; }
static inline uint32_t dyed_chart(const DyedStuff *a, uint32_t own) { return own == PROBE_NONE ? PROBE_NONE : a->tiles || !a->chart ? 0 : a->chart[own]; }
static inline Tri3 dyed_tri(const ProbeFile *f, uint32_t t) { Tri3 o; for (size_t k = 0; k < 3; k++) o.p[k] = AT(f->at, AT(f->tris, t).v[k]); return o; }
static inline double dyed_area(const Tri3 *t) { return (double)len(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0]))) / 2.; }
/// How many metres of the surface a pixel of a picture `w` by `h` is, on the stuff's own triangle `i`; 0 where it has no place in it.
double dyed_metres(const DyedStuff *a, uint32_t i, size_t w, size_t h);
/// The place on the surface of a pixel's middle.
V3 dyed_at(const DyedStuff *a, const DyedGrid *g, size_t x, size_t y);
/// Found: `at` grouped by who calls; `faces` for pictures, only where the file is marked.
void dyed_tell(Dyed *d, const char *check, const char *message, const char *fix, ProbeSpots at, const char *unit, Tri3s faces);
const char *dyed_hex(Mem *m, V3 light);
const char *dyed_share(Mem *m, double x);                        // 0.4 %, 12 %

void dyed_colours(Dyed *d);          // colour.c
void dyed_relief(Dyed *d);           // relief.c
void dyed_edges(Dyed *d);            // edges.c: what lies beyond the pieces, and blur
void dyed_streaks(Dyed *d);         // streaks.c: grain as fine as a pixel, on pixels as long as they are wide
void dyed_again(Dyed *d);            // again.c

/// A stuff in numbers: its names, small, the first the one it is called by; whether it is metal; and all that is said of it.
typedef struct { const char *names; int metal; const char *says; } DyedReal;
/// The one that a name means, if it means one alone and no other: "Wood_Oak", not "gold cloth". NULL.
const DyedReal *dyed_named(const char *name);
/// Whether so much light, by colour, is what that metal gives back where it is bare: iron that is green, brown or dark is painted, rusty or burnt, and no metal there by right.
bool dyed_as_bare(const DyedReal *of, V3 light);
