// A coat of paint, plaster, lacquer, plate or glaze that fails for a reason: tex.coat. And what it is made of, for whoever builds their own: tex.margin,
// how far the edge of any mask is; tex.runs, what ran down from it; tex.round, a place on a body by its angle and height. No Rust has these.
#include "call/in.h"

static const D3 UP = {{0., 0., 1.}};

// ---- places
/// A place of a surface: (x, y, z) near it, or the six numbers of tex.round and of a line: a place inside, and the way out of it. False, and nothing told: it is none.
static bool one_place(Star *s, Val v, RLineOn *o) {
    const Val *p; size_t n = 0; double x[6];
    if (!star_a_list(s, v, "", &p, &n)) { star_forgive(s); return false; }
    if ((n != 3 && n != 6) || !call_tried(s, v, x, n)) return false;
    if (n == 6 && !(dlen(d3(x[3], x[4], x[5])) > 1e-12)) return false;
    *o = n == 3 ? (RLineOn){.is = LINE_ON_NEAR, .near = d3(x[0], x[1], x[2])} : (RLineOn){.is = LINE_ON_OUT, .out = {d3(x[0], x[1], x[2]), d3(x[3], x[4], x[5])}};
    return true;
}
RLineOns call_places(Star *s, Val v, const char *what) {
    RLineOns o = {0}; RLineOn one; const Val *p; size_t n = 0;
    if (BAD || !given(v)) return o;
    if (one_place(s, v, &one)) { ADD(o, one); return o; }
    if (!star_a_list(s, v, what, &p, &n)) return o;
    for (size_t i = 0; i < n && !BAD; i++) { if (one_place(s, p[i], &one)) ADD(o, one); else star_fail(s, "%s is a place (x, y, z) near the surface, tex.round(angle, height), or a list of them, not `%v`", what, p[i]); }
    if (!BAD && !n) star_fail(s, "%s is no place at all", what);
    return o;
}
Val call_round(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "round", 2, "angle", "height", "at");
    const double turn = real(&b, "angle", 0.) * 3.14159265358979323846 / 180., high = real(&b, "height", 0.);
    const D3 at = three(&b, "at", d3(0., 0., 0.));
    if (BAD) return WRONG_;
    const double six[6] = {at.c[0], at.c[1], at.c[2] + high, sin(turn), -cos(turn), 0.};
    Val out[6];
    for (int i = 0; i < 6; i++) out[i] = (Val){.kind = V_NUM, .d = fabs(six[i]) < 1e-15 ? 0. : six[i]};
    return star_tuple(s, out, 6);
}

// ---- the two fields
static double over_nothing(Star *s, double x, double most_, const char *what) {
    if (!BAD && (!(x > 0.) || !(x <= most_))) star_fail(s, "%s is metres, above 0 and up to %g, not %g", what, most_, x);
    return x;
}
Val call_margin(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "margin", 1, "of", "reach");
    const RField f = call_on_paint(s, got(&b, "of"), "margin() `of`");
    const double reach = over_nothing(s, real(&b, "reach", .03), 2., "margin() `reach`");
    if (!BAD && f.is == FIELD_NUM) STOP("margin() `of` is a mask, whose edge lies where it is .5; %g has none", f.num);
    if (BAD) return WRONG_;
    return call_new_field(s, (RField){.is = FIELD_MARGIN, .margin = {NEW(RField, f), reach}});
}
Val call_runs(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "runs", 0, "of", "at", "long", "wide", "share", "seed");
    RFieldRuns o = {.at = call_places(s, got(&b, "at"), "runs() `at`")};
    if (has(&b, "of")) o.of = NEW(RField, call_on_paint(s, got(&b, "of"), "runs() `of`"));
    if (!BAD && !o.of && !o.at.n) STOP("runs() begin at the lower edges of a mask, of=<field> (its edge is where it is .5), or at=[places]");
    o.long_ = over_nothing(s, real(&b, "long", .2), 20., "runs() `long`"); o.wide = over_nothing(s, real(&b, "wide", .006), 1., "runs() `wide`");
    o.share = call_share(&b, "share", .5); o.seed = count(&b, "seed", 1, 0);
    if (BAD) return WRONG_;
    return call_new_field(s, (RField){.is = FIELD_RUNS, .runs = o});
}

