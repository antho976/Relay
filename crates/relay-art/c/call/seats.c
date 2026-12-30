// Places by name on a solid of any kind: "mouth", "left hinge". Whoever makes a solid says where they are on it (call_seated); here they are found again
// in what became of it. No place is in the recipe: a solid's step is one thing in one spot for as long as the recipe runs, and it is that spot they hang on.
#include "call/in.h"

typedef struct CallSeated { const RSolid *on; CallSeats of; } Seated;
static size_t spot_of(const CallStore *c, const RSolid *on) {
    size_t at = (size_t)(((uintptr_t)on >> 4) * 0x9E3779B97F4A7C15u >> 20) & (c->room_seated - 1);
    while (c->seated[at].on && c->seated[at].on != on) at = (at + 1) & (c->room_seated - 1);
    return at;
}
Val call_seated(Star *s, RShape of, const CallSeats *seats) {
    CallStore *c = store(s);
    if (BAD) return WRONG_;
    // A step of its own: what it is of may be in the recipe twice, and once with other places.
    const RShape o = solid_of(s, (RSolid){.is = SOLID_MOVED, .moved = {of, xf_none()}});
    if (c->n_seated * 2 >= c->room_seated) {
        const Seated *was = c->seated; const size_t n = c->room_seated;
        if (!star_afford(s, n ? n * 2 : 32, sizeof(Seated))) return WRONG_;
        c->room_seated = n ? n * 2 : 32;
        c->seated = star_room(s, c->room_seated * sizeof(Seated));
        for (size_t i = 0; i < n; i++) if (was[i].on) c->seated[spot_of(c, was[i].on)] = was[i];
    }
    c->seated[spot_of(c, o.solid)] = (Seated){o.solid, *seats};
    c->n_seated++;
    return call_solid(s, o);
}

// ---- through what was done to it
/// What stands between a place and who asks, the innermost last.
typedef struct Way_ { const struct Way_ *out; enum { BY_XF, BY_WARP, BY_FIT, BY_LOST } is; Xf xf; const RSolidWarp *warp; const RFit *fit; const char *lost; } Between;
typedef struct { Star *s; bool (*each)(void *of, const CallSeat *seat, const Between *by); void *of; size_t steps; bool over; const CallSeats *in; } Look;
enum { STEPS_MOST = 400000, DEEP_MOST = 1200 };
static void look(Look *l, const RShape *o, const Between *by, int deep);
static void through(Look *l, const RShape *o, Xf xf, const Between *by, int deep) { const Between b = {.out = by, .is = BY_XF, .xf = xf}; look(l, o, &b, deep); }
static void lost(Look *l, const RShape *o, const char *how, const Between *by, int deep) { const Between b = {.out = by, .is = BY_LOST, .lost = how}; look(l, o, &b, deep); }
static bool box_of(Star *s, const RShape *of, D3 c[2]) { return store(s)->help->bounds && store(s)->help->bounds(s, of, c); }
static void look_model(Look *l, const ROp *p, const Between *by, int deep) {
    switch (p->is) {
        case OP_COPIES:
            for (size_t i = 0; i < p->copies.at.n && !l->over; i++) { const RU32Xf *c = &p->copies.at.p[i]; if (c->a < p->copies.of.n) through(l, &p->copies.of.p[c->a], c->b, by, deep); }
            return;
        case OP_FUSE: for (size_t i = 0; i < p->fuse.of.n && !l->over; i++) look(l, &p->fuse.of.p[i], by, deep); return;
        case OP_CLAY: for (size_t i = 0; i < p->clay.steps.n; i++) for (size_t k = 0; k < p->clay.steps.p[i].of.n && !l->over; k++) look(l, &p->clay.steps.p[i].of.p[k], by, deep); return;
        case OP_PANEL: look(l, &p->panel.of, by, deep); return;
        case OP_GROOVES: look(l, &p->grooves.of, by, deep); return;
        case OP_HALVES: look(l, &p->halves.of, by, deep); return;
        case OP_REMESH: look(l, &p->remesh.of, by, deep); return;
        case OP_MEND: look(l, &p->mend.of, by, deep); return;
        case OP_TRIM: look(l, &p->trim.of, by, deep); return;
        case OP_FLAT: look(l, &p->flat, by, deep); return;
        case OP_LATTICE: lost(l, &p->lattice.of, "lattice", by, deep); return;
        case OP_FOLLOW: lost(l, &p->follow.of, "follow", by, deep); return;
        case OP_WRAP: lost(l, &p->wrap.of, "wrap", by, deep); return;
        case OP_FIT: { const Between b = {.out = by, .is = BY_FIT, .fit = &p->fit}; look(l, &p->fit.of, &b, deep); return; }
        default: return;
    }
}
static void look(Look *l, const RShape *o, const Between *by, int deep) {
    if (l->over || o->is != SHAPE_SOLID || deep > DEEP_MOST) return;
    if (++l->steps > STEPS_MOST) { l->over = true; return; }
    const CallStore *c = store(l->s); const RSolid *t = o->solid;
    if (c->n_seated) {
        const Seated *e = &c->seated[spot_of(c, t)];
        l->in = &e->of;
        for (size_t i = 0; e->on && i < e->of.n; i++) if (!l->each(l->of, &e->of.p[i], by)) { l->over = true; return; }
        if (e->on && e->of.whole) return;
    }
    deep++;
    switch (t->is) {
        case SOLID_MOVED: through(l, &t->moved.of, t->moved.xf, by, deep); return;
        case SOLID_MIX: look(l, &t->mix.of, by, deep); for (size_t i = 0; i < t->mix.with.n && !l->over; i++) look(l, &t->mix.with.p[i], by, deep); return;
        case SOLID_BEVEL: look(l, &t->bevel.of, by, deep); return;
        case SOLID_THICKEN: look(l, &t->thicken.of, by, deep); return;
        case SOLID_SMOOTH: look(l, &t->smooth.of, by, deep); return;
        case SOLID_FEWER: look(l, &t->fewer.of, by, deep); return;
        case SOLID_DENSE: look(l, &t->dense.of, by, deep); return;
        case SOLID_ROUGH: look(l, &t->rough.of, by, deep); return;
        case SOLID_BURST: look(l, &t->burst.of, by, deep); return;
        case SOLID_SCULPT: look(l, &t->sculpt->of, by, deep); return;
        case SOLID_WARP: { const Between b = {.out = by, .is = BY_WARP, .warp = &t->warp}; look(l, &t->warp.of, &b, deep); return; }
        case SOLID_MODEL: look_model(l, t->model, by, deep); return;
        default: return;
    }
}

