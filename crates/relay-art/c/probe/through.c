// What goes through what: a magazine that stands in its pouch and comes out again through the wall, cloth that shows through a plate. Two pieces that push
// into each other are mostly fastened so (a rivet, a strap's end), and hundreds of such pairs are in any good model. What is wrong is seen: the skin of the one
// is parted by the other into places that show, and one of them has no business there. So each piece is walked over near the other, and where the other's
// faces cut the way, there it is parted; of each part it is asked how much of it shows, how far it stands out and how it comes through.
#include <float.h>
#include <stdlib.h>
#include <stdio.h>
#include "base/sort.h"
#include "probe/probe.h"

#define F(...) jot_fmt(m, __VA_ARGS__)
static uint64_t two(uint32_t a, uint32_t b) { return (uint64_t)a << 32 | b; }
typedef struct { const ProbeFile *f; const ProbeForm *o; Wide tree; Ids first, face; float fine; Keyeds pairs; } Work;
typedef struct { const Ids *piece; uint32_t is; } Only;
static bool only(void *of, const Met *h) { const Only *x = of; return AT(*x->piece, h->tri) == x->is; }

// ---- which pieces cut each other at all
typedef struct { Mem mem; Keyeds l; } Own;
LIST(Own, Owns);
typedef struct { const Work *w; Owns own; } Cutting;
enum { EDGES = 2048 };
typedef struct { Own *own; const Ids *piece; uint32_t is; } Meets;
static bool meets(void *of, const Met *h) {
    Meets *x = of;
    const uint32_t p = AT(*x->piece, h->tri);
    if (p == x->is) return true;
    const uint64_t key = p < x->is ? two(p, x->is) : two(x->is, p);
    for (size_t i = x->own->l.n; i > 0 && i + 6 > x->own->l.n; i--) if (x->own->l.p[i - 1].key == key) return true;
    PUSH(&x->own->mem, x->own->l, ((Keyed){key, 0}));
    return true;
}
static void cutting(void *of, size_t from, size_t to) {
    Cutting *c = of;
    const ProbeForm *o = c->w->o;
    for (size_t e = from; e < to; e++) {
        const Edge x = AT(o->edges.ends, e);
        const uint32_t face = AT(o->edges.corner_face, AT(o->edges.corners, AT(o->edges.start, e)));
        const V3 p = AT(o->mesh.at, x.v[0]), d = sub(AT(o->mesh.at, x.v[1]), p);
        Meets k = {&AT(c->own, from / EDGES), &o->piece, AT(o->piece, face)};
        if (len(d) > 0.f) wide_passes(&c->w->tree, 0, p, unit(d), len(d), meets, &k);
    }
}

