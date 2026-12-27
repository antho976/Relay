// Bodies given another form: pushed about by a cage, bent along a line, laid over another surface, melted together; panels set in or
// raised, grooves and small parts. src/model/form.rs in C.
#include <float.h>
#include <stdio.h>
#include "model/form.h"

// ---- points enough to bend
typedef enum { FAR_ALL, FAR_AXIS, FAR_ACROSS } FarIs;
typedef struct { FarIs is; uint32_t axis; V3 way; } Far;        // how long an edge is to whoever bends it
static float far_of(const Far *f, V3 d) { return f->is == FAR_ALL ? len(d) : f->is == FAR_AXIS ? fabsf(d.c[f->axis]) : len(sub(d, mul(f->way, dot(d, f->way)))); }
typedef struct { V2 c[3]; } Uv3;
LIST(Uv3, Uv3s);
typedef struct { Mem *mem; Tris tris; Uv3s uv; Ids of; } Cut;
static void cut_put(Cut *c, uint32_t a, uint32_t b, uint32_t d, V2 u, V2 v, V2 w, uint32_t of) { PUSH(c->mem, c->tris, (Tri){{a, b, d}}); PUSH(c->mem, c->uv, (Uv3){{u, v, w}}); PUSH(c->mem, c->of, of); }
/// Edges halved until none is longer than `most_` by `far`: a long bar bent along itself gets no more than rings.
static Why supple(Mem *mem, const Mesh *m, float most_, const Far *far, unsigned threads, Mesh *out) {
    most_ = mostf(most_, 1e-5f);
    Mesh w = mesh_weld(mem, m, 1e-6f, threads), own = mesh_triangulate(mem, &w);
    V3s p = {0};
    Cut now = {.mem = mem};
    V2s *uv = v2s(&own, "uv");
    for (size_t i = 0; i < own.at.n; i++) PUSH(mem, p, AT(own.at, i));
    for (size_t f = 0; f < faces_of(&own); f++) {
        Uv3 u = {{{{0.f, 0.f}}, {{0.f, 0.f}}, {{0.f, 0.f}}}};
        if (uv) for (size_t k = 0; k < 3; k++) u.c[k] = AT(*uv, f * 3 + k);
        PUSH(mem, now.tris, tri_at(&own, f)); PUSH(mem, now.uv, u); PUSH(mem, now.of, (uint32_t)f);
    }
    for (int pass = 0; pass < 24; pass++) {
        Seen mid;
        seen_open(&mid, mem, now.tris.n / 2);
        Cut to = {.mem = mem};
        bool cut = false;
        for (size_t i = 0; i < now.tris.n; i++) {
            Tri v = AT(now.tris, i);
            Uv3 u = AT(now.uv, i);
            uint32_t o = AT(now.of, i), m3[3];
            int many = 0;
            V2 um[3];
            for (int k = 0; k < 3; k++) {
                uint64_t key = pair_of(v.v[k], v.v[(k + 1) % 3]);
                m3[k] = solid_found(&mid, key);
                if (m3[k] == UINT32_MAX) {
                    V3 x = AT(p, key >> 32), y = AT(p, (uint32_t)key);
                    if (!(far_of(far, sub(x, y)) <= most_)) { m3[k] = (uint32_t)p.n; PUSH(mem, p, mul(add(x, y), 0.5f)); *solid_seen(&mid, key) = m3[k]; }
                }
                many += m3[k] != UINT32_MAX;
                V2 a = u.c[k], b = u.c[(k + 1) % 3];
                um[k] = uv2((a.c[0] + b.c[0]) / 2.f, (a.c[1] + b.c[1]) / 2.f);
            }
            if (!many) { cut_put(&to, v.v[0], v.v[1], v.v[2], u.c[0], u.c[1], u.c[2], o); continue; }
            cut = true;
            if (many == 3) {
                cut_put(&to, v.v[0], m3[0], m3[2], u.c[0], um[0], um[2], o);
                cut_put(&to, m3[0], v.v[1], m3[1], um[0], u.c[1], um[1], o);
                cut_put(&to, m3[2], m3[1], v.v[2], um[2], um[1], u.c[2], o);
                cut_put(&to, m3[0], m3[1], m3[2], um[0], um[1], um[2], o);
            } else if (many == 1) {
                int k = 0;
                while (m3[k] == UINT32_MAX) k++;
                int a = (k + 1) % 3, b = (k + 2) % 3;
                cut_put(&to, v.v[k], m3[k], v.v[b], u.c[k], um[k], u.c[b], o);
                cut_put(&to, m3[k], v.v[a], v.v[b], um[k], u.c[a], u.c[b], o);
            } else {
                // Two halved, meeting at one corner: that corner off, and what is left across its shorter way.
                int k = 0;
                while (m3[k] != UINT32_MAX) k++;
                int a = (k + 1) % 3, b = (k + 2) % 3;
                uint32_t x = m3[a], y = m3[b];
                cut_put(&to, x, v.v[b], y, um[a], u.c[b], um[b], o);
                if (len(sub(AT(p, v.v[k]), AT(p, x))) < len(sub(AT(p, v.v[a]), AT(p, y)))) {
                    cut_put(&to, v.v[k], v.v[a], x, u.c[k], u.c[a], um[a], o);
                    cut_put(&to, v.v[k], x, y, u.c[k], um[a], um[b], o);
                } else {
                    cut_put(&to, v.v[k], v.v[a], y, u.c[k], u.c[a], um[b], o);
                    cut_put(&to, v.v[a], x, y, u.c[a], um[a], um[b], o);
                }
            }
        }
        now = to;
        if (now.tris.n > 3000000) return "bending it takes over three million triangles; give it a simpler shape";
        if (!cut) break;
    }
    Mesh t = mesh_of_tris(mem, p, now.tris);
    V2s flat = {0};
    SIZED(mem, flat, now.uv.n * 3);
    for (size_t i = 0; i < now.uv.n; i++) for (size_t k = 0; k < 3; k++) AT(flat, i * 3 + k) = AT(now.uv, i).c[k];
    set_v2(mem, &t, "uv", BY_CORNER, flat);
    static const char *const KEPT[2] = {"wear", "inner"};
    for (int i = 0; i < 2; i++) { Layer *l = mesh_layer(&own, KEPT[i]); if (l) { Data d = data_pick(mem, &l->data, now.of); if (!mesh_set(mem, &t, KEPT[i], BY_FACE, &d)) return "a layer of its faces that is not by face"; } }
    const Mesh *from = &own;
    if (net_marked(&own)) net_carry(mem, &from, 1, &t, 1e-3f, threads);
    *out = t;
    return NULL;
}
static float size_of(const Mesh *m) { Box3 b; return mesh_box(m, &b) ? len(sub(b.hi, b.lo)) : 0.f; }

