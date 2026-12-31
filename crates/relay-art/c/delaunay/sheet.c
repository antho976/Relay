// A sheet cut to lines. (1) The lines are parted where they cross, end or have a corner; (2) between those they get points, nearer to each other where they bend; (3) the triangles
// between all points are turned until each line is made of their edges; (4) points are put in the middle of what is too large, and (5) moved until the triangles are even.
#include "delaunay/delaunay.h"
#include "delaunay/sheet.h"
#include <float.h>
#include <stdio.h>
#include <stdlib.h>

enum { NONE = UINT32_MAX };
static const double CORNER = .52, NEAR = .12, LARGE = .68, APART = .5, GROWS = .5;      // a corner: 30 degrees; an end so near to a line, in cells, was to be on it; a circle round a triangle so large, in edges, is too large
typedef struct { D2 at; uint32_t node; } Bead;        // a place of a line; node: which place where lines meet or end, NONE for on its way
LIST(Bead, Beads);
typedef struct { Beads on; uint32_t line; bool rim; Reals far; } Chain;
LIST(Chain, Chains);
typedef struct { uint32_t a, b, chain; double from, to; } Bar;      // an edge along a line: from where to where of its chain
LIST(Bar, Bars);
typedef struct { uint32_t seg; double by; uint32_t node; } Cross;
LIST(Cross, Crosses);
typedef struct { uint32_t a, b, line; bool rim, ends[2]; } Seg;
LIST(Seg, Segs);
typedef struct {
    Mem *m; const SheetAsk *ask;
    D2s at; Reals size; Flags still;                // points: how long edges are to be there; those of lines stay where they are
    Ids v, twin, some; Flags fixed, in;               // corners by three, the side over each side; of a point one of its corners; of a side whether a line goes along it; of a triangle whether it is of the sheet
    Ids stack;
    D2 where;
} Sheet;

static D2 less2(D2 a, D2 b) { return (D2){{a.c[0] - b.c[0], a.c[1] - b.c[1]}}; }
static D2 between(D2 a, D2 b, double k) { return (D2){{a.c[0] + (b.c[0] - a.c[0]) * k, a.c[1] + (b.c[1] - a.c[1]) * k}}; }
typedef struct { double e, f, g; } Metric;
static Metric metric(const SheetAsk *k, D2 p) {
    double x = (p.c[0] - k->lo.c[0]) / (k->hi.c[0] - k->lo.c[0]) * (double)(k->across - 1), y = (p.c[1] - k->lo.c[1]) / (k->hi.c[1] - k->lo.c[1]) * (double)(k->up - 1);
    x = within(x, 0., (double)(k->across - 1)); y = within(y, 0., (double)(k->up - 1));
    size_t i = place(floor(x)), j = place(floor(y));
    if (i > k->across - 2) i = k->across - 2;
    if (j > k->up - 2) j = k->up - 2;
    x -= (double)i; y -= (double)j;
    double o[3];
    for (size_t c = 0; c < 3; c++) {
        const double *q = k->metric + (j * k->across + i) * 3 + c, *r = q + k->across * 3;
        o[c] = (q[0] * (1. - x) + q[3] * x) * (1. - y) + (r[0] * (1. - x) + r[3] * x) * y;
    }
    return (Metric){o[0], o[1], o[2]};
}
static double dots(Metric m, D2 a, D2 b) { return m.e * a.c[0] * b.c[0] + m.f * (a.c[0] * b.c[1] + a.c[1] * b.c[0]) + m.g * a.c[1] * b.c[1]; }
static double areas(Metric m) { return sqrt(most(m.e * m.g - m.f * m.f, 1e-300)); }
static double long_of(const SheetAsk *k, D2 a, D2 b) { const D2 d = less2(b, a); return sqrt(most(dots(metric(k, between(a, b, .5)), d, d), 0.)); }

