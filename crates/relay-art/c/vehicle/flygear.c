// What hangs on something that flies: propellers, legs that fold, a cockpit under its hood, stores (fly.h).
#include "vehicle/fly.h"

// ---- small things
void fly_lamp(Craft *b, const char *bone, D3 at, D3 out, double r, Stuff of) {
    Stand f = stand_along(at, out, d3(0.3, 0.9, 0.2));
    size_t n = craft_sides(b, 14, 2);
    shell_turned(craft_on(b, bone, TRIM), f, THE(D2s, {{r * 1.3, -r * 0.4}}, {{r * 1.3, r * 0.1}}, {{r, r * 0.22}}), n);
    shell_turned(craft_on(b, bone, of), f, THE(D2s, {{r, r * 0.1}}, {{r, r * 0.6}}, {{r * 0.75, r * 1.1}}, {{r * 0.35, r * 1.35}}, {{0., r * 1.4}}), n);
}
void fly_strut(Craft *b, const char *bone, D3 a, D3 e, double wide, double thick, D3 way, Stuff of) {
    double w = wide / 2., t = thick / 2.;
    D2s o = THE(D2s, {{-t * 0.55, -w * 0.75}}, {{0., -w}}, {{t * 0.55, -w * 0.75}}, {{t, -w * 0.25}}, {{t * 0.7, w * 0.35}}, {{0., w}}, {{-t * 0.7, w * 0.35}}, {{-t, -w * 0.25}});
    shell_swept(craft_on(b, bone, of), THE(D3s, a, e), o, way, false);
}
void fly_wire(Craft *b, const char *bone, D3 a, D3 e, double r) { shell_tube(craft_on(b, bone, STEEL), THE(D3s, a, e), r, 4); }
void fly_store(Craft *b, const char *bone, Stand f, double r, double long_, size_t fins, Stuff of, Stuff nose) {
    size_t n = craft_sides(b, 18, 2);
    double l = long_ / 2., k = most(r * 3.2, long_ * 0.12);
    shell_turned(craft_on(b, bone, nose), f, THE(D2s, {{0., -l}}, {{r * 0.32, -l + k * 0.12}}, {{r * 0.72, -l + k * 0.45}}, {{r * 0.94, -l + k * 0.8}}, {{r, -l + k}}), n);
    shell_turned(craft_on(b, bone, of), f, THE(D2s, {{r, -l + k}}, {{r, l - k * 0.9}}, {{r * 0.93, l - k * 0.5}}, {{r * 0.66, l - k * 0.08}}, {{r * 0.55, l}}, {{r * 0.42, l}}, {{0., l - r * 0.2}}), n);
    shell_hoop(craft_on(b, bone, STEEL), f, THE(D2s, {{r * 0.99, -l + k - 0.02}}, {{r * 1.03, -l + k - 0.015}}, {{r * 1.03, -l + k + 0.015}}, {{r * 0.99, -l + k + 0.02}}), n);
    for (size_t i = 0; i < fins; i++) {
        double a = TAU * ((double)i + 0.5) / (double)fins, s = sin(a), c = cos(a), g = r * 1.9;
        D3 out = dadd(dmul(f.x, c), dmul(f.y, s)), side = dadd(dmul(f.x, -s), dmul(f.y, c));
        shell_slab(craft_on(b, bone, of), (Stand){f.o, f.z, out, dmul(side, 1.)}, THE(D2s, {{l - k * 0.95 - g * 0.5, r * 0.8}}, {{l - r * 0.4, r * 0.5}}, {{l - r * 0.2, r + g * 0.75}}, {{l - k * 0.6, r + g * 0.75}}), -r * 0.05, r * 0.05, r * 0.02);
    }
}

