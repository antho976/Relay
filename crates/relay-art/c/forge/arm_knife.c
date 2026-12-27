// src/forge/arms/knife.rs in C: daggers of their own kinds, beside those `sword()` makes. Rondel, stiletto, parrying, kris, bowie, karambit.
#include "forge/arm.h"

static const char *const WRAPS[] = {"wood", "leather", "cord", "wire", NULL};
static void make(const RArm *a, ArmMake *o);
const ArmTable arm_dagger = {
    .weapon = "dagger",
    .nums = {{"long", 0.06, 0.6}, {"wide", 0.006, 0.08}, {"thick", 0.002, 0.016}, {"across", 0.01, 0.3}, {"grip", 0.06, 0.2}},
    .words = {{"wrap", WRAPS}},
    .sorts = (const ArmSort[]){
        {"rondel", {"rondelle"}, {0.285, 0.0215, 0.0092, 0.050, 0.110}, {"wood"}},
        {"stiletto", {"misericorde"}, {0.255, 0.0125, 0.0100, 0.074, 0.106}, {"wire"}},
        {"parrying", {"main gauche", "quillon"}, {0.330, 0.0300, 0.0062, 0.150, 0.106}, {"wire"}},
        {"kris", {"wavy", "ritual"}, {0.340, 0.0340, 0.0066, 0.092, 0.112}, {"leather"}},
        {"bowie", {"hunting", "survival"}, {0.250, 0.0420, 0.0056, 0.078, 0.118}, {"wood"}},
        {"karambit", {"claw"}, {0.115, 0.0290, 0.0056, 0.036, 0.100}, {"cord"}},
        {0}},
    .make = make,
};
typedef enum { RONDEL, STILETTO, PARRYING, KRIS, BOWIE, KARAMBIT } Sort;
typedef struct { Sort kind; float length, wide, thick, grip, g, from, rx, ry; } Knife;

