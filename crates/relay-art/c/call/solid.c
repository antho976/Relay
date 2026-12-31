// src/star_solid.rs: shapes as values, worked on by cutting, joining, bevelling and bending; each call wraps one more step round.
#include <strings.h>
#include "others/brought.h"
#include "call/clothes.h"
#include "crack/stuff.h"

static Text show_solid(Star *s, Val v) { return recipe_words(call_say(s, "solid(%s)", recipe_shape_name(v.host->of))); }
Val call_solid(Star *s, RShape shape) { return !call_bearable(s, recipe_way_RShape(), &shape) ? WRONG_ : star_host(s, &call_SOLID, NEW(RShape, shape)); }
RShape call_shape(Star *s, Val v, const char *what) {
    const RShape *o = held(v, &call_SOLID);
    if (o) return *o;
    star_fail(s, "%s should be a solid, such as solid.box((1, 1, 1)), not %y `%v`", what, v, v);
    return (RShape){0};
}
static RShape me(Val self) { return *(const RShape *)self.host->of; }
Val call_set(Star *s, RShape shape, Bound *b) {
    Xf xf = call_place(b), none = xf_none();
    if (BAD) return WRONG_;
    return recipe_same(recipe_way_Xf(), &xf, &none) ? call_solid(s, shape) : STEP(SOLID_MOVED, moved, shape, xf);
}

// ---- what they read alike
static double more(Star *s, double v, const char *what) { if (!(v > 0.)) star_fail(s, "%s should be above zero, is %g", what, v); return v; }
static double more_of(Star *s, Val v, const char *what) { return more(s, num(s, v, what), what); }
/// A size in metres, or none for one that suits the body.
static RRealOpt sized(Bound *b, const char *n) { return has(b, n) ? (RRealOpt){true, more_of(b->s, got(b, n), call_what(b, n))} : (RRealOpt){0}; }
uint8_t call_axis(Bound *b, const char *n, const char *or) {
    Text t = text(b, n, or);
    if (recipe_is(t, "x")) return 0;
    if (recipe_is(t, "y")) return 1;
    if (!recipe_is(t, "z")) star_fail(b->s, "%s should be \"x\", \"y\" or \"z\", not %q", call_what(b, n), t);
    return 2;
}
static RU8Opt grain(Bound *b) { return has(b, "grain") ? (RU8Opt){true, call_axis(b, "grain", "x")} : (RU8Opt){0}; }
uint32_t call_seeded(Bound *b) { return count(b, "seed", 1, 0) % 1000000; }
double call_share(Bound *b, const char *n, double usual) {
    double v = real(b, n, usual);
    if (!among(v, 0., 1.)) star_fail(b->s, "%s is from 0 to 1, not %g", call_what(b, n), v);
    return v;
}
static RU32Opt many(Bound *b, const char *n, uint32_t most_) { if (!has(b, n)) return (RU32Opt){0}; uint32_t k = count(b, n, 1, 1); return (RU32Opt){true, k > most_ ? most_ : k}; }

// ---- cut, join, keep
/// Where a lathe's profile stops off the axis, and does not come round to where it began.
static const double *left_open(const RShape *o) {
    while (o->is == SHAPE_SOLID) { if (o->solid->is == SOLID_MOVED) o = &o->solid->moved.of; else if (o->solid->is == SOLID_WARP) o = &o->solid->warp.of; else return NULL; }
    if (o->is != SHAPE_LATHE || !o->lathe.prof.n) return NULL;
    const double *a = o->lathe.prof.p[0].c, *b = o->lathe.prof.p[o->lathe.prof.n - 1].c;
    if (hypot(a[0] - b[0], a[1] - b[1]) < 1e-9) return NULL;
    return fabs(a[0]) > 1e-6 ? a : fabs(b[0]) > 1e-6 ? b : NULL;
}
static RShape closed(Star *s, Val v, const char *what, const char *how) {
    RShape o = call_shape(s, v, what); const double *p = BAD ? NULL : left_open(&o);
    if (p) star_fail(s, "%s is a lathe left open at (%g, %g), so %s() cannot tell its inside: begin and end its profile on the axis, (0, z), or for a ring end it on its first point again", what, p[0], p[1], how);
    return o;
}
typedef struct { D3 lo, hi; bool any; } Takes;
static void in_room(Takes *r, const Xf *lies, double x, double y, double z) {
    const V3 at = xf_point(lies, v3((float)x, (float)y, (float)z));
    for (size_t k = 0; k < 3; k++) { const double p = (double)at.c[k]; r->lo.c[k] = r->any ? least(r->lo.c[k], p) : p; r->hi.c[k] = r->any ? most(r->hi.c[k], p) : p; }
    r->any = true;
}
/// The room a plain shape takes at most, off its numbers alone; false where they do not tell it.
static bool room_of(const RShape *o, Xf lies, Takes *r) {
    while (o->is == SHAPE_SOLID) switch (o->solid->is) {
        case SOLID_MOVED: lies = xf_after(&lies, &o->solid->moved.xf); o = &o->solid->moved.of; break;
        case SOLID_BEVEL: o = &o->solid->bevel.of; break;
        case SOLID_DENSE: o = &o->solid->dense.of; break;
        case SOLID_MIX: if (recipe_is(o->solid->mix.how, "join")) { for (size_t i = 0; i < o->solid->mix.with.n; i++) if (!room_of(&o->solid->mix.with.p[i], lies, r)) return false; } o = &o->solid->mix.of; break;
        default: return false;
    }
    double x = 0., y = 0., lo = 0., hi = 0.;
    switch (o->is) {
        case SHAPE_BOX: x = o->box.size.c[0] / 2.; y = o->box.size.c[1] / 2.; hi = o->box.size.c[2] / 2.; lo = -hi; break;
        case SHAPE_LATHE: for (size_t i = 0; i < o->lathe.prof.n; i++) { const double *p = o->lathe.prof.p[i].c; x = most(x, fabs(p[0])); lo = i ? least(lo, p[1]) : p[1]; hi = i ? most(hi, p[1]) : p[1]; } y = x; break;
        case SHAPE_SHEET: for (size_t i = 0; i < o->sheet.outer.n; i++) for (int k = 0; k < 2; k++) in_room(r, &lies, o->sheet.outer.p[i].c[0], o->sheet.outer.p[i].c[1], k ? o->sheet.t : 0.); return r->any;
        case SHAPE_TUBE: for (size_t i = 0; i < o->tube.pts.n; i++) {
            const double *p = o->tube.pts.p[i].c, by = o->tube.radii.n ? o->tube.radii.p[i < o->tube.radii.n ? i : 0] : 0.;
            for (int k = 0; k < 8; k++) in_room(r, &lies, p[0] + (k & 1 ? by : -by), p[1] + (k & 2 ? by : -by), p[2] + (k & 4 ? by : -by));
        } return r->any;
        default: return false;
    }
    for (int k = 0; k < 8; k++) in_room(r, &lies, k & 1 ? x : -x, k & 2 ? y : -y, k & 4 ? hi : lo);
    return true;
}
/// What cuts nothing leaves a solid as it was, and nothing else would tell.
static void misses(Star *s, const RSolidMix *o) {
    Takes own = {0};
    if (!room_of(&o->of, xf_none(), &own)) return;
    for (size_t i = 0; i < o->with.n; i++) {
        Takes r = {0}; double off = 0.;
        if (!room_of(&o->with.p[i], xf_none(), &r)) continue;
        for (size_t k = 0; k < 3; k++) { const double d = most(0., most(r.lo.c[k] - own.hi.c[k], own.lo.c[k] - r.hi.c[k])); off += d * d; }
        if (!(off > 1e-10)) continue;
        #define P(p) p.c[0], p.c[1], p.c[2]
        ADD(store(s)->recipe.warnings, (RWarning){here(s), recipe_words(call_say(s, "cut() cuts nothing: what it takes away lies %.3g m off the solid, from (%.3g, %.3g, %.3g) to (%.3g, %.3g, %.3g) m, and the solid from (%.3g, %.3g, %.3g) to (%.3g, %.3g, %.3g)", sqrt(off), P(r.lo), P(r.hi), P(own.lo), P(own.hi))),
            recipe_words("move it in: at= is its middle, in the solid's own metres before the solid is moved")});
        #undef P
        return;
    }
}
static Val mixed(Star *s, Val self, const Val *a, const char *how) {
    const Val *p; size_t n = 0; RSolidMix o = {.how = recipe_words(how)};
    if (!star_items(s, a[0], &p, &n)) return WRONG_;
    if (!n) STOP("%s() needs another solid", how);
    o.of = closed(s, self, call_say(s, "what %s() is asked of", how), how);
    for (size_t i = 0; i < n && !BAD; i++) ADD(o.with, closed(s, p[i], call_say(s, "what %s() takes", how), how));
    if (!BAD && !strcmp(how, "cut")) misses(s, &o);
    return call_solid(s, solid_of(s, (RSolid){.is = SOLID_MIX, .mix = o}));
}
CALL(do_cut) { UNUSED_; return mixed(s, self, a, "cut"); }
CALL(do_join) { UNUSED_; return mixed(s, self, a, "join"); }
CALL(do_keep) { UNUSED_; return mixed(s, self, a, "keep"); }

