// What of c/fx the service asks (effect.c), without its names.
#pragma once
#include "mesh/mesh.h"
#include "tree/tree.h"

typedef struct { const char *name; Bytes b; } EffectFile;
LIST(EffectFile, EffectFiles);
LIST(const char *, EffectNames);
/// A model of the recipe, with the materials the recipe calls by name and which of them each of its faces is of.
typedef struct { const char *name; const Mesh *mesh; EffectNames mats; Ids slot; } EffectThing;
LIST(EffectThing, EffectThings);
/// What is to be said of it before it goes to a game: a list of findings. NULL, and why: it is not asked for as it is to be.
Tree *service_effect(Mem *m, const Json *said, Text name, const char **why);
/// The same for a game: its numbers, and the pictures they name.
Tree *service_effect_out(Mem *m, const Json *said, Text name, const EffectThings *things, unsigned threads, EffectFiles *files, const char **why);
