// What of paint is made elsewhere (c/make/figure.c), in words that go with a recipe's and a figure's and with those of c/paint.
#pragma once
#include "stuff/said.h"
#include "mesh/mesh.h"
#include "fig/maps.h"

LIST(const char *, FigNotes);
LIST(D2s, FigLoops);
/// What a model's pictures are made from when that is more than the model: parts from `own` on are laid over the others.
typedef struct { const Mesh *mesh; const FigNotes *mats; uint32_t own; } FigHigh;
/// paint: lays a mesh out and paints it, whose `mats` may become others (sheet_apply); the marks of a skin in its coats have what is asked (Marked,
/// stuff/marked.h) as `made`. tones: the colour a paint has at places of a mesh. The rest is of model/text.rs, as hide.h asks it.
typedef struct {
    void *of;
    /// For a quick look, or a picture that shows less of it: how large it is painted, by the figure as it was made.
    void (*sized)(void *of, Mem *m, RTexture *t, const RFigureRecipe *r, const Mesh *mesh, const FigNotes *mats);
    bool (*paint)(void *of, Mem *m, const char *name, Mesh *mesh, FigNotes *mats, const RTexture *t, const FigHigh *high, double shade, FigMaps *out, const char **why);
    bool (*tones)(void *of, Mem *m, const RMat *mat, const Mesh *mesh, V3s at, V3s up, V3s *out);
    bool (*tone)(void *of, const RMat *mat, D3 *out);
    bool (*regions)(void *of, Mem *m, FigLoops loops, FigLoops *out);
    bool (*svg)(void *of, Mem *m, const char *path, FigLoops *out, const char **why);
    bool (*text)(void *of, Mem *m, const char *words, const char *font, FigLoops *out, const char **why);
    /// The parts of `texture(high=)`, as fine as they are; `names`: what its slots are called, those of `mats` first. Their `part` is by their order.
    bool (*high)(void *of, Mem *m, const char *name, const RTexture *t, const FigNotes *mats, double sharp, Mesh *out, FigNotes *names, RSpan *at, const char **why);
} FigPaint;
