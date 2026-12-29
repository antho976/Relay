// Lamps, candles and lanterns. The C of src/world/room/light.rs.
#include "room/pieces.h"
D3 lit_usual(Text kind, Text style) {
    if (IS(kind, "floor")) return d3(0.46, 0.46, 1.58);
    else if (IS(kind, "ceiling") && IS(style, "medieval")) return d3(0.90, 0.90, 1.00);
    else if (IS(kind, "ceiling") && IS(style, "scifi")) return d3(1.20, 0.30, 0.14);
    else if (IS(kind, "ceiling")) return d3(0.46, 0.46, 0.90);
    else if (IS(kind, "wall") && IS(style, "medieval")) return d3(0.16, 0.24, 0.62);
    else if (IS(kind, "wall")) return d3(0.16, 0.20, 0.34);
    else if (IS(kind, "candle")) return d3(0.30, 0.12, 0.42);
    else if (IS(kind, "lantern")) return d3(0.18, 0.18, 0.36);
    else if (IS(style, "medieval")) return d3(0.15, 0.15, 0.22);
    else return d3(0.32, 0.32, 0.50);
}
static D3 on(double z2, double a, double r) { return d3(cos(a) * r * 0.98, sin(a) * r * 0.98, z2); }
struct candle_1 { double q; };
static double candle_1(const void *of, double t) { const struct candle_1 *o = of; return o->q * (0.75 + 0.7 * raised(t, 3)); }
/// A wax candle, burnt down some way, with its flame.
void lit_candle(Shop *s, double x, double y, double z, double r, double h) {
    double h2 = h * FROM(s->w.d, 0.72, 1.);
    double lean = FROM(s->w.d, -1.2, 1.2);
    ON(s, xf_at(d3(x, y, z), d3(lean, -lean * 0.7, 0.))) {
        joiner_turned(s, "Wax", ALL_OF(d2(r * 1.02, 0.), d2(r, h2 * 0.3), d2(r * 0.985, h2 * 0.8), d2(r * 1.0, h2 - 0.004), d2(r * 0.93, h2), d2(r * 0.80, h2 - 0.001), d2(r * 0.60, h2 - 0.0045), d2(0., h2 - 0.006)), 20);
        // Runs of wax down its side.
        if (s->w.level == 0) {
            for (size_t i1 = 0; i1 < 4; i1++) {
                double a = FROM(s->w.d, 0., TAU64);
                double l = h2 * FROM(s->w.d, 0.25, 0.85);
                double q = r * FROM(s->w.d, 0.10, 0.18);
                joiner_taper(s, "Wax", ALL3(on(h2 - 0.001, a, r), on(h2 - l * 0.4, a, r), on(h2 - l * 0.8, a, r), on(h2 - l, a, r)), (Curve){candle_1, &(struct candle_1){q}}, 8);
            }
        }
        joiner_bar(s, "Wick", ALL3(d3(0., 0., h2 - 0.007), d3(0.0006, 0., h2 + 0.004), d3(0.0026, 0., h2 + 0.0095)), 0.0009, 6);
        joiner_shines(s, d3(0.001, 0., h2 + 0.024), 6., true);
        ON(s, xf_move(d3(0.0015, 0., h2 + 0.004))) {
            joiner_turned(s, "Flame", ALL_OF(d2(0.0012, 0.), d2(0.0042, 0.0045), d2(0.0056, 0.0105), d2(0.0050, 0.018), d2(0.0030, 0.027), d2(0.0011, 0.035), d2(0., 0.040)), 16);
        }
    }
}
static D3s ring(double r, double z, Shop *s, size_t n) {
    D3s l1 = {0};
    for (size_t i2 = 0; i2 < shop_seg(s, n); i2++) {
        double a = TAU64 * (double)i2 / (double)shop_seg(s, n);
        PUSH(s->w.m, l1, d3(r * cos(a), r * sin(a), z));
    }
    return l1;
}
static void shade(Shop *s, double r0, double r1, double z0, double z1) {
    // Cloth on two wires, open above and below: a wall with two sides.
    size_t n = 48;
    double t = 0.0016;
    D3Rows lines = OWN_D3s(s->w.m, ring(r0, z0, s, n), ring((r0 + r1) / 2., (z0 + z1) / 2., s, n), ring(r1, z1, s, n), ring(r1 - t, z1, s, n), ring((r0 + r1) / 2. - t, (z0 + z1) / 2., s, n), ring(r0 - t, z0, s, n));
    joiner_tube_of(s, "Shade", lines);
    const struct { double f0; double f1; } of4[] = {{r0, z0 + 0.002}, {r1, z1 - 0.002}};
    for (size_t i3 = 0; i3 < COUNT(of4); i3++) {
        double r = of4[i3].f0, z = of4[i3].f1;
        D3s c = {0};
        for (size_t i5 = 0; i5 < n; i5++) { double a = TAU64 * (double)i5 / (double)n; PUSH(s->w.m, c, d3(r * cos(a), r * sin(a), z)); }
        joiner_hoop(s, "Shade", c, 0.0026, 6);
    }
    for (size_t k = 0; k < 3; k++) {
        double a = TAU64 * (double)k / 3.;
        joiner_bar(s, "Brass", ALL3(d3(0.006 * cos(a), 0.006 * sin(a), z1 - 0.030), d3(r1 * 0.5 * cos(a), r1 * 0.5 * sin(a), z1 - 0.026), d3((r1 - 0.002) * cos(a), (r1 - 0.002) * sin(a), z1 - 0.005)), 0.0014, 6);
    }
}
static void bulb(Shop *s, double x, double y, double z, double r, bool up, double watts) {
    double d = up ? 1. : -1.;
    joiner_shines(s, d3(x, y, z + d * r * 1.4), watts, false);
    ON(s, xf_at(d3(x, y, z), d3(up ? 0. : 180., 0., 0.))) {
        joiner_turned(s, "Brass", ALL_OF(d2(0.0165, -0.040), d2(0.0185, -0.038), d2(0.0185, -0.004), d2(0.0150, 0.)), 20);
        joiner_turned(s, "Bulb", ALL_OF(d2(0.0125, 0.), d2(0.0135, 0.010), d2(r * 0.72, r * 0.80), d2(r * 0.96, r * 1.28), d2(r, r * 1.60), d2(r * 0.92, r * 2.0), d2(r * 0.62, r * 2.36), d2(r * 0.25, r * 2.52), d2(0., r * 2.55)), 26);
    }
}
static double lamp_1(const void *of_, double none0) { (void)of_; (void)none0; return 0.0075; }
static D3s sq(double q, double z, Shop *s) { return OWN3(s->w.m, d3(-q, -q, z), d3(q, -q, z), d3(q, q, z), d3(-q, q, z)); }
static double lamp_2(const void *of_, double t) { (void)of_; return 0.0056 - 0.0010 * t; }
static D3 lamp_ring(double a, double b, double q, double zz) { return d3(q * cos(a), q * sin(a), zz + b); }
static void lamp_hoop(Shop *s, double q, double t, size_t n, double z) {
    D3Rows l = {0};
    for (size_t i10 = 0; i10 < n; i10++) {
        double a = TAU64 * (double)i10 / (double)n;
        PUSH(s->w.m, l, OWN3(s->w.m, lamp_ring(a, -0.020, q, z), lamp_ring(a, -0.020, q + t, z), lamp_ring(a, 0.020, q + t, z), lamp_ring(a, 0.020, q, z)));
    }
    joiner_tube_of(s, "Iron", l);
}
static D3Rows side(double by, D2s prof, Shop *s, size_t n) {
    D3Rows l18 = {0};
    for (size_t i19 = 0; i19 < prof.n; i19++) {
        D3s l20 = {0};
        for (size_t i21 = 0; i21 < shop_seg(s, n); i21++) {
            double a = TAU64 * (double)i21 / (double)shop_seg(s, n);
            PUSH(s->w.m, l20, d3((prof.p[i19].c[0] - by) * cos(a), (prof.p[i19].c[0] - by) * sin(a), prof.p[i19].c[1]));
        }
        PUSH(s->w.m, l18, l20);
    }
    return l18;
}
static double lamp_3(const void *of_, double none0) { (void)of_; (void)none0; return 0.0065; }
static double lamp_4(const void *of_, double t) { (void)of_; return 0.016 + 0.008 * t; }
static double lamp_5(const void *of_, double t) { (void)of_; return 0.031 + 0.010 * sin(PI64 * t) + 0.0025 * sin(t * 40.); }
static double lamp_6(const void *of_, double none0) { (void)of_; (void)none0; return 0.0062; }
static double lamp_7(const void *of_, double t) { (void)of_; return 0.0095 - 0.002 * t; }
static double lamp_8(const void *of_, double none0) { (void)of_; (void)none0; return 0.0055; }
void lit_lamp(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double r = w / 2.;
    if ((IS(p->kind, "lantern") && IS(p->style, "scifi")) || (IS(p->kind, "candle") && IS(p->style, "scifi"))) {
        joiner_plate(s, "Panel", joiner_cut8(s->w.m, w, d, 0.04), 0., 0.05, 0.004, 0.006);
        r = least(w, d) / 2.;                                                   // one for a table is longer than it is deep
        joiner_turned(s, "Glow", ALL_OF(d2(r * 0.56, 0.05), d2(r * 0.56, h * 0.66)), 32);
        joiner_shines(s, d3(0., 0., h * 0.36), 40., false);
        for (size_t k = 0; k < 4; k++) {
            double a = TAU64 * ((double)k + 0.5) / 4.;
            joiner_bar(s, "Steel", ALL3(d3(r * 0.86 * cos(a), r * 0.86 * sin(a), 0.045), d3(r * 0.86 * cos(a), r * 0.86 * sin(a), h * 0.36), d3(r * 0.86 * cos(a), r * 0.86 * sin(a), h * 0.67)), 0.0045, 10);
        }
        joiner_plate(s, "Panel", joiner_cut8(s->w.m, w, d, 0.04), h * 0.66, h * 0.66 + 0.045, 0.008, 0.003);
        D3s l1 = {0};
        for (size_t i2 = 0; i2 <= 16; i2++) {
            double a = PI64 * (double)i2 / 16.;
            PUSH(s->w.m, l1, d3(r * 0.72 * cos(a), 0., h * 0.66 + 0.035 + (h * 0.34 - 0.045) * sin(a)));
        }
        joiner_taper(s, "Dark", l1, (Curve){lamp_1, NULL}, 12);
    } else if (IS(p->kind, "lantern")) {
        // Four panes in an iron frame, a hood with a chimney, a ring to carry it by; a door in front.
        double x = r * 0.80;
        double z0 = 0.030, z1 = h * 0.60;
        joiner_soft_box(s, "Iron", d3(-r, -r, 0.), d3(r, r, 0.014), 0.006, 0.003);
        joiner_soft_box(s, "Iron", d3(-x - 0.006, -x - 0.006, 0.014), d3(x + 0.006, x + 0.006, z0), 0.002, 0.002);
        for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) {
            joiner_soft_box(s, "Iron", d3(sx * x - 0.006, sy * x - 0.006, z0), d3(sx * x + 0.006, sy * x + 0.006, z1), 0.001, 0.0012);
        }
        joiner_soft_box(s, "Iron", d3(-r * 0.98, -r * 0.98, z1), d3(r * 0.98, r * 0.98, z1 + 0.012), 0.004, 0.003);
        const struct { D2 f0; size_t f1; } of4[] = {{d2(0., x), 0}, {d2(-x, 0.), 1}, {d2(x, 0.), 1}};
        for (size_t i3 = 0; i3 < COUNT(of4); i3++) {
            D2 a = of4[i3].f0;
            size_t side = of4[i3].f1;
            if (side == 0) joiner_board(s, "Glass", d3(-x + 0.006, a.c[1] - 0.001, z0), d3(x - 0.006, a.c[1] + 0.001, z1));
            else joiner_board(s, "Glass", d3(a.c[0] - 0.001, -x + 0.006, z0), d3(a.c[0] + 0.001, x - 0.006, z1));
        }
        joiner_shell(s, "Iron", (D3Rows){(D3s[]){sq(r * 0.90, z1 + 0.012, s), sq(r * 0.86, z1 + 0.018, s), sq(r * 0.42, z1 + h * 0.15, s), sq(r * 0.38, z1 + h * 0.155, s)}, 4, 0});
        joiner_turned(s, "Iron", ALL_OF(d2(r * 0.30, z1 + h * 0.15), d2(r * 0.30, z1 + h * 0.19), d2(r * 0.42, z1 + h * 0.20), d2(r * 0.40, z1 + h * 0.212), d2(r * 0.16, z1 + h * 0.245), d2(r * 0.10, z1 + h * 0.262), d2(0., z1 + h * 0.265)), 20);
        double q = h * 0.055;
        D3s l5 = {0};
        for (size_t i6 = 0; i6 < 28; i6++) {
            double a = TAU64 * (double)i6 / 28.;
            PUSH(s->w.m, l5, d3(q * 1.1 * cos(a), 0., z1 + h * 0.265 + q * 0.92 + q * sin(a)));
        }
        joiner_hoop(s, "Iron", l5, 0.0034, 10);
        ShopMover m_ = {.name = TEXT("Door"), .at = d3(-x, -x, z0), .axis = d3(0., 0., -1.), .slides = false, .most = 110.};
        MOVES(s, m_) {
            joiner_framed(s, "Iron", d2(-x + 0.007, z0 + 0.002), d2(x - 0.007, z1 - 0.002), -x - 0.004, 0.006, 0.009);
            joiner_board(s, "Glass", d3(-x + 0.014, -x - 0.002, z0 + 0.010), d3(x - 0.014, -x, z1 - 0.010));
            ON(s, xf_at(d3(x - 0.012, -x - 0.004, (z0 + z1) / 2.), d3(90., 0., 0.))) {
                joiner_turned(s, "Brass", ALL_OF(d2(0.0035, 0.), d2(0.0035, 0.004), d2(0.006, 0.007), d2(0.005, 0.011), d2(0., 0.012)), 12);
            }
        }
        joiner_turned(s, "Iron", ALL_OF(d2(0.030, z0), d2(0.032, z0 + 0.004), d2(0.017, z0 + 0.006), d2(0.017, z0 + 0.018), d2(0.0155, z0 + 0.018), d2(0.0155, z0 + 0.008)), 20);
        lit_candle(s, 0., 0., z0 + 0.008, 0.0135, h * 0.24);
    } else if (IS(p->kind, "candle")) {
        // A stick with three arms, drip pans under each cup.
        const char *m_ = IS(p->style, "medieval") ? "Iron" : "Brass";
        joiner_turned(s, m_, ALL_OF(d2(0.060, 0.), d2(0.062, 0.004), d2(0.056, 0.010), d2(0.046, 0.014), d2(0.026, 0.022), d2(0.012, 0.036), d2(0.016, 0.044), d2(0.016, 0.050), d2(0.009, 0.058), d2(0.008, h * 0.36), d2(0.014, h * 0.385), d2(0.014, h * 0.41), d2(0.008, h * 0.43), d2(0.008, h * 0.54)), 32);
        double arm = w / 2. - 0.018;
        for (double sx = -1.; sx < 2.; sx += 2.) {
            joiner_taper(s, m_, curve_spline(s->w.m, ALL3(d3(0., 0., h * 0.40), d3(sx * arm * 0.45, 0., h * 0.33), d3(sx * arm * 0.92, 0., h * 0.38), d3(sx * arm, 0., h * 0.50)), false, 8), (Curve){lamp_2, NULL}, 12);
        }
        const struct { double f0; double f1; } of8[] = {{0., h * 0.54}, {-arm, h * 0.50}, {arm, h * 0.50}};
        for (size_t i7 = 0; i7 < COUNT(of8); i7++) {
            double x = of8[i7].f0, z = of8[i7].f1;
            ON(s, xf_move(d3(x, 0., z))) {
                joiner_turned(s, m_, ALL_OF(d2(0.006, 0.), d2(0.024, 0.003), d2(0.029, 0.007), d2(0.0285, 0.009), d2(0.022, 0.0065), d2(0.013, 0.006), d2(0.0135, 0.026), d2(0.0150, 0.028), d2(0.0118, 0.028), d2(0.0115, 0.010)), 26);
            }
            lit_candle(s, x, 0., z + 0.010, 0.0110, h * 0.40);
        }
    } else if (IS(p->kind, "ceiling") && IS(p->style, "medieval")) {
        // A cartwheel of candles on chains; it hangs down from z = height.
        double z = 0.10;
        size_t n = 40;
        for (size_t k = 0; k < 8; k++) {
            double a0 = TAU64 * (double)k / 8., a1 = TAU64 * (double)(k + 1) / 8.;
            size_t m_ = 7;
            D3Rows lines = {0};
            for (size_t i9 = 0; i9 <= m_; i9++) {
                double a = a0 + 0.004 + (a1 - a0 - 0.008) * (double)i9 / (double)m_;
                PUSH(s->w.m, lines, OWN3(s->w.m, lamp_ring(a, -0.028, r - 0.05, z), lamp_ring(a, -0.028, r, z), lamp_ring(a, 0.028, r, z), lamp_ring(a, 0.028, r - 0.05, z)));
            }
            joiner_shell(s, "Wood", lines);
        }
        lamp_hoop(s, r + 0.0005, 0.0035, n, z);
        for (size_t k = 0; k < 4; k++) {
            double a = TAU64 * (double)k / 4. + 0.2;
            double c = cos(a), q = sin(a);
            joiner_limb(s, "Wood", ALL3(d3(c * 0.04, q * 0.04, z), d3(c * (r - 0.045), q * (r - 0.045), z)), ALL_OF(d2(0.050, 0.040), d2(0.050, 0.040)), 0.2, d3(0., 0., 1.));
        }
        joiner_turned(s, "Wood", ALL_OF(d2(0.050, z - 0.055), d2(0.066, z - 0.045), d2(0.070, z - 0.02), d2(0.070, z + 0.03), d2(0.055, z + 0.045), d2(0.040, z + 0.055)), 30);
        joiner_turned(s, "Iron", ALL_OF(d2(0.0715, z + 0.008), d2(0.0735, z + 0.010), d2(0.0735, z + 0.024), d2(0.0715, z + 0.026)), 30);
        double top = h - 0.02;
        for (size_t k = 0; k < 4; k++) {
            double a = TAU64 * (double)k / 4. + 0.2 + PI64 / 4.;
            double c = cos(a), q = sin(a);
            joiner_chain(s, "Iron", d3(c * (r - 0.02), q * (r - 0.02), z + 0.036), d3(c * 0.018, q * 0.018, top - 0.11), 0.0036, 0.034);
            ON(s, xf_move(d3(c * (r - 0.02), q * (r - 0.02), z + 0.028))) {
                D3s l11 = {0};
                for (size_t i12 = 0; i12 < 16; i12++) {
                    double b = TAU64 * (double)i12 / 16.;
                    PUSH(s->w.m, l11, d3(0.011 * cos(b) * c, 0.011 * cos(b) * q, 0.006 + 0.011 * sin(b)));
                }
                joiner_hoop(s, "Iron", l11, 0.003, 8);
            }
        }
        D3s l13 = {0};
        for (size_t i14 = 0; i14 < 28; i14++) {
            double a = TAU64 * (double)i14 / 28.;
            PUSH(s->w.m, l13, d3(0.030 * cos(a), 0., top - 0.085 + 0.030 * sin(a)));
        }
        joiner_hoop(s, "Iron", l13, 0.0055, 12);
        joiner_chain(s, "Iron", d3(0., 0., top - 0.058), d3(0., 0., top), 0.0042, 0.038);
        size_t m_ = p->n > 0 ? (size_t)p->n : 8;
        for (size_t k = 0; k < m_; k++) {
            double a = TAU64 * (double)k / (double)m_;
            double c = (r - 0.026) * cos(a), q = (r - 0.026) * sin(a);
            ON(s, xf_move(d3(c, q, z + 0.028))) {
                joiner_turned(s, "Iron", ALL_OF(d2(0.010, 0.), d2(0.036, 0.002), d2(0.043, 0.008), d2(0.0425, 0.010), d2(0.034, 0.005), d2(0.016, 0.005), d2(0.0165, 0.020), d2(0.015, 0.020), d2(0.014, 0.006)), 24);
            }
            lit_candle(s, c, q, z + 0.032, 0.0145, 0.135);
        }
    } else if (IS(p->kind, "ceiling") && IS(p->style, "scifi")) {
        joiner_plate(s, "Panel", joiner_cut8(s->w.m, w, d, 0.05), h - 0.05, h, 0.002, 0.012);
        joiner_plate(s, "Dark", joiner_cut8(s->w.m, w - 0.05, d - 0.05, 0.04), h - 0.062, h - 0.048, 0., 0.003);
        joiner_plate(s, "Glow", joiner_cut8(s->w.m, w - 0.09, d - 0.09, 0.03), h - 0.066, h - 0.060, 0., 0.002);
        joiner_shines(s, d3(0., 0., h - 0.075), 90., false);
        for (double sx = -1.; sx < 2.; sx += 2.) {
            joiner_soft_box(s, "Steel", d3(sx * w * 0.25 - 0.004, -d / 2. + 0.03, h - 0.070), d3(sx * w * 0.25 + 0.004, d / 2. - 0.03, h - 0.060), 0.001, 0.001);
        }
    } else if (IS(p->kind, "ceiling")) {
        // Hangs from z = height.
        const char *m_ = IS(p->style, "worn") ? "Tin" : "Lacquer";
        D2s l15 = {0};
        D2s all16 = ALL_OF(d2(0.048, h), d2(0.050, h - 0.003), d2(0.046, h - 0.022), d2(0.014, h - 0.030), d2(0.006, h - 0.034));
        for (size_t i17 = all16.n; i17-- > 0; ) PUSH(s->w.m, l15, all16.p[i17]);
        joiner_turned(s, "Brass", l15, 28);
        joiner_bar(s, "Rubber", ALL3(d3(0., 0., h - 0.032), d3(0., 0., h * 0.6), d3(0., 0., 0.215)), 0.0032, 8);
        double z = 0.0;
        size_t n = 56;
        D2s prof = IS(p->style, "worn") ? OWN2(s->w.m, d2(r, z), d2(r * 0.97, z + 0.016), d2(r * 0.80, z + 0.060), d2(r * 0.40, z + 0.115), d2(r * 0.22, z + 0.140), d2(r * 0.20, z + 0.185)) : OWN2(s->w.m, d2(r, z), d2(r * 0.985, z + 0.05), d2(r * 0.90, z + 0.11), d2(r * 0.70, z + 0.165), d2(r * 0.42, z + 0.198), d2(r * 0.13, z + 0.210));
        D3Rows lines = side(0., prof, s, n);
        D3Rows all22 = side(0.0022, prof, s, n);
        for (size_t i23 = all22.n; i23-- > 0; ) PUSH(s->w.m, lines, all22.p[i23]);
        joiner_tube_of(s, m_, lines);
        joiner_turned(s, "Brass", ALL_OF(d2(r * 0.10, 0.180), d2(r * 0.21, 0.186), d2(r * 0.21, 0.214), d2(r * 0.12, 0.226), d2(0.006, 0.238)), 24);
        bulb(s, 0., 0., 0.165, 0.030, false, 55.);
    } else if (IS(p->kind, "wall") && IS(p->style, "medieval")) {
        // A torch in an iron bracket; the wall is y = depth / 2.
        double y = d / 2.;
        ON(s, xf_at(d3(0., y, h * 0.34), d3(90., 0., 0.))) {
            D2s o = OWN2(s->w.m, d2(-0.030, -0.10), d2(0., -0.135), d2(0.030, -0.10), d2(0.026, 0.), d2(0.030, 0.10), d2(0., 0.135), d2(-0.030, 0.10), d2(-0.026, 0.));
            joiner_plate(s, "Iron", o, 0., 0.006, 0.002, 0.);
        }
        const double of25[] = {h * 0.34 - 0.075, h * 0.34 + 0.075};
        for (size_t i24 = 0; i24 < COUNT(of25); i24++) { double z = of25[i24]; joiner_stud(s, "Iron", d3(0., y - 0.006, z), d3(0., -1., 0.), 0.008, 0.006); }
        double yy = y - 0.115, lean = 9.;
        const struct { double f0; double f1; } of27[] = {{h * 0.36, 0.030}, {h * 0.20, 0.026}};
        for (size_t i26 = 0; i26 < COUNT(of27); i26++) {
            double z = of27[i26].f0, q = of27[i26].f1;
            joiner_taper(s, "Iron", ALL3(d3(0., y - 0.005, z - 0.02), d3(0., y - 0.05, z - 0.012), d3(0., yy - (z - h * 0.28) * 0.16 + q, z)), (Curve){lamp_3, NULL}, 10);
            ON(s, xf_at(d3(0., yy - (z - h * 0.28) * 0.16, z), d3(lean, 0., 0.))) {
                D3s l28 = {0};
                for (size_t i29 = 0; i29 < 28; i29++) { double a = TAU64 * (double)i29 / 28.; PUSH(s->w.m, l28, d3(q * cos(a), q * sin(a), 0.)); }
                joiner_hoop(s, "Iron", l28, 0.0055, 10);
            }
        }
        ON(s, xf_at(d3(0., yy + 0.028, 0.), d3(lean, 0., 0.))) {
            joiner_taper(s, "Wood", ALL3(d3(0., 0., 0.02), d3(0., 0., h * 0.3), d3(0.002, 0., h * 0.62)), (Curve){lamp_4, NULL}, 14);
            D3s l30 = {0};
            for (size_t i31 = 0; i31 <= 16; i31++) PUSH(s->w.m, l30, d3(0., 0., h * 0.56 + h * 0.20 * (double)i31 / 16.));
            joiner_taper(s, "Sacking", l30, (Curve){lamp_5, NULL}, 18);
            const double of33[] = {h * 0.60, h * 0.68};
            for (size_t i32 = 0; i32 < COUNT(of33); i32++) {
                double z = of33[i32];
                D3s l34 = {0};
                for (size_t z2 = 0; z2 < 24; z2++) { double a = TAU64 * (double)z2 / 24.; PUSH(s->w.m, l34, d3(0.041 * cos(a), 0.041 * sin(a), z + 0.006 * cos(a))); }
                joiner_hoop(s, "Iron", l34, 0.0022, 6);
            }
            joiner_shines(s, d3(0., 0., h * 0.90), 45., true);
            const struct { double f0; double f1; double f2; } of36[] = {{0.3, 1., 0.}, {2.4, 0.72, 0.01}, {4.4, 0.66, 0.0}};
            for (size_t i35 = 0; i35 < COUNT(of36); i35++) {
                double a = of36[i35].f0, k = of36[i35].f1, up = of36[i35].f2;
                ON(s, xf_at(d3(0.013 * cos(a), 0.013 * sin(a), h * 0.755 + up), d3(sin(a) * -6., cos(a) * 6., 0.))) {
                    joiner_turned(s, "Flame", ALL_OF(d2(0.010 * k, 0.), d2(0.026 * k, 0.018 * k), d2(0.032 * k, 0.045 * k), d2(0.026 * k, 0.085 * k), d2(0.013 * k, 0.130 * k), d2(0.004 * k, 0.165 * k), d2(0., 0.185 * k)), 14);
                }
            }
        }
    } else if (IS(p->kind, "wall") && IS(p->style, "scifi")) {
        double y = d / 2.;
        ON(s, xf_at(d3(0., y, h / 2.), d3(90., 0., 0.))) {
            joiner_plate(s, "Panel", joiner_cut8(s->w.m, w, h, 0.035), 0., 0.045, 0.010, 0.);
            joiner_plate(s, "Dark", joiner_cut8(s->w.m, w - 0.04, h - 0.04, 0.026), 0.043, 0.050, 0.002, 0.);
            joiner_plate(s, "Glow", joiner_rr(s->w.m, w * 0.32, h * 0.62, 0.02, 6), 0.050, 0.056, 0.002, 0.);
        }
        joiner_shines(s, d3(0., y - 0.09, h / 2.), 30., false);
    } else if (IS(p->kind, "wall")) {
        double y = d / 2.;
        ON(s, xf_at(d3(0., y, 0.12), d3(90., 0., 0.))) {
            joiner_turned(s, "Brass", ALL_OF(d2(0.045, 0.), d2(0.047, 0.004), d2(0.040, 0.012), d2(0.016, 0.016)), 30);
        }
        joiner_taper(s, "Brass", curve_spline(s->w.m, ALL3(d3(0., y - 0.014, 0.12), d3(0., y - 0.07, 0.10), d3(0., y - 0.105, 0.125), d3(0., y - 0.105, 0.165)), false, 8), (Curve){lamp_6, NULL}, 12);
        ON(s, xf_move(d3(0., y - 0.105, 0.))) {
            bulb(s, 0., 0., 0.195, 0.022, true, 30.);
            ON(s, xf_move(d3(0., 0., 0.))) shade(s, w / 2., w * 0.32, h - 0.175, h);
        }
    } else if (IS(p->kind, "floor") && IS(p->style, "medieval")) {
        // A tall iron stand with a ring of candles.
        for (size_t k = 0; k < 3; k++) {
            double a = TAU64 * (double)k / 3. + 0.4;
            double c = cos(a), q = sin(a);
            joiner_taper(s, "Iron", curve_spline(s->w.m, ALL3(d3(0., 0., 0.30), d3(c * 0.05, q * 0.05, 0.20), d3(c * 0.15, q * 0.15, 0.09), d3(c * 0.205, q * 0.205, 0.012)), false, 8), (Curve){lamp_7, NULL}, 12);
            ON(s, xf_move(d3(c * 0.208, q * 0.208, 0.))) joiner_turned(s, "Iron", ALL_OF(d2(0.016, 0.), d2(0.018, 0.004), d2(0.012, 0.014), d2(0., 0.017)), 14);
        }
        // Its shaft twisted in the middle.
        double zt = h - 0.24;
        joiner_bar(s, "Iron", ALL3(d3(0., 0., 0.22), d3(0., 0., 0.45), d3(0., 0., 0.62)), 0.0105, 12);
        for (size_t k = 0; k < 4; k++) {
            double a0 = TAU64 * (double)k / 4.;
            D3s l37 = {0};
            for (size_t i38 = 0; i38 <= 30; i38++) {
                double t = (double)i38 / 30.;
                double a = a0 + TAU64 * 1.5 * t;
                double q = 0.006 + 0.012 * sin(PI64 * t);
                PUSH(s->w.m, l37, d3(q * cos(a), q * sin(a), 0.61 + 0.24 * t));
            }
            joiner_bar(s, "Iron", l37, 0.0048, 8);
        }
        joiner_bar(s, "Iron", ALL3(d3(0., 0., 0.84), d3(0., 0., 1.0), d3(0., 0., zt + 0.02)), 0.0105, 12);
        const double of40[] = {0.61, 0.85};
        for (size_t i39 = 0; i39 < COUNT(of40); i39++) {
            double z = of40[i39];
            ON(s, xf_move(d3(0., 0., z - 0.012))) joiner_turned(s, "Iron", ALL_OF(d2(0.012, 0.), d2(0.019, 0.006), d2(0.019, 0.018), d2(0.012, 0.024)), 16);
        }
        double q = r - 0.03;
        D3s l41 = {0};
        for (size_t i42 = 0; i42 < 48; i42++) { double a = TAU64 * (double)i42 / 48.; PUSH(s->w.m, l41, d3(q * cos(a), q * sin(a), zt)); }
        joiner_hoop(s, "Iron", l41, 0.0065, 10);
        for (size_t k = 0; k < 3; k++) {
            double a = TAU64 * (double)k / 3.;
            joiner_taper(s, "Iron", curve_spline(s->w.m, ALL3(d3(0.008 * cos(a), 0.008 * sin(a), zt - 0.12), d3(q * 0.5 * cos(a), q * 0.5 * sin(a), zt - 0.09), d3(q * cos(a), q * sin(a), zt)), false, 6), (Curve){lamp_8, NULL}, 10);
        }
        for (size_t k = 0; k < 6; k++) {
            double a = TAU64 * (double)k / 6.;
            ON(s, xf_move(d3(q * cos(a), q * sin(a), zt))) {
                joiner_turned(s, "Iron", ALL_OF(d2(0.006, 0.), d2(0.026, 0.006), d2(0.030, 0.011), d2(0.024, 0.0095), d2(0.014, 0.009), d2(0.0145, 0.026), d2(0.0128, 0.026), d2(0.0125, 0.012)), 24);
            }
            lit_candle(s, q * cos(a), q * sin(a), zt + 0.012, 0.0122, 0.145);
        }
        ON(s, xf_move(d3(0., 0., zt + 0.02))) {
            joiner_turned(s, "Iron", ALL_OF(d2(0.006, 0.), d2(0.026, 0.006), d2(0.030, 0.011), d2(0.024, 0.0095), d2(0.014, 0.009), d2(0.0145, 0.026), d2(0.0128, 0.026), d2(0.0125, 0.012)), 24);
        }
        lit_candle(s, 0., 0., zt + 0.032, 0.0122, 0.18);
    } else if ((IS(p->kind, "floor") && IS(p->style, "scifi")) || (IS(p->kind, "table") && IS(p->style, "scifi"))) {
        bool tall = IS(p->kind, "floor");
        joiner_plate(s, "Panel", joiner_cut8(s->w.m, r * 1.3, r * 1.3, r * 0.3), 0., 0.028, 0.006, 0.);
        joiner_plate(s, "Dark", joiner_cut8(s->w.m, r * 0.9, r * 0.9, r * 0.2), 0.028, 0.034, 0.002, 0.);
        double k = tall ? 1.25 : 1.0;
        joiner_limb(s, "Dark", ALL3(d3(r * 0.30, 0., 0.03), d3(r * 0.45, 0., h * 0.40), d3(r * 0.30, 0., h * 0.78), d3(-r * 0.10, 0., h * 0.95), d3(-r * 0.62, 0., h - 0.03)), ALL_OF(d2(0.030 * k, 0.040 * k), d2(0.026 * k, 0.034 * k), d2(0.026 * k, 0.030 * k), d2(0.028 * k, 0.026 * k), d2(0.034 * k, 0.020 * k)), 0.4, d3(0., 1., 0.));
        joiner_limb(s, "Glow", ALL3(d3(r * 0.18, 0., h * 0.905 - 0.004), d3(-r * 0.10, 0., h * 0.95 - 0.0145 * k), d3(-r * 0.60, 0., h - 0.0415 - 0.003 * k)), ALL_OF(d2(0.012 * k, 0.004), d2(0.012 * k, 0.004), d2(0.012 * k, 0.004)), 0.2, d3(0., 0., 1.));
        joiner_shines(s, d3(-r * 0.3, 0., h * 0.90), tall ? 60. : 25., false);
        joiner_turned(s, "Steel", ALL_OF(d2(0.012, 0.034), d2(0.012, 0.040), d2(0.009, 0.042)), 6);
    } else if (IS(p->kind, "floor")) {
        const char *m_ = IS(p->style, "worn") ? "Iron" : "Brass";
        joiner_turned(s, m_, ALL_OF(d2(0.140, 0.), d2(0.143, 0.004), d2(0.138, 0.013), d2(0.05, 0.020), d2(0.014, 0.030), d2(0.011, 0.045)), 48);
        joiner_bar(s, m_, ALL3(d3(0., 0., 0.03), d3(0., 0., h * 0.5), d3(0., 0., h - 0.25)), 0.0095, 16);
        ON(s, xf_move(d3(0., 0., h * 0.5))) joiner_turned(s, m_, ALL_OF(d2(0.0095, 0.), d2(0.014, 0.004), d2(0.014, 0.022), d2(0.0095, 0.026)), 20);
        bulb(s, 0., 0., h - 0.215, 0.030, true, 60.);
        if (IS(p->style, "worn")) {
            ON(s, xf_at(d3(0., 0., 0.), d3(1.4, 2.2, 0.))) shade(s, r, r * 0.55, h - 0.29, h);
        } else {
            shade(s, r, r * 0.82, h - 0.28, h);
        }
    } else if (IS(p->style, "medieval")) {
        // A dish with a ring to hold it by and one thick candle.
        joiner_turned(s, "Iron", ALL_OF(d2(0.045, 0.), d2(0.050, 0.002), d2(r * 0.90, 0.010), d2(r, 0.022), d2(r * 0.985, 0.0235), d2(r * 0.88, 0.0125), d2(0.050, 0.006), d2(0.019, 0.006), d2(0.0195, 0.030), d2(0.0215, 0.033), d2(0.0180, 0.033), d2(0.0175, 0.010)), 40);
        D3s l43 = {0};
        for (size_t i44 = 0; i44 < 22; i44++) {
            double a = TAU64 * (double)i44 / 22.;
            PUSH(s->w.m, l43, d3(r + 0.018 + 0.019 * cos(a), 0., 0.018 + 0.017 * sin(a)));
        }
        joiner_hoop(s, "Iron", l43, 0.0032, 10);
        lit_candle(s, 0., 0., 0.010, 0.0165, h * 0.80);
    } else {
        // A turned foot of glazed clay, or a brass one bent out of true.
        double zs = h * 0.52;
        if (IS(p->style, "worn")) {
            joiner_turned(s, "Brass", ALL_OF(d2(0.070, 0.), d2(0.073, 0.005), d2(0.064, 0.012), d2(0.030, 0.022), d2(0.018, 0.040), d2(0.026, 0.060), d2(0.034, 0.090), d2(0.028, 0.120), d2(0.014, 0.140), d2(0.012, zs - 0.05), d2(0.018, zs - 0.045), d2(0.018, zs - 0.035), d2(0.008, zs - 0.03), d2(0.008, zs)), 36);
        } else {
            joiner_turned(s, "Ceramic", ALL_OF(d2(0.045, 0.), d2(0.050, 0.004), d2(0.072, 0.040), d2(0.086, 0.085), d2(0.084, 0.130), d2(0.060, 0.175), d2(0.030, 0.200), d2(0.022, 0.212), d2(0.024, 0.218)), 44);
            joiner_turned(s, "Brass", ALL_OF(d2(0.020, 0.217), d2(0.024, 0.219), d2(0.024, 0.226), d2(0.010, 0.230), d2(0.0075, 0.234), d2(0.0075, zs)), 24);
        }
        bulb(s, 0., 0., zs + 0.040, 0.026, true, 35.);
        if (IS(p->style, "worn")) {
            ON(s, xf_at(d3(0.006, 0., 0.), d3(1.6, -2.5, 0.))) shade(s, r, r * 0.52, h - 0.215, h);
        } else {
            shade(s, r, r * 0.74, h - 0.215, h);
        }
    }
}