// ---- fields as they are written here
static RField num_(double x) { return (RField){.is = FIELD_NUM, .num = x}; }
static RField *box_(Star *s, RField f) { return NEW(RField, f); }
static RField two_(Star *s, uint32_t how, RField a, RField b) { RFields of = {0}; ADD(of, a); ADD(of, b); return (RField){.is = FIELD_OP, .op = {how, of}}; }
static RField plus_(Star *s, RField a, RField b) { return two_(s, FIELD_HOW_ADD, a, b); }
static RField by_(Star *s, RField a, double k) { return two_(s, FIELD_HOW_MUL, a, num_(k)); }
static RField both_(Star *s, RField a, RField b) { return two_(s, FIELD_HOW_MUL, a, b); }
static RField more_(Star *s, RField a, RField b) { return two_(s, FIELD_HOW_MAX, a, b); }
static RField step_(Star *s, RField f, double a, double b) { return (RField){.is = FIELD_STEP, .step = {box_(s, f), a, b}}; }
/// A cloud, 0 to 1 about a half; every layer the pixels show where it is `rough`.
static RField cloud(double size, double rough, double warp, uint32_t seed) {
    return (RField){.is = FIELD_NOISE, .noise = {.kind = PATTERN_KIND_FBM, .size = size, .stretch = {{1., 1., 1.}}, .octaves = 0, .rough = rough, .warp = warp, .seed = seed, .share = .5}};
}
static RPaint *ink(Star *s, D3 c) { return NEW(RPaint, (RPaint){.is = PAINT_ONE, .one = c}); }
static RPaint *shades(Star *s, RField f, D3 a, D3 b, D3 c) { D3s l = {0}; ADD(l, a); ADD(l, b); ADD(l, c); return NEW(RPaint, (RPaint){.is = PAINT_RAMP, .ramp = {f, l}}); }
static D3 scaled(D3 c, double k) { return d3(within(c.c[0] * k, 0., 1.), within(c.c[1] * k, 0., 1.), within(c.c[2] * k, 0., 1.)); }
static D3 between(D3 a, D3 b, double t) { return dadd(dmul(a, 1. - t), dmul(b, t)); }

