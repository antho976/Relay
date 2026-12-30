// Which shapes there are to begin from, and the steps one is laid down in.
#include "start/start.h"

const StartKind *start_nth(size_t i) {
    for (size_t k = 0; start_LIVE[k]; k++) if (!i--) return start_LIVE[k];
    for (size_t k = 0; start_MADE[k]; k++) if (!i--) return start_MADE[k];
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
    for (size_t i = 0; i < START_FORMS && k->forms[i]; i++) if (recipe_is(name, k->forms[i])) return i;
    return START_FORMS;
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

double start_fine(double size, double narrow) { return within(narrow * 0.42, size / 420., size / 130.); }
static StartWork work_of(Mem *m, const StartAsk *a) {
    return (StartWork){.m = m, .ask = a, .form = a->kind->forms[0] ? a->kind->forms[a->form] : "", .on = xf_none(), .by = 1., .narrow = 1e9};
}
bool start_made(Mem *m, const StartAsk *a, StartWork *w) {
    *w = work_of(m, a);
    a->kind->make(w);
    if (w->why) return false;
    if (!w->steps.n) return true;
    size_t cap = 0;
    ROp *op = mem_grow(m, NULL, &cap, 1, sizeof *op);
    RSolid *solid = mem_grow(m, NULL, (cap = 0, &cap), 1, sizeof *solid);
    *op = (ROp){.is = OP_CLAY, .clay = {.unit = 1., .fine = -start_fine(start_long(a->kind, a->form), w->narrow), .steps = w->steps}};
    *solid = (RSolid){.is = SOLID_MODEL, .model = op};
    w->shape = (RShape){.is = SHAPE_SOLID, .solid = solid};
    return true;
}

// ---- places
static D3 wide_at(const Xf *x, D3 p) { D3 o; for (int r = 0; r < 3; r++) o.c[r] = x->m[r][0] * p.c[0] + x->m[r][1] * p.c[1] + x->m[r][2] * p.c[2] + x->m[r][3]; return o; }
static D3 long1(D3 a) { const double l = dlen(a); return l > 1e-12 ? dmul(a, 1. / l) : d3(0., 0., 1.); }
/// A way as it is once it lies so: one long.
static D3 way_at(const Xf *x, D3 v) { D3 o; for (int r = 0; r < 3; r++) o.c[r] = x->m[r][0] * v.c[0] + x->m[r][1] * v.c[1] + x->m[r][2] * v.c[2]; return long1(o); }
static D3 over(D3 p) { p.c[0] = -p.c[0]; return p; }
static const char *sided(Mem *m, const char *name, const char *side) {
    const size_t n = strlen(name), k = strlen(side);
    size_t cap = 0;
    char *o = mem_grow(m, NULL, &cap, n + k + 1, 1);
    memcpy(o, name, n);
    memcpy(o + n, side, k + 1);
    return o;
}
void start_spot(StartWork *w, const char *name, D3 at, D3 out, D3 front, double r, bool both) {
    if (w->quiet) return;
    StartSpot o = {.name = both ? sided(w->m, name, "_l") : name, .at = wide_at(&w->on, at), .out = way_at(&w->on, out), .front = way_at(&w->on, front), .r = r * w->by};
    PUSH(w->m, w->spots, o);
    if (!both) return;
    o.name = sided(w->m, name, "_r"); o.at = over(o.at); o.out = over(o.out); o.front = over(o.front);
    PUSH(w->m, w->spots, o);
}
const StartSpot *start_place(const StartSpots *s, const char *name) { for (size_t i = 0; i < s->n; i++) if (!strcmp(s->p[i].name, name)) return &s->p[i]; return NULL; }

// ---- steps
static void put(StartWork *w, RClayStep o, bool both) {
    PUSH(w->m, w->steps, o);
    if (!both) return;
    D3s *lists[] = {&o.at, &o.more, &o.ways};
    for (size_t k = 0; k < 3; k++) { D3s l = {0}; for (size_t i = 0; i < lists[k]->n; i++) PUSH(w->m, l, over(lists[k]->p[i])); *lists[k] = l; }
    // A turned section turns the other way.
    if (o.is == CLAY_IS_LIMB) { D3s l = {0}; for (size_t i = 0; i < o.by.n; i++) PUSH(w->m, l, d3(o.by.p[i].c[0], o.by.p[i].c[1], -o.by.p[i].c[2])); o.by = l; }
    PUSH(w->m, w->steps, o);
}
static RRealOpt joined(const StartWork *w, double join) { return join < 0. ? (RRealOpt){0} : (RRealOpt){true, join * w->by}; }
static void three_ways(StartWork *w, RClayStep *o, D3 x, D3 y, D3 z) { PUSH(w->m, o->ways, way_at(&w->on, x)); PUSH(w->m, o->ways, way_at(&w->on, y)); PUSH(w->m, o->ways, way_at(&w->on, z)); }
void start_limb(StartWork *w, const StartRow *rows, size_t n, D3 up, double join, bool both) {
    RClayStep o = {.is = CLAY_IS_LIMB, .join = joined(w, join)};
    for (size_t i = 0; i < n; i++) {
        const double *q = rows[i], r = q[3], r2 = q[4] > 0. ? q[4] : r;
        PUSH(w->m, o.at, wide_at(&w->on, d3(q[0], q[1], q[2])));
        PUSH(w->m, o.by, d3(r * w->by, r2 * w->by, 0.));
        w->narrow = least(w->narrow, least(r, r2) * w->by);
    }
    three_ways(w, &o, d3(1., 0., 0.), d3(0., 1., 0.), up);
    put(w, o, both);
}
void start_ball(StartWork *w, D3 at, D3 r, D3 turned, double join, bool both) {
    RClayStep o = {.is = CLAY_IS_BALL, .join = joined(w, join)};
    const Xf t = xf_at((D3){0}, turned);
    PUSH(w->m, o.at, wide_at(&w->on, at));
    PUSH(w->m, o.by, dmul(r, w->by));
    three_ways(w, &o, way_at(&t, d3(1., 0., 0.)), way_at(&t, d3(0., 1., 0.)), way_at(&t, d3(0., 0., 1.)));
    w->narrow = least(w->narrow, least(r.c[0], least(r.c[1], r.c[2])) * w->by);
    put(w, o, both);
}
void start_flap(StartWork *w, const D3 *rim, size_t n, const D3 *in, size_t more, double thick, double join, bool both) {
    RClayStep o = {.is = CLAY_IS_FLAP, .thick = thick * w->by, .join = joined(w, join)};
    D3 out = {0}, x;
    for (size_t i = 0; i < n; i++) PUSH(w->m, o.at, wide_at(&w->on, rim[i]));
    for (size_t i = 0; i < more; i++) PUSH(w->m, o.more, wide_at(&w->on, in[i]));
    for (size_t i = 0; i < n; i++) out = dadd(out, dcross(dsub(o.at.p[i], o.at.p[0]), dsub(o.at.p[(i + 1) % n], o.at.p[0])));
    out = long1(out);
    x = long1(dcross(fabs(out.c[2]) < 0.9 ? d3(0., 0., 1.) : d3(0., 1., 0.), out));
    PUSH(w->m, o.ways, x); PUSH(w->m, o.ways, dcross(out, x)); PUSH(w->m, o.ways, out);
    w->narrow = least(w->narrow, thick * 0.5 * w->by);
    put(w, o, both);
}
static RClayStep *last(StartWork *w, bool both, size_t i) { return &AT(w->steps, w->steps.n - (both ? 2 : 1) + i); }
void start_cuts(StartWork *w, bool both) { for (size_t i = 0; i < (both ? 2 : 1); i++) last(w, both, i)->how = 1; }
void start_named(StartWork *w, const char *mark, bool both) { for (size_t i = 0; i < (both ? 2 : 1); i++) last(w, both, i)->mark = recipe_words(mark); }
static void on_skin(StartWork *w, RClayIs is, double wide_, double high, const D3 *at, size_t n, bool both) {
    RClayStep o = {.is = is, .taper = is == CLAY_IS_SWELL ? 0.35 : 0.5, .n = 1, .wide = {true, {{wide_ * w->by, wide_ * w->by}}}, .high = {true, {{high * w->by, high * w->by}}}};
    for (size_t i = 0; i < n; i++) PUSH(w->m, o.at, wide_at(&w->on, at[i]));
    w->narrow = least(w->narrow, wide_ * w->by * (is == CLAY_IS_SWELL ? 0.3 : 1.));
    put(w, o, both);
}
void start_swell(StartWork *w, double wide_, double high, const D3 *at, size_t n, bool both) { on_skin(w, CLAY_IS_SWELL, wide_, high, at, n, both); }
void start_line(StartWork *w, double wide_, double high, const D3 *at, size_t n, bool both) { on_skin(w, CLAY_IS_DRAW, wide_, high, at, n, both); }
void start_soften(StartWork *w, D3 at, double r, double by, bool both) {
    RClayStep o = {.is = CLAY_IS_SOFTEN};
    const D3 p = wide_at(&w->on, at);
    PUSH(w->m, o.at, p); PUSH(w->m, o.by, d3(r * w->by, by * w->by, 0.));
    if (both) { PUSH(w->m, o.at, over(p)); PUSH(w->m, o.by, d3(r * w->by, by * w->by, 0.)); }
    put(w, o, false);
}

// ---- one in another
Xf start_way(D3 at, D3 out, D3 front, double by) {
    const D3 z = long1(out);
    D3 f = dsub(front, dmul(z, ddot(front, z)));
    // Straight at who looks its front is below, straight up or down it is where it was.
    if (!(dlen(f) > 1e-3)) { f = fabs(z.c[2]) < 0.9 ? d3(0., 0., -1.) : d3(0., -1., 0.); f = dsub(f, dmul(z, ddot(f, z))); }
    const D3 y = dmul(long1(f), -1.), x = dcross(y, z);
    Xf o = xf_none();
    for (int r = 0; r < 3; r++) { o.m[r][0] = x.c[r] * by; o.m[r][1] = y.c[r] * by; o.m[r][2] = z.c[r] * by; o.m[r][3] = at.c[r]; }
    return o;
}
void start_other(StartWork *w, const StartAsk *a, D3 at, D3 out, D3 front, double by, const char *named, bool both) {
    StartWork in = work_of(w->m, a);
    const Xf lies = start_way(at, out, front, by);
    in.on = xf_after(&w->on, &lies); in.by = w->by * by; in.quiet = w->quiet;
    a->kind->make(&in);
    if (in.why) { w->why = in.why; return; }
    if (!in.steps.n) { w->why = "a start of clay is given a part that is none"; return; }
    w->narrow = least(w->narrow, in.narrow);
    for (size_t i = 0; i < in.steps.n; i++) put(w, in.steps.p[i], both);
    for (size_t i = 0; i < in.spots.n; i++) {
        StartSpot o = in.spots.p[i];
        if (!strcmp(o.name, a->kind->root ? a->kind->root : "")) continue;
        const char *name = named ? sided(w->m, sided(w->m, named, "_"), o.name) : o.name;
        o.name = both ? sided(w->m, name, "_l") : name;
        PUSH(w->m, w->spots, o);
        if (!both) continue;
        o.name = sided(w->m, name, "_r"); o.at = over(o.at); o.out = over(o.out); o.front = over(o.front);
        PUSH(w->m, w->spots, o);
    }
}

// ---- larger
static D3s larger(Mem *m, const D3s *l, double by) { D3s o = {0}; for (size_t i = 0; i < l->n; i++) PUSH(m, o, dmul(l->p[i], by)); return o; }
RClay start_scaled(Mem *m, const RClay *c, double by) {
    RClay o = *c;
    o.steps = (RClaySteps){0};
    o.fine *= by;
    for (size_t i = 0; i < c->steps.n; i++) {
        RClayStep s = c->steps.p[i];
        s.at = larger(m, &s.at, by); s.more = larger(m, &s.more, by);
        D3s l = {0};
        for (size_t k = 0; k < s.by.n; k++) { const D3 r = s.by.p[k]; PUSH(m, l, d3(r.c[0] * by, r.c[1] * by, s.is == CLAY_IS_LIMB ? r.c[2] : r.c[2] * by)); }
        s.by = l;
        s.join.v *= by; s.thick *= by; s.reach *= by; s.deep *= by;
        for (int k = 0; k < 2; k++) { s.wide.v.c[k] *= by; s.high.v.c[k] *= by; s.long_.v.c[k] *= by; }
        PUSH(m, o.steps, s);
    }
    return o;
}
