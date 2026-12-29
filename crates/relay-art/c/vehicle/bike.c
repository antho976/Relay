// A motorbike: a cradle of tubes round a twin with fins, a tank, a fork that steers, an arm that swings.
// The C of src/vehicle/bike.rs.
#include "vehicle/parts.h"

typedef struct { const char *a; D3 b; double c; } Prong;
typedef struct { D3 a; double b; } Tup2;
/// All of one stuff that is on another.
static void all_of(Shell *to, const Craft *k, Stuff m) { EACH(PartAt, p, k->parts) if (p->of == m) shell_add(to, &p->s); }
static void no_bones(Craft *k) { k->bones.n = 0; }
static const D3 FRONT = {{0., -0.76, 0.325}};
static const D3 REAR = {{0., 0.70, 0.325}};

typedef struct { Mem *mem; } PodAt;
static D3 pod_at(const PodAt *me, D3s v, double t) {
    D3s c = drawn_curve(me->mem, v, 8);
    double x = t * (double)(c.n - 1);
    size_t i = place(floor(x)), i2 = c.n - 2, i3 = i < i2 ? i : i2;
    return dlerp(AT(c, i3), AT(c, i3 + 1), x - (double)i3);
}

typedef struct { double k; } PodE;
static double pod_e(const PodE *me, double x) { return sign_of(x) * pow(fabs(x), 2. / me->k); }

typedef struct { const PodAt *at; D3s p; D3s y; const PodE *e; } PodSkin;
static D3 pod_skin(const void *of, D2 at) {
    const PodSkin *me = of;
    double u = at.c[0], v = at.c[1], t = within(v, 0., 1.);
    D3 q = pod_at(me->at, me->p, t);
    double y = pod_at(me->at, me->y, t).c[0], a = u * TAU, top = q.c[1], foot = q.c[2];
    return d3(q.c[0] * pod_e(me->e, cos(a)), y, (top + foot) / 2. - (top - foot) / 2. * pod_e(me->e, sin(a)));
}

/// A shell over an upright middle line: at each place along it how wide, its top, its foot.
static void pod(Shell *s, D4s l, double k, size_t nu, size_t nv) {
    Mem *mem = s->mem;
    D3s p = {0};
    EACH(D4, q, l) PUSH(mem, p, d3(q.c[1], q.c[2], q.c[3]));
    D3s y = {0};
    EACH(D4, q2, l) PUSH(mem, y, d3(q2.c[0], 0., 0.));
    PodAt at = {mem};
    PodE e = {k};
    PodSkin of_ = {&at, p, y, &e};
    shell_grid(s, (Surf){pod_skin, &of_}, nu, nv, true);
    // Its two ends, shut.
    Rings rings = {0};
    FOR(double, v, 0., 1.) {
        D3s ring = {0};
        for (size_t i = 0; i < nu; i++) PUSH(mem, ring, pod_skin(&of_, d2((double)i / (double)nu, v)));
        PUSH(mem, rings, ring);
    }
    Shell ends = {.mem = mem};
    shell_loft(&ends, rings, true, true, true);
    ends.t = PART(ends.t, 2 * nu, ends.t.n);
    ends.soft = PART(ends.soft, 2 * nu, ends.soft.n);
    shell_add(s, &ends);
}

static D3 motorbike_pad(const void *of, D2 q) {
    (void)of;
    double y = q.c[0], z = q.c[1];
    double w = 0.158 - 0.9 * power(y + 0.17, 2) - 2.2 * power(z - 0.885, 2) - (y > -0.05 ? 0.16 * (y + 0.05) : 0.);
    return d3(w, y, z);
}

static D3 motorbike_s(const void *of, D2 q) { (void)of; return d3(0.118 + 0.018 * (1. - power((q.c[0] - 0.235) / 0.13, 2)), q.c[0], q.c[1]); }

static D2s motorbike_cut(const void *of, Mem *mem, double t) {
    (void)of;
    return drawn_boxed(mem, -0.015, -0.030 + 0.010 * t, 0.015, 0.030 - 0.010 * t, 0.007);
}

static void two(Craft *b, const char *name, D3 at, Wheel w);
static void sprocket(Shell *s, D3 at, double r, size_t teeth);
static void guard(Shell *s, D2 at, double r, double w, double a, double e, double lift);
static void engine(Craft *b);
static void front(Craft *b, D3 head, D3 rake);

