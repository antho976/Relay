// What lies on a surface, as the plain lists the graphics card is told of it (gpu.h): for the files that have made it, each of which tells
// of its own (render/cover.c, water.c, fine.c).
#pragma once
#include "file/png.h"
#include "render/material.h"

// ---- what is laid on a surface
/// A tile and its smaller copies, each `side` points a side of eight bytes.
typedef struct { size_t levels; const size_t *side; const uint8_t *const *px; } GpuTile;
/// One stuff of a cover: numbers as the recipe has them (recipe.h, RCoat), its tile, and how open that lies on the whole.
typedef struct { GpuTile tile; bool high; double metres, up[2], height[2], share, patch, ragged, low, bed, path, mean[4], dry, far; float open; } GpuCoat;
typedef struct { uint32_t seed; bool along, is_wet; float wide; double bands, band, streaks, uneven, wear, dirt, wet, stain[3], rain; const GpuCoat *coats; size_t n; } GpuCover;
typedef struct { bool falls; GpuTile ripples, white; float ripple, foam, metres[2]; MaybeV3 murk; float per; } GpuWater;
/// A fine tile, drawn: metres along its grain and across, and its picture, `side` points a side, with each half as large down to one.
typedef struct { float size[2]; size_t side, copies; const Rgba *const *px; const float *lost; } GpuFine;
/// How the fine tiles lie on a set (stuff/grain.h, GrainLaid); `own`: its own tiles, without pictures where it has none.
typedef struct { size_t side; const uint8_t (*px)[4]; float metres, strength; bool second, rests; GpuFine own[2]; } GpuGrain;
