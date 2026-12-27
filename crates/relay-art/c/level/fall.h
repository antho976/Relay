// Between level.c and fall.c, which cannot read each other's headers.
#pragma once
#include "mesh/mesh.h"
#include "recipe/recipe.h"

typedef struct { const Mesh *mesh; const RTexts *mats; V3 at; } FallPiece;
/// An asset something is made of; `level`: what is entered or walked on, and never falls.
typedef struct { Text name; const Mesh *mesh; const RTexts *mats; const FallPiece *pieces; size_t n; bool level; } FallThing;
/// What is let go of, come to rest on what stands.
bool level_let_fall(Mem *m, RPlaceds stood, RFalls falls, const FallThing *things, size_t n, unsigned threads, RPlaceds *out, RTexts *said, RSpan *at, const char **why, const char **fix);
