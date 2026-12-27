#pragma once
#include "make/in.h"
/// The files of the figures of a recipe that are asked for; false with what is wrong, "not in C yet: " and what among it.
bool make_figures(MakeNeeds *needs, Mem *m, Mem *own, const CallStore *said, const MakeAsk *ask, MakeFiles *out, MakeNotes *notes, MakeWrong *wrong);
/// The files of a recipe's lands, effects and place, and `level.json`, which says of them what an export does. `glbs`: every file of the assets.
bool make_whole(MakeTool *t, Mem *m, Mem *own, const RRecipe *r, const MakeAsk *ask, const MakeFiles *glbs, MakeFiles *out, MakeWrong *wrong);
