// `f.rig()`: bones found in a figure's own shapes, or in a file that came with none (c/bones).
#pragma once
#include "call/figure.h"

extern const char *const call_BONED[6];
void call_boned(RFigureRecipe *f, Bound *b, RSpan at);
