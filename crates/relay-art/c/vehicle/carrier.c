// An armoured carrier on six wheels: a hull of flat plates welded and bolted together, a turret that turns, a gun that
// lifts, hatches, a ramp at the back, and all that is hung on such a thing.
// The C of src/vehicle/armour.rs.
#include <float.h>
#include "vehicle/roll.h"

typedef struct { Stand a; D2s b; } Tup1;
typedef struct { size_t a; double b; } Tup2;
typedef struct { D2 a; D2 b; } Tup3;
typedef struct { const char *a; double b; } Tup4;
typedef struct { const char *a; double b; double c; double d; } Tup5;
/// Its parts on other bones let go.
static void only_on(Craft *k, const char *bone) {
    Parts kept = {0};
    EACH(PartAt, p, k->parts) if (craft_is(p->bone, bone)) PUSH(k->mem, kept, p);
    k->parts = kept;
}
/// The hull's outline across it at a place along it: (out, up) from its keel to its roof, left half.
typedef struct { double y; D2s at; } Rib;
LIST(Rib, Ribs);

/// From the middle of its belly up: its lower sides stand upright, so that wheels and springs have room beside them, and go out over the wheels.
static Ribs ribs(Mem *mem) {
    return KEPT(mem, Ribs, {.y = -3.30, .at = KEPT(mem, D2s, {{0., 0.98}}, {{0.98, 0.98}}, {{0.991, 1.110}}, {{1.12, 1.12}}, {{1.02, 1.20}}, {{0., 1.20}})},
        {.y = -2.62, .at = KEPT(mem, D2s, {{0., 0.55}}, {{0.70, 0.55}}, {{0.747, 1.12}}, {{1.28, 1.16}}, {{1.10, 1.50}}, {{0., 1.50}})},
        {.y = -1.30, .at = KEPT(mem, D2s, {{0., 0.50}}, {{0.70, 0.50}}, {{0.755, 1.16}}, {{1.36, 1.18}}, {{1.08, 1.98}}, {{0., 1.98}})},
        {.y = 2.85, .at = KEPT(mem, D2s, {{0., 0.50}}, {{0.70, 0.50}}, {{0.755, 1.16}}, {{1.36, 1.18}}, {{1.08, 2.02}}, {{0., 2.02}})},
        {.y = 3.12, .at = KEPT(mem, D2s, {{0., 0.70}}, {{0.717, 0.70}}, {{0.756, 1.162}}, {{1.30, 1.18}}, {{1.05, 1.98}}, {{0., 1.98}})});
}

typedef struct { Ribs r; } FaceP;
static D3 face_p(const FaceP *me, size_t i, size_t k) { return d3(AT(AT(me->r, i).at, k).c[0], AT(me->r, i).y, AT(AT(me->r, i).at, k).c[1]); }

/// A face of the hull on the left between two ribs and two of their corners, as a frame with its outline on it.
static Tup1 face(Mem *mem, Ribs r, size_t i, size_t k) {
    FaceP p = {r};
    D3s c = KEPT(mem, D3s, face_p(&p, i, k), face_p(&p, i + 1, k), face_p(&p, i + 1, k + 1), face_p(&p, i, k + 1));
    D3 n = dunit(dcross(dsub(AT(c, 2), AT(c, 0)), dsub(AT(c, 3), AT(c, 1))));
    D3 o = dmul(dadd(dadd(AT(c, 0), AT(c, 1)), dadd(AT(c, 2), AT(c, 3))), 0.25);
    Stand f = stand_along(o, n, d3(0., 1., 0.));
    D2s o2 = {0};
    EACH(D3, q, c) { D3 d = dsub(q, o); PUSH(mem, o2, d2(ddot(d, f.x), ddot(d, f.y))); }
    return (Tup1){f, o2};
}

static D3 shrink_skin(const void *of, D2 q) { (void)of; return d3(q.c[0], q.c[1], 0.); }

static D2s shrink(Mem *mem, D2s o, double by) { return car_drawn_in(mem, (Surf){shrink_skin, NULL}, o, by); }

/// A plate of armour on a face, with bolts round it.
static void applique(Craft *b, const char *bone, Stand f, D2s o, double t, double bolts) {
    Mem *mem = b->mem;
    shell_slab(craft_on(b, bone, PAINT), f, o, 0.004, t, 0.008);
    if (bolts <= 0.) return;
    D2s l = drawn_walked(mem, shrink(mem, o, 0.045), bolts);
    Shell *s = craft_on(b, bone, PAINT);
    EACH(D2, q, l) shell_stud(s, stand_of(f, d3(q.c[0], q.c[1], t)), f.z, 0.0135, 6);
}

