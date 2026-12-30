// Many small marks on a painted surface, tex.marks and what cuts them, and what a photograph shows of it: seen="photo:1", tex.seen.
#include "call/in.h"

// ---- through a photograph's camera
RLineOn call_mirrored(RLineOn o, uint8_t both) {
    const size_t k = (size_t)(both ? both - 1 : 0);
    D3 *all[] = {&o.near, &o.out.a, &o.out.b, &o.seen.from, &o.seen.to};
    for (size_t i = 0; i < COUNT(all); i++) if (o.is == LINE_ON_NEAR ? i == 0 : o.is == LINE_ON_OUT ? i == 1 || i == 2 : i > 2) all[i]->c[k] = -all[i]->c[k];
    return o;
}
static bool photo_of(Star *s, Val v, const char *what, CallLens *o) {
    const Text t = said(v);
    if (t.n < 7 || memcmp(t.p, "photo:", 6)) { star_fail(s, "%s is \"photo:1\", a photograph whose camera art_match found, and places are its pixels; not `%v`", what, v); return false; }
    const Json *j = call_photo(s, (Text){t.p + 6, t.n - 6});
    if (!j) return false;
    call_photo_eye(s, j, &o->eye);
    o->is = !BAD;
    return o->is;
}
static uint8_t mirror_of(Bound *b, const CallLens *l) { return !flag(b, "both", false) ? 0 : l->is && l->eye.ways.p[4].c[1] > 0. ? 2 : 1; }
CallLens call_lens(Bound *b) {
    CallLens o = {0};
    if (has(b, "seen") && !photo_of(b->s, got(b, "seen"), call_what(b, "seen"), &o)) return (CallLens){0};
    o.both = mirror_of(b, &o);
    return o;
}
/// Which way a pixel looks, one long along the lens's axis.
static D3 sight(const RClay *c, D2 px) {
    const double f = c->ways.p[4].c[0];
    return dsub(dadd(dmul(c->ways.p[0], (px.c[0] - c->at.c[0]) / f), dmul(c->ways.p[1], (c->at.c[1] - px.c[1]) / f)), c->ways.p[2]);
}
RLineOn call_through(const CallLens *l, D2 px) { return l->is ? (RLineOn){.is = LINE_ON_SEEN, .seen = {l->eye.ways.p[3], sight(&l->eye, px), px}} : (RLineOn){0}; }
static bool numbers(Star *s, Val v, const Val **p, size_t *n) {
    if (BAD) return false;                                              // what was told before is not forgiven here
    if (star_a_list(s, v, "", p, n)) return *n && numeric((*p)[0]);
    star_forgive(s);
    return false;
}
/// An outline, or several, in pixels.
static RD2sList outlines(Star *s, Val v, const char *what) {
    RD2sList o = {0}; const Val *p, *q; size_t n = 0, k = 0;
    if (BAD || !star_a_list(s, v, what, &p, &n)) return o;
    if (n && numbers(s, p[0], &q, &k)) { D2s l = call_points2(s, v, what); ADD(o, l); }
    else for (size_t i = 0; i < n && !BAD; i++) ADD(o, call_points2(s, p[i], what));
    for (size_t i = 0; i < o.n && !BAD; i++) if (o.p[i].n < 3) star_fail(s, "%s is an outline of three points or more", what);
    if (!BAD && !o.n) star_fail(s, "%s is an outline of three points or more", what);
    return o;
}
Val call_seen(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "seen", 2, "photo", "outline", "soft", "both");
    CallLens l = {0};
    if (!photo_of(s, got(&b, "photo"), "seen() `photo`", &l)) return WRONG_;
    const RD2sList loops = outlines(s, got(&b, "outline"), "seen() `outline`");
    const double soft = real_above(&b, "soft", 3., 0.);
    const uint8_t both = mirror_of(&b, &l);
    if (BAD) return WRONG_;
    const D3 *w = l.eye.ways.p;
    return call_new_field(s, (RField){.is = FIELD_SEEN, .seen = {.right = w[0], .up = w[1], .back = w[2], .from = w[3], .f = w[4].c[0], .middle = {{l.eye.at.c[0], l.eye.at.c[1]}}, .loops = loops, .soft = soft, .both = both}});
}

