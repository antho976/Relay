// What lives in the sea, in a recipe: `figure.fish(..)`, `clip.swim(..)` on one that has been, `world.fish(..)` and `world.shoal(..)`. Made in c/fish.
#pragma once
#include "call/in.h"

extern const char *const call_FISH[10], *const call_FISH_ACT[6];
void call_fish(RFigureRecipe *f, Bound *b, RSpan at);
bool call_is_shoal(const RShape *of);
bool call_is_fish(const RFigureRecipe *f);
bool call_fish_act(RFigureRecipe *f, size_t clip, Bound *b, Val self);
extern const Native call_FISHES[2];                        // world.fish, world.shoal
extern const size_t call_N_FISHES;
/// The paint and the stuff of such a part of an asset, where nobody said another.
bool call_fish_mat(Star *s, const RPart *p, RMat *paint, RStuff *stuff, bool *apart);
