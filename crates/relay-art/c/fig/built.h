// An asset of the recipe as it was built, for what hangs on a figure and what is let go. In no words but a mesh's and a recipe's, so that who
// makes assets (c/make) and who hangs them (c/physics) can both read it.
#pragma once
#include "mesh/mesh.h"
#include "stuff/said.h"
#include "fig/maps.h"
#include "fig/paint.h"

typedef struct { Mesh mesh; FigNotes mats; V3 at; } FigPiece;
LIST(FigPiece, FigPieces);
typedef struct { const char *name; Mesh mesh; FigNotes mats; FigPieces pieces; FigMaps maps; RStuffs worn; bool level; } FigBuilt;      // level: never falls
typedef struct {
    void *of;
    /// An asset by its name: false with nothing in `why` where the recipe makes none of that name.
    bool (*built)(void *of, Mem *m, const char *name, FigBuilt *out, RSpan *at, const char **why);
    /// A tube through these points as an asset of one part, of `mat`, with no shade and edges of 50 degrees.
    bool (*link)(void *of, Mem *m, const char *name, Text mat, D3s pts, double r, uint32_t seg, bool closed, FigBuilt *out, const char **why);
} FigShop;