void bike_motorbike(Craft *b) {
    Mem *mem = b->mem;
    const char *c = "chassis";
    craft_bone(b, c, "root", d3(0., 0., 0.50), d3(0., 0., 1.));
    size_t n = craft_sides(b, 12, 4);
    // ---- frame
    D3 head = d3(0., -0.455, 0.92), rake = dunit(d3(0., -0.40, -1.));
    Craft *half = craft_half(b);
    Shell *s = craft_on(half, c, TRIM);
    shell_tube(s, drawn_curve(mem, THE(D3s, {{0.012, -0.44, 0.90}}, {{0.055, -0.30, 0.86}}, {{0.115, -0.05, 0.80}}, {{0.125, 0.14, 0.70}},
        {{0.120, 0.235, 0.52}}, {{0.115, 0.22, 0.38}}), 6), 0.0165, n);
    shell_tube(s, drawn_curve(mem, THE(D3s, {{0.012, -0.425, 0.84}}, {{0.080, -0.355, 0.62}}, {{0.115, -0.30, 0.38}}, {{0.125, -0.20, 0.275}},
        {{0.125, 0.05, 0.262}}, {{0.120, 0.20, 0.31}}, {{0.115, 0.225, 0.40}}), 6), 0.0150, n);
    shell_tube(s, drawn_curve(mem, THE(D3s, {{0.118, 0.10, 0.725}}, {{0.105, 0.32, 0.755}}, {{0.090, 0.58, 0.800}}, {{0.055, 0.76, 0.825}}), 5),
        0.0125, n);
    shell_tube(s, drawn_curve(mem, THE(D3s, {{0.118, 0.215, 0.50}}, {{0.110, 0.36, 0.66}}, {{0.100, 0.47, 0.775}}), 4), 0.0110, n);
    // Pegs to stand on, levers.
    shell_block(craft_on(half, c, METAL), stand_at(d3(0.155, 0.13, 0.36)), d3(-0.02, -0.05, -0.035), d3(0.012, 0.03, 0.045), 0.006);
    shell_rod(craft_on(half, c, METAL), d3(0.165, 0.11, 0.345), d3(0.200, 0.11, 0.345), 0.010, 8);
    shell_turned(craft_on(half, c, RUBBER), (Stand){d3(0.200, 0.11, 0.345), d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)},
        THE(D2s, {{0.012, 0.}}, {{0.017, 0.004}}, {{0.017, 0.014}}, {{0.0145, 0.018}}, {{0.017, 0.022}}, {{0.017, 0.036}}, {{0.0145, 0.040}},
        {{0.017, 0.044}}, {{0.017, 0.060}}, {{0.013, 0.066}}), 12);
    shell_swept(craft_on(half, c, METAL), drawn_curve(mem, THE(D3s, {{0.170, 0.085, 0.330}}, {{0.185, 0.00, 0.315}}, {{0.178, -0.055, 0.325}}), 3),
        drawn_boxed(mem, -0.007, -0.005, 0.007, 0.005, 0.003), d3(0., 0., 1.), false);
    shell_rod(craft_on(half, c, RUBBER), d3(0.165, -0.058, 0.327), d3(0.210, -0.058, 0.327), 0.009, 8);
    shell_turned(craft_on(half, c, METAL), (Stand){d3(0.112, 0.225, 0.395), d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)},
        THE(D2s, {{0.034, -0.004}}, {{0.034, 0.010}}, {{0.026, 0.016}}, {{0.014, 0.016}}, {{0.012, 0.024}}, {{0., 0.025}}), 18);
    craft_pair(b, half);
    shell_turned(craft_on(b, c, TRIM), stand_along(dmad(head, rake, 0.085), dmul(rake, -1.), d3(1., 0., 0.)),
        THE(D2s, {{0.030, 0.}}, {{0.036, 0.004}}, {{0.036, 0.022}}, {{0.030, 0.026}}, {{0.030, 0.145}}, {{0.036, 0.149}}, {{0.036, 0.167}},
        {{0.030, 0.171}}), 20);
    // ---- tank and seat, a tail behind it
    size_t nu = craft_sides(b, 32, 4), nv = craft_sides(b, 24, 4);
    pod(craft_on(b, c, PAINT), THE(D4s, {{-0.405, 0.035, 0.925, 0.850}}, {{-0.385, 0.085, 0.965, 0.835}}, {{-0.30, 0.142, 0.995, 0.812}},
        {{-0.18, 0.158, 0.996, 0.800}}, {{-0.05, 0.142, 0.970, 0.790}}, {{0.05, 0.108, 0.920, 0.785}}, {{0.115, 0.078, 0.866, 0.785}},
        {{0.130, 0.035, 0.838, 0.800}}), 2.7, nu, nv);
    // Its seam, its cap, pads for the knees.
    Stand f = stand_along(d3(0., -0.205, 0.9945), d3(0., 0.02, 1.), d3(1., 0., 0.));
    shell_turned(craft_on(b, c, METAL), f, THE(D2s, {{0.041, -0.008}}, {{0.041, 0.003}}, {{0.036, 0.0075}}, {{0.030, 0.0075}}, {{0.028, 0.004}},
        {{0.014, 0.004}}, {{0.013, 0.007}}, {{0., 0.0075}}), 28);
    for (size_t i = 0; i < 6; i++) {
        double a = TAU * (double)i / 6.;
        shell_stud(craft_on(b, c, STEEL), stand_of(f, d3(0.0335 * cos(a), 0.0335 * sin(a), 0.0074)), f.z, 0.0026, 6);
    }
    Craft *half2 = craft_half(b);
    shell_panel(craft_on(half2, c, RUBBER), (Surf){motorbike_pad, NULL}, drawn_round(mem, THE(D3s, {{-0.215, 0.855, 0.02}}, {{-0.055, 0.845, 0.02}},
        {{-0.045, 0.905, 0.02}}, {{-0.195, 0.930, 0.02}}), 3), (Outlines){0}, (Lay){.step = 0.03, .r = 0.003, .deep = 0.006, .out = 0.002});
    craft_pair(b, half2);
    pod(craft_on(b, c, SEAT), THE(D4s, {{0.090, 0.070, 0.835, 0.800}}, {{0.115, 0.095, 0.850, 0.790}}, {{0.21, 0.122, 0.838, 0.778}},
        {{0.33, 0.130, 0.842, 0.786}}, {{0.43, 0.116, 0.872, 0.806}}, {{0.475, 0.108, 0.905, 0.820}}, {{0.60, 0.096, 0.920, 0.838}},
        {{0.70, 0.070, 0.922, 0.858}}, {{0.725, 0.03, 0.905, 0.868}}), 3.2, nu, nv);
    // Seams stitched across it.
    FOR(D3, p, {{0.17, 0.112, 0.845}}, {{0.24, 0.125, 0.8375}}, {{0.31, 0.131, 0.8395}}, {{0.38, 0.126, 0.854}}, {{0.54, 0.104, 0.9145}},
        {{0.63, 0.092, 0.921}}) {
        double y = p.c[0], w = p.c[1], z = p.c[2];
        D3s ring = {0};
        for (size_t i2 = 0; i2 <= 10; i2++) {
            double a = PI * (0.12 + 0.76 * (double)i2 / 10.);
            PUSH(mem, ring, d3(w * sign_of(cos(a)) * pow(fabs(cos(a)), 0.62), y, z - 0.030 * (1. - pow(sin(a), 0.62))));
        }
        shell_tube(craft_on(b, c, SEAT), ring, 0.0026, 5);
    }
    pod(craft_on(b, c, PAINT), THE(D4s, {{0.52, 0.060, 0.838, 0.780}}, {{0.60, 0.094, 0.848, 0.785}}, {{0.72, 0.082, 0.872, 0.806}},
        {{0.80, 0.055, 0.880, 0.835}}, {{0.825, 0.02, 0.872, 0.850}}), 3., nu, nv / 2);
    f = (Stand){d3(0., 0.823, 0.852), d3(-1., 0., 0.), d3(0., 0., 1.), d3(0., 1., 0.)};
    shell_slab(craft_on(b, c, RED), f, drawn_round(mem, THE(D3s, {{-0.050, -0.012, 0.01}}, {{0.050, -0.012, 0.01}}, {{0.042, 0.016, 0.01}},
        {{-0.042, 0.016, 0.01}}), 3), -0.03, 0.010, 0.004);
    // Side covers under the seat, an air box between them.
    shell_block(craft_on(b, c, TRIM), stand_at(d3(0., 0.21, 0.665)), d3(-0.085, -0.11, -0.09), d3(0.085, 0.13, 0.085), 0.02);
    Craft *half3 = craft_half(b);
    shell_panel(craft_on(half3, c, PAINT), (Surf){motorbike_s, NULL}, drawn_round(mem, THE(D3s, {{0.125, 0.600, 0.03}}, {{0.305, 0.625, 0.03}},
        {{0.345, 0.735, 0.03}}, {{0.160, 0.735, 0.04}}), 4), (Outlines){0}, (Lay){.step = 0.03, .r = 0.004, .deep = 0.018});
    FOR(D2, q, {{0.165, 0.625}}, {{0.300, 0.712}}) shell_stud(craft_on(half3, c, STEEL), motorbike_s(NULL, q), d3(1., 0., 0.), 0.005, 6);
    craft_pair(b, half3);
    // ---- engine: a case, two pots in a vee with fins, heads, pipes
    engine(b);
    // ---- swinging arm, a back wheel, a chain
    craft_bone(b, "swingarm", c, d3(0., 0.225, 0.395), d3(1., 0., 0.));
    Craft *half4 = craft_half(b);
    Shell *s2 = craft_on(half4, "swingarm", METAL);
    shell_swept_by(s2, THE(D3s, {{0.085, 0.225, 0.395}}, {{0.100, 0.42, 0.372}}, {{0.108, 0.62, 0.340}}, {{0.108, 0.735, 0.325}}),
        (Outline){motorbike_cut, NULL}, d3(0., 0., 1.), false);
    shell_block(s2, stand_at(d3(0.108, 0.725, 0.325)), d3(-0.018, -0.045, -0.026), d3(0.018, 0.045, 0.026), 0.006);
    shell_turned(craft_on(half4, "swingarm", STEEL), (Stand){d3(0.125, 0.70, 0.325), d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)},
        THE(D2s, {{0.019, 0.}}, {{0.019, 0.004}}, {{0.016, 0.006}}, {{0.016, 0.018}}, {{0.013, 0.020}}), 6);
    // Dampers with bright coils.
    Shell k = (Shell){.mem = mem};
    gear_strut(craft_on(half4, c, METAL), &k, d3(0.138, 0.605, 0.375), d3(0.128, 0.485, 0.755), 0.027, 0.0040, 9.);
    shell_add(craft_on(half4, c, SECOND), &k);
    craft_pair(b, half4);
    shell_rod(craft_on(b, "swingarm", METAL), d3(-0.085, 0.30, 0.385), d3(0.085, 0.30, 0.385), 0.022, 14);
    shell_rod(craft_on(b, "swingarm", STEEL), d3(-0.12, 0.70, 0.325), d3(0.12, 0.70, 0.325), 0.009, 10);
    Wheel tyre_f = (Wheel){.r = 0.325, .wide = 0.120, .rim = 0.226, .tread = TREAD_BIKE, .kind = RIM_CAST, .disc = 0.};
    Wheel tyre_r = (Wheel){.r = tyre_f.r, .wide = 0.155, .rim = tyre_f.rim, .tread = tyre_f.tread, .kind = tyre_f.kind, .disc = tyre_f.disc};
    craft_bone(b, "wheel_rear", "swingarm", REAR, d3(1., 0., 0.));
    craft_bone(b, "fork", c, dmad(head, rake, 0.), dmul(rake, -1.));
    craft_bone(b, "slider", "fork", dmad(head, rake, 0.30), dmul(rake, -1.));
    craft_bone(b, "wheel_front", "slider", FRONT, d3(1., 0., 0.));
    two(b, "rear", REAR, tyre_r);
    two(b, "front", FRONT, tyre_f);
    // Sprockets and the chain round them, on the left.
    double x = 0.082;
    D2 a = d2(0.265 - 0.115, 0.395);
    double ra = 0.036;
    D2 d = d2(REAR.c[1], REAR.c[2]);
    double rd = 0.098;
    sprocket(craft_on(b, c, STEEL), d3(x, a.c[0], a.c[1]), ra, 14);
    sprocket(craft_on(b, "wheel_rear", STEEL), d3(x, d.c[0], d.c[1]), rd, 38);
    D2s line = drawn_arc(mem, a.c[0], a.c[1], ra, 100., 262., 6);
    APPEND(mem, line, drawn_arc(mem, d.c[0], d.c[1], rd, -98., 80., 18));
    line = drawn_walked(mem, line, 0.0159);
    size_t m = line.n / 2 * 2;
    for (size_t i2 = 0; i2 < m; i2++) {
        D2 p2 = AT(line, i2), q2 = AT(line, (i2 + 1) % line.n);
        Stand f2 = stand_along(d3(x, (p2.c[0] + q2.c[0]) / 2., (p2.c[1] + q2.c[1]) / 2.), d3(1., 0., 0.),
            d3(0., q2.c[0] - p2.c[0], q2.c[1] - p2.c[1]));
        double w = i2 % 2 == 0 ? 0.0075 : 0.0052;
        Shell *s3 = craft_on(b, "swingarm", STEEL);
        FOR(double, z, -w, w) {
            shell_slab(s3, f2, THE(D2s, {{-0.0115, 0.}}, {{-0.009, -0.006}}, {{0., -0.0045}}, {{0.009, -0.006}}, {{0.0115, 0.}}, {{0.009, 0.006}},
                {{0., 0.0045}}, {{-0.009, 0.006}}), z - 0.0009, z + 0.0009, 0.);
        }
    }
    D2s o = {0}, l = drawn_arc(mem, d.c[0], d.c[1], rd + 0.030, 150., 62., 9);
    D2s l2 = drawn_arc(mem, d.c[0], d.c[1], rd + 0.012, 62., 150., 9);
    EACH(D2, q2, l) PUSH(mem, o, q2);
    EACH(D2, q3, l2) PUSH(mem, o, q3);
    shell_slab(craft_on(b, "swingarm", TRIM), (Stand){d3(x, 0., 0.), d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)}, o, -0.016, 0.018, 0.003);
    // Mudguard on a hugger over the back wheel, lamps on stalks, a plate.
    guard(craft_on(b, c, TRIM), d2(REAR.c[1], REAR.c[2]), 0.352, 0.092, -78., 18., 0.0);
    f = stand_along(d3(0., 0.985, 0.62), d3(0., 1., 0.32), d3(1., 0., 0.));
    shell_swept(craft_on(b, c, TRIM), THE(D3s, {{0., 0.78, 0.835}}, {{0., 0.90, 0.735}}, {{0., 0.965, 0.62}}),
        drawn_boxed(mem, -0.035, -0.006, 0.035, 0.006, 0.004), d3(0., 0.6, 0.6), false);
    shell_block(craft_on(b, c, TRIM), f, d3(-0.107, -0.040, -0.006), d3(0.107, 0.040, 0.004), 0.002);
    car_plate(b, c, stand_of(f, d3(0., 0., 0.004)), f.z, 0.40);
    Craft *half5 = craft_half(b);
    FOR(Prong, k2, {c, d3(0.045, 0.86, 0.775), 1.}, {"fork", d3(0.075, -0.575, 0.865), -1.}) {
        const char *bone = k2.a;
        D3 at = k2.b;
        double z = k2.c;
        shell_rod(craft_on(half5, bone, TRIM), at, dadd(at, d3(0.070, 0., 0.)), 0.006, 8);
        Stand f2 = (Stand){dadd(at, d3(0.090, 0., 0.)), d3(-z, 0., 0.), d3(0., 0., 1.), d3(0., z, 0.)};
        D2s e = KEPT(mem, D2s, {{0.010, -0.040}}, {{0.018, -0.030}}, {{0.022, -0.010}}, {{0.022, 0.006}});
        shell_turned(craft_on(half5, bone, TRIM), f2, e, 14);
        shell_turned(craft_on(half5, bone, AMBER), f2, THE(D2s, {{0.021, 0.004}}, {{0.020, 0.014}}, {{0.012, 0.021}}, {{0., 0.023}}), 14);
    }
    craft_pair(b, half5);
    front(b, head, rake);
    // Stand, down on its left when it is parked.
    craft_bone(b, "stand", c, d3(0.12, 0.10, 0.275), d3(0., 1., 0.));
    shell_tube(craft_on(b, "stand", TRIM), THE(D3s, {{0.12, 0.10, 0.275}}, {{0.20, 0.14, 0.15}}, {{0.268, 0.171, 0.012}}), 0.010, 8);
    shell_slab(craft_on(b, "stand", TRIM), stand_at(d3(0.275, 0.175, 0.)), drawn_round(mem, THE(D3s, {{-0.03, -0.04, 0.015}}, {{0.03, -0.04, 0.015}},
        {{0.03, 0.04, 0.015}}, {{-0.03, 0.04, 0.015}}), 3), 0.004, 0.016, 0.003);
    craft_point(b, "seat_rider", c, d3(0., 0.27, 0.85), d3(0., 0., 0.));
    craft_point(b, "seat_pillion", c, d3(0., 0.58, 0.92), d3(0., 0., 0.));
    craft_point(b, "foot_l", c, d3(0.23, 0.11, 0.36), d3(0., 0., 0.));
    craft_point(b, "foot_r", c, d3(-0.23, 0.11, 0.36), d3(0., 0., 0.));
}