// ---- why it fails
/// Over which number a cloud lies on a share of its places, near enough.
static double bar(double share) { const double a = within(share, .002, .998); return .5 + .16 * log((1. - a) / a) / 1.7; }
/// Lost over a half: where the cause is at its full, on `share` of the places; `rag`, a cloud, says where, and so how large the places are and how torn.
static RField lost_by(Star *s, RField cause, double share, RField rag) {
    return plus_(s, plus_(s, rag, by_(s, plus_(s, cause, num_(-1.)), .9)), num_(.5 - bar(share)));
}
enum { BY_KNOCKS, BY_WET, BY_AGE, BY_SUN, CAUSES };
static const char *const CAUSE[CAUSES] = {"knocks", "wet", "age", "sun"};
/// Each has a size and a shape of its own, or they would all read as one pattern.
static RField cause(Star *s, int is, double much, double size, uint32_t seed) {
    const uint32_t k = seed * 16 + (uint32_t)is * 101;
    switch (is) {
        case BY_KNOCKS: {
            // Struck here and there and not all along: small chips on what stands out, thick where something hit often.
            const RField edge = (RField){.is = FIELD_RIM, .rim = size * .45}, often = step_(s, cloud(size * 6., .5, 0., k + 1), .46, .64);
            const RField hit = both_(s, step_(s, edge, .15, .9), often);
            return lost_by(s, hit, within(much * 1.7, 0., .97), cloud(size * .42, .66, .35, k + 2));
        }
        case BY_WET: {
            // Where water stands or creeps up: the foot, inner corners, level tops. It lifts the coat in broad bays.
            const RField foot = by_(s, step_(s, (RField){.is = FIELD_TALL}, .30, 0.), 1.), corner = by_(s, (RField){.is = FIELD_CREASE, .crease = size * .9}, .85), top = by_(s, step_(s, (RField){.is = FIELD_FACING, .facing = UP}, .75, .97), .72);
            return lost_by(s, more_(s, more_(s, foot, corner), top), within(much * 1.35, 0., .95), cloud(size * 1.9, .60, .30, k + 3));
        }
        case BY_AGE: {
            // Anywhere, but in some quarters and not in others.
            const RField there = step_(s, cloud(size * 9., .5, .3, k + 4), .40, .68);
            return lost_by(s, there, within(much * .75, 0., .9), cloud(size * 1.15, .70, .55, k + 5));
        }
        default: {
            const RField up = step_(s, (RField){.is = FIELD_FACING, .facing = d3(0., -.3, .95)}, .15, .85);
            return lost_by(s, up, within(much, 0., .95), cloud(size * .8, .72, .8, k + 6));
        }
    }
}
/// `by`: a name, names, or {name: how much}.
static void causes_of(Bound *b, double much, double to[CAUSES]) {
    Star *s = b->s; const Val v = got(b, "by"); const Val *p; size_t n = 0;
    if (is_text(v)) { p = &v; n = 1; } else if (!(v.kind == V_DICT ? star_items(s, v, &p, &n) : star_a_list(s, v, "coat() `by`", &p, &n))) return;
    for (size_t i = 0; i < n && !BAD; i++) {
        size_t k = 0;
        while (k < CAUSES && !recipe_is(said(p[i]), CAUSE[k])) k++;
        if (k == CAUSES) { star_fail(s, "coat() `by` has %t, or {\"wet\": .4}, how much each takes; not `%v`. Places are at=, what water drips on leaks=, a mask of your own lost=", call_listed(s, CAUSE, CAUSES), p[i]); return; }
        to[k] = v.kind == V_DICT ? num(s, star_get(s, v, p[i]), "coat() `by`") : much;
        if (!BAD && !among(to[k], 0., 1.)) star_fail(s, "coat() `by` says how much each takes, 0 to 1, not %g", to[k]);
    }
}
/// Hand-placed ones: a dome over each place, 1 in its middle and nothing at its rim, half as wide again as what is to be bare.
static RField spots(Star *s, Val v, double usual, uint32_t seed) {
    RPunches o = {.shape = PUNCH_DOT, .every = {{1., 1.}}, .soft = 1., .uneven = 0., .seed = seed};
    const Val *p, *q; size_t n = 0, k = 0; RLineOn one;
    if (one_place(s, v, &one)) { p = &v; n = 1; } else if (!star_a_list(s, v, "coat() `at`", &p, &n)) return num_(0.);
    if (n == 2 && numeric(p[1]) && one_place(s, p[0], &one)) { p = &v; n = 1; }
    for (size_t i = 0; i < n && !BAD; i++) {
        double r = usual;
        if (!one_place(s, p[i], &one)) {
            if (!star_a_list(s, p[i], "coat() `at`", &q, &k)) return num_(0.);
            if (k != 2 || !one_place(s, q[0], &one) || !numeric(q[1])) { star_fail(s, "coat() `at` is places, each (x, y, z) or tex.round(angle, height), or (place, r) with how far it is bare from there; not `%v`", p[i]); return num_(0.); }
            r = over_nothing(s, num(s, q[1], "coat() `at`"), 10., "coat() `at` r");
        }
        ADD(o.at, one);
        ADD(o.size, ((D2){{r * 3., r * 3.}}));
    }
    if (!BAD && !n) star_fail(s, "coat() `at` is no place at all");
    if (BAD) return num_(0.);
    const RField dome = {.is = FIELD_PUNCH, .punch = {NEW(RPunches, o), PUNCH_IS_CUT}};
    return two_(s, FIELD_HOW_MIN, step_(s, dome, .02, .24), plus_(s, plus_(s, by_(s, dome, .75), num_(.25)), by_(s, plus_(s, cloud(usual * .9, .66, .35, seed + 7), num_(-.5)), .9)));
}

