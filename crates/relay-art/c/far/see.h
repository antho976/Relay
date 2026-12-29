// What stands for others far away, as whoever shows it has to know it: the C of the shaders of both engines, and pictures by it. How a sheet is laid is
// said in far.h.
#pragma once
#include "recipe/recipe.h"
#include "render/light.h"
#include "render/material.h"

/// All an engine has to be told: read from the finished mesh, which has it in its places on the sheet and in its layer "far".
typedef struct {
    RStandIs is;
    uint32_t views, frames, wide;       // `wide`: pictures side by side on the sheet; of an impostor its views
    bool all;
    V3 mid;                             // of the pictures; of one that turns: of the side at rest
    float reach, high;                  // half a picture's width, half its height, metres
    V2 cell;                            // a picture's share of the sheet
    float tilt;                         // degrees
    float metres;                       // from how far off it takes over
    float glow;                         // how bright its glow picture is at its brightest
    float seconds;                      // how long its clip is; 0: it has none
    float outline, color;               // how like the thing itself it is from there, of 1
    float leafy;                        // how much of it is leaves, and lets light through from behind
    uint32_t tris, draws, last;         // what stands near: its triangles, its materials, and the triangles of its sparsest version
} AfarFacts;
/// False: `a` stands for nothing, or `mesh` is none that was made here.
bool afar_facts(const RAssetRecipe *a, const Mesh *mesh, AfarFacts *out);

// ---- see.c: what the shaders draw, in C: for the tool's own pictures, and to be held against the thing itself
/// The sheet with its pictures unpacked.
typedef struct { AfarFacts f; const Picture *color, *normal, *orm, *glow; uint32_t moment; } AfarSheet;
typedef struct { float there; V3 color, n, glow; float shade, rough, metal, out; } AfarDot;      // out: how far before the middle, towards the eye
/// What the eye at `from` has at `on`, a place on the plane through the middle square to its way there; all in the thing's own space. `foot`: metres of a pixel.
void afar_see(const AfarSheet *s, V3 from, V3 on, float foot, AfarDot *out);
/// The way each picture is seen from, and its right and up.
V3 afar_way(uint32_t views, bool all, uint32_t i, uint32_t j);
void afar_ways(V3 way, V3 *right, V3 *up);

// ---- shown.c
/// What a picture of it shows from there: `from` in the thing's own space, `puts` where it stands (NULL: once, at its own place), `pixel` how wide a pixel is
/// one metre off (or anywhere, with `flat`). Each is drawn on a small relief of its own, so that it stands and throws shadows where the thing would.
typedef struct { V3 from, back; bool flat; float pixel, time; const Put34 *puts; size_t n; } AfarEye;
bool afar_shown(Mem *m, const AfarFacts *f, const Material *sheet, const AfarEye *eye, unsigned threads, Mesh *mesh, Materials *mats);