static V2 mid_of(const void *of, float u) {
    const Knife *w = of; float bend = 0.f;
    // A claw goes round; the rest go up.
    if (w->kind == KARAMBIT) { float t = u * 1.62f, r = w->length * 0.86f; return v2(-(r - r * cosf(t)) - w->wide * 0.05f, w->g + 0.004f + r * sinf(t)); }
    if (w->kind == KRIS) bend = w->wide * 0.42f * sinf(u * FPI * 6.4f) * ease(u / 0.12f) * (1.f - 0.55f * u);
    return v2(bend - (w->kind == BOWIE ? w->wide * 0.30f : 0.f), w->from + (w->g + w->length - w->from) * u);
}
/// What is left of a breadth from `at` on to its end.
static float past(float u, float at, float rest, float p) { return mostf(1.f - powf(mostf((u - at) / rest, 0.f), p), 0.f); }
static float right_of(const void *of, float u) {
    const Knife *w = of; float b = w->wide;
    switch (w->kind) {
    case RONDEL: case STILETTO: return b * mostf(1.f - powf(u, 1.25f), 0.f);
    case PARRYING: return b * mix(1.f, 0.70f, u) * past(u, 0.72f, 0.28f, 1.8f);
    case KRIS: return b * (1.f + 0.55f * (1.f - ease(u / 0.10f))) * mix(1.f, 0.62f, u) * past(u, 0.76f, 0.24f, 1.7f);
    case BOWIE: return b * 1.30f * mix(0.96f, 1.f, ease(u / 0.5f)) * past(u, 0.62f, 0.38f, 2.0f);
    default: return b * 1.05f * mix(1.f, 0.86f, u) * past(u, 0.35f, 0.65f, 1.9f);
    }
}
static float left_of(const void *of, float u) {
    const Knife *w = of; float b = w->wide;
    // The back dips to a clipped point.
    if (w->kind == BOWIE) { float k = ease((u - 0.62f) / 0.10f); return mostf(b * 0.70f * (1.f - k) + k * (b * 0.34f * (1.f - powf(withinf((u - 0.70f) / 0.30f, 0.f, 1.f), 1.4f))), 0.f); }
    if (w->kind == KARAMBIT) return b * 0.72f * past(u, 0.4f, 0.6f, 1.8f);
    return w->kind == KRIS ? right_of(w, u) * (1.f + 0.30f * (1.f - ease(u / 0.08f))) : right_of(w, u);
}
static float thick_of(const void *of, float u) { const Knife *w = of; return w->thick * mix(1.f, 0.42f, u) * (1.f - 0.75f * powi(u, 8)); }
static V2 center(const void *of, float z) {
    const Knife *w = of; float k = (z + w->g) / w->grip;
    return w->kind == KARAMBIT ? v2(0.006f * sinf(FPI * k) - 0.002f, 0.f) : w->kind == KRIS ? v2(-0.012f * sq(1.f - k) + 0.004f * sinf(FPI * k), 0.f) : w->kind == BOWIE ? v2(-0.004f * sinf(FPI * k * 1.4f), 0.f) : v2(0.f, 0.f);
}
static V2 half(const void *of, float z) {
    const Knife *w = of; float k = withinf((z + w->g) / w->grip, 0.f, 1.f), s;
    switch (w->kind) {
    case RONDEL: s = 0.86f + 0.22f * sinf(FPI * k); break;
    case STILETTO: s = 0.72f + 0.42f * powf(mostf(sinf(FPI * k), 0.f), 1.4f); break;
    case BOWIE: s = 0.90f + 0.12f * sinf(FPI * (k * 1.9f + 0.1f)) + 0.18f * (1.f - ease(k / 0.2f)); break;
    case KRIS: s = 0.86f + 0.16f * sinf(FPI * k) + 0.2f * (1.f - ease(k / 0.22f)); break;
    case KARAMBIT: s = 0.92f + 0.07f * sinf(k * FPI * 5.f); break;
    default: s = 0.88f + 0.16f * sinf(FPI * k);
    }
    return v2(w->rx * s, w->ry * s);
}
static void disc(ArmBody *b, V3 at, V3 up, float r, float h, size_t n) {
    arm_turned(b, at, up, AXIS_X, THE(V2s, v2(0.004f, 0.f), v2(r * 0.62f, 0.0002f), v2(r * 0.70f, h * 0.20f), v2(r * 0.94f, h * 0.18f), v2(r, h * 0.34f), v2(r, h * 0.66f), v2(r * 0.94f, h * 0.82f), v2(r * 0.70f, h * 0.80f), v2(r * 0.62f, h), v2(0.004f, h)), n, 1.f, BY_ANGLE);
}