// ---- a cage of points round it, each pulled some way
typedef struct { const Lattice *s; Box3 b; V3s p; } Cage;
static void line_of(float x, int64_t n, int64_t q[4], float w[4]) {
    // Through every point smoothly, and straight on past the last.
    if (n < 2) { for (int k = 0; k < 4; k++) { q[k] = 0; w[k] = k == 1 ? 1.f : 0.f; } return; }
    x = withinf(x, 0.f, 1.f) * (float)(n - 1);
    int64_t i = whole((double)floorf(x));
    if (i > n - 2) i = n - 2;
    float t = x - (float)i;
    w[0] = -0.5f * t + t * t - 0.5f * t * t * t;
    w[1] = 1.f - 2.5f * t * t + 1.5f * t * t * t;
    w[2] = 0.5f * t + 2.f * t * t - 1.5f * t * t * t;
    w[3] = -0.5f * t * t + 0.5f * t * t * t;
    for (int k = 0; k < 4; k++) q[k] = i - 1 + k;
    if (q[0] < 0) { w[1] = w[1] + 2.f * w[0]; w[2] = w[2] - w[0]; w[0] = 0.f; q[0] = 0; }
    if (q[3] >= n) { float w2 = w[2] + 2.f * w[3], w1 = w[1] - w[3]; w[2] = w2; w[1] = w1; w[3] = 0.f; q[3] = n - 1; }
}
static void pulled(void *of, size_t from, size_t to) {
    Cage *c = of;
    const Lattice *s = c->s;
    for (size_t i = from; i < to; i++) {
        V3 p = AT(c->p, i), by = v3(0.f, 0.f, 0.f);
        int64_t q[3][4];
        float w[3][4];
        for (int k = 0; k < 3; k++) line_of((p.c[k] - c->b.lo.c[k]) / mostf(c->b.hi.c[k] - c->b.lo.c[k], 1e-9f), s->n[k], q[k], w[k]);
        for (int z = 0; z < 4; z++) for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) {
            float much = w[0][x] * w[1][y] * w[2][z];
            if (much != 0.f) by = add(by, mul(AT(s->push, (q[2][z] * s->n[1] + q[1][y]) * s->n[0] + q[0][x]), much));
        }
        AT(c->p, i) = add(p, by);
    }
}
Why form_lattice(Mem *mem, const Lattice *s, const Mesh *m, unsigned threads, Mesh *out) {
    Box3 b;
    if (!mesh_box(m, &b)) return "nothing to pull";
    if ((double)s->n[0] * s->n[1] * s->n[2] != (double)s->push.n || !s->push.n) return "lattice() has not one push for each of its points";
    float size = size_of(m), drawn = 0.f, long_ = 0.f;
    // Metres taken for shares, or shares for metres: nothing is meant to be drawn out to twice its length.
    for (int k = 0; k < 3; k++) {
        float lo = FLT_MAX, hi = -FLT_MAX;
        for (size_t i = 0; i < s->push.n; i++) { lo = leastf(lo, AT(s->push, i).c[k]); hi = mostf(hi, AT(s->push, i).c[k]); }
        drawn = mostf(drawn, hi - lo);
        long_ = mostf(long_, b.hi.c[k] - b.lo.c[k]);
    }
    if (drawn > 2.f * long_) return solid_why(mem, "lattice() pulls its points %.3f m apart, and what it pulls is %.3f m long: the x, y, z that fn is given run from 0 to 1 across it, and what it gives is in metres, so (%.2f * x, 0, 0) draws it out to twice its length", (double)drawn, (double)long_, (double)long_);
    Far all = {.is = FAR_ALL};
    Why why = supple(mem, m, size / 30.f, &all, threads, out);
    if (why) return why;
    Cage c = {s, b, out->at};
    share(out->at.n, 256, threads, pulled, &c);
    return NULL;
}

// ---- bent so that what ran along an axis runs along a path
typedef struct { const Follow *s; Frames f; double whole_, by; float lo; V3s p; } Bent;
static void bend(void *of, size_t from, size_t to) {
    Bent *b = of;
    size_t n = b->f.n;
    for (size_t j = from; j < to; j++) {
        V3 p = AT(b->p, j);
        uint32_t a = b->s->axis;
        double run = (double)(p.c[a] - b->lo) * b->by;
        float right = a == 0 ? -p.c[1] : a == 1 ? p.c[0] : -p.c[0], up = a == 2 ? p.c[1] : p.c[2];
        if (b->s->closed && run > b->whole_ * (1. - 1e-9)) run = most(run - b->whole_, 0.);
        size_t lo = 0, hi = n;
        while (lo < hi) { size_t mid = lo + (hi - lo) / 2; if (AT(b->f, mid).run <= run) lo = mid + 1; else hi = mid; }
        size_t i = within_n(lo, 1, b->s->closed ? n : n - 1) - 1;
        const Frame *g = &AT(b->f, i), *h = &AT(b->f, (i + 1) % n);
        double end = i + 1 == n ? b->whole_ : h->run, t = (run - g->run) / most(end - g->run, 1e-12), k = within(t, 0., 1.);
        D3 x = dway(dbetween(g->x, h->x, k)), y = dway(dbetween(g->y, h->y, k));
        // Past an end it goes straight on.
        D3 on = t > 1. ? dmul(h->t, run - end) : d3(0., 0., 0.);
        AT(b->p, j) = small(dadd(dadd(dbetween(g->at, h->at, k), on), dadd(dmul(x, (double)right), dmul(y, (double)up))));
    }
}
Why form_follow(Mem *mem, const Follow *s, const Mesh *of, unsigned threads, Mesh *out) {
    Box3 b;
    if (!mesh_box(of, &b)) return "nothing to bend";
    if (s->axis > 2) return "an axis is 0, 1 or 2";
    Frames f = curve_frames(mem, s->path, s->closed, s->has_up ? &s->up : NULL);
    if (f.n < 2) return "follow() needs a path of two points or more that differ";
    double whole_ = curve_long(s->path, s->closed), bent = -0.;
    float lo = b.lo.c[s->axis], hi = b.hi.c[s->axis], own = mostf(hi - lo, 1e-6f);
    // A ring for every few degrees the path turns, and no fewer than show its shape.
    for (size_t i = 1; i < f.n; i++) bent += degrees(acos(within(ddot(AT(f, i - 1).t, AT(f, i).t), -1., 1.)));
    Far along = {.is = FAR_AXIS, .axis = s->axis};
    Mesh m;
    Why why = supple(mem, of, own / (float)within(bent / 5., 1., 400.), &along, threads, &m);
    if (why) return why;
    if (s->closed && s->fit) {
        // Its two ends meet: what closed them is no longer outside.
        float near = own * 1e-5f;
        Flags keep = flags(mem, faces_of(&m));
        for (size_t i = 0; i < keep.n; i++) {
            bool low = true, high = true;
            for (size_t k = 0; k < 3; k++) { float x = corner_at(&m, i * 3 + k).c[s->axis]; low &= fabsf(x - lo) < near; high &= fabsf(x - hi) < near; }
            AT(keep, i) = !(low || high);
        }
        m = mesh_keep(mem, &m, keep);
    }
    Bent c = {s, f, whole_, s->fit ? whole_ / (double)own : 1., lo, m.at};
    share(m.at.n, 512, threads, bend, &c);
    *out = m;
    return NULL;
}

