// Tables and desks. The C of src/world/room/table.rs.
#include "room/pieces.h"
D3 desk_usual(Text what, Text kind, Text style) {
    if (IS(what, "desk") && IS(kind, "work") && IS(style, "scifi")) return d3(1.80, 0.80, 0.76);
    else if (IS(what, "desk") && IS(style, "medieval")) return d3(1.30, 0.68, 0.80);
    else if (IS(what, "desk")) return d3(1.50, 0.72, 0.75);
    else if (IS(kind, "dining") && IS(style, "medieval")) return d3(2.20, 0.86, 0.76);
    else if (IS(kind, "dining") && IS(style, "worn")) return d3(1.10, 0.74, 0.76);
    else if (IS(kind, "dining")) return d3(2.00, 0.95, 0.74);
    else if (IS(kind, "round")) return d3(1.10, 1.10, 0.74);
    else if (IS(kind, "side")) return d3(0.46, 0.42, 0.56);
    else if (IS(kind, "coffee") && IS(style, "worn")) return d3(1.05, 0.55, 0.42);
    else if (IS(kind, "coffee")) return d3(1.15, 0.62, 0.38);
    else if (IS(kind, "counter") && IS(style, "medieval")) return d3(2.40, 0.66, 1.08);
    else return d3(2.10, 0.82, 0.94);
}
static D3s line(double r, double y2, size_t n, double x, double z, Shop *s) {
    D3s v = {0};
    for (size_t i4 = 0; i4 <= n; i4++) {
        double a = PI64 * (double)i4 / (double)n;
        PUSH(s->w.m, v, d3(x - r * 1.5 * cos(a), y2, z - 0.012 + r * sin(a)));
    }
    PUSH(s->w.m, v, d3(x + r * 1.5, y2, z - 0.013));
    PUSH(s->w.m, v, d3(x - r * 1.5, y2, z - 0.013));
    return v;
}
/// What a door or a drawer is pulled by, on a face that looks to -y.
void desk_pull(Shop *s, Text how, double x, double y, double z, double w) {
    if (IS(how, "old")) {
        Reals l = w > 0.5 ? OWN1(s->w.m, -w * 0.27, w * 0.27) : OWN1(s->w.m, 0.);
        for (size_t i1 = 0; i1 < l.n; i1++) {
            double dx = l.p[i1];
            ON(s, xf_at(d3(x + dx, y - 0.002, z + 0.012), d3(90., 0., 0.))) {
                joiner_turned(s, "Iron", ALL_OF(d2(0.017, 0.), d2(0.017, 0.0022), d2(0.010, 0.0035), d2(0.0065, 0.009), d2(0., 0.011)), 14);
            }
            size_t n = 20;
            D3s l2 = {0};
            for (size_t i3 = 0; i3 < n; i3++) {
                double a = TAU64 * (double)i3 / (double)n;
                PUSH(s->w.m, l2, d3(x + dx + 0.021 * sin(a), y - 0.011 - 0.003 * (1. - cos(a)), z - 0.010 + 0.021 * cos(a)));
            }
            joiner_hoop(s, "Iron", l2, 0.0032, 8);
        }
    } else if (IS(how, "worn")) {
        // A cup of pressed tin.
        size_t n = 10;
        joiner_shell(s, "Iron", (D3Rows){(D3s[]){line(0.031, y, n, x, z, s), line(0.030, y - 0.004, n, x, z, s), line(0.027, y - 0.014, n, x, z, s), line(0.019, y - 0.021, n, x, z, s), line(0.007, y - 0.0235, n, x, z, s)}, 5, 0});
        const double of6[] = {-0.040, 0.040};
        for (size_t i5 = 0; i5 < COUNT(of6); i5++) {
            double dx = of6[i5];
            joiner_stud(s, "Iron", d3(x + dx, y - 0.001, z - 0.004), d3(0., -1., 0.), 0.0035, 0.002);
        }
    } else if (IS(how, "scifi")) {
        double l = least(w * 0.32, 0.16);
        ON(s, xf_at(d3(x, y - 0.0005, z), d3(90., 0., 0.))) {
            joiner_plate(s, "Dark", joiner_cut8(s->w.m, l, 0.026, 0.008), 0., 0.0035, 0.001, 0.);
            joiner_plate(s, "Glow", joiner_rr(s->w.m, l * 0.6, 0.0035, 0.0015, 2), 0.0035, 0.0045, 0., 0.);
        }
    } else {
        double l = within(w * 0.35, 0.06, 0.16);
        joiner_limb(s, "Brass", ALL3(d3(x - l / 2., y - 0.024, z), d3(x + l / 2., y - 0.024, z)), ALL_OF(d2(0.0085, 0.0085), d2(0.0085, 0.0085)), 1., d3(0., 0., 1.));
        for (double sx = -1.; sx < 2.; sx += 2.) ON(s, xf_at(d3(x + sx * l * 0.38, y, z), d3(90., 0., 0.))) {
            joiner_turned(s, "Brass", ALL_OF(d2(0.0065, 0.), d2(0.0065, 0.0015), d2(0.0036, 0.003), d2(0.0036, 0.022)), 12);
        }
    }
}
/// What a drawer runs on: a batten along each side of its hole, that its own side rests against. It stays when the drawer comes out.
void desk_runners(Shop *s, D2 x, D2 z, double y, double deep, Text how) {
    if (s->w.level >= 2) return;
    const char *inner = IS(how, "scifi") ? "Steel" : "Trim"; double zc = (z.c[0] + z.c[1]) / 2.;
    joiner_board(s, inner, d3(x.c[0] - 0.004, y + 0.03, zc - 0.009), d3(x.c[0] + 0.0125, y + deep, zc + 0.009));
    joiner_board(s, inner, d3(x.c[1] - 0.0125, y + 0.03, zc - 0.009), d3(x.c[1] + 0.004, y + deep, zc + 0.009));
}
void desk_drawer(Shop *s, Text name, const char *mat, D2 x, D2 z, double y, double deep, Text how) {
    desk_runners(s, x, z, y, deep, how);
    desk_loose_drawer(s, name, mat, x, z, y, deep, how);
}
/// A drawer: its front, its sides and floor, and what it is pulled by. The front's middle is at (x, y, z).
void desk_loose_drawer(Shop *s, Text name, const char *mat, D2 x, D2 z, double y, double deep, Text how) {
    ShopMover m_ = {.name = name, .at = d3((x.c[0] + x.c[1]) / 2., y, (z.c[0] + z.c[1]) / 2.), .axis = d3(0., -1., 0.), .slides = true, .most = deep * 0.72};
    double w = x.c[1] - x.c[0], h = z.c[1] - z.c[0];
    double c = (x.c[0] + x.c[1]) / 2.;
    double zc = (z.c[0] + z.c[1]) / 2.;
    MOVES(s, m_) {
        double g = 0.002;
        if (IS(how, "old")) {
            joiner_framed(s, mat, d2(x.c[0] + g, z.c[0] + g), d2(x.c[1] - g, z.c[1] - g), y - 0.004, 0.022, within(h * 0.17, 0.012, 0.03));
            seat_fielded(s, mat, d2(x.c[0] + within(h * 0.17, 0.012, 0.03), z.c[0] + within(h * 0.17, 0.012, 0.03)), d2(x.c[1] - within(h * 0.17, 0.012, 0.03), z.c[1] - within(h * 0.17, 0.012, 0.03)), y + 0.007, 0.008);
        } else if (IS(how, "worn")) {
            D2s o = joiner_rr(s->w.m, w - 2. * g, h - 2. * g, 0.003, 2);
            ON(s, xf_at(d3(c, y - 0.006, zc), d3(90., 0., 0.))) joiner_plate(s, mat, o, -0.024, 0., 0.004, 0.001);
        } else if (IS(how, "scifi")) {
            D2s o = joiner_cut8(s->w.m, w - 2. * g, h - 2. * g, least(h * 0.12, 0.02));
            ON(s, xf_at(d3(c, y - 0.004, zc), d3(90., 0., 0.))) joiner_plate(s, mat, o, -0.022, 0., 0.0035, 0.001);
        } else {
            D2s o = joiner_rr(s->w.m, w - 2. * g, h - 2. * g, 0.0015, 1);
            ON(s, xf_at(d3(c, y - 0.002, zc), d3(90., 0., 0.))) joiner_plate(s, mat, o, -0.019, 0., 0.0012, 0.001);
        }
        const char *inner = IS(how, "scifi") ? "Steel" : "Trim";
        if (s->w.level < 2) {
            double a = x.c[0] + 0.012, b = x.c[1] - 0.012, t = 0.011;
            double z0 = z.c[0] + 0.010, z1 = z.c[1] - 0.022;
            joiner_board(s, inner, d3(a, y + 0.016, z0), d3(a + t, y + deep, z1));
            joiner_board(s, inner, d3(b - t, y + 0.016, z0), d3(b, y + deep, z1));
            joiner_board(s, inner, d3(a + t, y + deep - t, z0), d3(b - t, y + deep, z1 - 0.004));
            joiner_board(s, inner, d3(a + t, y + 0.016, z0 + 0.006), d3(b - t, y + deep - t, z0 + 0.013));
        }
        // On the face of its front, which the old one has a panel's depth further in.
        desk_pull(s, how, c, IS(how, "old") ? y + 0.001 : IS(how, "worn") || IS(how, "scifi") ? y - 0.004 : y - 0.0015, zc, w);
    }
}
static void desk_old(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double x = w / 2., y = d / 2.;
    double l = 0.056;
    for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) seat_turned_leg(s, "Wood", d2(sx * (x - 0.05), sy * (y - 0.05)), 0., h - 0.032, l);
    joiner_boards(s, "Wood", d3(-x, -y, h - 0.032), d3(x, y, h), 1, 4, 0.002, 0.002);
    double i = x - 0.077, j = y - 0.077;
    double z0 = h - 0.175;
    for (double sx = -1.; sx < 2.; sx += 2.) {
        joiner_board(s, "Wood", d3(sx * (x - 0.05) - 0.012, -j, z0), d3(sx * (x - 0.05) + 0.012, j, h - 0.032));
        joiner_board(s, "Wood", d3(sx * (x - 0.05) - 0.015, -j, 0.085), d3(sx * (x - 0.05) + 0.015, j, 0.130));
    }
    joiner_board(s, "Wood", d3(-i, y - 0.064, z0), d3(i, y - 0.040, h - 0.032));
    joiner_board(s, "Wood", d3(-x + 0.05, -0.020, 0.088), d3(x - 0.05, 0.020, 0.127));
    joiner_board(s, "Wood", d3(-i, -y + 0.036, z0 - 0.012), d3(i, -y + 0.062, z0));
    for (size_t k = 1; k < 3; k++) {
        double u = -i + 2. * i * (double)k / 3.;
        joiner_board(s, "Wood", d3(u - 0.012, -y + 0.036, z0), d3(u + 0.012, -y + 0.062, h - 0.032));
    }
    for (size_t k = 0; k < 3; k++) {
        double a = -i + 2. * i * (double)k / 3. + (k > 0 ? 0.012 : 0.), b = -i + 2. * i * (double)(k + 1) / 3. - (k < 2 ? 0.012 : 0.);
        desk_drawer(s, joiner_say(s->w.m, "Drawer%zu", k + 1), "Wood", d2(a, b), d2(z0, h - 0.034), -y + 0.036, d - 0.14, TEXT("old"));
    }
    // A gallery of pigeonholes at its back.
    double g = 0.30, zz = 0.235;
    double yy = y - 0.215;
    const struct { double f0; double f1; } of2[] = {{-x + 0.02, -x + 0.02 + g}, {x - 0.02 - g, x - 0.02}};
    for (size_t i1 = 0; i1 < COUNT(of2); i1++) {
        double a = of2[i1].f0, b = of2[i1].f1;
        double c = (a + b) / 2.;
        const double of4[] = {a, c - 0.005, b - 0.010};
        for (size_t i3 = 0; i3 < COUNT(of4); i3++) { double u = of4[i3]; joiner_board(s, "Wood", d3(u, yy, h), d3(u + 0.010, y - 0.022, h + zz)); }
        joiner_board(s, "Wood", d3(a, yy, h), d3(b, y - 0.022, h + 0.010));
        joiner_board(s, "Wood", d3(a, y - 0.032, h), d3(b, y - 0.022, h + zz));
        joiner_board(s, "Wood", d3(a, yy + 0.004, h + zz * 0.52), d3(b, y - 0.03, h + zz * 0.52 + 0.009));
    }
    joiner_boards(s, "Wood", d3(-x + 0.006, yy - 0.012, h + zz), d3(x - 0.006, y - 0.012, h + zz + 0.018), 1, 2, 0.0015, 0.);
}
static void desk_modern(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double x = w / 2., y = d / 2.;
    joiner_soft_box(s, "Wood", d3(-x, -y, h - 0.026), d3(x, y, h), 0.022, 0.005);
    for (double sx = -1.; sx < 2.; sx += 2.) {
        // A steel frame at each end.
        double u = sx * (x - 0.09);
        joiner_limb(s, "Steel", ALL3(d3(u, -y + 0.05, h - 0.036), d3(u, -y + 0.045, h * 0.5), d3(u, -y + 0.040, 0.012)), ALL_OF(d2(0.026, 0.026), d2(0.026, 0.026)), 0.25, d3(1., 0., 0.));
        joiner_limb(s, "Steel", ALL3(d3(u, y - 0.05, h - 0.036), d3(u, y - 0.045, h * 0.5), d3(u, y - 0.040, 0.012)), ALL_OF(d2(0.026, 0.026), d2(0.026, 0.026)), 0.25, d3(1., 0., 0.));
        const double of2[] = {h - 0.039, 0.013};
        for (size_t i1 = 0; i1 < COUNT(of2); i1++) {
            double z = of2[i1];
            joiner_limb(s, "Steel", ALL3(d3(u, -y + 0.030, z), d3(u, y - 0.030, z)), ALL_OF(d2(0.026, 0.026), d2(0.026, 0.026)), 0.25, d3(0., 0., 1.));
        }
    }
    joiner_limb(s, "Steel", ALL3(d3(-x + 0.09, y - 0.07, h - 0.040), d3(x - 0.09, y - 0.07, h - 0.040)), ALL_OF(d2(0.020, 0.026), d2(0.020, 0.026)), 0.25, d3(0., 0., 1.));
    // Two drawers hung under it at one side.
    double a = x - 0.60, b = x - 0.13, z0 = h - 0.206, z1 = h - 0.026;
    const double of4[] = {a, b - 0.014};
    for (size_t i3 = 0; i3 < COUNT(of4); i3++) { double u = of4[i3]; joiner_board(s, "Wood", d3(u, -y + 0.06, z0), d3(u + 0.014, y - 0.12, z1)); }
    joiner_board(s, "Wood", d3(a + 0.014, -y + 0.06, z0), d3(b - 0.014, y - 0.12, z0 + 0.014));
    joiner_board(s, "Wood", d3(a + 0.014, y - 0.134, z0 + 0.014), d3(b - 0.014, y - 0.12, z1));
    double m_ = (z0 + 0.014 + z1) / 2.;
    const D2 of7[] = {d2(z0 + 0.015, m_ - 0.001), d2(m_ + 0.001, z1 - 0.002)};
    for (size_t i6 = 0; i6 < COUNT(of7); i6++) {
        size_t k = i6;
        D2 z = of7[i6];
        desk_drawer(s, joiner_say(s->w.m, "Drawer%zu", k + 1), "Wood", d2(a + 0.015, b - 0.015), z, -y + 0.060, d - 0.22, TEXT("modern"));
    }
}
static void desk_pedestal(Shop *s, const RRoomPiece *p) {
    // An office desk of the fifties: two stacks of drawers, one missing, a leather top gone dry.
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double x = w / 2., y = d / 2.;
    joiner_soft_box(s, "Wood", d3(-x, -y, h - 0.034), d3(x, y, h - 0.002), 0.012, 0.007);
    joiner_soft_box(s, "Leather", d3(-x + 0.09, -y + 0.07, h - 0.004), d3(x - 0.09, y - 0.09, h + 0.0004), 0.01, 0.0006);
    double q = 0.42;
    for (double sx = -1.; sx < 2.; sx += 2.) {
        double a = sx < 0. ? -x + 0.03 : x - 0.03 - q, b = sx < 0. ? -x + 0.03 + q : x - 0.03;
        joiner_board(s, "Trim", d3(a + 0.015, -y + 0.055, 0.), d3(b - 0.015, y - 0.045, 0.075));
        const double of2[] = {a, b - 0.022};
        for (size_t i1 = 0; i1 < COUNT(of2); i1++) { double u = of2[i1]; joiner_board(s, "Wood", d3(u, -y + 0.03, 0.073), d3(u + 0.022, y - 0.02, h - 0.034)); }
        joiner_board(s, "Wood", d3(a + 0.022, -y + 0.032, 0.073), d3(b - 0.022, y - 0.02, 0.093));
        joiner_board(s, "Wood", d3(a + 0.022, y - 0.034, 0.093), d3(b - 0.022, y - 0.02, h - 0.034));
        Rect zs = rect(0.095, 0.095 + 0.27, 0.095 + 0.27 + 0.155, h - 0.036);
        for (size_t k = 0; k < 3; k++) {
            double z0 = zs.c[k] + (k > 0 ? 0.008 : 0.), z1 = zs.c[k + 1] - 0.008;
            if (k < 2) joiner_board(s, "Wood", d3(a + 0.022, -y + 0.034, zs.c[k + 1] - 0.008), d3(b - 0.022, y - 0.06, zs.c[k + 1] + 0.008));
            if (sx > 0. && k == 1) continue;
            desk_drawer(s, joiner_say(s->w.m, "Drawer%s%zu", sx < 0. ? "L" : "R", k + 1), "Wood", d2(a + 0.022, b - 0.022), d2(z0, z1), -y + 0.033, d - 0.10, TEXT("worn"));
        }
    }
    joiner_board(s, "Wood", d3(-x + 0.03 + q, -y + 0.045, h - 0.115), d3(x - 0.03 - q, -y + 0.063, h - 0.034));
    joiner_board(s, "Wood", d3(-x + 0.03 + q, y - 0.055, h * 0.35), d3(x - 0.03 - q, y - 0.037, h - 0.034));
}
static void desk_scifi(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double x = w / 2., y = d / 2.;
    // A top that is cut away for whoever sits there, on two shells.
    D2s o = OWN2(s->w.m, d2(-x + 0.06, -y), d2(-x * 0.52, -y), d2(-x * 0.42, -y + 0.13), d2(x * 0.42, -y + 0.13), d2(x * 0.52, -y), d2(x - 0.06, -y), d2(x, -y + 0.06), d2(x, y - 0.10), d2(x - 0.10, y), d2(-x + 0.10, y), d2(-x, y - 0.10), d2(-x, -y + 0.06));
    joiner_plate(s, "Panel", o, h - 0.042, h, 0.007, 0.018);
    D2s i = OWN2(s->w.m, d2(-x * 0.40, -y + 0.17), d2(x * 0.40, -y + 0.17), d2(x * 0.46, -y + 0.25), d2(x * 0.46, y - 0.26), d2(-x * 0.46, y - 0.26), d2(-x * 0.46, -y + 0.25));
    joiner_plate(s, "Dark", i, h - 0.001, h + 0.0015, 0.001, 0.);
    for (double sx = -1.; sx < 2.; sx += 2.) {
        double u = sx * (x - 0.21);
        D2s side = OWN2(s->w.m, d2(-y + 0.10, 0.06), d2(y - 0.05, 0.06), d2(y - 0.02, 0.12), d2(y - 0.02, h - 0.042), d2(-y + 0.04, h - 0.042), d2(-y + 0.04, h * 0.62), d2(-y + 0.10, h * 0.45));
        ON(s, xf_at(d3(u - 0.16, 0., 0.), d3(90., 0., 90.))) joiner_plate(s, "Panel", side, 0., 0.32, 0.010, 0.010);
        joiner_board(s, "Dark", d3(u - 0.13, -y + 0.13, 0.), d3(u + 0.13, y - 0.07, 0.062));
        joiner_soft_box(s, "Glow", d3(u - 0.125, -y + 0.127, 0.046), d3(u + 0.125, -y + 0.131, 0.052), 0., 0.);
        if (sx > 0.) {
            const D2 of3[] = {d2(0.40, 0.535), d2(0.545, h - 0.050)};
            for (size_t i2 = 0; i2 < COUNT(of3); i2++) {
                size_t k = i2;
                D2 z = of3[i2];
                desk_drawer(s, joiner_say(s->w.m, "Drawer%zu", k + 1), "Panel", d2(u - 0.148, u + 0.148), z, -y + 0.038, d * 0.6, TEXT("scifi"));
            }
        } else {
            ON(s, xf_at(d3(u, -y + 0.040, h * 0.78), d3(90., 0., 0.))) joiner_plate(s, "Dark", joiner_cut8(s->w.m, 0.27, 0.20, 0.02), 0., 0.006, 0.002, 0.);
            for (size_t k = 0; k < 5; k++) {
                joiner_soft_box(s, "Steel", d3(u - 0.10, -y + 0.030, h * 0.78 - 0.066 + 0.030 * (double)k), d3(u + 0.10, -y + 0.035, h * 0.78 - 0.056 + 0.030 * (double)k), 0.002, 0.002);
            }
        }
        double f = u + sx * 0.16;
        ON(s, xf_at(d3(sx > 0. ? f : f - 0.005, 0., 0.), d3(90., 0., 90.))) {
            joiner_plate(s, "Dark", ALL_OF(d2(-y + 0.17, 0.16), d2(y - 0.10, 0.16), d2(y - 0.10, h - 0.12), d2(-y + 0.12, h - 0.12), d2(-y + 0.12, h * 0.60), d2(-y + 0.17, h * 0.46)), 0., 0.005, 0.002, 0.002);
        }
    }
    joiner_soft_box(s, "Dark", d3(-x + 0.37, y - 0.075, h * 0.40), d3(x - 0.37, y - 0.045, h - 0.042), 0.004, 0.003);
    if (IS(p->kind, "work")) {
        // Three screens on a bar, a board of keys, a pad.
        joiner_limb(s, "Dark", ALL3(d3(-0.60, y - 0.13, h + 0.23), d3(0., y - 0.10, h + 0.23), d3(0.60, y - 0.13, h + 0.23)), ALL_OF(d2(0.022, 0.040), d2(0.022, 0.040), d2(0.022, 0.040)), 0.4, d3(0., 0., 1.));
        joiner_soft_box(s, "Dark", d3(-0.05, y - 0.125, h - 0.002), d3(0.05, y - 0.075, h + 0.25), 0.012, 0.004);
        joiner_plate(s, "Dark", joiner_cut8(s->w.m, 0.34, 0.005, 0.001), h, h + 0.001, 0., 0.);
        const struct { double f0; double f1; } of5[] = {{-1., 24.}, {0., 0.}, {1., -24.}};
        for (size_t i4 = 0; i4 < COUNT(of5); i4++) {
            double k = of5[i4].f0, turn_ = of5[i4].f1;
            ON(s, xf_at(d3(k * 0.60, y - 0.175 - k * k * 0.10, h + 0.27), d3(0., 0., turn_))) ON(s, xf_at(d3(0., 0., 0.), d3(84., 0., 0.))) {
                joiner_plate(s, "Dark", joiner_cut8(s->w.m, 0.575, 0.345, 0.022), -0.022, 0., 0.003, 0.008);
                joiner_plate(s, "Screen", joiner_cut8(s->w.m, 0.555, 0.325, 0.016), 0., 0.0022, 0.0008, 0.);
                joiner_plate(s, "Dark", joiner_cut8(s->w.m, 0.11, 0.11, 0.012), -0.030, -0.021, 0., 0.002);
            }
            // The arm that holds it.
            joiner_limb(s, "Dark", ALL3(d3(k * 0.60, y - 0.10 - k * k * 0.03, h + 0.23), d3(k * 0.60, y - 0.147 - k * k * 0.10, h + 0.268)), ALL_OF(d2(0.030, 0.022), d2(0.030, 0.022)), 0.5, d3(0., 0., 1.));
        }
        ON(s, xf_at(d3(0., -y + 0.30, h + 0.0015), d3(3., 0., 0.))) {
            joiner_plate(s, "Dark", joiner_cut8(s->w.m, 0.44, 0.14, 0.018), 0., 0.012, 0.003, 0.);
            for (size_t r = 0; r < 4; r++) {
                size_t n = 14;
                for (size_t k = 0; k < n; k++) {
                    double u = -0.2 + 0.40 * ((double)k + 0.5) / (double)n;
                    double v = 0.045 - 0.030 * (double)r;
                    double wide_;
                    if (r == 3 && (k >= 4 && k < 10)) { if (k == 4) wide_ = 6.; else continue; } else wide_ = 1.;
                    double u2 = wide_ > 1. ? u + 0.40 / 14. * 2.5 : u;
                    double half = 0.40 / 14. * wide_ / 2. - 0.0018;
                    joiner_soft_box(s, r == 0 && k == 0 ? "Glow" : "Rubber", d3(u2 - half, v - 0.0125, 0.0118), d3(u2 + half, v + 0.0125, 0.0165), 0.0018, 0.0014);
                }
            }
        }
    }
}
static double bar_old_1(const void *of_, double none0) { (void)of_; (void)none0; return 0.008; }
static void bar_old(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double x = w / 2., y = d / 2.;
    double t = 0.062;
    joiner_boards(s, "Wood", d3(-x, -y - 0.05, h - t), d3(x, y, h), 1, 3, 0.003, 0.004);
    // Its front, frames and panels between posts, on a plinth.
    size_t n = upper_n(many_of(round(w / 0.62)), 2);
    double f = -y + 0.05;
    joiner_board(s, "Wood", d3(-x + 0.03, f - 0.030, 0.), d3(x - 0.03, f + 0.035, 0.115));
    joiner_board(s, "Wood", d3(-x + 0.03, f - 0.012, h - t - 0.105), d3(x - 0.03, f + 0.028, h - t));
    for (size_t k = 0; k <= n; k++) {
        double u = -x + 0.075 + (w - 0.15) * (double)k / (double)n;
        joiner_block(s, "Wood", d3(u - 0.045, f - 0.020, 0.112), d3(u + 0.045, f + 0.032, h - t - 0.10), cut_bevel(s->cut, 0.005));
        // Brackets under the board that people lean on.
        D2s o = OWN2(s->w.m, d2(f - 0.018, h - t - 0.22), d2(f - 0.018, h - t), d2(-y - 0.035, h - t), d2(-y - 0.030, h - t - 0.030), d2(f - 0.050, h - t - 0.075), d2(f - 0.030, h - t - 0.13));
        ON(s, xf_at(d3(u - 0.022, 0., 0.), d3(90., 0., 90.))) joiner_plate(s, "Wood", o, 0., 0.044, 0.004, 0.004);
        joiner_stud(s, "Iron", d3(u, f - 0.020, 0.16), d3(0., -1., 0.), 0.008, 0.004);
        joiner_stud(s, "Iron", d3(u, f - 0.020, h - t - 0.27), d3(0., -1., 0.), 0.008, 0.004);
        if (k < n) {
            double v = -x + 0.075 + (w - 0.15) * (double)(k + 1) / (double)n;
            joiner_board(s, "Wood", d3(u + 0.044, f - 0.006, h * 0.47), d3(v - 0.044, f + 0.026, h * 0.47 + 0.07));
            seat_fielded(s, "Wood", d2(u + 0.044, 0.113), d2(v - 0.044, h * 0.47 + 0.001), f + 0.006, 0.012);
            seat_fielded(s, "Wood", d2(u + 0.044, h * 0.47 + 0.069), d2(v - 0.044, h - t - 0.104), f + 0.006, 0.012);
        }
    }
    for (double sx = -1.; sx < 2.; sx += 2.) {
        double a = sx < 0. ? -x + 0.03 : x - 0.055, b = sx < 0. ? -x + 0.055 : x - 0.03;
        joiner_boards(s, "Wood", d3(a, f + 0.03, 0.), d3(b, y - 0.02, h - t), 1, 3, 0.002, 0.);
    }
    // Behind it, a shelf with what is poured from.
    joiner_boards(s, "Wood", d3(-x + 0.055, f + 0.035, h * 0.42), d3(x - 0.055, y - 0.04, h * 0.42 + 0.025), 1, 3, 0.002, 0.);
    // The rail for feet.
    double z = 0.17;
    joiner_bar(s, "Brass", ALL3(d3(-x + 0.06, f - 0.115, z), d3(0., f - 0.115, z), d3(x - 0.06, f - 0.115, z)), 0.017, 18);
    for (size_t k = 0; k < n; k++) {
        // From a rose on the plinth: over it there is only the panel, and that lies deeper.
        double u = -x + 0.075 + (w - 0.15) * ((double)k + 0.5) / (double)n;
        joiner_taper(s, "Brass", ALL3(d3(u, f - 0.028, 0.072), d3(u, f - 0.082, 0.084), d3(u, f - 0.115, z - 0.016)), (Curve){bar_old_1, NULL}, 10);
        ON(s, xf_at(d3(u, f - 0.0295, 0.072), d3(90., 0., 0.))) joiner_turned(s, "Brass", ALL_OF(d2(0.024, 0.), d2(0.024, 0.0025), d2(0.017, 0.006), d2(0.009, 0.008)), 18);
        ON(s, xf_at(d3(u, f - 0.115, z), d3(0., 90., 0.))) {
            joiner_turned(s, "Brass", ALL_OF(d2(0.0175, -0.014), d2(0.0215, -0.012), d2(0.0215, 0.012), d2(0.0175, 0.014)), 18);
        }
    }
}
static void counter_scifi(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double x = w / 2., y = d / 2.;
    joiner_board(s, "Dark", d3(-x + 0.06, -y + 0.12, 0.), d3(x - 0.06, y - 0.04, 0.10));
    D2s side = OWN2(s->w.m, d2(-y + 0.09, 0.10), d2(y, 0.10), d2(y, h - 0.05), d2(-y + 0.05, h - 0.05), d2(-y + 0.02, h - 0.12), d2(-y + 0.10, h * 0.45), d2(-y + 0.05, 0.16));
    ON(s, xf_at(d3(-x, 0., 0.), d3(90., 0., 90.))) joiner_plate(s, "Panel", side, 0., w, 0.012, 0.012);
    joiner_plate(s, "Dark", joiner_cut8(s->w.m, w + 0.02, d + 0.02, 0.05), h - 0.050, h - 0.035, 0.002, 0.004);
    joiner_plate(s, "Panel", joiner_cut8(s->w.m, w + 0.03, d + 0.03, 0.055), h - 0.035, h, 0.008, 0.008);
    size_t n = upper_n(many_of(round(w / 0.7)), 2);
    for (size_t k = 0; k < n; k++) {
        double u = -x + w * ((double)k + 0.5) / (double)n;
        ON(s, xf_at(d3(u, -y + 0.0585, h * 0.72), d3(90. + 9.5, 0., 0.))) {
            joiner_plate(s, "Dark", joiner_cut8(s->w.m, w / (double)n - 0.10, h * 0.32, 0.035), 0., 0.008, 0.002, 0.);
            joiner_plate(s, "Glow", joiner_rr(s->w.m, w / (double)n - 0.24, 0.007, 0.003, 2), 0.008, 0.0095, 0., 0.);
        }
    }
    joiner_soft_box(s, "Glow", d3(-x + 0.07, -y + 0.118, 0.092), d3(x - 0.07, -y + 0.123, 0.099), 0., 0.);
}
static void counter(Shop *s, const RRoomPiece *p, bool worn) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double x = w / 2., y = d / 2.;
    const char *main = worn ? "Painted" : "Wood";
    double t = worn ? 0.035 : 0.040;
    joiner_soft_box(s, worn ? "Enamel" : "Stone", d3(-x, -y, h - t), d3(x, y, h), 0.004, 0.003);
    if (!worn) {
        for (double sx = -1.; sx < 2.; sx += 2.) {
            double a = sx < 0. ? -x : x - t, b = sx < 0. ? -x + t : x;
            joiner_soft_box(s, "Stone", d3(a, -y, 0.), d3(b, y, h - t + 0.0003), 0.003, 0.003);
        }
    }
    double i = x - t - 0.002, f = -y + (worn ? 0.03 : 0.24);
    joiner_board(s, "Dark", d3(-i, f + 0.04, 0.), d3(i, y - 0.05, 0.09));
    joiner_board(s, main, d3(-i, f + 0.02, 0.09), d3(i, y - 0.02, h - t));
    size_t n = upper_n(many_of(round(w / 0.6)), 2);
    for (size_t k = 0; k < n; k++) {
        double a = -i + 2. * i * (double)k / (double)n, b = -i + 2. * i * (double)(k + 1) / (double)n;
        if (worn) {
            joiner_framed(s, main, d2(a + 0.004, 0.10), d2(b - 0.004, h - t - 0.012), f, 0.021, 0.060);
            joiner_board(s, main, d3(a + 0.06, f + 0.010, 0.155), d3(b - 0.06, f + 0.019, h - t - 0.07));
        } else {
            // Upright slats, close together.
            size_t m_ = many_of(round((b - a) / 0.030));
            for (size_t q = 0; q < m_; q++) {
                double u = a + (b - a) * ((double)q + 0.5) / (double)m_;
                joiner_soft_box(s, main, d3(u - 0.0105, f, 0.09), d3(u + 0.0105, f + 0.021, h - t - 0.004), 0.002, 0.002);
            }
        }
    }
}
static double x(double y, double r) { return sqrt(most(r * r - y * y, 0.0009)); }
static void round_old(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], h = p->size.c[2];
    double r = w / 2.;
    double t = 0.045;
    // Planks sawn to a round, battens under them.
    size_t n = 5;
    for (size_t i = 0; i < n; i++) {
        double a = -r + 2. * r * (double)i / (double)n + (i > 0 ? 0.0014 : 0.), b = -r + 2. * r * (double)(i + 1) / (double)n - (i + 1 < n ? 0.0014 : 0.);
        size_t m_ = 14;
        D2s o = {0};
        for (size_t i1 = 0; i1 <= m_; i1++) { double y = a + (b - a) * (double)i1 / (double)m_; PUSH(s->w.m, o, d2(x(y, r), y)); }
        for (size_t i2 = m_ + 1; i2-- > 0; ) { double y = a + (b - a) * (double)i2 / (double)m_; PUSH(s->w.m, o, d2(-x(y, r), y)); }
        double up = FROM(s->w.d, -0.001, 0.001);
        joiner_plate(s, "Wood", o, h - t + up, h + up, 0.005, 0.005);
    }
    const double of4[] = {-r * 0.5, r * 0.5};
    for (size_t i3 = 0; i3 < COUNT(of4); i3++) {
        double x = of4[i3];
        joiner_board(s, "Wood", d3(x - 0.045, -r * 0.80, h - t - 0.035), d3(x + 0.045, r * 0.80, h - t));
        for (size_t k = 0; k < 5; k++) {
            double y = -r * 0.72 + 1.44 * r * (double)k / 4.;
            joiner_stud(s, "Iron", d3(x, y, h + 0.0005), d3(0., 0., 1.), 0.0075, 0.0025);
        }
    }
    // A turned pillar on three clawed legs.
    double z1 = h - t - 0.074;
    joiner_board(s, "Wood", d3(-r * 0.60, -0.050, h - t - 0.076), d3(r * 0.60, 0.050, h - t - 0.034));
    joiner_turned(s, "Wood", ALL_OF(d2(0.05, 0.14), d2(0.072, 0.15), d2(0.078, 0.17), d2(0.078, 0.27), d2(0.070, 0.285), d2(0.050, 0.30), d2(0.060, 0.315), d2(0.060, 0.33), d2(0.045, 0.35), d2(0.052, 0.40), d2(0.074, 0.46), d2(0.080, 0.50), d2(0.070, 0.55), d2(0.050, 0.59), d2(0.058, 0.605), d2(0.058, 0.62), d2(0.048, 0.63), d2(0.085, z1 - 0.012), d2(0.085, z1)), 36);
    for (size_t k = 0; k < 3; k++) {
        double a = TAU64 * (double)k / 3. + PI64 / 2.;
        double c = cos(a), q = sin(a);
        joiner_limb(s, "Wood", ALL3(d3(c * 0.055, q * 0.055, 0.235), d3(c * r * 0.36, q * r * 0.36, 0.205), d3(c * r * 0.60, q * r * 0.60, 0.075), d3(c * r * 0.76, q * r * 0.76, 0.024)), ALL_OF(d2(0.050, 0.092), d2(0.048, 0.070), d2(0.046, 0.050), d2(0.056, 0.046)), 0.45, d3(0., 0., 1.));
    }
}
static void round_scifi(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], h = p->size.c[2];
    double r = w / 2.;
    joiner_turned(s, "Dark", ALL_OF(d2(r * 0.56, 0.), d2(r * 0.57, 0.006), d2(r * 0.55, 0.026)), 56);
    joiner_turned(s, "Panel", ALL_OF(d2(r * 0.50, 0.026), d2(r * 0.505, 0.034), d2(r * 0.46, 0.046), d2(r * 0.26, 0.080), d2(r * 0.20, 0.14), d2(r * 0.19, h * 0.52), d2(r * 0.24, h * 0.70), d2(r * 0.44, h - 0.075), d2(r * 0.46, h - 0.060)), 56);
    joiner_turned(s, "Glow", ALL_OF(d2(r * 0.1905, h * 0.40), d2(r * 0.198, h * 0.403), d2(r * 0.198, h * 0.425), d2(r * 0.1905, h * 0.428)), 56);
    joiner_turned(s, "Dark", ALL_OF(d2(r * 0.94, h - 0.060), d2(r * 0.99, h - 0.054), d2(r, h - 0.045), d2(r, h - 0.018), d2(r * 0.985, h - 0.008), d2(r * 0.965, h - 0.006)), 72);
    joiner_turned(s, "Panel", ALL_OF(d2(r * 0.964, h - 0.007), d2(r * 0.960, h - 0.001), d2(r * 0.88, h), d2(r * 0.60, h), d2(r * 0.595, h - 0.003)), 72);
    joiner_turned(s, "Glow", ALL_OF(d2(r * 0.594, h - 0.006), d2(r * 0.594, h - 0.002), d2(r * 0.575, h - 0.002), d2(r * 0.575, h - 0.006)), 72);
    joiner_turned(s, "Screen", ALL_OF(d2(r * 0.574, h - 0.006), d2(r * 0.574, h - 0.0012), d2(r * 0.565, h - 0.0005)), 64);
    for (size_t k = 0; k < 6; k++) {
        double a = TAU64 * ((double)k + 0.5) / 6.;
        joiner_limb(s, "Dark", ALL3(d3(cos(a) * r * 0.62, sin(a) * r * 0.62, h + 0.0002), d3(cos(a) * r * 0.955, sin(a) * r * 0.955, h + 0.0002)), ALL_OF(d2(0.004, 0.0012), d2(0.004, 0.0012)), 0.2, d3(0., 0., 1.));
    }
}
static D3s round_modern_line(double z, double by, Shop *s, double r, size_t n) {
    D3s l1 = {0};
    D2s all2 = joiner_disc(s->w.m, r - by, n);
    for (size_t i3 = 0; i3 < all2.n; i3++) PUSH(s->w.m, l1, d3(all2.p[i3].c[0], all2.p[i3].c[1], z));
    return l1;
}
static void round_modern(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], h = p->size.c[2];
    double r = w / 2.;
    bool worn = IS(p->style, "worn");
    size_t n = shop_seg(s, 72);
    if (worn) {
        joiner_shell(s, "Enamel", (D3Rows){(D3s[]){round_modern_line(h - 0.030, 0.004, s, r, n), round_modern_line(h - 0.028, 0.0005, s, r, n), round_modern_line(h - 0.004, 0., s, r, n), round_modern_line(h, 0.004, s, r, n)}, 4, 0});
        joiner_shell(s, "Steel", (D3Rows){(D3s[]){round_modern_line(h - 0.029, -0.0005, s, r, n), round_modern_line(h - 0.027, -0.0025, s, r, n), round_modern_line(h - 0.006, -0.0025, s, r, n), round_modern_line(h - 0.004, -0.0005, s, r, n)}, 4, 0});
    } else {
        joiner_shell(s, "Stone", (D3Rows){(D3s[]){round_modern_line(h - 0.022, 0.022, s, r, n), round_modern_line(h - 0.014, 0.008, s, r, n), round_modern_line(h - 0.006, 0.0008, s, r, n), round_modern_line(h - 0.002, 0.0008, s, r, n), round_modern_line(h, 0.003, s, r, n)}, 5, 0});
    }
    const char *m_ = worn ? "Iron" : "Panel";
    joiner_turned(s, m_, ALL_OF(d2(r * 0.50, 0.), d2(r * 0.505, 0.003), d2(r * 0.48, 0.010), d2(r * 0.36, 0.022), d2(r * 0.20, 0.050), d2(r * 0.11, 0.11), d2(0.038, 0.22), d2(0.032, 0.36), d2(0.036, 0.50), d2(0.060, 0.62), d2(0.115, h - 0.045), d2(0.16, h - 0.028), d2(0.16, h - 0.022)), 56);
}
static void side(Shop *s, const RRoomPiece *p, Text st) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    Text how = IS(st, "medieval") ? TEXT("old") : st;
    const char *main = IS(st, "worn") ? "Painted" : IS(st, "scifi") ? "Panel" : "Wood";
    double x = w / 2., y = d / 2.;
    if (IS(st, "medieval")) {
        double l = 0.044;
        for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) seat_turned_leg(s, "Wood", d2(sx * (x - 0.034), sy * (y - 0.034)), 0., h - 0.028, l);
        double i = x - 0.055;
        for (double sx = -1.; sx < 2.; sx += 2.) {
            joiner_board(s, "Wood", d3(sx * (x - 0.034) - 0.010, -y + 0.055, h - 0.155), d3(sx * (x - 0.034) + 0.010, y - 0.055, h - 0.028));
            joiner_board(s, "Wood", d3(sx * (x - 0.034) - 0.012, -y + 0.055, 0.075), d3(sx * (x - 0.034) + 0.012, y - 0.055, 0.108));
        }
        joiner_board(s, "Wood", d3(-i, y - 0.046, h - 0.155), d3(i, y - 0.026, h - 0.028));
        joiner_board(s, "Wood", d3(-i, -y + 0.024, h - 0.160), d3(i, -y + 0.044, h - 0.150));
        joiner_boards(s, "Wood", d3(-i - 0.012, -y + 0.030, 0.108), d3(i + 0.012, y - 0.030, 0.124), 1, 3, 0.002, 0.);
        joiner_boards(s, "Wood", d3(-x, -y, h - 0.028), d3(x, y, h), 1, 3, 0.002, 0.);
        desk_drawer(s, TEXT("Drawer"), "Wood", d2(-i, i), d2(h - 0.149, h - 0.030), -y + 0.024, d - 0.08, how);
    } else if (IS(st, "scifi")) {
        joiner_plate(s, "Dark", joiner_cut8(s->w.m, w - 0.10, d - 0.10, 0.05), 0., 0.05, 0.003, 0.);
        joiner_plate(s, "Panel", joiner_cut8(s->w.m, w, d, 0.045), 0.05, 0.075, 0.006, 0.006);
        for (double sx = -1.; sx < 2.; sx += 2.) {
            joiner_soft_box(s, "Panel", d3(sx * (x - 0.012) - 0.012, -y + 0.045, 0.074), d3(sx * (x - 0.012) + 0.012, y - 0.045, h - 0.045), 0.004, 0.003);
        }
        joiner_soft_box(s, "Panel", d3(-x + 0.022, y - 0.055, 0.074), d3(x - 0.022, y - 0.040, h - 0.045), 0.002, 0.002);
        joiner_soft_box(s, "Panel", d3(-x + 0.022, -y + 0.048, 0.302), d3(x - 0.022, y - 0.054, 0.314), 0.002, 0.002);
        joiner_plate(s, "Panel", joiner_cut8(s->w.m, w, d, 0.045), h - 0.046, h - 0.010, 0.006, 0.006);
        joiner_plate(s, "Dark", joiner_cut8(s->w.m, w - 0.06, d - 0.06, 0.036), h - 0.010, h - 0.004, 0.002, 0.);
        ON(s, xf_move(d3(0., -y - 0.0005, h - 0.028))) joiner_soft_box(s, "Glow", d3(-w * 0.32, -0.0015, -0.003), d3(w * 0.32, 0.0015, 0.003), 0., 0.);
        desk_drawer(s, TEXT("Drawer"), "Panel", d2(-x + 0.026, x - 0.026), d2(0.316, h - 0.049), -y + 0.050, d - 0.12, how);
    } else {
        double t = 0.018;
        double z0 = 0.17, z1 = h - 0.02;
        for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) {
            if (IS(st, "worn")) {
                ON(s, xf_move(d3(sx * (x - 0.035), sy * (y - 0.035), 0.))) {
                    joiner_turned(s, main, ALL_OF(d2(0.011, 0.), d2(0.015, 0.02), d2(0.013, 0.05), d2(0.020, 0.09), d2(0.022, 0.12), d2(0.017, 0.14), d2(0.021, 0.155), d2(0.021, z0 + 0.004)), 18);
                }
            } else {
                joiner_limb(s, main, ALL3(d3(sx * (x - 0.02), sy * (y - 0.02), 0.), d3(sx * (x - 0.05), sy * (y - 0.05), z0 + 0.004)), ALL_OF(d2(0.017, 0.017), d2(0.032, 0.032)), 1., d3(0., 1., 0.));
            }
        }
        for (double sx = -1.; sx < 2.; sx += 2.) {
            double a = sx < 0. ? -x : x - t, b = sx < 0. ? -x + t : x;
            joiner_board(s, main, d3(a, -y, z0), d3(b, y, z1));
        }
        joiner_board(s, main, d3(-x + t, -y, z0), d3(x - t, y - 0.012, z0 + t));
        joiner_board(s, main, d3(-x + t, -y + 0.02, z0 + (z1 - z0) * 0.47), d3(x - t, y - 0.012, z0 + (z1 - z0) * 0.47 + 0.014));
        joiner_board(s, main, d3(-x + t, y - 0.012, z0), d3(x - t, y - 0.004, z1));
        joiner_soft_box(s, main, d3(-x - 0.008, -y - 0.012, z1), d3(x + 0.008, y, h), 0.006, 0.005);
        double m_ = z0 + (z1 - z0) * 0.47 + 0.014;
        if (IS(st, "worn")) {
            // Its lower drawer is lost.
            desk_drawer(s, TEXT("Drawer"), main, d2(-x + t, x - t), d2(m_, z1), -y, d - 0.05, how);
        } else {
            const D2 of3[] = {d2(z0 + t, m_ - 0.014), d2(m_, z1)};
            for (size_t i2 = 0; i2 < COUNT(of3); i2++) {
                size_t k = i2;
                D2 z = of3[i2];
                desk_drawer(s, joiner_say(s->w.m, "Drawer%zu", k + 1), main, d2(-x + t, x - t), z, -y, d - 0.05, how);
            }
        }
    }
}
static void plank_top(Shop *s, double w, double d, double z, double t, size_t n) {
    Cut c = CUT(0.006, 0.0022, 0., 0, 0.18);
    Cut was = s->cut;
    s->cut = c;
    double e = 0.085;
    joiner_boards(s, "Wood", d3(-w / 2. + e, -d / 2., z - t), d3(w / 2. - e, d / 2., z), 1, n, 0.003, 0.);
    // Boards across its ends keep it flat, pegged.
    for (double sx = -1.; sx < 2.; sx += 2.) {
        double a = sx < 0. ? -w / 2. : w / 2. - e + 0.002, b = sx < 0. ? -w / 2. + e - 0.002 : w / 2.;
        joiner_board(s, "Wood", d3(a, -d / 2. - 0.004, z - t - 0.002), d3(b, d / 2. + 0.004, z + 0.001));
        for (size_t k = 0; k < n; k++) {
            double y = -d / 2. + d * ((double)k + 0.5) / (double)n;
            joiner_stud(s, "Trim", d3(sx * (w / 2. - e * 0.5), y, z + 0.001), d3(0., 0., 1.), 0.0075, 0.0018);
        }
    }
    s->cut = was;
}
static double q(double a, double w2, double t2) { return exp(-square((t2 - a) / w2)); }
static double prof(double t2, double half) {
    return half * (0.62 + 0.38 * square(2. * t2 - 1.) + 0.24 * q(0.52, 0.12, t2) - 0.14 * q(0.30, 0.07, t2) - 0.12 * q(0.74, 0.07, t2));
}
static void trestle(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double t = 0.052;
    plank_top(s, w, d, h, t, d > 0.7 ? 4 : 3);
    double z1 = h - t;
    for (double sx = -1.; sx < 2.; sx += 2.) {
        double x = sx * (w / 2. - 0.42 * least(w / 2.2, 1.));
        // A slab cut like a vase, on a foot and under a bearer.
        double half = d * 0.29;
        size_t n = 26;
        double a = 0.075, b = z1 - 0.065;
        D2s o = {0};
        for (size_t i1 = 0; i1 <= n; i1++) { double q = (double)i1 / (double)n; PUSH(s->w.m, o, d2(prof(q, half), a + (b - a) * q)); }
        for (size_t i2 = n + 1; i2-- > 0; ) { double q = (double)i2 / (double)n; PUSH(s->w.m, o, d2(-prof(q, half), a + (b - a) * q)); }
        ON(s, xf_at(d3(x - 0.029, 0., 0.), d3(90., 0., 90.))) joiner_plate(s, "Wood", o, 0., 0.058, 0.005, 0.005);
        double f = d * 0.43;
        D2s foot = OWN2(s->w.m, d2(-f, 0.), d2(-f * 0.62, 0.), d2(-f * 0.55, 0.018), d2(f * 0.55, 0.018), d2(f * 0.62, 0.), d2(f, 0.), d2(f, 0.030), d2(f * 0.86, 0.062), d2(f * 0.5, 0.082), d2(-f * 0.5, 0.082), d2(-f * 0.86, 0.062), d2(-f, 0.030));
        ON(s, xf_at(d3(x - 0.042, 0., 0.), d3(90., 0., 90.))) joiner_plate(s, "Wood", foot, 0., 0.084, 0.005, 0.005);
        double f2 = d * 0.45;
        D2s head = OWN2(s->w.m, d2(-f2, z1), d2(-f2, z1 - 0.022), d2(-f2 * 0.8, z1 - 0.068), d2(f2 * 0.8, z1 - 0.068), d2(f2, z1 - 0.022), d2(f2, z1));
        ON(s, xf_at(d3(x - 0.038, 0., 0.), d3(90., 0., 90.))) joiner_plate(s, "Wood", head, 0., 0.076, 0.004, 0.004);
        // The end of the rail comes through, with a wedge in it.
        joiner_block(s, "Trim", d3(x + sx * 0.052 - 0.010, -0.014, h * 0.32 - 0.052), d3(x + sx * 0.052 + 0.010, 0.014, h * 0.32 + 0.098), cut_bevel(s->cut, 0.003));
    }
    double l = w / 2. - 0.42 * least(w / 2.2, 1.) + 0.10;
    Cut cut3 = s->cut;
    cut3.bevel = 0.006;
    cut3.rough = 0.002;
    joiner_block(s, "Wood", d3(-l, -0.024, h * 0.32 - 0.052), d3(l, 0.024, h * 0.32 + 0.052), cut3);
}
static void coffee(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    joiner_plate(s, "Glass", joiner_rr(s->w.m, w, d, 0.06, shop_seg(s, 9)), h - 0.012, h, 0.003, 0.003);
    double x = w / 2. - 0.09, y = d / 2. - 0.08;
    for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) {
        joiner_limb(s, "Wood", ALL3(d3(sx * (x + 0.045), sy * (y + 0.03), 0.), d3(sx * x, sy * y, h * 0.55), d3(sx * (x + 0.012), sy * (y + 0.008), h - 0.014)), ALL_OF(d2(0.022, 0.022), d2(0.038, 0.038), d2(0.024, 0.024)), 1., d3(0., 1., 0.));
        ON(s, xf_move(d3(sx * (x + 0.012), sy * (y + 0.008), h - 0.0145))) joiner_turned(s, "Rubber", ALL_OF(d2(0.010, 0.), d2(0.010, 0.0024)), 14);
    }
    for (double sy = -1.; sy < 2.; sy += 2.) {
        joiner_limb(s, "Wood", ALL3(d3(-x, sy * y, h * 0.52), d3(x, sy * y, h * 0.52)), ALL_OF(d2(0.018, 0.034), d2(0.018, 0.034)), 0.6, d3(0., 0., 1.));
    }
    for (double sx = -1.; sx < 2.; sx += 2.) {
        joiner_limb(s, "Wood", ALL3(d3(sx * x, -y, h * 0.52), d3(sx * x, y, h * 0.52)), ALL_OF(d2(0.018, 0.034), d2(0.018, 0.034)), 0.6, d3(0., 0., 1.));
    }
    size_t n = 12;
    for (size_t k = 0; k < n; k++) {
        double u = -x + 0.03 + (2. * x - 0.06) * (double)k / (double)(n - 1);
        joiner_limb(s, "Wood", ALL3(d3(u, -y, h * 0.52 + 0.012), d3(u, y, h * 0.52 + 0.012)), ALL_OF(d2(0.022, 0.010), d2(0.022, 0.010)), 0.4, d3(0., 0., 1.));
    }
    // Two books left on the slats.
    ON(s, xf_at(d3(-0.22, 0.10, h * 0.52 + 0.0175), d3(0., 0., 12.))) ON(s, xf_at(d3(0., 0., 0.), d3(0., 90., 0.))) { ON(s, xf_move(d3(-0.032, -0.11, 0.))) joiner_book(s, 0.032, 0.21, 0.29); }
    ON(s, xf_at(d3(-0.21, 0.11, h * 0.52 + 0.050), d3(0., 0., -9.))) ON(s, xf_at(d3(0., 0., 0.), d3(0., 90., 0.))) { ON(s, xf_move(d3(-0.022, -0.10, 0.))) joiner_book(s, 0.022, 0.17, 0.24); }
}
static double edge(double y, double out, double c, double d, double w) {
    double e = most(d / 2. - fabs(y), 0.);
    return w / 2. - out - (e < c ? c - sqrt(most(c * c - square(c - e), 0.)) : 0.);
}
static D3s slab_line(double z, double out, size_t m_, double a, double b, double d, Shop *s, double w) {
    Reals ys = {0};
    for (size_t i1 = 0; i1 <= m_; i1++) PUSH(s->w.m, ys, within(a + (b - a) * (double)i1 / (double)m_, -d / 2. + out, d / 2. - out));
    D3s v = {0};
    for (size_t i2 = 0; i2 < ys.n; i2++) PUSH(s->w.m, v, d3(edge(ys.p[i2], out, 0.045, d, w), ys.p[i2], z));
    for (size_t i3 = ys.n; i3-- > 0; ) PUSH(s->w.m, v, d3(-edge(ys.p[i3], out, 0.045, d, w), ys.p[i3], z));
    return v;
}
static void slab(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    size_t n = 5;
    // Staves glued up to one top, its edge drawn in below.
    for (size_t k = 0; k < n; k++) {
        double a = -d / 2. + d * (double)k / (double)n, b = -d / 2. + d * (double)(k + 1) / (double)n;
        size_t m_ = 8;
        joiner_shell(s, "Wood", (D3Rows){(D3s[]){slab_line(h - 0.034, 0.016, m_, a, b, d, s, w), slab_line(h - 0.024, 0.005, m_, a, b, d, s, w), slab_line(h - 0.012, 0.0008, m_, a, b, d, s, w), slab_line(h - 0.006, 0.0002, m_, a, b, d, s, w), slab_line(h - 0.002, 0.0012, m_, a, b, d, s, w), slab_line(h, 0.0036, m_, a, b, d, s, w)}, 6, 0});
    }
    double x = w / 2. - 0.13, y = d / 2. - 0.10;
    for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) {
        joiner_limb(s, "Wood", ALL3(d3(sx * (x + 0.055), sy * (y + 0.035), 0.), d3(sx * x, sy * y, h - 0.034)), ALL_OF(d2(0.026, 0.026), d2(0.054, 0.054)), 1., d3(0., 1., 0.));
        ON(s, xf_at(d3(sx * (x + 0.0545), sy * (y + 0.0345), 0.), d3(0., 0., 0.))) {
            joiner_turned(s, "Brass", ALL_OF(d2(0.0135, 0.), d2(0.0142, 0.002), d2(0.0162, 0.050), d2(0.0155, 0.052)), 20);
        }
    }
    for (double sy = -1.; sy < 2.; sy += 2.) {
        joiner_limb(s, "Wood", ALL3(d3(-x, sy * (y - 0.002), h - 0.066), d3(x, sy * (y - 0.002), h - 0.066)), ALL_OF(d2(0.022, 0.064), d2(0.022, 0.064)), 0.35, d3(0., 0., 1.));
    }
    for (double sx = -1.; sx < 2.; sx += 2.) {
        joiner_limb(s, "Wood", ALL3(d3(sx * (x - 0.002), -y, h - 0.066), d3(sx * (x - 0.002), y, h - 0.066)), ALL_OF(d2(0.022, 0.064), d2(0.022, 0.064)), 0.35, d3(0., 0., 1.));
    }
}
static void enamel(Shop *s, const RRoomPiece *p) {
    // A kitchen table with an enamelled top, chipped, and one drawer.
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double x = w / 2., y = d / 2.;
    joiner_soft_box(s, "Enamel", d3(-x, -y, h - 0.020), d3(x, y, h), 0.035, 0.009);
    double l = 0.050;
    for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) {
        double a = sx * (x - 0.075), b = sy * (y - 0.075);
        joiner_block(s, "Painted", d3(a - l / 2., b - l / 2., h - 0.16), d3(a + l / 2., b + l / 2., h - 0.019), cut_bevel(s->cut, 0.003));
        ON(s, xf_move(d3(a, b, 0.))) {
            double z = h - 0.158;
            joiner_turned(s, "Painted", ALL_OF(d2(0.012, 0.), d2(0.015, 0.012), d2(0.014, 0.05), d2(0.017, 0.11), d2(0.019, 0.13), d2(0.014, 0.15), d2(0.016, 0.17), d2(0.022, z * 0.62), d2(0.024, z * 0.80), d2(0.017, z * 0.88), d2(0.023, z * 0.92), d2(0.023, z * 0.95), d2(0.017, z * 0.975), d2(0.024, z)), 20);
        }
    }
    double i = x - 0.10, j = y - 0.10;
    for (double sx = -1.; sx < 2.; sx += 2.) {
        joiner_board(s, "Painted", d3(sx * (x - 0.066) - 0.010, -j, h - 0.125), d3(sx * (x - 0.066) + 0.010, j, h - 0.019));
    }
    joiner_board(s, "Painted", d3(-i, y - 0.076, h - 0.125), d3(i, y - 0.056, h - 0.019));
    double k = 0.21;
    for (double sx = -1.; sx < 2.; sx += 2.) {
        double a = sx < 0. ? -i : k, b = sx < 0. ? -k : i;
        joiner_board(s, "Painted", d3(a, -y + 0.056, h - 0.125), d3(b, -y + 0.076, h - 0.019));
    }
    joiner_board(s, "Painted", d3(-k, -y + 0.056, h - 0.125), d3(k, -y + 0.076, h - 0.116));
    desk_drawer(s, TEXT("Drawer"), "Painted", d2(-k, k), d2(h - 0.116, h - 0.022), -y + 0.057, d * 0.62, TEXT("worn"));
}
static void holo(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double c = d * 0.24;
    bool low = IS(p->kind, "coffee");
    joiner_plate(s, "Dark", joiner_cut8(s->w.m, w * 0.52, d * 0.52, c * 0.5), 0., 0.030, 0.004, 0.);
    joiner_plate(s, "Panel", joiner_cut8(s->w.m, w * 0.46, d * 0.44, c * 0.42), 0.030, 0.046, 0.005, 0.);
    // Its foot: two blades and a light between.
    double z1 = h - 0.095;
    for (double sx = -1.; sx < 2.; sx += 2.) {
        double x = sx * w * 0.13;
        D2s o = OWN2(s->w.m, d2(-d * 0.20, 0.044), d2(d * 0.20, 0.044), d2(d * 0.15, z1 * 0.5), d2(d * 0.27, z1), d2(-d * 0.27, z1), d2(-d * 0.15, z1 * 0.5));
        ON(s, xf_at(d3(x - 0.035, 0., 0.), d3(90., 0., 90.))) joiner_plate(s, "Panel", o, 0., 0.070, 0.010, 0.010);
        D2s o2 = {0};
        for (size_t i1 = 0; i1 < o.n; i1++) PUSH(s->w.m, o2, d2(o.p[i1].c[0] * 0.72, 0.044 + (o.p[i1].c[1] - 0.044) * 0.84 + (z1 - 0.044) * 0.08));
        ON(s, xf_at(d3(sx > 0. ? x + 0.033 : x - 0.039, 0., 0.), d3(90., 0., 90.))) joiner_plate(s, "Dark", o2, 0., 0.006, 0.002, 0.002);
    }
    joiner_soft_box(s, "Dark", d3(-w * 0.10, -d * 0.09, 0.044), d3(w * 0.10, d * 0.09, z1), 0.012, 0.004);
    for (double sy = -1.; sy < 2.; sy += 2.) {
        joiner_soft_box(s, "Glow", d3(-w * 0.055, sy * d * 0.09 - 0.0035, z1 * (low ? 0.35 : 0.22)), d3(w * 0.055, sy * d * 0.09 + 0.0035, z1 * 0.86), 0., 0.);
    }
    joiner_plate(s, "Dark", joiner_cut8(s->w.m, w * 0.80, d * 0.72, c * 0.8), z1, z1 + 0.030, 0.004, 0.004);
    joiner_plate(s, "Panel", joiner_cut8(s->w.m, w, d, c), z1 + 0.030, h - 0.012, 0.016, 0.022);
    joiner_plate(s, "Glow", joiner_cut8(s->w.m, w - 0.096, d - 0.096, c - 0.030), h - 0.012, h - 0.0095, 0., 0.);
    joiner_plate(s, "Screen", joiner_cut8(s->w.m, w - 0.110, d - 0.110, c - 0.034), h - 0.0095, h - 0.004, 0.002, 0.);
    for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) ON(s, xf_move(d3(sx * (w / 2. - 0.028), sy * (d / 2. - c - 0.02), h - 0.012))) {
        joiner_turned(s, "Steel", ALL_OF(d2(0.0085, 0.), d2(0.0085, 0.003), d2(0.007, 0.0045), d2(0.004, 0.0045), d2(0.004, 0.0015)), 6);
    }
}
void desk_table(Shop *s, const RRoomPiece *p) {
    if (IS(p->what, "desk") && IS(p->style, "medieval")) desk_old(s, p);
    else if (IS(p->what, "desk") && IS(p->style, "modern")) desk_modern(s, p);
    else if (IS(p->what, "desk") && IS(p->style, "worn")) desk_pedestal(s, p);
    else if (IS(p->what, "desk")) desk_scifi(s, p);
    else if (IS(p->kind, "counter") && IS(p->style, "medieval")) bar_old(s, p);
    else if (IS(p->kind, "counter") && IS(p->style, "scifi")) counter_scifi(s, p);
    else if (IS(p->kind, "counter")) counter(s, p, IS(p->style, "worn"));
    else if (IS(p->kind, "round") && IS(p->style, "medieval")) round_old(s, p);
    else if (IS(p->kind, "round") && IS(p->style, "scifi")) round_scifi(s, p);
    else if (IS(p->kind, "round")) round_modern(s, p);
    else if (IS(p->kind, "side")) side(s, p, p->style);
    else if ((IS(p->kind, "coffee") && IS(p->style, "medieval")) || (IS(p->kind, "dining") && IS(p->style, "medieval"))) trestle(s, p);
    else if (IS(p->kind, "coffee") && IS(p->style, "modern")) coffee(s, p);
    else if (IS(p->kind, "dining") && IS(p->style, "modern")) slab(s, p);
    else if ((IS(p->kind, "dining") || IS(p->kind, "coffee")) && IS(p->style, "worn")) enamel(s, p);
    else holo(s, p);
}
