// src/forge/charm.rs in C: small things that hang. A tassel under its bead, a medallion with a crescent below it and chains with stars at
// their ends. Each hangs from its origin, down z, its face to -y.
#include "forge/in.h"

size_t charm_mats(const RCharm *c, const char *const **out) {
    static const char *const TASSEL[] = {"Thread", "Bead"};
    bool tassel = IS(c->kind, "tassel");
    *out = tassel ? TASSEL : THORN_MATS;
    return !tassel && IS(c->gem, "none") ? 1 : 2;
}

/// All of one that is drawn with x right, y up and z out, as it hangs.
static void hang(Loft *to, const Loft *of, V3 at) { ADD(to, of, p, add(at, v3(X(p), -Z(p), Y(p)))); }

static void ball(Loft *k, V3 at, float r, size_t n) {
    Mem *m = k->m;
    loft_turned(k, at, AXIS_Z, AXIS_X, LINE2(n / 2 + 1, i, ({ float a = (float)i / (float)(n / 2) * FPI, s = sinf(a), c = cosf(a); v2(s * r, -c * r); })), n, 1.f, SMOOTH);
}

/// One link in the plane of `x` or across it, its middle at `at`.
static void link_at(Loft *k, V3 at, float r, bool across) {
    Mem *m = k->m;
    V3s line = LINE(10, i, ({ float a = (float)i / 10.f * FTAU, s = sinf(a), c = cosf(a), x = c * r * 0.7f; add(at, across ? v3(0.f, x, s * r) : v3(x, 0.f, s * r)); }));
    loft_hoop(k, line, across ? AXIS_X : AXIS_Y, LINE2(5, i, ({ float a = (float)i / 5.f * FTAU, s = sinf(a), c = cosf(a); v2(c * r * 0.26f, s * r * 0.26f); })), SMOOTH);
}

/// A chain straight down from `at`, so long; where it ends.
static V3 chain(Loft *k, V3 at, float length, float r) {
    float step = r * 1.5f; size_t n = most_of(spot(length / step), 1);
    for (size_t i = 0; i < n; i++) link_at(k, add(at, v3(0.f, 0.f, -step * ((float)i + 0.5f))), r, i % 2 == 1);
    return add(at, v3(0.f, 0.f, -step * (float)n));
}

static V3s threads_at(Mem *m, size_t n, float r, float length, float x, float k, float z, float deep) {
    // One stands out, the next lies back, and no two end alike.
    return LINE(n, i, ({ float a = (float)i / (float)n * FTAU, g = 1.f - deep * (float)(i % 2), q = r * k * g; v3(cosf(a) * q, sinf(a) * q, z - (x > 0.99f ? length * 0.025f * (float)((i * 7) % 5) / 4.f : 0.f)); }));
}

/// A cord, a bead, a bound head, and a skirt of threads that opens a little.
static void tassel(const RCharm *c, Loft o[2]) {
    Mem *m = o->m;
    float l = (float)c->size, r = l * 0.095f; size_t n = most_of(spot(30.f * (float)c->fine), 16) / 2 * 2;
    BAR(&o[0], V3S(v3(0.f, 0.f, l * 0.02f), v3(0.f, 0.f, -l * 0.1f), v3(0.f, 0.f, -l * 0.3f)), 6, t, l * 0.012f);
    ball(&o[1], v3(0.f, 0.f, -l * 0.1f - r * 0.9f), r * 0.95f, 14);
    float top = -l * 0.1f - r * 1.7f, length = l + top, from = top - r * 1.55f;
    #define RING(x, k, z, deep) threads_at(m, n, r, length, x, k, z, deep)
    Rows rings = KEPT(Rows, RING(0.f, 0.05f, top, 0.f), RING(0.f, 0.62f, top - r * 0.12f, 0.05f), RING(0.f, 0.86f, top - r * 0.5f, 0.08f), RING(0.f, 0.8f, top - r * 0.95f, 0.1f), RING(0.f, 0.62f, top - r * 1.2f, 0.1f));
    for (int i = 0; i <= 8; i++) { float x = (float)i / 8.f; PUSH(m, rings, RING(x, 0.68f + 0.42f * powf(x, 0.6f), from - (from + l) * x, 0.16f + 0.12f * x)); }
    PUSH(m, rings, RING(0.f, 0.12f, -l + length * 0.05f, 0.f));
    #undef RING
    ROUND_AGAIN(rings);
    loft_rings(&o[0], rings, true, false, PLAIN);
    // The thread that binds its neck.
    for (int j = 0; j < 3; j++) {
        float z = top - r * (1.13f + 0.138f * (float)j);
        loft_hoop(&o[1], LINE(16, i, ({ float a = (float)i / 16.f * FTAU, s = sinf(a), c2 = cosf(a); v3(c2 * r * 0.68f, s * r * 0.68f, z); })), AXIS_Z,
            LINE2(6, i, ({ float a = (float)i / 6.f * FTAU, s = sinf(a), c2 = cosf(a); v2(c2 * r * 0.075f, s * r * 0.075f); })), SMOOTH);
    }
}

