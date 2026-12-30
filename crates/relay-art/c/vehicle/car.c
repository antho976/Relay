// A hatchback of five doors and a pickup: one shell drawn over rows of points, its doors, lids, lamps and glass cut
// out of it along lines drawn as on a plan.
// The C of src/vehicle/car.rs.
#include <float.h>
#include "vehicle/parts.h"

typedef struct { D2 a; double b; } Lamp;
LIST(Lamp, Lamps);
typedef struct { Stuff a; double b; double c; } Tup2;
typedef struct { const char *a; D2s b; D2s c; D2s d; D2 e; } Tup3;
typedef struct { const char *a; double b; } Tup5;
typedef struct { D2 a; D2 b; } Tup6;
typedef struct { double a; double b; Stuff c; } Tup7;
/// What a body is drawn from. `y` runs from the nose (less than 0) to the tail.
typedef struct {
    /// Its widest line from the middle of the nose round the left to the middle of the tail.
    D2s plan;
    /// Sections from the sill up to the glass, (in, up): at the nose, over a front wheel, at a door, over a rear wheel, at the tail.
    Outlines cut;
    /// Which columns those are at.
    Spots at;
    /// How many columns from the nose the bonnet lies between, and where each of them ends at the foot of the windscreen.
    D3s cowl;
    /// The foot of the glass and the edge of the roof, from the middle of the windscreen round to the middle of the back.
    D3s foot, roof;
    /// Where the roof's middle line is, a point a column.
    D3s ridge;
    D2s wheels;
    double r;
} Plan;

typedef struct { Wrap front; Wrap side; Wrap glass; double split, arch; D2s wheels; } Body;

static Reals blend(Mem *mem, Spots at, size_t i) {
    Reals w = KEPT(mem, Reals, 0., 0., 0., 0., 0.);
    size_t k = 5;
    for (size_t i2 = 0; i2 < at.n; i2++) { size_t a = AT(at, i2); if (i <= a) { k = i2; break; } }
    if (k == 0) {
        AT(w, 0) = 1.;
    } else if (k == 5) {
        AT(w, 4) = 1.;
    } else {
        size_t i3 = AT(at, k) - AT(at, k - 1);
        double t = (double)(i - AT(at, k - 1)) / (double)(i3 > 1 ? i3 : 1);
        t = t * t * (3. - 2. * t);
        AT(w, k) = t;
        AT(w, k - 1) = 1. - t;
    }
    return w;
}
typedef struct { D3s top; const Plan *p; } BodyNewBonnet;
static D3 body_new_bonnet(const BodyNewBonnet *me, size_t i, double t) {
    D3 a = AT(me->top, i), b = AT(me->p->cowl, i), q = dlerp(a, b, t);
    return d3(q.c[0], q.c[1], q.c[2] + (1. - t) * t * 4. * 0.035);
}

typedef struct { D3s foot2; const Plan *p; } BodyNewBow;
static D3 body_new_bow(const BodyNewBow *me, size_t i, double t) {
    D3 a = AT(me->foot2, i), b = AT(me->p->roof, i), q = dlerp(a, b, t), o = dunit(d3(q.c[0], (q.c[1] - 0.4) * 0.5, 0.));
    return dmad(q, o, 4. * t * (1. - t) * 0.018);
}

static Body body_new(Mem *mem, const Plan *p) {
    size_t n = p->plan.n;
    D2s out = {0};
    for (size_t i = 0; i < n; i++) {
        D2 a = i == 0 ? d2(-AT(p->plan, 1).c[0], AT(p->plan, 1).c[1]) : AT(p->plan, i - 1);
        D2 b = i + 1 == n ? d2(-AT(p->plan, n - 2).c[0], AT(p->plan, n - 2).c[1]) : AT(p->plan, i + 1);
        D2 t = d2(b.c[0] - a.c[0], b.c[1] - a.c[1]);
        double l = hypot(t.c[0], t.c[1]);
        PUSH(mem, out, d2(t.c[1] / l, -t.c[0] / l));
    }
    size_t m = AT(p->cut, 0).n;
    Rings rows = {0};
    for (size_t j = 0; j < m; j++) {
        D3s ring = {0};
        for (size_t i2 = 0; i2 < n; i2++) {
            Reals w = blend(mem, p->at, i2);
            D2 x = d2(0., 0.);
            for (size_t k = 0; k < 5; k++) {
                double a = x.c[0], b = x.c[1];
                x = d2(a + AT(w, k) * AT(AT(p->cut, k), j).c[0], b + AT(w, k) * AT(AT(p->cut, k), j).c[1]);
            }
            double inn = x.c[0], z = x.c[1];
            PUSH(mem, ring, d3(AT(p->plan, i2).c[0] - AT(out, i2).c[0] * inn, AT(p->plan, i2).c[1] - AT(out, i2).c[1] * inn, z));
        }
        PUSH(mem, rows, ring);
    }
    // One row more, in under the glass or on over the bonnet.
    size_t c = p->cowl.n;
    D3s top = AGAIN(mem, AT(rows, m - 1));
    BodyNewBonnet bonnet = {top, p};
    D3s ring = {0};
    for (size_t i2 = 0; i2 < n; i2++) {
        D3 x;
        if (i2 < c) {
            x = body_new_bonnet(&bonnet, i2, 0.22);
        } else {
            D3 q = AT(top, i2);
            x = d3(q.c[0] - AT(out, i2).c[0] * 0.05, q.c[1] - AT(out, i2).c[1] * 0.05, q.c[2] + 0.004);
        }
        PUSH(mem, ring, x);
    }
    PUSH(mem, rows, ring);
    double v = (double)(m / 2);
    Wrap side = wrap_new(mem, lattice_new(mem, AGAIN(mem, rows), true, true), (double)AT(p->at, 2), v);
    Rings lid = {0};
    EACH(D3s, r, rows) PUSH(mem, lid, AGAIN(mem, PART(r, 0, c)));
    FOR(double, t, 0.48, 0.76, 1.) {
        D3s ring2 = {0};
        for (size_t i3 = 0; i3 < c; i3++) PUSH(mem, ring2, body_new_bonnet(&bonnet, i3, t));
        PUSH(mem, lid, ring2);
    }
    Wrap front = wrap_new(mem, lattice_new(mem, lid, true, false), (double)c - 1., v);
    // The glass stands on the skin's own upper edge, wherever that is.
    size_t g = p->foot.n;
    D3s edge = {0};
    for (size_t i3 = 0; i3 <= (n - 1) * 8; i3++) PUSH(mem, edge, lattice_at(&side.net, (double)i3 / 8., (double)(m - 1)));
    D3s foot2 = {0};
    for (size_t i4 = 0; i4 < p->foot.n; i4++) {
        D3 q = AT(p->foot, i4);
        double k = ease(1.2, 2.6, (double)i4);
        bool any = false;
        D3 near = {0};
        for (size_t j2 = 0; j2 < edge.n - 1; j2++) {
            D3 a = AT(edge, j2), b = AT(edge, j2 + 1), d = dsub(b, a);
            double t2 = within(ddot(dsub(q, a), d3(d.c[0], d.c[1], 0.)) / most(d.c[0] * d.c[0] + d.c[1] * d.c[1], 1e-9), 0., 1.);
            D3 p2 = dlerp(a, b, t2);
            if (!any || before(hypot(p2.c[0] - q.c[0], p2.c[1] - q.c[1]), hypot(near.c[0] - q.c[0], near.c[1] - q.c[1]))) { near = p2; any = true; }
        }
        D3 inn = dunit(d3(near.c[0], (near.c[1] - 0.5) * 0.4, 0.));
        PUSH(mem, foot2, dlerp(q, dadd(dmad(near, inn, -0.016), d3(0., 0., -0.004)), k));
    }
    BodyNewBow bow = {foot2, p};
    Rings rows2 = {0};
    FOR(double, t2, 0., 0.34, 0.70, 0.93) {
        D3s ring2 = {0};
        for (size_t i5 = 0; i5 < g; i5++) PUSH(mem, ring2, body_new_bow(&bow, i5, t2));
        PUSH(mem, rows2, ring2);
    }
    PUSH(mem, rows2, AGAIN(mem, p->roof));
    FOR(D2, q, {{0.10, 0.018}}, {{0.45, 0.036}}, {{1., 0.042}}) {
        double t3 = q.c[0], up = q.c[1];
        D3s ring2 = {0};
        for (size_t i5 = 0; i5 < g; i5++) {
            D3 a = AT(p->roof, i5), b = AT(p->ridge, i5), q2 = dlerp(a, b, t3);
            PUSH(mem, ring2, d3(q2.c[0], q2.c[1], t3 == 1. ? b.c[2] : most(q2.c[2], a.c[2] + up * 0.6)));
        }
        PUSH(mem, rows2, ring2);
    }
    Wrap glass = wrap_new(mem, lattice_new(mem, rows2, true, true), (double)g / 2., 2.);
    return (Body){.front = front, .side = side, .glass = glass, .split = wrap_col(&side, (double)c - 2.), .arch = p->r, .wheels = p->wheels};
}

/// The painted skin under the glass, unrolled: metres along from the middle of the nose, and up.
static D3 body_hull(const Body *k, D2 q) {
    bool left = q.c[0] >= 0.;
    double s = least(fabs(q.c[0]), 2. * wrap_long(&k->side) - fabs(q.c[0]));
    bool over = fabs(q.c[0]) > wrap_long(&k->side);
    D3 p = s < k->split ? wrap_at(&k->front, d2(s, q.c[1])) : wrap_at(&k->side, d2(s, q.c[1]));
    // Its arches stand out round the wheels.
    EACH(D2, w, k->wheels) {
        double d = hypot(p.c[1] - w.c[0], p.c[2] - w.c[1]);
        p.c[0] += sign_of(p.c[0]) * 0.024 * (1. - ease(0.0, 0.11, d - k->arch)) * ease(0.45, 0.72, fabs(p.c[0])) * ease(-0.25, -0.05,
            p.c[2] - w.c[1] + 0.10);
    }
    return left != over ? p : d3(-p.c[0], p.c[1], p.c[2]);
}
static bool body_side_on(const void *of, D3 p) { (void)of; return p.c[0] > 0.6; }

static bool body_side_on2(const void *of, D3 p) { (void)of; return p.c[0] > 0.5; }

/// Where on it one sees (y, z) from the left; (x, z) from in front or behind; (x, y) from above.
static D2 body_side(const Body *k, double y, double z) {
    return y < lattice_at(&k->side.net, 6., 5.).c[1] ? wrap_seen(&k->front, 1, 2, d2(y, z), (Which){body_side_on, NULL}) : wrap_seen(&k->side, 1, 2,
        d2(y, z), (Which){body_side_on2, NULL});
}
static bool body_nose_on(const void *of, D3 p) { (void)of; return p.c[1] < -1.2; }

static D2 body_nose(const Body *k, double x, double z) {
    D2 q = wrap_seen(&k->front, 0, 2, d2(fabs(x), z), (Which){body_nose_on, NULL});
    return d2(q.c[0] * sign_of(x), q.c[1]);
}
static bool body_tail_on(const void *of, D3 p) { (void)of; return p.c[1] > 1.2; }

static D2 body_tail(const Body *k, double x, double z) {
    D2 q = wrap_seen(&k->side, 0, 2, d2(fabs(x), z), (Which){body_tail_on, NULL});
    return x >= 0. ? q : d2(2. * wrap_long(&k->side) - q.c[0], q.c[1]);
}
static bool body_lid_on(const void *of, D3 p) { (void)of; return p.c[2] > 0.70; }

/// The bonnet from above.
static D3 body_lid(const Body *k, D2 q) {
    D2 s = wrap_seen(&k->front, 0, 1, d2(fabs(q.c[0]), q.c[1]), (Which){body_lid_on, NULL});
    D3 p = wrap_at(&k->front, s);
    return d3(p.c[0] * (q.c[0] < 0. ? -1. : 1.), p.c[1], p.c[2]);
}
static bool body_over_on(const void *of, D3 p) { (void)of; return p.c[2] > 0.70; }

static D2 body_over(const Body *k, double x, double y) { return wrap_seen(&k->front, 0, 1, d2(x, y), (Which){body_over_on, NULL}); }
/// The glasshouse, unrolled the same way.
static D3 body_house(const Body *k, D2 q) {
    double whole_ = wrap_long(&k->glass);
    bool over = fabs(q.c[0]) > whole_;
    D3 p = wrap_at(&k->glass, d2(over ? 2. * whole_ - fabs(q.c[0]) : fabs(q.c[0]), q.c[1]));
    return (q.c[0] >= 0.) != over ? p : d3(-p.c[0], p.c[1], p.c[2]);
}
static bool body_pane_on(const void *of, D3 p) { (void)of; return p.c[0] > 0.45 && p.c[2] < 1.6; }

static D2 body_pane(const Body *k, double y, double z) { return wrap_seen(&k->glass, 1, 2, d2(y, z), (Which){body_pane_on, NULL}); }
static bool body_top_on(const void *of, D3 p) { (void)of; return p.c[2] > 1.2; }

static D3 body_top(const Body *k, D2 q) {
    D2 s = wrap_seen(&k->glass, 0, 1, d2(fabs(q.c[0]), q.c[1]), (Which){body_top_on, NULL});
    D3 p = wrap_at(&k->glass, s);
    return d3(p.c[0] * (q.c[0] < 0. ? -1. : 1.), p.c[1], p.c[2]);
}

/// An outline whose gentle corners are a curve through them: only what turns by more than fifty degrees stays a corner.
static D2s eased(Mem *mem, Surf s, D2s o) {
    size_t n = o.n, first = n;
    Flags sharp = {0};
    for (size_t i = 0; i < n; i++) {
        D3 a = surf_at(s, AT(o, (i + n - 1) % n)), b = surf_at(s, AT(o, i)), c = surf_at(s, AT(o, (i + 1) % n));
        bool is = ddot(dunit(dsub(b, a)), dunit(dsub(c, b))) < 0.64;
        PUSH(mem, sharp, is);
        if (is && first == n) first = i;
    }
    if (first == n) return o;
    D2s to = {0};
    D3s run = {0};
    for (size_t k = 0; k <= n; k++) {
        size_t i = (first + k) % n;
        D2 q = AT(o, i);
        PUSH(mem, run, d3(q.c[0], q.c[1], 0.));
        if (!k || !AT(sharp, i)) continue;
        D3s line = run.n > 2 ? drawn_curve(mem, run, 4) : run;
        for (size_t j = 0; j + 1 < line.n; j++) PUSH(mem, to, d2(AT(line, j).c[0], AT(line, j).c[1]));
        run = KEPT(mem, D3s, {{q.c[0], q.c[1], 0.}});
    }
    return to;
}

/// Glass in an opening, with the black seal round it.
void car_glaze(Craft *b, const char *bone, Surf s, D2s hole, double seal, double step) {
    Mem *mem = b->mem;
    Lay l = (Lay){.step = craft_step(b, step), .gap = 0.0004, .r = 0.002, .deep = 0.006, .out = -0.004};
    // The seal is the opening less the opening drawn in: its inner line is found by laying a panel with a wide gap.
    D2s inner = car_drawn_in(mem, s, hole, seal);
    shell_panel(craft_on(b, bone, TRIM), s, hole, THE(Outlines, inner), l);
    Lay g = (Lay){.step = craft_step(b, step * 1.4), .out = -0.0062};
    shell_panel(craft_on(b, bone, GLASS), s, car_drawn_in(mem, s, hole, seal * 0.6), (Outlines){0}, g);
}

typedef struct { Surf s; D3 w; } DrawnInSide;
static D3 drawn_in_side(const DrawnInSide *me, D2 a, D2 b) { return dunit(dcross(dsub(surf_at(me->s, b), surf_at(me->s, a)), me->w)); }

/// An outline on a surface drawn in by so many metres.
D2s car_drawn_in(Mem *mem, Surf s, D2s o, double by) {
    o = AGAIN(mem, o);
    if (drawn_area(o) < 0.) TURNED_ROUND(o);
    size_t n = o.n;
    D2s o2 = {0};
    for (size_t i = 0; i < n; i++) {
        D2 a = AT(o, (i + n - 1) % n), q = AT(o, i), c = AT(o, (i + 1) % n);
        double e = 1e-3;
        D3 u = dmul(dsub(surf_at(s, d2(q.c[0] + e, q.c[1])), surf_at(s, d2(q.c[0] - e, q.c[1]))), 0.5 / e);
        D3 v = dmul(dsub(surf_at(s, d2(q.c[0], q.c[1] + e)), surf_at(s, d2(q.c[0], q.c[1] - e))), 0.5 / e);
        D3 w = dunit(dcross(u, v));
        DrawnInSide side = {s, w};
        D3 x = drawn_in_side(&side, a, q), y = drawn_in_side(&side, q, c);
        D3 m = dmul(dadd(x, y), -by / most(1. + ddot(x, y), 0.35));
        double aa = ddot(u, u) + 1e-9, ab = ddot(u, v), bb = ddot(v, v) + 1e-9, p = ddot(u, m), r = ddot(v, m);
        double d = aa * bb - ab * ab;
        PUSH(mem, o2, d2(q.c[0] + (p * bb - r * ab) / d, q.c[1] + (r * aa - p * ab) / d));
    }
    return drawn_uncrossed(mem, o2);
}

static const double HATCH_R = 0.325;

