// Which shapes there are to begin from, and the steps one is laid down in.
#include "start/start.h"

const StartKind *start_nth(size_t i) {
    for (size_t k = 0; start_LIVE[k]; k++) if (!i--) return start_LIVE[k];
    return NULL;
}
const StartKind *start_kind(Text name) {
    const StartKind *k;
    for (size_t i = 0; (k = start_nth(i)); i++) {
        if (recipe_is(name, k->name)) return k;
        for (size_t j = 0; j < sizeof k->also / sizeof *k->also && k->also[j]; j++) if (recipe_is(name, k->also[j])) return k;
    }
    return NULL;
}
size_t start_form(const StartKind *k, Text name) {
    for (size_t i = 0; i < START_FORMS && k->forms[i]; i++) for (const char *p = k->forms[i]; p; p = strchr(p, '|')) {
        p += *p == '|';
        const size_t n = strcspn(p, "|");
        if (n == name.n && !memcmp(p, name.p, n)) return i;
    }
    return START_FORMS;
}
const StartKind *start_kind_of(Text name, size_t *form) {
    const StartKind *k = start_kind(name);
    *form = START_FORMS;
    for (size_t i = 0; !k && (k = start_nth(i)); i++) if (!k->said || (*form = start_form(k, name)) == START_FORMS) k = NULL;
    return k;
}
/// A number by form: one that is 0 is as the first has it.
static double by_form(const double *p, size_t form) { return form < START_FORMS && p[form] != 0. ? p[form] : p[0]; }
double start_slid(const StartSlider *s, size_t form) { const double x = by_form(s->usual, form); return x == START_NONE ? 0. : x; }
double start_long(const StartKind *k, size_t form) { return by_form(k->size, form); }
void start_usual(StartAsk *a) { for (size_t i = 0; i < START_SLIDERS; i++) a->set[i] = a->kind->sliders[i].name ? start_slid(&a->kind->sliders[i], a->form) : 0.; }
double start_set(const StartWork *w, const char *slider) {
    for (size_t i = 0; i < START_SLIDERS && w->ask->kind->sliders[i].name; i++) if (!strcmp(w->ask->kind->sliders[i].name, slider)) return w->ask->set[i];
    give_up("a start asks for a slider it has not");
}
bool start_is(const StartWork *w, const char *form) { return !strcmp(w->form, form); }

