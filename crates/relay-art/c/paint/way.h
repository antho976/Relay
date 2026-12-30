// src/tex/way.rs in C: lines of a recipe laid on a model's surface: a seam, an inlay, a band of ornament.
#pragma once
#include "paint/bake.h"

/// The nearest of the surface to a place; or, `out`, what is met from there on the way `dir`; or, `seen`, what a lens at `at` shows first that way, under
/// the pixel `px` of its picture: `dir` is one long along the lens's axis, so that a place between two pixels is straight between their ways.
typedef struct { bool out, seen; D3 at, dir; D2 px; } On;
LIST(On, Strand);
LIST(Strand, Strands);
/// One line or several, each by itself: what `line` of an F_LINE or F_STITCH is, and known by what it says, not by where it is.
typedef struct { Strands of; } PaintWay;
bool way_same(const PaintWay *a, const PaintWay *b);

typedef struct { V3 a, b, n; float from, along; uint32_t strand; } Seg;
LIST(Seg, Segs);
/// A line on the surface. `lost`: how much of it found nothing to lie on. `inside`: it runs through a thin thing, now on one side, now on the other.
/// Of what a photograph shows: `blind` of `looks` pixels of it show nothing of the model (the first of them `off`), and at `leaps` places it goes from one thing to
/// another that lies far behind (the first `leap`), where the line is broken.
/// `runs`: up to eight of its lengths one after another, with a ball round them all; and `lots`, of each the same numbers side by side: where each length begins,
/// how it goes, how it stands out, and how long it is, squared. Where there are fewer the last stands for the rest, which counts for nothing.
typedef struct { V3 mid; float r; uint32_t from, many; } WayRun;
LIST(WayRun, WayRuns);
typedef struct { float a[3][8], e[3][8], n[3][8], by[8]; } WayLot;
LIST(WayLot, WayLots);
typedef struct { const PaintWay *way; Segs segs; float lost; bool inside; uint32_t looks, blind, leaps; D2 off, leap; WayRuns runs; WayLots lots; } Laid;
LIST(Laid, Laids);
/// On all there is; `own`: the part of it that wears the line, NULL for all.
Laid way_laid(Mem *m, const PaintWay *way, const Bvh *all, const Bvh *own);
/// What a lens at `eye` shows first the way `dir`. False: nothing.
bool way_seen(const Bvh *tree, D3 eye, D3 dir, V3 *on, V3 *out);
/// Where the way out from a place inside, or on the axle of a hollow thing, leaves it, and how the surface faces there. False: it meets nothing.
bool way_leaves(const Bvh *tree, D3 at, D3 dir, V3 *on, V3 *n);
/// Metres from its start to its end.
static inline float way_long(const Laid *l) { return l->segs.n ? l->segs.p[l->segs.n - 1].from + l->segs.p[l->segs.n - 1].along : 0.f; }
/// Off it, along it, and its side, at each place of a batch.
void way_at(const Laid *l, const Batch *b, Offs out);
void way_at_plain(const Laid *l, const Batch *b, Offs out);          // the same by looking at each length by itself: for a test

/// The nearest of the surface to a point, and the ways across, up and out there. `dir`: which way it is looked at, NULL for the
/// surface's own. False: there is none.
bool way_stands(const Bvh *tree, D3 at, D3 up, const D3 *dir, V3 *on, V3 ways[3]);
