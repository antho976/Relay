// See sight.h: what a game bumps into, over the model in grey: each hull hatched and edged, so that one sees through it what it stands for, and how honest it is.
#include "sight/in.h"
#include "mesh/bvh.h"
#include <float.h>

static const float OFF = .03f;                    // of its longest side: a hull is as near as that, or it stands off
enum { TRIES = 6000 };

static uint32_t stirred(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    return x ^ x >> 16;
}
typedef struct { V3 at, way; } HullSide;
LIST(HullSide, HullSides);
LIST(HullSides, HullsSides);
static HullSides sides_of(Mem *m, const Mesh *h) {
    HullSides o = {0};
    for (size_t f = 0; f < faces_of(h); f++) {
        const size_t a = AT(h->from, f), n = AT(h->from, f + 1) - a;
        V3 way = v3(0.f, 0.f, 0.f);
        const V3 at = AT(h->at, AT(h->corners, a));
        for (size_t k = 1; k + 1 < n; k++) way = add(way, cross(sub(AT(h->at, AT(h->corners, a + k)), at), sub(AT(h->at, AT(h->corners, a + k + 1)), at)));
        if (len(way) > 1e-14f) PUSH(m, o, ((HullSide){at, unit(way)}));
    }
    return o;
}
/// How far outside a hull a place is at least; under 0 inside.
static float off_hull(const HullSides *s, V3 p) { float d = -FLT_MAX; for (size_t i = 0; i < s->n; i++) d = mostf(d, dot(sub(p, s->p[i].at), s->p[i].way)); return s->n ? d : FLT_MAX; }
static void strip(Mem *m, V3s *at, Tris *t, Ids *slot, V3 a, V3 b, V3 side, float wide_, uint32_t is) {
    const uint32_t from = (uint32_t)at->n;
    const V3 w = mul(side, wide_ * .5f);
    PUSH(m, *at, sub(a, w)); PUSH(m, *at, add(a, w)); PUSH(m, *at, add(b, w)); PUSH(m, *at, sub(b, w));
    PUSH(m, *t, ((Tri){{from, from + 1, from + 2}})); PUSH(m, *t, ((Tri){{from, from + 2, from + 3}}));
    PUSH(m, *slot, is); PUSH(m, *slot, is);
}
/// Lines across each of its sides, and along its edges.
static void hatched(Mem *m, const Mesh *h, float large, uint32_t is, V3s *at, Tris *t, Ids *slot) {
    const float step = large * .03f, thin = large * .0022f;
    for (size_t f = 0; f < faces_of(h); f++) {
        const size_t a = AT(h->from, f), n = AT(h->from, f + 1) - a;
        const V3 o = AT(h->at, AT(h->corners, a));
        for (size_t k = 1; k + 1 < n; k++) {
            const V3 q[3] = {o, AT(h->at, AT(h->corners, a + k)), AT(h->at, AT(h->corners, a + k + 1))}, c = cross(sub(q[1], q[0]), sub(q[2], q[0]));
            if (!(len(c) > 1e-14f)) continue;
            const V3 way = unit(c), up = fabsf(way.c[2]) < .9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f), x = unit(cross(up, way)), u = unit(add(x, cross(way, x))), out = mul(way, large * .001f);
            float lo = FLT_MAX, hi = -FLT_MAX, d[3];
            for (int i = 0; i < 3; i++) { d[i] = dot(q[i], u); lo = leastf(lo, d[i]); hi = mostf(hi, d[i]); }
            for (float s = ceilf(lo / step) * step; s < hi; s += step) {
                V3 e[2];
                int many = 0;
                for (int i = 0; i < 3 && many < 2; i++) { const int j = (i + 1) % 3; if ((d[i] < s) != (d[j] < s)) e[many++] = add(q[i], mul(sub(q[j], q[i]), (s - d[i]) / (d[j] - d[i]))); }
                if (many == 2) strip(m, at, t, slot, add(e[0], out), add(e[1], out), u, thin, is);
            }
        }
        for (size_t k = 0; k < n; k++) {
            const V3 p = AT(h->at, AT(h->corners, a + k)), q = AT(h->at, AT(h->corners, a + (k + 1) % n));
            // An edge that only cuts a flat side in two is none.
            bool flat = false;
            const V3 way = unit(cross(sub(AT(h->at, AT(h->corners, a + 1)), o), sub(AT(h->at, AT(h->corners, a + 2)), o)));
            for (size_t g = 0; g < faces_of(h) && !flat; g++) {
                const size_t b = AT(h->from, g), c = AT(h->from, g + 1) - b;
                for (size_t j = 0; g != f && j < c; j++) if (len(sub(AT(h->at, AT(h->corners, b + j)), q)) < large * 1e-6f && len(sub(AT(h->at, AT(h->corners, b + (j + 1) % c)), p)) < large * 1e-6f)
                    flat = dot(unit(cross(sub(AT(h->at, AT(h->corners, b + 1)), AT(h->at, AT(h->corners, b))), sub(AT(h->at, AT(h->corners, b + 2)), AT(h->at, AT(h->corners, b))))), way) > .999f;
            }
            if (flat || !(len(sub(q, p)) > large * 1e-5f)) continue;
            const V3 along = unit(sub(q, p)), out = mul(way, large * .001f);
            strip(m, at, t, slot, add(p, out), add(q, out), unit(cross(along, way)), thin * 2.f, is);
            strip(m, at, t, slot, add(p, out), add(q, out), way, thin * 2.f, is);
        }
    }
}
/// Of what a body can touch of them, how much stands off the model, and where farthest.
static SightHull in_air(const Mesh *model, const Mesh *hulls, size_t many, const HullsSides *sides, float large, unsigned threads) {
    SightHull o = {0};
    Mem own;
    mem_open(&own);
    const Mesh t = mesh_triangulate(&own, model);
    const Bvh tree = bvh_new(&own, mesh_tri3s(&own, t.at, t.corners), threads);
    double skin = 0., next = 0.;
    size_t all = 0, off = 0;
    for (size_t h = 0; h < many; h++) skin += mesh_report(&hulls[h], 1).area;
    const double each = skin / (double)TRIES;
    uint32_t i = 0;
    for (size_t h = 0; h < many && each > 0.; h++) {
        const Mesh q = mesh_triangulate(&own, &hulls[h]);
        for (size_t f = 0; f < faces_of(&q); f++) {
            const Tri3 v = review_tri(&q, f);
            for (next -= (double)len(cross(sub(v.p[1], v.p[0]), sub(v.p[2], v.p[0]))) * .5; next < 0.; next += each, i++) {
                const float a = sqrtf((float)(stirred(i * 2 + 1) & 0xffffff) / 16777216.f), b = (float)(stirred(i * 2 + 2) & 0xffffff) / 16777216.f;
                const V3 p = add(add(mul(v.p[0], 1.f - a), mul(v.p[1], a * (1.f - b))), mul(v.p[2], a * b));
                bool within = false;
                for (size_t k = 0; k < sides->n && !within; k++) within = k != h && off_hull(&sides->p[k], p) < -1e-4f * large;
                Near n;
                if (within || !bvh_nearest(&tree, p, FLT_MAX, &n)) continue;
                all++;
                const Tri3 w = review_tri(&t, n.tri);
                // Behind the nearest side it is in the model; level with it, over a hole.
                if (n.d < OFF * large || dot(sub(p, n.at), unit(cross(sub(w.p[1], w.p[0]), sub(w.p[2], w.p[0])))) < -.2f * n.d) continue;
                off++;
                if (n.d > o.most_) { o.most_ = n.d; o.at = p; o.hull = h; }
            }
        }
    }
    mem_close(&own);
    o.share = all ? (double)off / (double)all : 0.;
    return o;
}
/// Of the model's skin, how much no hull holds: a body goes through it.
static SightHull gone_through(const Mesh *model, const HullsSides *sides, float large) {
    SightHull o = {0};
    Mem own;
    mem_open(&own);
    const Mesh t = mesh_triangulate(&own, model);
    const double each = mesh_report(&t, 1).area / (double)TRIES;
    double next = 0.;
    size_t all = 0, off = 0;
    uint32_t i = 0;
    for (size_t f = 0; f < faces_of(&t) && each > 0.; f++) {
        const Tri3 v = review_tri(&t, f);
        for (next -= (double)len(cross(sub(v.p[1], v.p[0]), sub(v.p[2], v.p[0]))) * .5; next < 0.; next += each, i++) {
            const float a = sqrtf((float)(stirred(i * 2 + 1) & 0xffffff) / 16777216.f), b = (float)(stirred(i * 2 + 2) & 0xffffff) / 16777216.f;
            const V3 p = add(add(mul(v.p[0], 1.f - a), mul(v.p[1], a * (1.f - b))), mul(v.p[2], a * b));
            float d = FLT_MAX;
            for (size_t k = 0; k < sides->n && d > OFF * large; k++) d = leastf(d, off_hull(&sides->p[k], p));
            all++;
            if (d < OFF * large) continue;
            off++;
            if (d > o.most_) { o.most_ = d; o.at = p; }
        }
    }
    mem_close(&own);
    o.share = all ? (double)off / (double)all : 0.;
    return o;
}
Mesh sight_hulls(Mem *m, const Mesh *model, const Mesh *hulls, size_t n, unsigned threads, SightHull *air, SightHull *through) {
    Box3 box = {{{0.f, 0.f, 0.f}}, {{0.f, 0.f, 0.f}}};
    (void)mesh_box(model, &box);
    const V3 e = sub(box.hi, box.lo);
    const float large = mostf(mostf(e.c[0], e.c[1]), mostf(e.c[2], 1e-6f));
    const Mesh t = mesh_triangulate(m, model);
    V3s at = {0};
    Tris tris = {0};
    Ids slot = {0};
    HullsSides sides = {0};
    for (size_t i = 0; i < t.at.n; i++) PUSH(m, at, t.at.p[i]);
    for (size_t f = 0; f < faces_of(&t); f++) { PUSH(m, tris, ((Tri){{AT(t.corners, f * 3), AT(t.corners, f * 3 + 1), AT(t.corners, f * 3 + 2)}})); PUSH(m, slot, 0); }
    for (size_t i = 0; i < n; i++) { const HullSides s = sides_of(m, &hulls[i]); PUSH(m, sides, s); hatched(m, &hulls[i], large, (uint32_t)i % 250 + 1, &at, &tris, &slot); }
    Mesh all = mesh_of_tris(m, at, tris);
    const Data d = {.kind = OF_U32, .u32 = slot};
    if (!mesh_set(m, &all, "mat", BY_FACE, &d) || !mesh_set(m, &all, "part", BY_FACE, &d)) give_up("hulls that are not as many as their lines");
    *air = in_air(model, hulls, n, &sides, large, threads);
    *through = gone_through(model, &sides, large);
    return all;
}
