// What a recipe says of a stage (`a.stages()`), as c/stages takes it.
#pragma once
#include "file/bytes.h"
#include "recipe/recipe.h"
#include "stages/stages.h"

typedef struct { const char **p; size_t n, cap; } StagesSlots;
/// `mats`: the slots of the whole one, which get what its breaks show.
void stages_said(Mem *m, const RStage *s, const Mesh *whole, StagesSlots *mats, unsigned threads, StagesOf *of, StagesHow *how);
/// Bits, dust and moves in one.
StagesWhy stages_worked(Mem *m, const StagesOf *of, const StagesHow *how, StagesBits *bits, StagesMoves *moves);
// ---- swap.c
/// `name`.tscn for Godot: the models `of` in one place, and `state` says which of them is there.
Bytes stages_scene(Mem *m, const char *name, const char *const *of, size_t n);
// ---- stuffs.c
/// The picture of a slot that a change brings: "Broken_Wood", "Snow", "Moss".. False: there is none of that name.
bool stages_layers(Mem *m, const char *name, uint32_t seed, RLayers *out);
/// A stuff that is only a colour: `grained` as wood is. What the years lay over it (`old`, `moss` 0 to 1), and what still burns on it.
/// `scale`: how much larger the patches are than on a thing one can carry.
void stages_plain(Mem *m, D3 c, bool grained, double scale, uint32_t seed, RLayers *out);
void stages_years(Mem *m, double old, double moss, double scale, uint32_t seed, RLayers *out);
void stages_soot(Mem *m, double much, double scale, uint32_t seed, RLayers *out);
void stages_embers(Mem *m, double scale, bool lit, uint32_t seed, RLayers *out);        // lit: its picture has light of its own