// ---- where lines meet
typedef struct { double x; uint32_t i; } First;
static int by_x(const void *a, const void *b) { const First *p = a, *q = b; return p->x < q->x ? -1 : p->x > q->x ? 1 : p->i < q->i ? -1 : p->i > q->i; }
static int by_place(const void *a, const void *b) { const Cross *p = a, *q = b; return p->seg != q->seg ? (p->seg < q->seg ? -1 : 1) : p->by < q->by ? -1 : p->by > q->by ? 1 : 0; }
/// Pairs of ways whose boxes meet, each once, handed to `with`.
typedef void (*Meets)(void *of, uint32_t i, uint32_t j);
static void pairs(Mem *m, const D2s at, const Edge *ends, size_t n, double room, Meets with, void *of) {
    LIST(First, Firsts);
    Firsts by = {0};
    Ids open = {0};
    for (size_t i = 0; i < n; i++) PUSH(m, by, (First){least(AT(at, ends[i].v[0]).c[0], AT(at, ends[i].v[1]).c[0]) - room, (uint32_t)i});
    if (n) qsort(by.p, n, sizeof *by.p, by_x);
    for (size_t k = 0; k < n; k++) {
        const uint32_t i = AT(by, k).i;
        const D2 a = AT(at, ends[i].v[0]), b = AT(at, ends[i].v[1]);
        size_t left = 0;
        for (size_t o = 0; o < open.n; o++) {
            const uint32_t j = AT(open, o);
            const D2 c = AT(at, ends[j].v[0]), d = AT(at, ends[j].v[1]);
            if (most(c.c[0], d.c[0]) + room < AT(by, k).x) continue;
            AT(open, left++) = j;
            if (least(a.c[1], b.c[1]) - room <= most(c.c[1], d.c[1]) + room && least(c.c[1], d.c[1]) - room <= most(a.c[1], b.c[1]) + room) with(of, i, j);
        }
        open.n = left;
        PUSH(m, open, i);
    }
}
typedef struct { Mem *m; const SheetAsk *ask; D2s *at; Segs seg; Edges ends; Crosses *to; Ids *node; D2s *nodes; double near; } Meeting;
/// Places as good as one are one.
static uint32_t node_at(Meeting *w, D2 p) {
    for (size_t i = 0; i < w->nodes->n; i++) if (long_of(w->ask, AT(*w->nodes, i), p) < w->near * .1) return (uint32_t)i;
    PUSH(w->m, *w->nodes, p); 
    return (uint32_t)w->nodes->n - 1;
}
/// The end of an open line that lies on another way, or next to it, comes onto it.
static bool ends_on(Meeting *w, uint32_t i, uint32_t j) {
    bool any = false;
    const Seg s = AT(w->seg, i), o = AT(w->seg, j);
    for (int k = 0; k < 2; k++) {
        if (!s.ends[k] || AT(*w->node, k ? s.b : s.a) != NONE) continue;
        const uint32_t v = k ? s.b : s.a;
        const D2 p = AT(*w->at, v), a = AT(*w->at, o.a), d = less2(AT(*w->at, o.b), a);
        const Metric q = metric(w->ask, p);
        const double by = within(dots(q, less2(p, a), d) / most(dots(q, d, d), 1e-300), 0., 1.);
        const D2 on = between(a, AT(*w->at, o.b), by), off = less2(p, on);
        if (dots(q, off, off) > w->near * w->near) continue;
        if (o.line == s.line && (o.a == v || o.b == v)) continue;
        AT(*w->at, v) = on;
        AT(*w->node, v) = node_at(w, on);
        PUSH(w->m, *w->to, (Cross){j, by, AT(*w->node, v)});
        any = true;
    }
    return any;
}
static void meet(void *of, uint32_t i, uint32_t j) {
    Meeting *w = of;
    const Seg s = AT(w->seg, i), o = AT(w->seg, j);
    if (s.a == o.a || s.a == o.b || s.b == o.a || s.b == o.b) return;
    if (ends_on(w, i, j) || ends_on(w, j, i)) return;
    const D2 a = AT(*w->at, s.a), b = AT(*w->at, s.b), c = AT(*w->at, o.a), d = AT(*w->at, o.b);
    const double p = delaunay_side(c, d, a), q = delaunay_side(c, d, b), r = delaunay_side(a, b, c), t = delaunay_side(a, b, d);
    if ((p > 0.) == (q > 0.) || (r > 0.) == (t > 0.) || p == q || r == t) return;
    const double by = p / (p - q);
    const uint32_t n = node_at(w, between(a, b, by));
    PUSH(w->m, *w->to, (Cross){i, by, n});
    PUSH(w->m, *w->to, (Cross){j, r / (r - t), n});
}
/// Whether a place is within the outlines: an odd number of them round it.
static bool inside(const SheetAsk *k, D2 p) {
    bool in = false;
    for (size_t l = 0; l + 1 < k->first.n; l++) {
        if (!(AT(k->is, l) & SHEET_RIM)) continue;
        const size_t from = AT(k->first, l), to = AT(k->first, l + 1);
        for (size_t i = from, j = to - 1; i < to; j = i++) {
            const D2 a = AT(k->at, i), b = AT(k->at, j);
            if ((a.c[1] > p.c[1]) != (b.c[1] > p.c[1]) && p.c[0] < (b.c[0] - a.c[0]) * (p.c[1] - a.c[1]) / (b.c[1] - a.c[1]) + a.c[0]) in = !in;
        }
    }
    return in;
}
static double turned(Metric m, D2 a, D2 b) { return fabs(atan2(areas(m) * (a.c[0] * b.c[1] - a.c[1] * b.c[0]), dots(m, a, b))); }

static void chains(Mem *m, const SheetAsk *k, D2s *nodes, Chains *out) {
    D2s at = {0};
    for (size_t i = 0; i < k->at.n; i++) PUSH(m, at, AT(k->at, i));
    Ids node = {0};
    SIZED(m, node, at.n); FILL(node, NONE);
    Meeting w = {.m = m, .ask = k, .at = &at, .node = &node, .nodes = nodes, .near = NEAR * k->cell};
    Crosses all = {0};
    w.to = &all;
    for (size_t l = 0; l + 1 < k->first.n; l++) {
        const uint32_t from = AT(k->first, l), to = AT(k->first, l + 1);
        const bool round = AT(k->is, l) & SHEET_CLOSED;
        for (uint32_t i = from; i + (round ? 0 : 1) < to; i++) {
            const uint32_t j = i + 1 < to ? i + 1 : from;
            PUSH(m, w.seg, (Seg){i, j, (uint32_t)l, AT(k->is, l) & SHEET_RIM, {!round && i == from, !round && j + 1 == to}});
            PUSH(m, w.ends, (Edge){{i, j}});
        }
    }
    const Metric mid = metric(k, between(k->lo, k->hi, .5));
    const double room = w.near / sqrt(most(least(mid.e, mid.g), 1e-300)) * 2.;
    pairs(m, at, w.ends.p, w.ends.n, room, meet, &w);
    if (all.n) qsort(all.p, all.n, sizeof *all.p, by_place);
    size_t c = 0, s = 0;
    for (size_t l = 0; l + 1 < k->first.n; l++) {
        const bool round = AT(k->is, l) & SHEET_CLOSED, rim = AT(k->is, l) & SHEET_RIM;
        Beads on = {0};
        const uint32_t from = AT(k->first, l), to = AT(k->first, l + 1);
        for (uint32_t i = from; i < to; i++) {
            // A corner is a place where lines end; so is each end.
            const bool end = !round && (i == from || i + 1 == to);
            if (AT(node, i) == NONE) {
                const D2 p = AT(at, i), a = AT(at, i > from ? i - 1 : to - 1), b = AT(at, i + 1 < to ? i + 1 : from);
                if (end || turned(metric(k, p), less2(p, a), less2(b, p)) > CORNER) AT(node, i) = node_at(&w, p);
            }
            PUSH(m, on, (Bead){AT(at, i), AT(node, i)});
            if (i + 1 < to || round) {
                for (; c < all.n && AT(all, c).seg == s; c++) PUSH(m, on, (Bead){AT(*nodes, AT(all, c).node), AT(all, c).node});
                s++;
            }
        }
        size_t start = 0;
        if (round) {
            while (start < on.n && AT(on, start).node == NONE) start++;
            if (start == on.n) { start = 0; AT(on, 0).node = node_at(&w, AT(on, 0).at); }
        }
        Chain now = {.line = (uint32_t)l, .rim = rim};
        for (size_t i = 0; i < on.n + (round ? 1 : 0); i++) {
            const Bead b = AT(on, (start + i) % on.n);
            const bool same = now.on.n && AT(now.on, now.on.n - 1).at.c[0] == b.at.c[0] && AT(now.on, now.on.n - 1).at.c[1] == b.at.c[1];
            if (same && b.node == NONE) continue;
            if (same && AT(now.on, now.on.n - 1).node == NONE) now.on.n--;
            PUSH(m, now.on, b);
            if (b.node == NONE || now.on.n < 2) continue;
            now.far = (Reals){0};
            double far = 0.;
            for (size_t q = 0; q < now.on.n; q++) { if (q) far += long_of(k, AT(now.on, q - 1).at, AT(now.on, q).at); PUSH(m, now.far, far); }
            // What a line has outside of the sheet, and a bit of it that only comes through another, is not wanted.
            size_t half = 1;
            while (half + 1 < now.on.n && AT(now.far, half) < far / 2.) half++;
            const D2 p = between(AT(now.on, half - 1).at, AT(now.on, half).at, .5);
            const bool stub = !rim && !round && far < w.near * 2. && (i == now.on.n - 1 || i + 1 == on.n) && on.n > now.on.n;
            const bool none = AT(now.on, 0).node == b.node && far < w.near;
            if (!none && (rim || (!stub && inside(k, p)))) PUSH(m, *out, now);
            now.on = (Beads){0};
            PUSH(m, now.on, b);
        }
    }
}

