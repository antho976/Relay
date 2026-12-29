// What stands about: what is on tables, hangs on walls and lies on floors. The C of src/world/room/small.rs.
#include "room/pieces.h"
D3 trinket_usual(Text kind) {
    if (IS(kind, "curtain")) return d3(2.30, 0.16, 2.50);
    else if (IS(kind, "banner")) return d3(0.80, 0.08, 1.70);
    else if (IS(kind, "supper")) return d3(0.80, 0.50, 0.30);
    else if (IS(kind, "papers")) return d3(0.70, 0.45, 0.12);
    else if (IS(kind, "glassware")) return d3(0.80, 0.40, 0.34);
    else if (IS(kind, "bottles")) return d3(0.90, 0.20, 0.32);
    else if (IS(kind, "barrel")) return d3(0.62, 0.62, 0.86);
    else if (IS(kind, "bucket")) return d3(0.31, 0.31, 0.30);
    else if (IS(kind, "plant")) return d3(0.50, 0.50, 0.95);
    else if (IS(kind, "picture")) return d3(0.90, 0.04, 0.65);
    else if (IS(kind, "chains")) return d3(0.90, 0.10, 1.00);
    else if (IS(kind, "tank")) return d3(0.90, 0.90, 2.30);
    else if (IS(kind, "monitor")) return d3(0.80, 0.50, 0.50);
    else if (IS(kind, "web")) return d3(0.90, 0.10, 0.90);
    else if (IS(kind, "cobweb")) return d3(0.70, 0.70, 0.60);
    else return d3(1.60, 1.60, 0.05);
}
static D3s line(double v, size_t n, double x, double to, Curve z, Shop *s) {
    D3s l3 = {0};
    for (size_t i4 = 0; i4 <= n; i4++) { double q = x + (to - x) * (double)i4 / (double)n; PUSH(s->w.m, l3, d3(q, v, z.f(z.of, q))); }
    return l3;
}
/// Writing between two margins, a dark stroke for each word, larger over the first line where a page begins.
static void written(Shop *s, D2 p1, D2 p2, double step, bool head, Curve z) {
    double x0 = p1.c[0], x1 = p1.c[1], y0_ = p2.c[0], y1_ = p2.c[1];
    if (s->w.level > 0) return;
    size_t rows = many_of((y1_ - y0_) / step);
    for (size_t r = 0; r < rows; r++) {
        double y = y1_ - (double)r * step;
        // A gap under the heading and between paragraphs, whose last line stops short.
        if ((head && r == 1) || r % 8 == 7) continue;
        double end;
        if (head && r == 0) end = x0 + (x1 - x0) * 0.55;
        else if (r % 8 == 6) end = x0 + (x1 - x0) * FROM(s->w.d, 0.3, 0.7);
        else end = x1 - FROM(s->w.d, 0., 0.010);
        double tall = head && r == 0 ? 0.0044 : 0.0021;
        double x = x0;
        while (x < end - 0.004) {
            double to = least(x + FROM(s->w.d, 0.006, 0.021), end);
            size_t n = 1 + many_of((to - x) / 0.012);
            joiner_sheet_of(s, "Ink", (D3Rows){(D3s[]){line(y, n, x, to, z, s), line(y + tall, n, x, to, z, s)}, 2, 0});
            x = to + 0.0032;
        }
    }
}
/// A vessel of clay, wood or metal that can be looked into: how wide it is from its foot up, and its wall.
void trinket_pot(Shop *s, const char *mat, D3 p, D2s out, double wall, size_t seg) {
    // What has a belly is round between the places told; its foot stays sharp.
    D2s prof;
    if (out.n > 5 && s->w.level < 2) {
        D3s line = {0};
        D2s all1 = (D2s){out.p + 1, out.n - 1, 0};
        for (size_t i2 = 0; i2 < all1.n; i2++) PUSH(s->w.m, line, d3(all1.p[i2].c[0], 0., all1.p[i2].c[1]));
        D2s l3 = {0};
        D3s all4 = curve_spline(s->w.m, line, false, 4);
        { PUSH(s->w.m, l3, out.p[0]); }
        for (size_t i5 = 0; i5 < all4.n; i5++) PUSH(s->w.m, l3, d2(most(all4.p[i5].c[0], 0.001), all4.p[i5].c[2]));
        prof = l3;
    } else {
        prof = D2s_of(s->w.m, out.p, out.n);
    }
    D2 top = out.p[out.n - 1];
    PUSH(s->w.m, prof, d2(top.c[0] - wall * 0.5, top.c[1] + wall * 0.3));
    for (size_t i6 = out.n; i6-- > 0; ) {
        D2 q = out.p[i6];
        if (q.c[0] > wall * 1.5) PUSH(s->w.m, prof, d2(q.c[0] - wall, most(q.c[1], out.p[0].c[1] + wall)));
    }
    PUSH(s->w.m, prof, d2(0., out.p[0].c[1] + wall));
    ON(s, xf_move(p)) joiner_turned(s, mat, prof, seg);
}
static void mug(Shop *s, const char *mat, D3 p, double r, double h, double yaw) {
    trinket_pot(s, mat, p, ALL_OF(d2(r * 0.92, 0.), d2(r, h * 0.05), d2(r * 0.97, h * 0.4), d2(r * 0.95, h * 0.85), d2(r, h)), 0.0045, 26);
    ON(s, xf_at(p, d3(0., 0., yaw))) {
        joiner_limb(s, mat, ALL3(d3(r * 0.95, 0., h * 0.80), d3(r * 1.35, 0., h * 0.80), d3(r * 1.60, 0., h * 0.55), d3(r * 1.38, 0., h * 0.26), d3(r * 0.95, 0., h * 0.20)), ALL_OF(d2(0.013, 0.007), d2(0.013, 0.007), d2(0.013, 0.007)), 0.9, d3(0., 1., 0.));
    }
}
static double loaf_1(const void *of_, double t) { (void)of_; return 0.0042 * sqrt(most(1. - square(2. * t - 1.), 0.05)); }
/// A loaf that lies with its middle at `p`: `a` half its length, `r` how high its back is, cut across before it was baked.
void trinket_loaf(Shop *s, D3 p, double a, double r, double yaw) {
    ON(s, xf_at(p, d3(0., 0., yaw))) {
        D3s line = {0};
        for (size_t i1 = 0; i1 <= 14; i1++) { double t = 2. * (double)i1 / 14. - 1.; PUSH(s->w.m, line, d3(a * sin(t * 1.3) / sin(1.3), 0., r * 0.62)); }
        size_t seg = shop_seg(s, 28);
        D3Rows lines = {0};
        for (size_t i3 = 0; i3 < line.n; i3++) {
            double u = within(line.p[i3].c[0] / a, -0.999, 0.999);
            double w = r * most(sqrt(1. - pow(fabs(u), 2.6)), 0.05);
            double lump = 1. + 0.035 * sin((double)i3 * 1.7 + yaw);
            D3s l4 = {0};
            for (size_t i5 = 0; i5 < seg; i5++) {
                double g = TAU64 * (double)i5 / (double)seg;
                double z = w * sin(g);
                PUSH(s->w.m, l4, d3(line.p[i3].c[0], w * 1.18 * lump * cos(g), r * 0.55 + (z < 0. ? z * 0.55 : z * lump)));
            }
            PUSH(s->w.m, lines, l4);
        }
        joiner_shell(s, "Crust", lines);
        if (s->w.level == 0) {
            const double of7[] = {-0.42, 0., 0.42};
            for (size_t i6 = 0; i6 < COUNT(of7); i6++) {
                double u = of7[i6];
                D3s c = {0};
                for (size_t u2 = 0; u2 <= 8; u2++) {
                    double v = 2. * (double)u2 / 8. - 1.;
                    double g = PI64 / 2. + v * 0.75;
                    double x = a * (u + 0.10 * v);
                    double w = r * sqrt(1. - pow(fabs(x / a), 2.6));
                    PUSH(s->w.m, c, d3(x, w * 1.18 * cos(g), r * 0.55 + w * sin(g)));
                }
                joiner_taper(s, "Paper", c, (Curve){loaf_1, NULL}, 8);
            }
        }
    }
}
/// What stands on the worktop of a kitchen: over a unit `w` wide, its top at `z`; `k` says which of them it is.
void trinket_dress(Shop *s, Text style, size_t k, double w, double z) {
    double x = w / 2.;
    size_t is1 = k % 2;
    if (IS(style, "medieval") && is1 == 0) {
        ON(s, xf_at(d3(-x * 0.28, -0.06, z), d3(0., 0., 9.))) {
            joiner_soft_box(s, "Trim", d3(-0.17, -0.115, 0.), d3(0.17, 0.115, 0.020), 0.012, 0.004);
            joiner_limb(s, "Steel", ALL3(d3(0.02, -0.075, 0.0225), d3(0.13, -0.080, 0.0225)), ALL_OF(d2(0.026, 0.0018), d2(0.010, 0.0012)), 0.1, d3(0., 0., 1.));
            joiner_limb(s, "Wood", ALL3(d3(-0.075, -0.070, 0.029), d3(0.022, -0.075, 0.029)), ALL_OF(d2(0.019, 0.014), d2(0.019, 0.014)), 0.8, d3(0., 0., 1.));
        }
        trinket_loaf(s, d3(-x * 0.28, -0.03, z + 0.020), 0.115, 0.055, 24.);
        trinket_pot(s, "Clay", d3(x * 0.62, 0.12, z), ALL_OF(d2(0.050, 0.), d2(0.056, 0.006), d2(0.082, 0.060), d2(0.088, 0.110), d2(0.070, 0.175), d2(0.052, 0.200), d2(0.056, 0.222)), 0.006, 32);
        trinket_pot(s, "Pewter", d3(x * 0.18, 0.17, z), ALL_OF(d2(0.040, 0.), d2(0.042, 0.004), d2(0.038, 0.050), d2(0.036, 0.100), d2(0.040, 0.106)), 0.0035, 28);
    } else if (IS(style, "medieval")) {
        const double of4[] = {0.115, 0.108, 0.098};
        for (size_t i3 = 0; i3 < COUNT(of4); i3++) {
            size_t i = i3;
            double r = of4[i3];
            trinket_pot(s, "Clay", d3(-x * 0.35, 0.05, z + 0.020 * (double)i), ALL_OF(d2(r * 0.4, 0.), d2(r * 0.45, 0.005), d2(r * 0.85, r * 0.42), d2(r, r * 0.66)), 0.0055, 32);
        }
        trinket_pot(s, "Clay", d3(x * 0.45, 0.10, z), ALL_OF(d2(0.048, 0.), d2(0.052, 0.005), d2(0.070, 0.090), d2(0.060, 0.170), d2(0.040, 0.215), d2(0.046, 0.240)), 0.0055, 32);
    } else if (IS(style, "modern") && is1 == 0) {
        ON(s, xf_at(d3(-x * 0.35, 0.255, z + 0.003), d3(-9., 0., 0.))) joiner_soft_box(s, "Trim", d3(-0.14, -0.009, 0.), d3(0.14, 0.009, 0.40), 0.006, 0.003);
        trinket_pot(s, "Ceramic", d3(x * 0.30, 0.08, z), ALL_OF(d2(0.050, 0.), d2(0.058, 0.004), d2(0.110, 0.045), d2(0.128, 0.082)), 0.005, 40);
    } else if (IS(style, "modern")) {
        trinket_pot(s, "Ceramic", d3(x * 0.45, 0.13, z), ALL_OF(d2(0.040, 0.), d2(0.046, 0.004), d2(0.066, 0.080), d2(0.050, 0.170), d2(0.026, 0.215), d2(0.030, 0.235)), 0.0045, 36);
        mug(s, "Ceramic", d3(-x * 0.20, -0.02, z), 0.040, 0.092, 30.);
    } else if (IS(style, "worn") && is1 == 0) {
        const struct { double f0; double f1; } of7[] = {{0.062, 0.175}, {0.054, 0.145}, {0.046, 0.115}};
        for (size_t i6 = 0; i6 < COUNT(of7); i6++) {
            size_t i = i6;
            double r = of7[i6].f0, h = of7[i6].f1;
            double u = -x * 0.45 + 0.135 * (double)i;
            ON(s, xf_move(d3(u, 0.17, z))) {
                joiner_turned(s, "Enamel", ALL_OF(d2(0., 0.), d2(r - 0.002, 0.), d2(r, 0.003), d2(r, h), d2(0., h)), 32);
                joiner_turned(s, "Tin", ALL_OF(d2(r + 0.0022, h - 0.016), d2(r + 0.0022, h + 0.003), d2(r - 0.004, h + 0.008), d2(0.012, h + 0.012), d2(0.008, h + 0.020), d2(0.012, h + 0.028), d2(0., h + 0.031)), 32);
            }
        }
    } else if (IS(style, "worn")) {
        mug(s, "Enamel", d3(-x * 0.3, 0.02, z), 0.041, 0.080, 200.);
        trinket_loaf(s, d3(x * 0.35, 0.06, z), 0.10, 0.050, -20.);
    } else {
        ON(s, xf_move(d3(-x * 0.35 + 0.3 * x * (double)(k % 2), 0.14, z))) {
            joiner_turned(s, "Panel", ALL_OF(d2(0., 0.), d2(0.058, 0.), d2(0.060, 0.004), d2(0.060, 0.030)), 32);
            joiner_turned(s, "Glow", ALL_OF(d2(0.056, 0.030), d2(0.056, 0.036)), 32);
            joiner_turned(s, "Dark", ALL_OF(d2(0.060, 0.036), d2(0.060, 0.150), d2(0.052, 0.166), d2(0.030, 0.172), d2(0., 0.172)), 32);
        }
        mug(s, "Panel", d3(x * 0.42, 0.0, z), 0.036, 0.085, 20.);
    }
}
static double w(double b, size_t n) { return TAU64 * b / (double)n * 0.992; }
/// A barrel or a tub of staves, `r` at its ends and `mid` where it is widest.
static void staves(Shop *s, double r, double mid, double h, size_t n, double t) {
    for (size_t k = 0; k < n; k++) {
        double a = TAU64 * (double)k / (double)n;
        double c = cos(a), q = sin(a);
        D3s line = {0};
        for (size_t i1 = 0; i1 < 5; i1++) {
            double u = (double)i1 / 4.;
            double b = (mid > r ? r + (mid - r) * (1. - square(2. * u - 1.)) : mid + (r - mid) * u) - t / 2.;
            PUSH(s->w.m, line, d3(b * c, b * q, h * u));
        }
        D2s sizes = {0};
        for (size_t i2 = 0; i2 < 5; i2++) {
            double u = (double)i2 / 4.;
            double b = mid > r ? r + (mid - r) * (1. - square(2. * u - 1.)) : mid + (r - mid) * u;
            PUSH(s->w.m, sizes, d2(w(b, n), t));
        }
        joiner_limb(s, "Wood", line, sizes, 0.18, d3(c, q, 0.));
    }
}
static D3s band_line(double r, double z2, Shop *s, size_t seg) {
    D3s l1 = {0};
    D2s all2 = joiner_disc(s->w.m, r, seg);
    for (size_t i3 = 0; i3 < all2.n; i3++) PUSH(s->w.m, l1, d3(all2.p[i3].c[0], all2.p[i3].c[1], z2));
    return l1;
}
static void band(Shop *s, double r0, double r1, double z, double w, size_t n) {
    // Round the corners of the staves.
    double over = 1. / cos(PI64 / (double)n);
    double r02 = r0 * over, r12 = r1 * over;
    size_t seg = shop_seg(s, 40);
    joiner_tube_of(s, "Iron", (D3Rows){(D3s[]){band_line(r02 + 0.0025, z, s, seg), band_line(r12 + 0.0025, z + w, s, seg), band_line(r12 - 0.004, z + w, s, seg), band_line(r02 - 0.004, z, s, seg)}, 4, 0});
    joiner_stud(s, "Iron", d3(0.4 * (r02 + r12) / 2., -sqrt(1. - 0.16) * (r02 + r12) / 2. - 0.002, z + w / 2.), d3(0.4, -0.916, 0.), 0.007, 0.004);
}
static double things_1(const void *of_, double none0) { (void)of_; (void)none0; return 0.006; }
static D3 things_place(size_t i, size_t j, double back, size_t nx, size_t nz, double top, double q, double x, double y) {
    double u = (double)i / (double)nx * 2. - 1., v = (double)j / (double)nz;
    double foot = 0.24 * (1. - fabs(u));
    double z = foot + (top - foot) * v;
    double deep = pow(1. - v, 0.7);
    double fold = 0.018 * deep * (sin(u * 7.2 + q) + 0.45 * sin(u * 15. + q * 2. + v * 1.5)) + 0.006 * sin(v * 5. + u * 2.);
    return d3(u * x * (1. - 0.035 * deep * (1. - u * u * 0.3)), least(y - 0.016 + fold + back, -0.004), z);
}
struct things_line { size_t nx; size_t nz; double top; double q; double x; double y; Shop *s; };
static D3s things_line(const void *of, size_t j) {
    const struct things_line *o = of;
    D3s l1 = {0};
    for (size_t i2 = 0; i2 <= o->nx; i2++) PUSH(o->s->w.m, l1, things_place(i2, j, 0., o->nx, o->nz, o->top, o->q, o->x, o->y));
    return l1;
}
struct other { size_t nx; size_t nz; double top; double q; double x; double y; Shop *s; };
static D3s things_other(const void *of, size_t j) {
    const struct other *o = of;
    D3s l3 = {0};
    for (size_t i4 = o->nx + 1; i4-- > 0; ) PUSH(o->s->w.m, l3, things_place(i4, j, 0.0025, o->nx, o->nz, o->top, o->q, o->x, o->y));
    return l3;
}
static D3 things_place_(size_t i, size_t j, double back, size_t nx, size_t nz, bool torn, double q, double up, double m_, double wide_, double e, double x, double y) {
    double u = (double)i / (double)nx, v = (double)j / (double)nz;
    double foot = 0.014 + (torn ? 0.10 * (0.5 + 0.5 * sin(u * 17. + q)) * (0.5 + 0.5 * cos(u * 7.3)) : 0.);
    double z = foot + (up - 0.022 - foot) * v;
    double a = u * m_ * TAU64 + q * 0.2 + 0.5 * sin(v * 2.1 + q) * (1. - v);
    double deep = 0.040 * (0.62 + 0.38 * (1. - v)) * (1. + 0.25 * sin(u * 5. + q));
    // The top is pinched where rings hold it.
    double open = 1. + 0.10 * square(1. - v) - 0.05 * sin(PI64 * v);
    double inner = (u - 0.5) * wide_ * open + 0.012 * sin(2. * a) * (1. - v * 0.4);
    return d3(e * (x - wide_ / 2. - 0.03) + inner, least(y + deep * sin(a) + back, -0.006), z);
}
static double things_2(const void *of_, double none0) { (void)of_; (void)none0; return 0.0009; }
static D3s things_line_(double y, double e, Shop *s) {
    D3s l17 = {0};
    for (size_t i18 = 0; i18 <= 8; i18++) {
        double u = (double)i18 / 8.;
        PUSH(s->w.m, l17, d3(e * (0.004 + 0.150 * u), y, 0.0045 + 0.020 * (1. - square(within(1. - u * 1.6, -0.6, 1.)) * 0.9) * (1. - u * 0.45)));
    }
    return l17;
}
static D3s shut(double y, double e, Shop *s) {
    D3s v = things_line_(y, e, s);
    for (size_t i19 = 8 + 1; i19-- > 0; ) PUSH(s->w.m, v, d3(e * (0.004 + 0.150 * (double)i19 / 8.), y, 0.0042));
    return v;
}
static double rise_at(const void *of_, double x) {
    (void)of_;
    double u = within((fabs(x) - 0.004) / 0.150, 0., 1.);
    return 0.0049 + 0.020 * (1. - square(within(1. - u * 1.6, -0.6, 1.)) * 0.9) * (1. - u * 0.45);
}
static void flask(Shop *s, double x, double y, double k, double g) {
    trinket_pot(s, "Glass", d3(x, y, 0.), ALL_OF(d2(0.036 * k, 0.), d2(0.043 * k, 0.004), d2(0.044 * k, 0.010), d2(0.017 * k, 0.088 * k), d2(0.015 * k, 0.125 * k), d2(0.018 * k, 0.130 * k)), g, 32);
    ON(s, xf_move(d3(x, y, 0.))) {
        joiner_turned(s, "Liquid", ALL_OF(d2(0.040 * k, 0.0035), d2(0.0415 * k, 0.010), d2(0.0290 * k, 0.046 * k), d2(0., 0.046 * k)), 28);
    }
}
static void beaker(Shop *s, double x, double y, double r, double h2, double full, double g) {
    trinket_pot(s, "Glass", d3(x, y, 0.), ALL_OF(d2(r * 0.94, 0.), d2(r, 0.004), d2(r, h2 * 0.97), d2(r * 1.05, h2)), g, 32);
    if (full > 0.) {
        ON(s, xf_move(d3(x, y, 0.))) joiner_turned(s, "Liquid", ALL_OF(d2(r - g * 1.4, 0.0035), d2(r - g * 1.4, h2 * full), d2(0., h2 * full)), 28);
    }
}
static D3s things_line__(double z2, double x, double e, double y, Shop *s) {
    D3s l26 = {0};
    for (size_t i27 = 0; i27 <= 8; i27++) { double a = -2.4 + 1.6 * (double)i27 / 8.; PUSH(s->w.m, l26, d3(x + e * cos(a), y + e * sin(a), z2)); }
    return l26;
}
static double f(double u, double r) { return r * 0.82 + r * 0.18 * (1. - square(2. * u - 1.)); }
static double cut(double x, double q) { return sqrt(most(q * q - x * x, 0.)); }
static double things_f(double u, double r) { return r * (0.80 + 0.20 * u); }
static D3s arc(double r, double z, Shop *s, size_t seg) {
    D3s l45 = {0};
    D2s all46 = joiner_disc(s->w.m, r, seg);
    for (size_t i47 = 0; i47 < all46.n; i47++) PUSH(s->w.m, l45, d3(all46.p[i47].c[0], all46.p[i47].c[1], z));
    return l45;
}
static D2s o(double r2, Shop *s) {
    D2s l48 = {0};
    for (size_t i49 = 0; i49 < 8; i49++) {
        double a = TAU64 * ((double)i49 + 0.5) / 8.;
        PUSH(s->w.m, l48, d2(r2 / cos(TAU64 / 16.) * cos(a), r2 / cos(TAU64 / 16.) * sin(a)));
    }
    return l48;
}
static D3s things_line___(double r2, double z, Shop *s) {
    D3s l50 = {0};
    D2s all51 = joiner_disc(s->w.m, r2, 44);
    for (size_t i52 = 0; i52 < all51.n; i52++) PUSH(s->w.m, l50, d3(all51.p[i52].c[0], all51.p[i52].c[1], z));
    return l50;
}
static D3 things_m(double u, D3 b, D3 e) { D3 val53; for (size_t k54 = 0; k54 < 3; k54++) val53.c[k54] = b.c[k54] + (e.c[k54] - b.c[k54]) * u; return val53; }
struct things_3 { double t; };
static double things_3(const void *of, double u) { const struct things_3 *o = of; return o->t * (u < 0.78 ? 0.72 + 0.36 * u : most(1. - (u - 0.78) / 0.22, 0.03)); }
void trinket_things(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    bool old = IS(p->style, "medieval");
    Text st = p->style;
    if (IS(p->kind, "web") || IS(p->kind, "cobweb")) web_hang(s, p);
    else if (IS(p->kind, "banner")) {
        // A cloth on a pole before a wall at y = 0, its foot at z = 0 cut to two tails.
        double x = w / 2.;
        bool sci = IS(st, "modern") || IS(st, "scifi");
        double top = h - 0.045;
        double y = -d * 0.55;
        joiner_bar(s, sci ? "Steel" : "Wood", ALL3(d3(-x - 0.06, y, h - 0.03), d3(0., y, h - 0.03), d3(x + 0.06, y, h - 0.03)), 0.014, 14);
        for (double e = -1.; e < 2.; e += 2.) {
            ON(s, xf_at(d3(e * (x + 0.06), y, h - 0.03), d3(0., 90. * e, 0.))) {
                joiner_turned(s, "Brass", ALL_OF(d2(0.014, -0.012), d2(0.020, -0.008), d2(0.020, 0.), d2(0.013, 0.004), d2(0.026, 0.022), d2(0.022, 0.040), d2(0.006, 0.052), d2(0., 0.053)), 18);
            }
            joiner_taper(s, "Iron", ALL3(d3(e * x * 0.86, -0.004, h - 0.02), d3(e * x * 0.86, y * 0.6, h - 0.028), d3(e * x * 0.86, y - 0.004, h - 0.046), d3(e * x * 0.86, y - 0.022, h - 0.028)), (Curve){things_1, NULL}, 8);
        }
        size_t nx = shop_seg(s, 40), nz = shop_seg(s, 34);
        double q = FROM(s->w.d, 0., 9.);
        struct things_line line_is = {nx, nz, top, q, x, y, s};
        struct other other_is = {nx, nz, top, q, x, y, s};
        D3Rows rows = {0};
        for (size_t i5 = 0; i5 <= nz; i5++) PUSH(s->w.m, rows, things_line(&line_is, i5));
        joiner_sheet_of(s, "Banner", rows);
        D3Rows rows2 = {0};
        for (size_t i6 = 0; i6 <= nz; i6++) PUSH(s->w.m, rows2, things_other(&other_is, i6));
        joiner_sheet_of(s, "Banner", rows2);
        // The sleeve its pole goes through.
        joiner_bar(s, "Banner", ALL3(d3(-x, y, h - 0.03), d3(0., y, h - 0.03), d3(x, y, h - 0.03)), 0.019, 16);
    } else if (IS(p->kind, "curtain")) {
        // Two lengths of cloth drawn aside on a pole before a window; the wall is y = 0, the floor z = 0.
        double x = w / 2., y = -d * 0.60;
        const char *rod = old || IS(st, "worn") ? "Iron" : IS(st, "modern") ? "Brass" : "Steel";
        double up = h - 0.04;
        joiner_bar(s, rod, ALL3(d3(-x - 0.05, y, up), d3(0., y, up), d3(x + 0.05, y, up)), 0.011, 14);
        for (double e = -1.; e < 2.; e += 2.) {
            ON(s, xf_at(d3(e * (x + 0.05), y, up), d3(0., 90. * e, 0.))) {
                joiner_turned(s, rod, ALL_OF(d2(0.011, 0.), d2(0.016, 0.003), d2(0.024, 0.016), d2(0.022, 0.032), d2(0.010, 0.042), d2(0., 0.043)), 18);
            }
            joiner_limb(s, rod, ALL3(d3(e * (x - 0.02), -0.002, up), d3(e * (x - 0.02), y, up)), ALL_OF(d2(0.012, 0.012), d2(0.012, 0.012)), 0.9, d3(0., 0., 1.));
            ON(s, xf_at(d3(e * (x - 0.02), 0., up), d3(90., 0., 0.))) {
                joiner_turned(s, rod, ALL_OF(d2(0.024, 0.), d2(0.023, 0.005), d2(0.010, 0.007), d2(0., 0.008)), 18);
            }
        }
        const double of9[] = {-1., 1.};
        for (size_t i8 = 0; i8 < COUNT(of9); i8++) {
            size_t k = i8;
            double e = of9[i8];
            double wide_ = w * (0.235 + FROM(s->w.d, -0.02, 0.02));
            size_t nx = shop_seg(s, 84), nz = shop_seg(s, 22);
            double q = FROM(s->w.d, 0., 9.);
            double m_ = 6.5 + FROM(s->w.d, -0.4, 0.4);
            bool torn = IS(st, "worn") && k == 1;
            D3Rows rows = {0};
            for (size_t i10 = 0; i10 <= nz; i10++) {
                D3s l11 = {0};
                for (size_t i12 = 0; i12 <= nx; i12++) PUSH(s->w.m, l11, things_place_(i12, i10, 0., nx, nz, torn, q, up, m_, wide_, e, x, y));
                PUSH(s->w.m, rows, l11);
            }
            joiner_sheet_of(s, "Drape", rows);
            D3Rows rows2 = {0};
            for (size_t i13 = 0; i13 <= nz; i13++) {
                D3s l14 = {0};
                for (size_t i15 = nx + 1; i15-- > 0; ) PUSH(s->w.m, l14, things_place_(i15, i13, 0.002, nx, nz, torn, q, up, m_, wide_, e, x, y));
                PUSH(s->w.m, rows2, l14);
            }
            joiner_sheet_of(s, "Drape", rows2);
            for (size_t i = 0; i < 7; i++) {
                double cx = e * (x - wide_ / 2. - 0.03) + (((double)i + 0.5) / 7. - 0.5) * wide_;
                D3s ring = {0};
                for (size_t i16 = 0; i16 < 14; i16++) {
                    double a = TAU64 * (double)i16 / 14.;
                    PUSH(s->w.m, ring, d3(cx, y + 0.019 * sin(a), up - 0.006 + 0.019 * cos(a)));
                }
                joiner_hoop(s, rod, ring, 0.0022, 6);
            }
        }
    } else if (IS(p->kind, "supper")) {
        size_t n = p->n == 0 ? 2 : (size_t)p->n;
        const char *dish = old ? "Pewter" : "Ceramic";
        for (size_t k = 0; k < n; k++) {
            double x = -w / 2. + w * ((double)k + 0.5) / (double)n + FROM(s->w.d, -0.03, 0.03);
            double y = k % 2 == 0 ? -d * 0.24 : d * 0.24;
            double r = 0.115;
            ON(s, xf_move(d3(x, y, 0.))) {
                joiner_turned(s, dish, ALL_OF(d2(r * 0.55, 0.), d2(r * 0.60, 0.004), d2(r * 0.95, 0.017), d2(r, 0.020), d2(r * 0.985, 0.0225), d2(r * 0.90, 0.0195), d2(r * 0.62, 0.0085), d2(0., 0.007)), 36);
            }
            double turn_ = FROM(s->w.d, 0., 360.);
            // Bread, broken, and a bowl on every second plate.
            if (k % 2 == 0) {
                double t = FROM(s->w.d, -60., 60.);
                trinket_loaf(s, d3(x - 0.01, y, 0.007), 0.075, 0.040, t);
            } else {
                trinket_pot(s, old ? "Clay" : "Ceramic", d3(x, y, 0.009), ALL_OF(d2(0.035, 0.), d2(0.038, 0.006), d2(0.062, 0.026), d2(0.074, 0.050)), 0.005, 28);
                ON(s, xf_move(d3(x, y, 0.045))) joiner_plate(s, "Broth", joiner_disc(s->w.m, 0.066, 24), 0., 0.002, 0., 0.);
            }
            double side = k % 2 == 0 ? 1. : -1.;
            mug(s, old ? "Clay" : "Ceramic", d3(x + side * 0.165, y + side * 0.05, 0.), 0.040, 0.105, turn_);
            // A spoon.
            D2 q = d2(x - side * 0.150, y - 0.06);
            joiner_limb(s, old ? "Trim" : "Steel", ALL3(d3(q.c[0], q.c[1], 0.004), d3(q.c[0] + 0.004, q.c[1] + 0.06, 0.007), d3(q.c[0] + 0.006, q.c[1] + 0.11, 0.005), d3(q.c[0] + 0.010, q.c[1] + 0.145, 0.004)), ALL_OF(d2(0.010, 0.005), d2(0.007, 0.004), d2(0.012, 0.004), d2(0.030, 0.005)), 0.9, d3(0., 0., 1.));
        }
        D2 c = n < 3 ? d2(0., 0.) : d2(w * 0.02, 0.);
        trinket_pot(s, old ? "Clay" : "Ceramic", d3(c.c[0] + 0.09, c.c[1] + 0.03, 0.), ALL_OF(d2(0.050, 0.), d2(0.054, 0.006), d2(0.082, 0.070), d2(0.084, 0.110), d2(0.062, 0.165), d2(0.044, 0.195), d2(0.047, 0.225)), 0.006, 30);
        joiner_limb(s, old ? "Clay" : "Ceramic", ALL3(d3(c.c[0] + 0.050, c.c[1] + 0.03, 0.212), d3(c.c[0] + 0.005, c.c[1] + 0.03, 0.215), d3(c.c[0] - 0.018, c.c[1] + 0.03, 0.165), d3(c.c[0] + 0.012, c.c[1] + 0.03, 0.105)), ALL_OF(d2(0.018, 0.010), d2(0.018, 0.010), d2(0.018, 0.010)), 0.9, d3(0., 1., 0.));
        if (old) {
            ON(s, xf_move(d3(c.c[0] - 0.12, c.c[1] - 0.02, 0.))) {
                joiner_turned(s, "Iron", ALL_OF(d2(0.050, 0.), d2(0.052, 0.003), d2(0.050, 0.010), d2(0.030, 0.007), d2(0.022, 0.010), d2(0.021, 0.030), d2(0.017, 0.030), d2(0.017, 0.012), d2(0., 0.011)), 26);
            }
            lit_candle(s, c.c[0] - 0.12, c.c[1] - 0.02, 0.012, 0.0155, 0.15);
        }
    } else if (IS(p->kind, "papers")) {
        D2s sheet = joiner_rr(s->w.m, 0.21, 0.297, 0.0008, 0);
        size_t n = p->n == 0 ? 9 : (size_t)p->n * 3;
        for (size_t k = 0; k < n; k++) {
            double x, y, a;
            if (k < n / 2) {
                x = -w * 0.26 + FROM(s->w.d, -0.008, 0.008);
                y = 0.02 + FROM(s->w.d, -0.008, 0.008);
                a = FROM(s->w.d, -4., 4.);
            } else {
                x = FROM(s->w.d, -w * 0.30, w * 0.34);
                y = FROM(s->w.d, -d * 0.18, d * 0.18);
                a = FROM(s->w.d, -38., 38.);
            }
            double z = 0.0004 + 0.0011 * (double)k;
            ON(s, xf_at(d3(x, y, z), d3(0., 0., a))) {
                joiner_plate(s, "Print", sheet, 0., 0.0007, 0., 0.);
                // Only what lies on top is read.
                if (k + 3 >= n || k + 1 == n / 2) written(s, d2(-0.085, 0.085), d2(-0.118, 0.122), 0.0098, k % 2 == 0, (Curve){things_2, NULL});
            }
        }
        double z = 0.0012 * (double)n + 0.001;
        // A book left open, its pages rising to the middle.
        ON(s, xf_at(d3(w * 0.20, -0.01, z), d3(0., 0., -14.))) {
            joiner_block(s, "Books", d3(-0.165, -0.115, 0.), d3(0.165, 0.115, 0.004), CUT(0.001, 0., 0., 1, 0.));
            for (double e = -1.; e < 2.; e += 2.) {
                joiner_shell(s, "Print", (D3Rows){(D3s[]){shut(-0.105, e, s), shut(0.105, e, s)}, 2, 0});
                Curve rise = (Curve){rise_at, NULL};
                double a = e * 0.018, b = e * 0.138;
                written(s, d2(least(a, b), most(a, b)), d2(-0.088, 0.088), 0.0080, e < 0., rise);
            }
        }
        joiner_bar(s, "Dark", ALL3(d3(0.02, -0.10, z + 0.004), d3(0.055, -0.045, z + 0.004), d3(0.09, 0.01, z + 0.004)), 0.0042, 10);
        mug(s, "Ceramic", d3(-w * 0.05, d * 0.32, 0.001), 0.040, 0.092, 30.);
        ON(s, xf_move(d3(-w * 0.05, d * 0.32, 0.075))) joiner_plate(s, "Broth", joiner_disc(s->w.m, 0.036, 20), 0., 0.001, 0., 0.);
    } else if (IS(p->kind, "glassware")) {
        double g = 0.0022;
        flask(s, -w * 0.42, -0.05, 1.25, g);
        beaker(s, -w * 0.25, 0.06, 0.042, 0.115, 0.55, g);
        beaker(s, -w * 0.13, -0.09, 0.030, 0.075, 0., g);
        flask(s, w * 0.40, 0.07, 0.95, g);
        // Tubes in a rack.
        ON(s, xf_move(d3(w * 0.09, 0.03, 0.))) {
            const double of21[] = {0.004, 0.060, 0.105};
            for (size_t i20 = 0; i20 < COUNT(of21); i20++) {
                double z = of21[i20];
                joiner_soft_box(s, "Steel", d3(-0.115, -0.028, z), d3(0.115, 0.028, z + 0.004), 0.004, 0.0012);
            }
            const double of23[] = {-0.113, 0.113};
            for (size_t i22 = 0; i22 < COUNT(of23); i22++) {
                double x = of23[i22];
                joiner_board(s, "Steel", d3(x - 0.003, -0.026, 0.), d3(x + 0.003, 0.026, 0.112));
            }
            for (size_t k = 0; k < 6; k++) {
                double x = -0.088 + 0.035 * (double)k;
                trinket_pot(s, "Glass", d3(x, 0., 0.009), ALL_OF(d2(0.004, 0.), d2(0.009, 0.004), d2(0.0105, 0.012), d2(0.0105, 0.135), d2(0.012, 0.137)), 0.0013, 18);
                if (k != 2) {
                    double f = 0.05 + 0.012 * (double)(k * 5 % 4);
                    ON(s, xf_move(d3(x, 0., 0.0105))) joiner_turned(s, "Liquid", ALL_OF(d2(0.006, 0.002), d2(0.0088, 0.012), d2(0.0088, f), d2(0., f)), 16);
                }
            }
        }
        // A round flask on a stand over a burner.
        ON(s, xf_move(d3(w * 0.27, -0.04, 0.))) {
            joiner_soft_box(s, "Dark", d3(-0.07, -0.05, 0.), d3(0.07, 0.05, 0.012), 0.01, 0.003);
            joiner_bar(s, "Steel", ALL3(d3(-0.055, 0.03, 0.01), d3(-0.055, 0.03, h * 0.5), d3(-0.055, 0.03, h)), 0.0045, 12);
            D3s ring = {0};
            D2s all24 = joiner_disc(s->w.m, 0.030, 20);
            for (size_t i25 = 0; i25 < all24.n; i25++) PUSH(s->w.m, ring, d3(all24.p[i25].c[0], all24.p[i25].c[1], 0.128));
            joiner_hoop(s, "Steel", ring, 0.0028, 8);
            joiner_bar(s, "Steel", ALL3(d3(-0.055, 0.03, 0.128), d3(-0.040, 0.020, 0.128), d3(-0.024, 0.017, 0.128)), 0.003, 8);
            ON(s, xf_move(d3(-0.055, 0.03, 0.120))) joiner_turned(s, "Brass", ALL_OF(d2(0.009, 0.), d2(0.010, 0.003), d2(0.010, 0.015), d2(0.009, 0.018)), 14);
            trinket_pot(s, "Glass", d3(0., 0., 0.112), ALL_OF(d2(0.012, 0.), d2(0.034, 0.012), d2(0.046, 0.040), d2(0.034, 0.072), d2(0.015, 0.086), d2(0.014, 0.140), d2(0.017, 0.143)), 0.002, 32);
            ON(s, xf_move(d3(0., 0., 0.112))) joiner_turned(s, "Liquid", ALL_OF(d2(0.010, 0.0025), d2(0.0315, 0.0135), d2(0.0435, 0.040), d2(0., 0.040)), 28);
            ON(s, xf_move(d3(0., 0., 0.012))) {
                joiner_turned(s, "Brass", ALL_OF(d2(0.024, 0.), d2(0.024, 0.006), d2(0.009, 0.012), d2(0.008, 0.052), d2(0.010, 0.055), d2(0.006, 0.055), d2(0., 0.050)), 20);
            }
        }
    } else if (IS(p->kind, "bottles")) {
        size_t n = p->n == 0 ? many_of(most(floor(w / 0.105), 1.)) : (size_t)p->n;
        for (size_t k = 0; k < n; k++) {
            double x = -w / 2. + w * ((double)k + 0.5) / (double)n + FROM(s->w.d, -0.010, 0.010);
            double y = FROM(s->w.d, -0.03, 0.03);
            double r = FROM(s->w.d, 0.034, 0.043), q = FROM(s->w.d, 0.80, 1.);
            if (NEXT(s->w.d) < 0.62) {
                double b = h * q;
                ON(s, xf_move(d3(x, y, 0.))) {
                    joiner_turned(s, "Bottle", ALL_OF(d2(r * 0.86, 0.), d2(r, 0.006), d2(r, b * 0.55), d2(r * 0.90, b * 0.63), d2(r * 0.42, b * 0.74), d2(r * 0.34, b * 0.80), d2(r * 0.34, b * 0.93), d2(r * 0.43, b * 0.935), d2(r * 0.43, b * 0.965), d2(r * 0.33, b * 0.97)), 26);
                }
                ON(s, xf_move(d3(x, y, b * 0.97))) joiner_turned(s, "Trim", ALL_OF(d2(r * 0.30, 0.), d2(r * 0.30, 0.018), d2(0., 0.019)), 12);
                if (k % 3 != 1) {
                    double e = r + 0.0006;
                    double z = b * 0.18;
                    joiner_sheet_of(s, "Paper", (D3Rows){(D3s[]){things_line__(z, x, e, y, s), things_line__(b * 0.46, x, e, y, s)}, 2, 0});
                }
            } else {
                double b = h * q * 0.72;
                double r2 = r * 1.15;
                trinket_pot(s, "Clay", d3(x, y, 0.), ALL_OF(d2(r2 * 0.7, 0.), d2(r2 * 0.78, 0.006), d2(r2 * 1.05, b * 0.34), d2(r2 * 0.98, b * 0.60), d2(r2 * 0.48, b * 0.82), d2(r2 * 0.46, b * 0.93), d2(r2 * 0.56, b)), 0.004, 26);
            }
        }
    } else if (IS(p->kind, "barrel") || IS(p->kind, "bucket")) {
        double r = w / 2.;
        if (IS(p->kind, "barrel")) {
            staves(s, r * 0.82, r, h, 18, 0.022);
            const struct { double f0; double f1; } of29[] = {{0.03, 0.034}, {0.19, 0.030}, {0.77, 0.030}, {0.93, 0.034}};
            for (size_t i28 = 0; i28 < COUNT(of29); i28++) {
                double z = of29[i28].f0, wide_ = of29[i28].f1;
                double z0 = h * z;
                band(s, f(z, r), f(z + wide_ / h, r), least(z0, h - wide_ - 0.004), wide_, 18);
            }
            const double of31[] = {0.030, h - 0.048};
            for (size_t i30 = 0; i30 < COUNT(of31); i30++) {
                double z = of31[i30];
                double q = r * 0.82 - 0.010;
                for (size_t k = 0; k < 5; k++) {
                    double a = -q + 2. * q * (double)k / 5. + 0.001, b = -q + 2. * q * (double)(k + 1) / 5. - 0.001;
                    D2s o = {0};
                    for (size_t i32 = 0; i32 <= 5; i32++) { double x = a + (b - a) * (double)i32 / 5.; PUSH(s->w.m, o, d2(x, -most(cut(x, q), 0.004))); }
                    for (size_t i33 = 5 + 1; i33-- > 0; ) { double x = a + (b - a) * (double)i33 / 5.; PUSH(s->w.m, o, d2(x, most(cut(x, q), 0.004))); }
                    joiner_plate(s, "Wood", o, z, z + 0.018, 0.002, 0.);
                }
            }
            ON(s, xf_at(d3(0., -r + 0.004, h * 0.5), d3(90., 0., 0.))) joiner_turned(s, "Trim", ALL_OF(d2(0.022, 0.), d2(0.020, 0.012), d2(0., 0.013)), 16);
        } else {
            staves(s, r, r * 0.80, h * 0.92, 14, 0.015);
            const double of35[] = {0.10, 0.74};
            for (size_t i34 = 0; i34 < COUNT(of35); i34++) { double z = of35[i34]; band(s, things_f(z, r), things_f(z + 0.09, r), h * 0.92 * z, h * 0.083, 14); }
            joiner_plate(s, "Wood", joiner_disc(s->w.m, r * 0.79, 24), 0.018, 0.034, 0.001, 0.);
            joiner_plate(s, "Water", joiner_disc(s->w.m, r * 0.90, 28), h * 0.50, h * 0.502, 0., 0.);
            for (double e = -1.; e < 2.; e += 2.) {
                joiner_board(s, "Iron", d3(e * (r - 0.001) - 0.003, -0.014, h * 0.70), d3(e * (r - 0.001) + 0.003, 0.014, h * 0.965));
            }
            // Its handle has fallen to one side.
            D3s line = {0};
            for (size_t i36 = 0; i36 <= 14; i36++) {
                double a = PI64 * (double)i36 / 14.;
                double q = r * 1.02;
                PUSH(s->w.m, line, d3(q * cos(a), -q * sin(a) * 0.95, h * 0.935 + q * sin(a) * 0.10));
            }
            joiner_bar(s, "Iron", line, 0.0045, 10);
        }
    } else if (IS(p->kind, "plant")) {
        double ph = h * 0.30;
        double r = w * 0.30;
        trinket_pot(s, "Ceramic", d3(0., 0., 0.), ALL_OF(d2(r * 0.74, 0.), d2(r * 0.80, 0.008), d2(r * 0.98, ph * 0.92), d2(r, ph * 0.98), d2(r * 0.99, ph)), 0.012, 40);
        ON(s, xf_move(d3(0., 0., ph * 0.86))) joiner_plate(s, "Soil", joiner_disc(s->w.m, r * 0.93, 26), 0., 0.008, 0.004, 0.);
        size_t n = p->n == 0 ? 17 : (size_t)p->n * 3;
        for (size_t k = 0; k < n; k++) {
            double a = (double)k * 2.399 + FROM(s->w.d, -0.3, 0.3);
            double far_ = r * 0.62 * sqrt((double)k / (double)n);
            double long_ = (h - ph) * (1.05 - 0.48 * ((double)k / (double)n)) * FROM(s->w.d, 0.86, 1.);
            double lean = 0.06 + 0.42 * ((double)k / (double)n);
            double twist = FROM(s->w.d, -0.9, 0.9);
            D3s line = {0};
            for (size_t i37 = 0; i37 < 4; i37++) {
                double u = (double)i37 / 3.;
                double out = far_ + long_ * lean * u * sqrt(u);
                PUSH(s->w.m, line, d3(out * cos(a), out * sin(a), ph * 0.84 + long_ * u * (1. - 0.10 * lean * u)));
            }
            double wide_ = FROM(s->w.d, 0.040, 0.058);
            double b = a + twist;
            joiner_limb(s, "Leaf", line, ALL_OF(d2(wide_ * 0.45, 0.006), d2(wide_ * 0.85, 0.005), d2(wide_, 0.004), d2(wide_ * 0.95, 0.0035), d2(wide_ * 0.6, 0.003), d2(0.003, 0.002)), 0.9, d3(cos(b), sin(b), 0.3));
        }
    } else if (IS(p->kind, "picture")) {
        // It hangs on a wall at y = 0, its foot at z = 0.
        double f = old || IS(st, "worn") ? 0.055 : 0.022;
        double x = w / 2., y = -0.028;
        const char *m_ = old || IS(st, "worn") ? "Brassleaf" : "Wood";
        Cut c = CUT(f > 0.03 ? 0.008 : 0.0015, 0., 0., 0, 0.);
        const struct { D2 f0; D2 f1; } of39[] = {{d2(-x, 0.), d2(x, f)}, {d2(-x, h - f), d2(x, h)}, {d2(-x, f), d2(-x + f, h - f)}, {d2(x - f, f), d2(x, h - f)}};
        for (size_t i38 = 0; i38 < COUNT(of39); i38++) {
            D2 lo = of39[i38].f0, hi = of39[i38].f1;
            joiner_block(s, m_, d3(lo.c[0], y, lo.c[1]), d3(hi.c[0], -0.002, hi.c[1]), c);
        }
        if (f > 0.03) {
            double i = f * 0.62;
            const struct { D2 f0; D2 f1; } of41[] = {{d2(-x + i, i), d2(x - i, i + 0.014)}, {d2(-x + i, h - i - 0.014), d2(x - i, h - i)}, {d2(-x + i, i + 0.014), d2(-x + i + 0.014, h - i - 0.014)}, {d2(x - i - 0.014, i + 0.014), d2(x - i, h - i - 0.014)}};
            for (size_t i40 = 0; i40 < COUNT(of41); i40++) {
                D2 lo = of41[i40].f0, hi = of41[i40].f1;
                joiner_block(s, m_, d3(lo.c[0], y - 0.010, lo.c[1]), d3(hi.c[0], y + 0.004, hi.c[1]), cut_bevel(c, 0.004));
            }
        } else {
            joiner_board(s, "Paper", d3(-x + f, y + 0.008, f), d3(x - f, y + 0.010, h - f));
        }
        double i = f > 0.03 ? f : f + 0.075;
        joiner_board(s, "Canvas", d3(-x + i, y + 0.006, i), d3(x - i, y + 0.012, h - i));
    } else if (IS(p->kind, "chains")) {
        for (double e = -1.; e < 2.; e += 2.) {
            double x = e * w * 0.36;
            joiner_cut_front(s, "Iron", d2(x - 0.055, h - 0.055), d2(x + 0.055, h + 0.055), -0.004, 0.012, 0.018, 0.003);
            const struct { double f0; double f1; } of43[] = {{-0.038, -0.038}, {0.038, -0.038}, {-0.038, 0.038}, {0.038, 0.038}};
            for (size_t i42 = 0; i42 < COUNT(of43); i42++) {
                double a = of43[i42].f0, b = of43[i42].f1;
                joiner_stud(s, "Iron", d3(x + a, -0.004, h + b), d3(0., -1., 0.), 0.009, 0.006);
            }
            D3s ring = {0};
            for (size_t i44 = 0; i44 < 20; i44++) {
                double a = TAU64 * (double)i44 / 20.;
                PUSH(s->w.m, ring, d3(x + 0.032 * sin(a), -0.022 - 0.006 * (1. - cos(a)), h - 0.028 + 0.032 * cos(a)));
            }
            joiner_hoop(s, "Iron", ring, 0.0060, 10);
            // The staple that it hangs in.
            joiner_bar(s, "Iron", ALL3(d3(x, -0.002, h + 0.0148), d3(x, -0.022, h + 0.0148), d3(x, -0.0296, h + 0.0116), d3(x, -0.0328, h + 0.004), d3(x, -0.0296, h - 0.0036), d3(x, -0.022, h - 0.0068), d3(x, -0.002, h - 0.0068)), 0.0046, 8);
            double low = h * (e < 0. ? 0.42 : 0.30);
            joiner_chain(s, "Iron", d3(x, -0.030, h - 0.050), d3(x + e * 0.01, -0.045, low), 0.0046, 0.046);
            // The cuff, open on one side.
            ON(s, xf_at(d3(x + e * 0.01, -0.050, low - 0.048), d3(0., 90. - e * 14., 0.))) {
                size_t seg = shop_seg(s, 26);
                joiner_tube_of(s, "Iron", (D3Rows){(D3s[]){arc(0.043, -0.017, s, seg), arc(0.0445, 0., s, seg), arc(0.043, 0.017, s, seg), arc(0.037, 0.017, s, seg), arc(0.0365, 0., s, seg), arc(0.037, -0.017, s, seg)}, 6, 0});
                joiner_block(s, "Iron", d3(0.036, -0.012, -0.017), d3(0.060, 0.012, 0.017), CUT(0.002, 0., 0., 2, 0.));
                ON(s, xf_move(d3(0.050, 0., -0.021))) joiner_turned(s, "Steel", ALL_OF(d2(0.005, 0.), d2(0.005, 0.042), d2(0., 0.043)), 10);
            }
        }
    } else if (IS(p->kind, "tank")) {
        double r = w / 2.;
        double foot = 0.52;
        joiner_plate(s, "Dark", o(r, s), 0., 0.09, 0.006, 0.);
        joiner_plate(s, "Panel", o(r * 0.93, s), 0.09, foot - 0.05, 0.004, 0.004);
        joiner_plate(s, "Lacquer", o(r, s), foot - 0.05, foot, 0.010, 0.010);
        for (size_t k = 0; k < 8; k++) {
            double a = 360. * ((double)k + 0.5) / 8. + 22.5;
            ON(s, xf_at(d3(0., 0., 0.), d3(0., 0., a))) {
                double y = -r * 0.93;
                double half = r * 0.93 * tan(TAU64 / 16.);
                joiner_cut_front(s, k % 2 == 0 ? "Panel" : "Dark", d2(-half + 0.025, 0.13), d2(half - 0.025, foot - 0.09), y - 0.008, 0.012, 0.02, 0.002);
                if (k % 2 == 1) {
                    for (size_t z = 0; z < 5; z++) {
                        double z2 = 0.17 + 0.05 * (double)z;
                        joiner_board(s, "Steel", d3(-half + 0.05, y - 0.014, z2), d3(half - 0.05, y - 0.006, z2 + 0.014));
                    }
                }
                if (k == 7) joiner_front(s, "Screen", d2(-half + 0.045, 0.20), d2(half - 0.045, foot - 0.12), y - 0.0095, 0.002, 0.006, 0.);
                joiner_cut_front(s, "Panel", d2(-half * 0.5, h - 0.30), d2(half * 0.5, h - 0.10), -r * 0.93 - 0.006, 0.02, 0.02, 0.002);
            }
        }
        double g = r * 0.76;
        double z0 = foot, z1 = h - 0.38;
        ON(s, xf_move(d3(0., 0., z0))) joiner_turned(s, "Steel", ALL_OF(d2(g + 0.035, 0.), d2(g + 0.035, 0.030), d2(g + 0.020, 0.045), d2(0., 0.045)), 44);
        ON(s, xf_move(d3(0., 0., z1 - 0.045))) {
            joiner_turned(s, "Steel", ALL_OF(d2(0., 0.), d2(g + 0.020, 0.), d2(g + 0.035, 0.015), d2(g + 0.035, 0.045), d2(0., 0.045)), 44);
        }
        {
            double a = z0 + 0.044, b = z1 - 0.044;
            joiner_tube_of(s, "Glass", (D3Rows){(D3s[]){things_line___(g, a, s), things_line___(g, b, s), things_line___(g - 0.012, b, s), things_line___(g - 0.012, a, s)}, 4, 0});
        }
        ON(s, xf_move(d3(0., 0., z0))) joiner_turned(s, "Liquid", ALL_OF(d2(g - 0.014, 0.047), d2(g - 0.014, (z1 - z0) * 0.88), d2(0., (z1 - z0) * 0.88)), 44);
        // What is in it: a crystal grown on a stem, and what bubbles up.
        for (size_t k = 0; k < 7; k++) {
            double a = (double)k * 2.399;
            double l = k == 0 ? 0.62 : FROM(s->w.d, 0.22, 0.44);
            double lean = k == 0 ? 0.04 : 0.42;
            double t = k == 0 ? 0.10 : FROM(s->w.d, 0.040, 0.062);
            D3 b = d3(cos(a) * 0.04, sin(a) * 0.04, z0 + 0.05);
            D3 e = d3(b.c[0] + l * lean * cos(a), b.c[1] + l * lean * sin(a), b.c[2] + l);
            joiner_taper(s, "Crystal", ALL3(b, things_m(0.4, b, e), things_m(0.78, b, e), e), (Curve){things_3, &(struct things_3){t}}, 6);
        }
        for (size_t i55 = 0; i55 < 26; i55++) {
            double a = FROM(s->w.d, 0., TAU64), q = g * 0.86 * sqrt(NEXT(s->w.d));
            double z = FROM(s->w.d, z0 + 0.10, z0 + (z1 - z0) * 0.86);
            double r2 = FROM(s->w.d, 0.003, 0.010);
            ON(s, xf_move(d3(q * cos(a), q * sin(a), z))) {
                joiner_turned(s, "Bubble", ALL_OF(d2(0., -r2), d2(r2 * 0.7, -r2 * 0.7), d2(r2, 0.), d2(r2 * 0.7, r2 * 0.7), d2(0., r2)), 10);
            }
        }
        joiner_plate(s, "Lacquer", o(r, s), z1, z1 + 0.05, 0.010, 0.010);
        joiner_plate(s, "Panel", o(r * 0.93, s), z1 + 0.05, h - 0.05, 0.004, 0.004);
        joiner_plate(s, "Dark", o(r * 0.80, s), h - 0.05, h, 0.006, 0.);
        const double of57[] = {35., 145., 250.};
        for (size_t i56 = 0; i56 < COUNT(of57); i56++) {
            double a = of57[i56];
            double c = cos(radians(a)), q = sin(radians(a));
            double e = r * 0.90;
            joiner_bar(s, "Rubber", ALL3(d3(e * c, e * q, 0.40), d3(e * 1.16 * c, e * 1.16 * q, 0.62), d3(e * 1.12 * c, e * 1.12 * q, h * 0.5), d3(e * 1.16 * c, e * 1.16 * q, h - 0.46), d3(e * c, e * q, h - 0.24)), 0.021, 14);
            const double of59[] = {0.40, h - 0.24};
            for (size_t i58 = 0; i58 < COUNT(of59); i58++) {
                double z = of59[i58];
                ON(s, xf_at(d3(e * 0.98 * c, e * 0.98 * q, z), d3(0., 90., a))) {
                    joiner_turned(s, "Steel", ALL_OF(d2(0.034, -0.03), d2(0.034, 0.012), d2(0.028, 0.020), d2(0., 0.020)), 16);
                }
            }
        }
        joiner_shines(s, d3(0., 0., (z0 + z1) / 2.), 40., false);
    } else if (IS(p->kind, "monitor")) {
        double mw = w * 0.76, mh = h * 0.72;
        double z = h - mh;
        if (IS(st, "worn")) {
            // A deep box of a tube, its glass bulging.
            double mw2 = mw * 0.72, mh2 = mh * 0.88;
            joiner_soft_box(s, "Dark", d3(-0.16, -0.10, 0.), d3(0.16, 0.14, 0.055), 0.03, 0.006);
            ON(s, xf_at(d3(0., 0., 0.05), d3(-4., 0., 0.))) {
                joiner_front(s, "Beige", d2(-mw2 / 2., 0.), d2(mw2 / 2., mh2), -0.14, 0.10, 0.018, 0.010);
                joiner_front(s, "Beige", d2(-mw2 * 0.42, mh2 * 0.07), d2(mw2 * 0.42, mh2 * 0.92), -0.05, 0.24, 0.04, 0.03);
                // It breathes through slots in its back and its top.
                for (size_t i = 0; i < 9; i++) {
                    double z2 = mh2 * 0.22 + 0.021 * (double)i;
                    joiner_board(s, "Dark", d3(-mw2 * 0.27, 0.186, z2), d3(mw2 * 0.27, 0.1912, z2 + 0.008));
                }
                joiner_board(s, "Dark", d3(mw2 * 0.30, 0.186, mh2 * 0.22), d3(mw2 * 0.34, 0.1915, mh2 * 0.34));
                joiner_front(s, "Screen", d2(-mw2 / 2. + 0.045, 0.065), d2(mw2 / 2. - 0.045, mh2 - 0.040), -0.143, 0.01, 0.03, 0.003);
                joiner_front(s, "Dark", d2(mw2 / 2. - 0.085, 0.022), d2(mw2 / 2. - 0.045, 0.036), -0.143, 0.01, 0.003, 0.001);
            }
        } else {
            joiner_soft_box(s, IS(st, "scifi") ? "Dark" : "Steel", d3(-0.12, -0.02, 0.), d3(0.12, 0.16, 0.012), 0.02, 0.003);
            joiner_limb(s, IS(st, "scifi") ? "Dark" : "Steel", ALL3(d3(0., 0.10, 0.01), d3(0., 0.095, h * 0.35), d3(0., 0.045, h * 0.62)), ALL_OF(d2(0.05, 0.014), d2(0.05, 0.014), d2(0.05, 0.014)), 0.6, d3(0., 1., 0.));
            joiner_front(s, "Dark", d2(-mw / 2., z), d2(mw / 2., h), 0., 0.022, 0.008, 0.003);
            joiner_front(s, "Dark", d2(-mw * 0.25, z + mh * 0.2), d2(mw * 0.25, z + mh * 0.75), 0.018, 0.026, 0.03, 0.008);
            joiner_front(s, "Screen", d2(-mw / 2. + 0.009, z + 0.014), d2(mw / 2. - 0.009, h - 0.009), -0.0006, 0.002, 0.003, 0.);
        }
        const char *k0 = IS(st, "worn") ? "Beige" : "Dark";
        double y = -d / 2. + 0.02;
        joiner_soft_box(s, k0, d3(-0.215, y - 0.05, 0.), d3(0.215, y + 0.09, 0.014), 0.008, 0.003);
        if (s->w.level == 0) {
            for (size_t j = 0; j < 5; j++) for (size_t i = 0; i < 14; i++) {
                if (j == 0 && (i >= 4 && i <= 9)) {
                    if (i == 4) joiner_soft_box(s, "Keys", d3(-0.075, y - 0.040, 0.013), d3(0.095, y - 0.018, 0.019), 0.002, 0.001);
                    continue;
                }
                double x = -0.202 + 0.0290 * (double)i;
                double q = y - 0.040 + 0.0250 * (double)j;
                joiner_soft_box(s, "Keys", d3(x, q, 0.013), d3(x + 0.0255, q + 0.0215, 0.019), 0.002, 0.001);
            }
        }
        ON(s, xf_at(d3(0.30, y + 0.01, 0.), d3(0., 0., -8.))) {
            joiner_pad(s, k0, d3(-0.030, -0.052, 0.006), d3(0.030, 0.052, 0.030), (Pad){.r = 0.012, .crown = 0.006, .bulge = 0.002, .folds = 0., .deep = 0.02});
        }
    } else {
        // Straw thrown down, thicker in its middle.
        size_t n = lower_n(many_of(w * d * 240.), 900) >> lower_n(s->w.level, 3);
        for (size_t i60 = 0; i60 < n; i60++) {
            double a = FROM(s->w.d, 0., TAU64), q = pow(NEXT(s->w.d), 0.62);
            D3 c = d3(w / 2. * q * cos(a), d / 2. * q * sin(a), 0.003 + (1. - q) * FROM(s->w.d, 0., h));
            double b = FROM(s->w.d, 0., TAU64), l = FROM(s->w.d, 0.05, 0.14), up = FROM(s->w.d, -0.12, 0.12);
            D2 e = d2(l * cos(b), l * sin(b));
            joiner_bar(s, "Straw", ALL3(d3(c.c[0] - e.c[0], c.c[1] - e.c[1], most(c.c[2] - up * l, 0.002)), d3(c.c[0] + e.c[1] * 0.12, c.c[1] - e.c[0] * 0.12, c.c[2] + 0.004), d3(c.c[0] + e.c[0], c.c[1] + e.c[1], most(c.c[2] + up * l, 0.002))), 0.0017, 4);
        }
    }
}
