// What grows: a trunk with its branches, a leaf, a flower, a mushroom.
#include "start/live.h"

static double turned(size_t i) { return deg(137.508 * (double)i + 20.); }
/// Its tips by name, first to last.
static const char *const TIPS[9] = {"tip 1", "tip 2", "tip 3", "tip 4", "tip 5", "tip 6", "tip 7", "tip 8", "tip 9"};
static D3 out_of(double a, double up) { return d3(sin(a) * cos(up), -cos(a) * cos(up), sin(up)); }

// ---- trees: `branches` great ones, each forked, off a trunk whose foot spreads
static void tree(StartWork *w) {
    const double s = start_long(w->ask->kind, w->ask->form), thick = start_set(w, "thick"), spread = start_set(w, "spread"), bend = start_set(w, "bend"); const size_t many = (size_t)floor(start_set(w, "branches") + .5); const bool tall = start_is(w, "tall"), palm = start_is(w, "palm"), twisted = start_is(w, "twisted");
    const double r = (tall ? .030 : palm ? .026 : twisted ? .062 : .046) * s * thick, top = (tall ? .93 : palm ? .86 : twisted ? .56 : .62) * s, lean = (twisted ? .10 : .02) * s + bend * .22 * s; StartRow rows[13];
    #define UPON(t) d3(sin((t) * (twisted ? 5.2 : 3.)) * lean * (.35 + (t)), cos((t) * (twisted ? 4.1 : 2.) + .4) * lean * .55 * (t), (t) * top)
    static const double FOOT[6][2] = {{0., 1.34}, {.05, 1.14}, {.14, 1.}, {.55, .82}, {.85, .62}, {1., .45}};
    for (int i = 0; i < 13; i++) { const double t = pow((double)i / 12., 1.4); const D3 p = UPON(t); const double k = start_by(FOOT, 6, t) * r * (palm ? 1. : lerpd(1., .45, within((t - .85) / .15, 0., 1.))), q[5] = {p.c[0], p.c[1], p.c[2] + (i ? 0. : .4 * r), k, k}; for (int c = 0; c < 5; c++) rows[i][c] = q[c]; }
    start_tube(w, (const StartRow *)rows, 13, FRONT_, 0., false, 0., false);
    for (size_t i = 0; i < 5; i++) {
        const double a = turned(i * 2 + 1); const D3 o = out_of(a, 0.);
        start_limb(w, ROWS({o.c[0] * r * .55, o.c[1] * r * .55, r * 2.2, r * .40, r * .46}, {o.c[0] * r * 1.25, o.c[1] * r * 1.25, r * .75, r * .36, r * .42}, {o.c[0] * r * 2.1, o.c[1] * r * 2.1, r * .22, r * .26, r * .26}, {o.c[0] * r * 3.1, o.c[1] * r * 3.1, r * .04, r * .13, r * .13}), UP_, r * .8, false);
    }
    // Flat on the ground.
    start_ball(w, d3(0., 0., -4. * r), d3(9. * r, 9. * r, 4. * r), NO_, .04 * r, false);
    start_cuts(w, false);
    for (size_t i = 0; i < many; i++) {
        const double on = many > 1 ? (double)i / (double)(many - 1) : 1., a = turned(i);
        if (palm) {
            // Fronds out of its crown, hanging over.
            const double f = 6.283185307179586 * (double)i / (double)many + .3, l = .30 * s * lerpd(.7, 1.2, spread), rise = (i % 2 ? .75 : .35); const D3 c = UPON(1.), o = out_of(f, 0.), side = d3(cos(f), sin(f), 0.); StartRow q[7]; D3 rim[14], in[5]; const double wide_ = .055 * s;
            for (int k = 0; k < 7; k++) {
                const double t = (double)k / 6., z = l * (rise * t * 1.3 - 1.25 * t * t), h = wide_ * sin(3.14159265 * pow(within(t * .92 + .07, 0., 1.), .7)); const D3 p = dadd(c, dadd(dmul(o, l * t * (1. - .12 * t)), d3(0., 0., z))); const double v[5] = {p.c[0], p.c[1], p.c[2], r * .34 * (1. - .75 * t), r * .34 * (1. - .75 * t)};
                for (int e = 0; e < 5; e++) q[k][e] = v[e];
                rim[k] = dadd(p, dadd(dmul(side, h), d3(0., 0., -.35 * h))); rim[13 - k] = dadd(p, dadd(dmul(side, -h), d3(0., 0., -.35 * h)));
                if (k > 0 && k < 6) in[k - 1] = p;
            }
            start_limb(w, (const StartRow *)q, 7, UP_, r * .3, false);
            start_flap(w, rim, 14, in, 5, .010 * s, .006 * s, false);
            if (i < 9) start_spot(w, TIPS[i], d3(q[6][0], q[6][1], q[6][2]), d3(o.c[0], o.c[1], -1.), DOWN_, r * .12, false);
            continue;
        }
        const double t = lerpd(tall ? .34 : .62, .96, on), k = start_by(FOOT, 6, t) * r, l = (tall ? lerpd(.30, .12, on) : lerpd(.44, .32, on)) * s, up = deg(lerpd(lerpd(62., 74., on), lerpd(12., 34., on), spread)); const D3 p = UPON(t), mid = dadd(p, dmul(out_of(a + .16, up - .10), l * .52)), end = dadd(mid, dmul(out_of(a - .12, up + .30), l * .50)); const double br = k * (tall ? .48 : .66);
        start_limb(w, ROWS({p.c[0], p.c[1], p.c[2], br, br}, {lerpd(p.c[0], mid.c[0], .5), lerpd(p.c[1], mid.c[1], .5), lerpd(p.c[2], mid.c[2], .5) - .012 * s, br * .80, br * .80}, {mid.c[0], mid.c[1], mid.c[2], br * .62, br * .62}, {lerpd(mid.c[0], end.c[0], .55), lerpd(mid.c[1], end.c[1], .55), lerpd(mid.c[2], end.c[2], .55), br * .42, br * .42}, {end.c[0], end.c[1], end.c[2], br * .20, br * .20}), UP_, br * .7, false);
        for (int f = 0; f < 2; f++) {
            const D3 from = f ? mid : dadd(between(p, mid, .62), d3(0., 0., -.010 * s)), to = dadd(from, dmul(out_of(a + (f ? .95 : -.85), up * .7 + .25), l * (f ? .40 : .42)));
            start_limb(w, ROWS({from.c[0], from.c[1], from.c[2], br * .44, br * .44}, {lerpd(from.c[0], to.c[0], .5), lerpd(from.c[1], to.c[1], .5), lerpd(from.c[2], to.c[2], .5) + .010 * s, br * .32, br * .32}, {to.c[0], to.c[1], to.c[2], br * .16, br * .16}), UP_, br * .4, false);
        }
        if (i < 9) start_spot(w, TIPS[i], end, dsub(end, mid), FRONT_, br * .3, false);
    }
    const D3 c = UPON(1.);
    start_spot(w, "top", dadd(c, d3(0., 0., rows[12][3] * .6)), UP_, FRONT_, rows[12][3], false);
    const D3 h = UPON(.32);
    start_spot(w, "trunk", d3(h.c[0], h.c[1] - r * .9, h.c[2]), FRONT_, DOWN_, r * .6, false);
    #undef UPON
    w->size = s;
}
const StartKind start_TREE = {.name = "tree", .also = {"trunk", "trunk with branches"}, .forms = {"broad|oak", "tall|birch|poplar", "twisted|olive|dead", "palm"}, .size = {5., 8., 2.2, 6.}, .make = tree,
    .sliders = {{"branches", 0., 9., {5., 8., 4., 8.}}, {"spread", 0., 1., {.5}}, {"thick", .4, 2.5, {1.}}, {"bend", 0., 1., {START_NONE}}}};

