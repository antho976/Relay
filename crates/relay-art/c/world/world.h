// What a world is full of, each grown from a few knobs and a seed. The C of src/world.
//
// What is to be grown is `RGrown` of recipe/recipe.h; one that is thinner far away grows anew for each `level`.
#pragma once
#include "mesh/mesh.h"
#include "recipe/recipe.h"

typedef const char *Why;                    // NULL: nothing is wrong

/// What it needs of those above it.
typedef struct {
    void *of;                               // handed back to each of these
    unsigned threads;
    /// The mesh of another shape as `model::thinned` has it: what ivy climbs, a castle stands on, water comes down, a ruin was. `most`:
    /// at most so many triangles of what is sculpted.
    Why (*thinned)(void *of, Mem *m, const RShape *s, size_t most, Mesh *out);
} WorldNeeds;
/// `world::grow`: the mesh of one of its parts; why not, in words, when there is none.
Why world_grow(Mem *m, const RGrown *g, const WorldNeeds *needs, Mesh *out);
