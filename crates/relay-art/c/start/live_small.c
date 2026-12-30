// What has no legs or many: fish, insects, snakes, and plain bodies that begin whatever is none of these.
#include "start/live.h"

#define TABLE(rows) (const double (*)[2])(rows), sizeof (rows) / sizeof *(rows)
/// A way from side to side along a body, 0 at its front to 1 at its end: how far out it is.
static double wave(double t, double bend, double turns) { return bend * sin(t * 6.283185307179586 * turns) * (.25 + .75 * t); }

// ---- fish: along y, its middle at (0, 0, 0)
typedef struct { double up[7], under[7], wide[7]; double fluke[3], back[4], breast[3], eye[2]; bool flat; } Swims;    // at 0 .08 .25 .45 .7 .88 1 of its length; fluke: long, high, how much larger its upper half; back: from, to, high, lean
static const double ALONG[7] = {0., .08, .25, .45, .70, .88, 1.};
static const Swims FISH[5] = {
    {{.014, .062, .115, .125, .078, .036, .040}, {.018, .058, .112, .120, .074, .036, .040}, {.010, .036, .060, .062, .036, .014, .010}, {.14, .110, 0.}, {.40, .57, .052, .20}, {.12, .20, .50}, {.115, .012}, false},       // trout
    {{.012, .045, .085, .098, .060, .024, .018}, {.010, .038, .080, .090, .050, .022, .018}, {.012, .050, .086, .088, .050, .022, .012}, {.17, .165, .45}, {.38, .52, .130, .75}, {.24, .27, .62}, {.105, .010}, false},   // shark
    {{.010, .026, .038, .038, .034, .026, .010}, {.010, .026, .038, .038, .034, .026, .010}, {.008, .020, .030, .031, .024, .013, .005}, {.03, .024, 0.}, {.22, .96, .028, .1}, {.06, .12, .40}, {.050, .006}, false},     // eel
    {{.016, .095, .235, .270, .140, .042, .045}, {.018, .080, .225, .260, .130, .042, .045}, {.012, .040, .064, .060, .032, .012, .010}, {.18, .150, 0.}, {.26, .74, .120, .25}, {.14, .30, .45}, {.110, .016}, false},     // bream
    {{.030, .075, .115, .120, .072, .034, .022}, {.030, .085, .125, .115, .062, .030, .022}, {.026, .080, .120, .118, .066, .030, .018}, {.12, .170, 0.}, {.56, .68, .050, .7}, {.17, .24, .55}, {.170, .008}, true}};     // whale