/// A bike's wheel is whole about its middle: tyre, cast spokes seen from both sides, discs.
static void two(Craft *b, const char *name, D3 at, Wheel w) {
    Mem *mem = b->mem;
    const char *hub = craft_is(name, "front") ? "slider" : "swingarm";
    const char *bone = craft_name(mem, "wheel_%s", name);
    Craft k = craft_new(mem, b->coarse);
    gear_wheel(&k, name, at, w, false);
    no_bones(&k);
    // Only the tyre and its rim; the other face of the spokes as this one.
    craft_put(b, &k, HERE, d3(1., 1., 1.));
    Shell m = (Shell){.mem = mem};
    all_of(&m, &k, METAL);
    Stand f = stand_axle(at);
    shell_turned(craft_on(b, bone, METAL), f, THE(D2s, {{0.030, -0.052}}, {{0.036, -0.048}}, {{0.036, -0.030}}, {{0.028, -0.020}}, {{0.028, 0.020}},
        {{0.036, 0.030}}, {{0.036, 0.048}}, {{0.030, 0.052}}), 20);
    size_t n = craft_sides(b, 44, 4);
    Reals discs = craft_is(name, "front") ? KEPT(mem, Reals, -1., 1.) : KEPT(mem, Reals, -1.);
    double r = craft_is(name, "front") ? 0.152 : 0.112;
    EACH(double, s, discs) {
        double z = s * 0.062;
        Stand plane = (Stand){stand_of(f, d3(0., 0., z)), f.x, f.y, f.z};
        // A disc with holes in it, on a carrier.
        Outlines holes = {0};
        for (size_t i = 0; i < 24; i++) {
            double a = TAU * (double)i / 24., q = r * (0.80 + 0.045 * (double)(i % 3));
            PUSH(mem, holes, drawn_disc(mem, q * cos(a), q * sin(a), 0.0042, 5));
        }
        PUSH(mem, holes, drawn_disc(mem, 0., 0., r * 0.66, n / 2));
        D2s o = {0};
        for (size_t i2 = 0; i2 < n; i2++) {
            double a = TAU * (double)i2 / (double)n, q = r - 0.004 * power(cos(a * 11.) * 0.5 + 0.5, 2);
            PUSH(mem, o, d2(q * cos(a), q * sin(a)));
        }
        shell_plate(craft_on(b, bone, STEEL), plane, o, holes, 0.0045, 0.0006);
        for (size_t i3 = 0; i3 < 6; i3++) {
            double a = TAU * (double)i3 / 6.;
            D2 p = d2(0.034 * cos(a), 0.034 * sin(a)), q = d2(r * 0.70 * cos(a + 0.35), r * 0.70 * sin(a + 0.35));
            shell_swept(craft_on(b, bone, TRIM), THE(D3s, stand_of(plane, d3(p.c[0], p.c[1], -0.003)), stand_of(plane, d3(q.c[0], q.c[1], -0.003))),
                drawn_boxed(mem, -0.008, -0.0025, 0.008, 0.0025, 0.001), f.z, false);
            shell_turned(craft_on(b, bone, METAL), stand_move(plane, d3(q.c[0], q.c[1], -0.006)),
                THE(D2s, {{0.008, 0.}}, {{0.008, 0.008}}, {{0.004, 0.009}}), 10);
        }
        // Its caliper.
        D2 q = craft_is(name, "front") ? d2(18., 66.) : d2(60., 110.);
        double a0 = q.c[0], a1 = q.c[1];
        D2s o2 = {0}, l = drawn_arc(mem, 0., 0., r * 1.10, a0, a1, 6), l2 = drawn_arc(mem, 0., 0., r * 0.66, a1, a0, 6);
        EACH(D2, q2, l) PUSH(mem, o2, q2);
        EACH(D2, q3, l2) PUSH(mem, o2, q3);
        FOR(D2, q4, {{-0.026, -0.005}}, {{0.006, 0.026}}) {
            double u = q4.c[0], v = q4.c[1];
            shell_slab(craft_on(b, hub, SECOND), plane, o2, u, v, 0.005);
        }
        D2s o3 = {0}, l3 = drawn_arc(mem, 0., 0., r * 1.14, a0 + 4., a1 - 4., 6);
        D2s l4 = drawn_arc(mem, 0., 0., r * 1.04, a1 - 4., a0 + 4., 6);
        EACH(D2, q5, l3) PUSH(mem, o3, q5);
        EACH(D2, q6, l4) PUSH(mem, o3, q6);
        shell_slab(craft_on(b, hub, SECOND), plane, o3, -0.024, 0.024, 0.004);
    }
}

