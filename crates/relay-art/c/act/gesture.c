#include "act/show.h"

static const Lag QUIET = {.hips = -0.05, .pelvis = -0.04, .chest = -0.01, .arm = {0.03, 0.02}, .wrist = {0.08, 0.06}};
static Lag with_head(Lag l, double head) { l.head = head; return l; }
static float real_or(RRealOpt x, double or_) { return (float)(x.is ? x.v : or_); }
static float sign(float x) { return signbit(x) ? -1.f : 1.f; }

/// A look laid on what one part of it does: `at` when, `by` how much of `v`.
static void lay(Mem *m, Keys *keys, const double *at, const float *by, size_t n, V3 v) {
    Keys had = {0}, out = {0};
    for (size_t i = 0; i < n; i++) { Key k = {.t = at[i], .ease = EASE_SMOOTH}; member_along(*keys, 3, at[i], -1., k.c); PUSH(m, had, k); }
    for (size_t i = 0; i < keys->n; i++) if (keys->p[i].t <= at[0] || keys->p[i].t >= at[n - 1]) PUSH(m, out, keys->p[i]);
    for (size_t i = 0; i < n; i++) {
        Key k = had.p[i];
        for (int j = 0; j < 3; j++) k.c[j] += v.c[j] * by[i];
        size_t a = 0, z = out.n;
        while (a < z) { size_t mid = (a + z) / 2; if (out.p[mid].t < k.t) a = mid + 1; else z = mid; }
        PUSH(m, out, k);
        for (size_t j = out.n - 1; j > a; j--) out.p[j] = out.p[j - 1];
        out.p[a] = k;
    }
    *keys = out;
}
/// A look to a side laid on what the head does: the head there and back, the chest a little with it.
static void glance(Show *s, double t, bool left, float much) {
    float m = left ? 1.f : -1.f;
    // One that is wary looks further round, and one at its ease hardly turns its head.
    Manner own = manner_of((Text){s->style, strlen(s->style)});
    float far = 1.f + 0.7f * (float)own.look;
    float turned = chance_within(&s->dice, 9.f, 24.f) * far * much * m, down = chance_within(&s->dice, -2.f, 6.f) * much;
    double long_ = (double)chance_within(&s->dice, 0.9f, 1.7f) * s->d.slow, go = 0.30 * s->d.slow;
    lay(s->m, &s->s.head, (double[5]){t, t + go, t + go + long_ * 0.5, t + go + long_, t + 2.3 * go + long_}, (float[5]){0.f, 1.f, 1.03f, 0.97f, 0.f}, 5, v3(down, turned, turned * 0.06f));
    lay(s->m, &s->s.chest, (double[4]){t + 0.08, t + go * 1.6, t + go + long_, t + 2.6 * go + long_}, (float[4]){0.f, 1.f, 0.95f, 0.f}, 4, v3(0.f, turned * 0.16f, 0.f));
}
/// Stands, breathes, moves its weight, looks about: other each seed.
void gesture_idle(Show *s, const RPlay *p) {
    double slow = s->d.slow, long_ = p->seconds.is ? p->seconds.v : 6. * slow, t0 = s->now;
    DollSet g = s->stance.set;
    s->dice = chance_new(p->seed);
    float much = (float)within(p->power, 0., 2.);
    const char *style = s->style, *name = s->stance.name;
    Manner own = manner_of((Text){style, strlen(style)});
    float hard = eq(style, "wounded") ? 0.7f : ONE_OF(style, "tired", "scared") ? 0.55f : eq(style, "angry") ? 0.45f : ONE_OF(style, "drunk", "old") ? 0.2f : 0.f;
    if (hard > 0.f) { s->breath.n = 0; key1(s->m, &s->breath, 0., hard, EASE_HOLD); }
    // One that is not sure of its feet is never still on them.
    if (own.wander > 0.) { s->drift.n = 0; key1(s->m, &s->drift, 0., 1.f + 4.f * (float)own.wander, EASE_HOLD); }
    Chance *d = &s->dice;
    // A guard bobs on its legs; one at its ease moves its weight over and back, and looks about.
    if (!ONE_OF(name, "relaxed", "attention", "hips", "crossed", "carry")) {
        size_t n = place(round(long_ / (0.95 * slow)));
        n = (n ? n : 1) * 2;
        for (size_t i = 1; i < n; i++) {
            DollSet q = g;
            float up = i % 2 == 1 ? 1.f : -0.25f, a = chance_within(d, 0.7f, 1.2f) * much, b = chance_within(d, -1.f, 1.f) * much;
            q.hips[2] -= 0.016f * up * a;
            q.hips[0] += 0.010f * b;
            q.hips[1] -= 0.008f * up;
            q.chest[0] += 1.6f * up * a;
            q.chest[1] += 1.6f * b;
            for (int k = 0; k < 2; k++) { q.arm[k][1] += 2.6f * up * a * (k == 0 ? 1.f : 0.8f); q.arm[k][0] += 1.6f * b; q.arm[k][2] -= 0.012f * up; }
            Lag l = doll_EASILY;
            l.hips = -0.04;
            l.chest = 0.02;
            l.arm[0] = 0.08; l.arm[1] = 0.10;
            l.wrist[0] = 0.16; l.wrist[1] = 0.18;
            show_key(s, t0 + long_ * (double)i / (double)n, &q, &l, EASE_SMOOTH);
        }
        if (long_ > 3.) { double at = t0 + long_ * (double)chance_within(d, 0.3f, 0.6f); glance(s, at, (d->at & 1) == 0, 0.5f * much); }
    } else {
        // Onto the other leg.
        DollSet m = g;
        PUTS(m.hips, -g.hips[0], g.hips[1], g.hips[2]);
        PUTS(m.pelvis, g.pelvis[0], -g.pelvis[1] * 0.6f, -g.pelvis[2]);
        PUTS(m.chest, g.chest[0], -g.chest[1] * 0.6f, -g.chest[2]);
        float x = ONE_OF(name, "attention", "crossed") ? 0.12f : chance_within(d, 0.75f, 1.f) * leastf(much, 1.f);
        DollSet o = doll_mix(&g, &m, x);
        for (int k = 0; k < 2; k++) { o.arm[k][0] += chance_within(d, -3.f, 3.f); o.arm[k][1] += chance_within(d, -0.5f, 2.f); o.wrist[k][0] += chance_within(d, -4.f, 5.f); }
        double a = (double)chance_within(d, 0.26f, 0.36f), b = (double)chance_within(d, 0.70f, 0.80f), over = 0.75 * slow;
        if (long_ > 2.6 * slow) {
            size_t n = place(round(long_ / (7. * slow)));
            if (!n) n = 1;
            double one = long_ / (double)n;
            for (size_t i = 0; i < n; i++) {
                double at = t0 + one * (double)i;
                DollSet g2 = g;
                if (n > 1) for (int k = 0; k < 2; k++) { g2.arm[k][0] += chance_within(d, -2.f, 2.f); g2.wrist[k][0] += chance_within(d, -3.f, 3.f); }
                show_key(s, at + one * a, i == 0 ? &g : &g2, &doll_EASILY, EASE_SMOOTH);
                // The hips dip as they cross.
                DollSet dip = doll_mix(&g, &o, 0.55f), past = doll_mix(&g, &o, 1.08f);
                dip.hips[2] -= 0.006f * much;
                dip.chest[0] += 1.2f * much;
                show_key(s, at + one * a + over * 0.5, &dip, &doll_EASILY, EASE_SMOOTH);
                memcpy(past.aim, g.aim, sizeof g.aim);
                show_key(s, at + one * a + over, &past, &doll_EASILY, EASE_SMOOTH);
                show_key(s, at + one * a + over * 1.6, &o, &doll_EASILY, EASE_SMOOTH);
                show_key(s, at + one * b, &o, &doll_EASILY, EASE_SMOOTH);
                dip = doll_mix(&o, &g, 0.5f);
                dip.hips[2] -= 0.005f * much;
                show_key(s, at + one * b + over * 0.5, &dip, &doll_EASILY, EASE_SMOOTH);
                // The free heel gives as its weight comes off it.
                int free_ = show_side(s, 1);
                const float *v = s->spot[free_];
                show_plant(s, free_, at + one * a + over * 0.2);
                show_foot(s, free_, at + one * a + over * 1.1, v[0], v[1], 0.f, 7.f * x, 0.f, v[2], 0.f, EASE_SMOOTH);
                show_foot(s, free_, at + one * b, v[0], v[1], 0.f, 6.f * x, 0.f, v[2], 0.f, EASE_SMOOTH);
                show_foot(s, free_, at + one * b + over * 0.7, v[0], v[1], 0.f, 0.f, 0.f, v[2], 0.f, EASE_STOP);
                bool left = chance_roll(d) < 0.5f;
                double when = at + one * (double)chance_within(d, 0.04f, 0.12f);
                glance(s, when, left, 0.7f * much);
                when = at + one * (double)chance_within(d, 0.48f, 0.56f);
                glance(s, when, !left, much);
            }
        }
    }
    s->now = t0 + long_;
    show_key(s, s->now, &g, &doll_TOGETHER, EASE_SMOOTH);
    if (s->looped) for (int k = 0; k < 2; k++) show_plant(s, show_side(s, k), s->now);
    show_close(s, s->now);
}