// ---- points along them
static D2 along(const Chain *c, double x) {
    size_t lo = 0, hi = c->far.n - 1;
    while (hi - lo > 1) { const size_t mid = (lo + hi) / 2; if (AT(c->far, mid) <= x) lo = mid; else hi = mid; }
    const double a = AT(c->far, lo), b = AT(c->far, hi);
    return between(AT(c->on, lo).at, AT(c->on, hi).at, b > a ? within((x - a) / (b - a), 0., 1.) : 0.);
}
static void beads(Sheet *w, const Chain *c, uint32_t which, const D2s *nodes, Ids *point, Bars *bars) {
    Mem *m = w->m;
    const SheetAsk *k = w->ask;
    const size_t n = c->on.n;
    const double all = AT(c->far, n - 1), cell = k->cell;
    // How much it bends, over half an edge to either side; and by that how many points each stretch of it wants.
    Reals turns = {0}, want = {0};
    SIZED(m, turns, n + 1); SIZED(m, want, n);
    AT(turns, 0) = AT(turns, 1) = 0.;
    for (size_t i = 1; i < n; i++) AT(turns, i + 1) = AT(turns, i) + (i + 1 < n ? turned(metric(k, AT(c->on, i).at), less2(AT(c->on, i).at, AT(c->on, i - 1).at), less2(AT(c->on, i + 1).at, AT(c->on, i).at)) : 0.);
    AT(want, 0) = 0.;
    for (size_t i = 1, a = 0, b = 0; i < n; i++) {
        const double x = (AT(c->far, i) + AT(c->far, i - 1)) / 2., half = cell * .5;
        while (a < n && AT(c->far, a) < x - half) a++;
        while (b < n && AT(c->far, b) <= x + half) b++;
        const double bend = b > a ? AT(turns, b) - AT(turns, a) : 0., step = within(cell * k->turn / most(bend, 1e-9), cell / 8., cell);
        AT(want, i) = AT(want, i - 1) + (AT(c->far, i) - AT(c->far, i - 1)) / step;
    }
    const bool ring = AT(c->on, 0).node == AT(c->on, n - 1).node;
    const size_t cuts = (size_t)within(ceil(AT(want, n - 1) - .3), ring ? 6. : 1., 1e6);
    uint32_t last = NONE;
    double at = 0.;
    for (size_t i = 0, q = 0; i <= cuts; i++) {
        const double x = AT(want, n - 1) * (double)i / (double)cuts;
        while (q + 2 < n && AT(want, q + 1) < x) q++;
        const double by = AT(want, q + 1) > AT(want, q) ? within((x - AT(want, q)) / (AT(want, q + 1) - AT(want, q)), 0., 1.) : 0.;
        const double far = i == cuts ? all : AT(c->far, q) + (AT(c->far, q + 1) - AT(c->far, q)) * by;
        uint32_t p;
        if (i == 0 || i == cuts) {
            uint32_t *is = &AT(*point, AT(c->on, i ? n - 1 : 0).node);
            if (*is == NONE) { *is = (uint32_t)w->at.n; PUSH(m, w->at, AT(*nodes, AT(c->on, i ? n - 1 : 0).node)); }
            p = *is;
        } else { p = (uint32_t)w->at.n; PUSH(m, w->at, along(c, far)); }
        if (i && p != last) PUSH(m, *bars, (Bar){last, p, which, at, far});
        last = p;
        at = far;
    }
}
typedef struct { const D2s *at; const Bars *bars; Flags *bad; size_t n; uint32_t last; Mem *m; Edges *two; const Chains *of; const SheetAsk *ask; } Crossing;
static void crosses(void *of, uint32_t i, uint32_t j) {
    Crossing *w = of;
    const Bar s = AT(*w->bars, i), o = AT(*w->bars, j);
    const bool a = s.a == o.a || s.a == o.b, b = s.b == o.a || s.b == o.b;
    if (a && b) {
        // Two that go the same way between the same two points are one edge.
        if (long_of(w->ask, along(&AT(*w->of, s.chain), (s.from + s.to) / 2.), along(&AT(*w->of, o.chain), (o.from + o.to) / 2.)) < .02 * w->ask->cell) return;
        if (!w->two && s.chain != o.chain) { AT(*w->bad, i) = AT(*w->bad, j) = 1; w->n++; w->last = i; } return; }
    if (a || b) return;
    const D2 p = AT(*w->at, s.a), q = AT(*w->at, s.b), r = AT(*w->at, o.a), t = AT(*w->at, o.b);
    const double e = delaunay_side(r, t, p), f = delaunay_side(r, t, q), g = delaunay_side(p, q, r), h = delaunay_side(p, q, t);
    if (((e > 0.) != (f > 0.) || e == 0. || f == 0.) && ((g > 0.) != (h > 0.) || g == 0. || h == 0.) && !(e == 0. && f == 0. && g == 0. && h == 0.)) {
        if (w->two) { if (AT(*w->bad, i) || AT(*w->bad, j) || e == 0. || f == 0. || g == 0. || h == 0.) return; PUSH(w->m, *w->two, (Edge){{i, j}}); }
        AT(*w->bad, i) = AT(*w->bad, j) = 1; w->n++; w->last = i;
    }
}
/// Two bends side by side may be so near that their edges cut across each other: there they get more points; and one that both go through, where that was no help.
static const char *parted(Sheet *w, const Chains *of, Bars *bars) {
    for (int round = 0; round < 20; round++) {
        Mem own;
        mem_open(&own);
        Edges ends = {0};
        Edges two = {0};
        Flags bad = {0};
        for (size_t i = 0; i < bars->n; i++) PUSH(&own, ends, (Edge){{AT(*bars, i).a, AT(*bars, i).b}});
        SIZED(&own, bad, bars->n); FILL(bad, 0);
        Crossing c = {&w->at, bars, &bad, 0, 0, &own, round < 5 ? NULL : &two, of, w->ask};
        pairs(&own, w->at, ends.p, ends.n, 0., crosses, &c);
        if (!c.n) { mem_close(&own); return NULL; }
        const size_t n = bars->n;
        w->where = AT(w->at, AT(*bars, c.last).a);
        for (size_t i = 0; i < two.n; i++) {
            const Bar b[2] = {AT(*bars, AT(two, i).v[0]), AT(*bars, AT(two, i).v[1])};
            const D2 x = AT(w->at, b[0].a), y = AT(w->at, b[0].b);
            const double e = delaunay_side(AT(w->at, b[1].a), AT(w->at, b[1].b), x), f = delaunay_side(AT(w->at, b[1].a), AT(w->at, b[1].b), y);
            const uint32_t p = (uint32_t)w->at.n;
            PUSH(w->m, w->at, between(x, y, e / (e - f)));
            for (int j = 0; j < 2; j++) { const double mid = (b[j].from + b[j].to) / 2.; Bar *o = &AT(*bars, AT(two, i).v[j]); o->b = p; o->to = mid; PUSH(w->m, *bars, (Bar){p, b[j].b, b[j].chain, mid, b[j].to}); }
        }
        for (size_t i = 0; i < n && !two.n; i++) {
            if (!AT(bad, i)) continue;
            const Bar b = AT(*bars, i);
            const double mid = (b.from + b.to) / 2.;
            const uint32_t p = (uint32_t)w->at.n;
            PUSH(w->m, w->at, along(&AT(*of, b.chain), mid));
            AT(*bars, i).b = p; AT(*bars, i).to = mid;
            PUSH(w->m, *bars, (Bar){p, b.b, b.chain, mid, b.to});
        }
        mem_close(&own);
        if (w->at.n > w->ask->most) break;
    }
    return "lines lie over each other";
}

