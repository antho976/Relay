// `start("hand", curl=.6)`: a half-made shape to go on from (c/start lays it down), the places on it told by name, and `.set()` of one on another, by
// which any two become one body. Places are no part of what a recipe says: they lie beside it in the run (`CallStore.starts`), found again by the steps or
// the solid they were told of, so a shape is kept and compared as if it had none.
#include "call/start.h"
#include "call/figure.h"

/// `of`: a clay's step by its places, a solid, or what a set part is of by its list; a set part has `named`, and `side` where it is one of two.
typedef struct { const void *of; StartSpots spots; const char *root, *named, *side; double size; } Told;
struct CallStarts { Told *p; size_t n, cap; };
static struct CallStarts *all_told(Star *s) { CallStore *t = store(s); if (!t->starts) t->starts = NEW(struct CallStarts, (struct CallStarts){0}); return t->starts; }
static const Told *told_of(Star *s, const void *of) { const struct CallStarts *l = store(s)->starts; for (size_t i = 0; of && l && i < l->n; i++) if (l->p[i].of == of) return &l->p[i]; return NULL; }

// ---- which there are
static Text kinds(Star *s) { const char *t = ""; const StartKind *k; for (size_t i = 0; (k = start_nth(i)); i++) t = call_say(s, "%s%s%s", t, i ? ", " : "", k->name); return recipe_words(t); }
static const char *plain(Star *s, double x) { return call_say(s, "%g", fabs(x) < 1e-9 ? 0. : x); }
static const StartKind *kind_of(Star *s, Text name) {
    const StartKind *k = start_kind(star_lower(s, name)); const char *all[256]; size_t n = 0;
    if (k) return k;
    for (size_t i = 0; (k = start_nth(i)); i++) { if (n < 256) all[n++] = k->name; for (size_t j = 0; j < COUNT(k->also) && k->also[j]; j++) if (n < 256) all[n++] = k->also[j]; }
    const char *near = star_nearest(s, name, all, n);
    if (near) star_fail(s, "start() has no %q; did you mean %q? There are %t", name, recipe_words(near), kinds(s));
    else star_fail(s, "start() has no %q; there are %t. Anything else begins as \"body\", with others set on it", name, kinds(s));
    return NULL;
}
const char *const call_START[] = {"kind", "form", "size", START_SLID, "at", "rot", "m"};
Val call_start(CALL_ARGS) {
    UNUSED_; BOUND(b);
    if (!star_bind(s, &b, "start", call_START, COUNT(call_START), 1, a[0], a[1])) return WRONG_;
    const Text name = text(&b, "kind", ""); const StartKind *k = BAD ? NULL : kind_of(s, name);
    if (!k) return WRONG_;
    const Text form = text(&b, "form", k->forms[0] ? k->forms[0] : ""); StartAsk ask = {.kind = k};
    if (k->forms[0]) {
        size_t n = 0;
        while (n < START_FORMS && k->forms[n]) n++;
        ask.form = start_form(k, form);
        if (ask.form == START_FORMS) STOP("start() `form` of a %s is %t, not %q", k->name, call_listed(s, k->forms, n), form);
    } else if (has(&b, "form") && form.n) STOP("start() a %s has no form=", k->name);
    start_usual(&ask);
    static const char *const SLID[] = {START_SLID};
    for (size_t i = 0; i < COUNT(SLID) && !BAD; i++) {
        size_t j = 0;
        if (!has(&b, SLID[i])) continue;
        while (j < START_SLIDERS && k->sliders[j].name && strcmp(k->sliders[j].name, SLID[i]) != 0) j++;
        if (j == START_SLIDERS || !k->sliders[j].name) {
            const char *t = "";
            for (j = 0; j < START_SLIDERS && k->sliders[j].name; j++) t = call_say(s, "%s%s%s (%s to %s)", t, j ? ", " : "", k->sliders[j].name, plain(s, k->sliders[j].least), plain(s, k->sliders[j].most));
            STOP("start() a %s has no %s=; it has %s", k->name, SLID[i], t);
        }
        const double x = real(&b, SLID[i], 0.);
        if (!BAD && !among(x, k->sliders[j].least, k->sliders[j].most)) star_fail(s, "start() `%s` of a %s is from %s to %s, not %g; left out it is %s", SLID[i], k->name, plain(s, k->sliders[j].least), plain(s, k->sliders[j].most), x, plain(s, start_slid(&k->sliders[j], ask.form)));
        ask.set[j] = x;
    }
    const double usual = start_long(k, ask.form), size = has(&b, "size") ? call_above(&b, "size", 1.) : usual;
    if (!BAD && !among(size, 1e-4, 1e3)) star_fail(s, "start() `size` is in metres, 0.0001 to 1000, not %g", size);
    if (BAD) return WRONG_;
    StartWork w;
    if (!start_made(store(s)->m, &ask, &w)) STOP("start(): %s", w.why);
    // Brought to its size, clay as clay: its steps go on from there.
    const double by = size / usual; RShape o = w.shape; const void *key;
    for (size_t i = 0; i < w.spots.n; i++) { w.spots.p[i].at = dmul(w.spots.p[i].at, by); w.spots.p[i].r *= by; }
    if (w.steps.n) {
        const RClay c = start_scaled(store(s)->m, &o.solid->model->clay, by);
        o = solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_CLAY, .clay = c})});
        key = c.steps.p[0].at.p;
    } else { o = solid_of(s, (RSolid){.is = SOLID_MOVED, .moved = {o, xf_scale(d3(by, by, by))}}); key = o.solid; }
    struct CallStarts *l = all_told(s);
    ADD(*l, ((Told){.of = key, .spots = w.spots, .root = k->root, .named = k->name, .size = size}));
    return call_set(s, o, &b);
}

