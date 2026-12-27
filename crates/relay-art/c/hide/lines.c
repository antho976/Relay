// src/hide/lines.rs in C, and `lumps` of src/rig/human/roll.rs, which it is alone to need here.
#include "hide/hide.h"
#include "hide/in.h"

static const float MM = 1e-3f;

/// An arc across a limb: `at` on its bone, `axis` along it, bowed `bow` metres along it at its ends.
static V3s arc(Mem *m, const HideLines *l, V3 at, V3 axis, V3 front, float half, float bow) {
    V3 side = cross(axis, front);
    V3s out = {0};
    for (int i = 0; i <= 8; i++) {
        float t = (float)i / 8.f * 2.f - 1.f, a = t * to_radians(half);
        HideFoot f;
        if (hide_out(l->g, on(at, axis, bow * t * t), add(mul(front, cosf(a)), mul(side, sinf(a))), 0.14f * l->g->s, &f)) PUSH(m, out, f.at);
    }
    return out;
}
/// Puts a line down, with its depth and width in millimetres of a man of 1.8 m, less deep where it is not wanted.
static void put(Mem *m, const HideLines *l, HideStrokes *out, HideLine line, V3s at, float wide, float deep) {
    deep = deep * l->much;
    // Cut deeper than it is wide a line is a slit, not a fold: what does not fit in goes into its width.
    if ((line == HIDE_LINE_CREASE || line == HIDE_LINE_FOLD) && deep > 0.55f * wide) {
        float k = leastf(sqrtf(deep / (0.55f * wide)), 1.9f);
        deep = leastf(deep / k, 0.55f * wide * k);
        wide = wide * k;
    }
    if (at.n < 3 || deep < 0.012f) return;
    uint32_t seed = l->seed * 31 + (uint32_t)out->n;
    float own = 0.75f + 0.5f * chance(seed, 77), k = MM * l->g->s;
    HideStroke s = hide_stroke(m, line, hide_smooth(m, at, 3), wide * k, deep * k * own, seed);
    if (l->at.n) {
        bool any = false;
        for (size_t i = 0; i < s.at.n; i++) {
            HideFoot f;
            HideHung hang;
            float by = 0.f;
            if (hide_near(l->g, AT(s.at, i), 0.01f, &f)) { hide_hang(l->g, &f, &hang); by = hide_most(l->at, l->g, &f, &hang); }
            AT(s.deep, i) *= by;
            any = any || !(AT(s.deep, i) < 1e-5f);
        }
        if (!any) return;
    }
    PUSH(m, *out, s);
}
/// Several arcs over a joint, at places along the bone in millimetres; how: how wide, how deep and how bowed.
typedef struct { float size, deep, bow; } Fold;
static void over(Mem *m, const HideLines *l, HideStrokes *out, const char *bone, const char *s, V3 front, const float *at, size_t n, float half, Fold how) {
    const HideBone *b = hide_bone_of(l->g, bone, s);
    if (!b) return;
    // An ankle's lie between the ways of the shin and of the foot.
    const HideBone *c = !strcmp(bone, "foot_") ? hide_bone_of(l->g, "calf_", s) : NULL;
    V3 axis = c ? unit(add(b->axis, mul(c->axis, 1.6f))) : b->axis;
    front = flat(front, axis);
    float mid = (at[0] + at[n - 1]) / 2.f;
    uint32_t seed = l->seed ^ (uint32_t)(strlen(bone) + strlen(s));
    for (size_t i = 0; i < n; i++) {
        float own[4];
        for (uint32_t k = 0; k < 4; k++) own[k] = chance(seed, k + (uint32_t)i * 7) - 0.5f;
        // Those in the middle of a joint are the longest and the deepest.
        float o = at[i], off = fabsf((o - mid) / mostf(fabsf(at[n - 1] - at[0]), 1.f));
        float wide = half * (1.f - 0.5f * off) * (1.f + 0.3f * own[1]), turn = to_radians(wide * 0.2f * own[2]);
        V3 f = add(mul(front, cosf(turn)), mul(cross(axis, front), sinf(turn)));
        V3s line = arc(m, l, on(b->at, axis, o * MM * l->g->s), axis, f, wide, signf(o - mid) * how.bow * MM * l->g->s * (0.6f + off));
        put(m, l, out, HIDE_LINE_CREASE, line, how.size * (1.f + 0.4f * own[3]), how.deep * (1.f - 0.5f * off));
    }
}
#define OVER(bone, front, half, size, deep, bow, ...) do { const float at_[] = {__VA_ARGS__}; over(m, l, out, bone, s, front, at_, sizeof at_ / sizeof *at_, half, (Fold){size, deep, bow}); } while (0)

