// Beasts on four legs brought to sit, lie and walk. All of it is told in the side view: ahead and up, in heights at the withers, a way as degrees
// over straight ahead. Each leg goes to where its foot is to be; the back is tipped until the feet it stands on reach the floor.
#include <stdio.h>
#include "rough/herd.h"

typedef struct { float a, u; } Side;
static Side side(V3 p) { return (Side){-p.c[1], p.c[2]}; }
static float way_of(V3 d) { return to_degrees(atan2f(d.c[2], -d.c[1])); }
static V3 stood(const RoughPose *b, size_t i) { return AT(b->bones, i).at; }
static size_t named(const RoughPose *b, const char *name, int left) {
    char n[40];
    snprintf(n, sizeof n, "%s%s", name, left ? "_l" : "_r");
    return limber_bone(b, n);
}
/// Turned so that the next bone lies that way from it, `out` degrees farther from the middle than it was.
static void aim(RoughPose *b, size_t bone, size_t next, float way, float out) {
    if (bone == NO_BONE || next == NO_BONE) return;
    V3 d = sub(stood(b, next), stood(b, bone));
    float l = len(d), on = AT(b->bones, bone).at.c[0] < 0.f ? -1.f : 1.f;
    if (!(l > 1e-6f)) return;
    Quat q = limber_pitch(way - way_of(d));
    float s = to_radians(to_degrees(asinf(withinf(d.c[0] / l, -1.f, 1.f))) + on * out), w = to_radians(way);
    V3 now = quat_turn(q, d), to = mul(v3(sinf(s), -cosf(w) * cosf(s), sinf(w) * cosf(s)), l);
    limber_turn(b, bone, quat_mul(quat_between(unit(now), unit(to)), q));
}
static float long_of(const RoughPose *b, size_t a, size_t c) { return len(sub(stood(b, a), stood(b, c))); }
/// Two bones to a place: the ways of both; the joint between them ahead of the line, or behind it.
static void reach(Side from, Side to, float l1, float l2, bool ahead, float *w1, float *w2) {
    float da = to.a - from.a, du = to.u - from.u, d = withinf(sqrtf(da * da + du * du), fabsf(l1 - l2) * 1.02f + 1e-5f, (l1 + l2) * 0.998f), line = atan2f(du, da);
    float at1 = acosf(withinf((l1 * l1 + d * d - l2 * l2) / (2.f * l1 * d), -1.f, 1.f));
    float a = line + (ahead ? at1 : -at1);
    Side knee = {from.a + l1 * cosf(a), from.u + l1 * sinf(a)}, end = {from.a + d * cosf(line), from.u + d * sinf(line)};
    *w1 = to_degrees(a), *w2 = to_degrees(atan2f(end.u - knee.u, end.a - knee.a));
}