static Plan hatch(Mem *mem) {
    D2s plan = KEPT(mem, D2s, {{0., -2.17}}, {{0.36, -2.155}}, {{0.64, -2.10}}, {{0.815, -1.965}}, {{0.885, -1.74}}, {{0.905, -1.42}},
        {{0.895, -1.06}}, {{0.89, -0.65}}, {{0.892, -0.10}}, {{0.897, 0.45}}, {{0.905, 0.95}}, {{0.912, 1.33}}, {{0.895, 1.68}}, {{0.84, 1.93}},
        {{0.67, 2.08}}, {{0.36, 2.125}}, {{0., 2.135}});
    D2s nose = KEPT(mem, D2s, {{0.13, 0.19}}, {{0.035, 0.225}}, {{0.005, 0.30}}, {{0., 0.40}}, {{0.012, 0.49}}, {{0.030, 0.565}}, {{0.052, 0.615}},
        {{0.085, 0.655}}, {{0.135, 0.690}}, {{0.20, 0.715}});
    D2s wing = KEPT(mem, D2s, {{0.10, 0.19}}, {{0.035, 0.225}}, {{0.02, 0.33}}, {{0.012, 0.44}}, {{0.005, 0.55}}, {{0., 0.64}}, {{0.004, 0.70}},
        {{0.022, 0.755}}, {{0.062, 0.800}}, {{0.125, 0.828}});
    D2s door = KEPT(mem, D2s, {{0.10, 0.19}}, {{0.035, 0.225}}, {{0.018, 0.32}}, {{0.058, 0.41}}, {{0.040, 0.56}}, {{0.004, 0.735}}, {{0.0, 0.795}},
        {{0.016, 0.840}}, {{0.050, 0.893}}, {{0.086, 0.932}});
    D2s hip = KEPT(mem, D2s, {{0.10, 0.20}}, {{0.035, 0.235}}, {{0.02, 0.33}}, {{0.022, 0.43}}, {{0.010, 0.57}}, {{0., 0.74}}, {{0.002, 0.815}},
        {{0.022, 0.870}}, {{0.062, 0.928}}, {{0.110, 0.975}});
    D2s tail = KEPT(mem, D2s, {{0.16, 0.24}}, {{0.045, 0.28}}, {{0.005, 0.38}}, {{0., 0.50}}, {{0.022, 0.585}}, {{0.038, 0.68}}, {{0.036, 0.79}},
        {{0.036, 0.90}}, {{0.075, 0.975}}, {{0.150, 1.018}});
    D3s cowl = KEPT(mem, D3s, {{0., -1.10, 0.915}}, {{0.20, -1.095, 0.915}}, {{0.38, -1.07, 0.914}}, {{0.52, -1.03, 0.913}}, {{0.63, -0.985, 0.912}},
        {{0.70, -0.935, 0.911}}, {{0.745, -0.88, 0.912}}, {{0.775, -0.80, 0.915}}, {{0.80, -0.4, 0.92}});
    D3s foot = KEPT(mem, D3s, {{0., -1.08, 0.915}}, {{0.36, -1.055, 0.915}}, {{0.63, -0.975, 0.913}}, {{0.765, -0.83, 0.915}},
        {{0.806, -0.55, 0.925}}, {{0.812, -0.10, 0.937}}, {{0.812, 0.45, 0.950}}, {{0.806, 0.95, 0.966}}, {{0.785, 1.42, 0.988}},
        {{0.725, 1.74, 1.008}}, {{0.56, 1.915, 1.018}}, {{0.30, 1.972, 1.020}}, {{0., 1.985, 1.020}});
    D3s roof = KEPT(mem, D3s, {{0., -0.30, 1.405}}, {{0.28, -0.285, 1.402}}, {{0.475, -0.24, 1.392}}, {{0.562, -0.13, 1.380}},
        {{0.588, 0.04, 1.386}}, {{0.598, 0.28, 1.396}}, {{0.597, 0.62, 1.396}}, {{0.588, 0.98, 1.383}}, {{0.565, 1.30, 1.362}},
        {{0.522, 1.52, 1.345}}, {{0.41, 1.635, 1.338}}, {{0.22, 1.675, 1.338}}, {{0., 1.685, 1.338}});
    D3s ridge = {0};
    FOR(double, y, -0.10, -0.08, -0.02, 0.08, 0.20, 0.38, 0.62, 0.90, 1.14, 1.32, 1.44, 1.50, 1.52) {
        PUSH(mem, ridge, d3(0., y, 1.462 - 0.045 * power((y - 0.45) / 1.0, 2)));
    }
    return (Plan){.plan = plan, .cut = KEPT(mem, Outlines, nose, wing, door, hip, tail), .at = KEPT(mem, Spots, 2, 5, 8, 11, 14), .cowl = cowl,
        .foot = foot, .roof = roof, .ridge = ridge, .wheels = KEPT(mem, D2s, {{-1.33, HATCH_R}}, {{1.31, HATCH_R}}), .r = HATCH_R * 1.13};
}

/// Arch of a wheel as drawn from the side, from its front foot over the top to its back foot.
static D2s arch(Mem *mem, double y, double z, double r, double low) {
    double a = degrees(asin(within((low - z) / r, -1., 1.)));
    return drawn_arc(mem, y, z, r, 180. - a, a, 20);
}

/// Bars across an opening, from side to side: lines of a surface, `inn` metres in.
void car_bars(Craft *b, const char *bone, Surf s, D2 x, Reals y, double inn, double h, Stuff m) {
    Mem *mem = b->mem;
    size_t n = craft_sides(b, 14, 2);
    EACH(double, y2, y) {
        D3s line = {0};
        for (size_t i = 0; i <= n; i++) {
            D2 q = d2(mix(x.c[0], x.c[1], (double)i / (double)n), y2);
            PUSH(mem, line, dmad(surf_at(s, q), surf_way(s, q), -inn));
        }
        shell_swept(craft_on(b, bone, m), line, THE(D2s, {{-h * 1.3, -h * 0.5}}, {{h * 1.3, -h * 0.5}}, {{h * 1.3, h * 0.1}}, {{h * 0.6, h * 0.5}},
            {{-h * 0.6, h * 0.5}}, {{-h * 1.3, h * 0.1}}), d3(0., 0., 1.), false);
    }
}

/// A headlamp in an opening of the skin: a dark well, two lenses, a bright line, a clear cover.
static void headlamp(Craft *b, const char *bone, Surf s, D2s hole, Lamps eyes, D2s bright) {
    Mem *mem = b->mem;
    Lay l = craft_lay(b, 0.06);
    shell_panel(craft_on(b, bone, TRIM), s, hole, (Outlines){0}, (Lay){.step = l.step, .out = -0.062, .back = l.back, .flip = l.flip});
    EACH(Lamp, l2, eyes) {
        D2 q = l2.a;
        double r = l2.b;
        D3 p = surf_at(s, q), w = surf_way(s, q);
        // They look ahead more than the skin does.
        w = dunit(dadd(dmul(w, 0.35), d3(0., -1., 0.)));
        gear_bowl(b, bone, stand_along(dmad(p, w, -0.040), w, d3(1., 0., 0.)), r, LAMP);
    }
    D3s line = {0};
    EACH(D2, q, bright) PUSH(mem, line, dmad(surf_at(s, q), surf_way(s, q), -0.022));
    shell_swept(craft_on(b, bone, LAMP), line, drawn_boxed(mem, -0.006, -0.006, 0.006, 0.006, 0.003), d3(0., 0., 1.), false);
    shell_panel(craft_on(b, bone, GLASS), s, hole, (Outlines){0}, (Lay){.step = l.step, .gap = 0.002, .r = 0.002, .deep = 0.004, .out = 0.001,
        .back = l.back, .flip = l.flip});
}

typedef struct { const Body *body; } DoorHull;
static D3 door_hull(const void *of, D2 q) { const DoorHull *me = of; return body_hull(me->body, q); }

typedef struct { const Body *body; } DoorHouse;
static D3 door_house(const void *of, D2 q) { const DoorHouse *me = of; return body_house(me->body, q); }

typedef struct { const Body *body; const DoorHull *hull; } DoorWithin;
static D3 door_within(const DoorWithin *me, double y, double z, double o) {
    D2 q = body_side(me->body, y, z);
    return dmad(door_hull(me->hull, q), surf_way((Surf){door_hull, me->hull}, q), -o);
}

typedef struct { Mem *mem; const DoorWithin *within_; D2 y; } DoorAlong;
static D3s door_along(const DoorAlong *me, double from, double to, double z, double o) {
    D3s ring = {0};
    for (size_t i = 0; i <= 6; i++) {
        double t = (double)i / 6.;
        PUSH(me->mem, ring, door_within(me->within_, mix(me->y.c[0] - from, me->y.c[0] - to, t), z, o - 0.030 * power(fabs(2. * t - 1.0), 6)));
    }
    return ring;
}

typedef struct { D2 p; D2 q2; const DoorHull *hull; } DoorAt;
static D3 door_at(const DoorAt *me, double t, double o) {
    D2 q = d2(mix(me->p.c[0], me->q2.c[0], t), mix(me->p.c[1], me->q2.c[1], t));
    return dmad(door_hull(me->hull, q), surf_way((Surf){door_hull, me->hull}, q), o);
}

/// A door: its skin, the frame round its glass, the glass, a handle over a hollow at a height between two places.
static void door(Craft *b, const Body *body, const char *n, D2s skin, D2s frame, D2s win, D2 y, double z, Lay l, Lay lf) {
    Mem *mem = b->mem;
    DoorHull hull = {body};
    DoorHouse house = {body};
    shell_panel(craft_on(b, n, PAINT), (Surf){door_hull, &hull}, skin, (Outlines){0}, l);
    shell_panel(craft_on(b, n, TRIM), (Surf){door_house, &house}, frame, THE(Outlines, AGAIN(mem, win)), lf);
    car_glaze(b, n, (Surf){door_house, &house}, win, 0.012, 0.16);
    // Inside: a card over the metal, a rest for the arm with a cloth pad over it, the handle, a speaker.
    DoorWithin within_ = {body, &hull};
    shell_panel(craft_on(b, n, CABIN), (Surf){door_hull, &hull}, skin, (Outlines){0}, (Lay){.step = l.step, .gap = 0.022, .r = 0.004, .deep = 0.020,
        .out = 0.056, .flip = true});
    DoorAlong along = {mem, &within_, y};
    shell_swept(craft_on(b, n, CABIN), door_along(&along, 0.56, 0.08, z - 0.150, 0.092), drawn_boxed(mem, -0.032, -0.030, 0.032, 0.030, 0.012),
        d3(0., 0., 1.), false);
    shell_swept(craft_on(b, n, SEAT), door_along(&along, 0.54, 0.10, z - 0.060, 0.064), drawn_boxed(mem, -0.012, -0.036, 0.012, 0.036, 0.010),
        d3(0., 0., 1.), false);
    shell_swept(craft_on(b, n, METAL), door_along(&along, 0.44, 0.33, z - 0.012, 0.080), drawn_boxed(mem, -0.005, -0.009, 0.005, 0.009, 0.003),
        d3(0., 0., 1.), false);
    D2 q = body_side(body, y.c[0] - 0.46, z - 0.36);
    Edged l2 = (Edged){door_within(&within_, y.c[0] - 0.46, z - 0.36, 0.058), dmul(surf_way((Surf){door_hull, &hull}, q), -1.)};
    D3 o = l2.at, w = l2.out;
    Stand f = stand_along(o, w, d3(0., 1., 0.));
    shell_turned(craft_on(b, n, TRIM), f, THE(D2s, {{0.082, 0.}}, {{0.080, 0.007}}, {{0.072, 0.008}}, {{0.066, 0.003}}, {{0.030, 0.002}},
        {{0., 0.004}}), 20);
    D2 p = body_side(body, y.c[0] - 0.075, z), q2 = body_side(body, y.c[1], z + 0.003);
    DoorAt at = {p, q2, &hull};
    shell_panel(craft_on(b, n, TRIM), (Surf){door_hull, &hull}, drawn_boxed(mem, p.c[0] - 0.012, p.c[1] - 0.017, q2.c[0] + 0.012, q2.c[1] + 0.013,
        0.012), (Outlines){0}, (Lay){.step = l.step, .r = 0.001, .deep = 0.001, .out = 0.0012, .flip = l.flip});
    shell_swept(craft_on(b, n, PAINT), THE(D3s, door_at(&at, 0., 0.002), door_at(&at, 0.04, 0.022), door_at(&at, 0.14, 0.030),
        door_at(&at, 0.5, 0.034), door_at(&at, 0.86, 0.030), door_at(&at, 0.96, 0.022), door_at(&at, 1., 0.002)),
        drawn_boxed(mem, -0.0085, -0.012, 0.0085, 0.012, 0.006), d3(0., 0., 1.), false);
}

typedef struct { size_t n; D2s w; double low; } PillarsEnds;
static size_t pillars_ends(const PillarsEnds *me, double k) {
    bool any = false;
    size_t best = 0;
    for (size_t i = 0; i < me->n; i++) {
        if (AT(me->w, i).c[1] < me->low + 0.03) { if (!any || before(AT(me->w, i).c[0] * k, AT(me->w, best).c[0] * k)) { best = i; any = true; } }
    }
    return best;
}

typedef struct { Mem *mem; size_t a; D2s w; size_t z; size_t n; } PillarsWalk;
static D2s pillars_walk(const PillarsWalk *me, size_t d) {
    size_t i = me->a;
    D2s r = KEPT(me->mem, D2s, AT(me->w, me->a));
    while (i != me->z) { i = (i + d) % me->n; PUSH(me->mem, r, AT(me->w, i)); }
    return r;
}

static double pillars_high(D2s r) { double x = -DBL_MAX; EACH(D2, q, r) x = most(x, q.c[1]); return x; }

static D2s pillars_cut(const void *of, Mem *mem, double t) {
    (void)of;
    double w = mix(0.085, 0.050, t);
    return drawn_round(mem, THE(D3s, {{-w, -0.028, 0.012}}, {{w, -0.028, 0.012}}, {{w, 0.022, 0.012}}, {{-w, 0.022, 0.012}}), 2);
}

/// What stands round the side glass: over each door it is open down to the skin, so nothing of it stays across one that opens.
static void pillars(Craft *b, Surf s, D2s cage, Outlines open, Lay l) {
    Mem *mem = b->mem;
    double foot = AT(cage, 0).c[1];
    D2 end = AT(cage, 1);
    D2s o = KEPT(mem, D2s, AT(cage, 0));
    EACH(D2s, w, open) {
        size_t n = w.n;
        double low = DBL_MAX;
        EACH(D2, q, w) low = least(low, q.c[1]);
        PillarsEnds ends = {n, w, low};
        size_t a = pillars_ends(&ends, 1.), z = pillars_ends(&ends, -1.);
        PillarsWalk walk = {mem, a, w, z, n};
        D2s r = pillars_walk(&walk, 1), t = pillars_walk(&walk, n - 1), over = pillars_high(r) > pillars_high(t) ? r : t;
        PUSH(mem, o, d2(AT(over, 0).c[0], foot));
        APPEND(mem, o, over);
        PUSH(mem, o, d2(LAST(over).c[0], foot));
    }
    PUSH(mem, o, end);
    APPEND(mem, o, PART(cage, 2, cage.n));
    o = car_dedup(mem, o);
    // Where two doors meet there is nothing between them: the way down their seam and up again is no part of the outline.
    for (size_t i = 1; i + 1 < o.n;) {
        D2 p = AT(o, i - 1), q = AT(o, i + 1);
        if (hypot(p.c[0] - q.c[0], p.c[1] - q.c[1]) > 1e-3) { i++; continue; }
        for (size_t j = i; j + 2 < o.n; j++) AT(o, j) = AT(o, j + 2);
        o.n -= 2;
        if (i > 1) i--;
    }
    shell_panel(craft_on(b, "chassis", PAINT), s, o, (Outlines){0}, l);
    shell_panel(craft_on(b, "chassis", CABIN), s, o, (Outlines){0}, (Lay){.step = l.step, .gap = 0.003, .out = 0.030, .flip = true});
    Rings rim = {0};
    EACH(D2s, o2, open) {
        D3s ring = {0};
        D2s l2 = drawn_walked(mem, o2, 0.03);
        EACH(D2, q, l2) PUSH(mem, ring, surf_at(s, q));
        PUSH(mem, rim, ring);
    }
    // The post between the doors, from the sill to the roof, behind both.
    double y = DBL_MAX;
    D3s l2 = AT(rim, 1);
    EACH(D3, p, l2) y = least(y, p.c[1]);
    bool any = false;
    D3 top = {0};
    D3s l3 = AT(rim, 1);
    EACH(D3, p2, l3) { if (p2.c[1] < y + 0.03) { if (!any || !before(p2.c[2], top.c[2])) { top = p2; any = true; } } }
    bool any2 = false;
    D3 foot2 = {0};
    D3s l4 = AT(rim, 1);
    EACH(D3, p3, l4) { if (p3.c[1] < y + 0.03) { if (!any2 || before(p3.c[2], foot2.c[2])) { foot2 = p3; any2 = true; } } }
    D3s line = drawn_curve(mem, THE(D3s, {{foot2.c[0] - 0.045, y, foot2.c[2] - 0.56}}, {{foot2.c[0] - 0.020, y, foot2.c[2] - 0.28}},
        {{foot2.c[0] - 0.040, y, foot2.c[2] + 0.02}}, {{(foot2.c[0] + top.c[0]) / 2. - 0.040, y, (foot2.c[2] + top.c[2]) / 2.}},
        {{top.c[0] - 0.060, y, top.c[2] - 0.02}}), 4);
    shell_swept_by(craft_on(b, "chassis", CABIN), line, (Outline){pillars_cut, NULL}, d3(1., 0., 0.), false);
}

typedef struct { D2 u; double belt; } WipedTrace;
static D2 wiped_trace(const void *of, double t) {
    const WipedTrace *me = of;
    return d2(mix(me->u.c[0] + 0.004, me->u.c[1] - 0.004, t), me->belt - 0.001);
}

static void rubber(Craft *b, const Body *body, const char *n, Trace along);

/// The rubber that wipes the glass, along the top edge of the skin from one place to another.
static void wiped(Craft *b, const Body *body, const char *n, D2 u, double belt) {
    WipedTrace of_ = {u, belt};
    rubber(b, body, n, (Trace){wiped_trace, &of_});
}
static void rubber(Craft *b, const Body *body, const char *n, Trace along) {
    Mem *mem = b->mem;
    size_t m = craft_sides(b, 10, 1);
    D3s line = {0};
    for (size_t i = 0; i <= m; i++) PUSH(mem, line, dadd(body_hull(body, along.f(along.of, (double)i / (double)m)), d3(0., 0., 0.001)));
    shell_swept(craft_on(b, n, TRIM), line, THE(D2s, {{-0.001, -0.006}}, {{0.036, -0.004}}, {{0.036, 0.006}}, {{0.010, 0.010}}, {{-0.001, 0.004}}),
        d3(0., 0., 1.), false);
}

/// A dark hollow over a wheel, to the left.
static void liner(Craft *b, double y, double z, double r, D2 x) {
    Mem *mem = b->mem;
    Shell *s = craft_on(b, "chassis", TRIM);
    D2s l = drawn_arc(mem, y, z, r, -12., 192., 18);
    D3s ring = {0};
    EACH(D2, q, l) PUSH(mem, ring, d3(x.c[0], q.c[0], q.c[1]));
    D3s ring2 = {0};
    EACH(D2, q2, l) PUSH(mem, ring2, d3(x.c[1], q2.c[0], q2.c[1]));
    shell_loft(s, THE(Rings, ring, ring2), false, false, false);
    shell_slab(s, (Stand){d3(x.c[0] - 0.01, 0., 0.), d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)}, l, 0., 0.012, 0.);
}

