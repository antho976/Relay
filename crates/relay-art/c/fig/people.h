#pragma once
#include "fig/body.h"
#include "human/human.h"
#include "stuff/growth.h"
HumanRecipe fig_told(Mem *m, const RHumanRecipe *h);                         // the same person in the words of c/human
/// Where the parts of a face are, of this person or, with NULL, of the usual one; and where that one's head bone is. False: it has none.
enum { FIG_FINE = 260000 };
bool fig_face(Mem *m, const RHumanRecipe *who, const FigNeeds *n, RHumanFace *out, V3 *head);
const GrowthGround *fig_ground(const struct HeadLore *l);                   // where hair grows on the usual head
void fig_closest(Mem *m, const RFigureRecipe *r, Figure *f);                 // rig_close, with the coat its hands and feet show from under
