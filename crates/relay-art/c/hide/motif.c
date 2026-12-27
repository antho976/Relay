// src/hide/motifs.rs in C.
#include "hide/hide.h"
#include "hide/in.h"

const char *const hide_FLAT[HIDE_FLAT] = {"sun", "moon", "star", "eye", "skull", "serpent", "blades", "spiral", "wings", "flames", "tree", "cross"};
const char *const hide_BANDS[HIDE_BANDS] = {"rings", "band", "zigzag", "wave", "thorns", "knot", "runes"};
const char *const hide_FACES[HIDE_FACES] = {"half", "eyes", "stripes", "tears", "hand", "brow", "bone"};
static const double PI = 3.14159265358979323846, TAU = 6.28318530717958647693;

// ---- outlines. Each of these has a `Mem *m` where it is used; `t` goes from 0 to 1.
static D2 d2(double x, double y) { return (D2){{x, y}}; }
static D2 at(D2 c, double r, double turn) { return d2(c.c[0] + r * cos(turn), c.c[1] + r * sin(turn)); }
static const D2 NONE = {{0., 0.}};
/// A curve through what is said at 0 to 1.
#define CURVE(many, ...) ({ D2s c_ = {0}; for (int i_ = 0; i_ <= (many); i_++) { double t = (double)i_ / (double)(many); (void)t; PUSH(m, c_, (__VA_ARGS__)); } c_; })
#define POLY(...) ({ const D2 of_[] = {__VA_ARGS__}; D2s l_ = {0}; for (size_t i_ = 0; i_ < sizeof of_ / sizeof *of_; i_++) PUSH(m, l_, of_[i_]); l_; })
#define P(x, y) {{x, y}}
/// A line as wide to each side as is said at 0 to 1 along it.
#define STROKE(line, ...) ({ D2s p_ = line; Reals w_ = {0}; for (size_t i_ = 0; i_ < p_.n; i_++) { double t = (double)i_ / (double)(p_.n - 1); (void)t; PUSH(m, w_, (__VA_ARGS__)); } stroke(m, p_, w_); })
#define ADD(...) PUSH(m, *v, (__VA_ARGS__))

static D2 beside(D2s p, Reals w, size_t i, double s) {
    D2 a = AT(p, i ? i - 1 : 0), b = AT(p, i + 1 < p.n ? i + 1 : p.n - 1), o = AT(p, i);
    double l = most(hypot(b.c[0] - a.c[0], b.c[1] - a.c[1]), 1e-12), k = most(AT(w, i), 1e-4) * s;
    return d2(o.c[0] - (b.c[1] - a.c[1]) / l * k, o.c[1] + (b.c[0] - a.c[0]) / l * k);
}
static D2s stroke(Mem *m, D2s p, Reals w) {
    D2s out = {0};
    SIZED(m, out, p.n * 2);
    for (size_t i = 0; i < p.n; i++) { AT(out, i) = beside(p, w, i, -1.); AT(out, p.n * 2 - 1 - i) = beside(p, w, i, 1.); }
    return out;
}
static D2s disc(Mem *m, D2 c, double r) {
    D2s out = {0};
    for (int k = 0; k < 48; k++) PUSH(m, out, at(c, r, (double)k / 48. * TAU));
    return out;
}
static D2s hole(D2s l) {
    for (size_t i = 0; i < l.n / 2; i++) { D2 p = AT(l, i); AT(l, i) = AT(l, l.n - 1 - i); AT(l, l.n - 1 - i) = p; }
    return l;
}
/// The way round that is ink, whichever way it was written.
static D2s ccw(D2s l) { return loop_area2(l) < 0. ? hole(l) : l; }
/// From a point to another in a bow, `out` of its length to the left of the way.
static D2s bow(Mem *m, D2 a, D2 b, double out) {
    double x = b.c[0] - a.c[0], y = b.c[1] - a.c[1];
    D2s l = {0};
    for (int i = 0; i <= 28; i++) {
        double t = (double)i / 28., k = 4. * t * (1. - t) * out;
        PUSH(m, l, d2(a.c[0] + x * t - y * k, a.c[1] + y * t + x * k));
    }
    return l;
}
/// Thick by its root, to a point.
static D2s blade(Mem *m, D2 a, D2 b, double out, double wide) { return STROKE(bow(m, a, b, out), wide * pow(1. - t, 0.75) * least(0.25 + 3. * t, 1.)); }
static void mirrored(Mem *m, HideLoops *v) {
    for (size_t i = 0, n = v->n; i < n; i++) {
        D2s l = {0};
        for (size_t k = AT(*v, i).n; k--;) { D2 p = AT(AT(*v, i), k); PUSH(m, l, d2(-p.c[0], p.c[1])); }
        ADD(l);
    }
}
void hide_bounds(HideLoops l, D2 b[2]) {
    b[0] = d2(DBL_MAX, DBL_MAX);
    b[1] = d2(-DBL_MAX, -DBL_MAX);
    for (size_t i = 0; i < l.n; i++) for (size_t k = 0; k < AT(l, i).n; k++) for (int x = 0; x < 2; x++) {
        double p = AT(AT(l, i), k).c[x];
        b[0].c[x] = least(b[0].c[x], p);
        b[1].c[x] = most(b[1].c[x], p);
    }
}
/// About its middle, its longer side 1.
HideLoops hide_whole(Mem *m, HideLoops l) {
    D2 b[2];
    hide_bounds(l, b);
    double k = 1. / most(most(b[1].c[0] - b[0].c[0], b[1].c[1] - b[0].c[1]), 1e-12), x = (b[0].c[0] + b[1].c[0]) / 2., y = (b[0].c[1] + b[1].c[1]) / 2.;
    HideLoops out = {0};
    for (size_t i = 0; i < l.n; i++) {
        D2s to = {0};
        for (size_t q = 0; q < AT(l, i).n; q++) { D2 p = AT(AT(l, i), q); PUSH(m, to, d2((p.c[0] - x) * k, (p.c[1] - y) * k)); }
        PUSH(m, out, to);
    }
    return out;
}
/// Shapes that lie over each other made one outline. Holes are cut last, each out of all that is under it.
static HideLoops clean(Mem *m, const HidePen *pen, HideLoops l) {
    HideLoops out = {0};
    if (!pen->regions(pen->of, m, l, &out)) out.n = 0;
    return out;
}