enum { DOME = 5 };                                          // rings of a round end
double start_fine(double size, double skin, double narrow) { return within(narrow * 0.42, within(sqrt(skin / 130000.), size / 1400., size / 420.), size / 130.); }
/// About how much skin its steps have, those under one another too.
static double skin_of(const RClaySteps *s) {
    const double pi = 3.141592653589793; double sum = 0.;
    for (size_t i = 0; i < s->n; i++) {
        const RClayStep *o = &s->p[i];
        if (o->how == 1) continue;
        if (o->is == CLAY_IS_BALL) sum += 4. * pi * pow(o->by.p[0].c[0] * o->by.p[0].c[1] * o->by.p[0].c[2], 2. / 3.);
        if (o->is == CLAY_IS_LIMB) for (size_t k = 0; k + 1 < o->at.n; k++) sum += pi * (o->by.p[k].c[0] + o->by.p[k].c[1]) * dlen(dsub(o->at.p[k + 1], o->at.p[k]));
        if (o->is == CLAY_IS_FLAP) { D3 a = {0}; for (size_t k = 1; k + 1 < o->at.n; k++) a = dadd(a, dcross(dsub(o->at.p[k], o->at.p[0]), dsub(o->at.p[k + 1], o->at.p[0]))); sum += dlen(a); }
        for (size_t k = 0; k < o->of.n; k++) if (o->of.p[k].is == SHAPE_LOFT) for (size_t j = 0; j + 1 < o->of.p[k].loft.loops.n; j++) {
            const D3s *a = &o->of.p[k].loft.loops.p[j], *b = &o->of.p[k].loft.loops.p[j + 1]; const size_t half = a->n / 2;
            sum += pi * .5 * (dlen(dsub(a->p[0], a->p[half])) + dlen(dsub(a->p[half / 2], a->p[half + half / 2]))) * .5 * (dlen(dsub(a->p[0], b->p[0])) + dlen(dsub(a->p[half], b->p[half])));
        }
    }
    return sum;
}
static StartWork work_of(Mem *m, const StartAsk *a) {
    const char *form = a->kind->forms[0] ? a->kind->forms[a->form] : "";
    if (strchr(form, '|')) { const Text one = {form, strcspn(form, "|")}; size_t cap = 0; char *p = mem_grow(m, NULL, &cap, one.n + 1, 1); memcpy(p, one.p, one.n); p[one.n] = 0; form = p; }
    return (StartWork){.m = m, .ask = a, .form = form, .narrow = 1e9};
}
/// How long the longest side is of the box round where its steps are.
static double extent(const RClaySteps *s) {
    D3 lo = d3(1e9, 1e9, 1e9), hi = d3(-1e9, -1e9, -1e9);
    #define HOLD(p) do { const D3 q_ = (p); for (int c = 0; c < 3; c++) { lo.c[c] = least(lo.c[c], q_.c[c]); hi.c[c] = most(hi.c[c], q_.c[c]); } } while (0)
    for (size_t i = 0; i < s->n; i++) {
        const RClayStep *o = &s->p[i];
        for (size_t k = 0; k < o->at.n; k++) { const double r = k < o->by.n && o->is != CLAY_IS_SOFTEN ? o->by.p[k].c[0] : 0.; HOLD(dadd(o->at.p[k], d3(r, r, r))); HOLD(dsub(o->at.p[k], d3(r, r, r))); }
        for (size_t k = 0; k < o->of.n; k++) if (o->of.p[k].is == SHAPE_LOFT) for (size_t j = 0; j < o->of.p[k].loft.loops.n; j++) for (size_t e = 0; e < o->of.p[k].loft.loops.p[j].n; e++) HOLD(o->of.p[k].loft.loops.p[j].p[e]);
    }
    #undef HOLD
    const D3 d = dsub(hi, lo);
    return most(d.c[0], most(d.c[1], d.c[2]));
}
/// What is thinner than the points of the skin stand apart would come out in holes and crumbs: made as thick as it has to be.
static void sturdy(RClayStep *o, double fine) {
    if (o->how == 1) return;
    if (o->is == CLAY_IS_FLAP) o->thick = most(o->thick, 4.2 * fine);
    if (o->is == CLAY_IS_LIMB) for (size_t i = 0; i < o->by.n; i++) for (int k = 0; k < 2; k++) o->by.p[i].c[k] = most(o->by.p[i].c[k], 1.7 * fine);
    if (o->is == CLAY_IS_BALL) for (int k = 0; k < 3; k++) o->by.p[0].c[k] = most(o->by.p[0].c[k], 1.5 * fine);
    for (size_t i = 0; i < o->of.n; i++) if (o->of.p[i].is == SHAPE_LOFT) for (size_t j = DOME; j + DOME < o->of.p[i].loft.loops.n; j++) {
        D3s *l = &o->of.p[i].loft.loops.p[j]; D3 mid = {0}; double r = 1e9;
        for (size_t k = 0; k < l->n; k++) mid = dadd(mid, dmul(l->p[k], 1. / (double)l->n));
        for (size_t k = 0; k < l->n; k++) r = least(r, dlen(dsub(l->p[k], mid)));
        for (size_t k = 0; k < l->n && r > 0. && r < 1.3 * fine; k++) l->p[k] = dadd(mid, dmul(dsub(l->p[k], mid), 1.3 * fine / r));
    }
}
static RClayStep lain(Mem *m, const RClayStep *s, const Xf *x, double by, int deep);
bool start_lay(Mem *m, const StartAsk *a, StartWork *w) {
    *w = work_of(m, a);
    a->kind->make(w);
    if (w->why) return false;
    if (!w->steps.n) give_up("a start of clay with no steps");
    for (size_t i = 0; i < w->late.n; i++) PUSH(m, w->steps, w->late.p[i]);
    const double by = w->by > 0. ? w->by : 1.; const Xf large = xf_scale(d3(by, by, by));
    for (size_t i = 0; i < w->steps.n; i++) w->steps.p[i] = lain(m, &w->steps.p[i], &large, by, 0);
    for (size_t i = 0; i < w->spots.n; i++) { w->spots.p[i].at = dmul(w->spots.p[i].at, by); w->spots.p[i].r *= by; }
    w->narrow *= by; w->size *= by;
    const double fine = start_fine(extent(&w->steps), skin_of(&w->steps), w->narrow);
    for (size_t i = 0; i < w->steps.n; i++) sturdy(&w->steps.p[i], fine);
    size_t cap = 0;
    ROp *op = mem_grow(m, NULL, &cap, 1, sizeof *op);
    RSolid *solid = mem_grow(m, NULL, (cap = 0, &cap), 1, sizeof *solid);
    *op = (ROp){.is = OP_CLAY, .clay = {.unit = 1., .fine = -fine, .steps = w->steps}};
    *solid = (RSolid){.is = SOLID_MODEL, .model = op};
    w->shape = (RShape){.is = SHAPE_SOLID, .solid = solid};
    return true;
}