// ---- laid on another surface with its own thickness kept
typedef struct { Mem *mem; const Mesh *m, *on; const V3s *n; const Bvh *tree, *own; Ids start; V3s mids, p; bool way; V3 dir; float off, far, back; } Lying;
/// Which way the surface faces at a place on one of its triangles: over sharp edges, as the face does.
static V3 faces_at(const Lying *w, V3 q, uint32_t t) {
    Tri v = tri_at(w->on, t);
    Tri3 c = tri3_at(w->on, t);
    V3 part = net_shares(q, &c), flat = unit(cross(sub(c.p[1], c.p[0]), sub(c.p[2], c.p[0]))), soft = v3(0.f, 0.f, 0.f);
    for (int k = 0; k < 3; k++) soft = add(soft, mul(AT(*w->n, v.v[k]), part.c[k]));
    soft = unit(soft);
    return dot(flat, soft) > 0.6f ? soft : flat;
}
static void lie(void *of, size_t from, size_t to) {
    Lying *w = of;
    for (size_t i = from; i < to; i++) {
        V3 p = AT(w->m->at, i), q;
        float h = 0.f;
        uint32_t t;
        Near near;
        Hit hit;
        if (w->way) {
            h = -dot(p, w->dir) - w->back;
            V3 start = sub(p, mul(w->dir, w->far));
            if (bvh_ray(w->tree, start, w->dir, w->far * 3.f, &hit)) { q = add(start, mul(w->dir, hit.t)); t = hit.tri; }
            else { if (!bvh_nearest(w->tree, p, FLT_MAX, &near)) give_up("a surface with nothing near it"); q = near.at; t = near.tri; }      // off its side
        } else {
            if (!bvh_nearest(w->tree, p, FLT_MAX, &near)) give_up("a surface with nothing near it");
            q = near.at; t = near.tri;
            // How thick it is here: the last of its own faces met on the way down, from a hair within each side it is of, so that
            // none is missed at a rim.
            if (near.d > 1e-6f) {
                V3 d = mul(sub(q, p), 1.f / near.d);
                for (size_t j = AT(w->start, i); j < AT(w->start, i + 1); j++) {
                    V3 o = add(p, mul(sub(AT(w->mids, j), p), 0.03f));
                    float at = 1e-3f * near.d;
                    while (bvh_ray(w->own, add(o, mul(d, at)), d, near.d - at, &hit)) { h = mostf(h, at + hit.t); at += hit.t + 1e-3f * near.d; }
                }
            }
        }
        AT(w->p, i) = add(q, mul(faces_at(w, q, t), w->off + h));
    }
}
Why form_wrap(Mem *mem, const Wrap *s, const Mesh *of, const Mesh *on_, unsigned threads, Mesh *out) {
    V3 way = unit(s->way);
    Far far = {.is = s->has_way ? FAR_ACROSS : FAR_ALL, .way = way};
    Mesh m;
    Why why = supple(mem, of, leastf(size_of(on_), size_of(of)) / 32.f, &far, threads, &m);
    if (why) return why;
    Mesh one = mesh_weld(mem, on_, 1e-6f, threads), on = mesh_triangulate(mem, &one);
    Box3 b, a = {0};
    if (!mesh_box(&on, &b) || !faces_of(&on)) return "wrap() has nothing to lie on";
    // Nothing is near a place that is none: the Rust ends its program there.
    for (size_t i = 0; i < m.at.n; i++) if (!(dot(AT(m.at, i), AT(m.at, i)) < 1e36f)) return "wrap() cannot lay what has no size, or one past all measure";
    if (!(dot(b.hi, b.hi) < 1e36f && dot(b.lo, b.lo) < 1e36f)) return "wrap() cannot lie on what has no size, or one past all measure";
    V3s n = solid_normals(mem, &on);
    Bvh tree = solid_tree(mem, &on, threads), own = {0};
    mesh_box(&m, &a);
    Lying w = {.mem = mem, .m = &m, .on = &on, .n = &n, .tree = &tree, .own = &own, .way = s->has_way, .dir = way, .off = (float)s->off, .far = len(sub(b.hi, b.lo)) + (len(sub(a.hi, a.lo)) + len(sub(a.lo, b.lo))), .back = FLT_MAX};
    if (s->has_way) {
        w.dir = unit(way);
        for (size_t i = 0; i < m.at.n; i++) w.back = leastf(w.back, -dot(AT(m.at, i), w.dir));
    } else {
        own = solid_tree(mem, &m, threads);
        // The middles of the triangles round each point.
        w.start = zeroes_u32(mem, m.at.n + 1);
        for (size_t c = 0; c < m.corners.n; c++) AT(w.start, AT(m.corners, c) + 1)++;
        for (size_t i = 0; i < m.at.n; i++) AT(w.start, i + 1) += AT(w.start, i);
        Ids next = zeroes_u32(mem, m.at.n);
        SIZED(mem, w.mids, m.corners.n);
        for (size_t f = 0; f < faces_of(&m); f++) {
            V3 c = v3(0.f, 0.f, 0.f);
            for (size_t k = 0; k < 3; k++) c = add(c, mul(corner_at(&m, f * 3 + k), 1.f / 3.f));
            for (int k = 0; k < 3; k++) { uint32_t v = tri_at(&m, f).v[k]; AT(w.mids, AT(w.start, v) + AT(next, v)) = c; AT(next, v)++; }
        }
    }
    SIZED(mem, w.p, m.at.n);
    share(m.at.n, 128, threads, lie, &w);
    m.at = w.p;
    *out = m;
    return NULL;
}

