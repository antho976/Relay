// The designs: each a function that draws on a sheet as tall as 1, by what is written, the inks and the seed. What small print measures is in millimetres, as a printer has it.
#include <pthread.h>
#include <stdio.h>
#include "goods/ink.h"
#include "goods/words.h"

#define MM(x) ((x) * .001 / k->a->size.c[1])
#define SOME(i) (k->a->words.n > (i) ? k->a->words.p[i] : (LithoWord){"", 0})
#define OR(i, s) (SOME(i).n ? SOME(i) : W(s))
#define INK(i, usual) (k->a->inks.n > (i) ? k->a->inks.p[i] : litho_ink_hex(usual))
#define ANY(list) list[rolls_below(&k->d, sizeof list / sizeof *list)]
#define X (k->wide)
static D3 on(D3 ground, D3 light, D3 dark) { return litho_ink_light(ground) > .28 ? dark : light; }
static double noise(double x, double y, uint32_t seed) {
    const int xi = (int)floor(x), yi = (int)floor(y); double f[2] = {x - xi, y - yi}, v[2][2];
    for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) { uint32_t h = (uint32_t)(xi + i) * 374761393u + (uint32_t)(yi + j) * 668265263u + seed * 2246822519u; h = (h ^ h >> 13) * 1274126177u; v[j][i] = (double)((h ^ h >> 16) & 65535) / 65535.; }
    for (int i = 0; i < 2; i++) f[i] = f[i] * f[i] * (3. - 2. * f[i]);
    return (v[0][0] * (1. - f[0]) + v[0][1] * f[0]) * (1. - f[1]) + (v[1][0] * (1. - f[0]) + v[1][1] * f[0]) * f[1];
}
static double cloud(double x, double y, uint32_t seed) { double s = 0., a = .5; for (int i = 0; i < 5; i++) { s += a * noise(x, y, seed + (uint32_t)i); x *= 2.03; y *= 2.03; a *= .5; } return s / .97; }

// ---- parts of many
static void sheet(Ink *k, D3 c) { litho_ink_rect(k, -1., -1., X + 1., 2., c, 1.); }
/// What it is made of, its weight and its code, in a box from `x0` to `x1`.
static void small_print(Ink *k, double x0, double x1, double y0, double y1, D3 c, bool code) {
    const double high = y1 - y0, s = least(MM(1.5), high / 9.), end = code ? y1 - least(high * .36, MM(20.)) : y1;
    litho_ink_text(k, W("NUTRITION"), x0, y0 + s * 1.4, s * 1.3, SANS, 0., x1 - x0, c, 1.);
    for (int i = 0; i < 5; i++) {
        static const char *const WHAT[] = {"Energy", "Fat", "Sugars", "Salt", "Protein"}; char v[16]; const double y = y0 + s * (3.6 + 1.9 * i);
        if (y > end - s * 2.) break;
        const unsigned n = (unsigned)(NEXT_(k->d) * (i ? 40. : 900.)) + 1;
        snprintf(v, sizeof v, i ? "%u g" : "%u kJ", n);
        litho_ink_line(k, x0, y - s * 1.35, x1, y - s * 1.35, s * .12, c, .7);
        litho_ink_text(k, W(WHAT[i]), x0, y, s, SANS, 0., 0., c, 1.); litho_ink_text(k, W(v), x1, y, s, SANS, 1., 0., c, 1.);
    }
    if (y0 + s * 13.5 < end) litho_ink_lines(k, SAYS_MADE_OF, 0, x0, y0 + s * 13., x1, least(end - s, y0 + s * 33.), s, SANS, false, c, 1.);
    if (code) { const double w = least(x1 - x0, (y1 - end) * 1.7), m = (x0 + x1) / 2.; litho_ink_bars(k, m - w / 2., end, m + w / 2., y1, k->a->seed); }
}
static void picture(Ink *k, LithoWord named, const char *usual, double x, double y, double r, D3 c, bool plain) {
    const char *s = NULL;
    for (size_t i = 0; i < k->a->words.n && !s; i++) s = litho_sign_for(k->a->words.p[i]);
    if (!named.n || !litho_sign_put(k, named, x, y, r, c, plain)) litho_sign_put(k, W(s ? s : usual), x, y, r, c, plain);
}
/// A name in one or two rows about `x`, as large as the box lets it be.
static void name_in(Ink *k, LithoWord t, double x, double y0, double y1, double wide, int font, double lean, D3 c, const D3 *edge) {
    const double high = y1 - y0; size_t cut = 0;
    if (!t.n) return;
    for (size_t i = 1; i + 1 < t.n; i++) if (t.p[i] == ' ' && fabs((double)i - (double)t.n / 2.) < fabs((double)cut - (double)t.n / 2.)) cut = i;
    LithoWord row[2] = {t, {0}}; int rows = 1;
    double s = least(high * .92, wide / most(litho_ink_long(k, t, 1., font), 1e-6));
    if (cut) {
        const LithoWord a = {t.p, cut}, b = {t.p + cut + 1, t.n - cut - 1};
        const double two = least(high * .42, wide / most(most(litho_ink_long(k, a, 1., font), litho_ink_long(k, b, 1., font)), 1e-6));
        if (two > s) { s = two; row[0] = a; row[1] = b; rows = 2; }
    }
    double y = (y0 + y1) / 2. + (rows == 1 ? s / 2. : -s * .16);
    for (int i = 0; i < rows; i++, y += s * 1.32) {
        if (edge) for (int j = 0; j < 12; j++) { const double a = TAU64 * j / 12., r = s * .075; litho_ink_slant(k, row[i], x + r * cos(a), y + r * sin(a) + s * .03, s, font, .5, 0., lean, *edge, 1.); }
        litho_ink_slant(k, row[i], x, y, s, font, .5, 0., lean, c, 1.);
    }
}
static void ribbon(Ink *k, double x, double y, double w, double h, D3 c) {
    const D3 dark = litho_ink_dim(c, .5);
    POLY(k, litho_ink_dim(c, .75), 1., d2(x - w * .62, y - h * .3), d2(x - w * .4, y - h * .3), d2(x - w * .4, y + h * .7), d2(x - w * .62, y + h * .7), d2(x - w * .56, y + h * .2));
    POLY(k, litho_ink_dim(c, .75), 1., d2(x + w * .62, y - h * .3), d2(x + w * .4, y - h * .3), d2(x + w * .4, y + h * .7), d2(x + w * .62, y + h * .7), d2(x + w * .56, y + h * .2));
    POLY(k, dark, 1., d2(x - w * .5, y + h * .5), d2(x - w * .4, y + h * .5), d2(x - w * .4, y + h * .7)); POLY(k, dark, 1., d2(x + w * .5, y + h * .5), d2(x + w * .4, y + h * .5), d2(x + w * .4, y + h * .7));
    litho_ink_rect(k, x - w * .5, y - h * .5, x + w * .5, y + h * .5, c, 1.);
}
/// Paper that was made of rags and has lain about: fibres, spots, brown at its edges.
typedef struct { uint32_t seed; double wide, age, fine; } Old;
static LithoDot aged(const void *of, double x, double y, LithoDot was) {
    const Old *o = of; const double e = least(least(x, o->wide - x), least(y, 1. - y)), n = cloud(x * 5., y * 5., o->seed), f = cloud(x * 60. * o->fine, y * 60. * o->fine, o->seed + 9);
    const double brown = o->age * within((.10 - e) / .10 + (n - .5) * 1.4, 0., 1.), spot = o->age * within((cloud(x * 11., y * 11., o->seed + 5) - .70) * 9., 0., 1.);
    const double t = within(brown * .55 + spot * .4 + o->age * .16, 0., .85), g = 1. + (f - .5) * (.05 + .16 * o->age);
    static const double B[3] = {.42, .27, .12};
    for (int k = 0; k < 3; k++) was.c[k] = (float)(((double)was.c[k] * (1. - t) + (double)was.c[k] * B[k] * t) * g);
    return was;
}
static void grow_old(Ink *k, double age) { const Old o = {k->a->seed, X, most(age, 0.), 1.}; litho_ink_each(k, aged, &o); }
static void border(Ink *k, double by, double t, D3 c) { litho_ink_frame(k, by, by, X - by, 1. - by, t, c, 1.); litho_ink_frame(k, by + t * 2.4, by + t * 2.4, X - by - t * 2.4, 1. - by - t * 2.4, t * .4, c, 1.); }

