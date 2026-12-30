// What is set on a body: ears, eyes, horns, claws, beaks, muzzles, tails, fins, paws and hooves. Each grows up z out of its root and faces -Y.
#include "start/live.h"
#include "beast/work.h"

/// A line that bends as it goes, in the plane of z and y: `turn` degrees in all towards +Y, more of them near its end as `late` is above 1; `out`: how far it drifts to +X beside its length.
typedef struct { D3 at, way; } Along;
static Along along_at(double t, double long_, double turn, double late, double out) {
    enum { STEPS = 48 };
    D3 p = {0}, way = UP_;
    const double n = most(1., ceil(t * (double)STEPS));
    for (double i = 0.; i < n; i++) { const double a = deg(turn) * pow((i + .5) / n * t, late); way = d3(0., sin(a), cos(a)); p = dadd(p, dmul(way, long_ * t / n)); }
    p.c[0] += out * long_ * t * t;
    const double a = deg(turn) * pow(t, late); way = d3(out * 2. * t, sin(a), cos(a));
    return (Along){p, dmul(way, 1. / dlen(way))};
}
static D3 tapered(StartWork *w, const double (*thick)[2], size_t n, double r, double flat, double long_, double turn, double late, double out, double join) {
    enum { ROWS_ = 14 };
    StartRow rows[ROWS_ + 1];
    for (int i = 0; i <= ROWS_; i++) {
        const double t = (double)i / (double)ROWS_, k = start_by(thick, n, t) * r; const Along a = along_at(t, long_, turn, late, out);
        for (int c = 0; c < 3; c++) rows[i][c] = a.at.c[c];
        rows[i][3] = k; rows[i][4] = k * flat;
    }
    start_tube(w, (const StartRow *)rows, ROWS_ + 1, FRONT_, 0., false, join, false);
    return along_at(1., long_, turn, late, out).at;
}
#define BY(rows) (const double (*)[2])(rows), sizeof (rows) / sizeof *(rows)

// ---- ears
typedef struct { double long_, wide, cup, bend; double w[7][2]; } Ear;
static const Ear EARS[5] = {
    {.105, .034, .55, 0., {{0., .70}, {.18, 1.}, {.40, .98}, {.62, .79}, {.82, .48}, {.94, .22}, {1., .08}}},                // pointed
    {.075, .038, .50, 0., {{0., .62}, {.18, .92}, {.40, 1.05}, {.62, 1.}, {.82, .78}, {.94, .46}, {1., .20}}},               // round
    {.200, .030, .75, 0., {{0., .66}, {.18, 1.}, {.40, 1.05}, {.62, .92}, {.82, .58}, {.94, .26}, {1., .08}}},               // long
    {.200, .056, .60, 0., {{0., .40}, {.18, .72}, {.40, 1.02}, {.62, .98}, {.82, .66}, {.94, .32}, {1., .10}}},              // leaf
    {.150, .050, .35, 1., {{0., .75}, {.18, 1.}, {.40, 1.05}, {.62, .95}, {.82, .66}, {.94, .32}, {1., .12}}}};              // hanging
