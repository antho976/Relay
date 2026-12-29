// What is laid over clothes: panels and cords, and the rings mail ends in (lay.c).
#pragma once
#include "fig/wear.h"
LIST(size_t, FigHolds);             // the bone each is held by; NO_BONE: it goes with the skin
/// Each over the clothes, the last `clothes` of `meshes`, and over those before it.
/// The side a bone is of by its name, l or r; 0 for one in the middle.
char fig_side(const char *bone);
bool fig_panels(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, Pose g, const Figure *under, FigSlot slot, FigMeshes *meshes, FigHolds *holds, RSpan *at, const char **why);
bool fig_ringed(Mem *m, const RGarment *c, size_t plates, Mesh *mesh, Mesh *fine);       // `fine`: what its pictures are made of, or NULL
