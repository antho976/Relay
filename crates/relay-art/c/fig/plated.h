// Armour on a figure: src/rig/make.rs, "plates", and what they do to what is under them. The plates themselves are c/dress's.
#pragma once
#include "fig/wear.h"
#include "fig/spare.h"
#include "rig/mount.h"
/// `size`: how large the body is, a person 1; `first`: which mesh the first of them is. What they are is for plated.c: c/dress's words clash with c/human's.
typedef struct { void *made; size_t n, first; float size; } FigPlates;

/// Puts the plates after the meshes there are, and the bones that carry them into `f`. `on`: which of those meshes lie on the skin.
bool fig_plated(Mem *m, const RFigureRecipe *r, const FigNeeds *n, const PlaceAsk *places, float size, Figure *f, Pose g, const Figure *under, FigSlot slot, FigMeshes *meshes, Flags on, FigWholes *whole, FigPlates *out, RSpan *at, const char **why);
SharesList fig_plate_held(Mem *m, const FigPlates *l, size_t which, const Mesh *mesh, Ats own);           // what points of a plate hang on
/// What was cut from the skin lies pressed under a plate strapped over it and goes with that: 1 for a point nobody sees again.
Flags fig_plate_pressed(Mem *m, const RFigureRecipe *r, const FigPlates *l, const Figure *f, const Mesh *mesh, Hangs *skin, Flags of, unsigned threads);
/// Marks in `covered`, the figure's own faces and then the mesh's, what they hide. `shod`: the first mesh that is no part of the skin or cut from it.
void fig_plate_hides(Mem *m, const RFigureRecipe *r, const FigPlates *l, const Figure *f, const Mesh *mesh, Hangs skin, Ids part, Ids side, size_t shod, Flags *covered, unsigned threads);
void fig_plate_marks(Mem *m, const FigPlates *l, Mesh *mesh, Ids part);                                  // which lame of which each face is of
void fig_plate_stiff(Mem *m, const RFigureRecipe *r, Figure *f);                                         // last of all