void charm_parts(const RCharm *c, Loft o[2]) {
    if (IS(c->kind, "tassel")) { tassel(c, o); return; }
    Mem *m = o->m; Loft *metal = &o[0];
    float l = (float)c->size, f = (float)c->fine, r = l * 0.5f, wire = withinf(l * 0.045f, 0.0012f, 0.004f), hook = r * 0.42f; double rd = (double)r;
    // From two short chains, side by side, to its rim.
    FOR(float, x, -0.5f, 0.5f) chain(metal, v3(x * r, 0.f, 0.f), hook, wire);
    V3 mid = v3(0.f, 0.f, -hook - r * 0.9f); size_t n = most_of(spot(44.f * f), 24); Loft disc = loft_new(m), own = loft_new(m);
    #define RING(k, z) LINE(n, i, ({ float a = (float)i / (float)n * FTAU, s = sinf(a), c2 = cosf(a); v3(c2 * r * (k), s * r * (k), (z) * r); }))
    loft_rings(&disc, KEPT(Rows, RING(0.02f, -0.06f), RING(0.94f, -0.05f), RING(1.f, 0.f), RING(0.99f, 0.09f), RING(0.93f, 0.135f), RING(0.86f, 0.09f), RING(0.83f, 0.035f), RING(0.62f, 0.05f), RING(0.6f, 0.09f), RING(0.56f, 0.1f), RING(0.52f, 0.06f), RING(0.02f, 0.09f)), true, true, PLAIN);
    // A star on it, of eight, and a stone in that or a boss.
    for (int i = 0; i < 8; i++) {
        RHornBlade b = thorn_new(W("spike"), rd * (i % 2 ? 0.5 : 0.8));
        b.turn = 45. * (double)i; b.wide = rd * 0.24; b.high = rd * 0.12; b.lift = (D2){{0., 0.}}; b.bend = 0.; b.at = d3(0., 0., rd * 0.05); b.fine = 0.7;
        thorn_onto(&b, &disc);
    }
    if (IS(c->gem, "none")) loft_rings(&disc, KEPT(Rows, RING(0.17f, 0.05f), RING(0.16f, 0.16f), RING(0.1f, 0.22f), RING(0.01f, 0.24f)), true, false, SMOOTH);
    else thorn_gem(c->gem, r * 0.2f, v3(0.f, 0.f, r * 0.12f), &disc, &own, 0.9f);
    #undef RING
    hang(metal, &disc, mid);
    hang(&o[1], &own, mid);
    float low = -r * 0.9f;
    if (c->crescent) {
        // Its horns up on either side of the rim.
        Loft moon = loft_new(m); double q = rd * 1.24; RHornBlade b = thorn_new(W("crescent"), rd * 3.);
        b.wide = rd * 0.42; b.high = rd * 0.12;
        b.spine = MANY_OF(D3s, 17, i, ({ double a = drad(200. + 140. * (double)i / 16.); d3(q * cos(a), q * sin(a) * 1.02 - rd * 0.2, 0.); }));
        thorn_onto(&b, &moon);
        hang(metal, &moon, mid);
        low = -r * 1.62f;
    }
    for (uint32_t i = 0; i < c->chains; i++) {
        float x = c->chains > 1 ? (float)i / (float)(c->chains - 1) * 2.f - 1.f : 0.f;
        V3 from = add(mid, v3(x * r * 0.62f, 0.f, low + (c->crescent ? r * 0.34f * x * x : -r * 0.02f + r * 0.24f * x * x)));
        // The middle one hangs the lowest.
        V3 end = chain(metal, from, (float)c->drop * (1.f - 0.38f * fabsf(x)), wire * 0.8f); double size = (double)l * 0.15; Loft star = loft_new(m);
        for (int k = 0; k < 4; k++) {
            RHornBlade b = thorn_new(W("spike"), size * (k == 2 ? 1.7 : 1.));
            b.turn = 90. * (double)k; b.wide = size * 0.42; b.high = size * 0.2; b.lift = (D2){{0., 0.}}; b.bend = 0.; b.fine = 0.6;
            thorn_onto(&b, &star);
        }
        hang(metal, &star, add(end, v3(0.f, 0.f, -(float)size * 0.9f)));
    }
}
