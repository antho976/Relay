// Between level.c and fall.c, which cannot read each other's headers.
#pragma once
#include "mesh/mesh.h"
#include "recipe/recipe.h"

typedef struct { const Mesh *mesh; const RTexts *mats; V3 at; } FallPiece;
/// An asset something is made of; `level`: what is entered or walked on, and never falls.
typedef struct { Text name; const Mesh *mesh; const RTexts *mats; const FallPiece *pieces; size_t n; bool level; } FallThing;
/// What one weighs and whether it stands; `mass` NULL and `of` NULL: by its materials.
Json level_weighed(Mem *m, const FallThing *t, const double *mass, const char *of, unsigned threads);
/// Whether a level holds as it stands, and what of it does not.
Json level_holds(Mem *m, RPlaceds placed, const FallThing *things, size_t n, double seconds, unsigned threads);
/// What is let go of, come to rest on what stands.
bool level_let_fall(Mem *m, RPlaceds stood, RFalls falls, const FallThing *things, size_t n, unsigned threads, RPlaceds *out, RTexts *said, RSpan *at, const char **why, const char **fix);