/// A place on its left, and the same on its right: over the middle of it where it is, which is not x = 0 once it bends.
static void beside(StartWork *w, D3 mid, const char *name, D3 at, D3 out, D3 front, double r) {
    start_spot(w, name, at, out, front, r, true);
    w->spots.p[w->spots.n - 1].at.c[0] += 2. * mid.c[0];
}
static void fish(StartWork *w) {
    const Swims *f = &FISH[w->ask->form]; const double l = start_long(w->ask->kind, w->ask->form) * start_set(w, "long"), h = start_long(w->ask->kind, w->ask->form) * start_set(w, "thick"), fins = start_set(w, "fins"), bend = start_set(w, "bend") * .10;
    double up[7][2], under[7][2], wide_[7][2];
    for (int i = 0; i < 7; i++) { up[i][0] = under[i][0] = wide_[i][0] = ALONG[i]; up[i][1] = f->up[i]; under[i][1] = f->under[i]; wide_[i][1] = f->wide[i]; }
    #define AT_(t, x, z) d3(wave(t, bend, .8) * l + (x) * h, ((t) - .5) * l, (z) * h)
    StartRow rows[15];
    for (int i = 0; i < 15; i++) {
        const double t = (double)i / 14., a = start_by(TABLE(up), t), b = start_by(TABLE(under), t), c = start_by(TABLE(wide_), t); const D3 p = AT_(t, 0., (a - b) * .5); const double q[5] = {p.c[0], p.c[1], p.c[2], c * h, (a + b) * .5 * h};
        for (int k = 0; k < 5; k++) rows[i][k] = q[k];
    }
    start_tube(w, (const StartRow *)rows, 15, UP_, 0., true, 0., false);
    // The tail's fin, upright, or level as a whale's; along the back; and a pair behind the gills and one farther back.
    const double thick = .014 * l + .006 * h, end = f->fluke[0] * fins * l, high = f->fluke[1] * fins * h, root = .92; const D3 a = AT_(root, 0., 0.), tip = AT_(1., 0., 0.); const double side = wave(1.12, bend, .8) * l - tip.c[0];
    if (fins > .05) {
        #define F(y, z) (f->flat ? d3(tip.c[0] + (z), tip.c[1] + (y), 0.) : d3(tip.c[0] + side * (y) / (.12 * l), tip.c[1] + (y), (z)))
        const double big = 1. + f->fluke[2];
        const D3 rim[] = {a, F(end * .25, high * .55 * big), F(end * (.80 + .3 * f->fluke[2]), high * big), F(end * (1. + .25 * f->fluke[2]), high * .98 * big), F(end * .62, high * .38 * big), F(end * .48, 0.), F(end * .62, -high * .38), F(end, -high * .98), F(end * .80, -high), F(end * .25, -high * .55)};
        start_flap(w, rim, 10, PTS(F(end * .22, 0.), F(end * .48, high * .52 * big), F(end * .48, -high * .52)), thick, .010 * l, false);
        start_spot(w, "tail tip", F(end * .95, high * big), d3(0., 1., f->flat ? 0. : 1.), DOWN_, thick * .5, false);
        #undef F
        const double t0 = f->back[0], t1 = f->back[1], tall = f->back[2] * fins, lean = f->back[3] * (t1 - t0);
        #define B(t, z) AT_(t, 0., start_by(TABLE(up), within(t, 0., 1.)) + (z))
        if (t1 - t0 > .4) start_flap(w, PTS(B(t0, -.02), B(t0 + .06, tall * .8), B(lerpd(t0, t1, .3), tall), B(lerpd(t0, t1, .6), tall * .82), B(t1 - .04, tall * .5), B(t1, -.01), B(lerpd(t0, t1, .5), -.035)), PTS(B(lerpd(t0, t1, .45), tall * .3)), thick, .006 * l, false);
        else start_flap(w, PTS(B(t0, -.03), B(lerpd(t0, t1, .3) + lean * .4, tall * .55), B(t0 + lean + (t1 - t0) * .35, tall * .96), B(t0 + lean + (t1 - t0) * .62, tall), B(t1 - (t1 - t0) * .06, tall * .42), B(t1, -.02)), PTS(B(lerpd(t0, t1, .55), tall * .3)), thick, .010 * l, false);
        #undef B
        for (int k = 0; k < 2; k++) {
            const double t = k ? .56 : f->breast[0] + .10, n = (k ? .55 : 1.) * f->breast[1] * fins * l * .62, dip = k ? .85 : f->breast[2], c = start_by(TABLE(wide_), t) * (k ? .45 : .86), z = -start_by(TABLE(under), t) * (k ? .82 : .45);
            if (k && (f->flat || f->up[3] < .05)) break;
            const D3 o = AT_(t, c, z), out = d3(cos(dip), 0., -sin(dip)); const double cw = n * .42;
            #define G(s, y) dadd(dadd(o, dmul(out, n * (s))), d3(0., cw * (y), 0.))
            // One side by itself where it bends: its other side is no mirror image then.
            for (int m = 0; m < 2; m++) {
                D3 rim2[] = {G(-.12, -.50), G(.40, -.28), G(.85, .35), G(1., .85), G(.80, .95), G(.42, .66), G(-.10, .52)}, in[] = {G(.35, .15), G(.62, .48)}; const double x = 2. * AT_(t, 0., 0.).c[0];
                for (int i = 0; m && i < 7; i++) rim2[i].c[0] = x - rim2[i].c[0];
                for (int i = 0; m && i < 2; i++) in[i].c[0] = x - in[i].c[0];
                start_flap(w, rim2, 7, in, 2, thick, .010 * l, false);
            }
            #undef G
        }
    }
    const double et = f->eye[0], er = f->eye[1] * h, ex = start_by(TABLE(wide_), et), ez = start_by(TABLE(up), et) * .28;
    start_ball(w, dadd(AT_(et, 0., ez), d3(ex * h * .93, 0., 0.)), d3(er * .7, er * 1.25, er * 1.25), NO_, er * .3, true);
    start_named(w, "eye", true);
    const D3 cx = AT_(et, 0., 0.); w->steps.p[w->steps.n - 1].at.p[0].c[0] += 2. * cx.c[0];
    // The line of its mouth and the edge of its gills.
    const double fine_ = least(.010 * l, .26 * f->wide[1] * h), mt = f->flat ? .16 : .085, mz = -start_by(TABLE(under), .05) * .35, gt = f->breast[0] + .055;
    for (int m = 0; m < 2; m++) {
        const double s = m ? -1. : 1.; D3 mouth[4], gill[4];
        for (int i = 0; i < 4; i++) {
            const double t = lerpd(.004, mt, (double)i / 3.), q = lerpd(-.62, .52, (double)i / 3.), z = q > 0. ? q * start_by(TABLE(up), gt) : q * start_by(TABLE(under), gt);
            mouth[i] = AT_(t, s * start_by(TABLE(wide_), t) * .97, mz * (1. + .3 * (double)i));
            gill[i] = AT_(gt + .018 * (1. - q * q * 2.4), s * start_by(TABLE(wide_), gt) * sqrt(most(1. - q * q, 0.)), z);
        }
        start_line(w, fine_, -.55 * fine_, mouth, 4, false);
        if (!f->flat) start_line(w, 1.2 * fine_, -.50 * fine_, gill, 4, false);
    }
    start_spot(w, "mouth", AT_(0., 0., mz * .5), FRONT_, DOWN_, .4 * f->wide[1] * h, false);
    beside(w, AT_(et, 0., 0.), "eye", dadd(AT_(et, 0., ez), d3(ex * h * .98, 0., 0.)), LEFT_, DOWN_, er);
    start_spot(w, "crown", AT_(.13, 0., start_by(TABLE(up), .13)), UP_, FRONT_, .5 * start_by(TABLE(wide_), .13) * h, false);
    start_spot(w, "back", AT_(.45, 0., f->up[3]), UP_, FRONT_, .5 * f->wide[3] * h, false);
    start_spot(w, "belly", AT_(.45, 0., -f->under[3]), DOWN_, FRONT_, .5 * f->wide[3] * h, false);
    beside(w, AT_(.40, 0., 0.), "side", AT_(.40, start_by(TABLE(wide_), .40), 0.), LEFT_, FRONT_, .4 * f->up[3] * h);
    beside(w, AT_(.32, 0., 0.), "front foot", AT_(.32, .62 * start_by(TABLE(wide_), .32), -.72 * start_by(TABLE(under), .32)), d3(.5, 0., -1.), FRONT_, .35 * f->wide[3] * h);
    beside(w, AT_(.66, 0., 0.), "hind foot", AT_(.66, .62 * start_by(TABLE(wide_), .66), -.72 * start_by(TABLE(under), .66)), d3(.5, 0., -1.), FRONT_, .35 * f->wide[4] * h);
    if (!(fins > .05)) start_spot(w, "tail", AT_(1., 0., 0.), BACK_, DOWN_, .02 * h, false);
    #undef AT_
    w->size = l * (1. + f->fluke[0] * fins * .9);
}
const StartKind start_FISH = {.said = true, .name = "fish", .forms = {"trout|salmon", "shark", "eel", "bream|angelfish", "whale|dolphin"}, .size = {.45, 2.6, .80, .30, 2.4}, .make = fish,
    .sliders = {{"long", .5, 2., {1.}}, {"thick", .5, 2., {1.}}, {"fins", 0., 2., {1.}}, {"bend", -1., 1., {START_NONE}}}};

