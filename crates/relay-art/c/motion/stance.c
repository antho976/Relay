#include "motion/move.h"

// All told of one whose right hand is the stronger.
const char *const stance_ALL[15] = {"relaxed", "attention", "sword", "two_handed", "shield", "fists", "aim", "hips", "crossed", "carry", "crouch", "bow", "shoulder", "rifle", "pistol"};

#define PUT(to, ...) do { const float v_[] = {__VA_ARGS__}; _Static_assert(sizeof v_ == sizeof(to), "as many numbers"); memcpy(to, v_, sizeof v_); } while (0)
#define BOTH(to, ...) do { PUT(to[0], __VA_ARGS__); PUT(to[1], __VA_ARGS__); } while (0)
#define ZERO(to) memset(to, 0, sizeof(to))
#define FINGERS(a, b) do { o.fingers[0] = a; o.fingers[1] = b; } while (0)
static bool is_(const char *s, const char *word) { return !strcmp(s, word); }

/// How much more than a hand's room there is from one hand to the other on what both hold close by each other: 0 on a longsword, 1 on the largest sword.
static float long_grip(const Doll *d) { return d->close ? clamp01f((d->apart - 0.13f) / 0.15f) : 0.f; }
Stance stance_of(const char *name, const Doll *d, const char *style) {
    Stance o = {.name = name, .feet = {{1.25f, 0.05f, 11.f}, {1.08f, -0.035f, 7.f}}, .fingers = {"relaxed", "relaxed"}};
    DollSet s = doll_EASY;
    if (is_(name, "attention")) {
        PUT(s.hips, 0.f, 0.f, -0.004f);
        ZERO(s.pelvis);
        PUT(s.chest, -3.f, 0.f, 0.f);
        ZERO(s.head);
        BOTH(s.arm, 90.f, -86.f, 0.985f, 4.f);
        BOTH(s.wrist, 2.f, 0.f, 0.f);
        BOTH(o.feet, 0.75f, 0.f, 14.f);
        FINGERS("salute", "salute");
    } else if (is_(name, "sword")) {
        PUT(s.hips, 0.f, 0.02f, -0.075f);
        PUT(s.pelvis, 6.f, -34.f, 0.f);
        PUT(s.chest, 6.f, -4.f, 0.f);
        PUT(s.head, 5.f, 0.f, 2.f);
        PUT(s.shoulder[0], 1.f, 3.f);
        PUT(s.shoulder[1], 1.f, 0.f);
        PUT(s.arm[0], 42.f, -40.f, 0.66f, 22.f);
        PUT(s.arm[1], 30.f, -46.f, 0.68f, 8.f);
        PUT(s.wrist[0], 6.f, 0.f, 20.f);
        PUT(s.wrist[1], 0.f, 0.f, 0.f);
        doll_aim(&s, 1, v3(0.22f, -0.62f, 0.76f), v3(0.1f, -0.78f, -0.62f));
        PUT(o.feet[0], 1.0f, 0.25f, 0.f);
        PUT(o.feet[1], 1.25f, -0.25f, 50.f);
    } else if (is_(name, "shield")) {
        PUT(s.hips, 0.f, 0.02f, -0.09f);
        PUT(s.pelvis, 7.f, -40.f, 0.f);
        PUT(s.chest, 8.f, -4.f, 0.f);
        PUT(s.head, 6.f, 0.f, 2.f);
        PUT(s.shoulder[0], 4.f, 8.f);
        PUT(s.shoulder[1], 0.f, -2.f);
        PUT(s.arm[0], 4.f, -12.f, 0.52f, 48.f);
        PUT(s.arm[1], 62.f, -52.f, 0.70f, 10.f);
        PUT(s.wrist[0], 0.f, 0.f, 40.f);
        PUT(s.wrist[1], 0.f, 0.f, 0.f);
        // Past the edge of a shield that is there, not through it.
        bool shields = false;
        for (size_t i = 0; i < d->f->holds.n; i++) shields |= d->f->holds.p[i]->has_on && !d->f->holds.p[i]->follows && d->f->holds.p[i]->hand->side == 0;
        doll_aim(&s, 1, shields ? v3(-0.22f, -0.46f, 0.86f) : v3(0.30f, -0.72f, 0.62f), shields ? v3(0.f, -0.88f, -0.47f) : v3(0.1f, -0.6f, -0.8f));
        PUT(o.feet[0], 1.0f, 0.27f, 0.f);
        PUT(o.feet[1], 1.3f, -0.27f, 52.f);
        FINGERS("fist", "relaxed");
    } else if (is_(name, "two_handed")) {
        PUT(s.hips, 0.f, 0.02f, -0.08f);
        PUT(s.pelvis, 6.f, -26.f, 0.f);
        PUT(s.chest, 8.f, 0.f, 0.f);
        PUT(s.head, 5.f, 0.f, 0.f);
        PUT(s.shoulder[0], 0.f, 5.f);
        PUT(s.shoulder[1], 0.f, 3.f);
        PUT(s.arm[0], -6.f, -44.f, 0.6f, 12.f);
        const float grip = long_grip(d), ahead = 0.58f - 0.40f * grip;
        PUT(s.arm[1], -12.f - 8.f * grip, -44.f + 10.f * grip, 0.62f + 0.18f * grip, 18.f);
        doll_aim(&s, 1, v3(0.10f, -ahead, 0.81f), v3(0.0f, -0.81f, -ahead));
        PUT(o.feet[0], 1.0f, 0.26f, 2.f);
        PUT(o.feet[1], 1.25f, -0.25f, 46.f);
    } else if (is_(name, "fists")) {
        PUT(s.hips, 0.f, 0.01f, -0.06f);
        PUT(s.pelvis, 5.f, -30.f, 0.f);
        PUT(s.chest, 11.f, -4.f, 0.f);
        PUT(s.head, 9.f, 0.f, 0.f);
        PUT(s.shoulder[0], 6.f, 8.f);
        PUT(s.shoulder[1], 6.f, 4.f);
        PUT(s.arm[0], -2.f, 0.f, 0.62f, 2.f);
        PUT(s.arm[1], -12.f, 0.f, 0.47f, 4.f);
        PUT(s.wrist[0], -4.f, 0.f, 28.f);
        PUT(s.wrist[1], -4.f, 0.f, 18.f);
        PUT(o.feet[0], 1.0f, 0.22f, 4.f);
        PUT(o.feet[1], 1.2f, -0.22f, 46.f);
        FINGERS("fist", "fist");
    } else if (is_(name, "aim")) {
        PUT(s.hips, 0.f, 0.f, -0.05f);
        PUT(s.pelvis, 6.f, -14.f, 0.f);
        PUT(s.chest, 7.f, 0.f, 0.f);
        PUT(s.head, 3.f, 2.f, -5.f);
        PUT(s.shoulder[0], 3.f, 10.f);
        PUT(s.shoulder[1], 3.f, 9.f);
        PUT(s.arm[0], -24.f, 1.f, 0.84f, 10.f);
        PUT(s.arm[1], -19.f, 1.f, 0.92f, 14.f);
        doll_aim(&s, 1, v3(0.f, 0.05f, 1.f), v3(0.f, -1.f, 0.05f));
        doll_aim(&s, 0, v3(0.f, 0.05f, 1.f), v3(0.25f, -1.f, 0.05f));
        PUT(o.feet[0], 1.15f, 0.16f, 6.f);
        PUT(o.feet[1], 1.25f, -0.14f, 28.f);
        FINGERS("cup", "relaxed");
    } else if (is_(name, "hips")) {
        PUT(s.hips, -0.035f, 0.f, -0.014f);
        PUT(s.pelvis, 0.f, 3.f, 2.5f);
        PUT(s.chest, -2.f, -4.f, -3.f);
        // The palm's edge on the bone, the fingers ahead and the thumb behind.
        for (int k = 0; k < 2; k++) {
            doll_aim(&s, k, v3(-0.05f, 0.74f, 0.66f), v3(0.62f, -0.52f, -0.55f));
            s.arm[k][3] = 58.f;
            V3 p = v3(SIDE_OF(k) * (d->waist[0] + 0.045f * d->size), -0.030f * d->size, d->waist[1] + 0.030f * d->size);
            V3 to = sub(p, doll_shoulder(d, k, &s, &(DollBase){0}));
            doll_told(k, to, s.arm[k]);
            s.arm[k][2] = leastf(len(to) / doll_long(d, k), 0.95f);
        }
        FINGERS("hip", "hip");
        PUT(o.feet[0], 1.5f, 0.03f, 14.f);
        PUT(o.feet[1], 1.2f, -0.02f, 10.f);
    } else if (is_(name, "crossed")) {
        PUT(s.hips, -0.03f, 0.f, -0.014f);
        PUT(s.pelvis, -2.f, 3.f, 2.f);
        PUT(s.chest, 1.f, -3.f, -2.f);
        PUT(s.arm[0], -46.f, -34.f, 0.50f, 26.f);
        PUT(s.arm[1], -46.f, -40.f, 0.52f, 20.f);
        PUT(s.wrist[0], 4.f, 0.f, 30.f);
        PUT(s.wrist[1], 10.f, 0.f, 20.f);
        FINGERS("relaxed", "relaxed");
    } else if (is_(name, "carry")) {
        PUT(s.hips, 0.f, 0.02f, -0.03f);
        PUT(s.pelvis, -3.f, 0.f, 0.f);
        PUT(s.chest, -5.f, 0.f, 0.f);
        BOTH(s.arm, 2.f, -44.f, 0.66f, 4.f);
        BOTH(s.wrist, 0.f, 0.f, -30.f);
        PUT(o.feet[0], 1.15f, 0.03f, 8.f);
        PUT(o.feet[1], 1.15f, -0.03f, 8.f);
        FINGERS("cup", "cup");
    } else if (is_(name, "shoulder")) {
        // A sack or a body over its right shoulder: under it, leant from it, a hand holds it, the other arm is out for the balance.
        PUT(s.hips, 0.028f, 0.015f, -0.035f);
        PUT(s.pelvis, 7.f, 0.f, 3.f);
        PUT(s.chest, 9.f, 3.f, 9.f);
        PUT(s.head, 2.f, 6.f, 6.f);
        PUT(s.shoulder[0], 2.f, 2.f);
        PUT(s.shoulder[1], 15.f, 4.f);
        PUT(s.arm[0], 56.f, -52.f, 0.86f, 14.f);
        PUT(s.arm[1], 12.f, -22.f, 0.52f, 30.f);
        PUT(s.wrist[0], 8.f, 0.f, 30.f);
        PUT(s.wrist[1], 18.f, 0.f, 60.f);
        PUT(o.feet[0], 1.25f, 0.05f, 12.f);
        PUT(o.feet[1], 1.25f, -0.04f, 12.f);
        FINGERS("relaxed", "cup");
    } else if (is_(name, "bow")) {
        // Side on, the bow low before it, the eyes along it.
        PUT(s.hips, 0.f, 0.01f, -0.035f);
        PUT(s.pelvis, 2.f, -50.f, 0.f);
        PUT(s.chest, 4.f, -10.f, 0.f);
        PUT(s.head, 4.f, 54.f, 0.f);
        PUT(s.arm[0], 4.f, -58.f, 0.90f, 14.f);
        PUT(s.arm[1], 52.f, -62.f, 0.72f, 22.f);
        PUT(s.wrist[0], 0.f, 0.f, 0.f);
        PUT(s.wrist[1], 6.f, 0.f, 24.f);
        doll_aim(&s, 0, v3(0.42f, -0.62f, 0.66f), v3(0.1f, -0.66f, -0.70f));
        PUT(o.feet[0], 0.7f, 0.26f, -28.f);
        PUT(o.feet[1], 0.9f, -0.26f, 68.f);
    } else if (is_(name, "crouch")) {
        PUT(s.hips, 0.f, 0.10f, -0.34f);
        PUT(s.pelvis, 24.f, -16.f, 0.f);
        PUT(s.chest, 22.f, 4.f, 0.f);
        PUT(s.head, -4.f, 0.f, 0.f);
        PUT(s.arm[0], 18.f, -46.f, 0.72f, 16.f);
        PUT(s.arm[1], 22.f, -50.f, 0.66f, 14.f);
        PUT(o.feet[0], 1.15f, 0.22f, 6.f);
        PUT(o.feet[1], 1.25f, -0.20f, 24.f);
    } else if (is_(name, "rifle") || is_(name, "pistol")) {
        // Low and ready: side on by a little, the knees soft, the eyes ahead over it.
        const bool two = is_(name, "rifle");
        PUT(s.hips, 0.f, 0.f, -0.045f);
        PUT(s.pelvis, 5.f, two ? -26.f : -12.f, 0.f);
        PUT(s.chest, 7.f, two ? -2.f : 0.f, 0.f);
        PUT(s.head, 4.f, 0.f, 0.f);
        PUT(s.shoulder[0], 2.f, 9.f);
        PUT(s.shoulder[1], 1.f, 3.f);
        PUT(o.feet[0], 1.15f, two ? 0.19f : 0.12f, 5.f);
        PUT(o.feet[1], 1.25f, two ? -0.17f : -0.10f, two ? 36.f : 22.f);
        ArmedGun a;
        if (armed_of(d, &a)) { const ArmedLie l = armed_pose(&a, ARMED_READY); armed_set(d, &s, &a, &l); }
        else { PUT(s.arm[0], -10.f, -46.f, 0.80f, 16.f); PUT(s.arm[1], -8.f, -58.f, 0.62f, 26.f); }
    } else {
        // Its weight on one leg, that hip up, the shoulders tipped against it.
        // That leg is straight, the hips ahead over it.
        PUT(s.hips, -0.080f, -0.014f, 0.010f);
        PUT(s.pelvis, -3.f, 8.f, 6.5f);
        PUT(s.chest, 2.f, -14.f, -12.f);
        // It looks past where its chest goes, toward the free leg.
        PUT(s.head, 2.f, 11.f, 5.f);
        PUT(o.feet[0], 1.62f, 0.15f, 28.f);
        PUT(o.feet[1], 0.98f, -0.05f, 8.f);
        PUT(s.shoulder[0], -2.f, 3.f);
        PUT(s.shoulder[1], 2.5f, -3.f);
        // The free leg stands out, so the hand by it does, its elbow bent; the other arm hangs long, a little behind.
        PUT(s.arm[0], d->beside[0] + 10.f, -74.5f, 0.925f, 12.f);
        PUT(s.arm[1], 40.f, -82.f, 0.970f, 6.f);
        PUT(s.wrist[0], 13.f, 0.f, 26.f);
        PUT(s.wrist[1], 6.f, 0.f, 4.f);
    }
    if (d->two != NO_BONE && s.aim[1][4] <= 0.f) {
        // Carried low across the body, both hands on it.
        PUT(s.arm[1], -4.f, -56.f, 0.70f, 20.f);
        doll_aim(&s, 1, v3(0.46f, -0.42f, 0.78f), v3(0.1f, -0.86f, -0.5f));
        PUT(s.arm[0], -6.f, -52.f, 0.70f, 16.f);
        if (d->close) {
            // One hand by the other: before the middle, where both arms reach round the body.
            // What has a long grip is upright and further out, for the lower hand to be before the body and not in it.
            const float grip = long_grip(d), ahead = 0.52f - 0.45f * grip;
            PUT(s.arm[1], -34.f, -42.f + 8.f * grip, 0.82f + 0.10f * grip, 24.f);
            doll_aim(&s, 1, unit(v3(0.10f, -ahead, 0.90f)), unit(v3(0.1f, -0.90f, -ahead)));
            PUT(s.arm[0], -32.f, -52.f, 0.86f, 30.f);
        }
    }
    stance_manner(&s, o.feet, style);
    if ((is_(name, "relaxed") || is_(name, "hips") || is_(name, "crossed")) && !is_(style, "old")) {
        // The back of who is old is bent and the shoulders are forward, the knees not quite straight, the weight more on both feet.
        float old = d->f->stoop * (is_(style, "proud") ? 0.6f : 1.f);
        s.chest[0] += 15.f * old;
        s.pelvis[0] += 3.f * old;
        s.head[0] += 4.f * old;
        s.hips[2] -= 0.014f * old;
        s.hips[1] += 0.010f * old;
        s.hips[0] *= 1.f - 0.35f * old;
        s.pelvis[2] *= 1.f - 0.4f * old;
        s.chest[2] *= 1.f - 0.4f * old;
        for (int k = 0; k < 2; k++) {
            s.shoulder[k][1] += 7.f * old;
            if (s.arm[k][1] < -70.f) { s.arm[k][2] -= 0.02f * old; s.arm[k][1] += 5.f * old; }
        }
    }
    for (int k = 0; k < 2; k++) o.aims[k] = s.aim[k][4] > 0.f && !is_(name, "hips");
    // What hangs at its sides is off its hips, however wide they are; a blade there hangs down and away from the leg.
    for (int k = 0; k < 2; k++) {
        const DollHand *h = &d->hands[k];
        if (h->has_long && h->long_[0] > 0.12f * d->size && s.aim[k][4] <= 0.f && s.arm[k][1] < -70.f) {
            // It pulls the arm straight and hangs from the fist, as steep as leaves its end off the floor.
            s.arm[k][0] = mostf(s.arm[k][0], d->beside[k]) + 10.f;
            s.arm[k][1] = mostf(s.arm[k][1], -78.f);
            s.arm[k][2] = 0.955f;
            s.shoulder[k][0] -= 2.5f;
            float high = (d->has_arm[k] ? AT(d->rest, d->arms[k][0]).t.c[2] : 0.8f * d->leg) - 0.93f * doll_long(d, k) + s.hips[2] * d->leg;
            float down = withinf((high - 0.10f * d->size) / h->long_[0], 0.35f, 0.86f), level = sqrtf(1.f - down * down);
            doll_aim(&s, k, v3(-0.30f * level, -0.95f * level, -down), v3(-0.10f, 0.95f * down, -level));
            s.aim[k][4] = 0.9f;
        }
        if (s.aim[k][4] <= 0.f && s.arm[k][1] < -70.f && h->broad) { PUT(s.arm[k], 15.f, -62.f, 0.76f, 16.f); PUT(s.wrist[k], 4.f, 0.f, 34.f); }
        if (s.aim[k][4] <= 0.f && s.arm[k][1] < -70.f) s.arm[k][0] = mostf(s.arm[k][0], d->beside[k]);
        doll_ease(d, k, &s, NULL);
    }
    o.set = s;
    return o;
}

