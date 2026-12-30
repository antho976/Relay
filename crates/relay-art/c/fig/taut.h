// Where what a body wears close is pulled as the body bends, and which way: for the ready materials that show it (mats/film.c) and any field of a
// recipe, `tex.mark("taut")` and `tex.mark("pull")`. Found only when a paint asks for it.
#pragma once
#include "rig/rig.h"

/// Lays both marks on a mesh that lies as the figure stands: in the armpits and before and behind them, in the groin, inside the elbows, behind the
/// knees; 0 elsewhere, and all over on one without arms and legs of those names.
void taut_marks(Mem *m, const Figure *f, Mesh *mesh);
/// The parts of the materials that `sheet` marks, by their slots: what is worn close as skin.
Bvh taut_sheet(Mem *m, const Mesh *mesh, const Flags *sheet, unsigned threads);
/// Draws in what lies right under such a sheet while it is painted: skin that comes a hair through it shades it in blots. `was`: where its points were.
bool taut_sunk(Mem *m, Mesh *mesh, const Bvh *over, const Flags *sheet, V3s *was);