static void ear(StartWork *w) {
    const double l = start_set(w, "long"), wd = start_set(w, "wide"), bend = start_set(w, "bend");
    if (start_is(w, "person")) {
        // It lies along the head, standing off behind: up is to -X.
        const double a = .030 * l, b = .0165 * wd;
        start_ball(w, d3(0., .010, .0070), d3(a, b, .0072), d3(-24., 0., 0.), .006, false);
        start_ball(w, d3(-.004 * l, .0035, .0130), d3(a * .56, b * .54, .0050), d3(-24., 0., 0.), .006, false);
        start_cuts(w, false);
        start_spot(w, "root", NO_, DOWN_, FRONT_, .014, false);
        start_spot(w, "tip", d3(-a * .95, .010, .0070), RIGHT_, FRONT_, .006, false);
        w->size = 2. * a;
        return;
    }
    const Ear *e = &EARS[w->ask->form]; const double long_ = e->long_ * l, half = e->wide * wd, turn = -(bend + e->bend * .45) * 95.;
    D3 rim[16], in[3]; size_t n = 0;
    for (int i = 0; i < 14; i++) {
        const int k = i < 7 ? i : 13 - i; const double side = i < 7 ? 1. : -1., t = e->w[k][0], x = e->w[k][1]; const Along a = along_at(t, long_, turn, 1.4, 0.);
        const D3 back = d3(0., a.way.c[2], -a.way.c[1]);
        rim[n++] = dadd(dadd(a.at, d3(side * x * half * (1. - .25 * e->cup * (1. - t)), 0., 0.)), dmul(back, -e->cup * half * x * .55 * (1. - .5 * t)));
    }
    for (int i = 0; i < 3; i++) { const double t = .12 + .30 * (double)i; const Along a = along_at(t, long_, turn, 1.4, 0.); in[i] = dadd(a.at, dmul(d3(0., a.way.c[2], -a.way.c[1]), half * e->cup * .42 * (1. - t * .5))); }
    start_flap(w, rim, n, in, 3, most(.16 * half, .045 * long_), .06 * half, false);
    // Its foot is a bowl that melts into the head.
    start_ball(w, d3(0., half * .10, -half * .05), d3(half * .72, half * .52, half * .55), NO_, half * .35, false);
    const Along tip = along_at(1., long_, turn, 1.4, 0.);
    start_spot(w, "root", NO_, DOWN_, FRONT_, half * .62, false);
    start_spot(w, "tip", tip.at, tip.way, FRONT_, half * .15, false);
    w->size = long_;
}
const StartKind start_EAR = {.name = "ear", .forms = {"pointed", "round", "long", "leaf", "hanging", "person"}, .root = "root", .size = {.105, .075, .200, .200, .150, .060}, .make = ear,
    .sliders = {{"long", .4, 3., {1.}}, {"wide", .4, 2.5, {1.}}, {"bend", 0., 1., {START_NONE}}}};

// ---- an eye under its lids; its front, where its cheek is, is below
static void eye(StartWork *w) {
    const double open = start_set(w, "open"), r = .0125, long_ = start_set(w, "wide") * (start_is(w, "slanted") ? 1.12 : 1.), up = start_is(w, "slanted") ? .30 : .04;
    start_ball(w, d3(0., 0., -r * .20), d3(r * 1.75 * long_, r * 1.45, r * .62), NO_, 0., false);
    start_ball(w, d3(0., 0., r * .10), d3(r, r, r), NO_, .06 * r, false);
    start_named(w, "eye", false);
    // Each lid from the inner corner over the ball to the outer one, as far down or up as it is shut.
    for (int k = 0; k < 2; k++) {
        const double y = k ? -lerpd(.16, .56, open) : lerpd(-.10, .62, open); StartRow rows[7];
        for (int i = 0; i < 7; i++) {
            const double x = lerpd(-1.50, 1.50, (double)i / 6.) * long_, on = 1. - x * x / (2.25 * long_ * long_), h = y * on + up * x * .5, z = sqrt(most(1.02 * 1.02 - h * h - least(x * x, 1.2), 0.)) + .10;
            const double q[5] = {x * r, h * r, within(z, .26, 1.2) * r, r * (.10 + .05 * on), r * (.12 + (k ? .06 : .20) * on)};
            for (int c = 0; c < 5; c++) rows[i][c] = q[c];
        }
        start_limb(w, (const StartRow *)rows, 7, BACK_, .22 * r, false);
    }
    start_spot(w, "root", d3(0., 0., -r * .3), DOWN_, FRONT_, r * 1.5, false);
    start_spot(w, "pupil", d3(0., 0., r * 1.10), UP_, FRONT_, r * .4, false);
    w->size = 3. * r * long_;
}
const StartKind start_EYE = {.name = "eye", .forms = {"round", "slanted"}, .root = "root", .size = {.0375}, .make = eye, .sliders = {{"open", 0., 1., {.75, .6}}, {"wide", .6, 1.8, {1.}}}};

