#pragma once
#include "fig/body.h"
#include "fig/fig.h"
/// Hair, last of all: it grows on what is there. src/engine.rs `hair`, and the strips of it a game has.
struct FigHair;
bool fig_hairy(const RFigureRecipe *r);                                      // whether any may grow on it
/// Grown on the figure, which has it from there on, and the strips of it for the model and its sparser versions; tris: how many of those are the model's.
bool fig_hair(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, Figure *lods, size_t many, struct FigHair **out, size_t *tris, RSpan *at, const char **why);
void fig_hair_onto(Mem *m, const struct FigHair *h, Figure *f, Figure *lods, size_t many, FigMaps *maps);
