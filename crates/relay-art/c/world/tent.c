// A ridge tent of canvas on two poles, pitched: its cloth hangs between what holds it, drawn into folds where a rope pulls at it, sewn in
// panels with a hem along each edge; guy ropes run from its eaves and its poles to pegs driven in aslant, and one half of its door is
// drawn aside. The C of src/world/tent.rs.
#include "world/props.h"

enum { CANVAS, ROPE, WOOD };
#define HALF 0.0016                         // half as thick as the cloth is drawn: enough that light finds an edge
static double eased(double a, double b, double x) { double t = within((x - a) / (b - a), 0., 1.); return t * t * (3. - 2. * t); }

/// Places along an edge: evenly, and close to each other on both sides of each seam.
static Reals places(Mem *m, double long_, double every, Reals seams) {
    size_t n = many_of(most(ceil(long_ / every), 2.)), kept = 0; Reals v = {0}; static const double BY[4] = {-0.0125, -0.0105, 0.0105, 0.0125};
    for (size_t i = 0; i <= n; i++) {
        double x = long_ * (double)i / (double)n; bool free_ = true;
        for (size_t s = 0; s < seams.n; s++) free_ &= fabs(x - seams.p[s]) > 0.016;
        if (x <= 0. || x >= long_ || free_) PUSH(m, v, x);
    }
    for (size_t s = 0; s < seams.n; s++) for (int k = 0; k < 4; k++) { double x = seams.p[s] + BY[k]; if (x > 1e-3 && x < long_ - 1e-3) PUSH(m, v, x); }
    wild_sorted(v);
    for (size_t i = 0; i < v.n; i++) if (!kept || !(fabs(v.p[i] - v.p[kept - 1]) < 5e-4)) v.p[kept++] = v.p[i];
    v.n = kept;
    return v;
}

typedef struct { D3 (*f)(const void *of, double u, double v); const void *of; } Cloth;
typedef struct { size_t i, j; } Knot;
LIST(Knot, Knots);
/// A piece of cloth, where `at` puts each place of it. `seams`: along v, at these places of u, two thicknesses lie on each other; and
/// all round it is its hem.
static void cloth(Works *w, Reals us, Reals vs, Reals seams, Cloth at) {
    Mem *m = w->m; size_t nu = us.n, nv = vs.n; double wide_ = LAST(us), high = LAST(vs), e = 2e-3; Ids sides[2] = {{0}, {0}}; Skin *k = mason_part(w, CANVAS); Knots round_ = {0};
    k->soft = true;
    for (size_t j = 0; j < nv; j++) for (size_t i = 0; i < nu; i++) {
        double u = us.p[i], v = vs.p[j], u0 = most(u - e, 0.), u1 = least(u + e, wide_), v0 = most(v - e, 0.), v1 = least(v + e, high), edge = least(least(u, wide_ - u), least(v, high - v)); bool sewn = edge < 0.019;
        D3 n = dway(dcross(dsub(at.f(at.of, u1, v), at.f(at.of, u0, v)), dsub(at.f(at.of, u, v1), at.f(at.of, u, v0)))), p = at.f(at.of, u, v);
        for (size_t s = 0; s < seams.n; s++) sewn |= fabs(u - seams.p[s]) < 0.0115;
        double out = sewn ? HALF * 2.4 : HALF;
        for (int s = 0; s < 2; s++) { uint32_t id = skin_point(m, k, small(dadd(p, dmul(n, s ? -out : out)))); PUSH(m, sides[s], id); }
    }
#define UV(i, j) uv2((float)AT(us, i), (float)AT(vs, j))
#define ID(s, i, j) AT(sides[s], (j) * nu + (i))
    for (size_t j = 0; j + 1 < nv; j++) for (size_t i = 0; i + 1 < nu; i++) {
        skin_quad(m, k, (uint32_t[]){ID(0, i, j), ID(0, i + 1, j), ID(0, i + 1, j + 1), ID(0, i, j + 1)}, (V2[]){UV(i, j), UV(i + 1, j), UV(i + 1, j + 1), UV(i, j + 1)});
        skin_quad(m, k, (uint32_t[]){ID(1, i, j), ID(1, i, j + 1), ID(1, i + 1, j + 1), ID(1, i + 1, j)}, (V2[]){UV(i, j), UV(i, j + 1), UV(i + 1, j + 1), UV(i + 1, j)});
    }
    // Its edge, once round.
    for (size_t i = 0; i + 1 < nu; i++) PUSH(m, round_, ((Knot){i, 0}));
    for (size_t j = 0; j + 1 < nv; j++) PUSH(m, round_, ((Knot){nu - 1, j}));
    for (size_t i = nu; i-- > 1;) PUSH(m, round_, ((Knot){i, nv - 1}));
    for (size_t j = nv; j-- > 1;) PUSH(m, round_, ((Knot){0, j}));
    for (size_t i = 0; i < round_.n; i++) {
        Knot a = round_.p[i], b = round_.p[(i + 1) % round_.n]; V2 ua = UV(a.i, a.j), ub = UV(b.i, b.j);
        skin_quad(m, k, (uint32_t[]){ID(1, a.i, a.j), ID(1, b.i, b.j), ID(0, b.i, b.j), ID(0, a.i, a.j)}, (V2[]){uv2(ua.c[0] + 0.003f, ua.c[1] + 0.003f), uv2(ub.c[0] + 0.003f, ub.c[1] + 0.003f), ub, ua});
    }
    k->soft = false;
    mason_one(w, CANVAS);
}
static double same_r(const void *of, double t) { (void)t; return *(const double *)of; }
/// A rope as thick as `r` through these places.
static void rope(Works *w, D3s p, double r, size_t seg) { wares_cord(w, ROPE, p, same_r, &r, seg, true); }