/// Quillons: straight, turned to the blade, or one each way.
static void quillons(const RArm *a, ArmBody *b, const Knife *w, float across, float top) {
    Mem *m = b->m; Sort kind = w->kind; float curl = kind == PARRYING ? 0.022f : kind == KRIS ? 0.016f : kind == STILETTO ? 0.f : 0.012f, h0 = kind == STILETTO ? 0.0056f : kind == PARRYING ? 0.0068f : 0.0066f, h1 = kind == STILETTO ? 0.0030f : kind == PARRYING ? 0.0040f : 0.0044f; size_t n = arm_many(a, 28, 8);
    V3s l = LINE(n + 1, i, ({ float x = (float)i / (float)n * 2.f - 1.f, k = fabsf(x), way = kind == BOWIE ? signum(x) : 1.f; v3(x * across - (kind == KRIS ? 0.004f : 0.f), 0.f, top + 0.0045f + way * curl * powi(k, 3)); }));
    SWEEP(b, l, AXIS_Y, k, BY_ANGLE, true, ({ float x = fabsf(k * 2.f - 1.f), e = ease(1.f - x * across / (w->wide * 1.4f + 0.004f)), th = mix(mix(h0 * 0.72f, h1 * 0.8f, x), w->thick + 0.0046f, e); arm_boxed(m, th, mix(h0, h1, x), leastf(th, h1) * 0.42f); }));
    // Their ends.
    FOR(float, s, 1.f, -1.f) {
        V3 e = s > 0.f ? LAST(l) : l.p[0]; float r = kind == STILETTO ? 0.0056f : kind == PARRYING ? 0.0068f : 0.0058f; V3 d = unit(v3(s, 0.f, (kind == BOWIE ? s : 1.f) * 3.f * curl / across));
        V2s ball = V2S(v2(0.55f * r, -0.9f * r), v2(0.8f * r, -0.8f * r), v2(0.8f * r, -0.6f * r), v2(0.62f * r, -0.45f * r));
        for (int i = 1; i <= 9; i++) { float t = 0.55f + (FPI - 0.55f) * (float)i / 9.f; PUSH(m, ball, v2(i == 9 ? 0.f : r * sinf(t), r * 0.35f - r * cosf(t))); }
        arm_turned(b, add(e, mul(d, r * 0.4f)), d, AXIS_Y, ball, arm_many(a, 20, 8), 1.f, BY_ANGLE);
    }
    if (kind == PARRYING) {
        // A shell that keeps the knuckles, on one side.
        size_t q = arm_many(a, 24, 8);
        ROD(b, LINE(q + 1, i, ({ float t = FPI * (float)i / (float)q; v3(0.024f * cosf(t), -0.004f - 0.026f * sinf(t), top + 0.0045f); })), arm_many(a, 12, 6), k, 0.0024f + 0.0018f * sinf(FPI * k));
    }
}

static void pommel(const RArm *a, ArmBody *b, const Knife *w, V3 at, float across, size_t n) {
    Mem *m = b->m; float foot = Z(at), rx = w->rx, ry = w->ry; V3 down = v3(0.f, 0.f, -1.f);
    if (w->kind == RONDEL) {
        disc(b, at, down, across * 0.88f, 0.0085f, arm_many(a, 56, 10));
        arm_turned(b, v3(0.f, 0.f, foot - 0.0085f), down, AXIS_X, THE(V2s, v2(0.0052f, 0.f), v2(0.0052f, 0.001f), v2(0.0036f, 0.0032f), v2(0.f, 0.0040f)), arm_many(a, 18, 8), 1.f, BY_ANGLE);
    } else if (w->kind == KARAMBIT) {
        // A ring for a finger, which grows out of the cap.
        float r = 0.0145f, cx = X(at) - 0.002f, cz = foot - r - 0.0042f; size_t q = arm_many(a, 36, 12);
        SWEEP(b, arm_line(m, v3(X(at), 0.f, foot + 0.002f), v3(cx, 0.f, cz + r - 0.001f), 8), AXIS_Y, k, SOFT(0), true, arm_oval(m, mix(ry * 0.98f, 0.0044f, ease(k)), mix(rx * 0.94f, 0.0085f, ease(k)), 0.9f, arm_many(a, 28, 8)));
        SWEEP(b, LINE(q + 1, i, ({ float t = FPI / 2.f + FTAU * (float)i / (float)q; v3(cx + r * cosf(t), 0.f, cz + r * sinf(t)); })), AXIS_Y, k, SOFT(0), false, arm_oval(m, 0.0044f, 0.0036f * (1.f + 0.45f * powi(fabsf(2.f * k - 1.f), 8)), 0.85f, arm_many(a, 14, 6)));
    } else if (w->kind == BOWIE) arm_turned(b, at, down, AXIS_X, THE(V2s, v2(rx * 1.08f, -0.001f), v2(rx * 1.22f, 0.001f), v2(rx * 1.26f, 0.006f), v2(rx * 1.12f, 0.0105f), v2(rx * 0.6f, 0.0125f), v2(0.f, 0.013f)), n, ry / rx, BY_ANGLE);
    else if (w->kind == KRIS) {
        float r = 0.0150f;
        V2s p = V2S(v2(0.72f, 0.f), v2(0.86f, 0.03f), v2(0.86f, 0.14f), v2(0.66f, 0.24f), v2(0.74f, 0.36f), v2(1.f, 0.72f), v2(1.02f, 1.0f), v2(0.84f, 1.34f), v2(0.46f, 1.56f), v2(0.30f, 1.62f));
        arm_turned(b, at, down, AXIS_X, EACH_OF(V2s, x, p, v2(X(x) * r, Y(x) * r)), n, 0.86f, BY_ANGLE);
    } else {
        float r = w->kind == STILETTO ? 0.0098f : 0.0142f;
        V2s p = V2S(v2(0.62f * r, 0.f * r), v2(0.72f * r, 0.02f * r), v2(0.72f * r, 0.16f * r), v2(0.54f * r, 0.28f * r));
        for (int i = 1; i <= 12; i++) { float t = 0.55f + (FPI - 0.55f) * (float)i / 12.f; PUSH(m, p, v2(i == 12 ? 0.f : r * sinf(t), r * 1.10f - r * cosf(t))); }
        arm_turned(b, at, down, AXIS_X, p, n, 1.f, BY_ANGLE);
    }
}

