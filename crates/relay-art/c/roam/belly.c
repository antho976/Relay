#include "roam/plan.h"

// Flat on its belly along the floor, under a wire or through grass: an arm reaches ahead as the knee across from it is drawn up along the floor, then
// both push and pull the body on, and the others go. The hips stay down and turn from side to side.

/// Of the lay of a leg that is drawn up so much: its thigh and its shin, each by the way it goes and where its front faces.
void belly_drawn(const GoBody *b, Pose o, int k, V3 thigh, V3 shin, float much) {
    const size_t *leg = b->legs[k];
    thigh = unit(thigh);
    shin = unit(shin);
    V3 at[3];
    for (int i = 0; i < 3; i++) at[i] = AT(b->rest, leg[i]).t;
    for (int i = 0; i < 2; i++) {
        V3 way = i ? shin : thigh, front = i ? flat_on(thigh, shin) : flat_on(mul(shin, -1.f), thigh);
        if (len(front) < 0.05f) continue;
        Quat q = go_lay(sub(at[i + 1], at[i]), v3(0.f, -1.f, 0.f), way, front), now = member_at(b->f, o, leg[i]).r;
        member_turned(b->f, o, leg[i], quat_slerp(now, quat_mul(q, AT(b->rest, leg[i]).r), much), 1.f);
    }
}
/// The foot of it, from how it lies behind to on its inner edge.
void belly_edge(const GoBody *b, Pose o, int k, Quat yaw, float much) {
    Quat edged = go_lay(v3(0.f, -1.f, 0.f), v3(0.f, 0.f, -1.f), v3(SIDE_OF(k), 0.f, 0.f), v3(0.f, 1.f, 0.f));
    for (int i = 0; i < 2; i++) {
        size_t j = i ? b->toes[k] : b->legs[k][2];
        if (j == NO_BONE) continue;
        Quat now = member_at(b->f, o, j).r;
        member_turned(b->f, o, j, quat_slerp(now, quat_mul(quat_mul(yaw, edged), AT(b->rest, j).r), much), 1.f);
    }
}

