// `f.bones()`, a skeleton that moves (bones.c).
#pragma once
#include "call/figure.h"
#include "call/flesh.h"
#include "human/head.h"

extern const char *const call_BONES[5];
/// Whether it is one of those: cloth lies on the flesh that was there, not on them.
bool call_is_bone(const RWorn *w);
void call_bones(RFigureRecipe *f, Bound *b, RSpan at);
