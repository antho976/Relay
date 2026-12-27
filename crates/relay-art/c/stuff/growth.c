#include <float.h>
#include "stuff/growth.h"
#include "tex/noise.h"

static float ease(float x) { x = fwithin(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
static float positive(float x) { return at_least(x, 0.f); }

// ---- the head's skin
static V3 mirrored(V3 q) { return v3(fabsf(q.c[0]), q.c[1], q.c[2]); }
V3 growth_onto(const GrowthGround *g, V3 q) {
    Near n;
    if (!bvh_nearest(&g->tree, mirrored(q), 3.f, &n)) return q;
    return v3(n.at.c[0] * (q.c[0] < 0.f ? -1.f : 1.f), n.at.c[1], n.at.c[2]);
}
V3 growth_out(const GrowthGround *g, V3 q) {
    Near n;
    if (!bvh_nearest(&g->tree, mirrored(q), 3.f, &n)) return v3(0.f, -1.f, 0.f);
    V3 out = AT(g->out, n.tri);
    return v3(out.c[0] * (q.c[0] < 0.f ? -1.f : 1.f), out.c[1], out.c[2]);
}
V3 growth_front(const GrowthGround *g, V3 q) {
    V3 p = q;
    for (int i = 0; i < 14; i++) p = v3(q.c[0], growth_onto(g, p).c[1], q.c[2]);
    return p;
}
static V3 mixed(const Tri3 *t, float u, float v) { return add(mul(t->p[0], 1.f - u - v), add(mul(t->p[1], u), mul(t->p[2], v))); }
GrowthSpots growth_strewn(Mem *m, const GrowthGround *g, float many, uint32_t seed, float (*thick)(V3 q, V3 over)) {
    GrowthSpots out = {0};
    for (size_t i = 0; i < g->tris.n; i++) {
        const Tri3 *t = &AT(g->tris, i), *over = &AT(g->over, i);
        V3 n = AT(g->out, i);
        float area = len(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0]))) / 2.f;
        for (int left = 1; left >= 0; left--) {
            const float side = left ? 1.f : -1.f;
            const uint32_t s = seed + (left ? 0 : 77);
            const int32_t own = (int32_t)(uint32_t)i;
#define DIE(k, c) noise_unit(noise_hash(own, k, c, s))
            for (int32_t k = 0, all = to_i32(area * many + DIE(-1, 0)); k < all; k++) {
                float u = DIE(k, 1), v = DIE(k, 2);
                if (u + v > 1.f) { u = 1.f - u; v = 1.f - v; }
                V3 q = mixed(t, u, v);
                if (!(DIE(k, 3) < thick(q, mixed(over, u, v)))) continue;
                PUSH(m, out, (GrowthSpot){v3(q.c[0] * side, q.c[1], q.c[2]), v3(n.c[0] * side, n.c[1], n.c[2]), plus(times(own, 64), k)});
            }
#undef DIE
        }
    }
    return out;
}

// ---- the brow
/// Its line on the usual head: which share of the way from the lower to the upper loop it lies at, hers and his. A man's lies on the bone's
/// edge, level; a woman's a finger over it, arched, highest past the pupil.
static void brow_line(GrowthGround *g, const GrowthHead *h, int his) {
    static const float LIES[5][2] = {{0.28f, 0.12f}, {0.60f, 0.26f}, {0.98f, 0.42f}, {1.60f, 0.96f}, {1.92f, 1.50f}};
    V3 p[5];
    for (int i = 0; i < 5; i++) p[i] = lerp(h->low[i], h->high[i], LIES[i][0] + (LIES[i][1] - LIES[i][0]) * (float)his);
    // Smooth through its five places.
    for (int i = 0; i <= 32; i++) {
        float x = (float)i / 8.f;
        int k = i / 8 < 3 ? i / 8 : 3;
        V3 a = p[k > 0 ? k - 1 : 0], b = p[k], c = p[k + 1], d = p[k < 3 ? k + 2 : 4], at;
        float u = x - (float)k;
        for (int j = 0; j < 3; j++) at.c[j] = b.c[j] + 0.5f * u * (c.c[j] - a.c[j] + u * (2.f * a.c[j] - 5.f * b.c[j] + 4.f * c.c[j] - d.c[j] + u * (3.f * (b.c[j] - c.c[j]) + d.c[j] - a.c[j])));
        // On the skin itself: the bone bulges between them.
        g->brow[his][i] = growth_onto(g, at);
    }
}
GrowthGround *growth_ground(Mem *m, const GrowthHead *h, unsigned threads) {
    if (h->tris.n != h->over.n) give_up("a head whose skin has not one place over each");
    size_t cap = 0;
    GrowthGround *g = mem_grow(m, NULL, &cap, 1, sizeof *g);
    g->tris = h->tris;
    g->over = h->over;
    SIZED(m, g->out, h->tris.n);
    for (size_t i = 0; i < h->tris.n; i++) { const Tri3 *t = &AT(h->tris, i); AT(g->out, i) = unit(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0]))); }
    g->tree = bvh_new(m, h->tris, threads);
    for (int his = 0; his < 2; his++) brow_line(g, h, his);
    return g;
}
V3 growth_brow_at(const GrowthGround *g, float t, float masc) {
    float x = fwithin(t, 0.f, 1.f) * 32.f;
    size_t k = place((double)x);
    if (k > 31) k = 31;
    V3 her = lerp(g->brow[0][k], g->brow[0][k + 1], x - (float)k), his = lerp(g->brow[1][k], g->brow[1][k + 1], x - (float)k);
    return lerp(her, his, fwithin(masc, 0.f, 1.f));
}
float growth_brow_wide(float t, float masc) {
    return (0.13f + 0.19f * ease(t / 0.28f)) * (1.f - (0.72f - 0.08f * masc) * ease((t - 0.36f) / 0.60f)) * (0.92f + 0.40f * masc);
}
float growth_off_brow(const GrowthGround *g, V3 at_, float masc, float *along) {
    float m = fwithin(masc, 0.f, 1.f), best = FLT_MAX, at = 0.f;
    // A long triangle cuts under the round of the temple by more than a brow is wide there: asked for at the skin over the place.
    V3 q = growth_onto(g, mirrored(at_)), from = lerp(g->brow[0][0], g->brow[1][0], m);
    for (int i = 0; i < 32; i++) {
        V3 to = lerp(g->brow[0][i + 1], g->brow[1][i + 1], m), d = sub(to, from), v = sub(q, from);
        float t = fwithin(dot(v, d) / dot(d, d), 0.f, 1.f), off = len(sub(v, mul(d, t)));
        if (off < best) { best = off; at = ((float)i + t) / 32.f; }
        from = to;
    }
    *along = at;
    return best;
}
float growth_brow(const GrowthGround *g, V3 at_, float masc) {
    if (at_.c[1] > -5.f || at_.c[2] < 0.4f || at_.c[2] > 4.f) return 0.f;
    float at, best = growth_off_brow(g, at_, masc, &at);
    // Closest along its middle, thinning out to its edges and more so at the nose: no edge is drawn.
    return ease((1.25f - best / growth_brow_wide(at, masc)) / 0.85f) * (0.14f + 0.86f * ease(at / 0.30f)) * (1.f - 0.45f * ease((at - 0.72f) / 0.28f));
}