// ---- insects and their like, standing on their feet: segments one behind the other, legs of three pieces
typedef struct { double part[4][5]; int legs; double hip[4][2], foot[4][3], knee, body, feelers, eye[4]; } Crawls;     // part: y, z over `body`, half as wide, long, high; hip: x, y; foot: x, y, how thick; in its own length
static const Crawls BUGS[5] = {
    {{{-.43, -.010, .115, .085, .085}, {-.27, .005, .185, .115, .120}, {.12, .020, .240, .330, .170}, {0.}}, 3, {{.12, -.24}, {.13, -.08}, {.13, .06}}, {{.36, -.46, .017}, {.44, -.02, .017}, {.40, .42, .017}}, .20, .20, .16, {.075, -.475, .030, .030}},       // beetle
    {{{-.40, .040, .090, .095, .085}, {-.19, .050, .062, .130, .070}, {-.02, .035, .030, .045, .035}, {.22, .050, .115, .200, .115}}, 3, {{.045, -.25}, {.050, -.18}, {.045, -.11}}, {{.36, -.42, .0125}, {.42, -.10, .0125}, {.38, .36, .0125}}, .32, .22, .24, {.062, -.430, .060, .030}},   // ant
    {{{-.17, .000, .130, .160, .090}, {.20, .040, .180, .230, .165}, {0.}, {0.}}, 4, {{.10, -.24}, {.12, -.19}, {.12, -.13}, {.10, -.07}}, {{.36, -.62, .0165}, {.56, -.30, .0165}, {.56, .12, .0165}, {.40, .56, .0165}}, .40, .24, 0., {.035, -.320, .050, .022}},                          // spider
    {{{-.44, .070, .085, .060, .070}, {-.20, .060, .045, .200, .045}, {.22, .010, .070, .280, .075}, {0.}}, 3, {{.035, -.34}, {.045, -.06}, {.045, .02}}, {{.16, -.50, .0150}, {.34, .02, .0105}, {.36, .38, .0105}}, .34, .28, .22, {.070, -.450, .090, .026}},                                // mantis
    {{{-.05, .000, .300, .200, .095}, {0.}, {0.}, {0.}}, 4, {{.24, -.12}, {.26, -.04}, {.26, .04}, {.22, .12}}, {{.56, -.24, .022}, {.62, -.04, .022}, {.60, .16, .022}, {.50, .34, .022}}, .26, .17, 0., {.070, -.215, .070, .020}}};                                                       // crab
