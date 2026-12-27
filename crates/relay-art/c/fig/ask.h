// Whole figures from a recipe, as files: for who knows the words of c/make, which are not those of c/rig, so none of these are here.
//
//   FigFiles files = {0};
//   if (!fig_files(m, recipe, &ask, &files, &at, &why)) ..
#pragma once
#include "file/bytes.h"
#include "mesh/mesh.h"
#include "stuff/said.h"
#include "fig/paint.h"
#include "stuff/stuff.h"
#include "fig/built.h"

struct Hollows; struct HeadLore;
/// What is made elsewhere; fig/body.h has the words for it. `run`: whose recipe it is, for "did you mean".
typedef struct FigAsk {
    void *of; unsigned threads; Star *run;
    const struct HeadLore *(*lore)(void *of);
    bool (*part)(void *of, Mem *m, const RPart *p, const char *asset, uint32_t index, uint32_t slot, uint32_t inner, Mesh *out, const char **why);
    bool (*shape)(void *of, Mem *m, const RShape *s, Mesh *out, const char **why);
    bool (*bytes)(void *of, Text path, Bytes *out, const char **name);      // a file that was read and its name without its end; may be NULL
    struct Hollows *hollows;
    const FigPaint *paint;
    const StuffHelp *stuffs;
    const FigShop *shop;
    struct FigCloths *cloths;                                               // what falls on its bodies (fig/fallen.h, made of this very ask)
} FigAsk;
/// The model in a file of any kind, for who asks for no more of it, and its materials.
bool fig_mesh_in(Mem *m, const uint8_t *p, size_t n, const char *name, Mesh *out, FigNotes *mats, const char **why);
typedef struct { const char *name; Bytes b; } FigFile;
LIST(FigFile, FigFiles);
/// `<name>.glb` and `<name>_LOD1.glb` and on, put to `out`. notes: what the figure says of itself.
bool fig_files(Mem *m, const RFigureRecipe *r, const FigAsk *ask, FigFiles *out, FigNotes *notes, RSpan *at, const char **why);
