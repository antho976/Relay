// Stiff pieces of a figure that go through one another in a clip and do not at rest: a lid through its box, a leg through a pot.
#include "judge/pierce.h"

typedef struct { size_t bone; uint32_t part; Tri3s tris; V3s from, to; Box3 box; Bvh tree; } Stiff;
LIST(Stiff, Stiffs);
/// Whether a point is in the solid: what is folded away into a thing is hidden there, as a wheel in a hull is, and goes through nothing.
static bool in_solid(const Bvh *b, V3 p, float far) {
    const V3 way = v3(.0131f, .0071f, 1.f);
    bool in = false;
    float past = 0.f;
    Hit h;
    for (int i = 0; i < 1000 && bvh_next(b, p, way, past, far, &h); i++) { in = !in; past = h.t; }
    return in;
}
/// How far through `b` the edges of `a` go, both as they stand once moved: the end of an edge nearer to `b`'s skin says it. `at`: where, in `b`'s own rest.
/// `any`: it is enough that one goes through at all.
static float run_through(const Stiff *a, const Xf *move, const Stiff *b, const Xf *back, bool any, V3 *at) {
    enum { MOST = 3000 };
    float worst = 0.f;
    const size_t step = a->from.n / MOST + 1;
    for (size_t e = 0; e < a->from.n; e += any ? 1 : step) {
        const V3 p = xf_point(back, xf_point(move, a->from.p[e])), q = xf_point(back, xf_point(move, a->to.p[e]));
        bool near = true;
        for (int k = 0; k < 3; k++) near &= mostf(p.c[k], q.c[k]) >= b->box.lo.c[k] && leastf(p.c[k], q.c[k]) <= b->box.hi.c[k];
        Hit h;
        if (!near || !bvh_between(&b->tree, p, q, &h)) continue;
        if (any) return 1.f;
        const float far = len(sub(b->box.hi, b->box.lo)) + 1.f;
        Near x, y;
        if (!bvh_nearest(&b->tree, p, far, &x) || !bvh_nearest(&b->tree, q, far, &y)) continue;
        const float d = leastf(x.d, y.d);
        if (d > worst && !in_solid(&b->tree, p, far) && !in_solid(&b->tree, q, far)) { worst = d; *at = lerp(p, q, h.t); }
    }
    return worst;
}
/// Whether much of `a` is in the solid of `b`: folded away there, as the wheels of a ship are.
static bool stowed(const Stiff *a, const Xf *move, const Stiff *b, const Xf *back) {
    const float far = len(sub(b->box.hi, b->box.lo)) * 4.f + 1.f;
    const size_t step = a->from.n / 64 + 1;
    size_t in = 0, all = 0;
    for (size_t e = 0; e < a->from.n; e += step, all++) in += in_solid(&b->tree, xf_point(back, xf_point(move, a->from.p[e])), far);
    return in * 4 > all;
}
static Stiffs stiffs_of(Mem *m, const Figure *f, const Ids *part, unsigned threads) {
    Stiffs all = {0};
    // By part and bone, in the order they come. A part of which several bones hold some bends: its stiff places are no pieces, but skin that folds.
    uint32_t parts = 0;
    for (size_t i = 0; i < part->n; i++) if (part->p[i] != UINT32_MAX && part->p[i] >= parts) parts = part->p[i] + 1;
    Ids bends = {0};
    SIZED(m, bends, parts);
    FILL(bends, 0);
    for (size_t c = 0; c < f->mesh.corners.n; c++) if (!(AT(f->skin, f->mesh.corners.p[c]).c[0].by > .999f) && AT(*part, c / 3) != UINT32_MAX) AT(bends, AT(*part, c / 3)) = 1;
    for (size_t i = 0; i < f->mesh.corners.n / 3; i++) {
        const uint32_t *v = SPAN(f->mesh.corners, i * 3, 3);
        const size_t bone = AT(f->skin, v[0]).c[0].bone;
        bool one = true;
        for (int k = 0; k < 3; k++) one &= AT(f->skin, v[k]).c[0].bone == bone && AT(f->skin, v[k]).c[0].by > .999f;
        if (!one || AT(*part, i) == UINT32_MAX || AT(bends, AT(*part, i))) continue;
        size_t s = all.n;
        while (s && !(all.p[s - 1].bone == bone && all.p[s - 1].part == AT(*part, i))) s--;
        if (!s) {
            const Stiff made = {.bone = bone, .part = AT(*part, i)};
            PUSH(m, all, made);
            s = all.n;
        }
        Stiff *to = &AT(all, s - 1);
        const Tri3 t = {{AT(f->mesh.at, v[0]), AT(f->mesh.at, v[1]), AT(f->mesh.at, v[2])}};
        PUSH(m, to->tris, t);
        for (int k = 0; k < 3; k++) if (v[k] < v[(k + 1) % 3]) { PUSH(m, to->from, t.p[k]); PUSH(m, to->to, t.p[(k + 1) % 3]); }
    }
    for (size_t i = 0; i < all.n; i++) { all.p[i].tree = bvh_new(m, all.p[i].tris, threads); all.p[i].box = bvh_box(&all.p[i].tree); }
    return all;
}
static bool shown(const Xf *x) { return len(sub(xf_point(x, v3(1.f, 0.f, 0.f)), xf_point(x, v3(0.f, 0.f, 0.f)))) > .05f; }
static Box3 box_moved(const Box3 *b, const Xf *x) {
    Box3 o;
    for (int i = 0; i < 8; i++) {
        const V3 p = xf_point(x, v3(i & 1 ? b->hi.c[0] : b->lo.c[0], i & 2 ? b->hi.c[1] : b->lo.c[1], i & 4 ? b->hi.c[2] : b->lo.c[2]));
        for (int k = 0; k < 3; k++) { o.lo.c[k] = i ? leastf(o.lo.c[k], p.c[k]) : p.c[k]; o.hi.c[k] = i ? mostf(o.hi.c[k], p.c[k]) : p.c[k]; }
    }
    return o;
}
bool judge_pierced(const Figure *f, const Clip *c, unsigned threads, ThroughOne *out) {
    enum { TIMES = 24, PIECES = 160 };
    const Ids *part = member_layer(&f->mesh, "part");
    *out = (ThroughOne){0};
    if (!part || part->n != f->mesh.corners.n / 3 || c->frames.n < 2) return false;
    Mem own;
    mem_open(&own);
    const Stiffs all = stiffs_of(&own, f, part, threads);
    Box3 whole;
    if (all.n < 2 || all.n > PIECES || !mesh_box(&f->mesh, &whole)) { mem_close(&own); return false; }
    const float least_ = mostf(len(sub(whole.hi, whole.lo)) * .01f, .003f);
    // 0: not looked at yet, 1: clear of one another at rest, 2: they meet there, as an axle does its wheel.
    Ids met = {0};
    SIZED(&own, met, all.n * all.n);
    FILL(met, 0);
    const Xf still = xf_at(d3(0., 0., 0.), d3(0., 0., 0.));
    const size_t step = (c->frames.n + TIMES - 1) / TIMES;
    for (size_t i = 0; i < c->frames.n; i += step) {
        Mem now;
        mem_open(&now);
        Xfs by = {0};
        rig_moves(&now, f, c->frames.p[i], &by);
        for (size_t a = 0; a < all.n; a++) for (size_t b = a + 1; b < all.n; b++) {
            const Stiff *x = &all.p[a], *y = &all.p[b];
            uint32_t *was = &AT(met, a * all.n + b);
            if (x->bone == y->bone || x->part == y->part || *was == 2 || !shown(&AT(by, x->bone)) || !shown(&AT(by, y->bone))) continue;
            const Box3 u = box_moved(&x->box, &AT(by, x->bone)), v = box_moved(&y->box, &AT(by, y->bone));
            bool near = true;
            for (int k = 0; k < 3; k++) near &= u.lo.c[k] <= v.hi.c[k] && v.lo.c[k] <= u.hi.c[k];
            if (!near) continue;
            const Xf bx = trs_invert(&AT(by, x->bone)), by_ = trs_invert(&AT(by, y->bone));
            V3 p = {0}, q = {0};
            const float d = run_through(x, &AT(by, x->bone), y, &by_, false, &p), e = run_through(y, &AT(by, y->bone), x, &bx, false, &q);
            if (mostf(d, e) < least_) continue;
            if (!*was) { V3 none; *was = run_through(x, &still, y, &still, true, &none) > 0.f || run_through(y, &still, x, &still, true, &none) > 0.f ? 2 : 1; }
            if (*was == 2) continue;
            if (stowed(x, &AT(by, x->bone), y, &by_) || stowed(y, &AT(by, y->bone), x, &bx)) continue;
            if (*was == 1) { out->pairs++; *was = 3; }
            if (mostf(d, e) <= out->deep) continue;
            out->deep = mostf(d, e);
            out->frame = i;
            out->a = d >= e ? x->part : y->part;
            out->b = d >= e ? y->part : x->part;
            out->bone[0] = d >= e ? x->bone : y->bone;
            out->bone[1] = d >= e ? y->bone : x->bone;
            out->at = d >= e ? xf_point(&AT(by, y->bone), p) : xf_point(&AT(by, x->bone), q);
        }
        mem_close(&now);
    }
    mem_close(&own);
    return out->pairs > 0;
}
