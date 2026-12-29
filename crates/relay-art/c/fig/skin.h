#pragma once
#include "fig/body.h"
#include "hide/hide.h"
/// The face its places are said on: its person's, or where one is on a head nobody made here. NULL: it has none (hide::face).
const HideFace *fig_seen(Mem *m, const RFigureRecipe *r, const FigNeeds *n, const Figure *f);
/// Which points of a painted face are teeth, gums and tongue, whole pieces that hang on nothing (`is`), and the box of the teeth. false: it has none.
bool fig_mouth_goes(Mem *m, const Mesh *mesh, const Words *mats, Flags *is, V3 *lo, V3 *hi);
