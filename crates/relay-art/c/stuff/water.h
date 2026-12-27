// src/tex/water.rs in C: what water looks like: how far one sees into it and what colour it goes there, its ripples, and the white of it
// where it breaks.
#pragma once
#include "recipe/recipe.h"

enum { WATER_KINDS = 7 };
extern const char *const water_names[WATER_KINDS];
typedef struct { D3 color; double clear, murk, ripple, foam; } WaterReady;
bool water_ready(Text kind, WaterReady *out);
/// Its pictures, made once for all water of a recipe, and its plain stuff for a file that knows no more than that.
void water_settle(Mem *m, RRecipe *r, const RWater *of, RStuffs *stuffs);
RWater water_plain(Text name, bool falls, RSpan span);