/// Where a door's skin, its line drawn from the side, meets a height of the skin.
typedef struct { const Body *body; double step; } SkinLine;
static D2s edge_along(Mem *mem, const SkinLine *k, D2s l) {
    D2s o = {0};
    for (size_t i = 0; i < l.n - 1; i++) {
        double d = hypot(AT(l, i + 1).c[0] - AT(l, i).c[0], AT(l, i + 1).c[1] - AT(l, i).c[1]);
        size_t n = place(most(ceil(d / k->step), 1.));
        for (size_t k2 = 0; k2 < n + (size_t)(i + 2 == l.n); k2++) {
            double t = (double)k2 / (double)n;
            D2 q = d2(mix(AT(l, i).c[0], AT(l, i + 1).c[0], t), mix(AT(l, i).c[1], AT(l, i + 1).c[1], t));
            PUSH(mem, o, body_side(k->body, q.c[0], q.c[1]));
        }
    }
    return o;
}

typedef struct { Body body; } HatchbackHull;
static D3 hatchback_hull(const void *of, D2 q) { const HatchbackHull *me = of; return body_hull(&me->body, q); }

typedef struct { Body body; } HatchbackHouse;
static D3 hatchback_house(const void *of, D2 q) { const HatchbackHouse *me = of; return body_house(&me->body, q); }

typedef struct { Mem *mem; double belt; } HatchbackUp;
static D2s hatchback_up(const HatchbackUp *me, D2s l) { D2 q = LAST(l); PUSH(me->mem, l, d2(q.c[0], me->belt)); return l; }

typedef struct { Mem *mem; } HatchbackBack;
static D2s hatchback_back(const HatchbackBack *me, D2s l) { D2s o = {0}; for (size_t j = l.n; j--;) PUSH(me->mem, o, AT(l, j)); return o; }

typedef struct { Mem *mem; } HatchbackFlip;
static D2s hatchback_flip(const HatchbackFlip *me, D2s l) {
    D2s o = {0};
    for (size_t j = l.n; j--;) { D2 q = AT(l, j); PUSH(me->mem, o, d2(-q.c[0], q.c[1])); }
    return o;
}

typedef struct { Mem *mem; double whole_; } HatchbackRoundBack;
static D2s hatchback_round_back(const HatchbackRoundBack *me, D2s l) {
    D2s o = {0};
    for (size_t j = l.n; j--;) { D2 q = AT(l, j); PUSH(me->mem, o, d2(2. * me->whole_ - q.c[0], q.c[1])); }
    return o;
}

typedef struct { Mem *mem; Body body; } HatchbackCut;
static D2s hatchback_cut(const HatchbackCut *me, D2s a, double from, double to) {
    D2s o = {0};
    EACH(D2, q, a) { if (q.c[0] > from && q.c[0] < to) PUSH(me->mem, o, body_side(&me->body, q.c[0], q.c[1])); }
    return o;
}

typedef struct { Body body; } HatchbackSkin;
static D3 hatchback_skin(const void *of, D2 q) { const HatchbackSkin *me = of; return body_lid(&me->body, q); }

typedef struct { Body body; } HatchbackRow;
static double hatchback_row(const HatchbackRow *me, double z) { return body_nose(&me->body, 0.2, z).c[1]; }

typedef struct { Body body; } HatchbackG;
static D2 hatchback_g(const HatchbackG *me, double y, double z) { return body_pane(&me->body, y, z); }

typedef struct { const HatchbackG *g; double g0; } HatchbackPost;
static D2 hatchback_post(const HatchbackPost *me, double y) { return d2(hatchback_g(me->g, y, 0.97).c[0], me->g0); }

typedef struct { Mem *mem; D2s tl; D2 mid; } HatchbackPart;
static D2s hatchback_part(const HatchbackPart *me, double k) {
    D2s o = {0};
    EACH(D2, q, me->tl) PUSH(me->mem, o, d2(mix(me->mid.c[0], q.c[0], k), mix(me->mid.c[1], q.c[1], k)));
    return o;
}

static double hatchback_top(D2s l) { return LAST(l).c[0]; }

typedef struct { D2s wing; } HatchbackTrace;
static D2 hatchback_trace(const void *of, double t) {
    const HatchbackTrace *me = of;
    D2 a = AT(me->wing, 0), z = LAST(me->wing);
    return d2(mix(a.c[0], z.c[0], 0.04 + 0.95 * t), mix(a.c[1], z.c[1], 0.04 + 0.95 * t));
}

typedef struct { Body body; } HatchbackSkin2;
static D3 hatchback_skin2(const void *of, D2 q) { const HatchbackSkin2 *me = of; return body_top(&me->body, q); }

typedef struct { Body body; } HatchbackSkin3;
static D3 hatchback_skin3(const void *of, D2 q) { const HatchbackSkin3 *me = of; return body_top(&me->body, q); }

static D2s hatchback_cut2(const void *of, Mem *mem, double t) {
    (void)of;
    double k = 0.55 + 0.45 * (1. - power(2. * t - 1., 8));
    return KEPT(mem, D2s, {{-0.075 * k, -0.004}}, {{0.070 * k, -0.020}}, {{0.085 * k, -0.012}}, {{0.080 * k, 0.001}}, {{-0.02 * k, 0.012}},
        {{-0.080 * k, 0.006}});
}

typedef struct { const HatchbackHouse *house; Body body; } HatchbackTrack;
static D3 hatchback_track(const void *of, double x) {
    const HatchbackTrack *me = of;
    return hatchback_house(me->house, d2(x * wrap_col(&me->body.glass, 2.60), wrap_row(&me->body.glass, 0.05)));
}

static Lay b_lay(double step, Lay l);
static void shelf(Craft *b, Track foot, double y, double z);
static D2s boxed_at(Mem *mem, D2 q, double w, double h);

