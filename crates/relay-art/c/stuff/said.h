// c/recipe/recipe.h beside c/tex and c/paint, which have some of the same words: here the recipe's own go by other names. A file that needs
// both has this one first.
#pragma once
#define Way RecipeWay
#define Kind StarKind
#define P_KINDS STAR_P_KINDS
#define LIE_MODEL RLIE_MODEL
#define LIE_PIECE RLIE_PIECE
#define LIE_COMBED RLIE_COMBED
#define PAINT_ONE RPAINT_ONE
#define PAINT_RAMP RPAINT_RAMP
#define PAINT_SCAN RPAINT_SCAN
#define GREEN_UNREAL RGREEN_UNREAL
#define GREEN_GODOT RGREEN_GODOT
#include "recipe/recipe.h"
#undef Way
#undef Kind
#undef P_KINDS
#undef LIE_MODEL
#undef LIE_PIECE
#undef LIE_COMBED
#undef PAINT_ONE
#undef PAINT_RAMP
#undef PAINT_SCAN
#undef GREEN_UNREAL
#undef GREEN_GODOT
