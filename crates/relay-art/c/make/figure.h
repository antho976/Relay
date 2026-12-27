#pragma once
#include "make/in.h"
/// The files of the figures of a recipe that are asked for; false with what is wrong, "not in C yet: " and what among it.
bool make_figures(MakeNeeds *needs, Mem *m, Mem *own, const CallStore *said, const MakeAsk *ask, MakeFiles *out, MakeNotes *notes, MakeWrong *wrong);
