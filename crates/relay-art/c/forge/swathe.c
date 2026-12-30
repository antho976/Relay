// What is wound: a strip of leather, tape or cloth round a grip with its turns over one another, cord round a pole, and a sheet rolled up on itself,
// each layer of it there at its ends.
#include "forge/belay.h"

/// No straight thing is: a slow swing between -1 and 1.
static float sway(float x) { return 0.6f * sinf(x * 2.1f + 0.7f) + 0.4f * sinf(x * 5.3f + 2.1f); }

/// How far the skin is from the middle line, by place along it and by angle.
typedef struct { Mem *m; V3 a, w, x, y; float long_; size_t n; Floats r; } Core;
enum { ROUND = 48 };
static float skin_at(const Core *c, float along, float angle) {
    const float f = withinf(along / c->long_, 0.f, 1.f) * (float)(c->n - 1), g = euclid(angle / FTAU, 1.f) * (float)ROUND; const size_t i = few(spot(f), 0, c->n - 2), j = few(spot(g), 0, ROUND - 1), k = (j + 1) % ROUND; const float u = f - (float)i, v = g - (float)j;
    #define R(a, b) AT(c->r, (a) * ROUND + (b))
    return (R(i, j) * (1.f - v) + R(i, k) * v) * (1.f - u) + (R(i + 1, j) * (1.f - v) + R(i + 1, k) * v) * u;
    #undef R
}
static V3 round_at(const Core *c, float along, float angle, float r) { return add(mad(c->a, c->w, along), add(mul(c->x, cosf(angle) * r), mul(c->y, sinf(angle) * r))); }
static Why cored(Mem *m, V3 a, V3 b, const Bvh *g, Core *out) {
    const V3 d = sub(b, a); Core c = {.m = m, .a = a, .long_ = len(d), .w = unit(d)}; c.x = unit(cross(c.w, fabsf(Z(c.w)) < 0.9f ? AXIS_Z : AXIS_X)); c.y = cross(c.w, c.x);
    c.n = few(spot(ceilf(c.long_ / 0.004f)) + 1, 6, 120); Floats first = {0};
    for (size_t i = 0; i < c.n; i++) for (int j = 0; j < 12; j++) {
        const float t = c.long_ * withinf((float)i / (float)(c.n - 1), 0.002f, 0.998f), q = (float)j / 12.f * FTAU; Hit h; const V3 o = round_at(&c, t, q, 0.f), w = sub(round_at(&c, t, q, 1.f), o);
        if (bvh_ray(g, o, w, 2.f, &h)) PUSH(m, first, h.t);
    }
    if (first.n < c.n * 6) return "between a and b there is nothing to wind it round: both are in the middle of the grip or the pole, a at its one end and b at the other";
    loft_sort(first);
    const float far = AT(first, first.n / 2) * 1.7f + 0.008f;
    for (size_t i = 0; i < c.n; i++) {
        const float t = c.long_ * withinf((float)i / (float)(c.n - 1), 0.002f, 0.998f); float last = AT(first, first.n / 2);
        for (int j = 0; j < ROUND; j++) { const float q = (float)j / (float)ROUND * FTAU; Hit h; const V3 o = round_at(&c, t, q, far), w = sub(round_at(&c, t, q, 0.f), o); if (bvh_ray(g, o, unit(w), far, &h)) last = far - h.t; PUSH(m, c.r, last); }
    }
    // Drawn taut it does not go into a groove: over its own breadth round, no lower than between its neighbours.
    for (int k = 0; k < 40; k++) for (size_t i = 0; i < c.n; i++) for (size_t j = 0; j < ROUND; j++) { const float *r = c.r.p + i * ROUND, p = r[(j + ROUND - 1) % ROUND], q = r[(j + 1) % ROUND], chord = 2.f * p * q * cosf(FTAU / (float)ROUND) / mostf(p + q, 1e-6f); if (chord > r[j]) c.r.p[i * ROUND + j] = chord; }
    *out = c;
    return NULL;
}

void swathe_names(const RSwathe *w, const char *out[4]) {
    for (int i = 0; i < 4; i++) out[i] = NULL;
    out[0] = IS(w->of, "cord") ? "Cord" : IS(w->of, "leather") ? "Wrap" : IS(w->of, "tape") ? "Tape" : "Cloth";
    if (w->bound) out[2] = "Thread";
}

