// The kinds of garments there are and how each is cut (src/cloth/wear.rs `KINDS`), and how one may fit (src/cloth/fit.rs `FITS`). Plain data:
// nothing of a cloth or of a body is asked for here.
#pragma once
#include "recipe/recipe.h"

extern const struct ClothFitNamed { const char *name; RClothFit fit; } cloth_FITS[6];
typedef struct { const char *name, *fabric; double sleeve, leg, neck, ease, wide, long_, skirt, open; bool low, over, whole; const char *fit; double room; } ClothKind;     // skirt, open: below 0 for none
extern const ClothKind cloth_KINDS[16];
extern const char *const cloth_EDGES[5];
const ClothKind *cloth_kind(Text name);                // NULL for none
