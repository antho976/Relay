// Fences of wire: a net woven of zigzag strands between posts of pipe, with barbed wire over it, or barbed wire alone on stakes.
#include "world/in.h"

/// A wire of three sides through its places, closed at both ends. It runs along one of the axes more than along the others: its sides are across that.
static void wire(Works *w, D3s at, double r) {
    static const double SIDE[3][2] = {{-1., -0.58}, {1., -0.58}, {0., 1.15}};
    Mem *m = w->m; V3Rows rings = {0}; Floats us = {0}, vs = {0};
    if (at.n < 2) return;
    const D3 way = dsub(LAST(at), at.p[0]); int a = 0;
    for (int k = 1; k < 3; k++) if (fabs(way.c[k]) > fabs(way.c[a])) a = k;
    const int x = (a + 1) % 3, y = (a + 2) % 3;
    for (size_t i = 0; i < at.n; i++) {
        V3s row = v3s_of(m, 3);
        for (int k = 0; k < 3; k++) { D3 p = at.p[i]; const int j = way.c[a] > 0. ? 2 - k : k; p.c[x] += SIDE[j][0] * r; p.c[y] += SIDE[j][1] * r; row.p[k] = small(p); }
        PUSH(m, rings, row);
        PUSH(m, us, i ? us.p[i - 1] + (float)dlen(dsub(at.p[i], at.p[i - 1])) : 0.f);
    }
    for (int k = 0; k <= 3; k++) PUSH(m, vs, (float)(2. * r * k));
    Skin *k = mason_part(w, 0);
    skin_rings(m, k, rings.p, rings.n, us, vs, false);
    const D2s flat = D2S(d2(0., 0.), d2(r, 0.), d2(0., r));
    skin_cap(m, k, rings.p[0], flat, false);
    skin_cap(m, k, LAST(rings), flat, true);
    mason_one(w, 0);
}
/// A bar of four corners from `a` to `b`, `half` as thick.
static void bar(Works *w, D3 a, D3 b, D3 side, D3 up) {
    Section s[2]; double us[2] = {0., dlen(dsub(b, a))};
    for (int e = 0; e < 2; e++) for (int k = 0; k < 4; k++) s[e].p[k] = dadd(e ? b : a, dadd(dmul(side, k == 1 || k == 2 ? 1. : -1.), dmul(up, k > 1 ? 1. : -1.)));
    mason_strap(w, 0, (Sections){s, 2, 0}, (Reals){us, 2, 0});
}
/// Barbed wire from `a` to `b`: it hangs a little, and every so often two short ends stand off it.
static void barbed(Works *w, D3 a, D3 b) {
    Mem *m = w->m; const double long_ = dlen(dsub(b, a)), sag = 0.006 * long_ * FROM(w->d, 0.6, 1.4); const size_t n = many_of(most(round(long_ / 0.125), 2.));
    D3s l = {0};
    for (size_t i = 0; i <= n; i++) {
        const double t = (double)i / (double)n; D3 p = dadd(a, dmul(dsub(b, a), t));
        p.c[2] -= sag * 4. * t * (1. - t);
        if (i % (1u << w->level) == 0 || i == n) PUSH(m, l, p);
        const double turn = FROM(w->d, 0., PI64);
        if (i == 0 || i == n || w->level > 1) continue;
        for (int k = 0; k < 2; k++) {
            const double q = turn + (double)k * PI64 * 0.5, s = 0.022; const D3 way = d3(0.35 * s * (k ? 1. : -1.), cos(q) * s, sin(q) * s);
            D3s e = {0};
            PUSH(m, e, dsub(p, way)); PUSH(m, e, dadd(p, way));
            wire(w, e, 0.0015);
        }
    }
    wire(w, l, w->level ? 0.0030 : 0.0023);
}
static D3 stood(const void *of, D3 p) { const D3 *at = of; return dadd(p, *at); }
void wire_fence(Works *w, const RKit *k) {
    Mem *m = w->m; const double lx = k->size.c[0], ly = k->size.c[1], lz = k->size.c[2], r = ly / 2.; const bool net = IS(k->kind, "chainlink"); const size_t bays = many_of(most(round(lx / 2.5), 1.));
    const double arm = net && k->n ? 0.32 : 0.;
    for (size_t i = 0; i <= bays; i++) {
        if (i == bays && !k->end) continue;
        const D3 at = d3(lx * (double)i / (double)bays, 0., 0.);
        // Pipe with a cap on it, or a stake of angle iron.
        if (net) mason_turned(w, 0, D2S(d2(0., 0.), d2(r, 0.), d2(r, lz), d2(r * 1.12, lz), d2(r * 1.12, lz + r * 0.35), d2(r * 0.7, lz + r * 0.75), d2(0., lz + r * 0.9)), 16, (Swell){0}, (Map){stood, &at});
        else {
            mason_block(w, 0, d3(at.c[0] - r, -r, 0.), d3(at.c[0] + r, -r * 0.6, lz), &CUT(r * 0.05, 0., 0., 2, 0.), FLAT_);
            mason_block(w, 0, d3(at.c[0] - r, -r * 0.6, 0.), d3(at.c[0] - r * 0.6, r, lz), &CUT(r * 0.05, 0., 0., 2, 0.), FLAT_);
        }
        const double t = r * 0.42;
        if (arm > 0.) bar(w, d3(at.c[0], 0., lz), d3(at.c[0], -arm * 0.72, lz + arm * 0.72), d3(t, 0., 0.), d3(0., t * 0.4, t * 0.4));
    }
    if (net) {
        // A rail of pipe at the top and a taut wire at the foot hold it.
        const double q = r * 0.45;
        bar(w, d3(0., 0., lz - r), d3(lx, 0., lz - r), d3(0., q, 0.), d3(0., 0., q));
        // From afar a wider net of thicker wire looks the same and has a fraction of the faces.
        const double coarse = w->level == 0 ? 1. : w->level == 1 ? 2. : 3.5, usual = 0.075 * coarse, low = 0.03, high = lz - r * 1.2, thin = 0.0024 * (w->level == 0 ? 1. : w->level == 1 ? 1.5 : 2.2);
        const size_t strands = many_of(most(round(lx / usual), 2.)), rows_ = 2 * many_of(most(round((high - low) / usual), 1.));
        const double wide_ = lx / (double)strands, step = (high - low) / (double)rows_;
        const uint32_t s = folded(k->seed);
        for (size_t i = 0; i < strands; i++) {
            D3s l = {0}; const double x = wide_ * ((double)i + 0.5);
            for (size_t j = 0; j <= rows_; j++) {
                const double z = low + step * (double)j, side = (i + j) % 2 ? 1. : -1., px = within(x + side * wide_ * 0.52, 0., lx);
                // It bellies where it was climbed and leant on, the older the more, and is held at posts, top and foot.
                const double held = sin(PI64 * fract(px / lx * (double)bays)) * sin(PI64 * (z - low) / (high - low)), out = 0.09 * k->age * fabs(held) * (noise3(px * 0.6, 0.3, z * 0.7, s) + 0.2);
                PUSH(m, l, d3(px, side * thin * 1.1 + out, z));
            }
            wire(w, l, thin);
        }
        wire(w, D3S(d3(0., 0., low), d3(lx, 0., low)), 0.002);
    }
    const size_t rows = net ? k->n : k->n ? k->n : 4;
    for (size_t q = 0; q < rows; q++) for (size_t b = 0; b < bays; b++) {
        // On the arms they go out as they go up; on stakes one over another.
        const double t = net ? ((double)q + 1.) / (double)rows * 0.97 : 0., z = net ? lz + arm * 0.72 * t + r * 0.25 : lz * (0.14 + 0.8 * (double)q / (double)upper_n(rows - 1, 1)), y = net ? -arm * 0.72 * t : -r;
        barbed(w, d3(lx * (double)b / (double)bays, y, z), d3(lx * (double)(b + 1) / (double)bays, y, z));
    }
}
