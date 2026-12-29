// Snakes, worms, tentacles, slime and any row of bones in a recipe: `figure.serpent(..)`, `figure.row(..)`, `clip.serpent(..)`. Made in c/serpent.
#pragma once
#include "call/figure.h"

extern const char *const call_SERPENT[17], *const call_ROW[9], *const call_SERPENT_ACT[18];
void call_serpent(RFigureRecipe *f, Bound *b, RSpan at);
void call_row(RFigureRecipe *f, Bound *b, RSpan at);
/// What a clip is told: told on `f`, whose rows it names. False: told.
bool call_serpent_act(const RFigureRecipe *f, Bound *b, RSerpentAct *out);
