// The one thing c/graft has of c/solid, whose names and the recipe's do not go together in one file.
#include "solid/solid.h"
void soup_box(Mem *m, Mesh *g);
void soup_box(Mem *m, Mesh *g) { solid_box_uv(m, g, 0, 1., (D2){{0., 0.}}); }
