#include "base/sort.h"
#include "render/crowd.h"

static inline V3 way(const Put34 *m, V3 d) { V3 o; for (int r = 0; r < 3; r++) o.c[r] = m->m[r][0] * d.c[0] + m->m[r][1] * d.c[1] + m->m[r][2] * d.c[2]; return o; }

/// A box round a box that was put somewhere, a hair wide: numbers are cut off on the way in and out.
static Box3 round_box(const Put34 *out, Box3 b) {
    V3 mid = mul(add(b.lo, b.hi), .5f), half = mul(sub(b.hi, b.lo), .5f), c = put_point(out, mid), h;
    for (int r = 0; r < 3; r++) h.c[r] = (fabsf(out->m[r][0]) * half.c[0] + fabsf(out->m[r][1]) * half.c[1] + fabsf(out->m[r][2]) * half.c[2]) * 1.0001f + fabsf(c.c[r]) * 1e-6f;
    return (Box3){sub(c, h), add(c, h)};
}
/// How much of one a ray may meet, as bits: of numbers over 0 they are in the order of the numbers.
static uint32_t key(Box3 b) {
    V3 d = sub(b.hi, b.lo);
    float a = d.c[0] * d.c[1] + d.c[1] * d.c[2] + d.c[2] * d.c[0];
    uint32_t k;
    memcpy(&k, &a, 4);
    return k;
}

/// The largest on top.
LIST(uint64_t, Tops);
static void top_in(Mem *m, Tops *h, uint64_t x) {
    PUSH(m, *h, x);
    for (size_t i = h->n - 1, up; i && h->p[up = (i - 1) / 2] < x; i = up) { h->p[i] = h->p[up]; h->p[up] = x; }
}
static uint64_t top_out(Tops *h) {
    uint64_t o = AT(*h, 0), x = AT(*h, h->n - 1);
    size_t n = --h->n;
    for (size_t i = 0, k = 1; k < n; i = k, k = i * 2 + 1) {
        if (k + 1 < n && h->p[k + 1] > h->p[k]) k++;
        if (h->p[k] <= x) { h->p[i] = x; return o; }
        h->p[i] = h->p[k]; h->p[k] = x;
    }
    if (n) { if (n == 1) h->p[0] = x; }
    return o;
}

/// The greatest are taken apart, and of their parts the greatest again: where great trees stand in each other's boxes a ray looks into
/// every one of them, so they are put in as their boughs.
static void apart(Mem *m, const Crowd *c, Edges *parts, Box3s *boxes, size_t more) {
    if (parts->n < 2) return;
    Tops all = {0}, heap = {0};
    SIZED(m, all, boxes->n);
    for (size_t i = 0; i < boxes->n; i++) all.p[i] = key(AT(*boxes, i));
    sort_numbers(all.p, all.n);
    uint64_t least = AT(all, all.n - 1 - (more < all.n - 1 ? more : all.n - 1));
    for (size_t i = 0; i < boxes->n; i++) { uint64_t k = key(AT(*boxes, i)); if (k >= least) top_in(m, &heap, k << 32 | i); }
    size_t most = parts->n + more;
    while (heap.n) {
        uint32_t i = (uint32_t)top_out(&heap), out[4];
        if (parts->n + 3 > most) break;
        Edge at = AT(*parts, i);
        const CrowdPut *one = &AT(c->put, at.v[0]);
        Box3 under[4];
        int n = wide_under(&AT(c->kinds, one->kind).tree, at.v[1], out, under);
        for (int k = 0; k < n; k++) {
            Box3 b = round_box(&one->out, under[k]);
            Edge part = {{at.v[0], out[k]}};
            size_t to = i;
            if (k) { to = parts->n; PUSH(m, *parts, part); PUSH(m, *boxes, b); }
            AT(*parts, to) = part; AT(*boxes, to) = b;
            top_in(m, &heap, (uint64_t)key(b) << 32 | to);
        }
    }
}

/// The way back of a place; none where it is flat.
static bool back(const Xf *m, Xf *out) {
    double d = xf_size(m);
    if (fabs(d) < 1e-18 || !isfinite(d)) return false;
    // The normal matrix is the turned inverse, times whatever; here with its true size.
    for (int r = 0; r < 3; r++) {
        double v[3];
        for (int k = 0; k < 3; k++) {
            int r1 = (k + 1) % 3, r2 = (k + 2) % 3, k1 = (r + 1) % 3, k2 = (r + 2) % 3;
            v[k] = (m->m[r1][k1] * m->m[r2][k2] - m->m[r1][k2] * m->m[r2][k1]) / d;
            out->m[r][k] = v[k];
        }
        out->m[r][3] = -(v[0] * m->m[0][3] + v[1] * m->m[1][3] + v[2] * m->m[2][3]);
    }
    return true;
}
static Put34 small(const Xf *a) { Put34 o; for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) o.m[r][c] = (float)a->m[r][c]; return o; }

typedef struct { bool is; CrowdPut put; Box3 box; } Made;
LIST(Made, Mades);
typedef struct { const CrowdPlaces *places; Box3s parts; uint32_t kind; Mades out; } Make;
static void make(void *of, size_t from, size_t to) {
    Make *a = of;
    for (size_t i = from; i < to; i++) {
        const CrowdPlace *p = &AT(*a->places, i);
        Made *o = &AT(a->out, i);
        Xf b;
        *o = (Made){0};
        if (!back(&p->xf, &b)) continue;
        o->is = true;
        o->put = (CrowdPut){small(&p->xf), small(&b), a->kind, p->tint};
        // Round its parts where it is turned, which is closer than round it all.
        for (size_t k = 0; k < a->parts.n; k++) {
            Box3 q = round_box(&o->put.out, AT(a->parts, k));
            o->box = k ? (Box3){lower(o->box.lo, q.lo), upper(o->box.hi, q.hi)} : q;
        }
    }
}