void car_hatchback(Craft *b) {
    Mem *mem = b->mem;
    Plan p = hatch(mem);
    Body body = body_new(mem, &p);
    HatchbackHull hull = {body};
    HatchbackHouse house = {body};
    double yf = AT(p.wheels, 0).c[0], yr = AT(p.wheels, 1).c[0], r = p.r;
    craft_bone(b, "chassis", "root", d3(0., 0., 0.42), d3(0., 0., 1.));
    const char *c = "chassis";
    Lay panel = craft_lay(b, 0.075);
    double low = 0.225, sill = 0.305, belt = wrap_row(&body.side, 9.), whole_ = wrap_long(&body.side);
    SkinLine e = (SkinLine){.body = &body, .step = 0.10};
    HatchbackUp up = {mem, belt};
    HatchbackBack back = {mem};
    HatchbackFlip flip = {mem};
    HatchbackRoundBack round_back = {mem, whole_};
    // ---- the lines the panels share
    D2s hood = KEPT(mem, D2s, {{0.650, -1.80}}, {{0.700, -1.60}}, {{0.722, -1.35}}, {{0.735, -1.10}}, {{0.722, -0.965}});
    D2s nose = KEPT(mem, D2s, {{0., -2.015}}, {{0.30, -1.995}}, {{0.54, -1.92}}), lid_front = {0}, l = PART(hood, 0, 1);
    EACH(D2, q, nose) PUSH(mem, lid_front, body_over(&body, q.c[0], q.c[1]));
    EACH(D2, q2, l) PUSH(mem, lid_front, body_over(&body, q2.c[0], q2.c[1]));
    D2s lid_side = {0};
    EACH(D2, q3, hood) PUSH(mem, lid_side, body_over(&body, q3.c[0], q3.c[1]));
    D2s fa = arch(mem, yf, HATCH_R, r, low), ra = arch(mem, yr, HATCH_R, r, low);
    HatchbackCut cut = {mem, body};
    D2 split_f = d2(yf - 0.3225, 0.50);
    D2s behind_lamp = edge_along(mem, &e, THE(D2s, {{-1.790, 0.735}}, {{-1.775, 0.66}}, {{-1.745, 0.555}}, split_f));
    D2s df = KEPT(mem, D2s, {{-0.930, sill}}, {{-0.905, 0.45}}, {{-0.878, 0.70}}, {{-0.866, 0.87}});
    D2s dm = KEPT(mem, D2s, {{0.105, sill}}, {{0.112, 0.52}}, {{0.108, 0.80}}, {{0.104, 0.90}});
    D2s dr = KEPT(mem, D2s, {{0.880, sill}}, {{0.888, 0.42}}, {{0.925, 0.56}}, {{0.995, 0.70}}, {{1.035, 0.82}}, {{1.045, 0.925}});
    D2s fl = hatchback_up(&up, edge_along(mem, &e, df)), ml = hatchback_up(&up, edge_along(mem, &e, dm));
    D2s rl = hatchback_up(&up, edge_along(mem, &e, dr));
    D2 split_r = d2(yr + 0.3225, 0.50);
    D3 gate = d3(body_tail(&body, 0.665, 0.625).c[0], body_tail(&body, 0.70, 0.80).c[0], body_tail(&body, 0.665, 0.95).c[0]);
    D2s bump_r = {0};
    APPEND(mem, bump_r, edge_along(mem, &e, THE(D2s, split_r, {{1.76, 0.555}}, {{1.86, 0.590}})));
    APPEND(mem, bump_r, THE(D2s, {{mix(body_side(&body, 1.86, 0.59).c[0], gate.c[0], 0.5), body_side(&body, 1.93, 0.60).c[1]}},
        {{gate.c[0], body_tail(&body, 0.665, 0.612).c[1]}}));
    // ---- bonnet, on a bone at its back edge
    craft_bone(b, "bonnet", c, d3(0., -0.92, 0.90), d3(1., 0., 0.));
    D2s o = {0}, l2 = PART(nose, 1, nose.n);
    EACH(D2, q4, l2) PUSH(mem, o, q4);
    EACH(D2, q5, hood) PUSH(mem, o, q5);
    D2s half = AGAIN(mem, o);
    APPEND(mem, o, THE(D2s, {{0.50, -1.050}}, {{0.25, -1.100}}, {{0., -1.112}}, {{-0.25, -1.100}}, {{-0.50, -1.050}}));
    for (size_t j = half.n; j--;) { D2 q6 = AT(half, j); PUSH(mem, o, d2(-q6.c[0], q6.c[1])); }
    PUSH(mem, o, AT(nose, 0));
    HatchbackSkin of_ = {body};
    shell_panel(craft_on(b, "bonnet", PAINT), (Surf){hatchback_skin, &of_}, o, (Outlines){0}, (Lay){.step = panel.step, .gap = panel.gap, .r = panel.r,
        .deep = 0.022, .out = panel.out, .back = true, .flip = panel.flip});
    // ---- front bumper
    D2s lamp = drawn_round(mem, THE(D3s, {{body_nose(&body, 0.40, 0.585).c[0], body_nose(&body, 0.40, 0.585).c[1], 0.012}},
        {{body_nose(&body, 0.60, 0.560).c[0], body_nose(&body, 0.60, 0.560).c[1], 0.02}}, {{body_side(&body, -1.835, 0.640).c[0], body_side(&body,
        -1.835, 0.640).c[1], 0.02}}, {{body_side(&body, -1.83, 0.690).c[0], body_side(&body, -1.83, 0.690).c[1], 0.015}},
        {{body_nose(&body, 0.62, 0.690).c[0], body_nose(&body, 0.62, 0.680).c[1], 0.03}}, {{body_nose(&body, 0.40, 0.640).c[0], body_nose(&body,
        0.40, 0.640).c[1], 0.012}}), 3);
    HatchbackRow row = {body};
    D2s mouth = drawn_round(mem, THE(D3s, {{-0.52, hatchback_row(&row, 0.262), 0.03}}, {{0.52, hatchback_row(&row, 0.262), 0.03}},
        {{0.44, hatchback_row(&row, 0.418), 0.03}}, {{-0.44, hatchback_row(&row, 0.418), 0.03}}), 3);
    D2s slot = drawn_round(mem, THE(D3s, {{-0.375, hatchback_row(&row, 0.592), 0.008}}, {{0.375, hatchback_row(&row, 0.592), 0.008}},
        {{0.375, hatchback_row(&row, 0.636), 0.008}}, {{-0.375, hatchback_row(&row, 0.636), 0.008}}), 2);
    D2s fog = drawn_round(mem, THE(D3s, {{0.66, hatchback_row(&row, 0.285), 0.02}}, {{0.86, hatchback_row(&row, 0.300), 0.02}},
        {{0.90, hatchback_row(&row, 0.455), 0.02}}, {{0.72, hatchback_row(&row, 0.420), 0.02}}), 3);
    double bottom = wrap_row(&body.side, 0.6);
    o = KEPT(mem, D2s, {{0., bottom}});
    D2 foot = body_side(&body, AT(fa, 0).c[0], low + 0.01);
    APPEND(mem, o, THE(D2s, {{foot.c[0] * 0.5, bottom}}, {{foot.c[0], bottom}}));
    APPEND(mem, o, hatchback_cut(&cut, fa, -9., split_f.c[0]));
    APPEND(mem, o, hatchback_back(&back, behind_lamp));
    APPEND(mem, o, hatchback_back(&back, lid_front));
    D2s o2 = {0};
    APPEND(mem, o2, PART(o, 1, o.n));
    APPEND(mem, o2, hatchback_flip(&flip, PART(o, 1, o.n - 1)));
    o = car_dedup(mem, o2);
    shell_panel(craft_on(b, c, PAINT), (Surf){hatchback_hull, &hull}, o, THE(Outlines, AGAIN(mem, mouth), AGAIN(mem, slot), AGAIN(mem, lamp),
        hatchback_flip(&flip, lamp), AGAIN(mem, fog), hatchback_flip(&flip, fog)), panel);
    Lay well = (Lay){.step = panel.step, .out = -0.055, .back = panel.back, .flip = panel.flip};
    FOR(D2s, h, mouth, slot) shell_panel(craft_on(b, c, TRIM), (Surf){hatchback_hull, &hull}, h, (Outlines){0}, well);
    car_bars(b, c, (Surf){hatchback_hull, &hull}, d2(-0.47, 0.47), THE(Reals, hatchback_row(&row, 0.300), hatchback_row(&row, 0.340),
        hatchback_row(&row, 0.380)), 0.020, 0.012, TRIM);
    car_bars(b, c, (Surf){hatchback_hull, &hull}, d2(-0.37, 0.37), THE(Reals, hatchback_row(&row, 0.603), hatchback_row(&row, 0.625)), 0.014, 0.0075,
        METAL);
    D2s bright = {0};
    FOR(D2, q6, {{0.415, 0.632}}, {{0.50, 0.652}}, {{0.60, 0.668}}) PUSH(mem, bright, body_nose(&body, q6.c[0], q6.c[1]));
    FOR(D2, q7, body_side(&body, -1.90, 0.678), body_side(&body, -1.845, 0.672)) PUSH(mem, bright, q7);
    Craft *half2 = craft_half(b);
    headlamp(half2, c, (Surf){hatchback_hull, &hull}, lamp, THE(Lamps, {body_nose(&body, 0.505, 0.606), 0.030},
        {body_nose(&body, 0.60, 0.613), 0.033}), bright);
    shell_panel(craft_on(half2, c, TRIM), (Surf){hatchback_hull, &hull}, fog, (Outlines){0}, well);
    D2 q8 = d2(0.80, hatchback_row(&row, 0.375));
    gear_bowl(half2, c, stand_along(dmad(hatchback_hull(&hull, q8), surf_way((Surf){hatchback_hull, &hull}, q8), -0.030), d3(0.2, -1., 0.),
        d3(1., 0., 0.)), 0.034, LAMP);
    car_bars(half2, c, (Surf){hatchback_hull, &hull}, d2(0.705, 0.865), THE(Reals, hatchback_row(&row, 0.312)), 0.02, 0.010, TRIM);
    craft_pair(b, half2);
    // A lip of black under it.
    shell_panel(craft_on(b, c, TRIM), (Surf){hatchback_hull, &hull}, drawn_boxed(mem, -foot.c[0] + 0.01, 0.004, foot.c[0] - 0.01, bottom, 0.004),
        (Outlines){0}, panel);
    // ---- wings, doors, quarters, sills
    D2s wing = hatchback_back(&back, lid_side);
    APPEND(mem, wing, behind_lamp);
    APPEND(mem, wing, hatchback_cut(&cut, fa, split_f.c[0], 9.));
    PUSH(mem, wing, body_side(&body, -0.945, low));
    APPEND(mem, wing, fl);
    wing = car_dedup(mem, wing);
    double step = wrap_row(&body.side, 0.6);
    D2s sill2 = {0};
    APPEND(mem, sill2, THE(D2s, {{body_side(&body, -0.945, low).c[0], step}}, {{body_side(&body, AT(ra, 0).c[0], low).c[0], step}}));
    APPEND(mem, sill2, edge_along(mem, &e, THE(D2s, {{AT(ra, 0).c[0] + 0.004, low + 0.03}}, {{AT(ra, 0).c[0] + 0.003, sill}})));
    APPEND(mem, sill2, hatchback_back(&back, edge_along(mem, &e, THE(D2s, {{-0.935, sill}}, {{0., sill}}, {{0.90, sill}}))));
    D2s sill3 = car_dedup(mem, sill2), front_door = {0};
    APPEND(mem, front_door, fl);
    APPEND(mem, front_door, hatchback_back(&back, ml));
    D2s l3 = hatchback_back(&back, edge_along(mem, &e, THE(D2s, AT(df, 0), {{-0.4, sill}}, AT(dm, 0))));
    APPEND(mem, front_door, PART(l3, 1, l3.n));
    D2s front_door2 = car_dedup(mem, front_door), rear_door = {0};
    APPEND(mem, rear_door, ml);
    APPEND(mem, rear_door, hatchback_back(&back, rl));
    D2s l4 = hatchback_back(&back, edge_along(mem, &e, THE(D2s, AT(dm, 0), {{0.5, sill}}, AT(dr, 0))));
    APPEND(mem, rear_door, PART(l4, 1, l4.n));
    D2s rear_door2 = car_dedup(mem, rear_door), quarter = {0};
    APPEND(mem, quarter, rl);
    APPEND(mem, quarter, THE(D2s, {{gate.c[2], belt}}, {{gate.c[1], wrap_row(&body.side, 6.)}}, {{gate.c[0], LAST(bump_r).c[1]}}));
    APPEND(mem, quarter, hatchback_back(&back, bump_r));
    APPEND(mem, quarter, hatchback_back(&back, hatchback_cut(&cut, ra, -9., split_r.c[0])));
    APPEND(mem, quarter, THE(D2s, body_side(&body, 0.955, sill)));
    D2s quarter2 = car_dedup(mem, quarter);
    D2s tl = drawn_round(mem, THE(D3s, {{gate.c[1] - 0.012, wrap_row(&body.side, 5.35), 0.01}},
        {{gate.c[1] - 0.012, wrap_row(&body.side, 7.1), 0.012}}, {{body_side(&body, 1.83, 0.905).c[0], body_side(&body, 1.83, 0.905).c[1], 0.03}},
        {{body_side(&body, 1.80, 0.84).c[0], body_side(&body, 1.80, 0.84).c[1], 0.03}}), 3);
    D2 cap = body_side(&body, 1.62, 0.79);
    Lay doors = (Lay){.step = panel.step, .gap = panel.gap, .r = panel.r, .deep = 0.030, .out = panel.out, .back = true, .flip = panel.flip};
    // Frames round the glass, each a part of its door.
    HatchbackG g = {body};
    double g0 = wrap_row(&body.glass, 0.02);
    HatchbackPost post = {&g, g0};
    D2s ff = car_dedup(mem, THE(D2s, hatchback_post(&post, -0.735), hatchback_g(&g, -0.60, 1.035), hatchback_g(&g, -0.38, 1.185),
        hatchback_g(&g, -0.16, 1.312), hatchback_g(&g, -0.02, 1.352), hatchback_g(&g, 0.106, 1.363), hatchback_g(&g, 0.112, 1.15),
        hatchback_post(&post, 0.112)));
    ff = eased(mem, (Surf){hatchback_house, &house}, ff);
    D2s rf = car_dedup(mem, THE(D2s, hatchback_post(&post, 0.112), hatchback_g(&g, 0.112, 1.15), hatchback_g(&g, 0.106, 1.363),
        hatchback_g(&g, 0.45, 1.368), hatchback_g(&g, 0.78, 1.352), hatchback_g(&g, 1.00, 1.300), hatchback_g(&g, 1.17, 1.185),
        hatchback_g(&g, 1.21, 1.09), hatchback_post(&post, 1.045)));
    rf = eased(mem, (Surf){hatchback_house, &house}, rf);
    Lay l5 = craft_lay(b, 0.10);
    Lay lay_f = (Lay){.step = l5.step, .gap = l5.gap, .r = l5.r, .deep = 0.022, .out = l5.out, .back = true, .flip = l5.flip};
    D2s wf = car_drawn_in(mem, (Surf){hatchback_house, &house}, ff, 0.034);
    D2s wr = car_drawn_in(mem, (Surf){hatchback_house, &house}, rf, 0.034), cage = {0};
    APPEND(mem, cage, THE(D2s, {{wrap_col(&body.glass, 2.62), g0}}, {{wrap_col(&body.glass, 9.42), g0}}));
    D2s o3 = {0};
    for (size_t i = 0; i <= 10; i++) PUSH(mem, o3, d2(wrap_col(&body.glass, mix(9.42, 2.50, (double)i / 10.)), wrap_row(&body.glass, 4.35)));
    APPEND(mem, cage, o3);
    D2s cage2 = car_dedup(mem, cage);
    Craft *half3 = craft_half(b);
    shell_panel(craft_on(half3, c, PAINT), (Surf){hatchback_hull, &hull}, wing, (Outlines){0}, panel);
    shell_panel(craft_on(half3, c, AMBER), (Surf){hatchback_hull, &hull}, boxed_at(mem, body_side(&body, -0.990, 0.715), 0.045, 0.008), (Outlines){0},
        (Lay){.step = panel.step, .r = panel.r, .deep = 0.006, .out = 0.0045, .back = panel.back, .flip = panel.flip});
    shell_panel(craft_on(half3, c, TRIM), (Surf){hatchback_hull, &hull}, sill3, (Outlines){0}, panel);
    shell_panel(craft_on(half3, c, PAINT), (Surf){hatchback_hull, &hull}, quarter2, THE(Outlines, AGAIN(mem, tl), drawn_disc(mem, cap.c[0], cap.c[1],
        0.075, 20)), panel);
    shell_panel(craft_on(half3, c, PAINT), (Surf){hatchback_hull, &hull}, drawn_disc(mem, cap.c[0], cap.c[1], 0.075, 20), (Outlines){0},
        (Lay){.step = 0.03 * 1., .gap = panel.gap, .r = panel.r, .deep = panel.deep, .out = panel.out, .back = panel.back, .flip = panel.flip});
    // A dark lens, a ring of light in it and a small lamp within that.
    shell_panel(craft_on(half3, c, TRIM), (Surf){hatchback_hull, &hull}, tl, (Outlines){0}, (Lay){.step = panel.step, .gap = 0.001, .r = panel.r,
        .deep = 0.03, .out = -0.004, .back = panel.back, .flip = panel.flip});
    D2 mid = d2(0., 0.);
    EACH(D2, q9, tl) mid = d2(mid.c[0] + q9.c[0] / (double)tl.n, mid.c[1] + q9.c[1] / (double)tl.n);
    HatchbackPart part = {mem, tl, mid};
    Lay lit = (Lay){.step = craft_step(half3, 0.02), .r = 0.002, .deep = 0.004, .out = 0.001, .back = panel.back, .flip = panel.flip};
    FOR(Tup2, k, {RED, 0.92, 0.70}, {RED, 0.64, 0.36}) {
        Stuff m = k.a;
        double k2 = k.b, hole = k.c;
        shell_panel(craft_on(half3, c, m), (Surf){hatchback_hull, &hull}, hatchback_part(&part, k2), THE(Outlines, hatchback_part(&part, hole)), lit);
    }
    shell_panel(craft_on(half3, c, AMBER), (Surf){hatchback_hull, &hull}, hatchback_part(&part, 0.30), (Outlines){0}, lit);
    // The rubber that the tailgate shuts on.
    D3s shut = {0};
    for (size_t i2 = 0; i2 <= 10; i2++) {
        D2 q10 = d2(wrap_col(&body.glass, mix(9.44, 9.46, (double)i2 / 10.)), mix(g0, wrap_row(&body.glass, 4.3), (double)i2 / 10.));
        PUSH(mem, shut, (dmad(hatchback_house(&house, q10), surf_way((Surf){hatchback_house, &house}, q10), -0.012)));
    }
    shell_swept(craft_on(half3, c, RUBBER), shut, THE(D2s, {{-0.03, -0.006}}, {{0.03, -0.006}}, {{0.03, 0.006}}, {{-0.03, 0.006}}), d3(1., 0., 0.),
        false);
    pillars(half3, (Surf){hatchback_house, &house}, cage2, THE(Outlines, ff, rf), b_lay(0.09, panel));
    craft_bone(half3, "door_front_l", c, d3(0.86, -0.89, 0.60), d3(0., 0., 1.));
    craft_bone(half3, "door_rear_l", c, d3(0.86, 0.13, 0.60), d3(0., 0., 1.));
    FOR(Tup3, k2, {"door_front_l", front_door2, ff, wf, d2(-0.02, 0.040)}, {"door_rear_l", rear_door2, rf, wr, d2(0.84, 0.905)}) {
        const char *n = k2.a;
        D2s skin = k2.b, frame = k2.c, win = k2.d;
        D2 y = k2.e;
        door(half3, &body, n, skin, frame, win, y, 0.810, doors, lay_f);
    }
    wiped(half3, &body, "door_front_l", d2(hatchback_top(fl), hatchback_top(ml)), belt);
    wiped(half3, &body, "door_rear_l", d2(hatchback_top(ml), hatchback_top(rl)), belt);
    wiped(half3, &body, c, d2(hatchback_top(rl), gate.c[2]), belt);
    HatchbackTrace of2 = {wing};
    rubber(half3, &body, c, (Trace){hatchback_trace, &of2});
    gear_mirror(half3, "door_front_l", hatchback_house(&house, hatchback_g(&g, -0.60, 0.985)), 1.05, PAINT);
    craft_pair(b, half3);
    // ---- roof, windscreen
    D2s rim = {0};
    for (size_t i3 = 0; i3 <= 36; i3++) {
        D3 p2 = hatchback_house(&house, d2(wrap_col(&body.glass, (double)i3 / 3.), wrap_row(&body.glass, 4.35)));
        PUSH(mem, rim, d2(p2.c[0], p2.c[1]));
    }
    D2s roof = {0};
    EACH(D2, q10, rim) PUSH(mem, roof, q10);
    for (size_t j2 = rim.n; j2--;) { D2 q11 = AT(rim, j2); if (q11.c[0] > 0.01) PUSH(mem, roof, d2(-q11.c[0], q11.c[1])); }
    D2s roof2 = car_dedup(mem, roof);
    Lay l6 = craft_lay(b, 0.13);
    Lay l7 = (Lay){.step = l6.step, .gap = l6.gap, .r = l6.r, .deep = 0.03, .out = l6.out, .back = true, .flip = l6.flip};
    HatchbackSkin2 of3 = {body};
    shell_panel(craft_on(b, c, PAINT), (Surf){hatchback_skin2, &of3}, roof2, (Outlines){0}, l7);
    HatchbackSkin3 of4 = {body};
    shell_panel(craft_on(b, c, CABIN), (Surf){hatchback_skin3, &of4}, roof2, (Outlines){0}, (Lay){.step = l7.step, .gap = 0.02, .out = 0.034,
        .flip = true});
    double sa = wrap_col(&body.glass, 2.60), st = wrap_col(&body.glass, 2.48);
    double b0 = wrap_row(&body.glass, 0.05), b1 = wrap_row(&body.glass, 4.33);
    D2s screen = drawn_round(mem, THE(D3s, {{-sa, b0, 0.03}}, {{sa, b0, 0.03}}, {{st, b1, 0.05}}, {{-st, b1, 0.05}}), 4);
    car_glaze(b, c, (Surf){hatchback_house, &house}, screen, 0.030, 0.15);
    // ---- tailgate, on a bone at the roof's back edge
    craft_bone(b, "tailgate", c, d3(0., 1.60, 1.36), d3(1., 0., 0.));
    double hw = wrap_long(&body.glass);
    D2s up_g = drawn_round(mem, THE(D3s, {{wrap_col(&body.glass, 9.45), g0, 0.01}}, {{2. * hw - wrap_col(&body.glass, 9.45), g0, 0.01}},
        {{2. * hw - wrap_col(&body.glass, 9.45), b1, 0.02}}, {{wrap_col(&body.glass, 9.45), b1, 0.02}}), 2);
    D2s win = car_drawn_in(mem, (Surf){hatchback_house, &house}, up_g, 0.055);
    Lay l8 = craft_lay(b, 0.10);
    l7 = (Lay){.step = l8.step, .gap = l8.gap, .r = l8.r, .deep = 0.025, .out = l8.out, .back = true, .flip = l8.flip};
    shell_panel(craft_on(b, "tailgate", PAINT), (Surf){hatchback_house, &house}, up_g, THE(Outlines, win), l7);
    car_glaze(b, "tailgate", (Surf){hatchback_house, &house}, win, 0.014, 0.16);
    D2s t = KEPT(mem, D2s, {{gate.c[0], LAST(bump_r).c[1]}}, {{gate.c[1], wrap_row(&body.side, 6.)}}, {{gate.c[2], belt}});
    D2s lower = {0};
    APPEND(mem, lower, THE(D2s, AT(t, 0), {{whole_, AT(t, 0).c[1]}}));
    D2s o4 = {0}, l9 = hatchback_round_back(&round_back, t);
    for (size_t j3 = l9.n; j3--;) PUSH(mem, o4, AT(l9, j3));
    APPEND(mem, lower, o4);
    D2s l10 = hatchback_back(&back, t);
    APPEND(mem, lower, l10);
    D2s lower2 = car_dedup(mem, lower);
    D2 bar = d2(wrap_row(&body.side, 5.75), wrap_row(&body.side, 6.75));
    D2s strip = drawn_boxed(mem, gate.c[1] + 0.012, bar.c[0], 2. * whole_ - gate.c[1] - 0.012, bar.c[1], 0.01);
    shell_panel(craft_on(b, "tailgate", PAINT), (Surf){hatchback_hull, &hull}, lower2, THE(Outlines, strip), doors);
    shell_panel(craft_on(b, "tailgate", TRIM), (Surf){hatchback_hull, &hull}, strip, (Outlines){0},
        (Lay){.step = panel.step, .gap = 0.001, .r = panel.r, .deep = 0.02, .out = -0.004, .back = panel.back, .flip = panel.flip});
    double mid2 = (bar.c[0] + bar.c[1]) / 2.;
    shell_panel(craft_on(b, "tailgate", RED), (Surf){hatchback_hull, &hull}, drawn_boxed(mem, least(AT(strip, 0).c[0], gate.c[1] + 0.02), mid2 - 0.009,
        2. * whole_ - gate.c[1] - 0.02, mid2 + 0.009, 0.004), (Outlines){0}, (Lay){.step = panel.step, .r = 0.002, .deep = 0.004, .out = 0.001,
        .back = panel.back, .flip = panel.flip});
    // A lip over its glass.
    size_t n = craft_sides(b, 14, 2);
    D3s sp = {0};
    for (size_t i4 = 0; i4 <= n; i4++) {
        D2 q11 = d2(mix(wrap_col(&body.glass, 9.7), 2. * hw - wrap_col(&body.glass, 9.7), (double)i4 / (double)n), wrap_row(&body.glass, 4.30));
        PUSH(mem, sp, dadd(hatchback_house(&house, q11), d3(0., 0.045, 0.006)));
    }
    shell_swept_by(craft_on(b, "tailgate", PAINT), sp, (Outline){hatchback_cut2, NULL}, d3(0., 0., 1.), false);
    // ---- back bumper
    foot = body_side(&body, LAST(ra).c[0], low + 0.01);
    o = KEPT(mem, D2s, {{whole_, bottom}}, {{mix(foot.c[0], whole_, 0.5), bottom}}, {{foot.c[0], bottom}});
    TURNED_ROUND(o);
    D2s h2 = hatchback_back(&back, hatchback_cut(&cut, ra, split_r.c[0], 9.));
    APPEND(mem, h2, bump_r);
    D2s all = hatchback_back(&back, h2);
    PUSH(mem, all, d2(foot.c[0], bottom));
    APPEND(mem, all, PART(o, 1, o.n));
    D2s all2 = {0};
    APPEND(mem, all2, all);
    D2s l11 = hatchback_round_back(&round_back, all);
    APPEND(mem, all2, PART(l11, 1, l11.n));
    all = car_dedup(mem, all2);
    D2s lower_r = drawn_round(mem, THE(D3s, {{body_tail(&body, 0.62, 0.35).c[0], wrap_row(&body.side, 1.2), 0.02}},
        {{2. * whole_ - body_tail(&body, 0.62, 0.35).c[0], wrap_row(&body.side, 1.2), 0.02}},
        {{2. * whole_ - body_tail(&body, 0.52, 0.42).c[0], wrap_row(&body.side, 2.35), 0.03}},
        {{body_tail(&body, 0.52, 0.42).c[0], wrap_row(&body.side, 2.35), 0.03}}), 3);
    shell_panel(craft_on(b, c, PAINT), (Surf){hatchback_hull, &hull}, all, THE(Outlines, lower_r), panel);
    shell_panel(craft_on(b, c, TRIM), (Surf){hatchback_hull, &hull}, lower_r, (Outlines){0}, (Lay){.step = panel.step, .gap = 0.001, .r = panel.r,
        .deep = 0.01, .out = -0.012, .back = panel.back, .flip = panel.flip});
    shell_panel(craft_on(b, c, TRIM), (Surf){hatchback_hull, &hull}, drawn_boxed(mem, foot.c[0] + 0.01, 0.004, 2. * whole_ - foot.c[0] - 0.01, bottom,
        0.004), (Outlines){0}, panel);
    Craft *half4 = craft_half(b);
    D2 q11 = d2(body_tail(&body, 0.70, 0.42).c[0], wrap_row(&body.side, 2.6));
    shell_panel(craft_on(half4, c, RED), (Surf){hatchback_hull, &hull}, boxed_at(mem, q11, 0.075, 0.016), (Outlines){0},
        (Lay){.step = panel.step, .r = panel.r, .deep = 0.006, .out = 0.003, .back = panel.back, .flip = panel.flip});
    gear_mouth(half4, c, stand_along(d3(0.50, 2.115, 0.315), d3(0., 1., -0.06), d3(1., 0., 0.)), 0.036, 0.16);
    // Hollows over the wheels.
    FOR(D2, q12, {{yf, 0.872}}, {{yr, 0.878}}) { double y = q12.c[0], x = q12.c[1]; liner(half4, y, HATCH_R, r + 0.012, d2(0.50, x)); }
    craft_pair(b, half4);
    car_plate(b, "tailgate", body_hull(&body, d2(whole_, wrap_row(&body.side, 4.35))), surf_way((Surf){hatchback_hull, &hull}, d2(whole_,
        wrap_row(&body.side, 4.35))), 1.);
    car_plate(b, c, dmad(body_hull(&body, d2(0., hatchback_row(&row, 0.485))), d3(0., -1., 0.), 0.004),
        surf_way((Surf){hatchback_hull, &hull}, d2(0., hatchback_row(&row, 0.485))), 1.);
    // ---- under it, in it, and what it rolls on
    Seating k3 = (Seating){.front = -0.92, .wide = 0.70, .floor = 0.27, .dash = 0.905, .seats = KEPT(mem, Placeds, {0.36, -0.02, true}, {0.36, 0.84,
        false}), .bench = true, .back = 1.55, .drive = 0.36, .arch = yr - r - 0.02};
    car_cabin(b, &k3);
    HatchbackTrack of5 = {&house, body};
    shelf(b, (Track){hatchback_track, &of5}, -0.92, 0.905);
    car_under(b, 0.21, d2(-2.0, 2.0), 0.62);
    car_motor(b, d2(-1.93, -1.02), d2(0.34, 0.70), 0.52);
    Wheel w = (Wheel){.r = HATCH_R, .wide = 0.215, .rim = 0.225, .tread = TREAD_ROAD, .kind = RIM_ALLOY, .disc = 0.152};
    car_axles(b, w, 0.775, d2(yf, yr));
}

static Lay b_lay(double step, Lay l) {
    return (Lay){.step = step * l.step / 0.075, .gap = l.gap, .r = l.r, .deep = l.deep, .out = l.out, .back = l.back, .flip = l.flip};
}