/// The head to a place or a side, the chest after it when it is far, and back unless it is held to the end.
bool gesture_look(Show *s, const RPlay *p, const char **why) {
    const Doll *d = &s->d;
    double t = s->now;
    V3 eyes = add(s->base.at, v3(0.f, 0.f, d->neck.n ? AT(d->rest, d->neck.p[d->neck.n - 1]).t.c[2] + 0.08f * d->size : 1.6f * d->size));
    float yaw = real_or(p->way, 0.), down = -real_or(p->high, 0.);
    if (p->at) {
        V3 v;
        if (!show_place(s, p->at, "look() `at`", &v, why)) return false;
        V3 to = sub(v, eyes);
        yaw = show_toward(eyes, v) - s->base.yaw;
        down = to_degrees(-atan2f(to.c[2], hypot2(to.c[0], to.c[1])));
    }
    yaw = remf(yaw + 540.f, 360.f) - 180.f;
    if (fabsf(yaw) > 115.f) { *why = rig_words(s->m, "look() is %.0f degrees round: turn() first, a neck and a back go to 115", (double)fabsf(yaw)); return false; }
    float m = s->other ? -1.f : 1.f, far = fabsf(yaw);
    DollSet g = s->stance.set, q = g;
    // The chest helps past what a neck does easily, the hips past that.
    float chest = mostf(far - 22.f, 0.f) * 0.42f * sign(yaw), hips = mostf(far - 70.f, 0.f) * 0.35f * sign(yaw);
    PUTS(q.head, withinf(down, -50.f, 55.f), yaw * m, (yaw * 0.05f + fabsf(down) * 0.04f * sign(yaw)) * m);
    q.chest[1] += chest * m;
    q.chest[0] += down * 0.12f;
    q.pelvis[1] += hips * m;
    for (int k = 0; k < 2; k++) q.arm[k][0] += chest * m * SIDE_OF(k) * -0.35f;
    double go = (0.22 + 0.0026 * (double)far) * (p->seconds.is ? p->seconds.v / 0.35 : d->slow);
    // The chin dips on its way round.
    DollSet mid = doll_mix(&g, &q, 0.55f), over = doll_mix(&g, &q, 1.03f);
    mid.head[0] += 3.f + far * 0.05f;
    static const Lag LAG = {.hips = 0.10, .pelvis = 0.10, .chest = 0.07, .shoulder = 0.10, .arm = {0.14, 0.16}, .wrist = {0.22, 0.22}};
    show_key(s, t + 0.04, &g, &doll_TOGETHER, EASE_SMOOTH);
    show_key(s, t + 0.04 + go * 0.5, &mid, &LAG, EASE_SMOOTH);
    show_key(s, t + 0.04 + go, &over, &LAG, EASE_SMOOTH);
    show_key(s, t + 0.04 + go * 1.6, &q, &LAG, EASE_SMOOTH);
    show_event(s, "look", t, -1., NO_BONE);
    double back = t + go * 1.6 + (p->hold > 0. ? p->hold : 0.9 * d->slow);
    show_key(s, back, &q, &LAG, EASE_SMOOTH);
    mid = doll_mix(&q, &g, 0.5f);
    mid.head[0] += 2.f + far * 0.04f;
    show_key(s, back + go * 0.6, &mid, &LAG, EASE_SMOOTH);
    over = doll_mix(&q, &g, 1.02f);
    show_key(s, back + go * 1.2, &over, &LAG, EASE_SMOOTH);
    s->now = back + go * 1.9 + 0.1;
    show_key(s, s->now, &g, &doll_TOGETHER, EASE_STOP);
    return true;
}

/// An arm put so that its hand, or what it holds, is at a place told in the body's own terms: left, ahead and up in arm's lengths from between
/// its shoulders.
float gesture_reach(const Show *s, DollSet *set, int k, V3 p) {
    DollSet own = show_own(s, set);
    V3 mid = lerp(doll_shoulder(&s->d, 0, &own, &s->base), doll_shoulder(&s->d, 1, &own, &s->base), 0.5f);
    float m = s->other ? -1.f : 1.f, arm = s->d.arm;
    return show_hand_at(s, k, set, add(mid, quat_turn(base_turn(&s->base), v3(p.c[0] * arm * m, -p.c[1] * arm, p.c[2] * arm))));
}
/// The same with the hand turned as it goes there easily.
static void eased(const Show *s, DollSet *set, int k, V3 p) { gesture_reach(s, set, k, p); doll_ease(&s->d, k, set, NULL); gesture_reach(s, set, k, p); }

