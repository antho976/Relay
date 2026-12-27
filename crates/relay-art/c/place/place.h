// Places: a ground, an eye that looks at it, things put on it and others strewn over it by rule. The C of src/place.
//
// What a recipe says of one is read by c/call/place.c; what grows and lies in it by itself is added when the recipe is settled (`place_grow`).
#pragma once
#include "call/call.h"

/// Fills what CallHelp asks of rooms (c/room), of skies (c/ask) and of places (here).
void place_help(CallHelp *h);
/// near.rs `grow`: turf, stones and fallen leaves before the eye, streets with their pavements, footings under steps, ridges round a land. Its
/// parts are recipes of their own, run with the same CallHelp.
void place_grow(Star *s);
/// near.rs `stone`: whether an asset is a stone that was made to lie on the ground, and how high it is.
bool place_stone(const RRecipe *r, Text name, double *high);