// ---- what turns
/// A blade's cut at a place along it: how broad, how thick, by how many degrees it is turned, how far its middle lies back.
typedef struct { double at, wide, thick, turn, back; } BladeCut;
static D3s blade_ring(Mem *mem, D3 at, D3 side, D3 push, const BladeCut *c) {
    double a = radians(c->turn), w = c->wide / 2., t = c->thick;
    D3 x = dadd(dmul(side, cos(a)), dmul(push, sin(a))), y = dadd(dmul(side, -sin(a)), dmul(push, cos(a))), o = dmad(at, side, -c->back);
    D3s r = {0};
    FOR(D2, q, {{-1., 0.}}, {{-0.72, -0.30}}, {{0., -0.36}}, {{0.66, -0.26}}, {{1., 0.02}}, {{0.74, 0.52}}, {{0.15, 0.66}}, {{-0.60, 0.36}}) PUSH(mem, r, dadd(o, dadd(dmul(x, q.c[0] * w), dmul(y, q.c[1] * t))));
    return r;
}
void fly_propeller(Craft *b, const char *bone, const char *parent, Stand f, double r, size_t blades, FlyBlade kind, D2 spin, Stuff nose) {
    Mem *mem = b->mem;
    craft_bone(b, bone, parent, f.o, f.z);
    size_t n = craft_sides(b, 28, 4), m = craft_sides(b, 10, 1);
    double k = spin.c[0], l = spin.c[1];
    if (k > 0.) {
        // Its nose goes before it, against the way it pushes.
        D2s o = {0};
        for (size_t i = 0; i <= 8; i++) { double t = (double)i / 8.; PUSH(mem, o, d2(k * pow(sin(t * PI / 2.), 0.9), -l * (1. - t) * (1. - 0.12 * sin(t * PI)))); }
        PUSH(mem, o, d2(k * 1.0, l * 0.12));
        PUSH(mem, o, d2(k * 0.94, l * 0.14));
        shell_turned(craft_on(b, bone, nose), f, o, n);
    } else {
        double h = r * 0.075;
        shell_turned(craft_on(b, bone, STEEL), f, THE(D2s, {{0., -h * 1.5}}, {{h * 0.35, -h * 1.45}}, {{h * 0.38, -h * 0.9}}, {{h * 1.15, -h * 0.82}}, {{h * 1.2, -h * 0.55}}, {{h * 0.75, -h * 0.5}}, {{h * 0.75, h * 1.2}}), n);
        for (size_t i = 0; i < 8; i++) { double a = TAU * (double)i / 8.; shell_stud(craft_on(b, bone, METAL), stand_of(f, d3(h * 0.85 * cos(a), h * 0.85 * sin(a), -h * 0.82)), dmul(f.z, -1.), h * 0.09, 6); }
    }
    for (size_t i = 0; i < blades; i++) {
        double a = TAU * ((double)i + 0.13) / (double)blades;
        D3 d = dadd(dmul(f.x, cos(a)), dmul(f.y, sin(a))), side = dcross(f.z, d);
        Rings main_ = {0}, tip = {0};
        double root = k > 0. ? k * 0.55 : 0.02 * r, cut = kind == FLY_FAN ? 2. : kind == FLY_WOOD ? 0.80 : 0.90;
        for (size_t j = 0; j <= m + 2; j++) {
            double t = (double)j / (double)(m + 2), at = mix(root, r, t);
            // Every kind has its own outline; the last tenth is rounded off.
            double end = sqrt(most(1. - power(within((t - 0.86) / 0.14, 0., 1.), 2) * 0.96, 0.)), w, thick, turn = mix(66., 20., pow(t, 0.62));
            switch (kind) {
            case FLY_WOOD: w = r * (0.085 + 0.085 * sin(PI * pow(t, 0.72))) * (t < 0.12 ? 0.8 + t * 1.7 : 1.); thick = r * mix(0.075, 0.012, pow(t, 0.55)); break;
            case FLY_METAL: w = r * mix(0.09, 0.19, ease(0.05, 0.55, t)); thick = r * mix(0.075, 0.012, pow(t, 0.42)); break;
            case FLY_BROAD: w = r * mix(0.09, 0.235, ease(0.05, 0.42, t)) * mix(1., 0.72, ease(0.6, 1., t)); thick = r * mix(0.085, 0.014, pow(t, 0.40)); break;
            default: w = r * mix(0.10, 0.16, t); thick = r * 0.02; turn = mix(58., 30., t);
            }
            BladeCut c = {at, w * end, thick * most(end, 0.35), turn, kind == FLY_BROAD ? r * 0.10 * power(t, 3) : 0.};
            D3s ring = blade_ring(mem, dmad(f.o, d, at), side, f.z, &c);
            if (t <= cut + 1e-9) PUSH(mem, main_, ring);
            if (t >= cut - 1. / (double)(m + 2) - 1e-9) PUSH(mem, tip, AGAIN(mem, ring));
        }
        // Rings go outward; counter-clockwise as seen from there or not, by which way it turns.
        bool turned = ddot(dcross(dsub(AT(AT(main_, 0), 2), AT(AT(main_, 0), 0)), dsub(AT(AT(main_, 0), 4), AT(AT(main_, 0), 2))), d) < 0.;
        if (turned) { EACH(D3s, x, main_) TURNED_ROUND(x); EACH(D3s, x, tip) TURNED_ROUND(x); }
        shell_loft(craft_on(b, bone, kind == FLY_WOOD ? WOOD : kind == FLY_FAN ? METAL : TRIM), main_, true, true, true);
        if (tip.n > 1) shell_loft(craft_on(b, bone, kind == FLY_WOOD ? METAL : AMBER), tip, true, true, true);
        if (kind == FLY_METAL || kind == FLY_BROAD) shell_turned(craft_on(b, bone, STEEL), stand_along(dmad(f.o, d, k * 0.80), d, f.z), THE(D2s, {{r * 0.05, 0.}}, {{r * 0.052, k * 0.20}}, {{r * 0.044, k * 0.26}}), 14);
    }
}
void fly_rotor_blade(Craft *b, const char *bone, Stand f, double from, double r, double wide, double droop, Stuff of, Stuff tip) {
    Mem *mem = b->mem;
    size_t m = craft_sides(b, 12, 1);
    Rings main_ = {0}, end = {0};
    for (size_t j = 0; j <= m; j++) {
        double t = (double)j / (double)m, x = mix(from, r, t), w = wide * (t > 0.965 ? 0.8 : 1.) * mix(0.55, 1., ease(0., 0.10, t)), h = wide * 0.13, a = radians(mix(9., 1., t)), z = -droop * t * t;
        D3s ring = {0};
        // Counter-clockwise seen from its tip: its front is where it goes to, +y.
        FOR(D2, q, {{0.30, 0.}}, {{0.22, 0.48}}, {{0.02, 0.62}}, {{-0.34, 0.30}}, {{-0.70, 0.04}}, {{-0.70, -0.02}}, {{-0.30, -0.24}}, {{0.06, -0.40}}, {{0.24, -0.30}}) {
            double y = q.c[0] * w, zz = q.c[1] * h;
            PUSH(mem, ring, stand_of(f, d3(x, y * cos(a) - zz * sin(a), z + y * sin(a) + zz * cos(a))));
        }
        if (j + 1 < m || tip == of) PUSH(mem, main_, ring);
        if (j + 2 == m + 1 && tip != of) PUSH(mem, main_, ring);
        if (j + 1 >= m && tip != of) PUSH(mem, end, AGAIN(mem, ring));
    }
    shell_loft(craft_on(b, bone, of), main_, true, true, true);
    if (end.n > 1) shell_loft(craft_on(b, bone, tip), end, true, true, true);
    // The bright strip along its front.
}

