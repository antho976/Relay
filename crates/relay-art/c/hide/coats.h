// What f.stain() and f.ink() are painted with (src/hide/stain.rs, ink.rs: `coats`, `filled`, `on_it`). Apart from hide.h, for a recipe's
// words and those of c/tex are not to be had in one file. `skins`: the names of the materials that are the figure's skin (hide_skins).
#pragma once
#include "recipe/recipe.h"

/// The coats a call lays over a material, put behind what is in `out`. `of`: its marks, once they are made; NULL before.
void hide_stain_coats(Mem *m, const RStainRecipe *h, const RHideMarks *of, RLayers *out);
void hide_ink_coats(Mem *m, const RInkRecipe *h, const RHideMarks *of, RLayers *out);
/// Whether a call lies on a material.
bool hide_stain_on(const RStainRecipe *h, Text mat, RTexts skins);
bool hide_ink_on(const RInkRecipe *h, Text mat, RTexts skins);
/// A texture with one call's coats over all it reaches. The lists of `t` that change are new ones; what it had is only read.
RTexture hide_stain_filled(Mem *m, const RTexture *t, const RStainRecipe *h, const RHideMarks *of, RTexts skins);
RTexture hide_ink_filled(Mem *m, const RTexture *t, const RInkRecipe *h, const RHideMarks *of, RTexts skins);