/// The three lines of a palm.
static void palm(Mem *m, const HideLines *l, HideStrokes *out, const char *s, V3 back) {
    const HideBone *h = hide_bone_of(l->g, "hand_", s), *i = hide_bone_of(l->g, "index_01_", s), *p = hide_bone_of(l->g, "pinky_01_", s);
    if (!h || !i || !p) return;
    // Along the palm from the wrist, and across it from the first finger to the last.
    V3 up = sub(mul(add(i->at, p->at), 0.5f), h->at), across = sub(p->at, i->at);
    static const struct { size_t n; float at[5][2], wide, deep; } lines[3] = {
        {5, {{0.86f, 1.26f}, {0.80f, 0.95f}, {0.80f, 0.6f}, {0.90f, 0.28f}, {1.02f, 0.08f}}, 0.65f, 0.78f},
        {4, {{0.80f, -0.24f}, {0.72f, 0.15f}, {0.62f, 0.55f}, {0.48f, 0.95f}}, 0.60f, 0.70f},
        {5, {{0.80f, -0.24f}, {0.66f, 0.02f}, {0.42f, 0.22f}, {0.18f, 0.30f}, {0.02f, 0.28f}}, 0.72f, 0.85f},
    };
    for (int k = 0; k < 3; k++) {
        V3s at = {0};
        HideFoot f;
        for (size_t q = 0; q < lines[k].n; q++)
            if (hide_out(l->g, add(h->at, add(mul(up, lines[k].at[q][0]), mul(across, lines[k].at[q][1] - 0.5f))), mul(back, -1.f), 0.06f * l->g->s, &f)) PUSH(m, at, f.at);
        at = hide_lay(m, l->g, hide_smooth(m, at, 4), 0.01f * l->g->s);
        // Each lies in a valley of its own, which is what is seen of it from an arm's length.
        put(m, l, out, HIDE_LINE_FOLD, at, lines[k].wide * 1.9f, lines[k].deep * 0.75f);
        put(m, l, out, HIDE_LINE_CREASE, at, lines[k].wide, lines[k].deep);
    }
}
void hide_joints(Mem *m, const HideLines *l, HideStrokes *out) {
    const HideGround *g = l->g;
    float o = l->old;
    V3 front = v3(0.f, -1.f, 0.f), behind = v3(0.f, 1.f, 0.f);
    for (int side = 0; side < 2; side++) {
        const char *s = side ? "r" : "l";
        V3 back;
        if (hide_back_of_hand(g, s, &back)) {
            V3 inner = mul(back, -1.f);
            static const char *const finger[4][3] = {{"index_01_", "index_02_", "index_03_"}, {"middle_01_", "middle_02_", "middle_03_"}, {"ring_01_", "ring_02_", "ring_03_"}, {"pinky_01_", "pinky_02_", "pinky_03_"}};
            for (int i = 0; i < 4; i++) {
                const char *const *f = finger[i];
                float k = i == 3 ? 0.85f : 1.f;
                OVER(f[1], back, 74.f, 0.42f + 0.15f * o, 0.34f + 0.45f * o, 1.8f, -4.4f * k, -2.7f * k, -1.2f * k, 0.2f, 1.6f * k, 3.2f * k);
                OVER(f[2], back, 66.f, 0.34f + 0.1f * o, 0.24f + 0.3f * o, 1.f, -1.7f * k, -0.4f, 0.9f * k);
                OVER(f[0], back, 46.f, 0.7f, 0.07f + 0.4f * o, 2.f, -3.5f, 0.f, 3.5f);
                OVER(f[1], inner, 84.f, 0.50f, 0.70f, 0.6f, -1.4f * k, 1.4f * k);
                OVER(f[2], inner, 80.f, 0.50f, 0.66f, 0.4f, 0.2f);
                for (int j = 1; j < 3; j++) {
                    const HideBone *b = hide_bone_of(g, f[j], s);
                    if (b) put(m, l, out, HIDE_LINE_FOLD, arc(m, l, b->at, b->axis, flat(inner, b->axis), 72.f, 0.f), (j == 1 ? 1.25f : 1.05f) * k, 0.55f);
                }
                const HideBone *b = hide_bone_of(g, f[0], s);
                if (b) for (int j = 0; j < 2; j++) put(m, l, out, HIDE_LINE_CREASE, arc(m, l, lerp(b->at, b->to, j ? 0.56f : 0.46f), b->axis, flat(inner, b->axis), 74.f, 0.f), 0.46f, 0.56f);
            }
            OVER("thumb_03_", back, 64.f, 0.42f + 0.15f * o, 0.32f + 0.4f * o, 1.4f, -3.6f, -2.0f, -0.6f, 0.8f, 2.4f);
            OVER("thumb_02_", back, 50.f, 0.6f, 0.12f + 0.35f * o, 1.6f, -3.f, 0.f, 3.f);
            OVER("thumb_03_", inner, 80.f, 0.36f, 0.4f, 0.5f, -0.8f, 1.2f);
            OVER("hand_", inner, 78.f, 0.5f, 0.42f, 1.f, -7.f, 0.f);
            OVER("hand_", back, 60.f, 0.8f, 0.05f + 0.4f * o, 3.f, -6.f, 0.f, 6.f);
            palm(m, l, out, s, back);
        }
        OVER("lowerarm_", front, 62.f, 0.8f, 0.30f + 0.3f * o, 4.f, -4.f, 7.f);
        OVER("lowerarm_", behind, 44.f, 1.0f + 0.3f * o, 0.34f + 0.7f * o, -9.f, -24.f, -17.f, -10.f, -4.f, 3.f, 10.f, 18.f);
        OVER("calf_", front, 52.f, 1.4f + 0.5f * o, 0.20f + 0.9f * o, 12.f, -44.f, -34.f, -25.f, 26.f, 36.f);
        OVER("calf_", behind, 60.f, 1.0f, 0.38f + 0.4f * o, 3.f, -6.f, 9.f);
        OVER("foot_", front, 66.f, 0.9f + 0.3f * o, 0.26f + 0.5f * o, 5.f, -16.f, -8.f, 0.f, 9.f);
        OVER("foot_", behind, 40.f, 0.9f, 0.20f + 0.6f * o, 4.f, -34.f, -25.f, -16.f, -7.f);
    }
    // Round the neck, a little aslant, each where the last leaves off.
    const HideBone *n = hide_bone(g, "neck_01"), *h = hide_bone(g, "head");
    if (!n || !h) return;
    V3 axis = unit(sub(h->at, n->at));
    for (uint32_t i = 0; i < 5; i++) {
        static const float at[5] = {0.12f, 0.34f, 0.58f, 0.80f, 0.98f};
        float j = chance(l->seed ^ 0x6e, i) - 0.5f;
        V3 lean = unit(add(axis, v3(0.16f * j, 0.f, 0.f)));
        V3s line = arc(m, l, lerp(n->at, h->at, at[i] + 0.06f * j), lean, flat(v3(0.5f * j, -1.f, 0.f), lean), 96.f + 40.f * j, -5.f * MM * g->s);
        put(m, l, out, HIDE_LINE_CREASE, line, 1.3f + 0.9f * o, i % 2 ? 0.07f + 0.55f * o * o : 0.02f + 0.42f * o * o);
    }
}
void hide_toes(Mem *m, const HideLines *l, HideToes toes, HideStrokes *out) {
    float o = l->old, s = l->g->s;
    static const float rows[4][5] = {{-4.2f, -2.2f, 0.f, 2.0f, 4.4f}, {-1.6f, 0.f, 1.5f}, {0.f}, {-0.6f, 0.7f}};
    static const size_t many[4] = {5, 3, 0, 2};
    for (size_t i = 0; i < toes.n; i++) for (size_t j = 1; j < 3; j++) {
        const V3 *t = AT(toes, i).c;
        size_t row = (j - 1) * 2 + (i ? 1 : 0);
        V3 axis = unit(sub(t[j + 1], t[j - 1]));
        for (size_t k = 0; k < many[row]; k++) {
            float r = rows[row][k], own[3];
            for (uint32_t n = 0; n < 3; n++) own[n] = chance(l->seed ^ 0x70e5, (uint32_t)(i * 32 + j * 8 + k) * 4 + n) - 0.5f;
            V3 front = flat(v3(0.25f * own[0], 0.f, 1.f), axis);
            V3s line = arc(m, l, on(t[j], axis, r * MM * s), axis, front, (i ? 66.f : 58.f) * (1.f + 0.4f * own[1]), 0.9f * signf(r) * MM * s);
            put(m, l, out, HIDE_LINE_CREASE, line, 0.38f + 0.14f * o, (0.17f + 0.45f * o) * (1.f + 0.5f * own[2]));
        }
    }
}