// ---- on food
static void can(Ink *k) {
    static const uint32_t M[] = {0xa8211b, 0x1f4a7a, 0x2c6a3a, 0xb8761a, 0x7a2348, 0x25606a}; const D3 main_ = INK(0, ANY(M)), paper = INK(1, 0xf0e4c8), gold = HEX(c79a3c); const double c = X / 2., f = least(X * (X > 1.6 ? .19 : .27), .62);
    sheet(k, main_);
    litho_ink_rect(k, 0, .50, X, 1, paper, 1.);
    litho_ink_rect(k, 0, .485, X, .515, gold, 1.); litho_ink_rect(k, 0, 0, X, .035, gold, 1.); litho_ink_rect(k, 0, .965, X, 1, gold, 1.); litho_ink_rect(k, 0, .905, X, .945, main_, 1.);
    litho_ink_oval(k, c, .68, f * .82, .225, gold, 1.); litho_ink_oval(k, c, .68, f * .79, .21, paper, 1.);
    picture(k, SOME(2), "star", c, .68, .175, main_, false);
    name_in(k, OR(0, "BEANS"), c, .055, .33, f * 2., SERIF, .12, HEX(fbf3df), &(D3){{.02, .015, .01}});
    litho_ink_text(k, OR(1, "FINEST QUALITY"), c, .41, .040, SANS, .5, f * 1.7, HEX(f4dc9a), 1.);
    litho_ink_text(k, W("400 g"), c + f * .98, .875, .04, SANS, 1., 0., main_, 1.);
    small_print(k, X * .035, X * .035 + least(X * .17, MM(46.)), .55, .89, HEX(2a2018), false);
    const double w = least(X * .16, .5); litho_ink_bars(k, X * .965 - w, .58, X * .965, .86, k->a->seed);
    for (int i = 0; i < 2; i++) { const double x = i ? X * .845 : X * .13; litho_ink_ring(k, x, .26, .12, .012, gold, 1.); litho_ink_star(k, x, .26, .08, .034, 5, 0, gold, 1.); }
}
static void carton_front(Ink *k, double x0, double x1, D3 main_, D3 second, bool front) {
    const double c = (x0 + x1) / 2., w = x1 - x0; const int how = (int)(k->a->seed % 3); const D3 white = HEX(fdf8ec), dark = HEX(1c130e); const double r = least(w * .36, .24);
    if (how == 0) { litho_ink_star(k, c, .60, most(w, 1.) * 1.1, .12, 18, 0, litho_ink_mix(main_, white, .16), .8); litho_ink_rect(k, x0 - 2., 0, x0, 1, main_, 0.); }
    if (how == 1) BLOB(k, second, 1., d2(x0 - .1, .52), d2(c - w * .2, .42), d2(c + w * .25, .50), d2(x1 + .1, .40), d2(x1 + .1, 1.1), d2(x0 - .1, 1.1));
    if (how == 2) { litho_ink_rect(k, x0, .40, x1, .84, second, 1.); litho_ink_rect(k, x0, .39, x1, .405, white, 1.); litho_ink_rect(k, x0, .835, x1, .85, white, 1.); }
    litho_ink_disc(k, c, .62, r * 1.16, white, how == 2 ? .25 : .35);
    picture(k, SOME(2), "sun", c, .62, r, dark, false);
    name_in(k, OR(0, "MORNING FLAKES"), c, .06, .34, w * .88, SANS, .14, white, &dark);
    if (front) {
        litho_ink_text(k, OR(1, "with real taste"), c, .945, least(.034, w * .07), SANS, .5, w * .8, on(how ? second : main_, white, dark), 1.);
        const double s = least(w * .16, .085); litho_ink_star(k, x1 - s * 1.25, .42, s, s * .8, 16, 0, HEX(e8c020), 1.); litho_ink_text(k, W("NEW"), x1 - s * 1.25, .42 + s * .2, s * .42, SANS, .5, 0., HEX(a01818), 1.);
    }
}
static void carton(Ink *k) {
    static const uint32_t M[] = {0xc9302a, 0x2459a0, 0x2a7a44, 0xd9801c, 0x6a3a8a, 0x1d8088}, S[] = {0xf2c230, 0xe85a2a, 0xf4e6c0, 0x8cc04a}; const D3 main_ = INK(0, ANY(M)), second = INK(1, ANY(S));
    const double fold = k->a->fold > 0. ? within(k->a->fold, .2, .95) : 1., half = k->a->fold > 0. ? X / 2. : X, front = half * fold;
    sheet(k, main_);
    carton_front(k, 0., front, main_, second, true);
    if (fold >= 1.) return;
    // Each side covers what of its neighbour's picture ran over.
    litho_ink_rect(k, half, 0, X, 1, main_, 1.); carton_front(k, half, half + front, main_, second, false);
    for (int i = 0; i < 2; i++) {
        const double x0 = front + i * half, x1 = half + i * half, w = x1 - x0; const D3 paper = HEX(f6f0e0);
        litho_ink_rect(k, x0, 0, x1, 1, main_, 1.);
        litho_ink_round(k, x0 + w * .1, .05, x1 - w * .1, .95, w * .06, paper, 1.);
        if (i) { litho_ink_text(k, W("HOW TO SERVE"), x0 + w * .5, .12, least(MM(3.), w * .1), SANS, .5, w * .7, main_, 1.); litho_ink_lines(k, SAYS_HOW, 1, x0 + w * .17, .15, x1 - w * .17, .42, least(MM(1.8), w * .06), SANS, false, HEX(2a2018), 1.); picture(k, SOME(2), "sun", x0 + w / 2., .75, least(w * .3, .14), main_, true); }
        else small_print(k, x0 + w * .17, x1 - w * .17, .10, .90, HEX(1a1410), true);
    }
}
static void milk(Ink *k) {
    const D3 blue = INK(0, 0x2a62a8), white = HEX(f7f6f0); const double fold = k->a->fold > 0. ? k->a->fold : .5, half = X / 2., front = half * fold;
    sheet(k, white);
    BLOB(k, blue, 1., d2(-.2, .70), d2(X * .12, .64), d2(X * .25, .72), d2(X * .38, .63), d2(X * .5, .70), d2(X * .62, .64), d2(X * .75, .72), d2(X * .88, .63), d2(X + .2, .70), d2(X + .2, 1.3), d2(-.2, 1.3));
    for (int i = 0; i < 2; i++) {
        const double c = i * half + front / 2.;
        name_in(k, OR(0, "MILK"), c, .10, .34, front * .8, SANS, 0., blue, NULL);
        picture(k, SOME(2), "cow", c, .55, least(front * .28, .15), blue, false);
        litho_ink_text(k, OR(1, "whole"), c, .41 - .02, .04, SERIF, .5, front * .7, HEX(303030), 1.);
        litho_ink_text(k, W("1 litre"), c, .93, .045, SANS, .5, 0., white, 1.);
        small_print(k, i * half + front + (half - front) * .14, (i + 1) * half - (half - front) * .14, .08, .60, blue, i == 0);
    }
}
static void wine(Ink *k) {
    static const uint32_t P[] = {0xefe6cf, 0xf6f2e6, 0xe4d6b4, 0x23201e}, M[] = {0x6a1420, 0x2a2a30, 0x2a4636, 0x7a5a1e}; const D3 paper = INK(1, ANY(P)), main_ = INK(0, ANY(M)), gold = HEX(a88438), c = on(paper, HEX(e8dcc0), HEX(241a14)); const double m = X / 2.;
    sheet(k, paper); border(k, .03, .010, gold);
    const int how = (int)(k->a->seed % 3);
    if (how == 0) picture(k, SOME(2), "castle", m, .25, least(.15, X * .2), on(paper, gold, main_), true);
    if (how == 1) { litho_ink_ring(k, m, .25, .16, .010, gold, 1.); picture(k, SOME(2), "grapes", m, .25, .11, on(paper, gold, main_), false); }
    if (how == 2) { picture(k, SOME(2), "ship", m, .26, .15, on(paper, gold, main_), true); litho_ink_line(k, X * .15, .26, m - .2, .26, .006, gold, 1.); litho_ink_line(k, m + .2, .26, X * .85, .26, .006, gold, 1.); }
    name_in(k, OR(0, "CASTELROSSO"), m, .45, .64, X * .8, SERIF, how == 1 ? .16 : 0., on(paper, gold, main_), NULL);
    char year[8]; snprintf(year, sizeof year, "%u", 1961 + k->a->seed * 7 % 58);
    litho_ink_text(k, SOME(3).n ? SOME(3) : W(year), m, .735, .060, SERIF, .5, X * .6, c, 1.);
    litho_ink_text(k, OR(1, "RED WINE OF THE HILLS"), m, .815, .036, SANS, .5, X * .8, c, 1.);
    litho_ink_line(k, X * .3, .845, X * .7, .845, .005, gold, 1.);
    litho_ink_text(k, W("75 cl     13 % vol"), m, .905, .030, SANS, .5, X * .7, c, 1.);
}
static void beer(Ink *k) {
    static const uint32_t M[] = {0x8a1c18, 0x1f4a32, 0x1d3a68, 0xb06a14}; const D3 main_ = INK(0, ANY(M)), paper = INK(1, 0xf0e2bc), gold = HEX(c8982c); const double m = X / 2.;
    sheet(k, main_); border(k, .02, .016, gold);
    litho_ink_oval(k, m, .5, least(X * .42, .62), .40, gold, 1.); litho_ink_oval(k, m, .5, least(X * .42, .62) - .02, .38, paper, 1.);
    picture(k, SOME(2), "wheat", m, .30, .15, main_, false);
    ribbon(k, m, .56, X * .80, .20, main_);
    name_in(k, OR(0, "OLD MILL"), m, .475, .645, X * .72, SERIF, 0., HEX(fbefd0), NULL);
    litho_ink_text(k, OR(1, "PALE ALE"), m, .765, .062, SERIF, .5, X * .5, main_, 1.);
    litho_ink_text(k, W("33 cl"), m, .84, .035, SANS, .5, 0., HEX(3a2a18), 1.);
}
static void jar(Ink *k) {
    const D3 main_ = INK(0, 0xa82a30), paper = INK(1, 0xfaf4e2); const double m = X / 2., s = .10;
    sheet(k, paper);
    // A checked cloth's border.
    for (double x = 0.; x < X; x += s) { litho_ink_rect(k, x, 0, x + s / 2., 1, main_, .45); }
    for (double y = 0.; y < 1.; y += s) { litho_ink_rect(k, 0, y, X, y + s / 2., main_, .45); }
    litho_ink_round(k, X * .09, .13, X * .91, .87, .10, paper, 1.); litho_ink_frame(k, X * .12, .165, X * .88, .835, .008, main_, 1.);
    picture(k, SOME(2), "berry", m, .355, .15, main_, false);
    name_in(k, OR(0, "Strawberry jam"), m, .52, .72, X * .68, SERIF, .20, HEX(3a1a14), NULL);
    litho_ink_text(k, OR(1, "home made"), m, .795, .045, SERIF, .5, X * .5, main_, 1.);
}
static void spice(Ink *k) {
    static const uint32_t M[] = {0xa8391a, 0x5a6a24, 0xb8841c, 0x6a2a1a}; const D3 main_ = INK(0, ANY(M)), paper = INK(1, 0xf3ead2); const double m = X / 2.;
    sheet(k, paper); litho_ink_rect(k, 0, 0, X, .30, main_, 1.); litho_ink_rect(k, 0, .90, X, 1, main_, 1.);
    picture(k, SOME(2), "chilli", m, .15, .11, HEX(fbf0d8), true);
    name_in(k, OR(0, "PAPRIKA"), m, .36, .62, X * .82, SANS, 0., main_, NULL);
    litho_ink_text(k, OR(1, "ground"), m, .70, .055, SERIF, .5, X * .6, HEX(3a2a1c), 1.); litho_ink_text(k, W("50 g"), m, .85, .05, SANS, .5, 0., HEX(3a2a1c), 1.);
}
static void soda(Ink *k) {
    static const uint32_t M[] = {0xc01e24, 0x1c58b0, 0x1f8a48, 0xe07a14, 0x5a2a8a}; const D3 main_ = INK(0, ANY(M)), white = INK(1, 0xf6f6f4);
    sheet(k, main_);
    // One looks at you, one away: that lies half at each end, and is the same there.
    const Rolls was = k->d;
    for (int i = 0; i < 3; i++) {
        const double c = X * .5 * i, w = X * .25;
        if (i == 2) k->d = was;
        BLOB(k, white, 1., d2(c - w, .60), d2(c - w * .4, .52), d2(c + w * .2, .74), d2(c + w, .62), d2(c + w, .70), d2(c + w * .2, .82), d2(c - w * .4, .62), d2(c - w, .68));
        if (!k->a->words.n || k->a->seed % 2) for (int j = 0; j < 9; j++) { const double x = c + (NEXT_(k->d) - .5) * w * 1.6, y = .10 + NEXT_(k->d) * .8; litho_ink_ring(k, x, y, .02 + .02 * NEXT_(k->d), .006, white, .45); }
        k->turn = -14.; k->about[0] = c; k->about[1] = .42;
        name_in(k, OR(0, "ZING"), c, .22, .56, w * 1.12, SANS, .22, white, &(D3){{.02, .02, .03}});
        k->turn = 0.;
        litho_ink_text(k, OR(1, "cola"), c + w * .2, .92, .06, SANS, .5, w, white, 1.);
    }
    small_print(k, X * .205, X * .295, .12, .5, white, false);
}
static void water(Ink *k) {
    const D3 blue = INK(0, 0x2a78b8), white = HEX(f4f9fc);
    sheet(k, white); litho_ink_fade(k, 0, 0, X, 1, HEX(d8ecf6), blue);
    for (int i = 0; i < 3; i++) { const double c = X * (.17 + .33 * i); picture(k, SOME(2), "hill", c, .60, least(.36, X * .13), white, i != 1); name_in(k, OR(0, "ALPENQUELL"), c, .08, .34, X * .28, SANS, .1, HEX(123a62), NULL); litho_ink_text(k, OR(1, "still spring water"), c, .95, .07, SANS, .5, X * .27, white, 1.); }
}
static void crisps(Ink *k) {
    static const uint32_t M[] = {0xc8261e, 0xd89a10, 0x2a7a3a, 0x24509a}; const D3 main_ = INK(0, ANY(M)), second = INK(1, 0xf6d24a), white = HEX(fff8e6); const double m = X / 2.;
    sheet(k, main_); litho_ink_fade(k, 0, 0, X, 1, main_, litho_ink_dim(main_, .55));
    litho_ink_star(k, m, .56, X * .62, X * .5, 22, 0, litho_ink_mix(main_, second, .35), .8);
    litho_ink_oval(k, m, .31, X * .43, .13, second, 1.); litho_ink_oval(k, m, .31, X * .41, .118, main_, 1.);
    name_in(k, OR(0, "KRUNCH"), m, .23, .39, X * .70, SANS, .1, white, &(D3){{.02, .01, .01}});
    // A heap of what is in it.
    for (int i = 0; i < 9; i++) { const double x = m + (NEXT_(k->d) - .5) * X * .6, y = .62 + NEXT_(k->d) * .15, r = X * .13; k->turn = NEXT_(k->d) * 90.; k->about[0] = x; k->about[1] = y; litho_ink_oval(k, x, y + .006, r * 1.04, r * .72, HEX(8a5410), 1.); litho_ink_oval(k, x, y, r, r * .68, HEX(edbd52), 1.); litho_ink_oval(k, x - r * .2, y - r * .1, r * .5, r * .26, HEX(f8dc8c), .8); k->turn = 0.; }
    litho_ink_text(k, OR(1, "sea salt"), m, .90, .05, SERIF, .5, X * .7, white, 1.);
}
static void bar(Ink *k) {
    static const uint32_t M[] = {0x5a1f1a, 0x1f3f7a, 0xa8301e, 0x5a2a6a}; const D3 main_ = INK(0, ANY(M)), gold = INK(1, 0xd8a83c);
    sheet(k, main_); litho_ink_rect(k, 0, .06, X, .10, gold, 1.); litho_ink_rect(k, 0, .90, X, .94, gold, 1.);
    name_in(k, OR(0, "NOBLE"), X * .5, .22, .70, X * .62, SERIF, .14, gold, &(D3){{.02, .01, .01}});
    litho_ink_text(k, OR(1, "milk chocolate"), X * .5, .84, .10, SERIF, .5, X * .5, HEX(f6e8c8), 1.);
    picture(k, SOME(2), "chocolate", X * .90, .5, .22, litho_ink_mix(main_, gold, .4), true); picture(k, SOME(2), "chocolate", X * .10, .5, .22, litho_ink_mix(main_, gold, .4), true);
}
static void sack(Ink *k) {
    const D3 c = INK(0, 0x2f4a6a); const double m = X / 2.;
    // Ink alone, on the cloth itself.
    litho_ink_ring(k, m, .42, .30, .018, c, 1.); litho_ink_ring(k, m, .42, .265, .006, c, 1.);
    picture(k, SOME(2), "wheat", m, .42, .17, c, true);
    litho_ink_arc(k, OR(1, "MILLER AND SONS"), m, .42, .325, .052, SANS, false, c, 1.);
    name_in(k, OR(0, "FLOUR"), m, .76, .90, X * .7, SERIF, 0., c, NULL); litho_ink_text(k, W("25 kg"), m, .98, .05, SANS, .5, 0., c, 1.);
}
static void medicine(Ink *k) {
    static const uint32_t M[] = {0x2a8a5a, 0x2a6ab0, 0xc03a30, 0x7a4aa0}; const D3 main_ = INK(0, ANY(M)), white = HEX(f8f8f5); const double fold = k->a->fold > 0. ? k->a->fold : 1., half = fold < 1. ? X / 2. : X, front = half * fold;
    sheet(k, white);
    for (int i = 0; i < (fold < 1. ? 2 : 1); i++) {
        const double x = i * half;
        litho_ink_rect(k, x, .72, x + front, 1, main_, 1.); POLY(k, litho_ink_mix(main_, white, .45), 1., d2(x, .72), d2(x + front * .45, .72), d2(x + front * .2, 1), d2(x, 1));
        litho_sign_put(k, W("cross"), x + front - least(front * .12, .16), .20, least(front * .09, .11), main_, true);
        name_in(k, OR(0, "Calmadol"), x + front * .42, .12, .42, front * .70, SANS, 0., HEX(1c2a38), NULL);
        litho_ink_text(k, OR(1, "tablets 500 mg"), x + front * .07, .56, least(.075, MM(3.6)), SANS, 0., front * .6, main_, 1.);
        litho_ink_text(k, W("24"), x + front * .93, .92, .13, SANS, 1., 0., white, 1.);
        if (fold < 1.) { const double x0 = x + front, w = half - front; litho_ink_rect(k, x0, 0, x0 + w, 1, white, 1.); litho_ink_lines(k, SAYS_DOSE, (size_t)i * 9, x0 + w * .1, .1, x0 + w * .9, .92, least(MM(1.6), w * .1), SANS, false, HEX(203040), 1.); }
    }
}
static void pills(Ink *k) {
    const D3 main_ = INK(0, 0x2a6ab0), white = HEX(f8f8f5);
    sheet(k, white); litho_ink_rect(k, 0, 0, X, .10, main_, 1.); litho_ink_rect(k, 0, .94, X, 1, main_, 1.);
    name_in(k, OR(0, "Calmadol"), X * .5, .18, .44, X * .36, SANS, 0., HEX(1c2a38), NULL); litho_ink_text(k, OR(1, "30 tablets"), X * .5, .56, .08, SANS, .5, X * .3, main_, 1.);
    litho_sign_put(k, W("cross"), X * .5, .75, .11, main_, true); litho_ink_lines(k, SAYS_DOSE, 0, X * .72, .2, X * .97, .88, MM(1.5), SANS, false, HEX(203040), 1.); litho_ink_bars(k, X * .04, .3, X * .24, .8, k->a->seed);
}
static void poison(Ink *k) {
    const D3 c = INK(0, 0x181614), paper = INK(1, 0xe8dcb8); const double m = X / 2.;
    sheet(k, paper); border(k, .03, .02, c); picture(k, SOME(2), "skull", m, .34, .20, c, true);
    name_in(k, OR(0, "POISON"), m, .60, .78, X * .76, SERIF, 0., HEX(8a1810), NULL); litho_ink_text(k, OR(1, "not to be taken"), m, .88, .055, SERIF, .5, X * .7, c, 1.);
}
static void soap(Ink *k) {
    static const uint32_t M[] = {0xd87a94, 0x5a9ab8, 0x7aa85a, 0xb88ac0}; const D3 main_ = INK(0, ANY(M)), white = INK(1, 0xfbf6ee); const double m = X / 2.;
    sheet(k, main_); for (int i = 0; i < 16; i++) { const double x = NEXT_(k->d) * X, y = NEXT_(k->d); litho_sign_put(k, W("flower"), x, y, .09, litho_ink_mix(main_, white, .35), true); }
    litho_ink_oval(k, m, .5, X * .36, .36, white, 1.); litho_ink_oval(k, m, .5, X * .335, .325, main_, 1.); litho_ink_oval(k, m, .5, X * .325, .31, white, 1.);
    name_in(k, OR(0, "Rosaline"), m, .34, .58, X * .5, SERIF, .2, litho_ink_dim(main_, .5), NULL); litho_ink_text(k, OR(1, "fine soap"), m, .70, .08, SERIF, .5, X * .4, litho_ink_dim(main_, .45), 1.);
}
static void matches(Ink *k) {
    const D3 main_ = INK(0, 0xc23a20), paper = INK(1, 0xf0d9a0); const double m = X / 2.;
    sheet(k, paper); border(k, .05, .03, main_); picture(k, SOME(2), "ship", m, .53, .20, main_, false);
    litho_ink_text(k, OR(0, "THREE SAILS"), m, .28, .11, SERIF, .5, X * .72, main_, 1.); litho_ink_text(k, OR(1, "SAFETY MATCHES"), m, .83, .07, SANS, .5, X * .66, main_, 1.);
}
// ---- in the workshop
static void paint(Ink *k) {
    const D3 main_ = INK(0, 0x2f6a8a), white = HEX(f4f2ea); const double m = X / 2., w = least(X * .24, .7);
    sheet(k, white); litho_ink_rect(k, 0, .66, X, 1, main_, 1.);
    BLOB(k, main_, 1., d2(-.1, .60), d2(X * .1, .50), d2(X * .2, .62), d2(X * .33, .49), d2(X * .45, .60), d2(X * .6, .48), d2(X * .72, .61), d2(X * .88, .50), d2(X + .1, .60), d2(X + .1, .8), d2(-.1, .8));
    name_in(k, OR(0, "HARBOUR"), m, .08, .36, w * 1.3, SANS, .06, HEX(20262c), NULL); litho_ink_text(k, OR(1, "gloss for wood and metal"), m, .445, .045, SANS, .5, w * 1.35, HEX(20262c), 1.);
    litho_ink_round(k, m - .17, .64, m + .17, .82, .03, white, 1.); litho_ink_text(k, W("2.5 L"), m, .765, .09, SANS, .5, 0., HEX(20262c), 1.); litho_ink_text(k, OR(2, "SKY BLUE"), m, .93, .05, SANS, .5, w * 1.6, on(main_, white, HEX(20262c)), 1.);
    litho_ink_lines(k, SAYS_HOW, 0, X * .05, .62, X * .22, .94, MM(1.8), SANS, false, on(main_, white, HEX(20262c)), 1.); litho_ink_bars(k, X * .80, .64, X * .94, .90, k->a->seed);
}
static void oil(Ink *k) {
    const D3 main_ = INK(0, 0xb8261c), second = INK(1, 0xf0c22a); const double m = X / 2.;
    sheet(k, main_); litho_ink_rect(k, 0, .62, X, .68, second, 1.); litho_ink_rect(k, 0, .72, X, .74, second, 1.);
    litho_ink_disc(k, m, .34, least(.26, X * .4), second, 1.); picture(k, SOME(2), "gear", m, .34, least(.20, X * .3), main_, true);
    name_in(k, OR(0, "ATLAS"), m, .76, .92, X > 1.2 ? X * .30 : X * .8, SANS, .1, HEX(fdf6e2), NULL); litho_ink_text(k, OR(1, "MOTOR OIL"), m, .67, .04, SANS, .5, X * .7, main_, 1.);
}
static void parts(Ink *k) {
    const D3 main_ = INK(0, 0x1f4a78), second = INK(1, 0xe0912a), white = HEX(f4f2ea); const double fold = k->a->fold > 0. ? k->a->fold : 1., half = fold < 1. ? X / 2. : X, front = half * fold;
    sheet(k, main_);
    for (int i = 0; i < (fold < 1. ? 2 : 1); i++) {
        const double x = i * half, c = x + front / 2.;
        litho_ink_rect(k, x, .70, x + front, .97, second, 1.); picture(k, SOME(2), "gear", x + front * .8, .36, least(front * .17, .26), white, true);
        name_in(k, OR(0, "WOOD SCREWS"), x + front * .33, .12, .56, front * .56, SANS, 0., white, NULL); litho_ink_text(k, OR(1, "4 x 40     200 pcs"), c, .89, .13, SANS, .5, front * .86, HEX(1a1a1a), 1.);
        if (fold < 1.) { const double w = half - front, x0 = x + front; litho_ink_rect(k, x0, 0, x0 + w, 1, main_, 1.); litho_ink_round(k, x0 + w * .1, .14, x0 + w * .9, .86, .03, white, 1.); if (i) litho_ink_bars(k, x0 + w * .2, .25, x0 + w * .8, .75, k->a->seed); else litho_ink_text(k, OR(1, "4 x 40"), x0 + w / 2., .56, .16, SANS, .5, w * .7, HEX(1a1a1a), 1.); }
    }
}
static void battery(Ink *k) {
    const D3 copper = INK(0, 0xb8682a), black = INK(1, 0x17181a);
    sheet(k, black); litho_ink_rect(k, 0, 0, X, .30, copper, 1.); litho_ink_rect(k, 0, .30, X, .315, HEX(d8d0c0), 1.);
    for (int i = 0; i < 2; i++) { const double c = X * (.25 + .5 * i); k->turn = 90.; k->about[0] = c; k->about[1] = .64; name_in(k, OR(0, "VOLTON"), c, .64 - X * .16, .64 + X * .16, .56, SANS, .1, HEX(f2ecdc), NULL); k->turn = 0.; litho_ink_text(k, W("+"), c, .22, .10, SANS, .5, 0., black, 1.); }
}
static void hazard(Ink *k) { const D3 a = INK(0, 0xe8b81c), b = INK(1, 0x18181a); sheet(k, a); const double s = .5; for (double x = -1.2; x < X + 1.; x += s * 2.) POLY(k, b, 1., d2(x, 1), d2(x + s, 1), d2(x + s + 1., 0), d2(x + 1., 0)); }
static void rule(Ink *k) {
    // Its marks lie where a real one has them: a millimetre is a millimetre.
    const D3 ground = INK(0, 0xe9c63a), c = INK(1, 0x18181a); const double mm = MM(1.); const int n = (int)(X / mm);
    sheet(k, ground);
    for (int i = 0; i <= n && i < 5000; i++) { const double x = i * mm; const bool ten = i % 10 == 0, five = i % 5 == 0; litho_ink_rect(k, x - mm * .1, 0, x + mm * .1, ten ? .52 : five ? .38 : .26, c, 1.); if (ten && i) { char t[8]; snprintf(t, sizeof t, "%d", i / 10); litho_ink_text(k, W(t), x, .92, .30, SANS, .5, mm * 9., i % 100 ? c : HEX(b01818), 1.); } }
}
static void tag(Ink *k) {
    const D3 c = INK(0, 0x2a2018), paper = INK(1, 0xe9dcbc);
    sheet(k, paper); name_in(k, OR(0, "12.-"), X / 2., SOME(1).n ? .14 : .22, SOME(1).n ? .60 : .78, X * .84, SERIF, .12, c, NULL); if (SOME(1).n) litho_ink_text(k, SOME(1), X / 2., .84, .16, SERIF, .5, X * .84, c, 1.);
}
static void stencil(Ink *k) {
    const D3 c = INK(0, 0x231c16); const double m = X / 2.;
    name_in(k, OR(0, "PORT 7"), m, .10, .56, X * .86, SANS, 0., c, NULL);
    // The bridges that hold a stencil together stay bare.
    if (SOME(1).n) name_in(k, SOME(1), m, .66, .92, X * .8, SANS, 0., c, NULL); else { litho_sign_put(k, W("anchor"), X * .2, .78, .12, c, true); litho_ink_text(k, W("No."), X * .42, .86, .13, SANS, 0., 0., c, 1.); char t[8]; snprintf(t, sizeof t, "%u", 100 + k->a->seed * 37 % 899); litho_ink_text(k, W(t), X * .9, .86, .16, SANS, 1., 0., c, 1.); }
    for (size_t i = 0; i < k->px.n; i++) { const size_t x = i % k->w; const double at = fmod((double)x / (double)k->h, .19); if (at < .008) k->px.p[i].c[3] *= .15f; }
}
static void parcel(Ink *k) {
    const D3 c = HEX(3a2a1a); sheet(k, INK(0, 0xb08a5a)); const double t = least(.14, X * .12);
    litho_ink_rect(k, 0, .5 - t / 2., X, .5 + t / 2., HEX(c9a878), .75);
    for (int i = 0; i < 2; i++) { const double x = X * .10 + i * .16; litho_ink_line(k, x, .92, x, .78, .02, c, .9); POLY(k, c, .9, d2(x - .045, .80), d2(x, .72), d2(x + .045, .80)); } litho_ink_line(k, X * .10 - .06, .95, X * .10 + .22, .95, .015, c, .9);
    litho_ink_round(k, X * .56, .08, X * .92, .38, .01, HEX(f4f1e8), 1.); litho_ink_hand(k, SAYS_LETTER, 3, X * .59, .10, X * .90, .36, .045, HEX(20305a), .95); litho_ink_text(k, OR(0, "FRAGILE"), X * .36, .93, .10, SANS, 0., X * .5, HEX(a8281c), .9);
}
// ---- paper
static void page(Ink *k) {
    const D3 paper = INK(1, 0xf2ead6), c = INK(0, 0x231d18); const double mx = X * .13, s = MM(1.75);
    sheet(k, paper); if (SOME(0).n) { name_in(k, SOME(0), X / 2., .10, .20, X * .7, SERIF, 0., c, NULL); litho_ink_line(k, X * .4, .235, X * .6, .235, .003, c, 1.); }
    litho_ink_lines(k, SAYS_STORY, k->a->seed * 13 % 90, mx, SOME(0).n ? .27 : .09, X - mx, .90, s, SERIF, true, c, .95);
    char n[8]; snprintf(n, sizeof n, "%u", 3 + k->a->seed * 17 % 400); litho_ink_text(k, W(n), X / 2., .955, s, SERIF, .5, 0., c, 1.);
    grow_old(k, k->a->age);
}
static void pages(Ink *k) {
    const D3 paper = INK(1, 0xf0e7d0), c = INK(0, 0x231d18); const double h = X / 2., s = MM(1.8);
    sheet(k, paper);
    for (int i = 0; i < 2; i++) {
        const double x0 = i * h + h * .12, x1 = (i + 1) * h - h * .12;
        if (i && k->a->seed % 2) { litho_ink_frame(k, x0, .08, x1, .50, .004, c, 1.); picture(k, SOME(2), "castle", (x0 + x1) / 2., .29, .17, litho_ink_mix(c, paper, .25), true); litho_ink_text(k, W("Fig. 7"), (x0 + x1) / 2., .54, s, SERIF, .5, 0., c, 1.); litho_ink_lines(k, SAYS_LEARNED, 4, x0, .57, x1, .90, s, SERIF, true, c, .95); }
        else { if (!i && SOME(0).n) name_in(k, SOME(0), (x0 + x1) / 2., .08, .16, h * .6, SERIF, 0., c, NULL); litho_ink_lines(k, i ? SAYS_LEARNED : SAYS_STORY, (size_t)i * 31 + k->a->seed % 40, x0, !i && SOME(0).n ? .19 : .08, x1, .90, s, SERIF, true, c, .95); }
        char n[8]; snprintf(n, sizeof n, "%u", 42 + i); litho_ink_text(k, W(n), i ? x1 : x0, .955, s, SERIF, i ? 1. : 0., 0., c, 1.);
    }
    litho_ink_fade(k, h - .004, 0, h + .004, 1, litho_ink_dim(paper, .6), litho_ink_dim(paper, .6)); grow_old(k, k->a->age);
}
static void letter(Ink *k) {
    const D3 paper = INK(1, 0xf0e8d2), c = INK(0, 0x1c2440); sheet(k, paper);
    litho_ink_hand(k, SAYS_LETTER, 0, X * .55, .05, X * .92, .10, .020, c, .95); litho_ink_hand(k, SAYS_LETTER, k->a->seed % 30, X * .09, .15, X * .92, .84, .022, c, .95); litho_ink_hand(k, SAYS_LETTER, 1, X * .6, .87, X * .9, .92, .030, c, .95);
    if (SOME(0).n) litho_ink_text(k, SOME(0), X * .09, .10, .03, SERIF, 0., X * .4, c, 1.);
    grow_old(k, k->a->age);
}
static void envelope(Ink *k) {
    const D3 paper = INK(1, 0xe9dfc6), c = INK(0, 0x1c2440); sheet(k, paper);
    litho_ink_hand(k, SAYS_LETTER, 5, X * .36, .46, X * .80, .88, .075, c, .95);
    const double x = X - .26, y = .08; litho_ink_rect(k, x, y, x + .19, y + .25, HEX(f6f0e2), 1.); litho_ink_rect(k, x + .012, y + .012, x + .178, y + .238, HEX(8a3a3a), 1.); litho_sign_put(k, W("head"), x + .095, y + .115, .075, HEX(f0dcc8), true); litho_ink_text(k, W("5"), x + .165, y + .225, .04, SANS, 1., 0., HEX(f6ead8), 1.);
    litho_ink_ring(k, x - .02, .2, .12, .007, HEX(2a2a2a), .7); litho_ink_ring(k, x - .02, .2, .08, .005, HEX(2a2a2a), .7); for (int i = 0; i < 4; i++) litho_ink_line(k, x - .42, .13 + i * .045, x - .15, .13 + i * .045, .007, HEX(2a2a2a), .6);
    grow_old(k, k->a->age * .7);
}
static void news(Ink *k) {
    const D3 paper = INK(1, 0xd9d2c0), c = INK(0, 0x201d1a); const double s = MM(1.9), m = X * .05; sheet(k, paper);
    litho_ink_text(k, OR(0, "THE MORNING POST"), X / 2., .095, .058, SERIF, .5, X * .88, c, 1.); litho_ink_line(k, m, .112, X - m, .112, .003, c, 1.); litho_ink_text(k, W("No. 4,217      Price twopence      Late edition"), X / 2., .13, .011, SERIF, .5, X * .8, c, 1.); litho_ink_line(k, m, .138, X - m, .138, .0015, c, 1.);
    name_in(k, OR(1, "BRIDGE WORK HALTED AGAIN"), X / 2., .15, .245, X * .88, SERIF, 0., c, NULL);
    const double w = (X - 2. * m) / 4., g = w * .06;
    for (int i = 0; i < 4; i++) {
        const double x = m + i * w; double y = .265;
        if (i == 1 || i == 2) y = .53;
        if (i == 1) { litho_ink_rect(k, x + g, .27, x + 2. * w - g, .50, HEX(9a968a), 1.); litho_ink_fade(k, x + g, .27, x + 2. * w - g, .42, HEX(b8b4a8), HEX(d0ccc0)); litho_sign_put(k, W("castle"), x + w * .7, .41, .08, HEX(4a4640), true); litho_sign_put(k, W("ship"), x + w * 1.45, .43, .06, HEX(2a2824), true); litho_ink_rect(k, x + g, .485, x + 2. * w - g, .50, HEX(5a564e), 1.); litho_ink_text(k, W("The old bridge on Sunday."), x + g, .517, s * .8, SERIF, 0., 0., c, 1.); }
        if (i) litho_ink_line(k, x, y, x, .96, .001, c, .7);
        litho_ink_lines(k, SAYS_NEWS, (size_t)i * 23 + k->a->seed % 20, x + g, y, x + w - g, i == 3 ? .70 : .96, s, SERIF, true, c, .92);
        if (i == 3) { litho_ink_frame(k, x + g, .72, x + w - g, .95, .003, c, 1.); litho_ink_text(k, W("LAMP OIL"), x + w / 2., .78, .026, SERIF, .5, w * .7, c, 1.); litho_sign_put(k, W("flame"), x + w / 2., .86, .045, c, true); }
    }
    grow_old(k, .25 + .75 * k->a->age);
}
static void map(Ink *k) {
    const D3 paper = INK(1, 0xdcc794), c = INK(0, 0x4a2e18); const uint32_t s = k->a->seed;
    sheet(k, paper);
    // Land and sea by one height, its shore a line, hills and woods drawn where it is high.
    const double wx = 2.6;
    for (size_t j = 0; j < k->h; j++) for (size_t i = 0; i < k->w; i++) {
        const double x = (double)i / (double)k->h, y = (double)j / (double)k->h, e = hypot((x - X * .5) / X, y - .5), h = cloud(x * wx, y * wx, s) - e * .55, d = h - .30; LithoDot *p = &k->px.p[j * k->w + i];
        const double shore = within(1. - fabs(d) * 90., 0., 1.), rim = d < 0. && d > -.06 ? .28 * (.5 + .5 * cos(d * 420.)) : 0.; const double t = most(shore * .95, rim);
        for (int q = 0; q < 3; q++) p->c[q] = (float)((double)p->c[q] * (d < 0. ? .86 + .02 * q : 1.) * (1. - t) + c.c[q] * t);
    }
    #define HIGH_(x, y) (cloud((x) * wx, (y) * wx, s) - hypot(((x) - X * .5) / X, (y) - .5) * .55 - .30)
    double far = -1.; D2 mark = d2(X * .6, .5), from = d2(X * .3, .6);
    for (int i = 0; i < 170; i++) {
        const double x = X * (.08 + .84 * NEXT_(k->d)), y = .08 + .84 * NEXT_(k->d), h = HIGH_(x, y), r = .012 + .010 * NEXT_(k->d);
        if (h > .22) { const D2 p[] = {d2(x - r * 1.4, y + r), d2(x - r * .3, y - r), d2(x + r * .2, y - r * .5), d2(x + r * 1.5, y + r)}; litho_ink_path(k, p, 4, .0035, false, c, .9); litho_ink_line(k, x, y - r * .5, x + r * .5, y + r * .7, .0025, c, .7); }
        else if (h > .10) { litho_ink_disc(k, x, y - r * .4, r * .55, c, .55); litho_ink_line(k, x, y, x, y + r * .7, .003, c, .9); }
        if (h > .04 && hypot(x - from.c[0], y - from.c[1]) > far && x > X * .2 && x < X * .8 && y > .2 && y < .8) { far = hypot(x - from.c[0], y - from.c[1]); mark = d2(x, y); }
    }
    for (int i = 0; i < 26; i++) { const double t = i / 26., x = from.c[0] + (mark.c[0] - from.c[0]) * t + .06 * sin(t * 7.), y = from.c[1] + (mark.c[1] - from.c[1]) * t + .05 * sin(t * 5. + 1.); if (i % 2) litho_ink_disc(k, x, y, .0055, HEX(8a1c12), .95); }
    litho_ink_line(k, mark.c[0] - .025, mark.c[1] - .025, mark.c[0] + .025, mark.c[1] + .025, .011, HEX(8a1c12), 1.); litho_ink_line(k, mark.c[0] + .025, mark.c[1] - .025, mark.c[0] - .025, mark.c[1] + .025, .011, HEX(8a1c12), 1.);
    const double cx = X - .15, cy = .84; litho_ink_ring(k, cx, cy, .075, .004, c, 1.); litho_ink_star(k, cx, cy, .095, .018, 4, 0, c, 1.); litho_ink_star(k, cx, cy, .06, .014, 4, 45, c, .8); litho_ink_text(k, W("N"), cx, cy - .10, .03, SERIF, .5, 0., c, 1.);
    border(k, .025, .008, c); ribbon(k, X * .30, .11, X * .36, .07, litho_ink_mix(paper, c, .12)); litho_ink_text(k, OR(0, "THE DROWNED ISLES"), X * .30, .125, .032, SERIF, .5, X * .32, c, 1.);
    grow_old(k, .5 + .5 * k->a->age);
}
static void blueprint(Ink *k) {
    const D3 ground = INK(1, 0x1d4a86), c = INK(0, 0xe6eefa); sheet(k, ground); for (double x = 0; x < X; x += .05) litho_ink_rect(k, x, 0, x + .0015, 1, c, .22); for (double y = 0; y < 1; y += .05) litho_ink_rect(k, 0, y, X, y + .0015, c, .22);
    border(k, .03, .005, c); const double x = X * .34, y = .42; litho_ink_ring(k, x, y, .22, .005, c, 1.); litho_ink_ring(k, x, y, .13, .004, c, 1.); litho_ink_ring(k, x, y, .05, .004, c, 1.); for (int i = 0; i < 12; i++) { const double a = i * PI64 / 6.; litho_ink_ring(k, x + .175 * cos(a), y + .175 * sin(a), .018, .003, c, 1.); }
    litho_ink_line(k, x - .28, y, x + .28, y, .002, c, .8); litho_ink_line(k, x, y - .28, x, y + .28, .002, c, .8); litho_ink_frame(k, X * .62, .22, X * .90, .62, .005, c, 1.); litho_ink_line(k, X * .62, .34, X * .90, .34, .003, c, 1.); litho_ink_line(k, X * .70, .22, X * .70, .62, .003, c, 1.);
    litho_ink_line(k, x - .22, .70, x + .22, .70, .002, c, 1.); litho_ink_text(k, W("440"), x, .69, .022, SANS, .5, 0., c, 1.); litho_ink_frame(k, X * .60, .80, X - .05, .95, .004, c, 1.); litho_ink_text(k, OR(0, "GEAR HOUSING"), X * .62, .86, .032, SANS, 0., X * .3, c, 1.); litho_ink_text(k, OR(1, "sheet 3 of 9"), X * .62, .92, .022, SANS, 0., X * .3, c, 1.); litho_ink_lines(k, SAYS_LEARNED, 3, .07, .78, X * .52, .94, .014, SANS, false, c, .9);
    grow_old(k, k->a->age * .5);
}
static void music(Ink *k) {
    const D3 paper = INK(1, 0xf3ecd8), c = INK(0, 0x1c1814); sheet(k, paper); litho_ink_text(k, OR(0, "Waltz in G"), X / 2., .09, .038, SERIF, .5, X * .8, c, 1.); litho_ink_text(k, OR(1, "for the young player"), X / 2., .125, .016, SERIF, .5, 0., c, 1.);
    for (int r = 0; r < 7; r++) { const double y = .18 + r * .112, g = .010; for (int i = 0; i < 5; i++) litho_ink_line(k, X * .08, y + i * g, X * .92, y + i * g, .0014, c, 1.); for (int b = 0; b <= 4; b++) litho_ink_line(k, X * (.08 + .21 * b), y, X * (.08 + .21 * b), y + 4. * g, .002, c, 1.);
        litho_ink_ring(k, X * .105, y + 2.6 * g, 1.5 * g, .003, c, 1.); litho_ink_line(k, X * .105, y - g, X * .112, y + 5. * g, .003, c, 1.);
        for (int i = 0; i < 15; i++) { const double x = X * (.15 + .052 * i), n = y + g * (NEXT_(k->d) * 5. - .5); litho_ink_oval(k, x, n, g * .66, g * .48, c, 1.); litho_ink_line(k, x + g * .6, n, x + g * .6, n - g * 3.4, .0022, c, 1.); if (i % 3 == 1) litho_ink_line(k, x + g * .6, n - g * 3.4, x + g * 1.7, n - g * 2.2, .003, c, 1.); } }
    grow_old(k, k->a->age);
}
static void book(Ink *k) {
    // Its back, spine and front, as a cover lies flat; `fold` is the front's share of front and spine.
    static const uint32_t M[] = {0x5a1f1c, 0x24402f, 0x1f2f4a, 0x5a4220, 0x3a2440, 0x2a2a2c}; const D3 main_ = INK(0, ANY(M)), gold = INK(1, 0xc89c48); const double f = k->a->fold > 0. ? k->a->fold : .8, spine = X * (1. - f) / (1. + f), front = (X - spine) / 2., x = X - front, m = x + front / 2.;
    if (k->a->inks.n != 1 || k->a->inks.p[0].c[0] >= 0.) sheet(k, main_);
    const int how = (int)(k->a->seed % 4); const double b = front * .07;
    for (int side = 0; side < 2; side++) { const double x0 = side ? x : 0.; litho_ink_frame(k, x0 + b, b, x0 + front - b, 1. - b, front * .010, gold, 1.); litho_ink_frame(k, x0 + b * 1.35, b * 1.35, x0 + front - b * 1.35, 1. - b * 1.35, front * .004, gold, 1.); for (int i = 0; i < 4; i++) litho_ink_star(k, x0 + (i % 2 ? front - b * 2.1 : b * 2.1), i / 2 ? 1. - b * 2.1 : b * 2.1, b * .5, b * .15, 4, 0, gold, 1.); }
    name_in(k, OR(0, "THE LONG NIGHT"), m, how == 2 ? .16 : .20, how == 2 ? .34 : .42, front * .70, SERIF, 0., gold, NULL);
    if (how == 0) { litho_ink_ring(k, m, .62, front * .20, front * .012, gold, 1.); picture(k, SOME(2), "ship", m, .62, front * .14, gold, true); }
    if (how == 1) { litho_ink_star(k, m, .64, front * .22, front * .07, 8, 0, gold, 1.); litho_ink_ring(k, m, .64, front * .24, front * .006, gold, 1.); }
    if (how == 2) picture(k, SOME(2), "castle", m, .60, front * .26, gold, true);
    if (how == 3) for (int i = 0; i < 5; i++) litho_ink_line(k, m - front * (.26 - .04 * i), .52 + i * .03, m + front * (.26 - .04 * i), .52 + i * .03, front * .006, gold, 1.);
    litho_ink_text(k, OR(1, "A. Marlowe"), m, .88, front * .055, SERIF, .5, front * .7, gold, 1.);
    const double sx = front, c = sx + spine / 2.; for (int i = 0; i < 4; i++) { static const double Y[] = {.12, .26, .74, .88}; const double y = Y[i]; litho_ink_rect(k, sx, y, sx + spine, y + .006, gold, 1.); litho_ink_rect(k, sx, y + .012, sx + spine, y + .015, gold, 1.); }
    k->turn = 90.; k->about[0] = c; k->about[1] = .5; { const LithoWord t = OR(0, "THE LONG NIGHT"); const double s = least(spine * .42, .44 / most(litho_ink_long(k, t, 1., SERIF), 1e-6)); litho_ink_text(k, t, c, .5 + s / 2., s, SERIF, .5, 0., gold, 1.); } k->turn = 0.; picture(k, SOME(2), "crown", c, .197, least(spine * .32, .05), gold, true);
}
static void cover(Ink *k) {
    static const uint32_t M[] = {0xd8452a, 0x2a6a8a, 0xe0a82a, 0x3a7a4a, 0x8a3a6a}; const D3 main_ = INK(0, ANY(M)), white = HEX(faf6ea), dark = HEX(1a1614);
    sheet(k, main_); litho_ink_fade(k, 0, .24, X, 1, litho_ink_mix(main_, white, .55), litho_ink_dim(main_, .6)); picture(k, SOME(2), "head", X * .5, .66, least(X * .44, .34), dark, false);
    litho_ink_rect(k, 0, 0, X, .21, white, 1.); name_in(k, OR(0, "HOME"), X / 2., .03, .19, X * .9, SANS, 0., main_, NULL); litho_ink_text(k, OR(1, "31 things to mend yourself"), X * .06, .30, .036, SANS, 0., X * .85, dark, 1.); litho_ink_text(k, W("No. 8"), X * .94, .96, .03, SANS, 1., 0., white, 1.); litho_ink_bars(k, X * .06, .88, X * .30, .97, k->a->seed);
}
/// The paper round a novel: a flat picture that runs over all of it, its name on the front and down the spine.
static void jacket(Ink *k) {
    static const uint32_t SKY[] = {0xe8a23a, 0x1f3a5a, 0xc8d4cc, 0xd8553a, 0x24504a, 0xe6d6b4, 0x3a2a4e, 0x9ab8c8}, LAND[] = {0x2a2f4a, 0xd8694a, 0x2f5a4c, 0x1c1a28, 0xe8c25a, 0x8a3a2c, 0xd8a8a0, 0x24344a};
    const unsigned s = k->a->seed; const D3 sky = INK(0, SKY[s % 8]), land = INK(1, LAND[s % 8]), pale = HEX(f6efdc), dark = HEX(17151a); const double f = k->a->fold > 0. ? k->a->fold : .8, spine = X * (1. - f) / (1. + f), front = (X - spine) / 2., x = X - front, m = x + front / 2., sx = front, c = sx + spine / 2.;
    const D3 type = on(sky, pale, dark); const int how = (int)(s / 3 % 5); sheet(k, sky);
    if (how == 0) { litho_ink_disc(k, m, .60, front * .26, land, 1.); for (int i = 0; i < 4; i++) litho_ink_rect(k, 0, .66 + i * .085, X, 1., litho_ink_mix(land, dark, .18 * i), 1.); }
    if (how == 1) { litho_ink_disc(k, m + front * .16, .46, front * .10, pale, 1.); for (int i = 0; i < 3; i++) { const double y = .62 + i * .11; const D3 c_ = litho_ink_mix(litho_ink_mix(sky, land, .4 + .3 * i), dark, .08 * i); for (int j = -1; j < 7; j++) { const double w = X * .22, q = w * (j + .5 * (i % 2)); BLOB(k, c_, 1., d2(q - w * .3, 1.2), d2(q, y + .06), d2(q + w * .4, y - .05), d2(q + w * .8, y + .05), d2(q + w * 1.4, 1.2)); } } }
    if (how == 2) { for (int i = 0; i < 7; i++) litho_ink_ring(k, m, .62, front * (.05 + .055 * i), front * .016, i % 2 ? land : pale, 1.); picture(k, SOME(2), "ship", m, .62, front * .10, on(sky, pale, dark), true); }
    if (how == 3) { litho_ink_rect(k, 0, .44, X, 1., land, 1.); picture(k, SOME(2), "castle", m, .60, front * .28, on(land, pale, dark), true); }
    if (how == 4) for (int i = 0; i < 9; i++) litho_ink_line(k, x - front * .1 + i * front * .16, 1.02, x + front * .1 + i * front * .16, .48 + .05 * (i * 5 % 7), front * .045, i % 3 ? land : pale, 1.);
    name_in(k, OR(0, "THE LONG NIGHT"), m, .07, how == 3 ? .30 : .34, front * .82, how % 2 ? SERIF : SANS, 0., type, NULL); const D3 low = how == 2 || how == 4 ? type : how == 3 ? on(land, pale, dark) : pale; litho_ink_text(k, OR(1, "A. Marlowe"), m, .94, front * .075, how % 2 ? SERIF : SANS, .5, front * .8, low, 1.);
    litho_ink_round(k, front * .12, .10, front * .88, .52, .01, litho_ink_mix(sky, pale, .75), 1.); litho_ink_lines(k, SAYS_LETTER, s * 3, front * .18, .14, front * .82, .48, .017, SERIF, true, dark, 1.); litho_ink_bars(k, front * .60, .84, front * .88, .93, s);
    if (how == 1 || how == 3) litho_ink_rect(k, sx, 0, sx + spine, 1., how == 3 ? land : sky, 1.);
    const D3 back = how == 3 ? on(land, pale, dark) : type; const LithoWord t = OR(0, "THE LONG NIGHT"); const double z = least(spine * .55, .56 / most(litho_ink_long(k, t, 1., SANS), 1e-6)); k->turn = 90.; k->about[0] = c; k->about[1] = .38; litho_ink_text(k, t, c, .38 + z * .36, z, how % 2 ? SERIF : SANS, .5, 0., back, 1.); k->turn = 0.; litho_ink_disc(k, c, .88, least(spine * .24, .03), back, 1.);
}
static void ledger(Ink *k) {
    const D3 paper = INK(1, 0xeee6d0), c = INK(0, 0x22304e), red = HEX(b05048); sheet(k, paper); for (int i = 0; i < 30; i++) litho_ink_line(k, 0, .10 + i * .030, X, .10 + i * .030, .0012, HEX(7a9ab0), .8); static const double V[] = {.12, .66, .80, .94}; for (int i = 0; i < 4; i++) litho_ink_line(k, X * V[i], .06, X * V[i], 1, .0018, red, .8);
    litho_ink_text(k, OR(0, "ACCOUNTS"), X * .14, .075, .030, SERIF, 0., X * .5, c, 1.); for (int i = 0; i < 26; i++) { const double y = .10 + i * .030; litho_ink_hand(k, SAYS_LETTER, (size_t)i * 5, X * .14, y + .002, X * (.36 + .26 * NEXT_(k->d)), y + .026, .013, c, .95); for (int j = 0; j < 2; j++) { char t[12]; const unsigned whole = (unsigned)(NEXT_(k->d) * 240.), rest = (unsigned)(NEXT_(k->d) * 99.); snprintf(t, sizeof t, "%u.%02u", whole, rest); if (NEXT_(k->d) < .7) litho_ink_slant(k, W(t), X * V[j + 2] - .012, y + .024, .015, SERIF, 1., 0., .2, c, .95); } }
    grow_old(k, k->a->age);
}
static void receipt(Ink *k) {
    const D3 paper = HEX(f4f3ee), c = HEX(3a3a44); sheet(k, paper); const double s = X * .055; litho_ink_text(k, OR(0, "CORNER SHOP"), X / 2., s * 2.2, s * 1.5, SANS, .5, X * .86, c, 1.); static const char *const L[] = {"Bread", "Milk 1 l", "Eggs", "Soap", "Beans", "Candles", "Tea", "Matches"};
    for (int i = 0; i < 24; i++) { const double y = s * (5. + 1.9 * i); if (y > .80) break; char t[12]; const unsigned whole = 1 + (unsigned)(NEXT_(k->d) * 7.), rest = (unsigned)(NEXT_(k->d) * 99.); snprintf(t, sizeof t, "%u.%02u", whole, rest); litho_ink_text(k, W(L[(i + k->a->seed) % 8]), X * .08, y, s, SANS, 0., 0., c, .9); litho_ink_text(k, W(t), X * .92, y, s, SANS, 1., 0., c, .9); }
    litho_ink_line(k, X * .08, .825, X * .92, .825, .003, c, 1.); litho_ink_text(k, W("TOTAL"), X * .08, .87, s * 1.3, SANS, 0., 0., c, 1.); litho_ink_text(k, W("23.40"), X * .92, .87, s * 1.3, SANS, 1., 0., c, 1.); litho_ink_bars(k, X * .2, .89, X * .8, .985, k->a->seed);
}
static void ticket(Ink *k) { const D3 c = INK(0, 0x8a2a20), paper = INK(1, 0xeed9a4); sheet(k, paper); border(k, .06, .02, c); litho_ink_text(k, OR(0, "ADMIT ONE"), X / 2., .58, .26, SERIF, .5, X * .7, c, 1.); litho_ink_text(k, OR(1, "GRAND THEATRE"), X / 2., .28, .09, SANS, .5, X * .7, c, 1.); char t[10]; snprintf(t, sizeof t, "%06u", 1000 + k->a->seed * 7919 % 98999); litho_ink_text(k, W(t), X / 2., .84, .12, SANS, .5, 0., c, 1.); grow_old(k, k->a->age); }
static void wanted(Ink *k) {
    const D3 paper = INK(1, 0xdcc796), c = INK(0, 0x2a1a10); sheet(k, paper); border(k, .025, .008, c); litho_ink_text(k, OR(0, "WANTED"), X / 2., .19, .12, SERIF, .5, X * .82, c, 1.); litho_ink_text(k, W("DEAD OR ALIVE"), X / 2., .25, .034, SERIF, .5, X * .7, c, 1.);
    litho_ink_frame(k, X * .18, .28, X * .82, .70, .006, c, 1.); litho_ink_rect(k, X * .2, .292, X * .8, .688, litho_ink_mix(paper, c, .25), 1.); litho_sign_put(k, W("head"), X / 2., .50, .19, litho_ink_mix(c, paper, .1), true); name_in(k, OR(1, "ONE EYED TOM"), X / 2., .72, .80, X * .8, SERIF, 0., c, NULL); litho_ink_text(k, OR(2, "REWARD 5000"), X / 2., .90, .065, SERIF, .5, X * .8, c, 1.); litho_ink_text(k, W("Inquire at the office of the sheriff"), X / 2., .945, .020, SERIF, .5, X * .7, c, 1.);
    grow_old(k, .4 + .6 * k->a->age);
}
static void poster(Ink *k) {
    static const uint32_t M[] = {0xc83a22, 0x1f5a78, 0x2f6a44, 0xd8902a}; const D3 main_ = INK(0, ANY(M)), paper = INK(1, 0xf2e2bc), dark = HEX(1c1614); sheet(k, main_);
    litho_ink_star(k, X / 2., .52, 1.4, .10, 16, 6, paper, .30); litho_ink_disc(k, X / 2., .50, X * .38, paper, 1.); picture(k, SOME(2), "rocket", X / 2., .50, X * .30, dark, false); litho_ink_rect(k, 0, 0, X, .16, dark, 1.); name_in(k, OR(0, "GRAND FAIR"), X / 2., .02, .14, X * .9, SANS, 0., paper, NULL); litho_ink_rect(k, 0, .82, X, 1, paper, 1.); name_in(k, OR(1, "THIS SUNDAY AT NOON"), X / 2., .84, .98, X * .86, SANS, 0., main_, NULL); grow_old(k, k->a->age);
}
static void calendar(Ink *k) {
    const D3 c = INK(0, 0xb8281e), paper = HEX(f6f3ea), dark = HEX(202020); sheet(k, paper); litho_ink_rect(k, 0, 0, X, .24, c, 1.); litho_ink_text(k, OR(0, "OCTOBER"), X / 2., .16, .10, SANS, .5, X * .8, paper, 1.); const unsigned first = k->a->seed % 7;
    static const char *const D[] = {"M", "T", "W", "T", "F", "S", "S"}; for (int i = 0; i < 7; i++) litho_ink_text(k, W(D[i]), X * (.11 + .13 * i), .32, .04, SANS, .5, 0., i > 4 ? c : dark, 1.); for (unsigned i = 1; i <= 31; i++) { char t[4]; snprintf(t, sizeof t, "%u", i); const unsigned at = i + first - 1; litho_ink_text(k, W(t), X * (.11 + .13 * (at % 7)), .42 + .10 * (at / 7), .045, SANS, .5, 0., at % 7 > 4 ? c : dark, 1.); }
}
static void photo(Ink *k) {
    // A view or a face in greys that went brown.
    const D3 paper = HEX(ece4d2); const uint32_t s = k->a->seed; const bool face = SOME(0).n ? !memcmp(SOME(0).p, "face", least((double)SOME(0).n, 4.) >= 4. ? 4 : SOME(0).n) : s % 2; sheet(k, paper); const double b = .06;
    if (face) { litho_ink_rect(k, b, b, X - b, 1. - b, HEX(8a7a62), 1.); litho_ink_oval(k, X / 2., .45, X * .42, .40, HEX(b8a88a), .7); litho_sign_put(k, W("head"), X / 2., .54, least(X * .42, .40), HEX(000000), false); }
    else { litho_ink_fade(k, b, b, X - b, .60, HEX(c8bca2), HEX(ece2cc)); D2s l = {0}, q = {0}; PUSH(k->m, l, d2(b, 1. - b)); PUSH(k->m, q, d2(b, 1. - b)); for (int i = 0; i <= 40; i++) { const double x = b + (X - 2. * b) * i / 40.; PUSH(k->m, l, d2(x, .56 - .24 * cloud(x * 3., 1., s))); PUSH(k->m, q, d2(x, .74 - .14 * cloud(x * 4., 5., s))); } PUSH(k->m, l, d2(X - b, 1. - b)); PUSH(k->m, q, d2(X - b, 1. - b)); litho_ink_poly(k, l.p, l.n, HEX(7a6e5a), 1.); litho_ink_poly(k, q.p, q.n, HEX(3a3228), 1.); litho_sign_put(k, W("castle"), X * .66, .66, .10, HEX(2a241c), true); }
    for (size_t i = 0; i < k->px.n; i++) { LithoDot *p = &k->px.p[i]; const double g = litho_ink_light(d3((double)p->c[0], (double)p->c[1], (double)p->c[2])); p->c[0] = (float)(g * 1.08); p->c[1] = (float)(g * .90); p->c[2] = (float)(g * .66); }
    grow_old(k, k->a->age);
}
static void bank(Ink *k) {
    static const uint32_t M[] = {0x2f6a4a, 0x7a3a5a, 0x3a5a8a, 0x8a6a2a}; const D3 c = INK(0, ANY(M)), paper = litho_ink_mix(c, HEX(f2ecd8), .82), dark = litho_ink_dim(c, .45); sheet(k, paper);
    // Lines that no hand draws, run over one another.
    for (int w = 0; w < 2; w++) for (int i = 0; i < 12; i++) { D2s l = {0}; for (int j = 0; j <= 90; j++) { const double t = j / 90.; PUSH(k->m, l, d2(X * t, .5 + (.06 + i * .032) * sin(t * TAU64 * (w ? 3. : 2.) + i * .26 + w))); } litho_ink_path(k, l.p, l.n, .0045, false, c, .30); }
    border(k, .035, .014, c); const LithoWord n = OR(0, "50"); for (int i = 0; i < 4; i++) litho_ink_text(k, n, i % 2 ? X - .09 : .09, i / 2 ? .91 : .235, .13, SERIF, i % 2 ? 1. : 0., 0., dark, 1.);
    const double x = X * .68; litho_ink_oval(k, x, .5, .27, .36, dark, 1.); litho_ink_oval(k, x, .5, .255, .343, litho_ink_mix(paper, c, .25), 1.); litho_sign_put(k, W("head"), x, .56, .24, dark, true); litho_ink_text(k, OR(1, "CROWN BANK"), X * .32, .34, .075, SERIF, .5, X * .42, dark, 1.); litho_ink_text(k, n, X * .30, .66, .24, SERIF, .5, X * .3, dark, 1.); litho_ink_text(k, W("pays the bearer on demand"), X * .32, .77, .040, SERIF, .5, 0., dark, 1.); litho_ink_disc(k, X * .50, .52, .075, c, .7); litho_ink_star(k, X * .50, .52, .06, .025, 8, 0, paper, 1.);
    char t[12]; snprintf(t, sizeof t, "K %07u", 104729 + k->a->seed * 7919 % 8999999); litho_ink_text(k, W(t), X * .30, .90, .055, SANS, .5, 0., HEX(8a2018), 1.); grow_old(k, k->a->age * .8);
}
static void card(Ink *k) {
    const D3 paper = HEX(f8f5ec), red = HEX(b01c22), black = HEX(151515); sheet(k, paper); const LithoWord n = OR(0, "A"), suit = OR(1, "spades");
    if (n.n > 3) { litho_ink_round(k, .05, .05, X - .05, .95, .03, INK(0, 0x8a1f26), 1.); for (int j = 0; j < 17; j++) for (int i = 0; i < 11; i++) litho_ink_star(k, .09 + (X - .18) * i / 10., .09 + .82 * j / 16., .030, .010, 4, (i + j) % 2 * 45, paper, .9); litho_ink_frame(k, .075, .075, X - .075, .925, .008, paper, 1.); return; }
    const D3 c = suit.n && (suit.p[0] == 'h' || suit.p[0] == 'd') ? red : black; int many = 0; for (size_t i = 0; i < n.n; i++) many = n.p[i] >= '0' && n.p[i] <= '9' ? many * 10 + n.p[i] - '0' : 0;
    for (int i = 0; i < 2; i++) { k->turn = i * 180.; k->about[0] = X / 2.; k->about[1] = .5; litho_ink_text(k, n, .095, .135, .085, SERIF, .5, .13, c, 1.); litho_sign_put(k, suit, .095, .195, .042, c, true); } k->turn = 0.;
    if (many < 2 || many > 10) { if (n.p[0] == 'A') { litho_sign_put(k, suit, X / 2., .5, .17, c, true); return; } litho_ink_frame(k, .17, .10, X - .17, .90, .006, HEX(2a3a7a), 1.); for (int i = 0; i < 2; i++) { k->turn = i * 180.; litho_ink_rect(k, .176, .42, X - .176, .5, i ? HEX(c89a2a) : red, 1.); litho_sign_put(k, W("crown"), X / 2., .26, .10, c, false); } k->turn = 0.; litho_ink_disc(k, X / 2., .5, .12, HEX(c89a2a), 1.); litho_ink_text(k, n, X / 2., .555, .11, SERIF, .5, 0., HEX(1a1a3a), 1.); return; }
    static const int COLS[11][3] = {{0}, {0}, {0, 2, 0}, {0, 3, 0}, {2, 0, 2}, {2, 1, 2}, {3, 0, 3}, {3, 1, 3}, {3, 2, 3}, {4, 1, 4}, {4, 2, 4}};
    for (int q = 0; q < 3; q++) for (int i = 0; i < COLS[many][q]; i++) { const int m = COLS[many][q]; const double x = X * (.5 + (q - 1) * .21), y = m == 1 ? .5 : q == 1 && many > 7 ? .32 + .36 * i : .18 + .64 * i / (m - 1); litho_sign_put(k, suit, x, y, y > .52 ? -.068 : .068, c, true); }
}
static void board(Ink *k) { const D3 a = INK(0, 0x3a2214), b = INK(1, 0xd8b684); sheet(k, a); const double m = .05, s = (1. - 2. * m) / 8.; litho_ink_frame(k, m - .01, m - .01, X - m + .01, 1. - m + .01, .006, b, 1.); for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) if ((i + j) % 2 == 0) litho_ink_rect(k, X / 2. - .5 + m + i * s, m + j * s, X / 2. - .5 + m + (i + 1) * s, m + (j + 1) * s, b, 1.); }
static void dots(Ink *k) { const D3 a = INK(0, 0xf2efe6), b = INK(1, 0x17171a); sheet(k, a); const int n = SOME(0).n ? within_n((size_t)(SOME(0).p[0] - '0'), 1, 6) & 7 : 1; const double q = .26, r = .095, x = X / 2.; if (n % 2) litho_ink_disc(k, x, .5, r * (n == 1 ? 1.3 : 1.), n == 1 ? HEX(b01c22) : b, 1.); if (n > 1) { litho_ink_disc(k, x - q, .5 - q, r, b, 1.); litho_ink_disc(k, x + q, .5 + q, r, b, 1.); } if (n > 3) { litho_ink_disc(k, x + q, .5 - q, r, b, 1.); litho_ink_disc(k, x - q, .5 + q, r, b, 1.); } if (n == 6) { litho_ink_disc(k, x - q, .5, r, b, 1.); litho_ink_disc(k, x + q, .5, r, b, 1.); } }
static void block(Ink *k) { static const uint32_t M[] = {0xc83a2a, 0x2a6ab0, 0x2f8a4a, 0xe0a020}; const D3 c = INK(0, ANY(M)), wood = INK(1, 0xe0bf8a); sheet(k, wood); litho_ink_frame(k, .06, .06, X - .06, .94, .06, c, 1.); if (!litho_sign_put(k, SOME(0), X / 2., .5, .28, c, false)) name_in(k, OR(0, "A"), X / 2., .24, .76, X * .6, SERIF, 0., c, NULL); }
// ---- dials, keys and screens
static void clock_face(Ink *k) {
    const D3 paper = INK(1, 0xf2ead6), c = INK(0, 0x1a1714); const double x = X / 2.; sheet(k, paper); litho_ink_ring(k, x, .5, .47, .006, c, 1.); litho_ink_ring(k, x, .5, .435, .003, c, 1.); static const char *const R[] = {"XII", "I", "II", "III", "IIII", "V", "VI", "VII", "VIII", "IX", "X", "XI"}; const bool roman = !SOME(0).n || SOME(0).p[0] == 'r';
    for (int i = 0; i < 60; i++) { const double a = i * TAU64 / 60.; litho_ink_line(k, x + .437 * sin(a), .5 - .437 * cos(a), x + .463 * sin(a), .5 - .463 * cos(a), i % 5 ? .003 : .010, c, 1.); }
    for (int i = 0; i < 12; i++) { const double a = i * 30.; char t[4]; snprintf(t, sizeof t, "%d", i ? i : 12); const double s = roman ? .068 : .085; if (roman) { k->turn = a; k->about[0] = x; k->about[1] = .5; litho_ink_text(k, W(R[i]), x, .5 - .335, s, SERIF, .5, .13, c, 1.); k->turn = 0.; } else litho_ink_text(k, W(t), x + .355 * sin(a * PI64 / 180.), .5 - .355 * cos(a * PI64 / 180.) + s / 2., s, SANS, .5, 0., c, 1.); }
    litho_ink_text(k, OR(1, "Harlow"), x, .36, .030, SERIF, .5, .3, c, 1.); grow_old(k, k->a->age * .7);
}
static void compass(Ink *k) { const D3 paper = INK(1, 0xf0e6cc), c = INK(0, 0x1a1714); const double x = X / 2.; sheet(k, paper); litho_ink_ring(k, x, .5, .48, .006, c, 1.); litho_ink_star(k, x, .5, .24, .05, 4, 45, litho_ink_mix(c, paper, .5), 1.); litho_ink_star(k, x, .5, .29, .06, 4, 0, c, 1.); for (int i = 0; i < 72; i++) { const double a = i * TAU64 / 72.; litho_ink_line(k, x + .44 * sin(a), .5 - .44 * cos(a), x + .475 * sin(a), .5 - .475 * cos(a), i % 9 ? .003 : .009, c, 1.); } static const char *const N[] = {"N", "E", "S", "W"}; for (int i = 0; i < 4; i++) { const double a = i * PI64 / 2.; litho_ink_text(k, W(N[i]), x + .355 * sin(a), .5 - .355 * cos(a) + .035, .07, SERIF, .5, 0., HEX(a01c18), 1.); } }
static void gauge(Ink *k) { const D3 paper = INK(1, 0xf4f2ea), c = INK(0, 0x17181a); const double x = X / 2.; sheet(k, paper); litho_ink_ring(k, x, .5, .48, .01, c, 1.); for (int i = 0; i <= 50; i++) { const double a = (-135. + 270. * i / 50.) * PI64 / 180., r = i % 5 ? .42 : .38; litho_ink_line(k, x + r * sin(a), .5 - r * cos(a), x + .45 * sin(a), .5 - .45 * cos(a), i % 5 ? .005 : .012, i > 40 ? HEX(b81c18) : c, 1.); if (i % 10 == 0) { char t[5]; snprintf(t, sizeof t, "%d", i / 5); litho_ink_text(k, W(t), x + .30 * sin(a), .5 - .30 * cos(a) + .03, .06, SANS, .5, 0., c, 1.); } } litho_ink_text(k, OR(0, "bar"), x, .74, .06, SANS, .5, 0., c, 1.); const double a = -.6; litho_ink_line(k, x - .08 * sin(a), .5 + .08 * cos(a), x + .36 * sin(a), .5 - .36 * cos(a), .018, HEX(b81c18), 1.); litho_ink_disc(k, x, .5, .045, c, 1.); }
static void keys(Ink *k) {
    // One letter a key, as they stand on the board: rows of `words`, or the usual ones.
    const D3 c = INK(0, 0xe8e6e0); static const char *const R[] = {"1234567890-=", "QWERTYUIOP[]", "ASDFGHJKL;'", "ZXCVBNM,./"}; const size_t rows = k->a->words.n ? k->a->words.n : 4; const double h = 1. / (double)rows;
    for (size_t j = 0; j < rows; j++) { const LithoWord r = k->a->words.n ? SOME(j) : W(R[j]); const double w = X / (k->a->words.n ? (double)most((double)r.n, 1.) : 13.), x0 = k->a->words.n ? 0. : (double)j * w * .33; for (size_t i = 0; i < r.n; i++) litho_ink_text(k, (LithoWord){r.p + i, 1}, x0 + ((double)i + .5) * w, ((double)j + .5) * h + h * .16, h * .32, SANS, .5, w * .8, c, 1.); }
}
static void screen(Ink *k) {
    const D3 ground = INK(1, 0x12161c), c = INK(0, 0x4aa8d8), white = HEX(e6ecf0); sheet(k, ground); litho_ink_rect(k, 0, 0, X, .06, litho_ink_mix(ground, white, .08), 1.); litho_ink_text(k, OR(0, "untitled"), X / 2., .043, .025, SANS, .5, 0., white, .8);
    if (X > 1.) { litho_ink_rect(k, 0, .06, X * .20, 1, litho_ink_mix(ground, white, .05), 1.); for (int i = 0; i < 9; i++) litho_ink_round(k, .03, .11 + i * .06, .03 + X * (.08 + .06 * NEXT_(k->d)), .13 + i * .06, .006, white, .4); for (int i = 0; i < 24; i++) { double x = X * .23 + (i % 5) * .02; for (int j = 0; j < 5; j++) { const double w = .03 + .10 * NEXT_(k->d); if (x + w > X * .92) break; litho_ink_round(k, x, .11 + i * .034, x + w, .125 + i * .034, .004, j % 3 == 1 ? c : j % 4 == 2 ? HEX(d8a04a) : white, .75); x += w + .015; } } }
    else { for (int j = 0; j < 5; j++) for (int i = 0; i < 4; i++) { static const uint32_t A_[] = {0x4aa8d8, 0xe0604a, 0x5ab86a, 0xe8b83a, 0x9a6ad0}; litho_ink_round(k, X * (.08 + .22 * i), .12 + .13 * j, X * (.08 + .22 * i) + X * .17, .12 + .13 * j + X * .17, .02, litho_ink_hex(A_[(i * 3 + j * 2) % 5]), 1.); } litho_ink_round(k, X * .06, .86, X * .94, .96, .03, litho_ink_mix(ground, white, .2), 1.); }
}
static void globe(Ink *k) {
    const D3 sea = INK(1, 0x3a6a8a), land = INK(0, 0xb89a5a), line = HEX(20303a); const uint32_t s = k->a->seed;
    for (size_t j = 0; j < k->h; j++) for (size_t i = 0; i < k->w; i++) { const double a = TAU64 * (double)i / (double)k->w, b = PI64 * (double)j / (double)k->h, p[3] = {sin(b) * cos(a), sin(b) * sin(a), cos(b)}; double h = cloud(p[0] * 1.7 + 9., p[1] * 1.7 + p[2] * 1.1 + 9., s) * .5 + cloud(p[2] * 1.9 + 5., p[0] * 1.2 - p[1] * 1.3 + 7., s + 3) * .5; const double d = h - .50, ice = within((fabs(p[2]) - .90 + (cloud(p[0] * 4. + 9., p[1] * 4. + 9., s + 11) - .5) * .16) * 40., 0., 1.), shore = within(1. - fabs(d) * 70., 0., 1.); D3 c = d > 0. ? litho_ink_mix(land, HEX(7a8a4a), within(cloud(a * 3., b * 3., s + 7) * 2. - .6, 0., 1.)) : sea; c = litho_ink_mix(c, HEX(eae6da), ice); c = litho_ink_mix(c, line, shore * .7 * (1. - ice)); LithoDot *q = &k->px.p[j * k->w + i]; for (int z = 0; z < 3; z++) q->c[z] = (float)c.c[z]; q->c[3] = 1.f; }
    for (int i = 0; i < 24; i++) litho_ink_line(k, X * i / 24., 0, X * i / 24., 1, .0022, line, .45);
    for (int i = 1; i < 12; i++) litho_ink_line(k, 0, i / 12., X, i / 12., i == 6 ? .006 : .0022, line, .45);
    grow_old(k, k->a->age * .3);
}
static void plain(Ink *k) { if (k->a->inks.n != 1) sheet(k, INK(1, 0xf4efe2)); name_in(k, SOME(0), X / 2., SOME(1).n ? .14 : .18, SOME(1).n ? .62 : .82, X * .88, SANS, 0., INK(0, 0x1c1a18), NULL); if (SOME(1).n) litho_ink_text(k, SOME(1), X / 2., .84, .13, SANS, .5, X * .88, INK(0, 0x1c1a18), 1.); }
static void litho_sign_only(Ink *k) { if (k->a->inks.n > 1) sheet(k, k->a->inks.p[1]); if (!litho_sign_put(k, SOME(0), X / 2., .5, least(X, 1.) * .46, INK(0, 0x1c1a18), k->a->inks.n > 0)) name_in(k, SOME(0), X / 2., .1, .9, X * .92, SERIF, 0., INK(0, 0x1c1a18), NULL); }
/// What a blow leaves in glass: rays out of where it fell and pieces of rings between them, on nothing.
static void cracks(Ink *k) {
    enum { RAYS = 15, ALONG = 7 };
    const D3 c = INK(0, 0xd8dce0); const double x = X * (.3 + .4 * NEXT_(k->d)), y = .2 + .3 * NEXT_(k->d), far_ = 1.1 * hypot(X, 1.); double way[RAYS + 1], at[RAYS + 1][ALONG][2];
    for (int i = 0; i < RAYS; i++) way[i] = (i + .8 * NEXT_(k->d)) * TAU64 / (double)RAYS;
    for (int i = 0; i < RAYS; i++) {
        double a = way[i], px = x, py = y;
        for (int j = 0; j < ALONG; j++) {
            const double r = far_ * .035 * (exp2(j * .8) - (j ? .4 : 1.)); a += (NEXT_(k->d) - .5) * .16;
            const double qx = x + cos(a) * r, qy = y + sin(a) * r;
            if (j) litho_ink_line(k, px, py, qx, qy, .0062 / (1. + j * .45), c, .95);
            at[i][j][0] = px = qx; at[i][j][1] = py = qy;
        }
    }
    copy(at[RAYS], at[0], sizeof at[0]);
    for (int i = 0; i < RAYS; i++) for (int j = 1; j < ALONG; j++) if (NEXT_(k->d) < 1.05 - j * .17) litho_ink_line(k, at[i][j][0], at[i][j][1], at[i + 1][j][0], at[i + 1][j][1], .0036 / (1. + j * .3), c, .8);
    for (int i = 0; i < 9; i++) { const double a = NEXT_(k->d) * TAU64, r = far_ * .03 * NEXT_(k->d); litho_ink_disc(k, x + cos(a) * r, y + sin(a) * r, .004 + .006 * NEXT_(k->d), c, .5); }
}
static void coin(Ink *k) {
    // What stands out of it, and nothing else: whoever paints raises it.
    const D3 c = HEX(ffffff); const double x = X / 2.; litho_ink_ring(k, x, .5, .49, .045, c, 1.); for (int i = 0; i < 44; i++) { const double a = i * TAU64 / 44.; litho_ink_disc(k, x + .425 * cos(a), .5 + .425 * sin(a), .010, c, 1.); }
    if (k->a->seed % 2 == 0) { litho_sign_put(k, OR(2, "head"), x, .54, .25, c, true); litho_ink_arc(k, OR(1, "BY THE GRACE OF THE CROWN"), x, .5, .325, .050, SERIF, false, c, 1.); } else { litho_ink_text(k, OR(0, "5"), x, .62, .30, SERIF, .5, .5, c, 1.); litho_ink_arc(k, OR(1, "FREE CITY OF HARLOW"), x, .5, .325, .050, SERIF, false, c, 1.); litho_sign_put(k, W("crown"), x, .77, .07, c, true); }
}

