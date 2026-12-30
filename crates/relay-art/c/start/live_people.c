// People: their head, trunk, arms, legs and feet, each a part by itself, and all of it put together. The widths are read off the bodies of c/human.
#include "start/live.h"

// ---- the head, from where the neck leaves the trunk
typedef struct { double by, low, neck, jaw, brow, nose, eye; } Face;    // low: how much shorter its neck is
static const Face FACES[3] = {{1., 0., 1., 1., 1., 1., 1.}, {.943, .008, .82, .88, .30, .84, 1.06}, {.955, .028, .74, .84, 0., .60, 1.16}};
static void face(StartWork *w) {
    const Face f = FACES[start_is(w, "woman") ? 1 : start_is(w, "child") ? 2 : 0];
    const double t = start_set(w, "thick") * f.neck, jaw = start_set(w, "jaw") * f.jaw, nose = start_set(w, "nose") * f.nose, l = start_set(w, "long"), h = -f.low;
    // Heights on the face are counted from the eyes down, `l` times as far; `h` is how much higher all of it lies.
    #define DOWN(z) (.190 - (.190 - (z)) * l + h)
    const double throat = most(DOWN(.090), .030);
    start_tube(w, ROWS({0., .002, -.010, .064 * t, .058 * t}, {0., -.002, throat * .35, .054 * t, .051 * t}, {0., -.006, throat * .8, .052 * lerpd(t, 1., .3), .049 * lerpd(t, 1., .3)}, {0., .004, .130 + h, .054, .056}, {0., .008, .175 + h, .050, .060}), FRONT_, 0., true, 0., false);
    start_ball(w, d3(0., -.002, .2130 + h), d3(.0760, .0930, .0840), NO_, .030, false);
    // The face, from the brow to the chin.
    start_tube(w, ROWS({0., -.010, .2120 + h, .0690, .0830}, {0., -.0170, .1830 + h, .0690, .0770}, {0., -.0230, DOWN(.1550), .0650 * share_of(jaw, .15), .0720}, {0., -.0300, DOWN(.1280), .0575 * share_of(jaw, .6), .0660}, {0., -.0400, DOWN(.1060), .0450 * jaw, .0550}, {0., -.0500, DOWN(.0950), .0310 * jaw, .0410}), FRONT_, .12, true, .018, false);
    start_ball(w, d3(0., -.0820, DOWN(.1030)), d3(.0170 * jaw, .0130, .0120), NO_, .026, false);
    if (f.brow > 0.) start_limb(w, ROWS({.0100, -.0890, .2060 + h, .0060 * f.brow + .002, .0060 * f.brow + .002}, {.0330, -.0860, .2090 + h, .0070 * f.brow + .002, .0060 * f.brow + .002}, {.0530, -.0660, .2040 + h, .0060, .0060}), FRONT_, .016, true);
    // The hollows its eyes lie in, and the eyes under their lids.
    start_ball(w, d3(.0330, -.1000, .1890 + h), d3(.0200, .0150, .0125), d3(0., 0., 14.), .014, true);
    start_cuts(w, true);
    start_ball(w, d3(.0325, -.0745, .1880 + h), d3(.0150 * f.eye, .0130, .0112 * f.eye), d3(0., 0., 12.), .0035, true);
    start_named(w, "eye", true);
    const double nz = DOWN(.1580), ny = -.0950 - .0165 * nose;
    start_limb(w, ROWS({0., -.0850, .2010 + h, .0070, .0080}, {0., (-.0880 + ny) / 2., (nz + .2010 + h) / 2., .0075 * share_of(nose, .5), .0090}, {0., ny, nz, .0095 * share_of(nose, .6), .0090 * share_of(nose, .5)}), FRONT_, .012, false);
    start_ball(w, d3(.0095 * share_of(nose, .7), -.0925 - .0060 * nose, nz - .0015), d3(.0058 * share_of(nose, .7), .0100, .0060), NO_, .010, true);
    const double mz = DOWN(.1270);
    start_limb(w, ROWS({-.0220, -.0850, mz + .0010, .0028, .0045}, {-.0095, -.0925, mz + .0040, .0040, .0055}, {.0095, -.0925, mz + .0040, .0040, .0055}, {.0220, -.0850, mz + .0010, .0028, .0045}), FRONT_, .009, false);
    start_limb(w, ROWS({-.0190, -.0855, mz - .0035, .0028, .0045}, {0., -.0915, mz - .0065, .0048, .0055}, {.0190, -.0855, mz - .0035, .0028, .0045}), FRONT_, .004, false);
    start_ball(w, d3(.0745, .0070, .1720 + h), d3(.0072, .0165, .0290), d3(-12., 5., 16.), .010, true);
    start_ball(w, d3(.0825, .0010, .1745 + h), d3(.0045, .0090, .0170), d3(-12., 5., 16.), .006, true);
    start_cuts(w, true);
    w->by = f.by; w->size = .2960 + h;
    start_spot(w, "neck", d3(0., .002, 0.), DOWN_, FRONT_, .058 * t, false);
    start_spot(w, "crown", d3(0., .002, .2970 + h), UP_, FRONT_, .035, false);
    start_spot(w, "brow", d3(0., -.0920, .2280 + h), d3(0., -.95, .3), UP_, .018, false);
    start_spot(w, "temple", d3(.0690, -.0330, .2120 + h), LEFT_, FRONT_, .018, true);
    start_spot(w, "eye", d3(.0325, -.0875, .1880 + h), d3(.14, -1., 0.), DOWN_, .0125 * f.eye, true);
    start_spot(w, "nose", d3(0., ny - .0085, nz), FRONT_, DOWN_, .011, false);
    start_spot(w, "mouth", d3(0., -.0985, mz), FRONT_, DOWN_, .020, false);
    start_spot(w, "chin", d3(0., -.0990, DOWN(.1000)), d3(0., -.8, -.6), DOWN_, .014, false);
    start_spot(w, "ear", d3(.0810, .0080, .1720 + h), d3(1., .25, .15), FRONT_, .014, true);
    start_spot(w, "nape", d3(0., .0600, .1100 + h), BACK_, DOWN_, .025, false);
    #undef DOWN
}
static void head(StartWork *w) { if (w->ask->form > 10) start_bird_head(w); else if (w->ask->form > 2) start_beast_head(w); else face(w); }
const StartKind start_HEAD = {.name = "head", .also = {"face", "bust"}, .forms = {"man", "woman", "child", "dog|wolf", "cat|lion", "bear", "horse", "cow|ox", "deer|goat", "pig|boar", "lizard|crocodile|dragon", "bird|crow", "eagle|hawk", "duck|goose", "owl"},
    .root = "neck", .size = {.296, .272, .256, .217, .105, .36, .72, .56, .33, .26, .27, .12, .20, .15, .15}, .make = head,
    .sliders = {{"long", .5, 2., {1.}}, {"jaw", .5, 1.8, {1.}}, {"nose", .2, 3., {1.}}, {"thick", .5, 1.8, {1.}}}};

