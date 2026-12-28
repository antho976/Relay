// What the clips of a figure make of its hair, as groom/sway.h has it (GroomSwayed), whose words do not go with a clip's (fig/kept.c writes both).
#pragma once
#include "rig/rig.h"

LIST(Poses, FigPoses);
LIST(Hangs, FigHangs);
typedef struct { Joints joints; FigPoses clips; ChainOfs chains; Swungs swung; FigHangs hang; } FigSwayed;
/// As bytes (`of`: a FigSwayed), and again for the figure as it was before it had that; false when they are none. How long each of `hang` is, is for who has its groom to look at.
bool fig_swayed_keep(Mem *m, Bytes *to, const void *of);
bool fig_swayed_kept(Mem *m, const Bytes *b, const Figure *on, FigSwayed *out);
