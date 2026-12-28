#pragma once
#include "recipe/recipe.h"
/// A figure's recipe as a picture asks for it. `small`: for a quick look, painted small, and its cloth falls coarser: `*draft`, where it has any.
/// `lies`: what fell in it is there to be taken, so nothing falls coarser and it is no draft.
/// `shown`: 0, or all of it is seen on a picture so many pixels long, and it is painted no larger than can be seen there.
const RFigureRecipe *shown_told(Mem *m, const RFigureRecipe *r, bool small, uint32_t shown, bool lies, bool *draft);
