// Gloves made on the hands that wear them: `f.gloves(...)`. The hand is laid out straight with its fingers apart; there each finger is measured and
// becomes one clean tube, the palm and the wrist one smooth form, and all of it melted together one sheet of leather (laid.c). That is cut, hemmed
// and sewn (sheet.c, sewn.c), and laid back on the hand as it is at rest by the weights of the skin in it, so it bends as that does and what the hand
// holds is held by the glove (make.c). The C of src/rig/glove.rs, to the last bit.
//
//   Fitteds pair = {0}; const char *why;
//   if (!glove_make(m, recipe, f, globals, body, slot, threads, &pair, &why)) ..;
#pragma once
#include "dress/fitted.h"
#include "glove/kinds.h"
#include "recipe/recipe.h"

/// The gloves `r` says, put onto the end of `out`, on the hands of `body`, the skin alone. g: where the bones stand at rest; slot: the number of a material.
bool glove_make(Mem *m, const RGlovesRecipe *r, const Figure *f, Pose g, const Figure *body, FittedSlot slot, unsigned threads, Fitteds *out, const char **why);