// ---- drawings that lie in one place
static void sun(Mem *m, HideLoops *v) {
    ADD(disc(m, NONE, 0.215));
    ADD(hole(disc(m, NONE, 0.180)));
    // A spiral in its middle.
    ADD(STROKE(CURVE(90, at(NONE, 0.015 + 0.125 * t, t * 2.4 * TAU)), 0.013 * (0.5 + 0.5 * t)));
    for (int k = 0; k < 16; k++) {
        double a = (double)k / 16. * TAU + PI / 2.;
        if (k % 2 == 0) ADD(STROKE(POLY(at(NONE, 0.245, a), at(NONE, 0.37, a), at(NONE, 0.5, a)), 0.036 * (1. - t)));
        else ADD(STROKE(CURVE(30, ({ D2 p = at(NONE, 0.245 + 0.195 * t, a); double s = 0.022 * sin(t * TAU); d2(p.c[0] - sin(a) * s, p.c[1] + cos(a) * s); })), 0.022 * (1. - t)));
    }
}
static void moon(Mem *m, HideLoops *v) {
    // Its horns, its shade in dots, and three stars.
    ADD(disc(m, NONE, 0.48));
    ADD(hole(disc(m, d2(0.205, 0.05), 0.385)));
    for (int k = 0; k < 22; k++) { double a = PI * 0.62 + 0.95 * PI * (double)k / 21.; ADD(hole(disc(m, at(NONE, 0.415, a), 0.004 + 0.007 * sin(PI * (double)k / 21.)))); }
    static const double stars[3][3] = {{0.20, 0.12, 0.085}, {0.34, -0.08, 0.055}, {0.12, -0.12, 0.040}};
    for (int i = 0; i < 3; i++) for (int k = 0; k < 4; k++) {
        double a = (double)k * PI / 2., r = stars[i][2];
        D2 c = d2(stars[i][0], stars[i][1]);
        ADD(POLY(at(c, r * 0.18, a - PI / 4.), at(c, r, a), at(c, r * 0.18, a + PI / 4.), c));
    }
}
static void star(Mem *m, HideLoops *v) {
    // Eight points, each half black.
    for (int k = 0; k < 8; k++) {
        double a = (double)k / 8. * TAU + PI / 2., r = k % 2 == 0 ? 0.5 : 0.30;
        ADD(POLY(NONE, at(NONE, r, a), at(NONE, 0.12, a + PI / 8.)));
        ADD(STROKE(POLY(at(NONE, r, a), at(NONE, 0.12, a - PI / 8.)), 0.006));
    }
    ADD(disc(m, NONE, 0.405));
    ADD(hole(disc(m, NONE, 0.392)));
}
static D2s lid(Mem *m, double s) { return CURVE(40, d2(-0.42 + 0.84 * t, s * 0.21 * pow(sin(PI * t), 0.85))); }
static void eye(Mem *m, HideLoops *v) {
    ADD(STROKE(lid(m, 1.), 0.010 + 0.016 * sin(PI * t)));
    ADD(STROKE(lid(m, -1.), 0.007 + 0.008 * sin(PI * t)));
    ADD(disc(m, NONE, 0.165)); ADD(hole(disc(m, NONE, 0.147)));
    ADD(disc(m, NONE, 0.075)); ADD(hole(disc(m, d2(0.030, 0.032), 0.021)));
    for (int k = 0; k < 22; k++) { double a = (double)k / 22. * TAU; ADD(STROKE(POLY(at(NONE, 0.145, a), at(NONE, k % 2 == 0 ? 0.092 : 0.115, a)), 0.006 * (1. - 0.7 * t))); }
    for (int k = 0; k < 9; k++) {
        double u = 0.12 + 0.76 * (double)k / 8., a = PI / 2. - (u - 0.5) * 1.5;
        D2 p = d2(-0.42 + 0.84 * u, 0.21 * pow(sin(PI * u), 0.85));
        ADD(blade(m, d2(p.c[0], p.c[1] + 0.02), at(p, 0.13 + 0.05 * sin(PI * u), a), u < 0.5 ? -0.08 : 0.08, 0.013));
    }
    // A long tail from its corner and a drop under it.
    ADD(blade(m, d2(0.40, 0.), d2(0.50, -0.08), -0.2, 0.014));
    ADD(blade(m, d2(-0.06, -0.21), d2(-0.10, -0.40), 0.12, 0.018));
    ADD(STROKE(CURVE(50, at(d2(0.12 + 0.05, -0.29), 0.075 * (1. - 0.75 * t), PI * 0.6 - t * 1.6 * TAU)), 0.012 * (1. - 0.4 * t)));
}
static bool skull(Mem *m, const HidePen *pen, HideLoops *v) {
    static const char bone[] = "M0 50 C28 50 38 32 37 12 C36.6 2 33 -5 30 -11 C27 -16 25 -17 24 -22 L22 -33 L21 -43 C15 -49 6 -50 0 -50 C-6 -50 -15 -49 -21 -43 L-22 -33 L-24 -22 C-25 -17 -27 -16 -30 -11 C-33 -5 -36.6 2 -37 12 C-38 32 -28 50 0 50 Z";
    HideLoops drawn = {0};
    const char *why;
    if (!pen->svg(pen->of, m, bone, &drawn, &why) || !drawn.n) return false;
    D2s own = {0}, inner = {0};
    for (size_t i = 0; i < AT(drawn, 0).n; i++) { D2 p = AT(AT(drawn, 0), i); PUSH(m, own, d2(p.c[0] / 100., -p.c[1] / 100.)); }
    // Only its outline and its shade, as a needle has it.
    own = ccw(own);
    ADD(own);
    for (size_t i = 0; i < own.n; i++) { D2 p = AT(own, i); PUSH(m, inner, d2(p.c[0] * 0.945, (p.c[1] - 0.01) * 0.955 + 0.01)); }
    ADD(hole(inner));
    for (double s = -1.; s < 2.; s += 2.) {
        ADD(ccw(CURVE(40, ({
            double y = sin(t * TAU), x = cos(t * TAU), r = 1. - 0.10 * cos(2. * t * TAU) + 0.12 * sin(t * TAU * 3. + 0.8 * s) * 0.4;
            d2(s * 0.160 + x * 0.098 * r, 0.035 + y * 0.092 * r - 0.03 * x * s * 0.6); }))));
        ADD(ccw(POLY(P(0.006 * s, -0.10), P(0.045 * s, -0.175), P(0.020 * s, -0.182), P(0.006 * s, -0.150))));
        // The hollow of the cheek and of the temple.
        ADD(blade(m, d2(0.325 * s, -0.03), d2(0.16 * s, -0.215), 0.22 * s, 0.028));
        ADD(blade(m, d2(0.335 * s, 0.20), d2(0.27 * s, 0.03), 0.20 * s, 0.022));
        ADD(blade(m, d2(0.215 * s, -0.24), d2(0.185 * s, -0.42), 0.10 * s, 0.016));
    }
    // Teeth.
    ADD(STROKE(CURVE(24, d2(-0.165 + 0.33 * t, -0.317 - 0.016 * sin(PI * t))), 0.004 + 0.005 * sin(PI * t)));
    for (int k = 0; k < 9; k++) {
        double x = -0.148 + 0.037 * (double)k, far = 1. - dsq(x / 0.2);
        ADD(STROKE(POLY(P(x, -0.262 - 0.01 * far), P(x * 0.98, -0.325), P(x * 0.94, -0.385 - 0.012 * far)), 0.0065 * (0.35 + sin(PI * t))));
    }
    ADD(STROKE(CURVE(20, d2(-0.02 + 0.03 * sin(t * 9.) * 0.5 + 0.05 * t, 0.47 - 0.20 * t)), 0.006 * (1. - t)));
    return true;
}
static D2 snake(double t) { return d2(0.20 * (1. - 0.35 * t) * sin(t * 3.0 * PI + 0.5), 0.40 - 0.88 * t); }
static double thick(double t) { return 0.046 * least(0.55 + 1.8 * t, 1.) * pow(1. - t, 0.55) + 0.002; }
static void serpent(Mem *m, HideLoops *v) {
    // Down in three bends, its scales left out of its back.
    D2s line = CURVE(160, snake(t));
    ADD(STROKE(line, thick(t)));
    ADD(hole(STROKE(line, most(thick(t) - 0.010, 0.0005))));
    for (int k = 4; k < 58; k++) {
        double u = (double)k / 62.;
        D2 p = snake(u), q = snake(u + 0.004);
        double l = hypot(q.c[0] - p.c[0], q.c[1] - p.c[1]), x = (q.c[0] - p.c[0]) / l, y = (q.c[1] - p.c[1]) / l, w = thick(u) - 0.004;
#define E(s, a) d2(p.c[0] - y * w * (s) + x * (a), p.c[1] + x * w * (s) + y * (a))
        ADD(STROKE(POLY(E(-1., 0.), E(-0.4, 0.012), E(0.15, 0.)), 0.0032));
        ADD(STROKE(POLY(E(1., 0.), E(0.6, 0.010), E(0.15, 0.)), 0.0060));
#undef E
    }
    // Its head, eye and tongue.
    D2 h = snake(0.);
#define H(x, y) d2(h.c[0] + (x), h.c[1] + (y))
    ADD(POLY(H(-0.030, -0.03), H(0.042, -0.02), H(0.080, 0.02), H(0.050, 0.080), H(0.004, 0.115), H(-0.030, 0.085), H(-0.052, 0.03)));
    ADD(hole(disc(m, H(-0.018, 0.045), 0.0085)));
    ADD(hole(disc(m, H(0.036, 0.045), 0.0085)));
    ADD(STROKE(bow(m, H(0.004, 0.11), H(-0.010, 0.160), 0.1), 0.004));
    ADD(blade(m, H(-0.010, 0.158), H(-0.050, 0.190), 0.2, 0.005));
    ADD(blade(m, H(-0.010, 0.158), H(0.020, 0.200), -0.2, 0.005));
#undef H
}
static void blades(Mem *m, HideLoops *v) {
    // Curved points out of one stem, as Polynesia's cousins have them.
    static const double of[9][6] = {
        {0.012, 0.02, 0.115, 0.50, -0.24, 0.045}, {0.012, 0.0, 0.34, 0.34, -0.30, 0.050}, {0.06, 0.05, 0.42, 0.10, 0.30, 0.046},
        {0.012, -0.02, 0.115, -0.50, 0.24, 0.045}, {0.012, 0.0, 0.30, -0.33, 0.30, 0.046}, {0.05, -0.05, 0.36, -0.10, -0.26, 0.036},
        {0.17, 0.24, 0.21, 0.44, 0.16, 0.020}, {0.16, -0.22, 0.20, -0.42, -0.16, 0.018}, {0., 0.16, 0., 0.40, 0., 0.018}};
    for (int i = 0; i < 9; i++) ADD(blade(m, d2(of[i][0], of[i][1]), d2(of[i][2], of[i][3]), of[i][4], of[i][5]));
    mirrored(m, v);
    ADD(POLY(P(0., -0.13), P(0.05, 0.), P(0., 0.13), P(-0.05, 0.)));
}
static void spiral(Mem *m, HideLoops *v) {
    for (int k = 0; k < 3; k++) {
        double a = (double)k / 3. * TAU + PI / 2.;
        D2 c = at(NONE, 0.294, a);
        ADD(STROKE(CURVE(110, at(c, 0.022 + 0.240 * t, a + PI - 2.15 * TAU * (1. - t))), 0.015 + 0.016 * t));
        ADD(blade(m, at(NONE, 0.025, a + 0.6), at(NONE, 0.375, a + 1.05), -0.25, 0.027));
    }
}
static D2 arm(double t) { return d2(0.030 + 0.40 * t, 0.10 + 0.21 * sin(t * 2.1) * (1. - 0.25 * t)); }
static void wings(Mem *m, HideLoops *v) {
    // Three rows of feathers off one arm.
    ADD(STROKE(CURVE(40, arm(t)), 0.020 * (1. - 0.65 * t)));
    static const struct { int n; double long_, wide; } rows[3] = {{13, 0.40, 0.0170}, {12, 0.235, 0.0135}, {11, 0.115, 0.0105}};
    for (int row = 0; row < 3; row++) for (int k = 0; k < rows[row].n; k++) {
        double u = ((double)k + 0.35 * (double)row) / (double)(rows[row].n - 1), wide = rows[row].wide;
        if (u > 1.) continue;
        D2 p = arm(u);
        double a = -PI / 2. + 0.06 + 1.20 * pow(u, 1.25), l = rows[row].long_ * (0.50 + 0.62 * most(sin(u * 2.4), 0.));
        D2s line = bow(m, p, at(p, l, a), 0.07);
        ADD(STROKE(line, wide * least(t * 9., 1.) * sqrt(1. - dsq(dsq(t)))));
        // Its quill.
        ADD(hole(STROKE(line, t >= 0.24 && t < 0.86 ? 0.0023 : 0.0001)));
    }
    mirrored(m, v);
}
static double tongue(double t) { return 0.070 * pow(1. - t, 0.8) * (0.8 + 0.5 * sin(t * PI)); }
static void flames(Mem *m, HideLoops *v) {
    // Tongues of three heights off one foot.
    static const double of[7][2] = {{0.42, 0.16}, {0.70, -0.14}, {0.55, 0.18}, {1.0, -0.13}, {0.62, 0.16}, {0.80, -0.15}, {0.46, 0.17}};
    for (int k = 0; k < 7; k++) {
        double x = -0.36 + 0.12 * (double)k, h = of[k][0], b = of[k][1];
        D2s line = CURVE(40, d2(x + b * 0.55 * sin(t * PI * 1.5) * (0.3 + 0.7 * t), -0.5 + h * t));
        ADD(STROKE(line, tongue(t)));
        line.n = 30;
        ADD(hole(STROKE(line, most(tongue(t * 0.75) - 0.017, 0.0002) * sqrt(1. - t))));
    }
}
static void limb(Mem *m, HideLoops *v, D2 a, double way, double l, double w, int deep, double lean) {
    D2 b = at(a, l, way);
    ADD(STROKE(bow(m, a, b, lean), w * (1. - 0.38 * t)));
    if (!deep) { ADD(disc(m, b, w * 1.9)); return; }
    limb(m, v, b, way + 0.44, l * 0.76, w * 0.62, deep - 1, 0.08);
    limb(m, v, b, way + -0.40, l * 0.80, w * 0.62, deep - 1, -0.08);
}
static void tree(Mem *m, HideLoops *v) {
    // Limbs above, roots below, one in the other's likeness, in a ring.
    limb(m, v, d2(0., -0.10), PI / 2., 0.17, 0.026, 5, 0.);
    limb(m, v, NONE, -PI / 2., 0.15, 0.022, 4, 0.);
    ADD(disc(m, NONE, 0.5)); ADD(hole(disc(m, NONE, 0.482)));
}
static D2 turned_by(D2 p, double k) {
    double s = sin(k * PI / 2.), c = cos(k * PI / 2.);
    return d2(p.c[0] * c - p.c[1] * s, p.c[0] * s + p.c[1] * c + 0.12);
}
static void cross_(Mem *m, HideLoops *v) {
    for (int i = 0; i < 4; i++) {
        double l = i == 3 ? 0.5 : 0.32, k = (double)i;
#define TURN(x, y) turned_by(d2(x, y), k)
        ADD(POLY(TURN(0.02, -0.030), TURN(l * 0.8, -0.055), TURN(l, -0.10), TURN(l * 0.97, 0.), TURN(l, 0.10), TURN(l * 0.8, 0.055), TURN(0.02, 0.030)));
        ADD(hole(STROKE(POLY(TURN(0.09, 0.), TURN(l * 0.86, 0.)), 0.010 * (1. - 0.6 * t))));
#undef TURN
    }
    D2 c = d2(0., 0.12);
    ADD(disc(m, c, 0.205)); ADD(hole(disc(m, c, 0.172)));
    ADD(disc(m, c, 0.062)); ADD(hole(disc(m, c, 0.036))); ADD(disc(m, c, 0.018));
}
bool hide_flat(Mem *m, const HidePen *pen, const char *name, HideArt *out) {
    static void (*const how[HIDE_FLAT])(Mem *, HideLoops *) = {sun, moon, star, eye, NULL, serpent, blades, spiral, wings, flames, tree, cross_};
    HideLoops v = {0};
    int i = 0;
    while (i < HIDE_FLAT && strcmp(hide_FLAT[i], name)) i++;
    if (i == HIDE_FLAT) return false;
    if (how[i]) how[i](m, &v); else if (!skull(m, pen, &v)) return false;
    *out = (HideArt){hide_whole(m, clean(m, pen, v)), 0.};
    return true;
}