/// A lid on a hinge: round or square, with its handle and hinges.
static void hatch(Craft *b, const char *bone, Stand f, double r, bool round_) {
    Mem *mem = b->mem;
    D2s o = round_ ? drawn_disc(mem, 0., 0., r, 24) : drawn_boxed(mem, -r, -r * 0.85, r, r * 0.85, r * 0.25);
    shell_slab(craft_on(b, bone, PAINT), f, o, 0.012, 0.045, 0.010);
    D2s o2 = {0};
    EACH(D2, q, o) PUSH(mem, o2, d2(q.c[0] * 0.70, q.c[1] * 0.70));
    shell_slab(craft_on(b, bone, PAINT), f, o2, 0.04, 0.056, 0.006);
    Shell *s = craft_on(b, bone, STEEL);
    FOR(double, x, -0.5, 0.5) {
        double edge = r * (round_ ? 0.98 : 0.87);
        shell_rod(s, stand_of(f, d3(x * r - 0.05, edge, 0.040)), stand_of(f, d3(x * r + 0.05, edge, 0.040)), 0.022, 10);
    }
    shell_tube(s, drawn_curve(mem, THE(D3s, stand_of(f, d3(-0.09, -r * 0.45, 0.05)), stand_of(f, d3(-0.08, -r * 0.45, 0.085)),
        stand_of(f, d3(0.08, -r * 0.45, 0.085)), stand_of(f, d3(0.09, -r * 0.45, 0.05))), 3), 0.009, 6);
    craft_on(b, "chassis", STEEL);
}

static double carrier_by(const void *of, double t) { (void)of; return 0.011 + 0.0025 * sin(t * 900.); }

typedef struct { Mem *mem; D3 o3; } CarrierHalf;
static D3s carrier_half(const CarrierHalf *me, double z, double k) {
    D3s ring = {0};
    FOR(D2, q, {{0.30, -0.98}}, {{0.62, -0.66}}, {{0.78, 0.10}}, {{0.70, 0.86}}, {{0.34, 1.10}}, {{-0.34, 1.10}}, {{-0.70, 0.86}}, {{-0.78, 0.10}},
        {{-0.62, -0.66}}, {{-0.30, -0.98}}) {
        PUSH(me->mem, ring, d3(q.c[0] * k, me->o3.c[1] + q.c[1] * k, me->o3.c[2] + z));
    }
    return ring;
}

typedef struct { const CarrierHalf *half2; } CarrierRing;
static D3 carrier_ring(const CarrierRing *me, double z, double k, size_t i) { D3s l = carrier_half(me->half2, z, k); return AT(l, i); }

static double carrier_by2(const void *of, double t) { (void)of; return 0.006 - 0.0035 * t; }

