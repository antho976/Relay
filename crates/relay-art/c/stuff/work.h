// The end of src/tex/sewn.rs in C: the coats that sew a cloth or a leather, for the materials that are made of either.
#pragma once
#include "recipe/recipe.h"

/// 1 on what is no garment: only there is wear found by how sharp an edge is. A fold is none.
RField sewn_loose(Mem *m);
/// 1 near a garment's hems, cuffs and pockets, where hands and the ground are, a fifth elsewhere on it; 1 on all else.
RField sewn_handled(Mem *m);
/// How a material is sewn, in metres: how thick the cloth is where it is turned in; a stitch, what is between two, and the thread's width;
/// the rows at a seam, so far from it; a second row beside that of a hem (0 for none), so far in; how deep the puckers are, and how wide;
/// rubbed on its ridges: the colour there, and how much, 0 to 1.
typedef struct { D3 thread; double thick, length, gap, wide; const double *seams; size_t rows; double second, pucker, size; D3 pale; double much; } SewnWork;
/// They are put behind what is in `out`.
void sewn_coats(Mem *m, const SewnWork *w, D3 dark, RLayers *out);
