// Beds and rugs. A bed's covers are cloth that falls on it. The C of src/world/room/soft.rs.
#include "delaunay/delaunay.h"
#include "room/pieces.h"
D3 soft_usual(Text what, Text kind, Text style) {
    if (IS(what, "rug") && IS(kind, "round")) return d3(2.00, 2.00, 0.014);
    else if (IS(what, "rug") && IS(kind, "hide")) return d3(1.90, 1.60, 0.014);
    else if (IS(what, "rug")) return d3(2.60, 1.70, 0.012);
    else if (IS(kind, "double") && IS(style, "medieval")) return d3(1.70, 2.12, 1.35);
    else if (IS(kind, "double")) return d3(1.72, 2.12, 1.00);
    else if (IS(kind, "bunk")) return d3(1.00, 2.06, 1.85);
    else if (IS(kind, "pallet")) return d3(0.95, 1.95, 0.34);
    else if (IS(style, "medieval")) return d3(1.05, 2.06, 1.10);
    else return d3(1.00, 2.08, 0.95);
}
/// Where a bed's mattress lies: its corners.
void soft_mattress(const RRoomPiece *p, D3 o[2]) {
    double x = p->size.c[0] / 2., y = p->size.c[1] / 2., h = p->size.c[2];
    if (IS(p->kind, "pallet")) { o[0] = d3(-x + 0.03, -y + 0.03, h - 0.19); o[1] = d3(x - 0.03, y - 0.03, h - 0.02); }
    else if (IS(p->kind, "bunk")) { o[0] = d3(-x + 0.055, -y + 0.055, 0.36); o[1] = d3(x - 0.055, y - 0.055, 0.50); }
    else if (IS(p->style, "medieval")) { o[0] = d3(-x + 0.055, -y + 0.055, 0.36); o[1] = d3(x - 0.055, y - 0.06, 0.55); }
    else if (IS(p->style, "modern")) { o[0] = d3(-x + 0.03, -y + 0.04, 0.29); o[1] = d3(x - 0.03, y - 0.08, 0.52); }
    else if (IS(p->style, "worn")) { o[0] = d3(-x + 0.04, -y + 0.05, 0.40); o[1] = d3(x - 0.04, y - 0.05, 0.56); }
    else { o[0] = d3(-x + 0.10, -y + 0.10, 0.36); o[1] = d3(x - 0.10, y - 0.16, 0.50); }
}
static RShape box_of(Mem *m, D3 size, double bev, uint32_t seg, D3 at) {
    size_t cap = 0; RSolid *o = mem_grow(m, NULL, &cap, 1, sizeof *o);
    o->is = SOLID_MOVED;
    o->moved.of = (RShape){.is = SHAPE_BOX, .box = {.size = size, .bev = bev, .seg = seg}};
    o->moved.xf = xf_move(at);
    return (RShape){.is = SHAPE_SOLID, .solid = o};
}
/// The covers of a bed as cloth: how it falls. The head is at +y.
bool soft_covers(Mem *m, const RRoomPiece *p, RShape *out) {
    if (!IS(p->what, "bed") || p->fill <= 0.) return false;
    bool bunk = IS(p->kind, "bunk"), pallet = IS(p->kind, "pallet"), old = IS(p->style, "medieval"), modern = IS(p->style, "modern"), worn = IS(p->style, "worn"), scifi = IS(p->style, "scifi");
    D3 lie[2];
    soft_mattress(p, lie);
    D3 lo = lie[0], hi = lie[1]; double w = hi.c[0] - lo.c[0], l = hi.c[1] - lo.c[1], mx = (lo.c[0] + hi.c[0]) / 2., my = (lo.c[1] + hi.c[1]) / 2., top = hi.c[2] + 0.02;
    // A bed with sides holds its covers in; one without lets them hang.
    double hangs = bunk ? 0.10 : modern ? 0.34 : worn ? 0.30 : old ? 0.22 : 0.02, mess = worn ? 1.9 : scifi ? 0.25 : old ? 1.2 : 0.8, w0 = p->size.c[0], d0 = p->size.c[1];
    RShapes on = {0};
    PUSH(m, on, box_of(m, d3(w + 0.01, l + 0.01, hi.c[2] + 0.012 - lo.c[2]), 0.045, 4, d3(mx, my, (lo.c[2] + (hi.c[2] + 0.012)) / 2.)));
    // What stands beside the mattress holds them too.
    if (!bunk) {
        double rw, rd, z0, z1;
        if (pallet) { rw = w0 + 0.034; rd = d0 + 0.02; z0 = 0.; z1 = 0.150; }
        else if (old) { rw = w0 - 0.036; rd = d0 - 0.18; z0 = 0.24; z1 = 0.424; }
        else if (modern) { rw = w0 + 0.004; rd = d0 - 0.05; z0 = 0.165; z1 = 0.297; }
        else if (worn) { rw = w0 - 0.050; rd = d0 - 0.06; z0 = 0.33; z1 = 0.376; }
        else return false;
        PUSH(m, on, box_of(m, d3(rw, rd, z1 - z0), 0.006, 2, d3(0., 0., (z0 + z1) / 2.)));
    }
    // A board at the foot stops them there.
    double long_ = l * (worn ? 0.62 : 0.74), foot = bunk || pallet ? 0. : old ? 0.045 : worn ? 0.030 : -hangs * 0.6, t = most(old ? 0.0045 : 0.0016, 0.007), step = 0.030, rumple = mess;
    RFabric f = old ? (RFabric){.weight = 0.38, .stretch = 1500., .shear = 60., .bend = 9e-5, .air = 1.2} : (RFabric){.weight = 0.18, .stretch = 3000., .shear = 60., .bend = 1.5e-5, .air = 1.2};
    f.bend *= 3.;
    size_t cap[2] = {0, 0}; RSolid *o = mem_grow(m, NULL, &cap[0], 1, sizeof *o); RCloth *c = mem_grow(m, NULL, &cap[1], 1, sizeof *c);
    *c = (RCloth){.t = t, .hem = 0.010, .tris = 9000};
    c->fall = (RClothFall){.fabric = f, .step = step, .at = {true, xf_at(d3(mx, lo.c[1] + (long_ + foot) / 2., top + 0.03), d3(0., 0., worn ? 7. : 0.8))}, .on = on, .floor = {true, 0.}, .rumple = rumple, .seed = 3 + p->seed, .friction = 0.5 + 1.2 * rumple, .gravity = 1., .time = 2.2, .gap = t / 2. + 0.0012 + step * 0.05, .least = t / 2. + 0.0008, .layers = true};
    c->fall.cut.is = CUT_RECT;
    c->fall.cut.rect.w = w + 2. * hangs;
    c->fall.cut.rect.h = long_ - foot;
    o->is = SOLID_CLOTH;
    o->cloth = c;
    *out = (RShape){.is = SHAPE_SOLID, .solid = o};
    return true;
}
static void bed_pillow(Shop *s, double cx, double z, double w2, double t, D3 hi) {
    double tip = FROM(s->w.d, -5., 5.);
    ON(s, xf_at(d3(cx, hi.c[1] - 0.235, z + 0.060 * t), d3(10., 0., tip))) joiner_pillow(s, "Linen", w2 / 2., 0.215, 0.165 * t);
}
struct bed_1 { double h; };
static double bed_1(const void *of, double none0) { const struct bed_1 *o = of; (void)none0; return o->h - 0.222; }
struct bed_2 { double h; };
static double bed_2(const void *of, double q) {
    const struct bed_2 *o = of;
    double a = fabs(2. * q - 1.);
    return o->h - 0.19 + 0.13 * (1. - pow(a, 1.8)) + 0.016 * cos(a * PI64 * 4.) * (1. - a);
}
void soft_bed(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2];
    double x = w / 2., y = d / 2.;
    D3 of1[2];
    soft_mattress(p, of1);
    D3 lo = of1[0], hi = of1[1];
    Pad c = {.r = 0.045, .crown = 0.012, .bulge = 0.012, .folds = IS(p->style, "medieval") ? 0.012 : IS(p->style, "worn") ? 0.008 : 0.002, .deep = 0.02, .sag = (IS(p->style, "medieval") || IS(p->style, "worn")) ? 0.022 : 0.004, .pipe = IS(p->style, "scifi") ? "Cloth" : "Linen"};
    if (IS(p->kind, "pallet")) {
        for (size_t k = 0; k < 9; k++) {
            double v = -y + d * ((double)k + 0.5) / 9.;
            double off = FROM(s->w.d, -0.01, 0.01);
            joiner_board(s, "Wood", d3(-x + off, v - 0.045, 0.120), d3(x + off, v + 0.045, 0.142));
        }
        const double of3[] = {-x + 0.05, 0., x - 0.05};
        for (size_t i2 = 0; i2 < COUNT(of3); i2++) {
            double u = of3[i2];
            joiner_board(s, "Wood", d3(u - 0.045, -y, 0.098), d3(u + 0.045, y, 0.120));
            const double of5[] = {-y + 0.06, 0., y - 0.06};
            for (size_t i4 = 0; i4 < COUNT(of5); i4++) {
                double v = of5[i4];
                joiner_board(s, "Wood", d3(u - 0.045, v - 0.06, 0.0), d3(u + 0.045, v + 0.06, 0.098));
            }
        }
        Pad pad6 = c;
        pad6.folds = 0.014;
        pad6.sag = 0.03;
        pad6.r = 0.07;
        pad6.crown = 0.02;
        pad6.pipe = NULL;
        joiner_pad(s, "Sacking", d3(lo.c[0], lo.c[1], 0.142), hi, pad6);
        // Straw comes out of a seam.
        if (s->w.level == 0) {
            for (size_t k = 0; k < 70; k++) {
                double a = FROM(s->w.d, 0., TAU64);
                double drawn8 = FROM(s->w.d, -0.10, 0.03);
                double drawn9 = FROM(s->w.d, -0.22, 0.22);
                double val7;
                if (k % 3 == 0) val7 = 0.15 + FROM(s->w.d, 0., 0.06); else val7 = 0.004 + FROM(s->w.d, 0., 0.012);
                D3 q = d3(lo.c[0] - 0.01 + drawn8, lo.c[1] + 0.35 + drawn9, val7);
                double l = FROM(s->w.d, 0.05, 0.14);
                double up = FROM(s->w.d, -0.1, 0.1);
                if (k % 3 == 0) {
                    // Still held by the seam: it begins inside, comes out to the side and hangs.
                    q.c[2] = most(q.c[2], 0.168);
                    double u = lo.c[0] + 0.085, side = (a / TAU64 - 0.5) * 1.6;
                    joiner_bar(s, "Straw", ALL3(d3(u, q.c[1], q.c[2]), d3(u - 0.04 - l * cos(side) * 0.6, q.c[1] + l * sin(side) * 0.6, q.c[2] + up * l), d3(u - 0.04 - l * cos(side), q.c[1] + l * sin(side), q.c[2] - l * 0.30)), 0.0014, 4);
                    continue;
                }
                joiner_bar(s, "Straw", ALL3(q, d3(q.c[0] + l * cos(a) * 0.5, q.c[1] + l * sin(a) * 0.5, most(q.c[2] + up * l, 0.004)), d3(q.c[0] + l * cos(a), q.c[1] + l * sin(a), 0.0025)), 0.0014, 4);
            }
        }
        bed_pillow(s, 0.03, hi.c[2] - 0.01, 0.48, 0.8, hi);
    } else if (IS(p->kind, "bunk")) {
        bool metal = !IS(p->style, "medieval");
        const char *m_;
        double l;
        if (!metal) { m_ = "Wood"; l = 0.075; } else if (IS(p->style, "scifi")) { m_ = "Panel"; l = 0.060; } else { m_ = "Iron"; l = 0.040; }
        for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) {
            D2 q = d2(sx * (x - l / 2.), sy * (y - l / 2.));
            if (IS(p->style, "scifi") || !metal) {
                joiner_soft_box(s, m_, d3(q.c[0] - l / 2., q.c[1] - l / 2., 0.), d3(q.c[0] + l / 2., q.c[1] + l / 2., h), metal ? 0.012 : 0.003, 0.004);
            } else {
                joiner_bar(s, m_, ALL3(d3(q.c[0], q.c[1], 0.), d3(q.c[0], q.c[1], h * 0.5), d3(q.c[0], q.c[1], h)), l / 2., 16);
                ON(s, xf_move(d3(q.c[0], q.c[1], h - 0.004))) {
                    joiner_turned(s, m_, ALL_OF(d2(l * 0.52, 0.), d2(l * 0.55, 0.004), d2(l * 0.45, 0.014), d2(0., 0.018)), 16);
                }
            }
        }
        const double of11[] = {lo.c[2] - 0.02, h - 0.52};
        for (size_t i10 = 0; i10 < COUNT(of11); i10++) {
            double z = of11[i10];
            for (double sx = -1.; sx < 2.; sx += 2.) {
                joiner_board(s, m_, d3(sx * (x - 0.018) - 0.014, -y + l, z - 0.05), d3(sx * (x - 0.018) + 0.014, y - l, z + 0.06));
            }
            for (double sy = -1.; sy < 2.; sy += 2.) {
                joiner_board(s, m_, d3(-x + l, sy * (y - 0.018) - 0.014, z - 0.05), d3(x - l, sy * (y - 0.018) + 0.014, z + 0.06));
                joiner_board(s, m_, d3(-x + l, sy * (y - 0.018) - 0.010, z + 0.26), d3(x - l, sy * (y - 0.018) + 0.010, z + 0.31));
            }
            size_t n = 11;
            for (size_t k = 0; k < n; k++) {
                double v = -y + 0.10 + (d - 0.20) * (double)k / (double)(n - 1);
                joiner_board(s, metal ? "Steel" : "Wood", d3(-x + 0.03, v - 0.035, z - 0.012), d3(x - 0.03, v + 0.035, z + 0.002));
            }
            double dz = z + 0.004 - lo.c[2];
            joiner_pad(s, IS(p->style, "scifi") ? "Cloth" : "Ticking", d3(lo.c[0], lo.c[1], lo.c[2] + dz), d3(hi.c[0], hi.c[1], hi.c[2] + dz), c);
            bed_pillow(s, 0., hi.c[2] + dz, 0.55, 0.9, hi);
        }
        // A guard that ends in a post of its own on the bed's side, where the ladder comes up.
        double side = h - 0.52 + 0.06;
        joiner_board(s, m_, d3(x - 0.036, -y + 0.55, side - 0.09), d3(x - 0.0005, -y + 0.59, h - 0.15));
        const double of14[] = {h - 0.24, side + 0.07};
        for (size_t k = 0; k < COUNT(of14); k++) joiner_board(s, m_, d3(x - 0.032, -y + 0.588, of14[k]), d3(x - 0.004, y - l + 0.001, of14[k] + 0.06));
        // A ladder on the open side.
        const double of13[] = {-y + 0.09, -y + 0.45};
        for (size_t i12 = 0; i12 < COUNT(of13); i12++) {
            double v = of13[i12];
            joiner_limb(s, m_, ALL3(d3(x + 0.10, v, 0.), d3(x + 0.018, v, h - 0.36)), ALL_OF(d2(0.034, 0.024), d2(0.034, 0.024)), metal ? 0.9 : 0.2, d3(1., 0., 0.));
            // Hooked over the bed's side.
            joiner_board(s, metal ? "Steel" : m_, d3(x - 0.040, v - 0.015, side), d3(x + 0.028, v + 0.015, side + 0.008));
            joiner_board(s, metal ? "Steel" : m_, d3(x - 0.044, v - 0.015, side - 0.05), d3(x - 0.0365, v + 0.015, side + 0.008));
        }
        for (size_t k = 0; k < 4; k++) {
            double t = ((double)k + 0.8) / 4.6;
            joiner_bar(s, m_, ALL3(d3(x + 0.10 - 0.082 * t, -y + 0.09, (h - 0.36) * t), d3(x + 0.10 - 0.082 * t, -y + 0.27, (h - 0.36) * t), d3(x + 0.10 - 0.082 * t, -y + 0.45, (h - 0.36) * t)), 0.0135, 12);
        }
    } else if (IS(p->style, "medieval")) {
        double l = 0.085;
        for (double sx = -1.; sx < 2.; sx += 2.) {
            seat_turned_leg(s, "Wood", d2(sx * (x - l / 2.), -y + l / 2.), 0., 0.78, l);
            ON(s, xf_move(d3(sx * (x - l / 2.), -y + l / 2., 0.778))) {
                joiner_turned(s, "Wood", ALL_OF(d2(0.036, 0.), d2(0.042, 0.010), d2(0.026, 0.020), d2(0.040, 0.046), d2(0.034, 0.068), d2(0.016, 0.082), d2(0., 0.092)), 26);
            }
            seat_turned_leg(s, "Wood", d2(sx * (x - l / 2.), y - l / 2.), 0., h - 0.12, l);
            ON(s, xf_move(d3(sx * (x - l / 2.), y - l / 2., h - 0.122))) {
                joiner_turned(s, "Wood", ALL_OF(d2(0.036, 0.), d2(0.042, 0.010), d2(0.026, 0.020), d2(0.040, 0.052), d2(0.034, 0.080), d2(0.016, 0.098), d2(0., 0.110)), 26);
            }
            joiner_board(s, "Wood", d3(sx * (x - 0.040) - 0.018, -y + l, 0.24), d3(sx * (x - 0.040) + 0.018, y - l, 0.42));
        }
        double i = x - l + 0.001;
        // Head and foot: panels in rails.
        const struct { double f0; double f1; size_t f2; } of15[] = {{-y + 0.028, 0.70, 3}, {y - 0.058, h - 0.22, 3}};
        for (size_t i14 = 0; i14 < COUNT(of15); i14++) {
            double yy = of15[i14].f0, top = of15[i14].f1;
            size_t n = of15[i14].f2;
            joiner_board(s, "Wood", d3(-i, yy, 0.24), d3(i, yy + 0.034, 0.36));
            joiner_board(s, "Wood", d3(-i, yy, top - 0.075), d3(i, yy + 0.034, top));
            for (size_t k = 1; k < n; k++) {
                double u = -i + 2. * i * (double)k / (double)n;
                joiner_board(s, "Wood", d3(u - 0.030, yy + 0.001, 0.359), d3(u + 0.030, yy + 0.033, top - 0.074));
            }
            for (size_t k = 0; k < n; k++) {
                double a = -i + 2. * i * (double)k / (double)n + (k > 0 ? 0.030 : 0.), b = -i + 2. * i * (double)(k + 1) / (double)n - (k + 1 < n ? 0.030 : 0.);
                seat_fielded(s, "Wood", d2(a, 0.359), d2(b, top - 0.074), yy + 0.012, 0.011);
            }
        }
        seat_shaped(s, "Wood", -i, i, y - 0.058, 0.034, (Curve){bed_1, &(struct bed_1){h}}, (Curve){bed_2, &(struct bed_2){h}});
        for (size_t k = 0; k < 9; k++) {
            double v = -y + 0.14 + (d - 0.28) * (double)k / 8.;
            joiner_board(s, "Wood", d3(-x + 0.05, v - 0.05, 0.335), d3(x - 0.05, v + 0.05, 0.355));
        }
        joiner_pad(s, "Ticking", lo, hi, c);
    } else if (IS(p->style, "modern")) {
        for (double sx = -1.; sx < 2.; sx += 2.) for (double sy = -1.; sy < 2.; sy += 2.) {
            joiner_limb(s, "Wood", ALL3(d3(sx * (x - 0.10), sy * (y - 0.12), 0.), d3(sx * (x - 0.13), sy * (y - 0.15), 0.17)), ALL_OF(d2(0.024, 0.024), d2(0.046, 0.046)), 1., d3(0., 1., 0.));
        }
        joiner_soft_box(s, "Wood", d3(-x, -y, 0.165), d3(x, y - 0.05, 0.295), 0.05, 0.010);
        // An upholstered head in channels.
        size_t n = upper_n(many_of(round(w / 0.21)), 3);
        joiner_soft_box(s, "Wood", d3(-x - 0.02, y - 0.050, 0.10), d3(x + 0.02, y - 0.022, h - 0.02), 0.004, 0.004);
        for (size_t k = 0; k < n; k++) {
            double a = -x - 0.02 + (w + 0.04) * (double)k / (double)n, b = -x - 0.02 + (w + 0.04) * (double)(k + 1) / (double)n;
            ON(s, xf_at(d3((a + b) / 2., y - 0.075, 0.28 + (h - 0.28) / 2.), d3(90., 0., 0.))) {
                joiner_pad(s, "Cloth", d3((a - b) / 2. + 0.001, -(h - 0.28) / 2., -0.028), d3((b - a) / 2. - 0.001, (h - 0.28) / 2., 0.040), (Pad){.r = 0.032, .crown = 0.012, .bulge = 0.002, .folds = 0.0012, .deep = 0.02});
            }
        }
        joiner_pad(s, "Linen", lo, hi, c);
    } else if (IS(p->style, "worn")) {
        // Iron: hoops at head and foot with rods in them, brass knobs gone dull, a sprung base.
        const struct { double f0; double f1; } of17[] = {{-y + 0.02, h * 0.78}, {y - 0.02, h}};
        for (size_t i16 = 0; i16 < COUNT(of17); i16++) {
            double yy = of17[i16].f0, top = of17[i16].f1;
            double r = 0.012;
            size_t n = 14;
            double bend = 0.16;
            D3s line = OWN3(s->w.m, d3(-x + 0.02, yy, 0.02), d3(-x + 0.02, yy, top * 0.5));
            for (size_t i18 = 0; i18 <= n; i18++) {
                double a = PI64 - PI64 / 2. * (double)i18 / (double)n;
                PUSH(s->w.m, line, d3(-x + 0.02 + bend + bend * cos(a), yy, top - bend + bend * sin(a)));
            }
            for (size_t i19 = 0; i19 <= n; i19++) {
                double a = PI64 / 2. - PI64 / 2. * (double)i19 / (double)n;
                PUSH(s->w.m, line, d3(x - 0.02 - bend + bend * cos(a), yy, top - bend + bend * sin(a)));
            }
            const D3 of21[] = {d3(x - 0.02, yy, top * 0.5), d3(x - 0.02, yy, 0.02)};
            for (size_t i20 = 0; i20 < COUNT(of21); i20++) PUSH(s->w.m, line, of21[i20]);
            joiner_bar(s, "Iron", line, r, 14);
            const double of23[] = {0.40, top - 0.20};
            for (size_t i22 = 0; i22 < COUNT(of23); i22++) {
                double z = of23[i22];
                joiner_bar(s, "Iron", ALL3(d3(-x + 0.02, yy, z), d3(0., yy, z), d3(x - 0.02, yy, z)), 0.008, 10);
            }
            size_t k0 = upper_n(many_of(round(w / 0.13)), 4);
            for (size_t k = 1; k < k0; k++) {
                double u = -x + 0.02 + (w - 0.04) * (double)k / (double)k0;
                if (k == 3 && yy < 0.) continue;
                joiner_bar(s, "Iron", ALL3(d3(u, yy, 0.40), d3(u, yy, (top + 0.2) / 2.), d3(u, yy, top - 0.20)), 0.0052, 8);
                const double of25[] = {0.40, top - 0.20};
                for (size_t i24 = 0; i24 < COUNT(of25); i24++) {
                    double z = of25[i24];
                    ON(s, xf_move(d3(u, yy, z - 0.011))) {
                        joiner_turned(s, "Iron", ALL_OF(d2(0.006, 0.), d2(0.0135, 0.005), d2(0.0145, 0.011), d2(0.0135, 0.017), d2(0.006, 0.022)), 14);
                    }
                }
            }
            for (double sx = -1.; sx < 2.; sx += 2.) ON(s, xf_move(d3(sx * (x - 0.02), yy, 0.))) joiner_turned(s, "Rubber", ALL_OF(d2(0.017, 0.), d2(0.020, 0.004), d2(0.020, 0.018), d2(0.014, 0.026)), 14);
            ON(s, xf_move(d3(0., yy, top + r - 0.004))) {
                joiner_turned(s, "Brass", ALL_OF(d2(0.010, 0.), d2(0.015, 0.004), d2(0.009, 0.010), d2(0.017, 0.022), d2(0.019, 0.030), d2(0.013, 0.042), d2(0., 0.048)), 20);
            }
        }
        for (double sx = -1.; sx < 2.; sx += 2.) {
            double u = sx * (x - 0.03);
            joiner_board(s, "Iron", d3(u - 0.002, -y + 0.02, 0.335), d3(u + 0.002, y - 0.02, 0.372));
            joiner_board(s, "Iron", d3(least(u - sx * 0.032, u), -y + 0.02, 0.335), d3(most(u - sx * 0.032, u), y - 0.02, 0.339));
        }
        for (size_t k = 0; k < 14; k++) {
            double v = -y + 0.10 + (d - 0.2) * (double)k / 13.;
            double sag = 0.02;
            joiner_limb(s, "Steel", ALL3(d3(-x + 0.03, v, 0.345), d3(0., v, 0.345 - sag), d3(x - 0.03, v, 0.345)), ALL_OF(d2(0.022, 0.0022), d2(0.022, 0.0022), d2(0.022, 0.0022)), 0.1, d3(0., 0., 1.));
        }
        joiner_pad(s, "Ticking", d3(lo.c[0], lo.c[1], 0.345), hi, c);
    } else {
        // A cradle of two shells with the bed let into it.
        joiner_plate(s, "Dark", joiner_cut8(s->w.m, w - 0.24, d - 0.30, 0.10), 0., 0.09, 0.004, 0.);
        joiner_plate(s, "Glow", joiner_cut8(s->w.m, w - 0.20, d - 0.26, 0.10), 0.09, 0.102, 0., 0.);
        joiner_plate(s, "Panel", joiner_cut8(s->w.m, w, d, 0.13), 0.102, 0.36, 0.016, 0.045);
        D2s o = OWN2(s->w.m, d2(y - 0.17, 0.34), d2(y, 0.34), d2(y, h * 0.80), d2(y - 0.05, h), d2(y - 0.10, h - 0.01), d2(y - 0.135, 0.62));
        ON(s, xf_at(d3(-x + 0.07, 0., 0.), d3(90., 0., 90.))) joiner_plate(s, "Panel", o, 0., w - 0.14, 0.012, 0.012);
        ON(s, xf_at(d3(0., y - 0.1245, h - 0.14), d3(90. + 7., 0., 0.))) {
            joiner_plate(s, "Dark", joiner_cut8(s->w.m, w * 0.62, 0.11, 0.02), -0.004, 0.006, 0.002, 0.);
            joiner_plate(s, "Glow", joiner_rr(s->w.m, w * 0.5, 0.010, 0.004, 2), 0.006, 0.0075, 0., 0.);
        }
        for (double sx = -1.; sx < 2.; sx += 2.) {
            D2s o2 = OWN2(s->w.m, d2(-y * 0.55, 0.34), d2(y - 0.12, 0.34), d2(y - 0.12, 0.60), d2(y - 0.22, 0.63), d2(-y * 0.30, 0.52));
            ON(s, xf_at(d3(sx * (x - 0.045) - 0.03, 0., 0.), d3(90., 0., 90.))) joiner_plate(s, "Panel", o2, 0., 0.06, 0.010, 0.010);
            joiner_soft_box(s, "Glow", d3(sx * x - 0.003, -y * 0.45, 0.245), d3(sx * x + 0.003, y * 0.60, 0.253), 0., 0.);
        }
        joiner_plate(s, "Dark", joiner_cut8(s->w.m, w - 0.14, d - 0.18, 0.09), 0.355, 0.366, 0., 0.);
        joiner_pad(s, "Cloth", lo, hi, c);
        // Quilted in channels, not laid loose.
        if (p->fill > 0.) {
            size_t n = 9;
            double long_ = (hi.c[1] - lo.c[1]) * 0.70;
            for (size_t k = 0; k < n; k++) {
                double a = lo.c[1] + 0.02 + long_ * (double)k / (double)n, b = lo.c[1] + 0.02 + long_ * (double)(k + 1) / (double)n;
                joiner_pad(s, "Blanket", d3(lo.c[0] - 0.012, a - 0.004, hi.c[2] - 0.055), d3(hi.c[0] + 0.012, b + 0.004, hi.c[2] + 0.040), (Pad){.r = 0.036, .crown = 0.012, .bulge = 0.004, .folds = 0.007, .deep = 0.02});
            }
            joiner_pad(s, "Linen", d3(lo.c[0] - 0.014, lo.c[1] + long_ + 0.010, hi.c[2] - 0.050), d3(hi.c[0] + 0.014, lo.c[1] + long_ + 0.17, hi.c[2] + 0.047), (Pad){.r = 0.030, .crown = 0.006, .bulge = 0.003, .folds = 0.006, .deep = 0.02});
        }
    }
    if (!((IS(p->kind, "bunk") || IS(p->kind, "pallet")))) {
        if (w > 1.35) {
            for (double sx = -1.; sx < 2.; sx += 2.) bed_pillow(s, sx * w * 0.23, hi.c[2], w * 0.40, 1., hi);
        } else {
            bed_pillow(s, 0., hi.c[2], least(w * 0.66, 0.68), 1., hi);
        }
    }
}
typedef struct { double x, y, flat; uint32_t seed; } Waves;
static double ripple(const Waves *o, D2 q, double f, uint32_t k) { return (double)noise_smooth(v3((float)(q.c[0] * f), (float)(q.c[1] * f), (float)k * 7.3f + 0.5f), o->seed ^ k, (Wrap){0}) - 0.5; }
static double wave(const void *of, D2 q) {
    const Waves *o = of; double x = o->x, y = o->y, ax = fabs(q.c[0]), ay = fabs(q.c[1]), e = most(least(x - ax, y - ay), 0.);
    double a = most(ripple(o, q, 1.1, 1) - 0.12, 0.) * 0.055 + most(ripple(o, q, 3.1, 2) - 0.2, 0.) * 0.03 * exp(-e / 0.25);
    return most(a * o->flat, 0.) * (1. - exp(-hypot(x + 0.05 - ax, y + 0.05 - ay) / 0.2) * 0.6);
}
static bool inside(D2s edge, D2 q) {
    bool c = false;
    for (size_t i = 0; i < edge.n; i++) { const double *a = edge.p[i].c, *b = edge.p[(i + 1) % edge.n].c; if ((a[1] > q.c[1]) != (b[1] > q.c[1]) && q.c[0] < (b[0] - a[0]) * (q.c[1] - a[1]) / (b[1] - a[1]) + a[0]) c = !c; }
    return c;
}
static double nearest(D2s edge, D2 q) {
    double far = 1.7976931348623157e308;
    for (size_t i = 0; i < edge.n; i++) {
        const double *a = edge.p[i].c, *b = edge.p[(i + 1) % edge.n].c; double ux = b[0] - a[0], uy = b[1] - a[1], t = within(((q.c[0] - a[0]) * ux + (q.c[1] - a[1]) * uy) / most(ux * ux + uy * uy, 1e-12), 0., 1.);
        far = least(far, hypot(q.c[0] - a[0] - ux * t, q.c[1] - a[1] - uy * t));
    }
    return far;
}
/// A beast's: half of it, nose to tail, then the other half with its own small differences.
static D2s hide(Shop *s, double x, double y, uint32_t seed) {
    static const D2 HALF[] = {{{0., 1.0}}, {{0.10, 0.99}}, {{0.15, 0.90}}, {{0.13, 0.80}}, {{0.24, 0.72}}, {{0.42, 0.74}}, {{0.66, 0.92}}, {{0.80, 0.94}}, {{0.84, 0.86}}, {{0.74, 0.70}}, {{0.62, 0.50}}, {{0.60, 0.20}}, {{0.63, -0.10}}, {{0.62, -0.36}}, {{0.72, -0.60}}, {{0.94, -0.84}}, {{0.96, -0.96}}, {{0.86, -1.0}}, {{0.62, -0.88}}, {{0.36, -0.80}}, {{0.12, -0.84}}, {{0.05, -0.92}}};
    Mem *m = s->w.m; D3s v = {0}; D2s o = {0};
    for (size_t i = 0; i < COUNT(HALF); i++) PUSH(m, v, d3(HALF[i].c[0] * y * 1.02, HALF[i].c[1] * x, 0.));
    for (size_t i = COUNT(HALF); i-- > 1; ) { double a = -HALF[i].c[0] * y * FROM(s->w.d, 0.96, 1.05), b = HALF[i].c[1] * x * FROM(s->w.d, 0.98, 1.01); PUSH(m, v, d3(a, b, 0.)); }
    v = curve_spline(m, v, true, 5);
    for (size_t i = 0; i < v.n; i++) { const double *q = v.p[i].c; double j = ((double)noise_smooth(v3((float)(q[0] * 30.), (float)(q[1] * 30.), 0.5f), seed ^ 9, (Wrap){0}) - 0.5) * 0.02; PUSH(m, o, d2(q[1] * (1. + j), -q[0] * (1. + j))); }
    return o;
}
static double fringe(const void *of, double q) { (void)of; return q < 0.22 ? 0.0036 : 0.0026 + 0.0012 * q; }
/// A woven rug lies in low waves, its corners a little up; its ends are fringed.
void soft_rug(Shop *s, const RRoomPiece *p) {
    Mem *m = s->w.m; double w = p->size.c[0], d = p->size.c[1], t = p->size.c[2], x = w / 2., y = d / 2.; uint32_t seed = (uint32_t)p->seed; bool beast = IS(p->kind, "hide");
    Waves of = {x, y, 1. - p->age * 0.0, seed}; Height high = {wave, &of}; double cell = 0.045 * (double)(1u << lower_n(s->w.level, 3));
    D2s edge = IS(p->kind, "round") ? joiner_disc(m, x, shop_seg(s, 96)) : beast ? hide(s, x, y, seed) : joiner_rr(m, w, d, 0.006, 1), pts = {0}; D3s l = {0}, rim = {0};
    // Its rim in even steps, then a grid of points within, cut into triangles together.
    for (size_t i = 0; i < edge.n; i++) PUSH(m, l, d3(edge.p[i].c[0], edge.p[i].c[1], 0.));
    if (edge.n > 8) rim = curve_even(m, l, upper_n(many_of(curve_long(l, true) / cell), 24), true);
    else for (size_t i = 0; i < l.n; i++) { D3 a = l.p[i], b = l.p[(i + 1) % l.n]; size_t n = upper_n(many_of(ceil(dlen(dsub(b, a)) / cell)), 1); for (size_t k = 0; k < n; k++) PUSH(m, rim, dbetween(a, b, (double)k / (double)n)); }
    for (size_t i = 0; i < rim.n; i++) PUSH(m, pts, d2(rim.p[i].c[0], rim.p[i].c[1]));
    size_t count = pts.n, nx = many_of(w / cell), ny = many_of(d / cell);
    for (size_t j = 0; j <= ny; j++) for (size_t i = 0; i <= nx; i++) {
        D2 q = d2(-x + w * ((double)i + (j % 2 == 0 ? 0.25 : 0.75)) / (double)nx, -y + d * ((double)j + 0.5) / (double)ny);
        if (inside(edge, q) && nearest(edge, q) > cell * 0.5) PUSH(m, pts, q);
    }
    Tris all = delaunay_of(m, pts), faces = {0};
    for (size_t i = 0; i < all.n; i++) {
        D2 c;
        for (int k = 0; k < 2; k++) { double sum = -0.; for (int j = 0; j < 3; j++) sum += AT(pts, all.p[i].v[j]).c[k]; c.c[k] = sum / 3.; }
        if (inside(edge, c)) PUSH(m, faces, all.p[i]);
    }
    joiner_cloth_of(s, beast ? "Hide" : "Rug", pts, faces, count, t, high);
    if (s->w.level >= 2 || !(IS(p->kind, "woven") || IS(p->kind, "plain"))) return;
    // Its fringe: knotted ends of the warp at its two short sides.
    size_t n = many_of(d / 0.017);
    for (double sx = -1.; sx < 2.; sx += 2.) for (size_t k = 0; k < n; k++) {
        double v = -y + d * ((double)k + 0.5) / (double)n, long_ = FROM(s->w.cut, 0.055, 0.075), a = FROM(s->w.cut, -0.35, 0.35), z = wave(&of, d2(sx * x, v));
        joiner_taper(s, "Fringe", ALL3(d3(sx * (x - 0.006), v, z + t * 0.5), d3(sx * (x + 0.012), v, z + t * 0.45), d3(sx * (x + long_ * 0.6), v + a * long_ * 0.4, 0.004), d3(sx * (x + long_), v + a * long_, 0.003)), (Curve){fringe, NULL}, 5);
    }
}
