// What is cut to a body or made on it: garments cut from its skin, shoes and gloves (make.rs, its parts "clothes" and "gloves", and what comes of
// them later on).
#pragma once
#include "fig/body.h"
#include "dress/fitted.h"
LIST(Mesh, FigMeshes);
/// cut: the garments' light meshes; fine: those for their pictures, `slot` a place in the names of what it is made of; on: shoes, then gloves.
typedef struct { FigMeshes cut; FineParts fine; Fitteds on; } Fits;
/// `hidden`: how far inside a garment that hides it each point of the skin is; empty when none does. under: the skin, NULL for none.
bool fig_clothes(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, Pose g, const Figure *under, FigSlot slot, uint32_t first, Floats *hidden, Fits *out, RSpan *at, const char **why);
bool fig_fitted(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, Pose g, const Figure *under, FigSlot slot, Fits *out, RSpan *at, const char **why);
/// Up to where a leg wants more faces for a boot that lies on it, and how long the longest may be there. False: for none.
bool fig_boot_top(Mem *m, const RFigureRecipe *r, const Figure *f, Pose g, float out[2]);
void fig_boot_finer(Mem *m, Figure *f, const float near[2]);
SharesList fig_fit_held(Mem *m, const Fits *fits, size_t which, const Mesh *mesh, Ats own);
/// A garment, by its mesh: how many parts were on when it was put on, how thick it is, whether it hides what is under it.
typedef struct { size_t mesh, nth; float thick; bool hide, legs; } FigWorn;                 // legs: trousers
LIST(FigWorn, FigWorns);
bool fig_trousers(const RShape *s);
/// The skin in shoes and gloves gives way to them and is covered by them; parts from `shod` on are theirs. Trousers go into a boot or lie over a shoe.
void fig_shod(Mem *m, const Fits *fits, FigWorns worn, Figure *f, Mesh *mesh, Hangs *skin, Ids part, uint32_t shod, Ids *covered, unsigned threads);