typedef struct { D2s line; bool round; } PlateStroke;
LIST(PlateStroke, PlateStrokes);
static D2s plate_arc(Mem *mem, D2 mid, D2 r, double from, double to, size_t n) {
    D2s o = {0};
    for (size_t i = 0; i <= n; i++) { double a = radians(mix(from, to, (double)i / (double)n)); PUSH(mem, o, d2(mid.c[0] + r.c[0] * cos(a), mid.c[1] + r.c[1] * sin(a))); }
    return o;
}
/// The strokes of a letter, in a box as wide and as high as 1; `few`: its rounds with half their points, for a car of few triangles.
static PlateStrokes plate_letter(Mem *mem, char c, bool few) {
    PlateStrokes o = {0};
#define STROKE(round_, ...) PUSH(mem, o, ((PlateStroke){__VA_ARGS__, round_}))
    switch (c) {
    case 'R': {
        D2s bowl = KEPT(mem, D2s, {{0.07, 0.96}});
        APPEND(mem, bowl, plate_arc(mem, d2(0.55, 0.72), d2(0.40, 0.24), 90., -90., few ? 4 : 6));
        PUSH(mem, bowl, d2(0.07, 0.48));
        STROKE(false, bowl);
        STROKE(false, KEPT(mem, D2s, {{0.07, 0.}}, {{0.07, 1.}}));
        STROKE(false, KEPT(mem, D2s, {{0.52, 0.47}}, {{0.95, 0.}}));
        break;
    }
    case 'L': STROKE(false, KEPT(mem, D2s, {{0.10, 1.}}, {{0.10, 0.045}}, {{0.95, 0.045}})); break;
    case 'Y':
        STROKE(false, KEPT(mem, D2s, {{0.02, 1.}}, {{0.5, 0.46}}, {{0.98, 1.}}));
        STROKE(false, KEPT(mem, D2s, {{0.5, 0.48}}, {{0.5, 0.}}));
        break;
    case '2': {
        D2s all = plate_arc(mem, d2(0.5, 0.70), d2(0.43, 0.26), 160., -28., few ? 5 : 8);
        APPEND(mem, all, THE(D2s, {{0.09, 0.045}}, {{0.97, 0.045}}));
        STROKE(false, all);
        break;
    }
    case '0': { D2s all = few ? plate_arc(mem, d2(0.5, 0.5), d2(0.43, 0.46), 0., 330., 11) : plate_arc(mem, d2(0.5, 0.5), d2(0.43, 0.46), 0., 345., 23); STROKE(true, all); break; }
    case '4': STROKE(false, KEPT(mem, D2s, {{0.98, 0.26}}, {{0.06, 0.26}}, {{0.70, 0.98}}, {{0.70, 0.}})); break;
    default: break;
    }
#undef STROKE
    return o;
}
/// A number plate in its frame.
void car_plate(Craft *b, const char *bone, D3 at, D3 out, double k) {
    Mem *mem = b->mem;
    Stand f = stand_along(at, out, dcross(d3(0., 0., 1.), out));
    f = (Stand){f.o, dmul(f.x, k), dmul(f.y, k), dmul(f.z, k)};
    shell_block(craft_on(b, bone, TRIM), f, d3(-0.265, -0.062, -0.01), d3(0.265, 0.062, 0.006), 0.004);
    shell_block(craft_on(b, bone, PLATE), f, d3(-0.255, -0.052, 0.004), d3(0.255, 0.052, 0.0085), 0.001);
    // Its letters stand up a little, as pressed ones do, each drawn as a sign's are: strokes of one breadth, round where they are round.
    const double wide = 0.036, high = 0.070, pitch = 0.0585;
    Shell *s = craft_on(b, bone, TRIM);
    const size_t begins = s->t.n;
    for (size_t i = 0; i < 7; i++) {
        double x0 = ((double)i - 3.) * pitch;
        PlateStrokes strokes = plate_letter(mem, "RLY 204"[i], b->coarse > 1.2);
        EACH(PlateStroke, q, strokes) {
            D3s line = {0};
            EACH(D2, p, q.line) PUSH(mem, line, stand_of(f, d3(x0 + (p.c[0] - 0.5) * wide, (p.c[1] - 0.5) * high, 0.0085)));
            shell_swept(s, line, drawn_boxed(mem, -0.0049 * k, -0.0012 * k, 0.0049 * k, 0.0012 * k, 0.), f.z, q.round);
        }
    }
    EACH(PartAt, p, b->parts) if (&p->s == s) for (size_t i = begins; i < s->t.n; i++) PUSH(mem, p->kept, (uint32_t)i);
}

typedef struct { Mem *mem; const Seating *r; } CabinO;
static D2s cabin_o(const CabinO *me, double k) {
    return drawn_round(me->mem, THE(D3s, {{-0.02, me->r->dash - 0.05, 0.02}}, {{0.30 + 0.02 * k, me->r->dash - 0.012 + 0.02 * k, 0.05}},
        {{0.42, me->r->dash - 0.055, 0.03}}, {{0.37, me->r->dash - 0.19, 0.04}}, {{0.28, me->r->dash - 0.34, 0.05}},
        {{0.02, me->r->dash - 0.36, 0.02}}), 3);
}

static Stand cabin_to_me(Stand f, double out) { return (Stand){stand_of(f, d3(0., out, 0.)), dmul(f.x, -1.), f.z, f.y}; }

void car_cabin(Craft *b, const Seating *r) {
    Mem *mem = b->mem;
    const char *c = "chassis";
    double w = r->wide;
    // Floor, tunnel, bulkhead.
    Shell *s = craft_on(b, c, CABIN);
    // Beside the hind wheels it is as wide as they leave it.
    double arch_ = r->arch > 0. ? r->arch : r->back, out = w + 0.11, inn = r->arch > 0. ? w - 0.10 : out;
    shell_slab(s, stand_at(d3(0., 0., r->floor - 0.03)), car_dedup(mem, THE(D2s, {{-out, r->front + 0.12}}, {{out, r->front + 0.12}}, {{out, arch_}},
        {{inn, arch_}}, {{inn, r->back}}, {{-inn, r->back}}, {{-inn, arch_}}, {{-out, arch_}})), 0., 0.03, 0.005);
    shell_block(s, HERE, d3(-w - 0.09, r->front - 0.04, r->floor), d3(w + 0.09, r->front + 0.13, r->dash - 0.08), 0.02);
    shell_block(s, HERE, d3(-0.13, r->front + 0.2, r->floor), d3(0.13, r->front + 1.45, r->floor + 0.20), 0.03);
    // The dash: one long moulding, its hood over the dials, a screen, vents.
    double y = r->front;
    CabinO o = {mem, r};
    Reals xs = KEPT(mem, Reals, -w - 0.05, -w * 0.82, -r->drive - 0.21, -r->drive - 0.15, -r->drive + 0.15, -r->drive + 0.21, 0., w * 0.8, w + 0.05);
    Reals ks = KEPT(mem, Reals, 0., 0., 0., 1.6, 1.6, 0., 0., 0., 0.);
    Rings rings = {0};
    for (size_t i = 0; i < (xs.n < ks.n ? xs.n : ks.n); i++) {
        double x = AT(xs, i), k = AT(ks, i);
        D3s ring = {0};
        D2s l = cabin_o(&o, k);
        EACH(D2, q, l) PUSH(mem, ring, d3(-x, y + q.c[0], q.c[1]));
        PUSH(mem, rings, ring);
    }
    shell_loft(s, rings, true, true, true);
    shell_block(s, stand_turn(stand_at(d3(0., y + 0.40, r->dash + 0.02)), 0, -12.), d3(-0.135, -0.012, -0.075), d3(0.135, 0.008, 0.075), 0.008);
    // Towards who drives: their right is -x.
    gear_screen(b, c, cabin_to_me(stand_turn(stand_at(d3(0., y + 0.40, r->dash + 0.02)), 0, -12.), 0.0085), 0.124, 0.066);
    Stand clocks = cabin_to_me(stand_turn(stand_at(d3(r->drive, y + 0.375, r->dash - 0.035)), 0, -18.), 0.);
    shell_block(craft_on(b, c, TRIM), clocks, d3(-0.135, -0.050, -0.01), d3(0.135, 0.050, 0.010), 0.004);
    FOR(D2, q, {{-0.080, 0.12}}, {{0.080, 0.}}) {
        double x = q.c[0], says = q.c[1];
        gear_dial(b, c, stand_move(clocks, d3(x, 0., 0.010)), 0.046, says);
    }
    gear_screen(b, c, stand_move(clocks, d3(0., 0., 0.010)), 0.028, 0.040);
    FOR(double, x, -w * 0.86, -0.17, 0.17, w * 0.86) {
        Stand f = stand_turn(stand_at(d3(x, y + 0.405, r->dash - 0.11)), 0, -8.);
        shell_block(craft_on(b, c, METAL), f, d3(-0.055, 0., -0.032), d3(0.055, 0.010, 0.032), 0.003);
        for (size_t k = 0; k < 3; k++) {
            shell_block(craft_on(b, c, CABIN), f, d3(-0.049, 0.004, -0.024 + 0.0165 * (double)k), d3(0.049, 0.014, -0.012 + 0.0165 * (double)k), 0.002);
        }
    }
    // The stick, and pedals.
    shell_turned(craft_on(b, c, CABIN), stand_turn(stand_at(d3(0., y + 0.78, r->floor + 0.19)), 0, 10.),
        THE(D2s, {{0.06, 0.}}, {{0.045, 0.02}}, {{0.012, 0.04}}, {{0.010, 0.10}}, {{0.022, 0.115}}, {{0.026, 0.145}}, {{0.016, 0.168}},
        {{0., 0.172}}), 12);
    FOR(double, x2, -0.11, 0., 0.10) {
        shell_block(craft_on(b, c, STEEL), stand_turn(stand_at(d3(r->drive + x2, y + 0.24, r->floor + 0.12)), 0, 35.), d3(-0.03, -0.006, -0.045),
            d3(0.03, 0.006, 0.045), 0.003);
        shell_rod(craft_on(b, c, STEEL), d3(r->drive + x2, y + 0.232, r->floor + 0.13), d3(r->drive + x2, y + 0.09, r->floor + 0.34), 0.007, 8);
    }
    Stand f = stand_along(d3(r->drive, y + 0.53, r->dash - 0.075), d3(0., 0.90, 0.43), d3(1., 0., 0.));
    craft_bone(b, "steering", c, f.o, f.z);
    shell_turned(craft_on(b, c, CABIN), f, THE(D2s, {{0.045, -0.24}}, {{0.045, -0.05}}, {{0.036, -0.035}}), 12);
    shell_rod(craft_on(b, c, CABIN), stand_of(f, d3(-0.15, 0., -0.06)), stand_of(f, d3(0.15, 0., -0.06)), 0.009, 6);
    gear_steering(b, "steering", f, 0.182);
    for (size_t i2 = 0; i2 < r->seats.n; i2++) {
        Placed l = AT(r->seats, i2);
        double x3 = l.a, sy = l.b;
        bool bucket = l.c;
        FOR(double, side, 1., -1.) {
            double z = r->floor + (bucket ? 0.27 : 0.25);
            gear_seat(b, c, stand_at(d3(x3 * side, sy, z)), bucket ? 0.62 : 0.70, bucket);
            craft_point(b, craft_name(mem, "seat_%zu_%s", i2 * 2 + 1, side > 0. ? "l" : "r"), c, d3(x3 * side, sy + 0.05, z + 0.08), d3(0., 0., 0.));
        }
    }
    if (r->bench) {
        double y2 = r->seats.n == 0 ? 0. : LAST(r->seats).b;
        gear_cushion(craft_on(b, c, SEAT), stand_turn(stand_at(d3(0., y2 + 0.02, r->floor + 0.25)), 0, -6.), d3(0.26, 0.48, 0.14), 5., 16);
        gear_cushion(craft_on(b, c, SEAT), stand_turn(stand_at(d3(0., y2 + 0.28, r->floor + 0.58)), 0, 14.), d3(0.24, 0.12, 0.56), 5., 16);
    }
    FOR(Tup5, k, {"hand_l", 1.}, {"hand_r", -1.}) {
        const char *n = k.a;
        double s2 = k.b;
        craft_point(b, n, "steering", stand_of(f, d3(s2 * 0.182, 0., 0.)), d3(0., 0., 0.));
    }
}

/// What one sees under it: a floor with its beams, an engine's sump, a pipe to the back.
void car_under(Craft *b, double z, D2 y, double w) {
    Mem *mem = b->mem;
    Shell *s = craft_on(b, "chassis", STEEL);
    shell_block(s, HERE, d3(-w, y.c[0] + 0.10, z), d3(w, y.c[1] - 0.10, z + 0.03), 0.01);
    FOR(double, x, -0.42, 0.42) shell_block(s, HERE, d3(x - 0.035, y.c[0] + 0.15, z - 0.05), d3(x + 0.035, y.c[1] - 0.2, z + 0.02), 0.01);
    FOR(double, t, 0.36, 0.52, 0.68) {
        double y2 = mix(y.c[0], y.c[1], t);
        shell_block(s, HERE, d3(-w, y2 - 0.03, z - 0.035), d3(w, y2 + 0.03, z + 0.02), 0.01);
    }
    shell_block(s, HERE, d3(-0.24, y.c[0] + 0.45, z - 0.045), d3(0.24, y.c[0] + 0.90, z + 0.05), 0.04);
    shell_tube(s, drawn_curve(mem, THE(D3s, {{0.12, y.c[0] + 0.8, z - 0.03}}, {{0.08, -0.4, z - 0.045}}, {{0.10, 0.6, z - 0.045}},
        {{0.30, y.c[1] - 0.9, z - 0.03}}, {{0.50, y.c[1] - 0.3, z + 0.03}}), 5), 0.028, 8);
    shell_block(s, HERE, d3(0.02, 0.1, z - 0.085), d3(0.20, 0.62, z - 0.01), 0.03);
}

typedef struct { Track foot; double y; double z; } ShelfAt;
static D3 shelf_at(const void *of, D2 at) {
    const ShelfAt *me = of;
    double u = at.c[0], v = at.c[1];
    D3 p = me->foot.f(me->foot.of, 1. - 2. * u);
    return dlerp(d3(p.c[0] * 0.99, p.c[1] - 0.01, p.c[2] - 0.012), d3(p.c[0] * 0.98, me->y + 0.09, me->z - 0.046), v);
}

/// The top of the dash, on to the foot of the screen (`foot`, from side to side as -1 to 1).
static void shelf(Craft *b, Track foot, double y, double z) {
    ShelfAt at = {foot, y, z};
    size_t n = craft_sides(b, 16, 6);
    shell_grid(craft_on(b, "chassis", CABIN), (Surf){shelf_at, &at}, n, 2, true);
}

/// What is under the bonnet: an engine with its belts and pipes, a radiator, a battery, bottles. `y` from the radiator to the wall.
void car_motor(Craft *b, D2 y, D2 z, double w) {
    Mem *mem = b->mem;
    const char *c = "chassis";
    double m = (y.c[0] + y.c[1]) / 2. + 0.04, tall = z.c[1] - z.c[0], deep = (y.c[1] - y.c[0]) * 0.30;
    Shell *s = craft_on(b, c, TRIM);
    shell_block(s, HERE, d3(-w * 0.72, y.c[0], z.c[0]), d3(w * 0.72, y.c[0] + 0.06, z.c[1] - 0.03), 0.01);
    shell_block(s, HERE, d3(-w, y.c[1], z.c[0] - 0.05), d3(w, y.c[1] + 0.03, z.c[1] - 0.02), 0.01);
    FOR(double, x, -0.22, 0.22) {
        shell_hoop(s, stand_along(d3(x, y.c[0] + 0.075, z.c[0] + tall * 0.48), d3(0., 1., 0.), d3(1., 0., 0.)),
            THE(D2s, {{0.165, 0.}}, {{0.165, 0.03}}, {{0.150, 0.03}}, {{0.150, 0.}}), 24);
        for (size_t i = 0; i < 5; i++) {
            double a = TAU * (double)i / 5.;
            shell_block(s, stand_turn((Stand){d3(x, y.c[0] + 0.09, z.c[0] + tall * 0.48), d3(cos(a), 0., sin(a)), d3(-sin(a), 0., cos(a)),
                d3(0., -1., 0.)}, 0, 24.), d3(0.02, -0.03, -0.004), d3(0.15, 0.03, 0.004), 0.002);
        }
    }
    Shell *s2 = craft_on(b, c, STEEL);
    shell_block(s2, HERE, d3(-0.30, m - deep, z.c[0] - 0.10), d3(0.24, m + deep, z.c[0] + tall * 0.62), 0.03);
    shell_block(s2, HERE, d3(0.24, m - deep * 0.7, z.c[0] - 0.12), d3(0.44, m + deep * 0.8, z.c[0] + tall * 0.25), 0.04);
    FOR(double, x2, -0.22, -0.08, 0.06, 0.18) {
        shell_tube(s2, drawn_curve(mem, THE(D3s, {{x2, m - deep, z.c[0] + tall * 0.45}}, {{x2, m - deep - 0.09, z.c[0] + tall * 0.42}},
            {{x2 * 0.5, m - deep - 0.13, z.c[0] + tall * 0.10}}), 4), 0.022, 8);
    }
    Shell *s3 = craft_on(b, c, METAL);
    shell_block(s3, HERE, d3(-0.28, m - deep * 0.55, z.c[0] + tall * 0.61), d3(0.22, m + deep * 0.55, z.c[0] + tall * 0.80), 0.03);
    for (size_t i = 0; i < 4; i++) {
        double x3 = -0.20 + 0.115 * (double)i;
        shell_stud(s3, d3(x3, m, z.c[0] + tall * 0.80), d3(0., 0., 1.), 0.020, 10);
        shell_tube(s3, drawn_curve(mem, THE(D3s, {{x3, m + deep * 0.5, z.c[0] + tall * 0.55}}, {{x3, m + deep * 0.5 + 0.08, z.c[0] + tall * 0.66}},
            {{x3, m + deep + 0.08, z.c[0] + tall * 0.60}}), 4), 0.024, 8);
    }
    shell_block(s3, HERE, d3(-0.27, m + deep + 0.05, z.c[0] + tall * 0.50), d3(0.20, m + deep + 0.13, z.c[0] + tall * 0.70), 0.025);
    // Belts at its side, hoses, wires, a filter box, a battery.
    Shell *s4 = craft_on(b, c, RUBBER);
    FOR(D3, p, {{0., 0.02, 0.075}}, {{-deep * 0.6, tall * 0.36, 0.045}}, {{deep * 0.55, tall * 0.34, 0.05}}) {
        double dy = p.c[0], dz = p.c[1], r = p.c[2];
        shell_turned(s4, stand_axle(d3(-0.36, m + dy, z.c[0] + dz)), THE(D2s, {{r, 0.}}, {{r, 0.035}}, {{r * 0.4, 0.036}}), 16);
    }
    shell_tube(s4, drawn_curve(mem, THE(D3s, {{0.20, y.c[0] + 0.06, z.c[0] + tall * 0.82}}, {{0.22, y.c[0] + 0.20, z.c[0] + tall * 0.84}},
        {{0.10, m - deep, z.c[0] + tall * 0.66}}), 6), 0.022, 9);
    shell_tube(s4, drawn_curve(mem, THE(D3s, {{-0.24, y.c[0] + 0.06, z.c[0] + tall * 0.2}}, {{-0.30, y.c[0] + 0.18, z.c[0] + tall * 0.16}},
        {{-0.20, m - deep, z.c[0] + tall * 0.25}}), 6), 0.022, 9);
    for (size_t i2 = 0; i2 < 4; i2++) {
        double x3 = -0.20 + 0.115 * (double)i2;
        shell_tube(s4, drawn_curve(mem, THE(D3s, {{x3, m, z.c[0] + tall * 0.82}}, {{x3 + 0.02, m + 0.06, z.c[0] + tall * 0.88}},
            {{0.26, m + 0.05 + 0.02 * (double)i2, z.c[0] + tall * 0.74}}, {{0.34, m + 0.02, z.c[0] + tall * 0.55}}), 4), 0.006, 5);
    }
    Shell *s5 = craft_on(b, c, CABIN);
    shell_block(s5, HERE, d3(w * 0.52, m - 0.02, z.c[0] + tall * 0.2), d3(w * 0.93, m + 0.27, z.c[0] + tall * 0.78), 0.03);
    shell_tube(s5, drawn_curve(mem, THE(D3s, {{w * 0.55, m + 0.20, z.c[0] + tall * 0.62}}, {{0.22, m + deep + 0.14, z.c[0] + tall * 0.74}},
        {{0.0, m + deep + 0.10, z.c[0] + tall * 0.64}}), 6), 0.038, 10);
    shell_block(s5, HERE, d3(-w * 0.93, m + 0.06, z.c[0] + tall * 0.15), d3(-w * 0.62, m + 0.26, z.c[0] + tall * 0.66), 0.012);
    shell_block(s5, HERE, d3(-w * 0.92, m - 0.24, z.c[0] + tall * 0.2), d3(-w * 0.66, m - 0.02, z.c[0] + tall * 0.6), 0.03);
    FOR(double, x3, w * 0.70, w * 0.86) shell_stud(craft_on(b, c, METAL), d3(-x3, m + 0.10, z.c[0] + tall * 0.66), d3(0., 0., 1.), 0.013, 10);
    shell_turned(craft_on(b, c, RED), stand_at(d3(-w * 0.79, m - 0.13, z.c[0] + tall * 0.60)),
        THE(D2s, {{0.03, 0.}}, {{0.03, 0.02}}, {{0.02, 0.026}}, {{0., 0.026}}), 12);
    shell_turned(craft_on(b, c, AMBER), stand_at(d3(-0.12, m, z.c[0] + tall * 0.80)), THE(D2s, {{0.028, 0.}}, {{0.028, 0.02}}, {{0.018, 0.026}}, {{0.,
        0.026}}), 12);
}