// ---- triangles
static uint32_t next(uint32_t i) { return i % 3 == 2 ? i - 2 : i + 1; }
static uint32_t prev(uint32_t i) { return i % 3 == 0 ? i + 2 : i - 1; }
#define V(i) AT(w->v, i)
#define P(i) AT(w->at, V(i))
#define TWIN(i) AT(w->twin, i)
static void join2(Sheet *w, uint32_t a, uint32_t b, bool fixed) { if (a != NONE) { TWIN(a) = b; AT(w->fixed, a) = fixed; } if (b != NONE) { TWIN(b) = a; AT(w->fixed, b) = fixed; } }
/// The side `a` between two triangles goes across them the other way.
static void turn_over(Sheet *w, uint32_t a) {
    const uint32_t b = TWIN(a), an = next(a), ap = prev(a), bn = next(b), bp = prev(b), p = V(ap), q = V(bp), x = V(a), y = V(an);
    const uint32_t tan_ = TWIN(an), tap = TWIN(ap), tbn = TWIN(bn), tbp = TWIN(bp);
    const bool fan = AT(w->fixed, an), fap = AT(w->fixed, ap), fbn = AT(w->fixed, bn), fbp = AT(w->fixed, bp);
    // x y p and y x q become x q p (at a) and q y p (at b).
    V(a) = x; V(an) = q; V(ap) = p;
    V(b) = q; V(bn) = y; V(bp) = p;
    join2(w, a, tbn, fbn); join2(w, an, bp, false); join2(w, ap, tap, fap);
    join2(w, b, tbp, fbp); join2(w, bn, tan_, fan);
    AT(w->some, x) = a; AT(w->some, q) = an; AT(w->some, p) = ap; AT(w->some, y) = bn;
}
static bool bent_out(const Sheet *w, uint32_t a) {
    const uint32_t b = TWIN(a);
    const D2 x = P(a), y = P(next(a)), p = P(prev(a)), q = P(prev(b));
    return delaunay_side(x, q, p) > 0. && delaunay_side(q, y, p) > 0.;
}
/// Whether the two triangles at `a` are better the other way: the corners across from it are together over a half turn.
static bool better(const Sheet *w, uint32_t a) {
    const uint32_t b = TWIN(a);
    if (b == NONE || AT(w->fixed, a)) return false;
    const D2 x = P(a), y = P(next(a)), p = P(prev(a)), q = P(prev(b));
    const Metric m = metric(w->ask, between(between(x, y, .5), between(p, q, .5), .5));
    const D2 px = less2(x, p), py = less2(y, p), qx = less2(x, q), qy = less2(y, q);
    const double s = areas(m), sp = s * (px.c[0] * py.c[1] - px.c[1] * py.c[0]), sq = s * (qy.c[0] * qx.c[1] - qy.c[1] * qx.c[0]), cp = dots(m, px, py), cq = dots(m, qx, qy);
    return sp * cq + cp * sq < -1e-9 * (fabs(sp * cq) + fabs(cp * sq)) && bent_out(w, a);
}
static void settle(Sheet *w) {
    size_t left = w->v.n * 20 + 1000;
    while (w->stack.n && left--) {
        const uint32_t a = w->stack.p[--w->stack.n];
        if (!better(w, a)) continue;
        const uint32_t b = TWIN(a);
        turn_over(w, a);
        const uint32_t four[4] = {a, prev(a), b, next(b)};
        for (int i = 0; i < 4; i++) PUSH(w->m, w->stack, four[i]);
    }
    w->stack.n = 0;
}
/// The corner at `v` whose triangle a line to `to` leaves by the side across from it; or, with `*met`, where it lies along a side of it.
static uint32_t toward(const Sheet *w, uint32_t v, D2 to, uint32_t *met) {
    uint32_t c = AT(w->some, v);
    *met = NONE;
    // Back to where the turn round it begins, where it has an end.
    for (uint32_t i = 0, a = c; i < 100000; i++) { const uint32_t t = TWIN(a); if (t == NONE) { c = a; break; } a = next(t); if (a == c) break; }
    const D2 p = AT(w->at, v);
    uint32_t a = c;
    for (uint32_t i = 0; i < 100000; i++) {
        const D2 x = P(next(a)), y = P(prev(a));
        const double sx = delaunay_side(p, to, x), sy = delaunay_side(p, to, y);
        const D2 d = less2(to, p), dx = less2(x, p), dy = less2(y, p);
        if (sx == 0. && d.c[0] * dx.c[0] + d.c[1] * dx.c[1] > 0.) { *met = V(next(a)); return a; }
        if (sy == 0. && d.c[0] * dy.c[0] + d.c[1] * dy.c[1] > 0.) { *met = V(prev(a)); return prev(a); }
        if (sx < 0. && sy > 0.) return a;
        const uint32_t t = TWIN(prev(a));
        if (t == NONE || t == c) break;
        a = t;
    }
    return NONE;
}
static uint32_t side_from(const Sheet *w, uint32_t a, uint32_t b) {
    uint32_t c = AT(w->some, a), at = c;
    for (int way = 0; way < 2; way++) {
        for (uint32_t i = 0; i < 100000; i++) {
            if (V(next(at)) == b) return at;
            if (V(prev(at)) == b && TWIN(prev(at)) == NONE) return prev(at);
            const uint32_t t = way ? TWIN(at) : TWIN(prev(at));
            if (t == NONE) break;
            at = way ? next(t) : t;
            if (at == c) return NONE;
        }
        at = c;
    }
    return NONE;
}
/// Sides that go over the way from a to b are turned until it is one itself; points that lie on it part it.
static bool laid(Sheet *w, uint32_t a, uint32_t b, Edges *made) {
    Mem *m = w->m;
    while (a != b) {
        uint32_t met, side = side_from(w, a, b), end = b;
        if (side == NONE) {
            uint32_t c = toward(w, a, AT(w->at, b), &met);
            if (c == NONE) return false;
            if (met != NONE) { end = met; side = c; }
            else {
                Edges over = {0};
                size_t from = 0;
                const D2 p = AT(w->at, a), q = AT(w->at, b);
                for (uint32_t s = next(c);;) {           // from triangle to triangle, till b or a point on the way
                    if (AT(w->fixed, s)) return false;
                    PUSH(m, over, (Edge){{V(s), V(next(s))}});
                    const uint32_t t = TWIN(s);
                    if (t == NONE) return false;
                    const uint32_t v = V(prev(t));
                    const double k = v == b ? 0. : delaunay_side(p, q, AT(w->at, v));
                    if (k == 0.) { end = v; break; }
                    s = k > 0. ? next(t) : prev(t);
                    // The side that the way goes out by has one end to its right and one to its left.
                }
                size_t left = over.n * over.n * 4 + 100;
                for (; from < over.n; from++) {
                    if (!left--) return false;
                    const Edge e = AT(over, from);
                    const uint32_t s = side_from(w, e.v[0], e.v[1]);
                    if (s == NONE || TWIN(s) == NONE) return false;
                    if (!bent_out(w, s)) { PUSH(m, over, e); continue; }
                    turn_over(w, s);
                    const uint32_t x = V(next(s)), y = V(prev(s));
                    if (x == a || x == end || y == a || y == end) continue;
                    if ((delaunay_side(p, q, AT(w->at, x)) > 0.) != (delaunay_side(p, q, AT(w->at, y)) > 0.)) PUSH(m, over, (Edge){{x, y}});
                }
                side = side_from(w, a, end);
                if (side == NONE) return false;
            }
        }
        join2(w, side, TWIN(side), true);
        PUSH(m, *made, (Edge){{a, end}});
        a = end;
    }
    return true;
}