// ---- marks
/// What marks may be asked to lie on is asked at places that are no pixels yet: nothing of rays, of painted height, of a picture's own.
bool call_known_there(const RField *f) {
    switch (f->is) {
        case FIELD_AO: case FIELD_EDGE: case FIELD_CAVITY: case FIELD_THIN: case FIELD_PROUD: case FIELD_BESIDE: case FIELD_RIM: case FIELD_CREASE: case FIELD_RAISED: case FIELD_SUNK: case FIELD_FLAT:
        case FIELD_ORNAMENT: case FIELD_SEWN: case FIELD_PUNCH: case FIELD_HIDE: case FIELD_PELT: case FIELD_VISAGE: case FIELD_ADOPT: case FIELD_OWN: case FIELD_MARGIN: case FIELD_RUNS:
        case FIELD_STROKES: case FIELD_GLOBE: case FIELD_JOINT: return false;
        case FIELD_OP: for (size_t i = 0; i < f->op.of.n; i++) if (!call_known_there(&f->op.of.p[i])) return false; return true;
        case FIELD_STEP: return call_known_there(f->step.of);
        case FIELD_CURVE: return call_known_there(f->curve.of);
        case FIELD_WAVE: return call_known_there(f->wave.of);
        case FIELD_POW: return call_known_there(f->pow.of);
        default: return true;
    }
}
/// One for all, or a list with one for each of `n` places.
static bool one_each(Star *s, Val v, size_t n, const char *what, const Val **p, size_t *k) {
    if (!star_a_list(s, v, what, p, k)) return false;
    if (*k != n) { star_fail(s, "%s has %i for %i places: one for all, or one for each", what, (int64_t)*k, (int64_t)n); return false; }
    return true;
}
static D2 sized(Star *s, Val v, double thin) {
    D2 o;
    if (numeric(v)) { const double x = num(s, v, "marks() `size`"); o = (D2){{x, x * thin}}; } else o = vec2(s, v, "marks() `size`");
    if (!BAD && (!(o.c[0] > 0.) || !(o.c[1] > 0.))) star_fail(s, "marks() `size` should be above zero");
    return o;
}
static D3 pointed(Star *s, Val v, const CallLens *l) {
    const Val *p; size_t n = 0;
    // On a photograph a way is one of its own: right and down.
    if (l->is && numbers(s, v, &p, &n) && n == 2) { const D2 d = vec2(s, v, "marks() `dir`"); return dsub(dmul(l->eye.ways.p[0], d.c[0]), dmul(l->eye.ways.p[1], d.c[1])); }
    const D3 d = vec3(s, v, "marks() `dir`");
    if (!BAD && !(dlen(d) > 1e-12)) star_fail(s, "marks() `dir` is a way, such as (0, 0, -1), not nothing");
    return d;
}
Val call_marks(CALL_ARGS) {
    UNUSED_;
    static const char *const WHAT[] = {"cut", "in", "rim", "each"};
    static const uint32_t IS[] = {PUNCH_IS_CUT, PUNCH_IS_IN, PUNCH_IS_RIM, PUNCH_IS_EACH};
    OPTIONS(b, "marks", 0, "at", "shape", "size", "along", "on", "dir", "turn", "every", "rows", "wide", "gap", "soft", "uneven", "seen", "both", "seed", "what");
    const Val *p, *q; size_t n = 0, k = 0;
    size_t is = 0; const Text what = text(&b, "what", "cut");
    while (is < COUNT(WHAT) && !recipe_is(what, WHAT[is])) is++;
    if (is == COUNT(WHAT)) STOP("marks() `what` is \"cut\" (how deep, 0 to 1), \"in\" (1 inside a mark), \"rim\" (the lip beside the cut) or \"each\" (a number for each), not %q", what);
    // The same marks asked for another of their numbers.
    const RField *had = held(got(&b, "at"), &call_FIELD);
    if (had) {
        if (had->is != FIELD_PUNCH) STOP("marks() `at` is places, or marks made before to ask for what=\"in\", not another field: marks over a field are on=<it>");
        return call_new_field(s, (RField){.is = FIELD_PUNCH, .punch = {had->punch.of, IS[is]}});
    }
    if (is_text(got(&b, "at"))) STOP("marks() `at` is places, and %q is no place: they come first, then the shape, tex.marks([(0, 0, .1)], \"ring\")", said(got(&b, "at")));
    const CallLens l = call_lens(&b);
    RPunches o = {.both = l.both};
    const bool at = has(&b, "at"), along = has(&b, "along"), on = has(&b, "on");
    if (BAD) return WRONG_;
    if (at + (along || on) != 1) STOP("marks() lie at=[places], along=a line, or on=a field, everywhere it is over .5 (with along= too: the way they run there)%s", at ? ", not at places and the others" : "");
    // ---- the shape
    Val v = got(&b, "shape"); const Text name = given(v) && is_text(v) ? said(v) : T("ring");
    o.shape = PUNCH_LOOPS;
    if (recipe_is(name, "ring")) o.shape = PUNCH_RING;
    else if (recipe_is(name, "scale") || recipe_is(name, "crescent")) o.shape = PUNCH_SCALE;
    else if (recipe_is(name, "dot") || recipe_is(name, "pit") || recipe_is(name, "disc")) o.shape = PUNCH_DOT;
    else if (recipe_is(name, "cut")) o.shape = PUNCH_CUT;
    else o.loops = call_stamp_shape(s, name, "marks()", "; or ring, scale (a ring open behind), dot, cut (a chisel's)");
    if (given(v) && !is_text(v)) { o.shape = PUNCH_LOOPS; o.loops = outlines(s, v, "marks() `shape`"); }
    const bool cut = o.shape == PUNCH_CUT, ring = o.shape == PUNCH_RING || o.shape == PUNCH_SCALE;
    // ---- places
    if (at) {
        v = got(&b, "at");
        const bool one = numbers(s, v, &p, &n);
        if (one) { p = &v; n = 1; } else if (!star_a_list(s, v, "marks() `at`", &p, &n)) return WRONG_;
        for (size_t i = 0; i < n && !BAD; i++) {
            if (l.is && (!numbers(s, p[i], &q, &k) || k != 2)) { star_fail(s, "marks() `at`: with seen= a place is (x, y), a pixel of the photograph, not `%v`", p[i]); return WRONG_; }
            if (l.is) ADD(o.at, call_through(&l, vec2(s, p[i], "marks() `at`")));
            else { const RLineOns one_ = call_places(s, p[i], "marks() `at`"); if (!BAD) ADD(o.at, one_.p[0]); }
        }
        if (!n) STOP("marks() `at` is no place at all");
    }
    if (along) o.along = call_lines_seen(s, got(&b, "along"), "marks() `along`", &l);
    if (on) {
        const RField f = call_field(s, got(&b, "on"), "marks() `on`");
        if (!BAD && !call_known_there(&f)) STOP("marks() `on` is where they lie, found before any ray is sent or height painted: tex.seen(photo, outline), room, ball, mark, stamp, facing, axis, line, noise; not edge, ao, cavity, raised, ornament or other marks. Those go into the layer: mask=<marks> * tex.edge()");
        o.on = NEW(RField, f);
    }
    // ---- how large, which way
    v = got(&b, "size");
    const double thin = cut ? .12 : 1.;
    if (!given(v)) ADD(o.size, ((D2){{cut ? .006 : .003, cut ? .0007 : .003}}));
    else if (numeric(v) || (numbers(s, v, &p, &n) && n == 2)) ADD(o.size, sized(s, v, thin));
    else if (one_each(s, v, o.at.n, "marks() `size`", &p, &n)) for (size_t i = 0; i < n && !BAD; i++) ADD(o.size, sized(s, p[i], thin));
    if (BAD) return WRONG_;
    v = got(&b, "dir");
    if (given(v)) {
        if (along) STOP("marks() along= a line point along it: turn=90 lays them across it, 180 the other way");
        if (numbers(s, v, &p, &n)) ADD(o.dir, pointed(s, v, &l));
        else if (one_each(s, v, o.at.n, "marks() `dir`", &p, &n)) for (size_t i = 0; i < n && !BAD; i++) ADD(o.dir, pointed(s, p[i], &l));
    }
    v = got(&b, "turn");
    if (numeric(v)) ADD(o.turn, call_turned(s, num(s, v, "marks() `turn`"), "marks() `turn`"));
    else if (given(v) && one_each(s, v, o.at.n, "marks() `turn`", &p, &n)) for (size_t i = 0; i < n && !BAD; i++) ADD(o.turn, num(s, p[i], "marks() `turn`"));
    if (BAD) return WRONG_;
    const D2 size = o.size.p[0]; const double t = o.turn.n ? o.turn.p[0] * 3.14159265358979323846 / 180. : 0.;
    // ---- how far apart: rings touch, scales lie a third over one another, cuts have as much between them as two are wide
    const double longer = size.c[0] * (cut ? 1.2 : o.shape == PUNCH_SCALE ? .8 : 1.05), wider = size.c[1] * (cut ? 3. : o.shape == PUNCH_SCALE ? 1. : 1.05);
    o.every = (D2){{most(fabs(cos(t)) * longer, fabs(sin(t)) * wider), most(fabs(sin(t)) * longer, fabs(cos(t)) * wider)}};
    v = got(&b, "every");
    if (numeric(v)) { const double x = num(s, v, "marks() `every`"); o.every.c[1] *= x / o.every.c[0]; o.every.c[0] = x; } else if (given(v)) o.every = vec2(s, v, "marks() `every`");
    if (!BAD && (!(o.every.c[0] > 1e-5) || !(o.every.c[1] > 1e-5))) STOP("marks() `every` is metres from one to the next, along and across: over .00001");
    if (at && has(&b, "every")) STOP("marks() `every` is for marks along= a line or on= a field; at= has its places");
    o.rows = count(&b, "rows", along && !on ? 1 : 0, 0);
    if (o.rows && !along) STOP("marks() `rows` are beside a line: along=[..]; on= a field alone fills it");
    if (o.rows > 1000) STOP("marks() `rows` is up to 1000, not %i", (int64_t)o.rows);
    // ---- the cut
    if (ring || has(&b, "wide")) o.wide = real(&b, "wide", least(size.c[0], size.c[1]) * .15);
    if (o.wide < 0. || (has(&b, "wide") && !(o.wide > 0.))) STOP("marks() `wide` is how broad the groove is, in metres, above zero");
    if (has(&b, "wide") && (cut || o.shape == PUNCH_DOT)) STOP("marks() `wide` is the groove of a ring, a scale or an outline; %s", cut ? "a cut is size=(long, wide)" : "a dot is cut all over: size=");
    if (ring && o.wide > least(size.c[0], size.c[1]) * .5) STOP("marks() `wide`: a groove %g wide leaves nothing of a ring %g across: \"dot\" is cut all over", o.wide, least(size.c[0], size.c[1]));
    o.gap = real(&b, "gap", o.shape == PUNCH_SCALE ? 130. : 0.);
    if (!among(o.gap, 0., 340.)) STOP("marks() `gap` is how many degrees of a ring are left open, on the side it points away from: 0 to 340, not %g", o.gap);
    o.soft = call_share(&b, "soft", .7); o.uneven = call_share(&b, "uneven", .3); o.seed = count(&b, "seed", 1, 0);
    if (BAD) return WRONG_;
    return call_new_field(s, (RField){.is = FIELD_PUNCH, .punch = {NEW(RPunches, o), IS[is]}});
}

