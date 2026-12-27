// What is reviewed, whatever it is, as triangles that each know the part they are of; and each part with a name a person would give it,
// read off the recipe's own line (`a.add(plate_l, "Gold")` is `plate_l`). The C of src/review/body.rs, for an asset.
//
// Handed in: the finished model, as whoever makes it has it (its mesh with the layers "part" and "mat", its materials' names, their looks
// read from its file). A figure, once there is one in C, makes a body of its own.
#pragma once
#include "mesh/mesh.h"
#include "recipe/recipe.h"
#include "render/material.h"

typedef enum { BODY_OWN, BODY_CLOTH, BODY_SOLID } BodyKind;
/// `line`: of the recipe, 0 where none is known. `bone`: the one that holds all of it, or -1.
typedef struct { const char *name, *mat; BodyKind kind; uint32_t line, col; Ids tris; int64_t bone; } BodyPiece;
LIST(BodyPiece, BodyPieces);
LIST(const char *, BodyNames);
/// `part`, `region`: of each triangle. `looks`: its materials, ready; `painted`: its recipe painted it, so its colour layer is no colour.
typedef struct { const char *name; const Mesh *mesh; BodyPieces parts; Ids part; Flags region; BodyNames regions, mats; Materials looks; bool painted; } BodyOf;
/// `r`: its recipe, or NULL for a model of a file; `text`: the recipe's.
BodyOf review_asset(Mem *m, const char *name, const Mesh *mesh, const char *const *mats, size_t n, const RAssetRecipe *r, Text text);
/// Its looks, off the .glb it is made into, whose pictures lie in it: that file has to live as long. `shelf`: a GrainShelf.
void review_looks(Mem *m, BodyOf *b, const void *glb, size_t n, void *shelf, unsigned threads);
static inline Tri3 review_tri(const Mesh *s, size_t t) {
    Tri3 o;
    for (size_t k = 0; k < 3; k++) o.p[k] = AT(s->at, AT(s->corners, t * 3 + k));
    return o;
}
/// Points spread evenly over triangles, the same each time, each with its triangle's way out.
typedef struct { V3 at, way; uint32_t tri; } BodySpot;
LIST(BodySpot, BodySpots);
BodySpots review_sprinkle(Mem *m, const Tri3 *tris, size_t n, size_t most_);
/// The parts a word means: a part's name, a material's, `body` (its own skin), `line 12`, or `all`. False: `why`.
bool review_find(Mem *m, Star *s, const BodyOf *b, const char *what, Ids *out, const char **why);
float review_size(const Mesh *s);                                 // its longest side