static void insect(StartWork *w) {
    const Crawls *c = &BUGS[w->ask->form]; const double s = start_long(w->ask->kind, w->ask->form), thick = start_set(w, "thick"), legs = start_set(w, "legs"), size = start_set(w, "head"), up = c->body * lerpd(1., legs, .6) * s; const bool crab = start_is(w, "crab");
    size_t back = 0;
    for (size_t i = 0; i < 4 && c->part[i][2] > 0.; i++) {
        const double *q = c->part[i], k = i ? thick : size;
        if (!i && size < .15 && !crab) continue;
        const double kk = crab ? thick : k;
        start_ball(w, d3(0., q[0] * s, up + q[1] * s), d3(q[2] * kk * s, q[3] * (i || crab ? 1. : size) * s, q[4] * kk * s), NO_, .030 * s, false);
        back = i;
    }
    // Between its segments no gap is left, whatever is thin.
    for (size_t i = 0; i + 1 < 4 && c->part[i + 1][2] > 0.; i++) {
        const double *a = c->part[i], *b = c->part[i + 1], r = .55 * least(least(a[2], a[4]), least(b[2], b[4])) * s;
        if (!i && size < .15) continue;
        start_limb(w, ROWS({0., a[0] * s, up + a[1] * s, r, r}, {0., b[0] * s, up + b[1] * s, r, r}), UP_, .020 * s, false);
    }
    for (int i = 0; i < c->legs; i++) {
        const double *h = c->hip[i], *f = c->foot[i], r = f[2] * s * share_of(thick, .5), hx = h[0] * s, hy = h[1] * s, fx = hx + (f[0] - h[0]) * legs * s, fy = hy + (f[1] - h[1]) * legs * s, kz = up + (c->knee - .20) * legs * s, deep = c->part[crab ? 0 : 1][1] * s;
        const bool grab = start_is(w, "mantis") && i == 0; const D3 knee = d3(lerpd(hx, fx, .50), lerpd(hy, fy, .48), kz + .02 * s), ankle = d3(lerpd(hx, fx, .88), lerpd(hy, fy, .88), .040 * s);
        if (grab) {
            // Held up and folded, as to catch.
            start_limb(w, ROWS({hx * .35, hy, up + deep * .8, r, r}, {hx + .06 * s, hy - .16 * legs * s, up - .02 * s, r * 1.7, r * 1.5}, {hx + .06 * s, hy - .26 * legs * s, up + .10 * s, r * 1.3, r * 1.1}, {hx + .05 * s, hy - .13 * legs * s, up + .02 * s, r * .35, r * .35}), UP_, .010 * s, true);
            start_spot(w, "front foot", d3(hx + .06 * s, hy - .27 * legs * s, up + .10 * s), FRONT_, DOWN_, r, true);
            continue;
        }
        start_limb(w, ROWS({hx * .35, hy, up + deep * .7, r * 1.15, r * 1.15}, {lerpd(hx, knee.c[0], .5), lerpd(hy, knee.c[1], .5), lerpd(up, knee.c[2], .62), r * 1.2, r * 1.2}, {knee.c[0], knee.c[1], knee.c[2], r * 1.05, r * 1.05}, {ankle.c[0], ankle.c[1], ankle.c[2], r * .62, r * .62}, {fx, fy, r * .52, r * .50, r * .50}), UP_, .010 * s, true);
        start_spot(w, i == 0 ? "front foot" : i + 1 == c->legs ? "hind foot" : i == 1 ? "middle foot" : "third foot", d3(fx, fy, r * .5), d3(1., 0., -1.), FRONT_, r * .5, true);
    }
    const double *hd = c->part[0], hs = crab ? 1. : size;
    #define H(x, y, z) d3((x) * s * hs, (hd[0] + ((y) - hd[0]) * hs) * s, up + (hd[1] + ((z) - hd[1]) * hs) * s)
    if (crab) {
        // Its two claws before it: an arm, a fat hand, a finger that shuts on it.
        start_limb(w, ROWS({.22 * s, -.16 * s, up, .030 * s, .030 * s}, {.40 * s, -.26 * s, up + .02 * s, .034 * s, .034 * s}, {.40 * s, -.38 * s, up + .01 * s, .040 * s, .044 * s}), UP_, .02 * s, true);
        start_ball(w, d3(.36 * s, -.46 * s, up + .01 * s), d3(.066 * s, .110 * s, .058 * s), d3(0., 0., -20.), .02 * s, true);
        start_limb(w, ROWS({.32 * s, -.52 * s, up + .01 * s, .034 * s, .034 * s}, {.24 * s, -.63 * s, up + .01 * s, .024 * s, .024 * s}, {.17 * s, -.67 * s, up, .008 * s, .008 * s}), UP_, .01 * s, true);
        start_limb(w, ROWS({.28 * s, -.46 * s, up + .03 * s, .026 * s, .026 * s}, {.19 * s, -.55 * s, up + .03 * s, .019 * s, .019 * s}, {.155 * s, -.62 * s, up + .02 * s, .007 * s, .007 * s}), UP_, .01 * s, true);
        start_spot(w, "claw", d3(.18 * s, -.66 * s, up), d3(-.5, -1., 0.), DOWN_, .012 * s, true);
    }
    if (size >= .15 || crab) {
        const double e = c->eye[3] * s * hs; const D3 eye = H(c->eye[0], c->eye[1], c->eye[2] + (crab ? .05 : 0.));
        if (crab) start_limb(w, ROWS({eye.c[0], eye.c[1] + .03 * s, up + .03 * s, .013 * s, .013 * s}, {eye.c[0], eye.c[1], eye.c[2], .011 * s, .011 * s}), UP_, .010 * s, true);
        start_ball(w, eye, d3(e, e, e), NO_, e * .3, true);
        start_named(w, "eye", true);
        if (c->feelers > 0.) start_limb(w, ROWS({.030 * s * hs, H(0., hd[0] - hd[3] * .7, 0.).c[1], up + (hd[1] + .03) * s, .012 * s, .012 * s}, {.085 * s, (hd[0] - .10 - c->feelers * .5) * s, up + .13 * s, .010 * s, .010 * s}, {.16 * s, (hd[0] - .08 - c->feelers) * s, up + .06 * s, .008 * s, .008 * s}), UP_, .006 * s, true);
        // Jaws.
        if (!crab) start_limb(w, ROWS({.045 * s * hs, H(0., hd[0] - hd[3] * .75, 0.).c[1], up + (hd[1] - .02) * s, .020 * s * hs, .017 * s * hs}, {.050 * s * hs, H(0., hd[0] - hd[3] * 1.15, 0.).c[1], up + (hd[1] - .03) * s, .014 * s * hs, .012 * s * hs}, {.012 * s * hs, H(0., hd[0] - hd[3] * 1.38, 0.).c[1], up + (hd[1] - .035) * s, .006 * s * hs, .006 * s * hs}), UP_, .008 * s, true);
        start_spot(w, "eye", H(c->eye[0] * 1.2, c->eye[1] - .01, c->eye[2] + .02), d3(.8, -.5, .4), DOWN_, e * .8, true);
        start_spot(w, "mouth", d3(0., crab ? (hd[0] - hd[3] * .95) * s : H(0., hd[0] - hd[3], 0.).c[1], up + (hd[1] - .02) * s), FRONT_, DOWN_, .035 * s, false);
        start_spot(w, "crown", crab ? d3(0., -.12 * s, up + hd[4] * thick * s * .90) : H(0., hd[0], hd[1] + hd[4]), UP_, FRONT_, .035 * s, false);
    } else start_spot(w, "neck", d3(0., (c->part[1][0] - c->part[1][3] * .95) * s, up + c->part[1][1] * s), FRONT_, DOWN_, .5 * c->part[1][2] * s, false);
    #undef H
    const double *b = c->part[back], *m = c->part[crab ? 0 : 1];
    start_spot(w, "back", d3(0., b[0] * s, up + (b[1] + b[4] * thick) * s), UP_, FRONT_, .4 * b[2] * s, false);
    start_spot(w, "belly", d3(0., b[0] * s, up + (b[1] - b[4] * thick) * s), DOWN_, FRONT_, .35 * b[2] * s, false);
    start_spot(w, "tail", d3(0., (b[0] + b[3]) * s, up + b[1] * s), BACK_, DOWN_, .30 * b[4] * s, false);
    start_spot(w, "wing", d3(.62 * m[2] * thick * s, m[0] * s, up + (m[1] + m[4] * .74 * thick) * s), d3(1., .25, .8), FRONT_, .035 * s, true);
}
const StartKind start_INSECT = {.said = true, .name = "insect", .forms = {"beetle|bug", "ant|wasp|bee|fly", "spider", "mantis|grasshopper", "crab"}, .size = {.030, .030, .030, .060, .15}, .make = insect,
    .sliders = {{"thick", .5, 1.8, {1.}}, {"legs", .4, 2., {1.}}, {"head", 0., 2., {1.}}}};

