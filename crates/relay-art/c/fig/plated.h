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
/// The outer sides of the plates strapped on after so many parts of the recipe were; of one alone; and which one has this name, or NO_BONE.
Tri3s fig_plate_strapped(Mem *m, const RFigureRecipe *r, const FigPlates *l, size_t after);
Tri3s fig_plate_outer(const FigPlates *l, size_t which);
size_t fig_plate_named(const RFigureRecipe *r, const char *name);
/// What was cut from the skin, and what is sewn and does not swing, lies pressed under a plate strapped over it and goes with that: 1 for a point
/// nobody sees again. `after`, a point: how many parts a plate must have been put on after to do so, NO_BONE for none.
Flags fig_plate_pressed(Mem *m, const RFigureRecipe *r, const FigPlates *l, const Figure *f, const Mesh *mesh, Hangs *skin, Ats after, unsigned threads);
/// Marks in `covered`, the figure's own faces and then the mesh's, what they hide. `below`: of each mesh how many
/// parts a plate must have been put on after to hide it, NO_BONE for none; `turned`: of each face 1, or -1 for the inner side of a garment.
void fig_plate_hides(Mem *m, const RFigureRecipe *r, const FigPlates *l, const Figure *f, const Mesh *mesh, Hangs skin, Ids part, Ids side, Ats below, Floats turned, Flags *covered, unsigned threads);
void fig_plate_marks(Mem *m, const FigPlates *l, Mesh *mesh, Ids part);                                  // which lame of which each face is of
void fig_plate_stiff(Mem *m, const RFigureRecipe *r, Figure *f);                                         // last of all
