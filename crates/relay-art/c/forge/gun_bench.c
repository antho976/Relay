// The bench a gun is put together on (gun.h): outlines traced, milled, turned, bent and skinned, all in millimetres.
#include "forge/gun.h"
#include <float.h>

Fine bench_fine(const char *detail) {
    if (like(detail, "low")) return (Fine){0.22, 1, 14, 34.};
    if (like(detail, "high")) return (Fine){0.022, 3, 48, 10.};
    return (Fine){0.125, 1, 24, 28.};
}

static Xf turn_of(To to) {
    static const double WAYS[6][3][3] = {{{0., 0., 1.}, {1., 0., 0.}, {0., 1., 0.}}, {{0., 0., -1.}, {-1., 0., 0.}, {0., 1., 0.}}, {{-1., 0., 0.}, {0., 0., 1.}, {0., 1., 0.}},
        {{1., 0., 0.}, {0., 0., -1.}, {0., 1., 0.}}, {{1., 0., 0.}, {0., 1., 0.}, {0., 0., 1.}}, {{1., 0., 0.}, {0., -1., 0.}, {0., 0., -1.}}};
    Xf x = xf_none();
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) x.m[r][c] = SPOT(WAYS, to)[r][c];
    return x;
}
static D3 mm(D3 p) { return Q(p.c[0] * MM, p.c[1] * MM, p.c[2] * MM); }
static D2 mm2(D2 p) { return P(p.c[0] * MM, p.c[1] * MM); }
static const Shape *kept(Mem *m, Shape of) { Shapes one = SHAPES(of); return one.p; }

Shape gun_moved(Mem *m, Shape of, Xf xf) { return (Shape){.is = SHAPE_MOVED, .of = kept(m, of), .moved = xf}; }
Shape gun_shift(Mem *m, Shape of, D3 at) { return gun_moved(m, of, xf_move(mm(at))); }
Shape gun_swung(Mem *m, Shape of, D3 about, int axis, double by) {
    D3 c = mm(about);
    Xf to = xf_move(c), turn = xf_turn(axis, by), back = xf_move(Q(-c.c[0], -c.c[1], -c.c[2])), first = xf_after(&to, &turn);
    return gun_moved(m, of, xf_after(&first, &back));
}
Shape gun_other(Mem *m, Shape of) { return gun_moved(m, of, xf_scale(Q(1., -1., 1.))); }
static Shape mixed(Mem *m, Shape of, MixHow how, Shapes with) { return with.n ? (Shape){.is = SHAPE_MIX, .of = kept(m, of), .mix = {how, with}} : of; }
Shape gun_cut(Mem *m, Shape of, Shapes with) { return mixed(m, of, MIX_CUT, with); }
Shape gun_join(Mem *m, Shape of, Shapes with) { return mixed(m, of, MIX_JOIN, with); }
Shape gun_keep(Mem *m, Shape of, Shape with) { return mixed(m, of, MIX_KEEP, SHAPES(with)); }
Shape gun_eased(Mem *m, Shape of, double r, uint32_t seg, D3s in) {
    ShapeBevel e = {.r = r * MM, .seg = seg, .sharp = 40.};
    if (in.n) { e.boxed = true; e.lo = mm(AT(in, 0)); e.hi = mm(AT(in, 1)); }
    return (Shape){.is = SHAPE_BEVEL, .of = kept(m, of), .bevel = e};
}

static D3s ring_points(Mem *m, const Ring *r, size_t n) {
    double turn = drad(r->lean), s = sin(turn), c = cos(turn);
    return MANY_OF(D3s, n, i, ({
        double t = (double)i / (double)n * DTAU, b = sin(t), a = cos(t);
        double k = pow(pow(fabs(a), r->square) + pow(fabs(b), r->square), -1. / r->square);
        double u = a * k * r->length, v = b * k * r->broad * (1. + r->egg * a * k);
        Q((r->at.c[0] + u * c) * MM, (r->at.c[1] + v) * MM, (r->at.c[2] + u * s) * MM); }));
}