typedef struct { int k; double t; FootLies foot; float out; } Drawn;
LIST(Drawn, Drawns);
void belly_plan(GoPlan *p, float speed, uint32_t cycles) {
    const GoSize *s = p->b;
    Mem *m = p->m;
    double t0 = p->now;
    // As far a pull as its arms are good for, or as short a one as so slow a crawl asks for.
    float pull = leastf(0.52f * s->arm, speed * 1.4f * (float)s->slow), w = s->whole;
    double half = most((double)(pull / mostf(speed, 0.01f)), 0.35 * s->slow);
    size_t n = 2 * (size_t)cycles;
    double whole = half * (double)n;
    V3 hip = last3(p->hips, v3(0.f, 0.f, s->front));
#define GONE(i) (hip.c[1] - pull * (float)(i))
#define PLACE(h, i) v3(hip.c[0] + SIDE_OF(h) * s->wide * 1.18f, GONE(i) - s->trunk - 0.50f * s->arm, s->palm + 0.015f * w)
#define DRAWN(h, i) (FootLies){{hip.c[0] + SIDE_OF(h) * (s->half + 0.72f * s->thigh), GONE(i) + 0.62f * s->shin, 0.045f * w, 150.f, 150.f}}
#define LAID(h, i) (FootLies){{was[h].c[0], GONE(i) + (was[h].c[1] - hip.c[1]), was[h].c[2], 150.f, 150.f}}
#define ADD(k_, t_, foot_, out_) PUSH(m, keys, (Drawn){k_, t_, foot_, out_})
    intent_lift(p, "seat", t0);
    intent_lift(p, "back", t0);
    // Who pushes in a beat: one leg, and the arm across from it.
    FootLies was[2] = {last_foot(p->feet[0]), last_foot(p->feet[1])};
    Drawns keys = {0};
    PUSH(m, p->belly, (Key){.t = t0, .ease = EASE_SMOOTH});
    PUSH(m, p->belly, (Key){.t = t0 + 0.7 * half, .ease = EASE_SMOOTH, .c = {1.f}});
    for (size_t i = 0; i < n; i++) {
        double x = (double)i, t = t0 + x * half;
        int k = (int)(((size_t)p->down + i) % 2), arm = 1 - k;
        float side = SIDE_OF(k);
        // Slow as the limbs change over, on as they push.
        intent_hip(p, t + 0.12 * half, hip.c[0] + 0.012f * w * side, GONE(x + 0.03), s->front + 0.004f * w);
        intent_hip(p, t + 0.62 * half, hip.c[0] - 0.012f * w * side, GONE(x + 0.70), s->front + 0.009f * w);
        // The hip of the knee that is drawn up comes off the floor and goes ahead, the chest over the arm that pulls.
        intent_trunk(p, t + 0.05 * half, 87.f, -11.f * side, 9.f * side, -13.f, 0.f);
        intent_trunk(p, t + 0.62 * half, 87.f, 2.f * side, 1.f * side, -15.f, 0.f);
        intent_see(p, t + 0.3 * half, 22.f);
        // What pushes holds where it was put; what does not goes ahead meanwhile.
        if (i == 0) {
            // From beside the chest to ahead of it is round the shoulder, not under it: there the arm would be folded to nothing and flip over.
            Key l = intent_last(p, arm);
            V3 from = v3(l.c[0], l.c[1], l.c[2]), to = PLACE(arm, 0.);
            intent_free(p, "hand", arm, t0 + 0.02 * half);
            intent_hand(p, arm, t0 + 0.02 * half, from);
            intent_hand(p, arm, t0 + 0.18 * half, v3((from.c[0] + to.c[0]) / 2.f + 0.17f * w * SIDE_OF(arm), from.c[1] * 0.5f + to.c[1] * 0.5f, s->palm + 0.05f * w));
            intent_hand(p, arm, t0 + 0.36 * half, to);
            intent_put(p, "hand", arm, t0 + 0.36 * half);
        }
        bool last = i + 1 == n;
        V3 to = last ? v3(hip.c[0] + SIDE_OF(k) * s->wide * 1.35f, GONE((double)n) - s->trunk - 0.28f * s->arm, s->palm + 0.02f * w) : PLACE(k, x + 1.);
        intent_free(p, "hand", k, t + 0.10 * half);
        Key l = intent_last(p, k);
        V3 from = v3(l.c[0], l.c[1], l.c[2]);
        intent_hand(p, k, t + 0.10 * half, from);
        intent_hand(p, k, t + 0.50 * half, v3((from.c[0] + to.c[0]) / 2.f + 0.05f * w * SIDE_OF(k), from.c[1] * 0.45f + to.c[1] * 0.55f, s->palm + 0.055f * w));
        intent_hand(p, k, t + 0.86 * half, to);
        intent_put(p, "hand", k, t + 0.86 * half);
        // A knee out along the floor, its foot on its inner edge under it.
        FootLies d = DRAWN(k, x), end = d;
        if (i == 0) {
            FootLies a = d;
            a.c[2] += 0.02f * w;
            ADD(k, t0, was[k], 0.f);
            ADD(k, t0 + 0.32 * half, a, 1.f);
            ADD(1 - k, t0, was[1 - k], 0.f);
        } else ADD(k, t + 0.08 * half, d, 1.f);
        // It pushes until the body has gone by, and is drawn up again in the next beat, or laid behind.
        end.c[0] = d.c[0] - 0.10f * s->thigh * SIDE_OF(k);
        ADD(k, t + 0.92 * half, end, 0.62f);
        if (last) {
            FootLies a = LAID(k, (double)n), b = LAID(1 - k, x + 0.6), c = LAID(1 - k, (double)n);
            ADD(k, t + 1.25 * half, a, 0.f);
            ADD(1 - k, t + 0.55 * half, b, 0.f);
            ADD(1 - k, t + 1.25 * half, c, 0.f);
        } else if (i == 0) {
            FootLies a = LAID(1 - k, 0.45);
            a.c[2] += 0.02f * w;
            ADD(1 - k, t + 0.40 * half, a, 0.2f);
        }
    }
    double end = t0 + whole + 0.25 * half;
    // In the order of their times, those of one time as they were told.
    for (size_t i = 1; i < keys.n; i++) { Drawn x = keys.p[i]; size_t at = i; for (; at > 0 && rank64(keys.p[at - 1].t) > rank64(x.t); at--) keys.p[at] = keys.p[at - 1]; keys.p[at] = x; }
    for (int k = 0; k < 2; k++) { intent_free(p, "foot", k, t0); intent_free(p, "knee", k, t0); }
    for (size_t i = 0; i < keys.n; i++) { Drawn x = keys.p[i]; intent_foot(p, x.k, x.t, x.foot); PUSH(m, p->out[x.k], (Key){.t = x.t, .ease = EASE_SMOOTH, .c = {x.out}}); }
    float far = pull * (float)n;
    intent_hip(p, end, hip.c[0], hip.c[1] - far, s->front);
    intent_trunk(p, end, 91.f, 0.f, 0.f, -4.f, 0.f);
    intent_see(p, end + 0.2 * half, 60.f);
    for (int k = 0; k < 2; k++) {
        intent_put(p, "foot", k, end);
        intent_put(p, "knee", k, end);
        p->spot[k][1] -= far;
        p->knee[k].c[1] -= far;
    }
    intent_rest(p, "seat", end);
    intent_rest(p, "back", end);
    p->now = end + 0.2 * half;
    intent_stay_from(p, p->now);
}
