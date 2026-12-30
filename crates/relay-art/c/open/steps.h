// What a recipe says of taking a figure apart, for who makes figures (c/fig) and solids (c/make): `f.take`, `f.put`.
#pragma once
#include "fig/body.h"

/// All of `r->opens` done to `f`, which is whole and, where `maps` is there, painted: what was taken goes, what was put comes, sewn on and with bones of
/// its own, and where it was cut and nothing came back it is closed. `f` has its own lists after it. False: `at` and `why`.
bool open_steps(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, FigMaps *maps, RSpan *at, const char **why);
/// What a figure has there as a solid with marks (open.h).
const char *open_taken(Mem *m, struct FigCloths *c, const ROpenTaken *t, unsigned threads, Mesh *out);