// ---- one after another round a limb, each 1 tall and `every` wide, from 0
static void rim(Mem *m, HideLoops *v, double y, double w, double l) { ADD(STROKE(POLY(P(-0.1, y), P(l * 0.5, y), P(l + 0.1, y)), w)); }
static double wavy(double t) { return 0.14 * sin(t * TAU); }
bool hide_band(Mem *m, const HidePen *pen, const char *name, HideArt *out) {
    HideLoops all = {0}, *v = &all;
    double every;
    if (!strcmp(name, "rings")) {
        every = 1.;
        rim(m, v, 0.32, 0.18, 1.); rim(m, v, -0.08, 0.055, 1.); rim(m, v, -0.30, 0.03, 1.);
    } else if (!strcmp(name, "band")) {
        every = 1.1;
        // Two rows of curved points that pass each other.
        for (int i = -1; i < 2; i++) {
            double x = (double)i * 1.1;
            ADD(blade(m, d2(x + 0.05, -0.34), d2(x + 1.25, 0.36), 0.24, 0.13));
            ADD(blade(m, d2(x + 1.05, 0.34), d2(x - 0.15, -0.36), 0.24, 0.13));
            ADD(POLY(P(x + 0.55, -0.12), P(x + 0.62, 0.), P(x + 0.55, 0.12), P(x + 0.48, 0.)));
        }
        rim(m, v, 0.46, 0.035, 1.1); rim(m, v, -0.46, 0.035, 1.1);
    } else if (!strcmp(name, "zigzag")) {
        every = 0.5;
        for (int i = -1; i < 2; i++) {
            double x = (double)i * 0.5;
            ADD(POLY(P(x, -0.30), P(x + 0.5, -0.30), P(x + 0.25, 0.20)));
            ADD(STROKE(POLY(P(x - 0.02, 0.32), P(x + 0.249, 0.32)), 0.02));
            ADD(STROKE(POLY(P(x, -0.07), P(x + 0.25, 0.36), P(x + 0.5, -0.07)), 0.028));
        }
        rim(m, v, 0.45, 0.05, 0.5); rim(m, v, -0.44, 0.06, 0.5);
    } else if (!strcmp(name, "wave")) {
        every = 1.;
        for (int i = -1; i < 2; i++) {
            double x = (double)i;
            ADD(STROKE(CURVE(60, at(d2(x + 0.62, 0.04), 0.05 + 0.31 * t, PI * 1.10 - 1.35 * TAU * (1. - t))), 0.02 + 0.06 * t));
            ADD(blade(m, d2(x + 0.28, 0.02), d2(x - 0.40, -0.36), 0.22, 0.085));
        }
        rim(m, v, -0.45, 0.05, 1.);
    } else if (!strcmp(name, "thorns")) {
        double l = every = 1.6;
        for (int i = -1; i < 2; i++) {
            double x = (double)i * l;
            ADD(STROKE(CURVE(60, d2(x + l * t, wavy(t))), 0.075));
            for (int k = 0; k < 4; k++) {
                double u = 0.125 + 0.25 * (double)k, s = k % 2 == 0 ? 1. : -1.;
                D2 p = d2(x + l * u, wavy(u));
                ADD(blade(m, d2(p.c[0] - 0.10, p.c[1]), d2(p.c[0] + 0.12, p.c[1] + 0.40 * s), -0.22 * s, 0.11));
            }
        }
    } else if (!strcmp(name, "knot")) {
        // Two strands over and under each other: the one below is left out beside the one above.
        double l = every = 1.3;
        for (int i = -1; i < 2; i++) for (int k = 0; k < 2; k++) {
            // Over at one crossing, under at the next.
            double x = (double)i * l, s = k ? -1. : 1., from = k ? 0.5 : 0., a = from + 0.25 + 0.092 - 0.5, b = from + 0.25 - 0.092 + 0.5;
            D2s o = CURVE(30, ({ double u = a + (b - a) * t; d2(x + l * u, s * 0.34 * cos(u * TAU)); }));
            ADD(STROKE(o, 0.135));
            ADD(hole(STROKE(o, t >= 0.02 && t < 0.98 ? 0.070 : 0.0001)));
        }
        rim(m, v, 0.555, 0.03, l); rim(m, v, -0.555, 0.03, l);
    } else return false;
    // What lies past its ends is the next one's.
    HideArt a = {clean(m, pen, all), every};
    double high = 0.;
    for (size_t i = 0; i < a.loops.n; i++) for (size_t k = 0; k < AT(a.loops, i).n; k++) high = most(high, fabs(AT(AT(a.loops, i), k).c[1]));
    high = high * 2.;
    for (size_t i = 0; i < a.loops.n; i++) for (size_t k = 0; k < AT(a.loops, i).n; k++) { D2 *p = &AT(AT(a.loops, i), k); *p = d2(p->c[0] / high, p->c[1] / high); }
    a.every /= high;
    *out = a;
    return true;
}
/// Letters round a limb, with a space before they come again.
bool hide_written(Mem *m, const HidePen *pen, const char *words, const char *font, HideArt *out, const char **why) {
    HideLoops l = {0};
    if (!pen->text(pen->of, m, words, font, &l, why)) return false;
    D2 b[2];
    hide_bounds(l, b);
    double x = b[0].c[0], y = (b[0].c[1] + b[1].c[1]) / 2.;
    HideLoops to = {0};
    for (size_t i = 0; i < l.n; i++) {
        D2s one = {0};
        for (size_t k = 0; k < AT(l, i).n; k++) { D2 p = AT(AT(l, i), k); PUSH(m, one, d2(p.c[0] - x + 0.2, p.c[1] - y)); }
        PUSH(m, to, one);
    }
    *out = (HideArt){to, b[1].c[0] - x + 0.45};
    return true;
}