// ---- a face's own, by its parts, in its centimetres
typedef struct { const HideGround *g; const HideFace *f; uint32_t seed; float old; } Head;
static float own_of(const Head *h, uint32_t k) { return chance(h->seed ^ 0xface, k) - 0.5f; }
/// How far lines have come that begin at an age: 0 before, 1 for a deep one.
static float since(const Head *h, float a) { return 0.62f * powf(ease((h->old - a) / 0.85f), 1.5f); }
static V3s lay(Mem *m, const Head *h, const V3 *p, size_t n, float side) {
    V3s l = {0};
    const HideFace *f = h->f;
    SIZED(m, l, n);
    for (size_t i = 0; i < n; i++) AT(l, i) = add(f->at, v3(p[i].c[0] * side * f->cm, p[i].c[1] * f->cm, p[i].c[2] * f->cm));
    return hide_lay(m, h->g, hide_smooth(m, l, 5), 2.6f * f->cm);
}
#define LAY(side, ...) ({ const V3 at_[] = {__VA_ARGS__}; lay(m, &h, at_, sizeof at_ / sizeof *at_, side); })
void hide_face_lines(Mem *m, const HideLines *l, HideStrokes *out) {
    const HideFace *f = l->g->face;
    if (!f) return;
    Head h = {l->g, f, l->seed, l->old};
    float o = l->old;
    V3 eye = hide_cm(f, f->eye), mouth = hide_cm(f, f->mouth[1]), corner = hide_cm(f, f->mouth[0]), chin = hide_cm(f, f->chin), nose = hide_cm(f, f->nose), p[11];
    // ---- the brow
    for (uint32_t i = 0; i < 4; i++) {
        static const float ups[4] = {1.25f, 2.15f, 3.0f, 3.8f};
        for (int k = -5; k <= 5; k++) {
            float x = (float)k * (0.86f - 0.05f * (float)i) + 0.5f * own_of(&h, i + 10);
            p[k + 5] = v3(x, -8.8f + 0.13f * x * x, 2.0f + ups[i] + 0.35f * sinf(leastf(fabsf(x) / 2.6f, 1.6f)) - 0.02f * x * x + 0.16f * own_of(&h, (uint32_t)(k + 40) + i * 13));
        }
        put(m, l, out, HIDE_LINE_CREASE, lay(m, &h, p, 11, 1.f), 0.8f + 0.7f * o, 0.05f + 1.0f * since(&h, 0.05f + 0.03f * (float)i));
    }
    for (int right = 0; right < 2; right++) {
        // No face is the same on both sides.
        float side = right ? -1.f : 1.f;
        HideLines me = *l;
        me.much = l->much * (0.88f + 0.35f * fabsf(own_of(&h, right ? UINT32_MAX : 1)));
#define Q(k) own_of(&h, (k) + (right ? 200u : 100u))
        put(m, &me, out, HIDE_LINE_CREASE, LAY(side, v3(0.72f + 0.2f * Q(1), -9.4f, 0.9f), v3(0.80f, -9.5f, 1.7f), v3(0.95f + 0.3f * Q(2), -9.4f, 2.7f + 0.5f * Q(3))), 0.8f + 0.5f * o, 0.04f + 1.1f * since(&h, 0.10f));
        // ---- the corner of the eye
        float edge = eye.c[0] + f->open[2] * f->lid / f->cm;
        for (uint32_t i = 0; i < 5; i++) {
            static const float fan[5][2] = {{42.f, 1.5f}, {22.f, 2.1f}, {4.f, 2.4f}, {-14.f, 2.2f}, {-34.f, 1.7f}};
            float a = to_radians(fan[i][0] + 14.f * Q(i + 10)), s = sinf(a), k = cosf(a);
            float far = fan[i][1] * (1.f + 0.4f * Q(i + 20)) * (0.6f + 0.6f * leastf(o, 1.f));
            for (int n = 0; n < 5; n++) {
                float t = 0.45f + far * (float)n / 4.f;
                p[n] = v3(edge + t * k, eye.c[1] + 1.2f * t + 0.4f, eye.c[2] + 0.12f + t * s - 0.10f * t * t * signf(s));
            }
            put(m, &me, out, HIDE_LINE_CREASE, lay(m, &h, p, 5, side), 0.45f + 0.4f * o, 0.04f + 0.8f * since(&h, 0.06f));
        }
        // ---- under it: the lid's own crease, the hollow, and lines between
        float low = eye.c[2] - f->open[1] * f->lid / f->cm;
        float under[3][3] = {{0.34f, 0.16f + 0.5f * since(&h, 0.05f), 0.5f}, {0.72f, 0.05f + 0.6f * since(&h, 0.15f), 0.5f}, {1.1f, 0.7f * since(&h, 0.3f), 0.6f}};
        for (uint32_t i = 0; i < 3; i++) {
            for (uint32_t k = 0; k < 6; k++) {
                float t = (float)k / 5.f;
                p[k] = v3(eye.c[0] - 1.35f + 2.7f * t, eye.c[1] - 0.6f, low - under[i][0] * (1.f - 0.5f * sq(2.f * t - 1.f)) - 0.12f * (1.f - t) + 0.1f * Q(k + 30 + i * 6));
            }
            put(m, &me, out, HIDE_LINE_CREASE, lay(m, &h, p, 6, side), under[i][2], under[i][1]);
        }
        put(m, &me, out, HIDE_LINE_FOLD, LAY(side, v3(1.55f, -8.9f, -0.75f), v3(2.1f, -8.9f, -1.45f), v3(3.0f, -8.7f, -1.95f), v3(4.2f, -8.0f, -1.85f)), 1.6f, 0.10f + 1.1f * since(&h, 0.12f));
        // ---- from the nose past the mouth, and down from its corner
        float wing = 1.72f * f->nose_wide, past = corner.c[0] + 0.72f;
        p[0] = v3(wing, -9.3f, nose.c[2] + 0.35f);
        p[1] = v3((wing + past) / 2.f + 0.12f, -9.2f, (nose.c[2] + mouth.c[2]) / 2.f + 0.2f);
        p[2] = v3(past, -8.7f, mouth.c[2] + 0.3f);
        p[3] = v3(past + 0.12f, -8.3f, mouth.c[2] - 0.6f);
        p[4] = v3(past + 0.05f, -8.0f, mouth.c[2] - 1.7f);
        V3s at = lay(m, &h, p, o > 0.5f ? 5 : 4, side);
        put(m, &me, out, HIDE_LINE_FOLD, at, 1.9f + 0.6f * o, 0.18f + 1.3f * since(&h, 0.f));
        put(m, &me, out, HIDE_LINE_CREASE, at, 0.7f + 0.5f * o, 0.06f + 0.9f * since(&h, 0.10f));
        at = LAY(side, v3(corner.c[0] + 0.12f, corner.c[1], mouth.c[2] - 0.15f), v3(corner.c[0] + 0.32f, -8.4f, mouth.c[2] - 1.2f), v3(corner.c[0] + 0.05f, -8.2f, chin.c[2] + 0.9f));
        put(m, &me, out, HIDE_LINE_CREASE, at, 0.7f + 0.4f * o, 1.1f * since(&h, 0.22f));
        // The cheek, drawn up again and again.
        for (uint32_t i = 0; i < 4; i++) {
            float k = 0.8f + 0.62f * (float)i;
            at = LAY(side, v3(past + k * 0.9f, -8.2f, mouth.c[2] + 2.0f - 0.2f * (float)i), v3(past + 0.35f + k, -7.6f, mouth.c[2] + 0.4f + 0.5f * Q(i + 60)), v3(past + 0.2f + k, -7.2f, mouth.c[2] - 1.4f), v3(past - 0.2f + k, -6.8f, chin.c[2] + 0.4f));
            put(m, &me, out, HIDE_LINE_CREASE, at, 0.6f + 0.5f * o, 0.8f * since(&h, 0.36f + 0.06f * (float)i));
        }
        // Before the ear.
        V3 ear = hide_cm(f, f->ear);
        for (uint32_t i = 0; i < 2; i++) {
            float x = ear.c[0] - 0.1f - 0.35f * (float)i;
            at = LAY(side, v3(x, ear.c[1] - 1.9f - 0.4f * (float)i, 1.f), v3(x, ear.c[1] - 1.8f - 0.4f * (float)i, -1.5f), v3(x - 0.2f, ear.c[1] - 1.7f, -3.6f));
            put(m, &me, out, HIDE_LINE_CREASE, at, 0.6f, 0.8f * since(&h, 0.3f));
        }
#undef Q
    }
    // ---- under the lower lip
    float low = mouth.c[2] - f->lips[1] - 0.62f;
    put(m, l, out, HIDE_LINE_CREASE, LAY(1.f, v3(-1.5f, -8.6f, low - 0.22f), v3(-0.7f, -9.f, low), v3(0.f, -9.2f, low + 0.05f), v3(0.7f, -9.f, low), v3(1.5f, -8.6f, low - 0.22f)), 1.1f, 0.12f + 0.6f * since(&h, 0.1f));
    // ---- the lips: up and down each, close together, and past their edge with age
    float half = corner.c[0];
    for (int lower_ = 0; lower_ < 2; lower_++) {
        float up = lower_ ? -1.f : 1.f;
        uint32_t n = lower_ ? 38 : 34;
        for (uint32_t i = 0; i < n; i++) {
            float x = (((float)i + 0.5f + 0.7f * own_of(&h, i + 300 + n)) / (float)n * 2.f - 1.f) * half * 0.94f, highs[2];
            hide_lip_high(f, x * f->cm, highs);
            float high = highs[lower_] / f->cm, mid = (hide_lips_at(f, x * f->cm) - f->at.c[2]) / f->cm, spread = 1.f + 0.12f * own_of(&h, i + 400);
            float a = 0.10f + 0.25f * (own_of(&h, i + 500) + 0.5f), b = 0.72f + 0.35f * (own_of(&h, i + 600) + 0.5f);
            for (int k = 0; k < 4; k++) {
                float t = a + (b - a) * (float)k / 3.f;
                p[k] = v3(x * (1.f + 0.10f * t) * spread, mouth.c[1] - 0.6f + 0.10f * x * x, mid + up * high * t);
            }
            put(m, l, out, HIDE_LINE_CREASE, lay(m, &h, p, 4, 1.f), 0.26f, 0.10f + 0.10f * (own_of(&h, i + 700) + 0.5f));
            if (!(own_of(&h, i + 850) < -0.16f)) continue;
            float far = (0.45f + 0.6f * (own_of(&h, i + 800) + 0.5f)) * (lower_ ? 0.7f : 1.f);
            for (int k = 0; k < 4; k++) {
                float t = 0.05f + far * (float)k / 3.f;
                p[k] = v3(x * (1.f + 0.16f * t), mouth.c[1] - 0.4f + 0.10f * x * x, mid + up * (high + t));
            }
            put(m, l, out, HIDE_LINE_CREASE, lay(m, &h, p, 4, 1.f), 0.42f + 0.25f * o, 0.42f * since(&h, 0.30f));
        }
    }
    // ---- cords under the chin
    for (int right = 0; right < 2; right++) for (uint32_t i = 0; i < 2; i++) {
        float k = (float)i, x = 0.9f + 1.7f * k + 0.4f * own_of(&h, i + 900);
        V3s at = LAY(right ? -1.f : 1.f, v3(x, -5.6f + 0.5f * k, chin.c[2] - 1.2f), v3(x + 0.2f, -4.2f + 0.4f * k, chin.c[2] - 3.2f), v3(x + 0.7f, -3.6f + 0.5f * k, chin.c[2] - 6.f));
        put(m, l, out, HIDE_LINE_CORD, at, 2.6f, 1.2f * since(&h, 0.45f));
    }
}