static bool rusty(Text t) { static const char *const IRON[] = {"rust", "steel", "iron", "cast", "metal", "tin"}; for (size_t i = 0; i < COUNT(IRON); i++) if (recipe_is(t, IRON[i])) return true; return false; }
static RField *kept_by(Star *s, const RField *mask, RField kept) { return box_(s, mask ? both_(s, *mask, kept) : kept); }
static RField usual_of(Bound *b, const char *n, double or, double most_) {
    Star *s = b->s; const double x = real(b, n, or);
    if (!BAD && !among(x, 0., most_)) star_fail(s, "%s is from 0 to %g, not %g", call_what(b, n), most_, x);
    return num_(x);
}
#define ONE(n, or, most_) (usual_of(&b, n, or, most_).num)
Val call_coated(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "coat", 1, "coat", "on", "by", "much", "at", "leaks", "lost", "rag", "size", "primer", "thick", "lift", "halo", "runs", "stain", "crackle", "rough", "seed");
    const double size = over_nothing(s, real(&b, "size", .05), 5., "coat() `size`"), much = call_share(&b, "much", .3);
    const uint32_t seed = count(&b, "seed", 1, 0);
    if (BAD) return WRONG_;
    // ---- what it is on
    const Val on = got(&b, "on"); const Text name = !given(on) ? T("rust") : is_text(on) ? said(on) : T("");
    RLayers o = {0};
    CallLook look = call_LOOK;
    look.seed = seed;
    const RLayers under = name.n ? call_ready(s, name, &look) : call_layers(s, on, "coat() `on`");
    const bool rusts = rusty(name);
    if (BAD) return WRONG_;
    for (size_t i = 0; i < under.n; i++) ADD(o, under.p[i]);
    // ---- where it is lost, over .5
    RField lost = num_(0.); bool any = false;
