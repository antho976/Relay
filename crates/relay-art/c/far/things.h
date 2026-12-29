// The things that are stood for, as a picture has them: c/ask makes them, whose words c/make and c/paint have too, so none of these are here (things.c).
#pragma once
#include "recipe/recipe.h"
#include "render/scene.h"

/// `mesh`: at rest. `last`: the triangles of its sparsest version, 0 for none that is known. `leafy`: the share of its surface that has holes.
typedef struct { const char *name; Mesh mesh; Materials mats; const void *model; float leafy, glow; } AfarThing;
LIST(AfarThing, AfarThings);
typedef struct AfarKeep AfarKeep;
/// `maker`: an AskMaker. `bodies`: what the recipe's figures are made with.
AfarKeep *afar_things(Mem *m, const void *maker, void *bodies, const RRecipe *of, unsigned threads);
bool afar_thing(AfarKeep *k, const char *name, const char *clip, AfarThing *out, const char **why);
/// How long that clip is, in seconds; 0: it has none of that name.
float afar_clip(const AfarThing *t, const char *clip, bool *round);
/// It as it is so many seconds into the clip, its materials the same.
bool afar_posed(const AfarThing *t, Mem *m, const char *clip, float time, Mesh *out);
const SceneTables *afar_tables(const AfarKeep *k);