// ---- paint for a face by its features, in the head's centimetres: across from the middle, up from the eyes; it goes round the head
/// A line through points, thickest in its middle.
static D2s line_of(Mem *m, D2s p, double w) {
    D2s l = {0};
    for (int k = 0; k <= 40; k++) {
        double x = (double)k / 40. * (double)(p.n - 1);
        size_t i = place(x) < p.n - 2 ? place(x) : p.n - 2;
        double s = x - (double)i;
        D2 a = AT(p, i), b = AT(p, i + 1);
        PUSH(m, l, d2(a.c[0] + (b.c[0] - a.c[0]) * s, a.c[1] + (b.c[1] - a.c[1]) * s));
    }
    return STROKE(l, w * (0.75 + 0.5 * sin(t * PI)));
}
/// The width of a finger's print, `w` in its middle.
static double print(double t, double w) { double x = 2. * t - 1., q = x * x; return w * sqrt(most(1. - q * (q * q), 0.05)); }
bool hide_painted(Mem *m, const HidePen *pen, const char *name, const HideFace *f, HideLoops *out) {
    V3 e = hide_cm(f, f->eye), mouth = hide_cm(f, f->mouth[0]);
    double ex = (double)e.c[0], ez = (double)e.c[2], mz = (double)mouth.c[2] - ez, mw = (double)mouth.c[0], chin = (double)hide_cm(f, f->chin).c[2] - ez;
    HideLoops all = {0}, *v = &all;
    if (!strcmp(name, "half")) {
        // All of its left side, from the hair to under the jaw.
        D2s l = CURVE(70, ({ double a = PI / 2. - PI * t, s = sin(a), c = cos(a); d2(13.0 * pow(c, 0.72), s > 0. ? 8.4 * pow(s, 0.75) : (chin - 1.8) * pow(-s, 0.62)); }));
        PUSH(m, l, d2(0.12, mz - 1.)); PUSH(m, l, d2(0.0, mz)); PUSH(m, l, d2(0.12, mz + 2.)); PUSH(m, l, d2(-0.10, 1.)); PUSH(m, l, d2(0.1, 4.));
        ADD(ccw(l));
    } else if (!strcmp(name, "eyes")) {
        ADD(POLY(P(-30., -1.7), P(-ex, -2.1), P(-1., -1.25), P(1., -1.3), P(ex, -2.2), P(30., -1.8), P(30., 1.7), P(ex, 2.0), P(0., 1.6), P(-ex, 2.05), P(-30., 1.75)));
    } else if (!strcmp(name, "stripes")) {
        for (double s = -1.; s < 2.; s += 2.) for (int i = 0; i < 3; i++) {
            double k = (double)i, y = -2.3 - 1.35 * k;
            ADD(ccw(line_of(m, POLY(P(s * (1.9 + 0.25 * k), y), P(s * 4.5, y - 0.15), P(s * (8.2 - 0.5 * k), y + 0.75)), 0.42)));
        }
    } else if (!strcmp(name, "tears")) {
        static const double of[3][3] = {{-0.9, 6.5, 0.30}, {0.1, 9.5, 0.42}, {1.0, 5.0, 0.26}};
        for (double s = -1.; s < 2.; s += 2.) {
            ADD(ccw(CURVE(40, d2(s * ex + 2.05 * cos(t * TAU), 0.1 + 1.45 * sin(t * TAU)))));
            for (int i = 0; i < 3; i++) { double x = of[i][0], l = of[i][1], w = of[i][2]; ADD(STROKE(CURVE(30, d2(s * (ex + x) + 0.10 * sin(t * 9. + x), -0.8 - l * t)), w * (1.05 - 0.55 * t))); }
        }
    } else if (!strcmp(name, "hand")) {
        // Four fingers and a palm across the mouth and cheek.
        D2 c = d2(3.4, mz - 0.4);
        ADD(CURVE(40, d2(c.c[0] + 3.0 * cos(t * TAU), c.c[1] + 2.8 * sin(t * TAU))));
        static const double of[4][2] = {{1.95, 7.6}, {1.62, 8.3}, {1.30, 7.8}, {0.98, 6.6}}, joint[3][3] = {{0.05, 0.36, 0.72}, {0.42, 0.66, 0.70}, {0.72, 1., 0.66}}, thumb[2][2] = {{2.6, 4.6}, {5.0, 6.6}};
        for (int k = 0; k < 4; k++) {
            double a = of[k][0], l = of[k][1];
            D2 b = at(c, 2.6, a + 0.08 * ((double)k - 1.5));
            for (int i = 0; i < 3; i++) { double from = joint[i][0], to = joint[i][1]; ADD(STROKE(CURVE(16, at(b, (from + (to - from) * t) * l * 0.82, a)), print(t, joint[i][2]))); }
        }
        for (int i = 0; i < 2; i++) { double from = thumb[i][0], to = thumb[i][1]; ADD(STROKE(CURVE(16, at(c, from + (to - from) * t, 2.9)), print(t, 0.74))); }
    } else if (!strcmp(name, "brow")) {
        for (int k = 0; k < 5; k++) { double x = ((double)k - 2.) * 1.5; ADD(disc(m, d2(x, 5.0 - 0.10 * x * x), 0.42 - 0.05 * fabs((double)k - 2.))); }
        ADD(STROKE(POLY(P(0., 4.1), P(0., 1.), P(0., mz + 2.6)), 0.35 * (1. - 0.5 * t)));
    } else if (!strcmp(name, "bone")) {
        // The skull under it: sockets, nose, hollow cheeks, teeth over the lips.
        for (double s = -1.; s < 2.; s += 2.) {
            ADD(ccw(CURVE(48, d2(s * (ex + 0.1) + (2.45 + 0.25 * cos(t * TAU * 2.)) * cos(t * TAU), 0.1 + 2.05 * sin(t * TAU) + 0.18 * sin(t * TAU * 3. + s)))));
            ADD(ccw(POLY(P(0.12 * s, mz + 3.9), P(1.35 * s, mz + 2.1), P(0.75 * s, mz + 1.75), P(0.12 * s, mz + 2.4))));
            ADD(ccw(POLY(P((mw + 1.0) * s, mz + 0.9), P(4.8 * s, mz + 2.4), P(8.2 * s, mz + 4.0), P(7.0 * s, mz + 0.6), P(5.2 * s, mz - 1.4), P((mw + 1.5) * s, mz - 0.6))));
        }
        ADD(STROKE(CURVE(30, d2((mw + 2.4) * (2. * t - 1.), mz + 0.35 * dsq(2. * t - 1.))), 0.10 + 0.05 * sin(t * PI)));
        for (int k = 0; k < 11; k++) {
            double x = ((double)k - 5.) * 0.72, l = 1.25 - 0.06 * fabs((double)k - 5.);
            ADD(STROKE(POLY(P(x, mz + l), P(x, mz), P(x, mz - l)), 0.085 * (0.5 + sin(t * PI))));
        }
    } else return false;
    *out = clean(m, pen, all);
    return true;
}
