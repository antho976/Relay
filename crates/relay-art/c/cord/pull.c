// The steps. Each finds what every place touches, and goes at once to where pull, stiffness, what it lies on and what it lies over would be even if nothing new were met on the way; no place goes
// farther than nearly half the way to the nearest other turn, or than to the skin of a mesh, so no turn ever comes through another: what lies over stays over.
#include "cord/in.h"

#define HARD 100.                                    // how much harder a thing is than the pull over one piece
CordSim cord_sim(Mem *m, const CordWorld *w, const CordHow *how, const CordLines *as, D3s at, D3s dir, Flags pin, Ids first) {
    CordSim s = {.m = m, .w = w, .how = how, .at = at, .dir = dir, .pin = pin};
    const size_t n = at.n;
    size_t var = 0, samples = 0;
    for (size_t i = 0; i < as->n; i++) {
        const CordLine *a = &as->p[i];
        CordLay l = {.from = AT(first, i), .to = AT(first, i + 1), .across = 1, .dim = 3, .closed = a->closed, .r = a->r, .wide = a->wide, .half = most(a->wide / 2. - a->r, 0.), .var = var};
        if (l.half > 0.) { l.dim = 6; l.across = 1 + 2 * (uint32_t)within(ceil(l.half / most(2. * l.r, l.half / 4.)), 1., 4.); }
        var += (size_t)(l.to - l.from) * l.dim;
        for (uint32_t k = l.from; k < l.to; k++) { PUSH(m, s.of, (uint32_t)i); PUSH(m, s.first, (uint32_t)samples); samples += l.across; }
        PUSH(m, s.lay, l);
    }
    SIZED(m, s.still, n); SIZED(m, s.span, n); SIZED(m, s.arc, n); SIZED(m, s.need, n); SIZED(m, s.apart, n); SIZED(m, s.held, n); SIZED(m, s.may, n);
    SIZED(m, s.anchor, n); SIZED(m, s.off_, n); SIZED(m, s.anchored, n); SIZED(m, s.slides, n); SIZED(m, s.touch, samples); SIZED(m, s.pairs, samples * CORD_PAIRS); SIZED(m, s.many, samples); SIZED(m, s.close, samples); SIZED(m, s.before, samples * CORD_PAIRS); SIZED(m, s.many_before, samples);
    for (size_t i = 0; i < n; i++) { s.still.p[i] = pin.p[i]; s.held.p[i] = 0.; s.anchored.p[i] = 0; s.slides.p[i] = (Edge){{0, 0}}; s.need.p[i] = s.apart.p[i] = DBL_MAX; s.off_.p[i] = s.anchor.p[i] = d3(0., 0., 0.); s.span.p[i] = s.arc.p[i] = s.may.p[i] = 0.; }
    for (size_t i = 0; i < samples; i++) { s.many.p[i] = s.many_before.p[i] = 0; s.close.p[i] = DBL_MAX; }
    return s;
}
void cord_arcs(CordSim *s) {
    for (size_t i = 0; i < s->lay.n; i++) {
        const CordLay *l = &s->lay.p[i];
        double at = 0.;
        for (uint32_t k = l->from; k < l->to; k++) {
            const uint32_t c = cord_next(l, k);
            AT(s->arc, k) = at;
            if (c != UINT32_MAX) at += AT(s->span, k);
        }
    }
}
/// How long each piece is now, evened between one pinned place and the next: so the pull is the same all along however it is laid.
static void spans(CordSim *s) {
    for (size_t i = 0; i < s->lay.n; i++) {
        const CordLay *l = &s->lay.p[i];
        uint32_t from = l->from;
        const uint32_t ends = l->closed ? l->to : l->to - 1;
        while (from < ends) {
            double sum = 0.;
            uint32_t k = from;
            do { sum += dlen(dsub(AT(s->at, cord_next(l, k)), AT(s->at, k))); k++; } while (k < ends && !AT(s->pin, k));
            const double each = most(sum / (k - from), l->r * .02);
            for (uint32_t j = from; j < k; j++) AT(s->span, j) = each;
            from = k;
        }
    }
    cord_arcs(s);
}
/// Near a place that is held within something, or near another turn, a line comes out of it no faster than it goes along.
static void ramp(const CordSim *s, Reals *to, uint32_t at, double here, double until) {
    const CordLay *l = &AT(s->lay, AT(s->of, at));
    if (here >= until) return;
    for (int way = 0; way < 2; way++) {
        double far = here;
        for (uint32_t k = at, n = 0; n < l->to - l->from; n++) {
            AT(*to, k) = least(AT(*to, k), far);
            const uint32_t next = way ? cord_last(l, k) : cord_next(l, k);
            if (next == UINT32_MAX) break;
            far += AT(s->span, way ? next : k);
            k = next;
            if (far >= until) break;
        }
    }
}
static D3 sample_at(const CordSim *s, const CordLay *l, size_t i, uint32_t k) { const double a = cord_across(l, k); return a == 0. ? AT(s->at, i) : dadd(AT(s->at, i), dmul(AT(s->dir, i), a)); }
void cord_out_of_pins(CordSim *s) {
    spans(s);
    FILL(s->need, DBL_MAX); FILL(s->apart, DBL_MAX);
    s->reach = 0.;
    cord_near(s);
    for (size_t i = 0; i < s->at.n; i++) {
        if (!AT(s->pin, i)) continue;
        const CordLay *l = &AT(s->lay, AT(s->of, i));
        double near_ = DBL_MAX, deep = DBL_MAX;
        for (uint32_t k = 0; k < l->across; k++) {
            near_ = least(near_, AT(s->close, AT(s->first, i) + k));
            for (size_t j = 0; j < s->w->all.n; j++) { double off; D3 a, b; uint32_t t; if (cord_off(&s->w->all.p[j], sample_at(s, l, i, k), l->r, false, &off, &a, &b, &t)) deep = least(deep, off); }
        }
        ramp(s, &s->need, (uint32_t)i, deep, l->r);
        ramp(s, &s->apart, (uint32_t)i, near_, 2. * l->r);
    }
}
static void touch_some(void *of, size_t from, size_t to) {
    CordSim *s = of;
    for (size_t i = from; i < to; i++) {
        const CordLay *l = &AT(s->lay, AT(s->of, i));
        const double r = l->r, need = least(r * (1. - s->how->press), AT(s->need, i));
        double may = DBL_MAX;
        for (uint32_t k = 0; k < l->across; k++) {
            CordTouch *t = &AT(s->touch, AT(s->first, i) + k);
            const D3 p = sample_at(s, l, i, k);
            const double moved = t->known ? dlen(dsub(p, t->was)) : DBL_MAX;
            double clear = t->clear - moved;
            // Hardly moved: the same planes, a little nearer or farther. Far off still: nothing.
            if (t->known && moved < .02 * r) { for (uint32_t a = 0; a < t->n; a++) { CordPlane *q = &SPOT(t->p, a); q->off = ddot(q->n, dsub(p, q->q)); } clear = t->clear; }
            else if (t->known && clear > need + 1.5 * r) t->n = 0;
            else {
                CordPlane was[CORD_PLANES];
                const uint32_t n = t->n;
                memcpy(was, t->p, sizeof was);
                t->n = 0;
                const bool out = t->known && moved < t->clear;
                const double reach = 24. * r;
                clear = reach;
                for (size_t j = 0; j < s->w->all.n; j++) {
                    CordPlane q = {.piece = (uint32_t)j};
                    if (!cord_off(&s->w->all.p[j], p, reach, out, &q.off, &q.n, &q.q, &q.tri)) continue;
                    clear = least(clear, q.off);
                    if (q.off > need + .7 * r) continue;
                    for (uint32_t a = 0; a < n && !q.leans; a++) if (SPOT(was, a).piece == j && ddot(SPOT(was, a).n, q.n) > .8) q.leans = SPOT(was, a).leans;
                    if (t->n < CORD_PLANES) SPOT(t->p, t->n++) = q;
                    // What it lay on a step ago and still is near: in a corner it touches both walls at once.
                    for (uint32_t a = 0; a < n && q.off > 0.; a++) {
                        CordPlane o = SPOT(was, a);
                        if (o.piece != j || o.tri == q.tri) continue;
                        o.q = wide(nearest_on(narrow(p), &AT(s->w->all.p[j].tree.tris, o.tri)));
                        const D3 d = dsub(p, o.q);
                        o.off = dlen(d);
                        if (o.off > need + .5 * r || o.off < 1e-7) continue;
                        o.n = dmul(d, 1. / o.off);
                        bool same = false;
                        for (uint32_t b = 0; b < t->n; b++) same |= ddot(SPOT(t->p, b).n, o.n) > .96;
                        if (!same && t->n < CORD_PLANES) SPOT(t->p, t->n++) = o;
                    }
                }
                t->clear = clear; t->was = p; t->known = true;
            }
            may = least(may, clear > 0. ? least(most(clear - need, 0.) + .8 * r, .9 * clear + .01 * r) : r - clear);
            const double c = AT(s->close, AT(s->first, i) + k);
            may = least(may, least(.45 * c, 1e9));
        }
        AT(s->may, i) = may;
    }
}
typedef struct { CordSim *s; const Reals *x; } Leaning;
typedef struct { uint32_t at, which; D3 n; double off, cap; } Rub;                 // a place held by what it lies on, along n: how far it is drawn, and how far it is before it slides
LIST(Rub, Rubs);
/// How far from middle to middle the two of a pair are to be.
static double apart(const CordSim *s, const CordPair *p) {
    const CordLay *b = &AT(s->lay, AT(s->of, p->b));
    return least((AT(s->lay, AT(s->of, p->a)).r + b->r) * (1. - s->how->press), least(AT(s->apart, p->a), least(AT(s->apart, p->b), AT(s->apart, cord_next(b, p->b)))));
}
/// How far a step takes a place across a line along n.
static double goes_along(const CordSim *s, const Reals *x, uint32_t i, double a, D3 n) {
    const CordLay *l = &AT(s->lay, AT(s->of, i));
    const double *d = SPAN(*x, l->var + (size_t)(i - l->from) * l->dim, l->dim);
    double sum = d[0] * n.c[0] + d[1] * n.c[1] + d[2] * n.c[2];
    if (l->dim == 6) sum += a * (d[3] * n.c[0] + d[4] * n.c[1] + d[5] * n.c[2]);
    return sum;
}
/// What presses once the step is made, were it made whole.
static void lean_some(void *of, size_t from, size_t to) {
    const Leaning *o = of;
    CordSim *s = o->s;
    for (size_t i = from; i < to; i++) {
        const CordLay *l = &AT(s->lay, AT(s->of, i));
        const double need = least(l->r * (1. - s->how->press), AT(s->need, i));
        for (uint32_t k = 0; k < l->across; k++) {
            const size_t at = (size_t)AT(s->first, i) + k;
            CordTouch *t = &AT(s->touch, at);
            for (uint32_t j = 0; j < t->n; j++) { CordPlane *g = &SPOT(t->p, j); g->leans = g->off + goes_along(s, o->x, (uint32_t)i, cord_across(l, k), g->n) < need ? CORD_LEANS : CORD_FREE; }
            for (uint32_t j = 0; j < AT(s->many, at); j++) {
                CordPair *p = &AT(s->pairs, at * CORD_PAIRS + j);
                const uint32_t c = cord_next(&AT(s->lay, AT(s->of, p->b)), p->b);
                const double by = goes_along(s, o->x, p->a, p->k, p->n) - (1. - p->u) * goes_along(s, o->x, p->b, p->l, p->n) - p->u * goes_along(s, o->x, c, p->l, p->n);
                p->leans = p->d + by < apart(s, p) ? CORD_LEANS : CORD_FREE;
            }
        }
    }
}
static bool leans(CordLeans l, double off, double need) { return l == CORD_NEW ? off < need : l == CORD_LEANS; }
static void hold(CordSums *o, const CordLay *l, uint32_t i, double a, double k, double f, D3 n) {
    const size_t x = l->var + (size_t)(i - l->from) * l->dim;
    cord_along(o, x, x, k, n);
    for (size_t c = 0; c < 3; c++) AT(o->g, x + c) -= f * n.c[c];
    if (l->dim < 6) return;
    if (a != 0.) { cord_along(o, x, x + 3, k * a, n); cord_along(o, x + 3, x + 3, k * a * a, n); }
    for (size_t c = 0; c < 3; c++) AT(o->g, x + 3 + c) -= f * a * n.c[c];
}
/// k/2 (what of |c0 x0 + c1 x1 + c2 x2| there is)^2.
static void three(CordSums *o, const size_t x[3], const D3 p[3], const double c[3], double k) {
    D3 sum = d3(0., 0., 0.);
    for (size_t a = 0; a < 3; a++) sum = dadd(sum, dmul(p[a], c[a]));
    const D3 f = dmul(sum, k);
    for (size_t a = 0; a < 3; a++) {
        for (size_t j = 0; j < 3; j++) AT(o->g, x[a] + j) += c[a] * f.c[j];
        for (size_t b = 0; b <= a; b++) cord_even(o, x[a], x[b], k * c[a] * c[b]);
    }
}
bool cord_pull(CordSim *s, bool hang, size_t steps, double near_enough) {
    Mem own, *m = &own;
    mem_open(m);
    CordSums o = cord_sums(m, &s->lay);
    Reals x = {0}, press = {0};
    D3s ways = {0};
    Rubs rubs = {0};
    SIZED(m, press, s->at.n); SIZED(m, ways, s->at.n);
    for (size_t i = 0; i < s->lay.n; i++) {
        const CordLay *l = &s->lay.p[i];
        for (uint32_t k = l->from; k < l->to; k++) if (AT(s->still, k)) for (size_t c = 0; c < (AT(s->pin, k) ? 3 : l->dim); c++) AT(o.held, l->var + (size_t)(k - l->from) * l->dim + c) = 1;
    }
    double thick = 0., long_ = 0., went = DBL_MAX;
    for (size_t i = 0; i < s->lay.n; i++) {
        const CordLay *l = &s->lay.p[i];
        double hangs = 0.;
        thick = most(thick, 2. * l->r);
        for (uint32_t k = l->from; k < l->to; k++) if (!AT(s->still, k)) hangs += AT(s->span, k);
        long_ = most(long_, hangs);
    }
    long_ = most(long_, thick);
    s->reach = 6. * thick;
    bool on = true;
    size_t quiet = 0;
    double calm = 1.;
    for (size_t step = 0; step < steps && quiet < 4 && calm > .012; step++) {
        double deep = 0.;                                 // the deepest anything lies in what it leans on, by its thickness
        if (s->how->go_on && !s->how->go_on(s->how->of)) { on = false; break; }
        if (!hang) spans(s);
        cord_near(s);
        share(s->at.n, 32, s->how->threads, touch_some, s);
        cord_sums_clear(&o);
        for (size_t i = 0; i < s->at.n; i++) { press.p[i] = 0.; ways.p[i] = d3(0., 0., 0.); }
        for (size_t i = 0; i < s->lay.n; i++) {
            const CordLay *l = &s->lay.p[i];
            const double drop = s->how->stiff * .02 * cbrt(l->r / .0015 * (l->r / .0015)), bend_ = hang ? drop * drop * drop / long_ : s->how->stiff * s->how->stiff * 1.44 * l->r * l->r;
            for (uint32_t k = l->from; k < l->to; k++) {
                const uint32_t c = cord_next(l, k), a = cord_last(l, k);
                const size_t v = l->var + (size_t)(k - l->from) * l->dim;
                const double h = AT(s->span, c == UINT32_MAX && a != UINT32_MAX ? a : k), pull = 1. / h;
                if (hang) AT(o.g, v + 2) += h / long_;                                                    // its weight
                cord_even(&o, v, v, hang ? h / long_ / (.1 * long_) : 1e-5 * pull);                        // no faster than that
                if (c != UINT32_MAX) {
                    const size_t w = l->var + (size_t)(c - l->from) * l->dim;
                    const D3 d = dsub(AT(s->at, c), AT(s->at, k));
                    if (hang) {
                        const double is = most(dlen(d), 1e-9), t = 300. * (is / h - 1.), across = most(t, 0.) / is;
                        const D3 u = dmul(d, 1. / is);
                        cord_along(&o, v, v, 300. / h - across, u); cord_along(&o, w, w, 300. / h - across, u); cord_along(&o, v, w, across - 300. / h, u);
                        cord_even(&o, v, v, across); cord_even(&o, w, w, across); cord_even(&o, v, w, -across);
                        for (size_t j = 0; j < 3; j++) { AT(o.g, v + j) -= t * u.c[j]; AT(o.g, w + j) += t * u.c[j]; }
                    } else {
                        cord_even(&o, v, v, pull); cord_even(&o, w, w, pull); cord_even(&o, v, w, -pull);
                        for (size_t j = 0; j < 3; j++) { AT(o.g, v + j) -= pull * d.c[j]; AT(o.g, w + j) += pull * d.c[j]; }
                    }
                    if (l->dim == 6) {
                        const double even = (l->wide * l->wide / 6. + 4. * l->r * l->r) * pull;
                        const D3 e = dsub(AT(s->dir, c), AT(s->dir, k));
                        cord_even(&o, v + 3, v + 3, even); cord_even(&o, w + 3, w + 3, even); cord_even(&o, v + 3, w + 3, -even);
                        for (size_t j = 0; j < 3; j++) { AT(o.g, v + 3 + j) -= even * e.c[j]; AT(o.g, w + 3 + j) += even * e.c[j]; }
                    }
                }
                D3 along = d3(0., 0., 0.);
                if (c != UINT32_MAX) along = dsub(AT(s->at, c), AT(s->at, a == UINT32_MAX ? k : a)); else if (a != UINT32_MAX) along = dsub(AT(s->at, k), AT(s->at, a));
                along = dunit(along);
                if (c != UINT32_MAX && a != UINT32_MAX && a != c) {
                    const size_t at[3] = {l->var + (size_t)(a - l->from) * l->dim, v, l->var + (size_t)(c - l->from) * l->dim};
                    const D3 p[3] = {AT(s->at, a), AT(s->at, k), AT(s->at, c)};
                    static const double C[3] = {1., -2., 1.};
                    // No sharper than it is thick.
                    const double sharp = dlen(dadd(dsub(p[0], dmul(p[1], 2.)), p[2])) / (h * h) * 1.6 * l->r, b = bend_ / (h * h * h) * (1. + 30. * most(sharp - 1., 0.));
                    three(&o, at, p, C, b);
                    if (l->dim == 6) {
                        // A strap bends over its broad side and hardly in its plane, and is not sheared: across it stays square to along.
                        const D3 dir = AT(s->dir, k), turn = dadd(dsub(p[0], dmul(p[1], 2.)), p[2]), on_ = dsub(p[2], p[0]);
                        const size_t in[4] = {at[0], at[1], at[2], v + 3}, square[3] = {at[0], at[2], v + 3};
                        cord_row(&o, in, (const D3[4]){dir, dmul(dir, -2.), dir, turn}, 4, ddot(dir, turn), .5 * l->wide * l->wide / (h * h * h) * (hang ? .1 : 1.));
                        cord_row(&o, square, (const D3[3]){dmul(dir, -1.), dir, on_}, 3, ddot(dir, on_), 12. * l->wide * l->wide / (h * h * h));
                    }
                }
                if (l->dim == 6) {
                    const double keeps = 50. * l->wide * l->wide * pull;
                    const D3 dir = AT(s->dir, k);
                    cord_along(&o, v + 3, v + 3, keeps, dir);                                            // as long as it is
                    if (c == UINT32_MAX || a == UINT32_MAX) { const double off = ddot(dir, along); cord_along(&o, v + 3, v + 3, keeps, along); for (size_t j = 0; j < 3; j++) AT(o.g, v + 3 + j) += keeps * off * along.c[j]; }
                }
                const double hard = HARD * pull * (l->across > 1 ? 2. / l->across : 1.), need = least(l->r * (1. - s->how->press), AT(s->need, k));
                for (uint32_t q = 0; q < l->across; q++) {
                    const CordTouch *t = &AT(s->touch, AT(s->first, k) + q);
                    for (uint32_t j = 0; j < t->n; j++) {
                        const CordPlane *g = &SPOT(t->p, j);
                        if (!leans(g->leans, g->off, need)) continue;
                        const double f = hard * (need - g->off);
                        deep = most(deep, (need - g->off) / l->r);
                        hold(&o, l, k, cord_across(l, q), hard, f, g->n);
                        if (f > 0.) { press.p[k] += f; ways.p[k] = dadd(ways.p[k], dmul(g->n, f)); }
                    }
                }
            }
        }
        for (size_t i = 0; i < s->many.n; i++) for (uint32_t j = 0; j < s->many.p[i]; j++) {
            const CordPair *p = &AT(s->pairs, i * CORD_PAIRS + j);
            const CordLay *a = &AT(s->lay, AT(s->of, p->a)), *b = &AT(s->lay, AT(s->of, p->b));
            const uint32_t c = cord_next(b, p->b);
            const double least_ = apart(s, p);
            if (!leans(p->leans, p->d, least_)) continue;
            const double k = HARD / 2. * 2. / (AT(s->span, p->a) + AT(s->span, p->b)) * (a->across > 1 ? 2. / a->across : 1.), f = k * (least_ - p->d);
            deep = most(deep, (least_ - p->d) / a->r);
            D3 n = p->n;
            if (p->d <= 1e-12) n = AT(s->off_, p->a);
            hold(&o, a, p->a, p->k, k, f, n);
            const double share_[2] = {1. - p->u, p->u};
            const uint32_t at[2] = {p->b, c};
            CordTie t = {.a = {(uint32_t)(a->var + (size_t)(p->a - a->from) * a->dim), UINT32_MAX}, .ca = {1., p->k}, .b = {UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX}, .k = k, .n = n};
            if (a->dim == 6) t.a[1] = t.a[0] + 3;
            for (size_t j = 0; j < 2; j++) {
                const size_t v = b->var + (size_t)(at[j] - b->from) * b->dim;
                hold(&o, b, at[j], p->l, k * share_[j], -f * share_[j], n);
                t.b[j] = (uint32_t)v; t.cb[j] = -share_[j];
                if (b->dim == 6) { t.b[2 + j] = (uint32_t)v + 3; t.cb[2 + j] = -share_[j] * p->l; }
                if (f > 0.) { press.p[at[j]] += f * share_[j]; ways.p[at[j]] = dsub(ways.p[at[j]], dmul(n, f * share_[j])); }
            }
            if (f > 0.) { press.p[p->a] += f; ways.p[p->a] = dadd(ways.p[p->a], dmul(n, f)); }
            PUSH(m, o.ties, t);
        }
        // What it lies on holds it from sliding sideways, and when it hangs, along too, as far as it is pressed on.
        for (size_t i = 0; i < s->lay.n; i++) {
            const CordLay *l = &s->lay.p[i];
            for (uint32_t k = l->from; k < l->to; k++) {
                const double f = AT(s->held, k) = AT(s->held, k) + .3 * (press.p[k] - AT(s->held, k));
                if (AT(s->still, k)) continue;
                if (f < 1e-6) { AT(s->anchored, k) = 0; AT(s->slides, k) = (Edge){{0, 0}}; continue; }
                if (dlen(ways.p[k]) > 1e-9) AT(s->off_, k) = dunit(ways.p[k]);
                if (!AT(s->anchored, k)) { AT(s->anchored, k) = 1; AT(s->anchor, k) = AT(s->at, k); continue; }
                const uint32_t c = cord_next(l, k), a = cord_last(l, k);
                const D3 way = dunit(dsub(AT(s->at, c == UINT32_MAX ? k : c), AT(s->at, a == UINT32_MAX ? k : a))), side = dunit(dcross(AT(s->off_, k), way));
                const size_t v = l->var + (size_t)(k - l->from) * l->dim;
                const double keeps = 20. / AT(s->span, k), may = s->how->grip * f;
                for (int q = 0; q < (hang ? 2 : 1); q++) {
                    const D3 n = q ? way : side;
                    double off = ddot(n, dsub(AT(s->at, k), AT(s->anchor, k)));
                    if (fabs(off) * keeps > may) { const double to = copysign(may / keeps, off); AT(s->anchor, k) = dadd(AT(s->anchor, k), dmul(n, off - to)); off = to; }
                    const int slides = AT(s->slides, k).v[q];
                    if (slides) off = (slides == 1 ? 1. : -1.) * may / keeps;
                    cord_along(&o, v, v, slides ? least(keeps, may / (.3 * l->r)) : keeps, n);
                    for (size_t j = 0; j < 3; j++) AT(o.g, v + j) += keeps * off * n.c[j];
                    PUSH(m, rubs, ((Rub){k, (uint32_t)q, n, off, may / keeps}));
                }
            }
        }
        cord_solve(&o, m, s->how->threads, &x);
        // What would go farther than it is held slides from now on, what slid and would come back holds.
        for (size_t i = 0; i < rubs.n; i++) {
            const Rub *r = &rubs.p[i];
            const double by = goes_along(s, &x, r->at, 0., r->n);
            uint32_t *is = &AT(s->slides, r->at).v[r->which];
            if (*is) { if ((*is == 1) != (by > 0.)) *is = 0; } else if (fabs(r->off + by) > r->cap * 1.0001) *is = r->off + by > 0. ? 1 : 2;
        }
        rubs.n = 0;
        share(s->at.n, 64, s->how->threads, lean_some, &(Leaning){s, &x});
        double most_ = 0., far = 0., sum = 0.;
        for (size_t i = 0; i < s->lay.n; i++) {
            const CordLay *l = &s->lay.p[i];
            for (uint32_t k = l->from; k < l->to; k++) {
                const double *d = SPAN(x, l->var + (size_t)(k - l->from) * l->dim, l->dim);
                D3 by = d3(d[0], d[1], d[2]);
                double turn = 0.;
                D3 dir = AT(s->dir, k);
                if (l->dim == 6) { const D3 to = dunit(dadd(dir, d3(d[3], d[4], d[5]))); turn = dlen(dsub(to, dir)) * l->half; dir = ddot(to, to) > .5 ? to : dir; }
                const double goes = dlen(by) + turn, may = AT(s->may, k), part = goes > may ? may / goes : 1.;
                if (!(goes < 1e9)) continue;
                AT(s->at, k) = dadd(AT(s->at, k), dmul(by, part));
                if (l->dim == 6) AT(s->dir, k) = dunit(dlerp(AT(s->dir, k), dir, part));
                most_ = most(most_, goes * part / l->r);
                far = most(far, goes * part);
                sum += goes * part / l->r;
            }
        }
        went = far;
        // Where a few places go to and fro between two turns and all else lies still it is done too.
        calm = deep > .12 ? 1. : .9 * calm + .1 * sum / (double)most((double)s->at.n, 1.);
        s->reach = within(3. * went, .25 * thick, 6. * thick);
        quiet = most_ < near_enough ? quiet + 1 : 0;
    }
    mem_close(m);
    return on;
}
