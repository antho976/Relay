// A coat of paint, plaster, lacquer, plate or glaze that fails for a reason: tex.coat. And what it is made of, for whoever builds their own: tex.margin,
// how far the edge of any mask is; tex.runs, what ran down from it; tex.round, a place on a body by its angle and height. No Rust has these.
#include "call/in.h"

static const D3 UP = {{0., 0., 1.}};

// ---- places
/// A place of a surface: (x, y, z) near it, or the six numbers of tex.round and of a line: a place inside, and the way out of it. False, and nothing told: it is none.
static bool one_place(Star *s, Val v, RLineOn *o) {
    const Val *p; size_t n = 0; double x[6];
    if (BAD) return false;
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
/// The fine tile by a name of call/names.h.
static RU8RealOpt fine_tile(const char *name) {
    for (size_t i = 0; i < call_GRAINS.n; i++) if (!strcmp(name, call_GRAINS.of[i])) return (RU8RealOpt){true, {(uint8_t)(i + 1), 1.}};
    return (RU8RealOpt){0};
}
/// Plates of what is brittle, those of `seed` always the same ones, by the `which`th number of each.
static RField flakes(double size, uint32_t seed, uint32_t which) {
    return (RField){.is = FIELD_NOISE, .noise = {.kind = PATTERN_KIND_PLATES, .size = size, .stretch = {{1., 1., 1.}}, .octaves = 0, .rough = .5, .seed = seed, .share = .5, .shift = (double)which}};
}
/// What a thin stain leaves of the light it lies in: laid over, it darkens and warms, and is no veil of its own colour.
static D3 filter(D3 c, double much) {
    const double top = most(most(c.c[0], c.c[1]), most(c.c[2], 1e-6)), dim = within(.45 + top, 0., .85);
    D3 o;
    for (int k = 0; k < 3; k++) o.c[k] = 1. - much * (1. - dim * pow(within(c.c[k] / top, 0., 1.), .55));
    return o;
}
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
    // How it breaks: in plates, some of them broken again. Those near the bare places go one by one, so its border is theirs, with whole flakes left standing in
    // the bare and small ones gone from the sound; and the cracks between those that are left run into it. `soon`: 0 where it is sound, 1 where it is about to go.
    const uint32_t salt = seed * 16;
    const double broke = size * .5, fine = 1e-5;
    const RField before = lost, soon = any ? step_(s, before, .10, .42) : num_(0.);
    if (any) lost = plus_(s, lost, both_(s, soon, plus_(s, by_(s, plus_(s, flakes(broke, salt + 28, 0), num_(-.5)), .46), by_(s, plus_(s, cloud(size * .16, .6, 0., salt + 30), num_(-.5)), .14))));
    // ---- how it is there
    const Val laid = got(&b, "coat"); double three_[3];
    const bool own_coat = is_text(laid) ? call_layers_named(s, said(laid)) : !call_tried(s, laid, three_, 3);
    const double thick = ONE("thick", .00025, .02), lift = ONE("lift", .5, 1.), halo = ONE("halo", rusts ? .5 : .2, 1.), runs = ONE("runs", rusts ? .6 : .2, 1.), crackle = ONE("crackle", 0., 1.), gloss = ONE("rough", .42, 1.);
    const D3 stain = has(&b, "stain") ? call_color(s, got(&b, "stain"), "coat() `stain`") : rusts ? call_color_of("#6b3414") : call_color_of("#4a3d2e");
    if (has(&b, "rough") && own_coat) STOP("coat() `rough` is of a coat that is one colour; this one is a material and has its own");
    if (BAD) return WRONG_;
    if (!any) lost = num_(0.);
    const double reach = most(size * 1.2, .02);
    const RField far = any ? (RField){.is = FIELD_MARGIN, .margin = {box_(s, lost), reach}} : num_(-reach);
    const RField kept = step_(s, far, fine, -fine), place = step_(s, cloud(size * 2.2, .5, .2, salt + 13), .38, .66);
    // ---- rust: scale in plates that stand in steps, grain on them, pits of all sizes; dark where it is old, orange where it is young: by the edge, in the pits
    if (rusts) {
        const double scale = size * .36;
        const RField plate = flakes(scale, salt + 32, 0), grain = cloud(size * .07, .72, 0., salt + 33), deep = step_(s, far, 0., size * .35), old = step_(s, cloud(size * .9, .62, .3, salt + 15), .36, .62);
        RField pit = cloud(size * .20, .5, .3, salt + 35), split = cloud(scale, .5, 0., salt + 32);
        pit.noise.kind = PATTERN_KIND_PITS; pit.noise.share = .7;
        split.noise.kind = PATTERN_KIND_FRACTURES; split.noise.share = .85; split.noise.wide = size * .022;
        const RField tone = plus_(s, by_(s, plate, .75), plus_(s, by_(s, grain, .55), num_(-.15)));
        const RField stands_ = plus_(s, both_(s, plus_(s, by_(s, plate, thick * 3.2), both_(s, plate, (RField){.is = FIELD_PIXEL, .pixel = 2.6})), plus_(s, by_(s, deep, .9), num_(.1))),
            both_(s, plus_(s, grain, num_(-.5)), plus_(s, (RField){.is = FIELD_PIXEL, .pixel = 1.3}, num_(thick * .5))));
        ADD(o, (RLayer){.color = shades(s, tone, call_color_of("#241510"), call_color_of("#553020"), call_color_of("#8a5634")), .rough = box_(s, plus_(s, num_(.70), by_(s, grain, .28))), .metal = box_(s, num_(0.)),
            .height = box_(s, stands_), .fill = 1., .mask = box_(s, step_(s, far, -fine, fine))});
        ADD(o, (RLayer){.color = ink(s, call_color_of("#a5632f")), .mask = box_(s, by_(s, both_(s, step_(s, plus_(s, far, by_(s, plus_(s, cloud(size * .35, .7, .2, salt + 34), num_(-.5)), size * -.7)), size * .15, 0.), step_(s, grain, .22, .85)), .80))});
        ADD(o, (RLayer){.color = ink(s, d3(.36, .32, .32)), .multiply = true, .mask = box_(s, both_(s, both_(s, old, deep), step_(s, plus_(s, by_(s, plate, .6), by_(s, grain, .4)), .72, .38)))});
        ADD(o, (RLayer){.color = ink(s, d3(.34, .27, .24)), .multiply = true, .height = box_(s, num_(-thick * 1.4)), .mask = box_(s, by_(s, both_(s, more_(s, split, pit), step_(s, far, 0., size * .06)), .8))});
    }
    // ---- the primer looks out in a band that is broad here and gone there, broken as the coat is; none round a pinhole
    const Val first = got(&b, "primer");
    if (given(first) && !(first.kind == V_BOOL && !first.b)) {
        const D3 c = first.kind == V_BOOL ? call_color_of("#8d8a80") : call_color(s, first, "coat() `primer`");
        const RField wide_ = both_(s, by_(s, step_(s, cloud(size * 1.1, .6, .3, salt + 17), .42, .78), size * .34), step_(s, before, .34, .50));
        const RField into = two_(s, FIELD_HOW_SUB, far, plus_(s, wide_, both_(s, by_(s, plus_(s, flakes(size * .3, salt + 36, 0), num_(-.6)), size * .5), step_(s, wide_, 0., size * .1))));
        const RField mask = both_(s, step_(s, into, fine, -fine), step_(s, wide_, size * .01, size * .03)), worn = cloud(size * .10, .7, 0., salt + 18);
        ADD(o, (RLayer){.color = shades(s, worn, scaled(c, .66), c, scaled(c, 1.12)), .rough = box_(s, num_(.74)), .metal = box_(s, num_(0.)), .height = box_(s, plus_(s, num_(thick * .5), (RField){.is = FIELD_PIXEL, .pixel = .14})), .fill = .85, .grain = fine_tile("paint"), .mask = box_(s, mask)});
        if (rusts) ADD(o, (RLayer){.color = ink(s, filter(stain, .85)), .multiply = true, .mask = box_(s, by_(s, both_(s, mask, step_(s, cloud(size * .4, .72, .3, salt + 37), .42, .72)), .8))});
    }
    // ---- the coat: it buries what is under it. Near the bare places its plates stand at unlike heights, and some have let go and stand off at their edge.
    const RField off = both_(s, step_(s, flakes(broke, salt + 28, 1), .50, .66), step_(s, cloud(size * 2.6, .5, .2, salt + 20), .40, .58));
    const RField lip = both_(s, step_(s, far, -size * .13, 0.), off);
    const RField step_up = plus_(s, num_(thick), (RField){.is = FIELD_PIXEL, .pixel = .48});
    const RU8RealOpt skin = fine_tile(gloss > .62 ? "paint" : gloss < .3 ? "glaze" : "sprayed");
    if (any) ADD(o, (RLayer){.height = box_(s, both_(s, step_up, plus_(s, plus_(s, num_(1.), by_(s, lip, 3.2 * lift)), by_(s, both_(s, plus_(s, flakes(broke, salt + 28, 2), num_(-.5)), soon), 1.2 * lift)))), .fill = .96, .grain = skin, .mask = box_(s, kept)});
    else ADD(o, (RLayer){.height = box_(s, num_(thick)), .fill = .96, .grain = skin});
    if (own_coat) {
        const RLayers coat = call_layers(s, got(&b, "coat"), "coat() `coat`");
        for (size_t i = 0; i < coat.n; i++) { RLayer l = coat.p[i]; l.mask = kept_by(s, l.mask, kept); ADD(o, l); }
    } else {
        // Whole, it is not one colour either: faded in broad places and where it looks up, chalked, washed down in streaks, rubbed.
        const D3 c = call_color(s, got(&b, "coat"), "coat() `coat`"); const double grey = (c.c[0] + c.c[1] + c.c[2]) / 3.;
        // What is glossy sheds dirt and does not chalk: enamel, glaze, new paint.
        const double dull = within(gloss * 2.6 - .3, 0., 1.), much_ = .3 + .7 * dull;
        const D3 pale = between(c, between(scaled(c, 1.22), d3(grey * 1.25, grey * 1.2, grey * 1.08), .22), much_);
        const RField broad = cloud(size * 8., .58, .4, salt + 21), up = step_(s, (RField){.is = FIELD_FACING, .facing = UP}, .1, .9);
        ADD(o, (RLayer){.color = shades(s, plus_(s, plus_(s, by_(s, broad, 1.05), num_(-.12)), plus_(s, by_(s, cloud(size * .8, .6, .3, salt + 22), .16), by_(s, up, .18))), scaled(c, 1. - .26 * much_), c, pale),
            .rough = box_(s, plus_(s, num_(gloss - .16), plus_(s, by_(s, cloud(size * 1.6, .62, .3, salt + 23), .22), by_(s, broad, .12)))), .metal = box_(s, num_(0.)), .mask = box_(s, kept), .height = box_(s, by_(s, cloud(most(size * .16, .004), .5, 0., salt + 24), .00004 * much_))});
        // And near by: chalk in fine clouds, dirt in the pores, here and there a rub.
        RField pores = cloud(size * .10, .5, .3, salt + 43), rubs = cloud(size * 1.4, .5, 0., salt + 44);
        pores.noise.kind = PATTERN_KIND_PITS; pores.noise.share = .5;
        rubs.noise.kind = PATTERN_KIND_SCRATCHES; rubs.noise.share = .38; rubs.noise.wide = size * .010; rubs.noise.octaves = 5;
        ADD(o, (RLayer){.color = ink(s, d3(.80, .80, .78)), .multiply = true, .mask = box_(s, by_(s, both_(s, step_(s, cloud(size * .24, .74, .3, salt + 45), .40, .72), kept), .55 * dull))});
        ADD(o, (RLayer){.color = ink(s, d3(.42, .39, .35)), .multiply = true, .height = box_(s, num_(-thick * .5)), .mask = box_(s, by_(s, both_(s, both_(s, pores, kept), step_(s, cloud(size * 1.8, .6, .4, salt + 47), .52, .74)), .7))});
        ADD(o, (RLayer){.color = ink(s, between(pale, d3(.62, .60, .56), .35)), .rough = box_(s, num_(least(gloss + .2, .9))), .height = box_(s, num_(-thick * .25)), .mask = box_(s, by_(s, both_(s, both_(s, rubs, kept), step_(s, cloud(size * 4., .5, .3, salt + 46), .42, .62)), .75))});
        RField wash = cloud(size * .22, .6, .15, salt + 38);
        wash.noise.stretch = d3(16., 1., 1.); wash.noise.laid = LIE_WAY; wash.noise.way = (RD3Opt){true, UP};
        ADD(o, (RLayer){.color = ink(s, d3(.70, .69, .65)), .multiply = true, .mask = box_(s, by_(s, both_(s, both_(s, step_(s, wash, .46, .74), step_(s, cloud(size * 5., .55, .3, salt + 39), .40, .70)), kept), dull * .75))});
    }
    // ---- its cracks: they break it in height, run to the bare places, and lie thick in one quarter and not at all in the next
    if (any || crackle > 0.) {
        RField net = cloud(broke, .5, 0., salt + 28);
        net.noise.kind = PATTERN_KIND_FRACTURES; net.noise.wide = size * .022; net.noise.share = .55 + .35 * crackle;
        RField where_ = both_(s, step_(s, before, .06, .30), step_(s, cloud(size * 2.4, .5, .2, salt + 31), .44, .58));
        if (crackle > 0.) where_ = more_(s, where_, step_(s, cloud(size * 3.2, .55, .3, salt + 25), .70 - .50 * crackle, .80 - .50 * crackle));
        const RField line = both_(s, both_(s, net, kept), where_);
        ADD(o, (RLayer){.color = ink(s, rusts ? d3(.20, .135, .10) : d3(.26, .23, .20)), .multiply = true, .rough = box_(s, num_(.85)), .height = box_(s, by_(s, step_up, -1.3)), .mask = box_(s, line)});
    }
    // ---- what comes of it: shade under its edge, deeper where that stands off; rust that creeps out from under it; what ran down
    if (lift > 0. && any) ADD(o, (RLayer){.color = ink(s, d3(.20, .17, .16)), .multiply = true, .mask = box_(s, both_(s, both_(s, step_(s, far, size * .034, 0.), step_(s, far, -fine, fine)), plus_(s, num_(.20), by_(s, off, 1.1 * lift))))});
    if (halo > 0. && any) {
        const RField ragged = plus_(s, far, by_(s, plus_(s, cloud(size * .6, .70, .3, salt + 27), num_(-.5)), size * .7)), ring = step_(s, ragged, -size * .55, size * .05);
        ADD(o, (RLayer){.color = ink(s, filter(stain, 1.)), .multiply = true, .mask = box_(s, by_(s, both_(s, both_(s, both_(s, ring, ring), both_(s, place, step_(s, before, .16, .44))), kept), least(halo * 1.5, 1.)))});
        // From under the edge itself, in tongues: a thin crust that hides the paint, or it would be a veil of a third colour.
        const RField under_it = step_(s, plus_(s, far, by_(s, cloud(size * .22, .70, .2, salt + 40), size * .36)), size * .125, size * .150);
        ADD(o, (RLayer){.color = shades(s, cloud(size * .10, .7, 0., salt + 41), scaled(stain, .75), rusts ? call_color_of("#7d4524") : stain, rusts ? call_color_of("#a06436") : scaled(stain, 1.2)), .rough = box_(s, num_(.86)),
            .height = box_(s, both_(s, cloud(size * .08, .7, 0., salt + 42), plus_(s, num_(thick * .5), (RField){.is = FIELD_PIXEL, .pixel = 1.2}))), .mask = box_(s, by_(s, both_(s, both_(s, under_it, step_(s, before, .30, .34)), kept), least(halo * 2., 1.)))});
    }
    if (runs > 0. && any) {
        const RField down = {.is = FIELD_RUNS, .runs = {.of = box_(s, lost), .long_ = size * 5., .wide = size * .20, .share = .32, .seed = seed + 5}};
        RField streak = cloud(size * .12, .55, .1, seed + 6);
        streak.noise.stretch = d3(12., 1., 1.); streak.noise.laid = LIE_WAY; streak.noise.way = (RD3Opt){true, UP};
        const RField broken = step_(s, streak, .22, .66), below = both_(s, broken, step_(s, far, size * .12, 0.));
        ADD(o, (RLayer){.color = ink(s, filter(stain, 1.)), .multiply = true, .rough = box_(s, num_(.72)), .mask = box_(s, by_(s, both_(s, two_(s, FIELD_HOW_MIN, by_(s, down, 1.9), num_(1.)), below), least(runs * 1.4, 1.)))});
        ADD(o, (RLayer){.color = ink(s, stain), .rough = box_(s, num_(.80)), .mask = box_(s, by_(s, both_(s, step_(s, down, .50, .80), below), runs))});
    }
    if (BAD) return WRONG_;
    return call_mat(s, o);
}