// ---- the places on a shape
typedef struct { StartSpots spots; const Told *first; bool form; } Found_;
static D3 point_(const Xf *x, D3 p) { D3 o; for (int r = 0; r < 3; r++) o.c[r] = x->m[r][0] * p.c[0] + x->m[r][1] * p.c[1] + x->m[r][2] * p.c[2] + x->m[r][3]; return o; }
static D3 turned_(const Xf *x, D3 v) { D3 o; for (int r = 0; r < 3; r++) o.c[r] = x->m[r][0] * v.c[0] + x->m[r][1] * v.c[1] + x->m[r][2] * v.c[2]; const double l = dlen(o); return l > 1e-12 ? dmul(o, 1. / l) : v; }
static double large_(const Xf *x) { return cbrt(fabs(xf_size(x))); }
static void found_in(Star *s, const RShape *o, const Xf *lies, const Told *as, int deep, Found_ *out) {
    if (o->is != SHAPE_SOLID || deep > 24) return;
    const RSolid *q = o->solid;
    for (int i = 0; i < 2; i++) {
        const RClay *c = q->is == SOLID_MODEL && q->model->is == OP_CLAY ? &q->model->clay : NULL;
        for (size_t k = 0; k < (i ? c ? c->steps.n : 0 : 1); k++) {
            const Told *t = told_of(s, i ? (const void *)c->steps.p[k].at.p : q);
            if (!t) continue;
            if (!out->first) out->first = t;
            for (size_t j = 0; j < t->spots.n; j++) {
                const StartSpot *p = &t->spots.p[j];
                // The root of what is set is in the body now.
                if (as && t->root && !strcmp(p->name, t->root)) continue;
                StartSpot n = {.name = as ? call_say(s, "%s_%s%s", as->named, p->name, as->side ? as->side : "") : p->name, .at = point_(lies, p->at), .out = turned_(lies, p->out), .front = turned_(lies, p->front), .r = p->r * large_(lies)};
                if (!start_place(&out->spots, n.name)) ADD(out->spots, n);
            }
        }
    }
    switch (q->is) {
        case SOLID_MOVED: { const Xf on = xf_after(lies, &q->moved.xf); found_in(s, &q->moved.of, &on, as, deep + 1, out); break; }
        // What only works on its skin leaves it where it is.
        case SOLID_MIX: found_in(s, &q->mix.of, lies, as, deep + 1, out); break;
        case SOLID_BEVEL: found_in(s, &q->bevel.of, lies, as, deep + 1, out); break;
        case SOLID_THICKEN: found_in(s, &q->thicken.of, lies, as, deep + 1, out); break;
        case SOLID_SMOOTH: found_in(s, &q->smooth.of, lies, as, deep + 1, out); break;
        case SOLID_FEWER: found_in(s, &q->fewer.of, lies, as, deep + 1, out); break;
        case SOLID_DENSE: found_in(s, &q->dense.of, lies, as, deep + 1, out); break;
        case SOLID_ROUGH: found_in(s, &q->rough.of, lies, as, deep + 1, out); break;
        case SOLID_SCULPT: found_in(s, &q->sculpt->of, lies, as, deep + 1, out); break;
        case SOLID_MODEL:
            for (size_t i = 0; q->model->is == OP_CLAY && i < q->model->clay.steps.n; i++) {
                const RClayStep *c = &q->model->clay.steps.p[i]; const Told *t = told_of(s, c->of.p);
                if (c->is == CLAY_IS_MELD && !c->how) for (size_t k = 0; k < c->of.n; k++) found_in(s, &c->of.p[k], lies, t ? t : as, deep + 1, out);
            }
            break;
        default: break;
    }
}
static Found_ found(Star *s, const RShape *o) { Found_ f = {0}; const Xf none = xf_none(); found_in(s, o, &none, NULL, 0, &f); return f; }
static Text listed(Star *s, const StartSpots *p) { const char *t = ""; for (size_t i = 0; i < p->n; i++) t = call_say(s, "%s%s%s", t, i ? ", " : "", p->p[i].name); return recipe_words(t); }
/// The place of that name; with `both` a pair goes by its name without a side. NULL: told, or, with `may`, not there.
static const StartSpot *spot_(Star *s, const Found_ *f, Text name, bool both, bool may, const char *what) {
    char *n = star_room(s, name.n + 3); const char *all[512]; size_t many = 0;
    for (size_t i = 0; i < name.n; i++) n[i] = name.p[i] == ' ' ? '_' : name.p[i];
    n[name.n] = 0;
    const StartSpot *p = start_place(&f->spots, n);
    if (!p && both) { memcpy(n + name.n, "_l", 3); p = start_place(&f->spots, n); n[name.n] = 0; }
    if (p || may) return p;
    for (size_t i = 0; i < f->spots.n && many < COUNT(all); i++) all[many++] = f->spots.p[i].name;
    const char *near = star_nearest(s, recipe_words(n), all, many);
    if (near) star_fail(s, "%s no place %q; did you mean %q? There are %t", what, name, recipe_words(near), listed(s, &f->spots));
    else star_fail(s, "%s no place %q; there are %t", what, name, listed(s, &f->spots));
    return NULL;
}
bool call_start_place(Star *s, const RShape *o, Text name, bool may, D3 *at) {
    const Found_ f = found(s, o);
    if (!f.spots.n) return false;
    const StartSpot *p = spot_(s, &f, name, false, may, "place(): this solid has");
    if (p) *at = p->at;
    return p || !may;
}

