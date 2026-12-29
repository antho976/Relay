// One built once for all its stuffs, each of which asks for all of it: for a solid that asks (make/needs.c). Without the words of fish.h, which are not those of
// what makes solids.
#pragma once
#include <pthread.h>
#include "mesh/mesh.h"
#include "recipe/recipe.h"

struct FishBuilt;
typedef struct { RFish of; const struct FishBuilt *built; } FishKept;
LIST(FishKept, FishKepts);
/// `kept` lies in `long_`; `lock` is for both. NULL, or why not.
const char *fish_asked(Mem *m, const RFishPiece *p, FishKepts *kept, Mem *long_, pthread_mutex_t *lock, unsigned threads, Mesh *out);