void carrier_carrier(Craft *b) {
    Mem *mem = b->mem;
    const char *c = "chassis";
    craft_bone(b, c, "root", d3(0., 0., 0.85), d3(0., 0., 1.));
    Ribs r = ribs(mem);
    // ---- the hull itself, flat faces with rounded corners between them
    for (size_t i = 0; i < r.n - 1; i++) {
        for (size_t k = 0; k < 5; k++) {
            Tup1 l = face(mem, r, i, k);
            Stand f = l.a;
            D2s o = l.b;
            shell_slab(craft_on(b, c, PAINT), f, o, -0.05, 0., 0.006);
            Shell k2 = (Shell){.mem = mem};
            shell_slab(&k2, f, o, -0.05, 0., 0.006);
            Shell k3 = shell_other_side(&k2);
            shell_add(craft_on(b, c, PAINT), &k3);
        }
    }
    // Welds along its long corners.
    for (size_t k = 1; k < 5; k++) {
        D3s line = {0};
        EACH(Rib, r2, r) PUSH(mem, line, d3(AT(r2.at, k).c[0], r2.y, AT(r2.at, k).c[1]));
        D3s l = carrier_walked3(mem, line, 0.05);
        Shell s = (Shell){.mem = mem};
        shell_tube_by(&s, l, (Along){carrier_by, NULL}, 6);
        Shell o = shell_other_side(&s);
        shell_add(craft_on(b, c, PAINT), &s);
        shell_add(craft_on(b, c, PAINT), &o);
    }
    FOR(Tup2, k2, {0, 1.}, {4, -1.}) {
        size_t i2 = k2.a;
        double z = k2.b;
        // Its nose and its back.
        D2s o = {0}, l = AT(r, i2).at, l2 = AT(r, i2).at;
        EACH(D2, q, l) PUSH(mem, o, d2(q.c[0], q.c[1]));
        for (size_t j = l2.n; j--;) { D2 q2 = AT(l2, j); PUSH(mem, o, d2(-q2.c[0], q2.c[1])); }
        o = car_dedup(mem, o);
        Stand f = (Stand){d3(0., AT(r, i2).y, 0.), d3(z, 0., 0.), d3(0., 0., 1.), d3(0., -z, 0.)};
        shell_slab(craft_on(b, c, PAINT), f, o, -0.05, 0., 0.006);
    }
    Craft *half = craft_half(b);
    // Slabs of more armour on its upper sides and its belly's slope.
    Tup1 l = face(mem, r, 2, 3);
    Stand f = l.a;
    D2s o = l.b;
    Tup3 x = (Tup3){d2(DBL_MAX, DBL_MAX), d2(-DBL_MAX, -DBL_MAX)};
    EACH(D2, q, o) {
        D2 l2 = x.a, h = x.b;
        x = (Tup3){d2(least(l2.c[0], q.c[0]), least(l2.c[1], q.c[1])), d2(most(h.c[0], q.c[0]), most(h.c[1], q.c[1]))};
    }
    D2 lo = x.a, hi = x.b;
    size_t n = 5;
    for (size_t i2 = 0; i2 < n; i2++) {
        double x0 = mix(lo.c[0], hi.c[0], (double)i2 / (double)n) + 0.018, x1 = mix(lo.c[0], hi.c[0], (double)(i2 + 1) / (double)n) - 0.018;
        applique(half, c, f, THE(D2s, {{x0, lo.c[1] + 0.07}}, {{x1, lo.c[1] + 0.07}}, {{x1, hi.c[1] - 0.10}}, {{x0, hi.c[1] - 0.10}}), 0.055, 0.20);
    }
    Tup1 l2 = face(mem, r, 1, 3);
    Stand f2 = l2.a;
    D2s o2 = l2.b;
    applique(half, c, f2, shrink(mem, o2, 0.07), 0.045, 0.22);
    // A sponson along it over the wheels, with bins that open.
    Reals y = KEPT(mem, Reals, -2.45, -1.15, -0.05, 1.10, 2.25, 2.95);
    for (size_t w = 0; w < y.n - 1; w++) {
        double y0 = AT(y, w) + 0.015, y1 = AT(y, w + 1) - 0.015;
        shell_slab(craft_on(half, c, PAINT), (Stand){d3(0., 0., 0.), d3(1., 0., 0.), d3(0., 0., 1.), d3(0., -1., 0.)},
            THE(D2s, {{1.20, 1.09}}, {{1.46, 1.13}}, {{1.47, 1.34}}, {{1.40, 1.40}}, {{1.20, 1.36}}), -y1, -y0, 0.012);
        Shell *s = craft_on(half, c, STEEL);
        FOR(double, t, 0.25, 0.75) {
            double y2 = mix(y0, y1, t);
            shell_block(s, stand_at(d3(1.47, y2, 1.20)), d3(-0.004, -0.030, -0.030), d3(0.012, 0.030, 0.045), 0.004);
            shell_rod(s, d3(1.478, y2 - 0.022, 1.255), d3(1.478, y2 + 0.022, 1.255), 0.007, 8);
        }
    }
    // Mudguards bent down at both ends.
    shell_slab(craft_on(half, c, RUBBER), (Stand){d3(1.10, 0., 0.), d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)},
        THE(D2s, {{-2.39, 1.14}}, {{-2.47, 1.13}}, {{-2.78, 1.02}}, {{-2.92, 0.80}}, {{-2.90, 0.79}}, {{-2.75, 1.00}}, {{-2.47, 1.10}}, {{-2.39, 1.11}}), 0., 0.36, 0.);
    shell_slab(craft_on(half, c, RUBBER), (Stand){d3(1.02, 0., 0.), d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)},
        THE(D2s, {{2.88, 1.13}}, {{2.95, 1.12}}, {{3.10, 0.98}}, {{3.135, 0.62}}, {{3.12, 0.62}}, {{3.07, 0.96}}, {{2.95, 1.09}}, {{2.88, 1.10}}), 0., 0.42, 0.);
    // Lamps in cages, hooks, a mirror.
    f2 = stand_along(d3(0.86, -3.02, 1.42), d3(0., -1., 0.12), d3(1., 0., 0.));
    shell_block(craft_on(half, c, PAINT), f2, d3(-0.13, -0.10, -0.16), d3(0.13, 0.10, -0.01), 0.015);
    gear_bowl(half, c, stand_move(f2, d3(-0.045, 0., 0.008)), 0.062, LAMP);
    gear_bowl(half, c, stand_move(f2, d3(0.080, 0., 0.008)), 0.036, AMBER);
    FOR(double, x2, -0.12, -0.04, 0.04, 0.12) {
        shell_tube(craft_on(half, c, STEEL), drawn_curve(mem, THE(D3s, stand_of(f2, d3(x2, -0.10, 0.)), stand_of(f2, d3(x2, -0.09, 0.05)),
            stand_of(f2, d3(x2, 0.09, 0.05)), stand_of(f2, d3(x2, 0.10, 0.))), 3), 0.006, 6);
    }
    shell_tube(craft_on(half, c, STEEL), THE(D3s, stand_of(f2, d3(-0.13, 0., 0.052)), stand_of(f2, d3(0.13, 0., 0.052))), 0.006, 6);
    D3 hook = d3(0.62, -3.30, 1.05);
    shell_block(craft_on(half, c, STEEL), stand_at(hook), d3(-0.05, -0.02, -0.06), d3(0.05, 0.02, 0.06), 0.01);
    D3s ring = {0};
    for (size_t i3 = 0; i3 <= 10; i3++) {
        double a = (double)i3 / 10. * PI;
        PUSH(mem, ring, d3(0.62, -3.32 - 0.085 * sin(a), 1.05 + 0.045 * cos(a)));
    }
    shell_swept(craft_on(half, c, STEEL), ring, drawn_disc(mem, 0., 0., 0.016, 8), d3(1., 0., 0.), false);
    shell_tube(craft_on(half, c, STEEL), drawn_curve(mem, THE(D3s, {{1.10, -1.95, 1.62}}, {{1.30, -2.10, 1.66}}, {{1.44, -2.15, 1.78}}), 4), 0.013, 8);
    shell_block(craft_on(half, c, TRIM), stand_turn(stand_at(d3(1.46, -2.15, 1.88)), 2, -12.), d3(-0.10, -0.03, -0.15), d3(0.10, 0.02, 0.15), 0.02);
    shell_block(craft_on(half, c, METAL), stand_turn(stand_at(d3(1.46, -2.15, 1.88)), 2, -12.), d3(-0.085, 0.018, -0.135), d3(0.085, 0.024, 0.135),
        0.004);
    // Red lamps at the back, a can on its rack, a tow rope along the side.
    f2 = (Stand){d3(1.10, 3.13, 1.55), d3(-1., 0., 0.), d3(0., 0., 1.), d3(0., 1., 0.)};
    shell_block(craft_on(half, c, PAINT), f2, d3(-0.07, -0.13, -0.02), d3(0.07, 0.13, 0.05), 0.012);
    shell_turned(craft_on(half, c, RED), stand_move(f2, d3(0., 0.055, 0.05)), THE(D2s, {{0.045, 0.}}, {{0.045, 0.018}}, {{0.03, 0.026}}, {{0.,
        0.028}}), 16);
    shell_turned(craft_on(half, c, AMBER), stand_move(f2, d3(0., -0.055, 0.05)), THE(D2s, {{0.036, 0.}}, {{0.036, 0.016}}, {{0.02, 0.022}}, {{0.,
        0.024}}), 16);
    carrier_jerry(half, c, (Stand){d3(0.80, 3.16, 0.86), d3(1., 0., 0.), d3(0., 1., 0.), d3(0., 0., 1.)});
    craft_pair(b, half);
    // A trim vane folded on its bow, and a rope hung there.
    Stand f3 = face(mem, r, 0, 4).a, f4 = (Stand){d3(0., f3.o.c[1], f3.o.c[2]), f3.x, f3.y, f3.z};
    Stand g = stand_along(d3(0., -2.96, 1.35), dcross(d3(1., 0., 0.), dsub(d3(0., -2.62, 1.50), d3(0., -3.30, 1.20))), d3(1., 0., 0.));
    shell_slab(craft_on(b, c, PAINT), g, drawn_boxed(mem, -0.62, -0.26, 0.62, 0.26, 0.04), 0.012, 0.035, 0.008);
    FOR(double, x3, -0.45, 0., 0.45) shell_block(craft_on(b, c, PAINT), g, d3(x3 - 0.02, -0.25, 0.03), d3(x3 + 0.02, 0.25, 0.052), 0.006);
    shell_tube(craft_on(b, c, ROPE), drawn_curve(mem, THE(D3s, {{-0.60, -3.33, 1.10}}, {{-0.3, -3.36, 1.0}}, {{0., -3.36, 0.96}}, {{0.3, -3.36, 1.0}},
        {{0.60, -3.33, 1.10}}), 5), 0.016, 8);
    // Glacis: the driver's window blocks and his hatch.
    g = stand_along(d3(0., -1.96, 1.745), dcross(d3(1., 0., 0.), dsub(d3(0., -1.30, 1.98), d3(0., -2.62, 1.50))), d3(1., 0., 0.));
    FOR(double, x4, -0.52, 0.52) {
        FOR(double, k3, -1., 0., 1.) {
            Stand f5 = stand_turn(stand_move(g, d3(x4 + k3 * 0.20, 0.20, 0.)), 2, -k3 * 16.);
            shell_block(craft_on(b, c, PAINT), f5, d3(-0.085, -0.05, 0.), d3(0.085, 0.10, 0.115), 0.014);
            shell_block(craft_on(b, c, GLASS), f5, d3(-0.066, -0.056, 0.030), d3(0.066, -0.046, 0.090), 0.003);
        }
        const char *n2 = x4 > 0. ? "hatch_driver" : "hatch_front";
        Stand f5 = stand_at(d3(x4, -0.92, 1.985));
        craft_bone(b, n2, c, d3(x4, -0.64, 2.02), d3(1., 0., 0.));
        shell_hoop(craft_on(b, c, STEEL), f5, THE(D2s, {{0.30, 0.}}, {{0.30, 0.03}}, {{0.27, 0.035}}, {{0.265, 0.}}), 28);
        hatch(b, n2, stand_move(f5, d3(0., 0., 0.025)), 0.27, true);
    }
    // ---- turret
    craft_bone(b, "turret", c, d3(0., 0.35, 2.02), d3(0., 0., 1.));
    D3 o3 = d3(0., 0.35, 2.02);
    const char *t = "turret";
    shell_hoop(craft_on(b, c, STEEL), stand_at(o3), THE(D2s, {{0.80, -0.03}}, {{0.80, 0.045}}, {{0.74, 0.05}}, {{0.70, 0.0}}), 40);
    CarrierHalf half2 = {mem, o3};
    shell_loft(craft_on(b, t, PAINT), THE(Rings, carrier_half(&half2, 0.05, 0.93), carrier_half(&half2, 0.07, 0.99), carrier_half(&half2, 0.09, 1.0),
        carrier_half(&half2, 0.42, 0.80), carrier_half(&half2, 0.44, 0.78)), true, true, true);
    // Plates on its cheeks and flanks.
    CarrierRing ring2 = {&half2};
    FOR(size_t, i4, 0, 1, 2, 3, 5, 6, 7, 8) {
        D3s q2 = KEPT(mem, D3s, carrier_ring(&ring2, 0.11, 0.99, i4), carrier_ring(&ring2, 0.11, 0.99, i4 + 1),
            carrier_ring(&ring2, 0.40, 0.812, i4 + 1), carrier_ring(&ring2, 0.40, 0.812, i4));
        D3 n2 = dunit(dcross(dsub(AT(q2, 2), AT(q2, 0)), dsub(AT(q2, 3), AT(q2, 1))));
        D3 m2 = dmul(dadd(dadd(AT(q2, 0), AT(q2, 1)), dadd(AT(q2, 2), AT(q2, 3))), 0.25);
        Stand f5 = stand_along(m2, n2, dsub(AT(q2, 1), AT(q2, 0)));
        D2s l3 = {0};
        EACH(D3, p, q2) { D3 d = dsub(p, m2); PUSH(mem, l3, d2(ddot(d, f5.x), ddot(d, f5.y))); }
        applique(b, t, f5, shrink(mem, l3, 0.025), 0.045, 0.16);
    }
    // The gun on trunnions in its mantlet.
    craft_bone(b, "gun", t, d3(0., -0.52, 2.27), d3(1., 0., 0.));
    g = (Stand){d3(0., -0.52, 2.27), d3(1., 0., 0.), d3(0., 0., 1.), d3(0., -1., 0.)};
    shell_slab(craft_on(b, "gun", PAINT), (Stand){g.o, d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)},
        THE(D2s, {{-0.44, -0.11}}, {{-0.50, 0.}}, {{-0.44, 0.13}}, {{-0.10, 0.17}}, {{0.05, 0.10}}, {{0.05, -0.12}}), -0.21, 0.21, 0.02);
    size_t n2 = craft_sides(b, 20, 4);
    shell_turned(craft_on(b, "gun", STEEL), g, THE(D2s, {{0.075, 0.42}}, {{0.075, 0.62}}, {{0.058, 0.66}}, {{0.050, 0.68}}, {{0.046, 1.35}},
        {{0.042, 1.36}}, {{0.038, 2.10}}, {{0.040, 2.11}}), n2);
    shell_hoop(craft_on(b, "gun", STEEL), g, THE(D2s, {{0.038, 2.10}}, {{0.062, 2.12}}, {{0.064, 2.16}}, {{0.050, 2.18}}, {{0.050, 2.22}},
        {{0.064, 2.24}}, {{0.064, 2.30}}, {{0.050, 2.32}}, {{0.050, 2.36}}, {{0.062, 2.38}}, {{0.058, 2.44}}, {{0.030, 2.44}}, {{0.028, 2.30}}), n2);
    shell_turned(craft_on(b, "gun", TRIM), g, THE(D2s, {{0.030, 2.30}}, {{0.030, 2.305}}, {{0., 2.306}}), 12);
    shell_turned(craft_on(b, "gun", STEEL), stand_move(g, d3(0.13, 0.03, 0.)), THE(D2s, {{0.028, 0.40}}, {{0.028, 0.60}}, {{0.016, 0.62}}, {{0.016,
        0.98}}, {{0.022, 0.99}}, {{0.022, 1.06}}), 12);
    craft_point(b, "muzzle", "gun", stand_of(g, d3(0., 0., 2.45)), d3(90., 0., 0.));
    // Sight, smoke pots, hatch with its ring of periscopes, aerials, a basket.
    shell_block(craft_on(b, t, PAINT), stand_at(d3(-0.42, -0.02, 2.46)), d3(-0.13, -0.17, 0.), d3(0.13, 0.17, 0.24), 0.025);
    shell_block(craft_on(b, t, GLASS), stand_at(d3(-0.42, -0.02, 2.46)), d3(-0.09, -0.182, 0.08), d3(0.09, -0.168, 0.20), 0.004);
    shell_block(craft_on(b, t, TRIM), stand_at(d3(-0.42, -0.02, 2.46)), d3(-0.105, -0.176, 0.065), d3(0.105, -0.165, 0.215), 0.004);
    f4 = stand_at(d3(0.26, 0.55, 2.46));
    shell_turned(craft_on(b, t, PAINT), f4, THE(D2s, {{0.36, 0.}}, {{0.36, 0.06}}, {{0.33, 0.08}}, {{0.30, 0.08}}, {{0.30, 0.02}}), 32);
    for (size_t i5 = 0; i5 < 7; i5++) {
        Stand g2 = stand_move(stand_turn(f4, 2, (double)i5 * 45. - 45.), d3(0., -0.335, 0.075));
        shell_block(craft_on(b, t, PAINT), g2, d3(-0.07, -0.04, -0.02), d3(0.07, 0.05, 0.06), 0.012);
        shell_block(craft_on(b, t, GLASS), g2, d3(-0.052, -0.046, 0.005), d3(0.052, -0.037, 0.046), 0.003);
    }
    craft_bone(b, "hatch_commander", t, d3(0.26, 0.86, 2.55), d3(1., 0., 0.));
    hatch(b, "hatch_commander", stand_move(f4, d3(0., 0., 0.075)), 0.275, true);
    FOR(double, s, -1., 1.) {
        for (size_t i6 = 0; i6 < 4; i6++) {
            Stand f5 = stand_along(d3(s * (0.66 + 0.02 * (double)i6), -0.44 + 0.115 * (double)i6, 2.40),
                d3(s * (0.55 + 0.1 * (double)i6), -0.75 + 0.12 * (double)i6, 0.55), d3(0., 0., 1.));
            shell_hoop(craft_on(b, t, STEEL), f5, THE(D2s, {{0.043, -0.02}}, {{0.043, 0.19}}, {{0.036, 0.195}}, {{0.035, 0.05}}), 14);
            shell_turned(craft_on(b, t, TRIM), f5, THE(D2s, {{0.036, 0.165}}, {{0.036, 0.17}}, {{0., 0.175}}), 12);
        }
        shell_block(craft_on(b, t, PAINT), stand_turn(stand_at(d3(s * 0.70, -0.27, 2.36)), 2, s * 8.), d3(-0.05, -0.24, -0.05), d3(0.05, 0.24, 0.03),
            0.012);
    }
    FOR(D3, p, {{-0.55, 1.12, 1.45}}, {{0.55, 1.12, 0.95}}) {
        double x5 = p.c[0], y2 = p.c[1], h = p.c[2];
        shell_turned(craft_on(b, t, TRIM), stand_at(d3(x5, y2, 2.40)), THE(D2s, {{0.045, 0.}}, {{0.045, 0.05}}, {{0.02, 0.09}}, {{0.018, 0.16}}), 12);
        shell_tube_by(craft_on(b, t, TRIM), THE(D3s, {{x5, y2, 2.55}}, {{x5, y2 + 0.01, 2.55 + h * 0.5}}, {{x5, y2 + 0.05, 2.55 + h}}),
            (Along){carrier_by2, NULL}, 6);
    }
    carrier_basket(b, t, d3(0., 1.48, 2.16), d3(0.58, 0.30, 0.28));
    // ---- roof: hatches for those it carries, an intake, tools
    Reals said = KEPT(mem, Reals, -0.45, 0.45);
    for (size_t i6 = 0; i6 < said.n; i6++) {
        double x5 = AT(said, i6);
        const char *n3 = craft_name(mem, "hatch_rear_%s", i6 == 1 ? "l" : "r");
        Stand f5 = (Stand){d3(x5, 2.30, 2.012), d3(0., 1., 0.), d3(-sign_of(x5), 0., 0.), d3(0., 0., 1.)};
        f5 = (Stand){f5.o, d3(0., -sign_of(x5), 0.), d3(sign_of(x5), 0., 0.), f5.z};
        craft_bone(b, n3, c, d3(x5 + 0.36 * sign_of(x5), 2.30, 2.05), d3(0., 1., 0.));
        Craft k3 = craft_new(mem, b->coarse);
        hatch(&k3, n3, f5, 0.36, false);
        only_on(&k3, n3);
        craft_put(b, &k3, HERE, d3(1., 1., 1.));
    }
    f4 = stand_at(d3(0., -0.92, 1.99));
    shell_block(craft_on(b, c, PAINT), f4, d3(-0.20, -0.22, 0.), d3(0.20, 0.22, 0.05), 0.012);
    for (size_t i7 = 0; i7 < 9; i7++) {
        shell_block(craft_on(b, c, STEEL), stand_turn(stand_move(f4, d3(0., -0.17 + 0.0425 * (double)i7, 0.055)), 0, 35.), d3(-0.17, -0.015, -0.002),
            d3(0.17, 0.015, 0.003), 0.001);
    }
    // ---- a ramp at the back, with a door in it
    craft_bone(b, "ramp", c, d3(0., 3.12, 0.78), d3(1., 0., 0.));
    f4 = (Stand){d3(0., 3.12, 0.), d3(-1., 0., 0.), d3(0., 0., 1.), d3(0., 1., 0.)};
    shell_slab(craft_on(b, "ramp", PAINT), f4, THE(D2s, {{-0.68, 0.80}}, {{0.68, 0.80}}, {{0.80, 1.20}}, {{0.68, 1.86}}, {{-0.68, 1.86}},
        {{-0.80, 1.20}}), 0.012, 0.065, 0.012);
    shell_slab(craft_on(b, "ramp", PAINT), f4, drawn_boxed(mem, -0.36, 0.95, 0.36, 1.74, 0.08), 0.06, 0.088, 0.010);
    FOR(double, z, 1.10, 1.58) {
        shell_rod(craft_on(b, "ramp", STEEL), d3(0.40, 3.21, z - 0.07), d3(0.40, 3.21, z + 0.07), 0.022, 10);
        shell_block(craft_on(b, "ramp", STEEL), stand_at(d3(0.33, 3.212, z)), d3(-0.08, -0.006, -0.035), d3(0.08, 0.008, 0.035), 0.004);
    }
    shell_tube(craft_on(b, "ramp", STEEL), drawn_curve(mem, THE(D3s, {{-0.28, 3.205, 1.28}}, {{-0.28, 3.26, 1.29}}, {{-0.28, 3.26, 1.44}},
        {{-0.28, 3.205, 1.45}}), 3), 0.011, 8);
    FOR(double, x5, -0.55, 0.55) shell_rod(craft_on(b, c, STEEL), d3(x5 - 0.10, 3.17, 0.77), d3(x5 + 0.10, 3.17, 0.77), 0.035, 12);
    // Exhaust with its heat shield along the right.
    Shell *s2 = craft_on(b, c, STEEL);
    shell_tube(s2, drawn_curve(mem, THE(D3s, {{-1.22, -1.05, 1.62}}, {{-1.36, -0.95, 1.60}}, {{-1.40, -0.75, 1.60}}, {{-1.40, 0.35, 1.60}},
        {{-1.42, 0.55, 1.63}}, {{-1.52, 0.70, 1.72}}), 5), 0.055, 12);
    shell_part_turned(craft_on(b, c, METAL), (Stand){d3(-1.40, -0.70, 1.60), d3(-1., 0., 0.), d3(0., 0., 1.), d3(0., 1., 0.)},
        THE(D2s, {{0.072, 0.}}, {{0.078, 0.01}}, {{0.078, 0.95}}, {{0.072, 0.96}}), 12, -100., 100.);
    // Tools strapped to its left.
    Shell *s3 = craft_on(b, c, WOOD);
    shell_tube(s3, THE(D3s, {{1.185, 0.10, 1.74}}, {{1.185, 1.25, 1.74}}), 0.017, 8);
    Shell *s4 = craft_on(b, c, STEEL);
    shell_slab(s4, (Stand){d3(1.19, 0.02, 1.74), d3(0., 1., 0.), d3(0.34, 0., 0.94), d3(0.94, 0., -0.34)},
        drawn_round(mem, THE(D3s, {{-0.26, -0.10, 0.06}}, {{0.08, -0.11, 0.02}}, {{0.12, 0., 0.0}}, {{0.08, 0.11, 0.02}}, {{-0.26, 0.10, 0.06}}),
        3), -0.004, 0.004, 0.001);
    FOR(double, y2, 0.35, 1.05) {
        shell_block(s4, stand_turn(stand_at(d3(1.18, y2, 1.74)), 1, 20.), d3(-0.03, -0.02, -0.035), d3(0.028, 0.02, 0.035), 0.005);
    }
    // ---- six wheels, each on its own arm
    Wheel w2 = (Wheel){.r = 0.56, .wide = 0.36, .rim = 0.275, .tread = TREAD_ROUGH, .kind = RIM_TRUCK, .disc = 0., .painted = true, .of = PAINT};
    Craft *half3 = craft_half(b);
    FOR(Tup4, k3, {"front_l", -1.86}, {"middle_l", -0.10}, {"rear_l", 1.95}) {
        const char *n3 = k3.a;
        double y3 = k3.b, x6 = 1.14, z2 = 0.56;
        const char *hub = craft_name(mem, "hub_%s", n3);
        craft_bone(half3, hub, c, d3(x6, y3, z2), d3(0., 0., 1.));
        craft_bone(half3, craft_name(mem, "wheel_%s", n3), hub, d3(x6, y3, z2), d3(1., 0., 0.));
        gear_wheel(half3, n3, d3(x6, y3, z2), w2, false);
        shell_turned(craft_on(half3, hub, STEEL), (Stand){d3(x6 - 0.16, y3, z2), d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)},
            THE(D2s, {{0.10, -0.12}}, {{0.17, -0.08}}, {{0.17, 0.04}}, {{0.10, 0.10}}), 16);
        Shell *s5 = craft_on(half3, c, STEEL);
        FOR(double, d, -0.19, 0.19) {
            FOR(D2, q2, {{0.60, 0.44}}, {{0.80, 0.70}}) {
                double z0 = q2.c[0], z1 = q2.c[1];
                shell_swept(s5, THE(D3s, {{0.62, y3 + d, z0}}, {{0.98, y3 + d * 0.3, z1}}), drawn_boxed(mem, -0.035, -0.022, 0.035, 0.022, 0.008),
                    d3(0., 0., 1.), false);
            }
        }
        Shell k4 = (Shell){.mem = mem};
        gear_strut(craft_on(half3, c, STEEL), &k4, d3(0.90, y3 + 0.10, 0.52), d3(0.85, y3 + 0.14, 1.10), 0.075, 0.012, 6.);
        shell_add(craft_on(half3, c, SECOND), &k4);
        shell_rod(craft_on(half3, c, STEEL), d3(0.60, y3, 0.60), d3(0.99, y3, 0.56), 0.035, 10);
    }
    craft_pair(b, half3);
    FOR(Tup5, k4, {"seat_driver", 0.52, -0.92, 1.35}, {"seat_commander", 0.26, 0.55, 1.65}, {"seat_gunner", -0.35, 0.40, 1.60}) {
        const char *n3 = k4.a;
        double x6 = k4.b, y3 = k4.c, z2 = k4.d;
        craft_point(b, n3, craft_is(n3, "seat_driver") ? c : t, d3(x6, y3, z2), d3(0., 0., 0.));
    }
}

