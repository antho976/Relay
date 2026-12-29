// What one sits on: chairs, armchairs, stools, benches and sofas. All face -y and stand on z = 0 about x = 0. The C of src/world/room/seat.rs.
#include "room/pieces.h"
D3 seat_usual(Text kind, Text style) {
    if (IS(kind, "chair") && IS(style, "medieval")) return d3(0.48, 0.46, 1.06);
    else if (IS(kind, "chair") && IS(style, "scifi")) return d3(0.56, 0.56, 0.98);
    else if (IS(kind, "chair")) return d3(0.50, 0.53, 0.84);
    else if (IS(kind, "armchair") && IS(style, "medieval")) return d3(0.68, 0.60, 1.28);
    else if (IS(kind, "armchair") && IS(style, "modern")) return d3(0.78, 0.82, 0.80);
    else if (IS(kind, "armchair")) return d3(0.86, 0.88, 0.96);
    else if (IS(kind, "stool") && IS(style, "medieval")) return d3(0.36, 0.36, 0.46);
    else if (IS(kind, "stool")) return d3(0.40, 0.40, 0.68);
    else if (IS(kind, "bench") && IS(style, "medieval")) return d3(1.60, 0.32, 0.46);
    else if (IS(kind, "bench")) return d3(1.40, 0.42, 0.46);
    else if (IS(kind, "office")) return d3(0.66, 0.66, 1.10);
    else if (IS(kind, "sofa") && IS(style, "medieval")) return d3(1.70, 0.62, 1.12);
    else return d3(2.10, 0.92, 0.80);
}
static D2 f(double t, double k, double r, double a, double l) { return d2(r * k, a + l * t); }
/// A leg turned from square stock: blocks where rails go in, beads and a vase between them. `low`: how high up the lower block goes.
static void blocked_leg(Shop *s, const char *mat, D2 p, double z0, double z1, double w, double low) {
    double h = z1 - z0;
    Cut c = cut_bevel(s->cut, w * 0.07);
    double high = h * 0.24;
    double r = w / 2.;
    joiner_block(s, mat, d3(p.c[0] - r, p.c[1] - r, z0 + h * 0.06), d3(p.c[0] + r, p.c[1] + r, z0 + low), c);
    joiner_block(s, mat, d3(p.c[0] - r, p.c[1] - r, z1 - high), d3(p.c[0] + r, p.c[1] + r, z1), c);
    ON(s, xf_move(d3(p.c[0], p.c[1], 0.))) {
        joiner_turned(s, mat, ALL_OF(d2(r * 0.72, z0), d2(r * 0.95, z0 + h * 0.015), d2(r * 1.02, z0 + h * 0.035), d2(r * 0.8, z0 + h * 0.055), d2(r * 0.7, z0 + h * 0.063)), 20);
        double a = z0 + low - 0.004, l = h - low - high + 0.008;
        joiner_turned(s, mat, ALL_OF(f(0., 0.86, r, a, l), f(0.03, 0.98, r, a, l), f(0.06, 0.98, r, a, l), f(0.085, 0.74, r, a, l), f(0.11, 0.70, r, a, l), f(0.14, 0.90, r, a, l), f(0.17, 0.96, r, a, l), f(0.20, 0.90, r, a, l), f(0.23, 0.62, r, a, l), f(0.30, 0.66, r, a, l), f(0.45, 0.84, r, a, l), f(0.58, 0.96, r, a, l), f(0.68, 0.94, r, a, l), f(0.76, 0.76, r, a, l), f(0.80, 0.62, r, a, l), f(0.83, 0.62, r, a, l), f(0.86, 0.90, r, a, l), f(0.89, 0.98, r, a, l), f(0.92, 0.90, r, a, l), f(0.95, 0.72, r, a, l), f(0.97, 0.92, r, a, l), f(1., 0.92, r, a, l)), 24);
    }
}
void seat_turned_leg(Shop *s, const char *mat, D2 p, double z0, double z1, double w) { blocked_leg(s, mat, p, z0, z1, w, (z1 - z0) * 0.22); }
static double mid(size_t k, D3 lo, D3 hi) { return (lo.c[k] + hi.c[k]) / 2.; }
/// A rail let into two posts, with the pegs that hold it, `half` of a post out of its middle: on the post's face.
static void rail(Shop *s, const char *mat, D3 lo, D3 hi, size_t along, D3 face, double half) {
    joiner_board(s, mat, lo, hi);
    if (same_D3(face, d3(0., 0., 0.))) return;
    const double of2[] = {lo.c[along] - 0.022, hi.c[along] + 0.022};
    for (size_t i1 = 0; i1 < COUNT(of2); i1++) {
        double e = of2[i1];
        const double of4[] = {-0.22, 0.22};
        for (size_t i3 = 0; i3 < COUNT(of4); i3++) {
            double dz = of4[i3];
            D3 p = d3(mid(0, lo, hi), mid(1, lo, hi), mid(2, lo, hi) + dz * (hi.c[2] - lo.c[2]));
            p.c[along] = e;
            for (size_t k = 0; k < 3; k++) { if (face.c[k] != 0.) p.c[k] += face.c[k] * half; }
            joiner_stud(s, "Trim", p, face, 0.0052, 0.0022);
        }
    }
}
/// A board standing over x with an edge cut to a line: `edge(t)` is how high its upper or lower side is.
void seat_shaped(Shop *s, const char *mat, double x0, double x1, double y, double t, Curve low, Curve high) {
    size_t n = upper_n(shop_seg(s, 24), 8);
    D2s o = {0};
    for (size_t i1 = 0; i1 <= n; i1++) { double q = (double)i1 / (double)n; PUSH(s->w.m, o, d2(x0 + (x1 - x0) * q, low.f(low.of, q))); }
    for (size_t i2 = n + 1; i2-- > 0; ) { double q = (double)i2 / (double)n; PUSH(s->w.m, o, d2(x0 + (x1 - x0) * q, high.f(high.of, q))); }
    ON(s, xf_at(d3(0., y, 0.), d3(90., 0., 0.))) joiner_plate(s, mat, o, -t, 0., 0.003, 0.003);
}
static D3s fielded_at(double by, double y2, D2 lo, D2 hi, Shop *s) {
    return OWN3(s->w.m, d3(lo.c[0] + by, y2, lo.c[1] + by), d3(hi.c[0] - by, y2, lo.c[1] + by), d3(hi.c[0] - by, y2, hi.c[1] - by), d3(lo.c[0] + by, y2, hi.c[1] - by));
}
/// A panel raised in its middle, its sides cut down thin where they go into the frame.
void seat_fielded(Shop *s, const char *mat, D2 lo, D2 hi, double y, double t) {
    double e = least(least(hi.c[0] - lo.c[0], hi.c[1] - lo.c[1]) * 0.16, 0.045);
    if (s->w.level > 1 || e < 0.004) { joiner_board(s, mat, d3(lo.c[0], y, lo.c[1]), d3(hi.c[0], y + t, hi.c[1])); return; }
    joiner_shell(s, mat, (D3Rows){(D3s[]){fielded_at(0., y + t, lo, hi, s), fielded_at(0., y, lo, hi, s), fielded_at(e, y - t * 0.55, lo, hi, s), fielded_at(e + 0.0025, y - t * 0.95, lo, hi, s), fielded_at(e + 0.006, y - t * 0.95, lo, hi, s)}, 5, 0});
}
static double settle_1(const void *of_, double t) { (void)of_; return 0.008 + 0.006 * square(sin(PI64 * t)); }
struct settle_2 { double h; };
static double settle_2(const void *of, double none0) { const struct settle_2 *o = of; (void)none0; return o->h - 0.102; }
struct settle_3 { double h; };
static double settle_3(const void *of, double t) { const struct settle_3 *o = of; return o->h - 0.062 + 0.05 * (1. - square(2. * t - 1.)) + 0.010 * cos(t * PI64 * 9.); }
static void settle(Shop *s, const RRoomPiece *p) {
    // A bench with a chest under its seat and a panelled back.
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double l = 0.065, sz = 0.45;
    double x = w / 2. - l / 2., y = d / 2. - l / 2.;
    Cut post = cut_bevel(s->cut, 0.006);
    for (double sx = -1.; sx < 2.; sx += 2.) {
        joiner_block(s, "Wood", d3(sx * x - l / 2., -y - l / 2., 0.), d3(sx * x + l / 2., -y + l / 2., sz + 0.23), post);
        joiner_block(s, "Wood", d3(sx * x - l / 2., y - l / 2., 0.), d3(sx * x + l / 2., y + l / 2., h), post);
        ON(s, xf_move(d3(sx * x, y, h - 0.002))) {
            joiner_turned(s, "Wood", ALL_OF(d2(0.030, 0.), d2(0.033, 0.010), d2(0.021, 0.018), d2(0.033, 0.040), d2(0.027, 0.060), d2(0., 0.078)), 22);
        }
        joiner_limb(s, "Wood", ALL3(d3(sx * x, y - l * 0.4, sz + 0.246), d3(sx * x, 0., sz + 0.246), d3(sx * x, -y - 0.05, sz + 0.240)), ALL_OF(d2(0.066, 0.036), d2(0.074, 0.036), d2(0.082, 0.040)), 0.5, d3(0., 0., 1.));
        const struct { double f0; double f1; } of2[] = {{0.07, 0.14}, {sz - 0.07, sz - 0.005}};
        for (size_t i1 = 0; i1 < COUNT(of2); i1++) {
            double z0 = of2[i1].f0, z1 = of2[i1].f1;
            joiner_board(s, "Wood", d3(sx * x - 0.015, -y + l / 2. - 0.001, z0), d3(sx * x + 0.015, y - l / 2. + 0.001, z1));
        }
        joiner_board(s, "Wood", d3(sx * x - 0.006, -y + l / 2., 0.13), d3(sx * x + 0.006, y - l / 2., sz - 0.06));
        for (size_t k = 0; k < 4; k++) {
            double v = -y + l * 0.8 + (2. * y - 1.6 * l) * ((double)k + 0.5) / 4.;
            D3s l3 = {0};
            for (size_t i4 = 0; i4 <= 10; i4++) PUSH(s->w.m, l3, d3(sx * x, v, sz - 0.01 + 0.245 * (double)i4 / 10.));
            joiner_taper(s, "Wood", l3, (Curve){settle_1, NULL}, 12);
        }
    }
    double i = x - l / 2. + 0.001;
    size_t n = 4;
    const struct { double f0; double f1; double f2; double f3; } of6[] = {{-y - 0.012, 0.07, sz - 0.02, 0.030}, {y - 0.015, sz + 0.03, h - 0.10, 0.030}};
    for (size_t i5 = 0; i5 < COUNT(of6); i5++) {
        double yy = of6[i5].f0, z0 = of6[i5].f1, z1 = of6[i5].f2, thick = of6[i5].f3;
        joiner_board(s, "Wood", d3(-i, yy, z0), d3(i, yy + thick, z0 + 0.065));
        joiner_board(s, "Wood", d3(-i, yy, z1 - 0.065), d3(i, yy + thick, z1));
        for (size_t k = 0; k <= n; k++) {
            double u = -i + 2. * i * (double)k / (double)n;
            if (k > 0 && k < n) joiner_board(s, "Wood", d3(u - 0.026, yy + 0.001, z0 + 0.064), d3(u + 0.026, yy + thick - 0.001, z1 - 0.064));
        }
        for (size_t k = 0; k < n; k++) {
            double a = -i + 2. * i * (double)k / (double)n, b = -i + 2. * i * (double)(k + 1) / (double)n;
            seat_fielded(s, "Wood", d2(a + (k > 0 ? 0.026 : 0.), z0 + 0.064), d2(b - (k + 1 < n ? 0.026 : 0.), z1 - 0.064), yy + 0.011, 0.010);
        }
    }
    seat_shaped(s, "Wood", -i, i, y - 0.017, 0.034, (Curve){settle_2, &(struct settle_2){h}}, (Curve){settle_3, &(struct settle_3){h}});
    // The seat is the chest's lid.
    ShopMover m_ = {.name = TEXT("Seat"), .at = d3(0., y - l / 2. - 0.01, sz), .axis = d3(-1., 0., 0.), .slides = false, .most = 72.};
    int lid = -1;
    MOVES(s, m_) { joiner_boards(s, "Wood", d3(-i, -d / 2. - 0.022, sz - 0.004), d3(i, y - l / 2. - 0.012, sz + 0.022), 1, 2, 0.002, 0.); lid = s->now; }
    D2s l7 = {0};
    const D2 of9[] = {d2(-0.42, -0.08), d2(0.0, 0.06), d2(0.42, -0.07), d2(-0.21, 0.07), d2(0.21, -0.08)};
    for (size_t i8 = 0; i8 < COUNT(of9); i8++) PUSH(s->w.m, l7, d2(of9[i8].c[0] * w / 1.7, of9[i8].c[1]));
    Pad pad = {.r = 0.026, .crown = 0.018, .bulge = 0.008, .folds = 0.005, .deep = 0.016, .tufts = l7};
    // What lies on the lid goes up with it.
    s->now = lid;
    joiner_pad(s, "Cloth", d3(-i + 0.01, -d / 2. - 0.004, sz + 0.022), d3(i - 0.01, y - l / 2. - 0.02, sz + 0.082), pad);
    s->now = -1;
}
static void sofa_modern(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    size_t n = p->n > 0 ? (size_t)p->n : many_of(within(round((w - 0.3) / 0.72), 1., 5.));
    double arm = 0.13;
    double base = 0.17;
    for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) {
        joiner_limb(s, "Wood", ALL3(d3(sx * (w / 2. - 0.085), sy * (d / 2. - 0.085), 0.), d3(sx * (w / 2. - 0.11), sy * (d / 2. - 0.11), base + 0.01)), ALL_OF(d2(0.022, 0.022), d2(0.040, 0.040)), 1., d3(0., 1., 0.));
    }
    joiner_soft_box(s, "Wood", d3(-w / 2. + 0.05, -d / 2. + 0.05, base), d3(w / 2. - 0.05, d / 2. - 0.04, base + 0.035), 0.02, 0.006);
    // A frame in cloth, its arms and back slim boxes with soft edges.
    Pad f = {.r = 0.035, .crown = 0.004, .bulge = 0.005, .folds = 0.0016, .deep = 0.02};
    joiner_pad(s, "Cloth", d3(-w / 2. + 0.02, -d / 2. + 0.02, base + 0.03), d3(w / 2. - 0.02, d / 2. - 0.02, base + 0.13), f);
    for (double sx = -1.; sx < 2.; sx += 2.) {
        double a = sx < 0. ? -w / 2. : w / 2. - arm, b = sx < 0. ? -w / 2. + arm : w / 2.;
        Pad pad1 = f;
        pad1.r = 0.05;
        pad1.pipe = "Cloth";
        joiner_pad(s, "Cloth", d3(a, -d / 2., base + 0.025), d3(b, d / 2., 0.60), pad1);
    }
    ON(s, xf_at(d3(0., d / 2. - 0.085, 0.), d3(-6., 0., 0.))) {
        Pad pad2 = f;
        pad2.r = 0.055;
        joiner_pad(s, "Cloth", d3(-w / 2. + arm - 0.01, -0.075, base + 0.05), d3(w / 2. - arm + 0.01, 0.065, h - 0.04), pad2);
    }
    double x0 = -w / 2. + arm + 0.004, x1 = w / 2. - arm - 0.004;
    double each = (x1 - x0) / (double)n;
    for (size_t k = 0; k < n; k++) {
        double a = x0 + each * (double)k + 0.003, b = x0 + each * (double)(k + 1) - 0.003;
        Pad sit = {.r = 0.05, .crown = 0.026, .bulge = 0.010, .folds = 0.0045, .deep = 0.02, .sag = FROM(s->w.d, 0.008, 0.022), .pipe = "Cloth"};
        joiner_pad(s, "Cloth", d3(a, -d / 2. - 0.012, base + 0.125), d3(b, d / 2. - 0.20, base + 0.285), sit);
        double tip = FROM(s->w.d, -1.5, 1.5);
        ON(s, xf_at(d3((a + b) / 2., d / 2. - 0.215, base + 0.285 + 0.215), d3(90. - 17., tip, 0.))) {
            joiner_pad(s, "Cloth", d3((a - b) / 2. + 0.004, -0.215, -0.075), d3((b - a) / 2. - 0.004, 0.215, 0.075), (Pad){.r = 0.07, .crown = 0.040, .bulge = 0.012, .folds = 0.008, .deep = 0.02, .sag = 0., .pipe = "Cloth"});
        }
    }
    if (n > 1) {
        // Two small ones thrown on it.
        const struct { double f0; double f1; const char *f2; } of4[] = {{x0 + 0.20, 14., "Accent"}, {x1 - 0.21, -20., "Leather"}};
        for (size_t i3 = 0; i3 < COUNT(of4); i3++) {
            double x = of4[i3].f0, turn_ = of4[i3].f1;
            const char *mat = of4[i3].f2;
            ON(s, xf_at(d3(x, d / 2. - 0.40, base + 0.285 + 0.215), d3(90. - 27., 0., turn_))) joiner_pillow(s, mat, 0.225, 0.215, 0.175);
        }
    }
}
struct sofa_rolled_1 { double r; Reals wob; };
static double sofa_rolled_1(const void *of, double t) { const struct sofa_rolled_1 *o = of; return o->r + o->wob.p[lower_n(many_of(t * 20.), 20)] + 0.004 * sin(t * 9.); }
static double sofa_rolled_2(const void *of_, double t) { (void)of_; return 0.066 + 0.004 * sin(t * 17.) * cos(t * 5.); }
/// A sofa or an armchair of a hundred years ago: rolled arms, buttons in its back, springs that have given up.
static void sofa_rolled(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    size_t n = IS(p->kind, "armchair") ? 1 : p->n > 0 ? (size_t)p->n : many_of(within(round((w - 0.4) / 0.62), 1., 5.));
    bool worn = IS(p->style, "worn");
    double arm = 0.17;
    double base = 0.13;
    for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) ON(s, xf_move(d3(sx * (w / 2. - 0.09), sy * (d / 2. - 0.10), 0.))) {
        joiner_turned(s, "Wood", ALL_OF(d2(0.012, 0.), d2(0.017, 0.006), d2(0.019, 0.03), d2(0.027, 0.06), d2(0.036, 0.085), d2(0.038, 0.10), d2(0.030, 0.112), d2(0.034, base - 0.008), d2(0.034, base + 0.01)), 22);
    }
    Pad f = {.r = 0.03, .crown = 0.004, .bulge = 0.006, .folds = 0.004, .deep = 0.02};
    joiner_pad(s, "Leather", d3(-w / 2. + 0.03, -d / 2. + 0.02, base), d3(w / 2. - 0.03, d / 2. - 0.02, base + 0.17), f);
    // Arms: a board of upholstery with a roll on it, its front pleated to a button.
    for (double sx = -1.; sx < 2.; sx += 2.) {
        double x = sx * (w / 2. - arm * 0.55);
        Pad pad1 = f;
        pad1.r = 0.03;
        joiner_pad(s, "Leather", d3(x - 0.055, -d / 2. + 0.045, base + 0.05), d3(x + 0.055, d / 2. - 0.05, 0.53), pad1);
        double r = 0.088;
        double zc = 0.555;
        double xc = x + sx * 0.022;
        double y0_ = -d / 2. + 0.02;
        D3s line = {0};
        for (size_t i2 = 0; i2 <= 20; i2++) PUSH(s->w.m, line, d3(xc, y0_ + (d - 0.10) * (double)i2 / 20., zc + 0.012 * ((double)i2 / 20.)));
        Reals wob = {0};
        for (size_t i3 = 0; i3 <= 20; i3++) PUSH(s->w.m, wob, FROM(s->w.cut, -0.0025, 0.0025));
        joiner_taper(s, "Leather", line, (Curve){sofa_rolled_1, &(struct sofa_rolled_1){r, wob}}, 28);
        ON(s, xf_at(d3(xc, y0_ + 0.004, zc), d3(90., 0., 0.))) {
            joiner_turned(s, "Leather", ALL_OF(d2(r * 0.98, -0.02), d2(r * 1.0, 0.), d2(r * 0.93, 0.014), d2(r * 0.7, 0.020), d2(r * 0.4, 0.017), d2(0.012, 0.010), d2(0., 0.009)), 36);
            joiner_turned(s, "Brass", ALL_OF(d2(0.013, 0.009), d2(0.013, 0.013), d2(0.007, 0.018), d2(0., 0.019)), 16);
        }
        D3s ring = {0};
        for (size_t i4 = 0; i4 < 34; i4++) {
            double a = TAU64 * (double)i4 / 34.;
            PUSH(s->w.m, ring, d3(xc + r * 0.97 * cos(a), y0_ - 0.0065, zc + r * 0.97 * sin(a)));
        }
        for (size_t i6 = 0; i6 < ring.n; i6++) {
            size_t k = i6;
            D3 q = ring.p[i6];
            if (!(worn && ((k == 5 || k == 6 || k == 19)))) joiner_stud(s, "Brass", q, d3(0., -1., 0.), 0.0055, 0.003);
        }
        // The nails go through a strip along each edge: the leather under it is too round to hold them in a line.
        for (double at = -1.; at < 2.; at += 2.) {
            joiner_soft_box(s, "Leather", d3(x + at * 0.036 - 0.009, y0_ + 0.022, base + 0.065), d3(x + at * 0.036 + 0.009, y0_ + 0.060, zc - r + 0.012), 0.004, 0.003);
            joiner_studs(s, "Brass", ALL3(d3(x + at * 0.036, y0_ + 0.022, zc - r - 0.004), d3(x + at * 0.036, y0_ + 0.022, base + 0.08)), 0.017, d3(0., -1., 0.), 0.0055);
        }
    }
    double x0 = -w / 2. + arm + 0.012, x1 = w / 2. - arm - 0.012;
    // The back, deep buttoned in a diamond.
    double bw = x1 - x0 + 0.05, bh = h - base - 0.17 - 0.06;
    size_t cols = upper_n(many_of(round(bw / 0.17)), 2);
    D2s tufts = {0};
    for (size_t r = 0; r < 3; r++) {
        double y = bh * (0.36 - 0.27 * (double)r);
        size_t c = r % 2 == 0 ? cols : cols - 1;
        for (size_t k = 0; k < c; k++) {
            PUSH(s->w.m, tufts, d2(bw * 0.88 * (((double)k + 0.5) / (double)c - 0.5) * (r % 2 == 0 ? 1. : (double)(cols - 1) / (double)cols), y));
        }
    }
    ON(s, xf_at(d3(0., d / 2. - 0.135, base + 0.17 + bh / 2.), d3(90. - 10., 0., 0.))) {
        joiner_pad(s, "Leather", d3(-bw / 2., -bh / 2., -0.075), d3(bw / 2., bh / 2., 0.075), (Pad){.r = 0.06, .crown = 0.028, .bulge = 0.008, .folds = 0.002, .deep = 0.036, .tufts = D2s_of(s->w.m, tufts.p, tufts.n)});
        for (size_t i7 = 0; i7 < tufts.n; i7++) {
            D2 t = tufts.p[i7];
            double u = t.c[0] / (bw / 2.), v = t.c[1] / (bh / 2.);
            double up = 0.075 + 0.028 * (1. - pow(fabs(u), 2.6)) * (1. - pow(fabs(v), 2.6)) - 0.036;
            ON(s, xf_move(d3(t.c[0], t.c[1], up - 0.003))) {
                joiner_turned(s, "Leather", ALL_OF(d2(0.013, 0.), d2(0.0135, 0.004), d2(0.009, 0.0085), d2(0., 0.0095)), 12);
            }
        }
        // The roll along its top.
        D3s l8 = {0};
        for (size_t i9 = 0; i9 <= 20; i9++) {
            double t = (double)i9 / 20.;
            PUSH(s->w.m, l8, d3(-bw / 2. - 0.03 + (bw + 0.06) * t, bh / 2. + 0.018, -0.035 + 0.012 * sin(PI64 * t)));
        }
        joiner_taper(s, "Leather", l8, (Curve){sofa_rolled_2, NULL}, 26);
    }
    double each = (x1 - x0) / (double)n;
    for (size_t k = 0; k < n; k++) {
        double a = x0 + each * (double)k + 0.003, b = x0 + each * (double)(k + 1) - 0.003;
        double tip = worn ? FROM(s->w.d, -1.6, 1.6) : 0.;
        double sag = worn ? FROM(s->w.d, 0.030, 0.048) : 0.012;
        ON(s, xf_at(d3((a + b) / 2., -0.075, base + 0.255), d3(tip * 0.5, tip, 0.))) {
            joiner_pad(s, "Leather", d3((a - b) / 2., -d / 2. + 0.055, -0.085), d3((b - a) / 2., d / 2. - 0.13, 0.085), (Pad){.r = 0.045, .crown = 0.034, .bulge = 0.012, .folds = 0.0085, .deep = 0.02, .sag = sag, .pipe = "Leather"});
        }
    }
    if (worn) {
        // Split open: foam that comes out, and a patch of tape over an old one.
        double x = FROM(s->w.d, x0 + 0.12, x0 + each * 0.5);
        D2s o = {0};
        for (size_t i10 = 0; i10 < 16; i10++) {
            double a = TAU64 * (double)i10 / 16.;
            double r = FROM(s->w.cut, 0.72, 1.2);
            PUSH(s->w.m, o, d2(0.075 * cos(a) * r, 0.022 * sin(a) * r));
        }
        o = lay_once(o);
        ON(s, xf_at(d3(x, -d / 2. - 0.0285, base + 0.262), d3(90., 0., 4.))) joiner_plate(s, "Foam", o, -0.004, 0.0065, 0.004, 0.);
    }
}
static void sofa_scifi(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    bool single = IS(p->kind, "armchair");
    size_t n = single ? 1 : p->n > 0 ? (size_t)p->n : many_of(within(round((w - 0.3) / 0.68), 1., 5.));
    double arm = 0.14;
    // A plinth set back, with light under the shell.
    ON(s, xf_move(d3(0., 0.02, 0.))) { D2s o = joiner_cut8(s->w.m, w - 0.24, d - 0.26, 0.06); joiner_plate(s, "Dark", o, 0., 0.075, 0.003, 0.); }
    ON(s, xf_move(d3(0., 0.02, 0.))) { D2s o = joiner_cut8(s->w.m, w - 0.20, d - 0.22, 0.06); joiner_plate(s, "Glow", o, 0.075, 0.087, 0., 0.); }
    D2s o = joiner_cut8(s->w.m, w, d, 0.075);
    joiner_plate(s, "Panel", o, 0.087, 0.25, 0.012, 0.028);
    for (double sx = -1.; sx < 2.; sx += 2.) {
        // Each arm a shell in side view, with a pad and a strip let in.
        double x = sx * (w / 2. - arm / 2.);
        D2s side = OWN2(s->w.m, d2(-d / 2. + 0.05, 0.235), d2(d / 2. - 0.02, 0.235), d2(d / 2. - 0.02, 0.54), d2(d / 2. - 0.12, 0.615), d2(-d / 2. + 0.10, 0.575), d2(-d / 2. + 0.015, 0.50), d2(-d / 2. + 0.015, 0.30));
        ON(s, xf_at(d3(x - arm / 2., 0., 0.), d3(90., 0., 90.))) joiner_plate(s, "Panel", side, 0., arm, 0.011, 0.011);
        ON(s, xf_at(d3(x, -0.01, 0.590), d3(2.9, 0., 0.))) {
            joiner_soft_box(s, "Dark", d3(-arm / 2. + 0.018, -d / 2. + 0.14, 0.), d3(arm / 2. - 0.018, d / 2. - 0.17, 0.024), 0.02, 0.010);
        }
        D2s inn = OWN2(s->w.m, d2(-d / 2. + 0.11, 0.33), d2(d / 2. - 0.12, 0.33), d2(d / 2. - 0.12, 0.47), d2(d / 2. - 0.17, 0.505), d2(-d / 2. + 0.15, 0.485), d2(-d / 2. + 0.11, 0.45));
        double face = x + sx * arm / 2.;
        ON(s, xf_at(d3(sx > 0. ? face - 0.004 : face - 0.0035, 0., 0.), d3(90., 0., 90.))) joiner_plate(s, "Dark", inn, 0., 0.0075, 0.002, 0.002);
        ON(s, xf_at(d3(sx > 0. ? face + 0.0025 : face - 0.0055, 0., 0.), d3(90., 0., 90.))) {
            joiner_plate(s, "Glow", ALL_OF(d2(-d / 2. + 0.15, 0.352), d2(d / 2. - 0.16, 0.352), d2(d / 2. - 0.16, 0.358), d2(-d / 2. + 0.15, 0.358)), 0., 0.003, 0., 0.);
        }
        const struct { double f0; double f1; } of2[] = {{-d / 2. + 0.06, 0.29}, {d / 2. - 0.06, 0.29}, {d / 2. - 0.06, 0.50}};
        for (size_t i1 = 0; i1 < COUNT(of2); i1++) {
            double y = of2[i1].f0, z = of2[i1].f1;
            joiner_stud(s, "Steel", d3(face, y, z), d3(sx, 0., 0.), 0.008, 0.003);
        }
    }
    double x0 = -w / 2. + arm + 0.004, x1 = w / 2. - arm - 0.004;
    D2s side = OWN2(s->w.m, d2(d / 2. - 0.24, 0.24), d2(d / 2., 0.24), d2(d / 2. + 0.0, h * 0.62), d2(d / 2. - 0.02, h - 0.05), d2(d / 2. - 0.06, h), d2(d / 2. - 0.115, h - 0.02));
    ON(s, xf_at(d3(x0 - 0.002, 0., 0.), d3(90., 0., 90.))) joiner_plate(s, "Panel", side, 0., x1 - x0 + 0.004, 0.010, 0.010);
    double each = (x1 - x0) / (double)n;
    for (size_t k = 0; k < n; k++) {
        double a = x0 + each * (double)k + 0.006, b = x0 + each * (double)(k + 1) - 0.006;
        Pad c = {.r = 0.022, .crown = 0.010, .bulge = 0.003, .folds = 0.0012, .deep = 0.02, .sag = 0.006};
        double m_ = (a + b) / 2.;
        double half = (b - a) / 2.;
        // The seat in two pads with a channel between.
        const struct { double f0; double f1; } of4[] = {{-d / 2. + 0.02, -0.075}, {-0.060, d / 2. - 0.21}};
        for (size_t i3 = 0; i3 < COUNT(of4); i3++) {
            double y0_ = of4[i3].f0, y1_ = of4[i3].f1;
            joiner_pad(s, "Cloth", d3(a, y0_, 0.25), d3(b, y1_, 0.375), c);
        }
        double len_ = h - 0.42;
        ON(s, xf_at(d3(m_, d / 2. - 0.178, 0.395 + len_ / 2.), d3(90. - 14.5, 0., 0.))) for (size_t i = 0; i < 3; i++) {
            double u = -len_ / 2. + len_ * (double)i / 3. + 0.004, v = -len_ / 2. + len_ * (double)(i + 1) / 3. - 0.004;
            joiner_pad(s, "Cloth", d3(-half, u, -0.035), d3(half, v, 0.045), c);
        }
    }
}
static void joiner_plank(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double t = 0.048;
    joiner_block(s, "Wood", d3(-w / 2., -d / 2., h - t), d3(w / 2., d / 2., h), CUT(0.007, 0.003, 0., 0, 0.25));
    // Two slabs for legs, cut to feet, and a rail through them wedged outside.
    for (double sx = -1.; sx < 2.; sx += 2.) {
        double x = sx * (w / 2. - 0.20);
        size_t n = 9;
        double half = d / 2. - 0.018;
        D2s o = OWN2(s->w.m, d2(-half, 0.), d2(-half * 0.42, 0.));
        for (size_t i1 = 1; i1 < n; i1++) { double a = PI64 * (double)i1 / (double)n; PUSH(s->w.m, o, d2(-half * 0.42 * cos(a), 0.085 * sin(a))); }
        const D2 of3[] = {d2(half * 0.42, 0.), d2(half, 0.), d2(half * 0.80, h * 0.34), d2(half * 0.74, h * 0.55), d2(half * 0.92, h - t), d2(-half * 0.92, h - t), d2(-half * 0.74, h * 0.55), d2(-half * 0.80, h * 0.34)};
        for (size_t i2 = 0; i2 < COUNT(of3); i2++) PUSH(s->w.m, o, of3[i2]);
        ON(s, xf_at(d3(x - 0.023, 0., 0.), d3(90., 0., 90.))) joiner_plate(s, "Wood", o, 0., 0.046, 0.004, 0.004);
        joiner_block(s, "Trim", d3(x + sx * 0.030 - 0.008, -0.012, h * 0.40 - 0.035), d3(x + sx * 0.030 + 0.008, 0.012, h * 0.40 + 0.075), cut_bevel(s->cut, 0.002));
        for (double sy = -1.; sy < 2.; sy += 2.) joiner_stud(s, "Trim", d3(x, sy * d * 0.24, h), d3(0., 0., 1.), 0.011, 0.003);
    }
    joiner_board(s, "Wood", d3(-w / 2. + 0.135, -0.017, h * 0.40 - 0.033), d3(w / 2. - 0.135, 0.017, h * 0.40 + 0.033));
}
static void joiner_modern(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    for (double sx = -1.; sx < 2.; sx += 2.) {
        double x = sx * (w / 2. - 0.16);
        // A flat bar bent to a frame.
        double y = d / 2. - 0.03, z = h - 0.095;
        const struct { D3 f0; D3 f1; } of2[] = {{d3(x - 0.022, -y, 0.), d3(x + 0.022, y, 0.010)}, {d3(x - 0.022, -y, z - 0.010), d3(x + 0.022, y, z)}};
        for (size_t i1 = 0; i1 < COUNT(of2); i1++) { D3 lo = of2[i1].f0, hi = of2[i1].f1; joiner_soft_box(s, "Steel", lo, hi, 0.002, 0.0015); }
        for (double sy = -1.; sy < 2.; sy += 2.) {
            joiner_soft_box(s, "Steel", d3(x - 0.022, sy * y - 0.005, 0.), d3(x + 0.022, sy * y + 0.005, z), 0.002, 0.0015);
        }
    }
    joiner_soft_box(s, "Wood", d3(-w / 2., -d / 2., h - 0.095), d3(w / 2., d / 2., h - 0.070), 0.012, 0.005);
    size_t n = upper_n(many_of(round(w / 0.24)), 2);
    D2s tufts = {0};
    for (size_t i3 = 0; i3 < n; i3++) for (double side4 = -1.; side4 < 2.; side4 += 2.) PUSH(s->w.m, tufts, d2(w * (((double)i3 + 0.5) / (double)n - 0.5), side4 * d * 0.21));
    joiner_pad(s, "Leather", d3(-w / 2. + 0.006, -d / 2. + 0.006, h - 0.070), d3(w / 2. - 0.006, d / 2. - 0.006, h - 0.004), (Pad){.r = 0.022, .crown = 0.010, .bulge = 0.004, .folds = 0.0015, .deep = 0.018, .tufts = D2s_of(s->w.m, tufts.p, tufts.n), .pipe = "Leather"});
    for (size_t i5 = 0; i5 < tufts.n; i5++) {
        D2 t = tufts.p[i5];
        ON(s, xf_move(d3(t.c[0], t.c[1], h - 0.0165))) {
            joiner_turned(s, "Leather", ALL_OF(d2(0.010, 0.), d2(0.0105, 0.003), d2(0.006, 0.007), d2(0., 0.0078)), 12);
        }
    }
}
static void joiner_worn(Shop *s, const RRoomPiece *p) {
    // A park or hall bench of slats on cast iron ends, one slat gone.
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    for (double sx = -1.; sx < 2.; sx += 2.) {
        double x = sx * (w / 2. - 0.12);
        joiner_limb(s, "Iron", ALL3(d3(x, -d / 2. - 0.01, 0.), d3(x, -d / 2. + 0.055, 0.15), d3(x, -d / 2. + 0.02, h - 0.06), d3(x, -d / 2. + 0.06, h - 0.034), d3(x, 0., h - 0.050), d3(x, d / 2. - 0.05, h - 0.034), d3(x, d / 2. - 0.02, h - 0.06), d3(x, d / 2. - 0.055, 0.15), d3(x, d / 2. + 0.01, 0.)), ALL_OF(d2(0.040, 0.020), d2(0.034, 0.018), d2(0.034, 0.018), d2(0.036, 0.018), d2(0.036, 0.016), d2(0.036, 0.018), d2(0.034, 0.018), d2(0.034, 0.018), d2(0.040, 0.020)), 0.5, d3(1., 0., 0.));
        joiner_limb(s, "Iron", ALL3(d3(x, -d / 2. + 0.045, 0.17), d3(x, 0., 0.215), d3(x, d / 2. - 0.045, 0.17)), ALL_OF(d2(0.022, 0.014), d2(0.022, 0.014), d2(0.022, 0.014)), 0.6, d3(1., 0., 0.));
        for (double sy = -1.; sy < 2.; sy += 2.) ON(s, xf_move(d3(x, sy * (d / 2. + 0.004), 0.))) joiner_soft_box(s, "Iron", d3(-0.032, -0.030, 0.), d3(0.032, 0.030, 0.009), 0.012, 0.003);
    }
    size_t n = 5;
    for (size_t k = 0; k < n; k++) {
        double y = -d / 2. + d * ((double)k + 0.5) / (double)n;
        double z = h - 0.040 - 0.012 * (1. - square(2. * y / d));
        bool gone = k == 3;
        double a = gone ? -w / 2. : -w / 2., b = gone ? -w / 2. + w * 0.34 : w / 2.;
        double tip = FROM(s->w.d, -0.5, 0.5), by = FROM(s->w.d, -0.006, 0.006);
        ON(s, xf_at(d3(by, y, z), d3(tip * 2., tip * 0.3, tip * 0.4))) {
            Cut cut1 = s->cut;
            cut1.bevel = 0.006;
            cut1.rough = 0.002;
            cut1.knock = 0.3;
            joiner_block(s, "Painted", d3(a, -d / (double)n * 0.42, 0.), d3(b, d / (double)n * 0.42, 0.030), cut1);
        }
        for (double sx = -1.; sx < 2.; sx += 2.) {
            double x = sx * (w / 2. - 0.12);
            if (!(gone && sx > 0.)) joiner_stud(s, "Iron", d3(x + by, y, z + 0.030), d3(0., 0., 1.), 0.009, 0.004);
        }
    }
}
static void joiner_scifi(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    for (double sx = -1.; sx < 2.; sx += 2.) {
        D2s o = OWN2(s->w.m, d2(-d / 2. + 0.03, 0.), d2(d / 2. - 0.03, 0.), d2(d / 2. - 0.03, 0.05), d2(d / 2. - 0.09, 0.12), d2(d / 2. - 0.06, h - 0.11), d2(-d / 2. + 0.06, h - 0.11), d2(-d / 2. + 0.09, 0.12), d2(-d / 2. + 0.03, 0.05));
        ON(s, xf_at(d3(sx * (w / 2. - 0.24) - 0.055, 0., 0.), d3(90., 0., 90.))) joiner_plate(s, "Dark", o, 0., 0.11, 0.008, 0.008);
        for (double sy = -1.; sy < 2.; sy += 2.) {
            joiner_stud(s, "Steel", d3(sx * (w / 2. - 0.24) - 0.075 * copysign(1., sx) * 0., sy * (d / 2. - 0.065), 0.055), d3(0., sy * 0.5, 1.), 0.010, 0.005);
        }
    }
    D2s side = OWN2(s->w.m, d2(-d / 2. + 0.045, h - 0.13), d2(d / 2. - 0.045, h - 0.13), d2(d / 2., h - 0.09), d2(d / 2., h - 0.055), d2(d / 2. - 0.014, h - 0.045), d2(-d / 2. + 0.014, h - 0.045), d2(-d / 2., h - 0.055), d2(-d / 2., h - 0.09));
    ON(s, xf_at(d3(-w / 2., 0., 0.), d3(90., 0., 90.))) joiner_plate(s, "Panel", side, 0., w, 0.007, 0.007);
    for (double sy = -1.; sy < 2.; sy += 2.) {
        joiner_soft_box(s, "Glow", d3(-w / 2. + 0.05, sy * d / 2. - 0.0025, h - 0.076), d3(w / 2. - 0.05, sy * d / 2. + 0.0025, h - 0.069), 0., 0.);
    }
    size_t n = upper_n(many_of(round(w / 0.46)), 1);
    for (size_t k = 0; k < n; k++) {
        double a = -w / 2. + 0.02 + (w - 0.04) * (double)k / (double)n + 0.004, b = -w / 2. + 0.02 + (w - 0.04) * (double)(k + 1) / (double)n - 0.004;
        joiner_pad(s, "Cloth", d3(a, -d / 2. + 0.018, h - 0.046), d3(b, d / 2. - 0.018, h - 0.002), (Pad){.r = 0.016, .crown = 0.007, .bulge = 0.002, .folds = 0.001, .deep = 0.02});
    }
}
static D3 on(double t, D3 foot, D3 top) { D3 val1; for (size_t k2 = 0; k2 < 3; k2++) val1.c[k2] = foot.c[k2] + (top.c[k2] - foot.c[k2]) * t; return val1; }
static double stool_three_1(const void *of_, double t) { (void)of_; return 0.0165 + 0.0045 * sin(PI64 * t); }
static D3 e(double a2, double z, double h, double r) { double t = z / (h - 0.03); double f = r * (1.06 - 0.5 * t); return d3(cos(a2) * f, sin(a2) * f, z); }
static double stool_three_2(const void *of_, double t) { (void)of_; return 0.0085 + 0.0035 * sin(PI64 * t); }
static void stool_three(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], h = p->size.c[2];
    double r = w / 2.;
    joiner_turned(s, "Wood", ALL_OF(d2(r * 0.90, h - 0.052), d2(r * 0.97, h - 0.046), d2(r, h - 0.034), d2(r, h - 0.012), d2(r * 0.975, h - 0.004), d2(r * 0.93, h), d2(r * 0.6, h - 0.006), d2(r * 0.3, h - 0.0095), d2(0., h - 0.010)), 40);
    for (size_t k = 0; k < 3; k++) {
        double a = TAU64 * (double)k / 3. - PI64 / 2. + 0.2;
        double c = cos(a), q = sin(a);
        D3 top = d3(c * r * 0.56, q * r * 0.56, h - 0.03);
        D3 foot = d3(c * r * 1.06, q * r * 1.06, 0.0);
        D3s l3 = {0};
        for (size_t i4 = 0; i4 <= 12; i4++) PUSH(s->w.m, l3, on((double)i4 / 12., foot, top));
        joiner_taper(s, "Wood", l3, (Curve){stool_three_1, NULL}, 14);
        double b = TAU64 * (double)(k + 1) / 3. - PI64 / 2. + 0.2;
        D3 val5;
        for (size_t k6 = 0; k6 < 3; k6++) val5.c[k6] = (e(a, 0.14 + 0.02 * (double)k, h, r).c[k6] + e(b, 0.14 + 0.02 * (double)k, h, r).c[k6]) / 2.;
        joiner_taper(s, "Wood", ALL3(e(a, 0.14 + 0.02 * (double)k, h, r), val5, e(b, 0.14 + 0.02 * (double)k, h, r)), (Curve){stool_three_2, NULL}, 10);
        // The end of its tenon, wedged, seen in the seat.
        joiner_stud(s, "Trim", d3(c * r * 0.52, q * r * 0.52, h - 0.0085), d3(0., 0., 1.), 0.013, 0.0022);
    }
}
static void stool_scifi(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], h = p->size.c[2];
    double r = w / 2.;
    joiner_turned(s, "Panel", ALL_OF(d2(r * 1.05, 0.), d2(r * 1.10, 0.008), d2(r * 1.08, 0.020), d2(r * 0.86, 0.034), d2(r * 0.30, 0.052), d2(r * 0.22, 0.075)), 48);
    joiner_turned(s, "Glow", ALL_OF(d2(r * 0.90, 0.0318), d2(r * 0.905, 0.0345), d2(r * 0.875, 0.0365), d2(r * 0.87, 0.034)), 48);
    joiner_turned(s, "Dark", ALL_OF(d2(0.036, 0.05), d2(0.036, h * 0.42), d2(0.041, h * 0.43), d2(0.041, h * 0.47), d2(0.036, h * 0.48)), 28);
    joiner_turned(s, "Steel", ALL_OF(d2(0.024, h * 0.47), d2(0.024, h - 0.13)), 24);
    D3s l1 = {0};
    for (size_t i2 = 0; i2 < 48; i2++) { double a = TAU64 * (double)i2 / 48.; PUSH(s->w.m, l1, d3(r * 0.86 * cos(a), r * 0.86 * sin(a), h * 0.33)); }
    joiner_hoop(s, "Steel", l1, 0.0085, 12);
    for (size_t k = 0; k < 3; k++) {
        double a = TAU64 * (double)k / 3. + 0.5;
        joiner_limb(s, "Steel", ALL3(d3(0.03 * cos(a), 0.03 * sin(a), h * 0.36), d3(r * 0.86 * cos(a), r * 0.86 * sin(a), h * 0.33)), ALL_OF(d2(0.014, 0.008), d2(0.014, 0.008)), 0.5, d3(0., 0., 1.));
    }
    ShopMover m_ = {.name = TEXT("Seat"), .at = d3(0., 0., h - 0.13), .axis = d3(0., 0., 1.), .slides = false, .most = 360.};
    MOVES(s, m_) {
        joiner_turned(s, "Dark", ALL_OF(d2(0.05, h - 0.135), d2(0.062, h - 0.128), d2(r * 0.72, h - 0.082), d2(r * 0.86, h - 0.062)), 40);
        D2s o = joiner_cut8(s->w.m, w, w, w * 0.29);
        joiner_plate(s, "Panel", o, h - 0.070, h - 0.036, 0.007, 0.012);
        D2s o2 = joiner_cut8(s->w.m, w - 0.04, w - 0.04, (w - 0.04) * 0.29);
        joiner_plate(s, "Cloth", o2, h - 0.036, h, 0.016, 0.);
        ON(s, xf_at(d3(0., -r - 0.001, h - 0.053), d3(90., 0., 0.))) joiner_plate(s, "Glow", joiner_rr(s->w.m, 0.09, 0.005, 0.002, 3), 0., 0.002, 0., 0.);
    }
}
static D3 q(double f, double z, double a, double r) { return d3(cos(a) * r * f, sin(a) * r * f, z); }
static double stool_bar_1(const void *of_, double none0) { (void)of_; (void)none0; return 0.0115; }
static void stool_bar(Shop *s, const RRoomPiece *p, bool worn) {
    double w = p->size.c[0], h = p->size.c[2];
    double r = w / 2.;
    double top = h - 0.045;
    const char *metal = worn ? "Iron" : "Brass";
    for (size_t k = 0; k < 4; k++) {
        double a = TAU64 * ((double)k + 0.5) / 4.;
        if (worn) {
            D3s l1 = {0};
            for (size_t i2 = 0; i2 <= 8; i2++) { double t = (double)i2 / 8.; PUSH(s->w.m, l1, q(1.05 - 0.42 * t, top * t, a, r)); }
            joiner_taper(s, "Iron", l1, (Curve){stool_bar_1, NULL}, 12);
        } else {
            joiner_limb(s, "Wood", ALL3(q(1.06, 0., a, r), q(0.88, top * 0.5, a, r), q(0.62, top, a, r)), ALL_OF(d2(0.018, 0.018), d2(0.029, 0.029), d2(0.033, 0.033)), 1., d3(0., 0., 1.));
        }
        ON(s, xf_move(q(1.055, 0., a, r))) joiner_turned(s, "Rubber", ALL_OF(d2(0.0145, 0.), d2(0.0155, 0.004), d2(0.0145, 0.022), d2(0.0125, 0.024)), 14);
    }
    D2s all3 = worn ? OWN2(s->w.m, d2(0.17, 0.0065), d2(0.40, 0.0055)) : OWN2(s->w.m, d2(0.24, 0.0065));
    for (size_t i4 = 0; i4 < all3.n; i4++) {
        double z = all3.p[i4].c[0], thick = all3.p[i4].c[1];
        double f = r * (worn ? 1.05 - 0.42 * z / top : 1.06 - 0.36 * z / top) * 0.985;
        D3s l5 = {0};
        for (size_t i6 = 0; i6 < 48; i6++) { double a = TAU64 * (double)i6 / 48.; PUSH(s->w.m, l5, d3(f * cos(a), f * sin(a), z)); }
        joiner_hoop(s, metal, l5, thick, 12);
    }
    joiner_turned(s, worn ? "Iron" : "Wood", ALL_OF(d2(r * 0.80, top - 0.018), d2(r * 0.86, top - 0.014), d2(r * 0.86, top - 0.002), d2(r * 0.84, top)), 40);
    if (worn) {
        // A round of elm, cracked across.
        joiner_turned(s, "Wood", ALL_OF(d2(r * 0.93, top), d2(r * 0.985, top + 0.006), d2(r, top + 0.016), d2(r * 0.985, top + 0.030), d2(r * 0.94, top + 0.036), d2(r * 0.6, top + 0.030), d2(r * 0.2, top + 0.028), d2(0., top + 0.028)), 44);
    } else {
        size_t n = 40;
        D2s o = joiner_disc(s->w.m, r * 0.98, n);
        joiner_plate(s, "Wood", o, top, top + 0.012, 0.004, 0.004);
        joiner_turned(s, "Leather", ALL_OF(d2(r * 0.93, top + 0.012), d2(r * 0.985, top + 0.020), d2(r * 0.995, top + 0.032), d2(r * 0.95, top + 0.046), d2(r * 0.80, top + 0.054), d2(r * 0.5, top + 0.056), d2(r * 0.2, top + 0.054), d2(0., top + 0.0535)), 44);
        D3s l7 = {0};
        for (size_t i8 = 0; i8 < 56; i8++) {
            double a = TAU64 * (double)i8 / 56.;
            PUSH(s->w.m, l7, d3(r * 0.965 * cos(a), r * 0.965 * sin(a), top + 0.0435));
        }
        joiner_hoop(s, "Leather", l7, 0.0036, 6);
    }
}
struct chair_medieval_1 { double sz; };
static double chair_medieval_1(const void *of, double t) { const struct chair_medieval_1 *o = of; return o->sz - 0.10 + 0.038 * pow(sin(PI64 * t), 0.6); }
struct chair_medieval_2 { double sz; };
static double chair_medieval_2(const void *of, double none0) { const struct chair_medieval_2 *o = of; (void)none0; return o->sz - 0.022; }
static double lean(double z, double y, double sz, double h) { return y + 0.055 * pow(within((z - sz) / (h - 0.05 - sz), 0., 1.), 1.4); }
struct chair_medieval_3 { double zc; };
static double chair_medieval_3(const void *of, double t) { const struct chair_medieval_3 *o = of; return o->zc + 0.012 * cos(TAU64 * t); }
struct chair_medieval_4 { double zc; };
static double chair_medieval_4(const void *of, double t) {
    const struct chair_medieval_4 *o = of;
    return o->zc + 0.078 + 0.040 * square(sin(PI64 * t)) - 0.012 * square(cos(2. * PI64 * t));
}
static double chair_medieval_5(const void *of_, double t) { (void)of_; double q = sin(PI64 * t); return 0.0075 + 0.0045 * q * q - (t >= 0.44 && t < 0.56 ? -0.0022 : 0.); }
static void chair_medieval(Shop *s, const RRoomPiece *p, bool arms) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double x = w / 2. - 0.024, y = d / 2. - 0.024, sz = 0.45;
    double l = 0.048;
    for (double sx = -1.; sx < 2.; sx += 2.) blocked_leg(s, "Wood", d2(sx * x, -y), 0., sz - 0.022 + (arms ? 0.24 : 0.), l, 0.152);
    // The posts behind go up into the back and lean with it.
    for (double sx = -1.; sx < 2.; sx += 2.) {
        joiner_block(s, "Wood", d3(sx * x - l / 2., y - l / 2., 0.), d3(sx * x + l / 2., y + l / 2., sz), cut_bevel(s->cut, 0.004));
        joiner_limb(s, "Wood", ALL3(d3(sx * x, y, sz - 0.002), d3(sx * x, y + 0.012, sz + 0.2), d3(sx * x, y + 0.055, h - 0.05)), ALL_OF(d2(l, l), d2(l * 0.96, l * 0.94), d2(l * 0.88, l * 0.82)), 0.16, d3(0., 1., 0.));
        ON(s, xf_move(d3(sx * x, y + 0.0555, h - 0.052))) {
            joiner_turned(s, "Wood", ALL_OF(d2(0.017, 0.), d2(0.013, 0.008), d2(0.021, 0.016), d2(0.023, 0.026), d2(0.018, 0.037), d2(0.008, 0.044), d2(0.009, 0.049), d2(0., 0.055)), 18);
        }
    }
    double i = x - l / 2. + 0.001;
    double iy = y - l / 2. + 0.001;
    // Aprons cut to an arch, and rails low down.
    seat_shaped(s, "Wood", -i, i, -y - 0.012, 0.024, (Curve){chair_medieval_1, &(struct chair_medieval_1){sz}}, (Curve){chair_medieval_2, &(struct chair_medieval_2){sz}});
    for (double sx = -1.; sx < 2.; sx += 2.) {
        joiner_board(s, "Wood", d3(sx * x - 0.011, -iy, sz - 0.085), d3(sx * x + 0.011, iy, sz - 0.022));
        rail(s, "Wood", d3(sx * x - 0.012, -iy, 0.10), d3(sx * x + 0.012, iy, 0.138), 1, d3(sx, 0., 0.), l / 2.);
    }
    joiner_board(s, "Wood", d3(-i, y - 0.011, sz - 0.085), d3(i, y + 0.011, sz - 0.022));
    // Let into those at the sides, not into the legs.
    rail(s, "Wood", d3(0.011 - x, -0.013, 0.104), d3(x - 0.011, 0.013, 0.134), 0, d3(0., 0., 0.), 0.);
    joiner_boards(s, "Wood", d3(-w / 2. - 0.008, -d / 2. - 0.012, sz - 0.022), d3(w / 2. + 0.008, d / 2. - l - 0.002, sz + 0.004), 1, 3, 0.0025, 0.002);
    joiner_board(s, "Wood", d3(-i, d / 2. - l, sz - 0.022), d3(i, d / 2. - 0.006, sz + 0.003));
    // Its back: a crest cut to a bow, a rail, and turned spindles between.
    double zr = sz + 0.13, zc = h - 0.19;
    ON(s, xf_move(d3(0., lean(zr, y, sz, h), 0.))) joiner_board(s, "Wood", d3(-i, -0.011, zr - 0.022), d3(i, 0.011, zr + 0.022));
    ON(s, xf_move(d3(0., lean(zc + 0.05, y, sz, h), 0.))) {
        seat_shaped(s, "Wood", -i, i, -0.012, 0.024, (Curve){chair_medieval_3, &(struct chair_medieval_3){zc}}, (Curve){chair_medieval_4, &(struct chair_medieval_4){zc}});
    }
    size_t n = p->n > 0 ? (size_t)p->n : 5;
    for (size_t k = 0; k < n; k++) {
        double u = -i + 2. * i * ((double)k + 0.5) / (double)n;
        D3 a = d3(u, lean(zr, y, sz, h), zr + 0.018);
        D3 b = d3(u, lean(zc + 0.02, y, sz, h), zc + 0.012);
        D3s l1 = {0};
        for (size_t i2 = 0; i2 <= 14; i2++) {
            double t = (double)i2 / 14.;
            D3 val3;
            for (size_t k4 = 0; k4 < 3; k4++) val3.c[k4] = a.c[k4] + (b.c[k4] - a.c[k4]) * t;
            PUSH(s->w.m, l1, val3);
        }
        joiner_taper(s, "Wood", l1, (Curve){chair_medieval_5, NULL}, 12);
    }
    if (arms) {
        for (double sx = -1.; sx < 2.; sx += 2.) {
            joiner_limb(s, "Wood", ALL3(d3(sx * x, y + 0.03, sz + 0.235), d3(sx * (x + 0.006), 0., sz + 0.232), d3(sx * (x + 0.004), -y - 0.055, sz + 0.222)), ALL_OF(d2(0.040, 0.026), d2(0.052, 0.026), d2(0.062, 0.030)), 0.5, d3(0., 0., 1.));
        }
    }
}
static double office_1(const void *of_, double t) { (void)of_; return t > 0.75 ? 0.0085 : 0.0045; }
static void office(Shop *s, const RRoomPiece *p, Text style) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double sz = 0.47;
    bool sci = IS(style, "scifi");
    const char *frame;
    const char *shell;
    const char *soft;
    if (sci) {
        frame = "Steel";
        shell = "Panel";
        soft = "Cloth";
    } else if (IS(style, "worn")) {
        frame = "Wood";
        shell = "Wood";
        soft = "Leather";
    } else {
        frame = "Steel";
        shell = "Dark";
        soft = "Cloth";
    }
    double r = w * 0.47;
    joiner_turned(s, "Dark", ALL_OF(d2(0.030, 0.085), d2(0.036, 0.092), d2(0.036, 0.135), d2(0.030, 0.142), d2(0.024, 0.142), d2(0.024, 0.28)), 24);
    joiner_turned(s, "Steel", ALL_OF(d2(0.0145, 0.27), d2(0.0145, 0.40)), 18);
    for (size_t k = 0; k < 5; k++) {
        double a = TAU64 * (double)k / 5. + PI64 / 2.;
        double c = cos(a), q = sin(a);
        joiner_limb(s, frame, ALL3(d3(c * 0.025, q * 0.025, 0.122), d3(c * r * 0.5, q * r * 0.5, 0.108), d3(c * r, q * r, 0.076)), ALL_OF(d2(0.044, 0.036), d2(0.036, 0.028), d2(0.026, 0.018)), 0.6, d3(0., 0., 1.));
        // A castor: a fork and two wheels.
        double turn_ = FROM(s->w.d, 0., 360.);
        ON(s, xf_at(d3(c * r, q * r, 0.), d3(0., 0., turn_))) {
            joiner_turned(s, "Steel", ALL_OF(d2(0.0055, 0.048), d2(0.0055, 0.074)), 10);
            joiner_soft_box(s, "Dark", d3(-0.0075, -0.026, 0.030), d3(0.0075, 0.018, 0.056), 0.004, 0.004);
            for (double sx = -1.; sx < 2.; sx += 2.) ON(s, xf_at(d3(sx * 0.0145, -0.010, 0.026), d3(0., 90., 0.))) {
                joiner_turned(s, "Rubber", ALL_OF(d2(0.010, -0.0075), d2(0.022, -0.0075), d2(0.026, -0.0045), d2(0.026, 0.0045), d2(0.022, 0.0075), d2(0.010, 0.0075)), 22);
            }
        }
    }
    ShopMover m_ = {.name = TEXT("Seat"), .at = d3(0., 0., 0.40), .axis = d3(0., 0., 1.), .slides = false, .most = 360.};
    MOVES(s, m_) {
        joiner_soft_box(s, "Dark", d3(-0.09, -0.12, sz - 0.085), d3(0.09, 0.13, sz - 0.045), 0.02, 0.008);
        joiner_taper(s, "Dark", ALL3(d3(0.07, 0.02, sz - 0.062), d3(0.17, 0.01, sz - 0.064), d3(0.235, 0., sz - 0.068)), (Curve){office_1, NULL}, 10);
        double sw = w * 0.76;
        double sd = d * 0.74;
        joiner_plate(s, shell, joiner_rr(s->w.m, sw, sd, 0.09, shop_seg(s, 8)), sz - 0.046, sz - 0.028, 0.006, 0.008);
        joiner_pad(s, soft, d3(-sw / 2. + 0.006, -sd / 2. + 0.006, sz - 0.028), d3(sw / 2. - 0.006, sd / 2. - 0.006, sz + 0.038), (Pad){.r = 0.030, .crown = 0.012, .bulge = 0.004, .folds = IS(style, "worn") ? 0.005 : 0.0015, .deep = 0.02, .sag = 0.012, .pipe = soft});
        // Its spine, and the back on it.
        joiner_limb(s, "Dark", ALL3(d3(0., 0.08, sz - 0.066), d3(0., sd / 2. + 0.028, sz - 0.060), d3(0., sd / 2. + 0.068, sz + 0.06), d3(0., sd / 2. + 0.056, sz + 0.26)), ALL_OF(d2(0.052, 0.022), d2(0.052, 0.022), d2(0.050, 0.020), d2(0.044, 0.016)), 0.6, d3(0., 1., 0.3));
        double bh = h - sz - 0.12;
        double bw = w * 0.70;
        ON(s, xf_at(d3(0., sd / 2. + 0.018, sz + 0.12 + bh / 2.), d3(90. - 9., 0., 0.))) {
            D2s o = sci ? joiner_cut8(s->w.m, bw, bh, 0.07) : joiner_rr(s->w.m, bw, bh, 0.085, shop_seg(s, 8));
            joiner_plate(s, shell, o, -0.040, -0.022, 0.007, 0.008);
            if (sci) {
                for (size_t i = 0; i < 3; i++) {
                    double a = -bh / 2. + 0.02 + (bh - 0.04) * (double)i / 3., b = -bh / 2. + 0.02 + (bh - 0.04) * (double)(i + 1) / 3.;
                    joiner_pad(s, soft, d3(-bw / 2. + 0.03, a + 0.004, -0.024), d3(bw / 2. - 0.03, b - 0.004, 0.022), (Pad){.r = 0.016, .crown = 0.008, .bulge = 0.002, .folds = 0.001, .deep = 0.02});
                }
            } else {
                joiner_pad(s, soft, d3(-bw / 2. + 0.008, -bh / 2. + 0.008, -0.024), d3(bw / 2. - 0.008, bh / 2. - 0.008, 0.030), (Pad){.r = 0.026, .crown = 0.016, .bulge = 0.004, .folds = IS(style, "worn") ? 0.005 : 0.002, .deep = 0.02, .pipe = soft});
            }
        }
        for (double sx = -1.; sx < 2.; sx += 2.) {
            double x = sx * (sw / 2. + 0.028);
            joiner_limb(s, "Dark", ALL3(d3(sx * 0.09, 0.02, sz - 0.066), d3(sx * sw * 0.44, 0.02, sz - 0.062), d3(x, 0.02, sz - 0.02), d3(x, 0.03, sz + 0.12), d3(x, 0.03, sz + 0.205)), ALL_OF(d2(0.040, 0.014), d2(0.040, 0.014), d2(0.038, 0.016), d2(0.034, 0.016), d2(0.034, 0.018)), 0.5, d3(0., 1., 0.));
            joiner_soft_box(s, IS(style, "worn") ? "Wood" : "Rubber", d3(x - 0.040, -0.12, sz + 0.20), d3(x + 0.040, 0.13, sz + 0.228), 0.034, 0.011);
        }
    }
}
static double throne_1(const void *of_, double t) { (void)of_; return 0.009 + 0.006 * square(sin(PI64 * t)); }
struct throne_2 { double sz; };
static double throne_2(const void *of, double t) {
    const struct throne_2 *o = of;
    return o->sz - 0.13 + 0.05 * (1. - pow(fabs(2. * t - 1.), 3.)) - 0.022 * most(1. - square((2. * t - 1.) * 5.), 0.);
}
struct throne_3 { double sz; };
static double throne_3(const void *of, double none0) { const struct throne_3 *o = of; (void)none0; return o->sz - 0.03; }
struct throne_4 { double b1; };
static double throne_4(const void *of, double none0) { const struct throne_4 *o = of; (void)none0; return o->b1 + 0.053; }
struct throne_5 { double b1; };
static double throne_5(const void *of, double t) {
    const struct throne_5 *o = of;
    double q = fabs(2. * t - 1.);
    return o->b1 + 0.075 + 0.085 * (1. - pow(q, 1.6)) + 0.018 * cos(q * PI64 * 3.) * (1. - q);
}
/// A high seat of oak panels with a leather cushion: a lord's.
static void throne(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double l = 0.062, sz = 0.44;
    double x = w / 2. - l / 2., y = d / 2. - l / 2.;
    for (double sx = -1.; sx < 2.; sx += 2.) {
        seat_turned_leg(s, "Wood", d2(sx * x, -y), 0., sz + 0.24, l);
        joiner_block(s, "Wood", d3(sx * x - l / 2., y - l / 2., 0.), d3(sx * x + l / 2., y + l / 2., h - 0.09), cut_bevel(s->cut, 0.005));
        ON(s, xf_move(d3(sx * x, y, h - 0.092))) {
            joiner_turned(s, "Wood", ALL_OF(d2(0.026, 0.), d2(0.030, 0.008), d2(0.020, 0.016), d2(0.019, 0.021), d2(0.031, 0.034), d2(0.034, 0.047), d2(0.028, 0.062), d2(0.013, 0.074), d2(0.014, 0.080), d2(0., 0.090)), 24);
        }
        // Arms that end in a scroll.
        joiner_limb(s, "Wood", ALL3(d3(sx * x, y - l * 0.4, sz + 0.262), d3(sx * x, 0.02, sz + 0.262), d3(sx * x, -y - 0.03, sz + 0.250), d3(sx * x, -y - 0.085, sz + 0.236)), ALL_OF(d2(0.058, 0.032), d2(0.066, 0.032), d2(0.076, 0.036), d2(0.072, 0.040)), 0.55, d3(0., 0., 1.));
        ON(s, xf_at(d3(sx * x, -y - 0.082, sz + 0.222), d3(0., 90., 0.))) {
            joiner_turned(s, "Wood", ALL_OF(d2(0.015, -0.040), d2(0.024, -0.038), d2(0.028, -0.034), d2(0.028, 0.034), d2(0.024, 0.038), d2(0.015, 0.040)), 22);
        }
        // Its sides, a panel in a frame.
        joiner_board(s, "Wood", d3(sx * x - 0.013, -y + l / 2. - 0.001, sz - 0.115), d3(sx * x + 0.013, y - l / 2. + 0.001, sz - 0.03));
        joiner_board(s, "Wood", d3(sx * x - 0.014, -y + l / 2. - 0.001, 0.09), d3(sx * x + 0.014, y - l / 2. + 0.001, 0.135));
        for (size_t k = 0; k < 3; k++) {
            double v = -y + l + (2. * y - 2. * l) * ((double)k + 0.5) / 3.;
            D3s l1 = {0};
            for (size_t i2 = 0; i2 <= 10; i2++) PUSH(s->w.m, l1, d3(sx * x, v, sz - 0.034 + 0.286 * (double)i2 / 10.));       // let into the board below and the arm
            joiner_taper(s, "Wood", l1, (Curve){throne_1, NULL}, 12);
        }
    }
    double i = x - l / 2. + 0.001;
    seat_shaped(s, "Wood", -i, i, -y - 0.013, 0.026, (Curve){throne_2, &(struct throne_2){sz}}, (Curve){throne_3, &(struct throne_3){sz}});
    rail(s, "Wood", d3(-i, -y - 0.015, 0.09), d3(i, -y + 0.015, 0.135), 0, d3(0., -1., 0.), l / 2.);
    joiner_board(s, "Wood", d3(-i, y - 0.014, 0.09), d3(i, y + 0.014, 0.135));
    joiner_boards(s, "Wood", d3(-i - l * 0.4, -d / 2. - 0.015, sz - 0.03), d3(i + l * 0.4, y - l / 2., sz - 0.006), 1, 3, 0.002, 0.);
    // The back: three panels in rails, and a crest.
    double b0 = sz + 0.05, b1 = h - 0.20;
    joiner_board(s, "Wood", d3(-i, y - 0.016, sz - 0.03), d3(i, y + 0.016, b0));
    joiner_board(s, "Wood", d3(-i, y - 0.016, b1), d3(i, y + 0.016, b1 + 0.055));
    seat_shaped(s, "Wood", -i, i, y - 0.017, 0.034, (Curve){throne_4, &(struct throne_4){b1}}, (Curve){throne_5, &(struct throne_5){b1}});
    size_t n = 2;
    for (size_t k = 0; k <= n; k++) {
        if (k == 0 || k == n) continue;
        double u = -i + 2. * i * (double)k / (double)n;
        joiner_board(s, "Wood", d3(u - 0.022, y - 0.015, b0), d3(u + 0.022, y + 0.015, b1));
    }
    for (size_t k = 0; k < n; k++) {
        double a = -i + 2. * i * (double)k / (double)n + (k > 0 ? 0.022 : 0.), b = -i + 2. * i * (double)(k + 1) / (double)n - (k + 1 < n ? 0.022 : 0.);
        seat_fielded(s, "Wood", d2(a, b0), d2(b, b1), y - 0.008, 0.012);
    }
    Pad c = {.r = 0.022, .crown = 0.028, .bulge = 0.006, .folds = 0.003, .deep = 0.02, .sag = 0.006};
    joiner_pad(s, "Leather", d3(-i + 0.004, -y - 0.012, sz - 0.008), d3(i - 0.004, y - l / 2. - 0.006, sz + 0.048), c);
    joiner_studs(s, "Brass", ALL3(d3(-i + 0.030, -y - 0.0125, sz + 0.020), d3(i - 0.030, -y - 0.0125, sz + 0.020)), 0.026, d3(0., -1., 0.), 0.0065);
}
static D3 back(double t, double d, double h) { return d3(0., d * (0.24 + 0.215 * t), 0.30 + (h - 0.33) * t); }
static void lounge(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double x = w / 2. - 0.022;
    double sz = 0.40;
    for (double sx = -1.; sx < 2.; sx += 2.) {
        joiner_limb(s, "Wood", ALL3(d3(sx * x, -d * 0.40, 0.), d3(sx * x, -d * 0.36, 0.3), d3(sx * x, -d * 0.345, 0.555)), ALL_OF(d2(0.026, 0.026), d2(0.034, 0.042), d2(0.034, 0.050)), 0.9, d3(0., 1., 0.));
        joiner_limb(s, "Wood", ALL3(d3(sx * x, d * 0.46, 0.), d3(sx * x, d * 0.36, 0.3), d3(sx * x, d * 0.32, 0.545)), ALL_OF(d2(0.026, 0.026), d2(0.034, 0.044), d2(0.034, 0.050)), 0.9, d3(0., 1., 0.));
        // Arms like oars, wide where a hand lies.
        joiner_limb(s, "Wood", ALL3(d3(sx * x, d * 0.36, 0.545), d3(sx * (x + 0.004), d * 0.06, 0.572), d3(sx * (x + 0.004), -d * 0.24, 0.582), d3(sx * x, -d * 0.45, 0.565)), ALL_OF(d2(0.040, 0.028), d2(0.052, 0.026), d2(0.082, 0.024), d2(0.060, 0.020)), 0.95, d3(0., 0., 1.));
        joiner_limb(s, "Wood", ALL3(d3(sx * x, -d * 0.36, 0.30), d3(sx * x, d * 0.36, 0.215)), ALL_OF(d2(0.024, 0.052), d2(0.024, 0.052)), 0.6, d3(0., 0., 1.));
        joiner_limb(s, "Wood", ALL3(d3(sx * (x - 0.05), d * 0.20, 0.235), d3(sx * (x - 0.05), d * 0.36, 0.52), d3(sx * (x - 0.05), d * 0.47, h - 0.02)), ALL_OF(d2(0.026, 0.044), d2(0.026, 0.040), d2(0.022, 0.028)), 0.8, d3(0., 1., 0.));
    }
    double i = x - 0.012;
    joiner_limb(s, "Wood", ALL3(d3(-i, -d * 0.35, 0.298), d3(i, -d * 0.35, 0.298)), ALL_OF(d2(0.026, 0.056), d2(0.026, 0.056)), 0.6, d3(0., 0., 1.));
    joiner_limb(s, "Wood", ALL3(d3(-i, d * 0.30, 0.228), d3(i, d * 0.30, 0.228)), ALL_OF(d2(0.026, 0.050), d2(0.026, 0.050)), 0.6, d3(0., 0., 1.));
    for (size_t k = 0; k < 6; k++) {
        D3 q = back(0.08 + 0.89 * (double)k / 5., d, h);
        joiner_limb(s, "Wood", ALL3(d3(-i + 0.04, q.c[1] + 0.014, q.c[2]), d3(0., q.c[1] + 0.034, q.c[2]), d3(i - 0.04, q.c[1] + 0.014, q.c[2])), ALL_OF(d2(0.012, 0.030), d2(0.012, 0.030), d2(0.012, 0.030)), 0.6, d3(0., 0., 1.));
    }
    Pad soft = {.r = 0.045, .crown = 0.030, .bulge = 0.012, .folds = 0.004, .deep = 0.02, .sag = 0.016, .pipe = "Cloth"};
    double slope = -7.;
    ON(s, xf_at(d3(0., -0.055, sz - 0.018), d3(slope, 0., 0.))) {
        joiner_pad(s, "Cloth", d3(-i + 0.02, -d * 0.36, -0.062), d3(i - 0.02, d * 0.34, 0.062), soft);
    }
    ON(s, xf_at(d3(0., d * 0.27, 0.62), d3(90. - 19., 0., 0.))) {
        Pad pad1 = soft;
        pad1.sag = 0.006;
        joiner_pad(s, "Cloth", d3(-i + 0.028, -(h - 0.40) * 0.55, -0.052), d3(i - 0.028, (h - 0.40) * 0.62, 0.052), pad1);
    }
}
static void chair_modern(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double sz = 0.44;
    double x = w / 2. - 0.03, y = d / 2. - 0.05;
    for (double sx = -1.; sx < 2.; sx += 2.) {
        joiner_limb(s, "Wood", ALL3(d3(sx * (x + 0.012), -y - 0.02, 0.), d3(sx * x, -y, sz * 0.6), d3(sx * (x - 0.012), -y + 0.012, sz - 0.012)), ALL_OF(d2(0.020, 0.020), d2(0.031, 0.031), d2(0.036, 0.036)), 1., d3(0., 1., 0.));
        // A leg behind that sweeps up into the back.
        joiner_limb(s, "Wood", ALL3(d3(sx * (x - 0.006), y + 0.055, 0.), d3(sx * (x - 0.03), y + 0.012, sz * 0.62), d3(sx * (x - 0.036), y + 0.004, sz), d3(sx * (x - 0.024), y + 0.022, sz + 0.2), d3(sx * (x - 0.012), y + 0.026, h - 0.055)), ALL_OF(d2(0.020, 0.022), d2(0.032, 0.036), d2(0.034, 0.042), d2(0.027, 0.030), d2(0.020, 0.022)), 1., d3(0., 1., 0.));
        joiner_limb(s, "Wood", ALL3(d3(sx * (x - 0.012), -y + 0.02, sz - 0.052), d3(sx * (x - 0.034), y - 0.006, sz - 0.052)), ALL_OF(d2(0.020, 0.044), d2(0.020, 0.044)), 0.5, d3(0., 0., 1.));
    }
    const struct { double f0; double f1; } of2[] = {{-y + 0.012, x - 0.014}, {y - 0.004, x - 0.038}};
    for (size_t i1 = 0; i1 < COUNT(of2); i1++) {
        double yy = of2[i1].f0, xx = of2[i1].f1;
        joiner_limb(s, "Wood", ALL3(d3(-xx, yy, sz - 0.052), d3(xx, yy, sz - 0.052)), ALL_OF(d2(0.020, 0.044), d2(0.020, 0.044)), 0.5, d3(0., 0., 1.));
    }
    // The crest is one bent piece, tall in its middle, that holds the back.
    double z = h - 0.075;
    joiner_limb(s, "Wood", ALL3(d3(-x - 0.022, y - 0.015, z + 0.01), d3(-x * 0.72, y + 0.062, z), d3(0., y + 0.098, z - 0.005), d3(x * 0.72, y + 0.062, z), d3(x + 0.022, y - 0.015, z + 0.01)), ALL_OF(d2(0.026, 0.020), d2(0.030, 0.078), d2(0.022, 0.118), d2(0.030, 0.078), d2(0.026, 0.020)), 0.85, d3(0., 0., 1.));
    D2s o = joiner_rr(s->w.m, 2. * x - 0.03, 2. * y + 0.008, 0.055, shop_seg(s, 8));
    joiner_plate(s, "Wood", o, sz - 0.032, sz - 0.018, 0.004, 0.004);
    joiner_pad(s, "Cloth", d3(-x + 0.012, -y - 0.012, sz - 0.018), d3(x - 0.012, y - 0.004, sz + 0.032), (Pad){.r = 0.024, .crown = 0.016, .bulge = 0.004, .folds = 0.0012, .deep = 0.02, .sag = 0.004, .pipe = "Cloth"});
}
static D3 leg(double sx, double sy, double t, double x, double y, double sz) {
    D3 a = d3(sx * (x - 0.03), sy * (y - 0.035) - 0.015, sz - 0.03), b = d3(sx * (x + 0.035), sy * (y + 0.05) - 0.015, 0.);
    D3 val2;
    for (size_t k3 = 0; k3 < 3; k3++) val2.c[k3] = a.c[k3] + (b.c[k3] - a.c[k3]) * t;
    return val2;
}
static double chair_worn_q(double a, double w2, double t) { return exp(-square((t - a) / w2)); }
static double chair_worn_1(const void *of_, double t) {
    (void)of_;
    return 0.0125 + 0.0075 * chair_worn_q(0.42, 0.20, t) - 0.004 * chair_worn_q(0.16, 0.03, t) + 0.004 * chair_worn_q(0.21, 0.025, t) - 0.004 * chair_worn_q(0.68, 0.025, t) + 0.0045 * chair_worn_q(0.73, 0.03, t) - 0.0035 * t;
}
static double chair_worn_2(const void *of_, double t) { (void)of_; return 0.0075 + 0.0055 * sin(PI64 * t); }
static double chair_worn_3(const void *of_, double t2) { (void)of_; return 0.0075 + 0.0055 * sin(PI64 * t2); }
static D3 foot(double u, double x, double y, double sz) { return d3(u * (x - 0.012), y - 0.012 - 0.03 * u * u, sz - 0.006); }
static D3 head(double u, double x, double y, double h) { return d3(u * (x + 0.012), y + 0.115 - 0.055 * u * u, h - 0.075); }
static double chair_worn_q_(double a2, double w2, double t) { return exp(-square((t - a2) / w2)); }
static double chair_worn_4(const void *of_, double t) {
    (void)of_;
    return 0.0135 + 0.004 * chair_worn_q_(0.45, 0.2, t) - 0.0045 * chair_worn_q_(0.13, 0.03, t) + 0.003 * chair_worn_q_(0.19, 0.03, t);
}
struct chair_worn_5 { double end; };
static double chair_worn_5(const void *of, double t) { const struct chair_worn_5 *o = of; return o->end < 1. ? t > 0.9 ? 0.004 : 0.0072 : 0.0062 + 0.0028 * sin(PI64 * t); }
static void chair_worn(Shop *s, const RRoomPiece *p) {
    // A kitchen chair painted many times over, one stick of its back gone and a leg shorter than the others.
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double sz = 0.45;
    double x = w / 2. - 0.05, y = d / 2. - 0.07;
    Xf lean = xf_at(d3(0., 0., 0.), d3(0.35, -0.45, 0.));
    ON(s, lean) {
        size_t n = 30;
        D2s o = {0};
        for (size_t i1 = 0; i1 < n; i1++) {
            double a = TAU64 * (double)i1 / (double)n;
            double c = cos(a), q = sin(a);
            double e = 3.2;
            double k = pow(pow(fabs(c), e) + pow(fabs(q), e), -1. / e);
            PUSH(s->w.m, o, d2(c * k * (w / 2.) * (1. + 0.05 * -q), q * k * (d / 2. - 0.03) - 0.02));
        }
        joiner_plate(s, "Painted", o, sz - 0.036, sz, 0.012, 0.014);
        for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) {
            D3s l4 = {0};
            for (size_t i5 = 0; i5 <= 22; i5++) PUSH(s->w.m, l4, leg(sx, sy, (double)i5 / 22., x, y, sz));
            joiner_taper(s, "Painted", l4, (Curve){chair_worn_1, NULL}, 14);
        }
        for (double sx = -1.; sx < 2.; sx += 2.) {
            D3 a = leg(sx, -1., 0.60, x, y, sz), b = leg(sx, 1., 0.60, x, y, sz);
            D3s l6 = {0};
            for (size_t i7 = 0; i7 <= 10; i7++) {
                D3 val8;
                for (size_t k9 = 0; k9 < 3; k9++) val8.c[k9] = a.c[k9] + (b.c[k9] - a.c[k9]) * (double)i7 / 10.;
                PUSH(s->w.m, l6, val8);
            }
            joiner_taper(s, "Painted", l6, (Curve){chair_worn_2, NULL}, 12);
        }
        const struct { double f0; double f1; } of11[] = {{-1., 0.52}, {1., 0.66}};
        for (size_t i10 = 0; i10 < COUNT(of11); i10++) {
            double sy = of11[i10].f0, t = of11[i10].f1;
            D3 a = leg(-1., sy, t, x, y, sz), b = leg(1., sy, t, x, y, sz);
            D3s l12 = {0};
            for (size_t i13 = 0; i13 <= 10; i13++) {
                D3 val14;
                for (size_t k15 = 0; k15 < 3; k15++) val14.c[k15] = a.c[k15] + (b.c[k15] - a.c[k15]) * (double)i13 / 10.;
                PUSH(s->w.m, l12, val14);
            }
            joiner_taper(s, "Painted", l12, (Curve){chair_worn_3, NULL}, 12);
        }
        // The back: two posts, a bowed crest and sticks.
        for (double sx = -1.; sx < 2.; sx += 2.) {
            D3 a = foot(sx, x, y, sz), b = head(sx, x, y, h);
            D3s l16 = {0};
            for (size_t i17 = 0; i17 <= 18; i17++) {
                D3 val18;
                for (size_t k19 = 0; k19 < 3; k19++) val18.c[k19] = a.c[k19] + (b.c[k19] - a.c[k19]) * (double)i17 / 18.;
                PUSH(s->w.m, l16, val18);
            }
            joiner_taper(s, "Painted", l16, (Curve){chair_worn_4, NULL}, 14);
        }
        joiner_limb(s, "Painted", ALL3(d3(-x - 0.022, y + 0.055, h - 0.045), d3(-x * 0.5, y + 0.105, h - 0.042), d3(0., y + 0.120, h - 0.040), d3(x * 0.5, y + 0.105, h - 0.042), d3(x + 0.022, y + 0.055, h - 0.045)), ALL_OF(d2(0.018, 0.058), d2(0.020, 0.080), d2(0.020, 0.088), d2(0.020, 0.080), d2(0.018, 0.058)), 0.5, d3(0., 0.16, 1.));
        size_t sticks = 5;
        for (size_t k = 0; k < sticks; k++) {
            double u = -0.68 + 1.36 * (double)k / (double)(sticks - 1);
            D3 a = foot(u, x, y, sz), b = head(u, x, y, h);
            // One is broken off half way.
            double end = k == 3 ? 0.30 : 1.;
            D3s l20 = {0};
            for (size_t i21 = 0; i21 <= 12; i21++) {
                D3 val22;
                for (size_t k23 = 0; k23 < 3; k23++) val22.c[k23] = a.c[k23] + (b.c[k23] - a.c[k23]) * end * (double)i21 / 12.;
                PUSH(s->w.m, l20, val22);
            }
            joiner_taper(s, "Painted", l20, (Curve){chair_worn_5, &(struct chair_worn_5){end}}, 10);
        }
    }
}
static void chair_scifi(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double sz = 0.45;
    // One foot bolted down, a column, a shell that turns on it.
    D2s o = joiner_cut8(s->w.m, w * 0.72, d * 0.72, 0.09);
    joiner_plate(s, "Dark", o, 0., 0.022, 0.005, 0.);
    D2s o2 = joiner_cut8(s->w.m, w * 0.60, d * 0.60, 0.08);
    joiner_plate(s, "Panel", o2, 0.022, 0.036, 0.006, 0.);
    for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) ON(s, xf_move(d3(sx * w * 0.255, sy * d * 0.255, 0.0215))) {
        joiner_turned(s, "Steel", ALL_OF(d2(0.007, -0.012), d2(0.007, 0.), d2(0.013, 0.), d2(0.013, 0.006), d2(0.011, 0.009), d2(0.006, 0.009), d2(0.006, 0.004)), 6);
    }
    joiner_turned(s, "Dark", ALL_OF(d2(0.075, 0.034), d2(0.062, 0.050), d2(0.048, 0.075), d2(0.046, 0.20), d2(0.052, 0.205), d2(0.052, 0.235), d2(0.046, 0.24), d2(0.046, 0.30)), 32);
    joiner_turned(s, "Glow", ALL_OF(d2(0.0525, 0.213), d2(0.0535, 0.215), d2(0.0535, 0.225), d2(0.0525, 0.227)), 32);
    ShopMover m_ = {.name = TEXT("Seat"), .at = d3(0., 0., 0.30), .axis = d3(0., 0., 1.), .slides = false, .most = 360.};
    MOVES(s, m_) {
        joiner_turned(s, "Steel", ALL_OF(d2(0.060, 0.296), d2(0.066, 0.302), d2(0.066, 0.316), d2(0.120, 0.345), d2(0.120, 0.352)), 32);
        // The shell in side view, one line from knee to neck.
        D2s pt = OWN2(s->w.m, d2(-d / 2. + 0.015, sz - 0.075), d2(-d / 2. + 0.05, sz - 0.105), d2(d / 2. - 0.16, sz - 0.110), d2(d / 2. - 0.035, sz - 0.055), d2(d / 2. + 0.018, sz + 0.10), d2(d / 2. + 0.055, h - 0.05), d2(d / 2. + 0.043, h - 0.005), d2(d / 2. + 0.012, h - 0.008), d2(d / 2. - 0.040, sz + 0.12), d2(d / 2. - 0.085, sz + 0.010), d2(d / 2. - 0.17, sz - 0.032), d2(-d / 2. + 0.05, sz - 0.032), d2(-d / 2. + 0.012, sz - 0.045));
        double wide_ = w - 0.10;
        ON(s, xf_at(d3(-wide_ / 2., 0., 0.), d3(90., 0., 90.))) joiner_plate(s, "Panel", pt, 0., wide_, 0.012, 0.012);
        for (double sx = -1.; sx < 2.; sx += 2.) {
            // Bands down its sides, and arms.
            joiner_limb(s, "Dark", ALL3(d3(sx * (wide_ / 2. + 0.003), -d / 2. + 0.06, sz - 0.070), d3(sx * (wide_ / 2. + 0.003), d / 2. - 0.13, sz - 0.072), d3(sx * (wide_ / 2. + 0.003), d / 2. - 0.03, sz + 0.05), d3(sx * (wide_ / 2. + 0.003), d / 2. + 0.030, h - 0.06)), ALL_OF(d2(0.014, 0.034), d2(0.014, 0.036), d2(0.014, 0.036), d2(0.014, 0.026)), 0.4, d3(0., -0.5, 0.9));
            joiner_limb(s, "Dark", ALL3(d3(sx * (wide_ / 2. + 0.012), d / 2. - 0.10, sz - 0.03), d3(sx * (wide_ / 2. + 0.026), d / 2. - 0.13, sz + 0.10), d3(sx * (wide_ / 2. + 0.026), d / 2. - 0.17, sz + 0.182)), ALL_OF(d2(0.022, 0.046), d2(0.022, 0.038), d2(0.024, 0.040)), 0.5, d3(0., 1., 0.));
            joiner_soft_box(s, "Panel", d3(sx * (wide_ / 2. + 0.026) - 0.030, -d / 2. + 0.13, sz + 0.176), d3(sx * (wide_ / 2. + 0.026) + 0.030, d / 2. - 0.09, sz + 0.200), 0.018, 0.008);
            joiner_soft_box(s, "Cloth", d3(sx * (wide_ / 2. + 0.026) - 0.023, -d / 2. + 0.145, sz + 0.199), d3(sx * (wide_ / 2. + 0.026) + 0.023, d / 2. - 0.11, sz + 0.212), 0.014, 0.007);
        }
        Pad c = {.r = 0.018, .crown = 0.009, .bulge = 0.002, .folds = 0.0009, .deep = 0.02, .sag = 0.006};
        joiner_pad(s, "Cloth", d3(-wide_ / 2. + 0.022, -d / 2. + 0.03, sz - 0.036), d3(wide_ / 2. - 0.022, -0.03, sz + 0.016), c);
        joiner_pad(s, "Cloth", d3(-wide_ / 2. + 0.022, -0.02, sz - 0.036), d3(wide_ / 2. - 0.022, d / 2. - 0.125, sz + 0.014), c);
        D2 a = d2(d / 2. - 0.052, sz + 0.085), b = d2(d / 2. + 0.004, h - 0.045);
        double len_ = hypot(b.c[0] - a.c[0], b.c[1] - a.c[1]);
        double tilt = degrees_of(atan2(b.c[0] - a.c[0], b.c[1] - a.c[1]));
        ON(s, xf_at(d3(0., a.c[0], a.c[1]), d3(90. - tilt, 0., 0.))) {
            const struct { double f0; double f1; } of2[] = {{0., 0.34}, {0.36, 0.68}, {0.70, 1.}};
            for (size_t i1 = 0; i1 < COUNT(of2); i1++) {
                double u = of2[i1].f0, v = of2[i1].f1;
                joiner_pad(s, "Cloth", d3(-wide_ / 2. + 0.022, len_ * u, -0.020), d3(wide_ / 2. - 0.022, len_ * v, 0.032), c);
            }
        }
    }
}
void seat_seat(Shop *s, const RRoomPiece *p) {
    if (IS(p->kind, "sofa") && IS(p->style, "medieval")) settle(s, p);
    else if (IS(p->kind, "sofa") && IS(p->style, "modern")) sofa_modern(s, p);
    else if (IS(p->kind, "sofa") && IS(p->style, "worn")) sofa_rolled(s, p);
    else if (IS(p->kind, "sofa")) sofa_scifi(s, p);
    else if (IS(p->kind, "bench") && IS(p->style, "medieval")) joiner_plank(s, p);
    else if (IS(p->kind, "bench") && IS(p->style, "modern")) joiner_modern(s, p);
    else if (IS(p->kind, "bench") && IS(p->style, "worn")) joiner_worn(s, p);
    else if (IS(p->kind, "bench")) joiner_scifi(s, p);
    else if (IS(p->kind, "stool") && IS(p->style, "medieval")) stool_three(s, p);
    else if (IS(p->kind, "stool") && IS(p->style, "scifi")) stool_scifi(s, p);
    else if (IS(p->kind, "stool")) stool_bar(s, p, IS(p->style, "worn"));
    else if (IS(p->kind, "office") && IS(p->style, "medieval")) chair_medieval(s, p, true);
    else if (IS(p->kind, "office")) office(s, p, p->style);
    else if (IS(p->kind, "armchair") && IS(p->style, "medieval")) throne(s, p);
    else if (IS(p->kind, "armchair") && IS(p->style, "modern")) lounge(s, p);
    else if (IS(p->kind, "armchair") && IS(p->style, "worn")) sofa_rolled(s, p);
    else if (IS(p->kind, "armchair")) sofa_scifi(s, p);
    else if (IS(p->style, "medieval")) chair_medieval(s, p, false);
    else if (IS(p->style, "modern")) chair_modern(s, p);
    else if (IS(p->style, "worn")) chair_worn(s, p);
    else chair_scifi(s, p);
}
