// Kitchens: a run of units with one worktop. The C of src/world/room/cook.rs.
#include "room/pieces.h"
#define STEP 0.60
/// What a kitchen of a style has when nothing is said.
RTexts cook_usual_run(Mem *m, Text style) {
    static const char *const OLD[] = {"base", "stove", "stove", "sink"}, *const WORN[] = {"sink", "base", "stove", "tall"}, *const NEW[] = {"fridge", "drawers", "sink", "base", "stove", "tall"};
    bool old = IS(style, "medieval"), worn = IS(style, "worn"); const char *const *of = old ? OLD : worn ? WORN : NEW; RTexts o = {0};
    for (size_t i = 0; i < (old || worn ? 4 : 6); i++) PUSH(m, o, recipe_words(of[i]));
    return o;
}
D3 cook_size(RTexts units, Text style) { return d3((double)units.n * STEP, 0.62, IS(style, "medieval") ? 2.10 : 2.15); }
static const char *main_of(Text style) { return IS(style, "modern") ? "Lacquer" : IS(style, "worn") ? "Painted" : IS(style, "scifi") ? "Panel" : "Wood"; }
static double pot_1(const void *of_, double t) { (void)of_; return 0.012 - 0.004 * t; }
static double pot_2(const void *of_, double none0) { (void)of_; (void)none0; return 0.0046; }
/// A cauldron that hangs by its bail, its foot at `z`.
void cook_pot(Shop *s, double x, double y, double z) {
    ON(s, xf_move(d3(x, y, z))) {
        joiner_turned(s, "Iron", ALL_OF(d2(0.030, 0.), d2(0.085, 0.010), d2(0.120, 0.045), d2(0.130, 0.085), d2(0.122, 0.130), d2(0.108, 0.160), d2(0.106, 0.170), d2(0.122, 0.182), d2(0.121, 0.188), d2(0.104, 0.182), d2(0.098, 0.165), d2(0.112, 0.130), d2(0.118, 0.10), d2(0., 0.095)), 40);
        for (size_t k = 0; k < 3; k++) {
            double a = TAU64 * (double)k / 3. + 0.5;
            joiner_taper(s, "Iron", ALL3(d3(0.085 * cos(a), 0.085 * sin(a), 0.016), d3(0.098 * cos(a), 0.098 * sin(a), -0.01), d3(0.102 * cos(a), 0.102 * sin(a), -0.035)), (Curve){pot_1, NULL}, 10);
        }
        size_t n = 16;
        D3s l1 = {0};
        for (size_t i2 = 0; i2 <= n; i2++) { double a = PI64 * (double)i2 / (double)n; PUSH(s->w.m, l1, d3(0.126 * cos(a), 0., 0.150 + 0.115 * sin(a))); }
        joiner_taper(s, "Iron", l1, (Curve){pot_2, NULL}, 10);
        for (double sx = -1.; sx < 2.; sx += 2.) {
            D3s l3 = {0};
            for (size_t i4 = 0; i4 < 14; i4++) { double a = TAU64 * (double)i4 / 14.; PUSH(s->w.m, l3, d3(sx * 0.126, 0.012 * cos(a), 0.152 + 0.012 * sin(a))); }
            joiner_hoop(s, "Iron", l3, 0.0036, 8);
        }
        // What is cooking in it.
        joiner_turned(s, "Broth", ALL_OF(d2(0.112, 0.140), d2(0.112, 0.142), d2(0.08, 0.1435), d2(0., 0.144)), 32);
    }
}
static D3s hearth_q(double hx, double y0_, double z2, Shop *s) { return OWN3(s->w.m, d3(-hx, y0_, z2), d3(hx, y0_, z2), d3(hx, 0.31, z2), d3(-hx, 0.31, z2)); }
static double hearth_1(const void *of_, double none0) { (void)of_; (void)none0; return 0.009; }
static double hearth_2(const void *of_, double none0) { (void)of_; (void)none0; return 0.008; }
struct hearth_3 { double r; double d; };
static double hearth_3(const void *of, double t) { const struct hearth_3 *o = of; return o->r * (1. + 0.10 * sin(t * 11. + o->d)); }
static D3 hearth_go(double t, double q, double bx, double by, double z, double h) {
    double sway = (0.012 + 0.050 * t) * sqrt(t) * sin(t * 5.4 + q);
    return d3(bx * (1. - 0.42 * t) + sway, by + 0.5 * sway * cos(q * 3.), z + 0.060 + h * t);
}
struct hearth_wide { double r; };
static double hearth_wide(const void *of, double t) {
    const struct hearth_wide *o = of;
    return o->r * most((0.50 + 2.4 * t) * pow(1. - t, 1.25) * 1.25 * pow(least(t / 0.10, 1.), 0.6), 0.012);
}
static double hearth_4(const void *of_, double none0) { (void)of_; (void)none0; return 0.0085; }
static void hearth(Shop *s, double w) {
    // A raised hearth of stone with its fire, a pot on a crane, under a hood of plaster on oak.
    double x = w / 2.;
    Cut c = CUT(0.012, 0.008, 0.006, 0, 0.25);
    size_t rows = 3;
    double deck = 0.46;
    for (size_t r = 0; r < rows; r++) {
        double z0 = deck * (double)r / (double)rows, z1 = deck * (double)(r + 1) / (double)rows;
        size_t n = upper_n(many_of(round(w / 0.34)), 2);
        Reals cuts = OWN1(s->w.m, -x);
        for (size_t i = 1; i < n; i++) PUSH(s->w.m, cuts, -x + w * ((double)i + (r % 2 == 1 ? 0.32 : -0.05) + FROM(s->w.d, -0.08, 0.08)) / (double)n);
        PUSH(s->w.m, cuts, x);
        for (size_t i1 = 0; i1 + 1 < cuts.n; i1++) {
            double j = FROM(s->w.d, -0.008, 0.008);
            joiner_block(s, "Rock", d3(cuts.p[i1] + 0.003, -0.34 + j, z0 + 0.003), d3(cuts.p[i1 + 1] - 0.003, 0.31, z1 - 0.003), c);
        }
    }
    joiner_board(s, "Mortar", d3(-x + 0.012, -0.32, 0.), d3(x - 0.012, 0.30, deck - 0.012));
    joiner_block(s, "Rock", d3(-x - 0.03, -0.38, deck), d3(x + 0.03, 0.31, deck + 0.06), c);
    // Its back and cheeks, black with soot.
    double z = deck + 0.06;
    joiner_block(s, "Soot", d3(-x, 0.235, z), d3(x, 0.31, 1.52), c);
    for (double sx = -1.; sx < 2.; sx += 2.) {
        double a = z;
        while (a < 1.42) {
            double b = least(a + FROM(s->w.d, 0.16, 0.24), 1.42);
            double p = sx < 0. ? -x : x - 0.13, q = sx < 0. ? -x + 0.13 : x;
            double out = FROM(s->w.d, -0.006, 0.006);
            joiner_block(s, "Rock", d3(p, -0.29 + out, a + 0.003), d3(q, 0.235, b - 0.003), c);
            a = b;
        }
    }
    joiner_block(s, "Wood", d3(-x - 0.05, -0.36, 1.42), d3(x + 0.05, -0.20, 1.58), CUT(0.012, 0.006, 0., 0, 0.5));
    joiner_shell(s, "Plaster", (D3Rows){(D3s[]){hearth_q(x - 0.005, -0.265, 1.50, s), hearth_q(x - 0.005, -0.265, 1.60, s), hearth_q(x * 0.82, -0.16, 1.85, s), hearth_q(x * 0.66, -0.06, 2.12, s), hearth_q(x * 0.58, -0.02, 2.40, s)}, 5, 0});
    // Logs on two irons, embers under them.
    for (double sx = -1.; sx < 2.; sx += 2.) {
        double u = sx * w * 0.17;
        joiner_taper(s, "Iron", curve_spline(s->w.m, ALL3(d3(u, 0.15, z + 0.07), d3(u, -0.02, z + 0.075), d3(u, -0.13, z + 0.07), d3(u, -0.155, z + 0.14), d3(u, -0.15, z + 0.23)), false, 6), (Curve){hearth_1, NULL}, 10);
        ON(s, xf_move(d3(u, -0.15, z + 0.225))) {
            joiner_turned(s, "Iron", ALL_OF(d2(0.009, 0.), d2(0.020, 0.010), d2(0.022, 0.022), d2(0.014, 0.036), d2(0., 0.042)), 16);
        }
        joiner_taper(s, "Iron", ALL3(d3(u - 0.05, -0.15, z), d3(u, -0.14, z + 0.075), d3(u + 0.05, -0.15, z)), (Curve){hearth_2, NULL}, 8);
    }
    const struct { D3 f0; D3 f1; double f2; } of3[] = {{d3(-w * 0.27, 0.05, z + 0.115), d3(w * 0.26, 0.02, z + 0.125), 0.044}, {d3(-w * 0.25, -0.055, z + 0.112), d3(w * 0.28, -0.05, z + 0.108), 0.037}, {d3(-w * 0.20, -0.02, z + 0.185), d3(w * 0.22, 0.03, z + 0.195), 0.038}};
    for (size_t i2 = 0; i2 < COUNT(of3); i2++) {
        D3 a = of3[i2].f0, b = of3[i2].f1;
        double r = of3[i2].f2;
        double d = FROM(s->w.d, 0., 3.);
        D3s l4 = {0};
        for (size_t i5 = 0; i5 <= 14; i5++) {
            double t = (double)i5 / 14.;
            D3 val6;
            for (size_t k7 = 0; k7 < 3; k7++) val6.c[k7] = a.c[k7] + (b.c[k7] - a.c[k7]) * t + (k7 == 2 ? 0.006 * sin(t * 7. + d) : 0.);
            PUSH(s->w.m, l4, val6);
        }
        joiner_taper(s, "Charred", l4, (Curve){hearth_3, &(struct hearth_3){r, d}}, 14);
    }
    for (size_t i8 = 0; i8 < 46; i8++) {
        double u = FROM(s->w.d, -0.24, 0.24) * w / 1.2, v = FROM(s->w.d, -0.12, 0.14);
        double r = FROM(s->w.d, 0.010, 0.026);
        double up = z + r * 0.5 + 0.03 * (1. - square(fabs(u) / (0.24 * w / 1.2))) * NEXT(s->w.d);
        bool hot = NEXT(s->w.d) < 0.55;
        joiner_block(s, hot ? "Ember" : "Charred", d3(u - r, v - r * 0.8, up - r * 0.6), d3(u + r, v + r * 0.8, up + r * 0.6), CUT(r * 0.35, r * 0.3, 0., 0, 0.4));
    }
    joiner_shines(s, d3(0., -0.02, z + 0.24), 70., true);
    // Tongues of fire that wander as they rise, tall in the middle.
    uint8_t many_ = 30 >> lower_n(s->w.level, 3);
    for (uint8_t k = 0; k < many_; k++) {
        double u = ((double)k / (double)(many_ - 1) - 0.5) * 2. + FROM(s->w.d, -0.05, 0.05);
        double h = FROM(s->w.d, 0.13, 0.40) * (1. - 0.62 * u * u), r = FROM(s->w.d, 0.012, 0.026) * (1. - 0.3 * fabs(u));
        double bx = u * 0.23 * w / 1.2, by = FROM(s->w.d, -0.085, 0.075), q = FROM(s->w.d, 0., TAU64);
        struct hearth_wide wide_is = {r};
        Curve wide_ = {hearth_wide, &wide_is};
        D3s line = {0};
        for (size_t i9 = 0; i9 <= 16; i9++) PUSH(s->w.m, line, hearth_go((double)i9 / 16., q, bx, by, z, h));
        joiner_taper(s, "Fire", line, wide_, 10);
    }
    // A crane with a pot on its hook.
    double u = -x + 0.16;
    joiner_bar(s, "Iron", ALL3(d3(u, 0.20, z + 0.02), d3(u, 0.20, 1.1), d3(u, 0.20, 1.36)), 0.012, 12);
    joiner_limb(s, "Iron", ALL3(d3(u, 0.20, 1.30), d3(u + w * 0.22, 0.10, 1.30), d3(u + w * 0.40, 0.015, 1.30)), ALL_OF(d2(0.012, 0.028), d2(0.012, 0.028), d2(0.012, 0.028)), 0.3, d3(0., 0., 1.));
    joiner_taper(s, "Iron", curve_spline(s->w.m, ALL3(d3(u, 0.20, 0.98), d3(u + w * 0.13, 0.145, 1.10), d3(u + w * 0.25, 0.085, 1.285)), false, 6), (Curve){hearth_4, NULL}, 8);
    double px = u + w * 0.38, py = 0.02;
    joiner_chain(s, "Iron", d3(px, py, 1.295), d3(px, py, 1.10), 0.0036, 0.036);
    cook_pot(s, px, py, 0.84);
    // Ash that has fallen out in front.
    size_t n = 14;
    D2s o = {0};
    for (size_t i10 = 0; i10 < n; i10++) {
        double a = TAU64 * (double)i10 / (double)n;
        double r = FROM(s->w.d, 0.75, 1.1);
        PUSH(s->w.m, o, d2(w * 0.30 * cos(a) * r, 0.02 + 0.19 * sin(a) * r));
    }
    joiner_plate(s, "Ash", o, z - 0.004, z + 0.012, 0.010, 0.);
}
static double tap_1(const void *of_, double none0) { (void)of_; (void)none0; return 0.0105; }
static void tap(Shop *s, const RRoomPiece *p, double top) {
    double y = 0.215;
    if (IS(p->style, "worn")) {
        // Two taps on a plate of enamel over it, crossed heads and a green stain.
        ON(s, xf_at(d3(0., 0.292, top + 0.17), d3(90., 0., 0.))) joiner_plate(s, "Enamel", joiner_rr(s->w.m, 0.56, 0.34, 0.02, 4), -0.018, 0., 0.003, 0.);
        for (double sx = -1.; sx < 2.; sx += 2.) {
            double x = sx * 0.09;
            ON(s, xf_at(d3(x, 0.292, top + 0.19), d3(90., 0., 0.))) {
                joiner_turned(s, "Brass", ALL_OF(d2(0.026, 0.), d2(0.027, 0.003), d2(0.018, 0.008), d2(0.011, 0.010), d2(0.011, 0.07)), 24);
            }
            joiner_taper(s, "Brass", curve_spline(s->w.m, ALL3(d3(x, 0.228, top + 0.19), d3(x, 0.17, top + 0.192), d3(x, 0.135, top + 0.175), d3(x, 0.130, top + 0.135)), false, 8), (Curve){tap_1, NULL}, 14);
            ON(s, xf_move(d3(x, 0.195, top + 0.20))) {
                joiner_turned(s, "Brass", ALL_OF(d2(0.013, 0.), d2(0.013, 0.016), d2(0.007, 0.020), d2(0.006, 0.036), d2(0.010, 0.040), d2(0.010, 0.048), d2(0., 0.050)), 18);
                const double of2[] = {0., PI64 / 2.};
                for (size_t i1 = 0; i1 < COUNT(of2); i1++) {
                    double a = of2[i1];
                    double c = cos(a + 0.35 * sx), q = sin(a + 0.35 * sx);
                    joiner_bar(s, "Brass", ALL3(d3(-0.026 * c, -0.026 * q, 0.044), d3(0., 0., 0.044), d3(0.026 * c, 0.026 * q, 0.044)), 0.0048, 10);
                }
            }
        }
    } else {
        const char *m_ = IS(p->style, "scifi") ? "Dark" : "Brass";
        ON(s, xf_move(d3(0., y, top))) {
            joiner_turned(s, m_, ALL_OF(d2(0.027, 0.), d2(0.027, 0.004), d2(0.021, 0.008), d2(0.0165, 0.012), d2(0.0165, 0.075), d2(0.014, 0.080)), 26);
        }
        D3s l = OWN3(s->w.m, d3(0., y, top + 0.07), d3(0., y, top + 0.20));
        for (size_t i3 = 0; i3 <= 12; i3++) {
            double a = PI64 * (double)i3 / 12.;
            PUSH(s->w.m, l, d3(0., y - 0.085 + 0.085 * cos(a), top + 0.27 + 0.085 * sin(a)));
        }
        PUSH(s->w.m, l, d3(0., y - 0.17, top + 0.225));
        joiner_bar(s, m_, l, 0.0115, 18);
        ON(s, xf_move(d3(0., y - 0.17, top + 0.205))) joiner_turned(s, m_, ALL_OF(d2(0.0125, 0.), d2(0.0135, 0.002), d2(0.0135, 0.022), d2(0.012, 0.024)), 20);
        joiner_bar(s, m_, ALL3(d3(0.012, y, top + 0.052), d3(0.035, y, top + 0.055), d3(0.082, y - 0.006, top + 0.075)), 0.0048, 12);
    }
}
static double fridge_1(const void *of_, double t) { (void)of_; return 0.0095 + 0.004 * sin(PI64 * t); }
/// What was left in it, on a shelf from x0 to x1 at `z` with `up` of room: tins, bottles, jars, cartons and a dish of something. Draws from a cup
/// of its own, so that the kitchen round it is the same whether there is food in it or not.
static void left_overs(Shop *s, Rolls *d, const RRoomPiece *p, double x0, double x1, double y, double z, double up) {
    if (s->w.level > 1) return;
    bool sci = IS(p->style, "scifi"), rot = p->age > 0.55; const char *tin = IS(p->style, "worn") ? "Tin" : "Steel";
    for (double x = x0 + 0.045; x < x1 - 0.045; ) {
        double roll = NEXT(*d), r = FROM(*d, 0.030, 0.040), deep = FROM(*d, -0.05, 0.10); size_t which = rolls_below(d, sci ? 3 : 5);
        if (roll > p->fill) { x += 0.075; continue; }
        double wide = which == 4 ? 0.105 : which == 3 ? 0.042 : r;
        if (x + wide > x1) break;
        x += wide - 0.03;
        ON(s, xf_at(d3(x, y + (which == 4 ? 0. : deep), z + 0.0004), d3(0., 0., 40. * (roll - 0.3)))) {
            if (which == 0) {
                double h = least(0.105, up * 0.8);
                joiner_turned(s, tin, ALL_OF(d2(r - 0.001, 0.), d2(r, 0.002), d2(r, h * 0.33), d2(r - 0.0012, h * 0.36), d2(r, h * 0.39), d2(r, h * 0.62), d2(r - 0.0012, h * 0.65), d2(r, h * 0.68), d2(r, h - 0.002), d2(r - 0.002, h), d2(r - 0.004, h - 0.003)), 26);
            } else if (which == 1 && up > 0.16) {
                double k = least(up / 0.31, 1.);
                joiner_turned(s, "Bottle", ALL_OF(d2(0.030, 0.), d2(0.034, 0.004), d2(0.034, 0.165 * k), d2(0.030, 0.19 * k), d2(0.014, 0.225 * k), d2(0.013, 0.27 * k)), 24);
                joiner_turned(s, tin, ALL_OF(d2(0.0145, 0.258 * k), d2(0.0150, 0.260 * k), d2(0.0150, 0.274 * k), d2(0.0135, 0.277 * k)), 18);
            } else if (which <= 2) {
                double h = least(0.12, up * 0.7);
                joiner_turned(s, sci ? "Liquid" : rot ? "Rot" : "Broth", ALL_OF(d2(r - 0.004, 0.003), d2(r - 0.0035, h * 0.60), d2(r - 0.009, h * 0.62)), 24);
                joiner_turned(s, "Glass", ALL_OF(d2(r - 0.002, 0.), d2(r, 0.003), d2(r, h * 0.80), d2(r - 0.006, h * 0.90), d2(r - 0.006, h)), 26);
                joiner_turned(s, tin, ALL_OF(d2(r - 0.004, h * 0.90), d2(r - 0.003, h * 0.905), d2(r - 0.003, h * 1.02), d2(r - 0.005, h * 1.03)), 22);
            } else if (which == 3) {
                double h = least(0.20, up * 0.72);
                joiner_soft_box(s, "Print", d3(-0.036, -0.036, -0.0012), d3(0.036, 0.036, h), 0.002, 0.001);
                joiner_board(s, "Print", d3(-0.036, -0.004, h - 0.001), d3(0.036, 0.004, h + 0.024));
            } else {
                trinket_pot(s, "Ceramic", d3(0., 0., 0.), ALL_OF(d2(0.055, 0.), d2(0.058, 0.004), d2(0.075, 0.012), d2(0.10, 0.026), d2(0.104, 0.030)), 0.005, 30);
                if (rot) joiner_turned(s, "Rot", ALL_OF(d2(0.080, 0.016), d2(0.078, 0.034), d2(0.066, 0.050), d2(0.048, 0.058), d2(0.030, 0.056), d2(0.012, 0.064)), 26);
                else trinket_loaf(s, d3(0., 0., 0.0055), 0.075, 0.036, 20.);
            }
        }
        x += wide + 0.042;
    }
}
/// The hollow behind the doors: a lining, shelves of glass or wire, a drawer at the bottom of the cold half, a lamp that no longer burns.
static void fridge_in(Shop *s, const RRoomPiece *p, Rolls *d, double x, double y0, double y1, double z0, double z1, bool ice) {
    bool sci = IS(p->style, "scifi"), worn = IS(p->style, "worn");
    double t = 0.004;
    joiner_board(s, "Liner", d3(-x, y1 - t, z0), d3(x, y1, z1));
    for (double e = -1.; e < 2.; e += 2.) joiner_board(s, "Liner", d3(e < 0. ? -x : x - t, y0, z0), d3(e < 0. ? -x + t : x, y1 - t, z1));
    joiner_board(s, "Liner", d3(-x + t, y0, z0), d3(x - t, y1 - t, z0 + t));
    joiner_board(s, "Liner", d3(-x + t, y0, z1 - t), d3(x - t, y1 - t, z1));
    double low = z0 + t, ym = (y0 + y1) / 2.;
    if (!ice) {
        // The drawer for what is green.
        double q = low + 0.17;
        joiner_board(s, "Liner", d3(-x + 0.012, y0 + 0.035, low + 0.004), d3(x - 0.012, y0 + 0.047, q));
        joiner_soft_box(s, sci ? "Steel" : "Dark", d3(-0.07, y0 + 0.022, q - 0.045), d3(0.07, y0 + 0.036, q - 0.030), 0.003, 0.002);
        low = q + 0.012;
        joiner_soft_box(s, "Frosted", d3(-0.05, ym - 0.05, z1 - 0.030), d3(0.05, ym + 0.05, z1 - t), 0.004, 0.002);
    }
    size_t n = upper_n(many_of(round((z1 - low) / (ice ? 0.26 : 0.29))), 1);
    double step = (z1 - low - 0.02) / (double)n;
    for (size_t i = 0; i < n; i++) {
        double z = low + step * (double)i;
        if (i > 0 || !ice) {
            if (worn || ice) {
                // Wire: a rail in front and behind and what lies across them.
                for (double e = 0.; e < 2.; e += 1.) { double y = e > 0. ? y1 - 0.03 : y0 + 0.045; joiner_bar(s, "Steel", ALL3(d3(-x + t, y, z), d3(0., y, z), d3(x - t, y, z)), 0.0032, 8); }
                size_t c = s->w.level > 0 ? 7 : 15;
                for (size_t j = 0; j < c; j++) { double u = (-x + 0.03) + (2. * x - 0.06) * (double)j / (double)(c - 1); joiner_bar(s, "Steel", ALL3(d3(u, y0 + 0.045, z + 0.0045), d3(u, ym, z + 0.0045), d3(u, y1 - 0.03, z + 0.0045)), 0.0017, 6); }
            } else {
                joiner_board(s, "Frosted", d3(-x + t + 0.002, y0 + 0.045, z), d3(x - t - 0.002, y1 - 0.02, z + 0.005));
                joiner_soft_box(s, "Steel", d3(-x + t + 0.001, y0 + 0.036, z - 0.003), d3(x - t - 0.001, y0 + 0.046, z + 0.009), 0.002, 0.001);
            }
        }
        if (p->fill > 0.) left_overs(s, d, p, -x + 0.02, x - 0.02, ym - 0.015, z + (i > 0 || !ice ? 0.0065 : 0.), step - 0.03);
    }
}
static void fridge(Shop *s, const RRoomPiece *p, size_t k, double w) {
    double x = w / 2. - 0.004;
    const char *m_;
    double r;
    if (IS(p->style, "worn")) { m_ = "Enamel"; r = 0.07; } else if (IS(p->style, "scifi")) { m_ = "Panel"; r = 0.02; } else { m_ = "Steel"; r = 0.006; }
    double h = IS(p->style, "worn") ? 1.45 : 2.0;
    double f = -0.31;
    joiner_soft_box(s, "Dark", d3(-x + 0.02, f + 0.09, 0.), d3(x - 0.02, 0.28, 0.07), 0.002, 0.002);
    D2s o = joiner_rr(s->w.m, 2. * x, h - 0.06, r, shop_seg(s, 8));
    ON(s, xf_at(d3(0., 0., 0.06 + (h - 0.06) / 2.), d3(90., 0., 0.))) {
        D2s in = joiner_rr(s->w.m, 2. * x - 0.084, h - 0.06 - 0.084, most(r - 0.042, 0.002), shop_seg(s, 8));
        joiner_plate(s, m_, o, -0.31, -0.265, 0.004, 0.);
        joiner_tube_flat(s, m_, o, in, -0.265, -f - 0.055);
    }
    double split = IS(p->style, "worn") ? 0. : 0.72;
    Rolls food = rolls_new(p->seed, 0x5200 + k);
    if (split > 0.) {
        joiner_board(s, m_, d3(-x + 0.03, f + 0.056, split - 0.022), d3(x - 0.03, 0.27, split + 0.022));
        fridge_in(s, p, &food, x - 0.042, f + 0.057, 0.265, 0.102, split - 0.022, true);
    }
    fridge_in(s, p, &food, x - 0.042, f + 0.057, 0.265, split > 0. ? split + 0.022 : 0.102, h - 0.042, false);
    const struct { const char *f0; double f1, f2; } all1[2] = {{split > 0. ? "Freezer" : "Fridge", split > 0. ? 0.062 : 0.064, split > 0. ? split - 0.003 : h - 0.002}, {"Fridge", split + 0.003, h - 0.002}};
    for (size_t i2 = 0; i2 < (split > 0. ? 2 : 1); i2++) {
        const char *name = all1[i2].f0;
        double z0 = all1[i2].f1, z1 = all1[i2].f2;
        // The hinges it turns on, one near each end.
        for (double e = 0.; e < 2.; e += 1.) { double at = e > 0. ? z1 - 0.13 : z0 + 0.09; joiner_bar(s, "Steel", ALL3(d3(-x + 0.004, f + 0.05, at), d3(-x + 0.004, f + 0.05, at + 0.02), d3(-x + 0.004, f + 0.05, at + 0.04)), 0.0115, 10); }
        ShopMover mv = {.name = joiner_say(s->w.m, "%s%zu", name, k + 1), .at = d3(-x, f + 0.05, z0), .axis = d3(0., 0., -1.), .slides = false, .most = 110.};
        MOVES(s, mv) {
            D2s o2 = IS(p->style, "scifi") ? joiner_cut8(s->w.m, 2. * x, z1 - z0, 0.03) : joiner_rr(s->w.m, 2. * x, z1 - z0, r, shop_seg(s, 8));
            ON(s, xf_at(d3(0., f + 0.054, (z0 + z1) / 2.), d3(90., 0., 0.))) {
                D2s l3 = {0};
                for (size_t i4 = 0; i4 < o2.n; i4++) PUSH(s->w.m, l3, d2(o2.p[i4].c[0] * 0.97, o2.p[i4].c[1] * 0.985));
                joiner_plate(s, "Rubber", l3, 0., 0.012, 0., 0.);
                joiner_plate(s, m_, o2, 0.008, IS(p->style, "worn") ? 0.075 : 0.056, IS(p->style, "worn") ? 0.026 : 0.004, 0.003);
            }
            if (IS(p->style, "worn")) {
                double y = f - 0.021;
                double z = 0.86;
                joiner_taper(s, "Steel", curve_spline(s->w.m, ALL3(d3(x - 0.075, y + 0.002, z + 0.13), d3(x - 0.075, y - 0.038, z + 0.10), d3(x - 0.075, y - 0.046, z), d3(x - 0.075, y - 0.038, z - 0.10), d3(x - 0.075, y + 0.002, z - 0.13)), false, 6), (Curve){fridge_1, NULL}, 14);
                ON(s, xf_at(d3(-0.12, y, z1 - 0.17), d3(90., 0., 0.))) joiner_plate(s, "Steel", joiner_rr(s->w.m, 0.13, 0.026, 0.012, 5), 0., 0.004, 0.0015, 0.);
            } else if (IS(p->style, "scifi")) {
                ON(s, xf_at(d3(x - 0.09, f - 0.002, z0 + (z1 - z0) * 0.5), d3(90., 0., 0.))) {
                    joiner_plate(s, "Dark", joiner_cut8(s->w.m, 0.036, 0.24, 0.01), 0., 0.004, 0.001, 0.);
                    joiner_plate(s, "Glow", joiner_rr(s->w.m, 0.004, 0.16, 0.0015, 2), 0.004, 0.005, 0., 0.);
                }
            } else {
                double a = SAYS(name, "Fridge") ? z0 + 0.06 : z1 - 0.50, b = SAYS(name, "Fridge") ? z0 + 0.56 : z1 - 0.06;
                joiner_bar(s, "Steel", ALL3(d3(x - 0.05, f - 0.045, a), d3(x - 0.05, f - 0.045, (a + b) / 2.), d3(x - 0.05, f - 0.045, b)), 0.0095, 18);
                const double of6[] = {a + 0.04, b - 0.04};
                for (size_t i5 = 0; i5 < COUNT(of6); i5++) {
                    double z = of6[i5];
                    ON(s, xf_at(d3(x - 0.05, f - 0.002, z), d3(90., 0., 0.))) joiner_turned(s, "Steel", ALL_OF(d2(0.0075, 0.), d2(0.0075, 0.043)), 14);
                }
            }
        }
    }
}
static double range_1(const void *of_, double none0) { (void)of_; (void)none0; return 0.006; }
static double range_2(const void *of_, double t) { (void)of_; return 0.0065 + 0.003 * t; }
static void leaf(Shop *s, Text name, double a, double b, double z0, double z1, double f) {
    ShopMover m_ = {.name = name, .at = d3(a, f, z0), .axis = d3(0., 0., -1.), .slides = false, .most = 120.};
    MOVES(s, m_) {
        ON(s, xf_at(d3((a + b) / 2., f + 0.001, (z0 + z1) / 2.), d3(90., 0., 0.))) {
            joiner_plate(s, "Enamel", joiner_rr(s->w.m, b - a, z1 - z0, 0.020, 6), 0., 0.022, 0.009, 0.);
            joiner_plate(s, "Iron", joiner_rr(s->w.m, b - a + 0.012, z1 - z0 + 0.012, 0.024, 6), -0.001, 0.006, 0.002, 0.);
        }
        joiner_taper(s, "Steel", curve_spline(s->w.m, ALL3(d3(b - 0.045, f - 0.020, (z0 + z1) / 2. + 0.012), d3(b - 0.050, f - 0.050, (z0 + z1) / 2. + 0.010), d3(b - 0.10, f - 0.056, (z0 + z1) / 2. - 0.004)), false, 6), (Curve){range_2, NULL}, 12);
        const double of6[] = {z0 + 0.035, z1 - 0.035};
        for (size_t i5 = 0; i5 < COUNT(of6); i5++) {
            double z = of6[i5];
            ON(s, xf_move(d3(a - 0.002, f - 0.006, z - 0.018))) {
                joiner_turned(s, "Iron", ALL_OF(d2(0.007, 0.), d2(0.008, 0.002), d2(0.008, 0.034), d2(0.007, 0.036)), 12);
            }
        }
    }
}
static double range_3(const void *of_, double none0) { (void)of_; (void)none0; return 0.0075; }
static void range_(Shop *s, double w, double top, size_t k) {
    // A cast iron range in chipped enamel, on bowed feet.
    double x = w / 2. - 0.012;
    double f = -0.29;
    for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) {
        joiner_limb(s, "Iron", ALL3(d3(sx * (x - 0.02), sy * 0.24, 0.), d3(sx * (x - 0.012), sy * 0.255, 0.05), d3(sx * (x - 0.055), sy * 0.22, 0.14)), ALL_OF(d2(0.040, 0.034), d2(0.034, 0.030), d2(0.060, 0.050)), 0.5, d3(0., 1., 0.));
    }
    joiner_soft_box(s, "Enamel", d3(-x, f, 0.13), d3(x, 0.29, top - 0.035), 0.018, 0.006);
    joiner_soft_box(s, "Iron", d3(-x - 0.014, f - 0.020, top - 0.036), d3(x + 0.014, 0.300, top), 0.016, 0.006);
    const struct { double f0; double f1; double f2; } of2[] = {{-0.13, -0.12, 0.092}, {0.14, -0.12, 0.078}, {-0.13, 0.13, 0.078}, {0.14, 0.13, 0.092}};
    for (size_t i1 = 0; i1 < COUNT(of2); i1++) {
        double cx = of2[i1].f0, cy = of2[i1].f1, r = of2[i1].f2;
        ON(s, xf_move(d3(cx, cy, top))) {
            joiner_turned(s, "Iron", ALL_OF(d2(r, -0.002), d2(r, 0.0022), d2(r * 0.97, 0.003), d2(r * 0.70, 0.003), d2(r * 0.69, 0.0012), d2(r * 0.67, 0.003), d2(r * 0.36, 0.003), d2(r * 0.35, 0.0012), d2(r * 0.33, 0.003), d2(0., 0.003)), 40);
            joiner_soft_box(s, "Iron", d3(r * 0.05, -0.006, 0.002), d3(r * 0.24, 0.006, 0.0042), 0.004, 0.001);
        }
    }
    // A back with a shelf for plates.
    joiner_soft_box(s, "Enamel", d3(-x, 0.268, top), d3(x, 0.296, top + 0.34), 0.004, 0.006);
    joiner_soft_box(s, "Enamel", d3(-x, 0.15, top + 0.32), d3(x, 0.296, top + 0.342), 0.010, 0.006);
    for (double sx = -1.; sx < 2.; sx += 2.) {
        joiner_taper(s, "Iron", curve_spline(s->w.m, ALL3(d3(sx * (x - 0.04), 0.268, top + 0.20), d3(sx * (x - 0.04), 0.225, top + 0.24), d3(sx * (x - 0.04), 0.175, top + 0.320)), false, 6), (Curve){range_1, NULL}, 8);
    }
    // Its pipe.
    joiner_bar(s, "Iron", ALL3(d3(0.15, 0.225, top), d3(0.15, 0.225, 1.6), d3(0.15, 0.225, 2.4)), 0.052, 26);
    const double of4[] = {top + 0.40, 1.95};
    for (size_t i3 = 0; i3 < COUNT(of4); i3++) {
        double z = of4[i3];
        ON(s, xf_move(d3(0.15, 0.225, z))) joiner_turned(s, "Iron", ALL_OF(d2(0.0525, 0.), d2(0.0565, 0.004), d2(0.0565, 0.028), d2(0.0525, 0.032)), 28);
    }
    leaf(s, joiner_say(s->w.m, "Fire%zu", k + 1), -x + 0.03, -0.035, 0.52, top - 0.075, f);
    leaf(s, joiner_say(s->w.m, "Ash%zu", k + 1), -x + 0.03, -0.035, 0.18, 0.49, f);
    leaf(s, joiner_say(s->w.m, "Oven%zu", k + 1), -0.005, x - 0.025, 0.18, top - 0.075, f);
    joiner_bar(s, "Steel", ALL3(d3(-x - 0.004, f - 0.060, top - 0.045), d3(0., f - 0.060, top - 0.045), d3(x + 0.004, f - 0.060, top - 0.045)), 0.0085, 14);
    for (double sx = -1.; sx < 2.; sx += 2.) {
        joiner_taper(s, "Iron", ALL3(d3(sx * (x - 0.02), f - 0.012, top - 0.018), d3(sx * (x - 0.02), f - 0.045, top - 0.028), d3(sx * (x - 0.02), f - 0.060, top - 0.045)), (Curve){range_3, NULL}, 10);
    }
}
static void cooker_bar(Shop *s, D3 p2, D3 q) { joiner_limb(s, "Iron", ALL3(p2, q), ALL_OF(d2(0.011, 0.013), d2(0.011, 0.013)), 0.4, d3(0., 0., 1.)); }
/// Four rings of iron and an oven under them, in steel, or a sheet of glass that heats.
static void cooker(Shop *s, const RRoomPiece *p, size_t k, double w, double top) {
    double x = w / 2.;
    bool sci = IS(p->style, "scifi");
    const char *body = sci ? "Panel" : "Steel";
    double f = -0.31;
    joiner_board(s, "Dark", d3(-x, f + 0.075, 0.), d3(x, f + 0.092, 0.10));
    joiner_soft_box(s, body, d3(-x + 0.001, f + 0.022, 0.10), d3(x - 0.001, 0.31, top - 0.012), 0.002, 0.002);
    joiner_soft_box(s, sci ? "Screen" : "Steel", d3(-x + 0.001, -0.335, top - 0.014), d3(x - 0.001, 0.31, top), 0.004, 0.003);
    if (sci || p->age > 0.9) {
        const struct { double f0; double f1; double f2; } of2[] = {{-0.14, -0.13, 0.095}, {0.14, -0.13, 0.075}, {-0.14, 0.13, 0.075}, {0.14, 0.13, 0.095}};
        for (size_t i1 = 0; i1 < COUNT(of2); i1++) {
            double cx = of2[i1].f0, cy = of2[i1].f1, r = of2[i1].f2;
            const double of4[] = {1., 0.62};
            for (size_t i3 = 0; i3 < COUNT(of4); i3++) {
                double q = of4[i3];
                ON(s, xf_move(d3(cx, cy, top - 0.0002))) joiner_ring_of(s, "Glow", r * q - 0.0016, r * q + 0.0016, 0., 0.0008);
            }
        }
    } else {
        joiner_soft_box(s, "Dark", d3(-x + 0.02, -0.275, top - 0.001), d3(x - 0.02, 0.275, top + 0.0018), 0.02, 0.0012);
        const struct { double f0; double f1; double f2; } of6[] = {{-0.145, -0.13, 0.048}, {0.145, -0.13, 0.036}, {-0.145, 0.135, 0.036}, {0.145, 0.135, 0.048}};
        for (size_t i5 = 0; i5 < COUNT(of6); i5++) {
            double cx = of6[i5].f0, cy = of6[i5].f1, r = of6[i5].f2;
            ON(s, xf_move(d3(cx, cy, top + 0.0015))) {
                joiner_turned(s, "Steel", ALL_OF(d2(r * 1.12, 0.), d2(r * 1.12, 0.006), d2(r * 0.95, 0.010)), 32);
                joiner_turned(s, "Iron", ALL_OF(d2(r * 0.92, 0.009), d2(r * 0.95, 0.012), d2(r * 0.95, 0.018), d2(r * 0.85, 0.021), d2(r * 0.3, 0.0225), d2(0., 0.0225)), 32);
            }
        }
        // Grids of cast iron, one over each pair.
        const double of8[] = {-0.145, 0.145};
        for (size_t i7 = 0; i7 < COUNT(of8); i7++) {
            double cx = of8[i7];
            double a = 0.128, b = 0.258, z = top + 0.036;
            for (double sx = -1.; sx < 2.; sx += 2.) {
                cooker_bar(s, d3(cx + sx * a, -b, z), d3(cx + sx * a, b, z));
                for (double sy = -1.; sy < 2.; sy += 2.) {
                    joiner_limb(s, "Iron", ALL3(d3(cx + sx * a, sy * (b - 0.006), top + 0.001), d3(cx + sx * a, sy * (b - 0.006), z)), ALL_OF(d2(0.014, 0.014), d2(0.014, 0.014)), 0.3, d3(0., 1., 0.));
                }
            }
            const double of10[] = {-b, 0., b};
            for (size_t i9 = 0; i9 < COUNT(of10); i9++) { double v = of10[i9]; cooker_bar(s, d3(cx - a, v, z), d3(cx + a, v, z)); }
            const double of12[] = {-0.132, 0.134};
            for (size_t i11 = 0; i11 < COUNT(of12); i11++) {
                double v = of12[i11];
                for (size_t i = 0; i < 4; i++) {
                    double t = TAU64 * (double)i / 4.;
                    double c = cos(t), q = sin(t);
                    double far_ = i % 2 == 0 ? a : 0.130;
                    cooker_bar(s, d3(cx + c * 0.034, v + q * 0.034, z), d3(cx + c * far_, v + q * far_, z));
                }
            }
        }
    }
    // Knobs, a door with a window, a bar to open it.
    ON(s, xf_at(d3(0., f + 0.022, top - 0.065), d3(90., 0., 0.))) {
        joiner_plate(s, sci ? "Dark" : "Steel", joiner_rr(s->w.m, w - 0.006, 0.092, 0.002, 1), 0., 0.022, 0.002, 0.);
    }
    if (sci) {
        ON(s, xf_at(d3(0., f, top - 0.065), d3(90., 0., 0.))) joiner_plate(s, "Screen", joiner_cut8(s->w.m, 0.22, 0.05, 0.01), 0., 0.0015, 0., 0.);
        for (size_t i = 0; i < 3; i++) ON(s, xf_at(d3(0.17 + 0.035 * (double)i, f, top - 0.065), d3(90., 0., 0.))) joiner_turned(s, "Glow", ALL_OF(d2(0.0055, 0.), d2(0.0055, 0.0012)), 16);
    } else {
        for (size_t i = 0; i < 5; i++) {
            double u = -0.22 + 0.11 * (double)i;
            const double of13[] = {0., 40., 0., 0., -35.};
            double a = of13[i];
            ON(s, xf_at(d3(u, f, top - 0.065), d3(90., a, 0.))) {
                joiner_turned(s, "Steel", ALL_OF(d2(0.024, 0.), d2(0.024, 0.0025), d2(0.021, 0.0035)), 28);
                joiner_turned(s, "Dark", ALL_OF(d2(0.0185, 0.003), d2(0.0175, 0.020), d2(0.0155, 0.0225), d2(0., 0.0225)), 28);
                joiner_soft_box(s, "Steel", d3(-0.0011, 0.003, 0.0222), d3(0.0011, 0.016, 0.0232), 0., 0.);
            }
        }
    }
    ShopMover m_ = {.name = joiner_say(s->w.m, "Oven%zu", k + 1), .at = d3(0., f + 0.02, 0.165), .axis = d3(1., 0., 0.), .slides = false, .most = 88.};
    MOVES(s, m_) {
        double z0 = 0.165, z1 = top - 0.125;
        ON(s, xf_at(d3(0., f + 0.022, (z0 + z1) / 2.), d3(90., 0., 0.))) {
            D2s o = sci ? joiner_cut8(s->w.m, w - 0.008, z1 - z0, 0.025) : joiner_rr(s->w.m, w - 0.008, z1 - z0, 0.004, 2);
            joiner_plate(s, body, o, -0.010, 0.022, 0.003, 0.001);
            D2s o2 = sci ? joiner_cut8(s->w.m, w - 0.11, z1 - z0 - 0.17, 0.02) : joiner_rr(s->w.m, w - 0.10, z1 - z0 - 0.17, 0.012, 4);
            ON(s, xf_move(d3(0., -0.022, 0.))) joiner_plate(s, "Gloss", o2, 0.020, 0.0232, 0.001, 0.);
        }
        double z = z1 - 0.052;
        joiner_bar(s, sci ? "Dark" : "Steel", ALL3(d3(-0.225, f - 0.042, z), d3(0., f - 0.042, z), d3(0.225, f - 0.042, z)), 0.0095, 18);
        for (double sx = -1.; sx < 2.; sx += 2.) ON(s, xf_at(d3(sx * 0.19, f, z), d3(90., 0., 0.))) joiner_turned(s, "Steel", ALL_OF(d2(0.012, 0.), d2(0.008, 0.004), d2(0.0075, 0.042)), 16);
    }
    joiner_soft_box(s, body, d3(-x + 0.004, f, 0.104), d3(x - 0.004, f + 0.022, 0.160), 0.002, 0.002);
}
static Text name(Text a, size_t k, Shop *s) { return joiner_say(s->w.m, "%.*s%zu", WHY_TEXT(a), k + 1); }
static void unit_case(Shop *s, double z0, double z1, double f2, double x, double t, const char *m_, double back) {
    for (double sx = -1.; sx < 2.; sx += 2.) {
        double a = sx < 0. ? -x : x - t, b = sx < 0. ? -x + t : x;
        joiner_board(s, m_, d3(a, f2 + 0.022, z0), d3(b, back, z1));
    }
    joiner_board(s, m_, d3(-x + t, f2 + 0.024, z0), d3(x - t, back - 0.01, z0 + t));
    joiner_board(s, m_, d3(-x + t, back - 0.010, z0 + t), d3(x - t, back - 0.002, z1));
}
static void foot(Shop *s, const RRoomPiece *p, const char *m_, double x, double f, double back) {
    if (IS(p->style, "medieval")) {
        for (double sx = -1.; sx < 2.; sx += 2.) {
            joiner_board(s, m_, d3(sx * (x - 0.03) - 0.028, f + 0.02, 0.), d3(sx * (x - 0.03) + 0.028, f + 0.08, 0.102));
            joiner_board(s, m_, d3(sx * (x - 0.03) - 0.028, back - 0.08, 0.), d3(sx * (x - 0.03) + 0.028, back - 0.02, 0.102));
        }
    } else {
        joiner_board(s, "Dark", d3(-x, f + 0.075, 0.), d3(x, f + 0.092, 0.10));
    }
}
static D3s q(double hx, double y0_, double z, double back, Shop *s) { return OWN3(s->w.m, d3(-hx, y0_, z), d3(hx, y0_, z), d3(hx, back, z), d3(-hx, back, z)); }
static void unit_(Shop *s, const RRoomPiece *p, Text kind, size_t k, double w, double top) {
    const char *m_ = main_of(p->style);
    double x = w / 2.;
    Text how = IS(p->style, "medieval") ? TEXT("old") : p->style;
    double f = -0.31, back = 0.31;
    double t = 0.018;
    double under = IS(p->style, "medieval") ? 0.055 : IS(p->style, "worn") ? 0.038 : 0.030;
    double g = 0.002;
    if (IS(kind, "gap")) {
    } else if (IS(p->style, "medieval") && IS(kind, "stove")) {
        hearth(s, w);
    } else if (IS(p->style, "medieval") && IS(kind, "sink")) {
        // A trough of stone on oak legs, a pail under it.
        for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) {
            joiner_block(s, "Wood", d3(sx * (x - 0.05) - 0.035, sy * 0.24 - 0.035, 0.), d3(sx * (x - 0.05) + 0.035, sy * 0.24 + 0.035, top - 0.22), cut_bevel(s->cut, 0.006));
        }
        for (double sy = -1.; sy < 2.; sy += 2.) joiner_board(s, "Wood", d3(-x + 0.085, sy * 0.24 - 0.018, 0.16), d3(x - 0.085, sy * 0.24 + 0.018, 0.23));
        ON(s, xf_move(d3(0., -0.012, 0.))) joiner_basin(s, "Rock", w - 0.02, 0.63, top - 0.225, top + 0.004, 0.075, 0.13, 0.02);
    } else if (IS(kind, "sink")) {
        foot(s, p, m_, x, f, back);
        unit_case(s, 0.10, top - under - 0.001, f, x, t, m_, back);
        if (IS(p->style, "worn")) {
            const struct { double f0; double f1; double f2; } of3[] = {{-x + g, -g / 2., -1.}, {g / 2., x - g, 1.}};
            for (size_t i2 = 0; i2 < COUNT(of3); i2++) {
                size_t q = i2;
                double a = of3[i2].f0, b = of3[i2].f1, side = of3[i2].f2;
                const char *const of4[] = {"L", "R"};
                store_door(s, joiner_say(s->w.m, "%.*s%s", WHY_TEXT(name(TEXT("Door"), k, s)), of4[q]), m_, d2(a, b), d2(0.104, top - under - 0.150), f, side, how);
            }
        } else {
            store_door(s, name(TEXT("Door"), k, s), m_, d2(-x + g, x - g), d2(0.104, top - under - 0.006), f, -1., how);
        }
        if (IS(p->style, "worn")) {
            ON(s, xf_move(d3(0., -0.025, 0.))) joiner_basin(s, "Enamel", w - 0.012, 0.60, top - under - 0.145, top + 0.006, 0.026, 0.155, 0.03);
        } else {
            ON(s, xf_move(d3(0., -0.025, 0.))) {
                joiner_basin(s, IS(p->style, "scifi") ? "Dark" : "Steel", 0.462, 0.392, top - 0.20, top + 0.0012, 0.012, 0.185, 0.03);
            }
            ON(s, xf_move(d3(0., -0.025, top - 0.186))) {
                joiner_turned(s, "Steel", ALL_OF(d2(0.036, 0.), d2(0.036, 0.002), d2(0.028, 0.0008), d2(0.010, 0.0004), d2(0., 0.0004)), 28);
            }
        }
        tap(s, p, top);
    } else if (IS(kind, "base")) {
        foot(s, p, m_, x, f, back);
        unit_case(s, 0.10, top - under - 0.001, f, x, t, m_, back);
        joiner_board(s, m_, d3(-x + t, f + 0.05, 0.46), d3(x - t, back - 0.01, 0.478));
        store_door(s, name(TEXT("Door"), k, s), m_, d2(-x + g, x - g), d2(0.104, top - under - 0.006), f, k % 2 == 0 ? -1. : 1., how);
    } else if (IS(kind, "drawers")) {
        foot(s, p, m_, x, f, back);
        unit_case(s, 0.10, top - under - 0.001, f, x, t, m_, back);
        double z0 = 0.104, z1 = top - under - 0.006;
        const struct { double f0; double f1; } of7[] = {{0., 0.40}, {0.40, 0.76}, {0.76, 1.}};
        for (size_t i6 = 0; i6 < COUNT(of7); i6++) {
            size_t q = i6;
            double a = of7[i6].f0, b = of7[i6].f1;
            const char *const of8[] = {"A", "B", "C"};
            desk_drawer(s, joiner_say(s->w.m, "%.*s%s", WHY_TEXT(name(TEXT("Drawer"), k, s)), of8[q]), m_, d2(-x + g, x - g), d2(z0 + (z1 - z0) * a + (q > 0 ? 0.001 : 0.), z0 + (z1 - z0) * b - (q < 2 ? 0.002 : 0.)), f + 0.002, 0.50, how);
        }
    } else if (IS(kind, "wall")) {
        double z0 = 1.42, z1 = 2.12, f2 = -0.03;
        unit_case(s, z0, z1, f2, x, t, m_, back);
        joiner_board(s, m_, d3(-x + t, f2 + 0.024, z1 - t), d3(x - t, back - 0.01, z1));
        joiner_board(s, m_, d3(-x + t, f2 + 0.05, (z0 + z1) / 2.), d3(x - t, back - 0.01, (z0 + z1) / 2. + 0.016));
        store_door(s, name(TEXT("Door"), k, s), m_, d2(-x + g, x - g), d2(z0, z1 - g), f2, k % 2 == 0 ? -1. : 1., how);
        if (IS(p->style, "scifi") || IS(p->style, "modern")) joiner_soft_box(s, "Glow", d3(-x + 0.05, f2 + 0.06, z0 - 0.006), d3(x - 0.05, f2 + 0.075, z0), 0., 0.);
    } else if (IS(kind, "tall")) {
        double z1 = IS(p->style, "medieval") ? 1.95 : 2.12;
        foot(s, p, m_, x, f, back);
        unit_case(s, 0.10, z1, f, x, t, m_, back);
        joiner_soft_box(s, m_, d3(-x, f + (IS(p->style, "medieval") || IS(p->style, "worn") ? -0.02 : 0.004), z1), d3(x, back, z1 + 0.03), 0.002, 0.006);
        const double of10[] = {0.5, 1.28, 1.62};
        for (size_t i9 = 0; i9 < COUNT(of10); i9++) { double z = of10[i9]; joiner_board(s, m_, d3(-x + t, f + 0.05, z), d3(x - t, back - 0.01, z + 0.016)); }
        store_door(s, name(TEXT("DoorLow"), k, s), m_, d2(-x + g, x - g), d2(0.104, 0.895), f, -1., how);
        store_door(s, name(TEXT("DoorHigh"), k, s), m_, d2(-x + g, x - g), d2(0.899, z1 - g), f, -1., how);
    } else if (IS(kind, "fridge")) {
        fridge(s, p, k, w);
    } else if (IS(kind, "hood")) {
        const char *mat = IS(p->style, "scifi") ? "Panel" : "Steel";
        joiner_shell(s, mat, (D3Rows){(D3s[]){q(x - 0.004, -0.20, 1.55, back, s), q(x - 0.002, -0.202, 1.552, back, s), q(x - 0.002, -0.202, 1.612, back, s), q(x - 0.004, -0.20, 1.615, back, s), q(0.135, 0.02, 1.80, back, s), q(0.13, 0.025, 1.81, back, s), q(0.13, 0.025, 2.40, back, s)}, 7, 0});
        for (double sx = -1.; sx < 2.; sx += 2.) {
            joiner_soft_box(s, "Dark", d3(sx * 0.135 - 0.115, -0.16, 1.546), d3(sx * 0.135 + 0.115, 0.24, 1.553), 0.004, 0.001);
            ON(s, xf_at(d3(sx * 0.2, -0.17, 1.5515), d3(180., 0., 0.))) joiner_turned(s, "Glow", ALL_OF(d2(0.024, 0.), d2(0.024, 0.003), d2(0.020, 0.004)), 20);
        }
        for (size_t i = 0; i < 4; i++) ON(s, xf_at(d3(-0.045 + 0.03 * (double)i, -0.202, 1.582), d3(90., 0., 0.))) {
            joiner_turned(s, "Dark", ALL_OF(d2(0.0075, 0.), d2(0.0075, 0.003), d2(0.006, 0.004)), 14);
        }
    } else if (IS(p->style, "worn")) {
        range_(s, w, top, k);
    } else {
        cooker(s, p, k, w, top);
    }
}
static void worktop(Shop *s, const RRoomPiece *p, double x0, double x1, double top, Reals sinks) {
    double y0_ = -0.335, y1_ = 0.31;
    const char *mat;
    double t;
    if (IS(p->style, "medieval")) {
        mat = "Wood";
        t = 0.055;
    } else if (IS(p->style, "worn")) {
        mat = "Wood";
        t = 0.038;
    } else if (IS(p->style, "scifi")) {
        mat = "Steel";
        t = 0.030;
    } else {
        mat = "Stone";
        t = 0.030;
    }
    if ((IS(p->style, "medieval") || IS(p->style, "worn"))) {
        // A sink of stone or enamel is a top of its own, the boards end at it.
        double x = x0;
        for (size_t i1 = 0; i1 < sinks.n; i1++) {
            double c = sinks.p[i1];
            double e = least(c - STEP / 2., x1);
            if (e - x > 0.02) {
                if (IS(p->style, "medieval")) joiner_boards(s, mat, d3(x, y0_, top - t), d3(e, y1_, top), 1, 3, 0.003, 0.003);
                else joiner_boards(s, mat, d3(x, y0_, top - t), d3(e, y1_, top), 1, 4, 0.0012, 0.);
            }
            x = c + STEP / 2.;
        }
        const double of3[] = {x1 + STEP};
        for (size_t i2 = 0; i2 < COUNT(of3); i2++) {
            double c = of3[i2];
            double e = least(c - STEP / 2., x1);
            if (e - x > 0.02) {
                if (IS(p->style, "medieval")) joiner_boards(s, mat, d3(x, y0_, top - t), d3(e, y1_, top), 1, 3, 0.003, 0.003);
                else joiner_boards(s, mat, d3(x, y0_, top - t), d3(e, y1_, top), 1, 4, 0.0012, 0.);
            }
            x = c + STEP / 2.;
        }
    } else {
        double hw = 0.225;
        D2 hy = d2(-0.215, 0.165);
        D2s outer = OWN2(s->w.m, d2(x0, y0_), d2(x1, y0_), d2(x1, y1_), d2(x0, y1_));
        D2Rows holes = {0};
        for (size_t i4 = 0; i4 < sinks.n; i4++) {
            D2s l5 = {0};
            D2s all6 = joiner_rr(s->w.m, 2. * hw, hy.c[1] - hy.c[0], 0.03, 5);
            for (size_t i7 = all6.n; i7-- > 0; ) PUSH(s->w.m, l5, d2(all6.p[i7].c[0] + sinks.p[i4], all6.p[i7].c[1] + (hy.c[0] + hy.c[1]) / 2.));
            PUSH(s->w.m, holes, l5);
        }
        joiner_holed(s, mat, outer, holes, top - t, top);
        joiner_soft_box(s, mat, d3(x0, y0_ - 0.0006, top - t), d3(x1, y0_ + 0.010, top + 0.0003), 0.001, 0.0025);
    }
    // An upstand along the wall.
    if (!((IS(p->style, "scifi") || IS(p->style, "medieval")))) joiner_soft_box(s, IS(p->style, "worn") ? "Painted" : mat, d3(x0, y1_ - 0.016, top), d3(x1, y1_, top + 0.10), 0.001, 0.0015);
}
static bool low(Text u) { return (IS(u, "base") || IS(u, "drawers") || IS(u, "sink")); }
void cook_kitchen(Shop *s, const RRoomPiece *p) {
    size_t n = p->with.n;
    double w = (double)n * STEP;
    double top = IS(p->style, "medieval") ? 0.88 : 0.90;
    size_t k = 0;
    while (k < n) {
        // Two stoves side by side in an old kitchen are one hearth.
        size_t wide_ = 1;
        while (IS(p->style, "medieval") && IS(p->with.p[k], "stove") && k + wide_ < n && IS(p->with.p[k + wide_], "stove")) wide_ += 1;
        double x0 = -w / 2. + (double)k * STEP;
        ON(s, xf_move(d3(x0 + (double)wide_ * STEP / 2., 0., 0.))) unit_(s, p, p->with.p[k], k, (double)wide_ * STEP, top);
        if (p->fill > 0. && ((IS(p->with.p[k], "base") || IS(p->with.p[k], "drawers")))) {
            ON(s, xf_move(d3(x0 + STEP / 2., 0., 0.))) {
                size_t n1 = 0;
                RTexts all2 = (RTexts){p->with.p, k, 0};
                for (size_t i3 = 0; i3 < all2.n; i3++) { if ((IS(all2.p[i3], "base") || IS(all2.p[i3], "drawers"))) n1++; }
                trinket_dress(s, p->style, n1, STEP, top);
            }
        }
        k += wide_;
    }
    // One worktop over each run of low units, cut round sinks and stoves.
    size_t a = 0;
    while (a < n) {
        if (!low(p->with.p[a])) { a += 1; continue; }
        size_t b = a;
        while (b < n && low(p->with.p[b])) b += 1;
        double x0 = -w / 2. + (double)a * STEP, x1 = -w / 2. + (double)b * STEP;
        Reals l4 = {0};
        for (size_t i5 = a; i5 < b; i5++) { if (IS(p->with.p[i5], "sink")) PUSH(s->w.m, l4, -w / 2. + ((double)i5 + 0.5) * STEP); }
        worktop(s, p, x0, x1, top, l4);
        a = b;
    }
}