// ---- places
D3 start_at(const Xf *x, D3 p) { D3 o; for (int r = 0; r < 3; r++) o.c[r] = x->m[r][0] * p.c[0] + x->m[r][1] * p.c[1] + x->m[r][2] * p.c[2] + x->m[r][3]; return o; }
static D3 long1(D3 a) { const double l = dlen(a); return l > 1e-12 ? dmul(a, 1. / l) : d3(0., 0., 1.); }
/// A way as it is once it lies so: one long.
D3 start_turned(const Xf *x, D3 v) { D3 o; for (int r = 0; r < 3; r++) o.c[r] = x->m[r][0] * v.c[0] + x->m[r][1] * v.c[1] + x->m[r][2] * v.c[2]; return long1(o); }
static D3 over(D3 p) { p.c[0] = -p.c[0]; return p; }
/// Two words, one after the other.
static const char *sided(Mem *m, const char *side, const char *name) {
    const size_t k = strlen(name), n = strlen(side);
    size_t cap = 0;
    char *o = mem_grow(m, NULL, &cap, n + k + 1, 1);
    memcpy(o, side, n);
    memcpy(o + n, name, k + 1);
    return o;
}
void start_spot(StartWork *w, const char *name, D3 at, D3 out, D3 front, double r, bool both) {
    StartSpot o = {.name = both ? sided(w->m, "left ", name) : name, .at = at, .out = long1(out), .front = long1(front), .r = r};
    PUSH(w->m, w->spots, o);
    if (!both) return;
    o.name = sided(w->m, "right ", name); o.at = over(o.at); o.out = over(o.out); o.front = over(o.front);
    PUSH(w->m, w->spots, o);
}
const StartSpot *start_place(const StartSpots *s, const char *name) { for (size_t i = 0; i < s->n; i++) if (!strcmp(s->p[i].name, name)) return &s->p[i]; return NULL; }