Why swathe_round(Loft o[4], const RSwathe *w, const Bvh *g) {
    Mem *m = o->m; const V3 a = v3((float)w->a.c[0], (float)w->a.c[1], (float)w->a.c[2]), b = v3((float)w->b.c[0], (float)w->b.c[1], (float)w->b.c[2]); Core c; Why why = cored(m, a, b, g, &c);
    if (why) return why;
    const float t = (float)w->thick, wide = (float)w->wide, h = wide / 2.f; float mean = 0.f; for (size_t i = 0; i < c.r.n; i++) mean += c.r.p[i] / (float)c.r.n;
    const size_t each = few(spot(ceilf(FPI / acosf(1.f - leastf(0.00012f / mean, 0.1f)))), 20, 64);
    if (IS(w->of, "cord")) {
        // Turn beside turn; its first end goes in under all of them and its last is drawn through beneath the last few.
        const float r = t / 2.f, step = t * 1.03f; const float turns = floorf((c.long_ - t) / step); if (turns < 2.f) return solid_why(m, "from a to b there is room for %.0f turns of a cord %.1f mm thick: at least 2", (double)mostf(turns, 0.f), (double)(t * 1000.f));
        const size_t n = few(spot(turns * (float)each), 8, 6000); V3s l = {0}, u = {0};
        for (size_t i = 0; i <= n; i++) {
            const float k = (float)i / (float)n * turns, q = k * FTAU, x = r + k * step, in = eased((leastf(k, turns - k)) / 0.16f); const float high = skin_at(&c, x, q) + r * (2.f * in - 1.f) + 0.00004f;
            PUSH(m, l, round_at(&c, x, q, high)); PUSH(m, u, sub(round_at(&c, x, q, 1.f), round_at(&c, x, q, 0.f)));
        }
        hitch_bar(&o[0], (Laid){.p = l, .n = u}, r, 0.f);
        return NULL;
    }
    const float step = wide * (1.f - (float)w->lap), from = h - step, to = c.long_ - h + step * 1.02f, turns = (to - from) / step; if (turns < 1.2f) return solid_why(m, "from a to b is %.0f mm, and a strip %.0f mm wide goes round it %.1f times: a narrower one", (double)(c.long_ * 1000.f), (double)(wide * 1000.f), (double)mostf(turns, 0.f));
    const size_t n = few(spot(ceilf(turns * (float)each)), 12, 5000); const float e = t * 0.35f; Rows rings = {0};
    // Across it: its two edges, and where it steps down off the turn below it.
    Floats across = {0}; PUSH(m, across, -h); PUSH(m, across, -h + e); PUSH(m, across, -h + t * 1.6f);
    for (int k = 1; k < 5; k++) { const float edge = h - (float)k * step; if (edge > -h + t * 3.f && edge < h) { PUSH(m, across, edge - t * 0.2f); PUSH(m, across, edge + t * 1.1f); PUSH(m, across, edge + t * 2.6f); } }
    PUSH(m, across, h * 0.45f); PUSH(m, across, h - t * 1.6f); PUSH(m, across, h - e); PUSH(m, across, h);
    loft_sort(across);
    const float broad = leastf(0.007f, wide * 0.4f);
    for (size_t i = 0; i <= n; i++) {
        const float k = (float)i / (float)n * turns, q = k * FTAU, mid = from + k * step; V3s ring = {0};
        // The last of it goes in under the turn before.
        const float last = 1.f - 0.88f * eased((k - turns + 0.12f) / 0.12f), slack = 0.10f * t * sway(k * 1.7f);
        for (int face = 0; face < 2; face++) for (size_t j = 0; j < across.n; j++) {
            const float y = across.p[face ? across.n - 1 - j : j], x = mid + y; float under = 0.f;
            for (int p = 1; p < 6; p++) if (k - (float)p > -0.02f) under += 1.f - eased((y - (h - (float)p * step) + t * 0.2f) / (t * 1.3f));
            // Its edges are thinner: it was pared there.
            const float rim = 1.f - 0.45f * eased((fabsf(y) - h + t * 1.6f) / (t * 1.6f)), end = leastf(x, c.long_ - x);
            // Thread draws it in; what would go past its end is cut there.
            const float drawn = w->bound ? eased((end - broad - 0.0012f) / 0.004f) : 1.f, cut = mostf(end, 0.f) + leastf(end, 0.f) * 0.02f, put = x < c.long_ - x ? cut : c.long_ - cut;
            const float high = skin_at(&c, put, q) + (under * t * 0.92f * (0.25f + 0.75f * drawn) + (face ? 0.02f * t : t * rim) + slack * drawn) * last + (face ? 0.f : 0.0001f);
            PUSH(m, ring, round_at(&c, put, q, high));
        }
        PUSH(m, rings, ring);
    }
    ROUND_AGAIN(rings);
    loft_rings(&o[0], rings, true, false, PLAIN);
    loft_cap(&o[0], rings.p[0], unit(sub(rings.p[0].p[0], rings.p[1].p[0])), PLAIN); loft_cap(&o[0], LAST(rings), unit(sub(LAST(rings).p[0], rings.p[rings.n - 2].p[0])), PLAIN);
    if (w->bound) for (int end = 0; end < 2; end++) {
        const float r = 0.0005f, at = end ? c.long_ - broad - 0.0012f : 0.0012f; const int many = (int)few(spot(broad / (r * 2.f)), 3, 12); const size_t cuts = (size_t)many * 32; V3s l = {0}, u = {0};
        for (size_t i = 0; i <= cuts; i++) { const float k = (float)i / (float)cuts, q = k * (float)many * FTAU, x = at + k * broad; PUSH(m, l, round_at(&c, x, q, skin_at(&c, x, q) + t * 1.12f + r * 0.7f)); PUSH(m, u, sub(round_at(&c, x, q, 1.f), round_at(&c, x, q, 0.f))); }
        hitch_bar(&o[2], (Laid){.p = l, .n = u}, r, 0.f);
    }
    return NULL;
}