// ---- snakes: along y on the ground, waving, the front lifted
static void snake(StartWork *w) {
    const bool worm = start_is(w, "worm"), cobra = start_is(w, "cobra"); const double s = start_long(w->ask->kind, w->ask->form), l = s * start_set(w, "long"), r = (worm ? .034 : .018) * s * start_set(w, "thick"), bend = start_set(w, "bend") * .14, rear = start_set(w, "neck");
    static const double PLAIN[6][2] = {{0., .78}, {.05, .70}, {.20, .95}, {.45, 1.12}, {.80, .72}, {1., .12}}, WORM[6][2] = {{0., .62}, {.06, .85}, {.30, 1.}, {.60, 1.}, {.90, .85}, {1., .48}};
    enum { N = 34 };
    StartRow rows[N]; D3 p = {0}, way = NO_;
    // From where it leaves the ground: the piece before that goes up in an S, and its head level again.
    const double lift = .34 * rear, turns = 1.6; D3 up[N]; size_t on = 0;
    if (lift > 0.) while (on + 2 < N && (double)on / (double)(N - 1) < lift) on++;
    for (size_t i = N; i-- > 0;) {
        const double x = (double)i / (double)(N - 1), u = on ? 1. - (double)i / (double)on : 0.; const D3 flat = d3(wave(x, bend, turns) * l, (x - .5) * l, 0.);
        if (i >= on) { up[i] = flat; continue; }
        const double a = deg(u < .30 ? 118. * eased(u / .30) : u < .62 ? lerpd(118., 84., (u - .30) / .32) : lerpd(84., -4., eased((u - .62) / .38))), step = l / (double)(N - 1);
        up[i] = dadd(up[i + 1], d3((flat.c[0] - wave(x + 1. / (double)(N - 1), bend, turns) * l) * (1. - u), -cos(a) * step, sin(a) * step));
    }
    for (int i = 0; i < N; i++) {
        const double x = (double)i / (double)(N - 1), k = start_by(worm ? WORM : PLAIN, 6, x) * r, hood = cobra ? exp(-pow((x - .115) / .055, 2.)) : 0.;
        const double q[5] = {up[i].c[0], up[i].c[1], up[i].c[2] + k * .94, k * (1. + 2.1 * hood), k * (.94 - .30 * hood)};
        for (int c = 0; c < 5; c++) rows[i][c] = q[c];
    }
    start_tube(w, (const StartRow *)rows, N, d3(0., .35, 1.), 0., false, 0., false);
    p = d3(rows[0][0], rows[0][1], rows[0][2]); way = dsub(p, d3(rows[1][0], rows[1][1], rows[1][2])); way = dmul(way, 1. / most(dlen(way), 1e-12)); way.c[2] = least(way.c[2], .1); way = dmul(way, 1. / most(dlen(way), 1e-12));
    const Xf h = start_way(p, way, DOWN_, 1.); D3 nose = dadd(p, dmul(way, r * .7));
    if (!worm) {
        // A head broader than the neck, blunt, with eyes and the line of its mouth.
        #define H(x, y, z) start_at(&h, d3((x) * r, (y) * r, (z) * r))
        const D3 a = H(0., .05, -.5), b = H(0., .10, .9), c = H(0., 0., 2.3), d = H(0., -.06, 3.2), over = start_turned(&h, BACK_);
        start_tube(w, ROWS({a.c[0], a.c[1], a.c[2], r * .80, r * .74}, {b.c[0], b.c[1], b.c[2], r * 1.30, r * .86}, {c.c[0], c.c[1], c.c[2], r * 1.02, r * .70}, {d.c[0], d.c[1], d.c[2], r * .60, r * .44}), over, .10, false, r * .5, false);
        for (int i = 0; i < 2; i++) {
            const double x = i ? -1. : 1.; const D3 line[4] = {H(x * .20, -.30, 3.6), H(x * .68, -.26, 3.0), H(x * 1.02, -.18, 2.0), H(x * 1.22, -.08, .9)};
            start_ball(w, H(x * .82, .46, 1.95), d3(r * .23, r * .23, r * .23), NO_, r * .06, false);
            start_named(w, "eye", false);
            start_line(w, .22 * r, -.10 * r, line, 4, false);
            start_spot(w, i ? "right eye" : "left eye", H(x * .98, .52, 1.95), start_turned(&h, d3(x, .5, 0.)), DOWN_, r * .22, false);
            start_spot(w, i ? "right horn" : "left horn", H(x * .55, .78, 1.6), start_turned(&h, d3(x * .5, 1., -.3)), FRONT_, r * .22, false);
        }
        nose = H(0., -.05, 3.5);
        start_spot(w, "crown", H(0., .88, 1.0), over, way, r * .5, false);
        #undef H
    }
    start_spot(w, "mouth", nose, way, DOWN_, r * .4, false);
    #define ON(i) d3(rows[i][0], rows[i][1], rows[i][2] + rows[i][4])
    start_spot(w, "back", ON(16), UP_, FRONT_, r * .8, false);
    start_spot(w, "tail tip", d3(rows[N - 1][0], rows[N - 1][1], rows[N - 1][2]), BACK_, DOWN_, r * .15, false);
    const size_t f0 = on ? on + 2 : 9, f1 = 23;
    start_spot(w, "left front foot", d3(rows[f0][0] + rows[f0][3] * .85, rows[f0][1], rows[f0][2]), d3(1., 0., -.4), FRONT_, r * .5, false); start_spot(w, "right front foot", d3(rows[f0][0] - rows[f0][3] * .85, rows[f0][1], rows[f0][2]), d3(-1., 0., -.4), FRONT_, r * .5, false);
    start_spot(w, "left hind foot", d3(rows[f1][0] + rows[f1][3] * .85, rows[f1][1], rows[f1][2]), d3(1., 0., -.4), FRONT_, r * .5, false); start_spot(w, "right hind foot", d3(rows[f1][0] - rows[f1][3] * .85, rows[f1][1], rows[f1][2]), d3(-1., 0., -.4), FRONT_, r * .5, false);
    #undef ON
    w->size = l;
}
const StartKind start_SNAKE = {.said = true, .name = "snake", .also = {"serpent"}, .forms = {"viper", "cobra", "worm|maggot|caterpillar"}, .size = {1.2, 1.5, .12}, .make = snake,
    .sliders = {{"long", .5, 2.5, {1.}}, {"thick", .5, 2.5, {1.}}, {"bend", 0., 2., {1., 1., .5}}, {"neck", 0., 1., {START_NONE, .9, START_NONE}}}};

