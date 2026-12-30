#include "paint/curve.h"
#include "paint/rim.h"
#define NONE UINT32_MAX

/// The lowest rays stand a sixth above the face: by less than this from step to step none meets the next.
static const float FLAT_STEP = 0.12f;
/// A third of the way along the edge from `a` by `e`, on the smooth form there: `n` is the face's own direction, `o` the other face's. Where those
/// differ the edge is a hard one, and goes on along both.
static V3 bent(V3 a, V3 e, V3 n, const V3 *o) {
    V3 way = sub(e, mul(n, dot(e, n)));
    if (o && dot(n, *o) < 0.995f) {
        const V3 t = cross(n, *o);
        if (len(t) < 0.05f) return add(a, mul(e, 1.f / 3.f));
        const V3 u = unit(t);
        way = mul(u, dot(u, e));
    }
    // A direction that has nothing to do with the face is no bend.
    if (len(way) < len(e) * 0.7f) way = e;
    return add(a, mul(way, 1.f / 3.f));
}
static float between_ways(V3 a, V3 b) { return acosf(withinf(dot(unit(a), unit(b)), -1.f, 1.f)); }
Curved smoothed_new(Mem *m, const Model *model, float reach, unsigned threads) {
    Curved out = {0};
    const Mesh *mesh = model->mesh;
    if (!model->normal) return out;
    Mem own;
    mem_open(&own);
    const Ids mate = rim_mates(&own, mesh, threads);
    size_t left = (size_t)1 << 21;
    SIZED(m, out.of, faces_of(mesh));
    FILL(out.of, NONE);
    for (uint32_t f = 0; f < faces_of(mesh); f++) {
        const uint32_t *v = SPAN(mesh->corners, (size_t)f * 3, 3);
        const V3 *n = &model->normal[(size_t)f * 3];
        V3 p[3], thirds[3][2];
        float turn = 0.f, longest = 0.f;
        for (int k = 0; k < 3; k++) p[k] = AT(mesh->at, v[k]);
        for (int k = 0; k < 3; k++) {
            const int j = (k + 1) % 3;
            const V3 e = sub(p[j], p[k]);
            const uint32_t d = AT(mate, f * 3 + (uint32_t)k);
            const V3 *o[2] = {NULL, NULL};
            if (d != NONE) {
                const uint32_t d2 = d % 3 == 2 ? d - 2 : d + 1;
                const V3 q = AT(mesh->at, AT(mesh->corners, d));
                const bool same = len(sub(q, p[k])) < len(sub(q, p[j]));
                o[0] = &model->normal[same ? d : d2];
                o[1] = &model->normal[same ? d2 : d];
            }
            const float l = len(e);
            longest = mostf(longest, l);
            thirds[k][0] = bent(p[k], e, n[k], o[0]);
            thirds[k][1] = bent(p[j], mul(e, -1.f), n[j], o[1]);
            if (l > 1e-7f) turn = mostf(turn, between_ways(e, sub(thirds[k][0], p[k])) + between_ways(e, sub(p[j], thirds[k][1])));
        }
        // What is small beside the reach is met by few rays, whatever it does.
        if (!(turn > 0.03f) || longest < reach * 0.1f) continue;
        const uint32_t steps = (uint32_t)withinf(ceilf(turn / FLAT_STEP), 2.f, 10.f);
        if (steps * steps > left) break;
        left -= steps * steps;
        Patch x = {{p[0], p[1], p[2], thirds[0][0], thirds[0][1], thirds[1][0], thirds[1][1], thirds[2][0], thirds[2][1], {{0.f, 0.f, 0.f}}}, steps, 0.f};
        V3 mid = {{0.f, 0.f, 0.f}}, flat = mul(add(add(p[0], p[1]), p[2]), 1.f / 3.f);
        for (int k = 3; k < 9; k++) mid = add(mid, mul(SPOT(x.c, k), 1.f / 6.f));
        x.c[9] = add(mid, mul(sub(mid, flat), 0.5f));
        x.bow = longest * turn / (8.f * (float)(steps * steps));
        AT(out.of, f) = (uint32_t)out.patches.n;
        PUSH(m, out.patches, x);
    }
    mem_close(&own);
    return out;
}
/// The patch itself at `b` and `c` steps towards its second and third point.
static V3 patch_at(const Patch *p, uint32_t b, uint32_t c) {
    const float all = 1.f / (float)p->steps, v = (float)b * all, w = (float)c * all, u = (float)(p->steps - b - c) * all;
    const float much[10] = {u * u * u, v * v * v, w * w * w, 3.f * u * u * v, 3.f * u * v * v, 3.f * v * v * w, 3.f * v * w * w, 3.f * w * w * u, 3.f * w * u * u, 6.f * u * v * w};
    V3 o = {{0.f, 0.f, 0.f}};
    for (int k = 0; k < 10; k++) o = add(o, mul(p->c[k], much[k]));
    return o;
}
void smoothed_put(Mem *m, const Patch *p, Tri3s *out) {
    for (uint32_t b = 0; b < p->steps; b++) for (uint32_t c = 0; b + c < p->steps; c++) {
        const V3 q = patch_at(p, b + 1, c), r = patch_at(p, b, c + 1);
        PUSH(m, *out, ((Tri3){{patch_at(p, b, c), q, r}}));
        if (b + c + 1 < p->steps) PUSH(m, *out, ((Tri3){{q, patch_at(p, b + 1, c + 1), r}}));
    }
}
/// The patch's own direction at shares `v` and `w` of its second and third point.
static V3 patch_way(const Patch *p, float v, float w) {
    const float u = 1.f - v - w;
    // How each point's part changes with v and with w, u giving way.
    const float dv[10] = {-3.f * u * u, 3.f * v * v, 0.f, 3.f * u * (u - 2.f * v), 3.f * v * (2.f * u - v), 6.f * v * w, 3.f * w * w, -3.f * w * w, -6.f * w * u, 6.f * w * (u - v)};
    const float dw[10] = {-3.f * u * u, 0.f, 3.f * w * w, -6.f * u * v, -3.f * v * v, 3.f * v * v, 6.f * v * w, 3.f * w * (2.f * u - w), 3.f * u * (u - 2.f * w), 6.f * v * (u - w)};
    V3 a = {{0.f, 0.f, 0.f}}, b = a;
    for (int k = 0; k < 10; k++) { a = add(a, mul(p->c[k], dv[k])); b = add(b, mul(p->c[k], dw[k])); }
    return cross(a, b);
}
V3 smoothed_at(const Patch *p, const V3 corner[3], V3 at, V3 *n_) {
    const V3 e = sub(corner[1], corner[0]), f = sub(corner[2], corner[0]), d = sub(at, corner[0]);
    const float ee = dot(e, e), ff = dot(f, f), ef = dot(e, f), de = dot(d, e), df = dot(d, f), whole = ee * ff - ef * ef;
    if (!(whole > 0.f)) return at;
    const float n = (float)p->steps, y = withinf((ff * de - ef * df) / whole, 0.f, 1.f), z = withinf((ee * df - ef * de) / whole, 0.f, 1.f - y);
    const V3 way = patch_way(p, y, z);
    if (len(way) > 0.f && dot(unit(way), *n_) > 0.5f) *n_ = unit(way);
    uint32_t b = (uint32_t)(y * n), c = (uint32_t)(z * n);
    if (b >= p->steps) b = p->steps - 1;
    if (b + c >= p->steps) c = p->steps - 1 - b;
    const float s = y * n - (float)b, t = z * n - (float)c;
    const V3 q = patch_at(p, b + 1, c), r = patch_at(p, b, c + 1);
    if (s + t <= 1.f || b + c + 1 >= p->steps) {
        const V3 o = patch_at(p, b, c);
        return add(o, add(mul(sub(q, o), s), mul(sub(r, o), t)));
    }
    const V3 o = patch_at(p, b + 1, c + 1);
    return add(o, add(mul(sub(r, o), 1.f - s), mul(sub(q, o), 1.f - t)));
}