// ---- moved, mirrored, bent
CALL(do_move) {
    UNUSED_;
    OPTIONS(b, "move", 0, "at", "rot", "scale", "m");
    D3 scale = d3(1., 1., 1.);
    if (has(&b, "scale")) { Val v = got(&b, "scale"); if (numeric(v)) { double x = num(s, v, "scale"); scale = d3(x, x, x); } else scale = vec3(s, v, "move() `scale`"); }
    if (scale.c[0] == 0. || scale.c[1] == 0. || scale.c[2] == 0.) star_fail(s, "move() `scale` should not be zero");
    Xf at = call_place(&b), by = xf_scale(scale);
    return STEP(SOLID_MOVED, moved, me(self), xf_after(&at, &by));
}
CALL(do_mirror) {
    UNUSED_;
    OPTIONS(b, "mirror", 0, "axis", "weld", "keep");
    if (flag(&b, "weld", false)) {
        Text keep = call_one_of(&b, "keep", "+", (const char *const[]){"+", "-"}, 2);
        ROpHalves h = {me(self), call_axis(&b, "axis", "x"), recipe_is(keep, "+") ? 1 : -1};
        return call_model(s, (ROp){.is = OP_HALVES, .halves = h});
    }
    D3 by = d3(1., 1., 1.);
    by.c[call_axis(&b, "axis", "x")] = -1.;
    return STEP(SOLID_MOVED, moved, me(self), xf_scale(by));
}
static Val warped(Star *s, Val self, const Val *a, const char *how, double first) {
    static const char *const N[] = {"amount", "axis", "start", "end"};
    BOUND(b);
    if (!star_bind(s, &b, how, N, COUNT(N), 1, a[0], a[1])) return WRONG_;
    bool bend = !strcmp(how, "bend"); RSolidWarp o = {.of = me(self), .how = recipe_words(how)};
    o.amount = real(&b, "amount", first);
    if (strcmp(how, "taper")) call_turned(s, o.amount, call_say(s, "%s() `amount`", how));
    else if (o.amount < 0.) star_fail(s, "taper() `amount` is how wide its far end is against its near one: .5 half, 0 a point, not %g", o.amount);
    if (bend && (o.amount == 0. || fabs(o.amount) > 360.)) star_fail(s, "bend() is by up to 360 degrees and not 0, is %g", o.amount);
    o.axis = call_axis(&b, "axis", bend ? "x" : "z");
    o.from = maybe(&b, "start");
    o.to = maybe(&b, "end");
    return call_solid(s, solid_of(s, (RSolid){.is = SOLID_WARP, .warp = o}));
}
CALL(do_bend) { UNUSED_; return warped(s, self, a, "bend", 0.); }
CALL(do_twist) { UNUSED_; return warped(s, self, a, "twist", 0.); }
CALL(do_taper) { UNUSED_; return warped(s, self, a, "taper", 1.); }

// ---- edges, walls, fewer or more triangles
CALL(do_bevel) {
    UNUSED_;
    OPTIONS(b, "bevel", 1, "r", "seg", "sharp", "within");
    RSolidBevel o = {.of = me(self)};
    if (has(&b, "within")) {
        D3s c = call_points3(s, got(&b, "within"), "bevel() `within`");
        if (c.n != 2) star_fail(s, "bevel() `within` is two corners of a box");
        if (BAD) return WRONG_;
        o.within.is = true;
        for (int k = 0; k < 3; k++) { o.within.v.c[0].c[k] = least(c.p[0].c[k], c.p[1].c[k]); o.within.v.c[1].c[k] = most(c.p[0].c[k], c.p[1].c[k]); }
    }
    o.r = more(s, real(&b, "r", 0.), "bevel() `r`");
    o.seg = count(&b, "seg", 2, 1);
    if (o.seg > 16) o.seg = 16;
    o.sharp = real_from(&b, "sharp", 35., 5., 175.);
    return call_solid(s, solid_of(s, (RSolid){.is = SOLID_BEVEL, .bevel = o}));
}
CALL(do_thicken) {
    UNUSED_;
    double t = num(s, a[0], "thicken() `t`");
    if (t == 0.) star_fail(s, "thicken() `t` should not be zero");
    return STEP(SOLID_THICKEN, thicken, me(self), t);
}
CALL(do_smooth) {
    UNUSED_;
    OPTIONS(b, "smooth", 0, "steps", "sharp");
    uint32_t steps = count(&b, "steps", 1, 1); double sharp = real(&b, "sharp", 180.);
    return STEP(SOLID_SMOOTH, smooth, me(self), steps > 5 ? 5 : steps, sharp);
}
static uint32_t as_u32(double x) { return x >= 4294967295. ? UINT32_MAX : x > 0. ? (uint32_t)x : 0; }
CALL(do_fewer) {
    UNUSED_;
    OPTIONS(b, "fewer", 0, "tris", "error");
    double tris = real(&b, "tris", 0.), error = real(&b, "error", 0.);
    if (tris <= 0. && error <= 0.) star_fail(s, "fewer() needs `tris` or `error`");
    return STEP(SOLID_FEWER, fewer, me(self), as_u32(tris), most(error, 0.), NULL);
}
/// Rows of faces laid anew, where fewer() leaves some of those there are.
CALL(do_retopo) {
    UNUSED_;
    OPTIONS(b, "retopo", 1, "tris", "loops", "mirror", "sharp", "curve");
    RRows o = {.sharp = real(&b, "sharp", 40.), .curve = real(&b, "curve", 1.)};
    const double tris = real(&b, "tris", 0.);
    if (!BAD && !among(tris, 24., 100000.)) star_fail(s, "retopo() `tris` is 24 to 100000, not %g; more than that is no game mesh: fewer(tris=)", tris);
    if (!BAD && !among(o.sharp, 5., 180.)) star_fail(s, "retopo() `sharp` is 5 to 180 degrees, not %g: an edge that turns by more stays one", o.sharp);
    if (!BAD && !among(o.curve, 0., 2.)) star_fail(s, "retopo() `curve` is 0 (faces alike everywhere) to 2 (much finer where it is round), not %g", o.curve);
    if (has(&b, "mirror")) {
        const Text t = text(&b, "mirror", "auto");
        if (recipe_is(t, "none")) o.halves = 8;
        else if (!recipe_is(t, "auto")) for (size_t i = 0; i < t.n && !BAD; i++) {
            if (t.p[i] < 'x' || t.p[i] > 'z') star_fail(s, "retopo() `mirror` is \"auto\", \"none\", or the sides that are to be alike, \"x\" or \"xy\", not %q", t);
            else o.halves |= (uint8_t)(1 << (t.p[i] - 'x'));
        }
    }
    if (has(&b, "loops")) {
        const Val *p; size_t n = 0;
        if (!star_items(s, got(&b, "loops"), &p, &n)) return WRONG_;
        for (size_t i = 0; i < n && !BAD; i++) {
            const Val *q; size_t two_ = 0;
            if (!star_items(s, p[i], &q, &two_)) return WRONG_;
            if (two_ != 2) STOP("retopo() `loops` are places with how far out rows go round them: [((0, -.1, 1.6), .02), ..]");
            RRing r = {vec3(s, q[0], "retopo() `loops`"), num(s, q[1], "retopo() `loops`")};
            if (!BAD && !(r.r > 0.)) star_fail(s, "how far out retopo() `loops` go is above zero, not %g", r.r);
            ADD(o.loops, r);
        }
        if (o.loops.n > 64) STOP("retopo() takes 64 `loops` at most, not %i", (int64_t)o.loops.n);
    }
    if (BAD) return WRONG_;
    return STEP(SOLID_FEWER, fewer, me(self), as_u32(tris), 0., NEW(RRows, o));
}
CALL(do_dense) { UNUSED_; double edge = more_of(s, a[0], "dense() `edge`"); return STEP(SOLID_DENSE, dense, me(self), edge); }
CALL(do_burst) {
    UNUSED_;
    OPTIONS(b, "burst", 0, "open", "petals", "start", "seed");
    RTorn t = {.open = real(&b, "open", 95.)};
    if (!among(t.open, 5., 170.)) star_fail(s, "burst() `open` is 5 to 170 degrees, is %g", t.open);
    t.petals = count(&b, "petals", 7, 2);
    if (t.petals > 40) t.petals = 40;
    t.start = call_share(&b, "start", 0.35);
    t.seed = call_seeded(&b);
    return STEP(SOLID_BURST, burst, me(self), t);
}
CALL(do_rough) {
    UNUSED_;
    OPTIONS(b, "rough", 2, "amount", "size", "seed");
    double amount = real(&b, "amount", 0.), size = more(s, real(&b, "size", 1.), "rough() `size`"), seed = fabs(real(&b, "seed", 1.));
    return STEP(SOLID_ROUGH, rough, me(self), amount, size, seed >= 18446744073709551615. ? UINT64_MAX : (uint64_t)seed);
}