// ---- a plain body, for what is none of these: along y, its middle at (0, 0, 0)
static void body(StartWork *w) {
    const double l = start_long(w->ask->kind, w->ask->form) * start_set(w, "long"), t = start_long(w->ask->kind, w->ask->form) * start_set(w, "thick"), wd = start_set(w, "wide"), bend = start_set(w, "bend");
    // Half as thick along it, and how much flatter below than round.
    static const double EGG[8][2] = {{0., .165}, {.08, .245}, {.22, .325}, {.40, .368}, {.58, .362}, {.76, .300}, {.91, .200}, {1., .130}}, LONG_[8][2] = {{0., .085}, {.08, .125}, {.25, .155}, {.45, .165}, {.62, .160}, {.80, .138}, {.93, .102}, {1., .070}}, PEAR[8][2] = {{0., .110}, {.10, .155}, {.24, .180}, {.40, .215}, {.58, .290}, {.75, .335}, {.90, .270}, {1., .175}}, SLUG[8][2] = {{0., .075}, {.08, .112}, {.22, .140}, {.42, .162}, {.62, .148}, {.80, .102}, {.93, .055}, {1., .026}};
    if (start_is(w, "bell")) {
        // A jellyfish's: a dome, hollow from below, whose edge turns in a little; it hangs over z = 0.
        const double r = .5 * t * wd, h = .62 * l;
        start_ball(w, d3(0., 0., .02 * l), d3(r, .5 * t, h), NO_, 0., false);
        start_ball(w, d3(0., 0., -.62 * l), d3(r * 2.2, t * 1.1, .62 * l), NO_, .06 * t, false);
        start_cuts(w, false);
        start_ball(w, d3(0., 0., -.10 * l), d3(r * .84, .42 * t, h * .86), NO_, .05 * t, false);
        start_cuts(w, false);
        start_ball(w, d3(0., 0., h * .52), d3(r * .30, .15 * t, h * .36), NO_, .12 * t, false);
        start_spot(w, "top", d3(0., 0., h + .02 * l), UP_, FRONT_, .16 * t, false);
        start_spot(w, "middle", d3(0., 0., h * .16), DOWN_, FRONT_, .10 * t, false);
        static const char *const EDGE[8] = {"edge 1", "edge 2", "edge 3", "edge 4", "edge 5", "edge 6", "edge 7", "edge 8"};
        for (int i = 0; i < 8; i++) { const double a = deg(45. * (double)i + 22.5), x = sin(a), y = -cos(a); start_spot(w, EDGE[i], d3(x * r * .92, y * .46 * t, .030 * l), d3(x * .3, y * .3, -1.), d3(x, y, 0.), .035 * t, false); }
        w->narrow = least(w->narrow, .06 * t); w->size = l;
        return;
    }
    const double (*q)[2] = start_is(w, "egg") ? EGG : start_is(w, "long") ? LONG_ : start_is(w, "pear") ? PEAR : SLUG; const bool slug = start_is(w, "slug"); StartRow rows[17];
    // It bends up at both ends, or, below 0, down.
    #define AT_(s) d3(0., ((s) - .5) * l * (1. - .18 * fabs(bend)), bend * .9 * l * ((s) - .5) * ((s) - .5) * 1.6)
    for (int i = 0; i < 17; i++) { const double s = (double)i / 16., k = start_smooth(q, 8, s) * t; const D3 p = AT_(s); const double v[5] = {0., p.c[1], p.c[2] - (slug ? k * .12 : 0.), k * wd, k * (slug ? .88 : 1.)}; for (int c = 0; c < 5; c++) rows[i][c] = v[c]; }
    start_tube(w, (const StartRow *)rows, 17, UP_, 0., fabs(bend) < .15, 0., false);
    if (slug) start_limb(w, ROWS({0., rows[1][1], rows[1][2] - rows[1][4] * .55, rows[1][3] * 1.15, rows[1][4] * .38}, {0., rows[6][1], rows[6][2] - rows[6][4] * .70, rows[6][3] * 1.12, rows[6][4] * .32}, {0., rows[14][1], rows[14][2] - rows[14][4] * .50, rows[14][3] * 1.20, rows[14][4] * .45}), UP_, .03 * t, false);
    #define R(i, x, z) d3((x) * rows[i][3], rows[i][1], rows[i][2] + (z) * rows[i][4])
    const D3 a = AT_(0.), b = AT_(.08), c = AT_(1.), d = AT_(.92); const D3 fore = dsub(a, b), hind = dsub(c, d);
    start_spot(w, "front", dadd(a, dmul(fore, .62 * rows[0][4] / most(dlen(fore), 1e-9))), fore, DOWN_, rows[1][4] * .75, false);
    start_spot(w, "tail", dadd(c, dmul(hind, .62 * rows[16][4] / most(dlen(hind), 1e-9))), hind, DOWN_, most(rows[16][4], rows[15][4] * .7), false);
    start_spot(w, "back", R(8, 0., 1.), UP_, FRONT_, rows[8][4] * .5, false);
    start_spot(w, "belly", R(8, 0., -1.), DOWN_, FRONT_, rows[8][4] * .5, false);
    start_spot(w, "side", R(8, 1., 0.), LEFT_, FRONT_, rows[8][4] * .45, true);
    start_spot(w, "wing", R(6, .75, .66), d3(1., .1, .8), FRONT_, rows[6][4] * .28, true);
    start_spot(w, "eye", R(1, .72, .66), d3(1., -.7, .7), DOWN_, rows[1][4] * .30, true);
    start_spot(w, "front foot", R(4, .72, -.68), d3(.55, 0., -1.), FRONT_, rows[4][4] * .34, true);
    start_spot(w, "hind foot", R(12, .72, -.68), d3(.55, 0., -1.), FRONT_, rows[12][4] * .34, true);
    #undef R
    #undef AT_
    w->size = l;
}
const StartKind start_BODY = {.name = "body", .also = {"blob"}, .forms = {"egg", "long|sea cucumber|bean", "pear", "slug|snail", "bell|jellyfish"}, .size = {.5}, .make = body,
    .sliders = {{"long", .4, 3., {1.}}, {"thick", .4, 2.5, {1.}}, {"wide", .4, 2.5, {1.}}, {"bend", -1., 1., {START_NONE}}}};