/// Held, and back to how it stands.
static void end_of(Show *s, double t, const DollSet *last, double pace, double hold) {
    DollSet g = s->stance.set, mid = doll_mix(last, &g, 0.55f), over = doll_mix(last, &g, 1.04f);
    if (hold > 0.05) show_key(s, t + hold, last, &doll_TOGETHER, EASE_SMOOTH);
    t = t + hold;
    for (int k = 0; k < 2; k++) if (last->arm[k][1] > -30.f) mid.arm[k][2] = leastf(mid.arm[k][2], 0.82f);
    show_key(s, t + 0.26 * pace, &mid, &doll_EASILY, EASE_SMOOTH);
    memcpy(over.aim, g.aim, sizeof g.aim);
    show_key(s, t + 0.52 * pace, &over, &doll_EASILY, EASE_SMOOTH);
    s->now = t + 0.74 * pace;
    show_key(s, s->now, &g, &doll_EASILY, EASE_STOP);
    show_close(s, t + 0.45 * pace);
    for (int k = 0; k < 2; k++) show_plant(s, k, s->now);
}

typedef struct { Show *s; const RPlay *p; const char *kind; double t, pace, hold; float much; DollSet g; } Doing;
#define A(x) (q->t + (x) * q->pace)
#define KEY(at, set, lag) show_key(s, at, set, lag, EASE_SMOOTH)
static void far_note(const Doing *q, float short_) {
    if (short_ > 0.02f * q->s->d.size) PUSH(q->s->m, q->s->notes, rig_words(q->s->m, "gesture(\"%s\") stays %.0f cm short of `at`: stand it nearer", q->kind, (double)(short_ * 100.f)));
}
static bool wanted(const Doing *q, V3 usual, V3 *v, V3 *own, const char **why) {
    Show *s = q->s;
    *v = usual;
    if (q->p->at && !show_place(s, q->p->at, "gesture() `at`", v, why)) return false;
    *own = base_own(&s->base, *v);
    if (own->c[1] > -0.02f) { *why = rig_words(s->m, "gesture(\"%s\"): `at` is behind it: turn() to it first", q->kind); return false; }
    return true;
}