typedef struct { const BeastPlan *p; RoughPose *b; size_t hip, stifle, hock, ball, scapula, shoulder, elbow, wrist, toe; } Legs;
static Legs legs(const BeastPlan *p, RoughPose *b, int left) {
    return (Legs){p, b, named(b, "thigh", left), named(b, "calf", left), named(b, "foot", left), named(b, "ball", left), named(b, "scapula", left), named(b, "foreleg_upper", left), named(b, "foreleg_lower", left),
        named(b, "forefoot", left), named(b, "foretoe", left)};
}
static bool hoofed(const BeastPlan *p) { return p->foot.is == FOOT_HOOF || p->foot.is == FOOT_CLOVEN; }
/// How far under a joint of a leg its skin lies: the row of the leg's table next to it, ahead or behind.
static float under(const Row5s *r, float at, int which) {
    float best = 1e9f, o = 0.03f;
    for (size_t i = 0; i < r->n; i++) if (fabsf(AT(*r, i).c[0] - at) < best) best = fabsf(AT(*r, i).c[0] - at), o = AT(*r, i).c[which];
    return o;
}
/// Which bone of the back a place of the trunk goes with.
static size_t spine_at(const RoughPose *b, float ahead) {
    static const char *const BACK[4] = {"pelvis", "spine_01", "spine_02", "spine_03"};
    size_t best = NO_BONE;
    for (int i = 0; i < 4; i++) { size_t k = limber_bone(b, BACK[i]); if (k != NO_BONE && (best == NO_BONE || -stood(b, k).c[1] <= ahead + 0.02f)) best = k; }
    return best;
}
/// The lowest that the trunk comes, between two places along it.
static float lowest(const BeastPlan *p, const RoughPose *b, float from, float to) {
    float low = 1e9f;
    for (size_t i = 0; i < p->trunk.n; i++) {
        const float *t = AT(p->trunk, i).c;
        size_t k = spine_at(b, t[0]);
        if (t[0] < from || t[0] > to || k == NO_BONE) continue;
        float tip = quat_turn(AT(b->turn, k), v3(0.f, 0.f, 1.f)).c[2], c = limber_at(b, k, aside(t[0], t[1], 0.f)).c[2], thick = t[3] * fabsf(tip) + (i == 0 ? 0.35f * t[3] : 0.f);
        low = leastf(low, c - thick);
    }
    return low;
}
/// The back tipped, its front up, and the more so toward the hips.
static void tipped(RoughPose *b, float way, float more) {
    limber_turn(b, limber_bone(b, "pelvis"), limber_pitch(way + more));
    limber_turn(b, limber_bone(b, "spine_01"), limber_pitch(way + more * 0.5f));
    limber_turn(b, limber_bone(b, "spine_02"), limber_pitch(way));
}
static void neck(RoughPose *b, float more, float head) {
    char n[24];
    size_t many = 0;
    for (int i = 1; i < 9; i++) { snprintf(n, sizeof n, "neck_%02d", i); if (limber_bone(b, n) != NO_BONE) many++; }
    // The neck is told where it lies in the world, whatever the back under it does.
    for (size_t i = 0; i < many; i++) { snprintf(n, sizeof n, "neck_%02d", (int)i + 1); limber_turn(b, limber_bone(b, n), limber_pitch(more * (1.f - 0.25f * (float)i / (float)many))); }
    limber_turn(b, limber_bone(b, "head"), limber_pitch(head));
}
/// A tail falls from where it is on until it reaches the floor, and lies on it from there, curled to one side by `curl` degrees a bone.
static void tail(const BeastPlan *p, RoughPose *b, float fall, float curl) {
    float round_ = 0.f;
    for (size_t i = 0; i + 1 < p->tail.n; i++) {
        char n[24];
        snprintf(n, sizeof n, "tail_%02u", (unsigned)(i + 1) % 100u);
        size_t k = limber_bone(b, n);
        if (k == NO_BONE) return;
        V3 t0 = AT(p->tail, i), t1 = AT(p->tail, i + 1), d = sub(aside(t1.c[0], t1.c[1], 0.f), aside(t0.c[0], t0.c[1], 0.f));
        float l = len(d), z = AT(b->at, k).c[2], floor_ = t1.c[2] * 0.9f + 0.004f, down = leastf(z - floor_, l * sinf(to_radians(fall)));
        if (!(l > 1e-6f)) continue;
        if (down < l * 0.9f * sinf(to_radians(fall))) round_ += curl;
        float slope = asinf(withinf(down / l, -0.99f, 0.99f));
        Quat q = limber_pitch(-180.f - to_degrees(-slope) - way_of(d));
        V3 to = v3(sinf(to_radians(round_)) * cosf(slope), cosf(to_radians(round_)) * cosf(slope), -sinf(slope)), now = unit(quat_turn(q, d));
        limber_turn(b, k, quat_mul(quat_between(now, to), q));
    }
}
/// Folded under it: the hock on the floor (or as near as the leg lets it), the foot flat ahead of it. `open`: degrees between thigh and shin.
static void folded(const Legs *l, float open, float splay, bool hoof) {
    RoughPose *b = l->b;
    float l1 = long_of(b, l->hip, l->stifle), l2 = long_of(b, l->stifle, l->hock), l3 = long_of(b, l->hock, l->ball), heel = under(&l->p->hind_r, 2.f, 4) * 0.95f;
    Side hip = side(AT(b->at, l->hip));
    float d = sqrtf(l1 * l1 + l2 * l2 - 2.f * l1 * l2 * cosf(to_radians(open))), du = hip.u - heel, da = sqrtf(mostf(d * d - du * du, 0.f)), w1, w2;
    reach(hip, (Side){hip.a - da, heel}, l1, l2, true, &w1, &w2);
    aim(b, l->hip, l->stifle, w1, splay);
    aim(b, l->stifle, l->hock, w2, -splay * 1.3f);
    float ball = hoof ? under(&l->p->hind_r, 3.f, 3) : stood(b, l->ball).c[2];
    aim(b, l->hock, l->ball, to_degrees(asinf(withinf((ball - AT(b->at, l->hock).c[2]) / l3, -1.f, 1.f))), hoof ? 0.f : 4.f);
    if (!hoof) limber_turn(b, l->ball, STILL);
    else limber_turn(b, l->ball, limber_pitch(66.f));
}

