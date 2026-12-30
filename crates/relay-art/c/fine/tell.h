// What is too thick, askew or blurred in a model's own pictures (tell.c), as `review` has its faults: the worst first, and one of `worth` 1 or more is told.
#pragma once
#include "review/model.h"

/// `weave_large`: cloth whose threads are many times thicker than cloth has; `weave_askew`: a weave crooked on its strap, or pulled askew by the UVs;
/// `texels_apart`: a piece blurred right beside a sharp one. Only a material or a part whose name says cloth is looked at for a weave.
Faults weft_faults(Mem *m, const BodyOf *b, unsigned threads);