typedef struct { D3 at, x, y, z; } Stand;
static D3 stand_at(const void *of, D3 q) { const Stand *s = of; return dadd(s->at, dadd(dadd(dmul(s->x, q.c[0]), dmul(s->y, q.c[1])), dmul(s->z, q.c[2]))); }
/// A guy rope from `from` to the ground at `to`, its runner, and the peg that holds it.
static void guy(Works *w, D3 from, D3 to) {
    Mem *m = w->m; bool near = w->level < 2; D3 line = dsub(to, from), out = dway(d3(line.c[0], line.c[1], 0.)), end = d3(to.c[0], to.c[1], to.c[2] + 0.045); double far = dlen(line), r = 0.0042; D3s p = {0}, ring = {0}, back = {0}; size_t n = near ? 14 : 5;
    // It hangs a little: a hand drew it tight and not a machine.
    double hangs = far * FROM(w->d, 0.012, 0.03);
    line = dsub(end, from);
    for (size_t i = 0; i <= n; i++) { double t = (double)i / (double)n; PUSH(m, p, dadd(dadd(from, dmul(line, t)), d3(0., 0., -hangs * 4. * t * (1. - t)))); }
    rope(w, p, r, near ? 8 : 4);
    // The peg: driven in away from the pull, its head cut to hold the rope.
    double lean = FROM(w->d, 0.30, 0.5), top; Stand s = {.z = dway(d3(out.c[0] * lean, out.c[1] * lean, 1.))};
    s.x = dway(dcross(s.z, out));
    s.y = dcross(s.x, s.z);
    s.at = dadd(to, dmul(s.z, -0.13));
    top = FROM(w->d, 0.215, 0.25);
    mason_turned(w, WOOD, D2S(d2(0., 0.), d2(0.004, 0.004), d2(0.0125, 0.09), d2(0.0135, top - 0.055), d2(0.0105, top - 0.05), d2(0.0105, top - 0.042), d2(0.0145, top - 0.036), d2(0.0150, top - 0.006), d2(0.0125, top), d2(0., top + 0.001)), near ? 12 : 5, (Swell){0}, (Map){stand_at, &s});
    if (!near) return;
    // Round its neck.
    D3 tie = dadd(s.at, dmul(s.z, top - 0.046));
    for (int i = 0; i <= 16; i++) { double a = TAU64 * i / 16.; PUSH(m, ring, dadd(tie, dadd(dadd(dmul(s.x, cos(a) * 0.0145), dmul(s.y, sin(a) * 0.0145)), dmul(s.z, 0.004 * sin(a))))); }
    rope(w, ring, r, 8);
    // And its runner: a slip of wood with the rope through it twice.
    Stand q = {.at = AT(p, lower_n(many_of((1. - 0.24 / far) * (double)n), n)), .x = dway(line)}; Cut slip = CUT(0.003, 0.0004, 0., 0, 0.);
    q.z = dway(dsub(d3(0., 0., 1.), dmul(q.x, q.x.c[2])));
    q.y = dcross(q.z, q.x);
    mason_block(w, WOOD, d3(-0.034, -0.0055, -0.011), d3(0.034, 0.0055, 0.011), &slip, (Map){stand_at, &q});
    D3 foot = dsub(q.at, dmul(q.x, 0.024));
    for (int i = 0; i <= 8; i++) { double t = i / 8.; PUSH(m, back, dadd(dadd(foot, dmul(dsub(tie, foot), t)), d3(0., 0., 0.013 * (1. - t) - 0.05 * t * (1. - t)))); }
    rope(w, back, r, 8);
}

