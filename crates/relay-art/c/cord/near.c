// Which turns lie near which: every sample against every piece of every line, of its own too where that comes round again. Found by a grid whose cells are as large as it is looked for.
#include "cord/in.h"
#include <stdlib.h>

typedef struct { uint32_t seg, k; double u, l, d; D3 n; } Found;
typedef struct { const CordSim *s; Ids start, of, seg, row; D3s mid; double cell, reach; D3 lo; size_t mask; CordSim *to; } Grid;
enum { MOST = 1024 };
static int64_t cell_of(const Grid *g, double x, int k) { return (int64_t)floor((x - g->lo.c[k]) / g->cell); }
static size_t slot(const Grid *g, int64_t x, int64_t y, int64_t z) { const uint64_t h = (uint64_t)x * 73856093u ^ (uint64_t)y * 19349663u ^ (uint64_t)z * 83492791u; return (size_t)((h ^ h >> 17) & g->mask); }
static D3 sample_at(const CordSim *s, const CordLay *l, uint32_t i, uint32_t k) { const double a = cord_across(l, k); return a == 0. ? AT(s->at, i) : dadd(AT(s->at, i), dmul(AT(s->dir, i), a)); }
static int by_seg(const void *a, const void *b) { const Found *x = a, *y = b; return x->seg != y->seg ? (x->seg > y->seg) - (x->seg < y->seg) : (x->d > y->d) - (x->d < y->d); }
static int by_near(const void *a, const void *b) { const Found *x = a, *y = b; return x->d != y->d ? (x->d > y->d) - (x->d < y->d) : (x->seg > y->seg) - (x->seg < y->seg); }

