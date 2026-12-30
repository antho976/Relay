// Things let go of until they lie: a world whose bodies touch by their own skins (skin.h) and not by the hulls they are made of, and
// where two that hardly moved against each other are not looked at again. For worlds of world.c; what does not ask for it is as it was.
#pragma once
#include "physics/physics.h"
#include "physics/skin.h"

/// What a body wears: its skin, where its middle of weight is in that, whether the skin is no more than its hull, and how far it reaches from its middle.
typedef struct { const PhSkin *skin; D3 middle; bool full; double far; } Worn;
LIST(Worn, Worns);
/// `hair`: how much air is left between two that lie on each other, in metres. `out`: how fast two that got into each other are let part, metres
/// a second. Each body has one piece then, its hull.
void phworld_lying(World *w, double hair, double out);
/// Each comes to rest for itself, and not only when all it leans on does: quicker where hundreds lie in one heap.
void phworld_alone(World *w, bool alone);
/// No place of a body goes faster than this, or one would be through the wall of a bowl before it is met; 0: as fast as it falls.
void phworld_slow(World *w, double fastest);
void phworld_wear(World *w, size_t i, Worn as);
/// Two that lie in each other, by their own skins: how deep, the deepest first. Only what is more than `share_` of the smaller one's size.
typedef struct { size_t a, b; double deep; } PhDepth;
LIST(PhDepth, PhDepths);
PhDepths phworld_depths(Mem *m, World *w, double share_);