// ---- a leaf: up z from its stalk, its upper side to +Y
static void leaf(StartWork *w) {
    // Half as wide by how far up, its edge from the stalk to the tip.
    static const double OVAL[8][2] = {{0., .03}, {.10, .17}, {.28, .27}, {.45, .29}, {.62, .25}, {.78, .17}, {.91, .08}, {1., 0.}}, LONG_[8][2] = {{0., .02}, {.10, .055}, {.28, .080}, {.48, .085}, {.66, .072}, {.82, .048}, {.93, .024}, {1., 0.}}, HEART[8][2] = {{.02, .03}, {-.10, .20}, {-.02, .37}, {.16, .44}, {.38, .39}, {.62, .24}, {.84, .10}, {1., 0.}};
    static const double OAK[14][2] = {{0., .03}, {.10, .06}, {.17, .17}, {.24, .19}, {.29, .10}, {.38, .27}, {.46, .29}, {.51, .14}, {.60, .32}, {.70, .31}, {.74, .16}, {.84, .22}, {.93, .16}, {1., 0.}}, STAR[14][2] = {{.02, .03}, {-.06, .10}, {-.10, .34}, {.04, .28}, {.10, .20}, {.20, .34}, {.44, .52}, {.40, .32}, {.42, .15}, {.56, .20}, {.66, .24}, {.76, .16}, {.86, .10}, {1., 0.}};
    const double l = .10 * start_set(w, "long"), wd = .10 * start_set(w, "wide"), bend = start_set(w, "bend"), t = start_set(w, "thick"); const bool many = start_is(w, "lobed") || start_is(w, "star");
    const double (*q)[2] = start_is(w, "oval") ? OVAL : start_is(w, "long") ? LONG_ : start_is(w, "heart") ? HEART : start_is(w, "lobed") ? OAK : STAR; const size_t n = many ? 14 : 8;
    // It hangs back over its end and folds a little along its middle.
    #define AT_(x, z) d3((x) * wd, -bend * .55 * l * (z) * (z) * ((z) > 0. ? 1. : 0.) - .16 * fabs(x) * wd, .022 + (z) * l * (1. - .20 * bend * fabs(z)))
    D3 rim[28], in[4]; size_t many_ = 0;
    for (size_t i = 0; i < n; i++) rim[many_++] = AT_(q[i][1], q[i][0]);
    for (size_t i = n - 1; i-- > 0;) rim[many_++] = AT_(-q[i][1], q[i][0]);
    for (int i = 0; i < 4; i++) in[i] = AT_(0., .16 + .20 * (double)i);
    start_flap(w, rim, many_, in, 4, .0042 * t, .0010, false);
    StartRow rib[8]; const D3 z0 = d3(0., .004, -.012);
    for (int i = 0; i < 8; i++) { const double z = (double)i / 7.; const D3 p = i < 2 ? between(z0, AT_(0., 0.), (double)i / 1.) : AT_(0., (z - .143) / .857 * .92); const double r = .0024 * t * lerpd(1., .35, z), v[5] = {p.c[0], p.c[1] - .0006, p.c[2], r, r}; for (int c = 0; c < 5; c++) rib[i][c] = v[c]; }
    start_limb(w, (const StartRow *)rib, 8, FRONT_, .0016, false);
    start_spot(w, "stalk", z0, DOWN_, FRONT_, .0026 * t, false);
    start_spot(w, "tip", AT_(0., 1.), d3(0., -bend, 1.), FRONT_, .001, false);
    start_spot(w, "middle", AT_(0., .42), BACK_, UP_, .012, false);
    #undef AT_
    w->size = l + .034;
}
const StartKind start_LEAF = {.name = "leaf", .forms = {"oval", "long|willow|grass", "heart|ivy", "lobed|oak", "star|maple"}, .root = "stalk", .size = {.134}, .make = leaf, .sliders = {{"long", .4, 3., {1.}}, {"wide", .4, 2.5, {1.}}, {"bend", -1., 1., {.25}}, {"thick", .5, 4., {1.}}}};