// ---- panels set in or raised
/// Outlines as slabs from `z` up, `t` thick.
static void slabs(Mem *mem, Flats region, double t, double bev, const Xf *xf, double z, const Flatwork *flat, const Makers *by, Meshes *out) {
    Regions all = flat->apart(flat->of, mem, region);
    for (size_t i = 0; i < all.n; i++) {
        Flats loops = AT(all, i);
        Keyeds order = {0}, spare = {0};
        for (size_t j = 0; j < loops.n; j++) PUSH(mem, order, (Keyed){~rising(loop_area2(AT(loops, j))), (uint32_t)j});
        sort_keyed(mem, &order, &spare, 1);
        if (!order.n || AT(loops, AT(order, 0).v).n < 3) continue;
        Shape s = {.is = SHAPE_SHEET, .sheet = {.outer = AT(loops, AT(order, 0).v), .t = t, .bev = bev, .seg = 2}};
        for (size_t j = 1; j < order.n; j++) PUSH(mem, s.sheet.holes, AT(loops, AT(order, j).v));
        Mesh m;
        if (shape_mesh(mem, &s, by, &m)) continue;
        Xf up = xf_move(d3(0., 0., z)), to = xf_after(xf, &up);
        mesh_move(mem, &m, &to);
        PUSH(mem, *out, m);
    }
}
/// A mesh worked with others: they are cut out of it, or joined to it.
static Why worked(Mem *mem, const Mesh *m, Meshes with, bool cut, unsigned threads, Mesh *out) {
    Shop *shop = shop_open(mem, threads);
    Body first;
    Bodies tools = {0};
    Why why = shop_body(shop, m, false, "the solid", &first);
    for (size_t i = 0; i < with.n && !why; i++) { Body b; why = shop_body(shop, &AT(with, i), cut, "a panel", &b); if (!why) PUSH(mem, tools, b); }
    if (!why) {
        Body all = shop_mix(shop, first, shop_mix_all(shop, tools.p, tools.n, BODY_JOIN), cut ? BODY_CUT : BODY_JOIN);
        why = shop_empty(shop, all) ? "nothing is left of it" : shop_mesh(shop, mem, all, out);
    }
    shop_close(shop);
    return why;
}
Why form_panel(Mem *mem, const SetIn *s, const Mesh *m, const Flatwork *flat, const Makers *by, Mesh *out) {
    Box3 b;
    if (!mesh_box(m, &b)) return "nothing to work on";
    double over = (double)mostf(len(sub(b.hi, b.lo)) * 1e-3f, 1e-5f);
    Patches all = place_patches(mem, m, &s->side, &s->in, flat, by->threads);
    if (!all.n) return "no flat face looks to that side; `side` is a way such as \"top\" or (1, 0, 0), or \"sides\" or \"all\"";
    Meshes tools = {0};
    for (size_t i = 0; i < all.n; i++) {
        const Patch *p = &AT(all, i);
        Flats region = s->inset == 0. ? p->region : flat->grown(flat->of, mem, p->region, -s->inset, false, 4.);
        // An outline that is the face's own is cut a hair wide, so that no skin of it stays.
        if (s->deep > 0.) {
            double bev = least(s->bev, s->deep * 0.9);
            if (s->inset == 0.) region = flat->grown(flat->of, mem, region, over, false, 4.);
            slabs(mem, region, s->deep + over + bev, bev, &p->xf, -s->deep, flat, by, &tools);
        } else {
            double bev = least(s->bev, -s->deep * 0.9);
            slabs(mem, region, -s->deep + over + bev, bev, &p->xf, -over - bev, flat, by, &tools);
        }
    }
    if (!tools.n) return solid_why(mem, "its flat faces on that side are too small for a margin of %s m", solid_real(mem, s->inset));
    return worked(mem, m, tools, s->deep > 0., by->threads, out);
}

// ---- grooves: lines cut in all round where planes across an axis go through it
static Xf round_by(uint32_t k) { Xf x = {{{0.}}}; for (uint32_t r = 0; r < 3; r++) x.m[r][(r + k) % 3] = 1.; return x; }
/// A number as Rust's `{:?}` writes it.
static const char *told(Mem *mem, double x) {
    double a = fabs(x);
    if (isfinite(x) && a != 0. && (a >= 1e16 || a < 1e-4)) {
        char e[40];
        for (int d = 0; d < 17; d++) { snprintf(e, sizeof e, "%.*e", d, x); double back = 0.; if (sscanf(e, "%lf", &back) == 1 && back == x) break; }
        char *at = strchr(e, 'e');
        int power = 0;
        if (!at || sscanf(at + 1, "%d", &power) != 1) return e[0] ? solid_why(mem, "%s", e) : "";
        *at = 0;
        return solid_why(mem, "%se%d", e, power);
    }
    const char *s = solid_real(mem, x);
    return isfinite(x) && !strchr(s, '.') ? solid_why(mem, "%s.0", s) : s;
}
Why form_grooves(Mem *mem, const Grooves *s, const Mesh *m, const Flatwork *flat, const Makers *by, Mesh *out) {
    uint32_t a = s->axis;
    if (a > 2) return "an axis is 0, 1 or 2";
    // Turned so that the axis is z: x takes y's place and so on round.
    Mesh t = mesh_copy(mem, m);
    Xf turn = round_by((a + 1) % 3), back = round_by(2 - a);
    mesh_move(mem, &t, &turn);
    Box3 b;
    if (!mesh_box(&t, &b)) return "nothing to cut";
    double lo = (double)b.lo.c[2], hi = (double)b.hi.c[2];
    Reals all = {0}, at = {0};
    for (size_t i = 0; i < s->at.n; i++) PUSH(mem, all, AT(s->at, i));
    if (s->every.has) {
        size_t n = place(round((hi - lo) / s->every.x));
        if (n > 2000) return "grooves() would cut over 2,000; make `every` larger";
        for (size_t i = 1; i < n; i++) PUSH(mem, all, lo + (hi - lo) * (double)i / (double)n);       // evenly, none on either end
    }
    for (size_t i = 0; i < all.n; i++) { double z = AT(all, i); if (z > lo + s->w * 0.5 && z < hi - s->w * 0.5) PUSH(mem, at, z); }
    if (!at.n) {
        const char *asked = "at=[";
        if (!s->at.n) asked = solid_why(mem, "every=%s", solid_real(mem, s->every.has ? s->every.x : 0.));
        else { for (size_t i = 0; i < s->at.n; i++) asked = solid_why(mem, "%s%s%s", asked, i ? ", " : "", told(mem, AT(s->at, i))); asked = solid_why(mem, "%s]", asked); }
        // `t` is turned: its x is the axis after `a`, its y the one after that.
        static const char *const NAMES[3] = {"x", "y", "z"};
        uint32_t along = b.hi.c[0] - b.lo.c[0] > b.hi.c[1] - b.lo.c[1] ? 0 : 1;
        const char *longest = NAMES[(a + 1 + along) % 3];
        const char *other = b.hi.c[along] - b.lo.c[along] > (b.hi.c[2] - b.lo.c[2]) * 1.5f ? solid_why(mem, "; it is longest along %s: axis=\"%s\"?", longest, longest) : "";
        return solid_why(mem, "grooves(%s, w=%s) has no place within the solid, which goes from %.3f to %.3f m along %s%s", asked, solid_real(mem, s->w), lo, hi, NAMES[a], other);
    }
    size_t cap = 0;
    Flats *sections = mem_grow(mem, NULL, &cap, at.n, sizeof *sections);
    Why why = flat->slices(flat->of, mem, &t, at.p, at.n, sections);
    if (why) return why;
    Meshes tools = {0};
    Xf none = xf_none();
    for (size_t i = 0; i < at.n; i++) {
        Flats outer = flat->grown(flat->of, mem, sections[i], s->deep + s->w * 4., false, 3.), inner = flat->grown(flat->of, mem, sections[i], -s->deep, false, 3.);
        slabs(mem, flat->less(flat->of, mem, outer, inner), s->w, 0., &none, AT(at, i) - s->w / 2., flat, by, &tools);
    }
    why = worked(mem, &t, tools, true, by->threads, out);
    if (!why) mesh_move(mem, out, &back);
    return why;
}

