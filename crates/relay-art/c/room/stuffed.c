// Cushions, pillows, laid cloth, books, and the heads of nails: the rest of src/world/room/shop.rs.
#include <stdlib.h>
#include "room/shop.h"

static int by_side(const void *a, const void *b) { const Edge *x = a, *y = b; return x->v[0] != y->v[0] ? (x->v[0] < y->v[0] ? -1 : 1) : x->v[1] != y->v[1] ? (x->v[1] < y->v[1] ? -1 : 1) : 0; }
static double turns(D2s p, Tri f) { D2 a = AT(p, f.v[0]), b = AT(p, f.v[1]), c = AT(p, f.v[2]); return (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (c.c[0] - a.c[0]) * (b.c[1] - a.c[1]); }
void joiner_cloth_of(Shop *s, const char *mat, D2s pts, Tris faces, size_t rim, double t, Height wave) {
    Mem *m = s->w.m; Sheet h = cloths_new(s, mat); Skin *k = h.k; uint32_t n = (uint32_t)pts.n, first = (uint32_t)k->p.n; Edges sides = {0};
    for (int low = 0; low < 2; low++) for (size_t i = 0; i < n; i++) {
        double up = low ? 0. : t, edge = i < rim && up > 0. ? t * 0.35 : 0.;
        skin_point(m, k, sheet_at(&h, d3(pts.p[i].c[0], pts.p[i].c[1], wave.f(wave.of, pts.p[i]) + up - edge)));
    }
    k->soft = true;
    for (size_t i = 0; i < faces.n; i++) {
        Tri f = faces.p[i]; V2 uv[3];
        if (!(turns(pts, f) > 0.)) f = (Tri){{f.v[0], f.v[2], f.v[1]}};
        for (int c = 0; c < 3; c++) { D2 p = pts.p[f.v[c]]; uv[c] = uv2((float)p.c[0], (float)p.c[1]); }
        skin_tri(m, k, (uint32_t[]){first + f.v[0], first + f.v[1], first + f.v[2]}, uv);
        skin_tri(m, k, (uint32_t[]){first + f.v[0] + n, first + f.v[2] + n, first + f.v[1] + n}, (V2[]){uv[0], uv[2], uv[1]});
        for (int c = 0; c < 3; c++) PUSH(m, sides, (Edge){{f.v[c], f.v[(c + 1) % 3]}});
    }
    k->soft = false;
    // Its rim, wherever a face has a side of its own.
    if (sides.n) qsort(sides.p, sides.n, sizeof *sides.p, by_side);
    for (size_t i = 0; i < sides.n; i++) {
        uint32_t a = sides.p[i].v[0], b = sides.p[i].v[1]; Edge back = {{b, a}};
        if ((i && !by_side(&sides.p[i - 1], &sides.p[i])) || bsearch(&back, sides.p, sides.n, sizeof *sides.p, by_side)) continue;
        float l = (float)hypot(pts.p[b].c[0] - pts.p[a].c[0], pts.p[b].c[1] - pts.p[a].c[1]);
        skin_quad(m, k, (uint32_t[]){first + a + n, first + b + n, first + b, first + a}, (V2[]){uv2(0.f, 0.f), uv2(l, 0.f), uv2(l, (float)t), uv2(0.f, (float)t)});
    }
    cloths_end(s, &h, true);
}

void joiner_stud(Shop *s, const char *mat, D3 p, D3 way, double r, double high) {
    if (s->w.level > 0) return;
    D3 y = frame_upright(way), x = dcross(y, way); Xf at;
    for (int k = 0; k < 3; k++) { at.m[k][0] = x.c[k]; at.m[k][1] = y.c[k]; at.m[k][2] = way.c[k]; at.m[k][3] = p.c[k]; }
    ON(s, at) joiner_turned(s, mat, ALL_OF(d2(r, -high * 0.4), d2(r, high * 0.15), d2(r * 0.72, high * 0.72), d2(r * 0.3, high)), 8);
}
void joiner_studs(Shop *s, const char *mat, D3s line, double every, D3 way, double r) {
    if (s->w.level > 0) return;
    D3s at = curve_even(s->w.m, line, upper_n(many_of(round(curve_long(line, false) / every)), 1) + 1, false);
    for (size_t i = 0; i < at.n; i++) joiner_stud(s, mat, at.p[i], way, r, r * 0.55);
}

typedef struct { D3 h; double r; const Pad *o; uint32_t seed; size_t n[3]; } Stuffed;
/// Even over the flats and close together over the round of each edge.
static double run(const Stuffed *a, int k, size_t i) {
    double t = 2. * (double)i / (double)a->n[k] - 1., e = a->r / a->h.c[k], f = fabs(t) > 0.7 ? copysign(1., t) * (1. - e + e * (fabs(t) - 0.7) / 0.3) : t / 0.7 * (1. - e);
    return f * a->h.c[k];
}
static double dome(double a, double b) { return most(1. - pow(fabs(a), 2.6), 0.) * most(1. - pow(fabs(b), 2.6), 0.); }
static double about(double x, double y, double z, uint32_t seed) { return (noise3(x, y, z, seed) - 0.5) * 2.; }
static D3 shaped(const Stuffed *a, D3 q) {
    const Pad *o = a->o; D3 core, d, p = q, h = a->h; double r = a->r;
    // The nearest place of the box within, and out from there.
    for (int k = 0; k < 3; k++) { core.c[k] = within(q.c[k], -h.c[k] + r, h.c[k] - r); d.c[k] = q.c[k] - core.c[k]; }
    double l = sqrt(d.c[0] * d.c[0] + d.c[1] * d.c[1] + d.c[2] * d.c[2]);
    if (l > 1e-9) for (int k = 0; k < 3; k++) p.c[k] = core.c[k] + d.c[k] / l * r;
    double u = p.c[0] / h.c[0], v = p.c[1] / h.c[1], w = p.c[2] / h.c[2], up = dome(u, v), side = copysign(1., w) * pow(fabs(w), 1.5);
    p.c[2] += side * o->crown * up;
    p.c[0] += copysign(1., u) * raised(fabs(u), 3) * o->bulge * dome(v, w * 0.92);
    p.c[1] += copysign(1., v) * raised(fabs(v), 3) * o->bulge * dome(u, w * 0.92);
    if (w > 0. && o->sag > 0.) { double s = most(1. - u * u, 0.) * most(1. - square(v * 0.9 + 0.1), 0.); p.c[2] -= o->sag * pow(s, 1.3) * w; }
    // Folds: out from the corners, and short ones off the seams.
    if (o->folds > 0.) {
        double cx = most(h.c[0] - fabs(p.c[0]), 0.), cy = most(h.c[1] - fabs(p.c[1]), 0.), far = hypot(cx, cy), turn = atan2(cy, cx), su = copysign(1., u), sv = copysign(1., v);
        // Added to as a float: the Rust rounds first.
        double ray = ((double)noise_smooth(v3((float)(turn * 5.5), (float)(far * 6.), (float)(su * 3. + sv) + 0.5f), a->seed, (Wrap){0}) - 0.5) * 2. * exp(-far / most(0.45 * least(h.c[0], h.c[1]), 0.05));
        double e = least(least(cx, cy), most(h.c[2] - fabs(p.c[2]), 0.) + 0.01), along = cx < cy ? p.c[1] : p.c[0];
        double brief = ((double)noise_smooth(v3((float)(along * 38.), (float)(e * 9.), 0.3f + (float)(su + sv * 2.)), a->seed ^ 77, (Wrap){0}) - 0.5) * 2. * exp(-e / 0.035) * (1. - exp(-e / 0.006));
        double broad = about(p.c[0] * 7., p.c[1] * 7., p.c[2] * 4., a->seed ^ 31), by = o->folds * (ray * 1.2 + brief * 1.1 + broad * 0.8); D3 out = {{0., 0., 0.}};
        if (l > 1e-9) out = d3(d.c[0] / l, d.c[1] / l, d.c[2] / l);
        else {
            const double f[3] = {fabs(u), fabs(v), fabs(w)}; int at = 0;
            for (int k = 1; k < 3; k++) if (!before64(f[k], f[at])) at = k;
            out.c[at] = copysign(1., q.c[at]);
        }
        for (int k = 0; k < 3; k++) p.c[k] += out.c[k] * by;
    }
    if (p.c[2] > 0.) for (size_t i = 0; i < o->tufts.n; i++) {
        double dx = p.c[0] - o->tufts.p[i].c[0], dy = p.c[1] - o->tufts.p[i].c[1], far = hypot(dx, dy), turn = atan2(dy, dx), star = 1. + 0.22 * cos(4. * turn);
        p.c[2] -= o->deep * (exp(-square(far / (0.035 * star))) * 0.72 + exp(-far / 0.07) * 0.28);
    }
    return p;
}
/// The faces between a net of points, `wide_` of them in a row.
static void woven(Mem *m, Skin *k, Ids id, V2s uv, size_t wide_, size_t high, bool front) {
    for (size_t j = 0; j < high; j++) for (size_t i = 0; i + 1 < wide_; i++) {
        size_t a = j * wide_ + i, c = a + wide_ + 1, b = front ? a + 1 : a + wide_, d = front ? a + wide_ : a + 1;
        skin_quad(m, k, (uint32_t[]){AT(id, a), AT(id, b), AT(id, c), AT(id, d)}, (V2[]){AT(uv, a), AT(uv, b), AT(uv, c), AT(uv, d)});
    }
}
void joiner_pad(Shop *s, const char *mat, D3 lo, D3 hi, Pad o) {
    Mem *m = s->w.m; Stuffed a = {.o = &o}; D3 mid; double cell = 0.030 * (double)(1u << lower_n(s->w.level, 3));
    for (int k = 0; k < 3; k++) { a.h.c[k] = (hi.c[k] - lo.c[k]) / 2.; mid.c[k] = (hi.c[k] + lo.c[k]) / 2.; a.n[k] = within_n(many_of(ceil(2. * a.h.c[k] / cell)), k == 2 ? 4 : 6, 28); }
    D3 h = a.h;
    double r = a.r = least(least(least(o.r, h.c[0] * 0.95), h.c[1] * 0.95), h.c[2] * 0.95), top = h.c[2];
    a.seed = (uint32_t)many_of(NEXT(s->w.cut) * 1e6);
    ON(s, xf_move(mid)) {
        Sheet f = cloths_new(s, mat);
        f.k->soft = true;
        for (int w = 0; w < 3; w++) for (int front = 0; front < 2; front++) {
            int u = (w + 1) % 3, v = (w + 2) % 3; double side = front ? 1. : -1.; Ids id = {0}; V2s uv = {0};
            for (size_t j = 0; j <= a.n[v]; j++) for (size_t i = 0; i <= a.n[u]; i++) {
                D3 q;
                q.c[w] = side * h.c[w];
                q.c[u] = run(&a, u, i);
                q.c[v] = run(&a, v, j);
                uint32_t p = skin_point(m, f.k, sheet_at(&f, shaped(&a, q)));
                PUSH(m, id, p);
                PUSH(m, uv, uv2((float)(q.c[u] + side * (double)w), (float)q.c[v]));
            }
            woven(m, f.k, id, uv, a.n[u] + 1, a.n[v], front);
        }
        f.k->soft = false;
        cloths_end(s, &f, true);
        if (o.pipe && s->w.level < 2) for (double z = 1.; z > -2.; z -= 2.) {
            D2s at = joiner_rr(m, 2. * h.c[0], 2. * h.c[1], r, 6); D3s ring = {0};
            for (size_t i = 0; i < at.n; i++) {
                D2 p = at.p[i]; D3 q = shaped(&a, d3(p.c[0], p.c[1], z * (top - r))); double l = most(hypot(p.c[0], p.c[1]), 1e-9);
                q.c[2] = z * (top - r * 0.45) + (q.c[2] - z * (top - r));
                PUSH(m, ring, d3(q.c[0] - p.c[0] / l * r * 0.16, q.c[1] - p.c[1] / l * r * 0.16, q.c[2]));
            }
            joiner_hoop(s, o.pipe, curve_even(m, ring, within_n(many_of(4. * (h.c[0] + h.c[1]) / 0.02), 24, 200), true), 0.0042, 5);
        }
    }
}

typedef struct { double a, b, t; uint32_t seed; D2 hollow; } Down;
static D3 downy(const Down *o, double u, double v, double side) {
    double a = o->a, b = o->b, t = o->t; uint32_t s = o->seed;
    double x = a * u * (1. - 0.085 * (1. - v * v) * fabs(u)) * (1. + 0.03 * v * v * fabs(u)), y = b * v * (1. - 0.105 * (1. - u * u) * fabs(v)) * (1. + 0.04 * u * u * fabs(v));
    double full = pow(most(1. - pow(fabs(u), 2.4), 0.) * most(1. - pow(fabs(v), 2.4), 0.), 0.46), seam = -0.30 * t * raised(most(fabs(u), fabs(v)), 4) - 0.10 * t * raised(fabs(u * v), 3);
    double ex = a * (1. - fabs(u)), ey = b * (1. - fabs(v)), e = least(ex, ey), hold = 1. - exp(-e / 0.022);
    // Gathers run in from the seam, and creases out of the corners.
    double gather = about(x * 30. + 5. * about(x * 6., y * 6., 0.7, s ^ 5), y * 5., 0.2, s ^ 1) * exp(-ey / 0.075) + about(x * 5., y * 30. + 5. * about(x * 6., y * 6., 1.7, s ^ 6), 3.2, s ^ 2) * exp(-ex / 0.075);
    double turn = atan2(ey, ex), far = hypot(ex, ey), ray = about(turn * 5., far * 5., copysign(1., u) * 3. + copysign(1., v) + 7.5, s ^ 3) * exp(-far / 0.16), broad = about(x * 6.5, y * 6.5, side * 2., s ^ 4);
    double creased = hold * (0.0065 * gather + 0.012 * ray + 0.007 * broad), d = square((x - o->hollow.c[0]) / (0.42 * a)) + square((y - o->hollow.c[1]) / (0.50 * b));
    double z = side > 0. ? t * 0.62 * full * (1. - 0.24 * exp(-d)) + creased : -t * 0.38 * full + creased * 0.5;
    return d3(x, y, seam + z);
}
static double eased(size_t i, size_t n) { double s = 2. * (double)i / (double)n - 1.; return sin(s * HALF_PI) * 0.72 + s * 0.28; }
void joiner_pillow(Shop *s, const char *mat, double a, double b, double t) {
    Mem *m = s->w.m; size_t n = upper_n((size_t)30 >> lower_n(s->w.level, 3), 6); Down o = {a, b, t, 0, {{0., 0.}}};
    o.seed = (uint32_t)many_of(NEXT(s->w.cut) * 1e6);
    o.hollow.c[0] = FROM(s->w.d, -0.18, 0.18) * a;
    o.hollow.c[1] = FROM(s->w.d, -0.2, 0.1) * b;
    Sheet f = cloths_new(s, mat);
    f.k->soft = true;
    for (double side = 1.; side > -2.; side -= 2.) {
        Ids id = {0}; V2s uv = {0};
        for (size_t j = 0; j <= n; j++) for (size_t i = 0; i <= n; i++) {
            double u = eased(i, n), v = eased(j, n); uint32_t p = skin_point(m, f.k, sheet_at(&f, downy(&o, u, v, side)));
            PUSH(m, id, p);
            PUSH(m, uv, uv2((float)(a * u + (side + 1.) * a * 1.1), (float)(b * v)));
        }
        woven(m, f.k, id, uv, n + 1, n, side > 0.);
    }
    f.k->soft = false;
    cloths_end(s, &f, true);
    if (s->w.level >= 2) return;
    D3s ring = {0};
    for (size_t i = 0; i < 4 * n; i++) { double q = eased(i % n, n); size_t e = i / n; PUSH(m, ring, e == 0 ? downy(&o, q, -1., 1.) : e == 1 ? downy(&o, 1., q, 1.) : e == 2 ? downy(&o, -q, 1., 1.) : downy(&o, -1., -q, 1.)); }
    joiner_hoop(s, mat, curve_even(m, ring, 4 * n, true), 0.0036, 6);
}

void joiner_books(Shop *s, double x0, double x1, double y, double z, double most_, double deep, double full) {
    if (s->w.level > 2) return;
    double x = x0, end = x0 + (x1 - x0) * full;
    while (x < end - 0.03) {
        double t = least(FROM(s->w.d, 0.018, 0.052), end - x), h = least(most(most_ * FROM(s->w.d, 0.66, 0.97), 0.12), most_ * 0.98), d = least(h * FROM(s->w.d, 0.66, 0.80), deep * 0.95), back = FROM(s->w.d, 0., 0.012);
        // The last of a row that is not full leans on the others.
        double tip = full < 0.97 && x + t + 0.05 > end ? FROM(s->w.d, 8., 14.) : 0.;
        ON(s, xf_at(d3(x + (tip > 0. ? t * 0.2 : 0.), y + back, z + 0.0004), d3(0., -tip, 0.))) joiner_book(s, t, d, h);
        x += t + 0.0008 + (tip > 0. ? h * sin(radians(tip)) : 0.);
        if (tip > 0.) break;
        if (NEXT(s->w.d) < 0.05 * (1.2 - full)) x += FROM(s->w.d, 0.03, 0.10);
    }
}
static void arc(Mem *m, D2s *o, double t, double round, double r0, double in, bool back) {
    for (size_t j = 0; j <= 6; j++) { double a = PI64 * (double)(back ? 6 - j : j) / 6.; PUSH(m, *o, d2(t / 2. - (t / 2. - in) * cos(a), r0 - (round - in * 0.5) * sin(a))); }
}
/// A band that stands out of a curved back.
static void band(Shop *s, const char *mat, D2s line, double z0, double z1, double by) {
    D2s o = {0};
    for (size_t i = 0; i < line.n; i++) PUSH(s->w.m, o, d2(line.p[i].c[0], line.p[i].c[1] - by));
    for (size_t i = line.n; i-- > 0; ) PUSH(s->w.m, o, d2(line.p[i].c[0], line.p[i].c[1] + 0.001));
    joiner_plate(s, mat, o, z0, z1, by * 0.5, by * 0.5);
}
void joiner_book(Shop *s, double t, double d, double h) {
    Mem *m = s->w.m; double c = least(0.0022, t * 0.12), round = least(t * 0.22, 0.008), e = least(h * 0.018, 0.004);
    if (s->w.level > 1) { joiner_block(s, "Books", d3(0., 0., 0.), d3(t, d, h), CUT(0., 0., 0., 2, 0.)); return; }
    // Its cover as one sheet bent round the leaves.
    D2s all = {0}, o = {0};
    PUSH(m, all, d2(0., d));
    arc(m, &all, t, round, round, 0., false);
    PUSH(m, all, d2(t, d));
    PUSH(m, all, d2(t - c, d));
    arc(m, &all, t, round, round + c, c, true);
    PUSH(m, all, d2(c, d));
    for (size_t i = 0; i < all.n; i++) if (!o.n || !(fabs(all.p[i].c[0] - LAST(o).c[0]) + fabs(all.p[i].c[1] - LAST(o).c[1]) < 1e-9)) PUSH(m, o, all.p[i]);
    // Its cover and the bands on it are of one leather.
    size_t own = joiner_part(s, "Books") + 1;
    s->one = own;
    joiner_plate(s, "Books", o, 0., h, 0., 0.);
    s->one = 0;
    joiner_block(s, "Paper", d3(c, round + c * 0.4, e), d3(t - c, d - e, h - e), CUT(0.0004, 0., 0., 2, 0.));
    // Bands across its back.
    s->one = own;
    if (s->w.level == 0 && t > 0.022 && NEXT(s->w.d) < 0.55) for (int i = 0; i < 4; i++) {
        double z = h * (0.16 + 0.68 * (double)i / 3.); D2s back = {0};
        arc(m, &back, t, round, round - 0.0002, 0.0006, false);
        band(s, "Books", back, z - 0.0022, z + 0.0022, 0.0014);
    }
    s->one = 0;
}
