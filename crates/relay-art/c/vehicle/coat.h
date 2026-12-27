// What a vehicle's stuffs are called and painted with, and what it does by itself.
#pragma once
#include "vehicle/craft.h"
const char *vehicle_called(const char *kind, RVehicleState state, Stuff m);
RClipRecipes vehicle_moves(Mem *mem, const Craft *b, const char *kind, RSpan span);