// ---- steps
static RShape shape_lain(Mem *m, const RShape *s, const Xf *x, int deep);
static void put(StartWork *w, RClayStep o, bool both) {
    RClaySteps *to = o.is == CLAY_IS_SWELL || o.is == CLAY_IS_DRAW || o.is == CLAY_IS_SOFTEN ? &w->late : &w->steps;
    PUSH(w->m, *to, o);
    if (!both) return;
    D3s *lists[] = {&o.at, &o.more, &o.ways};
    for (size_t k = 0; k < 3; k++) { D3s l = {0}; for (size_t i = 0; i < lists[k]->n; i++) PUSH(w->m, l, over(lists[k]->p[i])); *lists[k] = l; }
    // A turned section turns the other way.
    if (o.is == CLAY_IS_LIMB) { D3s l = {0}; for (size_t i = 0; i < o.by.n; i++) PUSH(w->m, l, d3(o.by.p[i].c[0], o.by.p[i].c[1], -o.by.p[i].c[2])); o.by = l; }
    RShapes of = {0}; const Xf mirror = xf_scale(d3(-1., 1., 1.));
    for (size_t i = 0; i < o.of.n; i++) PUSH(w->m, of, shape_lain(w->m, &o.of.p[i], &mirror, 0));
    o.of = of;
    PUSH(w->m, *to, o);
}
static RRealOpt joined(double join) { return join < 0. ? (RRealOpt){0} : (RRealOpt){true, join}; }
static void three_ways(StartWork *w, RClayStep *o, D3 x, D3 y, D3 z) { PUSH(w->m, o->ways, long1(x)); PUSH(w->m, o->ways, long1(y)); PUSH(w->m, o->ways, long1(z)); }
/// A smooth way from the second of four numbers to the third.
static double bent(double a, double b, double c, double d, double t) { return b + .5 * t * (c - a + t * (2. * a - 5. * b + 4. * c - d + t * (3. * (b - c) + d - a))); }
/// Each `step`th row, and the last, as a bar with rounds.
static RClayStep barred(StartWork *w, const StartRow *rows, size_t n, size_t step, D3 up, double join) {
    RClayStep o = {.is = CLAY_IS_LIMB, .join = joined(join)};
    for (size_t i = 0; i < n; i += i + step < n || i + 1 == n ? step : n - 1 - i) {
        const double *q = rows[i], r = q[3], r2 = q[4] > 0. ? q[4] : r;
        PUSH(w->m, o.at, d3(q[0], q[1], q[2]));
        PUSH(w->m, o.by, d3(r, r2, 0.));
        w->narrow = least(w->narrow, least(r, r2));
    }
    three_ways(w, &o, d3(1., 0., 0.), d3(0., 1., 0.), up);
    return o;
}
static double lerp1(double a, double b, double t) { return a + (b - a) * t; }
/// The rings of a tube through its rows, a dome at both ends. `level`: 0 each lies across the way there, 1 all of them across the straight way from the first
/// row to the last. False: two of them cross, and its skin would run through itself.
static bool rings(Mem *m, const StartRow *q, size_t many, D3 up, double square, double level, int round, RShapeLoft *out) {
    const double p = 2. / most(1. - square * .8, .1), quarter = 1.5707963267948966; D3 was = {0}, before_ = {0}; bool had = false, good = true;
    #define AT_(i) d3(q[i][0], q[i][1], q[i][2])
    const D3 straight = long1(dsub(AT_(many - 1), AT_(0)));
    *out = (RShapeLoft){.cap = {{true, true}}};
    for (size_t i = 0; i < many + 2 * DOME; i++) {
        const size_t on = i < DOME ? 0 : i - DOME < many ? i - DOME : many - 1; const double *o = q[on];
        const D3 own = long1(dsub(AT_(on + 1 < many ? on + 1 : on), AT_(on ? on - 1 : 0))), t = long1(dadd(dmul(own, 1. - level), dmul(straight, level)));
        D3 y = dsub(up, dmul(t, ddot(up, t)));
        // Where it goes along `up` or past it, each ring lies as the one before did.
        if (dlen(y) < .5) y = had ? dsub(was, dmul(t, ddot(was, t))) : dlen(y) > .1 ? y : dcross(t, fabs(t.c[2]) < .9 ? d3(0., 0., 1.) : d3(1., 0., 0.));
        y = long1(y);
        if (had && ddot(y, was) < 0.) y = dmul(y, -1.);
        const D3 x = dcross(y, t);
        // The dome goes on as a ball would that gets narrower as fast as the bar does there; off a bar that does not, a flat one.
        const double *before = q[on ? on - 1 : 1], *after = q[on ? on : 0], gone = most(dlen(dsub(d3(before[0], before[1], before[2]), d3(after[0], after[1], after[2]))), 1e-9);
        const double s = i < DOME ? (double)(DOME - i) / ((double)DOME + .35) : i >= DOME + many ? (double)(i - DOME - many + 1) / ((double)DOME + .35) : 0.;
        const double first = atan(within((before[3] - after[3]) / gone, 0., 4.)), a = first + (quarter - first) * s, k = cos(a) / cos(first), far = least(o[3], o[4]) * (sin(a) - sin(first)) / cos(first) * lerp1(.66, 1., least(first / .7, 1.)) * (i < DOME ? -1. : 1.);
        D3s ring = {0};
        for (int j = 0; j < round; j++) {
            const double g = 6.283185307179586 * j / (double)round, c = cos(g), d = sin(g), l = pow(pow(fabs(c), p) + pow(fabs(d), p), -1. / p);
            PUSH(m, ring, dadd(dadd(dadd(AT_(on), dmul(t, far)), dmul(x, c * l * o[3] * k)), dmul(y, d * l * o[4] * k)));
            if (had) good &= ddot(dsub(AT(ring, ring.n - 1), AT(AT(out->loops, out->loops.n - 1), (size_t)j)), dadd(t, before_)) > 0.;
        }
        PUSH(m, out->loops, ring);
        was = y; before_ = t; had = true;
    }
    #undef AT_
    return good;
}
/// One skin through rings: a bar as thick as it is long has a fold at each of its rounds, this has none.
void start_tube(StartWork *w, const StartRow *rows, size_t n, D3 up, double square, bool flat, double join, bool both) {
    StartRow *q = NULL; size_t cap = 0, many = 0; const int round = flat ? 72 : 44, span = flat ? 7 : 4;       // a trunk is seen whole, a limb among others
    q = mem_grow(w->m, q, &cap, n * (size_t)span + 1, sizeof *q);
    #define OF(j) (rows[j][k] > 0. || k != 4 ? rows[j][k] : rows[j][3])
    for (size_t i = 0; i + 1 < n; i++) for (int e = 0; e < span; e++, many++) for (int k = 0; k < 5; k++) {
        const double x = bent(OF(i ? i - 1 : 0), OF(i), OF(i + 1), OF(i + 2 < n ? i + 2 : n - 1), (double)e / (double)span);
        q[many][k] = k < 3 ? x : most(x, .6 * least(OF(i), OF(i + 1)));
    }
    for (int k = 0; k < 5; k++) q[many][k] = OF(n - 1);
    #undef OF
    many++;
    for (size_t i = 0; i < many; i++) w->narrow = least(w->narrow, least(q[i][3], q[i][4]));
    // What is too thick for the bend it makes has its rings laid flatter, until none crosses the next.
    RClayStep o = {.is = CLAY_IS_MELD, .join = {true, most(join, 0.)}}; RShapeLoft loft = {0}; bool good = false;
    for (int i = flat ? 4 : 0; i < 5 && !good; i++) good = rings(w->m, (const StartRow *)q, many, up, square, (double)i / 4., round, &loft);
    if (good) PUSH(w->m, o.of, ((RShape){.is = SHAPE_LOFT, .loft = loft}));
    else o = barred(w, (const StartRow *)q, many, (size_t)span, up, most(join, 0.));
    put(w, o, both);
}
void start_limb(StartWork *w, const StartRow *rows, size_t n, D3 up, double join, bool both) {
    bool stubby = false, folds = false;
    #define AT_(i) d3(rows[i][0], rows[i][1], rows[i][2])
    for (size_t i = 0; i + 1 < n; i++) {
        const D3 way = dsub(AT_(i + 1), AT_(i));
        stubby |= n > 2 && .8 * dlen(way) < most(rows[i][3], rows[i][4]);
        if (i + 2 < n) folds |= ddot(long1(way), long1(dsub(AT_(i + 2), AT_(i + 1)))) < .75;
    }
    #undef AT_
    if (stubby && !folds) { start_tube(w, rows, n, up, 0., false, join < 0. ? most(rows[0][3], rows[0][4]) * .5 : join, both); return; }
    put(w, barred(w, rows, n, 1, up, join), both);
}
void start_ball(StartWork *w, D3 at, D3 r, D3 turned, double join, bool both) {
    RClayStep o = {.is = CLAY_IS_BALL, .join = joined(join)};
    const Xf t = xf_at((D3){0}, turned);
    PUSH(w->m, o.at, at);
    PUSH(w->m, o.by, r);
    three_ways(w, &o, start_turned(&t, d3(1., 0., 0.)), start_turned(&t, d3(0., 1., 0.)), start_turned(&t, d3(0., 0., 1.)));
    w->narrow = least(w->narrow, least(r.c[0], least(r.c[1], r.c[2])));
    put(w, o, both);
}
void start_flap(StartWork *w, const D3 *rim, size_t n, const D3 *in, size_t more, double thick, double join, bool both) {
    RClayStep o = {.is = CLAY_IS_FLAP, .thick = thick, .join = joined(join)};
    D3 out = {0}, x;
    for (size_t i = 0; i < n; i++) PUSH(w->m, o.at, rim[i]);
    for (size_t i = 0; i < more; i++) PUSH(w->m, o.more, in[i]);
    for (size_t i = 0; i < n; i++) out = dadd(out, dcross(dsub(o.at.p[i], o.at.p[0]), dsub(o.at.p[(i + 1) % n], o.at.p[0])));
    out = long1(out);
    x = long1(dcross(fabs(out.c[2]) < 0.9 ? d3(0., 0., 1.) : d3(0., 1., 0.), out));
    PUSH(w->m, o.ways, x); PUSH(w->m, o.ways, dcross(out, x)); PUSH(w->m, o.ways, out);
    w->narrow = least(w->narrow, thick * 0.5);
    put(w, o, both);
}
static RClayStep *last(StartWork *w, bool both, size_t i) { return &AT(w->steps, w->steps.n - (both ? 2 : 1) + i); }
void start_cuts(StartWork *w, bool both) { for (size_t i = 0; i < (both ? 2 : 1); i++) last(w, both, i)->how = 1; }
void start_named(StartWork *w, const char *mark, bool both) { for (size_t i = 0; i < (both ? 2 : 1); i++) last(w, both, i)->mark = recipe_words(mark); }
static void on_skin(StartWork *w, RClayIs is, double wide_, double high, const D3 *at, size_t n, bool both) {
    RClayStep o = {.is = is, .taper = is == CLAY_IS_SWELL ? 0.35 : 0.5, .n = 1, .wide = {true, {{wide_, wide_}}}, .high = {true, {{high, high}}}};
    for (size_t i = 0; i < n; i++) PUSH(w->m, o.at, at[i]);
    w->narrow = least(w->narrow, wide_ * (is == CLAY_IS_SWELL ? 0.3 : 1.));
    put(w, o, both);
}
void start_swell(StartWork *w, double wide_, double high, const D3 *at, size_t n, bool both) { on_skin(w, CLAY_IS_SWELL, wide_, high, at, n, both); }
void start_line(StartWork *w, double wide_, double high, const D3 *at, size_t n, bool both) { on_skin(w, CLAY_IS_DRAW, wide_, high, at, n, both); }
void start_soften(StartWork *w, D3 at, double r, double by, bool both) {
    RClayStep o = {.is = CLAY_IS_SOFTEN};
    PUSH(w->m, o.at, at); PUSH(w->m, o.by, d3(r, by, 0.));
    if (both) { PUSH(w->m, o.at, over(at)); PUSH(w->m, o.by, d3(r, by, 0.)); }
    put(w, o, false);
}