// ---- the trunk, from where the legs part up to the neck: heights, y, half as wide, half as deep, and how much of `thick` goes there
typedef struct { double crotch, shoulder[3], neck[3], hip[3]; double rows[13][5]; } Trunk;
static const Trunk TRUNKS[3] = {
    {.835, {.172, .014, 1.418}, {0., .010, 1.475}, {.086, .000, .920}, {{.868, -.010, .118, .083, .7}, {.921, -.010, .139, .101, .8}, {.974, -.018, .138, .104, .9}, {1.027, -.024, .132, .100, 1.1}, {1.081, -.026, .128, .094, 1.2}, {1.134, -.021, .124, .094, 1.2}, {1.187, -.015, .131, .102, 1.}, {1.240, -.010, .143, .108, .8}, {1.293, -.009, .153, .113, .7}, {1.346, -.005, .158, .110, .6}, {1.396, .002, .150, .092, .5}, {1.436, .008, .120, .074, .5}, {1.470, .010, .074, .060, .5}}},
    {.775, {.150, .012, 1.322}, {0., .004, 1.382}, {.090, .004, .860}, {{.808, .000, .140, .083, .9}, {.862, .009, .160, .100, 1.}, {.911, .002, .154, .102, 1.}, {.961, -.012, .143, .094, 1.1}, {1.011, -.022, .128, .084, 1.2}, {1.060, -.027, .116, .080, 1.2}, {1.110, -.024, .117, .083, 1.}, {1.160, -.018, .124, .086, .8}, {1.210, -.014, .131, .089, .7}, {1.259, -.010, .133, .088, .6}, {1.306, -.004, .126, .076, .5}, {1.342, .002, .102, .062, .5}, {1.375, .004, .062, .048, .5}}},
    {.455, {.106, .008, .842}, {0., .004, .894}, {.050, .000, .515}, {{.484, .004, .078, .062, .7}, {.530, .003, .088, .075, .8}, {.565, -.003, .088, .076, .9}, {.599, -.011, .085, .070, 1.1}, {.634, -.016, .082, .066, 1.2}, {.668, -.017, .081, .065, 1.2}, {.703, -.014, .083, .068, 1.}, {.738, -.009, .088, .072, .8}, {.772, -.006, .093, .076, .7}, {.807, -.003, .096, .075, .6}, {.841, .000, .092, .064, .5}, {.866, .003, .072, .050, .5}, {.890, .004, .046, .038, .5}}}};