static double nods(Doing *q, size_t n) {
    Show *s = q->s;
    bool nod = eq(q->kind, "nod");
    static const float WAVE[3] = {-0.25f, 1.f, -0.35f};
    for (size_t i = 0; i <= 2 * n; i++) {
        float x = WAVE[i == 0 ? 0 : 1 + (i + 1) % 2] * (1.f - 0.5f * (float)i / (float)(2 * n)) * q->much;
        DollSet o = q->g;
        if (nod) { o.head[0] += 17.f * x; o.chest[0] += 2.5f * x; }
        else { if (i % 2 != 1) x = x * 2.4f; o.head[1] += 22.f * x; o.head[0] += 3.f; o.chest[1] += 2.f * x; }
        KEY(A(0.10 + 0.15 * (double)i), &o, &QUIET);
    }
    return 0.10 + 0.30 * (double)n;
}
static V3 mirrored(const Show *s, V3 v) { V3 q = base_own(&s->base, v); return v3(q.c[0] * (s->other ? -1.f : 1.f), q.c[1], q.c[2]); }
static bool points(Doing *q, DollSet *last, const char **why) {
    Show *s = q->s;
    const RPlay *p = q->p;
    DollSet g = q->g, o = g, a = g;
    V3 to = {{0}};
    if (p->at && !show_place(s, p->at, "gesture() `at`", &to, why)) return false;
    // From the feet: it gathers a little, goes over the other leg and turns that shoulder after what it means.
    PUTS(o.shoulder[1], 6.f, 12.f);
    o.pelvis[1] += 7.f;
    o.chest[0] += 3.f;
    o.chest[1] += 12.f;
    o.chest[2] += 2.f;
    o.hips[1] -= 0.030f;
    o.hips[0] += 0.026f;
    o.hips[2] -= 0.004f;
    if (!(s->stance.aims[0] || doll_armed(&s->d, show_side(s, 0)))) { o.arm[0][0] += 10.f; o.arm[0][1] += 9.f; o.arm[0][2] *= 0.93f; o.arm[0][3] += 8.f; }
    a.hips[2] -= 0.012f;
    a.hips[0] -= 0.010f;
    a.chest[0] += 2.f;
    a.chest[1] -= 6.f;
    a.shoulder[1][0] -= 3.f;
    a.arm[1][2] *= 0.92f;
    a.head[0] += 3.f;
    KEY(A(0.09), &a, &doll_TOGETHER);
    DollSet own = show_own(s, &o);
    V3 from = mirrored(s, doll_shoulder(&s->d, show_side(s, 1), &own, &s->base)), v;
    if (p->at) v = sub(mirrored(s, to), from);
    else { float w = to_radians(real_or(p->way, 0.)); v = v3(sinf(w), -cosf(w), sinf(to_radians(real_or(p->high, 0.)))); }
    float way[2];
    doll_told(1, v, way);
    float az = way[0], el = way[1];
    if (az > 130.f || az < -80.f) { *why = "gesture(\"point\") is behind it: turn() first, or use the other `hand`"; return false; }
    PUTS(o.arm[1], az, el, 0.975f, 10.f);
    doll_aim(&o, 1, v3(0.55f, 0.f, 0.83f), unit(v));
    PUTS(o.head, -el * 0.8f, withinf(-az, -60.f, 60.f), 0.f);
    doll_ease(&s->d, 1, &o, NULL);
    DollSet b = doll_mix(&g, &o, 0.42f), over = o;
    PUTS(b.arm[1], az * 0.6f + 12.f, el * 0.5f - 24.f, 0.58f, 18.f);
    memcpy(b.head, o.head, sizeof b.head);
    memcpy(b.aim[1], o.aim[1], sizeof b.aim[1]);
    b.aim[1][4] = 0.4f;
    show_fingers(s, 1, A(0.08), "relaxed", 1.f);
    show_fingers(s, 1, A(0.30), "point", 1.f);
    Lag l = with_head(QUIET, -0.08);
    KEY(A(0.20), &b, &l);
    over.arm[1][1] += 3.f;
    over.shoulder[1][1] += 2.f;
    over.chest[0] += 2.f;
    over.chest[1] += 3.f;
    over.hips[1] -= 0.008f;
    KEY(A(0.38), &over, &QUIET);
    KEY(A(0.52), &o, &QUIET);
    *last = o;
    return true;
}
static void bows(Doing *q, DollSet *last) {
    Show *s = q->s;
    DollSet o = q->g, b = q->g;
    float deep = 0.55f + 0.45f * q->much;
    PUTS(o.hips, 0.f, 0.10f * deep, -0.03f);
    PUTS(o.pelvis, 34.f * deep, 0.f, 0.f);
    PUTS(o.chest, 16.f * deep, 0.f, 0.f);
    PUTS(o.head, 54.f * deep, 0.f, 0.f);
    PUTS(o.arm[0], 118.f, -62.f, 0.80f, 20.f);
    PUTS(o.arm[1], -44.f, -48.f, 0.56f, 34.f);
    PUTS(o.wrist[1], 6.f, 0.f, 50.f);
    b.chest[0] -= 4.f;
    b.head[0] -= 3.f;
    PUTS(b.arm[1], 44.f, -34.f, 0.72f, 24.f);
    PUTS(b.arm[0], 60.f, -66.f, 0.9f, 14.f);
    KEY(A(0.22), &b, &QUIET);
    Lag l = QUIET;
    l.pelvis = -0.05; l.chest = 0.; l.head = 0.04; l.arm[0] = 0.; l.arm[1] = -0.06;
    DollSet over = doll_mix(&q->g, &o, 1.03f);
    KEY(A(0.74), &over, &l);
    KEY(A(0.92), &o, &QUIET);
    *last = o;
}
static DollSet clapped(const Doing *q, float wide) {
    DollSet o = q->g;
    PUTS2(o.shoulder, 4.f, 6.f);
    for (int k = 0; k < 2; k++) {
        doll_aim(&o, k, v3(0.12f, 0.42f, 0.90f), v3(0.42f, -0.82f, 0.38f));
        eased(q->s, &o, k, v3(SIDE_OF(k) * (0.045f + wide), 0.50f - 0.1f * wide, -0.20f));
    }
    o.head[0] += 2.f;
    return o;
}
static double claps(Doing *q, size_t n, DollSet *last) {
    Show *s = q->s;
    DollSet o = clapped(q, 0.17f), c = clapped(q, 0.f);
    for (int k = 0; k < 2; k++) show_fingers(s, k, A(0.2), "flat", 1.f);
    for (size_t i = 0; i < n; i++) {
        KEY(A(0.30 + 0.26 * (double)i), &o, &QUIET);
        double x = A(0.41 + 0.26 * (double)i);
        KEY(x, &c, &doll_TOGETHER);
        show_event(s, "clap", x, -1., NO_BONE);
    }
    *last = o;
    return 0.34 + 0.26 * (double)n;
}
static void brow(const Show *s, DollSet *o) {
    const Doll *d = &s->d;
    float h = 0.2f;
    if (d->neck.n) h = (AT(d->rest, d->neck.p[d->neck.n - 1]).t.c[2] - (d->has_arm[1] ? AT(d->rest, d->arms[1][0]).t.c[2] : 0.f)) / d->arm;
    gesture_reach(s, o, 1, v3(-0.40f, 0.18f, h + 0.14f));
}
static void salutes(Doing *q, DollSet *last) {
    Show *s = q->s;
    DollSet o = q->g;
    PUTS(o.hips, 0.f, -0.012f, 0.004f);
    PUTS(o.pelvis, 0.f, 0.f, 0.f);
    PUTS(o.chest, -6.f, 0.f, 0.f);
    PUTS(o.head, 2.f, 0.f, 0.f);
    PUTS(o.shoulder[1], 8.f, 4.f);
    PUTS(o.shoulder[0], 0.f, -8.f);
    if (!(s->stance.aims[0] || doll_armed(&s->d, show_side(s, 0)))) { PUTS(o.arm[0], 14.f, -86.f, 0.985f, 4.f); show_fingers(s, 0, A(0.12), "salute", 1.f); }
    o.arm[1][3] = 50.f;
    doll_aim(&o, 1, v3(0.10f, -0.52f, -0.84f), v3(0.80f, -0.10f, 0.58f));
    brow(s, &o);
    DollSet b = doll_mix(&q->g, &o, 0.4f), over = o;
    PUTS(b.arm[1], 58.f, -20.f, 0.70f, 40.f);
    b.hips[2] -= 0.010f;
    b.chest[0] += 4.f;
    b.head[0] += 3.f;
    show_fingers(s, 1, A(0.12), "salute", 1.f);
    KEY(A(0.16), &b, &QUIET);
    // It snaps up to the brow, a little too far, and all of it is drawn up under it.
    over.chest[0] -= 2.5f;
    over.head[0] -= 2.f;
    over.hips[2] += 0.004f;
    brow(s, &over);
    over.arm[1][1] += 2.f;
    over.shoulder[1][0] += 3.f;
    Lag l = QUIET;
    l.wrist[0] = 0.02; l.wrist[1] = 0.01;
    KEY(A(0.31), &over, &l);
    KEY(A(0.44), &o, &doll_TOGETHER);
    *last = o;
}
static void prays(Doing *q, DollSet *last) {
    Show *s = q->s;
    DollSet o = q->g;
    o.hips[2] -= 0.004f;
    PUTS(o.chest, 7.f, 0.f, 0.f);
    PUTS(o.head, 26.f, 0.f, 0.f);
    PUTS2(o.shoulder, 0.f, 8.f);
    for (int k = 0; k < 2; k++) { doll_aim(&o, k, v3(0.f, 0.97f, 0.24f), v3(0.10f, -0.24f, 0.97f)); eased(s, &o, k, v3(SIDE_OF(k) * 0.030f, 0.37f, -0.36f)); }
    DollSet b = doll_mix(&q->g, &o, 0.5f);
    for (int k = 0; k < 2; k++) { PUTS(b.arm[k], 26.f, -48.f, 0.62f, 14.f); memcpy(b.aim[k], o.aim[k], sizeof b.aim[k]); b.aim[k][4] = 0.5f; }
    for (int k = 0; k < 2; k++) show_fingers(s, k, A(0.4), "pray", 1.f);
    KEY(A(0.30), &b, &QUIET);
    Lag l = with_head(QUIET, 0.1);
    KEY(A(0.70), &o, &l);
    *last = o;
}
/// One hand, then the other, then both: beats of what is said.
static double talks(Doing *q, size_t n, DollSet *last) {
    Show *s = q->s;
    Chance *d = &s->dice;
    for (int k = 0; k < 2; k++) show_fingers(s, k, A(0.2), "open", 0.8f);
    for (size_t i = 0; i < n; i++) {
        static const int WHO[3] = {1, 0, 2};
        int who = WHO[i % 3];
        DollSet o = q->g;
        float up = chance_within(d, -34.f, -20.f);
        for (int k = 0; k < 2; k++) {
            if (who == k || who == 2) {
                float a = chance_within(d, 10.f, 34.f), r = chance_within(d, 0.60f, 0.74f), x = chance_within(d, -16.f, 4.f), z = chance_within(d, -60.f, -20.f);
                PUTS(o.arm[k], a, up, r, 8.f);
                PUTS(o.wrist[k], x, 0.f, z);
                PUTS(o.shoulder[k], 3.f, 4.f);
            } else { PUTS(o.arm[k], 18.f, -58.f, 0.74f, 8.f); PUTS(o.wrist[k], 8.f, 0.f, 20.f); }
        }
        float m = who == 0 ? 1.f : who == 1 ? -1.f : 0.f;
        // What it says next it says with its weight on the other foot, and it leans to who hears it.
        float lean = chance_within(d, 0.4f, 1.f) * q->much;
        o.hips[0] += 0.022f * m;
        o.hips[1] -= 0.014f * lean;
        o.pelvis[0] += 2.f * lean;
        o.pelvis[2] += 1.5f * m;
        o.chest[0] += (who == 2 ? -4.f : 5.f) * lean;
        o.chest[1] += -8.f * m;
        o.chest[2] += 3.f * m;
        float nod = chance_within(d, -6.f, 6.f), side = chance_within(d, 3.f, 12.f);
        PUTS(o.head, 2.f + nod, side * (m == 0.f ? -1.f : m), 6.f * m);
        DollSet down = o;
        for (int k = 0; k < 2; k++) if (who == k || who == 2) { down.arm[k][1] -= 9.f; down.wrist[k][0] += 14.f; }
        down.head[0] += 5.f;
        double a = 0.30 + 0.62 * (double)i;
        KEY(A(a), &o, &QUIET);
        KEY(A(a + 0.16), &down, &QUIET);
        DollSet mid = doll_mix(&o, &down, 0.3f);
        KEY(A(a + 0.40), &mid, &QUIET);
        *last = o;
    }
    return 0.30 + 0.62 * (double)n;
}
static void thinks(Doing *q, DollSet *last) {
    Show *s = q->s;
    DollSet o = q->g;
    PUTS(o.chest, 6.f, -4.f, -2.f);
    PUTS(o.head, 12.f, 8.f, 5.f);
    PUTS(o.arm[0], -48.f, -40.f, 0.52f, 22.f);
    PUTS(o.wrist[0], 4.f, 0.f, 40.f);
    PUTS(o.shoulder[1], 2.f, 8.f);
    doll_aim(&o, 1, v3(0.5f, 0.62f, 0.6f), v3(0.55f, 0.18f, 0.80f));
    eased(s, &o, 1, v3(-0.02f, 0.27f, 0.10f));
    show_fingers(s, 1, A(0.4), "point", 0.7f);
    DollSet b = doll_mix(&q->g, &o, 0.45f);
    PUTS(b.arm[1], 10.f, -34.f, 0.60f, 14.f);
    KEY(A(0.30), &b, &QUIET);
    KEY(A(0.66), &o, &QUIET);
    PUTS(o.head, 6.f, -8.f, -2.f);
    KEY(A(1.3), &o, &QUIET);
    *last = o;
}