static void numbers(const Ring *r, double o[8]) { double v[8] = {r->at.c[0], r->at.c[1], r->at.c[2], r->length, r->broad, r->square, r->lean, r->egg}; memcpy(o, v, sizeof v); }
GunRings gun_through(Mem *m, GunRings r, size_t per) {
    GunRings out = {0};
    for (size_t i = 0; i + 1 < r.n; i++) {
        double a[8], b[8], c[8], d[8], o[8];
        numbers(&AT(r, i ? i - 1 : 0), a); numbers(&AT(r, i), b); numbers(&AT(r, i + 1), c); numbers(&AT(r, least_of(i + 2, r.n - 1)), d);
        for (size_t k = 0; k < per; k++) {
            double t = (double)k / (double)per;
            for (int x = 0; x < 8; x++) o[x] = b[x] + 0.5 * t * (c[x] - a[x] + t * (2. * a[x] - 5. * b[x] + 4. * c[x] - d[x] + t * (3. * (b[x] - c[x]) + d[x] - a[x])));
            PUSH(m, out, (Ring){Q(o[0], o[1], o[2]), o[3], o[4], most(o[5], 1.6), o[6], o[7]});
        }
    }
    PUSH(m, out, LAST(r));
    return out;
}

D3s gun_rect(Mem *m, double x0, double z0, double x1, double z1, double r) { return QS(Q(x0, z0, r), Q(x1, z0, r), Q(x1, z1, r), Q(x0, z1, r)); }
D3s gun_snub(Mem *m, D3s l, double c) {
    D3s out = {0}; size_t n = l.n;
    for (size_t i = 0; i < n; i++) for (int w = 0; w < 2; w++) {
        D3 b = AT(l, i), o = AT(l, w ? (i + 1) % n : (i + n - 1) % n);
        D2 d = P(o.c[0] - b.c[0], o.c[1] - b.c[1]);
        double k = c / most(hypot(d.c[0], d.c[1]), c * 2.2);
        PUSH(m, out, Q(b.c[0] + d.c[0] * k, b.c[1] + d.c[1] * k, 0.));
    }
    return out;
}
D3s gun_concat(Mem *m, Rings of) { D3s out = {0}; for (size_t i = 0; i < of.n; i++) APPEND(out, AT(of, i)); return out; }

/// How many sides something round has.
uint32_t bench_sides(const Bench *b, double r) {
    double n = DPI / acos(1. - least(b->fine.off / most(r, 0.4), 0.5));
    return (uint32_t)few(place(ceil(n / 4.)) * 4, b->fine.seg > 1 ? 12 : 8, 128);
}