static const Trunk *trunk_of(const StartWork *w) { return &TRUNKS[start_is(w, "woman") ? 1 : start_is(w, "child") ? 2 : 0]; }
/// Laid down with its foot `up` higher than those numbers have it.
static void trunk(StartWork *w, const Trunk *q, double thick, double up, bool headless) {
    StartRow rows[13]; const bool man = q == &TRUNKS[0], woman = q == &TRUNKS[1]; const double k = q->neck[2] / 1.475;
    for (size_t i = 0; i < 13; i++) {
        const double *r = q->rows[i], by = share_of(thick, r[4]), deep = thick > 1. ? share_of(by, 1.25) : by;
        rows[i][0] = 0.; rows[i][1] = r[1] - (deep - 1.) * r[3] * .35; rows[i][2] = r[0] + up; rows[i][3] = r[2] * by; rows[i][4] = r[3] * deep;
    }
    start_tube(w, HAVE(rows), FRONT_, .08, true, 0., false);
    #define TO(x, y, z) d3((x) * k, (y) * k, (z) * k + up)
    const double fat = share_of(thick, .7);
    // The slope from the neck to the shoulders, breast, seat.
    const double sx = q->shoulder[0] * share_of(thick, .30), hx = q->hip[0] * share_of(thick, .30);
    start_limb(w, ROWS({.020 * k, .024 * k, 1.470 * k + up, .034 * k, .030 * k}, {.090 * k, .020 * k, 1.436 * k + up, .038 * k, .036 * k}, {sx * .94, q->shoulder[1], q->shoulder[2] + up - .004, .046 * k, .048 * k}), UP_, .055 * k, true);
    if (man) start_ball(w, TO(.074, -.080, 1.312), dmul(d3(.076, .030, .056), k * fat), d3(8., 0., 16.), .050 * k, true);
    if (woman) start_ball(w, d3(.064 * share_of(thick, .5), -.080 - .020 * (thick - 1.), 1.196 + up), dmul(d3(.058, .042, .060), fat), d3(16., 0., 14.), .055, true);
    start_ball(w, d3(hx * .86, q->rows[1][1] + q->rows[1][3] * .42, q->hip[2] + up - .010 * k), dmul(woman ? d3(.080, .070, .084) : d3(.074, .066, .080), k * fat), NO_, .060 * k, true);
    if (headless) start_spot(w, "neck", d3(0., q->neck[1], q->neck[2] + up), UP_, FRONT_, .058 * k * (woman ? .86 : 1.), false);
    start_spot(w, "shoulder", d3(sx, q->shoulder[1], q->shoulder[2] + up), d3(1., 0., -.35), FRONT_, .050 * k * share_of(thick, .5), true);
    start_spot(w, "chest", d3(0., rows[8][1] - rows[8][4], rows[8][2]), FRONT_, DOWN_, .05 * k, false);
    start_spot(w, "back", d3(0., rows[8][1] + rows[8][4], rows[8][2]), BACK_, DOWN_, .05 * k, false);
    start_spot(w, "shoulder blade", d3(.080 * k, rows[9][1] + rows[9][4] * .92, rows[9][2]), d3(.35, 1., .15), DOWN_, .035 * k, true);
    start_spot(w, "belly", d3(0., rows[4][1] - rows[4][4], rows[4][2]), FRONT_, DOWN_, .05 * k, false);
    start_spot(w, "side", d3(rows[6][3], rows[6][1], rows[6][2]), d3(1., 0., -.25), FRONT_, .045 * k, true);
    start_spot(w, "tail", d3(0., q->rows[2][1] + rows[2][4], rows[2][2]), d3(0., 1., -.35), DOWN_, .035 * k, false);
    start_spot(w, "hip", d3(hx, q->hip[1], q->hip[2] + up - .01), d3(.06, 0., -1.), FRONT_, .078 * k * share_of(thick, .7), true);
    #undef TO
}
static void torso(StartWork *w) {
    const Trunk *q = trunk_of(w);
    trunk(w, q, start_set(w, "thick"), -q->crotch, true);
    start_spot(w, "hips", d3(0., q->rows[0][1], .01), DOWN_, FRONT_, q->rows[0][2], false);
}
const StartKind start_TORSO = {.name = "torso", .also = {"trunk of a person", "chest"}, .forms = {"man", "woman", "child"}, .root = "hips", .size = {.640, .607, .439}, .make = torso, .sliders = {{"thick", .6, 1.9, {1.}}}};