// ---- sculpted
/// One more thing sculpted: straight after another, both are done in one go.
static Val sculpted_all(Star *s, Val self, RRealOpt fine, const RStep *more, size_t n) {
    RShape of = me(self);
    if (BAD) return WRONG_;
    RSculpt o = {.of = of, .fine = fine, .share = 1};
    if (of.is == SHAPE_SOLID && of.solid->is == SOLID_SCULPT) {
        const RSculpt *was = of.solid->sculpt;
        o = *was;
        o.steps = (RSteps){0};
        for (size_t i = 0; i < was->steps.n; i++) ADD(o.steps, was->steps.p[i]);
        if (was->fine.is && fine.is) o.fine.v = least(was->fine.v, fine.v); else if (!was->fine.is) o.fine = fine;
    }
    for (size_t i = 0; i < n; i++) ADD(o.steps, more[i]);
    return call_solid(s, solid_of(s, (RSolid){.is = SOLID_SCULPT, .sculpt = NEW(RSculpt, o)}));
}
static Val sculpted(Bound *b, Val self, RStep one) { const RRealOpt fine = sized(b, "fine"); return sculpted_all(b->s, self, fine, &one, 1); }
Val call_sculpted(Star *s, Val self, const RStep *more, size_t n) { return sculpted_all(s, self, (RRealOpt){0}, more, n); }
Text call_listed(Star *s, const char *const *p, size_t n) { const char *t = n ? p[0] : ""; for (size_t i = 1; i < n; i++) t = call_say(s, "%s, %s", t, p[i]); return recipe_words(t); }
CALL(do_weather) {
    UNUSED_;
    static const char *const ALL[] = {"stone", "wood", "metal", "clay"};
    OPTIONS(b, "weather", 1, "what", "age", "seed", "scale", "grain", "fine");
    RStepWeather o = {.what = text(&b, "what", "stone")}; size_t k = 0;
    if (BAD) return WRONG_;
    while (k < 4 && !recipe_is(o.what, ALL[k])) k++;
    if (k == 4) { const char *near = star_nearest(s, o.what, ALL, 4); if (near) STOP("weather() is for %t, not %q; did you mean %q?", call_listed(s, ALL, 4), o.what, recipe_words(near)); STOP("weather() is for %t, not %q", call_listed(s, ALL, 4), o.what); }
    o.age = call_share(&b, "age", 0.6); o.scale = more(s, real(&b, "scale", 1.), "weather() `scale`"); o.grain = grain(&b); o.seed = call_seeded(&b);
    return sculpted(&b, self, (RStep){.is = STEP_WEATHER, .weather = o});
}
CALL(do_worn) {
    UNUSED_;
    OPTIONS(b, "worn", 0, "r", "uneven", "seed", "fine");
    RStepWorn o; o.r = sized(&b, "r"); o.uneven = call_share(&b, "uneven", 0.7); o.seed = call_seeded(&b);
    return sculpted(&b, self, (RStep){.is = STEP_WORN, .worn = o});
}
CALL(do_chips) {
    UNUSED_;
    OPTIONS(b, "chips", 0, "n", "size", "seed", "fine");
    RStepChips o; o.n = many(&b, "n", 400); o.size = sized(&b, "size"); o.seed = call_seeded(&b);
    return sculpted(&b, self, (RStep){.is = STEP_CHIPS, .chips = o});
}
CALL(do_snap) {
    UNUSED_;
    OPTIONS(b, "snap", 2, "at", "way", "rough", "grain", "seed", "fine");
    RStepSnap o; o.way = three(&b, "way", d3(1., 0., 0.));
    if (o.way.c[0] == 0. && o.way.c[1] == 0. && o.way.c[2] == 0.) star_fail(s, "snap() `way` is the way to what breaks off, such as (1, 0, 0)");
    o.at = three(&b, "at", (D3){0}); o.rough = sized(&b, "rough"); o.grain = grain(&b); o.seed = call_seeded(&b);
    return sculpted(&b, self, (RStep){.is = STEP_SNAP, .snap = o});
}
CALL(do_drips) {
    UNUSED_;
    OPTIONS(b, "drips", 0, "n", "r", "long", "pool", "seed", "fine");
    RStepDrips o; o.n = many(&b, "n", 200); o.r = sized(&b, "r"); o.long_ = call_share(&b, "long", 0.7); o.pool = real_above(&b, "pool", 0., 0.); o.seed = call_seeded(&b);
    return sculpted(&b, self, (RStep){.is = STEP_DRIPS, .drips = o});
}
CALL(do_tooled) {
    UNUSED_;
    OPTIONS(b, "tooled", 0, "deep", "wide", "seed", "fine");
    RStepTooled o; o.deep = sized(&b, "deep"); o.wide = sized(&b, "wide"); o.seed = call_seeded(&b);
    return sculpted(&b, self, (RStep){.is = STEP_TOOLED, .tooled = o});
}
CALL(do_pits) {
    UNUSED_;
    OPTIONS(b, "pits", 0, "size", "deep", "share", "seed", "fine");
    RStepPits o; o.size = sized(&b, "size"); o.deep = sized(&b, "deep"); o.share = call_share(&b, "share", 0.4); o.seed = call_seeded(&b);
    return sculpted(&b, self, (RStep){.is = STEP_PITS, .pits = o});
}
CALL(do_cracks) {
    UNUSED_;
    OPTIONS(b, "cracks", 0, "size", "deep", "share", "grain", "seed", "fine");
    RStepCracks o; o.size = sized(&b, "size"); o.deep = sized(&b, "deep"); o.share = call_share(&b, "share", 0.4); o.grain = grain(&b); o.seed = call_seeded(&b);
    return sculpted(&b, self, (RStep){.is = STEP_CRACKS, .cracks = o});
}
CALL(do_dents) {
    UNUSED_;
    OPTIONS(b, "dents", 0, "size", "deep", "share", "seed", "fine", "at", "way", "of", "grain");
    if (has(&b, "at")) {
        // Where it was hit, and as what it gives: of itself, not of a sculpted skin.
        RSolidStruck o = {.of = me(self), .stuff = text(&b, "of", "sheet"), .deep = sized(&b, "deep"), .grain = grain(&b), .seed = call_seeded(&b)}; CrackStuff stuff; const Val at = got(&b, "at"); const Val *p; size_t n = 0;
        if (has(&b, "share") || has(&b, "fine")) star_fail(s, "dents() with `at` hits it there, and takes no `share` or `fine`");
        if (!crack_stuff(o.stuff.p, o.stuff.n, &stuff)) star_fail(s, "dents() `of` is glass, wood, stone, brick, plaster or sheet, not %q", o.stuff);
        if (BAD || !star_a_list(s, at, "dents() `at`", &p, &n)) return WRONG_;
        if (n == 3 && (p[0].kind == V_INT || p[0].kind == V_NUM)) ADD(o.at, vec3(s, at, "dents() `at`"));
        else for (size_t i = 0; i < n && !BAD; i++) ADD(o.at, vec3(s, p[i], "dents() `at`"));
        if (!o.at.n || o.at.n > 200) star_fail(s, "dents() `at` is a place, (x, y, z), or a list of up to 200");
        const RRealOpt wide_ = sized(&b, "size");
        if (wide_.is) o.r = (RRealOpt){true, wide_.v / 2.};
        if (has(&b, "way")) o.way = (RD3Opt){true, three(&b, "way", d3(0., 0., -1.))};
        if (BAD) return WRONG_;
        return call_solid(s, solid_of(s, (RSolid){.is = SOLID_STRUCK, .struck = o}));
    }
    if (has(&b, "way") || has(&b, "of") || has(&b, "grain")) star_fail(s, "dents() `way`, `of` and `grain` go with `at`, where it was hit");
    RStepDents o; o.size = sized(&b, "size"); o.deep = sized(&b, "deep"); o.share = call_share(&b, "share", 0.35); o.seed = call_seeded(&b);
    return sculpted(&b, self, (RStep){.is = STEP_DENTS, .dents = o});
}
static const char *const MARKS[] = {"broken", "edge", "low", "run", "fine"};         // the last no push has: there it is how near its points lie
CALL(do_push) {
    UNUSED_;
    OPTIONS(b, "push", 1, "by", "low", "edge", "broken", "run", "fine");
    RStepPush o = {.by = call_on_skin(s, got(&b, "by"), "push() `by`")};
    if (o.by.is == FIELD_NUM && fabs(o.by.num) > 0.2) star_fail(s, "push() `by` is in metres: %g is %g cm", o.by.num, o.by.num * 100.);
    call_in_metres(s, &o.by, "push() `by`");
    for (size_t i = 0; i + 1 < COUNT(MARKS); i++) if (has(&b, MARKS[i])) ADD(o.marks, (RTextField){recipe_words(MARKS[i]), call_on_skin(s, got(&b, MARKS[i]), call_what(&b, MARKS[i]))});
    return sculpted(&b, self, (RStep){.is = STEP_PUSH, .push = o});
}
CALL(do_mark) {
    UNUSED_;
    OPTIONS(b, "mark", 2, "name", "by", "fine");
    RStepMark o = {.name = text(&b, "name", "")}; size_t k = 0;
    while (k < COUNT(MARKS) && !recipe_is(o.name, MARKS[k])) k++;
    if (k == COUNT(MARKS)) {
        // Any other word is a mark of the recipe's own, unless it reads like one of these.
        if (!o.name.n || star_nearest(s, o.name, MARKS, COUNT(MARKS))) star_fail(s, "mark() is one of %t, not %q", call_listed(s, MARKS, COUNT(MARKS)), o.name);
        RTexts *all = &store(s)->marks; bool there = false;
        for (size_t i = 0; i < all->n; i++) there = there || recipe_alike(all->p[i], o.name);
        if (!there) ADD(*all, o.name);
    }
    o.by = call_on_skin(s, got(&b, "by"), "mark() `by`");
    return sculpted(&b, self, (RStep){.is = STEP_MARK, .mark = o});
}

