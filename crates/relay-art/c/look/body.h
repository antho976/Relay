// A figure given the look its recipe or its game has: its skin, clothes and hair made over, on the bones it had, with the faces it makes and its clips.
#pragma once
#include "fig/body.h"

/// `made` whole, as all else has made it, and its sparser versions. False with why it cannot be.
bool guise_body(Mem *m, const RFigureRecipe *r, const FigAsk *ask, FigMade *made, const char **why);
