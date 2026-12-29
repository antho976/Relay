// What this part asks of c/solid, whose words are the recipe's too: a file that knows both would know neither.
#include "solid/solid.h"

bool guise_form_fewer(Mem *m, const Mesh *of, size_t tris, Mesh *out);
bool guise_form_near(Mem *m, const Mesh *of, float off, Mesh *out);
V3s guise_form_ways(Mem *m, const Mesh *of);

bool guise_form_fewer(Mem *m, const Mesh *of, size_t tris, Mesh *out) { return !solid_fewer(m, of, tris, 0.f, out) && faces_of(out) > 0; }
bool guise_form_near(Mem *m, const Mesh *of, float off, Mesh *out) { return !solid_fewer(m, of, 0, off, out) && faces_of(out) > 0; }
V3s guise_form_ways(Mem *m, const Mesh *of) { return solid_normals(m, of); }