D3s carrier_walked3(Mem *mem, D3s l, double step) {
    D3s out = {0};
    for (size_t w = 0; w < l.n - 1; w++) {
        size_t n = place(most(ceil(dlen(dsub(AT(l, w + 1), AT(l, w))) / step), 1.));
        for (size_t k = 0; k < n; k++) PUSH(mem, out, dlerp(AT(l, w), AT(l, w + 1), (double)k / (double)n));
    }
    PUSH(mem, out, LAST(l));
    return out;
}

/// A fuel can standing on a frame, its broad side along x, with straps round it.
void carrier_jerry(Craft *b, const char *bone, Stand f) {
    Mem *mem = b->mem;
    Stand g = (Stand){f.o, f.x, f.z, dmul(f.y, -1.)};
    D2s o = drawn_round(mem, THE(D3s, {{-0.17, 0., 0.03}}, {{0.17, 0., 0.03}}, {{0.17, 0.40, 0.03}}, {{0.06, 0.46, 0.03}}, {{-0.17, 0.46, 0.03}}), 3);
    shell_slab(craft_on(b, bone, SECOND), g, o, -0.17, -0.01, 0.018);
    Shell *s = craft_on(b, bone, SECOND);
    FOR(Tup3, k, {d2(-0.13, 0.06), d2(0.13, 0.40)}, {d2(0.13, 0.06), d2(-0.13, 0.40)}) {
        D2 a = k.a, c = k.b;
        shell_swept(s, THE(D3s, stand_of(g, d3(a.c[0], a.c[1], -0.172)), stand_of(g, d3(c.c[0], c.c[1], -0.172))),
            drawn_boxed(mem, -0.011, -0.006, 0.011, 0.006, 0.004), g.z, false);
    }
    FOR(double, x, -0.045, 0.02, 0.085) {
        shell_tube(s, drawn_curve(mem, THE(D3s, stand_of(g, d3(x - 0.10, 0.455, -0.09)), stand_of(g, d3(x - 0.09, 0.50, -0.09)),
            stand_of(g, d3(x + 0.01, 0.50, -0.09)), stand_of(g, d3(x + 0.02, 0.455, -0.09))), 2), 0.008, 6);
    }
    shell_turned(craft_on(b, bone, STEEL), (Stand){stand_of(g, d3(0.12, 0.425, -0.09)), g.z, g.x, g.y},
        THE(D2s, {{0.032, 0.}}, {{0.032, 0.035}}, {{0.026, 0.045}}, {{0., 0.046}}), 12);
    shell_block(craft_on(b, bone, STEEL), g, d3(-0.20, 0.14, -0.185), d3(0.20, 0.18, 0.), 0.004);
}

