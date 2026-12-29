// A bird in a recipe: `f.bird(..)`, its paint (`tex.body`) and what it does (`c.bird(..)`). Made in c/bird.
#pragma once
#include "call/robot.h"

extern const char *const call_BIRD[16], *const call_BIRD_ACT[7];
void call_bird(Bound *b, RBirdRecipe *out);
void call_bird_bones(Star *s, const RBirdRecipe *r, RSpan at, RBoneRecipes *out);
void call_bird_looks(Bound *b, const RBirdRecipe *r, RTextMats *out);     // `tex.body(f, coat=..)`
bool call_bird_act(RFigureRecipe *f, size_t clip, Bound *b, Val self, bool (*add)(Star *s, Val self, const RAct *a));
