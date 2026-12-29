// What a room is built of: walls, floors, ceilings, doors and windows that snap to a grid. Every piece starts at x = 0 and runs to its length; a
// wall's face is at y = 0 and looks to -y, its body lies behind it, so that a room of whole metres inside is walls put end to end. A door or a
// window stands at the same place as the wall it is in. The C of src/world/room/shell.rs, but for the workbench's part of it (flat.c).
#include "room/pieces.h"
/// How thick a wall is.
#define THICK 0.24
/// The skirting of a wall and the rail over it.
static const D2 SKIRT[] = {{{0., 0.}}, {{0.016, 0.}}, {{0.016, 0.095}}, {{0.012, 0.104}}, {{0.012, 0.110}}, {{0.006, 0.118}}, {{0.003, 0.122}}, {{0., 0.123}}};
/// Rows of stones: how high each is. Every wall has the same, so that they meet from piece to piece.
static const double ROWS[] = {0.32, 0.26, 0.30, 0.22, 0.34, 0.27, 0.24, 0.31, 0.25, 0.28, 0.21};
/// What a piece is made of, or which door or window, in a style.
const char *bare_usual(Text what, Text style) {
    static const char *const OF[][4] = {{"timber", "plaster", "brick", "panel"}, {"planks", "planks", "planks", "deck"}, {"beams", "plaster", "plaster", "deck"}, {"plank", "flush", "glazed", "slide"}, {"leaded", "casement", "sash", "slit"}};
    int i = IS(style, "medieval") ? 0 : IS(style, "worn") ? 2 : IS(style, "scifi") ? 3 : 1;
    return OF[IS(what, "wall") ? 0 : IS(what, "floor") ? 1 : IS(what, "ceiling") ? 2 : IS(what, "door") ? 3 : 4][i];
}
/// The hole for a door or a window: how wide it is, and from how high to how high.
D3 bare_hole(Text of) {
    if (IS(of, "leaded")) return d3(1.00, 0.95, 1.95);
    else if (IS(of, "barred")) return d3(0.70, 1.95, 2.55);
    else if (IS(of, "casement")) return d3(1.50, 0.75, 2.25);
    else if (IS(of, "sash")) return d3(1.00, 0.80, 2.30);
    else if (IS(of, "slit")) return d3(1.40, 1.15, 2.00);
    else return d3(1.00, 0., 2.10);
}
/// A wall's face without its hole: left, right, above and below it.
static Rects around(Mem *m, double l, double h, MaybeRect o) {
    Rects v = {0}; const double *r = o.it.c;
    if (!o.is) { PUSH(m, v, rect(0., l, 0., h)); return v; }
    PUSH(m, v, rect(0., r[0], 0., h));
    PUSH(m, v, rect(r[1], l, 0., h));
    PUSH(m, v, rect(r[0], r[1], r[3], h));
    if (r[2] > 0.01) PUSH(m, v, rect(r[0], r[1], 0., r[2]));
    return v;
}
/// `of` cut to a band of heights.
static Rects band(Mem *m, Rects of, double z0, double z1) {
    Rects l1 = {0};
    for (size_t i2 = 0; i2 < of.n; i2++) {
        Rect r = rect(of.p[i2].c[0], of.p[i2].c[1], most(of.p[i2].c[2], z0), least(of.p[i2].c[3], z1));
        if (r.c[3] - r.c[2] > 0.004) PUSH(m, l1, rect(of.p[i2].c[0], of.p[i2].c[1], most(of.p[i2].c[2], z0), least(of.p[i2].c[3], z1)));
    }
    return l1;
}
static double n2(double x, double z, double size, uint32_t seed) { return (double)noise_smooth(v3((float)(x / size), (float)(z / size), 0.37f), seed, (Wrap){0}) - 0.5; }
static void stones(Shop *s, double l, Rects of, double most_, double y, double t, bool inside) {
    Cut c = s->cut; double z = 0.;
    for (size_t i = 0; !(z >= most_ - 0.02); i++) {
        double h = ROWS[i % COUNT(ROWS)], top = most_ - z - h < 0.10 ? most_ : z + h, past = inside && i % 2 == 1 ? 0.17 : 0.; Rects row = band(s->w.m, of, z, top);
        for (size_t j = 0; j < row.n; j++) {
            const double *r = row.p[j].c; double a0 = r[0], b0 = r[1]; bool left = a0 < 1e-6, right = fabs(b0 - l) < 1e-6; double a = a0 + (left ? past : 0.), end = b0 + (right ? past : 0.);
            if (left && past > 0.) joiner_block(s, "Rock", d3(a0, y + 0.03, r[2] + 0.004), d3(a0 + past, y + t, r[3] - 0.004), c);
            while (a < end - 1e-6) {
                double b = a + FROM(s->w.d, 0.26, 0.62) * sqrt(h / 0.28);
                if (end - b < 0.17) b = end;
                double out = FROM(s->w.d, -0.013, 0.013);
                joiner_block(s, "Rock", d3(a + 0.004, y + out, r[2] + 0.004), d3(b - 0.004, y + t, r[3] - 0.004), c);
                a = b;
            }
        }
        z = top;
    }
}
static MaybeRect opening(const RRoomPiece *p) {
    if (IS(p->kind, "solid")) return (MaybeRect){0};
    Text of = joiner_with(p->with, 1, "plank");
    D3 of1 = bare_hole(of);
    double w = of1.c[0], z0 = of1.c[1], z1 = of1.c[2];
    double c = p->size.c[0] / 2.;
    return (MaybeRect){true, rect(c - w / 2., c + w / 2., z0, z1)};
}

