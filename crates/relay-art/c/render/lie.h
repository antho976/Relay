// A cover on a surface: what lies at a place of the world, by how it faces. The C of src/render/cover.rs; the same arithmetic is in the
// Unreal material the importer builds (unreal_py/art_grown.py).
#pragma once
#include "recipe/recipe.h"
#include "render/material.h"

/// Of a point of a tile: the root of its colour, its way along u and v, roughness, openness.
typedef struct { uint8_t c[8]; } LiePoint;
LIST(LiePoint, LiePoints);
typedef struct { size_t side; LiePoints px; } LieLevel;
LIST(LieLevel, LieLevels);
/// A tile in one picture, and that picture smaller and smaller, for what is far off.
typedef struct { LieLevels levels; } LieTile;
/// `normal` and `orm` may be null; one of another size counts as none. `holes`: how open it lies is how much of it there is, its picture's alpha.
LieTile lie_tile(Mem *m, const Picture *color, const Picture *normal, const Picture *orm, bool holes);
void lie_at(const LieTile *t, float u, float v, float foot, float out[7]);

/// A cover with its tiles, one for each coat. Keeps `of` and the tiles.
typedef struct { const RCover *of; const LieTile *tiles; Floats open; float wide; } LieCover;
LieCover lie_cover(Mem *m, const RCover *of, const LieTile *tiles, size_t n);
/// How dry and how lush a cover's turf is at a place, for what is strewn there to be the same.
void lie_dry(const RCover *of, V3 p, float out[2]);
/// What is there (see `Cover` in render/material.h).
void lie_there(const void *of, V3 p, V3 n, const float marks[5], float foot, bool far, const V2 *uv, const V3 *ways, Lies *out);
static inline Cover lie_hooks(const LieCover *c) { return (Cover){c, c->of->along, lie_there}; }