// ---- the fine ones between, thousands of them, each a few millimetres long; and on an old skin soft ones under them
/// Which way fine lines run at a place, and how strongly the skin shows them.
typedef struct { V3 way; float by; } Runs;
typedef struct { const HideLines *l; bool face; } Asked;
static void drawn(void *of, const HideFoot *f, void *into) {
    const Asked *a = of;
    const HideLines *l = a->l;
    const HideGround *g = l->g;
    Runs *out = into;
    HideHung hang;
    hide_hang(g, f, &hang);
    float here = l->at.n ? hide_most(l->at, g, f, &hang) : 1.f, o = l->old, by;
    if (here < 0.02f) return;
    V3 way;
    if (hide_on_face(g, f->at, f->up, &way, &by)) { if (a->face) *out = (Runs){way, here * by * (0.10f + 1.0f * o)}; return; }
    static const char *const head[] = {"head"}, *const necks[] = {"neck"}, *const limb[] = {"lowerarm", "calf", "foot"};
    if (a->face || hide_of(&hang, head, 1) > 0.6f) return;
    float hands = hide_word(g, "hands", f, &hang), neck = hide_of(&hang, necks, 1);
    float bends = mostf(hide_word(g, "joints", f, &hang), hide_at_joint(g, f, "ball", 0.08f) * 0.8f), limbs = hide_of(&hang, limb, 3);
    float strong = (0.05f + 0.55f * o) + hands * (0.35f + 0.6f * o) + bends * (0.45f + 0.5f * o) + neck * (0.02f + 0.8f * o) + limbs * 0.45f * o;
    float bare = 1.f - 0.7f * hide_word(g, "palms", f, &hang) - 0.7f * hide_word(g, "soles", f, &hang);
    *out = (Runs){hide_across(g, f), here * leastf(strong, 1.7f) * mostf(bare, 0.f)};
}