// ---- horns and claws
typedef struct { double long_, r, turn, late, out; } Curved;
static const double CONE[5][2] = {{0., 1.}, {.25, .86}, {.55, .62}, {.82, .34}, {1., .10}};
static void horn(StartWork *w) {
    static const Curved ALL[5] = {{.26, .021, 120., 1., .10}, {.62, .036, 430., .85, .32}, {.34, .030, -95., 1., 0.}, {.30, .018, 0., 1., 0.}, {.50, .017, 62., 1., .30}};
    const Curved c = ALL[w->ask->form]; const double l = start_set(w, "long") * c.long_, r = start_set(w, "thick") * c.r, turn = c.turn + (start_set(w, "bend") - 1.) * (c.turn != 0. ? c.turn : 60.);
    if (start_is(w, "antler")) {
        static const double BEAM[4][2] = {{0., 1.}, {.4, .82}, {.8, .60}, {1., .24}}, TINES[4][3] = {{.10, .30, -1.}, {.38, .32, -1.}, {.64, .30, -1.}, {.82, .22, 1.}};
        const D3 end = tapered(w, BY(BEAM), r, 1., l, turn, c.late, c.out, 0.);
        start_ball(w, d3(0., 0., .02 * l), d3(r * 1.35, r * 1.35, r * .55), NO_, r * .3, false);
        for (int i = 0; i < 4; i++) {
            const Along a = along_at(TINES[i][0], l, turn, c.late, c.out); const double k = TINES[i][1] * l, q = r * (1. - .35 * TINES[i][0]) * .72;
            const D3 to = dadd(a.at, dmul(d3(.12, TINES[i][2] * .72, .70), k)), mid = dadd(a.at, dmul(d3(.10, TINES[i][2] * .52, .26), k * .8));
            start_limb(w, ROWS({a.at.c[0], a.at.c[1], a.at.c[2], q, q}, {mid.c[0], mid.c[1], mid.c[2], q * .78, q * .78}, {to.c[0], to.c[1], to.c[2], q * .22, q * .22}), FRONT_, q * .6, false);
        }
        start_spot(w, "tip", end, along_at(1., l, turn, c.late, c.out).way, FRONT_, r * .2, false);
    } else {
        const D3 end = tapered(w, BY(CONE), r, 1., l, turn, c.late, c.out, 0.);
        start_spot(w, "tip", end, along_at(1., l, turn, c.late, c.out).way, FRONT_, r * .12, false);
    }
    for (size_t i = 0; i < w->steps.n; i++) w->steps.p[i].mark = recipe_words("horn");
    start_spot(w, "root", NO_, DOWN_, FRONT_, r, false);
    const Along mid = along_at(.5, l, turn, c.late, c.out);
    start_spot(w, "middle", mid.at, d3(0., -mid.way.c[2], mid.way.c[1]), mid.way, r * .5, false);
    w->size = l;
}
const StartKind start_HORN = {.name = "horn", .also = {"tusk", "spike", "thorn"}, .forms = {"goat", "ram", "bull|cow", "straight|spike", "antler|deer"}, .root = "root", .size = {.26, .62, .34, .30, .50}, .make = horn,
    .sliders = {{"long", .3, 3., {1.}}, {"thick", .4, 2.5, {1.}}, {"bend", 0., 2., {1.}}}};
static void claw(StartWork *w) {
    static const Curved ALL[3] = {{.030, .0062, -105., .9, 0.}, {.045, .0058, -80., 1., 0.}, {.022, .0052, -45., 1., 0.}};
    const Curved c = ALL[w->ask->form]; const double l = start_set(w, "long") * c.long_, r = start_set(w, "thick") * c.r, turn = c.turn * start_set(w, "bend");
    const D3 end = tapered(w, BY(CONE), r, 1.35, l, turn, c.late, 0., 0.);
    start_named(w, "claw", false);
    start_spot(w, "root", NO_, DOWN_, FRONT_, r * 1.1, false);
    start_spot(w, "tip", end, along_at(1., l, turn, c.late, 0.).way, FRONT_, r * .15, false);
    w->size = l;
}
const StartKind start_CLAW = {.name = "claw", .also = {"nail"}, .forms = {"hooked|cat", "long|eagle", "blunt|dog"}, .root = "root", .size = {.030, .045, .022}, .make = claw, .sliders = {{"long", .3, 4., {1.}}, {"thick", .4, 2.5, {1.}}, {"bend", 0., 2., {1.}}}};

