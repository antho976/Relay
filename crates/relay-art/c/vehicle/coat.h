// What a vehicle's stuffs are called and painted with, and what it does by itself.
#pragma once
#include "vehicle/craft.h"
const char *vehicle_called(const char *kind, RVehicleState state, Stuff m);
D3 vehicle_about(D3 a, double deg);                     // a turn by degrees about a line, as turns about x, then y, then z
RClipRecipes vehicle_moves(Mem *mem, const Craft *b, const char *kind, RSpan span);