// ---- small parts set over flat faces: plates, vents, ports and pipes that look as if they did something
typedef struct { Mem *mem; const Makers *by; Meshes out; const Patch *p; double cx, cy; } Plate;
static void bare(Mem *mem, Mesh *m) {                // no layer but its wear, and UVs of nothing
    size_t n = 0;
    for (size_t i = 0; i < m->layers.n; i++) if (!strcmp(AT(m->layers, i).name, "wear")) { Layer l = AT(m->layers, i); AT(m->layers, n) = l; n++; }
    m->layers.n = n;
    V2s uv = {0};
    SIZED(mem, uv, m->corners.n);
    FILL(uv, uv2(0.f, 0.f));
    set_v2(mem, m, "uv", BY_CORNER, uv);
}
static void set_down(Plate *g, const Shape *s, const Xf *first, double x, double y, double z, double turn) {
    Mesh m;
    if (shape_mesh(g->mem, s, g->by, &m)) give_up("a plain shape that cannot be made");
    if (first) mesh_move(g->mem, &m, first);
    Xf move = xf_move(d3(g->cx + x, g->cy + y, z)), round_ = xf_turn(2, turn), to = xf_after(&g->p->xf, &move);
    to = xf_after(&to, &round_);
    mesh_move(g->mem, &m, &to);
    bare(g->mem, &m);
    PUSH(g->mem, g->out, m);
}
static Shape slab(double w, double h, double t, double bev) { return (Shape){.is = SHAPE_BOX, .box = {d3(w, h, t), least(least(bev, t * 0.45), least(w, h) * 0.45), 2}}; }
Why form_greeble(Mem *mem, const Greeble *s, const Mesh *on, const Flatwork *flat, const Makers *by, Mesh *out) {
    Rolls dice = rolls_new(s->seed, 0x9EB);
    Plate g = {.mem = mem, .by = by};
    typedef struct { double x0, y0, x1, y1; } Room;
    LIST(Room, Rooms);
    Patches all = place_patches(mem, on, &s->side, &s->in, flat, by->threads);
    for (size_t q = 0; q < all.n; q++) {
        g.p = &AT(all, q);
        Flats region = flat->grown(flat->of, mem, g.p->region, -s->inset, false, 4.);
        if (!region.n) continue;
        D2 lo, hi;
        form_box(region, &lo, &hi);
        if ((hi.c[0] - lo.c[0]) * (hi.c[1] - lo.c[1]) / (s->size * s->size) > 20000.) return "greeble() would set over 20,000 parts; make `size` larger";
        // The face halved again and again, not always in the middle.
        Rooms todo = {0};
        PUSH(mem, todo, (Room){lo.c[0], lo.c[1], hi.c[0], hi.c[1]});
        // The Rust goes on for ever where `size` is below 0, and for hours where a long face is thinner than a hair.
        for (size_t cuts = 0; todo.n; cuts++) {
            if (!(s->size > 0.) || cuts > 4000000) return s->size > 0. ? "greeble() would set over 20,000 parts; make `size` larger" : "greeble() wants a `size` above 0";
            Room r = AT(todo, todo.n - 1);
            todo.n--;
            double w = r.x1 - r.x0, h = r.y1 - r.y0;
            if (most(w, h) > s->size * 1.6 || (most(w, h) > s->size * 0.8 && rolls_next(&dice) < 0.45)) {
                double t = rolls_from(&dice, 0.32, 0.68);
                if (w > h) { PUSH(mem, todo, (Room){r.x0, r.y0, r.x0 + w * t, r.y1}); PUSH(mem, todo, (Room){r.x0 + w * t, r.y0, r.x1, r.y1}); }
                else { PUSH(mem, todo, (Room){r.x0, r.y0, r.x1, r.y0 + h * t}); PUSH(mem, todo, (Room){r.x0, r.y0 + h * t, r.x1, r.y1}); }
                continue;
            }
            double gap = s->size * 0.05;
            w = w - 2. * gap; h = h - 2. * gap;
            g.cx = (r.x0 + r.x1) / 2.; g.cy = (r.y0 + r.y1) / 2.;
            if (w < s->size * 0.12 || h < s->size * 0.12 || rolls_next(&dice) > s->share) continue;
            static const double CORNERS[5][2] = {{-1., -1.}, {1., -1.}, {1., 1.}, {-1., 1.}, {0., 0.}};
            bool off = false;
            for (int i = 0; i < 5 && !off; i++) off = !place_inside(region, g.cx + CORNERS[i][0] * w / 2., g.cy + CORNERS[i][1] * h / 2., 1e-7);
            if (off) continue;
            double high = s->high * rolls_from(&dice, 0.25, 1.), sunk = s->high * 0.1, bev = least(least(w, h) * 0.06, high * 0.4);
            // Longer than wide lies along x.
            bool along = w >= h;
            double l = along ? w : h, n = along ? h : w, turn = along ? 0. : 90.;
#define ON(x, y) along ? (x) : -(y), along ? (y) : (x)
            size_t kind = rolls_below(&dice, 7);
            if (kind < 2) { Shape a = slab(l, n, high + sunk, bev); set_down(&g, &a, NULL, 0., 0., (high - sunk) / 2., turn); }
            else if (kind == 2) {
                Shape a = slab(l, n, high * 0.55 + sunk, bev);
                set_down(&g, &a, NULL, 0., 0., (high * 0.55 - sunk) / 2., turn);
                double x = l * rolls_from(&dice, -0.12, 0.12), wide_ = l * rolls_from(&dice, 0.4, 0.66);
                a = slab(wide_, n * 0.62, high * 0.5, bev);
                set_down(&g, &a, NULL, ON(x, 0.), high * 0.75, turn);
            } else if (kind == 3) {                  // a frame with slats in it
                double t = n * 0.1;
                const double BARS[4][4] = {{0., n / 2. - t / 2., l, t}, {0., -n / 2. + t / 2., l, t}, {l / 2. - t / 2., 0., t, n - 2. * t}, {-l / 2. + t / 2., 0., t, n - 2. * t}};
                for (int i = 0; i < 4; i++) { Shape a = slab(BARS[i][2], BARS[i][3], high + sunk, bev); set_down(&g, &a, NULL, ON(BARS[i][0], BARS[i][1]), (high - sunk) / 2., turn); }
                size_t k = place(within(round((l - 2. * t) / (n * 0.16)), 2., 24.));
                Xf lean = xf_turn(1, 24.);
                for (size_t i = 0; i < k; i++) { double x = -l / 2. + t + (l - 2. * t) * ((double)i + 0.5) / (double)k; Shape a = slab(n * 0.03, n - 2. * t, high * 0.95, 0.); set_down(&g, &a, &lean, ON(x, 0.), high * 0.42, turn); }
            } else if (kind == 4) {
                double r_ = n * 0.46;
                D2 prof[9] = {{{0., -sunk}}, {{r_, -sunk}}, {{r_, high * 0.5}}, {{r_ * 0.93, high * 0.58}}, {{r_ * 0.7, high * 0.58}}, {{r_ * 0.7, high * 0.34}}, {{r_ * 0.5, high * 0.34}}, {{r_ * 0.46, high * 0.8}}, {{0., high * 0.86}}};
                size_t k = upper_n(place(floor(l / (n * 1.02))), 1);
                for (size_t i = 0; i < k; i++) { double x = ((double)i - (double)(k - 1) / 2.) * l / (double)k; Shape a = {.is = SHAPE_LATHE, .lathe = {.prof = {prof, 9, 9}, .seg = 20}}; set_down(&g, &a, NULL, ON(x, 0.), 0., turn); }
            } else if (kind == 5) {                  // pipes side by side, with a clamp across
                size_t k = within_n(place(round(n / (s->high * 0.8))), 2, 5);
                double r_ = least(n / (double)k * 0.36, most(high, s->high * 0.5) * 0.5), radii[6];
                for (int i = 0; i < 6; i++) radii[i] = r_;
                for (size_t i = 0; i < k; i++) {
                    double y = -n / 2. + n * ((double)i + 0.5) / (double)k;
                    D3 pts[6] = {{{-l / 2., y, -r_}}, {{-l / 2., y, r_ * 0.9}}, {{-l / 2. + r_ * 0.4, y, r_ * 1.2}}, {{l / 2. - r_ * 0.4, y, r_ * 1.2}}, {{l / 2., y, r_ * 0.9}}, {{l / 2., y, -r_}}};
                    Shape a = {.is = SHAPE_TUBE, .tube = {.pts = {pts, 6, 6}, .radii = {radii, 6, 6}, .seg = 10, .cap = true}};
                    set_down(&g, &a, NULL, 0., 0., 0., turn);
                }
                for (int i = 0; i < 2; i++) { Shape a = slab(r_ * 1.1, n * 0.96, r_ * 2.5 + sunk, r_ * 0.2); set_down(&g, &a, NULL, ON(l * (i ? 0.28 : -0.28), 0.), (r_ * 2.5 - sunk) / 2., turn); }
            } else {
                double c = n * 0.3;
                D2 outer[6] = {{{-l / 2. + c, -n / 2.}}, {{l / 2., -n / 2.}}, {{l / 2., n / 2. - c}}, {{l / 2. - c, n / 2.}}, {{-l / 2., n / 2.}}, {{-l / 2., -n / 2. + c}}};
                Shape a = {.is = SHAPE_SHEET, .sheet = {.outer = {outer, 6, 6}, .t = high * 0.7 + sunk, .bev = bev, .seg = 2}};
                set_down(&g, &a, NULL, 0., 0., -sunk, turn);
            }
#undef ON
        }
    }
    if (!g.out.n) return "greeble() found no flat face on that side large enough for `size`";
    *out = form_joined(mem, g.out.p, g.out.n);
    return NULL;
}