// ---- points within
static double round_of(const Sheet *w, uint32_t t, D2 *middle) {
    const D2 a = P(t * 3), b = less2(P(t * 3 + 1), a), c = less2(P(t * 3 + 2), a);
    const Metric m = metric(w->ask, (D2){{a.c[0] + (b.c[0] + c.c[0]) / 3., a.c[1] + (b.c[1] + c.c[1]) / 3.}});
    const double bb = dots(m, b, b), cc = dots(m, c, c), bc = dots(m, b, c), d = 2. * (bb * cc - bc * bc);
    if (!(d > 1e-300)) return INFINITY;
    const double x = (bb * cc - cc * bc) / d, y = (bb * cc - bb * bc) / d;
    *middle = (D2){{a.c[0] + b.c[0] * x + c.c[0] * y, a.c[1] + b.c[1] * x + c.c[1] * y}};
    return sqrt(most(x * x * bb + 2. * x * y * bc + y * y * cc, 0.));
}
/// The triangle `p` lies in, gone to from `t`; NONE where a line is between.
static uint32_t walked(const Sheet *w, uint32_t t, D2 p) {
    for (int i = 0; i < 2000; i++) {
        uint32_t out = NONE;
        for (uint32_t k = 0; k < 3; k++) if (delaunay_side(P(t * 3 + k), P(next(t * 3 + k)), p) < 0.) { out = t * 3 + k; break; }
        if (out == NONE) return t;
        if (AT(w->fixed, out) || TWIN(out) == NONE) return NONE;
        t = TWIN(out) / 3;
    }
    return NONE;
}
static double off_side(const Sheet *w, uint32_t s, D2 p) {
    const D2 a = P(s), d = less2(P(next(s)), a), q = less2(p, a);
    const Metric m = metric(w->ask, p);
    const double k = within(dots(m, q, d) / most(dots(m, d, d), 1e-300), 0., 1.);
    const D2 o = {{q.c[0] - d.c[0] * k, q.c[1] - d.c[1] * k}};
    return sqrt(most(dots(m, o, o), 0.));
}
static double size_at(const Sheet *w, uint32_t t, D2 p) {
    double h = w->ask->cell;
    for (uint32_t k = 0; k < 3; k++) h = least(h, AT(w->size, V(t * 3 + k)) + GROWS * long_of(w->ask, P(t * 3 + k), p));
    return h;
}
/// Whether there is room for a point: not near another, nor a line.
static bool room_for(const Sheet *w, uint32_t t, D2 p, double h) {
    for (uint32_t k = 0; k < 3; k++) {
        const uint32_t s = t * 3 + k, o = TWIN(s);
        if (!(delaunay_side(P(s), P(next(s)), p) > 0.) || long_of(w->ask, P(s), p) < h * APART) return false;
        if (AT(w->fixed, s)) { if (off_side(w, s, p) < h * .45) return false; continue; }
        if (o == NONE) continue;
        if (long_of(w->ask, P(prev(o)), p) < h * APART) return false;
        if ((AT(w->fixed, next(o)) && off_side(w, next(o), p) < h * .45) || (AT(w->fixed, prev(o)) && off_side(w, prev(o), p) < h * .45)) return false;
    }
    return true;
}
/// A point within a triangle makes three of it.
static void part_in(Sheet *w, uint32_t t, uint32_t v) {
    Mem *m = w->m;
    const uint32_t a = t * 3, n = (uint32_t)w->v.n, x = V(a), y = V(a + 1), z = V(a + 2), ty = TWIN(a + 1), tz = TWIN(a + 2);
    const bool fy = AT(w->fixed, a + 1), fz = AT(w->fixed, a + 2);
    for (int i = 0; i < 6; i++) { PUSH(m, w->v, 0); PUSH(m, w->twin, NONE); PUSH(m, w->fixed, 0); }
    // x y v, y z v, z x v
    V(a + 2) = v;
    V(n) = y; V(n + 1) = z; V(n + 2) = v;
    V(n + 3) = z; V(n + 4) = x; V(n + 5) = v;
    join2(w, n, ty, fy); join2(w, n + 3, tz, fz);
    join2(w, a + 1, n + 2, false); join2(w, n + 1, n + 5, false); join2(w, n + 4, a + 2, false);
    AT(w->some, x) = a; AT(w->some, y) = n; AT(w->some, z) = n + 3; AT(w->some, v) = a + 2;
    PUSH(m, w->stack, a); PUSH(m, w->stack, n); PUSH(m, w->stack, n + 3);
}
static void put_in(Sheet *w, uint32_t t, D2 p, double h) {
    const uint32_t v = (uint32_t)w->at.n;
    PUSH(w->m, w->at, p); PUSH(w->m, w->size, h); PUSH(w->m, w->still, 0); PUSH(w->m, w->some, 0);
    part_in(w, t, v);
    PUSH(w->m, w->in, 1); PUSH(w->m, w->in, 1);
    settle(w);
}
/// A point on the side `s` parts both triangles there.
static void put_on(Sheet *w, uint32_t s, uint32_t v) {
    Mem *m = w->m;
    const uint32_t b = TWIN(s), n = (uint32_t)w->v.n, x = V(s), y = V(next(s)), p = V(prev(s)), q = V(prev(b)), tp = TWIN(next(s)), tq = TWIN(next(b));
    for (int i = 0; i < 6; i++) { PUSH(m, w->v, 0); PUSH(m, w->twin, NONE); PUSH(m, w->fixed, 0); }
    // x v p, v y p, y v q, v x q
    V(next(s)) = V(next(b)) = V(n) = V(n + 3) = v;
    V(n + 1) = y; V(n + 2) = p; V(n + 4) = x; V(n + 5) = q;
    join2(w, s, n + 3, false); join2(w, n, b, false); join2(w, n + 1, tp, false); join2(w, n + 2, next(s), false); join2(w, n + 4, tq, false); join2(w, n + 5, next(b), false);
    AT(w->some, v) = n; AT(w->some, x) = s; AT(w->some, y) = b; AT(w->some, p) = n + 2; AT(w->some, q) = n + 5;
    const uint32_t four[4] = {prev(s), n + 1, prev(b), n + 4};
    for (int i = 0; i < 4; i++) PUSH(m, w->stack, four[i]);
}
/// The points of all lines one after another into two large triangles round them. False: two lie in one place.
static bool strewn(Sheet *w) {
    Mem *m = w->m;
    const uint32_t n = (uint32_t)w->at.n;
    const D2 d = less2(w->ask->hi, w->ask->lo);
    for (int i = 0; i < 4; i++) PUSH(m, w->at, (D2){{i % 3 ? w->ask->hi.c[0] + d.c[0] * 7. : w->ask->lo.c[0] - d.c[0] * 7., i > 1 ? w->ask->hi.c[1] + d.c[1] * 7. : w->ask->lo.c[1] - d.c[1] * 7.}});
    SIZED(m, w->some, w->at.n);
    const uint32_t box[6] = {n, n + 1, n + 2, n, n + 2, n + 3};
    for (uint32_t i = 0; i < 6; i++) { PUSH(m, w->v, box[i]); PUSH(m, w->twin, NONE); PUSH(m, w->fixed, 0); AT(w->some, box[i]) = i; }
    join2(w, 2, 3, false);
    uint32_t t = 0;
    for (uint32_t v = 0; v < n; v++) {
        const D2 p = AT(w->at, v);
        w->where = p;
        t = walked(w, t, p);
        for (uint32_t i = 0; t == NONE && i < w->v.n / 3; i++) if (walked(w, i, p) == i) t = i;        // round and round
        if (t == NONE) return false;
        uint32_t on = NONE;
        int many = 0;
        for (uint32_t s = t * 3; s < t * 3 + 3; s++) if (delaunay_side(P(s), P(next(s)), p) == 0.) { on = s; many++; }
        if (many > 1 || (many && TWIN(on) == NONE)) return false;
        if (many) put_on(w, on, v); else part_in(w, t, v);
        settle(w);
        t = AT(w->some, v) / 3;
    }
    return true;
}
static bool filled(Sheet *w) {
    bool any = true;
    for (int round = 0; any && round < 40; round++) {
        any = false;
        for (uint32_t t = 0; t < w->v.n / 3; t++) {
            if (!AT(w->in, t)) continue;
            D2 p;
            const double r = round_of(w, t, &p);
            const D2 mid = {{(P(t * 3).c[0] + P(t * 3 + 1).c[0] + P(t * 3 + 2).c[0]) / 3., (P(t * 3).c[1] + P(t * 3 + 1).c[1] + P(t * 3 + 2).c[1]) / 3.}};
            double h = size_at(w, t, mid);
            if (!(r > LARGE * h)) continue;
            uint32_t in = r < INFINITY ? walked(w, t, p) : NONE;
            if (in != NONE) { h = size_at(w, in, p); if (!room_for(w, in, p, h)) in = NONE; }
            if (in == NONE) { p = mid; in = t; h = size_at(w, t, p); if (!room_for(w, t, p, h)) continue; }
            put_in(w, in, p, h);
            any = true;
            if (w->at.n > w->ask->most) return false;
        }
    }
    return true;
}
/// Points within go to the middle of what lies round them, by how large it is on the form.
static void evened(Sheet *w) {
    for (int round = 0; round < 12; round++) {
        for (uint32_t v = 0; v < w->at.n; v++) {
            if (AT(w->still, v)) continue;
            double sum = 0., x = 0., y = 0., was = INFINITY, is = INFINITY;
            const uint32_t c = AT(w->some, v);
            uint32_t a = c;
            const D2 p = AT(w->at, v);
            for (int i = 0; i < 1000; i++) {
                const D2 q = P(next(a)), r = P(prev(a));
                const D2 mid = {{(p.c[0] + q.c[0] + r.c[0]) / 3., (p.c[1] + q.c[1] + r.c[1]) / 3.}};
                const D2 e = less2(q, p), f = less2(r, p);
                const double g = areas(metric(w->ask, mid)) * fabs(e.c[0] * f.c[1] - e.c[1] * f.c[0]);
                sum += g; x += g * mid.c[0]; y += g * mid.c[1];
                a = TWIN(prev(a));
                if (a == c || a == NONE) break;
            }
            if (!(sum > 0.) || a == NONE) continue;
            const D2 to = {{x / sum, y / sum}};
            bool sound = true;
            a = c;
            for (int i = 0; i < 1000 && sound; i++) {
                const D2 q = P(next(a)), r = P(prev(a));
                sound = delaunay_side(to, q, r) > 0.;
                const Metric m = metric(w->ask, between(q, r, .5));
                for (int k = 0; k < 2; k++) {
                    const D2 o = k ? to : p, e = less2(q, o), f = less2(r, o), s = less2(r, q);
                    const double g = areas(m) * fabs(e.c[0] * f.c[1] - e.c[1] * f.c[0]) / (dots(m, e, e) + dots(m, f, f) + dots(m, s, s));
                    if (k) is = least(is, g); else was = least(was, g);
                }
                a = TWIN(prev(a));
                if (a == c) break;
            }
            if (sound && (is > was || is > .2)) AT(w->at, v) = to;
        }
        for (uint32_t a = 0; a < w->v.n; a++) if (AT(w->in, a / 3)) PUSH(w->m, w->stack, a);
        settle(w);
    }
}

