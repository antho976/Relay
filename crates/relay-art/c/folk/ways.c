// Which way pictures lie on a mesh: by itself, for the words of c/tex and those of a recipe do not go together.
#include "paint/bake.h"
#include "folk/far.h"

void folk_ways(Mem *m, Mesh *mesh) {
    const Layer *uv = mesh_layer(mesh, "uv"); Data way = {.kind = OF_V3}, hand = {.kind = OF_F32};
    if (!uv || uv->data.kind != OF_V2 || !mesh_layer(mesh, "normal")) return;
    const V4s to = bake_tangents(m, mesh, uv->data.v2);
    for (size_t c = 0; c < to.n; c++) { PUSH(m, way.v3, v3(to.p[c].c[0], to.p[c].c[1], to.p[c].c[2])); PUSH(m, hand.f32, to.p[c].c[3]); }
    if (!mesh_set(m, mesh, "tangent", BY_CORNER, &way) || !mesh_set(m, mesh, "tangent_w", BY_CORNER, &hand)) give_up("a layer of another length");
}
