#pragma once
#include "fig/body.h"
#include "hide/hide.h"
/// The face its places are said on: its person's, or where one is on a head nobody made here. NULL: it has none (hide::face).
const HideFace *fig_seen(Mem *m, const RFigureRecipe *r, const FigNeeds *n, const Figure *f);
