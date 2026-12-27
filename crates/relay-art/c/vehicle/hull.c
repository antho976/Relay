#include "vehicle/hull.h"

static double rise(D2s k, size_t i) { return (AT(k, i + 1).c[1] - AT(k, i).c[1]) / (AT(k, i + 1).c[0] - AT(k, i).c[0]); }
static double slope(D2s k, size_t i) {
    if (i == 0) return rise(k, 0);
    if (i == k.n - 1) return rise(k, k.n - 2);
    double a = rise(k, i - 1), b = rise(k, i);
    return a * b <= 0. ? 0. : 2. * a * b / (a + b);
}
double hull_through(D2s k, double t) {
    size_t n = k.n, i = 0;
    if (t <= AT(k, 0).c[0] || n == 1) return AT(k, 0).c[1];
    if (t >= AT(k, n - 1).c[0]) return AT(k, n - 1).c[1];
    while (i < n - 2 && !(t <= AT(k, i + 1).c[0])) i++;
    double h = AT(k, i + 1).c[0] - AT(k, i).c[0], x = (t - AT(k, i).c[0]) / h, x2 = x * x, x3 = x * x * x;
    return (2. * x3 - 3. * x2 + 1.) * AT(k, i).c[1] + (x3 - 2. * x2 + x) * h * slope(k, i) + (3. * x2 - 2. * x3) * AT(k, i + 1).c[1] + (x3 - x2) * h * slope(k, i + 1);
}

static D2 cut_at(const Hull *k, double t, double v) {
    double a = within(v, 0., 1.) * (PI / 2.), e = 2. / k->full, vee = hull_through(k->vee, t);
    double x = mix(pow(sin(a), e), v, vee) * (1. - k->lean * ease(0.55, 1.05, v) * (1. - vee));
    double lo = hull_through(k->keel, t), hi = hull_through(k->rail, t);
    return d2(hull_through(k->half, t) * x, mix(lo, hi, mix(1. - pow(most(cos(a), 0.), e), v, vee)) + most(v - 1., 0.) * (hi - lo));
}
D3 hull_at(const Hull *k, double t, double v) {
    D2 q = cut_at(k, t, v);
    return d3(q.c[0], mix(hull_through(k->bow, q.c[1]), hull_through(k->stern, q.c[1]), t), q.c[1]);
}
D3 hull_out(const Hull *k, double t, double v) {
    const double e = 2e-3;
    double a = most(t - e, 0.), b = least(t + e, 1.), c = most(v - e, 0.), d = least(v + e, 1.);
    D3 n = dcross(dsub(hull_at(k, b, v), hull_at(k, a, v)), dsub(hull_at(k, t, d), hull_at(k, t, c)));
    return dlen(n) > 1e-12 ? dunit(n) : d3(0., 0., -1.);
}
D3 hull_off(const Hull *k, double t, double v, double o) { return dmad(hull_at(k, t, v), hull_out(k, t, v), o); }
D2 hull_seen(const Hull *k, double y, double z) {
    double a = hull_through(k->bow, z), b = hull_through(k->stern, z), t = within((y - a) / (b - a), 0., 1.), lo = 0., hi = 1.;
    for (int i = 0; i < 40; i++) { double m = (lo + hi) / 2.; if (cut_at(k, t, m).c[1] < z) lo = m; else hi = m; }
    return d2(t, (lo + hi) / 2.);
}
double hull_reach(const Hull *k, double y, double z) { D2 q = hull_seen(k, y, z); return hull_at(k, q.c[0], q.c[1]).c[0]; }

void hull_plank(const Hull *k, Shell *outer, Shell *inner, Along low, Along high, D2 t, size_t n, D2 i, D2 o, double cut) {
    Mem own;
    mem_open(&own);
    Rings rings = {0}, inside = {0};
    for (size_t j = 0; j <= n; j++) {
        double x = mix(t.c[0], t.c[1], (double)j / (double)n), a = low.f(low.of, x), b = high.f(high.of, x);
        double c = cut / most(dlen(dsub(hull_at(k, x, b), hull_at(k, x, a))), 1e-6) * (b - a);
        PUSH(&own, rings, KEPT(&own, D3s, hull_off(k, x, b, i.c[1]), hull_off(k, x, b, o.c[1] - cut * 0.6), hull_off(k, x, b - c, o.c[1]), hull_off(k, x, a + c, o.c[0]), hull_off(k, x, a, o.c[0] - cut * 0.6), hull_off(k, x, a, i.c[0])));
        if (inner) PUSH(&own, inside, KEPT(&own, D3s, hull_off(k, x, a, i.c[0]), hull_off(k, x, b, i.c[1])));
    }
    shell_loft(outer, rings, false, true, true);
    if (inner) shell_loft(inner, inside, false, false, false);
    mem_close(&own);
}
void hull_rib(const Hull *k, Shell *s, double t, D2 v, size_t n, double w, double h, double off) {
    Mem own;
    mem_open(&own);
    Edgeds l = {0};
    for (size_t i = 0; i <= n; i++) { double x = mix(v.c[0], v.c[1], (double)i / (double)n); PUSH(&own, l, ((Edged){hull_off(k, t, x, off), dmul(hull_out(k, t, x), -1.)})); }
    hull_ribbon(s, l, drawn_boxed(&own, -w / 2., 0., w / 2., h, h * 0.2), false);
    mem_close(&own);
}
Edgeds hull_line(Mem *mem, const Hull *k, double v, D2 t, size_t n, double off) {
    Edgeds l = {0};
    for (size_t i = 0; i <= n; i++) { double x = mix(t.c[0], t.c[1], (double)i / (double)n); PUSH(mem, l, ((Edged){hull_off(k, x, v, off), hull_out(k, x, v)})); }
    return l;
}

void hull_ribbon(Shell *s, Edgeds l, D2s o, bool round) {
    size_t n = l.n;
    Mem own;
    mem_open(&own);
    Rings rings = {0};
    for (size_t i = 0; i < n; i++) {
        D3 a = AT(l, round ? (i + n - 1) % n : i ? i - 1 : 0).at, b = AT(l, round ? (i + 1) % n : i + 1 < n ? i + 1 : n - 1).at, out = AT(l, i).out;
        D3 w = dunit(dsub(b, a)), y = dunit(dmad(out, w, -ddot(out, w))), x = dcross(y, w);
        D3s ring = {0};
        for (size_t j = 0; j < o.n; j++) PUSH(&own, ring, dadd(AT(l, i).at, dadd(dmul(x, AT(o, j).c[0]), dmul(y, AT(o, j).c[1]))));
        PUSH(&own, rings, ring);
    }
    if (round) PUSH(&own, rings, AT(rings, 0));
    shell_loft(s, rings, true, !round, !round);
    mem_close(&own);
}
void hull_coil(Shell *s, D3 at, double r, double wire, size_t turns, double seed) {
    Mem own;
    mem_open(&own);
    D3s l = {0};
    for (size_t i = 0; i <= turns * 22; i++) {
        double t = (double)i / 22., a = t * TAU, layer = floor(t / 3.);
        double k = r - fmod(t, 3.) * wire * 1.9 + 0.12 * r * sin(seed + t * 2.3) * 0.5;
        PUSH(&own, l, d3(at.c[0] + k * cos(a), at.c[1] + k * sin(a) * 0.92, at.c[2] + wire + layer * wire * 1.75 + 0.2 * wire * sin(a * 3. + seed)));
    }
    shell_tube(s, l, wire, 6);
    mem_close(&own);
}
