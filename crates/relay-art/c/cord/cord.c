// From lines as a maker laid them to lines as they lie: cut into short pieces, brought out of what they were laid through by the nearer side, those that meet laid over each other in the order they
// came, drawn tight, coarse and then fine, and hung where they are free; then how each lies and what is wrong.
#include "cord/in.h"

typedef struct { D3s at, dir; Flags pin; Ids first; Reals rest, press; Flags still; } Laid;
static void put(Mem *m, Laid *o, D3 at, D3 dir, bool pin) { PUSH(m, o->at, at); PUSH(m, o->dir, dir); PUSH(m, o->pin, pin); }

/// What the pieces are measured by: half its thickness, of a broad strap more.
static double piece(double r, double wide_) { return most(r, wide_ / 16.); }
/// Moved out of all it lies within, or too near to, by the shortest way out of each in turn. How deep it was, and in which.
static D3 brought_out(const CordWorld *w, D3 p, double need, double *deep, uint32_t *thing) {
    const D3 was = p;
    *deep = DBL_MAX;
    for (int k = 0; k < 16; k++) {
        double worst = DBL_MAX, gap = DBL_MAX;
        D3 way = d3(0., 0., 0.);
        uint32_t in = 0;
        for (size_t j = 0; j < w->all.n; j++) {
            double off;
            D3 n, at;
            uint32_t tri;
            if (!cord_off(&w->all.p[j], p, most(need, 0.) + 1e-6, false, &off, &n, &at, &tri)) continue;
            gap = least(gap, off);
            if (off < worst) { worst = off; way = n; in = w->all.p[j].thing; }
        }
        if (!k) { *deep = gap; *thing = in; }
        if (worst >= need - 1e-7 || worst == DBL_MAX) break;
        p = dadd(p, dmul(way, need - worst + 1e-7));
    }
    // It lay outside, in a gap with no room for it: there it stays, and is not handed round the back of the one or the other.
    if (*deep >= 0. && dlen(dsub(p, was)) > 3. * most(need, 0.)) return was;
    return p;
}
/// How far out of things a place has to be: near a pin that lies within one no farther than it is from the pin.
typedef struct { double at, off; } PinAt;
LIST(PinAt, PinAts);
static double need_at(const PinAts *p, double at, double long_, bool closed, double need) {
    for (size_t i = 0; i < p->n; i++) { double far = fabs(at - p->p[i].at); if (closed) far = least(far, long_ - far); need = least(need, p->p[i].off + far); }
    return need;
}
typedef struct { Mem *m; const CordWorld *w; const CordLine *l; PinAts pins; double long_, need, step; Laid *to; CordWrongs *wrong; uint32_t line; bool told; } Way;
/// Between two places of a piece of the rough line: more of them where they are brought out to far from each other, as where a line goes near the middle of a pole.
static void between(Way *w, D3 a, D3 b, double sa, double sb, D3 oa, D3 ob, bool in, int deep_) {
    if (!in || dlen(dsub(ob, oa)) < 3. * w->step) return;
    if (deep_ > 11 || w->to->at.n >= CORD_NODES) {
        const D3 mid = dlerp(a, b, .5);
        double deep;
        uint32_t thing = 0;
        (void)brought_out(w->w, mid, 0., &deep, &thing);
        if (!w->told && dlen(dsub(ob, oa)) > 6. * w->l->r) { PUSH(w->m, *w->wrong, ((CordWrong){CORD_THROUGH, w->line, thing, mid, -deep})); w->told = true; }
        return;
    }
    const D3 p = dlerp(a, b, .5);
    const double s = (sa + sb) / 2.;
    double deep;
    uint32_t thing;
    const D3 o = brought_out(w->w, p, need_at(&w->pins, s, w->long_, w->l->closed, w->need), &deep, &thing);
    between(w, a, p, sa, s, oa, o, true, deep_ + 1);
    put(w->m, w->to, o, d3(0., 0., 0.), false);
    between(w, p, b, s, sb, o, ob, true, deep_ + 1);
}
static void cut(Mem *m, const CordWorld *w, const CordHow *how, const CordLine *l, uint32_t line, double step, Laid *to, CordWrongs *wrong) {
    const size_t n = l->at.n, pieces = l->closed ? n : n - 1;
    Way o = {.m = m, .w = w, .l = l, .need = l->r * (1. - how->press), .step = step, .to = to, .wrong = wrong, .line = line};
    double at = 0., deep;
    uint32_t thing;
    for (size_t i = 0; i < n; i++) {
        if (l->pin.p[i]) { (void)brought_out(w, l->at.p[i], o.need, &deep, &thing); if (deep < o.need) PUSH(m, o.pins, ((PinAt){at, deep})); }
        if (i < pieces) at += dlen(dsub(l->at.p[(i + 1) % n], l->at.p[i]));
    }
    o.long_ = at;
    at = 0.;
    D3 was = l->at.p[0], was_out = was;
    bool was_in = false;
    for (size_t i = 0; i <= pieces; i++) {
        const size_t here = i % n, next = (i + 1) % n;
        if (i == pieces && !l->closed) {
            const D3 x = l->pin.p[here] ? l->at.p[here] : brought_out(w, l->at.p[here], need_at(&o.pins, at, o.long_, false, o.need), &deep, &thing);
            between(&o, was, l->at.p[here], at - step, at, was_out, x, was_in, 0);
            put(m, to, x, d3(0., 0., 0.), true);
            break;
        }
        const D3 a = l->at.p[here], b = l->at.p[next];
        const double far = dlen(dsub(b, a));
        const size_t many = i == pieces ? 1 : (size_t)within(ceil(far / step), 1., CORD_NODES);
        for (size_t k = 0; k < many && to->at.n < CORD_NODES; k++) {
            const double t = (double)k / (double)many, s = at + far * t;
            const D3 p = dlerp(a, b, t);
            const bool pin = !k && l->pin.p[here];
            D3 x = brought_out(w, p, need_at(&o.pins, s, o.long_, l->closed, o.need), &deep, &thing);
            if (pin) x = p;
            const bool in = deep < 0. && !pin;
            if (i || k) between(&o, was, p, s - far / (double)many, s, was_out, x, in || was_in, 0);
            if (i == pieces) break;                                             // back where it began, which is there
            put(m, to, x, d3(0., 0., 0.), pin || (!l->closed && !i && !k));
            was = p; was_out = x; was_in = in;
        }
        at += far;
    }
}