static float hashed(int32_t x, int32_t y, int32_t z, uint32_t seed) {
    uint32_t h = seed ^ 0x9e3779b9u, i[3] = {(uint32_t)x, (uint32_t)y, (uint32_t)z};
    for (int k = 0; k < 3; k++) h = rotl((h ^ i[k]) * 0x85ebca6bu, 13) * 0xc2b2ae35u;
    h ^= h >> 15;
    return (float)(h * 0x27d4eb2du >> 8) / 8388608.f - 1.f;
}
/// Soft lumps from -1 to 1, one about each metre.
static float lumps(V3 p, uint32_t seed) {
    int32_t i[3];
    float t[3], v[2][2];
    for (int k = 0; k < 3; k++) { float f = floorf(p.c[k]), x = p.c[k] - f; i[k] = to_i32(f); t[k] = x * x * x * (x * (x * 6.f - 15.f) + 10.f); }
    for (int z = 0; z < 2; z++) for (int y = 0; y < 2; y++) v[z][y] = mixed(hashed(i[0], i[1] + y, i[2] + z, seed), hashed(i[0] + 1, i[1] + y, i[2] + z, seed), t[0]);
    return mixed(mixed(v[0][0], v[0][1], t[1]), mixed(v[1][0], v[1][1], t[1]), t[2]);
}