Val call_missing_on_solid(Star *s, Val v, Text name) { (void)v; return call_missing(s, "solid", name); }

// ---- what goes on a garment of another material than it
static Val beside(Star *s, Val self, const char *what, RExtra extra) {
    if (BAD) return WRONG_;
    RShape o = me(self);
    if (o.is != SHAPE_SOLID || o.solid->is != SOLID_CLOTH || o.solid->cloth->fall.cut.is != CUT_WEAR) STOP("%s() is for a garment, cloth.wear(..), before anything else is done to it; %s", what,
        !strcmp(what, "belt") ? "over anything else a belt is a strap round the waist, solid.loft of a flat section along solid.catmull([.., closed]), or the garment under it with its own .belt()"
        : !strcmp(what, "buttons") || !strcmp(what, "zip") ? "on other cloth they are small solids set in a row, a.add(solid.lathe(..), \"Horn\", at=..)" : "on another strap it is solid.buckle(w)");
    RCloth *c = NEW(RCloth, *o.solid->cloth);
    c->extra = NEW(RExtra, extra);
    return call_solid(s, solid_of(s, (RSolid){.is = SOLID_CLOTH, .cloth = c}));
}
static double or_more(Star *s, Val v, double usual, const char *what) { return given(v) ? more_of(s, v, what) : usual; }
CALL(do_buttons) {
    UNUSED_;
    int64_t n = given(a[0]) ? a[0].i : 6;
    if (n < 1 || n > 40) STOP("buttons() `n` is from 1 to 40, not %i", n);
    double r = or_more(s, a[1], 0.0075, "buttons() `r`");
    return beside(s, self, "buttons", (RExtra){.is = EXTRA_BUTTONS, .buttons = {(uint32_t)n, r}});
}
CALL(do_zip) { UNUSED_; double w = or_more(s, a[0], 0.006, "zip() `w`"); return beside(s, self, "zip", (RExtra){.is = EXTRA_ZIP, .zip = {w}}); }
CALL(do_belt) { UNUSED_; double w = or_more(s, a[0], 0.036, "belt() `w`"), t = or_more(s, a[1], 0.0035, "belt() `t`"); return beside(s, self, "belt", (RExtra){.is = EXTRA_BELT, .belt = {w, t}}); }
CALL(do_buckle) { UNUSED_; double w = or_more(s, a[0], 0.036, "buckle() `w`"); return beside(s, self, "buckle", (RExtra){.is = EXTRA_BUCKLE, .buckle = {w}}); }
CALL(do_cord) {
    UNUSED_;
    double r = more_of(s, a[1], "cord() `r`"); RShape o = me(self); RCordOn on = {0};
    if (o.is != SHAPE_SOLID) star_fail(s, "cord() is for cloth");
    if (BAD) return WRONG_;
    if (o.solid->is != SOLID_CLOTH) STOP("cord() is for cloth as it fell, before anything else is done to it");
    if (is_text(a[0])) on = (RCordOn){.is = CORD_ON_NAMED, .named = said(a[0])};
    else {
        on = (RCordOn){.is = CORD_ON_DRAWN, .drawn = call_points2(s, a[0], "cord() `line`")};
        if (on.drawn.n < 2) star_fail(s, "cord() `line` is a line's name, such as \"hem\", or two places or more on the cloth as it was cut: [(x, y), ..]");
    }
    if (BAD) return WRONG_;
    RCloth *c = NEW(RCloth, *o.solid->cloth);
    c->cord = (RCordOnRealOpt){true, {on, r}};
    return call_solid(s, solid_of(s, (RSolid){.is = SOLID_CLOTH, .cloth = c}));
}

