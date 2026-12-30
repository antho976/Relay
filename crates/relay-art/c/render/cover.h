// Two things a surface can have on it: a cover (moss, snow, grass, laid stone: what lies at a place of the world by how it faces) and
// water. The C of src/render/cover.rs and src/render/water.rs. The same arithmetic is in the Unreal material that the importer builds
// (`unreal_py/art_grown.py`): a change to one is a change to the other.
//
//   Tile *t = laid_tile(&mem, &color, &normal, &orm, false, threads);
//   material.cover = laid_cover(&mem, &said, tiles, n);     material.water = laid_water(&mem, &said, ripples, white);
#pragma once
#include "gpu/lists.h"
#include "recipe/recipe.h"
#include "render/material.h"

/// A tile with its colour, its way, its roughness and how open it lies in one picture, and that picture smaller and smaller, for what is
/// far off. Of each point: the root of its colour, its way along u and v, roughness, openness.
typedef struct { uint8_t c[8]; } TileDot;
LIST(TileDot, TileDots);
enum { TILE_LEVELS = 34 };
/// `px` is empty where a large one is held in less room (render/tight.c): the first four numbers of each point in one picture, the others in a second.
typedef struct { size_t levels, side[TILE_LEVELS]; TileDots px[TILE_LEVELS]; Picture tight[TILE_LEVELS][2]; } Tile;
typedef struct { float c[7]; } TileAt;
/// What the graphics card is told of a cover and of water (gpu/gpu.h); it looks into them. False: they are none of those made here.
bool laid_cover_told(Mem *mem, const Cover *c, GpuCover *out);
bool laid_water_told(Mem *mem, const Water *w, GpuWater *out);
GpuTile laid_tile_told(Mem *mem, const Tile *t);
/// `color` is square. `normal` and `orm` may be null, and are left out where they are not as large. `holes`: how open it lies is how much
/// of it there is, its picture's alpha.
Tile *laid_tile(Mem *mem, const Picture *color, const Picture *normal, const Picture *orm, bool holes, unsigned threads);
/// Then holds what is large of it in a third of the room, every point as it was. Not while anyone looks at it.
void laid_tight(Mem *mem, Tile *t, unsigned threads);
/// At a place in turns of it, as coarse as `foot` turns.
TileAt laid_at(const Tile *t, float u, float v, float foot);
size_t laid_bytes(const Tile *t);
/// One tile for each of its stuffs. What it is of and its tiles are not copied.
Cover *laid_cover(Mem *mem, const RCover *of, const Tile *const *tiles, size_t n);
/// How dry and how lush a cover's turf is at a place, for what is strewn there to be the same.
void laid_dry(const RCover *of, V3 p, float out[2]);
Water *laid_water(Mem *mem, const RWater *of, const Tile *ripples, const Tile *white);