static void back(Shop *s, Rects of, double t) { lay_back(s, of, t); }
static void hull_plate(Shop *s, const char *mat, D2 lo, D2 hi, double y) {
    joiner_cut_front(s, mat, lo, hi, y, 0.030, 0.032, 0.0035);
    if (s->w.level == 0) {
        const struct { double f0; double f1; } of9[] = {{lo.c[0] + 0.045, lo.c[1] + 0.026}, {hi.c[0] - 0.045, lo.c[1] + 0.026}, {lo.c[0] + 0.045, hi.c[1] - 0.026}, {hi.c[0] - 0.045, hi.c[1] - 0.026}};
        for (size_t i8 = 0; i8 < COUNT(of9); i8++) {
            double x = of9[i8].f0, z = of9[i8].f1;
            joiner_stud(s, "Steel", d3(x, y, z), d3(0., -1., 0.), 0.0055, 0.0015);
        }
    }
}
static double clear(double x, double e, MaybeRect o) { return o.is && (o.it.c[2] < 0.01 && fabs(x - o.it.c[(size_t)(e > 0.)]) < 0.02) ? x + e * 0.115 : x; }
/// The wall of a ship or a station: ribs, plates that come off, lines of light, what runs along the floor.
static void hull(Shop *s, const RRoomPiece *p, Rects of, MaybeRect o) {
    double l = p->size.c[0], t = p->size.c[1], h = p->size.c[2];
    uint64_t sd = p->seed;
    for (size_t i1 = 0; i1 < of.n; i1++) { Rect r = of.p[i1]; joiner_board(s, "Dark", d3(r.c[0], 0.036, r.c[2]), d3(r.c[1], t - 0.02, r.c[3])); }
    // A rib stands where two pieces meet.
    D2s rib = joiner_cut8(s->w.m, 0.16, 0.13, 0.034);
    ON(s, xf_move(d3(0., 0.010, 0.))) joiner_plate(s, "Panel", rib, 0., h, 0.002, 0.002);
    const double of3[] = {0.16, 1.05, h - 0.30};
    for (size_t i2 = 0; i2 < COUNT(of3); i2++) {
        double z = of3[i2];
        joiner_cut_front(s, "Dark", d2(-0.030, z), d2(0.030, z + 0.10), -0.0575, 0.006, 0.010, 0.001);
    }
    const double of5[] = {0.62, 2.30};
    for (size_t i4 = 0; i4 < COUNT(of5); i4++) {
        double z = of5[i4];
        const double of7[] = {-0.052, 0.052};
        for (size_t i6 = 0; i6 < COUNT(of7); i6++) { double x = of7[i6]; joiner_stud(s, "Steel", d3(x, -0.055, z), d3(0., -1., 0.), 0.006, 0.003); }
    }
    D2s cols = {0};
    if (!o.is) {
        size_t n = many_of(most(round(l), 1.));
        for (size_t k = 0; k < n; k++) {
            double a = l * (double)k / (double)n, b = l * (double)(k + 1) / (double)n;
            PUSH(s->w.m, cols, d2(a + (k == 0 ? 0.088 : 0.006), b - (k + 1 == n ? 0.088 : 0.006)));
        }
    } else if (o.is) {
        const D2 of11[] = {d2(0.088, o.it.c[0] - 0.012), d2(o.it.c[1] + 0.012, l - 0.088)};
        for (size_t i10 = 0; i10 < COUNT(of11); i10++) PUSH(s->w.m, cols, of11[i10]);
    }
    // Its foot leans out; pipes run over it.
    D2s foot = ALL_OF(d2(0., 0.), d2(0.055, 0.), d2(0.055, 0.045), d2(0.030, 0.26), d2(0.012, 0.275), d2(0., 0.275));
    double line = 1.98;
    for (size_t i13 = 0; i13 < cols.n; i13++) {
        size_t k = i13;
        D2 c = cols.p[i13];
        double f0 = clear(c.c[0], 1., o), f1 = clear(c.c[1], -1., o);
        joiner_mould(s, "Dark", f0, f1, 0., foot);
        const double of15[] = {0.075, 0.115};
        for (size_t i14 = 0; i14 < COUNT(of15); i14++) {
            double z = of15[i14];
            joiner_board(s, "Rubber", d3(f0 + 0.02, -0.056, z), d3(f1 - 0.02, -0.02, z + 0.014));
        }
        double w = c.c[1] - c.c[0];
        size_t which = ((size_t)sd + k) % 3;
        if (w < 0.30) {
            hull_plate(s, "Panel", d2(c.c[0], 0.300), d2(c.c[1], line - 0.02), 0.);
            hull_plate(s, "Panel", d2(c.c[0], line + 0.055), d2(c.c[1], h - 0.02), 0.);
            continue;
        }
        if (which == 0) {
            hull_plate(s, "Panel", d2(c.c[0], 0.300), d2(c.c[1], 1.08), 0.);
            hull_plate(s, "Panel", d2(c.c[0], 1.092), d2(c.c[1], line - 0.02), 0.);
        } else if (which == 1) {
            hull_plate(s, "Panel", d2(c.c[0], 0.300), d2(c.c[1], 0.78), 0.);
            // A grille over what breathes behind it.
            double z0 = 0.792, z1 = 1.30;
            joiner_cut_front(s, "Dark", d2(c.c[0], z0), d2(c.c[1], z1), 0.012, 0.02, 0.032, 0.003);
            uint8_t n = 11 >> lower_n(s->w.level, 1);
            for (uint8_t i = 0; i < n; i++) {
                double z = z0 + 0.05 + (z1 - z0 - 0.10) * (double)i / (double)(n - 1);
                ON(s, xf_at(d3((c.c[0] + c.c[1]) / 2., 0.004, z), d3(-32., 0., 0.))) {
                    joiner_board(s, "Steel", d3(-w / 2. + 0.05, -0.016, -0.0022), d3(w / 2. - 0.05, 0.014, 0.0022));
                }
            }
            hull_plate(s, "Panel", d2(c.c[0], 1.312), d2(c.c[1], line - 0.02), 0.);
        } else {
            hull_plate(s, "Panel", d2(c.c[0], 0.300), d2(c.c[1], 1.42), 0.);
            // A hatch with a handle, and a small screen by it.
            joiner_cut_front(s, "Panel", d2(c.c[0] + 0.10, 0.44), d2(c.c[1] - 0.10, 1.02), -0.010, 0.012, 0.05, 0.003);
            joiner_cut_front(s, "Dark", d2(c.c[0] + w / 2. - 0.07, 0.70), d2(c.c[0] + w / 2. + 0.07, 0.76), -0.012, 0.004, 0.008, 0.001);
            joiner_bar(s, "Steel", ALL3(d3(c.c[0] + w / 2. - 0.05, -0.012, 0.73), d3(c.c[0] + w / 2. - 0.05, -0.030, 0.73), d3(c.c[0] + w / 2. + 0.05, -0.030, 0.73), d3(c.c[0] + w / 2. + 0.05, -0.012, 0.73)), 0.005, 10);
            joiner_cut_front(s, "Dark", d2(c.c[0] + 0.12, 1.14), d2(c.c[0] + 0.36, 1.32), -0.012, 0.012, 0.014, 0.002);
            joiner_front(s, "Screen", d2(c.c[0] + 0.132, 1.152), d2(c.c[0] + 0.348, 1.308), -0.0128, 0.002, 0.006, 0.);
            hull_plate(s, "Panel", d2(c.c[0], 1.432), d2(c.c[1], line - 0.02), 0.);
        }
        // A line of light in a groove.
        joiner_board(s, "Dark", d3(c.c[0], 0.004, line - 0.014), d3(c.c[1], 0.036, line + 0.048));
        joiner_board(s, "Glow", d3(c.c[0] + 0.03, -0.001, line + 0.006), d3(c.c[1] - 0.03, 0.010, line + 0.028));
        joiner_shines(s, d3((c.c[0] + c.c[1]) / 2., -0.10, line), 9., false);
        hull_plate(s, "Panel", d2(c.c[0], line + 0.055), d2(c.c[1], h - 0.24), 0.);
        hull_plate(s, "Lacquer", d2(c.c[0], h - 0.228), d2(c.c[1], h - 0.02), -0.014);
    }
    if (o.is) {
        double a = o.it.c[0];
        double b = o.it.c[1];
        Rects all16 = band(s->w.m, of, 0., h);
        for (size_t i17 = 0; i17 < all16.n; i17++) {
            if (fabs(all16.p[i17].c[0] - a) < 1e-6) {
                Rect r = all16.p[i17];
                if (r.c[3] - r.c[2] < 0.06) continue;
                hull_plate(s, "Panel", d2(a, r.c[2] < 0.01 ? 0.300 : r.c[2] + 0.012), d2(b, r.c[3] > h - 0.01 ? h - 0.02 : r.c[3] - 0.012), 0.);
                if (r.c[2] < 0.01) joiner_mould(s, "Dark", a, b, 0., foot);
            }
        }
    }
    back(s, of, t);
}
static void beam(Shop *s, D3 lo, D3 hi, double out, Cut wood) {
    double q = FROM(s->w.d, -0.006, 0.004);
    joiner_block(s, "Wood", d3(lo.c[0], out + q, lo.c[2]), d3(hi.c[0], 0.13, hi.c[2]), wood);
}
struct y { uint32_t sd; };
static double y_at(const void *of, double x, double z) { const struct y *o = of; return 0.016 + n2(x, z, 0.42, 7 + o->sd) * 0.012 + n2(x, z, 0.12, 9 + o->sd) * 0.004; }
static double wall_1(const void *of_, double none0, double none1) { (void)of_; (void)none1; (void)none0; return 0.13; }
static double past(double x, double e, double l) { return x < 1e-6 || fabs(x - l) < 1e-6 ? x + e : x; }
struct wall_2 { double l; double h; MaybeRect o; uint32_t sd; double age; };
static double wall_2(const void *of, double x, double z) {
    const struct wall_2 *o = of;
    double all21 = 9.;
    const double of23[] = {x, o->l - x, o->h - z, z + 0.10};
    for (size_t i22 = 0; i22 < COUNT(of23); i22++) all21 = least(all21, of23[i22]);
    if (o->o.is) { Rect o2 = o->o.it; all21 = least(all21, most(most(most(o2.c[0] - x, x - o2.c[1]), o2.c[2] - z), z - o2.c[3]) - 0.02); }
    double edge = all21;
    double low = within(1. - z / 1.3, 0., 1.) * 0.10;
    double v = n2(x, z, 0.62, 31 + o->sd) * 1.35 + n2(x, z, 0.21, 32 + o->sd) * 0.50 + n2(x, z, 0.07, 33 + o->sd) * 0.20 + low * 1.6;
    return 0.21 - 0.27 * o->age - v + most((0.16 - edge) * 2.5, 0.);
}
static double wall_3(const void *of_, double none0, double none1) { (void)of_; (void)none1; (void)none0; return 0.022; }
struct wall_y { Field gone; uint32_t sd; };
static double wall_y(const void *of, double x, double z) {
    const struct wall_y *o = of;
    double near_ = most(0.05 - o->gone.f(o->gone.of, x, z), 0.) * 0.10;
    return n2(x, z, 0.5, 41 + o->sd) * 0.006 - least(near_, 0.004);
}
static double wall_4(const void *of_, double none0, double none1) { (void)of_; (void)none1; (void)none0; return 0.; }
static double wall_5(const void *of_, double none0, double none1) { (void)of_; (void)none1; (void)none0; return 0.; }
/// Where paper came off a wall: as wide as a length of it, its sides straight, torn across above and below.
struct torn { Rect r; uint32_t sd; };
static double torn_at(const void *of_, double x, double z) {
    const struct torn *o = of_; const double e = 0.05 * n2(x, z, 0.09, 57 + o->sd) + 0.018 * n2(x, z, 0.021, 58 + o->sd);
    return least(least(x - o->r.c[0], o->r.c[1] - x) + 0.15 * e, least(z - o->r.c[2], o->r.c[3] - z) + e);
}
static double wall_bare(const void *of_, double none0, double none1) { (void)of_; (void)none1; (void)none0; return -0.0012; }
/// Old paper has let go of the wall in places: bare plaster, and the length that was there hangs down from where it still holds, its back out.
static void peeled(Shop *s, const RRoomPiece *p, double l, double h, MaybeRect hole) {
    const double wide = 0.53, age = p->age; Rolls d = rolls_new(p->seed, 0x9a9e);
    for (size_t i = 0; (double)i * wide < l - 0.1; i++) {
        const double roll = NEXT(d), drop = FROM(d, 0.35, 1.15), top = FROM(d, 0.05, 0.75), part = FROM(d, 0.35, 1.), lean_ = FROM(d, -0.12, 0.12), out = FROM(d, 0.05, 0.12);
        if (roll > (age - 0.35) * 1.25) continue;
        const double x0 = (double)i * wide, x1 = least(x0 + wide * part, l), z1 = h - top * (h - 1.6), z0 = z1 - drop;
        if (x1 - x0 < 0.12 || (hole.is && x1 > hole.it.c[0] - 0.05 && x0 < hole.it.c[1] + 0.05 && z1 > hole.it.c[2] && z0 - drop < hole.it.c[3])) continue;
        // At an end of the wall it leans in, not past it.
        const double lean = x0 < 0.1 ? fabs(lean_) : x1 > l - 0.1 ? -fabs(lean_) : lean_;
        const struct torn off = {rect(x0 + 0.002, x1 - 0.002, z0 - 0.02, z1), (uint32_t)(p->seed % 1000) + (uint32_t)i};
        joiner_sheet(s, "Bare", rect(x0 + 0.002, x1 - 0.002, z0 - 0.02, z1), 0.03, 0., (Field){wall_bare, NULL}, (Field){torn_at, &off});
        // Out from the wall over a bend, and down as far as it is long, its end curling in.
        const size_t nu = shop_seg(s, 8), nv = shop_seg(s, 26); D3Rows rows = {0};
        for (size_t j = 0; j <= nv; j++) {
            const double t = (double)j / (double)nv, a = least(t * drop / out, PI64 * 0.94), rest = most(t * drop - out * PI64 * 0.94, 0.); D3s row = {0};
            const double y = -0.002 - out * (1. - cos(a)) * 0.5 - 0.10 * rest + 0.35 * rest * rest, z = z0 + out * sin(a) * 0.5 - rest;
            for (size_t k = 0; k <= nu; k++) {
                const double u = (double)k / (double)nu, e = t > 0.8 ? (t - 0.8) * 0.35 * n2(u * 0.5, 0., 0.10, off.sd + 9) : 0.;
                PUSH(s->w.m, row, d3(x0 + (x1 - x0) * u + lean * t * t * drop, least(y - 0.03 * t * (u - 0.5) * (u - 0.5) * 4., -0.003), z + e));
            }
            PUSH(s->w.m, rows, row);
        }
        joiner_sheet_of(s, "Paperback", rows);
    }
}
static void wall_m(Shop *s, D2 lo, D2 hi) { joiner_block(s, "Skirt", d3(lo.c[0], -0.011, lo.c[1]), d3(hi.c[0], 0.002, hi.c[1]), CUT(0.006, 0., 0., 0, 0.)); }
void bare_wall(Shop *s, const RRoomPiece *p) {
    double l = p->size.c[0], t = p->size.c[1], h = p->size.c[2];
    MaybeRect o = opening(p);
    Rects of = around(s->w.m, l, h, o);
    Text made = joiner_with(p->with, 0, "plaster");
    uint32_t sd = (uint32_t)(p->seed % 1000);
    double age = p->age;
    if (IS(made, "timber")) {
        double foot = 0.42;
        Rects all1 = band(s->w.m, of, 0., foot);
        for (size_t i2 = 0; i2 < all1.n; i2++) { Rect r = all1.p[i2]; joiner_board(s, "Mortar", d3(r.c[0], 0.03, r.c[2]), d3(r.c[1], t, r.c[3])); }
        stones(s, l, of, foot, 0.0, 0.15, true);
        Cut wood = CUT(0.007, 0.004, 0., 0, 0.05);
        double out = -0.022;
        Rects all3 = band(s->w.m, of, foot, foot + 0.15);
        for (size_t i4 = 0; i4 < all3.n; i4++) { Rect r = all3.p[i4]; beam(s, d3(r.c[0], 0., r.c[2] + 0.001), d3(r.c[1], 0., r.c[3]), out, wood); }
        beam(s, d3(-0.09, 0., foot + 0.151), d3(0.09, 0., h - 0.20), out, wood);
        Rects all5 = band(s->w.m, of, h - 0.20, h);
        for (size_t i6 = 0; i6 < all5.n; i6++) { Rect r = all5.p[i6]; beam(s, d3(r.c[0], 0., r.c[2] + 0.001), d3(r.c[1], 0., r.c[3]), out, wood); }
        double lo = foot + 0.151, hi = h - 0.20;
        Rects bays = {0};
        if (!o.is) {
            double m_ = l / 2.;
            if (l > 1.5) {
                beam(s, d3(m_ - 0.07, 0., lo), d3(m_ + 0.07, 0., hi), out, wood);
                const Rect of8[] = {rect(0.09, m_ - 0.07, lo, hi), rect(m_ + 0.07, l - 0.09, lo, hi)};
                for (size_t i7 = 0; i7 < COUNT(of8); i7++) PUSH(s->w.m, bays, of8[i7]);
            } else {
                PUSH(s->w.m, bays, rect(0.09, l - 0.09, lo, hi));
            }
        } else if (o.is) {
            beam(s, d3(o.it.c[0] - 0.13, 0., lo), d3(o.it.c[0], 0., hi), out, wood);
            beam(s, d3(o.it.c[1], 0., lo), d3(o.it.c[1] + 0.13, 0., hi), out, wood);
            beam(s, d3(o.it.c[0], 0., o.it.c[3]), d3(o.it.c[1], 0., o.it.c[3] + 0.14), out, wood);
            if (o.it.c[2] > lo) {
                beam(s, d3(o.it.c[0], 0., o.it.c[2] - 0.12), d3(o.it.c[1], 0., o.it.c[2]), out, wood);
                PUSH(s->w.m, bays, rect(o.it.c[0], o.it.c[1], lo, o.it.c[2] - 0.12));
            }
            const Rect of10[] = {rect(0.09, o.it.c[0] - 0.13, lo, hi), rect(o.it.c[1] + 0.13, l - 0.09, lo, hi), rect(o.it.c[0], o.it.c[1], o.it.c[3] + 0.14, hi)};
            for (size_t i9 = 0; i9 < COUNT(of10); i9++) PUSH(s->w.m, bays, of10[i9]);
        }
        double rail = 1.66;
        for (size_t i12 = 0; i12 < bays.n; i12++) {
            size_t i = i12;
            Rect b = bays.p[i12];
            double w = b.c[1] - b.c[0], up = b.c[3] - b.c[2];
            if (up > 1.6 && w > 0.25) {
                beam(s, d3(b.c[0], 0., rail), d3(b.c[1], 0., rail + 0.12), out, wood);
                if (w > 0.5) {
                    // A brace leans to the post.
                    bool flip = (i + (size_t)sd) % 2 == 0;
                    double x0 = flip ? b.c[0] : b.c[1], x1 = flip ? b.c[1] : b.c[0];
                    double lean = (x1 - x0) * 0.86;
                    joiner_limb(s, "Wood", ALL3(d3(x0 + lean, 0.052, b.c[2] - 0.02), d3(x0 + lean * 0.42, 0.052, (b.c[2] + rail) * 0.55), d3(x0 - lean * 0.02, 0.052, rail + 0.02)), ALL_OF(d2(0.13, 0.125), d2(0.13, 0.125), d2(0.13, 0.125)), 0.10, d3(0., 1., 0.));
                }
            }
            struct y y_is = {sd};
            Field y = {y_at, &y_is};
            joiner_sheet(s, "Plaster", rect(b.c[0] - 0.02, b.c[1] + 0.02, b.c[2] - 0.02, b.c[3] + 0.02), 0.10, 0., y, (Field){0});
            // Pegs that hold it together.
            if (s->w.level == 0) {
                const double of14[] = {b.c[0] - 0.045, b.c[1] + 0.045};
                for (size_t i13 = 0; i13 < COUNT(of14); i13++) {
                    double x = of14[i13];
                    const double of16[] = {lo - 0.07, hi + 0.08};
                    for (size_t i15 = 0; i15 < COUNT(of16); i15++) { double z = of16[i15]; joiner_stud(s, "Wood", d3(x, out - 0.003, z), d3(0., -1., 0.), 0.013, 0.006); }
                }
            }
        }
        for (size_t i17 = 0; i17 < of.n; i17++) {
            Rect r = of.p[i17];
            joiner_sheet(s, "Plaster", rect(r.c[0], r.c[1], most(r.c[2], foot), r.c[3]), 0.5, 0., (Field){wall_1, NULL}, (Field){0});
        }
        back(s, of, t);
    } else if (IS(made, "stone")) {
        for (size_t i18 = 0; i18 < of.n; i18++) {
            Rect r = of.p[i18];
            joiner_board(s, "Mortar", d3(past(r.c[0], -0.03, l), 0.026, r.c[2]), d3(past(r.c[1], 0.03, l), t - 0.02, r.c[3]));
        }
        stones(s, l, of, h, 0., 0.10, true);
        // The sides of its hole are stones too, laid through.
        if (o.is) {
            double a = o.it.c[0];
            double b = o.it.c[1];
            double z0 = o.it.c[2];
            double z1 = o.it.c[3];
            Cut c = s->cut;
            double z = z0;
            size_t k = 0;
            while (z < z1 - 0.01) {
                double up = z1 - z < 0.5 ? z1 : z + 0.30;
                double deep = k % 2 == 0 ? 0.30 : 0.18;
                const struct { double f0; double f1; } of20[] = {{a, -1.}, {b, 1.}};
                for (size_t i19 = 0; i19 < COUNT(of20); i19++) {
                    double e = of20[i19].f0, out = of20[i19].f1;
                    double x0 = out < 0. ? e - deep : e, x1 = out < 0. ? e : e + deep;
                    joiner_block(s, "Rock", d3(x0, -0.022, z + 0.004), d3(x1, t, up - 0.004), c);
                }
                z = up;
                k += 1;
            }
            joiner_block(s, "Rock", d3(a - 0.24, -0.028, z1 + 0.003), d3(b + 0.24, t, z1 + 0.30), c);
            if (z0 > 0.1) joiner_block(s, "Rock", d3(a - 0.10, -0.040, z0 - 0.15), d3(b + 0.10, t, z0 - 0.003), c);
        }
        back(s, of, t);
    } else if (IS(made, "brick")) {
        // Bricks where the plaster fell off them.
        Field gone;
        gone = (Field){wall_2, &(struct wall_2){l, h, o, sd, age}};
        double rh = 0.075, bl = 0.25;
        for (size_t i24 = 0; i24 < of.n; i24++) { Rect r = of.p[i24]; joiner_sheet(s, "Mortar", r, 0.5, 0., (Field){wall_3, NULL}, (Field){0}); }
        Cut c = CUT(0.0025, 0.0016, 0., 0, 0.05);
        if (s->w.level < 2) {
            for (size_t i = 0; i < many_of(h / rh); i++) {
                double z = (double)i * rh;
                for (size_t j = 0; j <= many_of(l / bl); j++) {
                    double x = ((double)j - (i % 2 == 1 ? 0.5 : 0.)) * bl;
                    D2s q = ALL_OF(d2(x, z), d2(x + bl, z), d2(x + bl, z + rh), d2(x, z + rh), d2(x + bl / 2., z + rh / 2.));
                    bool all25 = true;
                    for (size_t i26 = 0; i26 < q.n; i26++) { if (!(gone.f(gone.of, q.p[i26].c[0], q.p[i26].c[1]) > 0.10)) all25 = false; }
                    if (all25) continue;
                    Rects all27 = band(s->w.m, of, z + 0.005, z + rh - 0.005);
                    for (size_t i28 = 0; i28 < all27.n; i28++) {
                        Rect r = all27.p[i28];
                        double a = most(x + 0.005, r.c[0]), b = least(x + bl - 0.005, r.c[1]);
                        if (b - a > 0.02) { double y = 0.009 + FROM(s->w.d, -0.003, 0.003); joiner_block(s, "Brick", d3(a, y, r.c[2]), d3(b, 0.05, r.c[3]), c); }
                    }
                }
            }
        }
        struct wall_y y_is = {gone, sd};
        Field y = {wall_y, &y_is};
        for (size_t i29 = 0; i29 < of.n; i29++) { Rect r = of.p[i29]; joiner_sheet(s, "Plaster", r, 0.05, 0.020, y, gone); }
        Rects all30 = band(s->w.m, of, 0., 0.02);
        for (size_t i31 = 0; i31 < all30.n; i31++) {
            Rect r = all30.p[i31];
            D2s l32 = {0};
            D2s all33 = (D2s){(void *)SKIRT, COUNT(SKIRT), 0};
            for (size_t i34 = 0; i34 < all33.n; i34++) {
                PUSH(s->w.m, l32, d2(all33.p[i34].c[0] * 1.2 + (all33.p[i34].c[0] > 0. ? 0.002 : 0.), all33.p[i34].c[1] * 1.35));
            }
            joiner_mould(s, "Skirt", r.c[0], r.c[1], 0., l32);
        }
        back(s, of, t);
    } else if (IS(made, "tile")) {
        double top = 2.10;
        Rects all35 = band(s->w.m, of, 0., top);
        for (size_t i36 = 0; i36 < all35.n; i36++) { Rect r = all35.p[i36]; joiner_board(s, "Tile", d3(r.c[0], -0.008, r.c[2]), d3(r.c[1], 0.05, r.c[3])); }
        Rects all37 = band(s->w.m, of, top, h);
        for (size_t i38 = 0; i38 < all37.n; i38++) { Rect r = all37.p[i38]; joiner_sheet(s, "Plaster", r, 1., 0., (Field){wall_4, NULL}, (Field){0}); }
        Rects all39 = band(s->w.m, of, top - 0.01, top + 0.01);
        for (size_t i40 = 0; i40 < all39.n; i40++) {
            Rect r = all39.p[i40];
            joiner_mould(s, "Trimtile", r.c[0], r.c[1], top - 0.012, ALL_OF(d2(0.004, 0.), d2(0.016, 0.004), d2(0.020, 0.014), d2(0.018, 0.026), d2(0.010, 0.034), d2(0., 0.036)));
        }
        Rects all41 = band(s->w.m, of, 0., 0.02);
        for (size_t i42 = 0; i42 < all41.n; i42++) {
            Rect r = all41.p[i42];
            joiner_mould(s, "Trimtile", r.c[0], r.c[1], 0., ALL_OF(d2(0., 0.), d2(0.020, 0.), d2(0.018, 0.10), d2(0.010, 0.112), d2(0., 0.114)));
        }
        back(s, of, t);
    } else if (IS(made, "panel")) {
        hull(s, p, of, o);
    } else {
        for (size_t i43 = 0; i43 < of.n; i43++) {
            Rect r = of.p[i43];
            joiner_sheet(s, IS(made, "papered") ? "Wallpaper" : "Plaster", r, s->w.level == 0 ? 0.5 : 2., 0., (Field){wall_5, NULL}, (Field){0});
        }
        if (IS(made, "papered")) peeled(s, p, l, h, o);
        Rects all44 = band(s->w.m, of, 0., 0.02);
        for (size_t i45 = 0; i45 < all44.n; i45++) {
            Rect r = all44.p[i45];
            joiner_mould(s, "Skirt", r.c[0], r.c[1], 0., (D2s){(void *)SKIRT, COUNT(SKIRT), 0});
        }
        if (IS(made, "panelled")) {
            // Frames of moulding, and a rail to lean on.
            Rects all46 = band(s->w.m, of, 0.90, 0.92);
            for (size_t i47 = 0; i47 < all46.n; i47++) {
                Rect r = all46.p[i47];
                joiner_mould(s, "Skirt", r.c[0], r.c[1], 0.90, ALL_OF(d2(0., 0.), d2(0.010, 0.002), d2(0.012, 0.012), d2(0.024, 0.020), d2(0.026, 0.032), d2(0.018, 0.042), d2(0.006, 0.048), d2(0., 0.050)));
            }
            Rects fields = {0};
            for (size_t i48 = 0; i48 < of.n; i48++) {
                if (of.p[i48].c[1] - of.p[i48].c[0] > 0.3) {
                    Rect r = of.p[i48];
                    double n = most(round((r.c[1] - r.c[0]) / 0.95), 1.);
                    double w = (r.c[1] - r.c[0]) / n;
                    for (size_t k = 0; k < many_of(n); k++) {
                        double a = r.c[0] + w * (double)k + 0.08, b = r.c[0] + w * (double)(k + 1) - 0.08;
                        const struct { double f0; double f1; } of50[] = {{0.20, 0.82}, {1.04, h - 0.22}};
                        for (size_t i49 = 0; i49 < COUNT(of50); i49++) {
                            double z0 = of50[i49].f0, z1 = of50[i49].f1;
                            double z02 = most(z0, r.c[2] + (r.c[2] > 0.1 ? 0.10 : 0.)), z12 = least(z1, r.c[3] - 0.08);
                            if (z12 - z02 > 0.18) PUSH(s->w.m, fields, rect(a, b, z02, z12));
                        }
                    }
                }
            }
            double w = 0.026;
            for (size_t i51 = 0; i51 < fields.n; i51++) {
                Rect f = fields.p[i51];
                wall_m(s, d2(f.c[0], f.c[2]), d2(f.c[1], f.c[2] + w));
                wall_m(s, d2(f.c[0], f.c[3] - w), d2(f.c[1], f.c[3]));
                wall_m(s, d2(f.c[0], f.c[2] + w), d2(f.c[0] + w, f.c[3] - w));
                wall_m(s, d2(f.c[1] - w, f.c[2] + w), d2(f.c[1], f.c[3] - w));
            }
        }
        back(s, of, t);
    }
}
static double s_j(double x, double y) { return (double)noise_unit(noise_hash((int32_t)(x * 977.), (int32_t)(y * 991.), 5, 3)) - 0.5; }
struct floor_1 { uint32_t sd; };
static double floor_1(const void *of, double x, double y) { const struct floor_1 *o = of; return n2(x, y, 0.7, 3 + o->sd) * 0.003; }
static double past_of(size_t i, double w) { const double of5[] = {0., 0.62, 0.30, 0.86}; return of5[i % 4] * (w > 1.2 ? 1. : 0.3); }
/// A floor from (0, 0) to its size, walked on at z = 0.
void bare_floor(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], t = p->size.c[2];
    uint32_t sd = (uint32_t)(p->seed % 1000);
    Text made = joiner_with(p->with, 0, "planks");
    Cut c = s->cut;
    if (IS(made, "flagstone")) {
        joiner_board(s, "Mortar", d3(-0.06, -0.06, -t), d3(w + 0.06, d + 0.06, -0.012 - 0.0004 * (double)(sd % 5)));
        size_t n = many_of(most(round(d / 0.42), 1.));
        for (size_t i = 0; i < n; i++) {
            double a = d * (double)i / (double)n, b = d * (double)(i + 1) / (double)n;
            double past = i % 2 == 1 ? 0.22 : 0.;
            if (past > 0.) joiner_block(s, "Flag", d3(0.005, a + 0.005, -0.05), d3(past - 0.005, b - 0.005, -0.006), c);
            double x = past;
            while (x < w + past - 1e-6) {
                double e = x + FROM(s->w.d, 0.38, 0.78);
                if (w + past - e < 0.26) e = w + past;
                double up = FROM(s->w.d, -0.004, 0.003);
                // Now and then two small ones where another has one.
                if (NEXT(s->w.d) < 0.22) {
                    double m_ = (a + b) / 2. + FROM(s->w.d, -0.04, 0.04);
                    joiner_block(s, "Flag", d3(x + 0.005, a + 0.005, -0.05), d3(e - 0.005, m_ - 0.005, up), c);
                    joiner_block(s, "Flag", d3(x + 0.005, m_ + 0.005, -0.05), d3(e - 0.005, b - 0.005, up - 0.002), c);
                } else {
                    joiner_block(s, "Flag", d3(x + 0.005, a + 0.005, -0.05), d3(e - 0.005, b - 0.005, up), c);
                }
                x = e;
            }
        }
    } else if (IS(made, "tile")) {
        joiner_board(s, "Tile", d3(0., 0., -t), d3(w, d, 0.));
    } else if (IS(made, "concrete")) {
        joiner_sheet_flat(s, "Concrete", w, d, 0.25, (Field){floor_1, &(struct floor_1){sd}});
    } else if (IS(made, "deck")) {
        joiner_board(s, "Dark", d3(-0.05, -0.05, -t), d3(w + 0.05, d + 0.05, -0.030 - 0.0004 * (double)(sd % 5)));
        // Plates a metre square, one in some of them a grille.
        for (size_t i = 0; i < many_of(round(w)); i++) for (size_t j = 0; j < many_of(round(d)); j++) {
            double x = (double)i, y = (double)j;
            D2s o = joiner_cut8(s->w.m, 0.988, 0.988, 0.045);
            bool grille = (i + j * 2 + (size_t)p->seed) % 4 == 0;
            if (grille) {
                const struct { D2 f0; D2 f1; } of2[] = {{d2(0.006, 0.006), d2(0.994, 0.09)}, {d2(0.006, 0.91), d2(0.994, 0.994)}, {d2(0.006, 0.09), d2(0.09, 0.91)}, {d2(0.91, 0.09), d2(0.994, 0.91)}};
                for (size_t i1 = 0; i1 < COUNT(of2); i1++) {
                    D2 a = of2[i1].f0, b = of2[i1].f1;
                    joiner_board(s, "Panelfloor", d3(x + a.c[0], y + a.c[1], -0.03), d3(x + b.c[0], y + b.c[1], 0.));
                }
                uint8_t n = 24 >> lower_n(s->w.level, 2);
                for (uint8_t q = 0; q < n; q++) {
                    double u = 0.09 + 0.82 * ((double)q + 0.5) / (double)n;
                    joiner_board(s, "Steel", d3(x + u - 0.0035, y + 0.09, -0.026), d3(x + u + 0.0035, y + 0.91, -0.002));
                }
                if (s->w.level == 0) {
                    for (size_t q = 1; q < 5; q++) {
                        double v = 0.09 + 0.82 * (double)q / 5.;
                        joiner_board(s, "Steel", d3(x + 0.09, y + v - 0.004, -0.024), d3(x + 0.91, y + v + 0.004, -0.008));
                    }
                }
            } else {
                ON(s, xf_move(d3(x + 0.5, y + 0.5, 0.))) joiner_plate(s, "Panelfloor", o, -0.028, 0., 0.003, 0.);
                // Small raised bars, so that nobody slips.
                if (s->w.level == 0) {
                    for (size_t a = 0; a < 7; a++) for (size_t b = 0; b < 7; b++) {
                        double u = x + 0.14 + 0.12 * (double)a, v = y + 0.14 + 0.12 * (double)b;
                        bool turn_ = (a + b) % 2 == 0;
                        double hx = turn_ ? 0.022 : 0.004, hy = turn_ ? 0.004 : 0.022;
                        joiner_block(s, "Panelfloor", d3(u - hx, v - hy, -0.002), d3(u + hx, v + hy, 0.0022), CUT(0.0016, 0., 0., 0, 0.));
                    }
                }
                const struct { double f0; double f1; } of4[] = {{0.055, 0.055}, {0.945, 0.055}, {0.055, 0.945}, {0.945, 0.945}};
                for (size_t i3 = 0; i3 < COUNT(of4); i3++) {
                    double a = of4[i3].f0, b = of4[i3].f1;
                    ON(s, xf_move(d3(x + a, y + b, -0.001))) {
                        joiner_turned(s, "Steel", ALL_OF(d2(0.012, 0.), d2(0.011, 0.0022), d2(0.004, 0.0024), d2(0.0035, 0.0008), d2(0., 0.0008)), 12);
                    }
                }
            }
        }
    } else {
        // Boards run along x; every second one reaches into the next piece.
        bool new = IS(p->style, "modern");
        double wide_ = new ? 0.16 : IS(p->style, "medieval") ? 0.22 : 0.14;
        size_t n = many_of(most(round(d / wide_), 1.));
        joiner_board(s, "Dark", d3(-0.05, -0.05, -t), d3(w + 0.05, d + 0.05, -0.030 - 0.0004 * (double)(sd % 5)));
        for (size_t i = 0; i < n; i++) {
            double a = d * (double)i / (double)n, b = d * (double)(i + 1) / (double)n;
            double gap = new ? 0.0006 : 0.0020 + 0.0012 * p->age;
            double past = past_of(i, w);
            Cut bv = CUT(new ? 0.0012 : 0.0032, new ? 0. : 0.0012, 0., 0, 0.);
            if (past > 0.) joiner_block(s, "Floor", d3(0., a + gap, -0.028), d3(past - 0.001, b - gap, -0.0015), bv);
            double up = new ? 0. : FROM(s->w.d, -0.0025, 0.0010) * (0.5 + p->age);
            joiner_block(s, "Floor", d3(past + 0.0006, a + gap, -0.028), d3(w + past - 0.0006, b - gap, up), bv);
            if (!new && s->w.level == 0) {
                const double of7[] = {past + 0.035, past + w / 2., past + w - 0.035};
                for (size_t i6 = 0; i6 < COUNT(of7); i6++) {
                    double x = of7[i6];
                    const double of9[] = {a + (b - a) * 0.22, a + (b - a) * 0.78};
                    for (size_t i8 = 0; i8 < COUNT(of9); i8++) {
                        double q = of9[i8];
                        ON(s, xf_move(d3(x + s_j(x, q) * 0.006, q, up - 0.0012))) joiner_turned(s, "Iron", ALL_OF(d2(0.0052, 0.), d2(0.0048, 0.0016), d2(0., 0.0020)), 7);
                    }
                }
            }
        }
    }
}
struct on { double w; double d; double age; uint32_t sd; };
static double on_at(const void *of, double x, double y) {
    const struct on *o = of;
    double e = least(least(least(x, o->w - x), y), o->d - y);
    return 0.50 - 0.22 * o->age - (n2(x, y, 0.55, 51 + o->sd) + n2(x, y, 0.16, 52 + o->sd) * 0.45 + n2(x, y, 0.06, 53 + o->sd) * 0.2) + most((0.14 - e) * 3., 0.);
}
static double ceiling_1(const void *of_, double x, double y) { (void)of_; return n2(x, y, 0.4, 54) * -0.008; }
static double ceiling_2(const void *of_, double none0, double none1) { (void)of_; (void)none1; (void)none0; return 0.; }
/// A ceiling over (0, 0) to its size, its underside at z = 0, beams hanging under that.
void bare_ceiling(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], t = p->size.c[2];
    uint32_t sd = (uint32_t)(p->seed % 1000);
    Text made = joiner_with(p->with, 0, "plaster");
    if (IS(made, "beams")) {
        size_t n = many_of(round(d / 0.24));
        for (size_t i = 0; i < n; i++) {
            double a = d * (double)i / (double)n, b = d * (double)(i + 1) / (double)n;
            double q = FROM(s->w.d, 0., 0.004);
            joiner_board(s, "Wood", d3(0.0005, a + 0.0025, q), d3(w - 0.0005, b - 0.0025, 0.03));
        }
        Cut c = CUT(0.009, 0.006, 0., 0, 0.05);
        size_t m_ = many_of(most(round(w / 0.66), 1.));
        for (size_t i = 0; i < m_; i++) {
            double x = w * ((double)i + 0.5) / (double)m_;
            double wide_ = FROM(s->w.d, 0.062, 0.072);
            joiner_block(s, "Wood", d3(x - wide_, 0., -0.17), d3(x + wide_, d, 0.004), c);
        }
        // What the joists lie on, held together with iron where one ends.
        joiner_block(s, "Wood", d3(0.002, -0.11, -0.37), d3(w - 0.002, 0.11, -0.165), cut_bevel(c, 0.012));
        joiner_block(s, "Iron", d3(-0.045, -0.118, -0.378), d3(0.045, 0.118, -0.160), CUT(0.002, 0., 0., 0, 0.));
        const double of2[] = {-0.31, -0.22};
        for (size_t i1 = 0; i1 < COUNT(of2); i1++) {
            double z = of2[i1];
            const double of4[] = {-0.024, 0.024};
            for (size_t i3 = 0; i3 < COUNT(of4); i3++) {
                double x = of4[i3];
                joiner_stud(s, "Iron", d3(x, 0.118, z), d3(0., 1., 0.), 0.009, 0.006);
                joiner_stud(s, "Iron", d3(x, -0.118, z), d3(0., -1., 0.), 0.009, 0.006);
            }
        }
        joiner_board(s, "Dark", d3(-0.2, -0.2, 0.03), d3(w + 0.2, d + 0.2, t));
    } else if (IS(made, "stone")) {
        // It lies on the walls, so that no light comes in over them.
        joiner_board(s, "Mortar", d3(-0.2, -0.2, 0.024 + 0.0004 * (double)(sd % 5)), d3(w + 0.2, d + 0.2, t));
        Cut c = s->cut;
        size_t n = many_of(most(round(d / 0.5), 1.));
        for (size_t i = 0; i < n; i++) {
            double a = d * (double)i / (double)n, b = d * (double)(i + 1) / (double)n;
            double x = 0.;
            while (x < w - 1e-6) {
                double e = x + FROM(s->w.d, 0.6, 1.1);
                if (w - e < 0.35) e = w;
                double q = FROM(s->w.d, -0.01, 0.012);
                joiner_block(s, "Rock", d3(x + 0.004, a + 0.004, q), d3(e - 0.004, b - 0.004, 0.06), c);
                x = e;
            }
        }
    } else if (IS(made, "tile")) {
        // Panels hung in a grid of metal, one of them a lamp.
        joiner_board(s, "Dark", d3(-0.2, -0.2, 0.030), d3(w + 0.2, d + 0.2, most(t, 0.12)));
        size_t nx = many_of(round(w / 0.5)), ny = many_of(round(d / 0.5));
        double ux = w / (double)nx, uy = d / (double)ny;
        for (size_t i = 0; i < nx; i++) joiner_board(s, "Skirt", d3((double)i * ux - 0.012, 0., -0.004), d3((double)i * ux + 0.012, d, 0.004));
        for (size_t j = 0; j < ny; j++) joiner_board(s, "Skirt", d3(0., (double)j * uy - 0.012, -0.0035), d3(w, (double)j * uy + 0.012, 0.004));
        for (size_t i = 0; i < nx; i++) for (size_t j = 0; j < ny; j++) {
            double x = (double)i * ux, y = (double)j * uy;
            bool gone = IS(p->style, "worn") && NEXT(s->w.d) < 0.10 * p->age;
            if (gone) continue;
            D3 tip;
            if (IS(p->style, "worn") && NEXT(s->w.d) < 0.12) {
                double drawn5 = FROM(s->w.d, -3., 3.);
                double drawn6 = FROM(s->w.d, -3., 3.);
                tip = d3(drawn5, drawn6, 0.);
            } else {
                tip = d3(0., 0., 0.);
            }
            ON(s, xf_at(d3(x + ux / 2., y + uy / 2., 0.010), tip)) {
                joiner_board(s, "Ceil", d3(-ux / 2. + 0.006, -uy / 2. + 0.006, 0.), d3(ux / 2. - 0.006, uy / 2. - 0.006, 0.016));
            }
        }
    } else if (IS(made, "deck")) {
        joiner_board(s, "Dark", d3(-0.2, -0.2, 0.05), d3(w + 0.2, d + 0.2, t));
        D2s o = joiner_cut8(s->w.m, w - 0.016, d / 2. - 0.17, 0.05);
        const struct { double f0; size_t f1; } of8[] = {{d * 0.25 - 0.045, 0}, {d * 0.75 + 0.045, 1}};
        for (size_t i7 = 0; i7 < COUNT(of8); i7++) {
            double y = of8[i7].f0;
            ON(s, xf_move(d3(w / 2., y, 0.))) joiner_plate(s, "Panel", o, 0., 0.045, 0.0, 0.004);
        }
        // A trough of light down its middle, pipes beside it.
        joiner_board(s, "Panel", d3(0.004, d / 2. - 0.125, -0.030), d3(w - 0.004, d / 2. - 0.085, 0.045));
        joiner_board(s, "Panel", d3(0.004, d / 2. + 0.085, -0.030), d3(w - 0.004, d / 2. + 0.125, 0.045));
        joiner_board(s, "Dark", d3(0., d / 2. - 0.085, 0.020), d3(w, d / 2. + 0.085, 0.045));
        size_t m_ = many_of(most(round(w), 1.));
        for (size_t i = 0; i < m_; i++) {
            double a = w * (double)i / (double)m_ + 0.10, b = w * (double)(i + 1) / (double)m_ - 0.10;
            ON(s, xf_move(d3((a + b) / 2., d / 2., 0.))) {
                D2s o2 = joiner_rr(s->w.m, b - a, 0.075, 0.037, 6);
                joiner_plate(s, "Glow", o2, -0.004, 0.018, 0., 0.008);
            }
            joiner_shines(s, d3((a + b) / 2., d / 2., -0.09), 42., false);
        }
        const double of10[] = {0.10, 0.155};
        for (size_t i9 = 0; i9 < COUNT(of10); i9++) {
            double y = of10[i9];
            double r = 0.018;
            joiner_bar(s, "Steel", ALL3(d3(0., y, -0.024), d3(w / 2., y, -0.024), d3(w, y, -0.024)), r, 12);
            for (size_t i = 0; i < 2; i++) {
                double x = w * ((double)i + 0.5) / 2.;
                joiner_board(s, "Dark", d3(x - 0.012, y - 0.026, -0.030), d3(x + 0.012, y + 0.026, 0.004));
            }
        }
    } else {
        joiner_board(s, "Dark", d3(-0.2, -0.2, 0.030), d3(w + 0.2, d + 0.2, most(t, 0.12)));
        if (IS(p->style, "worn")) {
            double age = p->age;
            struct on on_is = {w, d, age, sd};
            Field on = {on_at, &on_is};
            joiner_sheet_under(s, "Plaster", w, d, 0.05, (Field){ceiling_1, NULL}, 0.016, on);
            // The laths it held to.
            size_t n = many_of(d / 0.04);
            if (s->w.level == 0) {
                for (size_t i = 0; i < n; i++) {
                    double y = (double)i * 0.04;
                    bool any11 = false;
                    for (size_t i12 = 0; i12 < 12; i12++) { if (on.f(on.of, w * ((double)i12 + 0.5) / 12., y + 0.02) < 0.06) any11 = true; }
                    bool near_ = any11;
                    if (near_) { double q = FROM(s->w.d, 0., 0.003); joiner_board(s, "Trim", d3(0., y + 0.005, 0.017 + q), d3(w, y + 0.035, 0.024 + q)); }
                }
            }
        } else {
            joiner_sheet_under(s, "Plaster", w, d, 1., (Field){ceiling_2, NULL}, 0., (Field){0});
        }
    }
}
static D2 door_far(double z, double sx, double a, double c, double b) { return sx < 0. ? d2(a + 0.02, c - z) : d2(c + z, b - 0.02); }
/// A door in its frame, for a hole a metre wide and 2.1 m high in the middle of its piece.
void bare_door(Shop *s, const RRoomPiece *p) {
    Text made = joiner_with(p->with, 0, "plank");
    double c = p->size.c[0] / 2.;
    D3 of1 = bare_hole(made);
    double w = of1.c[0], h = of1.c[2];
    double x0 = c - w / 2., x1 = c + w / 2.;
    double t = THICK;
    if (IS(made, "plank") || IS(made, "bars")) {
        bool bars = IS(made, "bars");
        double f = 0.07;
        const char *stuff = bars ? "Iron" : "Wood";
        Cut big = bars ? CUT(0.002, 0., 0., 0, 0.) : CUT(0.006, 0.003, 0., 0, 0.);
        double f2 = bars ? 0.035 : f;
        double y0_ = bars ? 0.02 : -0.035, y1_ = bars ? 0.06 : t * 0.75;
        joiner_block(s, stuff, d3(x0, y0_, 0.), d3(x0 + f2, y1_, h - f2), big);
        joiner_block(s, stuff, d3(x1 - f2, y0_, 0.), d3(x1, y1_, h - f2), big);
        joiner_block(s, stuff, d3(x0, y0_, h - f2), d3(x1, y1_, h), big);
        if (!bars) joiner_block(s, "Rock", d3(x0, -0.02, -0.02), d3(x1, t, 0.012), CUT(0.008, 0.004, 0., 0, 0.));
        double a = x0 + f2 + 0.004, b = x1 - f2 - 0.004, z0 = 0.018, z1 = h - f2 - 0.005;
        double y = bars ? 0.024 : -0.012;
        ShopMover m_ = {.name = TEXT("Door"), .at = d3(a, y, 0.), .axis = d3(0., 0., -1.), .slides = false, .most = 100.};
        MOVES(s, m_) {
            if (bars) {
                joiner_framed(s, "Iron", d2(a, z0), d2(b, z1), y, 0.030, 0.045);
                size_t n = 7;
                for (size_t k = 0; k < n; k++) {
                    double x = a + 0.045 + (b - a - 0.09) * ((double)k + 0.5) / (double)n;
                    joiner_bar(s, "Iron", ALL3(d3(x, y + 0.015, z0 + 0.03), d3(x, y + 0.015, z1 - 0.03)), 0.011, 12);
                }
                const double of3[] = {z0 + (z1 - z0) * 0.34, z0 + (z1 - z0) * 0.68};
                for (size_t i2 = 0; i2 < COUNT(of3); i2++) {
                    double z = of3[i2];
                    joiner_board(s, "Iron", d3(a + 0.02, y + 0.001, z - 0.022), d3(b - 0.02, y + 0.029, z + 0.022));
                    for (size_t k = 0; k < n; k++) {
                        double x = a + 0.045 + (b - a - 0.09) * ((double)k + 0.5) / (double)n;
                        joiner_stud(s, "Iron", d3(x, y + 0.001, z), d3(0., -1., 0.), 0.008, 0.004);
                    }
                }
                // Its lock.
                joiner_soft_box(s, "Iron", d3(b - 0.17, y - 0.022, 0.92), d3(b - 0.005, y + 0.05, 1.10), 0.004, 0.003);
                joiner_front(s, "Steel", d2(b - 0.115, 0.965), d2(b - 0.065, 1.055), y - 0.022, 0.003, 0.010, 0.001);
                ON(s, xf_at(d3(b - 0.09, y - 0.0252, 1.022), d3(90., 0., 0.))) joiner_plate(s, "Dark", joiner_disc(s->w.m, 0.008, 14), 0., 0.0006, 0., 0.);
                joiner_board(s, "Dark", d3(b - 0.0935, y - 0.0258, 0.992), d3(b - 0.0865, y - 0.024, 1.018));
            } else {
                joiner_boards(s, "Wood", d3(a, y, z0), d3(b, y + 0.042, z1), 0, 5, 0.0035, 0.006);
                const double of5[] = {0.32, 1.02, 1.74};
                for (size_t i4 = 0; i4 < COUNT(of5); i4++) {
                    double z = of5[i4];
                    joiner_board(s, "Wood", d3(a + 0.03, y + 0.042, z - 0.07), d3(b - 0.03, y + 0.072, z + 0.07));
                }
                double wide_ = b - a;
                const double of7[] = {0.32, 1.74};
                for (size_t i6 = 0; i6 < COUNT(of7); i6++) {
                    double z = of7[i6];
                    // Long straps that end in a leaf.
                    double l = wide_ * 0.86;
                    D2s half = ALL_OF(d2(0., 0.026), d2(0.62, 0.017), d2(0.80, 0.013), d2(0.83, 0.030), d2(0.90, 0.036), d2(0.95, 0.024), d2(1., 0.0015));
                    D2s o = {0};
                    for (size_t i8 = 0; i8 < half.n; i8++) PUSH(s->w.m, o, d2(a - 0.012 + l * half.p[i8].c[0], -half.p[i8].c[1]));
                    for (size_t i9 = half.n; i9-- > 0; ) PUSH(s->w.m, o, d2(a - 0.012 + l * half.p[i9].c[0], half.p[i9].c[1]));
                    ON(s, xf_at(d3(0., y, z), d3(90., 0., 0.))) joiner_plate(s, "Iron", o, 0., 0.006, 0.0015, 0.);
                    const double of11[] = {0.07, 0.24, 0.42, 0.60, 0.76, 0.90};
                    for (size_t i10 = 0; i10 < COUNT(of11); i10++) {
                        double u = of11[i10];
                        joiner_stud(s, "Iron", d3(a - 0.012 + l * u, y - 0.006, z), d3(0., -1., 0.), 0.010, 0.007);
                    }
                    ON(s, xf_move(d3(a - 0.008, y - 0.006, z - 0.04))) {
                        joiner_turned(s, "Iron", ALL_OF(d2(0.012, 0.), d2(0.0135, 0.004), d2(0.0135, 0.076), d2(0.012, 0.080)), 14);
                    }
                }
                // Rows of nails into the ledge between.
                if (s->w.level == 0) {
                    for (size_t k = 0; k < 10; k++) {
                        double x = a + wide_ * ((double)k + 0.5) / 10.;
                        const double of13[] = {1.00, 1.04};
                        for (size_t i12 = 0; i12 < COUNT(of13); i12++) { double z = of13[i12]; joiner_stud(s, "Iron", d3(x, y, z), d3(0., -1., 0.), 0.0065, 0.004); }
                    }
                }
                double gx = b - 0.10;
                ON(s, xf_at(d3(gx, y, 1.16), d3(90., 0., 0.))) {
                    joiner_turned(s, "Iron", ALL_OF(d2(0.038, 0.), d2(0.036, 0.004), d2(0.020, 0.006), d2(0.012, 0.018), d2(0., 0.022)), 22);
                }
                D3s ring = {0};
                for (size_t i14 = 0; i14 < 18; i14++) {
                    double q = TAU64 * (double)i14 / 18.;
                    PUSH(s->w.m, ring, d3(gx + 0.048 * sin(q), y - 0.020 - 0.004 * cos(q), 1.112 + 0.050 * cos(q)));
                }
                joiner_hoop(s, "Iron", ring, 0.0062, 10);
                joiner_front(s, "Iron", d2(gx - 0.034, 0.80), d2(gx + 0.034, 0.96), y, 0.004, 0.014, 0.001);
                ON(s, xf_at(d3(gx, y - 0.0042, 0.895), d3(90., 0., 0.))) joiner_plate(s, "Dark", joiner_disc(s->w.m, 0.007, 14), 0., 0.0006, 0., 0.);
                joiner_board(s, "Dark", d3(gx - 0.003, y - 0.0048, 0.865), d3(gx + 0.003, y - 0.003, 0.892));
            }
        }
    } else if (IS(made, "slide")) {
        double f = 0.075;
        // A heavy frame with a line of light in it.
        const struct { double f0; double f1; } of16[] = {{-1., x0}, {1., x1}};
        for (size_t i15 = 0; i15 < COUNT(of16); i15++) {
            double sx = of16[i15].f0, e = of16[i15].f1;
            double a = sx < 0. ? e - 0.09 : e - f, b = sx < 0. ? e + f : e + 0.09;
            D2s o = joiner_cut8(s->w.m, b - a, t + 0.05, 0.030);
            ON(s, xf_move(d3((a + b) / 2., t / 2. - 0.025, 0.))) joiner_plate(s, "Lacquer", o, 0., h + 0.085, 0.003, 0.003);
            double g = (a + b) / 2. - sx * 0.012;
            joiner_cut_front(s, "Dark", d2(g - 0.013, 0.30), d2(g + 0.013, 1.86), -0.0508, 0.002, 0.006, 0.);
            joiner_front(s, "Glow", d2(g - 0.005, 0.32), d2(g + 0.005, 1.84), -0.0525, 0.002, 0.004, 0.);
        }
        joiner_cut_front(s, "Lacquer", d2(x0 - 0.12, h - f), d2(x1 + 0.12, h + 0.12), -0.062, 0.18, 0.05, 0.004);
        joiner_cut_front(s, "Dark", d2(c - 0.22, h - 0.028), d2(c + 0.22, h + 0.072), -0.064, 0.003, 0.014, 0.001);
        joiner_front(s, "Screen", d2(c - 0.205, h - 0.016), d2(c + 0.205, h + 0.060), -0.0652, 0.002, 0.008, 0.);
        joiner_board(s, "Steel", d3(x0, 0.03, -0.004), d3(x1, t - 0.03, 0.006));
        // What it is opened with.
        joiner_cut_front(s, "Panel", d2(x1 + 0.13, 1.02), d2(x1 + 0.25, 1.26), -0.038, 0.04, 0.016, 0.003);
        joiner_front(s, "Screen", d2(x1 + 0.142, 1.13), d2(x1 + 0.238, 1.245), -0.0392, 0.002, 0.004, 0.);
        for (size_t k = 0; k < 6; k++) {
            size_t i = k % 3, j = k / 3;
            joiner_front(s, "Rubber", d2(x1 + 0.146 + 0.031 * (double)i, 1.040 + 0.040 * (double)j), d2(x1 + 0.170 + 0.031 * (double)i, 1.072 + 0.040 * (double)j), -0.042, 0.004, 0.003, 0.001);
        }
        const double of19[] = {-1., 1.};
        for (size_t i18 = 0; i18 < COUNT(of19); i18++) {
            size_t k = i18;
            double sx = of19[i18];
            double a = sx < 0. ? x0 + f - 0.02 : c, b = sx < 0. ? c : x1 - f + 0.02;
            const char *const of20[] = {"Left", "Right"};
            ShopMover m_ = {.name = TEXT(of20[k]), .at = d3(c, 0.09, 0.), .axis = d3(sx, 0., 0.), .slides = true, .most = w / 2. - f};
            MOVES(s, m_) {
                double z1 = h - f + 0.02;
                joiner_board(s, "Dark", d3(a + 0.004, 0.070, 0.008), d3(b - 0.004, 0.125, z1));
                // Plates over it that lock into each other.
                const struct { double f0; double f1; double f2; const char *f3; } of22[] = {{0.02, 0.60, 0.010, "Panel"}, {0.612, 1.05, 0.010, "Panel"}, {1.062, 1.30, 0.010, "Lacquer"}, {1.312, 2.02, 0.010, "Panel"}};
                for (size_t i21 = 0; i21 < COUNT(of22); i21++) {
                    double z0 = of22[i21].f0, z12 = of22[i21].f1, g = of22[i21].f2;
                    const char *mat = of22[i21].f3;
                    D2 of23 = door_far(g, sx, a, c, b);
                    double p2 = of23.c[0], q = of23.c[1];
                    joiner_cut_front(s, mat, d2(p2, z0), d2(q, z12), 0.052, 0.022, 0.028, 0.003);
                }
                D2 of24 = door_far(0.10, sx, a, c, b);
                double p2 = of24.c[0], q = of24.c[1];
                joiner_cut_front(s, "Dark", d2(p2 + 0.05, 1.44), d2(q - (sx < 0. ? 0. : 0.05), 1.86), 0.050, 0.004, 0.03, 0.002);
                joiner_cut_front(s, "Glow", d2(p2 + 0.065, 1.456), d2(q - (sx < 0. ? 0.015 : 0.065), 1.468), 0.0492, 0.002, 0.002, 0.);
                D2 of25 = door_far(0.018, sx, a, c, b);
                double p3 = of25.c[0], q2 = of25.c[1];
                joiner_cut_front(s, "Steel", d2(sx < 0. ? q2 - 0.05 : p3, 1.10), d2(sx < 0. ? q2 : p3 + 0.05, 1.26), 0.040, 0.014, 0.008, 0.002);
            }
        }
    } else {
        bool glazed = IS(made, "glazed");
        double j = 0.035;
        const struct { D2 f0; D2 f1; } of27[] = {{d2(x0, 0.), d2(x0 + j, h)}, {d2(x1 - j, 0.), d2(x1, h)}, {d2(x0 + j, h - j), d2(x1 - j, h)}};
        for (size_t i26 = 0; i26 < COUNT(of27); i26++) {
            D2 a = of27[i26].f0, b = of27[i26].f1;
            joiner_board(s, "Skirt", d3(a.c[0], -0.002, a.c[1]), d3(b.c[0], t, b.c[1]));
        }
        // Architraves, stepped as they are planed.
        double e = 0.085;
        const struct { double f0; double f1; double f2; } of29[] = {{0.004, e, 0.014}, {0.018, e - 0.022, 0.021}};
        for (size_t i28 = 0; i28 < COUNT(of29); i28++) {
            double d0 = of29[i28].f0, d1 = of29[i28].f1, out = of29[i28].f2;
            joiner_board(s, "Skirt", d3(x0 + 0.012 - d1, -out, 0.), d3(x0 + 0.012 - d0, 0., h - 0.012 + d1));
            joiner_board(s, "Skirt", d3(x1 - 0.012 + d0, -out, 0.), d3(x1 - 0.012 + d1, 0., h - 0.012 + d1));
            joiner_board(s, "Skirt", d3(x0 + 0.012 - d0, -out, h - 0.012 + d0), d3(x1 - 0.012 + d0, 0., h - 0.012 + d1));
        }
        const struct { D2 f0; D2 f1; } of31[] = {{d2(x0 + j, 0.), d2(x0 + j + 0.014, h - j)}, {d2(x1 - j - 0.014, 0.), d2(x1 - j, h - j)}, {d2(x0 + j, h - j - 0.014), d2(x1 - j, h - j)}};
        for (size_t i30 = 0; i30 < COUNT(of31); i30++) {
            D2 a = of31[i30].f0, b = of31[i30].f1;
            joiner_board(s, "Skirt", d3(a.c[0], 0.046, a.c[1]), d3(b.c[0], 0.075, b.c[1]));
        }
        double a = x0 + j + 0.003, b = x1 - j - 0.003, z0 = 0.008, z1 = h - j - 0.003;
        ShopMover m_ = {.name = TEXT("Door"), .at = d3(a, 0., 0.), .axis = d3(0., 0., -1.), .slides = false, .most = 100.};
        MOVES(s, m_) {
            double y = 0.002;
            const char *main = glazed ? "Painted" : "Lacquer";
            if (glazed) {
                double r = 0.115;
                joiner_framed(s, main, d2(a, z0), d2(b, z1), y, 0.040, r);
                joiner_board(s, main, d3(a + r, y + 0.0005, 0.86), d3(b - r, y + 0.0395, 1.02));
                double mid = (a + b) / 2.;
                joiner_board(s, main, d3(mid - 0.05, y + 0.0005, z0 + r), d3(mid + 0.05, y + 0.0395, 0.86));
                seat_fielded(s, main, d2(a + r, z0 + r), d2(mid - 0.05, 0.86), y + 0.014, 0.012);
                seat_fielded(s, main, d2(mid + 0.05, z0 + r), d2(b - r, 0.86), y + 0.014, 0.012);
                joiner_board(s, "Frosted", d3(a + r, y + 0.016, 1.02), d3(b - r, y + 0.021, z1 - r));
                const struct { D2 f0; D2 f1; } of33[] = {{d2(a + r, 1.02), d2(b - r, 1.032)}, {d2(a + r, z1 - r - 0.012), d2(b - r, z1 - r)}, {d2(a + r, 1.032), d2(a + r + 0.012, z1 - r - 0.012)}, {d2(b - r - 0.012, 1.032), d2(b - r, z1 - r - 0.012)}};
                for (size_t i32 = 0; i32 < COUNT(of33); i32++) {
                    D2 lo = of33[i32].f0, hi = of33[i32].f1;
                    joiner_board(s, main, d3(lo.c[0], y + 0.006, lo.c[1]), d3(hi.c[0], y + 0.016, hi.c[1]));
                }
                joiner_front(s, "Brass", d2(a + 0.03, 0.05), d2(b - 0.03, 0.10 + z0), y, 0.0015, 0.002, 0.0005);
            } else if (IS(p->style, "modern")) {
                // Two sunk panels, a bead round each.
                double r = 0.125;
                joiner_framed(s, main, d2(a, z0), d2(b, z1), y, 0.040, r);
                joiner_board(s, main, d3(a + r, y + 0.0004, 0.90), d3(b - r, y + 0.0396, 1.02));
                const struct { double f0; double f1; } of35[] = {{z0 + r, 0.90}, {1.02, z1 - r}};
                for (size_t i34 = 0; i34 < COUNT(of35); i34++) {
                    double lo = of35[i34].f0, hi = of35[i34].f1;
                    joiner_board(s, main, d3(a + r, y + 0.012, lo), d3(b - r, y + 0.028, hi));
                    const struct { D2 f0; D2 f1; } of37[] = {{d2(a + r, lo), d2(b - r, lo + 0.011)}, {d2(a + r, hi - 0.011), d2(b - r, hi)}, {d2(a + r, lo + 0.011), d2(a + r + 0.011, hi - 0.011)}, {d2(b - r - 0.011, lo + 0.011), d2(b - r, hi - 0.011)}};
                    for (size_t i36 = 0; i36 < COUNT(of37); i36++) {
                        D2 u = of37[i36].f0, v = of37[i36].f1;
                        joiner_board(s, main, d3(u.c[0], y + 0.005, u.c[1]), d3(v.c[0], y + 0.013, v.c[1]));
                    }
                }
            } else {
                joiner_board(s, main, d3(a, y, z0), d3(b, y + 0.040, z1));
                // A slot to look through, and steel where feet push it.
                double x = b - 0.215;
                joiner_front(s, "Steel", d2(x - 0.012, 1.238), d2(x + 0.112, 1.832), y, 0.004, 0.016, 0.001);
                joiner_front(s, "Gloss", d2(x, 1.25), d2(x + 0.10, 1.82), y - 0.004, 0.0015, 0.010, 0.);
                joiner_front(s, "Steel", d2(a + 0.02, z0 + 0.015), d2(b - 0.02, z0 + 0.215), y, 0.002, 0.004, 0.0005);
            }
            double gx = b - 0.06;
            if (glazed) {
                joiner_front(s, "Brass", d2(gx - 0.026, 0.90), d2(gx + 0.026, 1.10), y, 0.003, 0.006, 0.001);
                ON(s, xf_at(d3(gx, y - 0.003, 1.03), d3(90., 0., 0.))) {
                    joiner_turned(s, "Brass", ALL_OF(d2(0.018, 0.), d2(0.017, 0.005), d2(0.009, 0.010), d2(0.008, 0.026), d2(0.014, 0.031), d2(0.0255, 0.040), d2(0.0275, 0.050), d2(0.024, 0.060), d2(0.012, 0.066), d2(0., 0.067)), 26);
                }
                ON(s, xf_at(d3(gx, y - 0.0032, 0.945), d3(90., 0., 0.))) joiner_plate(s, "Dark", joiner_disc(s->w.m, 0.0045, 12), 0., 0.0005, 0., 0.);
            } else {
                ON(s, xf_at(d3(gx, y, 1.04), d3(90., 0., 0.))) {
                    joiner_turned(s, "Steel", ALL_OF(d2(0.0255, 0.), d2(0.0255, 0.005), d2(0.024, 0.0065), d2(0.010, 0.007), d2(0.0095, 0.040)), 28);
                }
                joiner_limb(s, "Steel", ALL3(d3(gx, y - 0.036, 1.04), d3(gx - 0.02, y - 0.048, 1.04), d3(gx - 0.05, y - 0.050, 1.04), d3(gx - 0.125, y - 0.050, 1.04)), ALL_OF(d2(0.018, 0.018), d2(0.017, 0.017), d2(0.012, 0.018), d2(0.011, 0.018)), 0.95, d3(0., 0., 1.));
                ON(s, xf_at(d3(gx, y, 0.965), d3(90., 0., 0.))) {
                    joiner_turned(s, "Steel", ALL_OF(d2(0.0255, 0.), d2(0.0255, 0.005), d2(0.024, 0.0065), d2(0., 0.0065)), 28);
                }
                ON(s, xf_at(d3(gx, y - 0.0066, 0.965), d3(90., 0., 0.))) joiner_plate(s, "Dark", joiner_rr(s->w.m, 0.004, 0.014, 0.002, 3), 0., 0.0004, 0., 0.);
            }
            const double of39[] = {0.24, 1.05, 1.86};
            for (size_t i38 = 0; i38 < COUNT(of39); i38++) {
                double z = of39[i38];
                ON(s, xf_move(d3(a - 0.002, y - 0.005, z))) {
                    joiner_turned(s, glazed ? "Brass" : "Steel", ALL_OF(d2(0.0058, 0.), d2(0.0065, 0.002), d2(0.0065, 0.088), d2(0.0058, 0.090)), 12);
                }
            }
        }
    }
}
static void window_round(Shop *s, const char *mat, double f, double y0_, double y1_, double x0, double z0, double z1, double x1) {
    joiner_board(s, mat, d3(x0, y0_, z0), d3(x0 + f, y1_, z1));
    joiner_board(s, mat, d3(x1 - f, y0_, z0), d3(x1, y1_, z1));
    joiner_board(s, mat, d3(x0 + f, y0_, z1 - f), d3(x1 - f, y1_, z1));
    joiner_board(s, mat, d3(x0 + f, y0_, z0), d3(x1 - f, y1_, z0 + f));
}
static double f(double z, int32_t i, double way, double uz, double ux) { return ((double)i + way * z / uz) * ux; }
static D2 clip(D2 p2, D2 q, double gw) {
    double x = within(p2.c[0], 0., gw);
    if (fabs(q.c[0] - p2.c[0]) < 1e-9) return p2;
    double t2 = (x - p2.c[0]) / (q.c[0] - p2.c[0]);
    return d2(x, p2.c[1] + (q.c[1] - p2.c[1]) * t2);
}
static void pane(Shop *s, D2 lo, D2 hi, double y, double r, size_t bars) {
    joiner_framed(s, "Skirt", lo, hi, y, 0.034, r);
    joiner_board(s, "Glass", d3(lo.c[0] + r - 0.004, y + 0.015, lo.c[1] + r - 0.004), d3(hi.c[0] - r + 0.004, y + 0.019, hi.c[1] - r + 0.004));
    for (size_t k = 1; k <= bars; k++) {
        double x = lo.c[0] + r + (hi.c[0] - lo.c[0] - 2. * r) * (double)k / (double)(bars + 1);
        joiner_board(s, "Skirt", d3(x - 0.010, y + 0.004, lo.c[1] + r), d3(x + 0.010, y + 0.030, hi.c[1] - r));
    }
}
/// A window in its hole, in the middle of its piece.
void bare_window(Shop *s, const RRoomPiece *p) {
    Text made = joiner_with(p->with, 0, "casement");
    double c = p->size.c[0] / 2.;
    D3 of1 = bare_hole(made);
    double w = of1.c[0], z0 = of1.c[1], z1 = of1.c[2];
    double x0 = c - w / 2., x1 = c + w / 2.;
    double t = THICK;
    if (IS(made, "barred")) {
        for (size_t k = 0; k < 4; k++) {
            double x = x0 + w * ((double)k + 0.5) / 4.;
            joiner_bar(s, "Iron", ALL3(d3(x, 0.13, z0 - 0.02), d3(x, 0.13, z1 + 0.02)), 0.0125, 12);
        }
        const double of3[] = {z0 + 0.20, z1 - 0.18};
        for (size_t i2 = 0; i2 < COUNT(of3); i2++) {
            double z = of3[i2];
            joiner_board(s, "Iron", d3(x0 - 0.02, 0.112, z - 0.016), d3(x1 + 0.02, 0.148, z + 0.016));
        }
        joiner_block(s, "Rock", d3(x0, 0.02, z0 - 0.01), d3(x1, t, z0 + 0.018), CUT(0.006, 0.004, 0., 0, 0.));
    } else if (IS(made, "leaded")) {
        window_round(s, "Wood", 0.055, 0.0, t, x0, z0, z1, x1);
        joiner_board(s, "Wood", d3(c - 0.030, 0.04, z0 + 0.055), d3(c + 0.030, 0.17, z1 - 0.055));
        joiner_block(s, "Wood", d3(x0 - 0.08, -0.075, z0 - 0.045), d3(x1 + 0.08, 0.05, z0 + 0.004), CUT(0.006, 0.003, 0., 0, 0.1));
        const double of6[] = {-1., 1.};
        for (size_t i5 = 0; i5 < COUNT(of6); i5++) {
            size_t k = i5;
            double sx = of6[i5];
            double a = sx < 0. ? x0 + 0.057 : c + 0.032, b = sx < 0. ? c - 0.032 : x1 - 0.057;
            double hinge = sx < 0. ? a : b;
            ShopMover m_ = {.name = joiner_say(s->w.m, "Casement%zu", k + 1), .at = d3(hinge, 0.07, z0), .axis = d3(0., 0., sx), .slides = false, .most = 95.};
            MOVES(s, m_) {
                D2 lo = d2(a, z0 + 0.057), hi = d2(b, z1 - 0.057);
                joiner_framed(s, "Iron", lo, hi, 0.070, 0.020, 0.020);
                joiner_board(s, "Glass", d3(lo.c[0] + 0.015, 0.0795, lo.c[1] + 0.015), d3(hi.c[0] - 0.015, 0.0825, hi.c[1] - 0.015));
                // Lead in lozenges.
                double gw = hi.c[0] - lo.c[0] - 0.04, gh = hi.c[1] - lo.c[1] - 0.04;
                double nx = 3., nz = 6.;
                double ux = gw / nx, uz = gh / nz;
                D2 base = d2(lo.c[0] + 0.02, lo.c[1] + 0.02);
                const double of8[] = {1., -1.};
                for (size_t i7 = 0; i7 < COUNT(of8); i7++) {
                    double way = of8[i7];
                    for (int32_t i = -(int32_t)nz; i <= (int32_t)nx + (int32_t)nz; i++) {
                        // x/ux - way z/uz = i, clipped to the light.
                        D2 a2 = d2(f(0., i, way, uz, ux), 0.), b2 = d2(f(gh, i, way, uz, ux), gh);
                        if (most(a2.c[0], b2.c[0]) < 1e-6 || least(a2.c[0], b2.c[0]) > gw - 1e-6) continue;
                        D2 val9 = clip(a2, b2, gw);
                        D2 val10 = clip(b2, a2, gw);
                        a2 = val9;
                        b2 = val10;
                        if (hypot(a2.c[0] - b2.c[0], a2.c[1] - b2.c[1]) < 0.01) continue;
                        joiner_limb(s, "Lead", ALL3(d3(base.c[0] + a2.c[0], 0.081, base.c[1] + a2.c[1]), d3(base.c[0] + b2.c[0], 0.081, base.c[1] + b2.c[1])), ALL_OF(d2(0.0075, 0.008), d2(0.0075, 0.008)), 0.6, d3(0., 1., 0.));
                    }
                }
                double e = sx < 0. ? b - 0.012 : a + 0.012;
                joiner_bar(s, "Iron", ALL3(d3(e, 0.068, (z0 + z1) / 2.), d3(e, 0.050, (z0 + z1) / 2.), d3(e - sx * -0.030, 0.046, (z0 + z1) / 2. - 0.02), d3(e - sx * -0.050, 0.050, (z0 + z1) / 2. - 0.055)), 0.0042, 8);
            }
        }
    } else if (IS(made, "slit")) {
        // A thick pane behind a frame bolted on.
        D2s o = joiner_cut8(s->w.m, w + 0.16, z1 - z0 + 0.16, 0.12);
        D2s i = joiner_cut8(s->w.m, w - 0.10, z1 - z0 - 0.10, 0.10);
        ON(s, xf_at(d3(c, -0.045, (z0 + z1) / 2.), d3(90., 0., 0.))) joiner_tube_flat(s, "Lacquer", o, i, -(t + 0.02), 0.);
        D2s g = joiner_cut8(s->w.m, w - 0.09, z1 - z0 - 0.09, 0.10);
        ON(s, xf_at(d3(c, 0.06, (z0 + z1) / 2.), d3(90., 0., 0.))) joiner_plate(s, "Glass", g, -0.02, 0., 0., 0.);
        ON(s, xf_at(d3(c, 0.040, (z0 + z1) / 2.), d3(90., 0., 0.))) {
            D2s q = joiner_cut8(s->w.m, w - 0.17, z1 - z0 - 0.17, 0.085);
            joiner_tube_flat(s, "Rubber", i, q, -0.018, 0.);
        }
        for (size_t k = 0; k < 12; k++) {
            double a = TAU64 * ((double)k + 0.5) / 12.;
            double x = within(cos(a) * 9., -1., 1.) * (w / 2. + 0.014), z = within(sin(a) * 1.6, -1., 1.) * ((z1 - z0) / 2. + 0.014);
            double x2 = fabs(cos(a)) > 0.75 ? x : cos(a) / 0.72 * (w / 2. - 0.12), z2 = fabs(cos(a)) > 0.75 ? z * 0.62 : copysign(1., z) * ((z1 - z0) / 2. + 0.014);
            ON(s, xf_at(d3(c + x2, -0.045, (z0 + z1) / 2. + z2), d3(90., 0., 0.))) {
                joiner_turned(s, "Steel", ALL_OF(d2(0.0115, 0.), d2(0.011, 0.0045), d2(0.006, 0.005), d2(0.0055, 0.002), d2(0., 0.002)), 12);
            }
        }
    } else {
        bool sash = IS(made, "sash");
        double f = 0.045;
        window_round(s, "Skirt", f, 0.02, t, x0, z0, z1, x1);
        double e = 0.080;
        const struct { double f0; double f1; double f2; } of12[] = {{0., e, 0.014}, {0.016, e - 0.020, 0.020}};
        for (size_t i11 = 0; i11 < COUNT(of12); i11++) {
            double d0 = of12[i11].f0, d1 = of12[i11].f1, out = of12[i11].f2;
            if (!sash && d0 > 0.) continue;
            joiner_board(s, "Skirt", d3(x0 - d1, -out, z0), d3(x0 + 0.010 - d0, 0.02, z1 + d1));
            joiner_board(s, "Skirt", d3(x1 - 0.010 + d0, -out, z0), d3(x1 + d1, 0.02, z1 + d1));
            joiner_board(s, "Skirt", d3(x0 + 0.010 - d0, -out, z1 - 0.010 + d0), d3(x1 - 0.010 + d0, 0.02, z1 + d1));
        }
        joiner_soft_box(s, "Skirt", d3(x0 - e - 0.03, -0.085, z0 - 0.028), d3(x1 + e + 0.03, 0.03, z0 + 0.002), 0.006, 0.008);
        if (sash) joiner_mould(s, "Skirt", x0 - e, x1 + e, z0 - 0.098, ALL_OF(d2(0., 0.), d2(0.010, 0.004), d2(0.014, 0.060), d2(0.024, 0.070), d2(0., 0.0702)));
        double a = x0 + f, b = x1 - f, lo = z0 + f, hi = z1 - f;
        if (sash) {
            double m_ = (lo + hi) / 2.;
            pane(s, d2(a, m_ - 0.018), d2(b, hi), 0.118, 0.042, 1);
            ShopMover mv = {.name = TEXT("Sash"), .at = d3(c, 0.08, lo), .axis = d3(0., 0., 1.), .slides = true, .most = (hi - lo) * 0.42};
            MOVES(s, mv) {
                pane(s, d2(a, lo), d2(b, m_ + 0.018), 0.080, 0.042, 1);
                ON(s, xf_move(d3(c, 0.080, m_ + 0.018))) {
                    joiner_turned(s, "Brass", ALL_OF(d2(0.020, 0.), d2(0.020, 0.004), d2(0.010, 0.006), d2(0.009, 0.014), d2(0., 0.016)), 18);
                    joiner_board(s, "Brass", d3(-0.005, -0.004, 0.006), d3(0.042, 0.008, 0.011));
                }
                const double of14[] = {a + 0.20, b - 0.20};
                for (size_t i13 = 0; i13 < COUNT(of14); i13++) {
                    double x = of14[i13];
                    joiner_bar(s, "Brass", ALL3(d3(x - 0.035, 0.080, lo + 0.022), d3(x - 0.032, 0.064, lo + 0.020), d3(x + 0.032, 0.064, lo + 0.020), d3(x + 0.035, 0.080, lo + 0.022)), 0.0042, 10);
                }
            }
        } else {
            double m_ = c + 0.06;
            joiner_board(s, "Skirt", d3(m_ - 0.022, 0.04, lo), d3(m_ + 0.022, 0.14, hi));
            pane(s, d2(m_ + 0.022, lo), d2(b, hi), 0.070, 0.048, 0);
            ShopMover mv = {.name = TEXT("Casement"), .at = d3(a, 0.056, lo), .axis = d3(0., 0., -1.), .slides = false, .most = 90.};
            MOVES(s, mv) {
                pane(s, d2(a + 0.002, lo + 0.002), d2(m_ - 0.024, hi - 0.002), 0.056, 0.052, 0);
                double gx = m_ - 0.050, gz = (lo + hi) / 2.;
                joiner_front(s, "Steel", d2(gx - 0.013, gz - 0.034), d2(gx + 0.013, gz + 0.034), 0.056, 0.006, 0.006, 0.0015);
                joiner_limb(s, "Steel", ALL3(d3(gx, 0.052, gz), d3(gx, 0.026, gz), d3(gx, 0.018, gz - 0.02), d3(gx, 0.018, gz - 0.105)), ALL_OF(d2(0.013, 0.013), d2(0.014, 0.014), d2(0.018, 0.010), d2(0.015, 0.009)), 0.9, d3(0., 1., 0.));
            }
        }
    }
}
/// What fills the corner outside, where two walls meet.
void bare_corner(Shop *s, const RRoomPiece *p) {
    double t = p->size.c[1], h = p->size.c[2];
    Text made = joiner_with(p->with, 0, "plaster");
    if (IS(made, "timber")) {
        stones(s, t, (Rects){(Rect[]){rect(0., t, 0., 0.42)}, 1, 0}, 0.42, 0., t, false);
        joiner_block(s, "Wood", d3(0., 0., 0.42), d3(t, t, h), CUT(0.010, 0.005, 0., 2, 0.));
    } else if (IS(made, "stone")) {
        stones(s, t, (Rects){(Rect[]){rect(0., t, 0., h)}, 1, 0}, h, 0., t, false);
    } else if (IS(made, "panel")) {
        D2s o = joiner_cut8(s->w.m, t, t, 0.05);
        ON(s, xf_move(d3(t / 2., t / 2., 0.))) joiner_plate(s, "Panel", o, 0., h, 0.002, 0.002);
    } else {
        joiner_board(s, "Plaster", d3(0., 0., 0.), d3(t, t, h));
    }
}