static double area_of(D3s l) { double a = -0.; for (size_t i = 0; i < l.n; i++) { D3 p = AT(l, i), q = AT(l, (i + 1) % l.n); a += p.c[0] * q.c[1] - q.c[0] * p.c[1]; } return a; }
/// An outline for a rim that is then eased by `bev`: a corner that easing would turn inside out is made rounder, or stays one where there
/// is no room for that. `hole`: the solid is outside.
static D2s traced(const Bench *b, D3s l, double bev, bool hole) {
    Mem *m = b->m; size_t n = l.n; double area = area_of(l); D2s out = {0};
    for (size_t i = 0; i < n; i++) {
        D3 a = AT(l, (i + n - 1) % n), o = AT(l, i), c = AT(l, (i + 1) % n);
        #define OFF(name, long_, p) D2 name = P((p).c[0] - o.c[0], (p).c[1] - o.c[1]); double long_ = most(hypot(name.c[0], name.c[1]), 1e-9); name = P(name.c[0] / long_, name.c[1] / long_)
        OFF(u, lu, a); OFF(v, lv, c);
        #undef OFF
        double open = acos(within(d2dot(u, v), -1., 1.));
        if (o.c[2] <= 0. || !(open >= 0.02 && open < DPI - 0.02)) { PUSH(m, out, P(o.c[0], o.c[1])); continue; }
        bool stands = ((o.c[0] - a.c[0]) * (c.c[1] - o.c[1]) - (o.c[1] - a.c[1]) * (c.c[0] - o.c[0]) > 0.) == (area > 0.);
        double low = stands != hole ? bev * 1.3 : 0.;
        double back = least(least(most(o.c[2], low * 1.02) / tan(open / 2.), lu * 0.47), lv * 0.47);
        double r = back * tan(open / 2.);
        if (r < low) { PUSH(m, out, P(o.c[0], o.c[1])); continue; }
        D2 h = P(u.c[0] + v.c[0], u.c[1] + v.c[1]); double hk = hypot(h.c[0], h.c[1]); h = P(h.c[0] / hk, h.c[1] / hk);
        double far = r / sin(open / 2.);
        D2 e = P(o.c[0] + h.c[0] * far, o.c[1] + h.c[1] * far);
        D2 p = P(o.c[0] + u.c[0] * back - e.c[0], o.c[1] + u.c[1] * back - e.c[1]), q = P(o.c[0] + v.c[0] * back - e.c[0], o.c[1] + v.c[1] * back - e.c[1]);
        double turn = DPI - open;
        // No finer than a round of that size needs, nor than its own turn does.
        double all = most(ceil(turn / (2. * acos(1. - least(b->fine.off / r, 0.5)))), 1.);
        // A large one is seen as a round, so its corners lie closer.
        size_t k = place(most(least(all, ceil(ddeg(turn) / (b->fine.turn * (r > 5. ? 0.6 : 1.)))), 1.));
        double way = p.c[0] * q.c[1] - p.c[1] * q.c[0] > 0. ? 1. : -1.;
        for (size_t j = 0; j <= k; j++) {
            double t = way * turn * (double)j / (double)k, s = sin(t), co = cos(t);
            PUSH(m, out, P(e.c[0] + p.c[0] * co - p.c[1] * s, e.c[1] + p.c[0] * s + p.c[1] * co));
        }
    }
    return out;
}
D2s bench_trace(const Bench *b, D3s l) { return traced(b, l, 0., false); }

static Shape sheet(const Bench *b, D3s l, Rings holes, double t, double bev) {
    Mem *m = b->m;
    return (Shape){.is = SHAPE_SHEET, .sheet = {.outer = EACH_OF(D2s, p, traced(b, l, bev, false), mm2(p)), .holes = MANY_OF(Flats, holes.n, h, EACH_OF(D2s, p, traced(b, AT(holes, h), bev, true), mm2(p))),
        .t = t * MM, .bev = bev * MM, .seg = bev >= 1.8 ? b->fine.seg + 1 : b->fine.seg}};
}
Shape bench_mill(const Bench *b, D3s l, Rings holes, D2 y, double bev) {
    return gun_moved(b->m, sheet(b, l, holes, y.c[1] - y.c[0], bev), (Xf){{{1., 0., 0., 0.}, {0., 0., -1., y.c[1] * MM}, {0., 1., 0., 0.}}});
}
Shape bench_drawn(const Bench *b, D3s l, Rings holes, D2 x, double bev) {
    return gun_moved(b->m, sheet(b, l, holes, x.c[1] - x.c[0], bev), (Xf){{{0., 0., 1., x.c[0] * MM}, {1., 0., 0., 0.}, {0., 1., 0., 0.}}});
}
Shape bench_flat(const Bench *b, D3s l, Rings holes, D2 z, double bev) { return gun_moved(b->m, sheet(b, l, holes, z.c[1] - z.c[0], bev), xf_move(Q(0., 0., z.c[0] * MM))); }