// ---- a flower on its stalk
static void flower(StartWork *w) {
    const double open = start_set(w, "open"), l = start_set(w, "long") * (start_is(w, "tulip") ? .24 : .20); const size_t many = (size_t)floor(start_set(w, "petals") + .5); const bool daisy = start_is(w, "daisy"), tulip = start_is(w, "tulip"), bell = start_is(w, "bell"), rose = start_is(w, "rose"); const D3 c = d3(0., 0., l);
    start_limb(w, ROWS({0., 0., 0., .0034, .0034}, {.004, .002, l * .5, .0030, .0030}, {0., 0., l, .0036, .0036}), FRONT_, 0., false);
    if (daisy) start_ball(w, dadd(c, d3(0., 0., .004)), d3(.014, .014, .008), NO_, .002, false);
    else {
        // Many petals of a rose close over their middle: filled, so that no air is shut in.
        const double k = rose ? 1. + most((double)many - 5., 0.) / 16. : 1.;
        start_ball(w, dadd(c, d3(0., 0., .0085 * k - .0055)), d3(.0075 * share_of(k, .6), .0075 * share_of(k, .6), .0085 * k), NO_, .003, false);
    }
    if (bell) {
        // One cup, wider to its edge, open above.
        const double e = lerpd(.022, .052, open), h = .062; StartRow out[7], in[7];
        static const double CUP[7][2] = {{0., .22}, {.12, .34}, {.32, .40}, {.55, .46}, {.76, .60}, {.90, .80}, {1., 1.}};
        for (int i = 0; i < 7; i++) { const double t = CUP[i][0], r = CUP[i][1] * e, a[5] = {0., 0., c.c[2] + t * h, r, r}, b[5] = {0., 0., c.c[2] + .008 + t * (h + .010), most(r - .0030, .0015), most(r - .0030, .0015)}; for (int k = 0; k < 5; k++) { out[i][k] = a[k]; in[i][k] = b[k]; } }
        start_tube(w, (const StartRow *)out, 7, FRONT_, 0., true, .002, false);
        start_named(w, "petal", false);
        start_tube(w, (const StartRow *)in, 7, FRONT_, 0., true, .001, false);
        start_cuts(w, false);
        start_ball(w, dadd(c, d3(0., 0., h + .022 + e * .30)), d3(e * 1.6, e * 1.6, .022 + e * .30), NO_, .001, false);
        start_cuts(w, false);
        start_limb(w, ROWS({0., 0., c.c[2] + .004, .0020, .0020}, {0., 0., c.c[2] + h * .86, .0016, .0016}, {0., 0., c.c[2] + h * .96, .0030, .0030}), FRONT_, .001, false);
    } else for (size_t ring = 0; ring < (rose ? 3u : tulip ? 2u : 1u); ring++) for (size_t i = 0; i < many; i++) {
        // A petal: up out of the middle, over by as much as it is open; those farther in stand steeper.
        const size_t of = tulip ? many / 2 + (ring ? 0 : many % 2) : rose ? (many + 2 - ring) / 3 : many;
        if (i >= of) break;
        const double a = 6.283185307179586 * ((double)i + .5 * (double)ring) / (double)of, steep = daisy ? 0. : .30 * (double)ring, o = within(open - steep * .8, 0., 1.), lean0 = deg(lerpd(tulip ? 38. : 8., 92., o)), lean1 = deg(lerpd(tulip ? -14. : -28., daisy ? 100. : 112., o)), long_ = daisy ? .044 : tulip ? .060 : .040 * (1. - .16 * (double)ring), half = daisy ? least(.0095, .044 * 3.0 / (double)of) : tulip ? .024 : .021 * (1. - .16 * (double)ring) * within(6. / (double)of, .5, 1.), start = daisy ? .010 : .004;
        static const double SHAPE[6][2] = {{0., .34}, {.22, .72}, {.48, 1.}, {.72, .96}, {.90, .62}, {1., .16}};
        const D3 r = out_of(a, 0.), side = d3(cos(a), sin(a), 0.); D3 rim[12], in[4], p = dadd(c, dadd(dmul(r, start), d3(0., 0., daisy ? .002 : 0.))); double was = 0.;
        for (int k = 0; k < 6; k++) {
            const double t = SHAPE[k][0], b = lerpd(lean0, lean1, (t + was) * .5), n = lerpd(lean0, lean1, t), h = SHAPE[k][1] * half; const D3 in_ = dadd(dmul(r, -cos(n)), d3(0., 0., sin(n)));
            p = dadd(p, dmul(dadd(dmul(r, sin(b)), d3(0., 0., cos(b))), (t - was) * long_)); was = t;
            const double cup = daisy ? .10 : .40;
            rim[k] = dadd(p, dadd(dmul(side, h), dmul(in_, cup * h))); rim[11 - k] = dadd(p, dadd(dmul(side, -h), dmul(in_, cup * h)));
            if (k > 0 && k < 5) in[k - 1] = p;
        }
        start_flap(w, rim, 12, in, 4, .0030, .0014, false);
        start_named(w, "petal", false);
        if (!ring && i < 9) start_spot(w, TIPS[i], p, dadd(dmul(r, sin(lean1)), d3(0., 0., cos(lean1))), DOWN_, .002, false);
    }
    start_spot(w, "stalk", NO_, DOWN_, FRONT_, .0034, false);
    start_spot(w, "middle", dadd(c, d3(0., 0., daisy ? .012 : .011)), UP_, FRONT_, daisy ? .012 : .005, false);
    w->size = l + (daisy ? .012 : .055);
}
const StartKind start_FLOWER = {.said = true, .name = "flower", .also = {"blossom"}, .forms = {"daisy|sunflower", "tulip", "bell|trumpet|lily", "rose|poppy"}, .root = "stalk", .size = {.212, .295, .255, .255}, .make = flower, .sliders = {{"petals", 3., 24., {13., 6., 5., 15.}}, {"open", 0., 1., {.9, .25, .7, .55}}, {"long", .1, 3., {1.}}}};