static const struct { const char *name; void (*draw)(Ink *k); double wide; } ALL[] = {
    {"can", can, 2.3}, {"carton", carton, .7}, {"milk", milk, 1.4}, {"wine", wine, .8}, {"beer", beer, 1.1}, {"jar", jar, 1.1}, {"spice", spice, 1.}, {"soda", soda, 1.7}, {"water", water, 3.6}, {"crisps", crisps, .72}, {"bar", bar, 2.2}, {"sack", sack, .8}, {"medicine", medicine, 2.}, {"pills", pills, 2.6},
    {"poison", poison, .8}, {"soap", soap, 1.5}, {"matches", matches, 1.4}, {"paint", paint, 3.}, {"oil", oil, .8}, {"parts", parts, 1.8}, {"battery", battery, .9}, {"hazard", hazard, 6.}, {"rule", rule, 12.}, {"tag", tag, 1.6}, {"stencil", stencil, 1.6}, {"parcel", parcel, 1.4},
    {"page", page, .68}, {"pages", pages, 1.36}, {"letter", letter, .74}, {"envelope", envelope, 1.6}, {"news", news, .74}, {"map", map, 1.4}, {"blueprint", blueprint, 1.4}, {"music", music, .75}, {"book", book, 1.5}, {"cover", cover, .74}, {"jacket", jacket, 1.5}, {"ledger", ledger, .74}, {"receipt", receipt, .4}, {"ticket", ticket, 2.}, {"wanted", wanted, .72}, {"poster", poster, .68}, {"calendar", calendar, .8}, {"photo", photo, 1.4},
    {"bank", bank, 2.1}, {"card", card, .68}, {"board", board, 1.}, {"dots", dots, 1.}, {"block", block, 1.}, {"clock", clock_face, 1.}, {"compass", compass, 1.}, {"gauge", gauge, 1.}, {"keys", keys, 3.}, {"screen", screen, 1.6}, {"globe", globe, 2.}, {"plain", plain, 2.}, {"sign", litho_sign_only, 1.}, {"cracks", cracks, .5}, {"coin", coin, 1.}};