static D2 left(D2 a, D2 b) { D2 d = P(b.c[0] - a.c[0], b.c[1] - a.c[1]); double k = most(hypot(d.c[0], d.c[1]), 1e-9); return P(-d.c[1] / k, d.c[0] / k); }
/// An outline seen from the side, from `y[0]` out to `y[1]`, drawn in by `slant` for each millimetre it comes out.
Shape bench_drafted(const Bench *b, D2s l, D2 y, double slant) {
    Mem *m = b->m; size_t n = l.n;
    double area = -0.;
    for (size_t i = 0; i < n; i++) { D2 p = AT(l, i), q = AT(l, (i + 1) % n); area += p.c[0] * q.c[1] - q.c[0] * p.c[1]; }
    double by = fabs(y.c[1] - y.c[0]) * slant * dsignum(area);
    D2s little = MANY_OF(D2s, n, i, ({ D2 o = AT(l, i), u = left(AT(l, (i + n - 1) % n), o), v = left(o, AT(l, (i + 1) % n)); double k = most(1. + d2dot(u, v), 0.3); P(o.c[0] + (u.c[0] + v.c[0]) * by / k, o.c[1] + (u.c[1] + v.c[1]) * by / k); }));
    Rings loops = HOLES(EACH_OF(D3s, p, l, Q(p.c[0] * MM, y.c[0] * MM, p.c[1] * MM)), EACH_OF(D3s, p, little, Q(p.c[0] * MM, y.c[1] * MM, p.c[1] * MM)));
    return (Shape){.is = SHAPE_LOFT, .loft = {.loops = loops, .cap = {true, true}}};
}

Shape bench_block(const Bench *b, D3 a, D3 c, double bev) {
    D3 size, at; double low = DBL_MAX;
    for (int k = 0; k < 3; k++) { size.c[k] = fabs(c.c[k] - a.c[k]) * MM; at.c[k] = (a.c[k] + c.c[k]) / 2.; }
    for (int k = 0; k < 3; k++) low = least(low, size.c[k]);
    return gun_shift(b->m, (Shape){.is = SHAPE_BOX, .box = {size, least(bev * MM, low * 0.45), b->fine.seg > 1 || bev >= 1.8 ? 4 : 2}}, at);
}

static Xf stood(D3 at, To to) { Xf a = xf_move(mm(at)), t = turn_of(to); return xf_after(&a, &t); }
Shape bench_turned_by(const Bench *b, D2s prof, D3 at, To to, size_t seg) {
    Mem *m = b->m;
    return gun_moved(m, (Shape){.is = SHAPE_LATHE, .lathe = {.prof = EACH_OF(D2s, p, prof, mm2(p)), .seg = (uint32_t)seg}}, stood(at, to));
}
Shape bench_turned(const Bench *b, D2s prof, D3 at, To to) {
    double r = 0.;
    for (size_t i = 0; i < prof.n; i++) r = most(r, prof.p[i].c[0]);
    return bench_turned_by(b, prof, at, to, bench_sides(b, r));
}
Shape bench_rod(const Bench *b, D3 at, To to, double r, double length, double ease) {
    Mem *m = b->m;
    return bench_turned(b, PS(P(0., 0.), P(r - ease, 0.), P(r, ease), P(r, length - ease), P(r - ease, length), P(0., length)), at, to);
}
/// A round thing with teeth for the fingers: `n` of them, `deep`.
Shape bench_knurl(const Bench *b, D3 at, To to, double r, double length, size_t n, double deep) {
    Mem *m = b->m; static const double PLACES[4] = {0., 0.18, 0.5, 0.68};
    D2s l = MANY_OF(D2s, n * 4, i, ({ double t = (double)(i / 4) * DTAU / (double)n + PLACES[i % 4] * DTAU / (double)n, s = sin(t), c = cos(t), k = (i % 4 < 2 ? r : r - deep) * MM; P(k * c, k * s); }));
    return gun_moved(m, (Shape){.is = SHAPE_SHEET, .sheet = {.outer = l, .t = length * MM, .seg = 1}}, stood(at, to));
}
Shape bench_prism(const Bench *b, D3 at, To to, double r, double length, size_t sides) { Mem *m = b->m; return bench_turned_by(b, PS(P(0., 0.), P(r, 0.), P(r, length), P(0., length)), at, to, sides); }
Shape bench_wire(const Bench *b, D3s pts, double r, bool closed) {
    Mem *m = b->m; Reals radii = {0};
    SIZED(m, radii, pts.n); FILL(radii, r * MM);
    return (Shape){.is = SHAPE_TUBE, .tube = {.pts = EACH_OF(D3s, p, pts, mm(p)), .radii = radii, .seg = (uint32_t)least_of(bench_sides(b, r), b->fine.seg > 1 ? 24 : 10), .cap = true, .closed = closed}};
}

