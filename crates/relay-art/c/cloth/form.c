// The shapes cloth and its trims are made of beside cloth: src/shapes.rs's, by solid.h.
#include "cloth/cloth.h"
#include "mesh/mesh.h"
#include "solid/solid.h"

Why cloth_bar(Mem *m, D3s pts, double r, uint32_t seg, bool cap, bool closed, unsigned threads, Mesh *out);
Why cloth_tube(Mem *m, D3s pts, double r, uint32_t seg, bool closed, unsigned threads, Mesh *out);
Why cloth_lathe(Mem *m, D2s prof, uint32_t seg, Ids rim, unsigned threads, Mesh *out);
Why cloth_plate(Mem *m, D2s outer, const D2s *holes, size_t many, double t, unsigned threads, Mesh *out);
Why cloth_box(Mem *m, D3 size, double bev, uint32_t seg, unsigned threads, Mesh *out);
Why cloth_fewer(Mem *m, const Mesh *mesh, size_t tris, bool sewn, Mesh *out);

static Why made(Mem *m, const Shape *s, unsigned threads, Mesh *out) { Makers by = {.threads = threads}; return shape_mesh(m, s, &by, out); }
Why cloth_bar(Mem *m, D3s pts, double r, uint32_t seg, bool cap, bool closed, unsigned threads, Mesh *out) {
    Reals radii = {0};
    for (size_t i = 0; i < pts.n; i++) PUSH(m, radii, r);
    Shape s = {.is = SHAPE_TUBE, .tube = {.pts = pts, .radii = radii, .seg = seg, .cap = cap, .closed = closed}};
    return made(m, &s, threads, out);
}
Why cloth_tube(Mem *m, D3s pts, double r, uint32_t seg, bool closed, unsigned threads, Mesh *out) { return cloth_bar(m, pts, r, seg, true, closed, threads, out); }
Why cloth_lathe(Mem *m, D2s prof, uint32_t seg, Ids rim, unsigned threads, Mesh *out) {
    Shape s = {.is = SHAPE_LATHE, .lathe = {.prof = prof, .seg = seg, .rim = rim}};
    return made(m, &s, threads, out);
}
Why cloth_plate(Mem *m, D2s outer, const D2s *holes, size_t many, double t, unsigned threads, Mesh *out) {
    Flats in = {0};
    for (size_t i = 0; i < many; i++) PUSH(m, in, holes[i]);
    Shape s = {.is = SHAPE_SHEET, .sheet = {.outer = outer, .holes = in, .t = t, .seg = 1}};
    return made(m, &s, threads, out);
}
Why cloth_box(Mem *m, D3 size, double bev, uint32_t seg, unsigned threads, Mesh *out) {
    Shape s = {.is = SHAPE_BOX, .box = {size, bev, seg}};
    return made(m, &s, threads, out);
}
Why cloth_fewer(Mem *m, const Mesh *mesh, size_t tris, bool sewn, Mesh *out) { return sewn ? solid_fewer_sewn(m, mesh, tris, out) : solid_fewer_flat(m, mesh, tris, out); }
