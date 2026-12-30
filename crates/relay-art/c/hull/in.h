// What seen.c and made.c share: a picture's outline on a small raster, and the rule by which places are in the body.
#pragma once
#include "hull/hewn.h"

/// An outline on a raster `w` by `h`, of which one pixel is `by` of the picture's and the first begins at `from` there. `off`: pixels of the raster from the outline, above 0 within.
/// Of the two that tell the form also, along the line another's camera draws through a pixel (`way`): how far it is back and on to the outline's edges, and half of the widest run on that line. Of one alone `thick`: half of how thick it is there.
typedef struct { const RHewnView *of; size_t w, h; double by, from[2]; Floats off, back, on, widest, thick; Ids near; float most; } HewnPlate;
/// About `side` pixels along the longer side of the outline.
HewnPlate hewn_plate(Mem *m, const RHewnView *v, double side, unsigned threads);
/// The runs of `p` along the lines that `other`'s camera draws in it.
void hewn_runs(Mem *m, HewnPlate *p, const RHewnView *other, D3 mid, unsigned threads);
void hewn_thick(Mem *m, HewnPlate *p, unsigned threads);
/// Where a place is in a picture, in its pixels, and how many metres one is there.
double hewn_at(const RHewnView *v, D3 p, double at[2]);

/// `share`: how much of each picture's outline (0 to 1) not even all outlines together leave room for; `at`: where in it the most of that is.
typedef struct { double share[HEWN_MOST], at[HEWN_MOST][2]; } HewnLoose;
/// The body as numbers on a grid, `cell` apart, by plates about `side` pixels large. `loose` may be NULL.
Grid hewn_grid(Mem *m, const RHewn *h, double cell, double side, unsigned threads, HewnLoose *loose);
/// How much of a picture's outline the body's shadow in it covers, and `out`: how much of the shadow, in shares of the outline, lies outside of it. What is off by a pixel or so does not count.
double hewn_covers(Mem *m, const Grid *g, const RHewnView *v, double *out);
