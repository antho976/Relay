// A bare foot: a round heel with the tendon running into it from above, an arch on the inner side, a back that falls in one line through the
// knuckles into the toes, five toes from an arc over the ball, the small ones curled and pressed together, and their nails. Metres on a
// foot 26.5 cm long; x is outward, y to the back, z up from the floor.
#include "human/make.h"

/// Each toe from the ball out: its joints and the middle of its end; the big one has a joint fewer.
static const V3 TOES[5][4] = {
    {{{-0.0294f, -0.0980f, 0.0185f}}, {{-0.0298f, -0.1180f, 0.0165f}}, {{-0.0292f, -0.1365f, 0.0142f}}, {{-0.0270f, -0.1600f, 0.0112f}}},
    {{{-0.0070f, -0.1000f, 0.0182f}}, {{-0.0078f, -0.1290f, 0.0196f}}, {{-0.0074f, -0.1490f, 0.0136f}}, {{-0.0072f, -0.1600f, 0.0086f}}},
    {{{0.0096f, -0.0940f, 0.0168f}}, {{0.0092f, -0.1200f, 0.0182f}}, {{0.0088f, -0.1385f, 0.0126f}}, {{0.0084f, -0.1490f, 0.0082f}}},
    {{{0.0246f, -0.0840f, 0.0154f}}, {{0.0254f, -0.1080f, 0.0168f}}, {{0.0244f, -0.1250f, 0.0118f}}, {{0.0232f, -0.1345f, 0.0079f}}},
    {{{0.0384f, -0.0700f, 0.0140f}}, {{0.0402f, -0.0920f, 0.0150f}}, {{0.0384f, -0.1070f, 0.0108f}}, {{0.0362f, -0.1150f, 0.0076f}}},
};
/// Half as wide as each is, at those places. Two neighbours lie in each other by a millimetre all along: where they came apart and met again
/// there was a slot thinner than the skin's own triangles, and torn teeth stood in it.
static const float WIDE[5][4] = {{0.0142f, 0.0127f, 0.0146f, 0.0136f}, {0.0094f, 0.0091f, 0.0086f, 0.0086f}, {0.0090f, 0.0089f, 0.0085f, 0.0084f}, {0.0087f, 0.0085f, 0.0082f, 0.0082f}, {0.0090f, 0.0084f, 0.0080f, 0.0080f}};

/// How large a foot is beside one 26.5 cm long.
float foot_size(const HumanRecipe *h, SkelBones b, float s) {
    return (float)h->feet * (s * 0.5f + 0.5f * len(sub(body_bone(b, "ball_l"), body_bone(b, "foot_l"))) / 0.145f) * (0.93f + 0.1f * (float)h->masc);
}
V3 foot_place(const FootFrame *f, V3 p) { return v3(f->ankle.c[0] + p.c[0] * f->k, f->ankle.c[1] + (p.c[1] - 0.03f) * f->k, p.c[2] * f->k); }
/// The frame of a foot put together of round shapes.
static FootFrame drawn(const HumanRecipe *h, SkelBones b, float s) {
    FootFrame f = {.ankle = body_bone(b, "foot_l"), .k = foot_size(h, b, s)};
    for (int i = 0; i < 5; i++) for (int n = 0; n < 4; n++) f.toes[i][n] = foot_place(&f, TOES[i][n]);
    return f;
}
FootFrame foot_frame(Mem *m, const HumanRecipe *h, SkelBones b, float s, unsigned threads) {
    FootFrame f = drawn(h, b, s);
    if (body_moulded(h)) { Mould o = mould_new(m, h, b, threads); memcpy(f.toes, o.toes, sizeof f.toes); }
    return f;
}
Nails foot_nails(Mem *m, const HumanRecipe *h, SkelBones b, unsigned threads) {
    static const float OWN[3][5] = {{0.65f, 0.64f, 0.64f, 0.64f, 0.64f}, {0.0071f, 0.0040f, 0.0037f, 0.0036f, 0.0031f}, {0.0080f, 0.0044f, 0.0041f, 0.0037f, 0.0030f}};
    static const float DRAWN[3][5] = {{0.74f, 0.72f, 0.72f, 0.72f, 0.72f}, {0.0094f, 0.0052f, 0.0049f, 0.0046f, 0.0041f}, {0.0088f, 0.0046f, 0.0042f, 0.0038f, 0.0031f}};
    FootFrame f = foot_frame(m, h, b, body_scale(b), threads);
    Nails o;
    for (int i = 0; i < 5; i++) {
        const V3 *t = f.toes[i];
        V3 way = unit(sub(t[3], t[2])), up = v3(0.f, 0.f, 1.f);
        const float (*k)[5] = body_moulded(h) ? OWN : DRAWN;
        o.c[i] = (Nail){lerp(t[2], t[3], k[0][i]), way, unit(sub(up, mul(way, dot(up, way)))), k[1][i] * f.k, k[2][i] * f.k};
    }
    return o;
}
/// How much bone and cord show.
static float bony_of(const HumanRecipe *h) {
    float fat = ((float)least(h->weight, 1.6) - 0.5f) * 2.f, lean = mostf(1.f - 2.f * (float)h->weight, 0.f);
    return withinf((0.30f + 0.25f * (float)h->masc + 0.45f * lean + 0.35f * human_old(h) + 0.20f * (float)h->muscle) * (1.f - 0.75f * human_young(h)) - 0.35f * mostf(fat, 0.f), 0.05f, 1.4f);
}
#define COUNT(a) (sizeof(a) / sizeof *(a))
#define AT3(x, y, z) foot_place(&f, v3(x, y, z))
#define V(x, y, z) v3((x) * k, (y) * k, (z) * k)
static const D3 STRAIGHT = {{0., 0., 0.}};

