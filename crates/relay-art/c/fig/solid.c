#include "fig/solid.h"
#include "solid/solid.h"
#include "model/model.h"

bool fig_thinned(Mem *m, const Mesh *of, size_t tris, Mesh *out, const char **why);
void fig_box_uv(Mem *m, Mesh *mesh);
Mesh fig_finished(Mem *m, const char *name, const Mesh *const *of, size_t n, double ao, double sharp, struct Hollows *kept, unsigned threads);

bool fig_posed(Mem *m, const Mesh *of, size_t tris, const V3s *poses, size_t n, Mesh *out, const char **why) { Why w = solid_fewer_posed(m, of, tris, poses, n, false, out); if (w) *why = w; return !w; }
bool fig_thinned(Mem *m, const Mesh *of, size_t tris, Mesh *out, const char **why) { Why w = solid_fewer(m, of, tris, 0.f, out); if (w) *why = w; return !w; }
void fig_box_uv(Mem *m, Mesh *mesh) { solid_box_uv(m, mesh, 0, 1., (D2){{0., 0.}}); }
Mesh fig_finished(Mem *m, const char *name, const Mesh *const *of, size_t n, double ao, double sharp, struct Hollows *kept, unsigned threads) {
    Mesh all = solid_joined(m, of, n);
    return finish_asset(m, name, &all, &(Done){.collide = COLLIDE_NO, .ao = ao, .sharp = sharp}, NULL, 0, kept, threads).mesh;
}