// ---- an arm from the shoulder, a leg from the hip
static void arm(StartWork *w) {
    const double t = start_set(w, "thick"), l = start_set(w, "long"), bend = deg(start_set(w, "bend") * 145.), e = .295 * l, f = .262 * l;
    // It bends forwards, towards its front.
    const D3 on = d3(0., -sin(bend), cos(bend)), elbow = d3(0., .004, e), side = dcross(on, LEFT_);
    #define FORE(s) dadd(elbow, dmul(on, f * (s)))
    const D3 a = FORE(.18), b = FORE(.42), c = FORE(.75), d = FORE(1.);
    const StartRow all[] = {{0., 0., -.004, .045 * t, .048 * t}, {.004, 0., e * .20, .050 * t, .053 * t}, {.001, -.003, e * .52, .043 * t, .049 * t}, {0., .003, e * .84, .038 * t, .040 * t}, {elbow.c[0], elbow.c[1], elbow.c[2], .037 * t, .037 * t},
        {a.c[0], a.c[1], a.c[2], .043 * t, .039 * t}, {b.c[0], b.c[1], b.c[2], .040 * t, .036 * t}, {c.c[0], c.c[1], c.c[2], .030 * share_of(t, .8), .026 * share_of(t, .8)}, {d.c[0], d.c[1], d.c[2], .0265 * share_of(t, .7), .0200 * share_of(t, .7)}};
    // One skin as far as it bends without folding.
    if (bend < 1.0) start_tube(w, HAVE(all), FRONT_, 0., false, 0., false);
    else { start_limb(w, all, 5, FRONT_, 0., false); start_limb(w, all + 4, 5, side, .006, false); }
    start_ball(w, dsub(elbow, dmul(dadd(FRONT_, dmul(on, sin(bend) * .8)), .023 * t)), d3(.016 * t, .014 * t, .018 * t), NO_, .022, false);
    const D3 front = d3(0., -cos(bend), -sin(bend));
    if (start_is(w, "with hand")) {
        StartAsk h = usual_of(&start_HAND, "relaxed");
        set_to(&h, "thick", share_of(t, .5));
        start_other(w, &h, FORE(.985), on, front, 1., .010, "", false);
    }
    start_spot(w, "shoulder", NO_, DOWN_, FRONT_, .048 * t, false);
    start_spot(w, "elbow", dadd(elbow, d3(0., .036 * t, 0.)), BACK_, DOWN_, .016 * t, false);
    start_spot(w, "wrist", d, on, front, .0232 * share_of(t, .7), false);
    #undef FORE
}
const StartKind start_ARM = {.name = "arm", .forms = {"with hand", "bare"}, .root = "shoulder", .size = {.745, .557}, .make = arm, .sliders = {{"thick", .5, 2., {1.}}, {"long", .5, 2., {1.}}, {"bend", 0., 1., {.12}}}};

