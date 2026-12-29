// What spiders leave: a wheel of threads in an opening, and the old grey stuff in a corner, dust on it.
//
// `web` stands in y = 0 from z = 0 up and is tied to the frame of a rectangle as large as its size, as a door or two trees would hold it.
// `cobweb` has its corner at the origin: a wall behind it at y = 0 that runs along +x, one beside it at x = 0 that runs along -y, a ceiling at
// z = 0. Nothing here is a thing to bump into: a build gives it no collision.
#include "room/pieces.h"

static D3 between(D3 a, D3 b, double t) { for (int k = 0; k < 3; k++) a.c[k] += (b.c[k] - a.c[k]) * t; return a; }
/// A thread from a to b that hangs `sag` lower in its middle.
static void thread(Shop *s, D3 a, D3 b, double sag, double r, size_t n) {
    D3s l = {0};
    if (s->w.level > 0) n = upper_n(n / 2, 2);
    for (size_t i = 0; i <= n; i++) { double t = (double)i / (double)n; D3 p = between(a, b, t); p.c[2] -= sag * 4. * t * (1. - t); PUSH(s->w.m, l, p); }
    joiner_bar(s, "Silk", l, r, 3);
}
/// Where a ray from inside leaves the outline.
static D2 rim_at(D2s o, D2 c, D2 way) {
    double best = 1e9;
    for (size_t i = 0; i < o.n; i++) {
        D2 a = o.p[i], b = o.p[(i + 1) % o.n], e = d2(b.c[0] - a.c[0], b.c[1] - a.c[1]); double q = way.c[0] * e.c[1] - way.c[1] * e.c[0];
        if (fabs(q) < 1e-12) continue;
        double t = ((a.c[0] - c.c[0]) * e.c[1] - (a.c[1] - c.c[1]) * e.c[0]) / q, u = ((a.c[0] - c.c[0]) * way.c[1] - (a.c[1] - c.c[1]) * way.c[0]) / q;
        if (t > 0. && u >= -1e-9 && u <= 1. + 1e-9) best = least(best, t);
    }
    return d2(c.c[0] + way.c[0] * best, c.c[1] + way.c[1] * best);
}
static void wheel(Shop *s, const RRoomPiece *p) {
    Mem *m = s->w.m; double w = p->size.c[0], h = p->size.c[2], big = least(w, h), deep = p->size.c[1], old = p->age, r = (0.00055 + 0.0005 * old) * sqrt(most(big, 0.2)) + 0.0002;
    // Tied at six or seven places, and between those a line that draws in.
    size_t n = 6 + rolls_below(&s->w.d, 2); D2s ties = {0}; double hx = FROM(s->w.d, -0.06, 0.06), hz = FROM(s->w.d, 0.50, 0.58); D2 hub = d2(hx * w, hz * h);
    static const D2 AT_[7] = {{{0.5, 0.06}}, {{0.5, 0.74}}, {{0.24, 1.}}, {{-0.42, 1.}}, {{-0.5, 0.42}}, {{-0.34, 0.}}, {{0.12, 0.}}};
    for (size_t i = 0; i < n; i++) {
        double a = FROM(s->w.d, -0.05, 0.05), x = AT_[i].c[0], z = AT_[i].c[1];
        if (fabs(x) == 0.5) z = within(z + a, 0., 1.); else x = within(x + a, -0.5, 0.5);
        PUSH(m, ties, d2(x * w, z * h));
    }
    D2s rim = {0};
    for (size_t i = 0; i < n; i++) {
        D2 a = ties.p[i], b = ties.p[(i + 1) % n], c = d2((a.c[0] + b.c[0]) / 2., (a.c[1] + b.c[1]) / 2.), in = d2(hub.c[0] - c.c[0], hub.c[1] - c.c[1]);
        double by = 0.16;
        D3s l = {0};
        for (size_t k = 0; k < 6; k++) {
            double t = (double)k / 6., q = 4. * t * (1. - t) * by; D2 v = d2(a.c[0] + (b.c[0] - a.c[0]) * t + in.c[0] * q, a.c[1] + (b.c[1] - a.c[1]) * t + in.c[1] * q);
            PUSH(m, l, d3(v.c[0], 0., v.c[1]));
            // The outline the spokes end at lies off the ties.
            PUSH(m, rim, d2(v.c[0] + (hub.c[0] - v.c[0]) * 0.002, v.c[1] + (hub.c[1] - v.c[1]) * 0.002));
        }
        PUSH(m, l, d3(b.c[0], 0., b.c[1]));
        joiner_bar(s, "Silk", l, r * 1.5, 3);
    }
    size_t spokes = p->n > 0 ? p->n * 2 : s->w.level > 1 ? 12 : 21; Reals turn = {0}; D2s ends = {0};
    for (size_t i = 0; i < spokes; i++) {
        double a = TAU64 * ((double)i + FROM(s->w.d, -0.22, 0.22)) / (double)spokes; PUSH(m, turn, a); D2 e = rim_at(rim, hub, d2(cos(a), sin(a))); PUSH(m, ends, e);
        thread(s, d3(hub.c[0], 0., hub.c[1]), d3(e.c[0], 0., e.c[1]), 0.004 * big * (0.3 + old), r, 4);
    }
    // One line that goes round and round, each stretch of it drawn in between two spokes; what an old one has lost is lost in patches.
    size_t round_ = s->w.level > 1 ? 7 : s->w.level > 0 ? 12 : 24; D3s l = {0}; uint32_t seed = folded(p->seed) + 71;
    for (size_t k = 0; k <= round_ * spokes; k++) {
        size_t i = k % spokes; double turns = (double)k / (double)spokes, at = turns < 2.5 ? 0.02 + turns * 0.016 : 0.13 + 0.83 * (turns - 2.5) / most((double)round_ - 2.5, 1.);
        D2 e = ends.p[i], q = d2(hub.c[0] + (e.c[0] - hub.c[0]) * at, hub.c[1] + (e.c[1] - hub.c[1]) * at);
        double there = 0.5 + 0.5 * noise3(q.c[0] / big * 5., q.c[1] / big * 5., 0.5, seed), slack = 0.05 + 0.10 * old;
        bool gone = there < 0.24 + 0.34 * old && at > 0.12;
        if (!gone || l.n) PUSH(m, l, d3(q.c[0], 0.5 * deep * 0.02 * sin(turn.p[i] * 3.), q.c[1]));
        if (gone || k == round_ * spokes) {
            if (l.n > 2) joiner_bar(s, "Silk", l, r * 0.72, 3);
            // Its end hangs loose.
            if (l.n > 2 && gone && old > 0.4 && NEXT(s->w.d) < 0.3) { D3 z = LAST(l); double long_ = FROM(s->w.d, 0.03, 0.10) * big; thread(s, z, d3(z.c[0] + 0.1 * long_, -0.1 * long_, z.c[2] - long_), 0., r * 0.72, 3); }
            l = (D3s){0};
            continue;
        }
        size_t j = (i + 1) % spokes; double after = turns + 0.5 / (double)spokes, mid = after < 2.5 ? 0.02 + after * 0.016 : 0.13 + 0.83 * (after - 2.5) / most((double)round_ - 2.5, 1.);
        D2 f = ends.p[j], g = d2((e.c[0] + f.c[0]) / 2. - hub.c[0], (e.c[1] + f.c[1]) / 2. - hub.c[1]);
        PUSH(m, l, d3(hub.c[0] + g.c[0] * mid * (1. - slack), 0., hub.c[1] + g.c[1] * mid * (1. - slack) - 0.002 * big * old));
    }
    if (p->fill > 0.5 && s->w.level < 2) {
        // Who lives there, head down on the hub.
        double k = within(0.030 * sqrt(big), 0.008, 0.040);
        ON(s, xf_move(d3(hub.c[0], -0.25 * k, hub.c[1]))) {
            for (int part = 0; part < 2; part++) {
                D3s c = {0}; D2s q = {0};
                static const double Z[] = {0., 0.15, 0.5, 0.85, 1.}, R[] = {0.02, 0.62, 1., 0.66, 0.02};
                double z0 = part ? -0.10 : 0., long_ = part ? -0.62 : 0.95, fat = part ? 0.24 : 0.36;
                for (int i = 0; i < 5; i++) { PUSH(m, c, d3(0., 0., k * (z0 + long_ * Z[i]))); PUSH(m, q, d2(2. * k * fat * R[i], 2. * k * fat * R[i])); }
                joiner_limb(s, "Spider", c, q, 1., d3(0., 1., 0.));
            }
            for (int i = 0; i < 8; i++) {
                double side = i % 2 ? 1. : -1., up = 1.15 - 0.72 * (double)(i / 2); double reach = i / 2 == 0 || i / 2 == 3 ? 1.25 : 0.95;
                joiner_bar(s, "Spider", curve_spline(m, ALL3(d3(side * k * 0.16, 0., -0.25 * k), d3(side * k * 0.55, -0.55 * k, k * (up * 0.55 - 0.2)), d3(side * k * 0.95 * reach, 0.05 * k, k * up * 1.05), d3(side * k * 1.15 * reach, 0.22 * k, k * up * 1.5)), false, 4), k * 0.040, 5);
            }
        }
    }
}
/// One tattered sheet over the corner: between a line on one side and a line on the other, slack between them, with threads along it.
static void tatter(Shop *s, D3 a0, D3 a1, D3 b0, D3 b1, double sag, double r, uint32_t seed) {
    Mem *m = s->w.m; size_t nu = shop_seg(s, 18), nv = shop_seg(s, 14); D3Rows rows = {0};
    for (size_t j = 0; j <= nv; j++) {
        double v = (double)j / (double)nv; D3 a = between(a0, a1, v), b = between(b0, b1, v); D3s l = {0};
        for (size_t i = 0; i <= nu; i++) {
            double t = (double)i / (double)nu; D3 q = between(a, b, t);
            q.c[2] -= sag * 4. * t * (1. - t) * (0.5 + 0.9 * v) + 0.10 * sag * (noise3(t * 7., v * 5., 0.3, seed) - 0.5) * t * (1. - t) * 4.;
            PUSH(m, l, q);
        }
        PUSH(m, rows, l);
    }
    joiner_sheet_of(s, "Cobweb", rows);
    size_t many = s->w.level > 0 ? 6 : 22;
    for (size_t k = 0; k < many; k++) {
        double x = FROM(s->w.d, 0., 1.), y = within(x + FROM(s->w.d, -0.3, 0.3), 0., 1.), o = FROM(s->w.d, 0.5, 1.3);
        D3 a = between(a0, a1, x), b = between(b0, b1, y);
        thread(s, a, b, sag * o, r * FROM(s->w.d, 0.6, 1.5), 8);
    }
}
static void corner(Shop *s, const RRoomPiece *p) {
    double w = p->size.c[0], d = p->size.c[1], h = p->size.c[2], big = cbrt(w * d * h), r = (0.0007 + 0.0006 * p->age) * sqrt(most(big, 0.2)); uint32_t seed = folded(p->seed) + 5; Rolls *e = &s->w.d;
    // From the wall behind to the wall beside; from the ceiling to each of them.
    size_t n = upper_n(many_of(round(2. + 3. * p->fill)), 1);
    for (size_t i = 0; i < n; i++) {
        double k = 1. - 0.68 * (double)i / (double)n * FROM(*e, 0.85, 1.1), z = -h * FROM(*e, 0.05, 0.40) * k, low = -h * FROM(*e, 0.55, 0.95) * k, x = w * k * FROM(*e, 0.8, 1.), y = -d * k * FROM(*e, 0.8, 1.), sag = 0.20 * big * k * FROM(*e, 0.6, 1.3);
        switch (i % 3) {
        case 0: tatter(s, d3(x, 0., 0.), d3(x * 0.34, 0., low), d3(0., y, 0.), d3(0., y * 0.34, low * 0.8), sag, r, seed + (uint32_t)i); break;
        case 1: tatter(s, d3(x, y * 0.25, 0.), d3(x * 0.2, y, 0.), d3(x * 0.6, 0., z), d3(0., 0., low), sag * 0.5, r, seed + (uint32_t)i); break;
        default: tatter(s, d3(x * 0.9, 0., z * 0.4), d3(x * 0.1, 0., low), d3(x * 0.2, y * 0.9, 0.), d3(0., y * 0.5, z), sag * 0.6, r, seed + (uint32_t)i); break;
        }
    }
    // Single ones that go right across, and strings of dust that hang.
    size_t many = s->w.level > 0 ? 6 : 14;
    for (size_t i = 0; i < many; i++) {
        double u = FROM(*e, 0.15, 1.), v = FROM(*e, 0.15, 1.), a = FROM(*e, 0., 0.9), b = FROM(*e, 0., 0.9);
        thread(s, d3(w * u, 0., -h * a * (1. - u * 0.7)), d3(0., -d * v, -h * b * (1. - v * 0.7)), 0.08 * big * v, r * 0.8, 8);
    }
    size_t strings = many_of(round((4. + 10. * p->age) * (s->w.level > 0 ? 0.5 : 1.)));
    for (size_t i = 0; i < strings; i++) {
        double t = FROM(*e, 0.12, 0.88), k = FROM(*e, 0.3, 0.95), l = big * FROM(*e, 0.10, 0.34); D3 a = d3(w * k * (1. - t), -d * k * t, -4. * t * (1. - t) * 0.16 * big * k); D3s line = {0};
        for (int j = 0; j <= 5; j++) { double q = (double)j / 5.; PUSH(s->w.m, line, d3(a.c[0] + 0.05 * l * sin(q * 7. + (double)i), a.c[1] + 0.05 * l * cos(q * 6. + (double)i), a.c[2] - l * q)); }
        joiner_bar(s, "Silk", line, r * 1.6, 3);
    }
}
void web_hang(Shop *s, const RRoomPiece *p) { if (IS(p->kind, "web")) wheel(s, p); else corner(s, p); }