// ---- tails, and an arm of an octopus
static void tail(StartWork *w) {
    static const Curved ALL[4] = {{.34, .0125, 70., 1., 0.}, {.38, .024, 58., 1., 0.}, {.95, .105, 34., 1., 0.}, {.80, .055, 210., 1.8, 0.}};
    static const double THIN[4][2] = {{0., 1.15}, {.15, 1.}, {.8, .78}, {1., .50}}, BRUSH[5][2] = {{0., .70}, {.25, 1.15}, {.55, 1.65}, {.80, 1.25}, {1., .25}}, THICK[4][2] = {{0., 1.}, {.3, .70}, {.7, .32}, {1., .07}}, ARM[4][2] = {{0., 1.}, {.4, .62}, {.8, .28}, {1., .08}};
    const size_t f = w->ask->form; const Curved c = ALL[f]; const double l = start_set(w, "long") * c.long_, r = start_set(w, "thick") * c.r, turn = c.turn * start_set(w, "bend") * -1.;
    // It hangs, or curls, towards its front, which is where it is set below.
    const D3 end = f == 0 ? tapered(w, BY(THIN), r, 1., l, turn, c.late, 0., 0.) : f == 1 ? tapered(w, BY(BRUSH), r, 1., l, turn, c.late, 0., 0.) : f == 2 ? tapered(w, BY(THICK), r, 1.05, l, turn, c.late, 0., 0.) : tapered(w, BY(ARM), r, .92, l, turn, c.late, 0., 0.);
    start_spot(w, "root", NO_, DOWN_, FRONT_, r, false);
    start_spot(w, "tip", end, along_at(1., l, turn, c.late, 0.).way, FRONT_, r * .3, false);
    const Along mid = along_at(.5, l, turn, c.late, 0.); const double half = r * (f == 0 ? start_by(BY(THIN), .5) : f == 1 ? start_by(BY(BRUSH), .5) : f == 2 ? start_by(BY(THICK), .5) : start_by(BY(ARM), .5) * .92);
    start_spot(w, "middle", dadd(mid.at, dmul(d3(0., mid.way.c[2], -mid.way.c[1]), half)), d3(0., mid.way.c[2], -mid.way.c[1]), mid.way, r * .5, false);
    w->size = l;
}
const StartKind start_TAIL = {.name = "tail", .also = {"tentacle", "trunk of an elephant"}, .forms = {"thin|cat|cow", "brush|fox|wolf", "thick|lizard|dragon", "tentacle"}, .root = "root", .size = {.34, .38, .95, .80}, .make = tail,
    .sliders = {{"long", .3, 3., {1.}}, {"thick", .4, 2.5, {1.}}, {"bend", -1.5, 2., {1.}}}};

// ---- paws and hooves, from the ankle down
static void paw(StartWork *w) {
    const bool cat = start_is(w, "cat"), bear = start_is(w, "bear"); const double t = start_set(w, "thick"), k = bear ? 2.5 : cat ? .78 : 1.;
    const D3 knuckle = d3(0., .004 * k, .034 * k), tip = d3(0., -.052 * k, .009 * k);
    start_limb(w, ROWS({0., .012 * k, .092 * k, .0185 * k * t, .0195 * k * t}, {0., .010 * k, .060 * k, .0180 * k * t, .0190 * k * t}, {0., .003 * k, .030 * k, .0220 * k * t, .0200 * k * t}), FRONT_, 0., false);
    start_paw_at(w, knuckle, tip, (bear ? .0350 : .0290) * k * t, (cat ? .0125 : .0108) * k * t, start_set(w, "spread"), start_set(w, "claws"), "toe", false);
    start_spot(w, "ankle", d3(0., .012 * k, .092 * k), UP_, FRONT_, .019 * k * t, false);
    start_spot(w, "sole", d3(0., -.010 * k, .001), DOWN_, FRONT_, .022 * k * t, false);
}
const StartKind start_PAW = {.name = "paw", .forms = {"dog|wolf", "cat|lion", "bear"}, .root = "ankle", .size = {.092, .072, .230}, .make = paw, .sliders = {{"thick", .5, 2., {1.}}, {"spread", 0., 1., {.25, .15, .2}}, {"claws", 0., 3., {1.1, START_NONE, 2.2}}}};
static void hoof(StartWork *w) {
    const double t = start_set(w, "thick"), h = start_set(w, "long"); const bool cloven = start_is(w, "cloven");
    start_limb(w, ROWS({0., .010, .150 * h, .0300 * t, .0330 * t}, {0., .012, .115 * h, .0330 * t, .0400 * t}, {0., -.006, .070 * h, .0400 * t, .0440 * t}), FRONT_, 0., false);
    if (cloven) start_ball(w, d3(.020 * t, .040 * t, .098 * h), d3(.012 * t, .012 * t, .018 * h), d3(20., 0., 0.), .010, true);
    start_hoof_at(w, d3(0., -.008, .070 * h), d3(0., -.050, 0.), .054 * t, cloven, "toe", false);
    start_spot(w, "ankle", d3(0., .010, .150 * h), UP_, FRONT_, .031 * t, false);
    start_spot(w, "sole", d3(0., -.036, .001), DOWN_, FRONT_, .040 * t, false);
    w->size = .150 * h;
}
const StartKind start_HOOF = {.name = "hoof", .forms = {"horse", "cloven|cow|goat"}, .root = "ankle", .size = {.150}, .make = hoof, .sliders = {{"thick", .5, 2., {1.}}, {"long", .6, 2., {1.}}}};