/// The way out of the nearest thing for each place that has one near, and for the others as their neighbours have it, turned as the line turns.
static void ways_out(Mem *m, const CordSim *s, double reach, D3s *out) {
    Flags has = {0};
    D3s t = {0};
    SIZED(m, *out, s->at.n); SIZED(m, has, s->at.n); SIZED(m, t, s->at.n);
    for (size_t i = 0; i < s->at.n; i++) {
        const CordLay *l = &AT(s->lay, AT(s->of, i));
        const uint32_t c = cord_next(l, (uint32_t)i), a = cord_last(l, (uint32_t)i);
        t.p[i] = dunit(dsub(AT(s->at, c == UINT32_MAX ? i : c), AT(s->at, a == UINT32_MAX ? i : a)));
        double near_ = DBL_MAX;
        out->p[i] = d3(0., 0., 0.);
        has.p[i] = 0;
        for (size_t j = 0; j < s->w->all.n; j++) {
            double off;
            D3 n, at;
            uint32_t tri;
            if (cord_off(&s->w->all.p[j], s->at.p[i], reach * l->r, false, &off, &n, &at, &tri) && off < near_) { near_ = off; out->p[i] = n; }
        }
        out->p[i] = dbeside(out->p[i], t.p[i]);
        if (dlen(out->p[i]) > .3) { out->p[i] = dunit(out->p[i]); has.p[i] = 1; }
    }
    for (size_t q = 0; q < s->lay.n; q++) {
        const CordLay *l = &s->lay.p[q];
        uint32_t any = UINT32_MAX;
        // A strap has one face all along: where it goes round a bar and back it is the same that lies on the bar, though what it lies on next is on its other side.
        if (l->half > 0.) {
            D3 side = d3(0., 0., 0.);
            for (uint32_t i = l->from; i < l->to; i++) {
                side = dbeside(side, AT(t, i));
                if (!AT(has, i)) continue;
                const D3 x = dcross(AT(*out, i), AT(t, i));
                const bool other = ddot(x, side) < 0.;
                if (other) AT(*out, i) = dmul(AT(*out, i), -1.);
                side = other ? dmul(x, -1.) : x;
            }
        }
        for (uint32_t i = l->from; i < l->to && any == UINT32_MAX; i++) if (AT(has, i)) any = i;
        if (any == UINT32_MAX) { any = l->from; AT(*out, any) = dunit(dbeside(fabs(AT(t, any).c[2]) < .9 ? d3(0., 0., 1.) : d3(0., -1., 0.), AT(t, any))); AT(has, any) = 1; }
        // From each that has one on to those that have none, both ways, and a mean of the two by how far each is.
        const uint32_t n = l->to - l->from;
        D3s by[2] = {{0}, {0}};
        Ids far[2] = {{0}, {0}};
        for (int w = 0; w < 2; w++) {
            SIZED(m, by[w], n); SIZED(m, far[w], n);
            FILL(far[w], UINT32_MAX);
            D3 o = AT(*out, any);
            uint32_t steps = 0;
            bool is = false;
            for (uint32_t k = 0; k < 2 * n; k++) {
                const uint32_t at = w ? (2 * n - 1 - k) % n : k % n, i = l->from + at;
                if (!l->closed && k == n) is = false;                          // the other end
                if (AT(has, i)) { o = AT(*out, i); steps = 0; is = true; }
                else if (is) { const D3 x = dbeside(o, AT(t, i)); if (dlen(x) > 1e-6) o = dunit(x); steps++; }
                if (is) { AT(by[w], at) = o; AT(far[w], at) = steps; }
            }
        }
        for (uint32_t k = 0; k < n; k++) {
            if (AT(has, l->from + k)) continue;
            const double a = AT(far[0], k) == UINT32_MAX ? 0. : 1. / (AT(far[0], k) + 1.), b = AT(far[1], k) == UINT32_MAX ? 0. : 1. / (AT(far[1], k) + 1.);
            D3 x = d3(0., 0., 0.);
            if (a > 0.) x = dadd(x, dmul(AT(by[0], k), a));
            if (b > 0.) x = dadd(x, dmul(AT(by[1], k), b));
            x = dbeside(x, AT(t, l->from + k));
            AT(*out, l->from + k) = dlen(x) > 1e-6 ? dunit(x) : a > 0. ? AT(by[0], k) : any_side(AT(t, l->from + k));
        }
        // Evened along, or a pole's facets and every crossing turn it.
        for (int k = 0; k < 6; k++) {
            D3 before = AT(*out, l->closed ? l->to - 1 : l->from);
            const D3 first = AT(*out, l->from);
            for (uint32_t i = l->from; i < l->to; i++) {
                const uint32_t c = cord_next(l, i);
                const D3 here = AT(*out, i), x = dbeside(dadd(dadd(before, dmul(here, 2.)), c == UINT32_MAX ? here : c == l->from ? first : AT(*out, c)), AT(t, i));
                if (dlen(x) > .2) AT(*out, i) = dunit(x);
                before = here;
            }
        }
    }
}