/// How a style bends a pose: what its word makes of any step, laid on a stand, and what of it is a stand's own.
void stance_manner(DollSet *to, float feet[2][3], const char *style) {
    if (!*style) return;
    Manner m = manner_of((Text){style, strlen(style)});
    DollSet s = *to;
#define F(x) ((float)(x))
    // Only hands that hang or are held ready go with it; one on a hip or on the other arm stays there.
    bool hangs[2] = {s.arm[0][1] < -70.f, s.arm[1][1] < -70.f};
    s.hips[2] -= F(m.crouch) * 0.9f;
    // Leant from the hips, which go back under it.
    s.pelvis[0] += F(m.lean) * 0.6f;
    s.hips[1] += mostf(F(m.lean), 0.f) * 0.0035f;
    s.chest[0] += F(m.hunch);
    s.chest[2] += F(m.tilt);
    s.head[0] += F(m.nod);
    for (int k = 0; k < 2; k++) {
        s.shoulder[k][0] += F(m.up);
        s.shoulder[k][1] += F(m.fore);
        if (m.narrow.is) feet[k][0] *= 1.f + (F(m.narrow.v) - 0.8f) * 0.45f;
        feet[k][2] += F(m.toes);
        if (!hangs[k]) continue;
        s.arm[k][0] += F(m.out) * 1.2f;
        s.arm[k][1] += F(m.out) * 0.55f;
        // Folded: the hand comes ahead and up as it does.
        s.arm[k][1] += mostf(F(m.fold), 0.f) * 0.30f;
        s.arm[k][2] -= mostf(F(m.fold), 0.f) * 0.0032f;
        s.arm[k][3] += F(m.out) * 0.5f;
        s.wrist[k][0] += F(m.wrist);
    }
    for (int k = 0; k < 2 && m.has_arms; k++) {
        if (!hangs[k] || !(s.aim[k][4] <= 0.f)) continue;
        memcpy(s.arm[k], m.arms[k], sizeof s.arm[k]);
        PUT(s.wrist[k], -6.f, 0.f, 30.f);
        if (m.palms) doll_aim(&s, k, v3(0.95f, 0.f, 0.3f), v3(-0.2f, -0.45f, 0.88f));
    }
#undef F
#define LESS(a, b, c) do { s.hips[0] *= a; s.pelvis[2] *= b; s.chest[2] *= c; } while (0)
    if (is_(style, "pushing")) {
        // Its weight on what it pushes, one foot far behind.
        PUT(s.hips, 0.f, -0.10f, s.hips[2] - 0.03f);
        PUT(s.pelvis, s.pelvis[0] + 6.f, 0.f, 0.f);
        s.chest[1] = s.chest[2] = 0.f;
        PUT(feet[0], 1.1f, 0.06f, 4.f);
        PUT(feet[1], 1.2f, -0.42f, 14.f);
    } else if (is_(style, "wading")) {
        LESS(0.3f, 0.3f, 0.3f);
        feet[0][0] *= 1.1f;
        feet[1][0] *= 1.2f;
    } else if (is_(style, "balancing")) {
        // One foot before the other on one line.
        PUT(s.hips, 0.f, 0.f, s.hips[2] - 0.01f);
        ZERO(s.pelvis);
        PUT(s.chest, 3.f, 0.f, 0.f);
        PUT(feet[0], 0.05f, 0.17f, 0.f);
        PUT(feet[1], 0.05f, -0.17f, 3.f);
    } else if (is_(style, "proud")) {
        // Chest out and chin up, a foot set forward, the hands a little behind it.
        LESS(0.80f, 0.75f, 0.70f);
        s.chest[0] -= 3.f;
        for (int k = 0; k < 2; k++) if (hangs[k]) s.arm[k][0] += 12.f;
    } else if (is_(style, "heavy")) {
        LESS(0.6f, 0.6f, 0.6f);
    } else if (is_(style, "cocky")) {
        // Its weight all on one leg, the hip right out, the chin up and the head on one side.
        LESS(1.35f, 1.3f, 1.3f);
        s.chest[1] -= 6.f;
        s.head[2] += 5.f;
        feet[0][1] += 0.05f;
    } else if (is_(style, "elegant")) {
        LESS(1.15f, 1.25f, 1.1f);
        feet[0][0] *= 0.7f;
        feet[0][1] += 0.07f;
        s.head[2] += 2.f;
    } else if (is_(style, "limp")) {
        s.hips[0] -= 0.02f;
        s.pelvis[2] += 3.f;
        s.chest[2] -= 5.f;
    } else if (is_(style, "scared")) {
        for (int k = 0; k < 2; k++) if (hangs[k] && s.aim[k][4] <= 0.f) { PUT(s.arm[k], -14.f, -18.f, 0.44f, 6.f); PUT(s.wrist[k], 10.f, 0.f, 20.f); }
    } else if (is_(style, "wounded")) {
        // A hand on where it hurts.
        s.chest[1] += 5.f;
        if (hangs[1] && s.aim[1][4] <= 0.f) { PUT(s.arm[1], -44.f, -58.f, 0.60f, 34.f); PUT(s.wrist[1], 10.f, 0.f, 30.f); }
    } else if (is_(style, "wary")) {
        // Side on, a foot back to go from.
        LESS(0.3f, 0.3f, 0.3f);
        if (hangs[0] && hangs[1]) { s.pelvis[1] -= 16.f; feet[0][1] += 0.10f; feet[1][1] -= 0.14f; feet[1][2] += 14.f; }
    } else if (is_(style, "angry")) {
        LESS(0.4f, 0.4f, 0.4f);
        feet[0][0] *= 1.12f;
        feet[1][0] *= 1.12f;
    } else if (is_(style, "happy")) {
        // Open and light on its feet, the head on one side.
        s.chest[2] *= 1.3f;
        s.head[2] += 5.f;
        feet[0][1] += 0.05f;
        for (int k = 0; k < 2; k++) if (hangs[k]) { s.arm[k][0] += 14.f; s.arm[k][1] += 7.f; s.arm[k][2] -= 0.03f; }
    } else if (is_(style, "old")) {
        LESS(0.6f, 0.6f, 0.6f);
        s.head[0] -= 14.f;
    }
#undef LESS
    *to = s;
}
