// What is woven into a rug: a medallion, vines and a border of flowers, drawn as shapes and dyed one by one; a lattice of the high hills; stripes
// and diamonds of a flat weave; a hide's patches, broken up by its hair. The C of src/world/room/carpet.rs.
#include "room/coats.h"

#define ABS(f) CURVE(f, P(-9., 9.), P(0., 0.), P(9., 9.))
#define ARC(l, q) ({ D2 arc_ = q; PUSH(m, l, arc_); })

/// A flower seen from above: petals round `c`.
static D2s flower(Mem *m, D2 c, double r, double petals, double deep, double turn) {
    size_t n = (size_t)(petals * 6.); D2s o = {0};
    for (size_t i = 0; i < n; i++) {
        double a = TAU64 * (double)i / (double)n, q = r * (1. - deep + deep * sqrt(fabs(cos(petals * a / 2.))));
        ARC(o, d2(c.c[0] + q * cos(a + turn), c.c[1] + q * sin(a + turn)));
    }
    return o;
}
/// A leaf from `a`, `far` metres in the direction of `way`.
static D2s leaf(Mem *m, D2 a, double way, double far, double wide) {
    static const D2 OF[] = {P(0., 0.), P(0.25, 0.7), P(0.5, 1.), P(0.78, 0.55), P(1., 0.), P(0.78, -0.45), P(0.5, -0.8), P(0.25, -0.6)};
    double c = cos(way), s = sin(way); D2s o = {0};
    for (int i = 0; i < 8; i++) { double u = OF[i].c[0] * far, v = OF[i].c[1] * wide / 2.; ARC(o, d2(a.c[0] + u * c - v * s, a.c[1] + u * s + v * c)); }
    return o;
}
static D2 side(const D2 *way, size_t n, size_t i, double wide, double k) {
    D2 a = way[i ? i - 1 : 0], b = way[i + 1 < n ? i + 1 : n - 1]; double x = b.c[0] - a.c[0], y = b.c[1] - a.c[1], l = most(hypot(x, y), 1e-9);
    return d2(way[i].c[0] - y / l * wide * k, way[i].c[1] + x / l * wide * k);
}
/// A stem along a way, so wide.
static D2s stem(Mem *m, const D2 *way, size_t n, double wide) {
    D2s o = {0};
    for (size_t i = 0; i < n; i++) ARC(o, side(way, n, i, wide, 0.5));
    for (size_t i = n; i-- > 0; ) ARC(o, side(way, n, i, wide, -0.5));
    return o;
}
/// A medallion with lobes; its half size.
static D2s lobed(Mem *m, double x, double y, double lobes, double deep) {
    size_t n = (size_t)(lobes * 8.); D2s o = {0};
    for (size_t i = 0; i < n; i++) {
        // Between an oval and a diamond, with round lobes between points.
        double a = TAU64 * (double)i / (double)n, c = cos(a), s = sin(a), q = 1. / ((fabs(c) + fabs(s)) * 0.45 + 0.55);
        q = q * (1. - deep + deep * fabs(sin(lobes * a / 2.)));
        ARC(o, d2(x * q * c * 1.0, y * q * s));
    }
    return o;
}
static const D2 MIRRORS[] = {P(1., 1.), P(-1., 1.), P(1., -1.), P(-1., -1.)};
/// The four of it, mirrored over both middles.
static RD2sList four(Mem *m, RD2sList l) {
    RD2sList o = {0};
    for (int k = 0; k < 4; k++) for (size_t i = 0; i < l.n; i++) { D2s one = {0}; for (size_t j = 0; j < l.p[i].n; j++) ARC(one, d2(l.p[i].p[j].c[0] * MIRRORS[k].c[0], l.p[i].p[j].c[1] * MIRRORS[k].c[1])); PUSH(m, o, one); }
    return o;
}