static Ring past(const Ring *a, const Ring *b, double by) {
    D3 d; Ring r = *b;
    for (int i = 0; i < 3; i++) d.c[i] = b->at.c[i] - a->at.c[i];
    double l = most(sqrt(d.c[0] * d.c[0] + d.c[1] * d.c[1] + d.c[2] * d.c[2]), 1e-9);
    for (int i = 0; i < 3; i++) r.at.c[i] = b->at.c[i] + d.c[i] / l * by;
    return r;
}
Shape bench_loft(const Bench *b, GunRings rings, D2 ends) {
    Mem *m = b->m; GunRings all = {0}; size_t k = rings.n, steps = b->fine.seg > 1 ? 4 : 2;
    #define END(j, e, from, of) do { double t_ = (double)(j) / (double)steps * DPI / 2., s_ = sin(t_), c_ = cos(t_); PUSH(m, all, ring_out(past(&AT(rings, from), &AT(rings, of), ends.c[e] * c_), -ends.c[e] * (1. - s_))); } while (0)
    if (ends.c[0] > 0.) for (size_t j = 0; j < steps; j++) END(j, 0, 1, 0);
    APPEND(all, rings);
    if (ends.c[1] > 0.) for (size_t j = steps; j--;) END(j, 1, k - 2, k - 1);
    #undef END
    size_t n = b->fine.loft;
    return (Shape){.is = SHAPE_LOFT, .loft = {.loops = MANY_OF(Rings, all.n, i, ring_points(m, &all.p[i], n)), .cap = {true, true}}};
}

void bench_rubbed(Bench *b, const char *bone, const char *mat, float used, Shape shape) { PUSH(b->m, b->pieces, (GunPiece){bone, mat, shape, used}); }
void bench_add(Bench *b, const char *bone, const char *mat, Shape shape) { bench_rubbed(b, bone, mat, 0.f, shape); }
void bench_joint(Bench *b, const char *name, const char *parent, D3 at) { PUSH(b->m, b->joints, (GunJoint){name, parent, at}); }
void bench_point(Bench *b, const char *name, const char *bone, D3 at) { PUSH(b->m, b->points, (GunPoint){name, bone, at, Q(0., 0., 0.)}); }
void bench_bump(Bench *b, D3 a, D3 c, double lean) {
    GunBox o = {.lean = lean};
    for (int k = 0; k < 3; k++) { o.at.c[k] = (a.c[k] + c.c[k]) / 2.; o.size.c[k] = fabs(c.c[k] - a.c[k]); }
    PUSH(b->m, b->boxes, o);
}

D3 gun_place(D3 p, D3 from) { return Q((p.c[1] - from.c[1]) * MM, -(p.c[0] - from.c[0]) * MM, (p.c[2] - from.c[2]) * MM); }
Xf gun_into(D3 from) {
    Xf out = {{{0., 1., 0., 0.}, {-1., 0., 0., 0.}, {0., 0., 1., 0.}}}, by = xf_move(Q(-from.c[0] * MM, -from.c[1] * MM, -from.c[2] * MM));
    return xf_after(&out, &by);
}