static D2s axles_cut(const void *of, Mem *mem, double t) {
    (void)of;
    return drawn_boxed(mem, -0.022 + 0.004 * t, -0.012, 0.022 - 0.004 * t, 0.012, 0.004);
}

/// Four wheels with what they hang on: a hub that steers in front, an arm, a spring.
void car_axles(Craft *b, Wheel w, double x, D2 y) {
    Mem *mem = b->mem;
    double z = w.r;
    Craft *half = craft_half(b);
    FOR(Tup5, k, {"front_l", y.c[0]}, {"rear_l", y.c[1]}) {
        const char *n = k.a;
        double y2 = k.b;
        const char *hub = craft_name(mem, "hub_%s", n);
        craft_bone(half, hub, "chassis", d3(x, y2, z), d3(0., 0., 1.));
        craft_bone(half, craft_name(mem, "wheel_%s", n), hub, d3(x, y2, z), d3(1., 0., 0.));
        gear_wheel(half, n, d3(x, y2, z), w, false);
        const char *arm = craft_name(mem, "arm_%s", n);
        D3 root = d3(x - 0.44, y2, z - 0.07);
        craft_bone(half, arm, "chassis", root, d3(0., 1., 0.));
        Shell *s = craft_on(half, arm, STEEL);
        FOR(double, d, -0.15, 0.15) {
            shell_swept_by(s, THE(D3s, {{root.c[0], y2 + d, root.c[2]}}, {{x - 0.22, y2 + d * 0.55, z - 0.085}}, {{x - 0.085, y2, z - 0.09}}),
                (Outline){axles_cut, NULL}, d3(0., 0., 1.), false);
            shell_rod(s, d3(root.c[0], y2 + d - 0.03, root.c[2]), d3(root.c[0], y2 + d + 0.03, root.c[2]), 0.020, 10);
        }
        Shell spring = (Shell){.mem = mem};
        // In front it stands clear of a wheel that turns, at the back between the wheel and its box.
        bool steers = y2 < 0.;
        gear_strut(craft_on(half, "chassis", STEEL), &spring, d3(x - 0.165, y2, z - 0.02), d3(x - (steers ? 0.27 : 0.175), y2 + 0.03, z + 0.36),
            steers ? 0.050 : 0.037, 0.0065, 5.);
        shell_add(craft_on(half, "chassis", SECOND), &spring);
    }
    craft_pair(b, half);
}

static D2s boxed_at(Mem *mem, D2 q, double w, double h) { return drawn_boxed(mem, q.c[0] - w, q.c[1] - h, q.c[0] + w, q.c[1] + h, h * 0.7); }

/// Neighbours that are one place made one.
D2s car_dedup(Mem *mem, D2s o) {
    D2s out = (D2s){0};
    EACH(D2, q, o) { if (out.n == 0 || hypot(LAST(out).c[0] - q.c[0], LAST(out).c[1] - q.c[1]) > 2e-3) PUSH(mem, out, q); }
    while (out.n > 3 && hypot(AT(out, 0).c[0] - LAST(out).c[0], AT(out, 0).c[1] - LAST(out).c[1]) < 2e-3) out.n--;
    return out;
}

static const double TALL_R = 0.395;

static Plan hauler(Mem *mem) {
    D2s plan = KEPT(mem, D2s, {{0., -2.62}}, {{0.44, -2.612}}, {{0.76, -2.575}}, {{0.895, -2.46}}, {{0.938, -2.20}}, {{0.945, -1.70}},
        {{0.94, -1.25}}, {{0.94, -0.80}}, {{0.94, -0.10}}, {{0.94, 0.60}}, {{0.94, 1.10}}, {{0.945, 1.50}}, {{0.94, 2.00}}, {{0.938, 2.45}},
        {{0.915, 2.66}}, {{0.50, 2.69}}, {{0., 2.692}});
    D2s nose = KEPT(mem, D2s, {{0.09, 0.44}}, {{0.02, 0.48}}, {{0.004, 0.56}}, {{0., 0.66}}, {{0.012, 0.75}}, {{0.018, 0.86}}, {{0.024, 0.97}},
        {{0.045, 1.045}}, {{0.095, 1.095}}, {{0.185, 1.12}});
    D2s wing = KEPT(mem, D2s, {{0.09, 0.40}}, {{0.03, 0.44}}, {{0.015, 0.54}}, {{0.012, 0.66}}, {{0.002, 0.80}}, {{0., 0.92}}, {{0.004, 1.00}},
        {{0.022, 1.06}}, {{0.062, 1.105}}, {{0.125, 1.128}});
    D2s door = KEPT(mem, D2s, {{0.10, 0.36}}, {{0.03, 0.40}}, {{0.014, 0.49}}, {{0.040, 0.60}}, {{0.026, 0.76}}, {{0.002, 0.925}}, {{0.0, 0.985}},
        {{0.014, 1.035}}, {{0.040, 1.08}}, {{0.070, 1.112}});
    D2s bed = KEPT(mem, D2s, {{0.10, 0.42}}, {{0.03, 0.46}}, {{0.014, 0.55}}, {{0.034, 0.65}}, {{0.022, 0.79}}, {{0.002, 0.93}}, {{0.0, 1.00}},
        {{0.006, 1.06}}, {{0.016, 1.11}}, {{0.030, 1.145}});
    D2s tail = KEPT(mem, D2s, {{0.10, 0.46}}, {{0.03, 0.50}}, {{0.01, 0.58}}, {{0.010, 0.67}}, {{0.010, 0.79}}, {{0.004, 0.93}}, {{0.004, 1.00}},
        {{0.006, 1.06}}, {{0.014, 1.11}}, {{0.028, 1.145}});
    D3s cowl = KEPT(mem, D3s, {{0., -1.185, 1.185}}, {{0.22, -1.18, 1.185}}, {{0.42, -1.155, 1.183}}, {{0.57, -1.11, 1.18}}, {{0.67, -1.06, 1.175}},
        {{0.74, -1.00, 1.168}}, {{0.785, -0.94, 1.155}}, {{0.81, -0.86, 1.14}}, {{0.83, -0.45, 1.12}});
    D3s foot = KEPT(mem, D3s, {{0., -1.16, 1.180}}, {{0.38, -1.135, 1.178}}, {{0.66, -1.045, 1.170}}, {{0.79, -0.90, 1.150}},
        {{0.845, -0.60, 1.120}}, {{0.852, -0.15, 1.115}}, {{0.852, 0.30, 1.115}}, {{0.850, 0.68, 1.118}}, {{0.840, 0.93, 1.122}},
        {{0.80, 1.055, 1.125}}, {{0.60, 1.085, 1.130}}, {{0.30, 1.090, 1.130}}, {{0., 1.090, 1.130}});
    D3s roof = KEPT(mem, D3s, {{0., -0.47, 1.745}}, {{0.30, -0.455, 1.742}}, {{0.52, -0.41, 1.734}}, {{0.615, -0.30, 1.724}},
        {{0.648, -0.10, 1.728}}, {{0.655, 0.15, 1.734}}, {{0.655, 0.42, 1.734}}, {{0.648, 0.66, 1.728}}, {{0.628, 0.83, 1.718}},
        {{0.575, 0.935, 1.708}}, {{0.44, 0.985, 1.706}}, {{0.22, 1.00, 1.707}}, {{0., 1.00, 1.707}});
    D3s ridge = {0};
    FOR(double, y, -0.26, -0.24, -0.18, -0.08, 0.04, 0.18, 0.34, 0.50, 0.62, 0.72, 0.78, 0.81, 0.82) {
        PUSH(mem, ridge, d3(0., y, 1.800 - 0.05 * power((y - 0.25) / 0.6, 2)));
    }
    return (Plan){.plan = plan, .cut = KEPT(mem, Outlines, nose, wing, door, bed, tail), .at = KEPT(mem, Spots, 2, 5, 8, 11, 14), .cowl = cowl,
        .foot = foot, .roof = roof, .ridge = ridge, .wheels = KEPT(mem, D2s, {{-1.70, TALL_R}}, {{1.52, TALL_R}}), .r = TALL_R * 1.17};
}

typedef struct { Body body; } PickupHull;
static D3 pickup_hull(const void *of, D2 q) { const PickupHull *me = of; return body_hull(&me->body, q); }

typedef struct { Body body; } PickupHouse;
static D3 pickup_house(const void *of, D2 q) { const PickupHouse *me = of; return body_house(&me->body, q); }

typedef struct { Mem *mem; double belt; } PickupUp;
static D2s pickup_up(const PickupUp *me, D2s l) { D2 q = LAST(l); PUSH(me->mem, l, d2(q.c[0], me->belt)); return l; }

typedef struct { Mem *mem; } PickupBack;
static D2s pickup_back(const PickupBack *me, D2s l) { D2s o = {0}; for (size_t j = l.n; j--;) PUSH(me->mem, o, AT(l, j)); return o; }

typedef struct { Mem *mem; } PickupFlip;
static D2s pickup_flip(const PickupFlip *me, D2s l) {
    D2s o = {0};
    for (size_t j = l.n; j--;) { D2 q = AT(l, j); PUSH(me->mem, o, d2(-q.c[0], q.c[1])); }
    return o;
}

typedef struct { Mem *mem; double whole_; } PickupRoundBack;
static D2s pickup_round_back(const PickupRoundBack *me, D2s l) {
    D2s o = {0};
    for (size_t j = l.n; j--;) { D2 q = AT(l, j); PUSH(me->mem, o, d2(2. * me->whole_ - q.c[0], q.c[1])); }
    return o;
}

typedef struct { Body body; } PickupRow;
static double pickup_row(const PickupRow *me, double z) { return body_nose(&me->body, 0.3, z).c[1]; }

typedef struct { Mem *mem; Body body; } PickupCut;
static D2s pickup_cut(const PickupCut *me, D2s a, double from, double to) {
    D2s o = {0};
    EACH(D2, q, a) { if (q.c[0] > from && q.c[0] < to) PUSH(me->mem, o, body_side(&me->body, q.c[0], q.c[1])); }
    return o;
}

typedef struct { double r; } PickupAtArch;
static D2 pickup_at_arch(const PickupAtArch *me, double y, double s, double z) { return d2(y + s * sqrt(me->r * me->r - power(z - TALL_R, 2)), z); }

typedef struct { Body body; } PickupLid;
static D3 pickup_lid(const void *of, D2 q) {
    const PickupLid *me = of;
    D3 p = body_lid(&me->body, q);
    return d3(p.c[0], p.c[1], p.c[2] + 0.022 * ease(0.60, 0.50, fabs(q.c[0])) * ease(-2.46, -2.30, q.c[1]));
}

typedef struct { Body body; } PickupLn;
static D2 pickup_ln(const PickupLn *me, double x, double z) { return body_nose(&me->body, x, z); }

typedef struct { const PickupRow *row; const PickupHull *hull; } PickupBs;
static D3 pickup_bs(const void *of, D2 q) {
    const PickupBs *me = of;
    D2 s = d2(q.c[0], pickup_row(me->row, 0.58));
    D3 p = pickup_hull(me->hull, s), n = surf_way((Surf){pickup_hull, me->hull}, s);
    n = dunit(d3(n.c[0], n.c[1], 0.));
    double o = 0.045 + 0.028 * ease(0.46, 0.52, q.c[1]) * ease(0.735, 0.68, q.c[1]);
    p = dmad(p, n, o);
    return d3(p.c[0], p.c[1], q.c[1]);
}

typedef struct { Body body; } PickupG;
static D2 pickup_g(const PickupG *me, double y, double z) { return body_pane(&me->body, y, z); }

typedef struct { const PickupG *g; double g1; } PickupPost;
static D2 pickup_post(const PickupPost *me, double y) { return d2(pickup_g(me->g, y, 1.15).c[0], me->g1); }

typedef struct { Mem *mem; double r; Body body; } PickupOver;
static D2s pickup_over(const PickupOver *me, double y, double a, double z, double w) {
    D2s o = {0}, l = drawn_arc(me->mem, y, TALL_R, me->r + w, a, z, 22);
    D2s l2 = drawn_arc(me->mem, y, TALL_R, me->r + 0.001, z, a, 22);
    EACH(D2, q, l) PUSH(me->mem, o, body_side(&me->body, q.c[0], q.c[1]));
    EACH(D2, q2, l2) PUSH(me->mem, o, body_side(&me->body, q2.c[0], q2.c[1]));
    return o;
}

typedef struct { double r; } PickupAng;
static double pickup_ang(const PickupAng *me, double z) { return 180. / PI * asin((z - TALL_R) / me->r); }

static double pickup_top(D2s l) { return LAST(l).c[0]; }

typedef struct { D2s wing; } PickupTrace;
static D2 pickup_trace(const void *of, double t) {
    const PickupTrace *me = of;
    D2 a = AT(me->wing, 0), z = LAST(me->wing);
    return d2(mix(a.c[0], z.c[0], 0.04 + 0.95 * t), mix(a.c[1], z.c[1], 0.04 + 0.95 * t));
}

typedef struct { D2 q; } PickupTop2W;
static double pickup_top2_w(const PickupTop2W *me, double x) { return ease(0.028, 0.014, fabs(fabs(me->q.c[0]) - x)); }

typedef struct { Body body; } PickupTop2;
static D3 pickup_top2(const void *of, D2 q) {
    const PickupTop2 *me = of;
    D3 p = body_top(&me->body, q);
    PickupTop2W w = {q};
    return d3(p.c[0], p.c[1], p.c[2] - 0.007 * (pickup_top2_w(&w, 0.14) + pickup_top2_w(&w, 0.36)) * ease(-0.20, -0.08, q.c[1]) * ease(0.78, 0.66,
        q.c[1]));
}

typedef struct { const PickupHull *hull; double whole_; } PickupPress;
static D3 pickup_press(const void *of, D2 q) {
    const PickupPress *me = of;
    D3 p = pickup_hull(me->hull, q);
    double x = fabs(q.c[0] - me->whole_), z = p.c[2], k = ease(0.70, 0.67, x) * ease(0.70, 0.73, z) * ease(0.955, 0.925, z);
    return d3(p.c[0], p.c[1] - 0.012 * k, p.c[2]);
}

typedef struct { const PickupHouse *house; Body body; } PickupTrack;
static D3 pickup_track(const void *of, double x) {
    const PickupTrack *me = of;
    return pickup_house(me->house, d2(x * wrap_col(&me->body.glass, 2.60), wrap_row(&me->body.glass, 0.05)));
}

static void lampset(Craft *b, Surf s, D2s o, Lay l);
static void haul_bed(Craft *b, const Body *body, D2 y, double gate);