static void sprocket(Shell *s, D3 at, double r, size_t teeth) {
    Mem *mem = s->mem;
    Stand f = (Stand){at, d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)};
    D2s o = {0};
    for (size_t i = 0; i < teeth; i++) {
        FOR(D2, q, {{-0.25, -0.0035}}, {{-0.08, 0.0045}}, {{0.08, 0.0045}}, {{0.25, -0.0035}}) {
            double d = q.c[0], q2 = q.c[1], a = TAU * ((double)i + d) / (double)teeth;
            PUSH(mem, o, d2((r + q2) * cos(a), (r + q2) * sin(a)));
        }
    }
    Outlines holes;
    if (r > 0.06) {
        Outlines holes_ = {0};
        for (size_t i2 = 0; i2 < 5; i2++) {
            double a = TAU * (double)i2 / 5.;
            PUSH(mem, holes_, drawn_disc(mem, r * 0.66 * cos(a), r * 0.66 * sin(a), r * 0.20, 10));
        }
        D2s l = drawn_disc(mem, 0., 0., r * 0.33, 14);
        PUSH(mem, holes_, l);
        holes = holes_;
    } else {
        holes = (Outlines){0};
    }
    shell_plate(s, f, o, holes, 0.005, 0.0004);
}

typedef struct { Mem *mem; double a; double e; double r; double lift; double w; D2 at; } GuardRing;
static D3s guard_ring(const GuardRing *me, double t, double g) {
    double q = radians(90. - mix(me->a, me->e, t)), k = 1. - 0.35 * power(fabs(2. * t - 1.), 6);
    D3s ring = {0};
    for (size_t i = 0; i <= 8; i++) {
        double u = (double)i / 4. - 1., o = me->r + g + me->lift * t - 0.030 * pow(fabs(u), 2.6);
        PUSH(me->mem, ring, d3(-u * me->w * k, me->at.c[0] - o * cos(q), me->at.c[1] + o * sin(q)));
    }
    return ring;
}

