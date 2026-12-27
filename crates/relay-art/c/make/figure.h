#pragma once
#include "make/in.h"
#include "fig/ask.h"
/// A recipe's figure as a .glb with the clips that are asked for; `unmade`: which were left out. On its own: it reads the recipe itself.
bool make_looked(MakeTool *t, Mem *m, const MakeAsk *ask, const char *name, const FigWant *want, Bytes *glb, FigNotes *unmade, MakeWrong *wrong);
/// One figure by its name, as its file has it, and what it is painted with; `want`, `maps` and `unmade` as fig_whole of fig/ask.h has them. After
/// `make_cloths`; it is not to be read after `make_needs_done`.
bool make_figure(MakeNeeds *needs, Mem *m, const CallStore *said, const char *name, const FigWant *want, struct Figure *out, FigMaps *maps, FigNotes *unmade, MakeWrong *wrong);
/// The same of a recipe of it that is told otherwise than the run has it: a draft (c/shown/draft.c).
bool make_figure_of(MakeNeeds *needs, Mem *m, const RFigureRecipe *r, const FigWant *want, struct Figure *out, FigMaps *maps, FigNotes *unmade, MakeWrong *wrong);
/// One figure with all that an export has of it.
bool make_figure_all(MakeNeeds *needs, Mem *m, const RFigureRecipe *r, const FigWant *want, FigAll *out, FigNotes *unmade, MakeWrong *wrong);
/// Pictures as a figure's file takes them.
void make_figure_maps(Mem *m, const Maps *of, FigMaps *out, unsigned threads);
bool make_figure_file(MakeNeeds *needs, Mem *m, const CallStore *said, const char *name, const FigWant *want, Bytes *glb, FigNotes *unmade, MakeWrong *wrong);
/// The files of the figures of a recipe that are asked for; false with what is wrong, "not in C yet: " and what among it.
bool make_figures(MakeNeeds *needs, Mem *m, const CallStore *said, const MakeAsk *ask, MakeFiles *out, MakeNotes *notes, MakeWrong *wrong);
/// The files of a recipe's lands, effects and place, and `level.json`, which says of them what an export does. `glbs`: every file of the assets.
bool make_whole(MakeTool *t, Mem *m, Mem *own, const RRecipe *r, const MakeAsk *ask, const MakeFiles *glbs, MakeFiles *out, MakeWrong *wrong);
