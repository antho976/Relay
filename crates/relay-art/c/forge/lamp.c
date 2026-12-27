// src/forge/lamp.rs in C: the glass of a lamp and what holds it.
#include "forge/in.h"

const char *const WICK_MATS[2] = {"Glass", "Brass"};

/// Where a kind is how wide, as shares of its height and its widest.
static V2s swell(Text kind) {
    static V2 TUBE[] = {{{0.f, 0.90f}}, {{0.06f, 0.92f}}, {{0.16f, 1.0f}}, {{0.28f, 0.93f}}, {{0.42f, 0.80f}}, {{0.70f, 0.74f}}, {{1.f, 0.72f}}};
    static V2 GLOBE[] = {{{0.f, 0.60f}}, {{0.05f, 0.68f}}, {{0.18f, 0.88f}}, {{0.34f, 0.98f}}, {{0.50f, 1.0f}}, {{0.66f, 0.98f}}, {{0.82f, 0.88f}}, {{0.95f, 0.68f}}, {{1.f, 0.60f}}};
    static V2 ONION[] = {{{0.f, 0.72f}}, {{0.05f, 0.75f}}, {{0.18f, 0.91f}}, {{0.36f, 1.0f}}, {{0.54f, 0.96f}}, {{0.74f, 0.80f}}, {{0.92f, 0.68f}}, {{1.f, 0.66f}}};
    return IS(kind, "tube") ? (V2s){TUBE, COUNT(TUBE), COUNT(TUBE)} : IS(kind, "globe") ? (V2s){GLOBE, COUNT(GLOBE), COUNT(GLOBE)} : (V2s){ONION, COUNT(ONION), COUNT(ONION)};
}

void wick_lips(const RChimney *c, double out[2]) { V2s s = swell(c->kind); out[0] = (double)Y(s.p[0]) * c->r; out[1] = (double)Y(s.p[s.n - 1]) * c->r; }

static V3s ring_of(Mem *m, float r, float z, size_t n) { return LINE(n, i, ({ float a = (float)i / (float)n * FTAU, s = sinf(a), c = cosf(a); v3(c * r, s * r, z); })); }

/// A bead where the fire drew a lip together.
static V2s bead(Mem *m, float t, float r, float z, bool low) {
    float b = t * 0.95f;
    return LINE2(11, i, ({ float a = low ? 0.7f - (FTAU * 0.5f + 1.4f) * (float)i / 10.f : -0.7f + (FTAU * 0.5f + 1.4f) * (float)i / 10.f; v2(r - t / 2.f + b * cosf(a), z + (low ? b : -b) + b * sinf(a)); }));
}

static V2s cup(Mem *m, float t, float w, float h, float g, float r, float up) {
    float a = r - t * 3.2f, b = r + g;
    V2s of = THE(V2s, v2(a, -w), v2(b, -w), v2(b + w * 0.7f, -w * 0.7f), v2(b + w, 0.f), v2(b + w, h - w), v2(b + w * 1.9f, h - w * 0.2f), v2(b + w * 2.1f, h + w * 0.7f), v2(b + w * 1.5f, h + w * 1.5f), v2(b + w * 0.5f, h + w * 1.4f), v2(b, h + w * 0.6f), v2(b, w * 0.3f), v2(b - w * 0.3f, 0.f), v2(a, 0.f));
    return EACH_OF(V2s, q, of, v2(X(q) - r, Y(q) * up));
}

void wick_parts(const RChimney *c, Loft o[2]) {
    Mem *m = o->m; Loft *glass = &o[0], *brass = &o[1];
    float t = (float)c->thick, high = (float)c->high;
    size_t n = few(spot((float)c->r * FTAU / 0.004f), 48, 128);
    // Its outer side from the lower lip to the upper: out, up.
    V3s sidee = loft_fair(m, EACH_OF(V3s, q, swell(c->kind), v3(Y(q) * (float)c->r, 0.f, X(q) * (float)c->high)), 6);
    V2s side = EACH_OF(V2s, q, sidee, v2(X(q), Z(q)));
    float r0 = X(side.p[0]), r1 = X(LAST(side));
    // Up its outer side, over the upper lip, down inside and round the lower one.
    V2s l = {0};
    for (size_t i = 0; i < side.n; i++) if (Y(side.p[i]) > t * 2.4f && Y(side.p[i]) < high - t * 2.4f) PUSH(m, l, side.p[i]);
    APPEND(l, bead(m, t, r1, high, false));
    for (size_t i = side.n; i-- > 0;) if (Y(side.p[i]) > t * 2.4f && Y(side.p[i]) < high - t * 2.4f) PUSH(m, l, v2(X(side.p[i]) - t, Y(side.p[i])));
    EACH(V2, q, bead(m, t, r0, 0.f, true)) PUSH(m, l, v2(2.f * (r0 - t / 2.f) - X(q), Y(q)));
    // Drawn about half its height, so that the first of it, low on its outer side, tells which way is out.
    loft_hoop(glass, ring_of(m, r0, high / 2.f, n), AXIS_Z, EACH_OF(V2s, q, l, v2(X(q) - r0, Y(q) - high / 2.f)), SMOOTH);
    // The gallery: a cup with a rolled edge, a hair wider than the lip it holds.
    float w = mostf(0.0009f, t * 0.45f), h = withinf(high * 0.05f, 0.005f, 0.014f), g = 0.0006f;
    loft_hoop(brass, ring_of(m, r0, -0.0002f, n), AXIS_Z, cup(m, t, w, h, g, r0, 1.f), PLAIN);
    if (c->cap) loft_hoop(brass, ring_of(m, r1, high + 0.0002f, n), AXIS_Z, cup(m, t, w, h, g, r1, -1.f), PLAIN);
    // Leaves of spring brass, riveted outside the cup: each leans on the glass and turns out again at its tip.
    float leaf = w * 0.7f, reach = withinf(high * 0.16f, 0.010f, 0.036f);
    for (uint32_t i = 0; i < c->prongs; i++) {
        float a = ((float)i + 0.5f) / (float)c->prongs * FTAU, s = sinf(a), k0 = cosf(a), foot = r0 + g + w * 2.1f + leaf;
        V3s line = LINE(13, j, ({
            float x = (float)j / 12.f, z = h * 0.12f + (h * 0.88f + reach) * x;
            size_t k = few(PARTED(side.n, y, Y(side.p[y]) <= z), 1, side.n - 1); V2 p = side.p[k - 1], q = side.p[k];
            float near = X(p) + (X(q) - X(p)) * withinf((z - Y(p)) / mostf(Y(q) - Y(p), 1e-6f), 0.f, 1.f) + leaf * 0.55f;
            // Straight out of the cup, in to the glass at three quarters, away from it at the tip.
            float e = eased((x - 0.30f) / 0.45f), r = mostf(foot + (near - foot) * e, near) + leastf(0.0032f, reach * 0.16f) * sq(mostf((x - 0.80f) / 0.20f, 0.f));
            v3(k0 * r, s * r, z); }));
        float wide = withinf(r0 * 0.16f, 0.003f, 0.012f); V3 out = v3(k0, s, 0.f);
        BAND(brass, line, LINE(13, j, out), leaf, true, u, wide * (1.f - 0.45f * u));
        join_rivet(brass, add(AT(line, 2), mul(out, leaf / 2.f)), out, wide * 0.2f, true);
    }
}
