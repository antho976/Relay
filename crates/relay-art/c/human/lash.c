// Whose brows somebody has, and the lashes, which are real. The rest of src/rig/human/growth.rs is in stuff/growth.c.
#include "human/skull.h"
#include "tex/noise.h"

#define TAU_ 6.28318530717958647692528676655900577f
#define PI_ 3.14159265358979323846264338327950288f

/// From beside the nose outward: a man's lies on the bone's edge, level; a woman's a finger over it, arched, highest past the pupil.
BrowLies lash_brow_lies(float masc) {
    static const struct { int k; float her, his; } LINE[5] = {{1, 0.28f, 0.12f}, {2, 0.60f, 0.26f}, {4, 0.98f, 0.42f}, {6, 1.60f, 0.96f}, {7, 1.92f, 1.50f}};
    BrowLies out;
    for (int i = 0; i < 5; i++) out.c[i] = (BrowLie){LINE[i].k, LINE[i].her + (LINE[i].his - LINE[i].her) * withinf(masc, 0.f, 1.f)};
    return out;
}
float lash_brow_full(const HumanRecipe *h) {
    float die = noise_unit(noise_hash(11, 9, 53, human_own(h))) * 2.f - 1.f;
    return (human_own(h) == 0 ? 1.f : 1.f + 0.32f * die) * (1.f - 0.30f * leastf(human_old(h), 1.f));
}
float lash_brow_of(const HumanRecipe *h) {
    float die = noise_unit(noise_hash(7, 9, 53, human_own(h))) * 2.f - 1.f, own = human_own(h) == 0 ? 0.f : 0.26f * die;
    return withinf((float)h->masc * 0.86f + 0.07f + own, 0.f, 1.f) * (1.f - 0.7f * human_young(h));
}

