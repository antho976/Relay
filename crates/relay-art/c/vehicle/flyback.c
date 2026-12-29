// The other side of torn skin on what flies: one sheet with its outside, so that the two stay together when they are thinned.
#include <stdlib.h>
#include <float.h>
#include "vehicle/fly.h"
#include "vehicle/crash.h"

/// Where the inside of a shell lies: points at one place are one, and those of an open edge stay where they are.
typedef struct { D3 p; uint32_t point; } Spot1;
typedef struct { uint32_t a, b; } Edge1;
LIST(Spot1, Spot1s);
LIST(Edge1, Edge1s);
typedef struct { Ids is; D3s at; Flags open; double behind; } Inner;   // `is`: of each point of those parts, one after the other
static int by_place(const void *a, const void *b) {
    const Spot1 *x = a, *y = b;
    for (int k = 0; k < 3; k++) if (x->p.c[k] != y->p.c[k]) return x->p.c[k] < y->p.c[k] ? -1 : 1;
    return x->point < y->point ? -1 : x->point > y->point;
}
static int by_ends(const void *a, const void *b) { const Edge1 *x = a, *y = b; return x->a != y->a ? (x->a < y->a ? -1 : 1) : x->b < y->b ? -1 : x->b > y->b; }
static Inner inner_of(Mem *mem, const Craft *b, const uint8_t *take, const uint8_t *seen, double behind) {
    Inner o = {.behind = behind};
    Spot1s all = {0};
    for (size_t k = 0; k < b->parts.n; k++) if (take[k]) EACH(D3, p, AT(b->parts, k)->s.p) PUSH(mem, all, ((Spot1){p, (uint32_t)all.n}));
    SIZED(mem, o.is, all.n);
    if (all.n) qsort(all.p, all.n, sizeof *all.p, by_place);
    for (size_t i = 0; i < all.n; i++) {
        D3 p = AT(all, i).p;
        if (!i || dlen(dsub(p, AT(all, i - 1).p)) > 0.) PUSH(mem, o.at, p);
        AT(o.is, AT(all, i).point) = (uint32_t)o.at.n - 1;
    }
    D3s way = {0};
    Edge1s edges = {0};
    SIZED(mem, way, o.at.n);
    SIZED(mem, o.open, o.at.n);
    FILL(way, d3(0., 0., 0.));
    FILL(o.open, false);
    size_t first = 0, nth = 0;
    for (size_t part = 0; part < b->parts.n; part++) {
        const Shell *s = &AT(b->parts, part)->s;
        if (take[part]) for (size_t i = 0; i < s->t.n; i++) {
            Tri t = AT(s->t, i);
            D3 a = AT(s->p, t.v[0]), w = dcross(dsub(AT(s->p, t.v[1]), a), dsub(AT(s->p, t.v[2]), a));
            for (int k = 0; k < 3; k++) {
                uint32_t p = AT(o.is, first + t.v[k]), q = AT(o.is, first + t.v[(k + 1) % 3]);
                if (!seen || seen[nth + i]) AT(way, p) = dadd(AT(way, p), w);
                PUSH(mem, edges, ((Edge1){p < q ? p : q, p < q ? q : p}));
            }
        }
        if (take[part]) first += s->p.n;
        nth += s->t.n;
    }
    if (edges.n) qsort(edges.p, edges.n, sizeof *edges.p, by_ends);
    for (size_t i = 0, k; i < edges.n; i = k) {
        for (k = i + 1; k < edges.n && !by_ends(&AT(edges, i), &AT(edges, k)); k++) {}
        if (k == i + 1) AT(o.open, AT(edges, i).a) = AT(o.open, AT(edges, i).b) = true;
    }
    // So do those of a sharp fold, whose inside has no room.
    for (size_t part = first = nth = 0; part < b->parts.n; part++) {
        const Shell *s = &AT(b->parts, part)->s;
        if (take[part]) for (size_t i = 0; i < s->t.n; i++) {
            if (seen && !seen[nth + i]) continue;
            Tri t = AT(s->t, i);
            D3 a = AT(s->p, t.v[0]), w = dcross(dsub(AT(s->p, t.v[1]), a), dsub(AT(s->p, t.v[2]), a));
            for (int k = 0; k < 3; k++) { uint32_t p = AT(o.is, first + t.v[k]); if (ddot(w, AT(way, p)) < 0.35 * dlen(w) * dlen(AT(way, p))) AT(o.open, p) = true; }
        }
        if (take[part]) first += s->p.n;
        nth += s->t.n;
    }
    for (size_t i = 0; i < o.at.n; i++) if (!AT(o.open, i) && dlen(AT(way, i)) > 0.) AT(o.at, i) = dmad(AT(o.at, i), dunit(AT(way, i)), -behind);
    return o;
}
/// One triangle's back between the points `to`. Where all three stay in their places it goes in at its middle.
static void back_put(Shell *s, const Inner *in, size_t first, size_t i, const uint32_t to[3]) {
    Tri t = AT(s->t, i);
    bool soft = AT(s->soft, i);
    if (!in->at.n || !AT(in->open, AT(in->is, first + t.v[0])) || !AT(in->open, AT(in->is, first + t.v[1])) || !AT(in->open, AT(in->is, first + t.v[2]))) {
        PUSH(s->mem, s->t, ((Tri){{to[0], to[2], to[1]}}));
        PUSH(s->mem, s->soft, soft);
        return;
    }
    D3 a = AT(s->p, to[0]), b = AT(s->p, to[1]), c = AT(s->p, to[2]), n = dcross(dsub(b, a), dsub(c, a));
    if (dlen(n) < 1e-12) return;
    uint32_t mid = shell_own(s, dmad(dmul(dadd(a, dadd(b, c)), 1. / 3.), dunit(n), -least(in->behind, 0.1 * sqrt(dlen(n)))), dmul(dunit(n), -1.));
    for (int k = 0; k < 3; k++) { PUSH(s->mem, s->t, ((Tri){{to[(k + 1) % 3], to[k], mid}})); PUSH(s->mem, s->soft, soft); }
}
void crash_lined(Craft *b, const char *bone, unsigned stuffs, double behind) {
    Mem own;
    mem_open(&own);
    Flags take = {0};
    EACH(PartAt, p, b->parts) PUSH(&own, take, craft_is(p->bone, bone) && stuffs >> p->of & 1);
    Inner in = inner_of(&own, b, take.p, NULL, behind);
    size_t first = 0;
    for (size_t part = 0; part < b->parts.n; part++) {
        if (!AT(take, part)) continue;
        Shell *s = &AT(b->parts, part)->s;
        size_t n = s->p.n, m = s->t.n;
        // Its ways out as its triangles lie: what was bent may have the old ones.
        D3s ways = {0};
        SIZED(&own, ways, n);
        FILL(ways, d3(0., 0., 0.));
        EACH(Tri, t, s->t) { D3 a = AT(s->p, t.v[0]), w = dcross(dsub(AT(s->p, t.v[1]), a), dsub(AT(s->p, t.v[2]), a)); for (int k = 0; k < 3; k++) AT(ways, t.v[k]) = dadd(AT(ways, t.v[k]), w); }
        for (size_t i = 0; i < n; i++) { D3 way = dlen(AT(ways, i)) > 1e-12 ? dunit(AT(ways, i)) : AT(s->n, i); if (dlen(AT(s->n, i)) > 0.5) AT(s->n, i) = way; shell_own(s, AT(in.at, AT(in.is, first + i)), dmul(way, -1.)); }
        for (size_t i = 0; i < m; i++) { Tri t = AT(s->t, i); back_put(s, &in, first, i, (uint32_t[3]){t.v[0] + (uint32_t)n, t.v[1] + (uint32_t)n, t.v[2] + (uint32_t)n}); }
        first += n;
    }
    mem_close(&own);
}