// ---- solid.*
CALL(do_box) {
    UNUSED_;
    OPTIONS(b, "solid.box", 1, "size", "at", "rot", "bev", "seg", "m");
    RShapeBox o = {.size = three(&b, "size", d3(1., 1., 1.))}; const double *z = o.size.c;
    if (BAD) return WRONG_;
    if (z[0] <= 0. || z[1] <= 0. || z[2] <= 0.) STOP("solid.box() size should be above zero on every axis, is %t", show(s, recipe_way_D3(), &o.size));
    o.bev = most(least(real(&b, "bev", 0.), least(least(z[0], z[1]), z[2]) * 0.45), 0.);
    o.seg = count_both(&b, "seg", 2, 1, 64);
    return call_set(s, (RShape){.is = SHAPE_BOX, .box = o}, &b);
}
CALL(do_cyl) {
    UNUSED_;
    OPTIONS(b, "solid.cyl", 2, "r", "h", "at", "rot", "r2", "seg", "m", "bev");
    double r = more(s, real(&b, "r", 1.), "solid.cyl() `r`"), h = more(s, real(&b, "h", 1.), "solid.cyl() `h`") / 2., top = real_above(&b, "r2", r, 0.);
    RShapeLathe o = {0};
    // Its rims rounded, by three edges: each goes back along both its lines by as much as an arc of that size does.
    const double lean = atan2(r - top, 2. * h), low = tan((M_PI_2 - lean) / 2.), high = tan((M_PI_2 + lean) / 2.), side = hypot(r - top, 2. * h);
    double bev = real(&b, "bev", 0.);
    if (bev < 0.) star_fail(s, "%s is how round its rims are, in metres", call_what(&b, "bev"));
    bev = least(bev, .98 * least(r / low, least(top > 0. ? top / high : r, side / (low + (top > 0. ? high : 0.)))));
    ADD(o.prof, (D2){{0., -h}});
    if (bev > 0.) for (int i = 0; i <= 3; i++) { const double t = -M_PI_2 + (M_PI_2 + lean) * i / 3.; ADD(o.prof, (D2){{r - bev * low + bev * cos(t), -h + bev + bev * sin(t)}}); }
    else ADD(o.prof, (D2){{r, -h}});
    if (top > 0. && bev > 0.) for (int i = 0; i <= 3; i++) { const double t = lean + (M_PI_2 - lean) * i / 3.; ADD(o.prof, (D2){{top - bev * high + bev * cos(t), h - bev + bev * sin(t)}}); }
    else if (top > 0.) ADD(o.prof, (D2){{top, h}});
    ADD(o.prof, (D2){{0., h}});
    o.seg = count(&b, "seg", 32, 3);
    return call_set(s, (RShape){.is = SHAPE_LATHE, .lathe = o}, &b);
}
CALL(do_ball) {
    UNUSED_;
    OPTIONS(b, "solid.ball", 1, "r", "at", "rot", "seg", "m");
    Val v = got(&b, "r"); D3 r;
    if (numeric(v)) { double x = num(s, v, "r"); r = d3(x, x, x); } else r = vec3(s, v, "solid.ball() `r`");
    if (r.c[0] <= 0. || r.c[1] <= 0. || r.c[2] <= 0.) star_fail(s, "solid.ball() `r` should be above zero");
    RShapeLathe o = {.seg = count_both(&b, "seg", 24, 4, 1024)};
    Xf at = call_place(&b), by = xf_scale(r);
    if (BAD) return WRONG_;
    uint32_t half = o.seg / 2;
    for (uint32_t i = 0; i <= half; i++) { double t = 3.14159265358979323846264338327950288 * i / half; ADD(o.prof, (D2){{i == 0 || i == half ? 0. : sin(t), -cos(t)}}); }
    return STEP(SOLID_MOVED, moved, (RShape){.is = SHAPE_LATHE, .lathe = o}, xf_after(&at, &by));
}
CALL(do_sheet) { UNUSED_; OPTIONS(b, "solid.sheet", 3, "outer", "holes", "t", "at", "rot", "bev", "seg", "m"); RShape o = call_sheet(&b); return call_set(s, o, &b); }
CALL(do_lathe) { UNUSED_; OPTIONS(b, "solid.lathe", 1, "prof", "at", "rot", "seg", "rim", "inside", "m", "sharp"); RShape o = call_lathe(&b); return call_set(s, o, &b); }
CALL(do_tube) { UNUSED_; OPTIONS(b, "solid.tube", 2, "pts", "r", "seg", "bend", "at", "rot", "cap", "closed", "m"); RShape o = call_tube(&b); return call_set(s, o, &b); }
CALL(do_loft) { UNUSED_; OPTIONS(b, "solid.loft", 1, "loops", "cap", "wear", "at", "rot", "m"); RShape o = call_loft(&b); return call_set(s, o, &b); }
/// Whether a net of so many points across and up closes on itself: then it has an inside, and is turned with its face out. Its sides meet, or each is one point.
static bool shut(const RShapeMesh *o, uint32_t across, uint32_t up, bool close) {
#define NET_AT(i, j) AT(o->positions, (j) * across + (i))
#define MEETS(a, b) (len(sub(a, b)) < 1e-6f)
    bool meet = true, spots = true;
    for (uint32_t j = 0; j < up && !close; j++) { meet &= MEETS(NET_AT(0, j), NET_AT(across - 1, j)); spots &= MEETS(NET_AT(0, j), NET_AT(0, 0)) && MEETS(NET_AT(across - 1, j), NET_AT(across - 1, 0)); }
    if (!close && !meet && !spots) return false;
    meet = spots = true;
    for (uint32_t i = 0; i < across; i++) { meet &= MEETS(NET_AT(i, 0), NET_AT(i, up - 1)); spots &= MEETS(NET_AT(i, 0), NET_AT(0, 0)) && MEETS(NET_AT(i, up - 1), NET_AT(0, up - 1)); }
    return meet || spots;
#undef NET_AT
#undef MEETS
}
CALL(do_surface) {
    UNUSED_;
    OPTIONS(b, "solid.surface", 1, "fn", "nu", "nv", "close_u");
    Val f = got(&b, "fn"); uint32_t nu = count(&b, "nu", 16, 1), nv = count(&b, "nv", 16, 1); bool close = flag(&b, "close_u", false);
    if (BAD) return WRONG_;
    if (nu > 512) nu = 512;
    if (nv > 512) nv = 512;
    uint32_t across = close ? nu : nu + 1; RShapeMesh o = {0};
    for (uint32_t j = 0; j <= nv; j++) for (uint32_t i = 0; i < across; i++) {
        Val p = star_call(s, f, (const Val[]){star_num((double)i / nu), star_num((double)j / nv)}, 2);
        if (wrong(p)) return star_fail_in(s, "solid.surface() `fn`: ");
        D3 at = vec3(s, p, "solid.surface() `fn(u, v)`");
        if (BAD) return WRONG_;
        ADD(o.positions, v3((float)at.c[0], (float)at.c[1], (float)at.c[2]));
    }
    for (uint32_t j = 0; j < nv; j++) for (uint32_t i = 0; i < nu; i++) {
        uint32_t on = (i + 1) % across, q[4] = {j * across + i, j * across + on, (j + 1) * across + on, (j + 1) * across + i};
        ADD(o.tris, (Tri){{q[0], q[1], q[2]}}); ADD(o.tris, (Tri){{q[0], q[2], q[3]}});
    }
    if (shut(&o, across, nv + 1, close)) {
        double large = 0.;
        for (size_t f = 0; f < o.tris.n; f++) { V3 q[3]; for (int k = 0; k < 3; k++) q[k] = sub(AT(o.positions, AT(o.tris, f).v[k]), AT(o.positions, 0)); large += (double)dot(q[0], cross(q[1], q[2])); }
        if (large < 0.) for (size_t f = 0; f < o.tris.n; f++) { uint32_t *v = AT(o.tris, f).v, x = v[1]; v[1] = v[2]; v[2] = x; }
    }
    return call_solid(s, (RShape){.is = SHAPE_MESH, .mesh = o});
}
/// Paper that knows where on it each place is, for tex.print: u goes across and v up as it is read, from 0 to 1.
CALL(do_label) {
    UNUSED_;
    OPTIONS(b, "solid.label", 1, "size", "r", "round", "closed", "swell", "fn", "n", "lie", "disc", "back", "at", "rot", "m");
    const D2 size = vec2(s, got(&b, "size"), "solid.label() `size`"); Val r = got(&b, "r"), f = got(&b, "fn"); const double back = real(&b, "back", 0.); const bool lie = flag(&b, "lie", false), disc = flag(&b, "disc", false);
    D2 round = {{0., 0.}}, n = {{1., 1.}}; RShapeMesh o = {.uvs = {.is = true}};
    if (BAD) return WRONG_;
    for (int i = 0; i < 2; i++) if (!(size.c[i] > 0. && size.c[i] < 100.)) STOP("solid.label() `size` is (across, up) in metres, above 0, not %g", size.c[i]);
    if (given(r) && r.kind != V_NONE) {
        round = numeric(r) ? (D2){{num(s, r, "solid.label() `r`"), num(s, r, "solid.label() `r`")}} : vec2(s, r, "solid.label() `r`");
        const double wide = most(round.c[0], round.c[1]);
        if (BAD) return WRONG_;
        if (!(least(round.c[0], round.c[1]) > 0.)) STOP("solid.label() `r` is what it goes round, above 0: one radius, or (at its foot, at its top)");
        if (size.c[0] > wide * 6.283185307179586 * 1.0001) STOP("solid.label() is %g m across, and round a radius of %g goes no more than %g", size.c[0], wide, wide * 6.283185307179586);
        n.c[0] = most(ceil(size.c[0] / wide * 9.), 2.);
    }
    if (given(f)) n = (D2){{16., 8.}};
    if (disc && !has(&b, "n")) n = (D2){{most(n.c[0], 10.), most(n.c[1], 10.)}};
    if (has(&b, "n")) n = numeric(got(&b, "n")) ? (D2){{num(s, got(&b, "n"), "solid.label() `n`"), n.c[1]}} : vec2(s, got(&b, "n"), "solid.label() `n`");
    if (BAD) return WRONG_;
    if (has(&b, "round")) {
        // Round something with corners: each side has points of its own, so that a corner stays sharp.
        const D2s p = call_points2(s, got(&b, "round"), "solid.label() `round`"); const double swell = real(&b, "swell", 0.); double all = 0., had = 0.; uint32_t k = 0;
        if (BAD) return WRONG_;
        if (p.n < 3 || p.n > 64) STOP("solid.label() `round` is the outline it goes round, 3 to 64 points seen from above, against the clock");
        const size_t sides = p.n - (flag(&b, "closed", true) ? 0 : 1);
        for (size_t i = 0; i < sides; i++) all += hypot(p.p[(i + 1) % p.n].c[0] - p.p[i].c[0], p.p[(i + 1) % p.n].c[1] - p.p[i].c[1]);
        if (!(all > 0.)) STOP("solid.label() `round` has no length");
        const uint32_t across = swell != 0. ? 6 : 1, up = swell != 0. ? 6 : 1;
        for (size_t i = 0; i < sides; i++) {
            const D2 q = p.p[i], e = {{p.p[(i + 1) % p.n].c[0] - q.c[0], p.p[(i + 1) % p.n].c[1] - q.c[1]}}; const double side = hypot(e.c[0], e.c[1]);
            if (!(side > 0.)) continue;
            for (uint32_t j = 0; j <= up; j++) for (uint32_t x = 0; x <= across; x++) {
                const double u = (double)x / across, v = (double)j / up, out = swell * sin(3.141592653589793 * u) * sin(3.141592653589793 * v) * (i % 3 == 1 ? -.6 : 1.);
                ADD(o.positions, v3((float)(q.c[0] + e.c[0] * u + e.c[1] / side * out), (float)(q.c[1] + e.c[1] * u - e.c[0] / side * out), (float)(v * size.c[1]))); ADD(o.uvs.v, ((V2){{(float)((had + side * u) / all), (float)v}}));
            }
            for (uint32_t j = 0; j < up; j++) for (uint32_t x = 0; x < across; x++) { const uint32_t c = k + j * (across + 1) + x, w = across + 1; ADD(o.tris, (Tri){{c, c + 1, c + w + 1}}); ADD(o.tris, (Tri){{c, c + w + 1, c + w}}); }
            k += (across + 1) * (up + 1); had += side;
        }
        return call_set(s, (RShape){.is = SHAPE_MESH, .mesh = o}, &b);
    }
    const uint32_t nu = (uint32_t)within(n.c[0], 1., 256.), nv = (uint32_t)within(n.c[1], 1., 256.), row = nu + 1;
    for (uint32_t j = 0; j <= nv; j++) for (uint32_t i = 0; i <= nu; i++) {
        double u = (double)i / nu, v = (double)j / nv;
        // A round piece is cut out of the same drawing: the square's rim drawn in to the circle.
        if (disc) { const double x = u * 2. - 1., y = v * 2. - 1.; u = .5 + .5 * x * sqrt(1. - y * y / 2.); v = .5 + .5 * y * sqrt(1. - x * x / 2.); }
        D3 at = lie ? d3((u - .5) * size.c[0], (v - .5) * size.c[1], 0.) : d3((u - .5) * size.c[0], 0., v * size.c[1]);
        if (given(f)) {
            const Val p = star_call(s, f, (const Val[]){star_num(u), star_num(v)}, 2);
            if (wrong(p)) return star_fail_in(s, "solid.label() `fn`: ");
            at = vec3(s, p, "solid.label() `fn(u, v)`");
            if (BAD) return WRONG_;
        } else if (round.c[0] > 0.) { const double k = round.c[0] + (round.c[1] - round.c[0]) * v, a_ = (u - .5) * size.c[0] / most(round.c[0], round.c[1]); at = d3(k * sin(a_), -k * cos(a_), v * size.c[1]); }
        ADD(o.positions, v3((float)at.c[0], (float)at.c[1], (float)at.c[2])); ADD(o.uvs.v, ((V2){{(float)u, (float)v}}));
    }
    for (uint32_t j = 0; j < nv; j++) for (uint32_t i = 0; i < nu; i++) { const uint32_t q[4] = {j * row + i, j * row + i + 1, (j + 1) * row + i + 1, (j + 1) * row + i}; ADD(o.tris, (Tri){{q[0], q[1], q[2]}}); ADD(o.tris, (Tri){{q[0], q[2], q[3]}}); }
    if (back > 0.) {
        // Its other side is bare paper, so far behind it, and a rim joins the two.
        const uint32_t all = (nv + 1) * row; const size_t had = o.tris.n; V3s way = {0};
        for (uint32_t i = 0; i < all; i++) ADD(way, v3(0.f, 0.f, 0.f));
        for (size_t i = 0; i < had; i++) { const Tri t = o.tris.p[i]; const V3 out = cross(sub(o.positions.p[t.v[1]], o.positions.p[t.v[0]]), sub(o.positions.p[t.v[2]], o.positions.p[t.v[0]])); for (int k = 0; k < 3; k++) way.p[t.v[k]] = add(way.p[t.v[k]], out); }
        for (uint32_t i = 0; i < all; i++) { ADD(o.positions, sub(o.positions.p[i], mul(unit(way.p[i]), (float)back))); ADD(o.uvs.v, ((V2){{-1.f, -1.f}})); }
        for (size_t i = 0; i < had; i++) { const Tri t = o.tris.p[i]; ADD(o.tris, (Tri){{t.v[0] + all, t.v[2] + all, t.v[1] + all}}); }
        const uint32_t rim = 2 * (nu + nv);
        for (uint32_t i = 0; i < rim; i++) {
            uint32_t e[2];
            for (uint32_t k = 0; k < 2; k++) { const uint32_t x = (i + k) % rim; e[k] = x < nu ? x : x < nu + nv ? (x - nu) * row + nu : x < 2 * nu + nv ? nv * row + (2 * nu + nv - x) : (rim - x) * row; }
            ADD(o.tris, (Tri){{e[0], e[0] + all, e[1] + all}}); ADD(o.tris, (Tri){{e[0], e[1] + all, e[1]}});
        }
    }
    return call_set(s, (RShape){.is = SHAPE_MESH, .mesh = o}, &b);
}
CALL(do_mesh) {
    UNUSED_;
    D3s p = call_points3(s, a[0], "solid.mesh() `points`"), t; RShapeMesh o = {0}; double n = (double)p.n;
    if (BAD) return WRONG_;
    for (size_t i = 0; i < p.n; i++) ADD(o.positions, v3((float)p.p[i].c[0], (float)p.p[i].c[1], (float)p.p[i].c[2]));
    t = call_points3(s, a[1], "solid.mesh() `tris`");
    if (BAD) return WRONG_;
    if (!t.n) STOP("solid.mesh() `tris` has no triangle: each is three numbers of `points`, from 0");
    for (size_t i = 0; i < t.n; i++) {
        const double *c = t.p[i].c;
        for (int k = 0; k < 3; k++) if (!(c[k] >= 0. && c[k] < n && c[k] == trunc(c[k]))) {
            const bool from_1 = c[k] == n;
            STOP("solid.mesh() `tris` %i has the point %g, and the %g `points` count from 0 to %g%s", (int64_t)i, c[k], n, n - 1., from_1 ? ": yours count from 1, so take 1 from each" : "");
        }
        ADD(o.tris, (Tri){{(uint32_t)c[0], (uint32_t)c[1], (uint32_t)c[2]}});
    }
    return call_solid(s, (RShape){.is = SHAPE_MESH, .mesh = o});
}
/// Notes that the recipe reads a file, for the engine to read it before anything is made.
bool call_reads(Star *s, Text path) {
    bool glb = path.n >= 4 && (!strncasecmp(path.p + path.n - 4, ".glb", 4) || !strncasecmp(path.p + path.n - 4, ".fbx", 4) || (path.n >= 5 && !strncasecmp(path.p + path.n - 5, ".gltf", 5))); RTextSpans *f = &store(s)->recipe.files;
    if (BAD) return false;
    static const char *const MORE[] = {".npz", ".obj", ".ply", ".stl"};
    for (size_t i = 0; i < sizeof MORE / sizeof *MORE; i++) glb |= path.n >= 4 && !strncasecmp(path.p + path.n - 4, MORE[i], 4);
    if (!glb && path.n >= 4 && !strncasecmp(path.p + path.n - 4, ".npy", 4)) { star_fail(s, "%q is one array, and a mesh is two: np.savez(\"in/mesh.npz\", v=points, f=triangles) writes both in one file", path); return false; }
    const char *other = glb ? NULL : brought_no(store(s)->m, call_say(s, "%.*s", (int)path.n, path.p));
    if (other) { star_fail(s, "%q: %s", path, other); return false; }
    for (size_t i = 0; !glb && i < path.n; i++) if (path.p[i] == '.') break; else if (i + 1 == path.n) { star_fail(s, "%q is a folder, or a file without its ending: say the file in it, such as \"%t/mesh.glb\"", path, path); return false; }
    if (!glb) { star_fail(s, "%q is not a .glb, .gltf, .fbx, .obj, .ply, .stl or numpy's .npz", path); return false; }
    for (size_t i = 0; i < f->n; i++) if (recipe_alike(f->p[i].a, path)) return true;
    ADD(*f, (RTextSpan){path, here(s)});
    return true;
}
/// The same of a table: what recorded a face.
bool call_reads_table(Star *s, Text path) {
    RTextSpans *f = &store(s)->recipe.files;
    if (BAD) return false;
    if (path.n < 4 || strncasecmp(path.p + path.n - 4, ".csv", 4)) { star_fail(s, "%q is not a .csv, as Live Link Face on an iPhone writes one", path); return false; }
    for (size_t i = 0; i < f->n; i++) if (recipe_alike(f->p[i].a, path)) return true;
    ADD(*f, (RTextSpan){path, here(s)});
    return true;
}
/// The same of a picture.
bool call_reads_picture(Star *s, Text path) {
    static const char *const ENDS[] = {".png", ".jpg", ".jpeg", ".webp"}; RTextSpans *f = &store(s)->recipe.files; bool is = false;
    if (BAD) return false;
    for (size_t i = 0; i < COUNT(ENDS); i++) { const size_t n = strlen(ENDS[i]); is |= path.n >= n && !strncasecmp(path.p + path.n - n, ENDS[i], n); }
    if (!is) { star_fail(s, "%q is not a .png, a .jpg or a .webp", path); return false; }
    for (size_t i = 0; i < f->n; i++) if (recipe_alike(f->p[i].a, path)) return true;
    ADD(*f, (RTextSpan){path, here(s)});
    return true;
}
CALL(do_file) {
    UNUSED_;
    OPTIONS(b, "solid.file", 1, "path", "only", "at", "rot", "m");
    RSolidFile o = {.path = text(&b, "path", "")};
    if (!call_reads(s, o.path)) return WRONG_;
    o.only = maybe_text(&b, "only");
    return call_set(s, solid_of(s, (RSolid){.is = SOLID_FILE, .file = o}), &b);
}
/// A file's mesh as cloth. Its name from here on is that and how it falls: one file may fall in several ways.
CALL(do_settled) {
    UNUSED_;
    OPTIONS(b, "solid.settled", 1, "path", "on", "fabric", "rough", "thick", "finer", "folds", "floor", "gap", "friction", "gravity", "points", "time", "scale", "up", "only", "at", "rot", "m");
    static const char *const NUMBERS[] = {"thick", "finer", "folds", "floor", "gap", "friction", "gravity", "points", "time", "scale"}, *const UPS[] = {"z", "y"};
    const Text path = text(&b, "path", "");
    if (!call_reads(s, path)) return WRONG_;
    JsonOut j = json_out(store(s)->m, false);
    json_open(&j, '{');
    json_key(&j, "path"); json_say_n(&j, path.p, path.n);
    if (has(&b, "on")) {
        const Val v = got(&b, "on"), *p = &v; size_t n = 1;
        if (!is_text(v) && !star_a_list(s, v, "solid.settled() `on`", &p, &n)) return WRONG_;
        json_key(&j, "on"); json_open(&j, '[');
        for (size_t i = 0; i < n; i++) {
            if (!is_text(p[i])) STOP("solid.settled() `on` is files, [\"w/arm.glb\"]: a solid of this recipe is one once it is exported");
            if (!call_reads(s, said(p[i]))) return WRONG_;
            json_say_n(&j, said(p[i]).p, said(p[i]).n);
        }
        json_close(&j, ']');
    }
    if (has(&b, "fabric")) { const Text t = text(&b, "fabric", ""); json_key(&j, "fabric"); json_say_n(&j, t.p, t.n); }
    if (flag(&b, "rough", false)) { json_key(&j, "rough"); json_word(&j, "true"); }
    for (size_t i = 0; i < COUNT(NUMBERS); i++) if (has(&b, NUMBERS[i])) { json_key(&j, NUMBERS[i]); json_real(&j, real(&b, NUMBERS[i], 0.)); }
    if (has(&b, "up")) { const Text t = call_one_of(&b, "up", "z", UPS, COUNT(UPS)); json_key(&j, "up"); json_say_n(&j, t.p, t.n); }
    json_close(&j, '}');
    const RSolidFile o = {.path = recipe_words(call_say(s, "%.*s settled %.*s", (int)path.n, path.p, (int)j.to.n, (const char *)j.to.p)), .only = maybe_text(&b, "only")};
    if (BAD) return WRONG_;
    ADD(store(s)->recipe.files, (RTextSpan){o.path, here(s)});
    return call_set(s, solid_of(s, (RSolid){.is = SOLID_FILE, .file = o}), &b);
}
CALL(do_adopt) {
    UNUSED_;
    OPTIONS(b, "solid.adopt", 1, "path", "height", "size", "up", "front", "only", "loose", "skin", "cell", "at", "rot", "m");
    static const char *const UPS[] = {"z", "y", "-y", "x", "-x", "-z"}, *const FRONTS[] = {"-y", "y", "x", "-x"};
    RAdopt o = {.path = text(&b, "path", "")};
    if (!call_reads(s, o.path)) return WRONG_;
    if (has(&b, "height")) o.height = call_above(&b, "height", 1.);
    if (has(&b, "size")) o.size = call_above(&b, "size", 1.);
    if (o.height > 0. && o.size > 0.) star_fail(s, "solid.adopt() takes `height` or `size` (its longest side), not both");
    o.up = call_one_of(&b, "up", "z", UPS, COUNT(UPS)); o.front = call_one_of(&b, "front", "-y", FRONTS, COUNT(FRONTS));
    o.only = maybe_text(&b, "only"); o.loose = call_share(&b, "loose", .01);
    o.skin = !has(&b, "skin") ? -1. : flag(&b, "skin", true);
    if (has(&b, "cell")) o.cell = call_above(&b, "cell", 1.);
    if (BAD) return WRONG_;
    return call_set(s, solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_ADOPT, .adopt = o})}), &b);
}
static const Param EDGE[] = {{"edge", P_ANY}}, THICK[] = {{"t", P_ANY}}, NR[] = {{"n", P_INT | P_OPT}, {"r", P_ANY | P_OPT}}, W[] = {{"w", P_ANY | P_OPT}}, WT[] = {{"w", P_ANY | P_OPT}, {"t", P_ANY | P_OPT}}, LINE[] = {{"line", P_ANY}, {"r", P_ANY}},
    MESH[] = {{"points", P_ANY}, {"tris", P_ANY}}, WITH[] = {{"with", P_REST}};
