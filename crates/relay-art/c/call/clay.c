// `solid.clay()`, and what is done to any solid as to clay: balls, limbs, flaps and bodies melted in, lines and strokes drawn on, and what
// only moves it. Each gives a new solid, as all that is done to solids does; c/clay makes them.
#include "call/in.h"

/// The clay a solid is; one that is none becomes clay with that body in it.
static RClay clay_of(Star *s, Val self) {
    const RShape *of = self.host->of;
    if (of->is == SHAPE_SOLID && of->solid->is == SOLID_MODEL && of->solid->model->is == OP_CLAY) return of->solid->model->clay;
    RClay c = {.unit = 1.};
    RClayStep in = {.is = CLAY_IS_MELD, .join = {true, 0.}};
    ADD(in.of, *of);
    ADD(c.steps, in);
    return c;
}
static Val done(Star *s, const RClay *c, const RClayStep *more, size_t n) {
    if (BAD) return WRONG_;
    // The list of the clay it comes from stays as it is.
    RClay o = *c;
    o.steps = (RClaySteps){0};
    LONG(o.steps, c->steps.n + n);
    for (size_t i = 0; i < c->steps.n; i++) o.steps.p[i] = c->steps.p[i];
    for (size_t i = 0; i < n; i++) o.steps.p[c->steps.n + i] = more[i];
    return call_model(s, (ROp){.is = OP_CLAY, .clay = o});
}
static D3 way(const RClay *c, size_t k) { return c->ways.n == 3 ? c->ways.p[k] : d3(k == 0 ? 1. : 0., k == 1 ? 1. : 0., k == 2 ? 1. : 0.); }
static D3s ways(Star *s, const RClay *c) { D3s o = {0}; if (c->ways.n == 3) for (size_t k = 0; k < 3; k++) ADD(o, c->ways.p[k]); return o; }
/// A place as it was written: on a picture right, down and towards who looks, else x, y, z.
static D3 placed(const RClay *c, const double *p) {
    if (!c->seen) return d3(p[0] * c->unit, p[1] * c->unit, p[2] * c->unit);
    D3 a = dmul(way(c, 0), (p[0] - c->at.c[0]) * c->unit), b = dmul(way(c, 1), (c->at.c[1] - p[1]) * c->unit), d = dmul(way(c, 2), (p[2] - c->at.c[2]) * c->unit);
    return dadd(dadd(a, b), d);
}
/// Numbers of one item, as many as there are; `least_` to `most_`. 0: told.
static size_t row(Star *s, Val v, const char *what, const char *like, size_t least_, size_t most_, double *out) {
    const Val *p; size_t n = 0;
    bool list = v.kind == V_TUPLE || v.kind == V_LIST;
    if (!list || !star_items(s, v, &p, &n) || n < least_ || n > most_) { star_fail(s, "%s should be %s, not `%v`", what, like, v); return 0; }
    for (size_t i = 0; i < n && i < most_; i++) out[i] = num(s, p[i], what);
    return BAD ? 0 : n;
}
static D3s spots(Star *s, const RClay *c, Val v, const char *what, bool *flat) {
    D3s o = {0}; const Val *p; size_t n = 0;
    if (!star_items(s, v, &p, &n)) return o;
    for (size_t i = 0; i < n && !BAD; i++) {
        double x[3] = {0., 0., 0.};
        size_t got_ = row(s, p[i], what, c->seen ? "places (x, y) or (x, y, depth)" : "places (x, y, z)", c->seen ? 2 : 3, 3, x);
        if (got_ == 2 && flat) *flat = true;
        ADD(o, placed(c, x));
    }
    return o;
}
static D3 one_spot(Bound *b, const RClay *c, const char *n) {
    double x[3] = {0., 0., 0.};
    row(b->s, got(b, n), call_what(b, n), c->seen ? "a place (x, y) or (x, y, depth)" : "a place (x, y, z)", c->seen ? 2 : 3, 3, x);
    return placed(c, x);
}
/// A number, or two it lies between.
static RD2Opt ranged(Bound *b, const RClay *c, const char *n, double lo, double hi, double unit, double least_) {
    (void)c;
    Star *s = b->s; double z[2] = {lo, hi};
    if (has(b, n)) { Val v = got(b, n); if (numeric(v)) z[0] = z[1] = num(s, v, call_what(b, n)); else row(s, v, call_what(b, n), "a number or two it lies between", 2, 2, z); }
    if (!BAD && !(z[0] > least_ && z[1] > least_)) star_fail(s, "%s should be above %g, is (%g, %g)", call_what(b, n), least_, z[0], z[1]);
    return (RD2Opt){true, {{z[0] * unit, z[1] * unit}}};
}
/// mark=, which all that put something on take, and join= and cut=.
static void common(Bound *b, const RClay *c, RClayStep *o, bool joins, bool cuts) {
    Star *s = b->s;
    if (joins && has(b, "join")) { double j = real(b, "join", 0.); if (!(j >= 0.)) star_fail(s, "%s is how wide it melts in, 0 or more, not %g", call_what(b, "join"), j); o->join = (RRealOpt){true, j * c->unit}; }
    if (cuts && flag(b, "cut", false)) o->how = 1;
    if (has(b, "mark")) {
        o->mark = text(b, "mark", "");
        RTexts *all = &store(s)->marks; bool there = !o->mark.n;
        for (size_t i = 0; i < all->n; i++) there = there || recipe_alike(all->p[i], o->mark);
        if (!there) ADD(*all, o->mark);
        size_t many = 0;
        for (size_t i = 0; i < c->steps.n; i++) { bool first = c->steps.p[i].mark.n && !recipe_alike(c->steps.p[i].mark, o->mark); for (size_t k = 0; k < i; k++) first = first && !recipe_alike(c->steps.p[k].mark, c->steps.p[i].mark); many += first; }
        if (many >= 12) star_fail(s, "one body has at most 12 marks: %q is one more", o->mark);
    }
}
static D3 over(D3 p, int axis) { p.c[axis] = -p.c[axis]; return p; }
/// Puts it in, and with `both` its mirror image too.
static Val put_in(Bound *b, const RClay *c, const RClayStep *o) {
    Star *s = b->s; Val v = got(b, "both"); int axis = -1;
    if (!given(v) || (v.kind == V_BOOL && !v.i)) return done(s, c, o, 1);
    if (v.kind == V_BOOL) { D3 to = way(c, 2); axis = !c->seen ? 0 : fabs(to.c[0]) > 0.9 ? 0 : fabs(to.c[1]) > 0.9 ? 1 : fabs(to.c[2]) > 0.9 ? 2 : -1; }
    else for (int k = 0; k < 3; k++) if (is_text(v) && recipe_is(said(v), (const char *const[]){"x", "y", "z"}[k])) axis = k;
    if (axis < 0) STOP("%s is \"x\", \"y\" or \"z\": which way its mirror image lies, over the middle", call_what(b, "both"));
    RClayStep two[2] = {*o, *o}; RClayStep *m = &two[1];
    D3s w = {0};
    for (size_t k = 0; k < 3; k++) ADD(w, over(o->ways.n == 3 ? o->ways.p[k] : way(c, k), axis));
    m->ways = w;
    #define OVER(list) do { D3s l = {0}; for (size_t i = 0; i < o->list.n; i++) ADD(l, over(o->list.p[i], axis)); m->list = l; } while (0)
    OVER(at); OVER(more);
    #undef OVER
    // A turned section turns the other way.
    if (o->is == CLAY_IS_LIMB) { D3s l = {0}; for (size_t i = 0; i < o->by.n; i++) ADD(l, d3(o->by.p[i].c[0], o->by.p[i].c[1], -o->by.p[i].c[2])); m->by = l; }
    return done(s, c, two, 2);
}

