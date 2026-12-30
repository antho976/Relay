#include "fig/solid.h"
#include "solid/solid.h"
#include "model/model.h"
#include "mesh/bvh.h"

bool fig_thinned(Mem *m, const Mesh *of, size_t tris, Mesh *out, const char **why);
void fig_box_uv(Mem *m, Mesh *mesh);
const char *rig_words(Mem *m, const char *how, ...) __attribute__((format(printf, 2, 3)));
Mesh fig_finished(Mem *m, const char *name, const Mesh *const *of, size_t n, double ao, double sharp, struct Hollows *kept, unsigned threads);

bool fig_posed(Mem *m, const Mesh *of, size_t tris, const V3s *poses, size_t n, Mesh *out, const char **why) { Why w = solid_fewer_posed(m, of, tris, poses, n, false, out); if (w) *why = w; return !w; }
bool fig_thinned(Mem *m, const Mesh *of, size_t tris, Mesh *out, const char **why) { Why w = solid_fewer(m, of, tris, 0.f, out); if (w) *why = w; return !w; }
// ---- a sparser version of a figure of many pieces (solid/sparse.c)
typedef struct { const V3s *poses; size_t n; float large; } Posed;
/// Of some of its faces, by the poses all of it was in: its corners say which point each was.
static Why posed_within(const Posed *w, Mem *m, const Mesh *mesh, size_t tris, float error, int loose, Mesh *out) {
    const Layer *was = mesh_layer(mesh, "was"); Mem own; V3s poses[FIG_MOST_POSES]; const size_t n = w->n < FIG_MOST_POSES ? w->n : FIG_MOST_POSES;
    if (!was || was->by != BY_CORNER || was->data.kind != OF_U32) return "a figure's face that does not say which points it had";
    mem_open(&own);
    for (size_t k = 0; k < n; k++) {
        V3s p = {0};
        SIZED(&own, p, mesh->at.n);
        for (size_t i = 0; i < p.n; i++) p.p[i] = mesh->at.p[i];
        for (size_t c = 0; c < mesh->corners.n; c++) AT(p, mesh->corners.p[c]) = AT(w->poses[k], AT(was->data.u32, c));
        SPOT(poses, k) = p;
    }
    const Why why = solid_fewer_within(m, mesh, tris, error, poses, n, loose, out);
    mem_close(&own);
    return why;
}
/// How much of the skin of one lies farther than a hundredth of its length from the other, whichever way that is more.
static double strayed(const Mesh *was, const Mesh *is, float large, unsigned threads) {
    const Mesh *of[2] = {was, is}; double worst = 0.; Mem own;
    mem_open(&own);
    for (int k = 0; k < 2; k++) {
        const Mesh *a = of[k]; const Bvh tree = bvh_new(&own, mesh_tri3s(&own, of[1 - k]->at, of[1 - k]->corners), threads); double all = 0., far = 0.;
        for (size_t f = 0; f < faces_of(a); f++) {
            const uint32_t *v = &AT(a->corners, f * 3); const V3 p = AT(a->at, v[0]), q = AT(a->at, v[1]), r = AT(a->at, v[2]); const double much = (double)len(cross(sub(q, p), sub(r, p))); Near n;
            all += much;
            if (!bvh_nearest(&tree, mul(add(add(p, q), r), 1.f / 3.f), large * .01f, &n)) far += much;
        }
        worst = most(worst, all > 0. ? far / all : 0.);
    }
    mem_close(&own);
    return worst;
}
/// As it was always done: its seams kept, as long as that reaches its number at all.
static Why posed_far(void *of, Mem *m, const Mesh *mesh, size_t tris, Mesh *out) {
    Why why = posed_within(of, m, mesh, tris, 0.f, 0, out);
    if (why || faces_of(out) <= tris) return why;
    const char *said = NULL; Mesh low = *out;
    return fig_thinned(m, &low, tris, out, &said) ? NULL : said;
}
/// Its seams kept, then along them, then over them, each only as far as it does no harm.
static Why posed_over(const Posed *w, Mem *m, const Mesh *mesh, size_t tris, Mesh *out) {
    static const struct { float off; int loose; } WAYS[] = {{.001f, 0}, {.001f, 1}, {.011f, 2}, {0.f, 2}};         // how far: of its longest side
    Mesh low = *mesh;
    for (size_t k = 0; k < sizeof WAYS / sizeof *WAYS && (!k || faces_of(&low) > tris); k++) {
        Mesh less;
        const Why why = posed_within(w, m, &low, tris, w->large * WAYS[k].off, WAYS[k].loose, &less);
        if (why) return why;
        low = less;
    }
    *out = low;
    return NULL;
}
/// What each of its faces is of, by the name it had before it was painted.
static Ids stuffs_of(const Mesh *of) {
    const Layer *l = mesh_layer(of, "named");
    if (!l) l = mesh_layer(of, "mat");
    return l && l->by == BY_FACE && l->data.kind == OF_U32 && l->data.u32.n == faces_of(of) ? l->data.u32 : (Ids){0};
}
/// Its hands, teeth and toes are mostly seams, and those do not go: one that had to come to few triangles gave them all it had left, and was a board with
/// hands. And two hairs of its brow that went gave each stuff a share of its own, a skirt what its wearer needed. So the shape says which way is best.
bool fig_sparser(Mem *m, const Mesh *of, size_t tris, const V3s *poses, size_t n, unsigned threads, bool *fair, Mesh *out, const char **why) {
    static const double FINE = .02;
    Box3 box;
    if (!mesh_box(of, &box)) { *why = "a figure of nothing has no sparser version"; return false; }
    const V3 e = sub(box.hi, box.lo); Posed w = {poses, n, mostf(mostf(e.c[0], e.c[1]), e.c[2])}; Mesh one;
    Why bad = solid_sparser(m, of, tris, posed_far, &w, stuffs_of(of), fair, out);
    if (bad) { *why = bad; return false; }
    double off = strayed(of, out, w.large, threads);
    for (int k = 0; k < 2 && off > FINE; k++) {
        if (!k && !*fair) continue;
        bad = k ? posed_over(&w, m, of, tris, &one) : posed_far(&w, m, of, tris, &one);
        if (bad) continue;
        const double now = strayed(of, &one, w.large, threads);
        if (now >= off) continue;
        off = now; *out = one; *fair = false;
    }
    return true;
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