// ---- bodies made one skin on a grid: melted together, grown, shrunk or only made whole
typedef struct { Grid *g; const Grid *o; Net *net; float r, grow, cell; V3s ways; } Melt;
static void melted(void *of, size_t from, size_t to) { Melt *m = of; for (size_t i = from; i < to; i++) { float a = m->g->d.p[i], b = m->o->d.p[i]; m->g->d.p[i] = m->r > 0.f ? grid_melt(a, b, m->r) : leastf(a, b); } }
static V3 slope(const Grid *g, V3 p, float by) { V3 w; for (int k = 0; k < 3; k++) { V3 a = p, b = p; a.c[k] -= by; b.c[k] += by; w.c[k] = grid_value(g, b) - grid_value(g, a); } return w; }
static void onto(void *of, size_t from, size_t to) {   // onto the skin itself, where the net only came near it
    Melt *m = of;
    for (size_t i = from; i < to; i++) {
        V3 *p = &AT(m->net->p, i);
        for (int k = 0; k < 2; k++) {
            V3 way = slope(m->g, *p, m->cell * 0.5f);
            for (int c = 0; c < 3; c++) way.c[c] /= m->cell;
            float by = grid_value(m->g, *p) / mostf(dot(way, way), 0.3f);
            if (fabsf(by) < m->cell * 0.6f) *p = sub(*p, mul(way, by));
        }
    }
}
static void outward(void *of, size_t from, size_t to) { Melt *m = of; for (size_t i = from; i < to; i++) AT(m->ways, i) = unit(slope(m->g, AT(m->net->p, i), m->cell)); }
typedef struct { V3 at, n; bool is; } MetAt;
LIST(MetAt, Mets);
typedef struct { Mem *mem; const Net *net; const Bvh *trees; size_t many; float cell, grow, r; Mets met; Ids start, beside; V3s to; } Keen;
/// What each point lies on, and which way that looks. Where two are melted together it stays.
static void meet(void *of, size_t from, size_t to) {
    Keen *k = of;
    for (size_t i = from; i < to; i++) {
        V3 p = AT(k->net->p, i);
        MetAt out = {.is = false};
        Near near, best = {0};
        size_t within_ = 0, tree = SIZE_MAX;
        if (k->r > 0.f) for (size_t t = 0; t < k->many; t++) within_ += bvh_nearest(&k->trees[t], p, k->r, &near);
        if (within_ < 2) for (size_t t = 0; t < k->many; t++) if (bvh_nearest(&k->trees[t], p, k->cell * 2.f + fabsf(k->grow), &near) && (tree == SIZE_MAX || risingf(near.d) < risingf(best.d))) { best = near; tree = t; }
        if (tree != SIZE_MAX) { Tri3 c = AT(k->trees[tree].tris, best.tri); out.n = unit(cross(sub(c.p[1], c.p[0]), sub(c.p[2], c.p[0]))); out.at = add(best.at, mul(out.n, k->grow)); out.is = true; }
        AT(k->met, i) = out;
    }
}
/// Each point goes where the planes of the true faces about it meet, by steps, from where it is.
static void keener(void *of, size_t from, size_t to) {
    Keen *k = of;
    Ids near = {0};
    for (size_t i = from; i < to; i++) {
        V3 p = AT(k->net->p, i), x = p;
        near.n = 0;
        for (size_t j = AT(k->start, i); j < AT(k->start, i + 1); j++) if (AT(k->met, AT(k->beside, j)).is) PUSH(k->mem, near, AT(k->beside, j));
        if (AT(k->met, i).is) PUSH(k->mem, near, (uint32_t)i);
        if (near.n >= 3) for (int s = 0; s < 12; s++) for (size_t j = 0; j < near.n; j++) { MetAt m = AT(k->met, near.p[j]); x = sub(x, mul(m.n, dot(sub(x, m.at), m.n) * 0.8f)); }
        AT(k->to, i) = len(sub(x, p)) < k->cell * 1.2f ? x : p;
    }
}
Why form_fuse(Mem *mem, const Fuse *s, const Mesh *of, size_t n_of, unsigned threads, Mesh *out) {
    if (!n_of) return "nothing is left of it";
    size_t cap = 0, cap2 = 0;
    Net *nets = mem_grow(mem, NULL, &cap, n_of, sizeof *nets);
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX), at;
    for (size_t i = 0; i < n_of; i++) nets[i] = net_of(mem, &of[i], threads);
    for (size_t i = 0; i < n_of; i++) if (!net_closed(&nets[i], threads, &at)) return solid_why(mem, "a solid is not closed (an open edge at [%.3f, %.3f, %.3f]); mend() closes it, or thicken() a sheet", (double)at.c[0], (double)at.c[1], (double)at.c[2]);
    for (size_t i = 0; i < n_of; i++) { Box3 b = net_box(&nets[i]); lo = lower(lo, b.lo); hi = upper(hi, b.hi); }
    float size = len(sub(hi, lo)), r = (float)s->r, grow = (float)s->grow, wide_ = mostf(grow, 0.f) + r * 0.3f;
    // Fine enough for the melt to be round, and no finer than its size asks.
    float cell = s->cell.has ? (float)s->cell.x : mostf(leastf(leastf(size / 150.f, r > 0.f ? r / 5.f : FLT_MAX), (fabsf(grow) > 0.f ? fabsf(grow) / 5.f : FLT_MAX) * 1.6f), size / 420.f);
    cell = grid_cell_for(lo, hi, v3(wide_, wide_, wide_), cell);
    float band = mostf(r, fabsf(grow)) + cell * 4.f, pad = wide_ + cell * 3.5f;
    static const float OFF[3] = {0.137f, 0.211f, 0.173f};
    V3 from;
    size_t n[3];
    for (int k = 0; k < 3; k++) { from.c[k] = lo.c[k] - pad - cell * OFF[k]; n[k] = place((double)ceilf((hi.c[k] + pad - from.c[k]) / cell)) + 1; }
    Grid g, o;
    Why why = grid_laid(mem, &nets[0], cell, from, n, band, threads, &g);
    Melt m = {.g = &g, .o = &o, .r = r, .grow = grow, .cell = cell};
    for (size_t i = 1; i < n_of && !why; i++) {
        Mem own;
        mem_open(&own);
        why = grid_laid(&own, &nets[i], cell, from, n, band, threads, &o);
        if (!why && o.d.n != g.d.n) give_up("two grids of one size that are not");
        if (!why) share(g.d.n, 1 << 16, threads, melted, &m);
        else why = solid_why(mem, "%s", why);
        mem_close(&own);
    }
    if (why) return why;
    if (grow != 0.f) for (size_t i = 0; i < g.d.n; i++) g.d.p[i] -= grow;
    Net net = grid_net(mem, &g, false, threads);
    if (!net.tris.n) return "nothing is left of it";
    bool edged = r == 0.f && grow <= 0.f;
    m.net = &net;
    if (!edged) share(net.p.n, 1024, threads, onto, &m);
    if (grow <= 0.f) {
        Bvh *trees = mem_grow(mem, NULL, &cap2, n_of, sizeof *trees);
        for (size_t i = 0; i < n_of; i++) {
            Tri3s t = {0};
            for (size_t j = 0; j < nets[i].tris.n; j++) { Tri v = AT(nets[i].tris, j); PUSH(mem, t, (Tri3){{AT(nets[i].p, v.v[0]), AT(nets[i].p, v.v[1]), AT(nets[i].p, v.v[2])}}); }
            trees[i] = bvh_new(mem, t, threads);
        }
        Keen k = {.mem = mem, .net = &net, .trees = trees, .many = n_of, .cell = cell, .grow = grow, .r = r};
        SIZED(mem, k.met, net.p.n); SIZED(mem, k.to, net.p.n); SIZED(mem, k.beside, net.tris.n * 3);
        k.start = zeroes_u32(mem, net.p.n + 1);
        Ids next = zeroes_u32(mem, net.p.n);
        for (size_t i = 0; i < net.tris.n; i++) for (int j = 0; j < 3; j++) AT(k.start, AT(net.tris, i).v[j] + 1)++;
        for (size_t i = 0; i < net.p.n; i++) AT(k.start, i + 1) += AT(k.start, i);
        for (size_t i = 0; i < net.tris.n; i++) for (int j = 0; j < 3; j++) { Tri t = AT(net.tris, i); uint32_t v = t.v[j]; AT(k.beside, AT(k.start, v) + AT(next, v)) = t.v[(j + 1) % 3]; AT(next, v)++; }
        share(net.p.n, 256, threads, meet, &k);
        share(net.p.n, 1024, threads, keener, &k);
        net.p = k.to;
    }
    Mesh skin = net_mesh(mem, &net);
    size_t most_ = lower_n(s->has_tris ? s->tris : 40000, faces_of(&skin));
    why = solid_fewer(mem, &skin, s->has_tris ? most_ : 12, s->has_tris ? 0.f : cell * 0.06f, out);
    if (why) return why;
    size_t faces = faces_of(out);
    if (!edged) {
        // Shaded as the skin it was thinned from, but at the corners it kept.
        Net thin = {.p = out->at};
        m.net = &thin;
        SIZED(mem, m.ways, out->at.n);
        share(out->at.n, 1024, threads, outward, &m);
        Floats soft = zeroes(mem, faces);
        for (size_t f = 0; f < faces; f++) {
            V3 w = unit(face_way(out, f));
            bool all = true;
            for (size_t k = 0; k < 3; k++) all &= dot(w, AT(m.ways, AT(out->corners, f * 3 + k))) > 0.88f;
            AT(soft, f) = all ? 1.f : 0.f;
        }
        Data d = {.kind = OF_V3, .v3 = m.ways};
        if (!mesh_set(mem, out, "normal", BY_POINT, &d)) give_up("a way for each point that is not");
        set_f32(mem, out, "soft", BY_FACE, soft);
    }
    if (!v2s(out, "uv")) { V2s uv = {0}; SIZED(mem, uv, out->corners.n); FILL(uv, uv2(0.f, 0.f)); set_v2(mem, out, "uv", BY_CORNER, uv); }
    if (!f32s(out, "wear")) set_f32(mem, out, "wear", BY_FACE, zeroes(mem, faces));
    return NULL;
}
static D2 heading(D2s p, size_t i) { double x = AT(p, i + 1).c[0] - AT(p, i).c[0], y = AT(p, i + 1).c[1] - AT(p, i).c[1], l = most(hypot(x, y), 1e-12); return d2(x / l, y / l); }
/// An outline's gentle turns in finer steps, its corners as they are.
static D2s rounded(Mem *mem, D2s p) {
    size_t n = p.n;
    Flags soft = flags(mem, n);
    D2s out = {0};
    for (size_t i = 1; i + 1 < n; i++) { D2 a = heading(p, i - 1), b = heading(p, i); AT(soft, i) = a.c[0] * b.c[0] + a.c[1] * b.c[1] > 0.7; }
    for (size_t i = 0; i < n; i++) {
        PUSH(mem, out, AT(p, i));
        if (i + 1 == n || !(AT(soft, i) || AT(soft, i + 1))) continue;
        D2 b = AT(p, i), c = AT(p, i + 1), a, d;
        // Past an end the line goes on as it bends there.
#define ON(x, y, z) d2(x.c[0] + (x.c[0] - y.c[0]) - 0.5 * (x.c[0] - 2. * y.c[0] + z.c[0]), x.c[1] + (x.c[1] - y.c[1]) - 0.5 * (x.c[1] - 2. * y.c[1] + z.c[1]))
        if (AT(soft, i)) a = AT(p, i - 1); else { D2 z = AT(p, i + 2); a = ON(b, c, z); }
        if (AT(soft, i + 1)) d = AT(p, i + 2); else { D2 z = AT(p, i - 1); d = ON(c, b, z); }
#undef ON
        for (int s = 1; s < 6; s++) {
            double t = (double)s / 6.;
            D2 q;
            for (int k = 0; k < 2; k++) q.c[k] = b.c[k] + 0.5 * t * (c.c[k] - a.c[k] + t * (2. * a.c[k] - 5. * b.c[k] + 4. * c.c[k] - d.c[k] + t * (3. * (b.c[k] - c.c[k]) + d.c[k] - a.c[k])));
            PUSH(mem, out, q);
        }
    }
    for (size_t i = 0; i < out.n; i++) AT(out, i).c[0] = most(AT(out, i).c[0], 0.);
    return out;
}
Shape form_rounder(Mem *mem, const Shape *s) {
    Shape o = *s;
    if (s->is == SHAPE_LATHE && s->lathe.seg >= 12) { o.lathe.prof = rounded(mem, s->lathe.prof); o.lathe.seg = s->lathe.seg > 96 ? s->lathe.seg : 96; }
    else if (s->is == SHAPE_TUBE && s->tube.seg >= 8) o.tube.seg = s->tube.seg > 32 ? s->tube.seg : 32;
    else if (s->is == SHAPE_MOVED) { size_t cap = 0; Shape *of = mem_grow(mem, NULL, &cap, 1, sizeof *of); *of = form_rounder(mem, s->of); o.of = of; }
    return o;
}