void swathe_roll(Loft *k, const RRolled *s) {
    Mem *m = k->m; const float t = (float)s->thick, big = (float)s->r, h = (float)s->wide / 2.f, loose = (float)s->loose, gap = t * (1.02f + 0.55f * loose), start = mostf(t * 0.62f, leastf(0.004f, big * 0.15f)); const uint32_t seed = s->seed;
    const float turns = mostf((big - t / 2.f - start) / gap, 1.f); Floats xs = {0};
    // Along it: close at its ends and where it is tied.
    PUSH(m, xs, -h); PUSH(m, xs, -h + t * 0.5f); PUSH(m, xs, -h * 0.86f); PUSH(m, xs, -h * 0.5f); PUSH(m, xs, 0.f); PUSH(m, xs, h * 0.5f); PUSH(m, xs, h * 0.86f); PUSH(m, xs, h - t * 0.5f); PUSH(m, xs, h);
    for (size_t i = 0; i < s->ties.n; i++) for (int j = -4; j <= 4; j++) { const float x = (float)s->ties.p[i] + (float)j * mostf(big * 0.11f, 0.004f); if (fabsf(x) < h - t) PUSH(m, xs, x); }
    loft_sort(xs);
    { Floats o = {0}; for (size_t i = 0; i < xs.n; i++) if (!o.n || xs.p[i] - LAST(o) > t * 0.2f) PUSH(m, o, xs.p[i]); xs = o; }
    const size_t each = few(fit_steps(big) / 2, 28, 56), n = few(spot(turns * (float)each), 24, 2400); Rows rings = {0};
    for (size_t i = 0; i <= n; i++) {
        const float q = (float)i / (float)n * turns, a = -q * FTAU + FPI * 0.35f + turns * FTAU; V3s ring = {0};
        // Each layer stands out at the ends by its own bit, and the free edge of the last lifts off a little.
        const float free_ = eased((q - turns + 0.14f) / 0.14f) * t * (0.25f + 0.9f * loose);
        const int32_t turn = (int32_t)q; const float u = q - (float)turn, out0 = lucky(turn, 1, 0, seed) * (1.f - eased(u)) + lucky(turn + 1, 1, 0, seed) * eased(u), out1 = lucky(turn, 2, 0, seed) * (1.f - eased(u)) + lucky(turn + 1, 2, 0, seed) * eased(u);
        for (int face = 0; face < 2; face++) for (size_t j = 0; j < xs.n; j++) {
            const float x0 = xs.p[face ? xs.n - 1 - j : j], end = eased((fabsf(x0) - h * 0.80f) / (h * 0.2f)), shift = (x0 < 0.f ? 0.5f - out0 : out1 - 0.5f) * t * (0.5f + 2.2f * loose), x = x0 + shift * end; float held = 0.f;
            for (size_t p = 0; p < s->ties.n; p++) { const float d = (x0 - (float)s->ties.p[p]) / mostf(big * 0.22f, 0.008f); held = mostf(held, expf(-d * d)); }
            const float own = sway(a * 0.7f + x * 9.f + (float)turn * 3.1f) * t * 0.22f * loose * end; const float edge = fabsf(x0) > h - t * 0.25f ? 0.30f : 0.5f;
            float r = start + q * gap + own + free_ * (1.f - held); r *= 1.f - held * leastf(0.10f, t * 1.6f / big);
            r += (face ? -edge : edge) * t;
            const float y = cosf(a) * r; float z = sinf(a) * r;
            // It lies on something: flatter below.
            if (z < -big * 0.80f) z = -big * 0.80f + (z + big * 0.80f) * 0.35f;
            PUSH(m, ring, v3(x, y, z));
        }
        PUSH(m, rings, ring);
    }
    loft_rings(k, rings, true, false, PLAIN);
    loft_cap(k, AT(rings, 0), unit(sub(AT(AT(rings, 0), 0), AT(AT(rings, 1), 0))), PLAIN); loft_cap(k, LAST(rings), unit(sub(AT(LAST(rings), 0), AT(AT(rings, rings.n - 2), 0))), PLAIN);
}
