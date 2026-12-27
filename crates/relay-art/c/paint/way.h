// src/tex/way.rs in C: lines of a recipe laid on a model's surface: a seam, an inlay, a band of ornament.
#pragma once
#include "paint/bake.h"

/// The nearest of the surface to a place; or, `out`, what is met from there on the way `dir`.
typedef struct { bool out; D3 at, dir; } On;
LIST(On, Strand);
LIST(Strand, Strands);
/// One line or several, each by itself: what `line` of an F_LINE or F_STITCH is, and known by what it says, not by where it is.
typedef struct { Strands of; } PaintWay;
bool way_same(const PaintWay *a, const PaintWay *b);

typedef struct { V3 a, b, n; float from, along; } Seg;
LIST(Seg, Segs);
/// A line on the surface. `lost`: how much of it found nothing to lie on. `inside`: it runs through a thin thing, now on one side, now on the other.
typedef struct { const PaintWay *way; Segs segs; float lost; bool inside; } Laid;
LIST(Laid, Laids);
/// On all there is; `own`: the part of it that wears the line, NULL for all.
Laid way_laid(Mem *m, const PaintWay *way, const Bvh *all, const Bvh *own);
/// Metres from its start to its end.
static inline float way_long(const Laid *l) { return l->segs.n ? l->segs.p[l->segs.n - 1].from + l->segs.p[l->segs.n - 1].along : 0.f; }
/// Off it, along it, and its side, at each place of a batch.
void way_at(const Laid *l, const Batch *b, Offs out);

/// The nearest of the surface to a point, and the ways across, up and out there. `dir`: which way it is looked at, NULL for the
/// surface's own. False: there is none.
bool way_stands(const Bvh *tree, D3 at, D3 up, const D3 *dir, V3 *on, V3 ways[3]);