// ---- a mushroom: a stalk and a cap, hollow from below
static void mushroom(StartWork *w) {
    const double wd = start_set(w, "wide"), open = start_set(w, "open"), l = start_set(w, "long"), bend = start_set(w, "bend"); const bool cone = start_is(w, "cone"), shelf = start_is(w, "shelf");
    const double r = (cone ? .030 : .046) * wd, high = (cone ? .085 : .068) * l, cap = (cone ? .050 : lerpd(.046, .020, open)) * share_of(wd, .4), st = (cone ? .0065 : .0120) * share_of(wd, .4);
    if (shelf) {
        // A half plate out of a trunk's side: it grows out z, its upper side to +Y.
        start_ball(w, d3(0., 0., .012), d3(.062 * wd, .020, .056 * l), NO_, 0., false);
        start_ball(w, d3(0., -.030, .030), d3(.090 * wd, .022, .080 * l), NO_, .010, false);
        start_cuts(w, false);
        start_ball(w, d3(0., .004, -.004), d3(.034 * wd, .018, .020), NO_, .014, false);
        start_spot(w, "stalk", NO_, DOWN_, FRONT_, .024, false);
        start_spot(w, "top", d3(0., .019, .018), BACK_, UP_, .02, false);
        w->size = .070 * l;
        return;
    }
    #define UPON(t) d3(bend * .030 * (t) * (t), bend * .012 * sin((t) * 3.), (t) * high)
    StartRow rows[8]; static const double STEM[5][2] = {{0., 1.25}, {.12, 1.32}, {.35, 1.}, {.80, .88}, {1., .95}};
    for (int i = 0; i < 8; i++) { const double t = (double)i / 7., k = start_by(STEM, 5, t) * st; const D3 p = UPON(t); const double q[5] = {p.c[0], p.c[1], p.c[2] + (i == 0 ? k * .3 : i == 7 ? cap * .34 : 0.), k, k}; for (int c = 0; c < 5; c++) rows[i][c] = q[c]; }
    // The cap by its outline, turned: rings from its edge to its top, then what is hollow below it.
    const D3 c = UPON(1.); StartRow over[9], under[5]; static const double ROUND[9][2] = {{0., .93}, {.10, 1.}, {.26, .985}, {.40, .935}, {.54, .86}, {.66, .77}, {.76, .67}, {.84, .57}, {.90, .47}}, CONE_[9][2] = {{0., .97}, {.06, 1.}, {.20, .86}, {.36, .70}, {.52, .56}, {.68, .43}, {.82, .31}, {.93, .20}, {1., .12}};
    for (int i = 0; i < 9; i++) { const double *o = cone ? CONE_[i] : ROUND[i], q[5] = {c.c[0], c.c[1], c.c[2] - cap * .22 + o[0] * cap, o[1] * r, o[1] * r}; for (int k = 0; k < 5; k++) over[i][k] = q[k]; }
    for (int i = 0; i < 5; i++) { const double t = (double)i / 4., q[5] = {c.c[0], c.c[1], c.c[2] - cap * .60 + t * cap * .62, r * (.90 - .42 * t * t), r * (.90 - .42 * t * t)}; for (int k = 0; k < 5; k++) under[i][k] = q[k]; }
    start_tube(w, (const StartRow *)over, 9, FRONT_, 0., true, 0., false);
    start_named(w, "cap", false);
    start_tube(w, (const StartRow *)under, 5, FRONT_, 0., true, .004, false);
    start_cuts(w, false);
    start_tube(w, (const StartRow *)rows, 8, FRONT_, 0., false, .005, false);
    start_spot(w, "stalk", NO_, DOWN_, FRONT_, st * 1.2, false);
    start_spot(w, "top", dadd(c, d3(0., 0., cap * .82)), UP_, FRONT_, r * .3, false);
    start_spot(w, "edge", dadd(c, d3(0., -r, -cap * .10)), FRONT_, DOWN_, .004, false);
    start_spot(w, "stem", dadd(UPON(.55), d3(0., -st * .9, 0.)), FRONT_, DOWN_, st * .5, false);
    w->narrow = least(w->narrow, .006);
    #undef UPON
    w->size = high + cap * .82;
}
const StartKind start_MUSHROOM = {.name = "mushroom", .also = {"toadstool"}, .forms = {"round|button", "cone|inkcap", "shelf|bracket"}, .root = "stalk", .size = {.105, .126, .070}, .make = mushroom, .sliders = {{"wide", .4, 3., {1.}}, {"open", 0., 1., {.4}}, {"long", .4, 3., {1.}}, {"bend", 0., 1., {START_NONE}}}};