const Native call_ON_SOLID[] = {{"cut", do_cut, PARAMS(WITH), NULL, NULL}, {"join", do_join, PARAMS(WITH), NULL, NULL}, {"keep", do_keep, PARAMS(WITH), NULL, NULL}, TAKES("move", do_move), {"buttons", do_buttons, PARAMS(NR), NULL, NULL},
    {"zip", do_zip, PARAMS(W), NULL, NULL}, {"belt", do_belt, PARAMS(WT), NULL, NULL}, {"buckle", do_buckle, PARAMS(W), NULL, NULL}, {"cord", do_cord, PARAMS(LINE), NULL, NULL}, TAKES("row", call_on_row), TAKES("ribbon", call_on_ribbon), TAKES("frill", call_on_frill), TAKES("mirror", do_mirror), TAKES("bevel", do_bevel),
    {"thicken", do_thicken, PARAMS(THICK), NULL, NULL}, TAKES("smooth", do_smooth), TAKES("fewer", do_fewer), TAKES("retopo", do_retopo), {"dense", do_dense, PARAMS(EDGE), NULL, NULL}, TAKES("bend", do_bend), TAKES("burst", do_burst), TAKES("twist", do_twist), TAKES("taper", do_taper),
    TAKES("rough", do_rough), TAKES("weather", do_weather), TAKES("worn", do_worn), TAKES("chips", do_chips), TAKES("snap", do_snap), TAKES("drips", do_drips), TAKES("tooled", do_tooled), TAKES("pits", do_pits), TAKES("cracks", do_cracks),
    TAKES("ball", call_on_ball), TAKES("limb", call_on_limb), TAKES("flap", call_on_flap), TAKES("meld", call_on_meld), TAKES("draw", call_on_draw), TAKES("strokes", call_on_strokes), TAKES("tufts", call_on_tufts), TAKES("soften", call_on_soften), TAKES("pull", call_on_pull), TAKES("swell", call_on_swell), TAKES("set", call_on_set),
    TAKES("dents", do_dents), TAKES("sculpt", call_on_sculpt), TAKES("push", do_push), TAKES("mark", do_mark),
    TAKES("array", call_on_array), TAKES("around", call_on_around), TAKES("along", call_on_along), TAKES("scatter", call_on_scatter), TAKES("comb", comb_on_solid), TAKES("rivets", call_on_rivets), TAKES("lattice", call_on_lattice), TAKES("follow", call_on_follow), TAKES("wrap", call_on_wrap), TAKES("inset", call_on_inset), TAKES("extrude", call_on_extrude), TAKES("grooves", call_on_grooves), TAKES("greeble", call_on_greeble), TAKES("offset", call_on_offset), TAKES("remesh", call_on_remesh), TAKES("mend", call_on_mend), TAKES("fit", call_on_fit), TAKES("trim", call_on_trim),
    {"add", call_on_add, PARAMS(WITH), NULL, NULL}, {"blend", call_on_blend, call_OPTIONS, 2, NULL, NULL}, {"bounds", call_on_bounds, NULL, 0, NULL, NULL}, TAKES("place", call_on_place), TAKES("over", call_on_over), TAKES("on", call_on_on), {"edit", call_on_edit, NULL, 0, NULL, NULL}};