typedef struct { Stand g; } Round;
static D3 at_round(const Round *k, double a, double r, double z) { return stand_of(k->g, d3(r * cos(a), r * sin(a), z)); }
void fly_nozzle(Craft *b, const char *p, const char *parent, Stand f, double r, D3 about_) {
    Mem *mem = b->mem;
    craft_bone(b, p, parent, f.o, about_);
    size_t n = craft_sides(b, 40, 8), leaves = 16;
    Round k = {f};
    shell_hoop(craft_on(b, p, STEEL), f, THE(D2s, {{r * 0.92, -r * 0.08}}, {{r, -r * 0.06}}, {{r * 1.005, r * 0.10}}, {{r * 0.94, r * 0.13}}), n);
    for (size_t i = 0; i < leaves; i++) {
        double a0 = TAU * ((double)i + 0.03) / (double)leaves, a1 = TAU * ((double)i + 0.97) / (double)leaves, am = (a0 + a1) / 2.;
        Rings rings = {0};
        FOR(D3, q, {{0.975, 0.09, 0.050}}, {{0.955, 0.55, 0.052}}, {{0.86, 1.10, 0.042}}, {{0.80, 1.36, 0.020}}) {
            double e = q.c[0] * r, z = q.c[1] * r, t = q.c[2] * r;
            PUSH(mem, rings, KEPT(mem, D3s, at_round(&k, a0, e, z), at_round(&k, am, e * 1.02, z), at_round(&k, a1, e, z), at_round(&k, a1, e - t, z), at_round(&k, am, e * 1.01 - t, z), at_round(&k, a0, e - t, z)));
        }
        shell_loft(craft_on(b, p, i % 2 ? METAL : STEEL), rings, true, true, true);
    }
    // Dark between them, from without too.
    shell_hoop(craft_on(b, p, TRIM), f, THE(D2s, {{r * 0.925, r * 0.10}}, {{r * 0.910, r * 0.55}}, {{r * 0.825, r * 1.10}}, {{r * 0.785, r * 1.28}}), n);
    shell_hoop(craft_on(b, p, TRIM), f, THE(D2s, {{r * 0.77, r * 1.28}}, {{r * 0.86, r * 0.58}}, {{r * 0.88, r * 0.08}}, {{r * 0.80, -r * 0.30}}), n);
    shell_turned(craft_on(b, p, STEEL), f, THE(D2s, {{r * 0.80, -r * 0.31}}, {{r * 0.80, -r * 0.30}}, {{r * 0.5, -r * 0.20}}, {{0., -r * 0.16}}), n / 2);
    FOR(double, x, 0.34, 0.56, 0.74) shell_hoop(craft_on(b, p, STEEL), f, THE(D2s, {{r * (x - 0.022), -r * 0.10}}, {{r * x, -r * 0.14}}, {{r * (x + 0.022), -r * 0.10}}, {{r * x, -r * 0.03}}, {{r * (x - 0.022), -r * 0.10}}), n / 2);
    for (int i = 0; i < 6; i++) shell_rod(craft_on(b, p, STEEL), at_round(&k, TAU * i / 6., r * 0.10, -r * 0.09), at_round(&k, TAU * i / 6., r * 0.84, -r * 0.09), r * 0.014, 6);
    shell_turned(craft_on(b, p, STEEL), f, THE(D2s, {{r * 0.16, -r * 0.25}}, {{r * 0.17, -r * 0.05}}, {{r * 0.10, r * 0.18}}, {{0., r * 0.30}}), 16);
}
void fly_fan(Craft *b, const char *bone, Stand f, double r, size_t blades) {
    Round k = {f};
    shell_turned(craft_on(b, bone, METAL), f, THE(D2s, {{0., -r * 0.42}}, {{r * 0.10, -r * 0.34}}, {{r * 0.22, -r * 0.12}}, {{r * 0.26, r * 0.10}}), 18);
    for (size_t i = 0; i < blades; i++) {
        double a = TAU * (double)i / (double)blades, w = TAU / (double)blades;
        Rings rings = {0};
        FOR(D2, q, {{0.24, 0.80}}, {{1.0, 0.62}}) {
            double e = q.c[0] * r, s = q.c[1] * w * 0.5, z = r * 0.10 * (1.4 - q.c[0]);
            PUSH(b->mem, rings, KEPT(b->mem, D3s, at_round(&k, a - s, e, -z), at_round(&k, a + s, e, z), at_round(&k, a + s * 0.9, e, z + r * 0.02), at_round(&k, a - s * 0.9, e, -z + r * 0.02)));
        }
        shell_loft(craft_on(b, bone, STEEL), rings, true, true, true);
    }
}

