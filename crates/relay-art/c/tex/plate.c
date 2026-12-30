// What is brittle and broke: plates in plates, and the cracks between them. No Rust has it. A net of cells about scattered points, each with a weight of its
// own, so that large and small lie side by side; some are broken again within themselves, and those cracks end at the ones that were there before, as they do
// in paint, glaze and dried mud. A crack is as wide as it is in metres, along all of it: nothing swells where three meet. What is thinner than a pixel is
// fainter, not broader.
#include <float.h>
#include <string.h>
#include "tex/eight.h"
#include "tex/layers.h"

enum { SHARDS = 27, SHARDS8 = (SHARDS + LANES - 1) / LANES };
typedef struct { bool is; int32_t at[3]; uint32_t seed; F8 p[3][SHARDS8], less[SHARDS8]; uint32_t hash[SHARDS8 * LANES]; } Shards;
/// The points of a cell and the 26 round it, counted from it, and how much farther than it is each one reaches.
HOT void shards_of(Shards *s, const int32_t at[3], uint32_t seed, Wrap w) {
    if (s->is && s->seed == seed && s->at[0] == at[0] && s->at[1] == at[1] && s->at[2] == at[2]) return;
    s->is = true;
    s->seed = seed;
    for (int k = 0; k < 3; k++) s->at[k] = at[k];
    float step[3][SHARDS8 * LANES];
    uint32_t end[3][3];
    for (int k = 0; k < 3; k++) for (int e = 0; e < 3; e++) end[k][e] = (uint32_t)around(plus(at[k], e - 1), w.n[k]) * BY[k];
    for (int m = 0; m < SHARDS8 * LANES; m++) {
        const int c[3] = {m % 3, m / 3 % 3, m / 9 % 3};
        // Past the last of them they are nowhere near.
        for (int k = 0; k < 3; k++) step[k][m] = m < SHARDS ? (float)(c[k] - 1) + .06f : 1e4f;
        s->hash[m] = end[0][c[0]] ^ end[1][c[1]] ^ end[2][c[2]] ^ seed * 0x9e3779b9u;
    }
    for (int g = 0; g < SHARDS8; g++) {
        U8 h;
        memcpy(&h, s->hash + g * LANES, sizeof h);
        mix8(&h);
        memcpy(s->hash + g * LANES, &h, sizeof h);
        for (int k = 0; k < 3; k++) {
            F8 b;
            memcpy(&b, step[k] + g * LANES, sizeof b);
            s->p[k][g] = b + .88f * (__builtin_convertvector((I8)(h >> (uint32_t)(k * 10) & 1023), F8) / 1023.f);
        }
        mix8(&h);
        const F8 u = __builtin_convertvector((I8)(h & 1023), F8) / 1023.f;
        s->less[g] = .34f * u * u;
    }
}
/// How much of a pixel at `d` from its middle line a crack `wide_` broad covers.
HOT float covered(float d, float wide_, float px) {
    const float lo = fmost(d - px * .5f, wide_ * -.5f), hi = fleast(d + px * .5f, wide_ * .5f);
    return at_most(at_least(hi - lo, 0.f) / px, 1.f);
}
typedef struct { float own, crack; } Broken;
HOT Broken broken(V3 p, const Brittle *r, Wrap wrap, Shards at[PLATES_MOST]) {
    static const float LOUD[PLATES_MOST] = {.50f, .32f, .18f};
    Broken out = {.5f, 0.f};
    uint32_t seed = r->seed;
    float by = 1.f, inside = 1.f, wide_ = r->wide;
    for (uint32_t l = 0; l < r->levels; l++, by *= 3.f, wide_ *= .6f) {
        const float seen = fwithin(r->size / (by * r->px) * .5f - .75f, 0.f, 1.f);
        if (seen <= 0.f) break;
        float in[3];
        int32_t cell[3];
        Wrap w;
        for (int k = 0; k < 3; k++) {
            const float x = p.c[k] * by, f = floorf(x);
            cell[k] = to_i32(f); in[k] = x - f; w.n[k] = times(wrap.n[k], (int32_t)by);
        }
        Shards *s = &at[l];
        shards_of(s, cell, seed, w);
        float far[SHARDS8 * LANES], off[SHARDS8 * LANES];
        for (int g = 0; g < SHARDS8; g++) {
            F8 d = -s->less[g];
            for (int k = 0; k < 3; k++) { const F8 e = s->p[k][g] - in[k]; d += e * e; }
            memcpy(far + g * LANES, &d, sizeof d);
        }
        int near = 0;
        for (int m = 1; m < SHARDS; m++) if (far[m] < far[near]) near = m;
        // How far the plane between this one and each other is, in metres however the pattern is pulled.
        V3 mid;
        for (int k = 0; k < 3; k++) mid.c[k] = s->p[k][near / LANES][near % LANES];
        for (int g = 0; g < SHARDS8; g++) {
            F8 d, sum = {0};
            memcpy(&d, far + g * LANES, sizeof d);
            for (int k = 0; k < 3; k++) { const F8 e = (s->p[k][g] - mid.c[k]) * (r->by[k] > 0.f ? r->by[k] : 1.f); sum += e * e; }
            // The square of it: a root for the few that are asked for.
            d -= far[near];
            const F8 sq = d * d / (4.f * sum + 1e-20f);
            memcpy(off + g * LANES, &sq, sizeof sq);
        }
        off[near] = FLT_MAX;
        int next = near ? 0 : 1;
        for (int m = 0; m < SHARDS; m++) if (off[m] < off[next]) next = m;
        const uint32_t id = s->hash[near];
        const float edge = sqrtf(off[next]) / by, a = noise_unit(noise_mix(id ^ r->salt)), b = noise_unit(noise_mix(s->hash[next] ^ r->salt));
        const float mixed = a + (b - a) * at_least(.5f - edge / r->px, 0.f);
        out.own += (mixed - .5f) * LOUD[l] * seen * inside;
        const float reach = (wide_ + r->px) * .5f * by;
        if (r->wide > 0.f && edge * by < reach) for (int m = 0; m < SHARDS; m++) {
            if (!(off[m] < reach * reach)) continue;
            const uint32_t pair = noise_mix(id + s->hash[m]);
            // Tangled in one place and none in the next: how many there are goes by where the two lie.
            V3 q;
            for (int k = 0; k < 3; k++) q.c[k] = ((float)cell[k] + (mid.c[k] + s->p[k][m / LANES][m % LANES]) * .5f) / by * (.31f + .5f * (float)l);
            const Wrap none = {{0, 0, 0}};
            const float many = r->share * (wrap.n[0] ? 1.f : fwithin(1.f + 2.6f * noise_smooth(q, r->seed ^ 0x2f1, none), 0.f, 2.f)) - .27f * (float)l;
            if (noise_unit(pair) >= many) continue;
            const float u = noise_unit(noise_mix(pair ^ 0x33)), thins = wrap.n[0] ? 1.f : fwithin(.75f + 1.5f * noise_smooth(v3(p.c[0] * by * 1.7f, p.c[1] * by * 1.7f, p.c[2] * by * 1.7f), pair, none), 0.f, 1.f);
            out.crack = fmost(out.crack, seen * covered(sqrtf(off[m]) / by, wide_ * (.22f + .78f * u * u) * thins, r->px));
        }
        // Some are whole, and what is in the others stops at their edge.
        if (noise_unit(noise_mix(id ^ 0x71)) < .36f) break;
        inside *= at_most(edge / (r->px * .5f), 1.f);
        seed = noise_mix(id ^ 0x5bd1e995u) | 1u;
    }
    return out;
}
HOT void noise_plates_body(V3s p, Brittle r, Wrap w, Floats own, Floats crack) {
    float *o = own.n ? SPAN(own, 0, p.n) : NULL, *c = crack.n ? SPAN(crack, 0, p.n) : NULL;
    r.levels = r.levels > PLATES_MOST ? PLATES_MOST : r.levels;
    r.px = at_least(r.px, 1e-9f);
    if (!c) r.wide = 0.f;
    Shards at[PLATES_MOST];
    for (int l = 0; l < PLATES_MOST; l++) at[l].is = false;
    for (size_t i = 0; i < p.n; i++) {
        const Broken b = broken(p.p[i], &r, w, at);
        if (o) o[i] = b.own;
        if (c) c[i] = b.crack;
    }
}
TWICE(noise_plates, (V3s p, Brittle r, Wrap w, Floats own, Floats crack), (p, r, w, own, crack))