/// The whole of it; `e`: which side of its ridge is meant, and which of its ends (`front`, `open`); `back`: told from the other end.
typedef struct { double deep, high, half, eave, out, slope, wall, slack, e, side, y, shares; size_t ties; uint32_t seed; bool front, open, back; } Tent;
static double wild(const Tent *q, double x, double y, uint32_t k) { return (double)noise_smooth(v3((float)x, (float)y, (float)k * 3.7f), q->seed ^ (k * 7919), (Wrap){0}); }
static double ridge(const Tent *q, double u) { return q->high - 0.035 * q->slack * q->high * square(sin(PI64 * u / q->deep)); }
/// How far a place along it is from the nearest rope, 0 to 1 half way between two.
static double between(const Tent *q, double u) { double x = u / q->deep * (double)q->ties; return fabs(x - round(x)) * 2.; }
/// Folds that run out from each rope and die away.
static double drawn(const Tent *q, double u, double v, double from) {
    double all = -0.;
    for (size_t i = 0; i <= q->ties; i++) { double k = (double)i, x = u - q->deep * k / (double)q->ties, far = hypot(x, v - from), turn = atan2(x, fabs(from - v) + 0.02); all += 0.010 * q->slack * eased(0.015, 0.09, far) * exp(-far / 0.24) * sin(turn * 6.5 + 1.7 * k + wild(q, k, turn, 3)); }
    return all;
}
/// From the ridge down its slope, over the eave and down its wall.
static D3 slope_at(const void *of, double u, double v) {
    const Tent *q = of; double e = q->e, slope = q->slope, slack = q->slack, eave = q->eave, out = q->out;
    if (q->back) u = q->deep - u;
    double t = least(v / slope, 1.), top = ridge(q, u), down = within((v - slope) / q->wall, 0., 1.);
    // It sags between ridge and eave, more half way between the poles, and hangs in at the eave between two ropes.
    double sag = slack * (0.045 * slope * 4. * t * (1. - t) * (0.55 + 0.45 * sin(PI64 * u / q->deep)) + 0.018 * square(between(q, u)) * eased(0.45, 1., t) * (1. - down * 0.6));
    double fine = 0.007 * slack * wild(q, u * 3.1, v * 2.3 + e, 1) + 0.0025 * wild(q, u * 9., v * 8. + e, 2), push = fine * eased(0., 0.08, v) + drawn(q, u, v, slope) - sag;
    D3 p = dadd(d3(e * out * t, u - q->deep / 2., top + (eave - top) * t), dmul(d3(e * (q->high - eave) / slope, 0., out / slope), push));
    if (down > 0.) {
        // Its wall is pegged at its foot where the ropes are, a little out, and lifts between.
        double lift = 0.030 * slack * pow(between(q, u), 1.6), wave = 0.012 * slack * sin(u * 21. + 2. * wild(q, u * 2., e, 5)) * down * (0.4 + 0.6 * between(q, u));
        p = d3(p.c[0] + e * ((q->half - out) * pow(down, 0.8) + wave - 0.02 * between(q, u) * down), p.c[1], p.c[2] + (0.012 + lift - eave) * down);
        p.c[2] = most(p.c[2], 0.004);
    }
    return p;
}
/// How high its end is there.
static double edge(const Tent *q, double x) {
    double r = ridge(q, q->front ? 0. : q->deep), t = least(x / q->out, 1.), z = r + (q->eave - r) * t;
    return x > q->out ? q->eave * most(1. - (x - q->out) / (q->half - q->out), 0.) : z;
}
/// One half of an end: u from its free edge in the middle out to the side, v from its foot up, over `shares` 0 to 1 of the height there.
static D3 end_at(const void *of, double u, double v) {
    const Tent *q = of; double e = q->e, side = q->side, slack = q->slack, out = q->out, half = q->half, eave = q->eave;
    if (q->back) u = side - u;
    v /= q->shares;
    double x = least(u, side), top = most(edge(q, x) - 0.012, 0.03), z = 0.02 + (top - 0.02) * v;
    double fold = 0.018 * slack * sin(x * 17. + 1.5 * wild(q, x * 3., v, 7)) * pow(1. - v, 0.7) * eased(0., 0.12, side - x) + 0.010 * wild(q, x * 4., z * 3. + e, 8) * (1. - v * v);
    if (!q->open) return d3(e * (x + (x < 0.02 ? 0.012 : 0.)), q->y + fold * (q->front ? 1. : -1.) + (e > 0. ? 0.006 : -0.006), z);
    // Gathered to a tie at two fifths of the way up: from there it falls in folds, above it fans out to the ridge.
    double tie = q->high * 0.36, near = exp(-square((z - tie) / (q->high * 0.30))), below = eased(tie + 0.05, tie - 0.25, z), to = side * 0.80 + (x - side * 0.5) * (0.075 + 0.27 * below), much = most(near, below * 0.93) * (1. - eased(0.93, 1., v)), x1 = x + (to - x) * much;
    // Folds of every size, no two alike, that run into each other on their way down.
    double own = x * 30. + 2.6 * wild(q, x * 2.7, z * 0.9, 9) + 1.2 * wild(q, x * 7., z * 1.7, 10), pleat = much * (0.030 * sin(own) * (0.7 + 0.6 * wild(q, x * 5., 1., 11)) * (0.45 + 0.9 * below) + 0.018 * cos(x * 11. + wild(q, z * 2., x * 2., 12)));
    // No farther out than its own side of the tent is there.
    double r = ridge(q, 0.), low = least(z, r - 0.01), far = (low <= eave ? half - (half - out) * low / eave : out * (r - low) / (r - eave)) - 0.035;
    return d3(least(x1, most(far, least(x, 0.02))), q->y - 0.055 * much + fold * (1. - much) + pleat, z);
}
typedef struct { D3 foot; double e; } Pegged;
static D3 pegged_at(const void *of, D3 p) { const Pegged *q = of; return d3(q->foot.c[0] + q->e * (p.c[0] + 0.35 * p.c[2]), q->foot.c[1] + p.c[1], p.c[2]); }
static double pole_r(const void *of, double t) { (void)of; return 0.024 - 0.005 * t + 0.0012 * sin(t * 31.); }

