// The assets of a recipe as c/make builds them, each once, for a level and for what is asked of it.
//
//   LevelMade *b = level_made(&m, tool, root, &recipe, &wrong);
//   ok = b && level_make(&m, b, &recipe, &level, &wrong);
//   level_made_done(b);
#pragma once
#include "level/level.h"
#include "make/make.h"

typedef struct LevelMade LevelMade;
/// `root`: where the files the recipe reads are; NULL for none. NULL and `wrong`: one of those cannot be read. `r` stays as long as it is asked.
/// `r`: what a run said, itself and no copy of it (call_store_of).
LevelMade *level_made(Mem *m, MakeTool *t, const char *root, const RRecipe *r, LevelWrong *wrong);
void level_made_done(LevelMade *b);
const WorldNeeds *level_made_world(const LevelMade *b);
/// The asset of that name; NULL with no message in `wrong`: the recipe finishes none.
const LevelBuilt *level_asset(LevelMade *b, Text name, LevelWrong *wrong);
/// One that was built elsewhere, so that it is not built here; what it points to stays as long.
void level_has(LevelMade *b, const RAssetRecipe *a, const LevelBuilt *is);
/// Asked for each before it is built here, whether who builds the recipe's files has it: what it answers lies in `m`. False: it is built here.
typedef bool (*LevelFrom)(void *of, Mem *m, const RAssetRecipe *a, LevelBuilt *out);
void level_from(LevelMade *b, LevelFrom from, void *of);
/// Lets go of the meshes once the level is laid, but for its land and those `level_asset` handed out: a place has hundreds of megabytes of them.
void level_rest(LevelMade *b);
/// `level_of` with these. `r`: the recipe or one with the same assets. What the tool was asked for last is at hand.
bool level_make(Mem *m, LevelMade *b, const RRecipe *r, LevelAll *out, LevelWrong *wrong);

/// Of a tool: where it keeps its last levels.
void *level_kept_new(Mem *m);
void level_kept_done(void *kept);
