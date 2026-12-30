// What does not move: a solid's pieces, by what hangs together in it, taken out or left.
#include "recipe/recipe.h"
#include "open/in.h"

static uint32_t root(Ids *of, uint32_t v) { while (AT(*of, v) != v) { of->p[v] = AT(*of, of->p[v]); v = of->p[v]; } return v; }
typedef struct { float size; Box3 box; uint32_t root; } Shell;
LIST(Shell, Shells);
static int by_size(const void *a, const void *b) {
    const Shell *x = a, *y = b;
    // Four legs of one size: from left to right, from front to back, from below up, whichever was made first.
    if (fabsf(x->size - y->size) > 1e-4f * (x->size + y->size)) return x->size > y->size ? -1 : 1;
    for (int k = 0; k < 3; k++) { const float p = x->box.lo.c[k] + x->box.hi.c[k], q = y->box.lo.c[k] + y->box.hi.c[k]; if (fabsf(p - q) > 1e-3f * (x->size + y->size)) return p < q ? -1 : 1; }
    return (x->root > y->root) - (x->root < y->root);
}
Ids open_shells(Mem *m, const Mesh *g, OpenBoxes *boxes) {
    Mem own; Ids of = {0}, o = {0}, at = {0}; Shells all = {0}; const size_t faces = faces_of(g);
    mem_open(&own);
    const Ids same = open_same(&own, g->at);
    for (size_t v = 0; v < g->at.n; v++) PUSH(&own, of, (uint32_t)v);
    for (size_t t = 0; t < faces; t++) for (uint32_t c = g->from.p[t] + 1; c < g->from.p[t + 1]; c++) { const uint32_t a = root(&of, AT(same, AT(g->corners, g->from.p[t]))), b = root(&of, AT(same, AT(g->corners, c))); if (a != b) of.p[a > b ? a : b] = a < b ? a : b; }
    SIZED(&own, at, g->at.n);
    FILL(at, UINT32_MAX);
    for (size_t t = 0; t < faces; t++) for (uint32_t c = g->from.p[t]; c < g->from.p[t + 1]; c++) {
        const uint32_t v = AT(g->corners, c), r = root(&of, AT(same, v)); const V3 p = AT(g->at, v);
        if (AT(at, r) == UINT32_MAX) { at.p[r] = (uint32_t)all.n; PUSH(&own, all, ((Shell){0.f, {p, p}, r})); }
        Box3 *b = &all.p[at.p[r]].box;
        for (int k = 0; k < 3; k++) { b->lo.c[k] = leastf(b->lo.c[k], p.c[k]); b->hi.c[k] = mostf(b->hi.c[k], p.c[k]); }
    }
    for (size_t i = 0; i < all.n; i++) all.p[i].size = len(sub(all.p[i].box.hi, all.p[i].box.lo));
    if (all.n) qsort(all.p, all.n, sizeof *all.p, by_size);
    for (size_t i = 0; i < all.n; i++) { AT(at, all.p[i].root) = (uint32_t)i; if (boxes) PUSH(m, *boxes, all.p[i].box); }
    for (size_t t = 0; t < faces; t++) PUSH(m, o, g->from.p[t + 1] > g->from.p[t] ? AT(at, root(&of, AT(same, g->corners.p[g->from.p[t]]))) : 0);
    mem_close(&own);
    return o;
}
size_t open_nearest(const OpenBoxes *boxes, V3 at) {
    float far = FLT_MAX, size = FLT_MAX; size_t best = 0;
    for (size_t i = 0; i < boxes->n; i++) {
        const Box3 *b = &boxes->p[i]; float d = 0.f; const float s = len(sub(b->hi, b->lo));
        for (int k = 0; k < 3; k++) { const float x = mostf(mostf(b->lo.c[k] - at.c[k], at.c[k] - b->hi.c[k]), 0.f); d += x * x; }
        if (d < far - 1e-12f || (d <= far && s < size)) { far = d; size = s; best = i; }
    }
    return best;
}
OpenWhy open_pieces(Mem *m, const Mesh *solid, Ids which, const OpenWhat *w, bool rest, unsigned threads, Mesh *out) {
    Mem own; OpenBoxes boxes = {0}; Flags in = {0}, some = {0}; OpenWhy why = NULL; const bool cut = w && (w->boxed || w->round);
    mem_open(&own);
    Mesh g = cut && solid->corners.n != faces_of(solid) * 3 ? mesh_triangulate(&own, solid) : *solid;
    const Ids of = open_shells(&own, &g, &boxes);
    if (!boxes.n) { mem_close(&own); return "there is nothing of it"; }
    SIZED(&own, some, boxes.n);
    FILL(some, which.n == 0);
    for (size_t i = 0; i < which.n; i++) {
        if (which.p[i] >= boxes.n) { why = rig_words(m, "it has %zu piece%s, and no number %u", boxes.n, boxes.n == 1 ? "" : "s", which.p[i] + 1); mem_close(&own); return why; }
        some.p[which.p[i]] = 1;
    }
    if (cut) {
        // One bone holds all of it, so that it is cut as a body is.
        Figure f = {.name = "", .mesh = g}; OpenWhat what = {.boxed = w->boxed, .box = w->box, .round = w->round, .at = w->at, .r = w->r, .parts = UINT32_MAX}; Data d = {.kind = OF_U32}; static const char PIECE[] = "open piece";
        PUSH(&own, f.joints, ((Joint){"root", NO_BONE, TRS_HERE}));
        for (size_t v = 0; v < g.at.n; v++) PUSH(&own, f.skin, rig_whole(0));
        f.mesh.layers = COPY_OF(&own, g.layers);
        d.u32 = of;
        open_layer(&own, &f.mesh, PIECE, BY_FACE, d);
        if ((why = open_split(&own, &f, &what, threads, &in))) { why = rig_words(m, "%s", why); mem_close(&own); return why; }
        const Ids now = *open_ids(&f.mesh, PIECE, BY_FACE);
        for (size_t t = 0; t < in.n; t++) in.p[t] = in.p[t] && AT(some, AT(now, t));
        g = f.mesh;
        Layers l = {0};
        for (size_t i = 0; i < g.layers.n; i++) if (strcmp(g.layers.p[i].name, PIECE)) PUSH(&own, l, g.layers.p[i]);
        g.layers = l;
    } else for (size_t t = 0; t < of.n; t++) PUSH(&own, in, AT(some, of.p[t]));
    size_t n = 0;
    for (size_t t = 0; t < in.n; t++) { in.p[t] = (in.p[t] != 0) != rest; n += in.p[t]; }
    if (!n) { mem_close(&own); return rest ? "nothing of it is left: that is all there is" : "there is nothing of it at that place"; }
    Mesh kept = mesh_keep(&own, &g, in);
    if (cut) {
        // Where it was cut it ends now, and is closed; where it was open before it stays so.
        const Ids was = open_same(&own, g.at), same = open_same(&own, kept.at); const OpenRings cuts = open_rings(&own, &g, was, in), all = open_borders(&own, &kept, same); OpenRings mine = {0};
        for (size_t i = 0; i < all.n; i++) {
            bool is = false;
            for (size_t k = 0; k < cuts.n && !is; k++) for (size_t j = 0; j < cuts.p[k].n && !is; j++) is = !memcmp(&g.at.p[cuts.p[k].p[j]], &kept.at.p[all.p[i].p[0]], sizeof(V3));
            if (is) PUSH(&own, mine, all.p[i]);
        }
        kept = open_lidded(&own, &kept, &mine, NULL);
    }
    *out = mesh_copy(m, &kept);
    mem_close(&own);
    return NULL;
}
static V3 near3(D3 v) { return v3((float)v.c[0], (float)v.c[1], (float)v.c[2]); }
OpenWhy open_loose(Mem *m, const Mesh *solid, const ROpenPieces *p, unsigned threads, Mesh *out) {
    OpenWhat w = {.parts = UINT32_MAX}; Ids which = p->which;
    if (p->within.n == 2) {
        const V3 a = near3(p->within.p[0]), b = near3(p->within.p[1]);
        w.boxed = true;
        for (int k = 0; k < 3; k++) { w.box.lo.c[k] = leastf(a.c[k], b.c[k]); w.box.hi.c[k] = mostf(a.c[k], b.c[k]); }
    }
    if (p->at.is && p->r > 0.) { w.round = true; w.at = near3(p->at.v); w.r = (float)p->r; }
    else if (p->at.is) { OpenBoxes boxes = {0}; (void)open_shells(m, solid, &boxes); which = (Ids){0}; PUSH(m, which, (uint32_t)open_nearest(&boxes, near3(p->at.v))); }
    const OpenWhy why = open_pieces(m, solid, which, &w, p->rest, threads, out);
    return why ? rig_words(m, "take(): %s", why) : NULL;
}
void open_bounds(Mem *m, const Mesh *of, V3s *lo, V3s *hi) {
    OpenBoxes boxes = {0};
    (void)open_shells(m, of, &boxes);
    for (size_t i = 0; i < boxes.n; i++) { PUSH(m, *lo, boxes.p[i].lo); PUSH(m, *hi, boxes.p[i].hi); }
}
