// How far two models are from each other, as they stand: points strewn evenly over the one, and the nearest place of the other to each.
#include <float.h>
#include "base/sort.h"
#include "probe/probe.h"

enum { POINTS = 40000 };
typedef struct { const ProbeForm *a, *b; Reals until; double all; size_t n; Floats d; V3s at; Flags out, left; } Strewn;
static float chance(uint32_t *s) { *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5; return (float)(*s >> 8) / 16777216.f; }
static void measure(void *of, size_t from, size_t to) {
    Strewn *w = of;
    const Mesh *s = &w->a->mesh;
    for (size_t i = from; i < to; i++) {
        const double want = ((double)i + .5) / (double)w->n * w->all;
        size_t lo = 0, hi = w->until.n - 1;
        while (lo < hi) { const size_t mid = lo + (hi - lo) / 2; if (w->until.p[mid] < want) lo = mid + 1; else hi = mid; }
        uint32_t seed = (uint32_t)i * 2654435761u + 1u;
        for (int k = 0; k < 3; k++) chance(&seed);
        float u = chance(&seed), v = chance(&seed);
        if (u + v > 1.f) { u = 1.f - u; v = 1.f - v; }
        const V3 a = AT(s->at, AT(s->corners, lo * 3)), b = AT(s->at, AT(s->corners, lo * 3 + 1)), c = AT(s->at, AT(s->corners, lo * 3 + 2)), p = add(a, add(mul(sub(b, a), u), mul(sub(c, a), v)));
        Near n = {0};
        AT(w->at, i) = p;
        // What lies on the ground, face down, nobody compares: the one may be closed there and the other open.
        AT(w->left, i) = unit(face_way(s, lo)).c[2] < -0.7f && p.c[2] < w->b->lo.c[2] + 0.02f * w->b->big;
        AT(w->d, i) = bvh_nearest(&w->b->tree, p, FLT_MAX, &n) ? n.d : 0.f;
        AT(w->out, i) = dot(sub(p, n.at), face_way(&w->b->mesh, n.tri)) >= 0.f;
    }
}
static ProbeApart one(Mem *m, const ProbeForm *a, const ProbeForm *b, bool mine, unsigned threads) {
    ProbeApart o = {0};
    Strewn w = {.a = a, .b = b, .n = POINTS};
    const size_t n = faces_of(&a->mesh);
    if (!n || !faces_of(&b->mesh)) return o;
    for (size_t t = 0; t < n; t++) { w.all += (double)len(face_way(&a->mesh, t)); PUSH(m, w.until, w.all); }
    SIZED(m, w.d, w.n);
    SIZED(m, w.at, w.n);
    SIZED(m, w.out, w.n);
    SIZED(m, w.left, w.n);
    share(w.n, 512, threads, measure, &w);
    Keyeds keyed = {0}, spare = {0};
    for (size_t i = 0; i < w.n; i++) {
        if (w.left.p[i]) continue;
        o.mean += (double)w.d.p[i];
        PUSH(m, keyed, ((Keyed){(uint64_t)(uint32_t)rank(w.d.p[i]), (uint32_t)i}));
    }
    if (!keyed.n) return o;
    sort_keyed(m, &keyed, &spare, threads);
    o.mean /= (double)keyed.n;
    o.middle = (double)w.d.p[keyed.p[keyed.n / 2].v];
    o.most95 = (double)w.d.p[AT(keyed, keyed.n * 95 / 100).v];
    o.worst = (double)w.d.p[keyed.p[keyed.n - 1].v];
    // The worst places: by cells of a fourteenth of the size, each by its mean, none near one that is told already.
    const float cell = b->big * 0.07f;
    typedef struct { V3 sum; double d; size_t n, out; int64_t c[3]; } Cell;
    struct { Cell *p; size_t n, cap; } cells = {0};
    Keyeds of = {0};
    for (size_t i = 0; i < keyed.n; i++) {
        uint64_t h = 0;
        for (int k = 0; k < 3; k++) h = h << 21 | (uint64_t)((whole(floor((double)(w.at.p[keyed.p[i].v].c[k] / cell))) + 1048576) & 2097151);
        PUSH(m, of, ((Keyed){h, keyed.p[i].v}));
    }
    sort_keyed(m, &of, &spare, threads);
    for (size_t i = 0; i < of.n; i++) {
        if (!i || of.p[i].key != of.p[i - 1].key) PUSH(m, cells, ((Cell){0}));
        Cell *c = &cells.p[cells.n - 1];
        const uint32_t v = of.p[i].v;
        c->sum = add(c->sum, w.at.p[v]);
        c->d += (double)w.d.p[v];
        c->out += w.out.p[v];
        c->n++;
    }
    for (int k = 0; k < 5; k++) {
        size_t best = SIZE_MAX;
        for (size_t i = 0; i < cells.n; i++) {
            const Cell *c = &cells.p[i];
            const V3 at = mul(c->sum, 1.f / (float)c->n);
            bool near = c->n < 12;
            for (size_t q = 0; q < o.at.n && !near; q++) near = len(sub(o.at.p[q].at, at)) < 0.16f * b->big;
            if (!near && (best == SIZE_MAX || c->d / (double)c->n > cells.p[best].d / (double)cells.p[best].n)) best = i;
        }
        if (best == SIZE_MAX) break;
        const Cell *c = &cells.p[best];
        const double d = c->d / (double)c->n, out = (double)c->out / (double)c->n;
        if (d < most(o.mean * 1.3, .0003)) break;
        PUSH(m, o.at, ((ProbeSpot){mul(c->sum, 1.f / (float)c->n), (float)d, (uint32_t)c->n, PROBE_NONE, mine ? out > .7 ? "too far out" : out < .3 ? "too far in" : "off" : out > .7 ? "missing in yours" : out < .3 ? "filled in yours: a hollow there" : "off"}));
    }
    return o;
}
ProbeBeside probe_beside(Mem *m, const ProbeForm *mine, const ProbeForm *other, unsigned threads) {
    ProbeBeside o = {.lo = other->lo, .hi = other->hi};
    o.mine = one(m, mine, other, true, threads);
    o.other = one(m, other, mine, false, threads);
    o.both = (o.mine.mean + o.other.mean) / 2.;
    return o;
}