#define LOSE(f) do { const RField one_ = (f); lost = any ? more_(s, lost, one_) : one_; any = true; } while (0)
    const RField torn = plus_(s, cloud(size * .35, .68, .4, seed * 16 + 9), num_(-.5));
    if (has(&b, "lost")) {
        const RField own = call_on_paint(s, got(&b, "lost"), "coat() `lost`"); const double rag = ONE("rag", 0., 4.);
        LOSE(rag > 0. ? plus_(s, own, by_(s, torn, rag)) : own);
    } else if (has(&b, "rag")) STOP("coat() `rag` tears the edge of your own mask, lost=<field>; the others are torn by themselves");
    double take[CAUSES] = {0.};
    const bool placed = has(&b, "at") || has(&b, "leaks") || has(&b, "lost");
    if (has(&b, "by")) causes_of(&b, much, take); else if (!placed) { take[BY_KNOCKS] = much; take[BY_WET] = much; take[BY_AGE] = much * .6; }
    for (int i = 0; i < CAUSES && !BAD; i++) if (take[i] > 0.) LOSE(cause(s, i, take[i], size, seed));
    if (has(&b, "at")) LOSE(spots(s, got(&b, "at"), size, seed));
    if (has(&b, "leaks")) {
        // Below each, in a tongue that thins out.
        const RLineOns at = call_places(s, got(&b, "leaks"), "coat() `leaks`");
        const RField wet = {.is = FIELD_RUNS, .runs = {.at = at, .long_ = size * 7., .wide = size * 1.5, .share = 1., .seed = seed + 3}};
        LOSE(lost_by(s, step_(s, wet, .0, .5), .72, cloud(size * .8, .64, .4, seed * 16 + 11)));
    }
    // Its border breaks at three sizes: bays, along small plates, and crumbs. Cracks run out of the bare places and open towards them.
    if (any) {
        RField plates = cloud(size * .20, .5, .2, seed * 16 + 28), net = cloud(size * .55, .5, .45, seed * 16 + 29);
        plates.noise.kind = PATTERN_KIND_FACETS;
        net.noise.kind = PATTERN_KIND_CRACKS; net.noise.octaves = 5;
        lost = plus_(s, lost, both_(s, step_(s, lost, .15, .42), plus_(s, by_(s, plus_(s, plates, num_(-.5)), .12), by_(s, plus_(s, cloud(size * .07, .7, 0., seed * 16 + 30), num_(-.5)), .16))));
        const RField open = both_(s, step_(s, lost, .20, .50), step_(s, cloud(size * 2.4, .5, .2, seed * 16 + 31), .44, .60));
        LOSE(step_(s, two_(s, FIELD_HOW_SUB, net, by_(s, open, .07)), .02, -.02));
    }
    // ---- how it is there
    const Val laid = got(&b, "coat"); double three_[3];
    const bool own_coat = is_text(laid) ? call_layers_named(s, said(laid)) : !call_tried(s, laid, three_, 3);
    const double thick = ONE("thick", .00025, .02), lift = ONE("lift", .5, 1.), halo = ONE("halo", rusts ? .5 : .2, 1.), runs = ONE("runs", rusts ? .6 : .2, 1.), crackle = ONE("crackle", 0., 1.), gloss = ONE("rough", .42, 1.);
    const D3 stain = has(&b, "stain") ? call_color(s, got(&b, "stain"), "coat() `stain`") : rusts ? call_color_of("#6b3414") : call_color_of("#4a3d2e");
    if (has(&b, "rough") && own_coat) STOP("coat() `rough` is of a coat that is one colour; this one is a material and has its own");
    if (BAD) return WRONG_;
    if (!any) lost = num_(0.);
    const double reach = most(size * 1.2, .02), fine = most(least(size * .008, .0004), .0001);
    const RField far = any ? (RField){.is = FIELD_MARGIN, .margin = {box_(s, lost), reach}} : num_(-reach);
    const RField kept = step_(s, far, fine, -fine), patch = cloud(size * 2.2, .5, .2, seed * 16 + 13), place = step_(s, patch, .38, .66);
    // Scale: flakes of unlike size that stand in steps, thickest in the middle, and an orange rim where the rust is young.
    if (rusts) {
        RField big = cloud(size * .30, .5, .35, seed * 16 + 32), small = cloud(size * .10, .5, .25, seed * 16 + 33);
        big.noise.kind = PATTERN_KIND_FACETS; small.noise.kind = PATTERN_KIND_FACETS;
        const RField scale = plus_(s, by_(s, big, thick * 2.6), by_(s, small, thick * .9)), deep = step_(s, far, 0., size * .45);
        ADD(o, (RLayer){.height = box_(s, both_(s, scale, deep)), .mask = box_(s, step_(s, far, -fine, fine))});
        ADD(o, (RLayer){.color = shades(s, big, call_color_of("#4a2413"), call_color_of("#7a3d1c"), call_color_of("#94532a")), .mask = box_(s, by_(s, both_(s, deep, step_(s, big, .35, .75)), .5))});
        ADD(o, (RLayer){.color = ink(s, call_color_of("#8c4a22")), .rough = box_(s, num_(.9)), .mask = box_(s, by_(s, both_(s, step_(s, far, size * .22, 0.), step_(s, cloud(size * .4, .65, .2, seed * 16 + 34), .40, .66)), .6))});
    }
    // What has been bare longest is darkest and deepest, away from the edge.
    if (rusts) ADD(o, (RLayer){.color = ink(s, d3(.42, .36, .34)), .multiply = true, .mask = box_(s, both_(s, step_(s, far, size * .05, size * .7), by_(s, step_(s, cloud(size * .7, .7, .3, seed * 16 + 15), .35, .7), .75)))});
    // ---- the primer looks out in a band that is broad here and gone there
    const Val first = got(&b, "primer");
    if (given(first) && !(first.kind == V_BOOL && !first.b)) {
        const D3 c = first.kind == V_BOOL ? call_color_of("#8d8a80") : call_color(s, first, "coat() `primer`");
        const RField wide_ = by_(s, step_(s, cloud(size * .9, .62, .3, seed * 16 + 17), .40, .80), size * .22), into = two_(s, FIELD_HOW_SUB, far, wide_);
        ADD(o, (RLayer){.color = shades(s, cloud(size * .5, .6, 0., seed * 16 + 18), scaled(c, .82), c, scaled(c, 1.12)), .rough = box_(s, num_(.72)), .metal = box_(s, num_(0.)), .height = box_(s, num_(thick * .5)), .fill = .8, .mask = box_(s, step_(s, into, fine, -fine))});
    }
    // ---- the coat: it buries what is under it, and stands up in places along its edge
    // Here and there along it, never all round: a ring about every chip is what looks made.
    const RField stands = both_(s, step_(s, cloud(size * .55, .55, .2, seed * 16 + 19), .50, .64), step_(s, cloud(size * 2.6, .5, .2, seed * 16 + 20), .42, .60));
    const RField lip = both_(s, step_(s, far, -size * .09, 0.), stands);
    ADD(o, (RLayer){.height = box_(s, plus_(s, num_(thick), by_(s, lip, thick * 5. * lift))), .fill = .92, .mask = box_(s, kept)});
    if (own_coat) {
        const RLayers coat = call_layers(s, got(&b, "coat"), "coat() `coat`");
        for (size_t i = 0; i < coat.n; i++) { RLayer l = coat.p[i]; l.mask = kept_by(s, l.mask, kept); ADD(o, l); }
    } else {
        // Whole, it is not one colour either: it was laid on by hand, and faded where the light is.
        const D3 c = call_color(s, got(&b, "coat"), "coat() `coat`"); const double grey = (c.c[0] + c.c[1] + c.c[2]) / 3.;
        const D3 pale = between(scaled(c, 1.16), d3(grey, grey, grey), .10);
        ADD(o, (RLayer){.color = shades(s, plus_(s, by_(s, cloud(size * 7., .55, .3, seed * 16 + 21), .7), by_(s, cloud(size * .5, .7, 0., seed * 16 + 22), .3)), scaled(c, .84), c, pale),
            .rough = box_(s, plus_(s, num_(gloss - .10), by_(s, cloud(size * 1.6, .7, .3, seed * 16 + 23), .20))), .metal = box_(s, num_(0.)), .mask = box_(s, kept), .height = box_(s, by_(s, cloud(.0035, .5, 0., seed * 16 + 24), .00002))});
    }
    if (crackle > 0.) {
        RField net = cloud(size * .36, .5, .5, seed * 16 + 25);
        net.noise.kind = PATTERN_KIND_CRACKS; net.noise.octaves = 5;
        const RField line = both_(s, both_(s, step_(s, net, .065, .015), kept), step_(s, patch, .62 - .45 * crackle, .80 - .45 * crackle));
        ADD(o, (RLayer){.color = ink(s, d3(.34, .31, .28)), .multiply = true, .height = box_(s, num_(-thick)), .mask = box_(s, line)});
    }
    // ---- what comes of it: shade under a lip that stands off, a stain round the place, and what ran down from it
    if (lift > 0.) ADD(o, (RLayer){.color = ink(s, d3(.30, .27, .25)), .multiply = true, .mask = box_(s, by_(s, both_(s, both_(s, step_(s, far, size * .035, 0.), step_(s, far, -fine, fine)), stands), .8 * lift))});
    if (halo > 0. && any) {
        const RField ring = step_(s, plus_(s, far, by_(s, plus_(s, cloud(size * .8, .65, .3, seed * 16 + 27), num_(-.5)), size * .55)), -size * .5, size * .02);
        ADD(o, (RLayer){.color = ink(s, stain), .rough = box_(s, num_(.78)), .mask = box_(s, by_(s, both_(s, both_(s, both_(s, ring, ring), place), kept), halo * .85))});
    }
    if (runs > 0. && any) {
        const RField down = {.is = FIELD_RUNS, .runs = {.of = box_(s, lost), .long_ = size * 5., .wide = size * .13, .share = .55, .seed = seed + 5}};
        const RField broken = plus_(s, num_(.55), by_(s, (RField){.is = FIELD_NOISE, .noise = {.kind = PATTERN_KIND_FBM, .size = size * .12, .stretch = {{9., 1., 1.}}, .octaves = 5, .rough = .5, .seed = seed + 6, .share = .5, .laid = LIE_WAY, .way = {true, UP}}}, .8));
        ADD(o, (RLayer){.color = shades(s, down, between(stain, d3(.45, .34, .24), .35), stain, scaled(stain, .7)), .rough = box_(s, num_(.74)), .mask = box_(s, by_(s, both_(s, both_(s, two_(s, FIELD_HOW_MIN, by_(s, down, 1.5), num_(1.)), broken), step_(s, far, size * .12, 0.)), runs))});
    }
    if (BAD) return WRONG_;
    return call_mat(s, o);
}
