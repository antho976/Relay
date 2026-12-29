// Lines laid on a land as a recipe says them (call/road.c).
#pragma once
#include "call/in.h"
RRoads call_roads(Bound *b, double step, bool water);           // world.terrain(roads=) of land with a height each `step` metres
Val call_roadwork(CALL_ARGS);                                   // world.roads(land)
