// Endless tracks as games have them: each link a stiff piece on a bone of its own, so that the engine may roll them as fast as it
// likes. A link's bone stands at its first pin and the next link's at its other, so the way of the whole belt can be read from the bones.
#include "vehicle/roll.h"

Tracks track_new(Mem *mem, D3s *discs, size_t loose, double pitch, double wide, double x, Link kind, const char *parent) {
    double was = AT(*discs, loose).c[0], lo = -pitch, hi = pitch;
    Bow way = bow_belt(mem, *discs);
    size_t n = place(round(way.all / pitch));
    // Moved out it is longer, on whichever end it is.
    double out = was < 0. ? -1. : 1.;
    for (int i = 0; i < 40; i++) {
        double m = (lo + hi) / 2.;
        AT(*discs, loose).c[0] = was + out * m;
        way = bow_belt(mem, *discs);
        if (way.all < pitch * (double)n) lo = m; else hi = m;
    }
    // Between what carries it, it hangs.
    for (size_t i = 0; i < way.of.n; i++) { Arc *a = &AT(way.of, i); if (a->r == 0. && a->b.c[0] < a->a.c[0]) a->sag = within((a->long_ - 0.45) * 0.03, 0., 0.05); }
    return (Tracks){way, way.all / (double)n, wide, x, n, kind, parent};
}

/// Cast and rubber padded: two feet with a gap for the horn that keeps it under the wheels.
static void cast_link(Craft *b, const char *bone, Stand f, double p, double w) {
    Mem *mem = b->mem;
    Shell *s = craft_on(b, bone, STEEL);
    double half = w / 2., l = p * 0.40;
    FOR(double, d, -1., 1.) {
        double x0 = d < 0. ? -half + 0.035 : 0.045, x1 = d < 0. ? -0.045 : half - 0.035;
        shell_block(s, f, d3(x0, -l, -0.022), d3(x1, l, 0.020), 0.007);
        shell_block(craft_on(b, bone, RUBBER), f, d3(x0 + 0.02, -l * 0.86, 0.014), d3(x1 - 0.02, l * 0.86, 0.040), 0.006);
        // What joins it to the next, over the pins' ends.
        shell_block(s, stand_move(f, d3(0., p / 2., 0.)), d3(d < 0. ? -half : half - 0.042, -p * 0.36, -0.026), d3(d < 0. ? -half + 0.042 : half, p * 0.36, 0.026), 0.008);
    }
    shell_block(s, stand_move(f, d3(0., p / 2., 0.)), d3(-0.036, -p * 0.36, -0.024), d3(0.036, p * 0.36, 0.024), 0.);
    FOR(double, y, -p / 2. + p * 0.17, p / 2. - p * 0.17) shell_rod(s, stand_of(f, d3(-half + 0.02, y, 0.)), stand_of(f, d3(half - 0.02, y, 0.)), 0.013, 5);
    // The horn.
    Rings rings = {0};
    FOR(D3, q, {{0.034, 0.055, -0.018}}, {{0.026, 0.044, -0.072}}, {{0.012, 0.022, -0.098}}) {
        Stand g = stand_move(f, d3(0., p / 2., 0.));
        PUSH(mem, rings, KEPT(mem, D3s, stand_of(g, d3(-q.c[0], q.c[1], q.c[2])), stand_of(g, d3(q.c[0], q.c[1], q.c[2])), stand_of(g, d3(q.c[0], -q.c[1], q.c[2])), stand_of(g, d3(-q.c[0], -q.c[1], q.c[2]))));
    }
    shell_loft(s, rings, true, true, true);
}
/// A plate with three ribs across it on two bars of a chain, as diggers and bulldozers have them.
static void plate_link(Craft *b, const char *bone, Stand f, double p, double w) {
    Shell *s = craft_on(b, bone, STEEL);
    // Drawn from its side, (along, out), and laid across: each plate's lip lies over the next one's edge.
    double l = p / 2.;
    Stand side = {f.o, f.y, f.z, f.x};
    shell_slab(s, side, THE(D2s, {{-l + 0.006, 0.030}}, {{l + 0.004, 0.030}}, {{l + 0.014, 0.040}}, {{l + 0.006, 0.043}}, {{l * 0.80, 0.043}}, {{l * 0.76, 0.066}}, {{l * 0.66, 0.066}}, {{l * 0.60, 0.043}},
        {{l * 0.10, 0.043}}, {{l * 0.05, 0.066}}, {{-l * 0.05, 0.066}}, {{-l * 0.10, 0.043}}, {{-l * 0.60, 0.043}}, {{-l * 0.66, 0.066}}, {{-l * 0.76, 0.066}}, {{-l * 0.80, 0.043}}, {{-l + 0.006, 0.043}}), -w / 2., w / 2., 0.);
    FOR(double, x, -1., 1.) {
        shell_slab(s, stand_move(side, d3(0., 0., x * 0.085)), THE(D2s, {{-l - 0.028, -0.022}}, {{-l * 0.35, -0.042}}, {{l * 0.35, -0.042}}, {{l + 0.002, -0.030}}, {{l + 0.026, 0.}}, {{l * 0.8, 0.031}}, {{-l * 0.9, 0.031}}, {{-l - 0.030, 0.012}}),
            -0.016 + 0.006 * x, 0.016 + 0.006 * x, 0.004);
        FOR(double, y, -0.35, 0.35) shell_stud(s, stand_of(f, d3(x * 0.085, y * p, 0.043)), f.z, 0.011, 6);
    }
    shell_rod(s, stand_of(f, d3(-0.125, -l, 0.)), stand_of(f, d3(0.125, -l, 0.)), 0.021, 8);
}

