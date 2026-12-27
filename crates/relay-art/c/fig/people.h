#pragma once
#include "fig/body.h"
/// Where the parts of a face are, of this person or, with NULL, of the usual one; and where that one's head bone is. False: it has none.
enum { FIG_FINE = 260000 };
bool fig_face(Mem *m, const RHumanRecipe *who, const FigNeeds *n, RHumanFace *out, V3 *head);