/// A mudguard over a wheel, from one angle to another (0 up, less forward).
static void guard(Shell *s, D2 at, double r, double w, double a, double e, double lift) {
    Mem *mem = s->mem;
    size_t n = 18;
    GuardRing ring = {mem, a, e, r, lift, w, at};
    Rings out = {0};
    for (size_t i = 0; i <= n; i++) PUSH(mem, out, guard_ring(&ring, (double)i / (double)n, 0.));
    Rings inn = {0};
    for (size_t i2 = 0; i2 <= n; i2++) {
        D3s ring2 = {0}, l = guard_ring(&ring, (double)i2 / (double)n, -0.0035);
        for (size_t j = l.n; j--;) PUSH(mem, ring2, AT(l, j));
        PUSH(mem, inn, ring2);
    }
    Rings all = {0};
    for (size_t i3 = 0; i3 < (out.n < inn.n ? out.n : inn.n); i3++) {
        D3s a2 = AT(out, i3), b = AT(inn, i3), ring2 = {0};
        EACH(D3, p, a2) PUSH(mem, ring2, p);
        EACH(D3, p2, b) PUSH(mem, ring2, p2);
        PUSH(mem, all, ring2);
    }
    Rings rings = {0};
    for (size_t j = all.n; j--;) PUSH(mem, rings, AT(all, j));
    shell_loft(s, rings, true, true, true);
}