/// What shows through a modelled foot's skin: the ankle's two bones, the inner higher and further forward, broad under it, the hollows
/// behind them, and the cords that lift the toes, which fan out of the ankle and fade before the knuckles.
void foot_shows(BodyMake *m, const HumanRecipe *h, SkelBones b, float s, const OnBody *on) {
    FootFrame f = foot_frame(m->m, h, b, s, m->threads);
    float k = f.k, bony = bony_of(h);
    body_raise(m, on_body(on, AT3(-0.045f, 0.0200f, 0.0840f)), V(0.021f, 0.022f, 0.026f), STRAIGHT, (0.0014f + 0.0030f * bony) * k, true);
    body_raise(m, on_body(on, AT3(0.045f, 0.0350f, 0.0700f)), V(0.021f, 0.020f, 0.026f), STRAIGHT, (0.0020f + 0.0040f * bony) * k, true);
    body_raise(m, on_body(on, AT3(-0.030f, 0.0560f, 0.0860f)), V(0.017f, 0.015f, 0.036f), STRAIGHT, -(0.0010f + 0.0016f * bony) * k, true);
    body_raise(m, on_body(on, AT3(0.030f, 0.0610f, 0.0780f)), V(0.017f, 0.015f, 0.036f), STRAIGHT, -(0.0010f + 0.0016f * bony) * k, true);
    static const float HIGH[4] = {0.0026f, 0.0014f, 0.0012f, 0.0008f};
    for (int i = 0; i < 4; i++) {
        V3 from = AT3(-0.0130f + 0.0068f * (float)i, -0.0260f + 0.0025f * (float)i, 0.085f), to = add(f.toes[i][0], v3(0.f, 0.004f * k, 0.03f * k)), line[8];
        for (int n = 0; n < 8; n++) line[n] = on_body(on, lerp(from, to, (float)n / 7.f));
        for (int n = 0; n < 7; n++) {
            float t = ((float)n + 0.5f) / 7.f, up = easef((t - 0.05f) / 0.4f) * (1.f - easef((t - 0.62f) / 0.38f));
            body_ridge(m, &line[n], 2, (i ? 0.0056f : 0.0068f) * k, HIGH[i] * bony * up * k, true);
        }
    }
}