enum { DESIGNS = sizeof ALL / sizeof *ALL };
const char *litho_name(size_t i) { return i < DESIGNS ? ALL[i].name : NULL; }
static size_t which(LithoWord t) { size_t i = 0; while (i < DESIGNS && (strlen(ALL[i].name) != t.n || memcmp(ALL[i].name, t.p, t.n))) i++; return i; }
bool litho_is(LithoWord t) { return which(t) < DESIGNS; }

static LithoPic *room_for(Mem *m, size_t w, size_t h) { size_t cap = 0; LithoPic *p = mem_grow(m, NULL, &cap, 1, sizeof *p); *p = (LithoPic){.w = w, .h = h}; SIZED(m, p->px, w * h); return p; }
const LithoPic *litho_made(Mem *m, const LithoAsk *a, double dot) {
    const size_t is = which(a->kind); D2 size = a->size;
    if (is == DESIGNS) return NULL;
    if (!(size.c[0] > 1e-5) || !(size.c[1] > 1e-5) || !(size.c[0] < 1e3) || !(size.c[1] < 1e3)) size = d2(.1 * ALL[is].wide, .1);
    LithoAsk own = *a;
    own.size = size;
    // Two million dots at most, and no side of over 4096: what is wrapped round a can is three times as long as it is high.
    double high = sqrt(1500000. * size.c[1] / size.c[0]), wide = high * size.c[0] / size.c[1];
    if (wide > 4096.) { high *= 4096. / wide; wide = 4096.; }
    if (high > 2048.) { wide *= 2048. / high; high = 2048.; }
    if (dot > 0.) { const double k = most(1.5 * size.c[1] / dot, 24.) / high; if (k < 1.) { high *= k; wide *= k; } }
    LithoPic *top = room_for(m, upper_n((size_t)wide, 8), upper_n((size_t)high, 8));
    Mem mine;
    mem_open(&mine);
    Ink k = {.m = &mine, .a = &own, .w = top->w, .h = top->h, .wide = (double)top->w / (double)top->h, .px = top->px, .d = rolls_new(a->seed, 0x4007)};
    size_t cap = 0;
    k.acc = mem_grow(&mine, NULL, &cap, (k.w + 2) * k.h, sizeof *k.acc);
    memset(k.acc, 0, (k.w + 2) * k.h * sizeof *k.acc);
    memset(top->px.p, 0, top->px.n * sizeof *top->px.p);
    for (int i = 0; i < 2; i++) k.has[i] = a->fonts && !font_open(a->fonts[i].p, a->fonts[i].n, &k.fonts[i]);
    ALL[is].draw(&k);
    mem_close(&mine);
    // An ink made lighter by its age may have come to more than white.
    for (size_t i = 0; i < top->px.n; i++) for (int z = 0; z < 4; z++) top->px.p[i].c[z] = mostf(0.f, leastf(1.f, top->px.p[i].c[z]));
    // Bare paper has the colour of the ink beside it, so that no edge is dark where it is read between two dots.
    LithoPic *was = top;
    while (was->w > 8 && was->h > 8) {
        LithoPic *half = room_for(m, was->w / 2, was->h / 2);
        for (size_t j = 0; j < half->h; j++) for (size_t i = 0; i < half->w; i++) {
            float s[4] = {0};
            for (int q = 0; q < 4; q++) { const LithoDot *p = &was->px.p[(j * 2 + (size_t)(q >> 1)) * was->w + i * 2 + (size_t)(q & 1)]; for (int z = 0; z < 3; z++) s[z] += p->c[z] * p->c[3]; s[3] += p->c[3]; }
            LithoDot *o = &half->px.p[j * half->w + i];
            for (int z = 0; z < 3; z++) o->c[z] = s[3] > 0.f ? s[z] / s[3] : 0.f;
            o->c[3] = s[3] * .25f;
        }
        was->less = half;
        was = half;
    }
    return top;
}
LithoDot litho_at(const LithoPic *p, float u, float v, float foot) {
    if (!(u >= 0.f && u <= 1.f && v >= 0.f && v <= 1.f)) return (LithoDot){{0}};
    for (float dots = foot * (float)p->h; dots > 1.5f && p->less; dots *= .5f) p = p->less;
    const float x = withinf(u * (float)p->w - .5f, 0.f, (float)p->w - 1.f), y = withinf((1.f - v) * (float)p->h - .5f, 0.f, (float)p->h - 1.f);
    const size_t i = lower_n((size_t)x, p->w - 2), j = lower_n((size_t)y, p->h - 2); const float s = x - (float)i, t = y - (float)j;
    float o[4] = {0};
    for (int q = 0; q < 4; q++) { const LithoDot *d = &p->px.p[(j + (size_t)(q >> 1)) * p->w + i + (size_t)(q & 1)]; const float w = (q & 1 ? s : 1.f - s) * (q >> 1 ? t : 1.f - t); for (int z = 0; z < 3; z++) o[z] += d->c[z] * d->c[3] * w; o[3] += d->c[3] * w; }
    for (int z = 0; z < 3 && o[3] > 1e-6f; z++) o[z] /= o[3];
    return (LithoDot){{o[0], o[1], o[2], o[3]}};
}
LithoDot litho_mean(const LithoPic *p) {
    double s[4] = {0};
    while (p->less) p = p->less;
    for (size_t i = 0; i < p->px.n; i++) { for (int z = 0; z < 3; z++) s[z] += (double)(p->px.p[i].c[z] * p->px.p[i].c[3]); s[3] += (double)p->px.p[i].c[3]; }
    const double by = most(s[3], 1e-9);
    return (LithoDot){{(float)(s[0] / by), (float)(s[1] / by), (float)(s[2] / by), (float)(s[3] / (double)p->px.n)}};
}

