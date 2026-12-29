// The back of an animal, for what it carries (forge/tack.h): beast/back.c.
#pragma once
#include "forge/tack.h"
#include "beast/beast.h"
bool beast_back_of(Mem *m, const RBeastRecipe *r, unsigned threads, TackBack *out, const char **why);
/// A coat of whom this figure is lies flat under the saddle it wears, so that no hair comes through: told to `hide`.
bool beast_saddled(Mem *m, const RFigureRecipe *r, unsigned threads, BeastHide *hide, const char **why);
/// The bone of its back that lies under a place so far along it, in metres. NULL for none.
const char *beast_bone_under(Mem *m, const RBeastRecipe *r, float y);
