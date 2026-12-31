// Where a coat ends on bare skin. On an animal it does not stop there: over a finger's breadth its hairs get shorter, finer and fewer and lie down, and the skin under them has
// their colour before the first one stands.
#pragma once
#include "groom/own.h"

/// By point of the skin. in: metres into the coat from where it ends, under 0 on the bare side of it, EDGE_FAR where no end is near; over: how wide it thins out there; like: itself, or on the bare side the last point with hair.
typedef struct { Floats in, over; Ids like; } GroomEdge;
#define EDGE_FAR 1e3f
/// Lets it thin out there: `length`, `density` and `lie` of `o` are changed and its `fade` made. over: metres, under 0 by how long it is there, 0 not at all: then `o` stays as it is.
/// Where the skin itself ends nothing is changed, and nothing where a maker's own numbers thin it out more than this would.
void groom_edge(Mem *m, GroomOwn *o, float over, uint32_t seed, GroomEdge *out);