// ---- one call's
/// `is`: drawn, under its own lock, so that another is drawn beside it.
typedef struct { const char *said; int fine; const LithoPic *is; pthread_mutex_t lock; Mem mem; bool tried; } Litho1;
LIST(Litho1 *, Litho1s);
struct Lithos { Mem *m; LithoFont fonts[2]; pthread_mutex_t lock; Litho1s all; };
Lithos *litho_open(Mem *m, const LithoFont *serif, const LithoFont *sans) {
    size_t cap = 0; Lithos *p = mem_grow(m, NULL, &cap, 1, sizeof *p);
    *p = (Lithos){.m = m, .fonts = {*serif, *sans}};
    if (pthread_mutex_init(&p->lock, NULL)) give_up("no lock to be had");
    return p;
}
void litho_close(Lithos *p) { for (size_t i = 0; i < p->all.n; i++) { pthread_mutex_destroy(&p->all.p[i]->lock); mem_close(&p->all.p[i]->mem); } pthread_mutex_destroy(&p->lock); }
const LithoPic *litho_find(Lithos *p, const LithoAsk *a, const char *said, double dot) {
    const int fine = dot > 0. ? (int)floor(log2(within(dot, 1e-6, 1.)) * 2.) : -99; Litho1 *one = NULL;
    pthread_mutex_lock(&p->lock);
    for (size_t i = 0; i < p->all.n && !one; i++) if (p->all.p[i]->fine == fine && !strcmp(p->all.p[i]->said, said)) one = p->all.p[i];
    if (!one) {
        size_t cap = 0; char *own; one = mem_grow(p->m, NULL, &cap, 1, sizeof *one);
        cap = 0; own = mem_grow(p->m, NULL, &cap, strlen(said) + 1, 1); copy(own, said, strlen(said) + 1);
        *one = (Litho1){.said = own, .fine = fine};
        mem_open(&one->mem);
        if (pthread_mutex_init(&one->lock, NULL)) give_up("no lock to be had");
        PUSH(p->m, p->all, one);
    }
    pthread_mutex_unlock(&p->lock);
    pthread_mutex_lock(&one->lock);
    if (!one->tried) { LithoAsk b = *a; b.fonts = p->fonts; one->is = litho_made(&one->mem, &b, dot > 0. ? exp2(fine * .5) : 0.); one->tried = true; }
    pthread_mutex_unlock(&one->lock);
    return one->is;
}