Val call_clay(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "solid.clay", 0, "unit", "seen", "at", "tilt", "fine");
    static const char *const SEEN[] = {"front", "back", "left", "right", "top"};
    RClay c = {.unit = call_above(&b, "unit", 1.), .fine = has(&b, "fine") ? call_above(&b, "fine", 1.) : 0.};
    if (has(&b, "seen")) {
        Text t = call_one_of(&b, "seen", "front", SEEN, COUNT(SEEN));
        // Whoever faces -Y has its left at +X.
        D3 x = d3(1., 0., 0.), z = d3(0., 0., 1.);
        if (recipe_is(t, "back")) x = d3(-1., 0., 0.);
        if (recipe_is(t, "left")) x = d3(0., 1., 0.);
        if (recipe_is(t, "right")) x = d3(0., -1., 0.);
        if (recipe_is(t, "top")) z = d3(0., 1., 0.);
        D3 to = dcross(x, z);
        double a = real(&b, "tilt", 0.) * M_PI / 180.;
        // A camera that looks down a little sees up lean away from it.
        D3 up = dsub(dmul(z, cos(a)), dmul(to, sin(a))), near = dadd(dmul(to, cos(a)), dmul(z, sin(a)));
        c.seen = true;
        ADD(c.ways, x); ADD(c.ways, up); ADD(c.ways, near);
        double p[3] = {0., 0., 0.};
        if (has(&b, "at")) row(s, got(&b, "at"), "solid.clay() `at`", "(x, y) or (x, y, depth): the place on the picture that is (0, 0, 0)", 2, 3, p);
        c.at = d3(p[0], p[1], p[2]);
    } else if (has(&b, "at") || has(&b, "tilt")) star_fail(s, "solid.clay() `at` and `tilt` are of a picture: say which side it shows, seen=\"front\"");
    return done(s, &c, NULL, 0);
}
Val call_on_ball(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "ball", 2, "at", "r", "rot", "join", "cut", "mark", "both");
    RClay c = clay_of(s, self); RClayStep o = {.is = CLAY_IS_BALL}; Val v = got(&b, "r"); double r[3];
    ADD(o.at, one_spot(&b, &c, "at"));
    if (numeric(v)) r[0] = r[1] = r[2] = num(s, v, "ball() `r`"); else row(s, v, "ball() `r`", c.seen ? "a radius, or three: across, up, in depth" : "a radius, or three: x, y, z", 3, 3, r);
    if (!BAD && !(r[0] > 0. && r[1] > 0. && r[2] > 0.)) star_fail(s, "ball() `r` should be above zero");
    ADD(o.by, d3(r[0] * c.unit, r[1] * c.unit, r[2] * c.unit));
    o.ways = ways(s, &c);
    if (has(&b, "rot")) {
        // One number turns it in the picture, three about its own ways.
        Val t = got(&b, "rot"); double a[3] = {0., 0., 0.}; D3 w[3];
        if (numeric(t)) a[2] = num(s, t, "ball() `rot`"); else row(s, t, "ball() `rot`", "degrees, or three: about right, up and depth", 3, 3, a);
        for (size_t k = 0; k < 3; k++) w[k] = way(&c, k);
        for (size_t k = 0; k < 3; k++) { double cs = cos(a[k] * M_PI / 180.), sn = sin(a[k] * M_PI / 180.); size_t i = (k + 1) % 3, j = (k + 2) % 3; D3 p = dadd(dmul(w[i], cs), dmul(w[j], sn)), q = dsub(dmul(w[j], cs), dmul(w[i], sn)); w[i] = p; w[j] = q; }
        o.ways = (D3s){0};
        for (size_t k = 0; k < 3; k++) ADD(o.ways, w[k]);
    }
    common(&b, &c, &o, true, true);
    return BAD ? WRONG_ : put_in(&b, &c, &o);
}
Val call_on_limb(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "limb", 1, "pts", "join", "cut", "mark", "both", "up", "strands", "deep", "seed");
    RClay c = clay_of(s, self); RClayStep o = {.is = CLAY_IS_LIMB}; const Val *p; size_t n = 0;
    if (!star_items(s, got(&b, "pts"), &p, &n)) return WRONG_;
    if (n < 2) STOP("limb() takes two places or more, each with how thick it is there: [(x, y, z, r), ..]");
    for (size_t i = 0; i < n && !BAD; i++) {
        double x[6] = {0.};
        size_t k = row(s, p[i], "limb() `pts`", c.seen ? "(x, y, depth, r) or (x, y, depth, r across, r in depth, degrees turned)" : "(x, y, z, r) or (x, y, z, r across, r towards up=, degrees turned)", 4, 6, x);
        if (k == 4) x[4] = x[3];
        if (!BAD && !(x[3] > 0. && x[4] > 0.)) star_fail(s, "limb() place %i is %g thick: above zero", (int64_t)i + 1, least(x[3], x[4]));
        ADD(o.at, placed(&c, x)); ADD(o.by, d3(x[3] * c.unit, x[4] * c.unit, x[5]));
    }
    for (size_t i = 1; i < o.at.n && !BAD; i++) if (dlen(dsub(o.at.p[i], o.at.p[i - 1])) < 1e-9) star_fail(s, "limb() places %i and %i are the same", (int64_t)i, (int64_t)i + 1);
    o.ways = ways(s, &c);
    if (has(&b, "up")) { D3 up = three(&b, "up", d3(0., 0., 1.)); if (!(dlen(up) > 0.)) star_fail(s, "limb() `up` is no way"); o.ways = (D3s){0}; ADD(o.ways, way(&c, 0)); ADD(o.ways, way(&c, 1)); ADD(o.ways, dmul(up, 1. / most(dlen(up), 1e-30))); }
    o.strands = has(&b, "strands") ? count(&b, "strands", 0, 2) : 0; if (o.strands > 400) star_fail(s, "limb() `strands` are 400 at most");
    if (has(&b, "deep")) o.deep = call_above(&b, "deep", 1.) * c.unit;
    o.seed = call_seeded(&b);
    common(&b, &c, &o, true, true);
    return BAD ? WRONG_ : put_in(&b, &c, &o);
}
Val call_on_flap(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "flap", 2, "outline", "t", "bulge", "join", "cut", "mark", "both");
    RClay c = clay_of(s, self); RClayStep o = {.is = CLAY_IS_FLAP, .thick = call_above(&b, "t", 1.) * c.unit};
    o.at = spots(s, &c, got(&b, "outline"), "flap() `outline`", NULL);
    if (!BAD && (o.at.n < 3 || o.at.n > 200)) star_fail(s, "flap() `outline` takes 3 to 200 places round it");
    if (has(&b, "bulge")) o.more = spots(s, &c, got(&b, "bulge"), "flap() `bulge`", NULL);
    o.ways = ways(s, &c);
    // Without a picture it lies the way its outline does.
    if (!c.seen && !BAD) {
        D3 n = {0}, x;
        for (size_t i = 0; i < o.at.n; i++) n = dadd(n, dcross(dsub(o.at.p[i], o.at.p[0]), dsub(o.at.p[(i + 1) % o.at.n], o.at.p[0])));
        if (!(dlen(n) > 0.)) STOP("flap() `outline` has no inside: its places lie on one line");
        n = dmul(n, 1. / dlen(n)); x = dcross(fabs(n.c[2]) < 0.9 ? d3(0., 0., 1.) : d3(0., 1., 0.), n); x = dmul(x, 1. / dlen(x));
        o.ways = (D3s){0}; ADD(o.ways, x); ADD(o.ways, dcross(n, x)); ADD(o.ways, n);
    }
    common(&b, &c, &o, true, true);
    return BAD ? WRONG_ : put_in(&b, &c, &o);
}
Val call_on_meld(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "meld", 1, "of", "at", "rot", "m", "join", "cut", "keep", "mark");
    RClay c = clay_of(s, self); RClayStep o = {.is = CLAY_IS_MELD, .of = call_some(s, got(&b, "of"), "meld() `of`")};
    // `at` as places are written in this clay; `rot` about the solid's own (0, 0, 0).
    Xf xf, none = xf_none();
    if (has(&b, "m")) xf = call_place(&b); else { D3 rot = three(&b, "rot", (D3){0}); xf = xf_at(has(&b, "at") ? one_spot(&b, &c, "at") : (D3){0}, rot); }
    common(&b, &c, &o, true, true);
    if (flag(&b, "keep", false)) o.how = 2;
    if (BAD) return WRONG_;
    if (!recipe_same(recipe_way_Xf(), &xf, &none)) for (size_t i = 0; i < o.of.n; i++) o.of.p[i] = solid_of(s, (RSolid){.is = SOLID_MOVED, .moved = {o.of.p[i], xf}});
    return done(s, &c, &o, 1);
}
// What is narrower than the points stand apart comes out as blocks, and nothing else would tell.
static void shows(Star *s, const RClay *c, const char *what, double narrow) {
    if (!BAD && c->fine > 0. && narrow < 0.9 * c->fine)
        star_fail(s, "%s %g m to each side at its narrowest, and solid.clay(fine=%g) sets points %g m apart: it would come out as blocks. fine=%g shows it; without fine= it is chosen for the narrowest stroke", what, narrow, c->fine, c->fine, most(floor(narrow / 1.8 * 1e5) / 1e5, 1e-5));
}
Val call_on_draw(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "draw", 1, "lines", "wide", "high", "taper", "mark", "both");
    RClay c = clay_of(s, self); const Val *p; size_t n = 0; double taper = call_share(&b, "taper", 0.5);
    if (!star_items(s, got(&b, "lines"), &p, &n)) return WRONG_;
    if (!n) STOP("draw() takes places a line goes through, or a list of (wide, high, places)");
    bool one = false;
    { const Val *q; size_t m = 0; if ((p[0].kind == V_TUPLE || p[0].kind == V_LIST) && star_items(s, p[0], &q, &m) && m && numeric(q[0]) && !(m == 3 && !numeric(q[2]))) one = true; }
    Val whole = got(&b, "lines"); const Val *l = one ? &whole : p; Val out = self;
    RClayStep base = {.is = CLAY_IS_DRAW, .taper = taper, .ways = ways(s, &c)};
    common(&b, &c, &base, false, false);
    for (size_t i = 0; i < (one ? 1 : n) && !BAD; i++) {
        RClayStep o = base; double w = 0., h = 0.; Val at = l[i]; const Val *q; size_t m = 0; bool flat = false;
        if (!star_items(s, at, &q, &m)) return WRONG_;
        if (m == 3 && numeric(q[0]) && !numeric(q[2])) { w = num(s, q[0], "draw() wide"); h = num(s, q[1], "draw() high"); at = q[2]; }
        else { if (!has(&b, "wide") || !has(&b, "high")) STOP("draw() needs how wide a line is to each side and how high it stands out, below 0 for a groove: draw(places, wide=.004, high=-.002)"); }
        if (has(&b, "wide")) { double x = real(&b, "wide", 0.); if (!(w > 0.)) w = x; }
        if (has(&b, "high")) { double x = real(&b, "high", 0.); if (h == 0.) h = x; }
        if (!BAD && !(w > 0.)) star_fail(s, "draw() `wide` should be above zero, is %g", w);
        if (!BAD && fabs(h) > w * 0.9) star_fail(s, "draw() line %i is %g wide to each side and %g high: at most 0.9 of its width; a limb() stands out farther", (int64_t)i + 1, w, h);
        shows(s, &c, "draw() is", w * c.unit);
        o.at = spots(s, &c, at, "draw() places", &flat);
        if (!BAD && !o.at.n) star_fail(s, "draw() line %i has no places", (int64_t)i + 1);
        o.cast = flat;
        o.wide = (RD2Opt){true, {{w * c.unit, w * c.unit}}}; o.high = (RD2Opt){true, {{h * c.unit, h * c.unit}}};
        if (BAD) return WRONG_;
        out = put_in(&b, &c, &o);
        if (BAD) return WRONG_;
        c = ((const RShape *)out.host->of)->solid->model->clay;
    }
    return BAD ? WRONG_ : out;
}
static Val strewn(Bound *b, Val self, bool tufts) {
    Star *s = b->s; RClay c = clay_of(s, self); RClayStep o = {.is = tufts ? CLAY_IS_TUFTS : CLAY_IS_STROKES}; const Val *p; size_t n = 0;
    double u = c.unit; Val l = got(b, "long");
    o.wide = ranged(b, &c, "wide", 0., 0., u, 0.); o.high = ranged(b, &c, "high", 0., 0., u, tufts ? 0. : -1e30);
    // Pits: 0, or 0 to 0.
    const Val *two; size_t both = 0;
    if (!tufts && !numeric(l) && has(b, "long") && (!star_items(s, l, &two, &both) || both != 2 || !numeric(two[0]) || !numeric(two[1]) || num(s, two[0], "long") != 0. || num(s, two[1], "long") != 0.)) both = 0;
    if (both || (numeric(l) && !tufts && num(s, l, "long") == 0.)) o.long_ = (RD2Opt){true, {{0., 0.}}}; else o.long_ = ranged(b, &c, "long", 0., 0., u, 0.);
    if (!BAD && !tufts && most(fabs(o.high.v.c[0]), fabs(o.high.v.c[1])) > 0.9 * least(o.wide.v.c[0], o.wide.v.c[1])) star_fail(s, "strokes() up to %g high or deep and as narrow as %g to each side: at most 0.9 of the narrowest; tufts() stand out", most(fabs(o.high.v.c[0]), fabs(o.high.v.c[1])) / u, least(o.wide.v.c[0], o.wide.v.c[1]) / u);
    shows(s, &c, tufts ? "tufts() are" : "strokes() are", least(o.wide.v.c[0], o.wide.v.c[1]));
    if (has(b, "n")) { double many = real(b, "n", 1.); if (!among(many, 1., 400000.) || floor(many) != many) star_fail(s, "%s should be a whole number from 1 to 400000, not %g", call_what(b, "n"), many); else o.n = (uint32_t)many; }
    // On a picture down is more, as for places.
    #define WAY(y) (c.seen ? dsub(dadd(dmul(way(&c, 0), y[0]), dmul(way(&c, 2), y[2])), dmul(way(&c, 1), y[1])) : d3(y[0], y[1], y[2]))
    if (has(b, "along")) {
        Val a = got(b, "along"); double z[3];
        if (call_tried(s, a, z, 3)) { ADD(o.at, d3(0., 0., 0.)); ADD(o.by, WAY(z)); }
        else {
            if (!star_items(s, a, &p, &n)) return WRONG_;
            for (size_t i = 0; i < n && !BAD; i++) {
                const Val *q; size_t m = 0;
                if (!star_items(s, p[i], &q, &m)) return WRONG_;
                if (m != 2) STOP("%s is one way (x, y, z), or [(place, way or the place it goes to), ..] with ways as places are written", call_what(b, "along"));
                double x[3] = {0.}, y[3] = {0.};
                row(s, q[0], "along: a place", "(x, y, z)", c.seen ? 2 : 3, 3, x);
                size_t k = row(s, q[1], "along: a way", "(x, y, z)", c.seen ? 2 : 3, 3, y);
                (void)k;
                D3 to = WAY(y);
                if (!BAD && !(dlen(to) > 0.)) star_fail(s, "along: way %i is none", (int64_t)i + 1);
                ADD(o.at, placed(&c, x)); ADD(o.by, to);
            }
        }
    }
    o.spread = within(real(b, "spread", 20.), 0., 180.); o.curl = real(b, "curl", 0.); o.patchy = call_share(b, "patchy", 0.); o.seed = call_seeded(b);
    if (has(b, "within")) {
        D3s w = spots(s, &c, got(b, "within"), "within", NULL);
        if (!BAD && w.n != 2) star_fail(s, "%s is two corners of a box", call_what(b, "within"));
        if (!BAD) {
            D3 lo, hi;
            for (size_t k = 0; k < 3; k++) { lo.c[k] = least(w.p[0].c[k], w.p[1].c[k]); hi.c[k] = most(w.p[0].c[k], w.p[1].c[k]); if (c.seen && fabs(way(&c, 2).c[k]) > 0.9 && hi.c[k] - lo.c[k] < 1e-9) { lo.c[k] = -1e6; hi.c[k] = 1e6; } }
            ADD(o.within, lo); ADD(o.within, hi);
        }
    }
    if (has(b, "where")) ADD(o.where, call_on_skin(s, got(b, "where"), call_what(b, "where")));
    if (tufts) { o.lift = within(real(b, "lift", 0.25), 0., 2.); o.strands = has(b, "strands") ? count(b, "strands", 0, 2) : 0; if (o.strands > 400) star_fail(s, "tufts() `strands` are 400 at most"); if (has(b, "deep")) o.deep = call_above(b, "deep", 1.) * u; }
    common(b, &c, &o, tufts, false);
    return BAD ? WRONG_ : done(s, &c, &o, 1);
}
Val call_on_strokes(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "strokes", 3, "wide", "high", "long", "n", "along", "spread", "curl", "patchy", "within", "where", "seed", "mark");
    return strewn(&b, self, false);
}
Val call_on_tufts(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "tufts", 3, "wide", "high", "long", "n", "along", "spread", "curl", "patchy", "within", "where", "seed", "mark", "lift", "strands", "deep", "join");
    return strewn(&b, self, true);
}
Val call_on_soften(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "soften", 2, "at", "by");
    RClay c = clay_of(s, self); RClayStep o = {.is = CLAY_IS_SOFTEN}; const Val *p; size_t n = 0; double by = call_above(&b, "by", 1.) * c.unit;
    if (!star_items(s, got(&b, "at"), &p, &n)) return WRONG_;
    if (!n) STOP("soften() takes places with how far round each: [(x, y, z, r), ..]");
    for (size_t i = 0; i < n && !BAD; i++) {
        double x[4] = {0.};
        row(s, p[i], "soften() `at`", c.seen ? "(x, y, depth, r)" : "(x, y, z, r)", 4, 4, x);
        if (!BAD && !(x[3] > 0.)) star_fail(s, "soften() place %i reaches %g: above zero", (int64_t)i + 1, x[3]);
        ADD(o.at, placed(&c, x)); ADD(o.by, d3(x[3] * c.unit, by, 0.));
    }
    return done(s, &c, &o, 1);
}
Val call_on_pull(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "pull", 1, "pairs", "reach");
    RClay c = clay_of(s, self); RClayStep o = {.is = CLAY_IS_PULL, .reach = has(&b, "reach") ? call_above(&b, "reach", 1.) * c.unit : 0.}; const Val *p; size_t n = 0;
    if (!star_items(s, got(&b, "pairs"), &p, &n)) return WRONG_;
    if (!n || n > 1000) STOP("pull() takes 1 to 1000 pairs of places: [((x, y, z), (where it goes)), ..]; a pair of the same place holds it still");
    for (size_t i = 0; i < n && !BAD; i++) {
        bool flat = false;
        D3s two = spots(s, &c, p[i], "pull(): a pair", &flat);
        if (!BAD && two.n != 2) star_fail(s, "pull() pair %i has %i places, not 2", (int64_t)i + 1, (int64_t)two.n);
        if (BAD || !two.p) break;
        ADD(o.at, two.p[0]); ADD(o.by, two.p[1]); ADD(o.more, d3(flat, 0., 0.));
        o.cast |= flat;
    }
    if (o.cast) o.ways = ways(s, &c); else o.more = (D3s){0};
    return done(s, &c, &o, 1);
}