typedef struct { Mem *mem; double x, y; RLayers on; uint32_t seed; bool worn; } Loom;
static void field(Loom *l, D3 c, RField f) {
    // Knots of one dye are never quite one colour; an old rug's have gone here and there.
    Mem *m = l->mem; uint32_t k = (uint32_t)l->on.n; RField keep = l->worn ? STEPS(CLOUD(0.06, 0.7, 40 + l->seed), 0.20, 0.36) : NUM(1.);
    PUSH(m, l->on, (RLayer){.color = RAMP(CLOUD(0.006, 0.8, 300 + k), DIM(c, 0.80), c, LIT(c, 1.16)), .mask = MAYBE(TIMES(f, keep))});
}
/// Dyed so where these shapes are.
static void dye(Loom *l, D3 c, RD2sList shapes) {
    Mem *m = l->mem; RD2sList loops = {0};
    for (size_t i = 0; i < shapes.n; i++) { D2s one = {0}; for (size_t j = 0; j < shapes.p[i].n; j++) ARC(one, d2(shapes.p[i].p[j].c[0] / l->x, shapes.p[i].p[j].c[1] / l->y)); PUSH(m, loops, one); }
    field(l, c, (RField){.is = FIELD_STAMP, .stamp = {.at = {{0., 0., 0.}}, .up = {{0., 1., 0.}}, .dir = {true, {{0., 0., -1.}}}, .size = {{2. * l->x, 2. * l->y}}, .loops = loops, .ring = 0., .soft = 0.0022, .deep = 0.2}});
}
static void dye_one(Loom *l, D3 c, D2s shape) { RD2sList one = {0}; PUSH(l->mem, one, shape); dye(l, c, one); }
/// A ring from `a` to `b` metres in from the rim.
static void ring(Loom *l, D3 c, double a, double b) {
    Mem *m = l->mem; RField in = made_op(m, FIELD_HOW_MIN, LESS(NUM(l->x), ABS(AXIS(0))), LESS(NUM(l->y), ABS(AXIS(1))));
    field(l, c, TIMES(STEPS(in, a - 0.001, a + 0.001), STEPS(in, b + 0.001, b - 0.001)));
}