const size_t call_N_ON_SOLID = COUNT(call_ON_SOLID);
const HostType call_SOLID = {.name = "solid", .methods = call_ON_SOLID, .n = COUNT(call_ON_SOLID), .attr = call_missing_on_solid, .show = show_solid, .alone = true};
/// openwork(): a number for a round one, (wide, high), or an outline.
static D2s outline(Star *s, Val v, const char *what) {
    D2s o = {0}; double z[2];
    if (numeric(v)) {
        double d = num(s, v, what);
        if (d <= 0.) star_fail(s, "%s should be above zero, is %g", what, d);
        for (int i = 0; i < 128; i++) { double a = (double)i / 128. * (2. * M_PI); ADD(o, ((D2){{cos(a) * d / 2., sin(a) * d / 2.}})); }
        return o;
    }
    if (call_tried(s, v, z, 2)) { const double w = z[0], h = z[1]; ADD(o, ((D2){{-w / 2., -h / 2.}})); ADD(o, ((D2){{w / 2., -h / 2.}})); ADD(o, ((D2){{w / 2., h / 2.}})); ADD(o, ((D2){{-w / 2., h / 2.}})); return o; }
    o = call_points2(s, v, what);
    if (o.n < 3) star_fail(s, "%s is a number for a round one, (wide, high), or an outline of three points or more", what);
    return o;
}
CALL(do_openwork) {
    UNUSED_;
    OPTIONS(b, "solid.openwork", 2, "across", "t", "hole", "tris", "at", "rot", "m", "fill", "border", "centre", "line", "size", "wide", "gap", "round", "high", "seed");
    ROpenwork *o = NEW(ROpenwork, (ROpenwork){0}); double lo[2] = {0x1.fffffffffffffp1023, 0x1.fffffffffffffp1023}, hi[2] = {-0x1.fffffffffffffp1023, -0x1.fffffffffffffp1023};
    D2s first = outline(s, got(&b, "across"), "openwork() `across`");
    ADD(o->loops, first);
    if (has(&b, "hole")) { D2s hole = outline(s, got(&b, "hole"), "openwork() `hole`"); ADD(o->loops, hole); }
    double tris = real(&b, "tris", 48000.);
    if (!among(tris, 200., 400000.)) star_fail(s, "openwork() `tris` is how many triangles at most, 200 to 400000, not %g", tris);
    o->t = real(&b, "t", 0.);
    if (o->t <= 0.) star_fail(s, "openwork() `t` is how thick it is, above zero, not %g", o->t);
    if (BAD) return WRONG_;
    for (size_t i = 0; i < first.n; i++) for (int k = 0; k < 2; k++) { lo[k] = least(lo[k], first.p[i].c[k]); hi[k] = most(hi[k], first.p[i].c[k]); }
    double small = least(hi[0] - lo[0], hi[1] - lo[1]);
    RDesign usual = {.fill = {true, recipe_words("filigree")}, .line = most(small * 0.014, 0.0008), .size = small * 0.28, .wide = small * 0.08, .high = -1., .seed = 1};
    ADD(usual.border, recipe_words("line"));
    o->design = call_design(&b, usual);
    o->tris = (uint32_t)tris;
    return call_set(s, solid_of(s, (RSolid){.is = SOLID_OPENWORK, .openwork = o}), &b);
}
const Native call_SOLIDS[] = {TAKES("openwork", do_openwork), TAKES("clay", call_clay), TAKES("box", do_box), TAKES("cyl", do_cyl), TAKES("ball", do_ball), TAKES("sheet", do_sheet), TAKES("lathe", do_lathe), TAKES("tube", do_tube), TAKES("loft", do_loft), TAKES("surface", do_surface), TAKES("label", do_label),
    {"mesh", do_mesh, PARAMS(MESH), NULL, NULL}, TAKES("file", do_file), TAKES("settled", do_settled), TAKES("adopt", do_adopt), TAKES("form", call_form), TAKES("pictures", call_pictures)};
const size_t call_N_SOLIDS = COUNT(call_SOLIDS);
