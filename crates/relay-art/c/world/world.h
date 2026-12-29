// What a world is full of, each grown from a few knobs and a seed. The C of src/world.
//
// What is to be grown is `RGrown` of recipe/recipe.h; one that is thinner far away grows anew for each `level`.
#pragma once
#include "mesh/mesh.h"
#include "paint/shelf.h"
#include "recipe/recipe.h"

typedef const char *Why;                    // NULL: nothing is wrong

/// The two lands asked for last: a land's model, its water and what stands on it are asked for one by one, and raising it is the slow part.
/// And the last six castles and ruins, all parts of each. Any number of threads may ask with the same one at once.
typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t done;                    // one of those built is, or is not to be
    uint64_t asked;
    struct { Mem mem; Text name; void *land; uint64_t when; int held; bool open; } had[2];
    struct { Mem mem; Text name; void *parts; uint64_t when; int held; bool open, making; } built[6];
    Shelf *shelf;                           // where a land lies for the next call, or NULL
} WorldKept;
void wild_keep(WorldKept *k);
void wild_forget(WorldKept *k);

enum { KIT_ASIDE = 1 };                     // RKit.n of a brick wall: one nobody comes near, its bricks laid on its outside only
/// What it needs of those above it.
typedef struct {
    void *of;                               // handed back to each of these
    unsigned threads;
    WorldKept *kept;                        // may be NULL: raised anew each time
    /// The mesh of another shape as `model::thinned` has it: what ivy climbs, a castle stands on, water comes down, a ruin was. `most`:
    /// at most so many triangles of what is sculpted.
    Why (*thinned)(void *of, Mem *m, const RShape *s, size_t most, Mesh *out);
} WorldNeeds;
/// `world::grow`: the mesh of one of its parts; why not, in words, when there is none.
Why wild_grow(Mem *m, const RGrown *g, const WorldNeeds *needs, Mesh *out);