// ---- a muzzle, off the head that has it: it grows the way the nose goes, its chin to its front
static void muzzle(StartWork *w) {
    static const struct { const char *kind; double height; } OF[5] = {{"dog", .62}, {"cat", .30}, {"horse", 1.6}, {"pig", .75}, {"cow", 1.4}};
    const size_t f = w->ask->form; const double long_ = start_set(w, "long"), t = start_set(w, "thick"), jaw = start_set(w, "jaw"), nose = start_set(w, "nose");
    const BeastKind *k = beast_kind(recipe_words(OF[f].kind)); const BeastSkull *s = &k->skull; const double l = (double)s->long_ * OF[f].height; const float from = s->eye.c[0] - .02f;
    StartRow rows[16]; size_t n = 0; const float *q = NULL;
    #define Z(at) (((double)((at) - from)) * l * long_)
    for (size_t i = 0; i < s->rings.n && n < 16; i++) {
        q = s->rings.p[i].c;
        if (q[0] < from - .06f) continue;
        const double low = (double)q[2] * jaw, v[5] = {0., ((double)q[1] + low) / 2. * l, Z(q[0]), (double)q[3] * l * t, ((double)q[1] - low) / 2. * l};
        for (int c = 0; c < 5; c++) rows[n][c] = v[c];
        n++;
    }
    start_tube(w, (const StartRow *)rows, n, BACK_, .22, true, 0., false);
    const float *e = s->nose, *hole = s->nostril;
    if (e[2] > .01f) start_ball(w, d3(0., (double)e[1] * l, Z(e[0])), d3((double)e[2] * l * share_of(nose, .7) * share_of(t, .5), (double)e[3] * l * share_of(nose, .7), (double)e[3] * .95 * l * share_of(nose, .7)), NO_, .02 * l, false);
    if (hole[3] > .004f) { start_ball(w, d3((double)hole[2] * l * share_of(nose, .7) * share_of(t, .5), (double)hole[1] * l, Z(hole[0]) + .035 * l * share_of(nose, .7)), d3((double)hole[3] * l * share_of(nose, .4), (double)hole[3] * l * share_of(nose, .4), (double)hole[3] * 3.0 * l * share_of(nose, .7)), NO_, .008 * l, true); start_cuts(w, true); }
    D3 lips[8]; size_t many = 0;
    for (size_t i = 0; i < s->lips.n && many < 8; i++) {
        const float *p = s->lips.p[i].c; double half = 0.;
        for (size_t j = 0; j + 1 < n; j++) if (Z(p[0]) >= rows[j][2] || !j) half = lerpd(rows[j][3], rows[j + 1][3], within((Z(p[0]) - rows[j][2]) / (rows[j + 1][2] - rows[j][2]), 0., 1.));
        lips[many++] = d3(half * .97, (double)p[1] * l * share_of(jaw, .5), Z(p[0]));
    }
    if (many > 2) start_line(w, .020 * l, -.012 * l, lips, many, true);
    const double *a = rows[n - 1], *b = rows[0], *c = rows[n - 2];
    start_spot(w, "brow", d3(0., b[1], 0.), DOWN_, FRONT_, sqrt(b[3] * b[4]), false);
    start_spot(w, "nose", d3(0., (double)e[1] * l, Z(e[0]) + (double)e[3] * l * share_of(nose, .7)), UP_, FRONT_, .06 * l, false);
    start_spot(w, "mouth", d3(0., a[1] - a[4] * .35, a[2] + least(a[3], a[4]) * .5), UP_, FRONT_, .07 * l, false);
    start_spot(w, "chin", d3(0., c[1] - c[4], c[2]), FRONT_, UP_, .06 * l, false);
    w->size = Z(1.f);
    #undef Z
}
const StartKind start_MUZZLE = {.name = "muzzle", .also = {"snout"}, .forms = {"dog", "cat", "horse", "pig", "cow"}, .root = "brow", .size = {.117, .042, .36, .14, .30}, .make = muzzle,
    .sliders = {{"long", .4, 2.5, {1.}}, {"thick", .5, 2., {1.}}, {"jaw", .5, 1.8, {1.}}, {"nose", .4, 2.5, {1.}}}};

