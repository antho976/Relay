// Soft ground: mud, sand, snow and earth that give way under what goes over them or lies in them, and the water that stands in what is low.
//
// A map of heights, much finer than its model. What presses it takes away what lies over it, down to its own underside; of that the stuff's share
// is laid beside it as a rim, the rest is packed; then walls too steep for the stuff come down. The model is as many triangles as were asked
// for, most where the ground is broken, with the way each point faces from the fine map.
#pragma once
#include "recipe/recipe.h"
#include "world/world.h"

enum { TROD_FEET = 14, TROD_WHEELS = 6, TROD_KINDS = 4 };
extern const char *const trod_feet[TROD_FEET], *const trod_wheels[TROD_WHEELS], *const trod_kinds[TROD_KINDS];
/// Its two parts: the ground itself (0) and its water (1).
Why trod_grow(Mem *m, const RGrown *g, const WorldNeeds *needs, Mesh *out);
/// How high its water stands where nobody said it; none where it is not wet enough.
RRealOpt trod_level(const RGround *g);
/// Metres of land a side of one place of its map.
double trod_cell(const RGround *g);
/// What was moved: all that was pressed away, what of it lies beside, and how much the whole grew or shrank, in cubic metres; for tests.
typedef struct { double pressed, beside, change; } TrodSum;
Why trod_weigh(Mem *m, const RGround *g, const WorldNeeds *needs, TrodSum *out);
