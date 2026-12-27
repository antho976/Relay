// src/rig/beast/bits.rs in C: what is hard on a beast and has no skin: teeth, claws, horns. Each is a tube along a line, thin at its end. And the
// lock of hair that people have too (human/hair.rs).
#include "beast/work.h"

static void tri(Mem *m, Rind *s, uint32_t a, uint32_t b, uint32_t c) { PUSH(m, s->tris, (Tri){{a, b, c}}); }

/// A tube along `line`, closed at both ends: at each place so wide to the side and so thick toward `over`.
Rind bits_tube(Mem *m, const V3 *line, const Row2 *r, size_t many, V3 over, size_t sides) {
    Rind s = {0};
    if (many < 2) give_up("a tube along no line");
    size_t last = many - 1;
    uint32_t n = (uint32_t)sides, l = (uint32_t)last;
    for (size_t i = 0; i < many; i++) {
        V3 along = unit(sub(line[i < last ? i + 1 : last], line[i ? i - 1 : 0])), up = unit(sub(over, mul(along, dot(over, along)))), out = cross(up, along);
        for (size_t k = 0; k < sides; k++) {
            float a = (float)k / (float)sides * TAU_F, sn = sinf(a), cs = cosf(a);
            PUSH(m, s.at, add(line[i], add(mul(out, cs * r[i].c[0]), mul(up, sn * r[i].c[1]))));
        }
    }
    for (uint32_t i = 0; i < l; i++) for (uint32_t k = 0; k < n; k++) {
        uint32_t a = i * n + k, b = i * n + (k + 1) % n, c = (i + 1) * n + (k + 1) % n, d = (i + 1) * n + k;
        tri(m, &s, a, b, c), tri(m, &s, a, c, d);
    }
    uint32_t a = (uint32_t)s.at.n, b = a + 1;
    PUSH(m, s.at, line[0]);
    PUSH(m, s.at, line[last]);
    for (uint32_t k = 0; k < n; k++) tri(m, &s, a, (k + 1) % n, k), tri(m, &s, b, l * n + k, l * n + (k + 1) % n);
    return s;
}

/// A tooth, a claw or a horn: from `at` along `way`, bent toward `bend` by that share of its length.
Rind bits_spike(Mem *m, V3 at, V3 way, V3 bend, float long_, Row2 r, size_t rows, size_t sides) {
    V3s line = {0};
    struct { Row2 *p; size_t n, cap; } wide = {0};
    for (size_t i = 0; i <= rows; i++) {
        float t = (float)i / (float)rows, k = mostf(1.f - powf(t, 1.6f), 0.04f);
        PUSH(m, line, add(at, add(mul(way, long_ * t), mul(bend, long_ * t * t))));
        PUSH(m, wide, (Row2){{r.c[0] * k, r.c[1] * k}});
    }
    return bits_tube(m, line.p, wide.p, line.n, bend, sides);
}

