// What a game gets of forged things on a painted figure is light; the whole of them is in its pictures (src/rig/make.rs, `few` and `whole`).
// By itself, as c/forge's words clash with others that body.c needs.
#pragma once
#include "fig/wear.h"
/// The whole of a mesh that is light now: which one it is, or UINT32_MAX for what is laid on others and is in their pictures alone.
typedef struct { uint32_t k; Mesh mesh; } FigWhole;
LIST(FigWhole, FigWholes);
#define FIG_NOWHERE (UINT32_MAX - 1)
bool fig_spares(const RFigureRecipe *r);                       // whether its forged things are to be light
void fig_spare_part(Mem *m, const RShape *s, uint32_t k, Mesh *made, FigWholes *whole);                    // nothing, for what is not forged
/// Stitches and wire laid on the rest of a kit go into the pictures of that. `on`: what holds each mesh, a bone or UINT32_MAX for the skin.
void fig_spare_laid(Mem *m, FigWholes *whole, FigMeshes *meshes, Ids on, size_t first, unsigned threads);
/// Each whole, a material at a time, for the pictures of `f`. `names`: the materials their slots are of.
void fig_spare_fine(Mem *m, const FigWholes *whole, const Words *names, Figure *f, double sharp, struct Hollows *kept, unsigned threads);