// ---- a beak: two halves, the lower turned open
D3 start_beak_at(StartWork *w, const Xf *lies, double l, double wd, double hi, double hook, double flat, double open) {
    static const double EDGE[5][2] = {{0., 1.}, {.3, .84}, {.6, .58}, {.85, .30}, {1., .10}}, BILL[5][2] = {{0., 1.}, {.3, .86}, {.6, .98}, {.85, 1.08}, {1., .62}}, LOW[5][2] = {{0., 1.}, {.3, .74}, {.6, .46}, {.85, .34}, {1., .20}};
    StartRow up[9], low[9]; D3 end = {0};
    for (int i = 0; i < 9; i++) {
        const double s = (double)i / 8., across = lerpd(start_by(BY(EDGE), s), start_by(BY(BILL), s), flat) * wd, tall = lerpd(start_by(BY(EDGE), s), start_by(BY(LOW), s), flat) * hi; const Along a = along_at(s, l, -hook, 2.6, 0.);
        const D3 u = start_at(lies, d3(0., a.at.c[1] + tall * .5, a.at.c[2])), v = start_at(lies, d3(0., -tall * .28 - sin(open) * l * .88 * s, cos(open) * l * .88 * s));
        for (int c = 0; c < 3; c++) { up[i][c] = u.c[c]; low[i][c] = v.c[c]; }
        up[i][3] = across; up[i][4] = tall * .62; low[i][3] = across * .88; low[i][4] = tall * .36;
        end = d3(0., a.at.c[1] + tall * .5, a.at.c[2]);
    }
    const D3 over = start_turned(lies, BACK_);
    start_tube(w, (const StartRow *)up, 9, over, 0., false, .25 * hi, false);
    start_named(w, "beak", false);
    start_tube(w, (const StartRow *)low, 9, over, 0., false, .08 * hi, false);
    start_named(w, "beak", false);
    return end;
}
static void beak(StartWork *w) {
    static const struct { double long_, wide, high, hook, flat; } ALL[5] = {{.062, .0125, .0140, 10., 0.}, {.050, .0150, .0200, 78., 0.}, {.075, .0170, .0130, -10., 1.}, {.150, .0095, .0110, 4., 0.}, {.013, .0050, .0055, 14., 0.}};
    const size_t f = w->ask->form; const double l = start_set(w, "long") * ALL[f].long_, t = start_set(w, "thick"), wd = ALL[f].wide * t, hi = ALL[f].high * t, hook = ALL[f].hook * start_set(w, "bend");
    const Xf lies = xf_none(); const D3 end = start_beak_at(w, &lies, l, wd, hi, hook, ALL[f].flat, deg(start_set(w, "open") * 42.));
    start_spot(w, "root", NO_, DOWN_, FRONT_, sqrt(wd * hi), false);
    start_spot(w, "tip", end, along_at(1., l, -hook, 2.6, 0.).way, FRONT_, wd * .15, false);
    start_spot(w, "nostril", d3(wd * .72, hi * .72, l * .16), d3(1., .6, 0.), UP_, wd * .2, true);
    w->size = l;
}
const StartKind start_BEAK = {.name = "beak", .also = {"bill"}, .forms = {"straight|crow", "hooked|eagle|parrot", "flat|duck", "long|heron", "small|sparrow"}, .root = "root", .size = {.062, .050, .075, .150, .013}, .make = beak,
    .sliders = {{"long", .4, 3., {1.}}, {"thick", .4, 2.5, {1.}}, {"bend", -1., 2., {1.}}, {"open", 0., 1., {START_NONE}}}};

