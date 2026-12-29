// The same change as a figure: a bone for each piece, a clip for each step.
#pragma once
#include "physics/physics.h"
#include "stages/said.h"

/// False: `w` says why. Each clip is named by the word of the state it ends in, and ends as that state lies.
bool stages_figure(Mem *m, const char *name, const RStage *s, const PhAsset *whole, const PhShop *shop, unsigned threads, Figure *out, PhWrong *w);
