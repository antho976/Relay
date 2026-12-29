// A bird's coats (looks.c), which know it by plain numbers: this header alone goes with the short words of stuff/made.h.
#pragma once
#include "recipe/recipe.h"
#include "tex/vec.h"

/// Which feathers one is of: what colour it has goes by that . BARE has none.
typedef enum { ZONE_CROWN, ZONE_NAPE, ZONE_BACK, ZONE_RUMP, ZONE_FACE, ZONE_THROAT, ZONE_BREAST, ZONE_BELLY, ZONE_THIGH, ZONE_LESSER, ZONE_COVERT, ZONE_SECOND, ZONE_PRIM, ZONE_TAIL, ZONE_UNDER, ZONE_BARE, BIRD_ZONES } BirdZone;

/// `coat`: a word its kind knows, or none and `dye` a colour that the rest is made from.
typedef struct { Text coat; RD3Opt dye, eyes, beak, legs; uint32_t seed; } BirdLooks;
/// Metres: a trunk's length, the beak's root and end, the middle of the left eye's front, its ball, how thick a leg is. `claws`, `comb`: whether it has any.
typedef struct { double size; D3 beak, tip, eye; double ball, leg; bool claws, comb; } BirdBare;
const char *const *bird_coats(Text kind);                               // its usual one first; ends with a NULL
void bird_coat(Mem *m, const RBirdRecipe *r, const BirdBare *p, const BirdLooks *k, RTextMats *out);