// ---- one piece walked over near another
typedef struct { double area, seen; float high, deep; V3 at, top; double along; size_t cuts, n; } Part;      // along: how much the two go the same way where it is parted
LIST(Part, Parts);
typedef struct { uint32_t v[2]; } Side;
static uint32_t top(Ids up, uint32_t v) { while (AT(up, v) != v) { AT(up, v) = AT(up, AT(up, v)); v = AT(up, v); } return v; }
static bool near_box(V3 a, V3 b, V3 lo, V3 hi) { for (int k = 0; k < 3; k++) if (mostf(a.c[k], b.c[k]) < lo.c[k] || leastf(a.c[k], b.c[k]) > hi.c[k]) return false; return true; }
/// The skin of piece `a`, cut so fine near `b` that no edge there is longer than `fine`.
static void walked(Mem *m, const Work *w, uint32_t a, uint32_t b, float fine, V3s *at, Tris *tris) {
    const ProbeForm *o = w->o;
    const ProbePiece *pb = &AT(o->pieces, b);
    const V3 more = v3(fine * 3.f, fine * 3.f, fine * 3.f), lo = sub(pb->lo, more), hi = add(pb->hi, more);
    Ids of = {0};
    Keyeds keyed = {0}, spare = {0};
    const uint32_t from = AT(w->first, a), n = AT(w->first, a + 1) - from;
    for (uint32_t i = 0; i < n * 3; i++) PUSH(m, keyed, ((Keyed){AT(o->mesh.corners, AT(w->face, from + i / 3) * 3 + i % 3), i}));
    sort_keyed(m, &keyed, &spare, 1);
    SIZED(m, of, n * 3);
    for (size_t i = 0; i < keyed.n; i++) { if (!i || keyed.p[i].key != keyed.p[i - 1].key) PUSH(m, *at, AT(o->mesh.at, (uint32_t)keyed.p[i].key)); AT(of, keyed.p[i].v) = (uint32_t)at->n - 1; }
    for (uint32_t i = 0; i < n; i++) PUSH(m, *tris, ((Tri){{AT(of, i * 3), AT(of, i * 3 + 1), AT(of, i * 3 + 2)}}));
    for (int pass = 0; pass < 14 && tris->n < 120000; pass++) {
        keyed.n = 0;
        for (uint32_t i = 0; i < tris->n; i++) for (uint32_t k = 0; k < 3; k++) {
            const uint32_t p = tris->p[i].v[k], q = tris->p[i].v[(k + 1) % 3];
            if (len(sub(AT(*at, p), AT(*at, q))) > fine && near_box(AT(*at, p), AT(*at, q), lo, hi)) PUSH(m, keyed, ((Keyed){p < q ? two(p, q) : two(q, p), i * 3 + k}));
        }
        if (!keyed.n) break;
        sort_keyed(m, &keyed, &spare, 1);
        Ids mid = {0};
        SIZED(m, mid, tris->n * 3);
        FILL(mid, PROBE_NONE);
        for (size_t i = 0; i < keyed.n; i++) {
            if (!i || keyed.p[i].key != keyed.p[i - 1].key) { const V3 p = lerp(AT(*at, (uint32_t)(keyed.p[i].key >> 32)), AT(*at, (uint32_t)keyed.p[i].key), .5f); PUSH(m, *at, p); }
            AT(mid, keyed.p[i].v) = (uint32_t)at->n - 1;
        }
        const size_t were = tris->n;
        for (size_t i = 0; i < were; i++) {
            const Tri t = tris->p[i];
            const uint32_t *x = SPAN(mid, i * 3, 3);
            int many = 0, k = 0;
            for (int q = 0; q < 3; q++) many += x[q] != PROBE_NONE;
            if (!many) continue;
            if (many == 3) { tris->p[i] = (Tri){{x[0], x[1], x[2]}}; for (int q = 0; q < 3; q++) PUSH(m, *tris, ((Tri){{t.v[q], x[q], x[(q + 2) % 3]}})); continue; }
            if (many == 1) while (x[k] == PROBE_NONE) k++;
            else while (x[k] != PROBE_NONE) k++;
            // `k` is the side cut, or of two the one that is not.
            const uint32_t p = t.v[k], q = t.v[(k + 1) % 3], r = t.v[(k + 2) % 3];
            if (many == 1) { tris->p[i] = (Tri){{p, x[k], r}}; PUSH(m, *tris, ((Tri){{x[k], q, r}})); continue; }
            const uint32_t y = x[(k + 1) % 3], z = x[(k + 2) % 3];
            tris->p[i] = (Tri){{y, r, z}};
            PUSH(m, *tris, ((Tri){{p, q, y}}));
            PUSH(m, *tris, ((Tri){{p, y, z}}));
        }
    }
}
static float shows(const Work *w, V3 p, V3 n, float eps) {
    enum { RAYS = 16 };
    const V3 o = add(p, mul(n, eps));
    V3 dirs[RAYS];
    Hit hit[FAN];
    for (int i = 0; i < RAYS; i++) {
        const float z = 1.f - 2.f * ((float)i + .5f) / (float)RAYS, a = 2.3999632f * (float)i, r = sqrtf(1.f - z * z);
        const V3 d = add(n, mul(v3(r * cosf(a), r * sinf(a), z), .98f));
        dirs[i] = unit(d);
    }
    wide_bunch(&w->tree, o, dirs, RAYS, 4.f * w->o->big, BUNCH_ANY, hit);
    int free_ = 0;
    for (int i = 0; i < RAYS; i++) free_ += hit[i].t > 1e30f;
    return (float)free_ / (float)RAYS;
}
bool probe_only(const void *of, uint32_t t);
static Parts parted(Mem *m, const Work *w, uint32_t a, uint32_t b) {
    V3s at = {0}, way = {0};
    Tris tris = {0};
    Parts out = {0};
    walked(m, w, a, b, w->fine, &at, &tris);
    Ids up = {0}, slot = {0};
    Floats area = {0};
    Keyeds sides = {0}, spare = {0};
    for (uint32_t i = 0; i < at.n; i++) { PUSH(m, up, i); PUSH(m, way, v3(0.f, 0.f, 0.f)); PUSH(m, area, 0.f); }
    for (uint32_t i = 0; i < tris.n; i++) {
        const Tri t = tris.p[i];
        const V3 n = mul(cross(sub(AT(at, t.v[1]), AT(at, t.v[0])), sub(AT(at, t.v[2]), AT(at, t.v[0]))), .5f);
        for (int k = 0; k < 3; k++) { AT(way, t.v[k]) = add(AT(way, t.v[k]), n); AT(area, t.v[k]) += len(n) / 3.f; const uint32_t p = t.v[k], q = t.v[(k + 1) % 3]; PUSH(m, sides, ((Keyed){p < q ? two(p, q) : two(q, p), 0})); }
    }
    sort_keyed(m, &sides, &spare, 1);
    typedef struct { uint32_t p, q; float along; } CutSide;
    struct { CutSide *p; size_t n, cap; } cut = {0};
    const ProbePiece *pb = &AT(w->o->pieces, b);
    Only it = {&w->o->piece, b};
    for (size_t i = 0; i < sides.n; i++) {
        if (i && sides.p[i].key == sides.p[i - 1].key) continue;
        const uint32_t p = (uint32_t)(sides.p[i].key >> 32), q = (uint32_t)sides.p[i].key;
        const V3 x = AT(at, p), d = sub(AT(at, q), x);
        Met h;
        if (near_box(x, AT(at, q), pb->lo, pb->hi) && len(d) > 0.f && wide_first(&w->tree, 0, x, unit(d), len(d), only, &it, &h)) {
            const V3 nb = unit(face_way(&w->o->mesh, h.tri));
            PUSH(m, cut, ((CutSide){p, q, fabsf(dot(nb, unit(add(AT(way, p), AT(way, q)))))}));
            continue;
        }
        const uint32_t u = top(up, p), v = top(up, q);
        if (u != v) AT(up, u < v ? v : u) = u < v ? u : v;
    }
    SIZED(m, slot, at.n);
    FILL(slot, PROBE_NONE);
    for (uint32_t i = 0; i < at.n; i++) { const uint32_t t = top(up, i); if (AT(slot, t) == PROBE_NONE) { AT(slot, t) = (uint32_t)out.n; PUSH(m, out, ((Part){0})); } Part *x = &AT(out, AT(slot, t)); x->n++; x->area += AT(area, i); }
    for (size_t i = 0; i < cut.n; i++) for (int k = 0; k < 2; k++) { Part *x = &AT(out, AT(slot, top(up, k ? cut.p[i].q : cut.p[i].p))); x->cuts++; x->along += cut.p[i].along; }
    if (out.n < 2) return out;
    Ids asked = {0};
    SIZED(m, asked, out.n);
    FILL(asked, 0);
    const Bvh *tree = &w->o->tree;
    (void)tree;
    for (uint32_t i = 0; i < at.n; i++) {
        const uint32_t s = AT(slot, top(up, i));
        Part *x = &AT(out, s);
        enum { ASKS = 240 };
        const size_t each = x->n / ASKS + 1;
        if (AT(asked, s)++ % each) continue;
        const V3 n = unit(AT(way, i));
        const float e = w->o->big * 1e-5f;
        float is = shows(w, AT(at, i), n, e);
        if (is >= .06f) {
            x->seen += AT(area, i) * (double)each;
            // How far it stands out: to the nearest of the other.
            Near h = {.d = 0.f};
            struct { const Ids *piece; uint32_t is; } q = {&w->o->piece, b};
            if (probe_near(&w->o->tree, AT(at, i), w->o->big, probe_only, &q, &h) && h.d > x->high) { x->high = h.d; x->top = AT(at, i); }

        } else {
            Near h = {.d = 0.f};
            struct { const Ids *piece; uint32_t is; } q = {&w->o->piece, b};
            if (probe_near(&w->o->tree, AT(at, i), w->o->big, probe_only, &q, &h) && h.d > x->deep) x->deep = h.d;
        }
    }
    return out;
}
bool probe_only(const void *of, uint32_t t) { const Only *x = of; return AT(*x->piece, t) == x->is; }