static void engine(Craft *b) {
    Mem *mem = b->mem;
    const char *c = "chassis";
    Stuff m = METAL;
    Stand side = (Stand){d3(0., 0., 0.), d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)};
    // Its case and gearbox, covers bolted on both sides.
    D2s o = drawn_round(mem, THE(D3s, {{-0.215, 0.375, 0.08}}, {{-0.10, 0.295, 0.06}}, {{0.115, 0.290, 0.05}}, {{0.195, 0.345, 0.05}},
        {{0.185, 0.455, 0.05}}, {{0.03, 0.490, 0.03}}, {{-0.18, 0.485, 0.05}}), 4);
    shell_slab(craft_on(b, c, m), side, o, -0.095, 0.095, 0.012);
    FOR(D3, p, {{1., 0.072, -0.115}}, {{-1., 0.090, 0.045}}) {
        double sx = p.c[0], big = p.c[1], y = p.c[2];
        Stand f = (Stand){d3(sx * 0.095, y, 0.385), d3(0., sx, 0.), d3(0., 0., 1.), d3(sx, 0., 0.)};
        shell_turned(craft_on(b, c, m), f, THE(D2s, {{big, -0.01}}, {{big, 0.030}}, {{big * 0.94, 0.040}}, {{big * 0.80, 0.043}},
            {{big * 0.78, 0.038}}, {{big * 0.42, 0.038}}, {{big * 0.40, 0.043}}, {{0., 0.044}}), 32);
        for (size_t i = 0; i < 7; i++) {
            double a = TAU * (double)i / 7.;
            shell_stud(craft_on(b, c, STEEL), stand_of(f, d3(big * 0.875 * cos(a), big * 0.875 * sin(a), 0.041)), f.z, 0.0055, 6);
        }
        f = (Stand){d3(sx * 0.095, sx > 0. ? 0.10 : -0.13, 0.385), f.x, f.y, f.z};
        shell_turned(craft_on(b, c, m), f, THE(D2s, {{0.055, -0.01}}, {{0.055, 0.018}}, {{0.048, 0.026}}, {{0., 0.028}}), 24);
    }
    shell_block(craft_on(b, c, m), stand_at(d3(0., -0.02, 0.27)), d3(-0.075, -0.13, -0.02), d3(0.075, 0.11, 0.03), 0.012);
    for (size_t i = 0; i < 7; i++) {
        shell_block(craft_on(b, c, m), stand_at(d3(0., -0.12 + 0.034 * (double)i, 0.253)), d3(-0.065, -0.003, -0.012), d3(0.065, 0.003, 0.012), 0.001);
    }
    // The pots: one leans forward, one back.
    FOR(D2, q, {{-1., -34.}}, {{1., 26.}}) {
        double k = q.c[0], lean = q.c[1];
        Stand f = stand_turn(stand_at(d3(0., -0.055 + 0.035 * k, 0.445)), 0, -lean);
        shell_turned(craft_on(b, c, m), f, THE(D2s, {{0.050, 0.}}, {{0.050, 0.21}}), 20);
        for (size_t i2 = 0; i2 < 11; i2++) {
            double z = 0.030 + 0.0125 * (double)i2;
            shell_slab(craft_on(b, c, m), f, drawn_round(mem, THE(D3s, {{-0.078, -0.070, 0.026}}, {{0.078, -0.070, 0.026}}, {{0.078, 0.070, 0.026}},
                {{-0.078, 0.070, 0.026}}), 4), z, z + 0.0042, 0.0012);
        }
        shell_slab(craft_on(b, c, m), f, drawn_boxed(mem, -0.066, -0.060, 0.066, 0.060, 0.020), 0.168, 0.222, 0.006);
        for (size_t i3 = 0; i3 < 4; i3++) {
            double z = 0.176 + 0.0125 * (double)i3;
            shell_slab(craft_on(b, c, m), f, drawn_boxed(mem, -0.080, -0.072, 0.080, 0.072, 0.024), z, z + 0.0042, 0.0012);
        }
        shell_slab(craft_on(b, c, TRIM), f, drawn_boxed(mem, -0.068, -0.046, 0.068, 0.046, 0.030), 0.220, 0.252, 0.010);
        FOR(D2, q2, {{-0.052, -0.033}}, {{0.052, -0.033}}, {{0.052, 0.033}}, {{-0.052, 0.033}}) {
            double x = q2.c[0], y = q2.c[1];
            shell_turned(craft_on(b, c, STEEL), stand_move(f, d3(x, y, 0.250)), THE(D2s, {{0.007, 0.}}, {{0.007, 0.006}}, {{0.004, 0.0065}}), 8);
        }
        shell_tube(craft_on(b, c, TRIM), drawn_curve(mem, THE(D3s, stand_of(f, d3(0.076, 0.02, 0.205)), stand_of(f, d3(0.115, 0.02, 0.215)),
            stand_of(f, d3(0.110, 0.02, 0.27)), {{0.05, -0.02, 0.76}}), 4), 0.0045, 6);
        // Its throat, and its pipe out and back along the right.
        D3 inn = stand_of(f, d3(0., -k * 0.075, 0.195));
        shell_tube(craft_on(b, c, TRIM), drawn_curve(mem, THE(D3s, inn, dadd(inn, d3(0., -k * 0.04, 0.02)), {{0., 0.02, 0.665}}), 4), 0.024, 12);
        D3 p2 = stand_of(f, d3(-0.02, k * 0.070, 0.190));
        D3s line = k < 0. ? KEPT(mem, D3s, p2, dadd(p2, d3(-0.01, -0.055, -0.005)), {{-0.075, -0.315, 0.545}}, {{-0.135, -0.275, 0.375}},
            {{-0.150, -0.16, 0.305}}, {{-0.155, 0.06, 0.292}}, {{-0.162, 0.28, 0.317}}) : KEPT(mem, D3s, p2, dadd(p2, d3(-0.02, 0.055, 0.002)),
            {{-0.105, 0.165, 0.560}}, {{-0.150, 0.150, 0.460}}, {{-0.158, 0.17, 0.385}}, {{-0.165, 0.29, 0.365}});
        size_t n = craft_sides(b, 14, 2);
        shell_tube(craft_on(b, c, m), drawn_curve(mem, line, 7), 0.0205, n);
        shell_turned(craft_on(b, c, STEEL), stand_along(p2, dsub(AT(line, 1), p2), d3(1., 0., 0.)),
            THE(D2s, {{0.030, -0.004}}, {{0.030, 0.006}}, {{0.024, 0.010}}), 14);
    }
    shell_block(craft_on(b, c, TRIM), stand_at(d3(0., 0.02, 0.69)), d3(-0.045, -0.06, -0.035), d3(0.045, 0.06, 0.03), 0.012);
    // Two mufflers, one over the other.
    FOR(D3, p2, {{0.27, 0.317, 0.50}}, {{0.29, 0.408, 0.42}}) {
        double y = p2.c[0], z = p2.c[1], long_ = p2.c[2];
        Stand f = stand_along(d3(-0.168, y, z), d3(-0.05, 1., 0.10), d3(1., 0., 0.));
        shell_turned(craft_on(b, c, m), f, THE(D2s, {{0.0205, -0.01}}, {{0.030, 0.04}}, {{0.041, 0.075}}, {{0.0425, 0.10}}, {{0.0425, long_ - 0.04}},
            {{0.036, long_ - 0.005}}), 24);
        gear_mouth(b, c, stand_move(f, d3(0., 0., long_ + 0.012)), 0.030, 0.10);
        FOR(double, z2, 0.13, long_ - 0.07) {
            shell_hoop(craft_on(b, c, STEEL), f, THE(D2s, {{0.0425, z2 - 0.008}}, {{0.0445, z2 - 0.007}}, {{0.0445, z2 + 0.007}},
                {{0.0425, z2 + 0.008}}), 24);
        }
        shell_swept(craft_on(b, c, TRIM), THE(D3s, stand_of(f, d3(0.02, 0.03, long_ * 0.72)), {{-0.13, 0.43, 0.60}}),
            drawn_boxed(mem, -0.012, -0.003, 0.012, 0.003, 0.002), d3(1., 0., 0.), false);
    }
}