// ---- legs
void fly_leg(Craft *b, const char *name, const char *parent, const FlyLeg *l) {
    Mem *mem = b->mem;
    const char *g = craft_name(mem, "gear_%s", name), *hub = craft_name(mem, "hub_%s", name), *wheel = craft_name(mem, "wheel_%s", name);
    double r = l->r;
    // The strut comes down beside the wheel, or between two, or over it into a fork.
    D3 foot = d3(l->axle.c[0] - l->off, l->axle.c[1], l->axle.c[2]), head = l->fork ? dadd(foot, d3(0., 0., l->w.r * 1.22)) : foot, d = dsub(head, l->top);
    size_t n = craft_sides(b, 16, 2);
    craft_bone(b, g, parent, l->top, l->about);
    craft_bone(b, hub, g, foot, d3(0., 0., 1.));
    craft_bone(b, wheel, hub, l->axle, d3(1., 0., 0.));
    Shell *s = craft_on(b, g, STEEL);
    D3 way = dunit(d), cross = dunit(dcross(way, d3(0., 1., 0.)));
    shell_rod(s, dmad(l->top, cross, -r * 2.6), dmad(l->top, cross, r * 2.6), r * 0.9, 12);
    shell_rod(craft_on(b, g, l->of), l->top, dmad(l->top, d, 0.60), r * 1.25, n);
    shell_rod(s, dmad(l->top, d, 0.55), dmad(l->top, d, 0.63), r * 1.5, n);
    shell_rod(craft_on(b, hub, METAL), dmad(l->top, d, 0.58), dmad(l->top, d, 1.), r * 0.86, n);
    // A pair of links behind, a brace, a hose, bands.
    Shell *h = craft_on(b, hub, STEEL);
    D3 a = dadd(dmad(l->top, d, 0.60), d3(0., r * 1.4, 0.)), z = dadd(dmad(l->top, d, 0.97), d3(0., r * 1.1, 0.)), mid = dadd(dlerp(a, z, 0.5), d3(0., r * 3.4, 0.));
    FOR(double, x, -0.55, 0.55) {
        shell_tube(s, THE(D3s, dadd(a, d3(x * r, 0., 0.)), dadd(mid, d3(x * r * 0.7, 0., 0.))), r * 0.30, 6);
        shell_tube(h, THE(D3s, dadd(mid, d3(x * r * 0.7, 0., 0.)), dadd(z, d3(x * r, 0., 0.))), r * 0.30, 6);
    }
    shell_rod(h, dadd(mid, d3(-r * 0.8, 0., 0.)), dadd(mid, d3(r * 0.8, 0., 0.)), r * 0.34, 8);
    // One that folds back has its brace behind, where it goes up with it.
    shell_rod(s, dmad(l->top, d, 0.40), dadd(l->top, d3(0., dlen(d) * (fabs(l->about.c[0]) > 0.7 && !l->fork ? 0.34 : -0.34), -r * 0.5)), r * 0.55, 10);
    shell_tube(craft_on(b, g, TRIM), drawn_curve(mem, THE(D3s, dadd(dmad(l->top, d, 0.04), d3(0., -r * 1.6, 0.)), dadd(dmad(l->top, d, 0.30), d3(0., -r * 1.55, 0.)), dadd(dmad(l->top, d, 0.58), d3(0., -r * 1.6, 0.))), 4), r * 0.18, 6);
    FOR(double, t, 0.18, 0.42) shell_rod(craft_on(b, g, METAL), dmad(l->top, d, t), dmad(l->top, d, t + 0.035), r * 1.36, n);
    // The wheel, and what it sits on. Its outer face looks out on both sides of one that stands alone.
    double half = l->w.wide / 2.;
    Craft *k = craft_half(b);
    k->coarse *= l->w.r < 0.2 ? 2. : l->twin ? 1.9 : 1.15;
    gear_wheel(k, name, l->axle, l->w, false);
    craft_put(b, k, HERE, d3(1., 1., 1.));
    if (l->twin) {
        D3 other = d3(foot.c[0] * 2., 0., 0.);
        craft_put(b, k, (Stand){other, d3(-1., 0., 0.), d3(0., 1., 0.), d3(0., 0., 1.)}, d3(1., 1., 1.));
        shell_rod(h, dadd(l->axle, d3(-l->off * 2., 0., 0.)), l->axle, r * 0.8, 12);
        shell_rod(h, dadd(foot, d3(0., 0., -r)), dadd(foot, d3(0., 0., r * 1.4)), r * 1.15, n);
    } else if (l->fork) {
        double out = half + r * 0.9;
        shell_block(craft_on(b, hub, l->of), stand_at(head), d3(-out - r * 0.4, -r, -r * 0.8), d3(out + r * 0.4, r, r * 0.7), r * 0.3);
        FOR(double, x, -out, out) fly_strut(b, hub, dadd(head, d3(x, 0., 0.)), dadd(foot, d3(x, 0., -r * 0.7)), r * 1.7, r * 0.8, d3(0., 1., 0.), l->of);
        shell_rod(h, dadd(foot, d3(-out - r * 0.7, 0., 0.)), dadd(foot, d3(out + r * 0.7, 0., 0.)), r * 0.55, 10);
        // Its other side is as good, a hair away: in the middle the two would have one edge.
        Craft *q = craft_half(b);
        q->coarse = k->coarse;
        gear_wheel(q, name, d3(0., l->axle.c[1], l->axle.c[2]), (Wheel){l->w.r, l->w.wide * 0.96, l->w.rim, l->w.tread, l->w.kind, 0., l->w.painted, l->w.of}, false);
        EACH(PartAt, p, q->parts) if (p->of != RUBBER) { Shell o = shell_other_side(&p->s); for (size_t i = 0; i < o.p.n; i++) AT(o.p, i).c[0] -= 0.0015; shell_add(craft_on(b, wheel, p->of), &o); }
    } else {
        shell_rod(h, dadd(foot, d3(l->off > 0. ? -r : r, 0., 0.)), l->axle, r * 0.85, 12);
        shell_rod(h, dadd(foot, d3(0., 0., -r * 0.9)), dadd(foot, d3(0., 0., r * 1.6)), r * 1.15, n);
    }
}