static V3 along(V3s rim, float t) {
    float x = withinf(t, 0.f, 1.f) * (float)(rim.n - 1);
    size_t k = place((double)x);
    k = k < rim.n - 2 ? k : rim.n - 2;
    return lerp(AT(rim, k), AT(rim, k + 1), x - (float)k);
}
typedef struct { V3 root, dir, along; float l, lean, cm, rise, up; } Lash;
static V3 bent(const Lash *a, float x) {
    V3 p = add(a->root, add(mul(a->dir, a->l * x * (1.f - 0.12f * x)), mul(a->along, a->lean * a->cm * x)));
    return v3(p.c[0], p.c[1], p.c[2] + a->rise * a->l * x * x * a->up);
}
/// Tapering and drawn together in twos and threes: `up` and `low` go from the inner corner to the outer, `mid` is the ball's middle.
Rind lash_grown(Mem *m, V3s up, V3s low, V3 mid, float cm, float masc, uint32_t seed, float fine, V3s *with) {
    if (up.n < 2 || low.n < 2) give_up("lashes on a lid with no rim");
    Rind s = {0};
    *with = (V3s){0};
    // Fewer are thicker, so that the line they make is as dark.
    float stout = 1.9f - 0.9f * fine;
    for (int below = 0; below < 2; below++) {
        V3s rim = below ? low : up;
        size_t many = below ? place((double)(26.f * fine)) : 14 + place((double)((38.f - 10.f * masc) * fine));
        float long_ = below ? 0.29f - 0.10f * masc : 0.66f - 0.29f * masc, rise = below ? -1.f : 1.f;
#define DIE(k) (noise_unit(noise_hash((int32_t)i + (below ? 500 : 0), k, 11, seed)) * 2.f - 1.f)
        for (size_t i = 0; i < many; i++) {
            float t = 0.10f + 0.87f * ((float)i + 0.35f * DIE(0)) / (float)((many > 2 ? many : 2) - 1);
            // Neighbours' tips lean to each other.
            float bunch = (float)(i / 3) * 3.f + 1.f;
            Lash a = {.root = along(rim, t), .lean = (bunch - (float)i) * 0.045f + 0.03f * DIE(1), .cm = cm, .rise = rise, .up = below ? 0.18f : 0.70f};
            V3 o = unit(sub(a.root, mid));
            a.along = unit(sub(along(rim, t + 0.03f), along(rim, t - 0.03f)));
            float fan = (t - 0.42f) * 0.95f;
            a.l = cm * long_ * (0.45f + 0.75f * easef(t / 0.55f)) * (1.f - 0.35f * easef((t - 0.88f) / 0.12f)) * (1.f + 0.16f * DIE(2));
            a.dir = unit(add(add(o, mul(a.along, fan)), v3(0.f, 0.f, rise * (below ? 0.35f : -0.10f))));
            V3 at[3] = {add(a.root, mul(o, -0.02f * cm)), bent(&a, 0.45f), bent(&a, 1.f)};
            float thick = cm * stout * (below ? 0.0050f : 0.0082f);
            uint32_t first = (uint32_t)s.at.n;
            for (int k = 0; k < 2; k++) {
                float r = k ? 0.75f : 1.f;
                V3 d = unit(sub(at[k + 1], at[k])), x = unit(cross(d, v3(0.f, 0.f, 1.f))), y = cross(x, d);
                for (int j = 0; j < 3; j++) {
                    float turn = (float)j * TAU_ / 3.f, sn = sinf(turn), cs = cosf(turn);
                    PUSH(m, s.at, add(at[k], add(mul(x, cs * r * thick), mul(y, sn * r * thick))));
                }
            }
            PUSH(m, s.at, at[2]);
            for (int k = 0; k < 7; k++) PUSH(m, *with, a.root);
            for (uint32_t j = 0; j < 3; j++) {
                uint32_t k = (j + 1) % 3;
                PUSH(m, s.tris, ((Tri){{first + j, first + k, first + 3 + k}}));
                PUSH(m, s.tris, ((Tri){{first + j, first + 3 + k, first + 3 + j}}));
                PUSH(m, s.tris, ((Tri){{first + 3 + j, first + 3 + k, first + 6}}));
            }
        }
#undef DIE
    }
    // Their outsides outside.
    if (s.tris.n) {
        V3 c = mul(add(add(AT(s.at, 0), AT(s.at, 1)), AT(s.at, 2)), 1.f / 3.f);
        Tri t = AT(s.tris, 0);
        V3 a = AT(s.at, t.v[0]), b = AT(s.at, t.v[1]), d = AT(s.at, t.v[2]);
        if (dot(cross(sub(b, a), sub(d, a)), sub(a, c)) < 0.f) for (size_t i = 0; i < s.tris.n; i++) { Tri *x = &AT(s.tris, i); uint32_t was = x->v[1]; x->v[1] = x->v[2]; x->v[2] = was; }
    }
    return s;
}
Rind lash_caruncle(Mem *mem, V3 corner, V3 mid, float cm, float fine) {
    Rind s = {0};
    V3 o = unit(sub(corner, mid)), at = add(corner, add(mul(o, -0.07f * cm), v3(0.09f * cm, 0.f, -0.01f * cm)));
    uint32_t n = fine < 0.5f ? 3 : 5, m = fine < 0.5f ? 5 : 8;
    for (uint32_t i = 0; i <= n; i++) for (uint32_t j = 0; j < m; j++) {
        float a = (float)i / (float)n * PI_, b = (float)j / (float)m * TAU_;
        PUSH(mem, s.at, add(at, v3(-cosf(a) * 0.15f * cm, sinf(a) * cosf(b) * 0.08f * cm, sinf(a) * sinf(b) * 0.08f * cm)));
    }
    for (uint32_t i = 0; i < n; i++) for (uint32_t j = 0; j < m; j++) {
        uint32_t a = i * m + j, b = i * m + (j + 1) % m, c = (i + 1) * m + (j + 1) % m, d = (i + 1) * m + j;
        if (i > 0) PUSH(mem, s.tris, ((Tri){{a, b, c}}));
        if (i < n - 1) PUSH(mem, s.tris, ((Tri){{a, c, d}}));
    }
    rind_compact(mem, &s);
    float vol = -0.f;
    for (size_t i = 0; i < s.tris.n; i++) { Tri t = AT(s.tris, i); V3 a = sub(AT(s.at, t.v[0]), at), b = sub(AT(s.at, t.v[1]), at), c = sub(AT(s.at, t.v[2]), at); vol += dot(a, cross(b, c)); }
    if (vol < 0.f) for (size_t i = 0; i < s.tris.n; i++) { Tri *x = &AT(s.tris, i); uint32_t was = x->v[1]; x->v[1] = x->v[2]; x->v[2] = was; }
    return s;
}