typedef struct { D3 ahead; double set; } FrontOn;
static D3 front_on(const FrontOn *me, D3 a, double x) { return dadd(dmad(a, me->ahead, me->set), d3(x, 0., 0.)); }

static D2s front_cut(const void *of, Mem *mem, double t) {
    (void)of;
    return drawn_boxed(mem, -0.009 + 0.003 * t, -0.0045, 0.009 - 0.003 * t, 0.0045, 0.002);
}

typedef struct { Mem *mem; D2s oval; Stand f3; } FrontRing;
static D3s front_ring(const FrontRing *me, double k, double z) {
    D3s ring = {0};
    EACH(D2, o, me->oval) PUSH(me->mem, ring, stand_of(me->f3, d3(o.c[0] * k, o.c[1] * k, z)));
    return ring;
}

/// All that steers: yokes, tubes, lamp, bars, clocks; and the sliders that go down with the wheel.
static void front(Craft *b, D3 head, D3 rake) {
    Mem *mem = b->mem;
    size_t n = craft_sides(b, 16, 4);
    D3 top = dmad(head, rake, -0.095), low = dmad(head, rake, 0.115), ahead = dunit(dcross(d3(1., 0., 0.), rake));
    ahead = ahead.c[1] > 0. ? dmul(ahead, -1.) : ahead;
    double set = 0.045;
    FrontOn on = {ahead, set};
    D3 d = dsub(FRONT, front_on(&on, head, 0.));
    double foot = ddot(d, rake);
    FOR(Tup2, k, {top, 0.012}, {low, 0.017}) {
        D3 p = k.a;
        double h = k.b;
        Stand f = (Stand){p, d3(1., 0., 0.), ahead, dcross(d3(1., 0., 0.), ahead)};
        shell_slab(craft_on(b, "fork", METAL), f, drawn_round(mem, THE(D3s, {{-0.125, 0.018, 0.02}}, {{-0.03, -0.034, 0.02}}, {{0.03, -0.034, 0.02}},
            {{0.125, 0.018, 0.02}}, {{0.125, 0.076, 0.025}}, {{0.03, 0.050, 0.03}}, {{-0.03, 0.050, 0.03}}, {{-0.125, 0.076, 0.025}}), 4), -h, h,
            0.004);
        shell_stud(craft_on(b, "fork", STEEL), dmad(p, f.z, h * (f.z.c[2] > 0. ? 1. : -1.)), f.z.c[2] > 0. ? f.z : dmul(f.z, -1.), 0.016, 6);
    }
    Craft *half = craft_half(b);
    double x = 0.094;
    Stand f = stand_along(front_on(&on, head, x), rake, d3(1., 0., 0.));
    // Upper tube, its lower half inside the slider.
    shell_turned(craft_on(half, "fork", METAL), f, THE(D2s, {{0.012, -0.125}}, {{0.020, -0.122}}, {{0.0205, -0.112}}, {{0.0205, 0.52}}), n);
    shell_turned(craft_on(half, "fork", SECOND), f, THE(D2s, {{0.009, -0.135}}, {{0.009, -0.124}}), 6);
    shell_turned(craft_on(half, "slider", TRIM), f, THE(D2s, {{0.024, 0.355}}, {{0.030, 0.360}}, {{0.030, 0.378}}, {{0.027, 0.384}},
        {{0.0265, foot - 0.06}}, {{0.029, foot - 0.03}}, {{0.026, foot + 0.030}}, {{0.012, foot + 0.036}}), n);
    shell_rod(craft_on(half, "slider", STEEL), dadd(FRONT, d3(x - 0.02, 0., 0.)), dadd(FRONT, d3(x + 0.034, 0., 0.)), 0.014, 12);
    shell_swept(craft_on(half, "slider", TRIM), THE(D3s, stand_of(f, d3(0., 0., foot - 0.10)), dadd(FRONT, d3(0.075, 0.115, 0.115))),
        drawn_boxed(mem, -0.012, -0.008, 0.012, 0.008, 0.003), d3(1., 0., 0.), false);
    // Ears that hold the lamp.
    D3 lamp = dmad(dmad(head, rake, 0.005), ahead, 0.150);
    shell_swept(craft_on(half, "fork", TRIM), THE(D3s, stand_of(f, d3(-0.008, 0., 0.01)), dadd(lamp, d3(0.080, 0.02, 0.))),
        drawn_boxed(mem, -0.014, -0.004, 0.014, 0.004, 0.002), d3(0., 0., 1.), false);
    craft_pair(b, half);
    shell_rod(craft_on(b, "slider", STEEL), dadd(FRONT, d3(-0.09, 0., 0.)), dadd(FRONT, d3(0.09, 0., 0.)), 0.009, 10);
    guard(craft_on(b, "slider", PAINT), d2(FRONT.c[1], FRONT.c[2]), 0.350, 0.074, -48., 62., 0.0);
    Craft *half2 = craft_half(b);
    shell_swept(craft_on(half2, "slider", TRIM), THE(D3s, {{0.066, FRONT.c[1] + 0.03, FRONT.c[2] + 0.317}},
        {{0.080, FRONT.c[1] + 0.065, FRONT.c[2] + 0.22}}), drawn_boxed(mem, -0.012, -0.003, 0.012, 0.003, 0.001), d3(0., 1., 0.), false);
    craft_pair(b, half2);
    // Lamp.
    D3 o = dmad(dmad(head, rake, 0.005), ahead, 0.150);
    Stand f2 = stand_along(o, d3(0., -1., -0.03), d3(1., 0., 0.));
    size_t k2 = craft_sides(b, 32, 4);
    shell_turned(craft_on(b, "fork", PAINT), f2, THE(D2s, {{0.022, -0.115}}, {{0.050, -0.100}}, {{0.074, -0.065}}, {{0.084, -0.020}},
        {{0.086, 0.020}}), k2);
    shell_hoop(craft_on(b, "fork", METAL), f2, THE(D2s, {{0.086, 0.012}}, {{0.092, 0.016}}, {{0.093, 0.028}}, {{0.088, 0.036}}, {{0.080, 0.034}},
        {{0.079, 0.020}}), k2);
    gear_bowl(b, "fork", stand_move(f2, d3(0., 0., 0.014)), 0.078, LAMP);
    shell_turned(craft_on(b, "fork", GLASS), f2, THE(D2s, {{0.080, 0.022}}, {{0.070, 0.036}}, {{0.040, 0.046}}, {{0., 0.049}}), k2);
    craft_point(b, "headlamp", "fork", stand_of(f2, d3(0., 0., 0.06)), d3(90., 0., 0.));
    // Clocks.
    FOR(D2, q, {{-0.048, 0.040}}, {{0.048, 0.040}}) {
        double x2 = q.c[0], r = q.c[1];
        Stand g = stand_along(dadd(dmad(top, ahead, 0.085), d3(x2, 0., 0.045)), d3(0., 0.45, 0.9), d3(1., 0., 0.));
        shell_turned(craft_on(b, "fork", METAL), g, THE(D2s, {{r * 0.6, -0.045}}, {{r * 0.95, -0.035}}, {{r, 0.}}, {{r * 1.05, 0.004}},
            {{r * 1.05, 0.012}}, {{r * 0.95, 0.015}}), 24);
        // Read from behind, so up is ahead.
        D3 right = dunit(dcross(d3(0., -1., 0.), g.z));
        gear_dial(b, "fork", (Stand){stand_of(g, d3(0., 0., 0.0152)), right, dcross(g.z, right), g.z}, r * 0.95, x2 > 0. ? 0.16 : 0.);
    }
    // Bars, grips, levers, mirrors.
    D3 mid = dmad(top, rake, -0.050);
    shell_tube(craft_on(b, "fork", TRIM), drawn_curve(mem, THE(D3s, dadd(mid, d3(-0.375, 0.135, 0.060)), dadd(mid, d3(-0.24, 0.085, 0.066)),
        dadd(mid, d3(-0.13, 0.012, 0.038)), dadd(mid, d3(-0.06, 0., 0.)), dadd(mid, d3(0.06, 0., 0.)), dadd(mid, d3(0.13, 0.012, 0.038)),
        dadd(mid, d3(0.24, 0.085, 0.066)), dadd(mid, d3(0.375, 0.135, 0.060))), 5), 0.0110, n);
    Craft *half3 = craft_half(b);
    D3 a = dadd(mid, d3(0.262, 0.0945, 0.066)), e = dadd(mid, d3(0.390, 0.141, 0.0592));
    Stand g = stand_along(a, dsub(e, a), d3(0., 0., 1.));
    double l = dlen(dsub(e, a));
    D2s prof = KEPT(mem, D2s, {{0.012, -0.004}}, {{0.021, -0.003}}, {{0.021, 0.003}});
    for (size_t i = 0; i < 9; i++) {
        double z = 0.006 + (l - 0.02) * (double)i / 9.;
        APPEND(mem, prof, THE(D2s, {{0.0170, z}}, {{0.0178, z + 0.003}}, {{0.0178, z + 0.009}}, {{0.0164, z + 0.0105}}));
    }
    APPEND(mem, prof, THE(D2s, {{0.0165, l - 0.006}}, {{0.019, l - 0.004}}, {{0.019, l + 0.004}}, {{0.013, l + 0.007}}));
    shell_turned(craft_on(half3, "fork", RUBBER), g, prof, n);
    shell_block(craft_on(half3, "fork", TRIM), stand_move(g, d3(0., 0., -0.035)), d3(-0.022, -0.020, -0.022), d3(0.022, 0.024, 0.018), 0.006);
    D3 p = dadd(a, d3(-0.030, -0.030, -0.002));
    shell_swept_by(craft_on(half3, "fork", METAL), drawn_curve(mem, THE(D3s, p, dadd(p, d3(0.04, -0.028, -0.004)), dadd(p, d3(0.12, -0.010, -0.006)),
        dadd(p, d3(0.175, 0.012, -0.004))), 4), (Outline){front_cut, NULL}, d3(0., 0., 1.), false);
    craft_point(half3, "hand_l", "fork", dlerp(a, e, 0.5), d3(0., 0., 0.));
    // Brake fluid's pot; a mirror on its stalk.
    shell_turned(craft_on(half3, "fork", TRIM), stand_at(dadd(a, d3(-0.045, -0.030, 0.015))),
        THE(D2s, {{0.018, 0.}}, {{0.018, 0.024}}, {{0.021, 0.026}}, {{0.021, 0.034}}, {{0.016, 0.036}}), 14);
    D3 q2 = dadd(a, d3(-0.012, -0.015, 0.018));
    shell_tube(craft_on(half3, "fork", TRIM), drawn_curve(mem, THE(D3s, q2, dadd(q2, d3(0.02, -0.02, 0.07)), dadd(q2, d3(0.09, -0.02, 0.145))), 4),
        0.0050, 8);
    Stand f3 = (Stand){dadd(q2, d3(0.115, -0.018, 0.165)), d3(0.97, 0.24, 0.), d3(0., 0., 1.), d3(0.24, -0.97, 0.)};
    D2s oval = {0};
    for (size_t i2 = 0; i2 < 24; i2++) {
        double t = TAU * (double)i2 / 24.;
        PUSH(mem, oval, d2(0.066 * sign_of(cos(t)) * pow(fabs(cos(t)), 0.75), 0.040 * sign_of(sin(t)) * pow(fabs(sin(t)), 0.8)));
    }
    FrontRing ring = {mem, oval, f3};
    shell_loft(craft_on(half3, "fork", TRIM), THE(Rings, front_ring(&ring, 0.94, -0.012), front_ring(&ring, 1., -0.010), front_ring(&ring, 1., 0.),
        front_ring(&ring, 0.82, 0.018), front_ring(&ring, 0.4, 0.026)), true, false, true);
    shell_loft(craft_on(half3, "fork", METAL), THE(Rings, front_ring(&ring, 0.93, -0.0115), front_ring(&ring, 0.95, -0.0105)), true, true, false);
    // Hoses down to the brakes.
    shell_tube(craft_on(half3, "fork", TRIM), drawn_curve(mem, THE(D3s, dadd(a, d3(-0.045, -0.035, 0.012)), dadd(a, d3(-0.07, -0.13, -0.06)),
        {{0.10, -0.62, 0.80}}, {{0.106, -0.66, 0.60}}, {{0.10, -0.64, 0.45}}), 5), 0.0042, 6);
    craft_pair(b, half3);
}
