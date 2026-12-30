#include "fig/solid.h"
#include "solid/solid.h"
#include "model/model.h"

bool fig_thinned(Mem *m, const Mesh *of, size_t tris, Mesh *out, const char **why);
void fig_box_uv(Mem *m, Mesh *mesh);
const char *rig_words(Mem *m, const char *how, ...) __attribute__((format(printf, 2, 3)));
Mesh fig_finished(Mem *m, const char *name, const Mesh *const *of, size_t n, double ao, double sharp, struct Hollows *kept, unsigned threads);

bool fig_posed(Mem *m, const Mesh *of, size_t tris, const V3s *poses, size_t n, Mesh *out, const char **why) { Why w = solid_fewer_posed(m, of, tris, poses, n, false, out); if (w) *why = w; return !w; }
bool fig_thinned(Mem *m, const Mesh *of, size_t tris, Mesh *out, const char **why) { Why w = solid_fewer(m, of, tris, 0.f, out); if (w) *why = w; return !w; }
// ---- a sparser version of a figure of many pieces (solid/sparse.c)
typedef struct { const V3s *poses; size_t n; } Posed;
/// Of some of its faces, by the poses all of it was in: its corners say which point each was.
static Why posed_far(void *of, Mem *m, const Mesh *mesh, size_t tris, Mesh *out) {
    const Posed *w = of; const Layer *was = mesh_layer(mesh, "was"); Mem own; V3s poses[FIG_MOST_POSES]; const char *why = NULL; const size_t n = w->n < FIG_MOST_POSES ? w->n : FIG_MOST_POSES;
    if (!was || was->by != BY_CORNER || was->data.kind != OF_U32) return "a figure's face that does not say which points it had";
    mem_open(&own);
    for (size_t k = 0; k < n; k++) {
        V3s p = {0};
        SIZED(&own, p, mesh->at.n);
        for (size_t i = 0; i < p.n; i++) p.p[i] = mesh->at.p[i];
        for (size_t c = 0; c < mesh->corners.n; c++) AT(p, mesh->corners.p[c]) = AT(w->poses[k], AT(was->data.u32, c));
        SPOT(poses, k) = p;
    }
    Mesh low, lower_;
    bool ok = fig_posed(m, mesh, tris, poses, n, &low, &why);
    if (ok && faces_of(&low) > tris) { ok = fig_thinned(m, &low, tris, &lower_, &why); if (ok) low = lower_; }
    if (ok) *out = low;
    mem_close(&own);
    return ok ? NULL : why;
}
/// What each of its faces is of, by the name it had before it was painted.
static Ids stuffs_of(const Mesh *of) {
    const Layer *l = mesh_layer(of, "named");
    if (!l) l = mesh_layer(of, "mat");
    return l && l->by == BY_FACE && l->data.kind == OF_U32 && l->data.u32.n == faces_of(of) ? l->data.u32 : (Ids){0};
}
bool fig_sparser(Mem *m, const Mesh *of, size_t tris, const V3s *poses, size_t n, bool *fair, Mesh *out, const char **why) {
    Posed w = {poses, n};
    const Why bad = solid_sparser(m, of, tris, posed_far, &w, stuffs_of(of), fair, out);
    if (bad) *why = bad;
    return !bad;
}
const char *fig_lost(Mem *m, const Mesh *was, const Mesh *is, const char *const *names, size_t many, size_t lod, unsigned threads) {
    Mem own; const SolidGone *worst = NULL; const char *said = NULL;
    mem_open(&own);
    const SolidGones g = solid_gone(&own, was, is, stuffs_of(was), threads);
    for (size_t i = 0; i < g.n; i++) if (g.p[i].share >= .5 && g.p[i].kind < many && (!worst || g.p[i].share * g.p[i].of_all > worst->share * worst->of_all)) worst = &g.p[i];
    if (worst) said = rig_words(m, "LOD%zu, %zu triangles, has lost %.0f%% of %s, such as at (%.3g, %.3g, %.3g)", lod, faces_of(is), worst->share * 100., names[worst->kind],
        (double)worst->at.c[0], (double)worst->at.c[1], (double)worst->at.c[2]);
    mem_close(&own);
    return said;
}
void fig_box_uv(Mem *m, Mesh *mesh) { solid_box_uv(m, mesh, 0, 1., (D2){{0., 0.}}); }
Mesh fig_finished(Mem *m, const char *name, const Mesh *const *of, size_t n, double ao, double sharp, struct Hollows *kept, unsigned threads) {
    Mesh all = solid_joined(m, of, n);
    return finish_asset(m, name, &all, &(Done){.collide = COLLIDE_NO, .ao = ao, .sharp = sharp}, NULL, 0, kept, threads).mesh;
}