// ---- one in another
Xf start_way(D3 at, D3 out, D3 front, double by) {
    const D3 z = long1(out);
    D3 f = dsub(front, dmul(z, ddot(front, z)));
    // Straight at who looks its front is below, straight up or down it is where it was.
    if (!(dlen(f) > 1e-3 * dlen(front)) || !(dlen(f) > 0.)) { f = fabs(z.c[2]) < 0.9 ? d3(0., 0., -1.) : d3(0., -1., 0.); f = dsub(f, dmul(z, ddot(f, z))); }
    const D3 y = dmul(long1(f), -1.), x = dcross(y, z);
    Xf o = xf_none();
    for (int r = 0; r < 3; r++) { o.m[r][0] = x.c[r] * by; o.m[r][1] = y.c[r] * by; o.m[r][2] = z.c[r] * by; o.m[r][3] = at.c[r]; }
    return o;
}
/// A step once it lies so, `by` as large.
static RClayStep lain(Mem *m, const RClayStep *s, const Xf *x, double by, int deep) {
    RClayStep o = *s;
    o.at = o.by = o.more = o.ways = (D3s){0}; o.of = (RShapes){0};
    for (size_t i = 0; i < s->of.n; i++) PUSH(m, o.of, shape_lain(m, &s->of.p[i], x, deep + 1));
    for (size_t i = 0; i < s->at.n; i++) PUSH(m, o.at, start_at(x, s->at.p[i]));
    for (size_t i = 0; i < s->more.n; i++) PUSH(m, o.more, start_at(x, s->more.p[i]));
    for (size_t i = 0; i < s->ways.n; i++) PUSH(m, o.ways, start_turned(x, s->ways.p[i]));
    for (size_t i = 0; i < s->by.n; i++) { const D3 r = s->by.p[i]; PUSH(m, o.by, d3(r.c[0] * by, r.c[1] * by, s->is == CLAY_IS_LIMB ? r.c[2] : r.c[2] * by)); }
    o.join.v *= by; o.thick *= by; o.reach *= by; o.deep *= by;
    for (int k = 0; k < 2; k++) { o.wide.v.c[k] *= by; o.high.v.c[k] *= by; o.long_.v.c[k] *= by; }
    return o;
}
void start_other(StartWork *w, const StartAsk *a, D3 at, D3 out, D3 front, double by, double join, const char *named, bool both) {
    StartWork in = work_of(w->m, a);
    a->kind->make(&in);
    if (in.why) { w->why = in.why; return; }
    if (in.by > 0.) by *= in.by;
    const StartSpot *root = a->kind->root ? start_place(&in.spots, a->kind->root) : NULL;
    Xf lies = start_way(at, out, front, by);
    if (root) {
        const Xf was = start_way(root->at, dmul(root->out, -1.), root->front, 1.); Xf back = xf_none();
        for (int r = 0; r < 3; r++) { for (int c = 0; c < 3; c++) back.m[r][c] = was.m[c][r]; back.m[r][3] = -(was.m[0][r] * was.m[0][3] + was.m[1][r] * was.m[1][3] + was.m[2][r] * was.m[2][3]); }
        lies = xf_after(&lies, &back);
    }
    w->narrow = least(w->narrow, in.narrow * by);
    for (size_t i = 0; i < in.steps.n; i++) {
        RClayStep o = lain(w->m, &in.steps.p[i], &lies, by, 0);
        if (!i && join >= 0.) o.join = (RRealOpt){true, join};
        put(w, o, both);
    }
    for (size_t i = 0; i < in.late.n; i++) put(w, lain(w->m, &in.late.p[i], &lies, by, 0), both);
    for (size_t i = 0; i < in.spots.n; i++) {
        const StartSpot *p = &in.spots.p[i];
        if (p == root) continue;
        start_spot(w, named && named[0] ? sided(w->m, sided(w->m, named, " "), p->name) : p->name, start_at(&lies, p->at), start_turned(&lies, p->out), start_turned(&lies, p->front), p->r * by, both);
    }
}
double start_smooth(const double (*rows)[2], size_t n, double x) {
    size_t i = 0;
    while (i + 2 < n && x > rows[i + 1][0]) i++;
    // Through each point as steep as the way from the one before it to the one after.
    const double w = rows[i + 1][0] - rows[i][0], t = within((x - rows[i][0]) / w, 0., 1.), a = rows[i][1], b = rows[i + 1][1], end = (b - a) / w;
    const double from = i ? (b - rows[i - 1][1]) / (rows[i + 1][0] - rows[i - 1][0]) : end, to = i + 2 < n ? (rows[i + 2][1] - a) / (rows[i + 2][0] - rows[i][0]) : end;
    return a + t * (from * w + t * (3. * (b - a) - (2. * from + to) * w + t * (2. * (a - b) + (from + to) * w)));
}
double start_by(const double (*rows)[2], size_t n, double x) {
    size_t i = 0;
    while (i + 2 < n && x > rows[i + 1][0]) i++;
    return rows[i][1] + (rows[i + 1][1] - rows[i][1]) * within((x - rows[i][0]) / (rows[i + 1][0] - rows[i][0]), 0., 1.);
}