typedef struct { Mem mem; const char *t; } Said;
LIST(Said, Saids);
typedef struct { const Work *w; const Keyeds *pairs; Saids own; } All;
static void each_pair(void *of, size_t from, size_t to) {
    All *x_ = of;
    const Work *w = x_->w;
    const ProbeForm *o = w->o;
    const ProbeFile *f = w->f;
    for (size_t i = from; i < to; i++) for (int k = 0; k < 2; k++) {
        const uint64_t key = AT(*x_->pairs, i).key;
        const uint32_t x = (uint32_t)(key >> 32), y = (uint32_t)key, a = k ? y : x, b = k ? x : y;
        Mem own, *m = &AT(x_->own, i).mem;
        mem_open(&own);
        Parts l = parted(&own, w, a, b);
        size_t seen = 0;
        for (size_t q = 0; q < l.n; q++) seen += l.p[q].seen > 4e-7 && l.p[q].high > 3e-4f;
        if (seen > 1) {
            const ProbePiece *pa = &o->pieces.p[a], *pb = &o->pieces.p[b];
            const char *t = x_->own.p[i].t ? x_->own.p[i].t : "";
            t = F("%s%s#%u %s..%s THROUGH %s#%u %s..%s closed %d %d\n", t, f->parts.p[pa->part].name, a, probe_at(m, pa->lo), probe_at(m, pa->hi), f->parts.p[pb->part].name, b, probe_at(m, pb->lo), probe_at(m, pb->hi), pa->closed, pb->closed);
            for (size_t q = 0; q < l.n; q++) { const Part *p = &l.p[q]; if (p->area > 4e-7) t = F("%s     area %.1f mm2 seen %.1f high %.2f mm along %.2f cuts %zu deep %.2f at %s\n", t, p->area * 1e6, p->seen * 1e6, (double)p->high * 1e3, p->cuts ? p->along / (double)p->cuts : -1., p->cuts, (double)p->deep * 1e3, probe_at(m, p->top)); }
            x_->own.p[i].t = t;
        }
        mem_close(&own);
    }
}
void probe_through(Mem *m, const ProbeFile *f, const ProbeForm *o, unsigned threads, ProbeFinds *out) {
    (void)out;
    Work w = {.f = f, .o = o, .fine = o->big / 350.f};
    if (o->pieces.n < 2) return;
    w.tree = bvh_wide(m, &o->tree, threads);
    Cutting c = {.w = &w};
    SIZED(m, c.own, o->edges.ends.n / EDGES + 1);
    for (size_t i = 0; i < c.own.n; i++) { c.own.p[i] = (Own){0}; mem_open(&c.own.p[i].mem); }
    share(o->edges.ends.n, EDGES, threads, cutting, &c);
    Keyeds pairs = {0}, spare = {0};
    for (size_t i = 0; i < c.own.n; i++) { for (size_t k = 0; k < c.own.p[i].l.n; k++) PUSH(m, pairs, c.own.p[i].l.p[k]); mem_close(&c.own.p[i].mem); }
    if (!pairs.n) return;
    sort_keyed(m, &pairs, &spare, threads);
    Ids next = {0};
    SIZED(m, w.first, o->pieces.n + 1);
    FILL(w.first, 0);
    for (size_t i = 0; i < o->piece.n; i++) w.first.p[o->piece.p[i] + 1]++;
    for (size_t i = 0; i < o->pieces.n; i++) w.first.p[i + 1] += w.first.p[i];
    for (size_t i = 0; i < o->pieces.n; i++) PUSH(m, next, w.first.p[i]);
    SIZED(m, w.face, o->piece.n);
    for (size_t i = 0; i < o->piece.n; i++) w.face.p[next.p[o->piece.p[i]]++] = (uint32_t)i;
    Keyeds once = {0};
    for (size_t i = 0; i < pairs.n; i++) if (!i || pairs.p[i].key != pairs.p[i - 1].key) PUSH(m, once, pairs.p[i]);
    All all = {.w = &w, .pairs = &once};
    SIZED(m, all.own, once.n);
    for (size_t i = 0; i < once.n; i++) { all.own.p[i] = (Said){0}; mem_open(&all.own.p[i].mem); }
    share(once.n, 1, threads, each_pair, &all);
    for (size_t i = 0; i < once.n; i++) { if (getenv("DUMP") && all.own.p[i].t) fputs(all.own.p[i].t, stdout); mem_close(&all.own.p[i].mem); }
}