// ---- one set on another
/// A shape so many times as large, as clay where it is clay: its joins grow with it, and its places are told of again.
static RShape sized(Star *s, const RShape *o, double by, int deep) {
    if (o->is == SHAPE_SOLID && deep < 24) {
        const RSolid *q = o->solid;
        if (q->is == SOLID_MOVED) {
            const RShape in = sized(s, &q->moved.of, by, deep + 1); Xf xf = q->moved.xf;
            for (int r = 0; r < 3; r++) xf.m[r][3] *= by;
            return solid_of(s, (RSolid){.is = SOLID_MOVED, .moved = {in, xf}});
        }
        bool plain_ = q->is == SOLID_MODEL && q->model->is == OP_CLAY;
        for (size_t i = 0; plain_ && i < q->model->clay.steps.n; i++) { const RClayStep *c = &q->model->clay.steps.p[i]; plain_ = !c->where.n && c->is != CLAY_IS_SET && !c->within.n; }
        if (plain_) {
            RClay c = start_scaled(store(s)->m, &q->model->clay, by);
            for (size_t i = 0; i < c.steps.n; i++) {
                RClayStep *t = &c.steps.p[i]; const Told *was = told_of(s, q->model->clay.steps.p[i].at.p), *set = told_of(s, t->of.p); RShapes of = {0};
                for (size_t k = 0; k < t->of.n; k++) ADD(of, sized(s, &t->of.p[k], by, deep + 1));
                t->of = of;
                if (was) {
                    Told n = *was;
                    n.of = t->at.p; n.size *= by; n.spots = (StartSpots){0};
                    for (size_t k = 0; k < was->spots.n; k++) { StartSpot p = was->spots.p[k]; p.at = dmul(p.at, by); p.r *= by; ADD(n.spots, p); }
                    struct CallStarts *l = all_told(s); ADD(*l, n);
                }
                if (set) { Told n = *set; n.of = of.p; struct CallStarts *l = all_told(s); ADD(*l, n); }
            }
            return solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_CLAY, .clay = c})});
        }
    }
    return solid_of(s, (RSolid){.is = SOLID_MOVED, .moved = {*o, xf_scale(d3(by, by, by))}});
}
/// The clay a shape is, however it lies.
static const RClay *clay_in(const RShape *o) {
    while (o->is == SHAPE_SOLID && o->solid->is == SOLID_MOVED) o = &o->solid->moved.of;
    return o->is == SHAPE_SOLID && o->solid->is == SOLID_MODEL && o->solid->model->is == OP_CLAY ? &o->solid->model->clay : NULL;
}
static Xf undone(const Xf *x) {
    // Turned, moved and made larger alike, no more.
    const double k = large_(x); Xf o = xf_none();
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) o.m[r][c] = x->m[c][r] / (k * k);
    for (int r = 0; r < 3; r++) { o.m[r][3] = 0.; for (int c = 0; c < 3; c++) o.m[r][3] -= o.m[r][c] * x->m[c][3]; }
    return o;
}
/// A place in a set(): a name, or a place as clay takes it, which is looked for on the skin. False: told.
static bool where_(Bound *b, const RClay *c, const RShape *me, const Found_ *f, const char *n, bool both, bool skin, StartSpot *out) {
    Star *s = b->s; const Val v = got(b, n); D3 at;
    if (is_text(v) && !c->seen) {
        const StartSpot *p = f->spots.n ? spot_(s, f, said(v), both, true, "") : NULL;
        if (p) { *out = *p; return true; }
        if (!call_form_place(s, me, said(v), &at)) { if (!BAD) { if (f->spots.n) spot_(s, f, said(v), both, false, call_say(s, "%s: there is", call_what(b, n))); else star_fail(s, "%s %q is a place by name, which only a start() or a solid.form() has; here it is (x, y, z)", call_what(b, n), said(v)); } return false; }
    } else at = call_clay_spot(b, c, n);
    if (BAD) return false;
    *out = (StartSpot){.name = "", .at = at, .out = d3(0., 0., 1.), .front = d3(0., -1., 0.)};
    if (!skin) return true;
    Xf on;
    if (!store(s)->help->skin) { call_later(s, "solid.set"); return false; }
    if (!store(s)->help->skin(s, me, at, &on)) return false;
    out->at = d3(on.m[0][3], on.m[1][3], on.m[2][3]); out->out = d3(on.m[0][2], on.m[1][2], on.m[2][2]);
    return true;
}
Val call_set_on(Bound *b, Val self) {
    Star *s = b->s; const RShape *me = held(self, &call_SOLID), *part = held(got(b, "part"), &call_SOLID);
    if (!me || !part) STOP("set() `part` is a solid: start(\"horn\"), a part of solid.form(), or anything you made");
    RClay c = call_clay_of(s, self); const Found_ mine = found(s, me), its = found(s, part); const bool both = has(b, "both") && !(got(b, "both").kind == V_BOOL && !got(b, "both").i);
    if (both && got(b, "both").kind != V_BOOL) STOP("set() `both` is True: its mirror image over x = 0 too");
    if (!given(got(b, "at"))) STOP("set() `at` is missing: a place by name, \"shoulder_l\", or (x, y, z)%s%s", mine.spots.n ? "; there are " : "", mine.spots.n ? call_say(s, "%.*s", (int)listed(s, &mine.spots).n, listed(s, &mine.spots).p) : "");
    StartSpot at, to, up;
    if (!where_(b, &c, me, &mine, "at", both, true, &at)) return WRONG_;
    if (has(b, "to")) { if (!where_(b, &c, me, &mine, "to", both, false, &to)) return WRONG_; at.out = dsub(to.at, at.at); if (!(dlen(at.out) > 1e-9)) STOP("set() `to` is where `at` is: it is a place it grows towards"); }
    if (has(b, "up")) { if (!where_(b, &c, me, &mine, "up", both, false, &up)) return WRONG_; at.front = dsub(up.at, at.at); }
    // Where it grows from, as it lies.
    const char *root = its.first ? its.first->root : NULL; const StartSpot *r = root ? start_place(&its.spots, root) : NULL;
    StartSpot from = r ? *r : (StartSpot){.out = d3(0., 0., -1.), .front = d3(0., -1., 0.)}; double long_ = its.first ? its.first->size : 0.;
    if (has(b, "size")) {
        const double want = call_above(b, "size", 1.) * c.unit;
        if (!(long_ > 0.)) { D3 box[2]; if (!store(s)->help->bounds) return call_later(s, "solid.set"); if (BAD || !store(s)->help->bounds(s, part, box)) return WRONG_; long_ = most(dsub(box[1], box[0]).c[0], most(dsub(box[1], box[0]).c[1], dsub(box[1], box[0]).c[2])); }
        at.r = 0.; long_ = want / most(long_, 1e-9);
    } else long_ = at.r > 0. && from.r > 0. ? at.r / from.r : 1.;
    const double turn = real(b, "turn", 0.), deep = from.r * long_ * .35; const D3 way = dmul(at.out, 1. / most(dlen(at.out), 1e-12));
    if (BAD) return WRONG_;
    // Its root's frame, undone, then the place's; a root looks out of the part, back where it came from.
    const Xf was = start_way(from.at, dmul(from.out, -1.), from.front, 1.), back = undone(&was), spin = xf_turn(2, turn), there = start_way(dsub(at.at, dmul(way, deep)), way, at.front, 1.);
    const Xf half = xf_after(&spin, &back); Xf sized_ = half;
    for (int k = 0; k < 3; k++) sized_.m[k][3] *= long_;
    const Xf lies = xf_after(&there, &sized_);
    const RShape one = sized(s, part, long_, 0);
    const char *named = has(b, "name") ? call_ended(s, text(b, "name", "")) : its.first ? its.first->named : "part";
    for (size_t i = 2, tries = 0; tries < 200 && !has(b, "name"); tries++, i++) {
        bool there_ = false; const size_t n = strlen(named);
        for (size_t k = 0; k < mine.spots.n; k++) there_ |= !strncmp(mine.spots.p[k].name, named, n) && mine.spots.p[k].name[n] == '_' && its.first;
        if (!there_ || !its.first) break;
        named = call_say(s, "%s%d", its.first->named, (int)i);
    }
    RClayStep two[2] = {{.is = CLAY_IS_MELD, .spread = 1.}, {0}}; const double usual = (from.r > 0. ? from.r * long_ : its.first ? its.first->size * long_ * .08 : 0.) * .5;
    if (has(b, "join")) { const double j = real(b, "join", 0.); if (!(j >= 0.)) star_fail(s, "set() `join` is how wide it melts in, 0 or more, not %g", j); two[0].join = (RRealOpt){true, j * c.unit}; }
    else if (usual > 0.) two[0].join = (RRealOpt){true, usual};
    call_clay_marked(b, &c, &two[0]);
    if (BAD) return WRONG_;
    two[1] = two[0];
    ADD(two[0].of, solid_of(s, (RSolid){.is = SOLID_MOVED, .moved = {one, lies}}));
    const Xf mirror = xf_scale(d3(-1., 1., 1.));
    if (both) ADD(two[1].of, solid_of(s, (RSolid){.is = SOLID_MOVED, .moved = {one, xf_after(&mirror, &lies)}}));
    struct CallStarts *l = all_told(s);
    const bool left = !both || at.at.c[0] >= 0.;
    ADD(*l, ((Told){.of = two[0].of.p, .named = named, .side = both ? left ? "_l" : "_r" : NULL}));
    if (both) ADD(*l, ((Told){.of = two[1].of.p, .named = named, .side = left ? "_r" : "_l"}));
    // As fine as the finer of the two, but not without end.
    const RClay *in = clay_in(&one);
    if (c.fine < 0.) { const double least_ = mine.first ? mine.first->size / 700. : 0.; if (in && in->fine < 0.) c.fine = -most(least(-c.fine, -in->fine), least(-c.fine, least_)); else if (in) c.fine = 0.; }
    return call_clay_done(s, &c, two, both ? 2 : 1);
}
