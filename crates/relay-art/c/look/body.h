// A figure given the look its recipe or its game has: its skin, clothes and hair made over, on the bones it had, with the faces it makes and its clips.
#pragma once
#include "fig/body.h"
#include "look/guise.h"

/// One of a crowd (c/folk) with his `many` sparser versions, whose sheet guise_crowd_sheet made: his form and what his materials are to an engine. `sheet`:
/// that all of them had before, light alone.
bool guise_crowd(Mem *m, const RGuise *look, const GuiseSheet *sheet, Figure *f, Figure *lods, size_t many, unsigned threads, const char **why);
/// `made` whole, as all else has made it, and its sparser versions. False with why it cannot be.
bool guise_body(Mem *m, const RFigureRecipe *r, const FigAsk *ask, FigMade *made, const char **why);