/// Where two lines meet at one place, or too near to say which lies over, the later lies over the earlier, and over what that one now lies over. Every other place stays over or under as it was laid.
static void laid_over(Mem *m, CordSim *s) {
    D3s out = {0};
    Reals up = {0};
    ways_out(m, s, 24., &out);
    SIZED(m, up, s->at.n);
    FILL(up, 0.);
    double thick = 0.;
    for (size_t i = 0; i < s->lay.n; i++) thick = most(thick, s->lay.p[i].r);
    s->reach = 2. * thick;
    cord_near(s);
    for (int round = 0; round < 24; round++) {
        bool more = false;
        for (size_t i = 0; i < s->at.n; i++) for (uint32_t w = 0; w < AT(s->lay, AT(s->of, i)).across; w++) for (uint32_t q = 0; q < AT(s->many, AT(s->first, i) + w); q++) {
            const CordPair *p = &AT(s->pairs, (size_t)(AT(s->first, i) + w) * CORD_PAIRS + q);
            const CordLay *a = &AT(s->lay, AT(s->of, p->a)), *b = &AT(s->lay, AT(s->of, p->b));
            const uint32_t c = cord_next(b, p->b), e = cord_next(a, p->a) == UINT32_MAX ? p->a - 1 : p->a;
            const double both = a->r + b->r;
            const D3 o = AT(out, i), ta = dunit(dsub(AT(s->at, cord_next(a, e)), AT(s->at, e))), tb = dunit(dsub(AT(s->at, c), AT(s->at, p->b)));
            const double high = p->d * ddot(p->n, o), beside = sqrt(most(p->d * p->d - high * high, 0.));
            if (beside > .7 * both || (a->half + b->half <= 0. && fabs(ddot(ta, tb)) > .94 && p->d > .05 * both)) continue;
            const bool open_ = fabs(high) < .35 * both, over = open_ ? p->a > p->b : high > 0.;
            const double need = open_ ? .12 * both : .05 * both, lift = (1. - p->u) * AT(up, p->b) + p->u * AT(up, c);
            if (over) { const double to = lift + need - high; if (to > AT(up, i) + 1e-9) { AT(up, i) = to; more = true; } }
            else { const double to = AT(up, i) + need + high; if (to > lift + 1e-9) { AT(up, p->b) = most(AT(up, p->b), to); AT(up, c) = most(AT(up, c), to); more = true; } }
        }
        if (!more) break;
        // It rises to the crossing and comes down after it.
        for (size_t j = 0; j < s->lay.n; j++) {
            const CordLay *l = &s->lay.p[j];
            for (int w = 0; w < (l->closed ? 4 : 2); w++) {
                double was = 0.;
                for (uint32_t k = 0; k < l->to - l->from; k++) { const uint32_t i = w % 2 ? l->to - 1 - k : l->from + k; was = most(AT(up, i), was - .5 * AT(s->span, i)); if (was > 0.) AT(up, i) = was; }
            }
        }
    }
    for (size_t i = 0; i < s->at.n; i++) if (!AT(s->pin, i) && up.p[i] > 0.) s->at.p[i] = dadd(s->at.p[i], dmul(out.p[i], least(up.p[i], 6. * thick)));
}