void track_lay(Craft *half, const Tracks *t) {
    for (size_t i = 0; i < t->n; i++) {
        D2 a = bow_at(&t->way, t->pitch * (double)i), c = bow_at(&t->way, t->pitch * (double)(i + 1));
        D3 pin = d3(t->x, a.c[0], a.c[1]), next = d3(t->x, c.c[0], c.c[1]), y = dunit(dsub(next, pin)), z = d3(0., y.c[2], -y.c[1]);
        const char *bone = craft_name(half->mem, "track_%02zu_l", i + 1);
        craft_bone(half, bone, t->parent, pin, d3(1., 0., 0.));
        Stand f = {dlerp(pin, next, 0.5), dcross(y, z), y, z};
        if (t->kind == LINK_TANK) cast_link(half, bone, f, t->pitch, t->wide); else plate_link(half, bone, f, t->pitch, t->wide);
    }
}

void track_sprocket(Craft *b, const char *bone, D3 at, double r, size_t teeth, double apart, double pin) {
    Mem *mem = b->mem;
    Stand f = stand_axle(at);
    D2s o = {0};
    double step = TAU / (double)teeth, inn = r - 0.032, out = r + 0.030;
    for (size_t i = 0; i < teeth; i++) {
        double a = pin + step * (double)i;                                    // a pin lies in the middle of each hollow
        FOR(D2, q, {{-0.20, 0.}}, {{0., -0.006}}, {{0.20, 0.}}, {{0.42, 1.}}, {{0.58, 1.}}) {
            double x = mix(inn, out, q.c[1]), t = a + step * q.c[0];
            PUSH(mem, o, d2(x * cos(t), x * sin(t)));
        }
    }
    FOR(double, x, -apart / 2., apart / 2.) shell_slab(craft_on(b, bone, STEEL), f, o, x - 0.018, x + 0.018, 0.004);
    size_t n = craft_sides(b, 32, 8);
    double h = apart / 2.;
    shell_turned(craft_on(b, bone, PAINT), f, THE(D2s, {{r * 0.30, -h - 0.05}}, {{r * 0.72, -h - 0.018}}, {{r * 0.72, h + 0.018}}, {{r * 0.62, h + 0.030}}, {{r * 0.52, h + 0.026}}, {{r * 0.44, h + 0.055}}, {{r * 0.40, h + 0.075}},
        {{0., h + 0.080}}), n);
    for (size_t i = 0; i < teeth; i++) {
        double a = step * (double)i;
        shell_stud(craft_on(b, bone, STEEL), stand_of(f, d3(r * 0.80 * cos(a), r * 0.80 * sin(a), h + 0.018)), f.z, 0.012, 6);
    }
}