// ---- what they do to the surface
static RField *boxed(Star *s, RField f) { return NEW(RField, f); }
static RField both_of(Star *s, uint32_t how, RField a, RField b) { RFields of = {0}; ADD(of, a); ADD(of, b); return (RField){.is = FIELD_OP, .op = {how, of}}; }
static RField times(Star *s, RField f, double by) { return both_of(s, FIELD_HOW_MUL, f, (RField){.is = FIELD_NUM, .num = by}); }
static RPaint *plain(Star *s, D3 c) { return NEW(RPaint, (RPaint){.is = PAINT_ONE, .one = c}); }
Val call_punch(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "punch", 1, "marks", "deep", "dirt", "shine", "lip", "color");
    const RField f = call_on_skin(s, got(&b, "marks"), "punch() `marks`");
    const double deep = real(&b, "deep", .0002), dirt = call_share(&b, "dirt", .5), shine = call_share(&b, "shine", .3), up = real(&b, "lip", .15);
    if (!BAD && !among(fabs(deep), 1e-7, .05)) STOP("punch() `deep` is metres, .0002 for a punch in bronze; below 0 it stands out: not %g", deep);
    if (!BAD && !among(up, 0., 2.)) STOP("punch() `lip` is how high the metal is thrown up beside the cut, as a share of deep: 0 to 2, not %g", up);
    const D3 tone = has(&b, "color") ? call_color(s, got(&b, "color"), "punch() `color`") : d3(.030, .024, .017);
    if (BAD) return WRONG_;
    const bool marks = f.is == FIELD_PUNCH; RField cut = f, rim = {0};
    if (marks) { cut.punch.is_ = PUNCH_IS_CUT; rim = f; rim.punch.is_ = PUNCH_IS_RIM; }
    RLayers o = {0};
    RField high = times(s, cut, -deep);
    if (marks && up > 0.) high = both_of(s, FIELD_HOW_ADD, high, times(s, rim, deep * up));
    ADD(o, (RLayer){.height = boxed(s, high)});
    // Dirt lies in what is cut in, and beside what stands out there is none.
    if (deep > 0. && dirt > 0.) ADD(o, (RLayer){.color = plain(s, tone), .rough = boxed(s, (RField){.is = FIELD_NUM, .num = .85}), .metal = boxed(s, (RField){.is = FIELD_NUM, .num = 0.}),
        .mask = boxed(s, times(s, (RField){.is = FIELD_STEP, .step = {boxed(s, cut), .2, 1.}}, dirt))});
    const RField *bright = marks ? &rim : deep < 0. ? &cut : NULL;
    // Hands and cloth rub the lips: smoother, and a little lighter than what is round them.
    if (bright && shine > 0.) ADD(o, (RLayer){.color = plain(s, d3(1.35, 1.35, 1.35)), .rough = boxed(s, (RField){.is = FIELD_NUM, .num = .3}), .mask = boxed(s, times(s, *bright, shine)), .multiply = true});
    return call_new_layers(s, o);
}