typedef struct { D2 at; double r; } Head;
LIST(Head, Heads);
static void heads_put(Mem *m, Heads *l, D2 at, double r) { Head h = {at, r}; PUSH(m, *l, h); }
/// On a middle line both mirrors would draw it, and two are none: drawn once there.
static Heads unfolded(Mem *m, Heads v) {
    Heads o = {0};
    for (size_t i = 0; i < v.n; i++) for (int k = 0; k < 4; k++) {
        D2 c = v.p[i].at, w = MIRRORS[k];
        if (!((c.c[0] < 1e-6 && w.c[0] < 0.) || (c.c[1] < 1e-6 && w.c[1] < 0.))) heads_put(m, &o, d2(c.c[0] * w.c[0], c.c[1] * w.c[1]), v.p[i].r);
    }
    return o;
}
static RD2sList round_(Mem *m, Heads h, double k, double petals) { RD2sList o = {0}; for (size_t i = 0; i < h.n; i++) { D2s one = flower(m, h.p[i].at, h.p[i].r * k, petals, 0.30, 0.39); PUSH(m, o, one); } return o; }
static D2 put(double far, bool turned, double x, double y, double u, double v) { (void)far; return turned ? d2(x - v, u) : d2(u, y - v); }
static RD2sList corner(Mem *m, double fx, double fy, double k) {
    double rx = fx * 0.46 * k, ry = fy * 0.60 * k; D2s v = {0}; RD2sList o = {0};
    ARC(v, d2(fx, fy));
    for (int i = 0; i <= 40; i++) { double a = PI64 / 2. * (double)i / 40., q = 0.86 + 0.14 * fabs(sin(a * 8.)); ARC(v, d2(fx - rx * q * cos(a), fy - ry * q * sin(a))); }
    PUSH(m, o, v);
    return four(m, o);
}
static RD2sList ends(Mem *m, double mx, double my, double k) {
    RD2sList o = {0};
    for (double s = 1.; s > -2.; s -= 2.) { D2s one = flower(m, d2(s * (mx * 1.13), 0.), my * 0.17 * k, 4., 0.45, 0.); PUSH(m, o, one); }
    return o;
}
static Heads about(Mem *m, double mx, double my, size_t n, double k, double r) {
    Heads o = {0};
    for (size_t i = 0; i < n; i++) { double a = TAU64 * ((double)i + 0.5) / (double)n, q = k / ((fabs(cos(a)) + fabs(sin(a))) * 0.45 + 0.55); heads_put(m, &o, d2(mx * q * cos(a), my * q * sin(a)), r); }
    return o;
}
/// A medallion, vines round it and a border of flowers between two guards.
static void persian(Loom *l, const D3 dyes[5]) {
    Mem *m = l->mem; D3 red = dyes[0], blue = dyes[1], cream = dyes[2], gold = dyes[3], green = dyes[4];
    double x = l->x, y = l->y, w = least(x, y), g0 = w * 0.045, g1 = w * 0.085, b1 = w * 0.285, g2 = w * 0.33;
    // The border: a dark ground between guard stripes strewn with small diamonds.
    ring(l, blue, -0.05, g0);
    ring(l, gold, g0, g1);
    ring(l, blue, g1 + 0.004, b1 - 0.004);
    ring(l, gold, b1, g2);
    ring(l, blue, g2, g2 + 0.007);
    double mid = (g1 + b1) / 2., deep = (b1 - g1) / 2.;
    // Places along two sides of a quarter, a flower in the corner and an even count between the middles.
    RD2sList small = {0}, vines = {0}, leaves = {0}; Heads heads = {0};
    for (int t = 0; t < 2; t++) {
        bool turned = t; double far = turned ? y : x, end = far - mid, n = most(round(end / (deep * 2.5)), 2.), step = end / n;
#define PLACE_(u, v) put(far, turned, x, y, u, v)
        for (size_t i = 0; i <= (size_t)n; i++) if (!((double)i == n && turned)) heads_put(m, &heads, PLACE_((double)i * step, mid), (i % 2 == 0 || (double)i == n ? 0.80 : 0.58) * deep);
        for (size_t i = 0; i < (size_t)n; i++) {
            // The vine swings from flower to flower, a leaf on either side.
            D2 way[11];
            for (int k = 0; k <= 10; k++) { double q = (double)k / 10.; way[k] = PLACE_(((double)i + q) * step, mid + sin(PI64 * q) * deep * 0.55 * (i % 2 == 0 ? 1. : -1.)); }
            D2s vine = stem(m, way, 11, 0.0055); double dir = turned ? PI64 / 2. : 0., s = (i % 2 == 0) != turned ? 1. : -1.;
            PUSH(m, vines, vine);
            for (int k = 0; k < 2; k++) { D2s one = leaf(m, way[5], dir + (k ? PI64 - 0.9 : 0.9) * s, deep * 0.80 * (k ? 0.9 : 1.), deep * 0.30); PUSH(m, leaves, one); }
        }
        for (int g = 0; g < 2; g++) {
            double v = g ? (b1 + g2) / 2. : (g0 + g1) / 2., e = far - v, many = round(e / 0.026), r = 0.0075;
            for (size_t i = 0; i <= (size_t)many; i++) {
                D2 c = PLACE_((double)i * e / many, v); D2s one = {0};
                ARC(one, d2(c.c[0] - r, c.c[1]));
                ARC(one, d2(c.c[0], c.c[1] - r));
                ARC(one, d2(c.c[0] + r, c.c[1]));
                ARC(one, d2(c.c[0], c.c[1] + r));
                PUSH(m, small, one);
            }
        }
    }
    dye(l, blue, four(m, small));
    dye(l, green, four(m, vines));
    dye(l, green, four(m, leaves));
    Heads sized = unfolded(m, heads);
    dye(l, cream, round_(m, sized, 1.0, 8.));
    dye(l, red, round_(m, sized, 0.74, 8.));
    dye(l, gold, round_(m, sized, 0.40, 6.));
    dye(l, blue, round_(m, sized, 0.16, 5.));

    // The field. Corners: a quarter of a lobed shape in each, dark, with a line round it.
    double fx = x - g2 - 0.007, fy = y - g2 - 0.007;
    dye(l, cream, corner(m, fx, fy, 1.0));
    dye(l, blue, corner(m, fx, fy, 0.955));
    // Vines through the red, curling off to flowers.
    const struct { double x, y, r, from, turns; } CURLS[] = {{fx * 0.36, fy * 0.76, fy * 0.21, -2.4, 0.95}, {fx * 0.80, fy * 0.21, fy * 0.25, 2.2, -0.95}, {fx * 0.60, fy * 0.44, fy * 0.18, 0.6, 0.9}, {fx * 0.10, fy * 0.84, fy * 0.13, 0.4, -0.8}};
    Heads blooms = {0};
    vines = leaves = (RD2sList){0};
    for (int c = 0; c < 4; c++) {
        double r = CURLS[c].r; D2 way[23];
        for (int i = 0; i <= 22; i++) { double t = (double)i / 22., a = CURLS[c].from + CURLS[c].turns * TAU64 * t, q = r * (1. - 0.62 * t); way[i] = d2(CURLS[c].x + q * cos(a), CURLS[c].y + q * sin(a)); }
        for (int i = 3; i <= 15; i += 4) {
            D2 a = way[i], b = way[i + 1]; double d = atan2(b.c[1] - a.c[1], b.c[0] - a.c[0]);
            for (double s = 1.; s > -2.; s -= 2.) { D2s one = leaf(m, d2(a.c[0] - sin(d) * 0.004 * s, a.c[1] + cos(d) * 0.004 * s), d + 0.85 * s, r * 0.42, r * 0.19); PUSH(m, leaves, one); }
        }
        heads_put(m, &blooms, way[22], r * 0.36);
        heads_put(m, &blooms, way[0], r * 0.24);
        D2s vine = stem(m, way, 23, 0.0085);
        PUSH(m, vines, vine);
    }
    static const D2 MORE[] = {P(0.86, 0.80), P(0.70, 0.90), P(0.91, 0.58)};
    for (int i = 0; i < 3; i++) heads_put(m, &blooms, d2(fx * MORE[i].c[0], fy * MORE[i].c[1]), fy * 0.062);
    dye(l, green, four(m, vines));
    dye(l, gold, four(m, leaves));
    blooms = unfolded(m, blooms);
    dye(l, cream, round_(m, blooms, 1.0, 7.));
    dye(l, blue, round_(m, blooms, 0.66, 7.));
    dye(l, gold, round_(m, blooms, 0.34, 5.));

    // The medallion: shapes in shapes, a pendant at either end.
    double mx = fx * 0.50, my = fy * 0.70;
    dye(l, cream, ends(m, mx, my, 1.));
    dye(l, blue, ends(m, mx, my, 0.76));
    dye(l, gold, ends(m, mx, my, 0.34));
    const struct { double k; D3 c; double lobes, d; } RINGS[] = {{1.0, cream, 16., 0.13}, {0.965, blue, 16., 0.13}, {0.70, gold, 12., 0.12}, {0.675, red, 12., 0.12}, {0.36, cream, 8., 0.20}, {0.33, blue, 8., 0.20}};
    for (int i = 0; i < 6; i++) dye_one(l, RINGS[i].c, lobed(m, mx * RINGS[i].k, my * RINGS[i].k, RINGS[i].lobes, RINGS[i].d));
    // Flowers stand round in each of its rings.
    Heads outer = about(m, mx, my, 16, 0.80, my * 0.060), inner = about(m, mx, my, 8, 0.50, my * 0.070);
    dye(l, cream, round_(m, outer, 1., 6.));
    dye(l, red, round_(m, outer, 0.55, 6.));
    dye(l, blue, round_(m, inner, 1., 6.));
    dye(l, cream, round_(m, inner, 0.50, 6.));
    leaves = (RD2sList){0};
    for (int i = 0; i < 8; i++) {
        double a = TAU64 * (double)i / 8., q = 0.44 / ((fabs(cos(a)) + fabs(sin(a))) * 0.45 + 0.55);
        D2s one = leaf(m, d2(mx * q * cos(a), my * q * sin(a)), atan2(my * sin(a), mx * cos(a)), my * 0.13, my * 0.045);
        PUSH(m, leaves, one);
    }
    dye(l, green, leaves);
    dye_one(l, gold, flower(m, d2(0., 0.), my * 0.19, 8., 0.35, 0.));
    dye_one(l, red, flower(m, d2(0., 0.), my * 0.11, 8., 0.35, 0.39));
    dye_one(l, cream, flower(m, d2(0., 0.), my * 0.045, 6., 0.2, 0.));
}