void car_pickup(Craft *b) {
    Mem *mem = b->mem;
    Plan p = hauler(mem);
    Body body = body_new(mem, &p);
    PickupHull hull = {body};
    PickupHouse house = {body};
    double yf = AT(p.wheels, 0).c[0], yr = AT(p.wheels, 1).c[0], r = p.r;
    const char *c = "chassis";
    craft_bone(b, c, "root", d3(0., 0., 0.60), d3(0., 0., 1.));
    Lay panel = craft_lay(b, 0.085);
    double low = 0.44, sill = 0.455, belt = wrap_row(&body.side, 9.), whole_ = wrap_long(&body.side);
    SkinLine e = (SkinLine){.body = &body, .step = 0.11};
    PickupUp up = {mem, belt};
    PickupBack back = {mem};
    PickupFlip flip = {mem};
    PickupRoundBack round_back = {mem, whole_};
    PickupRow row = {body};
    D2s hood = KEPT(mem, D2s, {{0.735, -2.33}}, {{0.765, -2.10}}, {{0.780, -1.80}}, {{0.790, -1.45}}, {{0.795, -1.05}});
    D2s nose = KEPT(mem, D2s, {{0., -2.462}}, {{0.36, -2.455}}, {{0.62, -2.415}}), lid_front = {0}, l = PART(hood, 0, 1);
    EACH(D2, q, nose) PUSH(mem, lid_front, body_over(&body, q.c[0], q.c[1]));
    EACH(D2, q2, l) PUSH(mem, lid_front, body_over(&body, q2.c[0], q2.c[1]));
    D2s lid_side = {0};
    EACH(D2, q3, hood) PUSH(mem, lid_side, body_over(&body, q3.c[0], q3.c[1]));
    D2s fa = arch(mem, yf, TALL_R, r, low), ra = arch(mem, yr, TALL_R, r, low);
    PickupCut cut = {mem, body};
    PickupAtArch at_arch = {r};
    D2 split_f = pickup_at_arch(&at_arch, yf, -1., 0.70);
    D2s behind_lamp = edge_along(mem, &e, THE(D2s, {{-2.315, 1.05}}, {{-2.310, 0.90}}, {{-2.295, 0.72}}, split_f));
    // ---- bonnet with a raised middle
    craft_bone(b, "bonnet", c, d3(0., -1.08, 1.16), d3(1., 0., 0.));
    D2s o = {0}, l2 = PART(nose, 1, nose.n);
    EACH(D2, q4, l2) PUSH(mem, o, q4);
    EACH(D2, q5, hood) PUSH(mem, o, q5);
    D2s half = AGAIN(mem, o);
    APPEND(mem, o, THE(D2s, {{0.56, -1.135}}, {{0.28, -1.185}}, {{0., -1.195}}, {{-0.28, -1.185}}, {{-0.56, -1.135}}));
    for (size_t j = half.n; j--;) { D2 q6 = AT(half, j); PUSH(mem, o, d2(-q6.c[0], q6.c[1])); }
    PUSH(mem, o, AT(nose, 0));
    PickupLid lid = {body};
    Lay l3 = b_lay(0.06, panel);
    shell_panel(craft_on(b, "bonnet", PAINT), (Surf){pickup_lid, &lid}, o, (Outlines){0}, (Lay){.step = l3.step, .gap = l3.gap, .r = l3.r, .deep = 0.024,
        .out = l3.out, .back = true, .flip = l3.flip});
    // ---- its face: an upright grille in a bright frame between square lamps, over a steel bumper
    double g0 = pickup_row(&row, 0.735);
    D2s grille = drawn_round(mem, THE(D3s, {{-0.565, pickup_row(&row, 0.765), 0.03}}, {{0.565, pickup_row(&row, 0.765), 0.03}},
        {{0.585, pickup_row(&row, 1.025), 0.03}}, {{-0.585, pickup_row(&row, 1.025), 0.03}}), 3);
    PickupLn ln = {body};
    D2s lamp = drawn_round(mem, THE(D3s, {{pickup_ln(&ln, 0.635, 0.80).c[0], pickup_ln(&ln, 0.635, 0.80).c[1], 0.015}},
        {{body_side(&body, -2.365, 0.80).c[0], body_side(&body, -2.365, 0.80).c[1], 0.02}},
        {{body_side(&body, -2.365, 1.005).c[0], body_side(&body, -2.365, 1.005).c[1], 0.02}},
        {{pickup_ln(&ln, 0.635, 1.005).c[0], pickup_ln(&ln, 0.635, 1.005).c[1], 0.015}}), 3);
    o = KEPT(mem, D2s, {{0., g0}});
    // Its lower corner is where the wing's front edge comes down to it: further back it would lie in the wing.
    double corner_ = LAST(behind_lamp).c[0];
    for (size_t j = 0; j + 1 < behind_lamp.n; j++) {
        D2 q = AT(behind_lamp, j), p = AT(behind_lamp, j + 1);
        if (q.c[1] >= g0 && p.c[1] < g0) corner_ = mix(q.c[0], p.c[0], (q.c[1] - g0) / (q.c[1] - p.c[1]));
    }
    PUSH(mem, o, d2(corner_, g0));
    D2s l4 = pickup_back(&back, behind_lamp), l5 = PART(l4, 1, l4.n);
    EACH(D2, q6, l5) { if (q6.c[1] > g0 + 0.02) PUSH(mem, o, q6); }
    APPEND(mem, o, pickup_back(&back, lid_front));
    D2s o2 = {0};
    APPEND(mem, o2, PART(o, 1, o.n));
    APPEND(mem, o2, pickup_flip(&flip, PART(o, 1, o.n - 1)));
    o = car_dedup(mem, o2);
    shell_panel(craft_on(b, c, PAINT), (Surf){pickup_hull, &hull}, o, THE(Outlines, AGAIN(mem, grille), AGAIN(mem, lamp), pickup_flip(&flip, lamp)),
        panel);
    Lay well = (Lay){.step = panel.step, .out = -0.075, .back = panel.back, .flip = panel.flip};
    shell_panel(craft_on(b, c, TRIM), (Surf){pickup_hull, &hull}, grille, (Outlines){0}, well);
    D2s inner = car_drawn_in(mem, (Surf){pickup_hull, &hull}, grille, 0.040);
    shell_panel(craft_on(b, c, METAL), (Surf){pickup_hull, &hull}, grille, THE(Outlines, inner),
        (Lay){.step = panel.step, .gap = 0.001, .r = 0.006, .deep = 0.03, .out = 0.010, .back = panel.back, .flip = panel.flip});
    car_bars(b, c, (Surf){pickup_hull, &hull}, d2(-0.55, 0.55), THE(Reals, pickup_row(&row, 0.835), pickup_row(&row, 0.895), pickup_row(&row,
        0.955)), 0.012, 0.024, METAL);
    FOR(double, x, -0.36, -0.12, 0.12, 0.36) {
        D2 q7 = d2(x, pickup_row(&row, 0.895));
        shell_block(craft_on(b, c, TRIM), stand_at(dmad(pickup_hull(&hull, q7), d3(0., 1., 0.), 0.045)), d3(-0.012, -0.02, -0.12),
            d3(0.012, 0.02, 0.12), 0.003);
    }
    D2s bright = KEPT(mem, D2s, pickup_ln(&ln, 0.665, 0.985), pickup_ln(&ln, 0.74, 0.985), body_side(&body, -2.41, 0.985),
        body_side(&body, -2.385, 0.985), body_side(&body, -2.385, 0.83));
    Craft *half2 = craft_half(b);
    headlamp(half2, c, (Surf){pickup_hull, &hull}, lamp, THE(Lamps, {pickup_ln(&ln, 0.705, 0.895), 0.050}, {pickup_ln(&ln, 0.812, 0.895), 0.042}),
        bright);
    craft_pair(b, half2);
    // Bumper: a pressed beam standing before the skin.
    PickupBs bs = {&row, &hull};
    double be = body_side(&body, -2.16, 0.60).c[0];
    D2s hole = drawn_round(mem, THE(D3s, {{-0.36, 0.505, 0.02}}, {{0.36, 0.505, 0.02}}, {{0.40, 0.605, 0.02}}, {{-0.40, 0.605, 0.02}}), 3);
    D2s fog = drawn_round(mem, THE(D3s, {{0.60, 0.53, 0.02}}, {{0.78, 0.53, 0.02}}, {{0.78, 0.65, 0.02}}, {{0.60, 0.65, 0.02}}), 3);
    shell_panel(craft_on(b, c, METAL), (Surf){pickup_bs, &bs}, drawn_round(mem, THE(D3s, {{-be, 0.46, 0.03}}, {{be, 0.46, 0.03}}, {{be, 0.735, 0.03}},
        {{-be, 0.735, 0.03}}), 4), THE(Outlines, AGAIN(mem, hole), AGAIN(mem, fog), pickup_flip(&flip, fog)),
        (Lay){.step = panel.step, .r = 0.006, .deep = 0.05, .out = panel.out, .back = panel.back, .flip = panel.flip});
    FOR(D2s, h, hole, fog, pickup_flip(&flip, fog)) {
        shell_panel(craft_on(b, c, TRIM), (Surf){pickup_bs, &bs}, h, (Outlines){0}, (Lay){.step = well.step, .gap = well.gap, .r = well.r,
            .deep = well.deep, .out = -0.045, .back = well.back, .flip = well.flip});
    }
    FOR(double, z, 0.53, 0.555, 0.58) {
        D3s ring = {0};
        for (size_t i = 0; i <= 10; i++) PUSH(mem, ring, dadd(pickup_bs(&bs, d2(mix(-0.38, 0.38, (double)i / 10.), z)), d3(0., 0.022, 0.)));
        shell_swept(craft_on(b, c, TRIM), ring, drawn_boxed(mem, -0.010, -0.005, 0.010, 0.005, 0.002), d3(0., 0., 1.), false);
    }
    Craft *half3 = craft_half(b);
    D3 p2 = pickup_bs(&bs, d2(0.69, 0.59));
    gear_bowl(half3, c, stand_along(dadd(p2, d3(0., 0.022, 0.)), d3(0.1, -1., 0.), d3(1., 0., 0.)), 0.045, LAMP);
    D3s ring = {0};
    for (size_t i = 0; i <= 8; i++) { double a = PI * (double)i / 8.; PUSH(mem, ring, d3(0.47, -2.655 - 0.055 * sin(a), 0.485 + 0.03 * cos(a))); }
    shell_swept(craft_on(half3, c, STEEL), ring, drawn_disc(mem, 0., 0., 0.011, 8), d3(1., 0., 0.), false);
    craft_pair(b, half3);
    Shell *s = craft_on(b, c, TRIM);
    D3s ring2 = {0};
    for (size_t i2 = 0; i2 <= 12; i2++) {
        D2 q7 = d2(mix(-be, be, (double)i2 / 12.), 0.445);
        PUSH(mem, ring2, dadd(pickup_bs(&bs, q7), d3(0., 0.02, 0.)));
    }
    shell_swept(s, ring2, THE(D2s, {{-0.05, 0.02}}, {{-0.04, -0.04}}, {{0.03, -0.055}}, {{0.05, 0.02}}), d3(0., 0., 1.), false);
    car_plate(b, c, dadd(pickup_bs(&bs, d2(0., 0.668)), d3(0., -0.004, 0.)), d3(0., -1., 0.), 1.);
    // ---- wings, doors, sills
    D2s df = KEPT(mem, D2s, {{-1.060, sill}}, {{-1.045, 0.60}}, {{-1.020, 0.85}}, {{-1.005, 1.02}});
    D2s dm = KEPT(mem, D2s, {{0.095, sill}}, {{0.100, 0.70}}, {{0.100, 1.00}}, {{0.098, 1.08}});
    D2s dr = KEPT(mem, D2s, {{0.985, sill}}, {{0.985, 0.62}}, {{0.985, 0.90}}, {{0.980, 1.08}});
    D2s fl = pickup_up(&up, edge_along(mem, &e, df)), ml = pickup_up(&up, edge_along(mem, &e, dm)), rl = pickup_up(&up, edge_along(mem, &e, dr));
    D2s wing = pickup_back(&back, lid_side);
    APPEND(mem, wing, behind_lamp);
    APPEND(mem, wing, pickup_cut(&cut, fa, split_f.c[0], 9.));
    PUSH(mem, wing, body_side(&body, -1.07, low));
    APPEND(mem, wing, fl);
    wing = car_dedup(mem, wing);
    double step = wrap_row(&body.side, 0.3);
    D2s sill2 = {0};
    APPEND(mem, sill2, THE(D2s, {{body_side(&body, -1.07, low).c[0], step}}, {{body_side(&body, 1.03, low).c[0], step}}));
    APPEND(mem, sill2, THE(D2s, body_side(&body, 1.03, sill)));
    APPEND(mem, sill2, pickup_back(&back, edge_along(mem, &e, THE(D2s, {{-1.065, sill}}, {{0., sill}}, {{1.03, sill}}))));
    D2s sill3 = car_dedup(mem, sill2), front_door = {0};
    APPEND(mem, front_door, fl);
    APPEND(mem, front_door, pickup_back(&back, ml));
    D2s l6 = pickup_back(&back, edge_along(mem, &e, THE(D2s, AT(df, 0), {{-0.4, sill}}, AT(dm, 0))));
    APPEND(mem, front_door, PART(l6, 1, l6.n));
    D2s front_door2 = car_dedup(mem, front_door), rear_door = {0};
    APPEND(mem, rear_door, ml);
    APPEND(mem, rear_door, pickup_back(&back, rl));
    D2s l7 = pickup_back(&back, edge_along(mem, &e, THE(D2s, AT(dm, 0), {{0.5, sill}}, AT(dr, 0))));
    APPEND(mem, rear_door, PART(l7, 1, l7.n));
    D2s rear_door2 = car_dedup(mem, rear_door);
    // The cab's last hand's breadth, then the bed's side.
    D2s corner = KEPT(mem, D2s, body_side(&body, 1.050, sill), body_side(&body, 1.050, 0.8), body_side(&body, 1.050, 1.05));
    D2s post = {0};
    APPEND(mem, post, rl);
    APPEND(mem, post, THE(D2s, {{AT(corner, 2).c[0], belt}}));
    APPEND(mem, post, pickup_back(&back, corner));
    D2s post2 = car_dedup(mem, post);
    double gate = body_tail(&body, 0.805, 0.8).c[0];
    D2s bed_front = KEPT(mem, D2s, body_side(&body, 1.105, 0.47), body_side(&body, 1.105, 0.8), body_side(&body, 1.105, 1.05));
    // The wheel's arch from the bed's front edge on: it begins before that, under the cab, and would cross it.
    D2s arch = pickup_cut(&cut, ra, -9., 9.), o4 = {0};
    EACH(D2, q, arch) if (q.c[0] > AT(bed_front, 0).c[0] + 0.004) {
        if (!o4.n && q_i) { D2 was = AT(arch, q_i - 1); PUSH(mem, o4, d2(AT(bed_front, 0).c[0], mix(was.c[1], q.c[1], (AT(bed_front, 0).c[0] - was.c[0]) / (q.c[0] - was.c[0])))); }
        PUSH(mem, o4, q);
    }
    // Its lower edge behind the wheel, rising evenly to the bumper.
    FOR(D2, q, {{2.06, 0.470}}, {{2.16, 0.505}}, {{2.28, 0.545}}, {{2.42, 0.580}}, {{2.54, 0.600}}) PUSH(mem, o4, body_side(&body, q.c[0], q.c[1]));
    PUSH(mem, o4, d2(gate, LAST(o4).c[1]));
    PUSH(mem, o4, d2(gate, belt));
    PUSH(mem, o4, d2(AT(bed_front, 2).c[0], belt));
    APPEND(mem, o4, pickup_back(&back, PART(bed_front, 1, 2)));
    D2s bed2 = car_dedup(mem, o4);
    D2s tl = drawn_round(mem, THE(D3s, {{body_side(&body, 2.585, 0.80).c[0], body_side(&body, 2.585, 0.80).c[1], 0.02}},
        {{gate - 0.018, body_side(&body, 2.585, 0.80).c[1], 0.02}}, {{gate - 0.018, body_side(&body, 2.585, 1.07).c[1], 0.02}},
        {{body_side(&body, 2.585, 1.07).c[0], body_side(&body, 2.585, 1.07).c[1], 0.02}}), 3);
    D2 cap = body_side(&body, 1.265, 1.005);   // before the flare over the wheel, which would cover half of it
    Lay doors = (Lay){.step = panel.step, .gap = panel.gap, .r = panel.r, .deep = 0.034, .out = panel.out, .back = true, .flip = panel.flip};
    PickupG g = {body};
    double g1 = wrap_row(&body.glass, 0.02);
    PickupPost post3 = {&g, g1};
    D2s ff = car_dedup(mem, THE(D2s, pickup_post(&post3, -0.855), pickup_g(&g, -0.72, 1.255), pickup_g(&g, -0.52, 1.440), pickup_g(&g, -0.33, 1.620),
        pickup_g(&g, -0.20, 1.692), pickup_g(&g, -0.02, 1.706), pickup_g(&g, 0.092, 1.708), pickup_g(&g, 0.098, 1.40), pickup_post(&post3, 0.100)));
    D2s rf = car_dedup(mem, THE(D2s, pickup_post(&post3, 0.100), pickup_g(&g, 0.098, 1.40), pickup_g(&g, 0.092, 1.708), pickup_g(&g, 0.45, 1.708),
        pickup_g(&g, 0.66, 1.700), pickup_g(&g, 0.735, 1.655), pickup_g(&g, 0.80, 1.45), pickup_post(&post3, 0.900)));
    ff = eased(mem, (Surf){pickup_house, &house}, ff); rf = eased(mem, (Surf){pickup_house, &house}, rf);
    Lay l9 = craft_lay(b, 0.10);
    Lay lay_f = (Lay){.step = l9.step, .gap = l9.gap, .r = l9.r, .deep = 0.024, .out = l9.out, .back = true, .flip = l9.flip};
    D2s wf = car_drawn_in(mem, (Surf){pickup_house, &house}, ff, 0.036), wr = car_drawn_in(mem, (Surf){pickup_house, &house}, rf, 0.036);
    double col9 = wrap_col(&body.glass, 9.75);
    D2s cage = {0};
    APPEND(mem, cage, THE(D2s, {{wrap_col(&body.glass, 2.62), g1}}, {{col9, g1}}));
    D2s o5 = {0};
    for (size_t i3 = 0; i3 <= 10; i3++) PUSH(mem, o5, d2(mix(col9, wrap_col(&body.glass, 2.50), (double)i3 / 10.), wrap_row(&body.glass, 4.35)));
    APPEND(mem, cage, o5);
    D2s cage2 = car_dedup(mem, cage);
    PickupOver over = {mem, r, body};
    PickupAng ang = {r};
    Craft *half4 = craft_half(b);
    shell_panel(craft_on(half4, c, PAINT), (Surf){pickup_hull, &hull}, wing, (Outlines){0}, panel);
    shell_panel(craft_on(half4, c, TRIM), (Surf){pickup_hull, &hull}, boxed_at(mem, body_side(&body, -1.165, 0.93), 0.05, 0.022), (Outlines){0},
        (Lay){.step = panel.step, .r = panel.r, .deep = 0.008, .out = 0.006, .back = panel.back, .flip = panel.flip});
    shell_panel(craft_on(half4, c, TRIM), (Surf){pickup_hull, &hull}, sill3, (Outlines){0}, panel);
    shell_panel(craft_on(half4, c, PAINT), (Surf){pickup_hull, &hull}, post2, (Outlines){0}, panel);
    shell_panel(craft_on(half4, c, PAINT), (Surf){pickup_hull, &hull}, bed2, THE(Outlines, AGAIN(mem, tl), drawn_disc(mem, cap.c[0], cap.c[1], 0.068,
        20)), panel);
    shell_panel(craft_on(half4, c, TRIM), (Surf){pickup_hull, &hull}, drawn_disc(mem, cap.c[0], cap.c[1], 0.068, 20), (Outlines){0}, panel);
    lampset(half4, (Surf){pickup_hull, &hull}, tl, panel);
    FOR(D3, p3, {{yf, 180. - pickup_ang(&ang, 0.52), pickup_ang(&ang, low + 0.01)}}, {{yr, 180. - pickup_ang(&ang, low + 0.02), pickup_ang(&ang,
        0.56)}}) {
        double y = p3.c[0], a = p3.c[1], z2 = p3.c[2];
        Lay l10 = b_lay(0.05, panel);
        shell_panel(craft_on(half4, c, TRIM), (Surf){pickup_hull, &hull}, pickup_over(&over, y, a, z2, 0.062), (Outlines){0},
            (Lay){.step = l10.step, .r = 0.006, .deep = 0.022, .out = 0.016, .back = l10.back, .flip = l10.flip});
        D2s o6 = pickup_over(&over, y, a, z2, 0.034);
        FOR(size_t, i4, 3, 8, 14, 19) {
            D2 q7 = AT(o6, i4);
            shell_stud(craft_on(half4, c, STEEL), dmad(pickup_hull(&hull, q7), surf_way((Surf){pickup_hull, &hull}, q7), 0.0155),
                surf_way((Surf){pickup_hull, &hull}, q7), 0.0075, 6);
        }
    }
    pillars(half4, (Surf){pickup_house, &house}, cage2, THE(Outlines, ff, rf), b_lay(0.09, panel));
    craft_bone(half4, "door_front_l", c, d3(0.90, -1.03, 0.80), d3(0., 0., 1.));
    craft_bone(half4, "door_rear_l", c, d3(0.90, 0.12, 0.80), d3(0., 0., 1.));
    FOR(Tup3, k, {"door_front_l", front_door2, ff, wf, d2(-0.03, 0.030)}, {"door_rear_l", rear_door2, rf, wr, d2(0.845, 0.905)}) {
        const char *n = k.a;
        D2s skin = k.b, frame = k.c, win = k.d;
        D2 y = k.e;
        door(half4, &body, n, skin, frame, win, y, 0.985, doors, lay_f);
    }
    wiped(half4, &body, "door_front_l", d2(pickup_top(fl), pickup_top(ml)), belt);
    wiped(half4, &body, "door_rear_l", d2(pickup_top(ml), pickup_top(rl)), belt);
    wiped(half4, &body, c, d2(pickup_top(rl), AT(corner, 2).c[0]), belt);
    PickupTrace of_ = {wing};
    rubber(half4, &body, c, (Trace){pickup_trace, &of_});
    gear_mirror(half4, "door_front_l", pickup_house(&house, pickup_g(&g, -0.70, 1.20)), 1.35, TRIM);
    // A bar to step on.
    shell_tube(craft_on(half4, c, STEEL), drawn_curve(mem, THE(D3s, {{0.80, -1.02, 0.42}}, {{0.965, -0.90, 0.385}}, {{0.975, -0.60, 0.38}},
        {{0.975, 0.55, 0.38}}, {{0.965, 0.90, 0.385}}, {{0.80, 1.00, 0.42}}), 5), 0.036, 12);
    FOR(double, y, -0.45, 0.42) {
        shell_block(craft_on(half4, c, RUBBER), stand_at(d3(0.975, y, 0.417)), d3(-0.032, -0.20, -0.004), d3(0.032, 0.20, 0.004), 0.002);
    }
    liner(half4, yf, TALL_R, r + 0.012, d2(0.52, 0.905));
    liner(half4, yr, TALL_R, r + 0.012, d2(0.56, 0.905));
    craft_pair(b, half4);
    // ---- roof, glass
    D2s rim = {0};
    for (size_t i4 = 0; i4 <= 36; i4++) {
        D3 p4 = pickup_house(&house, d2(wrap_col(&body.glass, (double)i4 / 3.), wrap_row(&body.glass, 4.35)));
        PUSH(mem, rim, d2(p4.c[0], p4.c[1]));
    }
    D2s roof = {0};
    EACH(D2, q7, rim) PUSH(mem, roof, q7);
    for (size_t j3 = rim.n; j3--;) { D2 q8 = AT(rim, j3); if (q8.c[0] > 0.01) PUSH(mem, roof, d2(-q8.c[0], q8.c[1])); }
    D2s roof2 = car_dedup(mem, roof);
    // Pressed ribs run along it.
    PickupTop2 top = {body};
    Lay l10 = craft_lay(b, 0.055);
    Lay l11 = (Lay){.step = l10.step, .gap = l10.gap, .r = l10.r, .deep = 0.03, .out = l10.out, .back = true, .flip = l10.flip};
    shell_panel(craft_on(b, c, PAINT), (Surf){pickup_top2, &top}, roof2, (Outlines){0}, l11);
    double sa = wrap_col(&body.glass, 2.60), st = wrap_col(&body.glass, 2.48), b0 = wrap_row(&body.glass, 0.05), b1 = wrap_row(&body.glass, 4.33);
    car_glaze(b, c, (Surf){pickup_house, &house}, drawn_round(mem, THE(D3s, {{-sa, b0, 0.03}}, {{sa, b0, 0.03}}, {{st, b1, 0.05}}, {{-st, b1,
        0.05}}), 4), 0.030, 0.15);
    truck_wipers(b, c, (Surf){pickup_house, &house}, THE(D2s, {{-0.02, 0.36}}, {{0.62, 0.36}}), b0 + 0.012, 0.50);
    double hw = wrap_long(&body.glass);
    D2s rear = KEPT(mem, D2s, {{col9, g1}}, {{2. * hw - col9, g1}}, {{2. * hw - col9, b1}}, {{col9, b1}});
    D2s win = drawn_round(mem, THE(D3s, {{col9 + 0.05, wrap_row(&body.glass, 0.35), 0.05}},
        {{2. * hw - col9 - 0.05, wrap_row(&body.glass, 0.35), 0.05}}, {{2. * hw - col9 - 0.03, wrap_row(&body.glass, 3.7), 0.05}},
        {{col9 + 0.03, wrap_row(&body.glass, 3.7), 0.05}}), 4);
    Lay l12 = craft_lay(b, 0.12);
    l11 = (Lay){.step = l12.step, .gap = l12.gap, .r = l12.r, .deep = 0.02, .out = l12.out, .back = l12.back, .flip = l12.flip};
    shell_panel(craft_on(b, c, PAINT), (Surf){pickup_house, &house}, rear, THE(Outlines, win), l11);
    car_glaze(b, c, (Surf){pickup_house, &house}, win, 0.018, 0.16);
    shell_block(craft_on(b, c, PAINT), HERE, d3(-0.86, 1.045, 0.50), d3(0.86, 1.075, 1.125), 0.01);
    shell_block(craft_on(b, c, RED), stand_at(pickup_house(&house, d2(hw, wrap_row(&body.glass, 4.0)))), d3(-0.13, -0.01, -0.012),
        d3(0.13, 0.016, 0.012), 0.005);
    haul_bed(b, &body, d2(1.115, 2.655), gate);
    // ---- tailgate and the bumper under it
    craft_bone(b, "tailgate", c, d3(0., 2.62, 0.64), d3(1., 0., 0.));
    double zt = body_tail(&body, 0.4, 0.63).c[1];
    D2s t = KEPT(mem, D2s, {{gate, zt}}, {{gate, belt}}), skin = {0};
    APPEND(mem, skin, t);
    APPEND(mem, skin, pickup_round_back(&round_back, t));
    D2s skin2 = car_dedup(mem, skin);
    skin2 = KEPT(mem, D2s, AT(skin2, 0), {{2. * whole_ - gate, zt}}, {{2. * whole_ - gate, belt}}, {{gate, belt}});
    D2 pull = d2(whole_, body_tail(&body, 0., 1.03).c[1]);
    D2s hand = boxed_at(mem, pull, 0.13, 0.030);
    PickupPress press = {&hull, whole_};
    Lay l13 = b_lay(0.05, panel);
    shell_panel(craft_on(b, "tailgate", PAINT), (Surf){pickup_press, &press}, skin2, THE(Outlines, hand),
        (Lay){.step = l13.step, .gap = l13.gap, .r = l13.r, .deep = 0.055, .out = l13.out, .back = true, .flip = l13.flip});
    shell_panel(craft_on(b, "tailgate", TRIM), (Surf){pickup_hull, &hull}, hand, (Outlines){0}, (Lay){.step = panel.step, .out = -0.03,
        .back = panel.back, .flip = panel.flip});
    shell_block(craft_on(b, "tailgate", TRIM), stand_at(dadd(pickup_hull(&hull, pull), d3(0., 0.004, 0.008))), d3(-0.105, -0.012, -0.012),
        d3(0.105, 0.010, 0.018), 0.006);
    double y2 = pickup_hull(&hull, d2(whole_, wrap_row(&body.side, 3.))).c[1];
    shell_slab(craft_on(b, c, METAL), (Stand){d3(0., 0., 0.), d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)},
        drawn_round(mem, THE(D3s, {{y2 - 0.10, 0.44, 0.02}}, {{y2 + 0.10, 0.45, 0.03}}, {{y2 + 0.12, 0.56, 0.02}}, {{y2 + 0.02, 0.625, 0.01}},
        {{y2 - 0.10, 0.625, 0.01}}), 3), -0.86, 0.86, 0.02);
    shell_block(craft_on(b, c, TRIM), stand_turn(stand_at(d3(0., y2 + 0.055, 0.612)), 0, -36.), d3(-0.42, -0.05, -0.004), d3(0.42, 0.05, 0.010), 0.004);
    shell_block(craft_on(b, c, STEEL), stand_at(d3(0., y2 + 0.10, 0.43)), d3(-0.045, -0.30, -0.045), d3(0.045, 0.06, 0.03), 0.01);
    shell_turned(craft_on(b, c, METAL), stand_at(d3(0., y2 + 0.135, 0.46)), THE(D2s, {{0.022, -0.02}}, {{0.013, 0.}}, {{0.013, 0.02}}, {{0.024,
        0.035}}, {{0.024, 0.055}}, {{0.012, 0.068}}), 16);
    car_plate(b, c, d3(0., y2 + 0.122, 0.515), d3(0., 1., 0.05), 1.);
    gear_mouth(b, c, stand_along(d3(-0.62, y2 + 0.05, 0.40), d3(-0.2, 1., -0.1), d3(1., 0., 0.)), 0.036, 0.20);
    // ---- in it, under it
    Seating k2 = (Seating){.front = -1.03, .wide = 0.76, .floor = 0.50, .dash = 1.115, .seats = KEPT(mem, Placeds, {0.40, -0.10, true}, {0.40, 0.66,
        false}), .bench = true, .back = 1.05, .drive = 0.40};
    car_cabin(b, &k2);
    PickupTrack of2 = {&house, body};
    shelf(b, (Track){pickup_track, &of2}, -1.03, 1.115);
    car_under(b, 0.40, d2(-2.4, 2.55), 0.60);
    car_motor(b, d2(-2.34, -1.16), d2(0.56, 1.06), 0.55);
    Wheel w = (Wheel){.r = TALL_R, .wide = 0.265, .rim = 0.222, .tread = TREAD_ROUGH, .kind = RIM_STEEL, .disc = 0.160};
    car_axles(b, w, 0.800, d2(yf, yr));
    shell_rod(craft_on(b, c, STEEL), d3(-0.75, yr, TALL_R), d3(0.75, yr, TALL_R), 0.045, 14);
    shell_turned(craft_on(b, c, STEEL), (Stand){d3(0.10, yr, TALL_R), d3(1., 0., 0.), d3(0., 0., 1.), d3(0., -1., 0.)},
        THE(D2s, {{0.05, -0.17}}, {{0.13, -0.13}}, {{0.16, -0.04}}, {{0.16, 0.04}}, {{0.09, 0.13}}, {{0.05, 0.22}}), 16);
}