/// An open basket of rods.
void carrier_basket(Craft *b, const char *bone, D3 at, D3 s) {
    Mem *mem = b->mem;
    Shell *k = craft_on(b, bone, STEEL);
    FOR(double, z, 0., 0.5, 1.) {
        double z2 = at.c[2] + s.c[2] * z;
        D3s ring = {0};
        FOR(D3, q, {{-s.c[0], -s.c[1], 0.}}, {{s.c[0], -s.c[1], 0.}}, {{s.c[0], s.c[1], 0.}}, {{-s.c[0], s.c[1], 0.}}) {
            PUSH(mem, ring, d3(at.c[0] + q.c[0], at.c[1] + q.c[1], z2));
        }
        shell_swept(k, ring, drawn_disc(mem, 0., 0., 0.010, 6), d3(0., 0., 1.), true);
    }
    for (size_t i = 0; i < 7; i++) {
        double x = at.c[0] + mix(-s.c[0], s.c[0], (double)i / 6.);
        FOR(double, y, -s.c[1], s.c[1]) shell_tube(k, THE(D3s, {{x, at.c[1] + y, at.c[2]}}, {{x, at.c[1] + y, at.c[2] + s.c[2]}}), 0.008, 6);
        shell_tube(k, THE(D3s, {{x, at.c[1] - s.c[1], at.c[2]}}, {{x, at.c[1] + s.c[1], at.c[2]}}), 0.008, 6);
    }
    // What is stowed in it.
    gear_cushion(craft_on(b, bone, SEAT), stand_at(d3(at.c[0] - s.c[0] * 0.35, at.c[1], at.c[2] + s.c[2] * 0.55)),
        d3(s.c[0] * 1.1, s.c[1] * 1.7, s.c[2] * 1.05), 4., 16);
    shell_turned(craft_on(b, bone, SEAT), (Stand){d3(at.c[0] + s.c[0] * 0.32, at.c[1] - s.c[1] * 0.1, at.c[2] + s.c[2] * 0.42), d3(0., 1., 0.),
        d3(0., 0., 1.), d3(1., 0., 0.)}, THE(D2s, {{0.02, 0.}}, {{0.10, 0.004}}, {{0.115, 0.03}}, {{0.108, 0.10}}, {{0.118, 0.2}},
        {{0.112, s.c[0] * 0.55}}, {{0.02, s.c[0] * 0.58}}), 14);
}

// ---- for the tank (roll.h)
void carrier_hatch(Craft *b, const char *bone, Stand f, double r, bool round_) { hatch(b, bone, f, r, round_); }
void carrier_plate(Craft *b, const char *bone, Stand f, D2s o, double t, double bolts) { applique(b, bone, f, o, t, bolts); }