// ---- a cockpit
typedef struct { const FlyBody *k; double u, v0, v1; const FlyHood *h; } Bubble;
static double risen(const Bubble *me, D2 q) {
    double t = within((q.c[1] - me->v0) / (me->v1 - me->v0), 0., 1.), u = within(q.c[0] / me->u, -1., 1.);
    return keel_through(me->h->rise, t) * pow(most(1. - u * u, 0.), me->h->round);
}
static D3 bubble_at(const void *of, D2 q) {
    const Bubble *me = of;
    double h = risen(me, q), u = within(q.c[0] / me->u, -1., 1.);
    D3 p = surf_at(fly_on(me->k), q);
    return d3(p.c[0] * (1. + 0.16 * h * (1. - fabs(u))), p.c[1], p.c[2] + 0.022 + h);
}
typedef struct { const Bubble *s; double a, z, side, in, e; } Foot;
static D3 foot_at(const void *of, D2 at) {
    const Foot *me = of;
    double y = mix(me->a + 0.002, me->z - 0.002, (me->side > 0.) == (me->in == 0.) ? at.c[0] : 1. - at.c[0]);
    D3 p = surf_at(fly_on(me->s->k), d2(me->side * me->e, y)), q = bubble_at(me->s, d2(me->side * me->e, y));
    D3 k = dlerp(d3(p.c[0], p.c[1], p.c[2] + 0.002), d3(q.c[0], q.c[1], q.c[2] + (me->in > 0. ? 0.014 : 0.004)), at.c[1]);
    return d3(k.c[0] - me->side * (0.003 + me->in), k.c[1], k.c[2]);
}
/// What shuts it in front and behind, from its edge down to the skin.
typedef struct { const Bubble *s; double y, in, e; bool back; } Sill;
static D3 sill_at(const void *of, D2 at) {
    const Sill *me = of;
    D2 q = d2(mix(-me->e, me->e, me->back ? 1. - at.c[0] : at.c[0]), me->y + me->in * (1. - at.c[1]));
    D3 p = surf_at(fly_on(me->s->k), q), t = bubble_at(me->s, q);
    return dlerp(d3(p.c[0] * 1.004, p.c[1], p.c[2] - 0.004), d3(t.c[0], t.c[1], t.c[2] - 0.002), at.c[1]);
}
void fly_hood(Craft *b, const char *parent, const FlyBody *k, const FlyHood *h) {
    Mem *mem = b->mem;
    Bubble s = {k, h->u, fly_along(k, h->front), fly_along(k, h->back), h};
    Surf on = {bubble_at, &s};
    Lay l = craft_lay(b, 0.07), fine = {.step = l.step, .gap = 0.0015, .r = 0.003, .deep = 0.016, .back = true}, glass = {.step = l.step, .r = 0.0015, .deep = 0.004, .out = -0.005};
    double e = 0.975 * h->u, bar = h->frame;
    size_t n = h->cuts.n - 1;
    const char *made = parent;
    for (size_t i = 0; i < n; i++) {
        const char *bone = h->bones[i];
        if (!craft_is(bone, parent) && !craft_is(bone, made)) { craft_bone(b, bone, parent, h->hinge, h->about); made = bone; }
        double a = fly_along(k, AT(h->cuts, i)), z = fly_along(k, AT(h->cuts, i + 1));
        Outlines holes = {0};
        // One pane, or three with bars along between them.
        FOR(double, x, -1., 0., 1.) {
            double x0 = !h->bars ? -e + bar : x < 0. ? -e + bar : x > 0. ? e * 0.42 + bar * 0.4 : -e * 0.42 + bar * 0.4, x1 = !h->bars ? e - bar : x < 0. ? -e * 0.42 - bar * 0.4 : x > 0. ? e - bar : e * 0.42 - bar * 0.4;
            if (h->bars || x == 0.) PUSH(mem, holes, drawn_boxed(mem, x0, a + bar, x1, z - bar, least(0.05, (x1 - x0) * 0.2)));
        }
        Outlines panes = {0};
        EACH(D2s, o, holes) PUSH(mem, panes, car_drawn_in(mem, on, o, -0.010));
        shell_panel(craft_on(b, bone, h->of), on, KEPT(mem, D2s, {{-e, a}}, {{e, a}}, {{e, z}}, {{-e, z}}), holes, fine);
        EACH(D2s, o, panes) shell_panel(craft_on(b, bone, GLASS), on, o, (Outlines){0}, glass);
        size_t m = craft_sides(b, 10, 2);
        if (i == 0 || i + 1 == n) FOR(double, behind, 0., 1.) {
            if (behind > 0. ? i + 1 < n : i > 0) continue;
            FOR(double, in, 0., 0.005) {
                Sill f = {&s, behind > 0. ? z - 0.004 : a + 0.004, behind > 0. ? -in : in, e * 0.995, (behind > 0.) != (in > 0.)};
                shell_grid(craft_on(b, bone, h->of), (Surf){sill_at, &f}, m * 2, 1, true);
            }
        }
        FOR(double, side, -1., 1.) FOR(double, in, 0., 0.012) {
            Foot f = {&s, a, z, side, in, e};
            shell_grid(craft_on(b, bone, h->of), (Surf){foot_at, &f}, m, 1, true);
        }
    }
}
typedef struct { Mem *mem; const FlyBody *k; D2s o; double half, mid, long_; } Rim2;
static D3s rim_ring(const Rim2 *me, double in, double z) {
    // Inward level with the ground: along a side that stands upright the skin would only lead up.
    D3s r = {0};
    EACH(D2, q, me->o) { D3 p = surf_at(fly_on(me->k), q); PUSH(me->mem, r, d3(p.c[0] * (1. - in / me->half), me->mid + (p.c[1] - me->mid) * (1. - in / me->long_), p.c[2] + z)); }
    return r;
}
void fly_tub(Craft *b, const char *bone, const FlyBody *k, D2s o, double floor_, Stuff edge, double thick) {
    Mem *mem = b->mem;
    o = drawn_walked(mem, o, 0.10);
    if (drawn_area(o) < 0.) o = drawn_reversed(mem, o);
    double t = thick, u = 0., front = 1e9, back = -1e9;
    EACH(D2, q, o) { D3 p = surf_at(fly_on(k), q); u = most(u, q.c[0]); front = least(front, p.c[1]); back = most(back, p.c[1]); }
    double half = 0.;
    EACH(D2, q, o) half = most(half, surf_at(fly_on(k), q).c[0]);
    Rim2 rim = {mem, k, o, half, (front + back) / 2., (back - front) / 2.};
    shell_loft(craft_on(b, bone, edge), THE(Rings, rim_ring(&rim, 0., -t * 2.2), rim_ring(&rim, 0., t * 0.7), rim_ring(&rim, t * 0.3, t), rim_ring(&rim, t * 0.8, t), rim_ring(&rim, t * 1.1, t * 0.7), rim_ring(&rim, t * 2., -0.05)), true, false, false);
    D3s top = rim_ring(&rim, t * 2., -0.05), low = {0};
    double mid = (front + back) / 2.;
    EACH(D3, p, top) PUSH(mem, low, d3(p.c[0] * 0.90, mix(p.c[1], mid, 0.06), floor_));
    shell_loft(craft_on(b, bone, CABIN), THE(Rings, top, low), true, false, true);
    // Frames and a rail along its walls.
    FOR(double, side, -1., 1.) {
        D3s line = {0};
        for (size_t i = 0; i <= 6; i++) { D2 q = d2(side * u * 0.985, fly_along(k, mix(front + 0.08, back - 0.08, (double)i / 6.))); D3 p = surf_at(fly_on(k), q); PUSH(mem, line, d3(p.c[0] * 0.90, p.c[1], p.c[2] - 0.13)); }
        shell_tube(craft_on(b, bone, STEEL), line, 0.012, 6);
        FOR(double, t, 0.22, 0.5, 0.78) { D3 p = AT(line, place(t * 6.)); shell_block(craft_on(b, bone, CABIN), stand_at(d3(p.c[0], p.c[1], 0.)), d3(-0.018, -0.014, floor_), d3(0.018, 0.014, p.c[2] + 0.02), 0.003); }
    }
}
void fly_board(Craft *b, const char *bone, Stand f, double w, double h, bool modern) {
    Mem *mem = b->mem;
    shell_slab(craft_on(b, bone, CABIN), f, drawn_round(mem, THE(D3s, {{-w, -h, 0.02}}, {{w, -h, 0.02}}, {{w * 0.96, h * 0.45, 0.05}}, {{w * 0.45, h, 0.06}}, {{-w * 0.45, h, 0.06}}, {{-w * 0.96, h * 0.45, 0.05}}), 3), -0.05, 0., 0.008);
    // A hood against the sun over it.
    D3s line = {0};
    FOR(D2, q, {{-0.99, 0.30}}, {{-0.93, 0.56}}, {{-0.48, 1.04}}, {{0., 1.10}}, {{0.48, 1.04}}, {{0.93, 0.56}}, {{0.99, 0.30}}) PUSH(mem, line, stand_of(f, d3(q.c[0] * w, q.c[1] * h, 0.02)));
    shell_swept(craft_on(b, bone, TRIM), line, THE(D2s, {{-0.070, -0.024}}, {{0.060, -0.018}}, {{0.060, 0.006}}, {{-0.070, 0.004}}), stand_dir(f, d3(0., 1., 0.)), false);
    if (modern) {
        double a = least(w * 0.29, h * 0.52);
        FOR(double, x, -0.64, 0., 0.64) gear_screen(b, bone, stand_move(f, d3(x * w, -h * 0.05, 0.004)), a, a * 1.02);
        for (size_t i = 0; i < 9; i++) shell_block(craft_on(b, bone, i % 4 == 1 ? AMBER : i % 4 == 3 ? GLOW : TRIM), stand_move(f, d3(w * (-0.72 + 0.18 * (double)i), -h * 0.84, 0.)), d3(-0.011, -0.009, 0.), d3(0.011, 0.009, 0.007), 0.002);
        return;
    }
    double r = least(w / 3.6, h / 2.5) * 0.92;
    size_t i = 0;
    FOR(D3, q, {{-0.68, 0.06, 0.92}}, {{0.68, 0.06, 0.92}}, {{0., 0.42, 1.18}}, {{-0.36, 0.40, 0.82}}, {{0.36, 0.40, 0.82}}, {{-0.34, -0.38, 1.}}, {{0.34, -0.38, 1.}}, {{0., -0.42, 0.78}}, {{-0.72, -0.62, 0.62}}, {{0.72, -0.62, 0.62}})
        gear_dial(b, bone, stand_move(f, d3(q.c[0] * w, q.c[1] * h, 0.001)), r * q.c[2], PICK(double, i++, 0.32, 0.7, 0.5, 0.15, 0.62, 0.44, 0.28, 0.81, 0.36, 0.55));
    for (size_t j = 0; j < 7; j++) shell_rod(craft_on(b, bone, METAL), stand_of(f, d3(w * (-0.30 + 0.10 * (double)j), -h * 0.88, 0.)), stand_of(f, d3(w * (-0.30 + 0.10 * (double)j), -h * 0.86, 0.022)), 0.0045, 6);
}
void fly_stick(Craft *b, const char *name, const char *parent, D3 at, double high) {
    craft_bone(b, name, parent, at, d3(1., 0., 0.));
    shell_turned(craft_on(b, name, TRIM), stand_at(at), THE(D2s, {{0.055, 0.}}, {{0.045, 0.03}}, {{0.030, 0.06}}, {{0.018, 0.09}}), 12);
    D3 top = dadd(at, d3(0., high * 0.10, high));
    shell_tube(craft_on(b, name, STEEL), drawn_curve(b->mem, THE(D3s, at, dadd(at, d3(0., -high * 0.04, high * 0.5)), top), 4), 0.012, 8);
    shell_turned(craft_on(b, name, TRIM), stand_along(dadd(top, d3(0., 0., -0.02)), d3(0., -0.15, 1.), d3(1., 0., 0.)), THE(D2s, {{0.016, 0.}}, {{0.021, 0.02}}, {{0.018, 0.05}}, {{0.023, 0.09}}, {{0.024, 0.115}}, {{0.012, 0.13}}, {{0., 0.132}}), 12);
    shell_stud(craft_on(b, name, RED), dadd(top, d3(0., -0.030, 0.085)), d3(0., -0.95, 0.2), 0.006, 8);
}
void fly_throttle(Craft *b, const char *name, const char *parent, D3 at) {
    shell_block(craft_on(b, parent, CABIN), stand_at(at), d3(-0.045, -0.13, -0.10), d3(0.045, 0.13, 0.), 0.012);
    craft_bone(b, name, parent, at, d3(1., 0., 0.));
    FOR(double, x, -0.018, 0.018) {
        shell_rod(craft_on(b, name, STEEL), dadd(at, d3(x, 0., -0.02)), dadd(at, d3(x, 0.03, 0.11)), 0.0055, 6);
        shell_turned(craft_on(b, name, x < 0. ? TRIM : RED), stand_at(dadd(at, d3(x, 0.03, 0.105))), THE(D2s, {{0.008, 0.}}, {{0.015, 0.010}}, {{0.014, 0.024}}, {{0., 0.030}}), 10);
    }
}
void fly_belts(Craft *b, const char *bone, Stand f, Stuff of) {
    Mem *mem = b->mem;
    FOR(double, x, -0.085, 0.085)
        shell_swept(craft_on(b, bone, of), drawn_curve(mem, THE(D3s, stand_of(f, d3(x, 0.20, 0.62)), stand_of(f, d3(x * 0.95, 0.155, 0.45)), stand_of(f, d3(x * 0.85, 0.095, 0.24)), stand_of(f, d3(x * 0.4, 0.0, 0.115))), 4),
            drawn_boxed(mem, -0.022, -0.003, 0.022, 0.003, 0.001), stand_dir(f, d3(0., -1., 0.3)), false);
}