/// Every triangle whose back is seen from one of ten places round the thing gets one.
void fly_backs(Craft *b) {
    static const double FROM[10][2] = {{0., 8.}, {45., 25.}, {90., 8.}, {135., 25.}, {180., 8.}, {225., 25.}, {270., 8.}, {315., 25.}, {20., 62.}, {200., -20.}};
    Mem own;
    mem_open(&own);
    D3s all = {0};
    EACH(PartAt, p, b->parts) EACH(Tri, t, p->s.t) for (int k = 0; k < 3; k++) PUSH(&own, all, AT(p->s.p, t.v[k]));
    Flags seen = {0};
    SIZED(&own, seen, all.n / 3);
    FILL(seen, false);
    for (size_t v = 0; v < 10 && all.n; v++) {
        Mem one;
        mem_open(&one);
        double t = radians(FROM[v][0]), up = radians(FROM[v][1]);
        D3 to = d3(sin(t) * cos(up), -cos(t) * cos(up), sin(up)), x = dunit(dcross(d3(0., 0., 1.), to)), y = dcross(to, x);
        D3s at = {0};
        EACH(D3, p, all) PUSH(&one, at, d3(ddot(p, x), ddot(p, y), ddot(p, to)));
        Ids of = crash_foremost(&one, &at, 3200., 1e-4);
        EACH(uint32_t, i, of) {
            if (i == UINT32_MAX || AT(seen, i)) continue;
            D3 a = AT(at, i * 3), n = dcross(dsub(AT(at, i * 3 + 1), a), dsub(AT(at, i * 3 + 2), a));
            if (n.c[2] < 0.) AT(seen, i) = true;
        }
        mem_close(&one);
    }
    // The back of what flies is one sheet with its front, joined to it all along a torn edge: thinned, the two keep their places. How far
    // in it lies goes by the size of the whole.
    double span = 0.;
    EACH(D3, p, all) span = most(span, dlen(dsub(p, AT(all, 0))));
    double behind = least(span * 1.5e-4, 0.0025);
    size_t which = 0, point = 0;
    Flags take = {0};
    EACH(PartAt, p, b->parts) PUSH(&own, take, p->of != GLASS);
    Inner in = {0};
    static const Inner NONE = {0};
    if (all.n) in = inner_of(&own, b, take.p, seen.p, behind);
    for (size_t nth_ = 0; nth_ < b->parts.n; nth_++) {
        Shell *s = &AT(b->parts, nth_)->s;
        size_t n = s->t.n, first = which, from = point;
        which += n;
        bool sheet = AT(take, nth_);
        if (sheet) point += s->p.n;
        for (size_t i = 0; i < n; i++) {
            if (!AT(seen, first + i)) continue;
            Tri t = AT(s->t, i);
            D3 a = AT(s->p, t.v[0]), w = dunit(dcross(dsub(AT(s->p, t.v[1]), a), dsub(AT(s->p, t.v[2]), a)));
            uint32_t to[3];
            for (int k = 0; k < 3; k++) {
                D3 way = AT(s->n, t.v[k]);
                to[k] = shell_own(s, sheet ? AT(in.at, AT(in.is, from + t.v[k])) : dmad(AT(s->p, t.v[k]), w, -1e-4), dmul(dlen(way) < 1e-9 ? w : way, -1.));
            }
            back_put(s, sheet ? &in : &NONE, from, i, to);
        }
    }
    mem_close(&own);
}
