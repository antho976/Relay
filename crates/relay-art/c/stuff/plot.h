// src/tex/grain/plot.rs in C: what a fine tile is drawn with, planes of one number a pixel that meet themselves at every edge.
// Heights and widths are true metres. One tile is one thread's; several are drawn side by side instead.
#pragma once
#include "tex/noise.h"

enum { PLOT = 512, PLOT_ALL = PLOT * PLOT };       // pixels a tile's side, and in all: every plane here is so long
#define MM 1e-3f

/// One tile as it is drawn: how high it stands in metres, and what is added to its tone and its roughness.
typedef struct { Mem *mem; float along, across; uint32_t seed; float *h, *tone, *rough; } Plot;
typedef float PlotCell[3];         // how far from a cell's middle, how far from its nearest edge, a number of its own

/// Short lines strewn evenly: pores, scratches, fibres. Metres; `lean`: across over along, 9 is any way at all; `bend`: how far
/// the middle is off the line between its ends, as a share of its length.
typedef struct { size_t n; float from, to, thin, thick, lean, bend; uint32_t salt; } Strokes;

Plot plot_new(Mem *m, float along, float across, uint32_t seed);
float *plot_plane(Mem *m);
static inline float plot_ease(float a, float b, float x) { float t = fwithin((x - a) / (b - a), 0.f, 1.f); return t * t * (3.f - 2.f * t); }
/// A round back: 1 in the middle, 0 at -1 and 1.
static inline float plot_dome(float x) { return sqrtf(at_least(1.f - x * x, 0.f)); }

/// Layered noise with features so many metres along and across, its spread one.
float *plot_cloud(const Plot *p, float along, float across, uint32_t octaves, float gain, float warp, uint32_t salt);
/// Cells grown together, about so large; `a` and `b` (or neither) times `by` move each place first, in cells.
PlotCell *plot_cells(const Plot *p, float along, float across, const float *a, const float *b, float by, uint32_t salt);
/// Each 1 along its middle and nothing at its sides and ends, some fainter; `likely`, or NULL: how likely one is there.
float *plot_strokes(const Plot *p, Strokes s, const float *likely);
/// Round holes with ragged rims, so large from and to, most of them small: 1 at their bottoms.
float *plot_pits(const Plot *p, size_t n, float from, float to, uint32_t salt);
/// Takes out of a plane all that is broader than `r` metres.
void plot_fine(const Plot *p, float *a, float r);

/// How threads lie over and under each other: warp threads run along the tile, wefts across it.
typedef struct {
    int32_t n[2];                              // threads over the tile's length (wefts) and over its width (warps)
    bool (*up)(int32_t warp, int32_t weft);    // whether the one lies over the other
    float fill[2], deep, wild, twist, fibre, warp;
} Weave;
void plot_weave(Plot *p, const Weave *w);