Crowd crowd_new(Mem *m, CrowdManys of, size_t more, unsigned threads) {
    Crowd c = {0};
    Box3s boxes = {0};
    for (size_t j = 0; j < of.n; j++) {
        const CrowdMany *a = &AT(of, j);
        Bvh b = bvh_new(m, a->tris, threads);
        CrowdKind kind = {bvh_wide(m, &b, threads), a->first, (uint32_t)j};
        Box3 all;
        if (!wide_box(&kind.tree, &all)) continue;
        Make w = {.places = &a->places, .kind = (uint32_t)c.kinds.n};
        Ids nodes = {0};
        PUSH(m, nodes, 0); PUSH(m, w.parts, all);
        for (int step = 0; step < 2; step++) {
            Ids next = {0}; Box3s parts = {0};
            for (size_t i = 0; i < nodes.n; i++) {
                uint32_t out[4]; Box3 under[4];
                int n = wide_under(&kind.tree, AT(nodes, i), out, under);
                if (n < 0) { PUSH(m, next, AT(nodes, i)); PUSH(m, parts, AT(w.parts, i)); }
                for (int k = 0; k < n; k++) { PUSH(m, next, out[k]); PUSH(m, parts, under[k]); }
            }
            nodes = next; w.parts = parts;
        }
        PUSH(m, c.kinds, kind);
        SIZED(m, w.out, a->places.n);
        share(a->places.n, 256, threads, make, &w);
        for (size_t i = 0; i < w.out.n; i++) if (w.out.p[i].is) { PUSH(m, c.put, w.out.p[i].put); PUSH(m, boxes, w.out.p[i].box); }
    }
    for (size_t i = 0; i < c.put.n; i++) PUSH(m, c.parts, (Edge){{(uint32_t)i, 0}});
    apart(m, &c, &c.parts, &boxes, more);
    c.tree = boxes_new(m, boxes, threads);
    return c;
}

typedef struct { const Crowd *c; V3 o, d; OnSees sees; void *of; uint32_t i, first; bool met; CrowdMet best; } Walk;
static bool asked(void *of, const Met *m) { Walk *w = of; CrowdMet q = {m->t, m->u, m->v, m->tri + w->first, w->i}; return w->sees(w->of, &q); }
static inline const CrowdKind *at_box(Walk *w, uint32_t box, uint32_t *node, V3 *o, V3 *d) {
    Edge e = AT(w->c->parts, box);
    const CrowdPut *p = &AT(w->c->put, e.v[0]);
    const CrowdKind *k = &AT(w->c->kinds, p->kind);
    w->i = e.v[0]; w->first = k->first; *node = e.v[1];
    *o = put_point(&p->back, w->o); *d = way(&p->back, w->d);
    return k;
}
static float to_first(void *of, uint32_t box, float limit) {
    Walk *w = of; V3 o, d; uint32_t node; Met m;
    const CrowdKind *k = at_box(w, box, &node, &o, &d);
    if (!wide_first(&k->tree, node, o, d, limit, asked, w, &m)) return FLT_MAX;
    w->met = true; w->best = (CrowdMet){m.t, m.u, m.v, m.tri + w->first, w->i};
    return m.t;
}
bool crowd_first(const Crowd *c, V3 o, V3 d, float far, OnSees sees, void *of, CrowdMet *out) {
    Walk w = {.c = c, .o = o, .d = d, .sees = sees, .of = of};
    boxes_walk(&c->tree, o, d, far, to_first, &w);
    if (w.met) *out = w.best;
    return w.met;
}
static float to_pass(void *of, uint32_t box, float limit) {
    Walk *w = of; V3 o, d; uint32_t node;
    const CrowdKind *k = at_box(w, box, &node, &o, &d);
    w->met = !wide_passes(&k->tree, node, o, d, limit, asked, w);
    return w->met ? -1.f : FLT_MAX;
}
bool crowd_passes(const Crowd *c, V3 o, V3 d, float far, OnSees lets, void *of) {
    Walk w = {.c = c, .o = o, .d = d, .sees = lets, .of = of};
    boxes_walk(&c->tree, o, d, far, to_pass, &w);
    return !w.met;
}

/// Where a triangle is of one of them, from where it is in the thing.
Tri3 crowd_corners(const Crowd *c, uint32_t of, const Tri3 *t) {
    const Put34 *m = &AT(c->put, of).out;
    return (Tri3){{put_point(m, t->p[0]), put_point(m, t->p[1]), put_point(m, t->p[2])}};
}
/// And the ways its corners face.
Tri3 crowd_ways(const Crowd *c, uint32_t of, const Tri3 *n) {
    const Put34 *m = &AT(c->put, of).back;
    Tri3 o;
    for (int i = 0; i < 3; i++) {
        V3 a = n->p[i], b;
        for (int k = 0; k < 3; k++) b.c[k] = m->m[0][k] * a.c[0] + m->m[1][k] * a.c[1] + m->m[2][k] * a.c[2];
        o.p[i] = unit(b);
    }
    return o;
}