static void sole(StartWork *w, double t, double spread, double l) {
    start_limb(w, ROWS({0., .000, .112, .0275 * t, .0360 * t}, {0., .003, .070, .0280 * t, .0385 * t}, {0., .010, .040, .0270 * t, .0380}), FRONT_, 0., false);
    start_limb(w, ROWS({0., .026, .0290, .0265 * t, .0285}, {.001, -.028, .0370, .0275 * t, .0355}, {.002, -.082 * l, .0255, .0370 * t, .0245}, {.002, -.118 * l, .0170, .0410 * t, .0160}), UP_, .022, false);
    start_ball(w, d3(.0270 * t, .004, .076), d3(.0070, .0110, .0110), NO_, .014, false);
    start_ball(w, d3(-.0265 * t, -.002, .082), d3(.0070, .0110, .0110), NO_, .014, false);
    static const double TOES[5][4] = {{-.0270, -.0275, .191, .0138}, {-.0055, -.0055, .187, .0096}, {.0110, .0130, .178, .0090}, {.0255, .0290, .165, .0086}, {.0380, .0420, .148, .0084}};
    for (size_t i = 0; i < 5; i++) {
        const double *q = TOES[i], x = q[1] * t + (q[1] - .005) * spread * .8, y = -(q[2] - q[3] * .8) * l, r = q[3] * share_of(t, .7);
        start_limb(w, ROWS({q[0] * t, -(q[2] - .070) * l, .0160, r * 1.02, r}, {lerpd(q[0] * t, x, .6), lerpd(-(q[2] - .070) * l, y, .6), r * 1.45, r * .92, r * .95}, {x, y, r * .92, r, r * .88}), UP_, .0045, false);
    }
    start_spot(w, "ankle", d3(0., 0., .100), UP_, FRONT_, .0310 * t, false);
    start_spot(w, "heel", d3(0., .053, .028), BACK_, DOWN_, .020, false);
    start_spot(w, "toe", d3(-.0275 * t, -.191 * l, .013), FRONT_, DOWN_, .008, false);
    start_spot(w, "sole", d3(0., -.050, .002), DOWN_, FRONT_, .030, false);
}
/// Three toes ahead and one behind, each with pads and a claw, from where the shank ends down to the ground. web: skin between those ahead.
void start_talons_at(StartWork *w, D3 at, double t, double spread, double n_, bool web, const char *spot, bool both) {
    static const double TOES[4][3] = {{180., 1., 1.}, {180. - 36., .86, .92}, {180. + 36., .86, .92}, {0., .62, .95}};
    static const char *const NAMES[4] = {"toe", "left toe", "right toe", "back toe"};
    const double g = at.c[2]; D3 ends[4];
    start_limb(w, ROWS({at.c[0], at.c[1], g, t * .96, t * 1.04}, {at.c[0], at.c[1] + t * .15, g * .5 + t * .55, t * 1.05, t * 1.10}, {at.c[0], at.c[1] + t * .2, t * 1.15, t * 1.35, t * 1.30}), FRONT_, t * .3, both);
    for (size_t i = 0; i < 4; i++) {
        const double a = deg(180. + (TOES[i][0] - 180.) * (i == 3 ? 1. : lerpd(.45, 1.5, spread))), n = n_ * TOES[i][1], r = t * .98 * TOES[i][2]; const D3 to = d3(sin(a), cos(a), 0.);
        #define ON(s, z) at.c[0] + to.c[0] * n * (s), at.c[1] + to.c[1] * n * (s), z
        start_limb(w, ROWS({ON(.02, r * 1.7), r * 1.05, r * 1.05}, {ON(.36, r * 1.12), r, r}, {ON(.56, r * 1.35), r * .86, r * .90}, {ON(.78, r * .98), r * .88, r * .88}, {ON(1., r * 1.05), r * .70, r * .72}), UP_, r * .6, both);
        start_limb(w, ROWS({ON(1.02, r * 1.10), r * .56, r * .60}, {ON(1.02 + r * 1.7 / n, r * 1.15), r * .42, r * .46}, {ON(1.02 + r * 3. / n, r * .42), r * .16, r * .18}), UP_, r * .15, both);
        start_named(w, "claw", both);
        ends[i] = d3(ON(1., r * .8));
        if (!spot) start_spot(w, NAMES[i], d3(ON(1., r)), to, DOWN_, r * .7, false);
        #undef ON
    }
    for (int i = 1; web && i < 3; i++) {
        const D3 a = d3(at.c[0], at.c[1], t * 1.3), mid = dadd(between(ends[0], ends[i], .5), dmul(dsub(a, between(ends[0], ends[i], .5)), .14));
        start_flap(w, PTS(a, ends[0], mid, ends[i]), NULL, 0, t * .55, t * .2, both);
    }
    if (spot) start_spot(w, spot, dadd(at, d3(0., -n_, t - g)), FRONT_, DOWN_, t * .7, both);
}
static void claws(StartWork *w, double t, double spread, double l) {
    start_limb(w, ROWS({0., 0., .150, .0130 * t, .0140 * t}, {0., 0., .070, .0120 * t, .0130 * t}), FRONT_, 0., false);
    start_talons_at(w, d3(0., 0., .072), .0125 * t, spread, .115 * l, start_is(w, "web"), NULL, false);
    start_spot(w, "ankle", d3(0., 0., .145), UP_, FRONT_, .0135 * t, false);
}
static void foot(StartWork *w) { (start_is(w, "person") ? sole : claws)(w, start_set(w, "thick"), start_set(w, "spread"), start_set(w, "long")); }
const StartKind start_FOOT = {.name = "foot", .forms = {"person", "bird|talon", "web|duck"}, .root = "ankle", .size = {.24, .25, .25}, .make = foot, .sliders = {{"thick", .5, 2., {1.}}, {"spread", 0., 1., {.15, .5, .5}}, {"long", .6, 1.8, {1.}}}};

