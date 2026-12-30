// A part's clean mesh as an asset takes it: what .retopo() asks, with all a thinned part carries (net_thin in solid/net.c), so that whoever bakes and paints
// need not know which of the two it has.
#include "solid/net.h"
#include "retopo/in.h"

static bool turned_back(const Xf *a, Xf *o) {
    const double (*m)[4] = a->m, det = xf_size(a);
    if (!(fabs(det) > 1e-30) || !isfinite(det)) return false;
    for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) {
        const int a0 = (k + 1) % 3, a1 = (k + 2) % 3, b0 = (i + 1) % 3, b1 = (i + 2) % 3;
        o->m[i][k] = (m[a0][b0] * m[a1][b1] - m[a0][b1] * m[a1][b0]) / det;
    }
    for (int i = 0; i < 3; i++) o->m[i][3] = -(o->m[i][0] * m[0][3] + o->m[i][1] * m[1][3] + o->m[i][2] * m[2][3]);
    return true;
}
typedef struct { const Mesh *whole, *low; const Bvh *tree; const V2s *uv; const Floats *inner; V2s uvs; Floats inners; } Laying;
static void lay(void *of, size_t from, size_t to) {
    Laying *w = of;
    for (size_t f = from; f < to; f++) {
        const Tri3 t = tri3_at(w->low, f);
        Near n;
        const V3 mid = mul(add(add(t.p[0], t.p[1]), t.p[2]), 1.f / 3.f);
        const size_t g = bvh_nearest(w->tree, mid, FLT_MAX, &n) ? n.tri : 0;
        AT(w->inners, f) = w->inner ? AT(*w->inner, g) : 0.f;
        const Tri3 on = AT(w->tree->tris, g);
        for (size_t k = 0; k < 3; k++) {
            V2 u = {{0.f, 0.f}};
            if (w->uv) {
                const V3 s = net_shares(t.p[k], &on);
                for (size_t c = 0; c < 3; c++) for (int d = 0; d < 2; d++) u.c[d] += AT(*w->uv, g * 3 + c).c[d] * s.c[c];
            }
            AT(w->uvs, f * 3 + k) = u;
        }
    }
}
Why retopo_low(Mem *mem, const Mesh *made, const ShapeRows *rows, const Xf *lies, size_t tris, unsigned threads, Mesh *out) {
    Mem own;
    mem_open(&own);
    Why why = NULL;
    Xf back;
    Mesh m = mesh_triangulate(&own, made), low = {0};
    // Its middles and rings are said as it was when that was asked, before it was turned and put where it lies.
    if (lies) { if (turned_back(lies, &back)) mesh_move(&own, &m, &back); else lies = NULL; }
    RetopoAsk ask = {.tris = tris, .halves = !rows->halves ? -1 : rows->halves & 7, .sharp = (float)rows->sharp, .bend = (float)rows->curve, .threads = threads};
    for (size_t i = 0; i < rows->at.n && i < rows->r.n; i++) { const D3 p = AT(rows->at, i); PUSH(&own, ask.rings, ((RetopoRing){v3((float)p.c[0], (float)p.c[1], (float)p.c[2]), (float)AT(rows->r, i)})); }
    // Where it is marked "fine" it gets four times the faces, as when it is thinned.
    const Floats *fine = f32s(&m, MARK "fine");
    if (fine && fine->n == m.at.n) { SIZED(&own, ask.much, m.at.n); for (size_t i = 0; i < m.at.n; i++) AT(ask.much, i) = AT(*fine, i) > .1f ? 4.f : 1.f; }
    RetopoTold told;
    why = retopo_mesh(&own, &m, &ask, &low, &told);
    if (!why) {
        if (lies) { mesh_move(&own, &low, lies); mesh_move(&own, &m, lies); }
        const Bvh tree = solid_tree(&own, &m, threads);
        const V2s *uv = v2s(&m, "uv");
        const Floats *inner = f32s(&m, "inner");
        Laying w = {.whole = &m, .low = &low, .tree = &tree, .uv = uv && uv->n == m.corners.n ? uv : NULL, .inner = inner && inner->n == faces_of(&m) ? inner : NULL};
        const size_t n = faces_of(&low);
        SIZED(&own, w.uvs, n * 3);
        SIZED(&own, w.inners, n);
        share(n, 256, threads, lay, &w);
        const Mesh *from = &m;
        net_carry(&own, &from, 1, &low, .02f, threads);
        set_v2(&own, &low, "uv", BY_CORNER, w.uvs);
        set_f32(&own, &low, "inner", BY_FACE, w.inners);
        Floats worn = zeroes(&own, n), soft = {0};
        const Floats *edge = f32s(&low, MARK "edge");
        if (edge) for (size_t f = 0; f < n; f++) { const Tri t = tri_at(&low, f); worn.p[f] = (AT(*edge, t.v[0]) + AT(*edge, t.v[1]) + AT(*edge, t.v[2])) / 3.f; }
        set_f32(&own, &low, "wear", BY_FACE, worn);
        // Shaded smooth but for its sharp edges: as net_thin has it, and for its reasons.
        SIZED(&own, soft, n);
        FILL(soft, 1.f);
        const EdgeMap e = edges_of(&own, &low, threads);
        for (size_t i = 0; i < e.ends.n; i++) {
            uint32_t s[2];
            if (!edge_twins(&e, i, s)) continue;
            const V3 a = unit(face_way(&low, s[0])), b = unit(face_way(&low, s[1]));
            if (dot(a, b) >= .64f) continue;
            // A finger's end turns as much in one step where there are few faces; only what is sharp close by was an edge.
            const Edge x = AT(e.ends, i);
            const V3 p = AT(low.at, x.v[0]), q = AT(low.at, x.v[1]), mid = lerp(p, q, .5f), along = unit(sub(q, p));
            V3 on[2];
            for (int k = 0; k < 2; k++) {
                const V3 n = k ? b : a, c = corner_at(&low, s[k] * 3), d = corner_at(&low, s[k] * 3 + 1), f = corner_at(&low, s[k] * 3 + 2);
                V3 off = sub(mul(add(add(c, d), f), 1.f / 3.f), mid);
                off = unit(sub(off, mul(along, dot(off, along))));
                Near near;
                on[k] = n;
                if (bvh_nearest(&tree, add(mid, mul(off, len(sub(q, p)) * .08f)), FLT_MAX, &near)) { const Tri3 *t = &AT(tree.tris, near.tri); on[k] = unit(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0]))); }
            }
            if (dot(on[0], on[1]) < .64f) AT(soft, s[0]) = AT(soft, s[1]) = 0.f;
        }
        set_f32(&own, &low, "soft", BY_FACE, soft);
        *out = low;
        MEM_KEEP(mem, &own, MEM_ROOT(*out));
        return NULL;
    }
    why = solid_why(mem, "retopo(): %s", why);
    mem_close(&own);
    return why;
}