/// One of the columns of a foot's middle. By place: y, how far it reaches out and in, up and down.
static void column(BodyMake *m, const FootFrame *f, float soft, const float (*rows)[5], size_t n, float end, float melt) {
    float k = f->k;
    RingList rings = {0};
    for (size_t i = 0; i < n; i++) {
        float y = rows[i][0], x0 = rows[i][1], x1 = rows[i][2], z0 = rows[i][3], z1 = rows[i][4];
        // Its widest is nearer the ground than its top.
        float x = (x0 + x1) / 2.f, z = z0 + (z1 - z0) * 0.42f;
        PUSH(m->m, rings, (Ring){(rows[0][0] - y) * k, {(x1 - x) * k * soft, (x - x0) * k * soft, (z1 - z) * k, (z - z0) * k}, {x * k, z * k}, 2.15f});
    }
    body_put(m, as_limb(limb_new(m->m, foot_place(f, v3(0.f, rows[0][0], 0.f)), v3(0.f, -1.f, 0.f), v3(1.f, 0.f, 0.f), rings, (float[]){end * k, end * k})), flesh_join(melt * k), true);
}
typedef struct { float l, k, soft; const float *w; const float (*tall)[2]; } Toe;
static Ring toe_ring(const Toe *o, float t, int a, float by) {
    float w = o->w[a], k = o->k;
    return (Ring){t * o->l, {w * o->tall[a][0] * k * by, w * o->tall[a][1] * k * by, w * k * by * o->soft, w * k * by * o->soft}, {0.f, 0.f}, 2.2f};
}
static V3 between_toes(const FootFrame *f, int i, int j, float t, float down) {
    V3 p = lerp(lerp(TOES[i][j], TOES[i][j + 1], t), lerp(TOES[i + 1][j], TOES[i + 1][j + 1], t), 0.5f);
    return foot_place(f, v3(p.c[0], p.c[1], p.c[2] - down));
}
void foot_flesh(BodyMake *m, const HumanRecipe *h, SkelBones b, float s) {
    FootFrame f = drawn(h, b, s);
    float k = f.k, fat = ((float)least(h->weight, 1.6) - 0.5f) * 2.f, bony = bony_of(h), soft = 1.f + 0.04f * mostf(fat, -0.5f) + 0.05f * human_young(h);
    // The heel: a round pad that stands out behind the leg, and the tendon down into it.
    body_egg(m, AT3(0.001f, 0.0520f, 0.0310f), V(0.0315f, 0.0375f, 0.0320f), STRAIGHT, 0.024f * k, true);
    body_egg(m, AT3(0.001f, 0.0480f, 0.0120f), V(0.0300f, 0.0328f, 0.0140f), STRAIGHT, 0.022f * k, true);
    body_bar(m, AT3(0.001f, 0.0400f, 0.2050f), AT3(0.001f, 0.0600f, 0.1050f), 0.0100f * k, 0.0085f * k, 0.020f * k, true);
    body_bar(m, AT3(0.001f, 0.0600f, 0.1050f), AT3(0.001f, 0.0740f, 0.0500f), 0.0085f * k, 0.0110f * k, 0.017f * k, true);
    // Its middle in three columns from the heel to the ball, each one smooth outline: the inner one, highest and hollow under it, runs into
    // the great toe; the outer one lies low along the ground.
    static const float INNER[7][5] = {{0.0420f, -0.0270f, 0.0160f, 0.0100f, 0.0820f}, {0.0100f, -0.0272f, 0.0160f, 0.0165f, 0.0800f}, {-0.0200f, -0.0290f, 0.0120f, 0.0165f, 0.0695f}, {-0.0480f, -0.0345f, 0.0040f, 0.0105f, 0.0535f}, {-0.0750f, -0.0425f, -0.0030f, 0.0020f, 0.0405f}, {-0.0980f, -0.0452f, -0.0070f, 0.0012f, 0.0315f}, {-0.1180f, -0.0432f, -0.0140f, 0.0020f, 0.0272f}};
    static const float MIDDLE[7][5] = {{0.0420f, -0.0140f, 0.0200f, 0.0080f, 0.0800f}, {0.0100f, -0.0130f, 0.0190f, 0.0110f, 0.0770f}, {-0.0200f, -0.0140f, 0.0200f, 0.0100f, 0.0655f}, {-0.0480f, -0.0145f, 0.0210f, 0.0060f, 0.0505f}, {-0.0750f, -0.0140f, 0.0215f, 0.0020f, 0.0380f}, {-0.0980f, -0.0130f, 0.0200f, 0.0015f, 0.0285f}, {-0.1120f, -0.0110f, 0.0150f, 0.0025f, 0.0235f}};
    static const float OUTER[6][5] = {{0.0480f, -0.0060f, 0.0290f, 0.0020f, 0.0560f}, {0.0150f, -0.0040f, 0.0335f, 0.0010f, 0.0510f}, {-0.0150f, 0.0000f, 0.0380f, 0.0008f, 0.0420f}, {-0.0450f, 0.0060f, 0.0432f, 0.0010f, 0.0320f}, {-0.0680f, 0.0110f, 0.0470f, 0.0015f, 0.0262f}, {-0.0840f, 0.0150f, 0.0460f, 0.0025f, 0.0212f}};
    column(m, &f, soft, INNER, 7, 0.012f, 0.018f);
    column(m, &f, soft, MIDDLE, 7, 0.012f, 0.018f);
    column(m, &f, soft, OUTER, 6, 0.014f, 0.016f);
    // The outer edge lies on the ground from the heel to the little toe, spread a little by the weight on it.
    body_egg(m, AT3(0.0265f, -0.0180f, 0.0095f), V(0.0165f, 0.0620f, 0.0096f), STRAIGHT, 0.012f * k, true);
    // The shin comes down into it in one hollow line, over the tendon that lifts the foot.
    body_bar(m, AT3(-0.0010f, 0.0170f, 0.1500f), AT3(-0.0060f, 0.0060f, 0.0930f), 0.0190f * k * soft, 0.0205f * k * soft, 0.026f * k, true);
    body_bar(m, AT3(-0.0060f, 0.0060f, 0.0930f), AT3(-0.0100f, -0.0180f, 0.0560f), 0.0205f * k * soft, 0.0190f * k * soft, 0.030f * k, true);
    // The pads of the ball it stands on.
    body_egg(m, AT3(-0.0262f, -0.0920f, 0.0135f), V(0.0190f, 0.0260f, 0.0138f), STRAIGHT, 0.014f * k, true);
    body_egg(m, AT3(0.0040f, -0.0900f, 0.0115f), V(0.0260f, 0.0200f, 0.0115f), STRAIGHT, 0.014f * k, true);
    body_egg(m, AT3(0.0305f, -0.0700f, 0.0115f), V(0.0165f, 0.0260f, 0.0115f), STRAIGHT, 0.014f * k, true);
    // The flesh between the toes' roots, which lets go of them half way to their first joint; and lower down between them as far as their
    // ends: they lie against each other, and what parts them is a groove, not a slot. A coarse net cannot hold a cleft between two toes:
    // they part further out on it.
    bool few = h->tris <= 20000;
    for (int i = 0; i < 4; i++) {
        float far = i ? 0.62f : 0.40f, low = few ? (i ? 0.0086f : 0.0112f) : (i ? 0.0080f : 0.0084f);
#define MID(j, t, down) between_toes(&f, i, j, t, down)
        body_bar(m, MID(0, -0.25f, 0.0030f), MID(0, far, 0.0040f), 0.0118f * k, 0.0072f * k, 0.010f * k, true);
        body_bar(m, MID(0, far, low), MID(1, 0.7f, low), (few ? 0.0056f : 0.0050f) * k, (few ? 0.0046f : 0.0044f) * k, 0.004f * k, true);
        body_bar(m, MID(1, 0.7f, low), MID(2, 0.25f, low - 0.0020f), 0.0046f * k, 0.0034f * k, 0.003f * k, true);
    }
    // ---- the toes: each swells at its joint and ends in a pad. How thick against how wide, above its line and under it.
    static const float BIG[4][2] = {{0.92f, 0.95f}, {0.99f, 1.00f}, {0.80f, 0.92f}, {0.54f, 0.86f}}, SMALL[4][2] = {{1.00f, 0.95f}, {1.02f, 0.95f}, {0.92f, 1.02f}, {0.62f, 1.00f}};
    for (int i = 0; i < 5; i++) {
        bool big = i == 0;
        const V3 *p = f.toes[i];
        for (int n = 0; n < 3; n++) {
            V3 way = unit(sub(p[n + 1], p[n]));
            Toe o = {len(sub(p[n + 1], p[n])), k, soft, WIDE[i], big ? BIG : SMALL};
            bool last = n == 2;
            RingList rings = {0};
            PUSH(m->m, rings, toe_ring(&o, -0.12f, n, 1.f));
            PUSH(m->m, rings, toe_ring(&o, 0.08f, n, 1.f));
            if (!last) {
                Ring r = toe_ring(&o, 0.5f, n, 1.f), x = toe_ring(&o, 0.f, n, 0.5f), y = toe_ring(&o, 0.f, n + 1, 0.5f);
                for (int j = 0; j < 4; j++) r.r[j] = (x.r[j] + y.r[j]) * (big ? 0.97f : 0.98f);
                PUSH(m->m, rings, r);
            }
            PUSH(m->m, rings, toe_ring(&o, last ? 0.70f : 0.92f, n + 1, 1.f));
            PUSH(m->m, rings, toe_ring(&o, last ? 0.95f : 1.10f, n + 1, last ? 0.98f : 1.f));
            float ends[2] = {0.006f * k, last ? WIDE[i][3] * (big ? 0.80f : 0.92f) * k : 0.006f * k};
            body_put(m, as_limb(limb_new(m->m, p[n], way, v3(0.f, -0.12f, 1.f), rings, ends)), flesh_join((n ? 0.0016f : big ? 0.012f : 0.010f) * k), true);
        }
        // Skin gathered on the bent joint.
        if (!big) body_raise(m, add(p[1], v3(0.f, 0.f, 0.0072f * k)), V(0.0078f, 0.0085f, 0.0065f), STRAIGHT, (0.0004f + 0.0009f * bony) * k, true);
    }
    if (m->joins) return;
    // The cords that lift the toes, from the middle of the ankle through the knuckles, on the skin as it is so far. A net too coarse for them
    // has a hint of them only: whole they are in the fine one its picture is baked from.
    Fleshes now = {0};
    for (size_t i = 0; i < m->pieces.n; i++) PUSH(m->m, now, AT(m->pieces, i));
    FleshField so_far = flesh_field(m->m, now, m->threads);
    float clear = h->tris > 60000 || few ? 1.f : 0.7f;
    static const float CORD[4] = {0.0046f, 0.0032f, 0.0028f, 0.0022f};
    for (int i = 0; i < 4; i++) {
        float from[2] = {-0.0130f + 0.0068f * (float)i, -0.0260f + 0.0025f * (float)i}, to[2] = {TOES[i][0].c[0], TOES[i][0].c[1] - 0.012f};
        V3 line[10];
        for (int n = 0; n < 10; n++) {
            float t = (float)n / 9.f, x = from[0] + (to[0] - from[0]) * t, y = from[1] + (to[1] - from[1]) * t, lo = 0.012f, hi = 0.078f;
            for (int c = 0; c < 14; c++) { float z = (lo + hi) / 2.f; if (flesh_at(&so_far, AT3(x, y, z)) < 0.f) lo = z; else hi = z; }
            line[n] = AT3(x, y, lo);
        }
        // They come up out of the ankle, where they lie side by side in one sheath.
        for (int n = 0; n < 9; n++) {
            float t = ((float)n + 0.5f) / 9.f, up = easef((t - 0.02f) / 0.34f) * (1.f - 0.45f * easef((t - 0.72f) / 0.28f));
            body_ridge(m, &line[n], 2, (i ? 0.0062f : 0.0072f) * k, (0.0003f + CORD[i] * bony * (0.7f + 0.3f * (float)h->masc)) * clear * up * k, true);
        }
    }
    // The hollow of the arch, the bone at its top, and the one half way down the outer edge.
    body_raise(m, AT3(-0.0300f, -0.0120f, 0.0100f), V(0.024f, 0.050f, 0.022f), STRAIGHT, -0.0065f * (1.f - 0.25f * mostf(fat, 0.f)) * k, true);
    body_raise(m, AT3(-0.0330f, -0.0030f, 0.0400f), V(0.012f, 0.016f, 0.013f), STRAIGHT, 0.0022f * bony * k, true);
    body_raise(m, AT3(0.0400f, -0.0080f, 0.0200f), V(0.011f, 0.015f, 0.012f), STRAIGHT, 0.0020f * bony * k, true);
    body_raise(m, AT3(-0.0430f, -0.0940f, 0.0190f), V(0.012f, 0.026f, 0.016f), STRAIGHT, 0.0015f * bony * k, true);
    // The ankle's two bones, the inner higher and further forward, with hollows behind them.
    body_raise(m, AT3(-0.0310f, 0.0200f, 0.0850f), V(0.021f, 0.022f, 0.026f), STRAIGHT, (0.0046f + 0.0032f * bony) * k, true);
    body_raise(m, AT3(0.0330f, 0.0330f, 0.0700f), V(0.020f, 0.019f, 0.024f), STRAIGHT, (0.0088f + 0.0050f * bony) * k, true);
    body_raise(m, AT3(-0.024f, 0.0550f, 0.0900f), V(0.019f, 0.017f, 0.040f), STRAIGHT, -(0.0036f + 0.0022f * bony) * k, true);
    body_raise(m, AT3(0.024f, 0.0590f, 0.0850f), V(0.019f, 0.017f, 0.040f), STRAIGHT, -(0.0036f + 0.0022f * bony) * k, true);
}