void track_wheel(Craft *b, const char *bone, D3 at, double r, double wide, double gap, bool rubber, Stuff of) {
    Stand f = stand_axle(at);
    size_t n = craft_sides(b, 36, 4);
    double band = rubber ? r * 0.12 : 0.004, w = (wide - gap) / 2., x = (wide + gap) / 4., q = r - band;
    FOR(double, d, -1., 1.) {
        Stand g = stand_move(f, d3(0., 0., d * x));
        double h = w / 2.;
        // Its dish looks out on both sides.
        if (d > 0.) shell_turned(craft_on(b, bone, of), g, THE(D2s, {{r * 0.22, -h * 0.6}}, {{q - 0.02, -h * 0.8}}, {{q, -h}}, {{q, h}}, {{q - 0.022, h}}, {{q - 0.034, h * 0.45}}, {{r * 0.52, -h * 0.05}}, {{r * 0.40, h * 0.30}}, {{r * 0.30, h * 0.34}},
            {{r * 0.27, h * 1.05}}, {{r * 0.22, h * 1.18}}, {{0., h * 1.20}}), n);
        else shell_turned(craft_on(b, bone, of), g, THE(D2s, {{r * 0.25, -h * 0.5}}, {{r * 0.52, h * 0.05}}, {{q - 0.034, -h * 0.45}}, {{q - 0.022, -h}}, {{q, -h}}, {{q, h}}, {{q - 0.02, h * 0.8}}, {{r * 0.22, h * 0.6}}), n);
        if (rubber) shell_hoop(craft_on(b, bone, RUBBER), g, THE(D2s, {{q - 0.004, -h * 0.94}}, {{r - 0.010, -h * 0.96}}, {{r, -h * 0.82}}, {{r, h * 0.82}}, {{r - 0.010, h * 0.96}}, {{q - 0.004, h * 0.94}}), n);
    }
    if (gap > 0.) shell_rod(craft_on(b, bone, STEEL), stand_of(f, d3(0., 0., -x)), stand_of(f, d3(0., 0., x)), r * 0.24, n / 2);
    for (size_t i = 0; i < 8; i++) {
        double a = TAU * (double)i / 8.;
        shell_stud(craft_on(b, bone, STEEL), stand_of(f, d3(r * 0.345 * cos(a), r * 0.345 * sin(a), x + w / 2. * 0.32)), f.z, r * 0.034, 6);
    }
}

// ---- rolled
static double at_half(double a, double b, double c, double d) { return (9. * (b + c) - a - d) / 16.; }
void track_run(Clips *k, const char *side, double seconds, int links) {
    D3s pins = {0};
    for (;;) {
        const VehicleBone *b = moves_bone(k, craft_name(k->mem, "track_%02zu_%s", pins.n + 1, side));
        if (!b) break;
        PUSH(k->mem, pins, b->at);
    }
    size_t n = pins.n;
    if (n < 4 || !links) return;
    int by = links < 0 ? -1 : 1;
    size_t half = place(fabs((double)links)) * 2;
    // Half way between two pins the belt is where the curve through four of them is, for on a wheel it is no straight line.
    D3s way = {0};
    for (size_t i = 0; i < n; i++) {
        D3 b = AT(pins, i), m;
        for (int c = 0; c < 3; c++) m.c[c] = at_half(AT(pins, (i + n - 1) % n).c[c], b.c[c], AT(pins, (i + 1) % n).c[c], AT(pins, (i + 2) % n).c[c]);
        PUSH(k->mem, way, b);
        PUSH(k->mem, way, m);
    }
    size_t all = way.n;
    for (size_t i = 0; i < n; i++) {
        RKeyAts keys = {0};
        double first = 0., was = 0.;
        D3 from = AT(pins, i);
        for (size_t j = 0; j <= half; j++) {
            size_t p = (i * 2 + (by > 0 ? j : all * half - j)) % all;
            D3 a = AT(way, p), c = AT(way, (p + 2) % all);
            double t = degrees(atan2(c.c[2] - a.c[2], c.c[1] - a.c[1]));
            if (!j) first = was = t;
            // It turns on and on: no key is told half a turn from the last.
            t -= 360. * round((t - was) / 360.);
            was = t;
            PUSH(k->mem, keys, ((RKeyAt){.t = seconds * (double)j / (double)half, .rot = {true, d3(t - first, 0., 0.)}, .at = {true, dsub(a, from)}, .ease = EASE_LINEAR}));
        }
        moves_keys(k, craft_name(k->mem, "track_%02zu_%s", i + 1, side), keys);
    }
}