/// A tall lamp at the back in three parts, let into an opening.
static void lampset(Craft *b, Surf s, D2s o, Lay l) {
    Mem *mem = b->mem;
    const char *c = "chassis";
    Tup6 x = (Tup6){d2(DBL_MAX, DBL_MAX), d2(-DBL_MAX, -DBL_MAX)};
    EACH(D2, q, o) {
        D2 l2 = x.a, h = x.b;
        x = (Tup6){d2(least(l2.c[0], q.c[0]), least(l2.c[1], q.c[1])), d2(most(h.c[0], q.c[0]), most(h.c[1], q.c[1]))};
    }
    D2 lo = x.a, hi = x.b;
    shell_panel(craft_on(b, c, TRIM), s, o, (Outlines){0}, (Lay){.step = l.step, .out = -0.03, .back = l.back, .flip = l.flip});
    FOR(Tup7, k, {0.02, 0.36, RED}, {0.38, 0.62, AMBER}, {0.64, 0.98, RED}) {
        double a = k.a, z = k.b;
        Stuff m = k.c;
        double y0 = mix(lo.c[1], hi.c[1], a), y1 = mix(lo.c[1], hi.c[1], z);
        shell_panel(craft_on(b, c, m), s, drawn_boxed(mem, lo.c[0] + 0.004, y0, hi.c[0] - 0.004, y1, 0.012), (Outlines){0},
            (Lay){.step = l.step * 0.7, .r = 0.004, .deep = 0.03, .out = 0.004, .back = l.back, .flip = l.flip});
    }
}

static void haul_floor(Shell *k, D2s l, double from, double to) {
    Rings rings = {0};
    FOR(double, y, from, to) {
        D3s ring = {0};
        for (size_t j = l.n; j--;) { D2 q = AT(l, j); PUSH(k->mem, ring, d3(q.c[0], y, q.c[1])); }
        PUSH(k->mem, rings, ring);
    }
    shell_loft(k, rings, false, false, false);
}
/// The bed: a ribbed floor, inner walls with the wheels' boxes, rails on top with hooks.
static void haul_bed(Craft *b, const Body *body, D2 y, double gate) {
    Mem *mem = b->mem;
    const char *c = "chassis";
    double x = 0.800, z = 0.655;
    size_t n = 13;
    double w = 2. * x / (double)n;
    D2s l = (D2s){0};
    for (size_t i = 0; i < n; i++) {
        double a = -x + w * (double)i;
        APPEND(mem, l, THE(D2s, {{a, z}}, {{a + w * 0.14, z + 0.013}}, {{a + w * 0.60, z + 0.013}}, {{a + w * 0.74, z}}));
    }
    PUSH(mem, l, d2(x, z));
    // Beside the wheels it is as wide as their boxes leave it: a floor that went on under them would lie in the tyres.
    const double box = 0.58, at0 = 1.12, at1 = 1.92;
    D2s narrow = KEPT(mem, D2s, {{-box - 0.005, z}});
    EACH(D2, q, l) if (fabs(q.c[0]) < box) PUSH(mem, narrow, q);
    PUSH(mem, narrow, d2(box + 0.005, z));
    haul_floor(craft_on(b, c, TRIM), narrow, y.c[0] + 0.03, at1 - 0.01);
    haul_floor(craft_on(b, c, TRIM), l, at1 - 0.01, y.c[1] - 0.05);
    shell_block(craft_on(b, c, TRIM), HERE, d3(-x, y.c[0], z - 0.02), d3(x, y.c[0] + 0.03, 1.12), 0.008);
    double y0 = y.c[0] + 0.02, y1 = y.c[1] - 0.06, inn = box + 0.01;
    shell_slab(craft_on(b, c, STEEL), stand_at(d3(0., 0., z - 0.05)), THE(D2s, {{-inn, y0}}, {{inn, y0}}, {{inn, at1 - 0.01}}, {{x, at1 - 0.01}}, {{x, y1}},
        {{-x, y1}}, {{-x, at1 - 0.01}}, {{-inn, at1 - 0.01}}), 0., 0.045, 0.004);
    Craft *half = craft_half(b);
    Stand side = {d3(x - 0.012, 0., 0.), d3(0., 1., 0.), d3(0., 0., 1.), d3(1., 0., 0.)};
    shell_slab(craft_on(half, c, TRIM), side, THE(D2s, {{y0, z - 0.02}}, {{at0 + 0.03, z - 0.02}}, {{1.215, 0.885}}, {{1.825, 0.885}}, {{at1 - 0.015, z - 0.02}},
        {{y.c[1] - 0.045, z - 0.02}}, {{y.c[1] - 0.045, 1.125}}, {{y0, 1.125}}), 0., 0.024, 0.004);
    for (size_t i2 = 0; i2 < 3; i2++) {
        double zz = 0.78 + 0.11 * (double)i2;
        shell_block(craft_on(half, c, TRIM), HERE, d3(x - 0.022, i2 ? y.c[0] + 0.06 : at1, zz), d3(x - 0.008, y.c[1] - 0.09, zz + 0.045), 0.007);
    }
    // The wheel's box: a cheek and what goes over the wheel, open to it below.
    side.o.c[0] = box;
    shell_slab(craft_on(half, c, TRIM), side, drawn_round(mem, THE(D3s, {{at0, z, 0.}}, {{at1, z, 0.}}, {{1.84, 0.90, 0.07}}, {{1.20, 0.90, 0.07}}), 4),
        0., 0.015, 0.006);
    shell_slab(craft_on(half, c, TRIM), side, drawn_round(mem, THE(D3s, {{at0, z, 0.}}, {{at0 + 0.02, z, 0.}}, {{1.214, 0.882, 0.055}}, {{1.826, 0.882, 0.055}},
        {{at1 - 0.02, z, 0.}}, {{at1, z, 0.}}, {{1.84, 0.90, 0.07}}, {{1.20, 0.90, 0.07}}), 4), 0.001, x - box, 0.004);
    // A cap along the top: from the skin's edge in over the wall.
    double s0 = body_side(body, y.c[0] + 0.005, 1.08).c[0];
    size_t m = 14;
    Rings rings2 = {0};
    for (size_t i3 = 0; i3 <= m; i3++) {
        D2 q = d2(mix(s0, gate - 0.012, (double)i3 / (double)m), wrap_row(&body->side, 9.));
        D3 p = body_hull(body, q);
        PUSH(mem, rings2, KEPT(mem, D3s, {{p.c[0] + 0.004, p.c[1], p.c[2] - 0.016}}, {{p.c[0] + 0.006, p.c[1], p.c[2] + 0.004}},
            {{p.c[0] - 0.012, p.c[1], p.c[2] + 0.018}}, {{x - 0.012, least(p.c[1], y.c[1]), p.c[2] + 0.018}},
            {{x - 0.026, least(p.c[1], y.c[1]), p.c[2] + 0.004}}, {{x - 0.026, least(p.c[1], y.c[1]), p.c[2] - 0.035}}));
    }
    shell_loft(craft_on(half, c, TRIM), rings2, true, true, true);
    FOR(double, t, y.c[0] + 0.25, 1.52, y.c[1] - 0.25) {
        shell_tube(craft_on(half, c, STEEL), drawn_curve(mem, THE(D3s, {{x - 0.02, t - 0.05, 0.98}}, {{x - 0.05, t - 0.04, 0.985}},
            {{x - 0.05, t + 0.04, 0.985}}, {{x - 0.02, t + 0.05, 0.98}}), 3), 0.0055, 6);
    }
    craft_pair(b, half);
}