/// The nearest place of the piece from node b on to p: u along it, l across it.
static void nearest(const CordSim *s, const CordLay *l, uint32_t b, D3 p, Found *o) {
    const uint32_t c = cord_next(l, b);
    const D3 a = AT(s->at, b), e = dsub(AT(s->at, c), a), d = dsub(p, a);
    const double ee = most(ddot(e, e), 1e-24);
    D3 q;
    o->l = 0.;
    if (l->half <= 0.) { o->u = within(ddot(d, e) / ee, 0., 1.); q = dadd(a, dmul(e, o->u)); }
    else {
        const D3 x = AT(s->dir, b), y = AT(s->dir, c);
        o->u = within(ddot(d, e) / ee, 0., 1.);
        for (int k = 0; k < 2; k++) {
            const D3 w = dlerp(x, y, o->u), from = dadd(a, dmul(e, o->u));
            o->l = within(ddot(dsub(p, from), w) / most(ddot(w, w), 1e-12), -l->half, l->half);
            const D3 a2 = dadd(a, dmul(x, o->l)), e2 = dsub(dadd(AT(s->at, c), dmul(y, o->l)), a2);
            o->u = within(ddot(dsub(p, a2), e2) / most(ddot(e2, e2), 1e-24), 0., 1.);
        }
        q = dadd(dadd(a, dmul(e, o->u)), dmul(dlerp(x, y, o->u), o->l));
    }
    const D3 v = dsub(p, q);
    o->d = dlen(v);
    o->n = o->d > 1e-12 ? dmul(v, 1. / o->d) : d3(0., 0., 0.);
    o->seg = b;
}
static void near_some(void *of, size_t from, size_t to) {
    const Grid *g = of;
    const CordSim *s = g->s;
    Found f[MOST];
    for (size_t i = from; i < to; i++) {
        const uint32_t li = AT(s->of, i);
        const CordLay *l = &AT(s->lay, li);
        for (uint32_t k = 0; k < l->across; k++) {
            const size_t at = (size_t)AT(s->first, i) + k;
            const D3 p = sample_at(s, l, (uint32_t)i, k);
            size_t n = 0;
            double least_ = g->reach;
            for (int64_t x = cell_of(g, p.c[0], 0) - 1, xe = x + 2; x <= xe; x++) for (int64_t y = cell_of(g, p.c[1], 1) - 1, ye = y + 2; y <= ye; y++) for (int64_t z = cell_of(g, p.c[2], 2) - 1, ze = z + 2; z <= ze; z++) {
                const size_t h = slot(g, x, y, z);
                for (uint32_t c = AT(g->start, h); c < AT(g->start, h + 1); c++) {
                    const uint32_t b = AT(g->seg, c), lb = AT(s->of, b);
                    const CordLay *w = &AT(s->lay, lb);
                    const D3 from_mid = dsub(p, AT(g->mid, c));
                    if (ddot(from_mid, from_mid) > g->cell * g->cell) continue;
                    // A piece of a strap stands there once for each of its rows: it is looked at by the row that is nearest.
                    if (w->across > 1 && (uint32_t)within(floor((ddot(from_mid, AT(s->dir, b)) + cord_across(w, AT(g->row, c)) + w->half) / (2. * w->half) * (w->across - 1) + .5), 0., w->across - 1.) != AT(g->row, c)) continue;
                    if (lb == li) {
                        // Its own next pieces are no other turn: it comes round again after half a turn at the soonest.
                        double far = fabs(AT(s->arc, b) - AT(s->arc, i));
                        if (w->closed) far = least(far, AT(s->arc, w->to - 1) + AT(s->span, w->to - 1) - far);
                        if (far < 3.6 * l->r + AT(s->span, b)) continue;
                    }
                    Found o;
                    nearest(s, w, b, p, &o);
                    o.k = lb;
                    if (o.d >= l->r + w->r + s->reach) continue;
                    if (n < MOST) SPOT(f, n++) = o;
                    least_ = least(least_, o.d);
                }
            }
            if (n > 1) qsort(f, n, sizeof *f, by_seg);
            // Of pieces one behind another only the nearest: one turn holds it once.
            size_t kept = 0;
            for (size_t a = 0, b; a < n; a = b) {
                size_t best = a;
                for (b = a + 1; b < n && SPOT(f, b).seg <= SPOT(f, b - 1).seg + 1 && SPOT(f, b).k == SPOT(f, a).k; b++) if (SPOT(f, b).d < SPOT(f, best).d) best = b;
                const Found o = SPOT(f, best);
                SPOT(f, kept) = o;
                kept++;
            }
            if (kept > CORD_PAIRS) qsort(f, kept, sizeof *f, by_near);
            if (kept > CORD_PAIRS) kept = CORD_PAIRS;
            AT(g->to->close, at) = least_;
            AT(g->to->many, at) = (uint32_t)kept;
            for (size_t a = 0; a < kept; a++) { const Found o = SPOT(f, a); AT(g->to->pairs, at * CORD_PAIRS + a) = (CordPair){.a = (uint32_t)i, .b = o.seg, .u = o.u, .k = cord_across(l, k), .l = o.l, .d = o.d, .n = o.n}; }
            for (size_t a = 0; a < kept; a++) {
                CordPair *o = &AT(g->to->pairs, at * CORD_PAIRS + a);
                for (uint32_t c = 0; c < AT(s->many_before, at) && !o->leans; c++) {
                    const CordPair *w = &AT(s->before, at * CORD_PAIRS + c);
                    if (AT(s->of, w->b) == AT(s->of, o->b) && (w->b > o->b ? w->b - o->b : o->b - w->b) < 4 && ddot(w->n, o->n) > .7) o->leans = w->leans;
                }
            }
        }
    }
}
void cord_near(CordSim *s) {
    Mem own, *m = &own;
    mem_open(m);
    { const CordPairs p = s->pairs; const Ids n = s->many; s->pairs = s->before; s->many = s->many_before; s->before = p; s->many_before = n; }
    double thick = 0., piece = 0., beside = 0.;
    for (size_t i = 0; i < s->lay.n; i++) { const CordLay *l = &s->lay.p[i]; thick = most(thick, 2. * l->r); if (l->across > 1) beside = most(beside, l->half / (l->across - 1)); }
    D3 lo = d3(DBL_MAX, DBL_MAX, DBL_MAX);
    for (size_t i = 0; i < s->at.n; i++) {
        const uint32_t c = cord_next(&AT(s->lay, AT(s->of, i)), (uint32_t)i);
        for (int k = 0; k < 3; k++) lo.c[k] = least(lo.c[k], s->at.p[i].c[k]);
        if (c != UINT32_MAX) piece = most(piece, dlen(dsub(AT(s->at, c), s->at.p[i])));
    }
    Grid g = {.s = s, .to = s, .reach = thick + s->reach, .lo = lo};
    g.cell = g.reach + piece / 2. + beside;
    size_t many = 0, room = 64;
    for (size_t i = 0; i < s->at.n; i++) many += AT(s->lay, AT(s->of, i)).across;
    while (room < many * 2) room *= 2;
    g.mask = room - 1;
    SIZED(m, g.start, room + 1); SIZED(m, g.seg, many); SIZED(m, g.of, many); SIZED(m, g.row, many); SIZED(m, g.mid, many);
    FILL(g.start, 0);
    size_t n = 0;
    for (size_t i = 0; i < s->at.n; i++) {
        const CordLay *l = &AT(s->lay, AT(s->of, i));
        const uint32_t c = cord_next(l, (uint32_t)i);
        if (c == UINT32_MAX) continue;
        for (uint32_t k = 0; k < l->across; k++) {
            const D3 p = dlerp(sample_at(s, l, (uint32_t)i, k), sample_at(s, l, c, k), .5);
            const size_t h = slot(&g, cell_of(&g, p.c[0], 0), cell_of(&g, p.c[1], 1), cell_of(&g, p.c[2], 2));
            AT(g.of, n) = (uint32_t)h; n++;
            AT(g.start, h + 1)++;
        }
    }
    g.of.n = n;
    for (size_t h = 0; h < room; h++) AT(g.start, h + 1) += AT(g.start, h);
    Ids put = {0};
    SIZED(m, put, room);
    copy(put.p, g.start.p, room * sizeof(uint32_t));
    n = 0;
    for (size_t i = 0; i < s->at.n; i++) {
        const CordLay *l = &AT(s->lay, AT(s->of, i));
        if (cord_next(l, (uint32_t)i) == UINT32_MAX) continue;
        for (uint32_t k = 0; k < l->across; k++) { const uint32_t h = AT(g.of, n); n++; const uint32_t to = AT(put, h); AT(put, h) = to + 1; AT(g.seg, to) = (uint32_t)i; AT(g.row, to) = k; AT(g.mid, to) = dlerp(sample_at(s, l, (uint32_t)i, k), sample_at(s, l, cord_next(l, (uint32_t)i), k), .5); }
    }
    share(s->at.n, 64, s->how->threads, near_some, &g);
    mem_close(m);
}