// ---- a fin: a blade with its rays' lean, thick at its root
static void fin(StartWork *w) {
    // Its outline in shares of how long and how wide it is: (y, z), from its front root round its tip to its back root.
    static const double BACK[7][2] = {{-.50, 0.}, {-.22, .45}, {.12, .88}, {.36, 1.}, {.34, .72}, {.30, .36}, {.50, 0.}}, SIDE[7][2] = {{-.42, 0.}, {-.20, .42}, {.18, .85}, {.52, 1.}, {.58, .70}, {.44, .34}, {.34, 0.}}, LONG_[7][2] = {{-.50, 0.}, {-.46, .72}, {-.24, 1.}, {.06, .96}, {.30, .84}, {.46, .56}, {.50, 0.}};
    const bool fork = start_is(w, "tail"); const double (*q)[2] = start_is(w, "side") ? SIDE : start_is(w, "long") ? LONG_ : BACK; const double l = start_set(w, "long") * .16, wd = start_set(w, "wide") * (start_is(w, "long") ? .36 : .15), bend = start_set(w, "bend");
    const double thick = .09 * (fork ? l : least(l, wd));
    if (fork) {
        // Two lobes off one root, up and down: in the plane of z and y.
        const double s = start_set(w, "wide");
        const D3 rim[] = {d3(0., -.030, 0.), d3(0., -.085 * s, l * .52), d3(0., -.150 * s, l * 1.02), d3(0., -.086 * s, l * .86), d3(0., 0., l * lerpd(.62, .40, bend)), d3(0., .086 * s, l * .86), d3(0., .150 * s, l * 1.02), d3(0., .085 * s, l * .52), d3(0., .030, 0.)};
        const D3 in[] = {d3(0., 0., l * .22), d3(0., -.062 * s, l * .62), d3(0., .062 * s, l * .62)};
        start_flap(w, rim, 9, in, 3, thick * .8, 0., false);
        start_spot(w, "tip", d3(0., .150 * s, l * 1.02), d3(0., .5, 1.), FRONT_, thick * .4, false);
    } else {
        D3 rim[7]; const D3 in[] = {d3(0., wd * .02, l * .25), d3(0., wd * .12, l * .55)};
        for (int i = 0; i < 7; i++) rim[i] = d3(bend * .5 * l * q[i][1] * q[i][1], q[i][0] * wd, q[i][1] * l);
        start_flap(w, rim, 7, in, 2, thick, 0., false);
        start_spot(w, "tip", rim[start_is(w, "long") ? 2 : 3], UP_, FRONT_, thick * .4, false);
    }
    start_limb(w, ROWS({0., fork ? -.022 : -wd * .40, -.004, thick * .75, thick * .75}, {0., fork ? .022 : wd * .40, -.004, thick * .62, thick * .62}), UP_, thick * .5, false);
    start_spot(w, "root", NO_, DOWN_, FRONT_, fork ? .030 : wd * .20, false);
    w->size = l;
}
const StartKind start_FIN = {.name = "fin", .also = {"fluke", "flipper"}, .forms = {"back|shark", "side|flipper", "long|crest", "tail|fluke"}, .root = "root", .size = {.16}, .make = fin, .sliders = {{"long", .3, 3., {1.}}, {"wide", .3, 3., {1.}}, {"bend", 0., 1., {START_NONE}}}};