/// The same lines in pieces as long as `step` by each line's thickness, from one pin to the next. `tail`: how long the free ends are to be, from which place on.
typedef struct { uint32_t from[2]; double long_[2]; bool all; double more; } Loose;               // from[0]: up to this place the first end hangs, UINT32_MAX none; from[1]: from this place on the last
LIST(Loose, Looses);
static Laid again(Mem *m, const CordSim *s, double step, const Looses *loose) {
    Laid o = {0};
    PUSH(m, o.first, 0);
    for (size_t i = 0; i < s->lay.n; i++) {
        const CordLay *l = &s->lay.p[i];
        const Loose none = {{UINT32_MAX, UINT32_MAX}, {0., 0.}, false, 0.}, *w = loose ? &AT(*loose, i) : &none;
        const uint32_t ends = l->closed ? l->to : l->to - 1;
        uint32_t from = l->from;
        while (from < ends) {
            double sum = 0.;
            uint32_t k = from;
            Reals far = {0};
            PUSH(m, far, 0.);
            do { sum += dlen(dsub(AT(s->at, cord_next(l, k)), AT(s->at, k))); PUSH(m, far, sum); k++; } while (k < ends && !AT(s->pin, k) && k != w->from[0] && k != w->from[1]);
            const bool tail0 = w->from[0] != UINT32_MAX && k <= w->from[0], tail1 = w->from[1] != UINT32_MAX && from >= w->from[1];
            double is = sum * (1. + w->more);
            if (tail0) is = most(sum, w->long_[0] * sum / most(sum, 1e-12));
            if (tail1) is = most(sum, w->long_[1]);
            const bool same = loose && !tail0 && !tail1 && !w->all;               // what does not move stays as it lies
            const size_t many = same ? k - from : (size_t)within(ceil(is / (step * piece(l->r, l->wide))), from == l->from && k == ends ? 4. : 1., 100000.);
            size_t at = 0;
            for (size_t j = 0; j < many; j++) {
                const double t = same ? far.p[j] : sum * (double)j / (double)many;
                while (at + 2 < far.n && far.p[at + 1] < t) at++;
                const double u = far.p[at + 1] > far.p[at] ? within((t - far.p[at]) / (far.p[at + 1] - far.p[at]), 0., 1.) : 0.;
                const uint32_t a = from + (uint32_t)at, b = cord_next(l, a);
                put(m, &o, dlerp(AT(s->at, a), AT(s->at, b), u), dunit(dlerp(AT(s->dir, a), AT(s->dir, b), u)), !j && AT(s->pin, from));
                PUSH(m, o.rest, same ? far.p[j + 1] - far.p[j] : is / (double)many);
                PUSH(m, o.press, (1. - u) * AT(s->held, a) / most(AT(s->span, a), 1e-12) + u * AT(s->held, b) / most(AT(s->span, b), 1e-12));
                PUSH(m, o.still, !(w->all || (tail0 && a < w->from[0]) || (tail1 && (j > 0 || from > w->from[1]))) || (!j && AT(s->pin, from)));
            }
            from = k;
        }
        if (!l->closed) {
            const uint32_t e = l->to - 1;
            put(m, &o, AT(s->at, e), AT(s->dir, e), AT(s->pin, e));
            PUSH(m, o.rest, o.rest.n ? AT(o.rest, o.rest.n - 1) : 0.);
            PUSH(m, o.press, AT(s->held, e) / most(AT(s->span, e), 1e-12));
            PUSH(m, o.still, AT(s->pin, e) || !(w->all || w->from[1] != UINT32_MAX));
        }
        PUSH(m, o.first, (uint32_t)o.at.n);
    }
    return o;
}
/// How much of the line as it was laid lies from about `p` to its first end or its last.
static double laid_from(const CordLine *l, D3 p, bool last) {
    const size_t n = l->at.n;
    double best = DBL_MAX, far = 0., is = 0.;
    for (int pass = 0; pass < 2; pass++) {
        far = 0.;
        for (size_t k = 0; k + 1 < n; k++) {
            const D3 a = l->at.p[last ? n - 1 - k : k], b = l->at.p[last ? n - 2 - k : k + 1], e = dsub(b, a);
            const double u = within(ddot(dsub(p, a), e) / most(ddot(e, e), 1e-24), 0., 1.), d = dlen(dsub(p, dadd(a, dmul(e, u))));
            if (!pass) best = least(best, d);
            else if (d <= 1.3 * best + 2. * l->r) { is = far + u * dlen(e); return is; }
            far += dlen(e);
        }
    }
    return far;
}
static void told_of(Mem *m, const CordSim *s, const CordLines *lines, CordWrongs *wrong) {
    // How deep each line lies in a mesh, and each two in each other: past what being pressed on and a pin within something are good for.
    for (size_t i = 0; i < s->lay.n; i++) {
        const CordLay *l = &s->lay.p[i];
        double deep = 0., into = 0.;
        double run = 0., most_ = 0.;                       // how far along it has lain deep, and the deepest there
        D3 there = d3(0., 0., 0.);
        uint32_t of = 0;
        CordWrong in = {.kind = CORD_IN, .line = (uint32_t)i}, tangled = {.kind = CORD_TANGLED, .line = (uint32_t)i};
        bool through = false;
        for (size_t k = 0; k < wrong->n; k++) through |= wrong->p[k].line == i;
        for (uint32_t k = l->from; k < l->to; k++) {
            double here = 0.;
            for (uint32_t q = 0; q < l->across; q++) {
                const size_t at = (size_t)AT(s->first, k) + q;
                const CordTouch *t = &AT(s->touch, at);
                for (uint32_t j = 0; j < t->n; j++) {
                    const double need = least(l->r, AT(s->need, k)) - SPOT(t->p, j).off;
                    here = most(here, need);
                    if (need > most_) { most_ = need; there = AT(s->at, k); of = AT(s->w->all, SPOT(t->p, j).piece).thing; }
                }
                for (uint32_t j = 0; j < AT(s->many, at); j++) {
                    const CordPair *p = &AT(s->pairs, at * CORD_PAIRS + j);
                    const uint32_t lb = AT(s->of, p->b), c = cord_next(&AT(s->lay, lb), p->b);
                    const double much = least(l->r + AT(s->lay, lb).r, least(AT(s->apart, k), least(AT(s->apart, p->b), AT(s->apart, c)))) - p->d;
                    if (lb <= i && much > into && much > .4 * (l->r + AT(s->lay, lb).r)) { into = much; tangled.at = AT(s->at, k); tangled.much = much; tangled.other = lb; }
                }
            }
            // At one sharp corner it may be so deep; no longer than it is thick.
            if (here > .3 * l->r) run += k > l->from ? dlen(dsub(AT(s->at, k), AT(s->at, k - 1))) : 0.; else run = most_ = 0.;
            if (run > 2. * l->r && most_ > .4 * l->r && most_ > deep) { deep = most_; in.at = there; in.much = deep; in.other = of; }
        }
        if (through) continue;
        if (l->closed && AT(s->arc, l->to - 1) + AT(s->span, l->to - 1) < 16. * l->r) { PUSH(m, *wrong, ((CordWrong){CORD_NOTHING, (uint32_t)i, 0, AT(lines->p[i].at, 0), 0.})); continue; }
        if (deep > 0.) PUSH(m, *wrong, in);
        if (into > 0.) PUSH(m, *wrong, tangled);
    }
}
const char *cord_lay(Mem *out_, const CordLines *lines, const CordThings *on, const CordHow *how, CordRun *to, CordWrongs *wrong) {
    Mem own, *m = &own;
    mem_open(m);
    *to = (CordRun){0};
    *wrong = (CordWrongs){0};
    static const char GONE[] = "nobody waits for it any more";
    const char *why = NULL;
    // Where any of it can come to lie.
    Box3 about = {v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)};
    double most_ = 0.;
    for (size_t i = 0; i < lines->n; i++) {
        const CordLine *l = &lines->p[i];
        double long_ = 0.;
        for (size_t k = 0; k < l->at.n; k++) { const V3 p = narrow(l->at.p[k]); about.lo = lower(about.lo, p); about.hi = upper(about.hi, p); if (k) long_ += dlen(dsub(l->at.p[k], l->at.p[k - 1])); }
        const bool hangs = l->slack > 0. || (!l->closed && !(AT(l->pin, 0) && AT(l->pin, l->at.n - 1)));
        most_ = most(most_, 24. * l->r + l->wide + (hangs ? long_ * (1. + l->slack) : 0.));
    }
    for (int k = 0; k < 3; k++) { about.lo.c[k] -= (float)most_; about.hi.c[k] += (float)most_; }
    const CordWorld w = cord_world(m, on, about, how->threads);
    Laid a = {0};
    PUSH(m, a.first, 0);
    for (size_t i = 0; i < lines->n; i++) { cut(m, &w, how, &lines->p[i], (uint32_t)i, 1.4 * piece(lines->p[i].r, lines->p[i].wide), &a, wrong); PUSH(m, a.first, (uint32_t)a.at.n); }
    if (a.at.n >= CORD_NODES) { why = "cords: that is more line than it lays at once, 400,000 places of them"; goto done; }
    CordSim s = cord_sim(m, &w, how, lines, a.at, a.dir, a.pin, a.first);
    D3s out = {0};
    #define ALONG(i) ({ const CordLay *l_ = &AT(s.lay, AT(s.of, i)); const uint32_t c_ = cord_next(l_, (uint32_t)(i)), a_ = cord_last(l_, (uint32_t)(i)); dunit(dsub(AT(s.at, c_ == UINT32_MAX ? (i) : c_), AT(s.at, a_ == UINT32_MAX ? (i) : a_))); })
    ways_out(m, &s, 60., &out);
    for (size_t i = 0; i < s.at.n; i++) s.dir.p[i] = dunit(dcross(out.p[i], ALONG(i)));
    cord_out_of_pins(&s);
    laid_over(m, &s);
    if (!cord_pull(&s, false, 400, .01)) { why = GONE; goto done; }
    Laid b = {0};
    PUSH(m, b.first, 0);
    b = again(m, &s, .7, NULL);
    s = cord_sim(m, &w, how, lines, b.at, b.dir, b.pin, b.first);
    cord_out_of_pins(&s);
    if (!cord_pull(&s, false, 250, .004)) { why = GONE; goto done; }
    told_of(m, &s, lines, wrong);
    // What hangs: an end that is free from the last place it is held at, and all of a line that has slack.
    Looses loose = {0};
    bool hangs = false;
    for (size_t i = 0; i < lines->n; i++) {
        const CordLine *l = &lines->p[i];
        const CordLay *y = &s.lay.p[i];
        Loose x = {{UINT32_MAX, UINT32_MAX}, {0., 0.}, l->slack > 0., l->slack};
        bool held = l->closed;
        for (uint32_t k = y->from; k < y->to; k++) held |= AT(s.held, k) > 1e-4 || (AT(s.pin, k) && !(k == y->from && !AT(l->pin, 0)) && !(k + 1 == y->to && !AT(l->pin, l->at.n - 1)));
        if (!held) { PUSH(m, *wrong, ((CordWrong){CORD_LOST, (uint32_t)i, 0, AT(l->at, 0), 0.})); x.all = false; x.more = 0.; }
        else if (!l->closed) for (int e = 0; e < 2; e++) {
            if (AT(l->pin, e ? l->at.n - 1 : 0)) continue;
            uint32_t k = e ? y->to - 1 : y->from;
            do k = e ? k - 1 : k + 1; while ((e ? k > y->from : k + 1 < y->to) && !AT(s.pin, k) && !(AT(s.held, k) > 1e-4));
            x.from[e] = k;
            x.long_[e] = laid_from(l, AT(s.at, k), e);
        }
        for (int e = 0; e < 2; e++) if (x.from[e] != UINT32_MAX) AT(s.pin, e ? y->to - 1 : y->from) = 0;
        hangs |= x.all || x.from[0] != UINT32_MAX || x.from[1] != UINT32_MAX;
        PUSH(m, loose, x);
    }
    Reals press = {0};
    if (hangs) {
        const Laid c = again(m, &s, .9, &loose);
        press = c.press;
        s = cord_sim(m, &w, how, lines, c.at, c.dir, c.pin, c.first);
        cord_out_of_pins(&s);
        s.span = c.rest; s.still = c.still;
        cord_arcs(&s);
        if (!cord_pull(&s, true, 900, .01)) { why = GONE; goto done; }
    } else for (size_t i = 0; i < s.at.n; i++) PUSH(m, press, s.held.p[i] / most(s.span.p[i], 1e-12));
    // As they lie.
    ways_out(m, &s, 24., &out);
    for (size_t i = 0; i < s.lay.n; i++) PUSH(out_, to->first, s.lay.p[i].from);
    PUSH(out_, to->first, (uint32_t)s.at.n);
    for (size_t i = 0; i < s.at.n; i++) {
        const CordLay *l = &AT(s.lay, AT(s.of, i));
        D3 along = ALONG(i);
        if (ddot(along, along) < .5) along = d3(1., 0., 0.);                  // a loop that drew together has none
        D3 o = dunit(dbeside(out.p[i], along));
        if (l->dim == 6) o = dunit(dcross(along, s.dir.p[i]));
        if (ddot(o, o) < .5 || fabs(ddot(o, along)) > .01) o = any_side(along);
        double off = INFINITY, mesh = INFINITY;
        uint32_t is = CORD_AIR;
        for (uint32_t q = 0; q < l->across; q++) {
            const CordTouch *t = &AT(s.touch, AT(s.first, i) + q);
            for (uint32_t j = 0; j < t->n; j++) if (SPOT(t->p, j).off - l->r < mesh) { mesh = SPOT(t->p, j).off - l->r; is = AT(w.all, SPOT(t->p, j).piece).thing; }
            for (uint32_t j = 0; j < AT(s.many, AT(s.first, i) + q); j++) { const CordPair *p = &AT(s.pairs, (size_t)(AT(s.first, i) + q) * CORD_PAIRS + j); off = least(off, p->d - l->r - AT(s.lay, AT(s.of, p->b)).r); }
        }
        const bool touches = mesh < .12 * l->r;
        if (!touches) is = off < .12 * l->r ? CORD_CORD : CORD_AIR;
        PUSH(out_, to->at, s.at.p[i]); PUSH(out_, to->out, narrow(o)); PUSH(out_, to->side, narrow(dcross(o, along))); PUSH(out_, to->along, s.arc.p[i]);
        PUSH(out_, to->press, AT(press, i)); PUSH(out_, to->off, least(off, mesh)); PUSH(out_, to->on, is);
    }
    #undef ALONG
done:;
    CordWrongs said = {0};
    for (size_t i = 0; i < wrong->n; i++) PUSH(out_, said, wrong->p[i]);
    *wrong = said;
    mem_close(m);
    return why;
}