// ---- flat shapes: a gear's teeth, `n` of them, module `m`, by the involute of a 20 degree gear; holes in rows over a rectangle
static double involute(double base, double r) { double c = acos(within(base / r, -1., 1.)); return tan(c) - c; }
D2s form_gear(Mem *mem, uint32_t n_, double m, bool inside) {
    double n = (double)(n_ > 4 ? n_ : 4), pitch = n * m / 2., base = pitch * cos(turned_deg64(20.));
    double top = inside ? pitch + 1.2 * m : pitch + m, foot = inside ? pitch - m : pitch - 1.25 * m;
    double half = PI64 / 2. / n + involute(base, pitch), start = most(foot, base);
    D2s out = {0};
    for (size_t t = 0; t < (size_t)n; t++) {
        double mid = TAU64 * (double)t / n;
        D2 one[7];
        size_t many = 0;
        if (foot < base) one[many++] = d2(foot, half * 1.02);
        for (int i = 0; i <= 5; i++) { double r = start + (top - start) * (double)i / 5.; one[many++] = d2(r, most(half - involute(base, r), 0.12 / n)); }
        for (size_t i = 0; i < many * 2; i++) { D2 q = SPOT(one, i < many ? i : many * 2 - 1 - i); double a = i < many ? mid - q.c[1] : mid + q.c[1]; PUSH(mem, out, d2(q.c[0] * cos(a), q.c[0] * sin(a))); }
    }
    return out;
}
static D2s ring(Mem *mem, double cx, double cy, double r, size_t n, double a0) { D2s p = {0}; for (size_t i = 0; i < n; i++) { double a = turned_deg64(a0 + 360. * (double)i / (double)n); PUSH(mem, p, d2(cx + r * cos(a), cy + r * sin(a))); } return p; }
static bool fits(D2s p, double iw, double ih) { for (size_t i = 0; i < p.n; i++) if (!(fabs(AT(p, i).c[0]) <= iw + 1e-9 && fabs(AT(p, i).c[1]) <= ih + 1e-9)) return false; return true; }
static bool odd(int64_t x) { return ((uint64_t)x & 1) != 0; }
Flats form_holes(Mem *mem, const char *how, double w, double h, double cell, double wall, double rim) {
    Flats out = {0};
    double iw = w / 2. - rim, ih = h / 2. - rim;
    bool hex = !strcmp(how, "hex");
    if (hex || !strcmp(how, "round")) {
        double dx = cell, dy = cell * 0.8660254, r = hex ? (cell - wall) / 2. / 0.8660254 : (cell - wall) / 2.;
        int64_t nx = whole(ceil(iw / dx)) + 1, ny = whole(ceil(ih / dy)) + 1;
        for (int64_t j = -ny; j <= ny; j++) for (int64_t i = -nx; i <= nx; i++) { D2s p = ring(mem, ((double)i + (odd(j) ? 0.5 : 0.)) * dx, (double)j * dy, r, hex ? 6 : 16, hex ? 30. : 0.); if (fits(p, iw, ih)) PUSH(mem, out, p); }
    } else if (!strcmp(how, "slots")) {
        int64_t n = whole(most(floor((2. * ih + wall) / cell), 1.));
        double t = (cell - wall) / 2.;
        for (int64_t j = 0; j < n; j++) {
            double y = ((double)j - (double)(n - 1) / 2.) * cell;
            D2s p = {0};
            for (int i = 0; i <= 6; i++) { double a = turned_deg64(-90. + 30. * (double)i); PUSH(mem, p, d2(iw - t + t * cos(a), y + t * sin(a))); }
            for (int i = 0; i <= 6; i++) { double a = turned_deg64(90. + 30. * (double)i); PUSH(mem, p, d2(-iw + t + t * cos(a), y + t * sin(a))); }
            PUSH(mem, out, p);
        }
    } else {                                         // squares along the sides, or on their points
        const double ROOT2 = 1.41421356237309504880;
        double r = (cell - wall) / 2. * ROOT2;
        if (!strcmp(how, "diamond")) {
            double step = cell * ROOT2;
            int64_t nx = whole(ceil(iw / step)) * 2 + 2, ny = whole(ceil(ih / step)) * 2 + 2;
            for (int64_t j = -ny; j <= ny; j++) for (int64_t i = -nx; i <= nx; i++) if (!odd(i + j)) { D2s p = ring(mem, (double)i * step / 2., (double)j * step / 2., r, 4, 0.); if (fits(p, iw, ih)) PUSH(mem, out, p); }
        } else {
            int64_t nx = whole(most(floor((2. * iw + wall) / cell), 1.)), ny = whole(most(floor((2. * ih + wall) / cell), 1.));
            for (int64_t j = 0; j < ny; j++) for (int64_t i = 0; i < nx; i++) PUSH(mem, out, ring(mem, ((double)i - (double)(nx - 1) / 2.) * cell, ((double)j - (double)(ny - 1) / 2.) * cell, r, 4, 45.));
        }
    }
    return out;
}
