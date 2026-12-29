// Insects, spiders and crabs in a recipe: `figure.insect(..)`, `clip.insect(..)` and `forge.insect(..)`. Made in c/insect.
#pragma once
#include "call/in.h"

extern const char *const call_INSECT[26], *const call_INSECT_ACT[9];
void call_insect(RFigureRecipe *f, Bound *b, RSpan at);
/// `add`: one more thing done to the clip `self`, `clip` of `f`.
bool call_insect_act(RFigureRecipe *f, size_t clip, Bound *b, Val self, bool (*add)(Star *s, Val self, const RAct *a));
extern const Native call_INSECTS[1];                        // forge.insect
extern const size_t call_N_INSECTS;