Stuff fly_by(const void *of, size_t i, size_t j) { return (*(const FlyOf *)of)(i, j); }
Stuff fly_paint(size_t i, size_t j) { (void)i; (void)j; return PAINT; }
Stand fly_to_pilot(D3 at, double back) { return stand_turn((Stand){at, d3(-1., 0., 0.), d3(0., 0., 1.), d3(0., 1., 0.)}, 0, -back); }
Reals fly_lines(Mem *mem, const FlyBody *k, Reals ys) { Reals out = {0}; EACH(double, y, ys) PUSH(mem, out, fly_along(k, y)); return out; }
void fly_pedals(Craft *b, const char *bone, D3 at) {
    FOR(double, x, -0.12, 0.12) {
        shell_rod(craft_on(b, bone, STEEL), dadd(at, d3(x, -0.20, 0.02)), dadd(at, d3(x, 0., 0.06)), 0.010, 8);
        shell_block(craft_on(b, bone, STEEL), stand_turn(stand_at(dadd(at, d3(x, -0.02, 0.09))), 0, 60.), d3(-0.045, -0.06, 0.), d3(0.045, 0.06, 0.012), 0.004);
    }
}

void fly_headlamp(Craft *b, const char *bone, Stand f, double r) {
    gear_bowl(b, bone, f, r, LAMP);
    shell_turned(craft_on(b, bone, METAL), f, THE(D2s, {{0., -r * 1.02}}, {{r * 0.34, -r * 0.98}}, {{r * 0.70, -r * 0.72}}, {{r * 0.96, -r * 0.30}}, {{r * 1.05, -r * 0.05}}, {{r * 1.04, 0.}}, {{r * 1.0, 0.}}), craft_sides(b, 20, 4));
}
