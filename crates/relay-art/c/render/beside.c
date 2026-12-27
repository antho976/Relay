// See beside.h.
#include "render/beside.h"
#include <float.h>
#include <math.h>

Box3 around_box(const V3s *at, const Xf *put) {
    Box3 o = {v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)};
    for (size_t i = 0; i < at->n; i++) { V3 p = xf_point(put, at->p[i]); o.lo = lower(o.lo, p); o.hi = upper(o.hi, p); }
    return o;
}
static float size_of(const Box3 *x) { float o = 1.f; for (int k = 0; k < 3; k++) o *= mostf(x->hi.c[k] - x->lo.c[k], 0.f) + .02f; return o; }
bool around_same(const Box3 *a, const Box3 *b) {
    float both = 1.f;
    for (int k = 0; k < 3; k++) both *= mostf(leastf(a->hi.c[k], b->hi.c[k]) - mostf(a->lo.c[k], b->lo.c[k]) + .02f, 0.f);
    return both / leastf(size_of(a), size_of(b)) > .5f;
}

Mesh around_mesh(Mem *m, const Mesh *a, unsigned threads) {
    Mem own;
    mem_open(&own);
    Mesh o = mesh_weld(m, a, 1e-6f, threads);
    size_t faces = faces_of(&o), all = o.corners.n;
    V3s ways = {0};
    SIZED(&own, ways, faces);
    // The faces at each point, one after another, in their order.
    Ids first = {0}, at = {0}, next = {0};
    SIZED(&own, first, o.at.n + 1);
    FILL(first, 0);
    SIZED(&own, at, all);
    for (size_t f = 0; f < faces; f++) ways.p[f] = face_way(&o, f);
    for (size_t c = 0; c < all; c++) AT(first, (size_t)o.corners.p[c] + 1)++;
    for (size_t i = 1; i < first.n; i++) first.p[i] += first.p[i - 1];
    SIZED(&own, next, first.n);
    copy(next.p, first.p, first.n * sizeof *first.p);
    for (size_t f = 0; f < faces; f++) for (size_t c = AT(o.from, f); c < AT(o.from, f + 1); c++) AT(at, AT(next, AT(o.corners, c))++) = (uint32_t)f;
    Data normal = {.kind = OF_V3}, mat = {.kind = OF_U32};
    normal.v3 = (V3s){0};
    mat.u32 = (Ids){0};
    SIZED(m, normal.v3, all);
    SIZED(m, mat.u32, faces);
    FILL(mat.u32, 0);
    for (size_t f = 0; f < faces; f++) for (size_t c = AT(o.from, f); c < AT(o.from, f + 1); c++) {
        uint32_t v = AT(o.corners, c);
        V3 n = unit(ways.p[f]), sum = v3(0.f, 0.f, 0.f);
        for (size_t k = AT(first, v); k < AT(first, (size_t)v + 1); k++) { V3 w = AT(ways, AT(at, k)); if (dot(unit(w), n) > .8f) sum = add(sum, w); }
        AT(normal.v3, c) = unit(sum);
    }
    if (!mesh_set(m, &o, "normal", BY_CORNER, &normal) || !mesh_set(m, &o, "mat", BY_FACE, &mat)) give_up("layers of another length than the mesh");
    mem_close(&own);
    return o;
}