static const char *cut(Mem *mem, Mem *m, const SheetAsk *k, Sheet *w, SheetCut *out) {
    *w = (Sheet){.m = m, .ask = k};
    D2s nodes = {0};
    Chains lines = {0};
    Bars bars = {0};
    Ids point = {0};
    chains(m, k, &nodes, &lines);
    // Said before the long work: about how many triangles so small ones will be.
    double large = 0., whole = 0.;
    for (size_t i = 0; i < k->across * k->up; i++) large += areas((Metric){k->metric[i * 3], k->metric[i * 3 + 1], k->metric[i * 3 + 2]}) / (double)(k->across * k->up);
    for (size_t l = 0; l < k->is.n; l++) {
        if (!(AT(k->is, l) & SHEET_RIM)) continue;
        double ring = 0.;
        for (size_t i = AT(k->first, l), j = AT(k->first, l + 1) - 1; i < AT(k->first, l + 1); j = i++) ring += AT(k->at, j).c[0] * AT(k->at, i).c[1] - AT(k->at, j).c[1] * AT(k->at, i).c[0];
        whole = most(whole, fabs(ring) / 2.);
    }
    if (whole * large / (k->cell * k->cell * .86) > (double)k->most) return "cell is so small that it would have millions of triangles";
    SIZED(m, point, nodes.n); FILL(point, NONE);
    for (size_t i = 0; i < lines.n; i++) { beads(w, &AT(lines, i), (uint32_t)i, &nodes, &point, &bars); if (w->at.n > w->ask->most) return "cell is so small that its lines alone have millions of points"; }
    const char *why = parted(w, &lines, &bars);
    if (why) return why;
    if (!strewn(w)) return "lines lie over each other";
    Edges named = {0};
    Ids of = {0};
    Flags rim = {0};
    for (size_t i = 0; i < bars.n; i++) {
        const Bar b = AT(bars, i);
        w->where = AT(w->at, b.a);
        if (!laid(w, b.a, b.b, &named)) return "lines lie over each other";
        while (of.n < named.n) { PUSH(m, of, AT(lines, b.chain).line); PUSH(m, rim, AT(lines, b.chain).rim); }
    }
    // Within is what a way from outside comes to over an odd number of outlines.
    const size_t faces = w->v.n / 3;
    Flags bound = {0}, seen = {0};
    SIZED(m, bound, w->v.n); FILL(bound, 0);
    for (size_t i = 0; i < named.n; i++) {
        if (!AT(rim, i)) continue;
        const uint32_t a = side_from(w, AT(named, i).v[0], AT(named, i).v[1]);
        w->where = AT(w->at, AT(named, i).v[0]);
        if (a == NONE) return "lines lie over each other";
        AT(bound, a) ^= 1;
        if (TWIN(a) != NONE) AT(bound, TWIN(a)) ^= 1;
    }
    SIZED(m, w->in, faces); FILL(w->in, 0);
    SIZED(m, seen, faces); FILL(seen, 0);
    for (uint32_t a = 0; a < w->v.n; a++) if (TWIN(a) == NONE && !AT(seen, a / 3)) { AT(seen, a / 3) = 1; AT(w->in, a / 3) = AT(bound, a); PUSH(m, w->stack, a / 3); }
    while (w->stack.n) {
        const uint32_t t = w->stack.p[--w->stack.n];
        for (uint32_t a = t * 3; a < t * 3 + 3; a++) if (TWIN(a) != NONE && !AT(seen, TWIN(a) / 3)) { const uint32_t o = TWIN(a) / 3; AT(seen, o) = 1; AT(w->in, o) = AT(w->in, t) ^ AT(bound, a); PUSH(m, w->stack, o); }
    }
    // An edge is as long at a line as the line's own are there.
    Reals sum = {0};
    Ids many = {0};
    SIZED(m, sum, w->at.n); FILL(sum, 0.); SIZED(m, many, w->at.n); FILL(many, 0);
    for (size_t i = 0; i < named.n; i++) for (int e = 0; e < 2; e++) { AT(sum, AT(named, i).v[e]) += long_of(k, AT(w->at, AT(named, i).v[0]), AT(w->at, AT(named, i).v[1])); AT(many, AT(named, i).v[e])++; }
    SIZED(m, w->size, w->at.n); SIZED(m, w->still, w->at.n); FILL(w->still, 1);
    for (size_t i = 0; i < w->at.n; i++) AT(w->size, i) = least(AT(many, i) ? AT(sum, i) / (double)AT(many, i) : k->cell, k->cell);
    for (uint32_t a = 0; a < w->v.n; a++) PUSH(m, w->stack, a);
    settle(w);
    if (!filled(w)) return "cell is so small that it would have millions of triangles";
    evened(w);
    Ids to = {0};
    SIZED(m, to, w->at.n); FILL(to, NONE);
    for (uint32_t t = 0; t < w->v.n / 3; t++) {
        if (!AT(w->in, t)) continue;
        Tri q;
        for (uint32_t i = 0; i < 3; i++) { uint32_t *is = &AT(to, V(t * 3 + i)); if (*is == NONE) { *is = (uint32_t)out->at.n; PUSH(mem, out->at, P(t * 3 + i)); } q.v[i] = *is; }
        PUSH(mem, out->tris, q);
    }
    if (!out->tris.n) return "the outline has nothing within it";
    for (size_t i = 0; i < named.n; i++) {
        const uint32_t a = AT(to, AT(named, i).v[0]), b = AT(to, AT(named, i).v[1]);
        if (a != NONE && b != NONE) { PUSH(mem, out->edges, (Edge){{a, b}}); PUSH(mem, out->of, AT(of, i)); }
    }
    return NULL;
}
const char *delaunay_sheet(Mem *mem, const SheetAsk *k, SheetCut *out) {
    *out = (SheetCut){0};
    if (!(k->cell > 0.) || !(k->turn > .01) || k->across < 2 || k->up < 2 || !(k->hi.c[0] > k->lo.c[0]) || !(k->hi.c[1] > k->lo.c[1]) || k->first.n < 2) return "a sheet of no size";
    for (size_t i = 0; i < k->at.n; i++) for (int c = 0; c < 2; c++) if (!(fabs(AT(k->at, i).c[c]) < 1e12)) return "a place of a line is no number";
    for (size_t i = 0; i < k->across * k->up * 3; i++) if (!(fabs(k->metric[i]) < 1e30) || (i % 3 != 1 && !(k->metric[i] > 0.))) return "the form has a place that is no number, or no size";
    for (size_t l = 0; l + 1 < k->first.n; l++) if (AT(k->first, l + 1) > k->at.n || AT(k->first, l + 1) < AT(k->first, l) + (AT(k->is, l) & SHEET_CLOSED ? 3u : 2u)) return "a line of too few points";
    if (k->at.n > k->most) return "lines of millions of points";
    Mem own;
    mem_open(&own);
    Sheet w;
    const char *why = cut(mem, &own, k, &w, out);
    out->where = w.where;
    mem_close(&own);
    return why;
}
