#pragma once
#include "fig/body.h"
#include "human/human.h"
HumanRecipe fig_told(Mem *m, const RHumanRecipe *h);                         // the same person in the words of c/human
/// Where the parts of a face are, of this person or, with NULL, of the usual one; and where that one's head bone is. False: it has none.
enum { FIG_FINE = 260000 };
bool fig_face(Mem *m, const RHumanRecipe *who, const FigNeeds *n, RHumanFace *out, V3 *head);