// ---- where it is then
/// `warp` of solid/work.c, of one point.
static D3 warped(const RSolidWarp *w, double a, double b, D3 p) {
    const size_t axis = w->axis, u = (axis + 1) % 3, v = (axis + 2) % 3; D3 q = p;
    const double t = within((p.c[axis] - a) / (b - a), 0., 1.);
    if (recipe_is(w->how, "bend")) {
        const double all = w->amount * (M_PI / 180.), r = (b - a) / all, g = all * t, over = p.c[axis] - (a + t * (b - a)), side = r - p.c[v];
        q.c[axis] = a + side * sin(g) + over * cos(g); q.c[v] = r - side * cos(g) + over * sin(g);
    } else if (recipe_is(w->how, "twist")) {
        const double g = w->amount * (M_PI / 180.) * t;
        q.c[u] = p.c[u] * cos(g) - p.c[v] * sin(g); q.c[v] = p.c[u] * sin(g) + p.c[v] * cos(g);
    } else { const double k = 1. + (w->amount - 1.) * t; q.c[u] *= k; q.c[v] *= k; }
    return q;
}
static D3 column(const Xf *x, int k) { return d3(x->m[0][k], x->m[1][k], x->m[2][k]); }
static void column_is(Xf *x, int k, D3 v) { for (int r = 0; r < 3; r++) x->m[r][k] = v.c[r]; }
/// A place carried outwards by all that stands between. False: told.
static bool carried(Star *s, CallSeat *o, const Between *by, const char *who) {
    Xf at = o->at;
    for (; by; by = by->out) {
        if (by->is == BY_XF) at = xf_after(&by->xf, &at);
        else if (by->is == BY_LOST) { star_fail(s, "%s %q is not known after .%s(): ask before it", who, recipe_words(o->name), by->lost); return false; }
        else {
            const RFit *f = by->fit; const RSolidWarp *w = by->warp; D3 c[2];
            if (f || !w->from.is || !w->to.is) if (!box_of(s, f ? &f->of : &w->of, c)) { if (!BAD) star_fail(s, "%s %q cannot be found again here", who, recipe_words(o->name)); return false; }
            if (f) {
                if (!recipe_is(f->up, "z")) { star_fail(s, "%s %q is not known after .fit(up=): ask before it", who, recipe_words(o->name)); return false; }
                double most_ = 1e-9; D3 from = {0};
                for (int k = 0; k < 3; k++) most_ = most(most_, c[1].c[k] - c[0].c[k]);
                const double k = f->height.is ? f->height.v / most(c[1].c[2] - c[0].c[2], 1e-9) : f->size.is ? f->size.v / most_ : 1.;
                if (recipe_is(f->pivot, "corner")) from = c[0]; else if (!recipe_is(f->pivot, "keep")) from = d3((c[0].c[0] + c[1].c[0]) / 2., (c[0].c[1] + c[1].c[1]) / 2., recipe_is(f->pivot, "centre") ? (c[0].c[2] + c[1].c[2]) / 2. : c[0].c[2]);
                const Xf large = xf_scale(d3(k, k, k)), move = xf_move(d3(-from.c[0], -from.c[1], -from.c[2])), all = xf_after(&large, &move);
                at = xf_after(&all, &at);
            } else {
                const double a = w->from.is ? w->from.v : c[0].c[w->axis], b = w->to.is ? w->to.v : c[1].c[w->axis], tiny = most(b - a, 1e-6) * 1e-5;
                if (!(b - a > 1e-9)) continue;
                const D3 p = column(&at, 3), q = warped(w, a, b, p);
                for (int k = 0; k < 3; k++) { const D3 v = column(&at, k); D3 e = warped(w, a, b, d3(p.c[0] + v.c[0] * tiny, p.c[1] + v.c[1] * tiny, p.c[2] + v.c[2] * tiny)); for (int r = 0; r < 3; r++) e.c[r] = (e.c[r] - q.c[r]) / tiny; column_is(&at, k, e); }
                column_is(&at, 3, q);
            }
        }
    }
    // Whatever stretched it, a seat is upright and of true size; how wide the thing is there has been stretched with it.
    D3 x = column(&at, 0), y = column(&at, 1), z = dcross(x, y); const D3 was = column(&at, 2);
    o->wide.c[0] *= dlen(x); o->wide.c[1] *= dlen(y);
    if (!(dlen(z) > 1e-12)) { star_fail(s, "%s %q was pressed flat", who, recipe_words(o->name)); return false; }
    z = dmul(z, (ddot(z, was) < 0. ? -1. : 1.) / dlen(z));
    const double lean = ddot(y, z);
    y = dsub(y, dmul(z, lean)); y = dmul(y, 1. / most(dlen(y), 1e-12)); x = dcross(y, z);
    column_is(&at, 0, x); column_is(&at, 1, y); column_is(&at, 2, z);
    for (int r = 0; r < 3; r++) for (int k = 0; k < 4; k++) if (!isfinite(at.m[r][k])) { star_fail(s, "%s %q is nowhere", who, recipe_words(o->name)); return false; }
    o->at = at;
    return true;
}