static void make(const RArm *a, ArmMake *o) {
    Mem *m = o->m; Sort kind = (Sort)WHICH(a->kind, "rondel", "stiletto", "parrying", "kris", "bowie", "karambit"); int fine = arm_fine(a); float length = arm_n(a, "long"), broad = arm_n(a, "wide") / 2.f, thick = arm_n(a, "thick") / 2.f, across = arm_n(a, "across") / 2.f, grip = arm_n(a, "grip"), g = grip / 2.f;
    const char *trim = fine == 0 ? "Steel" : "Brass"; size_t n = arm_many(a, 36, 12); bool claw = kind == KARAMBIT, single = kind == BOWIE || claw, round = kind == RONDEL || kind == STILETTO;
    static const float R[6][2] = {{0.0128f, 0.0128f}, {0.0100f, 0.0092f}, {0.0132f, 0.0104f}, {0.0142f, 0.0116f}, {0.0168f, 0.0108f}, {0.0160f, 0.0098f}};
    // The hand's middle is the origin: the blade leaves the guard half a grip over it. It starts inside its guard, whatever its breadth.
    Knife w = {kind, length, broad, thick, grip, g, g + (kind == KRIS ? 0.0055f : 0.0015f), R[kind][0], R[kind][1]};
    arm_leaf(&(ArmLeaf){.mid = mid_of, .left = left_of, .right = right_of, .thick = thick_of, .of = &w, .level = !claw, .ground = kind == BOWIE ? broad * 0.50f : single ? broad * 0.62f : leastf(broad * 0.32f, 0.0045f), .hollow = round ? 0.05f : kind == BOWIE ? 0.95f : 0.6f,
        .has_back = single, .back = 0.80f, .us = arm_along(m, arm_many(a, kind == KRIS ? 96 : 40, 10)), .has_room = fine == 2 && !round, .room = claw ? v2(0.08f, 0.66f) : v2(0.05f, 0.66f), .leaf = single ? 0.60f : 0.66f}, arm_of(o, "Blade"), arm_many(a, 6, 3));

    // ---- its grip
    Stem s = {{center, &w}, {half, &w}, round ? 1.f : 0.86f}; Text wrap = arm_w(a, "wrap"); bool wood = IS(wrap, "wood"), carved = fine == 2 && wood; ArmBody *c = arm_of(o, wood ? "Wood" : "Grip");
    c->held = 0.7f;
    // Carved in a twist.
    STEM(&s, c, arm_steps(m, -g, g, arm_many(a, carved ? 44 : 18, 6)), carved ? arm_many(a, 40, 12) : least_of(n, 28), z, t, carved ? -0.0016f * (ease((z + g) / 0.012f) * ease((g - z) / 0.012f)) * (1.f - powf(mostf(sinf(FPI * euclid(t * 4.f / FTAU + z * 22.f, 1.f)), 0.f), 0.55f)) : 0.f);
    if (!wood) { ArmBody *b = arm_of(o, IS(wrap, "wire") ? "Wire" : "Grip"); b->held = 0.8f; stem_grip(&s, b, v2(-g + 0.007f, g - 0.007f), wrap, arm_d(a)); }
    if (wood && fine < 2) {
        // Pins through it.
        V2s zs = kind == BOWIE ? V2S(v2(-g * 0.62f, 0.f), v2(0.f, 0.f), v2(g * 0.62f, 0.f)) : V2S(v2(-g * 0.45f, 0.f), v2(g * 0.45f, 0.f));
        EACH(V2, z, zs) SIDES(q) arm_turned(arm_of(o, trim), stem_at(&s, X(z), q * FPI / 2.f, 0.f), v3(0.f, q, 0.f), AXIS_X, THE(V2s, v2(0.0034f, -0.002f), v2(0.0034f, 0.0003f), v2(0.0026f, 0.0008f), v2(0.f, 0.0009f)), arm_many(a, 16, 8), 1.f, BY_ANGLE);
    }
    ArmBody *b = arm_of(o, trim);
    FOR(float, z, -g + 0.0035f, g - 0.0035f) { b->held = 0.6f; stem_collar(&s, b, z - 0.0035f, THE(V2s, v2(-0.0006f, 0.f), v2(0.0012f, 0.0003f), v2(0.0020f, 0.0018f), v2(0.0012f, 0.0030f), v2(0.0012f, 0.0040f), v2(0.0020f, 0.0052f), v2(0.0012f, 0.0067f), v2(-0.0006f, 0.0070f)), n, SOFT(0)); }

    // ---- its guard
    b->held = 0.45f;
    if (kind == RONDEL) disc(b, v3(0.f, 0.f, g), AXIS_Z, across, 0.0085f, arm_many(a, 56, 10));
    // A bolster that goes on with the handle's own line.
    else if (claw) stem_collar(&s, b, g - 0.0095f, THE(V2s, v2(-0.0006f, 0.f), v2(0.0013f, 0.0006f), v2(0.0016f, 0.0016f), v2(0.0015f, 0.0070f), v2(0.0004f, 0.0100f), v2(-0.0030f, 0.0118f), v2(-0.0092f, 0.0122f)), n, BY_ANGLE);
    else quillons(a, b, &w, across, g);
    // ---- its pommel
    float foot = -g; V3 at = v3(X(center(&w, foot)), 0.f, foot);
    pommel(a, b, &w, at, across, n);
    if (fine > 0) {
        float z = kind == RONDEL || kind == BOWIE ? foot - 0.0118f : kind == KRIS ? foot - 0.0235f : kind == STILETTO ? foot - 0.0198f : claw ? 1.f : foot - 0.0290f, r = kind == BOWIE ? 0.008f : 0.0056f;
        if (z < 0.f && fine == 2) arm_gem(arm_of(o, "Gem"), v3(X(at), 0.f, z), v3(0.f, 0.f, -1.f), v2(r, r), 0.0046f, true);
        if (!claw && kind != RONDEL) SIDES(q) {
            // The shell of a parrying dagger is where a stone would be.
            if (kind == PARRYING && q < 0.f) continue;
            float y = q * (thick + 0.0044f);
            if (fine == 2) haft_set(o, a, v3(kind == KRIS ? -0.004f : 0.f, y, g + 0.0045f), v3(0.f, q, 0.f), 0.0039f, 0.004f); else arm_dome(arm_of(o, "Steel"), v3(0.f, y, g + 0.0045f), v3(0.f, q, 0.f), 0.0040f, 0.0024f, arm_many(a, 18, 8));
        }
    }
    if (fine == 2) haft_band(arm_of(o, "Brass"), &s, 0.f, a, 2);
    arm_hands(o, false, 0.f);
    V2 e = mid_of(&w, 1.f);
    arm_point(o, "tip", ROOT, v3(X(e), 0.f, Y(e)), NO_AXIS);
}