// ---- a whole one
static void person(StartWork *w) {
    const Trunk *q = trunk_of(w); const bool woman = q == &TRUNKS[1], child = q == &TRUNKS[2];
    const double thick = start_set(w, "thick"), legs = start_set(w, "legs"), size = start_set(w, "head"), out = deg(lerpd(5., 88., start_set(w, "arms"))), k = q->neck[2] / 1.475, up = (q->hip[2] - .10 * k) * (legs - 1.);
    trunk(w, q, thick, up, size < .15);
    // Its legs: from the hip to the ankle, the feet a little out.
    const D3 hip = d3(q->hip[0] * share_of(thick, .30), q->hip[1], q->hip[2] + up), ankle = d3((child ? .056 : .092) * share_of(thick, .20), .030 * k, .094 * k);
    StartAsk leg = usual_of(&start_LEG, "person");
    set_to(&leg, "thick", (woman ? 1.02 : child ? .97 : 1.) * share_of(thick, .75));
    set_to(&leg, "long", (dlen(dsub(hip, ankle)) / k + .100) / .925);
    start_other(w, &leg, hip, dsub(ankle, hip), d3(.10, -1., 0.), k, .050 * k, "", true);
    const D3 way = d3(sin(out), 0., -cos(out));
    StartAsk one = usual_of(&start_ARM, "with hand");
    set_to(&one, "thick", (woman ? .84 : child ? .92 : 1.) * share_of(thick, .7));
    set_to(&one, "long", child ? .96 : 1.);
    start_other(w, &one, d3(q->shoulder[0] * share_of(thick, .30), q->shoulder[1], q->shoulder[2] + up), way, d3(-cos(out) * .85, -.55, -sin(out) * .85), k, .045 * k, "", true);
    if (size >= .15) {
        StartAsk h = usual_of(&start_HEAD, w->form);
        set_to(&h, "thick", share_of(thick, .5));
        start_other(w, &h, d3(0., q->neck[1], q->neck[2] + up), UP_, FRONT_, size, .030 * k, "", false);
    }
    w->size = q->neck[2] + up + (size >= .15 ? start_long(&start_HEAD, woman ? 1 : child ? 2 : 0) * size : 0.);
}
const StartKind start_PERSON = {.said = true, .name = "person", .also = {"human", "body of a person", "figure"}, .forms = {"man", "woman", "child"}, .size = {1.771, 1.654, 1.150}, .make = person,
    .sliders = {{"thick", .6, 1.9, {1.}}, {"head", 0., 2.5, {1.}}, {"legs", .5, 1.5, {1.}}, {"arms", 0., 1., {.34}}}};