// ---- by name
typedef struct { Text name; size_t nth; CallSeat seat; const Between *by; bool is; Star *s; const char *who; } Sought;
static bool same_name(void *of, const CallSeat *seat, const Between *by) {
    Sought *w = of;
    if (!recipe_is(w->name, seat->name) || --w->nth) return true;
    w->seat = *seat; w->is = true;
    if (!carried(w->s, &w->seat, by, w->who)) w->is = false;
    return false;
}
typedef struct { Star *s; RTexts *out; } Listed;
enum { NAMES_MOST = 60 };
static bool listed(void *of, const CallSeat *seat, const Between *by) {
    Listed *l = of; Star *s = l->s; size_t n = 1; (void)by;
    for (size_t i = 0; i < l->out->n; i++) { const Text t = l->out->p[i]; const size_t k = strlen(seat->name); if (t.n >= k && !memcmp(t.p, seat->name, k) && (t.n == k || (t.p[k] == ' ' && t.n > k + 1 && t.p[k + 1] >= '2' && t.p[k + 1] <= '9'))) n++; }
    ADD(*l->out, recipe_words(n > 1 ? call_say(s, "%s %zu", seat->name, n) : seat->name));
    return l->out->n < NAMES_MOST;
}
void call_seat_names(Star *s, const RShape *of, RTexts *out) { Listed l = {s, out}; Look w = {.s = s, .each = listed, .of = &l}; look(&w, of, NULL, 0); }
typedef struct { Star *s; CallSeats *out; const Look *l; } Gathered;
static bool gather(void *of, const CallSeat *seat, const Between *by) {
    Gathered *g = of; Star *s = g->s; CallSeat o = *seat; const CallSeats *in = g->l->in; double large = 1.; size_t n = 1;
    for (const Between *b = by; b; b = b->out) { if (b->is == BY_LOST || (b->is == BY_FIT && !recipe_is(b->fit->up, "z"))) return true; if (b->is == BY_XF) large *= cbrt(fabs(xf_size(&b->xf))); }
    if (!carried(s, &o, by, "a place")) return false;
    if (in->named && !g->out->named) { g->out->named = in->named; g->out->root = in->root; g->out->size = in->size * large; }
    for (size_t i = 0; i < g->out->n; i++) { const char *t = g->out->p[i].name; const size_t k = strlen(o.name); n += !strncmp(t, o.name, k) && (!t[k] || (t[k] == ' ' && t[k + 1] >= '2' && t[k + 1] <= '9')); }
    if (n > 1) o.name = call_say(s, "%s %d", o.name, (int)n);
    ADD(*g->out, o);
    return true;
}
void call_seats_all(Star *s, const RShape *of, CallSeats *out) {
    Gathered g = {.s = s, .out = out}; Look w = {.s = s, .each = gather, .of = &g};
    g.l = &w;
    *out = (CallSeats){.whole = true};
    look(&w, of, NULL, 0);
}
/// As the other names are written: "thumb_tip" is "thumb tip", "wrist_l" the "left wrist".
static Text plainly(Star *s, Text t) {
    char *p = star_room(s, t.n + 8);
    const bool side = t.n > 2 && (t.p[t.n - 2] == '_' || t.p[t.n - 2] == ' ') && (t.p[t.n - 1] == 'l' || t.p[t.n - 1] == 'r');
    const Text front = side ? t.p[t.n - 1] == 'l' ? T("left ") : T("right ") : (Text){0};
    const size_t n = side ? t.n - 2 : t.n;
    if (front.n) memcpy(p, front.p, front.n);
    for (size_t i = 0; i < n; i++) p[front.n + i] = t.p[i] == '_' ? ' ' : t.p[i];
    return (Text){p, front.n + n};
}
static bool sought(Star *s, const RShape *of, Text name, const char *who, CallSeat *out);
bool call_seat_there(Star *s, const RShape *of, Text name, const char *who, CallSeat *out) { return !BAD && (sought(s, of, name, who, out) || (!BAD && sought(s, of, plainly(s, name), who, out))); }
static bool sought(Star *s, const RShape *of, Text name, const char *who, CallSeat *out) {
    Sought w = {.name = name, .nth = 1, .s = s, .who = who}; Look l = {.s = s, .each = same_name, .of = &w};
    look(&l, of, NULL, 0);
    if (!w.is && !BAD) {                 // "foot 3": the third that is called foot
        size_t k = name.n, n = 0, ten = 1;
        while (k && name.p[k - 1] >= '0' && name.p[k - 1] <= '9' && name.n - k < 7) { k--; n += (size_t)(name.p[k] - '0') * ten; ten *= 10; }
        if (k > 1 && k < name.n && name.p[k - 1] == ' ' && n) { w.name.n = k - 1; w.nth = n; l.steps = 0; l.over = false; look(&l, of, NULL, 0); }
    }
    if (w.is) *out = w.seat;
    return w.is;
}
bool call_seat(Star *s, const RShape *of, Text name, const char *who, CallSeat *out) {
    if (call_seat_there(s, of, name, who, out)) return true;
    if (BAD) return false;
    RTexts all = {0};
    call_seat_names(s, of, &all);
    if (!all.n) { star_fail(s, "%s: this solid has no place by name; one of start() or solid.form() has, and .on((x, y, z), way) finds one on any skin", who); return false; }
    const char **p = star_room(s, all.n * sizeof *p);
    for (size_t i = 0; i < all.n; i++) p[i] = call_say(s, "%.*s", (int)all.p[i].n, all.p[i].p);
    const char *near = star_nearest(s, name, p, all.n);
    if (near) star_fail(s, "%s: there is no %q; did you mean %q? There are %t", who, name, recipe_words(near), call_listed(s, p, all.n)); else star_fail(s, "%s: there is no %q; there are %t", who, name, call_listed(s, p, all.n));
    return false;
}
Val call_on_seat(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "seat", 1, "name", "by");
    const Text name = text(&b, "name", ""); const D3 by = three(&b, "by", (D3){0}); CallSeat o;
    if (BAD || !call_seat(s, self.host->of, name, "seat()", &o)) return WRONG_;
    const Xf on = xf_move(by);
    return star_host(s, &call_XF, NEW(Xf, xf_after(&o.at, &on)));
}
