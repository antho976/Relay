// What is reviewed, whatever it is, as triangles that each know the part they are of; and each part with a name a person would give it,
// read off the recipe's own line (`a.add(plate_l, "Gold")` is `plate_l`). The C of src/review/body.rs.
//
// Handed in: the finished model, as whoever makes it has it (its mesh with the layers "part" and "mat", its materials' names, their looks
// read from its file). A figure makes one in bones.h.
#pragma once
#include "mesh/mesh.h"
#include "recipe/recipe.h"
#include "render/material.h"

typedef enum { BODY_OWN, BODY_CLOTH, BODY_SOLID } BodyKind;
/// `line`: of the recipe, 0 where none is known; `by`: the one outside every def that led there, or 0. `bone`: the one that holds all of it, or -1.
typedef struct { const char *name, *mat; BodyKind kind; uint32_t line, col, by; Ids tris; int64_t bone; } BodyPiece;
LIST(BodyPiece, BodyPieces);
LIST(const char *, BodyNames);
struct Figure;
/// What else a material's file says: its picture of shade (red), or the file that lies in; whether it is seen from both sides.
typedef struct { MatLaid ao; const uint8_t *ao_file; size_t ao_long; bool both; } BodyMore;
LIST(BodyMore, BodyMores);
/// `part`, `region`: of each triangle. `looks`: its materials, ready; `more`: of each of those, or none; `painted`: its recipe painted it, so its colour layer is no colour. `figure`: whose
/// it is, or NULL for a thing without bones; `mesh` is it at rest.
typedef struct { const char *name; const Mesh *mesh; BodyPieces parts; Ids part; Flags region; BodyNames regions, mats; Materials looks; BodyMores more; bool painted; const struct Figure *figure; } BodyOf;
/// `r`: its recipe, or NULL for a model of a file; `text`: the recipe's.
BodyOf review_asset(Mem *m, const char *name, const Mesh *mesh, const char *const *mats, size_t n, const RAssetRecipe *r, Text text);
/// Its looks, off the .glb it is made into, whose pictures lie in it: that file has to live as long. `shelf`: a GrainShelf.
void review_looks(Mem *m, BodyOf *b, const void *glb, size_t n, void *shelf, unsigned threads);
void review_names(Mem *m, BodyOf *b, Text text);                  // gives its parts their names, for who makes a body
/// A time of a clip; no `clip`: at rest. As a question says it: the first clip's with only a time.
typedef struct { const char *clip; float time; } ReviewWhen;
ReviewWhen review_when(Mem *m, const BodyOf *b, const Json *q);
/// A body as it stands then, and where each of its bones is.
typedef struct { const Mesh *mesh; V3s bones; } ReviewStand;
bool review_stand(Mem *m, Star *s, const BodyOf *b, ReviewWhen at, unsigned threads, ReviewStand *out, const char **why);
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