/// Both hands put to the sides of something wide.
static float both_at(const Show *s, DollSet *set, V3 p, float half, float more) {
    float o = 0.f;
    V3 to[2];
    for (int k = 0; k < 2; k++) to[k] = add(p, quat_turn(base_turn(&s->base), v3((half + more * s->d.size) * SIDE_OF(show_side(s, k)), 0.f, 0.f)));
    for (int k = 0; k < 2; k++) o = mostf(o, show_hand_at(s, k, set, to[k]));
    return o;
}
/// Something wide with both hands, from the floor to before its chest and back: `carry` is how it stands with it.
static bool lifts(Doing *q, const char **why) {
    Show *s = q->s;
    const Doll *d = &s->d;
    bool up = eq(q->kind, "lift");
    Stance carry = stance_of("carry", d, s->style);
    if (!up && !eq(s->stance.name, "carry")) { s->stance = carry; if (q->t > 0.) show_home(s, 0.5 * d->slow); }
    q->t = s->now;
    double hold = q->hold, pace = q->pace;
    DollSet c = carry.set, g = q->g;
    V3 v, o;
    float leg = d->leg;
    if (!wanted(q, base_point(&s->base, v3(0.f, -0.50f * leg, 0.13f * d->size)), &v, &o, why)) return false;
    // As far apart as it has its hands when it carries.
    V3 h0 = show_hand_of(s, 0, &c), h1 = show_hand_of(s, 1, &c);
    float half = 0.5f * hypot2(h0.c[0] - h1.c[0], h0.c[1] - h1.c[1]);
    // How heavy it is: what `power` says, one a full crate.
    float much = leastf(q->much, 1.6f), down = clamp01f((1.0f * leg - o.c[2]) / leg), short_ = 0.f;
    DollSet low = c;
    PUTS(low.hips, 0.f, 0.17f * down, -0.46f * down);
    PUTS(low.pelvis, 36.f * down, 0.f, 0.f);
    PUTS(low.chest, 24.f * down, 0.f, 0.f);
    PUTS(low.head, 16.f * down, 0.f, 0.f);
    PUTS2(low.shoulder, -3.f, 9.f);
    for (int i = 0; i <= 10; i++) {
        float k = (float)i / 10.f;
        if (k > 0.f) { PUTS(low.hips, 0.f, 0.17f * down - 0.08f * k, (-0.46f - 0.14f * k) * down); low.pelvis[0] = (36.f + 20.f * k) * down; low.chest[0] = (24.f + 20.f * k) * down; }
        short_ = both_at(s, &low, v, half, 0.f);
        if (short_ <= 0.01f * d->size) break;
    }
    far_note(q, short_);
    DollSet wide = low, half_way = doll_mix(&low, &c, 0.5f), over = c;
    both_at(s, &wide, v, half, 0.05f);
    // Under the load: the legs drive while the back stays as it is, and it comes up close to the shins.
    PUTS(half_way.hips, 0.f, 0.13f, -0.24f);
    PUTS(half_way.pelvis, 27.f * down, 0.f, 0.f);
    PUTS(half_way.chest, 15.f * down, 0.f, 0.f);
    PUTS(half_way.head, -4.f, 0.f, 0.f);
    PUTS2(half_way.shoulder, -5.f, 7.f);
    both_at(s, &half_way, base_point(&s->base, v3(0.f, -0.34f * leg, 0.5f * mostf(leg, o.c[2] * 2.f))), half, 0.f);
    // Leant back from it until it is over its feet.
    PUTS(over.hips, 0.f, -0.045f * much, 0.004f);
    over.pelvis[0] -= 4.f * much;
    over.chest[0] -= 6.f * much;
    PUTS(over.head, 2.f, 0.f, 0.f);
    for (int k = 0; k < 2; k++) { over.arm[k][1] += 3.f; over.shoulder[k][0] += 3.f; }
    size_t hands[2] = {show_hand(s, 0), show_hand(s, 1)};
    if (up) {
        float feet[2][3];
        for (int k = 0; k < 2; k++) show_stood(s, show_side(s, k), carry.feet[k], feet[k]);
        for (int k = 1; k >= 0; k--) {
            int kk = show_side(s, k);
            double a = k ? 0.04 : 0.20;
            if (hypot2(feet[k][0] - s->spot[kk][0], feet[k][1] - s->spot[kk][1]) > 0.02f * leg) show_step(s, kk, A(a), A(a + 0.20), feet[k], 0.05f);
        }
        DollSet b = doll_mix(&g, &wide, 0.5f);
        for (int k = 0; k < 2; k++) b.arm[k][2] = 0.70f;
        PUTS(b.head, 22.f, 0.f, 0.f);
        Lag l = with_head(QUIET, -0.12);
        KEY(A(0.34), &b, &l);
        KEY(A(0.66), &wide, &QUIET);
        KEY(A(0.80) + hold, &low, &doll_TOGETHER);
        for (int k = 0; k < 2; k++) { show_fingers(s, k, A(0.30), "open", 1.f); show_fingers(s, k, A(0.80) + hold, "cup", 1.f); show_event(s, "grab", A(0.80) + hold, -1., hands[k]); }
        // It takes the weight before that leaves the floor: arms long, shoulders drawn down.
        DollSet taut = low;
        taut.hips[2] += 0.035f;
        taut.hips[1] += 0.02f;
        taut.chest[0] -= 5.f;
        taut.head[0] = -2.f;
        // One arm after the other, each shoulder drawn down just before its hand is put.
        for (int k = 0; k < 2; k++) {
            taut.shoulder[k][0] -= 4.f;
            show_hand_at(s, k, &taut, add(v, quat_turn(base_turn(&s->base), v3((half + 0.f * d->size) * SIDE_OF(show_side(s, k)), 0.f, 0.f))));
        }
        double by = 1. + 0.10 * ((double)much - 1.);
#define Z(x) (A((x) * by) + hold)
        KEY(Z(1.00), &taut, &doll_TOGETHER);
        l = (Lag){.chest = 0.04, .head = -0.04, .arm = {0.02, 0.02}};
        KEY(Z(1.32), &half_way, &l);
        l = (Lag){.chest = 0.03, .arm = {0.03, 0.03}};
        KEY(Z(1.66), &over, &l);
        fight_puff(s, q->t, Z(1.7), 0.35f * much);
        s->stance = carry;
        end_of(s, Z(1.70), &over, pace, 0.);
        return true;
    }
    Lag l = with_head(doll_TOGETHER, -0.08);
    KEY(A(0.20), &over, &QUIET);
    KEY(A(0.58), &half_way, &l);
    KEY(A(0.98), &low, &doll_TOGETHER);
    KEY(A(1.08) + hold, &low, &doll_TOGETHER);
    KEY(A(1.24) + hold, &wide, &QUIET);
    for (int k = 0; k < 2; k++) { show_fingers(s, k, A(1.08) + hold, "cup", 1.f); show_fingers(s, k, A(1.24) + hold, "open", 1.f); show_event(s, "release", A(1.08) + hold, -1., hands[k]); }
    s->stance = stance_of("relaxed", d, s->style);
    DollSet b = doll_mix(&wide, &s->stance.set, 0.55f);
    for (int k = 0; k < 2; k++) b.arm[k][2] = 0.74f;
    PUTS(b.head, 4.f, 0.f, 0.f);
    KEY(A(1.56) + hold, &b, &QUIET);
    fight_puff(s, q->t, A(1.2), 0.25f * much);
    s->now = A(1.56) + hold;
    show_home(s, 0.62 * d->slow);
    show_close(s, A(1.6) + hold);
    return true;
}
static bool picks(Doing *q, const char **why) {
    Show *s = q->s;
    const Doll *d = &s->d;
    bool pick = eq(q->kind, "pick");
    double hold = q->hold;
    V3 v, own;
    if (!wanted(q, base_point(&s->base, v3(-0.10f * d->arm, -0.42f * d->leg, 0.06f * d->size)), &v, &own, why)) return false;
    // As far down as it must for the hand to be there: knees first, then the back.
    float down = clamp01f((1.05f * d->leg - own.c[2]) / d->leg);
    DollSet g = q->g, o = g;
    PUTS(o.hips, 0.f, 0.16f * down, -0.42f * down);
    PUTS(o.pelvis, 40.f * down, 0.f, 0.f);
    PUTS(o.chest, 34.f * down, 10.f + 12.f * down, -7.f * down);
    PUTS(o.head, 24.f + 30.f * down, 0.f, 0.f);
    // The arm that does not reach goes down by its own knee.
    PUTS(o.arm[0], 40.f - 18.f * down, -40.f - 28.f * down, 0.62f + 0.08f * down, 24.f - 10.f * down);
    PUTS(o.wrist[1], 10.f, 0.f, 60.f);
    V3 to = add(v, v3(0.f, 0.f, 0.09f * d->size));
    float short_ = show_hand_at(s, 1, &o, to);
    // Long arms are rare: down further, until it is there.
    for (int i = 1; i <= 10; i++) {
        if (short_ <= 0.01f * d->size) break;
        float k = (float)i / 10.f;
        PUTS(o.hips, 0.f, 0.16f * down - 0.10f * k, (-0.42f - 0.16f * k) * down);
        o.pelvis[0] = (40.f + 24.f * k) * down;
        o.chest[0] = (34.f + 22.f * k) * down;
        short_ = show_hand_at(s, 1, &o, to);
    }
    far_note(q, short_);
    DollSet b = doll_mix(&g, &o, 0.5f), u = g;
    b.arm[1][2] = 0.66f;
    PUTS(b.head, o.head[0], 0.f, 0.f);
    Lag l = with_head(QUIET, -0.12);
    KEY(A(0.30), &b, &l);
    show_fingers(s, 1, A(0.10), "relaxed", 1.f);
    show_fingers(s, 1, A(0.42), pick ? "spread" : "cup", 1.f);
    KEY(A(0.62), &o, &QUIET);
    KEY(A(0.80) + hold, &o, &doll_TOGETHER);
    show_fingers(s, 1, A(0.62), pick ? "open" : "cup", 1.f);
    show_fingers(s, 1, A(0.76), pick ? "cup" : "open", 1.f);
    show_event(s, pick ? "grab" : "release", A(0.76), -1., show_hand(s, 1));
    if (pick) { PUTS(u.arm[1], 4.f, -40.f, 0.56f, 14.f); PUTS(u.wrist[1], 0.f, 0.f, -20.f); PUTS(u.head, 16.f, 0.f, 0.f); }
    DollSet mid = doll_mix(&o, &u, 0.55f);
    KEY(A(1.10) + hold, &mid, &QUIET);
    KEY(A(1.42) + hold, &u, &QUIET);
    if (pick) show_fingers(s, 1, A(1.6) + hold, "cup", 1.f);
    end_of(s, A(1.46) + hold, &u, q->pace, 0.);
    return true;
}
static void pushes(Doing *q) {
    Show *s = q->s;
    const Doll *d = &s->d;
    bool push = eq(q->kind, "push");
    double pace = q->pace;
    DollSet g = q->g, o = g;
    PUTS(o.hips, 0.f, push ? -0.12f : 0.24f, -0.16f);
    PUTS(o.pelvis, push ? 26.f : -20.f, 0.f, 0.f);
    PUTS(o.chest, push ? 8.f : 10.f, 0.f, 0.f);
    PUTS(o.head, push ? 6.f : 10.f, 0.f, 0.f);
    PUTS2(o.shoulder, 4.f, push ? 14.f : 12.f);
    PUTS2(o.arm, 2.f, push ? 2.f : -14.f, push ? 0.84f : 0.92f, 14.f);
    if (push) for (int k = 0; k < 2; k++) { doll_aim(&o, k, v3(0.95f, 0.f, 0.3f), v3(-0.2f, -0.3f, 0.93f)); doll_ease(d, k, &o, NULL); }
    for (int k = 0; k < 2; k++) show_fingers(s, k, A(push ? 0.2 : 0.3), push ? "flat" : "fist", 1.f);
    int k1 = show_side(s, 1);
    float v[3];
    memcpy(v, s->spot[k1], sizeof v);
    V3 a = base_point(&s->base, add(base_own(&s->base, v3(v[0], v[1], 0.f)), v3(0.f, (push ? 0.42f : -0.10f) * d->leg, 0.f)));
    show_step(s, k1, A(0.10), A(0.36), (float[3]){a.c[0], a.c[1], s->base.yaw + 18.f * SIDE_OF(k1)}, 0.07f);
    DollSet b = doll_mix(&g, &o, 0.6f);
    for (int k = 0; k < 2; k++) b.arm[k][2] = 0.58f;
    KEY(A(0.28), &b, &QUIET);
    KEY(A(0.52), &o, &doll_TOGETHER);
    // It heaves: gathers itself, throws its weight into it, strains until that is spent. No two alike; its hands stay where they have hold.
    double long_ = most(q->hold, 1.3 * pace), z = A(0.52);
    size_t n = place(most(round(long_ / (0.66 * pace)), 2.));
    V3 on[2] = {show_hand_of(s, 0, &o), show_hand_of(s, 1, &o)};
    for (size_t i = 0; i < n; i++) {
        double one = long_ / (double)n;
        float p = leastf(q->much, 1.5f) * chance_within(&s->dice, 0.75f, 1.1f), lean = SIDE_OF(i % 2) * 2.5f * p;
        DollSet x = o, y = o;
        if (push) {
            x.hips[1] += 0.045f * p; x.hips[2] -= 0.025f * p; x.pelvis[0] -= 3.f * p; x.chest[0] -= 2.f * p; x.head[0] -= 5.f * p;
            y.hips[1] -= 0.045f * p; y.hips[2] += 0.012f * p; y.pelvis[0] += 2.f * p; y.chest[0] += 4.f * p; y.head[0] += 9.f * p;
        } else {
            x.hips[1] -= 0.055f * p; x.hips[2] += 0.015f * p; x.pelvis[0] += 6.f * p; x.chest[0] += 5.f * p; x.head[0] += 3.f * p;
            y.hips[1] += 0.012f * p; y.hips[2] -= 0.015f * p; y.pelvis[0] -= 1.5f * p; y.chest[0] -= 3.f * p; y.head[0] -= 9.f * p;
        }
        y.chest[1] += lean;
        y.chest[2] += lean * 0.6f;
        y.head[1] -= lean * 0.6f;
        // What is left of it at its end.
        DollSet c = doll_mix(&o, &y, 0.55f);
        for (int k = 0; k < 2; k++) { show_hand_at(s, k, &x, on[k]); show_hand_at(s, k, &y, on[k]); show_hand_at(s, k, &c, on[k]); }
        KEY(z + 0.40 * one, &x, &doll_TOGETHER);
        Lag l = with_head(doll_TOGETHER, 0.05);
        KEY(z + 0.64 * one, &y, &l);
        z += one;
        KEY(z, i + 1 == n ? &o : &c, &doll_TOGETHER);
    }
    for (int k = 0; k < 2; k++) PUSH(s->m, s->held, (HeldAt){A(0.52), A(0.52) + long_, show_side(s, k), on[k]});
    show_event(s, push ? "push" : "pull", A(0.52), long_, NO_BONE);
    fight_puff(s, q->t, A(0.52) + long_, 0.4f);
    z = A(0.52) + long_;
    show_step(s, k1, z + 0.06, z + 0.36 * pace, v, 0.06f);
    end_of(s, z, &o, pace, 0.);
}
static void drinks(Doing *q) {
    Show *s = q->s;
    double pace = q->pace, hold = q->hold;
    DollSet o = q->g;
    PUTS(o.shoulder[1], 6.f, 6.f);
    PUTS(o.head, 2.f, -4.f, 0.f);
    o.chest[0] -= 1.f;
    o.chest[1] += 5.f;
    o.hips[0] += 0.022f;
    o.hips[1] -= 0.006f;
    o.pelvis[2] += 2.f;
    o.chest[2] -= 2.f;
    o.arm[1][3] = 26.f;
    gesture_reach(s, &o, 1, v3(-0.10f, 0.32f, 0.12f));
    PUTS(o.wrist[1], 0.f, 0.f, 24.f);
    DollSet d = o;
    PUTS(d.head, -24.f, 0.f, 0.f);
    d.chest[0] -= 9.f;
    d.hips[1] -= 0.022f;
    d.hips[0] += 0.008f;
    d.shoulder[1][0] += 4.f;
    gesture_reach(s, &d, 1, v3(-0.10f, 0.30f, 0.22f));
    PUTS(d.wrist[1], 22.f, 0.f, 30.f);
    d.arm[1][3] = 58.f;
    KEY(A(0.40), &o, &QUIET);
    KEY(A(0.62), &d, &QUIET);
    // Drunk in draughts, the head a little further back with each.
    int32_t n = (int32_t)within((0.43 * pace + hold) / (0.34 * pace), 1., 2147483647.);
    for (int32_t i = 0; i < n; i++) {
        DollSet e = d;
        e.head[0] -= 2.f + 1.5f * (float)(i < 3 ? i : 3);
        e.chest[0] -= 1.f;
        e.hips[2] += 0.002f;
        gesture_reach(s, &e, 1, v3(-0.10f, 0.30f, 0.225f));
        memcpy(e.wrist[1], d.wrist[1], sizeof e.wrist[1]);
        e.arm[1][3] = d.arm[1][3];
        double z = A(0.62) + 0.34 * pace * (double)i;
        KEY(z + 0.12 * pace, &e, &QUIET);
        DollSet back = doll_mix(&d, &e, 0.4f);
        KEY(z + 0.24 * pace, &back, &QUIET);
    }
    KEY(A(1.25) + hold, &o, &QUIET);
    end_of(s, A(1.3) + hold, &o, pace, 0.);
}
/// The shot is through it before it knows: the hand, the arm, the shoulder, the chest.
static void shoots(Doing *q, size_t n) {
    Show *s = q->s;
    DollSet g = q->g;
    float much = q->much;
    for (size_t i = 0; i < n; i++) {
        double a = 0.06 + 0.34 * (double)i;
        show_key(s, A(a), &g, &doll_TOGETHER, EASE_IN);
        show_event(s, "shot", A(a), -1., show_hand(s, 1));
        DollSet o = g;
        o.arm[1][1] += 9.f * much;
        o.arm[1][2] *= 1.f - 0.09f * much;
        o.shoulder[1][0] += 5.f * much;
        o.shoulder[1][1] -= 7.f * much;
        o.chest[0] -= 5.f * much;
        o.chest[1] -= 4.f * much;
        o.head[0] += 1.5f;
        o.hips[1] += 0.012f * much;
        doll_aim(&o, 1, v3(0.f, 0.33f * much, 1.f), v3(0.f, -1.f, 0.33f * much));
        o.arm[0][1] += 8.f * much;
        o.arm[0][2] *= 1.f - 0.08f * much;
        static const Lag HIT = {.hips = 0.05, .pelvis = 0.04, .chest = 0.03, .head = 0.03, .shoulder = 0.01}, BACK = {.chest = 0.03, .hips = 0.04};
        KEY(A(a + 0.05), &o, &HIT);
        DollSet back = doll_mix(&o, &g, 1.06f);
        KEY(A(a + 0.20), &back, &BACK);
        KEY(A(a + 0.32), &g, &doll_TOGETHER);
    }
    s->now = A(0.06 + 0.34 * (double)n + 0.1) + q->hold;
    show_key(s, s->now, &g, &doll_TOGETHER, EASE_STOP);
}
/// Something at its belt, something into the thing it holds.
static void reloads(Doing *q, DollSet *last) {
    Show *s = q->s;
    DollSet a = q->g;
    PUTS(a.arm[1], -6.f, -22.f, 0.60f, 24.f);
    PUTS(a.head, 22.f, 4.f, 0.f);
    if (s->stance.aims[1]) doll_aim(&a, 1, v3(-0.35f, 0.35f, 0.87f), v3(0.45f, -0.85f, 0.25f));
    PUTS(a.arm[0], 58.f, -74.f, 0.80f, 14.f);
    DollSet b = a;
    PUTS(b.arm[0], -22.f, -34.f, 0.60f, 20.f);
    PUTS(b.wrist[0], 0.f, 0.f, -60.f);
    DollSet c = b;
    c.arm[0][1] += 7.f;
    c.arm[1][1] -= 3.f;
    KEY(A(0.34), &a, &QUIET);
    show_fingers(s, 0, A(0.4), "cup", 1.f);
    KEY(A(0.76), &b, &QUIET);
    KEY(A(0.88), &c, &doll_TOGETHER);
    show_event(s, "reload", A(0.88), -1., show_hand(s, 0));
    *last = b;
}