/// The whiskers of the left side: four rows of stiff hairs in the pad of the upper lip, the hindmost the longest, out and back and hanging a
/// little; and for each point the place its hair stands in.
Rind bits_whiskers(Mem *m, const FleshField *f, const BeastHead *h, uint32_t seed, size_t rows, V3s *roots) {
    Rind s = {0};
    float l = h->long_, whole_ = h->of.whisk * l;
    if (whole_ <= 0.f) return s;
    // In the swollen pad of the upper lip, well over its edge: finer than a match by far, but never so fine that it is gone.
    float from = beast_front(h) - 0.225f, to = beast_front(h) - 0.085f, thick = mostf(0.00055f * l, 0.00016f);
    // Short ones are few.
    bool few = h->of.whisk < 0.3f;
    for (uint32_t row = 0; row < 4; row++) for (uint32_t k = 0; k < (few ? 4 : 5 - row / 2); k++) {
        float own[6];
        for (uint32_t i = 0; i < 6; i++) own[i] = chance(seed ^ 0x3157u, (row * 8 + k) * 4 + i);
        float along = ((float)k + 0.35f * (float)(row % 2)) / (few ? 3.4f : 4.f), t = from + (to - from) * leastf(along, 1.f);
        float u = beast_lips_at(h, t) + (0.040f + 0.021f * (float)row) * (1.f - 0.25f * along) + 0.006f * (own[4] - 0.5f);
        V3 at = flesh_onto(f, beast_head_p(h, beast_side(h, t, u), t, u), 0.003f, 0.05f, 3);
        float long_ = whole_ * (1.f - 0.52f * along) * (0.80f + 0.35f * own[0]) * (row == 0 || row == 3 ? 0.72f : 1.f);
        V3 way = unit(beast_head_way(h, 1.f, -0.30f - 0.45f * own[1], 0.13f * ((float)row - 1.5f) - 0.04f + 0.20f * (own[2] - 0.5f)));
        V3 bend = beast_head_way(h, -0.10f, -0.34f - 0.10f * own[5], -0.14f - 0.20f * own[3]);
        Rind one = bits_spike(m, sub(at, mul(way, 0.012f * l)), way, bend, long_ + 0.012f * l, (Row2){{thick, thick}}, rows, 3);
        for (size_t i = 0; i < one.at.n; i++) PUSH(m, *roots, at);
        bits_join(m, &s, &one);
    }
    return s;
}

void bits_join(Mem *m, Rind *to, const Rind *s) {
    uint32_t n = (uint32_t)to->at.n;
    for (size_t i = 0; i < s->at.n; i++) PUSH(m, to->at, AT(s->at, i));
    for (size_t i = 0; i < s->tris.n; i++) { Tri t = AT(s->tris, i); tri(m, to, t.v[0] + n, t.v[1] + n, t.v[2] + n); }
}

/// A lock of hair: three across, narrow at the root, full in the middle, a point at the end.
Rind bits_lock(Mem *m, const V3 *line, const V3 *out, size_t n, float wide, float thick, bool blunt) {
    Rind s = {0};
    if (n < 2) give_up("a lock along no line");
    for (size_t i = 0; i < n; i++) {
        float t = (float)i / (float)(n - 1);
        V3 along = unit(sub(line[i + 1 < n ? i + 1 : n - 1], line[i ? i - 1 : 0])), across = unit(cross(along, out[i])), up = unit(cross(across, along));
        float full = blunt ? ease(t * 3.f + 0.45f) * (1.f - 0.75f * ease((t - 0.8f) / 0.2f)) : ease(t * 2.6f + 0.4f) * (1.f - powf(mostf((t - 0.35f) / 0.65f, 0.f), 1.6f) * 0.94f);
        float w = wide * 0.5f * full, h = thick * (0.35f + 0.65f * full);
        PUSH(m, s.at, add(line[i], mul(across, w)));
        PUSH(m, s.at, add(line[i], mul(up, h)));
        PUSH(m, s.at, add(line[i], mul(across, -w)));
    }
    uint32_t e = (uint32_t)(n - 1) * 3;
    for (uint32_t i = 0; i < e; i += 3) for (uint32_t k = 0; k < 3; k++) {
        uint32_t a = i + k, b = i + (k + 1) % 3, c = b + 3, d = a + 3;
        tri(m, &s, a, d, c), tri(m, &s, a, c, b);
    }
    tri(m, &s, 0, 1, 2), tri(m, &s, e, e + 2, e + 1);
    float vol = -0.f;
    for (size_t i = 0; i < s.tris.n; i++) {
        V3 p[3];
        for (int k = 0; k < 3; k++) p[k] = sub(AT(s.at, AT(s.tris, i).v[k]), AT(s.at, 0));
        vol += dot(p[0], cross(p[1], p[2]));
    }
    if (vol < 0.f) for (size_t i = 0; i < s.tris.n; i++) { Tri *t = &AT(s.tris, i); uint32_t x = t->v[1]; t->v[1] = t->v[2], t->v[2] = x; }
    return s;
}