/// `size` across at the ground, from door to back, and to its ridge. Its door looks to -y.
void tent_pitch(Works *w, const RProp *s) {
    Mem *m = w->m; double deep = s->size.c[1], high = s->size.c[2], every = (double[]){0.045, 0.09, 0.2, 0.45}[lower_n(w->level, 3)], half = s->size.c[0] / 2., eave = high * 0.24, out = half * 0.94;
    // Where ropes hold its eave, and a strip of cloth is as wide as a loom made it.
    Tent q = {.deep = deep, .high = high, .half = half, .eave = eave, .out = out, .slope = hypot(out, high - eave), .wall = eave - 0.015, .seed = (uint32_t)s->seed, .ties = upper_n(many_of(round(deep / 0.75)), 2), .side = half - 0.02, .shares = high}; Reals seams = {0}; double loom = most(round(deep / 0.78), 1.), slope = q.slope;
    q.slack = 0.7 + 0.9 * s->age + FROM(w->d, 0., 0.3);
    for (size_t i = 1; i < many_of(loom); i++) PUSH(m, seams, deep * (double)i / loom);
    for (int two = 0; two < 2; two++) {
        double e = two ? 1. : -1.; Reals us = places(m, deep, every, seams), vs = places(m, slope, every, (Reals){0}), low = places(m, q.wall, least(every, q.wall / 3.), (Reals){0});
        for (size_t i = 1; i < low.n; i++) PUSH(m, vs, low.p[i] + slope);
        // The outer side looks out: across the ridge the other way round.
        q.e = e;
        q.back = two;
        cloth(w, us, vs, seams, (Cloth){slope_at, &q});
        q.back = false;
        for (size_t i = 0; i <= q.ties; i++) {
            double u = deep * (double)i / (double)q.ties, far = FROM(w->d, 0.62, 0.78) * high * 0.55, aside = ((double)i / (double)q.ties - 0.5) * 0.36 + FROM(w->d, -0.05, 0.05); D3 p = slope_at(&q, u, slope);
            guy(w, p, d3(p.c[0] + e * far, p.c[1] + aside, 0.));
            if (w->level) continue;
            // A loop at its foot, over a small peg.
            D3 at = slope_at(&q, u, slope + q.wall), foot = d3(at.c[0] + e * 0.05, at.c[1] + FROM(w->d, -0.02, 0.02), 0.);
            rope(w, curve_spline(m, D3S(dadd(at, d3(0., 0., 0.012)), dadd(foot, d3(0., 0.012, 0.022)), dadd(foot, d3(e * 0.018, 0., 0.02)), dadd(foot, d3(0., -0.012, 0.022)), dadd(at, d3(0., 0.004, 0.012))), false, 5), 0.0035, 6);
            mason_turned(w, WOOD, D2S(d2(0., -0.08), d2(0.009, -0.03), d2(0.010, 0.030), d2(0.013, 0.036), d2(0.012, 0.05), d2(0., 0.052)), 10, (Swell){0}, MAP(pegged_at, (Pegged){foot, e}));
        }
    }
    // Its ends: at the back two halves laced, at the door one hangs shut and the other is drawn aside and tied.
    for (int i = 0; i < 4; i++) {
        Reals us = {0}, vs = {0}; size_t n = upper_n(24, many_of(half / every)), rows = upper_n(many_of(high / every), 6);
        q.front = i > 1;
        q.e = i % 2 ? 1. : -1.;
        q.y = q.front ? -deep / 2. + 0.018 : deep / 2. - 0.018;
        q.open = q.front && q.e > 0.;
        // Seen from outside: to the right of the door, or at the back's left, its places run the other way.
        q.back = (q.e > 0.) != q.front;
        if (q.open && w->level < 2) n *= 4;
        for (size_t j = 0; j <= n; j++) PUSH(m, us, q.side * (double)j / (double)n);
        for (size_t j = 0; j <= rows; j++) PUSH(m, vs, (double)j / (double)rows * high);
        cloth(w, us, vs, (Reals){0}, (Cloth){end_at, &q});
        if (!q.open || w->level >= 2) continue;
        D3 c = d3(q.side * 0.80, q.y - 0.055, high * 0.36); D3s ring = {0};
        for (int j = 0; j <= 20; j++) { double a = TAU64 * j / 20.; PUSH(m, ring, d3(c.c[0] + 0.054 * cos(a), c.c[1] + 0.046 * sin(a), c.c[2] + 0.010 * sin(a * 2.))); }
        rope(w, ring, 0.005, 8);
        for (int j = 0; j < 2; j++) { double d = j ? 0.035 : -0.03; rope(w, curve_spline(m, D3S(d3(c.c[0] - 0.01, c.c[1] - 0.049, c.c[2]), d3(c.c[0] - 0.01 + d * 0.5, c.c[1] - 0.066, c.c[2] - 0.05), d3(c.c[0] - 0.01 + d, c.c[1] - 0.072, c.c[2] - 0.17)), false, 5), 0.0045, 7); }
    }
    // Its poles, through the ridge, and the ropes that hold them up.
    for (int e = -1; e < 2; e += 2) {
        double y = e * (deep / 2. - 0.06), up = high + 0.075, bx = FROM(w->d, -0.010, 0.010), by = FROM(w->d, -0.010, 0.010); D3s p = {0}; D3 top = d3(0., y, high + 0.035);
        for (int i = 0; i <= 10; i++) { double t = i / 10., b = sin(PI64 * t); PUSH(m, p, d3(bx * b, y + by * b, -0.05 + (up + 0.05) * t)); }
        wares_cord(w, WOOD, p, pole_r, NULL, (size_t[]){16, 10, 6, 5}[lower_n(w->level, 3)], true);
        if (w->level < 2) for (int k = 0; k < 3; k++) {
            D3s ring = {0};
            for (int i = 0; i <= 14; i++) { double a = TAU64 * i / 14.; PUSH(m, ring, d3(0.0225 * cos(a), y + 0.0225 * sin(a), top.c[2] - 0.009 + 0.0085 * k + 0.003 * sin(a))); }
            rope(w, ring, 0.0042, 7);
        }
        for (int x = -1; x < 2; x += 2) { double aside = high * FROM(w->d, 0.36, 0.46), far = high * FROM(w->d, 0.80, 0.95); guy(w, dadd(top, d3(x * 0.018, e * 0.018, 0.)), d3(x * aside, y + e * far, 0.)); }
    }
}