static bool sit(const BeastPlan *p, RoughPose *b) {
    Legs l[2] = {legs(p, b, 1), legs(p, b, 0)};
    float lo = 5.f, hi = 72.f, knuckle = stood(b, l[0].toe).c[2];
    for (int i = 0; i < 26; i++) {
        float way = (lo + hi) / 2.f;
        tipped(b, way, 12.f);
        limber_shift(b, v3(0.f, 0.f, -lowest(p, b, -9.f, -stood(b, l[0].hip).c[1] + 0.10f)));
        for (int s = 0; s < 2; s++) {
            // The chest sinks between the shoulders: they come up along it, and the upper arm lies flatter.
            limber_turn(b, l[s].scapula, limber_pitch(way * 0.75f));
            aim(b, l[s].shoulder, l[s].elbow, way_of(sub(stood(b, l[s].elbow), stood(b, l[s].shoulder))) - 6.f, 0.f);
            aim(b, l[s].elbow, l[s].wrist, -90.f, 0.f);
            limber_turn(b, l[s].wrist, STILL);
        }
        if (AT(b->at, l[0].toe).c[2] > knuckle) hi = way; else lo = way;
    }
    if (hi > 71.f || lo < 6.f) return false;
    for (int s = 0; s < 2; s++) folded(&l[s], 20.f, 13.f, false);
    neck(b, 26.f, 0.f);
    tail(p, b, 62.f, 9.f);
    return true;
}
static bool lie(const BeastPlan *p, RoughPose *b) {
    Legs l[2] = {legs(p, b, 1), legs(p, b, 0)};
    bool hoof = hoofed(p);
    tipped(b, hoof ? 2.f : 6.f, 0.f);
    limber_shift(b, v3(0.f, 0.f, -lowest(p, b, -9.f, 9.f) - 0.02f));
    for (int s = 0; s < 2; s++) {
        float elbow = under(&p->fore_r, 1.f, 4) * 0.9f, l1 = long_of(b, l[s].shoulder, l[s].elbow), l2 = long_of(b, l[s].elbow, l[s].wrist), l3 = long_of(b, l[s].wrist, l[s].toe);
        limber_turn(b, l[s].scapula, limber_pitch(hoof ? 0.f : -4.f));
        float up = AT(b->at, l[s].shoulder).c[2];
        aim(b, l[s].shoulder, l[s].elbow, -180.f + to_degrees(asinf(withinf((up - elbow) / l1, -0.9f, 0.9f))), hoof ? 0.f : 3.f);
        float wrist = under(&p->fore_r, 2.f, hoof ? 3 : 4) * 1.05f;
        aim(b, l[s].elbow, l[s].wrist, -to_degrees(asinf(withinf((AT(b->at, l[s].elbow).c[2] - wrist) / l2, -0.9f, 0.9f))), hoof ? 10.f : 0.f);
        if (hoof) aim(b, l[s].wrist, l[s].toe, 180.f - to_degrees(asinf(withinf((under(&p->fore_r, 3.f, 3) - AT(b->at, l[s].wrist).c[2]) / l3, -0.9f, 0.9f))), -4.f);
        else {
            aim(b, l[s].wrist, l[s].toe, to_degrees(asinf(withinf((stood(b, l[s].toe).c[2] - AT(b->at, l[s].wrist).c[2]) / l3, -0.9f, 0.9f))), 0.f);
            limber_turn(b, l[s].toe, STILL);
        }
        folded(&l[s], hoof ? 30.f : 38.f, hoof ? 30.f : 24.f, hoof);
    }
    neck(b, hoof ? 6.f : 20.f, 0.f);
    tail(p, b, 58.f, 14.f);
    return true;
}
static void walk(const BeastPlan *p, RoughPose *b) {
    // Left and right, before and behind: how far ahead of where it stands a foot is, how far off the floor, how far it is tipped over its toes.
    static const float FORE[2][3] = {{0.15f, 0.f, 0.f}, {-0.09f, 0.075f, -34.f}}, HIND[2][3] = {{-0.17f, 0.f, -16.f}, {0.14f, 0.f, 4.f}};
    float much = hoofed(p) ? 0.85f : 1.f;
    limber_shift(b, v3(0.f, 0.f, -0.012f));
    for (int s = 0; s < 2; s++) {
        Legs l = legs(p, b, !s);
        const float *f = FORE[s], *h = HIND[s];
        float w1, w2;
        limber_turn(b, l.scapula, limber_pitch(f[0] * 75.f));
        Quat q = limber_pitch(f[2]);
        V3 toe = stood(b, l.toe), wrist = add(toe, quat_turn(q, sub(stood(b, l.wrist), toe)));
        reach(side(AT(b->at, l.shoulder)), (Side){-wrist.c[1] + f[0] * much, wrist.c[2] + f[1]}, long_of(b, l.shoulder, l.elbow), long_of(b, l.elbow, l.wrist), false, &w1, &w2);
        aim(b, l.shoulder, l.elbow, w1, 0.f); aim(b, l.elbow, l.wrist, w2, 0.f);
        limber_turn(b, l.wrist, q);
        limber_turn(b, l.toe, f[1] > 0.f ? limber_pitch(f[2] * 1.6f) : STILL);
        q = limber_pitch(h[2]);
        toe = stood(b, l.ball); V3 hock = add(toe, quat_turn(q, sub(stood(b, l.hock), toe)));
        reach(side(AT(b->at, l.hip)), (Side){-hock.c[1] + h[0] * much, hock.c[2] + h[1]}, long_of(b, l.hip, l.stifle), long_of(b, l.stifle, l.hock), true, &w1, &w2);
        aim(b, l.hip, l.stifle, w1, 0.f); aim(b, l.stifle, l.hock, w2, 0.f);
        limber_turn(b, l.hock, q);
        limber_turn(b, l.ball, STILL);
    }
}
bool herd_stand(const BeastPlan *p, RoughPose *b, const char *pose) {
    if (!strcmp(pose, "stand")) return true;
    if (!plan_four(p)) return false;
    if (!strcmp(pose, "sit")) return (p->foot.is == FOOT_PAW || p->foot.is == FOOT_CLOVEN) && sit(p, b);
    if (!strcmp(pose, "lie")) return lie(p, b);
    if (!strcmp(pose, "walk")) { walk(p, b); return true; }
    return false;
}
