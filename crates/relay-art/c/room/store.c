// What things are kept in: shelves, cupboards, drawers and chests. The C of src/world/room/store.rs.
#include "room/pieces.h"
D3 store_usual(Text what, Text kind, Text style) {
    if (IS(what, "shelf") && IS(kind, "wall")) return d3(1.10, 0.24, 0.40);
    else if (IS(what, "shelf") && IS(kind, "rack")) return d3(1.20, 0.45, 1.80);
    else if (IS(what, "shelf") && IS(style, "medieval")) return d3(1.20, 0.36, 2.00);
    else if (IS(what, "shelf")) return d3(1.10, 0.34, 1.95);
    else if (IS(kind, "wardrobe")) return d3(1.20, 0.60, 2.05);
    else if (IS(kind, "cabinet") && IS(style, "medieval")) return d3(1.40, 0.52, 1.50);
    else if (IS(kind, "cabinet")) return d3(1.60, 0.45, 0.78);
    else if (IS(kind, "drawers")) return d3(0.95, 0.48, 0.92);
    else if (IS(kind, "locker")) return d3(0.80, 0.50, 1.85);
    else return d3(1.05, 0.52, 0.58);
}
static const char *stuff(Text style) { return IS(style, "worn") ? "Painted" : IS(style, "scifi") ? "Panel" : "Wood"; }
/// What stands on a shelf besides books: a jar, a box, a bowl or a lying pile.
static void things(Shop *s, double x, double y, double z, double most_, Text style) {
    if (s->w.level > 1) return;
    size_t which = rolls_below(&s->w.d, 4);
    double k = FROM(s->w.d, 0.85, 1.15) * least(most_ / 0.30, 1.);
    ON(s, xf_move(d3(x, y, z + 0.0004))) {
        if (IS(style, "scifi") && (which == 0 || which == 1)) {
            joiner_plate(s, "Dark", joiner_cut8(s->w.m, 0.17 * k, 0.15 * k, 0.02), 0., 0.13 * k, 0.004, 0.003);
            ON(s, xf_at(d3(0., -0.075 * k, 0.085 * k), d3(90., 0., 0.))) joiner_plate(s, "Glow", joiner_rr(s->w.m, 0.08 * k, 0.005, 0.002, 2), 0., 0.0012, 0., 0.);
        } else if (IS(style, "scifi")) {
            joiner_turned(s, "Steel", ALL_OF(d2(0.040 * k, 0.), d2(0.046 * k, 0.004), d2(0.046 * k, 0.15 * k), d2(0.042 * k, 0.156 * k), d2(0.028 * k, 0.160 * k), d2(0.028 * k, 0.185 * k), d2(0.024 * k, 0.188 * k)), 28);
            joiner_turned(s, "Glow", ALL_OF(d2(0.0463 * k, 0.095 * k), d2(0.0468 * k, 0.097 * k), d2(0.0468 * k, 0.103 * k), d2(0.0463 * k, 0.105 * k)), 28);
        } else if (which == 0) {
            joiner_turned(s, "Clay", ALL_OF(d2(0.034 * k, 0.), d2(0.040 * k, 0.006), d2(0.062 * k, 0.05 * k), d2(0.068 * k, 0.09 * k), d2(0.058 * k, 0.135 * k), d2(0.036 * k, 0.165 * k), d2(0.034 * k, 0.178 * k), d2(0.044 * k, 0.190 * k), d2(0.043 * k, 0.194 * k), d2(0.032 * k, 0.186 * k), d2(0.028 * k, 0.17 * k), d2(0., 0.165 * k)), 32);
        } else if (which == 1) {
            double w = 0.20 * k, d = 0.14 * k, h = 0.10 * k;
            joiner_board(s, "Trim", d3(-w / 2., -d / 2., 0.), d3(w / 2., d / 2., h * 0.68));
            joiner_board(s, "Trim", d3(-w / 2. - 0.003, -d / 2. - 0.003, h * 0.69), d3(w / 2. + 0.003, d / 2. + 0.003, h));
            joiner_soft_box(s, "Brass", d3(-0.012, -d / 2. - 0.006, h * 0.52), d3(0.012, -d / 2., h * 0.82), 0.003, 0.0015);
        } else if (which == 2) {
            joiner_turned(s, "Clay", ALL_OF(d2(0.030 * k, 0.), d2(0.033 * k, 0.008), d2(0.030 * k, 0.012), d2(0.060 * k, 0.035 * k), d2(0.090 * k, 0.075 * k), d2(0.092 * k, 0.078 * k), d2(0.086 * k, 0.076 * k), d2(0.055 * k, 0.040 * k), d2(0., 0.026 * k)), 36);
        } else {
            double z2 = 0.;
            for (size_t i = 0; i < 3; i++) {
                double t = FROM(s->w.d, 0.020, 0.036), d = 0.15 + 0.01 * (double)(2 - i), h = 0.20 + 0.014 * (double)(2 - i);
                double a = FROM(s->w.d, -14., 14.);
                ON(s, xf_at(d3(0., 0., z2), d3(0., 0., a))) ON(s, xf_at(d3(0., 0., 0.), d3(0., 90., 0.))) { ON(s, xf_move(d3(-t, -d / 2., 0.))) { ON(s, xf_move(d3(0., 0., -h / 2.))) joiner_book(s, t, d, h); } }
                z2 += t + 0.0006;
            }
        }
    }
}
/// Fills a shelf: runs of books with a gap or a thing here and there.
static void fill_(Shop *s, double x0, double x1, double y, double z, double most_, double deep, const RRoomPiece *p) {
    if (p->fill <= 0.) return;
    bool books = !IS(p->style, "scifi") && !IS(p->kind, "rack");
    double x = x0 + 0.004;
    while (x < x1 - 0.10) {
        double run = least(FROM(s->w.d, 0.22, 0.46), x1 - x);
        double roll = NEXT(s->w.d);
        if (roll > p->fill) { x += run * 0.6; continue; }
        if (books && NEXT(s->w.d) < 0.74) {
            double full = x + run >= x1 - 0.12 && p->fill > 0.85 ? 1. : FROM(s->w.d, 0.80, 0.99);
            joiner_books(s, x, x + run, y, z, most_, deep, full);
            x += run + 0.006;
        } else {
            if (most_ > 0.12) things(s, x + 0.11, y + deep * 0.45, z, most_, p->style);
            x += 0.23;
        }
    }
}
static void wall_shelf(Shop *s, const RRoomPiece *p) {
    // It hangs on a wall at y = 0 with its foot at z = 0.
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double x = w / 2., y = d / 2.;
    const char *m_ = stuff(p->style);
    double t = IS(p->style, "medieval") ? 0.036 : 0.026;
    double z = h * 0.45;
    if (IS(p->style, "scifi")) {
        joiner_plate(s, "Panel", joiner_cut8(s->w.m, w, d, 0.03), z, z + t, 0.005, 0.005);
        joiner_soft_box(s, "Glow", d3(-x + 0.06, y - 0.020, z - 0.003), d3(x - 0.06, y - 0.010, z + 0.001), 0., 0.);
    } else {
        joiner_boards(s, m_, d3(-x, -y, z), d3(x, y, z + t), 1, IS(p->style, "medieval") ? 2 : 1, 0.002, 0.);
    }
    for (double sx = -1.; sx < 2.; sx += 2.) {
        double u = sx * (x - 0.15);
        if (IS(p->style, "medieval")) {
            D2s o = OWN2(s->w.m, d2(y, z), d2(y, 0.), d2(y - 0.034, 0.012), d2(y - 0.05, z * 0.38), d2(y - 0.09, z * 0.62), d2(-y + 0.045, z - 0.036), d2(-y + 0.03, z));
            ON(s, xf_at(d3(u - 0.018, 0., 0.), d3(90., 0., 90.))) joiner_plate(s, m_, o, 0., 0.036, 0.004, 0.004);
        } else if (IS(p->style, "worn")) {
            joiner_limb(s, "Iron", ALL3(d3(u, y - 0.003, 0.02), d3(u, y - 0.003, z - 0.002)), ALL_OF(d2(0.024, 0.005), d2(0.024, 0.005)), 0.2, d3(0., 1., 0.));
            joiner_limb(s, "Iron", ALL3(d3(u, y - 0.004, z - 0.003), d3(u, -y + 0.03, z - 0.003)), ALL_OF(d2(0.024, 0.005), d2(0.024, 0.005)), 0.2, d3(0., 0., 1.));
            joiner_limb(s, "Iron", ALL3(d3(u, y - 0.008, 0.045), d3(u, 0.01, 0.055), d3(u, -y + 0.055, z - 0.010)), ALL_OF(d2(0.012, 0.006), d2(0.012, 0.006), d2(0.012, 0.006)), 0.4, d3(1., 0., 0.));
        } else if (IS(p->style, "scifi")) {
            joiner_soft_box(s, "Dark", d3(u - 0.02, -y + 0.05, z - 0.035), d3(u + 0.02, y, z + 0.001), 0.004, 0.004);
        } else {
            joiner_bar(s, "Brass", ALL3(d3(u, y - 0.004, z - 0.10), d3(u, y - 0.02, z - 0.11), d3(u, -y + 0.05, z - 0.03), d3(u, -y + 0.035, z - 0.004)), 0.005, 12);
        }
    }
    fill_(s, -x + 0.02, x - 0.02, -y + 0.035, z + t, h - z - t, d - 0.05, p);
}
static void rack(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double x = w / 2., y = d / 2.;
    size_t n = p->n > 0 ? (size_t)p->n : 4;
    if (IS(p->style, "medieval")) {
        double l = 0.055;
        for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) {
            Cut cut1 = s->cut;
            cut1.bevel = 0.006;
            cut1.rough = 0.002;
            joiner_block(s, "Wood", d3(sx * (x - l / 2.) - l / 2., sy * (y - l / 2.) - l / 2., 0.), d3(sx * (x - l / 2.) + l / 2., sy * (y - l / 2.) + l / 2., h), cut1);
        }
        for (size_t k = 0; k < n; k++) {
            double z = 0.18 + (h - 0.30) * (double)k / (double)upper_n(n - 1, 1);
            for (double sx = -1.; sx < 2.; sx += 2.) {
                joiner_board(s, "Wood", d3(sx * (x - l / 2.) - 0.016, -y + l, z - 0.07), d3(sx * (x - l / 2.) + 0.016, y - l, z));
            }
            for (double sy = -1.; sy < 2.; sy += 2.) {
                joiner_board(s, "Wood", d3(-x + l, sy * (y - l / 2.) - 0.014, z - 0.06), d3(x - l, sy * (y - l / 2.) + 0.014, z));
            }
            joiner_boards(s, "Wood", d3(-x + 0.01, -y + 0.004, z), d3(x - 0.01, y - 0.004, z + 0.026), 1, 3, 0.006, 0.004);
            fill_(s, -x + l + 0.03, x - l - 0.03, -y + 0.09, z + 0.026, 0.30, d - 0.16, p);
        }
        return;
    }
    // Slotted angle and pressed shelves, bolted.
    const char *m_ = IS(p->style, "worn") ? "Iron" : "Steel";
    for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) {
        double a = sx * x, b = sy * y;
        double t = 0.0026;
        joiner_board(s, m_, d3(least(a, a - sx * 0.036), least(b, b - sy * t), 0.), d3(most(a, a - sx * 0.036), most(b, b - sy * t), h));
        joiner_board(s, m_, d3(least(a, a - sx * t), least(b, b - sy * 0.036), 0.), d3(most(a, a - sx * t), most(b, b - sy * 0.036), h));
    }
    for (size_t k = 0; k < n; k++) {
        double z = 0.12 + (h - 0.16) * (double)k / (double)upper_n(n - 1, 1);
        double f = 0.0035;
        joiner_soft_box(s, m_, d3(-x + f, -y + f, z - 0.002), d3(x - f, y - f, z), 0.001, 0.0006);
        for (double sy = -1.; sy < 2.; sy += 2.) {
            joiner_board(s, m_, d3(-x + f, sy * (y - f - 0.001) - 0.001, z - 0.032), d3(x - f, sy * (y - f - 0.001) + 0.001, z - 0.001));
            for (double sx = -1.; sx < 2.; sx += 2.) ON(s, xf_at(d3(sx * (x - 0.019), sy * y, z - 0.016), d3(sy < 0. ? 90. : -90., 0., 0.))) {
                joiner_turned(s, "Steel", ALL_OF(d2(0.0085, 0.), d2(0.0085, 0.004), d2(0.007, 0.0055)), 6);
            }
        }
        for (double sx = -1.; sx < 2.; sx += 2.) {
            joiner_board(s, m_, d3(sx * (x - f - 0.001) - 0.001, -y + f, z - 0.032), d3(sx * (x - f - 0.001) + 0.001, y - f, z - 0.001));
        }
        if (k + 1 < n) fill_(s, -x + 0.05, x - 0.05, -y + 0.05, z, (h - 0.16) / (double)(n - 1) - 0.07, d - 0.10, p);
    }
}
static D2 q(double a, double b, double hinge, double toward) { return d2(hinge - toward * a, b); }
/// A door over x and z whose front is at `y`, hinged at its left (`side` 1: its right).
void store_door(Shop *s, Text name, const char *mat, D2 x, D2 z, double y, double side, Text how) {
    double hinge = side < 0. ? x.c[0] : x.c[1];
    ShopMover m_ = {.name = name, .at = d3(hinge, y, z.c[0]), .axis = d3(0., 0., -copysign(1., side) * -1.), .slides = false, .most = 105.};
    double w = x.c[1] - x.c[0], h = z.c[1] - z.c[0];
    double c = (x.c[0] + x.c[1]) / 2., zc = (z.c[0] + z.c[1]) / 2.;
    double far_ = side < 0. ? x.c[1] : x.c[0];
    double toward = side < 0. ? -1. : 1.;
    MOVES(s, m_) {
        if (IS(how, "old")) {
            double r = within(w * 0.17, 0.045, 0.085);
            double t = 0.026;
            joiner_framed(s, mat, d2(x.c[0], z.c[0]), d2(x.c[1], z.c[1]), y, t, r);
            size_t n = h > 1.3 ? 2 : 1;
            if (n == 2) {
                double zz = z.c[0] + h * 0.46;
                joiner_board(s, mat, d3(x.c[0] + r, y + 0.001, zz - r / 2.), d3(x.c[1] - r, y + t - 0.001, zz + r / 2.));
                seat_fielded(s, mat, d2(x.c[0] + r, z.c[0] + r), d2(x.c[1] - r, zz - r / 2.), y + 0.010, 0.010);
                seat_fielded(s, mat, d2(x.c[0] + r, zz + r / 2.), d2(x.c[1] - r, z.c[1] - r), y + 0.010, 0.010);
            } else {
                seat_fielded(s, mat, d2(x.c[0] + r, z.c[0] + r), d2(x.c[1] - r, z.c[1] - r), y + 0.010, 0.010);
            }
            // Straps of iron with a point at their end, nailed on.
            const double of2[] = {z.c[0] + r * 0.5, z.c[1] - r * 0.5};
            for (size_t i1 = 0; i1 < COUNT(of2); i1++) {
                double zz = of2[i1];
                double l = w * 0.52;
                D2s o = OWN2(s->w.m, q(0., -0.017, hinge, toward), q(l * 0.70, -0.010, hinge, toward), q(l * 0.78, -0.020, hinge, toward), q(l * 0.86, -0.014, hinge, toward), q(l, 0., hinge, toward), q(l * 0.86, 0.014, hinge, toward), q(l * 0.78, 0.020, hinge, toward), q(l * 0.70, 0.010, hinge, toward), q(0., 0.017, hinge, toward));
                if (toward > 0.) reversed_D2s(o);
                ON(s, xf_at(d3(0., y, zz), d3(90., 0., 0.))) joiner_plate(s, "Iron", o, 0., 0.0035, 0.001, 0.);
                const double of4[] = {0.10, 0.38, 0.62, 0.84};
                for (size_t i3 = 0; i3 < COUNT(of4); i3++) {
                    double a = of4[i3];
                    joiner_stud(s, "Iron", d3(hinge - toward * l * a, y - 0.0035, zz), d3(0., -1., 0.), 0.0055, 0.004);
                }
                ON(s, xf_move(d3(hinge, y - 0.004, zz - 0.022))) {
                    joiner_turned(s, "Iron", ALL_OF(d2(0.0075, 0.), d2(0.0082, 0.002), d2(0.0082, 0.042), d2(0.0075, 0.044)), 12);
                }
            }
            ON(s, xf_move(d3(far_ + toward * r * 0.5, 0., 0.))) desk_pull(s, TEXT("old"), 0., y, zc, 0.1);
        } else if (IS(how, "worn")) {
            double r = 0.060;
            joiner_framed(s, mat, d2(x.c[0], z.c[0]), d2(x.c[1], z.c[1]), y, 0.020, r);
            joiner_board(s, mat, d3(x.c[0] + r - 0.002, y + 0.009, z.c[0] + r - 0.002), d3(x.c[1] - r + 0.002, y + 0.016, z.c[1] - r + 0.002));
            ON(s, xf_at(d3(far_ + toward * 0.030, y, zc), d3(90., 0., 0.))) {
                joiner_turned(s, "Iron", ALL_OF(d2(0.009, 0.), d2(0.0065, 0.004), d2(0.0065, 0.012), d2(0.015, 0.018), d2(0.0165, 0.024), d2(0.012, 0.029), d2(0., 0.031)), 18);
            }
            const double of6[] = {z.c[0] + 0.09, z.c[1] - 0.09};
            for (size_t i5 = 0; i5 < COUNT(of6); i5++) {
                double zz = of6[i5];
                ON(s, xf_move(d3(hinge, y - 0.002, zz - 0.03))) {
                    joiner_turned(s, "Iron", ALL_OF(d2(0.0045, 0.), d2(0.005, 0.002), d2(0.005, 0.058), d2(0.0045, 0.060)), 10);
                }
            }
        } else if (IS(how, "scifi")) {
            D2s o = joiner_cut8(s->w.m, w, h, least(w * 0.10, 0.045));
            ON(s, xf_at(d3(c, y, zc), d3(90., 0., 0.))) {
                joiner_plate(s, mat, o, -0.026, 0., 0.006, 0.002);
                D2s q = joiner_cut8(s->w.m, w - 0.07, h - 0.09, least(w * 0.08, 0.035));
                joiner_plate(s, mat, q, -0.004, 0.0045, 0.002, 0.);
            }
            ON(s, xf_at(d3(far_ + toward * 0.075, y - 0.0045, zc), d3(90., 0., 0.))) {
                joiner_plate(s, "Dark", joiner_cut8(s->w.m, 0.034, 0.17, 0.01), 0., 0.004, 0.0015, 0.);
                joiner_plate(s, "Glow", joiner_rr(s->w.m, 0.004, 0.10, 0.0015, 2), 0.004, 0.0052, 0., 0.);
            }
        } else {
            D2s o = joiner_rr(s->w.m, w, h, 0.0015, 1);
            ON(s, xf_at(d3(c, y, zc), d3(90., 0., 0.))) joiner_plate(s, mat, o, -0.019, 0., 0.0014, 0.001);
            ON(s, xf_at(d3(far_ + toward * 0.030, y, zc), d3(90., 0., 0.))) {
                joiner_turned(s, "Brass", ALL_OF(d2(0.0085, 0.), d2(0.0085, 0.0015), d2(0.005, 0.003), d2(0.005, 0.014), d2(0.0105, 0.018), d2(0.0115, 0.022), d2(0.0085, 0.0255), d2(0., 0.026)), 20);
            }
        }
    }
}
static double bookcase_1(const void *of_, double q) { (void)of_; return 0.055 * pow(sin(PI64 * q), 0.4) - 0.0; }
static double bookcase_2(const void *of_, double none0) { (void)of_; (void)none0; return 0.095; }
struct bookcase_3 { double h; };
static double bookcase_3(const void *of, double q) { const struct bookcase_3 *o = of; return o->h - 0.12 + 0.045 * pow(fabs(sin(3. * PI64 * q)), 0.7); }
struct bookcase_4 { double h; };
static double bookcase_4(const void *of, double none0) { const struct bookcase_4 *o = of; (void)none0; return o->h - 0.064; }
static void bookcase(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double x = w / 2., y = d / 2.;
    const char *m_ = stuff(p->style);
    size_t n = p->n > 0 ? (size_t)p->n : many_of(most(round((h - 0.1) / 0.36), 1.));
    if (IS(p->style, "medieval")) {
        double t = 0.036;
        for (double sx = -1.; sx < 2.; sx += 2.) {
            double a = sx < 0. ? -x : x - t, b = sx < 0. ? -x + t : x;
            joiner_boards(s, m_, d3(a, -y, 0.), d3(b, y, h - 0.05), 1, 2, 0.002, 0.);
        }
        joiner_boards(s, m_, d3(-x + t, y - 0.018, 0.08), d3(x - t, y, h - 0.05), 0, 6, 0.004, 0.);
        // A cornice in three steps.
        const struct { double f0; double f1; double f2; } of3[] = {{0.010, h - 0.066, h - 0.045}, {0.026, h - 0.045, h - 0.022}, {0.042, h - 0.022, h}};
        for (size_t i2 = 0; i2 < COUNT(of3); i2++) {
            double o = of3[i2].f0, z0 = of3[i2].f1, z1 = of3[i2].f2;
            joiner_soft_box(s, m_, d3(-x - o, -y - o, z0), d3(x + o, y, z1), 0.002, 0.005);
        }
        seat_shaped(s, m_, -x + t, x - t, -y + 0.004, 0.020, (Curve){bookcase_1, NULL}, (Curve){bookcase_2, NULL});
        seat_shaped(s, m_, -x + t, x - t, -y + 0.004, 0.018, (Curve){bookcase_3, &(struct bookcase_3){h}}, (Curve){bookcase_4, &(struct bookcase_4){h}});
        for (size_t k = 0; k < n; k++) {
            double z = 0.095 + (h - 0.17) * (double)k / (double)n;
            joiner_boards(s, m_, d3(-x + t - 0.001, -y + 0.008, z), d3(x - t + 0.001, y - 0.018, z + 0.028), 1, 2, 0.002, 0.);
            // Its tenons come through the sides, with a peg in each.
            for (double sx = -1.; sx < 2.; sx += 2.) {
                const double of5[] = {-y * 0.5, y * 0.4};
                for (size_t i4 = 0; i4 < COUNT(of5); i4++) {
                    double yy = of5[i4];
                    joiner_board(s, "Trim", d3(sx * (x + 0.006) - 0.009, yy - 0.028, z + 0.002), d3(sx * (x + 0.006) + 0.009, yy + 0.028, z + 0.026));
                }
            }
            fill_(s, -x + t + 0.004, x - t - 0.004, -y + 0.045, z + 0.028, (h - 0.17) / (double)n - 0.05, d - 0.10, p);
        }
    } else if (IS(p->style, "modern")) {
        // A steel ladder at each side, thick shelves let in, a bay here and there closed.
        double r = 0.020;
        for (double sx = -1.; sx < 2.; sx += 2.) {
            for (double sy = -1.; sy < 2.; sy += 2.) {
                joiner_soft_box(s, "Steel", d3(sx * (x - r / 2.) - r / 2., sy * (y - r / 2.) - r / 2., 0.), d3(sx * (x - r / 2.) + r / 2., sy * (y - r / 2.) + r / 2., h), 0.002, 0.0015);
            }
            for (size_t k = 0; k <= n; k++) {
                double z = 0.06 + (h - 0.08) * (double)k / (double)n;
                joiner_soft_box(s, "Steel", d3(sx * (x - r / 2.) - r / 2., -y + r, z - 0.026), d3(sx * (x - r / 2.) + r / 2., y - r, z - 0.006), 0.001, 0.001);
            }
        }
        for (size_t k = 0; k <= n; k++) {
            double z = 0.06 + (h - 0.08) * (double)k / (double)n;
            joiner_soft_box(s, m_, d3(-x + r + 0.001, -y + 0.004, z - 0.028), d3(x - r - 0.001, y - 0.004, z), 0.002, 0.0015);
            if (k == n) break;
            double up = (h - 0.08) / (double)n;
            double a = -x + r + 0.004, b = x - r - 0.004;
            if (k % 2 == 1) {
                double u = x * 0.18;
                joiner_soft_box(s, m_, d3(u, -y + 0.014, z), d3(u + 0.018, y - 0.004, z + up - 0.028), 0.001, 0.001);
                if (k == 1) {
                    joiner_board(s, m_, d3(u + 0.018, y - 0.014, z), d3(b, y - 0.006, z + up - 0.028));
                    double q = u + 0.019, e = b - 0.001;
                    store_door(s, TEXT("Door"), m_, d2(q, e), d2(z + 0.002, z + up - 0.030), -y + 0.014, 1., TEXT("modern"));
                    b = u;
                }
            } else if (k > 0) {
                double u = -x * 0.30;
                joiner_soft_box(s, m_, d3(u - 0.018, -y + 0.014, z), d3(u, y - 0.004, z + up - 0.028), 0.001, 0.001);
                fill_(s, a, u - 0.02, -y + 0.05, z, up - 0.05, d - 0.09, p);
                a = u + 0.004;
            }
            fill_(s, a, b, -y + 0.05, z, up - 0.05, d - 0.09, p);
        }
        for (double sx = -1.; sx < 2.; sx += 2.) {
            joiner_bar(s, "Steel", ALL3(d3(-sx * (x - r), y - 0.006, 0.07), d3(0., y - 0.006, h * 0.5), d3(sx * (x - r), y - 0.006, h - 0.06)), 0.003, 8);
        }
    } else if (IS(p->style, "worn")) {
        // Painted deal, a shelf down at one end.
        double t = 0.022;
        for (double sx = -1.; sx < 2.; sx += 2.) {
            double a = sx < 0. ? -x : x - t, b = sx < 0. ? -x + t : x;
            joiner_board(s, m_, d3(a, -y, 0.), d3(b, y, h - t));
        }
        joiner_soft_box(s, m_, d3(-x - 0.014, -y - 0.014, h - t), d3(x + 0.014, y, h), 0.003, 0.005);
        joiner_board(s, m_, d3(-x + t, -y + 0.004, 0.), d3(x - t, -y + 0.022, 0.085));
        for (size_t k = 0; k < 7; k++) {
            if (k == 4) continue;
            double a = -x + t + (w - 2. * t) * (double)k / 7., b = -x + t + (w - 2. * t) * (double)(k + 1) / 7.;
            joiner_board(s, m_, d3(a + 0.0015, y - 0.012, 0.05), d3(b - 0.0015, y - 0.002, h - t));
        }
        for (size_t k = 0; k < n; k++) {
            double z = 0.085 + (h - 0.12) * (double)k / (double)n;
            double up = (h - 0.12) / (double)n;
            bool down = k == n - 2 && n > 2;
            double tip = down ? 7.5 : 0.;
            ON(s, xf_at(d3(-x + t, 0., z), d3(0., tip, 0.))) {
                joiner_board(s, m_, d3(0.001, -y + 0.004, 0.), d3(w - 2. * t - 0.001 - (down ? 0.012 : 0.), y - 0.012, 0.020));
            }
            for (double sx = -1.; sx < 2.; sx += 2.) {
                if (!(down && sx > 0.)) {
                    double u = sx * (x - t - 0.009);
                    joiner_board(s, m_, d3(u - 0.009, -y + 0.02, z - 0.020), d3(u + 0.009, y - 0.02, z - 0.0005));
                }
            }
            if (!down) fill_(s, -x + t + 0.004, x - t - 0.004, -y + 0.05, z + 0.020, up - (k + 2 == n ? 0.19 : 0.05), d - 0.09, p);
        }
    } else {
        // Bays let into a shell, lit from above.
        double t = 0.05;
        D2s o = joiner_cut8(s->w.m, w, h, 0.07);
        D2s back = {0};
        for (size_t i6 = 0; i6 < o.n; i6++) PUSH(s->w.m, back, d2(o.p[i6].c[0], o.p[i6].c[1] + h / 2.));
        ON(s, xf_at(d3(0., y - 0.02, 0.), d3(90., 0., 0.))) joiner_plate(s, "Dark", back, -0.02, 0.012, 0.002, 0.002);
        for (double sx = -1.; sx < 2.; sx += 2.) {
            D2s side = OWN2(s->w.m, d2(-y + 0.03, 0.), d2(y - 0.02, 0.), d2(y - 0.02, h), d2(-y + 0.05, h), d2(-y, h - 0.05), d2(-y, 0.08));
            ON(s, xf_at(d3(sx < 0. ? -x : x - t, 0., 0.), d3(90., 0., 90.))) joiner_plate(s, m_, side, 0., t, 0.008, 0.008);
            const double of8[] = {0.13, h - 0.13};
            for (size_t i7 = 0; i7 < COUNT(of8); i7++) {
                double z = of8[i7];
                ON(s, xf_at(d3(sx * (x - t / 2.), -y, z), d3(90., 0., 0.))) {
                    joiner_turned(s, "Steel", ALL_OF(d2(0.009, 0.), d2(0.009, 0.003), d2(0.0075, 0.0045), d2(0.0045, 0.0045), d2(0.0045, 0.0015)), 6);
                }
            }
        }
        for (size_t k = 0; k <= n; k++) {
            double z = 0.075 + (h - 0.13) * (double)k / (double)n;
            joiner_soft_box(s, m_, d3(-x + t - 0.001, -y + 0.012, z - 0.022), d3(x - t + 0.001, y - 0.020, z), 0.002, 0.004);
            if (k > 0) joiner_soft_box(s, "Glow", d3(-x + t + 0.05, -y + 0.045, z - 0.0255), d3(x - t - 0.05, -y + 0.055, z - 0.0215), 0., 0.);
            if (k < n) fill_(s, -x + t + 0.03, x - t - 0.03, -y + 0.07, z, (h - 0.13) / (double)n - 0.06, d - 0.13, p);
        }
        joiner_board(s, "Dark", d3(-x + t, -y + 0.05, 0.), d3(x - t, y - 0.02, 0.055));
    }
}
static Text how(Text style) { return IS(style, "medieval") ? TEXT("old") : style; }
struct wardrobe_1 { double z1; };
static double wardrobe_1(const void *of, double none0) { const struct wardrobe_1 *o = of; (void)none0; return o->z1 + 0.022; }
struct wardrobe_2 { double z1; };
static double wardrobe_2(const void *of, double q) { const struct wardrobe_2 *o = of; return o->z1 + 0.030 + 0.045 * raised(sin(PI64 * q), 3); }
static void wardrobe(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double x = w / 2., y = d / 2.;
    const char *m_ = stuff(p->style);
    Text h0 = how(p->style);
    double t = IS(p->style, "medieval") ? 0.030 : IS(p->style, "scifi") ? 0.030 : 0.020;
    double z0, z1;
    if (IS(p->style, "medieval")) {
        z0 = 0.13;
        z1 = h - 0.085;
    } else if (IS(p->style, "modern")) {
        z0 = 0.14;
        z1 = h - 0.02;
    } else if (IS(p->style, "worn")) {
        z0 = 0.10;
        z1 = h - 0.05;
    } else {
        z0 = 0.075;
        z1 = h - 0.03;
    }
    // The case: sides, floor, back, a shelf for hats and a rail for hangers.
    for (double sx = -1.; sx < 2.; sx += 2.) {
        double a = sx < 0. ? -x : x - t, b = sx < 0. ? -x + t : x;
        if (IS(p->style, "medieval")) joiner_boards(s, m_, d3(a, -y + 0.03, z0), d3(b, y, z1), 1, 2, 0.002, 0.);
        else joiner_board(s, m_, d3(a, -y + 0.022, z0), d3(b, y, z1));
    }
    joiner_board(s, m_, d3(-x + t, -y + 0.024, z0), d3(x - t, y - 0.012, z0 + t));
    joiner_boards(s, m_, d3(-x + t, y - 0.014, z0), d3(x - t, y - 0.002, z1), 0, IS(p->style, "medieval") ? 7 : 1, 0.003, 0.);
    joiner_board(s, m_, d3(-x + t, -y + 0.05, z1 - 0.30), d3(x - t, y - 0.014, z1 - 0.28));
    joiner_bar(s, IS(p->style, "medieval") ? "Wood" : "Steel", ALL3(d3(-x + t, 0.02, z1 - 0.36), d3(0., 0.02, z1 - 0.36), d3(x - t, 0.02, z1 - 0.36)), 0.0125, 14);
    D2 doors = d2(z0 + 0.004, z1 - 0.004);
    if (IS(p->style, "medieval")) {
        const struct { double f0; double f1; double f2; } of2[] = {{0.012, z1, z1 + 0.022}, {0.030, z1 + 0.022, z1 + 0.052}, {0.048, z1 + 0.052, h}};
        for (size_t i1 = 0; i1 < COUNT(of2); i1++) {
            double o = of2[i1].f0, a = of2[i1].f1, b = of2[i1].f2;
            joiner_soft_box(s, m_, d3(-x - o, -y - o, a), d3(x + o, y, b), 0.002, 0.006);
        }
        joiner_soft_box(s, m_, d3(-x - 0.016, -y - 0.010, z0 - 0.045), d3(x + 0.016, y, z0), 0.002, 0.006);
        for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) ON(s, xf_move(d3(sx * (x - 0.05), sy * (y - 0.055), 0.))) {
            joiner_turned(s, m_, ALL_OF(d2(0.028, 0.), d2(0.040, 0.012), d2(0.044, 0.035), d2(0.036, 0.058), d2(0.026, 0.068), d2(0.036, 0.075), d2(0.036, z0 - 0.044)), 24);
        }
        const double of4[] = {-x + 0.02, 0., x - 0.02};
        for (size_t i3 = 0; i3 < COUNT(of4); i3++) {
            double u = of4[i3];
            joiner_block(s, m_, d3(u - 0.024, -y - 0.004, z0), d3(u + 0.024, -y + 0.030, z1), cut_bevel(s->cut, 0.004));
        }
        const struct { double f0; double f1; double f2; } of7[] = {{-x + 0.046, -0.026, -1.}, {0.026, x - 0.046, 1.}};
        for (size_t i6 = 0; i6 < COUNT(of7); i6++) {
            size_t k = i6;
            double a = of7[i6].f0, b = of7[i6].f1, side = of7[i6].f2;
            const char *const of8[] = {"L", "R"};
            store_door(s, joiner_say(s->w.m, "Door%s", of8[k]), m_, d2(a, b), d2(z0 + 0.004, z1 - 0.004), -y, side, h0);
        }
        return;
    } else if (IS(p->style, "modern")) {
        joiner_soft_box(s, m_, d3(-x, -y + 0.020, z1), d3(x, y, h), 0.002, 0.002);
        for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) {
            joiner_limb(s, m_, ALL3(d3(sx * (x - 0.06), sy * (y - 0.07), 0.), d3(sx * (x - 0.09), sy * (y - 0.10), z0 + 0.002)), ALL_OF(d2(0.020, 0.020), d2(0.036, 0.036)), 1., d3(0., 1., 0.));
        }
    } else if (IS(p->style, "worn")) {
        joiner_soft_box(s, m_, d3(-x - 0.020, -y - 0.012, z1), d3(x + 0.020, y, z1 + 0.022), 0.002, 0.006);
        seat_shaped(s, m_, -x - 0.006, x + 0.006, -y + 0.004, 0.020, (Curve){wardrobe_1, &(struct wardrobe_1){z1}}, (Curve){wardrobe_2, &(struct wardrobe_2){z1}});
        joiner_board(s, m_, d3(-x + 0.02, -y + 0.026, 0.), d3(x - 0.02, -y + 0.044, z0));
        for (double sx = -1.; sx < 2.; sx += 2.) joiner_board(s, m_, d3(sx * (x - 0.011) - 0.010, -y + 0.026, 0.), d3(sx * (x - 0.011) + 0.010, y, z0));
        // A deep drawer under its doors.
        doors.c[0] = z0 + 0.25;
        joiner_board(s, m_, d3(-x + t, -y + 0.024, z0 + 0.226), d3(x - t, y - 0.02, z0 + 0.244));
        desk_drawer(s, TEXT("Drawer"), m_, d2(-x + 0.004, x - 0.004), d2(z0 + 0.012, z0 + 0.236), -y + 0.022, d - 0.10, TEXT("worn"));
    } else {
        joiner_soft_box(s, "Dark", d3(-x + 0.03, -y + 0.05, 0.), d3(x - 0.03, y - 0.03, z0), 0.004, 0.002);
        joiner_soft_box(s, m_, d3(-x, -y + 0.015, z1), d3(x, y, h), 0.004, 0.006);
        joiner_soft_box(s, "Glow", d3(-x + 0.08, -y + 0.012, z1 + 0.012), d3(x - 0.08, -y + 0.016, z1 + 0.018), 0., 0.);
        joiner_soft_box(s, "Glow", d3(-x + t + 0.05, -y + 0.06, z1 - 0.004), d3(x - t - 0.05, -y + 0.075, z1), 0., 0.);
    }
    double gap = 0.002;
    double y0_ = IS(p->style, "scifi") ? -y : -y + 0.002;
    const struct { double f0; double f1; double f2; } of11[] = {{-x + gap, -gap, -1.}, {gap, x - gap, 1.}};
    for (size_t i10 = 0; i10 < COUNT(of11); i10++) {
        size_t k = i10;
        double a = of11[i10].f0, b = of11[i10].f1, side = of11[i10].f2;
        const char *const of12[] = {"L", "R"};
        store_door(s, joiner_say(s->w.m, "Door%s", of12[k]), m_, d2(a, b), doors, y0_, side, h0);
    }
}
static double drawers_1(const void *of_, double q) { (void)of_; return 0.075 * pow(sin(PI64 * q), 0.35); }
struct drawers_2 { double z0; };
static double drawers_2(const void *of, double none0) { const struct drawers_2 *o = of; (void)none0; return o->z0; }
static void drawers(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double x = w / 2., y = d / 2.;
    const char *m_ = stuff(p->style);
    double t = 0.022;
    Text hh = how(p->style);
    double z0 = (IS(p->style, "medieval") || IS(p->style, "worn")) ? 0.11 : IS(p->style, "modern") ? 0.15 : 0.07;
    if (IS(p->style, "medieval")) {
        for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) ON(s, xf_move(d3(sx * (x - 0.045), sy * (y - 0.045), 0.))) {
            joiner_turned(s, m_, ALL_OF(d2(0.026, 0.), d2(0.036, 0.010), d2(0.040, 0.034), d2(0.032, 0.058), d2(0.024, 0.066), d2(0.034, 0.074), d2(0.034, z0 + 0.002)), 22);
        }
    } else if (IS(p->style, "worn")) {
        for (double sx = -1.; sx < 2.; sx += 2.) joiner_board(s, m_, d3(sx * (x - 0.012) - 0.011, -y + 0.01, 0.), d3(sx * (x - 0.012) + 0.011, y, z0));
        seat_shaped(s, m_, -x + 0.024, x - 0.024, -y + 0.014, 0.018, (Curve){drawers_1, NULL}, (Curve){drawers_2, &(struct drawers_2){z0}});
    } else if (IS(p->style, "modern")) {
        for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) {
            joiner_limb(s, m_, ALL3(d3(sx * (x - 0.03), sy * (y - 0.03), 0.), d3(sx * (x - 0.07), sy * (y - 0.07), z0 + 0.002)), ALL_OF(d2(0.018, 0.018), d2(0.036, 0.036)), 1., d3(0., 1., 0.));
        }
    } else {
        joiner_soft_box(s, "Dark", d3(-x + 0.04, -y + 0.05, 0.), d3(x - 0.04, y - 0.03, z0), 0.003, 0.002);
    }
    for (double sx = -1.; sx < 2.; sx += 2.) {
        double a = sx < 0. ? -x : x - t, b = sx < 0. ? -x + t : x;
        joiner_board(s, m_, d3(a, -y + 0.004, z0), d3(b, y, h - t));
    }
    joiner_board(s, m_, d3(-x + t, -y + 0.006, z0), d3(x - t, y - 0.01, z0 + t));
    joiner_board(s, m_, d3(-x + t, y - 0.012, z0 + t), d3(x - t, y - 0.002, h - t));
    double o = (IS(p->style, "medieval") || IS(p->style, "worn")) ? 0.018 : 0.;
    if (IS(p->style, "medieval")) joiner_boards(s, m_, d3(-x - o, -y - o, h - 0.030), d3(x + o, y, h), 1, 3, 0.002, 0.);
    else joiner_soft_box(s, m_, d3(-x - o, -y - o + 0.002, h - t), d3(x + o, y, h), 0.003, 0.004);
    size_t n = p->n > 0 ? (size_t)p->n : 4;
    Reals share_ = {0};
    for (size_t i1 = 0; i1 < n; i1++) PUSH(s->w.m, share_, 1.25 - 0.5 * (double)i1 / (double)upper_n(n, 2));
    double sum2 = -0.;
    for (size_t i3 = 0; i3 < share_.n; i3++) sum2 += share_.p[i3];
    double all = sum2;
    double z = z0 + t, whole_ = h - t - (IS(p->style, "medieval") ? 0.010 : 0.) - z0 - t;
    for (size_t i5 = 0; i5 < share_.n; i5++) {
        size_t k = i5;
        double part = share_.p[i5];
        double up = whole_ * part / all;
        if (k > 0) joiner_board(s, m_, d3(-x + t, -y + 0.010, z - 0.006), d3(x - t, y - 0.012, z + 0.006));
        D2 v = d2(z + (k > 0 ? 0.007 : 0.001), z + up - (k + 1 < n ? 0.007 : 0.001));
        bool worn_out = IS(p->style, "worn") && k == n - 2 && n > 2;
        if (k == n - 1 && w > 0.7) {
            const struct { const char *f0; D2 f1; } of7[] = {{"L", d2(-x + t + 0.001, -0.007)}, {"R", d2(0.007, x - t - 0.001)}};
            for (size_t i6 = 0; i6 < COUNT(of7); i6++) {
                const char *q = of7[i6].f0;
                D2 u = of7[i6].f1;
                desk_drawer(s, joiner_say(s->w.m, "Drawer%zu%s", k + 1, q), m_, u, v, -y + 0.005, d - 0.07, hh);
            }
            joiner_board(s, m_, d3(-0.006, -y + 0.010, z + 0.006), d3(0.006, y - 0.012, z + up));
        } else if (worn_out) {
            // One that no longer shuts, on runners that are where they were.
            desk_runners(s, d2(-x + t + 0.001, x - t - 0.001), v, -y + 0.005, d - 0.12, hh);
            ON(s, xf_move(d3(0., -0.055, 0.))) ON(s, xf_at(d3(0., 0., 0.), d3(0., 0., 1.6))) {
                desk_loose_drawer(s, joiner_say(s->w.m, "Drawer%zu", k + 1), m_, d2(-x + t + 0.004, x - t - 0.004), v, -y + 0.005, d - 0.12, hh);
            }
        } else {
            desk_drawer(s, joiner_say(s->w.m, "Drawer%zu", k + 1), m_, d2(-x + t + 0.001, x - t - 0.001), v, -y + 0.005, d - 0.07, hh);
        }
        z += up;
    }
}
static void f(Shop *s, double b, double a, double h, double z0, double c, double y, const char *m_, double hinge) {
    D2s o = joiner_rr(s->w.m, b - a - 0.006, h - 0.022 - z0 - 0.004, 0.004, 2);
    ON(s, xf_at(d3(c, -y, (z0 + h - 0.018) / 2.), d3(90., 0., 0.))) joiner_plate(s, m_, o, -0.018, 0., 0.003, 0.002);
    // Louvres pressed out at its head and foot.
    const struct { double f0; double f1; } of3[] = {{h - 0.13, 1.}, {z0 + 0.16, 1.}};
    for (size_t i2 = 0; i2 < COUNT(of3); i2++) {
        double z = of3[i2].f0, up = of3[i2].f1;
        for (size_t i = 0; i < 5; i++) {
            double zz = z - 0.022 * (double)i * up;
            D2s q = OWN2(s->w.m, d2(-y + 0.001, zz), d2(-y - 0.0085, zz - 0.003), d2(-y - 0.0085, zz - 0.0045), d2(-y + 0.001, zz - 0.013));
            ON(s, xf_at(d3(c - (b - a) * 0.27, 0., 0.), d3(90., 0., 90.))) {
                D2s l4 = {0};
                for (size_t i5 = q.n; i5-- > 0; ) PUSH(s->w.m, l4, q.p[i5]);
                joiner_plate(s, m_, l4, 0., (b - a) * 0.54, 0.0006, 0.0006);
            }
        }
    }
    // A lever in a cup, a number, hinges.
    double u = b - 0.055;
    ON(s, xf_at(d3(u, -y - 0.0005, h * 0.55), d3(90., 0., 0.))) joiner_plate(s, "Dark", joiner_rr(s->w.m, 0.036, 0.135, 0.012, 5), 0., 0.0025, 0.001, 0.);
    joiner_limb(s, "Steel", ALL3(d3(u, -y - 0.002, h * 0.55 + 0.047), d3(u, -y - 0.016, h * 0.55 + 0.036), d3(u, -y - 0.019, h * 0.55), d3(u, -y - 0.016, h * 0.55 - 0.036), d3(u, -y - 0.002, h * 0.55 - 0.047)), ALL_OF(d2(0.013, 0.007), d2(0.014, 0.0075), d2(0.016, 0.008), d2(0.014, 0.0075), d2(0.013, 0.007)), 0.6, d3(0., 1., 0.));
    ON(s, xf_at(d3(c, -y - 0.0002, h - 0.285), d3(90., 0., 0.))) joiner_plate(s, "Brass", joiner_rr(s->w.m, 0.058, 0.030, 0.004, 3), 0., 0.0018, 0.0006, 0.);
    const double of7[] = {-0.022, 0.022};
    for (size_t i6 = 0; i6 < COUNT(of7); i6++) {
        double sx = of7[i6];
        joiner_stud(s, "Steel", d3(c + sx, -y - 0.002, h - 0.285), d3(0., -1., 0.), 0.0022, 0.0012);
    }
    const double of9[] = {z0 + 0.20, h * 0.52, h - 0.22};
    for (size_t i8 = 0; i8 < COUNT(of9); i8++) {
        double z = of9[i8];
        ON(s, xf_move(d3(hinge, -y - 0.001, z - 0.03))) {
            joiner_turned(s, m_, ALL_OF(d2(0.0048, 0.), d2(0.0052, 0.002), d2(0.0052, 0.058), d2(0.0048, 0.06)), 10);
        }
    }
}
static void locker(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double x = w / 2., y = d / 2.;
    if (IS(p->style, "medieval")) { RRoomPiece piece1 = *p; piece1.kind = TEXT("wardrobe"); return wardrobe(s, &piece1); }
    const char *m_ = IS(p->style, "scifi") ? "Panel" : "Tin";
    size_t n = p->n > 0 ? (size_t)p->n : upper_n(many_of(round(w / 0.40)), 1);
    double z0 = IS(p->style, "scifi") ? 0.06 : 0.12, t = 0.012;
    if (IS(p->style, "scifi")) {
        joiner_soft_box(s, "Dark", d3(-x + 0.02, -y + 0.05, 0.), d3(x - 0.02, y - 0.02, z0), 0.003, 0.002);
    } else {
        for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) {
            joiner_board(s, m_, d3(sx * (x - 0.018) - 0.016, sy * (y - 0.018) - 0.016, 0.), d3(sx * (x - 0.018) + 0.016, sy * (y - 0.018) + 0.016, z0));
        }
    }
    joiner_soft_box(s, m_, d3(-x, -y + 0.022, z0), d3(x, y, z0 + t), 0.002, 0.002);
    joiner_soft_box(s, m_, d3(-x, -y + 0.002, h - 0.018), d3(x, y, h), 0.004, 0.004);
    joiner_board(s, m_, d3(-x + 0.002, y - 0.008, z0), d3(x - 0.002, y - 0.002, h - 0.018));
    for (size_t k = 0; k <= n; k++) {
        double u = -x + t / 2. + (w - t) * (double)k / (double)n;
        joiner_board(s, m_, d3(u - t / 2., -y + 0.022, z0 + t), d3(u + t / 2., y - 0.004, h - 0.018));
    }
    for (size_t k = 0; k < n; k++) {
        double a = -x + t / 2. + (w - t) * (double)k / (double)n, b = -x + t / 2. + (w - t) * (double)(k + 1) / (double)n;
        joiner_board(s, m_, d3(a + t / 2., -y + 0.05, h - 0.30), d3(b - t / 2., y - 0.01, h - 0.292));
        if (IS(p->style, "scifi")) {
            store_door(s, joiner_say(s->w.m, "Door%zu", k + 1), m_, d2(a + 0.003, b - 0.003), d2(z0 + 0.004, h - 0.022), -y, -1., TEXT("scifi"));
            continue;
        }
        double c = (a + b) / 2.;
        double hinge = a + 0.003;
        bool ajar = IS(p->style, "worn") && k + 1 == n && n > 1;
        ShopMover mv = {.name = joiner_say(s->w.m, "Door%zu", k + 1), .at = d3(hinge, -y, z0), .axis = d3(0., 0., -1.), .slides = false, .most = 110.};
        if (ajar) {
            Xf turn_ = joiner_about(d3(hinge, -y, 0.), d3(0., 0., -1.), 17.);
            ON(s, turn_) { MOVES(s, mv) f(s, b, a, h, z0, c, y, m_, hinge); }
        } else {
            MOVES(s, mv) f(s, b, a, h, z0, c, y, m_, hinge);
        }
    }
}
static double chest_1(const void *of_, double q) { (void)of_; return 0.0050 + 0.003 * sin(PI64 * q); }
static void chest(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double x = w / 2., y = d / 2.;
    double lid = h - (IS(p->style, "scifi") ? 0.14 : 0.10);
    ShopMover mv = {.name = TEXT("Lid"), .at = d3(0., y - 0.004, lid), .axis = d3(-1., 0., 0.), .slides = false, .most = 78.};
    if (IS(p->style, "scifi")) {
        D2s o = joiner_cut8(s->w.m, w, d, 0.05);
        joiner_plate(s, "Panel", o, 0.02, lid - 0.004, 0.006, 0.016);
        joiner_plate(s, "Dark", joiner_cut8(s->w.m, w - 0.06, d - 0.06, 0.04), 0., 0.022, 0.002, 0.);
        joiner_plate(s, "Dark", joiner_cut8(s->w.m, w - 0.012, d - 0.012, 0.046), lid - 0.006, lid + 0.001, 0., 0.);
        for (double sx = -1.; sx < 2.; sx += 2.) {
            joiner_soft_box(s, "Dark", d3(sx * x * 0.55 - 0.045, -y - 0.008, 0.10), d3(sx * x * 0.55 + 0.045, -y + 0.01, lid - 0.02), 0.006, 0.004);
            joiner_soft_box(s, "Steel", d3(sx * x * 0.55 - 0.026, -y - 0.017, lid - 0.105), d3(sx * x * 0.55 + 0.026, -y - 0.006, lid + 0.045), 0.006, 0.004);
            joiner_bar(s, "Steel", ALL3(d3(sx * (x + 0.002), -0.07, lid * 0.62), d3(sx * (x + 0.034), -0.055, lid * 0.62), d3(sx * (x + 0.034), 0.055, lid * 0.62), d3(sx * (x + 0.002), 0.07, lid * 0.62)), 0.0075, 12);
        }
        joiner_soft_box(s, "Glow", d3(-x * 0.30, -y - 0.0015, lid * 0.60), d3(x * 0.30, -y + 0.002, lid * 0.60 + 0.007), 0., 0.);
        MOVES(s, mv) {
            joiner_plate(s, "Panel", o, lid + 0.001, h, 0.018, 0.004);
            joiner_plate(s, "Panel", joiner_cut8(s->w.m, w - 0.15, d - 0.15, 0.03), h - 0.004, h + 0.006, 0.003, 0.);
        }
    } else {
        const char *m_ = IS(p->style, "worn") ? "Painted" : "Wood";
        double t = IS(p->style, "modern") ? 0.020 : 0.026;
        const char *iron = IS(p->style, "modern") ? "Brass" : "Iron";
        size_t n = IS(p->style, "modern") ? 1 : 3;
        for (double sy = -1.; sy < 2.; sy += 2.) {
            double a = sy < 0. ? -y : y - t, b = sy < 0. ? -y + t : y;
            joiner_boards(s, m_, d3(-x, a, 0.045), d3(x, b, lid - 0.002), 2, n, 0.0025, 0.);
        }
        for (double sx = -1.; sx < 2.; sx += 2.) {
            double a = sx < 0. ? -x + 0.002 : x - t, b = sx < 0. ? -x + t : x - 0.002;
            joiner_boards(s, m_, d3(a, -y + t, 0.045), d3(b, y - t, lid - 0.002), 2, n, 0.0025, 0.);
        }
        joiner_board(s, m_, d3(-x + t, -y + t, 0.05), d3(x - t, y - t, 0.068));
        joiner_soft_box(s, m_, d3(-x - 0.014, -y - 0.014, 0.012), d3(x + 0.014, y + 0.002, 0.070), 0.003, 0.008);
        for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) {
            joiner_board(s, m_, d3(sx * (x - 0.05) - 0.045, sy * (y - 0.045) - 0.04, 0.), d3(sx * (x - 0.05) + 0.045, sy * (y - 0.045) + 0.04, 0.014));
        }
        double e = 0.0035;
        D2 band = d2(-x + 0.13, x - 0.13);
        for (size_t i1 = 0; i1 < 2; i1++) {
            double u = band.c[i1];
            Cut k = CUT(0.001, 0., 0., 2, 0.);
            joiner_block(s, iron, d3(u - 0.021, -y - e, 0.072), d3(u + 0.021, -y, lid - 0.004), k);
            joiner_block(s, iron, d3(u - 0.021, y, 0.072), d3(u + 0.021, y + e, lid - 0.004), k);
            const double of3[] = {0.13, lid * 0.55, lid - 0.06};
            for (size_t i2 = 0; i2 < COUNT(of3); i2++) { double z = of3[i2]; joiner_stud(s, iron, d3(u, -y - e, z), d3(0., -1., 0.), 0.0072, 0.005); }
        }
        for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) {
            Cut k = CUT(0.001, 0., 0., 2, 0.);
            double a = sx * (x + e);
            double b = sy * (y + e);
            joiner_block(s, iron, d3(least(a, a - sx * 0.05), least(b, b - sy * e), 0.072), d3(most(a, a - sx * 0.05), most(b, b - sy * e), lid - 0.004), k);
            joiner_block(s, iron, d3(least(a, a - sx * e), least(b, b - sy * 0.05), 0.072), d3(most(a, a - sx * e), most(b, b - sy * 0.05), lid - 0.004), k);
            const double of5[] = {0.11, lid * 0.5, lid - 0.045};
            for (size_t i4 = 0; i4 < COUNT(of5); i4++) {
                double z = of5[i4];
                if (sy < 0.) joiner_stud(s, iron, d3(a - sx * 0.028, b, z), d3(0., -1., 0.), 0.006, 0.004);
                joiner_stud(s, iron, d3(a, b - sy * 0.028, z), d3(sx, 0., 0.), 0.006, 0.004);
            }
        }
        for (double sx = -1.; sx < 2.; sx += 2.) {
            size_t n2 = 16;
            ON(s, xf_at(d3(sx * (x + e), 0., lid * 0.60), d3(0., 0., 0.))) {
                D3s l6 = {0};
                for (size_t i7 = 0; i7 <= n2; i7++) {
                    double a = PI64 * (double)i7 / (double)n2;
                    PUSH(s->w.m, l6, d3(sx * (0.010 + 0.016 * sin(a)), 0.062 * cos(a), -0.045 * sin(a)));
                }
                joiner_taper(s, iron, l6, (Curve){chest_1, NULL}, 12);
                for (double sy = -1.; sy < 2.; sy += 2.) {
                    joiner_soft_box(s, iron, d3(sx > 0. ? -0.007 : -0.014, sy * 0.062 - 0.010, -0.014), d3(sx > 0. ? 0.014 : 0.007, sy * 0.062 + 0.010, 0.014), 0.004, 0.003);
                }
            }
        }
        // A lock plate with its keyhole.
        D2s q = OWN2(s->w.m, d2(-0.042, 0.050), d2(-0.046, 0.0), d2(-0.026, -0.038), d2(0., -0.056), d2(0.026, -0.038), d2(0.046, 0.), d2(0.042, 0.050));
        ON(s, xf_at(d3(0., -y, lid - 0.066), d3(90., 0., 0.))) {
            joiner_plate(s, iron, q, 0., 0.0040, 0.0012, 0.);
            joiner_turned(s, "Dark", ALL_OF(d2(0.0058, 0.0041), d2(0.0058, 0.0046)), 14);
            joiner_plate(s, "Dark", ALL_OF(d2(-0.0024, -0.020), d2(0.0024, -0.020), d2(0.0020, -0.002), d2(-0.0020, -0.002)), 0.0041, 0.0046, 0., 0.);
            const D2 of9[] = {d2(-0.033, 0.040), d2(0.033, 0.040), d2(-0.034, -0.008), d2(0.034, -0.008), d2(0., -0.045)};
            for (size_t i8 = 0; i8 < COUNT(of9); i8++) {
                D2 c = of9[i8];
                ON(s, xf_move(d3(c.c[0], c.c[1], 0.004))) joiner_turned(s, iron, ALL_OF(d2(0.0045, 0.), d2(0.004, 0.002), d2(0.002, 0.003)), 8);
            }
        }
        MOVES(s, mv) {
            joiner_boards(s, m_, d3(-x - 0.012, -y - 0.012, lid), d3(x + 0.012, y + 0.002, h - 0.006), 1, upper_n(n, 2), 0.002, 0.);
            Cut k = CUT(0.001, 0., 0., 1, 0.);
            for (size_t i10 = 0; i10 < 2; i10++) {
                double u = band.c[i10];
                joiner_block(s, iron, d3(u - 0.021, -y - 0.012 - e, h - 0.006), d3(u + 0.021, y + 0.002, h - 0.006 + e), k);
                joiner_block(s, iron, d3(u - 0.021, -y - 0.012 - e, lid + 0.002), d3(u + 0.021, -y - 0.012, h - 0.006), k);
                const double of12[] = {-y + 0.05, 0., y - 0.06};
                for (size_t i11 = 0; i11 < COUNT(of12); i11++) { double yy = of12[i11]; joiner_stud(s, iron, d3(u, yy, h - 0.006 + e), d3(0., 0., 1.), 0.0072, 0.005); }
                ON(s, xf_at(d3(u - 0.026, y + 0.002, lid - 0.002), d3(0., 90., 0.))) {
                    joiner_turned(s, iron, ALL_OF(d2(0.0075, 0.), d2(0.008, 0.002), d2(0.008, 0.050), d2(0.0075, 0.052)), 12);
                }
            }
            joiner_soft_box(s, iron, d3(-0.018, -y - 0.012 - 2.2 * e, lid - 0.062), d3(0.018, -y - 0.011, h - 0.010), 0.005, 0.002);
        }
    }
}
/// A plate that leans on the back of its rack.
static void plate_up(Shop *s, double x, double y, double z, double r) {
    ON(s, xf_at(d3(x, y, z + 0.001), d3(90. - 14., 0., 0.))) ON(s, xf_move(d3(0., r, 0.))) {
        joiner_turned(s, "Pewter", ALL_OF(d2(r * 0.55, 0.), d2(r * 0.60, 0.0015), d2(r * 0.72, 0.008), d2(r * 0.99, 0.013), d2(r, 0.0145), d2(r * 0.985, 0.0155), d2(r * 0.72, 0.0105), d2(r * 0.60, 0.004), d2(0., 0.0032)), 36);
    }
}
static void cabinet(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double x = w / 2., y = d / 2.;
    const char *m_ = stuff(p->style);
    if (IS(p->style, "medieval")) {
        // A dresser: doors below, plates on a rack above.
        double l = 0.055;
        double deck = least(0.86, h * 0.6);
        for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) {
            double top = sy > 0. ? h - 0.03 : deck - 0.032;
            joiner_block(s, m_, d3(sx * (x - l / 2.) - l / 2., sy * (y - l / 2.) - l / 2., 0.), d3(sx * (x - l / 2.) + l / 2., sy * (y - l / 2.) + l / 2., top), cut_bevel(s->cut, 0.005));
        }
        joiner_boards(s, m_, d3(-x - 0.02, -y - 0.022, deck - 0.032), d3(x + 0.02, y, deck), 1, 3, 0.002, 0.002);
        const struct { double f0; double f1; } of2[] = {{0.10, 0.16}, {deck - 0.195, deck - 0.165}, {deck - 0.045, deck - 0.032}};
        for (size_t i1 = 0; i1 < COUNT(of2); i1++) {
            double z0 = of2[i1].f0, z1 = of2[i1].f1;
            joiner_board(s, m_, d3(-x + l, -y + 0.006, z0), d3(x - l, -y + 0.040, z1));
        }
        for (double sx = -1.; sx < 2.; sx += 2.) {
            joiner_board(s, m_, d3(sx * (x - l / 2.) - 0.010, -y + l, 0.12), d3(sx * (x - l / 2.) + 0.010, y - l, deck - 0.032));
        }
        joiner_boards(s, m_, d3(-x + l, y - 0.032, 0.12), d3(x - l, y - 0.018, deck - 0.03), 0, 8, 0.003, 0.);
        joiner_boards(s, m_, d3(-x + l * 0.5, -y + 0.03, 0.135), d3(x - l * 0.5, y - 0.03, 0.158), 1, 3, 0.002, 0.);
        joiner_board(s, m_, d3(-0.024, -y + 0.004, 0.158), d3(0.024, -y + 0.040, deck - 0.044));
        const struct { double f0; double f1; double f2; } of5[] = {{-x + l + 0.003, -0.027, -1.}, {0.027, x - l - 0.003, 1.}};
        for (size_t i4 = 0; i4 < COUNT(of5); i4++) {
            size_t k = i4;
            double a = of5[i4].f0, b = of5[i4].f1, side = of5[i4].f2;
            const char *const of6[] = {"L", "R"};
            store_door(s, joiner_say(s->w.m, "Door%s", of6[k]), m_, d2(a, b), d2(0.163, deck - 0.198), -y + 0.004, side, TEXT("old"));
            const char *const of7[] = {"L", "R"};
            desk_drawer(s, joiner_say(s->w.m, "Drawer%s", of7[k]), m_, d2(a, b), d2(deck - 0.163, deck - 0.047), -y + 0.006, d - 0.12, TEXT("old"));
        }
        size_t n = 2;
        for (size_t k = 0; k < n; k++) {
            double z = deck + 0.25 + (h - deck - 0.30) * (double)k / (double)n;
            joiner_board(s, m_, d3(-x + l, y - 0.20, z), d3(x - l, y - 0.022, z + 0.022));
            joiner_board(s, m_, d3(-x + l, y - 0.196, z + 0.022), d3(x - l, y - 0.186, z + 0.038));
        }
        for (double sx = -1.; sx < 2.; sx += 2.) {
            D2s o = OWN2(s->w.m, d2(y - l, deck), d2(y - 0.22, deck), d2(y - 0.21, deck + 0.10), d2(y - 0.16, deck + 0.17), d2(y - 0.205, deck + 0.24), d2(y - 0.205, h - 0.03), d2(y - l, h - 0.03));
            D2s o2 = {0};
            for (size_t i8 = o.n; i8-- > 0; ) PUSH(s->w.m, o2, o.p[i8]);
            ON(s, xf_at(d3(sx * (x - l * 0.62) - 0.011, 0., 0.), d3(90., 0., 90.))) joiner_plate(s, m_, o2, 0., 0.022, 0.003, 0.003);
        }
        joiner_soft_box(s, m_, d3(-x - 0.025, y - 0.235, h - 0.034), d3(x + 0.025, y, h), 0.002, 0.008);
        joiner_boards(s, m_, d3(-x + l, y - 0.022, deck), d3(x - l, y - 0.010, h - 0.034), 0, 9, 0.003, 0.);
        if (p->fill > 0.) {
            for (size_t k = 0; k < n; k++) {
                double z = deck + 0.25 + (h - deck - 0.30) * (double)k / (double)n + 0.0222;
                size_t c = 6;
                for (size_t i = 0; i < c; i++) {
                    if (NEXT(s->w.d) > p->fill) continue;
                    double u = -x + l + 0.12 + (w - 2. * l - 0.24) * (double)i / (double)(c - 1);
                    double r = least(FROM(s->w.d, 0.082, 0.10), (h - deck - 0.34) / (double)n * 0.55);
                    plate_up(s, u, y - 0.075, z, r);
                }
            }
        }
        return;
    }
    double z0, z1;
    if (IS(p->style, "modern")) { z0 = 0.20; z1 = h; } else if (IS(p->style, "worn")) { z0 = 0.09; z1 = h; } else { z0 = 0.08; z1 = h; }
    double t = 0.022;
    if (IS(p->style, "modern")) {
        for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) {
            D2 q = d2(sx * (x - 0.10), sy * (y - 0.08));
            joiner_limb(s, m_, ALL3(d3(q.c[0] + sx * 0.045, q.c[1] + sy * 0.03, 0.), d3(q.c[0], q.c[1], z0 + 0.002)), ALL_OF(d2(0.018, 0.018), d2(0.036, 0.036)), 1., d3(0., 1., 0.));
            ON(s, xf_move(d3(q.c[0] + sx * 0.0445, q.c[1] + sy * 0.0295, 0.))) {
                joiner_turned(s, "Brass", ALL_OF(d2(0.0095, 0.), d2(0.0102, 0.002), d2(0.0118, 0.034), d2(0.0112, 0.035)), 18);
            }
        }
    } else if (IS(p->style, "worn")) {
        joiner_board(s, m_, d3(-x + 0.02, -y + 0.05, 0.), d3(x - 0.02, y - 0.02, z0));
    } else {
        joiner_soft_box(s, "Dark", d3(-x + 0.05, -y + 0.06, 0.), d3(x - 0.05, y - 0.03, z0), 0.003, 0.002);
    }
    joiner_soft_box(s, m_, d3(-x, -y + 0.002, z0), d3(x, y, z0 + t), 0.003, 0.002);
    joiner_soft_box(s, m_, d3(-x - (IS(p->style, "worn") ? 0.012 : 0.), -y + 0.002 - (IS(p->style, "worn") ? 0.014 : 0.), z1 - t), d3(x + (IS(p->style, "worn") ? 0.012 : 0.), y, z1), 0.003, 0.003);
    for (double sx = -1.; sx < 2.; sx += 2.) {
        double a = sx < 0. ? -x : x - t, b = sx < 0. ? -x + t : x;
        joiner_board(s, m_, d3(a, -y + 0.002, z0 + t), d3(b, y, z1 - t));
    }
    joiner_board(s, m_, d3(-x + t, y - 0.012, z0 + t), d3(x - t, y - 0.004, z1 - t));
    size_t n = upper_n(many_of(round(w / 0.52)), 2);
    Text hh = how(p->style);
    for (size_t k = 0; k < n; k++) {
        double a = -x + t + (w - 2. * t) * (double)k / (double)n, b = -x + t + (w - 2. * t) * (double)(k + 1) / (double)n;
        if (k > 0) joiner_board(s, m_, d3(a - 0.009, -y + 0.024, z0 + t), d3(a + 0.009, y - 0.012, z1 - t));
        joiner_board(s, m_, d3(a + (k > 0 ? 0.009 : 0.), -y + 0.05, (z0 + z1) / 2. - 0.008), d3(b - (k + 1 < n ? 0.009 : 0.), y - 0.012, (z0 + z1) / 2. + 0.008));
        D2 u = d2(a + 0.0015, b - 0.0015), v = d2(z0 + t + 0.0015, z1 - t - 0.0015);
        if (k == n / 2 && n > 2) {
            size_t q = 3;
            for (size_t i = 0; i < q; i++) {
                double c = v.c[0] + (v.c[1] - v.c[0]) * (double)i / (double)q + (i > 0 ? 0.001 : 0.), e = v.c[0] + (v.c[1] - v.c[0]) * (double)(i + 1) / (double)q - (i + 1 < q ? 0.001 : 0.);
                desk_drawer(s, joiner_say(s->w.m, "Drawer%zu", i + 1), m_, u, d2(c, e), -y + 0.004, d - 0.06, hh);
            }
        } else {
            store_door(s, joiner_say(s->w.m, "Door%zu", k + 1), m_, u, v, -y + 0.003, k * 2 < n ? -1. : 1., hh);
        }
    }
}
void store_store(Shop *s, const RRoomPiece *p) {
    if (IS(p->what, "shelf") && IS(p->kind, "wall")) {
        double back = -p->size.c[1] / 2.;
        ON(s, xf_move(d3(0., back, 0.))) wall_shelf(s, p);
    } else if (IS(p->what, "shelf") && IS(p->kind, "rack")) {
        rack(s, p);
    } else if (IS(p->what, "shelf")) {
        bookcase(s, p);
    } else if (IS(p->kind, "wardrobe")) {
        wardrobe(s, p);
    } else if (IS(p->kind, "drawers")) {
        drawers(s, p);
    } else if (IS(p->kind, "locker")) {
        locker(s, p);
    } else if (IS(p->kind, "chest")) {
        chest(s, p);
    } else {
        cabinet(s, p);
    }
}