LIST(Runs, RunsList);
typedef struct { Mem *m; const HideLines *l; const RunsList *known; bool face; float far, wide, deep, by, k; uint32_t seed, round; HideStrokes *made; } Lattice;
enum { GRAIN = 512 };
/// A thing that crosses the skin either way has no sign: they are added up as the first of them runs.
static bool runs(const Lattice *a, const HideFoot *f, V3 *way, float *by) {
    HideShare s = hide_between(a->l->g, f);
    float w[3], strong = -0.f;
    int first = 0;
    for (int i = 0; i < 3; i++) { w[i] = AT(*a->known, s.v[i]).by * s.by[i]; strong += w[i]; }
    if (strong < 1e-3f) return false;
    for (int i = 1; i < 3; i++) if (rank(w[i]) >= rank(w[first])) first = i;
    V3 one = AT(*a->known, s.v[first]).way, sum = v3(0.f, 0.f, 0.f);
    for (int i = 0; i < 3; i++) { V3 d = AT(*a->known, s.v[i]).way; sum = add(sum, mul(d, dot(d, one) < 0.f ? -w[i] : w[i])); }
    *way = flat(sum, f->up);
    *by = strong;
    return true;
}
static size_t walk(const Lattice *a, const HideFoot *f, V3 way, float turn, float far, V3 out[5]) {
    int steps = a->round ? 5 : 3;
    HideFoot at = *f, next;
    V3 last = way, d;
    float by;
    size_t n = 0;
    for (int k = 0; k < steps; k++) {
        if (!runs(a, &at, &d, &by)) break;
        if (dot(d, last) < 0.f) d = mul(d, -1.f);
        if (!hide_step(a->l->g, &at, add(mul(d, cosf(turn)), mul(cross(at.up, d), sinf(turn))), far / 2.f / (float)steps, &next)) break;
        at = next; last = d;
        out[n++] = at.at;
    }
    return n;
}
static void lattice_some(void *of, size_t from, size_t to) {
    const Lattice *a = of;
    const HideLines *l = a->l;
    HideStrokes *out = &a->made[from / GRAIN];
    for (size_t q = from; q < to; q++) {
        uint32_t i = (uint32_t)q;
        HideFoot f = hide_any(l->g, a->seed, i);
        float own[7], strong;
        V3 way, back[5], ahead[5];
        for (uint32_t k = 0; k < 7; k++) own[k] = chance(a->seed ^ 0xa5a5, i * 8 + k);
        if (!runs(a, &f, &way, &strong)) continue;
        // Some patches of a skin are drawn finer than others, or it would look combed.
        strong = strong * l->much * a->by * mostf(1.f + 0.75f * lumps(mul(f.at, 1.f / (0.034f * a->k)), a->seed), 0.1f);
        if (own[0] > strong * 2.6f) continue;
        // Two ways at once, so that they cross in long narrow diamonds.
        float turn = to_radians((own[1] < 0.5f ? 1.f : -1.f) * (5.f + (a->face ? 13.f : 27.f) * own[2] * mostf(own[6], 0.35f)));
        float far = a->far * (0.55f + 0.9f * own[3]);
        size_t b = walk(a, &f, mul(way, -1.f), turn, far, back), n = walk(a, &f, mul(way, 1.f), turn, far, ahead);
        if (b + 1 + n < 4) continue;
        V3s line = {0};
        SIZED(a->m, line, b + 1 + n);
        for (size_t k = 0; k < b; k++) AT(line, k) = back[b - 1 - k];
        AT(line, b) = f.at;
        for (size_t k = 0; k < n; k++) AT(line, b + 1 + k) = ahead[k];
        PUSH(a->m, *out, hide_stroke(a->m, HIDE_LINE_CREASE, line, a->wide * (0.7f + 0.6f * own[4]), a->deep * leastf(strong, 1.6f) * (0.45f + 0.75f * own[5]), a->seed ^ i));
    }
}
static void lattice(Mem *m, const HideLines *l, HideStrokes *out, bool face, const RunsList *known, const float size[4], uint32_t round_, float by) {
    const HideGround *g = l->g;
    float k = face ? g->face ? g->face->cm / 0.0078f : 1.f : g->s;
    float apart = size[0] * MM * k, far = size[1] * MM * k;
    size_t n = to_u32(leastf(hide_area(g) / (apart * far), 400000.f)), pieces = (n + GRAIN - 1) / GRAIN, cap = 0;
    Lattice a = {m, l, known, face, far, size[2] * MM * k, size[3] * MM * k, by, k, l->seed * 97 ^ (face ? 0x5eedu : 0x0b0du) ^ round_ * 0x3301u, round_, NULL};
    if (!n) return;
    a.made = mem_grow(m, NULL, &cap, pieces, sizeof *a.made);
    share(n, GRAIN, l->threads, lattice_some, &a);
    for (size_t p = 0; p < pieces; p++) for (size_t i = 0; i < a.made[p].n; i++) PUSH(m, *out, a.made[p].p[i]);
}
void hide_fine(Mem *m, const HideLines *l, bool face, HideStrokes *out) {
    if (!l->g->faces.n || (face && !l->g->face)) return;
    // How far apart, how long, wide and deep in millimetres. On a face they are closer and shorter.
    static const float small[2][4] = {{1.35f, 15.f, 0.32f, 0.125f}, {0.85f, 8.f, 0.20f, 0.075f}}, soft[2][4] = {{4.2f, 32.f, 1.15f, 0.30f}, {2.6f, 13.f, 0.75f, 0.17f}};
    RunsList known = {0};
    SIZED(m, known, l->g->mesh->at.n);
    memset(known.p, 0, known.n * sizeof *known.p);
    Asked a = {l, face};
    hide_each(m, l->g, l->threads, known.p, sizeof *known.p, drawn, &a);
    lattice(m, l, out, face, &known, small[face], 0, 1.f);
    if (l->old > 0.25f) lattice(m, l, out, face, &known, soft[face], 1, leastf((l->old - 0.25f) / 0.6f, 1.f));
}
