// Words of what is wrong, and small things body.c asks for that stand by themselves.
#pragma once
#include "rig/mount.h"
#include "fig/body.h"
#include "human/grow.h"
/// Whether a name has a word in it, large letters or small.
bool fig_holds(const char *name, const char *word);
const char *fig_say_thin(Mem *m, const char *bone, float thin, float cell, size_t more);
const char *fig_say_vast(Mem *m, V3 own, float tall);
size_t fig_bone(Mem *m, const Figure *f, NearAsk near, const char *name, const char **why);
RBoneRecipes fig_bones(Mem *m, const Figure *f, Pose g);
void fig_all(Mem *m, Mesh *mesh, const char *name, uint32_t v);
Json fig_plain(Mem *m, const char *name);                                    // gltf::plain_material
void fig_girth(Mem *m, Figure *f, bool wide);
bool fig_holds_on(Mem *m, Figure *f, const RFigureRecipe *r, const FigNeeds *n, RSpan *at, const char **why);       // holds::add_to
/// A place of a recipe on a figure at rest, its bones where `g` says.
PlaceAsk fig_places(Mem *m, const Figure *f, NearAsk near);                 // for who asks for places on its bones as they stand
bool fig_spot(Mem *m, const Figure *f, Pose g, NearAsk near, const RSpot *s, V3 *out, const char **why);