// ---- larger
static RClay scaled(Mem *m, const RClay *c, double by, int deep) {
    RClay o = *c; const Xf large = xf_scale(d3(by, by, by));
    o.steps = (RClaySteps){0};
    o.fine *= by;
    for (size_t i = 0; i < c->steps.n; i++) PUSH(m, o.steps, lain(m, &c->steps.p[i], &large, by, deep));
    return o;
}
/// What goes by fields and boxes of its own cannot be made larger step by step.
static const RClay *steps_alone(const RShape *s) {
    if (s->is != SHAPE_SOLID || s->solid->is != SOLID_MODEL || s->solid->model->is != OP_CLAY) return NULL;
    const RClay *c = &s->solid->model->clay;
    for (size_t i = 0; i < c->steps.n; i++) { const RClayStep *q = &c->steps.p[i]; if (q->where.n || q->is == CLAY_IS_SET || q->within.n) return NULL; }
    return c;
}
static RShape solid_new(Mem *m, RSolid one) { size_t cap = 0; RSolid *p = mem_grow(m, NULL, &cap, 1, sizeof *p); *p = one; return (RShape){.is = SHAPE_SOLID, .solid = p}; }
static Xf alone(double by, const Xf *x) { Xf o = *x; for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) o.m[r][c] /= by; return o; }
static RShape shape_lain(Mem *m, const RShape *s, const Xf *x, int deep) {
    const double by = cbrt(fabs(xf_size(x))); const RClay *c = steps_alone(s); const Xf turn = alone(by, x), large = xf_scale(d3(by, by, by));
    if (s->is == SHAPE_LOFT) {
        RShape o = *s;
        o.loft.loops = (RD3sList){0};
        for (size_t i = 0; i < s->loft.loops.n; i++) { D3s l = {0}; for (size_t k = 0; k < s->loft.loops.p[i].n; k++) PUSH(m, l, start_at(x, s->loft.loops.p[i].p[xf_size(x) < 0. ? s->loft.loops.p[i].n - 1 - k : k])); PUSH(m, o.loft.loops, l); }
        return o;
    }
    if (deep < 24 && s->is == SHAPE_SOLID && s->solid->is == SOLID_MOVED && by != 1.) {
        // Larger inside, and then as it lay.
        const RShape in = shape_lain(m, &s->solid->moved.of, &large, deep + 1); Xf xf = s->solid->moved.xf;
        for (int r = 0; r < 3; r++) xf.m[r][3] *= by;
        return solid_new(m, (RSolid){.is = SOLID_MOVED, .moved = {in, xf_after(&turn, &xf)}});
    }
    RShape o = *s; Xf rest = *x;
    if (deep < 24 && c && by != 1.) {
        size_t cap = 0; ROp *op = mem_grow(m, NULL, &cap, 1, sizeof *op);
        *op = (ROp){.is = OP_CLAY, .clay = scaled(m, c, by, deep + 1)};
        o = solid_new(m, (RSolid){.is = SOLID_MODEL, .model = op});
        rest = turn;
    }
    const Xf none = xf_none();
    return recipe_same(recipe_way_Xf(), &rest, &none) ? o : solid_new(m, (RSolid){.is = SOLID_MOVED, .moved = {o, rest}});
}
RClay start_scaled(Mem *m, const RClay *c, double by) { return scaled(m, c, by, 0); }
RShape start_larger(Mem *m, const RShape *s, double by) { const Xf large = xf_scale(d3(by, by, by)); return by == 1. ? *s : shape_lain(m, s, &large, 0); }
