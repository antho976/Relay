// What a recipe asks of a sheet before it is one: the types of a recipe and those of solid.h have some names in common.
#pragma once
#include "base/vec.h"
/// How wide the rims of a sheet `t` thick can be rounded, up to `bev`, before its rings pass each other in its narrowest place and its faces no longer
/// close. Below 0: they do not close at all, as those of an outline that crosses itself or a hole; `at`: near where.
double solid_sheet_rim(D2s outer, const D2s *holes, size_t n, double t, double bev, D2 *at);
