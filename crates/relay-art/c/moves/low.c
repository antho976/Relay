#include "moves/moves.h"

// A body let down in its knees, over whatever else it does: it stands, walks, aims and fills its gun as before, only lower. The hips come down and
// a little back, the feet stay where they are, and a heel comes up where an ankle bends no further.

/// How far an ankle bends toward the shin before its heel comes up, in degrees.
#define FLEX_ 27.f
static float there_(const RLow *l, const Clip *c, size_t i) {
    const double t = (double)i / (double)c->fps, all = (double)clip_length(c), end = l->end.is ? l->end.v : all, fade = most(l->fade, 1e-6);
    const double in = l->start > 0. || l->in ? soft01(clamp01((t - l->start) / fade)) : 1., out = l->end.is ? soft01(clamp01((end - t) / fade)) : 1.;
    return (float)least(in, out);
}
/// How much further than it goes an ankle would be bent, by how the shin leans over the foot.
static float over_flex(V3 knee, V3 ankle, Quat foot, V3 shin) {
    const V3 now = quat_turn(quat_inv(foot), unit(sub(knee, ankle)));
    const float a = atan2f(-now.c[1], now.c[2]) - atan2f(-shin.c[1], shin.c[2]);
    return mostf(to_degrees(a) - FLEX_, 0.f);
}
bool low_lay(Mem *mem, const Figure *f, Clip *c, const RLow *l, const char **why) {
    (void)mem;
    Mem own, *m = &own;
    mem_open(m);
    Doll d;
    const char *said = NULL;
    if (!doll_new(m, f, &d, &said)) { *why = rig_words(mem, "crouch(): %s", said); mem_close(m); return false; }
    if (l->by > 0.62 * (double)d.leg) { *why = rig_words(mem, "crouch() goes down %.2f m and its legs are %.2f m: up to %.2f", l->by, (double)d.leg, 0.6 * (double)d.leg); mem_close(m); return false; }
    Pose g = {0};
    for (size_t i = 0; i < c->frames.n; i++) {
        const float in = there_(l, c, i), by = (float)l->by * in, turn = (float)l->turn * in;
        if (!(by > 0.f) && turn == 0.f) continue;
        Pose p = c->frames.p[i];
        rig_globals(m, &f->joints, p, &g);
        const float much = by / d.leg, lean = 46.f * much;
        Trs hips = AT(g, d.pelvis), feet[2], toes[2], knees[2];
        for (int k = 0; k < 2; k++) {
            feet[k] = AT(g, d.legs[k][2]);
            knees[k] = AT(g, d.legs[k][1]);
            if (d.toes[k] != NO_BONE) toes[k] = AT(g, d.toes[k]);
        }
        // The way its hips face: down, back, and tipped over them.
        const Quat faces = quat_yaw(quat_mul(hips.r, quat_inv(AT(d.rest, d.pelvis).r)));
        const V3 back = quat_turn(faces, v3(0.f, 1.f, 0.f)), across = quat_turn(faces, XWAY);
        hips.t = add(hips.t, add(v3(0.f, 0.f, -by), mul(back, 0.24f * by)));
        // Toward the way its legs go, and the chest stays where it looked.
        hips.r = quat_norm(quat_mul(quat_mul(turn_by(across, lean * 0.75f), turn_by(ZWAY, turn)), hips.r));
        member_global(f, p, d.pelvis, &hips);
        for (size_t k = 0; k < d.spine.n; k++) member_give(d.rest, p, d.spine.p[k], quat_mul(turn_by(ZWAY, -turn / (float)d.spine.n), turn_by(XWAY, lean * (0.45f - 0.75f) / (float)d.spine.n)));
        for (size_t k = 0; k < d.neck.n; k++) member_give(d.rest, p, d.neck.p[k], turn_by(XWAY, -lean * 0.40f / (float)d.neck.n));
        for (int k = 0; k < 2; k++) {
            const size_t *leg = d.legs[k];
            const V3 shin = unit(sub(AT(d.rest, leg[1]).t, AT(d.rest, leg[2]).t));
            // The foot's own axes, as they lie when it stands.
            const Quat plain = quat_norm(quat_mul(feet[k].r, quat_inv(AT(d.rest, leg[2]).r)));
            const V3 ahead = quat_turn(quat_yaw(plain), v3(0.f, -1.f, 0.f)), ball = d.toes[k] != NO_BONE ? toes[k].t : add(feet[k].t, mul(ahead, 0.12f * d.size));
            const V3 pole = add(knees[k].t, mul(ahead, 6.f));
            float tip = 0.f;
            V3 to = feet[k].t;
            Quat turned = plain;
            for (int pass = 0; pass < 5; pass++) {
                member_bend(f, p, leg, to, &pole, 1.f, 0.f);
                const float over = over_flex(member_at(f, p, leg[1]).t, member_at(f, p, leg[2]).t, turned, shin);
                if (!(over > 0.05f)) break;
                tip = leastf(tip + over * 0.8f, 58.f);
                const Quat q = turn_by(quat_turn(quat_yaw(plain), XWAY), tip);
                to = add(ball, quat_turn(q, sub(feet[k].t, ball)));
                turned = quat_norm(quat_mul(q, plain));
            }
            member_bend(f, p, leg, to, &pole, 1.f, 0.f);
            member_turned(f, p, leg[2], quat_norm(quat_mul(turned, AT(d.rest, leg[2]).r)), 1.f);
            if (d.toes[k] != NO_BONE) member_turned(f, p, d.toes[k], toes[k].r, 1.f);
        }
    }
    mem_close(m);
    return true;
}