/// By hand no line is quite straight.
static RField hand(Mem *m, double by, uint32_t s) { return OFF(CLOUD(0.30, 0.5, s), by); }
static RField blot(Mem *m, const Loom *l, double cx, double cy, double a, double b) { return STEPS(BALL(d3(cx * l->x, cy * l->y, 0.), d3(a * l->x, b * l->x, 1e3)), 1.002, 0.998); }
/// A flat weave: bands across it, rows of diamonds between, the same from both ends.
static void striped(Loom *l, D3 red, D3 blue, D3 cream, D3 gold) {
    Mem *m = l->mem; double step = 0.125 * l->x, y = l->y; RField e = LESS(NUM(l->x), ABS(AXIS(0)));
#define BAND_(a, b) TIMES(STEPS(e, (a) * step - 0.001, (a) * step + 0.001), STEPS(e, (b) * step + 0.001, (b) * step - 0.001))
    const struct { double a, b; D3 c; } BANDS[] = {{0.02, 0.05, blue}, {0.35, 0.42, cream}, {0.50, 1.40, blue}, {1.48, 1.55, cream}, {1.85, 1.92, gold}, {2.6, 2.7, cream}, {2.7, 3.6, gold}, {3.6, 3.7, cream}, {4.5, 4.57, blue}, {5.3, 5.4, cream}, {5.4, 6.5, blue}, {6.5, 6.6, cream}, {7.3, 7.37, gold}};
    for (int i = 0; i < 13; i++) field(l, BANDS[i].c, BAND_(BANDS[i].a, BANDS[i].b));
    // Diamonds: how far along the band's width and how far across, summed.
    double p = 2. * y / round(2. * y / (step * 1.15));
    RField tri = CURVE(WAVES(PLUS(AXIS(1), NUM(p / 4.)), p), P(0., 0.), P(0.146, 0.25), P(0.5, 0.5), P(0.854, 0.75), P(1., 1.));
    const struct { double a, b; D3 c, d; } ROWS[] = {{0.50, 1.40, cream, red}, {2.7, 3.6, blue, cream}, {5.4, 6.5, gold, red}};
    for (int i = 0; i < 3; i++) {
        double a = ROWS[i].a, b = ROWS[i].b, mid = (a + b) / 2. * step, deep = (b - a) / 2. * step;
        RField f = LESS(tri, BY(ABS(LESS(e, NUM(mid))), 1. / deep));
        field(l, ROWS[i].c, TIMES(BAND_(a, b), STEPS(f, 0.22, 0.24)));
        field(l, ROWS[i].d, TIMES(BAND_(a, b), STEPS(f, 0.58, 0.60)));
    }
}
/// A rug by its kind and its style.
RLayers room_rug(Mem *m, const RoomLooks *l) {
    static const char *const DYES[4][5] = {{"#57140f", "#131b29", "#a8946a", "#8a5f20", "#3c4a2a"}, {"#b9ae98", "#25221e", "#e2dbcc", "#a39a88", "#7d776b"}, {"#62291f", "#263440", "#9a8c6c", "#7d6129", "#4a5240"}, {"#2a2f36", "#14181d", "#6d7883", "#b4622c", "#3d6d7a"}};
    bool old = IS(l->style, "worn"), modern = IS(l->style, "modern"), late = modern || IS(l->style, "scifi"), disc = IS(l->kind, "round"); double x = l->half.c[0], y = l->half.c[1]; D3 dyes[5];
    for (int i = 0; i < 5; i++) dyes[i] = C(DYES[IS(l->style, "medieval") ? 0 : modern ? 1 : old ? 2 : 3][i]);
    D3 red = dyes[0], blue = dyes[1], cream = dyes[2], gold = dyes[3], ground = l->cloth.is ? l->cloth.v : red;
    RLayers v = READY("cloth", mats_usual(), COLOR(ground) WOVEN("knit") k.scale = 1.5; k.wear = 0.1 + 0.4 * l->age; k.dirt = old ? 0.6 : 0.12; k.age = old ? 0.6 : 0.08; k.seed = l->seed;);
    Loom on = {.mem = m, .x = x, .y = y, .seed = l->seed, .worn = old};
    field(&on, ground, NUM(1.));
    if (IS(l->kind, "plain")) striped(&on, red, blue, cream, gold);
    else if (late && disc) {
        // A lattice of thin lines, drawn by hand, on undyed wool.
        for (int i = 0; i < 2; i++) field(&on, blue, STEPS(WAVES(PLUS(PLUS(AXIS(0), BY(AXIS(1), i ? -1. : 1.)), hand(m, 0.045, i ? 63 : 61)), 0.36), 0.984, 0.989));
        RField r = BALL(d3(0., 0., 0.), d3(x, x, 1e3));
        field(&on, blue, TIMES(STEPS(r, 0.955, 0.957), STEPS(r, 0.972, 0.970)));
    } else if (late) {
        // Broad shapes laid over one another, each with a clean rim.
        field(&on, gold, blot(m, &on, -0.55, 0.45, 0.62, 0.48));
        field(&on, cream, blot(m, &on, 0.62, -0.42, 0.50, 0.60));
        field(&on, dyes[4], blot(m, &on, 0.12, 0.98, 0.52, 0.42));
        field(&on, blue, blot(m, &on, -0.72, -0.86, 0.34, 0.34));
        for (int k = 0; k < 5; k++) { double c = 0.20 + 0.075 * (double)k; RField r = BALL(d3(0.62 * x, -0.42 * y, 0.), d3(c * x, c * 1.2 * x, 1e3)); field(&on, blue, TIMES(STEPS(r, 0.975, 0.98), STEPS(r, 1.003, 0.998))); }
    } else if (disc) {
        // Rings plaited from rags, sewn into a round.
        static const int TURN[] = {0, 1, 0, 3, 2, 1, 4, 0, 2, 3, 1};
        const D3 of[] = {ground, blue, cream, gold, dyes[4]}; RField r = BALL(d3(0., 0., 0.), d3(1., 1., 1.)); double n = round(x / 0.034);
        for (int k = 0; (double)k < n; k++) { double a = (double)k / n * x, b = (double)(k + 1) / n * x; field(&on, of[TURN[k % 11]], TIMES(STEPS(r, a - 0.0008, a + 0.0008), STEPS(r, b + 0.0008, b - 0.0008))); }
    } else { dyes[0] = ground; persian(&on, dyes); }
    for (size_t i = 0; i < on.on.n; i++) PUSH(m, v, on.on.p[i]);
    // Rows of knots, each a ridge with shade between; the pile lies one way here and another there.
    RField rows = WAVES(PLUS(AXIS(1), hand(m, 0.004, 77)), 0.0062), knots = WAVES(PLUS(AXIS(0), hand(m, 0.004, 78)), 0.0054), pile = NOISE(FBM, 0.009, 79, LONG(1., 2.2, 1.), p_.rough = 0.75, p_.warp = 0.4);
    PUT(.color = ONE(d3(0.60, 0.57, 0.55)), .mask = MAYBE(ALL_MOST(BY(STEPS(rows, 0.45, 0.05), 0.55), BY(STEPS(knots, 0.30, 0.), 0.35), BY(STEPS(pile, 0.48, 0.25), 0.6))), .multiply = true, .height = MAYBE(PLUS(BY(rows, 0.0006), BY(pile, 0.0016))));
    PUT(.color = RAMP(NOISE(FBM, 0.55, 80 + l->seed, LONG(2.5, 1., 1.), p_.rough = 0.45, p_.warp = 0.5), D(0.80, 0.80, 0.80), D(1., 1., 1.), D(1.17, 1.17, 1.17)), .multiply = true);
    // Each lot of wool took the dye a little otherwise.
    PUT(.color = ONE(d3(0.82, 0.80, 0.78)), .mask = MAYBE(BY(STEPS(NOISE(FBM, 0.05, 81, LONG(30., 1., 1.), p_.rough = 0.6), 0.5, 0.72), modern ? 0.15 : 0.5)), .multiply = true);
    if (l->age > 0.4 || old) {
        // Trodden down to its warp where feet went, and never beaten clean again.
        PUT(.color = ONE(C("#75624a")), .mask = MAYBE(BY(STEPS(PLUS(CLOUD(0.5, 0.62, 90 + l->seed), OFF(NOISE(FBM, 0.006, 91, LONG(5., 1., 1.), p_.rough = 0.8, p_.warp = 0.3), 0.60)), 0.54, 0.86), 0.62)));
        PUT(.color = ONE(d3(0.55, 0.49, 0.41)), .mask = MAYBE(BY(STEPS(CLOUD(0.35, 0.6, 92 + l->seed), 0.55, 0.80), 0.6)), .multiply = true);
    }
    return v;
}
/// A beast's hide: patches with rims of hair, darker down the back, thinner and paler at the legs.
RLayers room_hide(Mem *m, const RoomLooks *l) {
    double x = l->half.c[0], y = l->half.c[1]; D3 c = l->cloth.is ? l->cloth.v : C("#3a1f10");
    RLayers v = READY("hair", mats_usual(), COLOR(c) ROUGH(0.62) k.seed = l->seed;);
    // Its hair lies back along it and out to its sides.
    RField fine = NOISE(FBM, 0.0035, 11, LONG(8., 1., 1.), p_.rough = 0.7, p_.warp = 0.5), tuft = NOISE(FBM, 0.016, 12, LONG(5., 1., 1.), p_.rough = 0.7, p_.warp = 0.5), both = PLUS(BY(fine, 0.6), BY(tuft, 0.4));
    PUT(.color = RAMP(both, DIM(c, 0.45), c, LIT(c, 1.55)), .rough = MAYBE(PLUS(BY(tuft, 0.2), NUM(0.52))), .height = MAYBE(PLUS(BY(fine, 0.0011), BY(tuft, 0.0016))));
    RField patch = PLUS(NOISE(SMOOTH, 0.62, 5 + l->seed, p_.octaves = 3, p_.warp = 0.35, p_.rough = 0.35), BY(BY(ABS(AXIS(1)), 1. / y), 0.10)), edge = PLUS(OFF(fine, 0.10), OFF(tuft, 0.07));
    PUT(.color = RAMP(both, C("#6f5f48"), C("#b9a98c"), C("#d6cab3")), .rough = MAYBE(NUM(0.6)), .mask = MAYBE(STEPS(PLUS(patch, edge), 0.555, 0.59)));
    // The back, and where it was cut.
    PUT(.color = ONE(d3(0.62, 0.56, 0.50)), .mask = MAYBE(BY(TIMES(STEPS(PLUS(ABS(AXIS(1)), OFF(CLOUD(0.2, 0.5, 13), 0.06)), 0.09, 0.), STEPS(ABS(AXIS(0)), x, x * 0.7)), 0.6)), .multiply = true);
    PUT(.color = ONE(d3(0.70, 0.62, 0.52)), .mask = MAYBE(BY(STEPS(CLOUD(0.4, 0.6, 14 + l->seed), 0.5, 0.8), 0.4)), .multiply = true);
    return v;
}