// ---- scalp and beard
/// Between two of a line's points, or the last two past its end.
static const V2 *piece(const V2 *line, int n, float x) {
    int k = 0;
    while (k < n - 2 && !(x < line[k + 1].c[0])) k++;
    return line + k;
}
float growth_hairline(V3 q) {
    // Round the head from the forehead: high in front, in at the temples, down before the ear, over it, and to the nape.
    static const V2 LINE[10] = {{{0.f, 6.9f}}, {{0.35f, 7.0f}}, {{0.62f, 5.8f}}, {{0.85f, 3.8f}}, {{1.12f, 2.4f}}, {{1.30f, -1.2f}}, {{1.55f, 1.8f}}, {{1.95f, -0.6f}}, {{2.4f, -4.4f}}, {{3.2f, -5.6f}}};
    float round = atan2f(fabsf(q.c[0]), 1.f - q.c[1]);
    const V2 *k = piece(LINE, 10, round);
    float t = fwithin((round - k[0].c[0]) / (k[1].c[0] - k[0].c[0]), 0.f, 1.f);
    return q.c[2] - (k[0].c[1] + (k[1].c[1] - k[0].c[1]) * ease(t));
}
float growth_scalp(V3 q, float ear) { return ease(growth_hairline(q) / 2.4f + 0.30f) * (1.f - ease(ear / 0.25f)); }
static float bare(V3 q, V3 at, float r, float much) { return 1.f - much * ease(1.2f - len(sub(q, at)) / r); }
float growth_beard(V3 q, float lip, float ear) {
    static const V2 TOP[8] = {{{0.f, -5.15f}}, {{1.2f, -5.1f}}, {{2.1f, -5.3f}}, {{3.2f, -5.7f}}, {{4.3f, -4.7f}}, {{5.3f, -3.2f}}, {{6.2f, -1.2f}}, {{6.8f, 0.6f}}};
    float x = fabsf(q.c[0]);
    const V2 *k = piece(TOP, 8, x);
    float top = k[0].c[1] + (k[1].c[1] - k[0].c[1]) * fwithin((x - k[0].c[0]) / (k[1].c[0] - k[0].c[0]), 0.f, 1.f);
    float low = -15.4f + positive(q.c[1] + 6.f) * 0.42f, up = ease((top - q.c[2]) / 1.9f + 0.10f);
    V3 at = v3(x, q.c[1], q.c[2]);
    // Bare beside the tuft under the lower lip, thin beside the mouth's corners.
    return up * ease((q.c[2] - low) / 3.4f) * ease((-0.4f - q.c[1]) / 0.9f) * ease((lip - 1.12f) / 0.3f) * (1.f - ease(ear / 0.2f))
        * bare(at, v3(1.15f, -9.6f, -8.6f), 0.8f, 0.75f) * bare(at, v3(3.4f, -8.8f, -7.3f), 0.7f, 0.5f) * bare(at, v3(0.f, -10.f, -5.6f), 0.3f, 0.5f);
}
V3 growth_way(V3 q, bool scalp) {
    if (scalp) {
        // Out from the crown.
        V3 d = sub(q, v3(0.8f, 6.2f, 10.2f));
        return unit(v3(d.c[0], d.c[1], d.c[2] - 0.6f * positive(6.f - q.c[2])));
    }
    float side = q.c[0] < 0.f ? -1.f : 1.f, x = fabsf(q.c[0]);
    // Down and outward beside the nose, down and back on the cheek, forward and up under the jaw.
    float under = ease((-11.1f - q.c[2]) / 1.4f);
    V3 down = unit(v3(0.45f * side * ease((2.4f - x) / 2.f), 0.5f * ease((x - 3.f) / 2.f), -1.f));
    return unit(lerp(down, v3(0.25f * side, -0.8f, 0.35f), under * 0.8f));
}