bool gesture_play(Show *s, const RPlay *p, const char **why) {
    const char *kind = member_text(s->m, p->kind);
    Doing d = {.s = s, .p = p, .kind = kind, .g = s->stance.set, .t = s->now, .hold = p->hold, .much = (float)within(p->power, 0.2, 2.)}, *q = &d;
    if (p->side.is && p->side.v == 0 && !s->other && s->now == 0. && !s->stance.aims[1]) s->other = true;
    double usual = ONE_OF(kind, "nod", "shake", "point", "salute") ? 0.9 : eq(kind, "bow") ? 1.6 : eq(kind, "cast") ? 1.5 : eq(kind, "throw") ? 1.2 : ONE_OF(kind, "pick", "place") ? 1.7
        : eq(kind, "lift") ? 2.3 : eq(kind, "set_down") ? 2.1 : ONE_OF(kind, "cheer", "wave", "clap", "talk") ? 1.8 : eq(kind, "shoot") ? 0.6 : 1.4;
    d.pace = p->seconds.is ? most((p->seconds.v - p->hold) / usual, 0.15) : s->d.slow;
    Written w;
    if (written_of(s->m, kind, &w)) {
        if (p->at) { V3 v; if (!show_place(s, p->at, "gesture() `at`", &v, why)) return false; fight_face(s, show_toward(s->base.at, v), show_s(s, 0.4)); }
        // Its last pose is on the way home already.
        double pace = p->seconds.is ? most((p->seconds.v - d.hold) / (w.long_ + 0.5), 0.15) : s->d.slow;
        DollSet last;
        double end = show_written(s, &w, pace, d.hold, p->count, d.much, &last);
        end_of(s, end, &last, pace * 0.68, 0.);
        return true;
    }
    // Hands that are put at a place are there by the body as it is told.
    s->has_along = eq(kind, "talk");
    s->along = d.g;
    size_t count = p->count > 1 ? p->count : 1;
    double end = 0.95;
    DollSet last = d.g;
    if (ONE_OF(kind, "nod", "shake")) end = nods(q, count > 2 ? count : 2);
    else if (eq(kind, "point")) { if (!points(q, &last, why)) return false; }
    else if (eq(kind, "bow")) { bows(q, &last); end = 1.15; }
    else if (eq(kind, "clap")) end = claps(q, count > 4 ? count : 4, &last);
    else if (eq(kind, "salute")) { salutes(q, &last); end = 1.05; }
    else if (eq(kind, "pray")) { prays(q, &last); end = 1.6; }
    else if (eq(kind, "talk")) end = talks(q, count * 3, &last);
    else if (eq(kind, "think")) { thinks(q, &last); end = 1.9; }
    else if (ONE_OF(kind, "lift", "set_down")) return lifts(q, why);
    else if (ONE_OF(kind, "pick", "place")) return picks(q, why);
    else if (ONE_OF(kind, "push", "pull")) { pushes(q); return true; }
    else if (eq(kind, "drink")) { drinks(q); return true; }
    else if (eq(kind, "shoot")) { shoots(q, count); return true; }
    else { reloads(q, &last); end = 1.0; }
    end_of(s, A(end), &last, d.pace, d.hold);
    return true;
}
