// src/rig/range.rs in C: the ways a body bends, a few poses past what most clips do.
#include "rig/rig.h"

typedef struct { size_t bone; Quat by; } Turn;
LIST(Turn, Turns);
typedef struct { Mem *m; const Figure *f; Words names; Pose rest; size_t arm[2][2], leg[2][2]; bool feet; Turns now; Poses out; } Ranging;

static void turn_by(Ranging *r, size_t bone, Quat by) { PUSH(r->m, r->now, (Turn){bone, by}); }
/// Each bone turned about the model's axes, what hangs on it along.
static void made(Ranging *r) {
    const Joints *j = &r->f->joints;
    Pose g = {0}, out = {0};
    SIZED(r->m, g, j->n);
    for (size_t i = 0; i < j->n; i++) {
        size_t up = j->p[i].parent;
        Trs own = up == NO_BONE ? j->p[i].rest : trs_then(&AT(g, up), &j->p[i].rest);
        for (size_t t = 0; t < r->now.n; t++) if (r->now.p[t].bone == i) {
            // What the bones above it turned it by comes after its own.
            Quat by = up == NO_BONE ? STILL : quat_mul(g.p[up].r, quat_inv(AT(r->rest, up).r));
            own.r = quat_norm(quat_mul(by, quat_mul(r->now.p[t].by, AT(r->rest, i).r)));
        }
        g.p[i] = own;
    }
    rig_locals(r->m, j, g, &out);
    PUSH(r->m, r->out, out);
    r->now.n = 0;
}
static Quat about_x(float degrees) { return quat_axis(v3(1.f, 0.f, 0.f), to_radians(degrees)); }
/// An upper arm to point some way: out to its side, ahead and up, as shares.
static void arm(Ranging *r, int i, V3 way, float elbow) {
    size_t a = r->arm[i][0], b = r->arm[i][1];
    float out = signf(AT(r->rest, a).t.c[0]);
    V3 along = unit(sub(AT(r->rest, b).t, r->rest.p[a].t));
    turn_by(r, a, quat_between(along, unit(v3(way.c[0] * out, -way.c[1], way.c[2]))));
    // The elbow bends ahead of where the arm rests; the shoulder takes that along.
    turn_by(r, b, quat_axis(cross(along, v3(0.f, -1.f, 0.f)), to_radians(elbow)));
}
static void leg(Ranging *r, int i, float ahead, float aside, float knee) {
    size_t a = r->leg[i][0];
    turn_by(r, a, quat_mul(quat_axis(v3(0.f, 1.f, 0.f), -signf(AT(r->rest, a).t.c[0]) * to_radians(aside)), about_x(-ahead)));
    turn_by(r, r->leg[i][1], about_x(knee));
}
/// Its toes up toward the shin, or down below zero.
static void foot(Ranging *r, int i, float up) {
    size_t j = r->feet ? moved_find(r->names, i ? "foot_r" : "foot_l") : NO_BONE;
    if (j != NO_BONE) turn_by(r, j, about_x(-up));
}
static void back(Ranging *r, V3 about, float all) {
    size_t n = 0;
    for (size_t j = 0; j < r->names.n; j++) n += !strncmp(r->names.p[j], "spine_", 6);
    for (size_t j = 0; j < r->names.n; j++) if (!strncmp(r->names.p[j], "spine_", 6)) turn_by(r, j, quat_axis(about, to_radians(all / (float)n)));
}

Poses rig_poses(Mem *m, const Figure *f, bool feet) {
    static const char *const names[2][2][2] = {{{"upperarm_l", "lowerarm_l"}, {"upperarm_r", "lowerarm_r"}}, {{"thigh_l", "calf_l"}, {"thigh_r", "calf_r"}}};
    Ranging r = {.m = m, .f = f, .names = moved_plains(m, f), .rest = rig_stands(m, f), .feet = feet};
    bool all = true;
    for (int s = 0; s < 2; s++) for (int k = 0; k < 2; k++) {
        r.arm[s][k] = moved_find(r.names, names[0][s][k]);
        r.leg[s][k] = moved_find(r.names, names[1][s][k]);
        all = all && r.arm[s][k] != NO_BONE && r.leg[s][k] != NO_BONE;
    }
    if (!all) {
        // Not a person: each bone alone, about two axes.
        Flags holds = {0};
        SIZED(m, holds, f->joints.n);
        FILL(holds, 0);
        for (size_t v = 0; v < f->skin.n; v++) for (int k = 0; k < HANGS; k++) if (f->skin.p[v].c[k].by > 0.3f && f->skin.p[v].c[k].bone < holds.n) holds.p[f->skin.p[v].c[k].bone] = 1;
        size_t took = 0;
        for (size_t j = 1; j < f->joints.n && took < 24; j++) {
            if (!holds.p[j]) continue;
            took++;
            for (int k = 0; k < 4; k++) { turn_by(&r, j, quat_axis(k < 2 ? v3(1.f, 0.f, 0.f) : v3(0.f, 1.f, 0.f), to_radians(k % 2 ? -35.f : 35.f))); made(&r); }
        }
        return r.out;
    }
    const V3 down = v3(0.12f, 0.f, -1.f), over = v3(0.1f, 1.f, 0.f), sit = v3(0.1f, 0.6f, -0.8f), out = v3(1.f, 0.f, 0.f);
    for (int i = 0; i < 2; i++) {
        int o = 1 - i;
        // A long step, a run's high knee, an arm up with a turned back.
        arm(&r, i, v3(0.12f, -0.5f, -1.f), 15.f); arm(&r, o, v3(0.12f, 0.5f, -1.f), 25.f); leg(&r, i, 32.f, 0.f, 10.f); leg(&r, o, -28.f, 0.f, 20.f); foot(&r, i, 15.f); foot(&r, o, -35.f);
        made(&r);
        arm(&r, i, v3(0.15f, -1.f, -0.8f), 90.f); arm(&r, o, v3(0.1f, 0.6f, -0.9f), 95.f); leg(&r, i, 75.f, 0.f, 95.f); leg(&r, o, -30.f, 0.f, 45.f); foot(&r, i, -40.f); foot(&r, o, 35.f);
        made(&r);
        back(&r, v3(0.f, 0.f, 1.f), i ? -30.f : 30.f); arm(&r, i, v3(0.5f, 0.4f, 1.f), 20.f); arm(&r, o, down, 5.f); leg(&r, i, 0.f, 22.f, 0.f);
        made(&r);
    }
    arm(&r, 0, down, 5.f); arm(&r, 1, down, 5.f); made(&r);
    arm(&r, 0, over, 10.f); arm(&r, 1, over, 10.f); made(&r);
    arm(&r, 0, out, 10.f); arm(&r, 1, out, 60.f); made(&r);
    // Sitting, the feet drawn in under it on their toes, and bent over.
    arm(&r, 0, sit, 60.f); arm(&r, 1, sit, 60.f); leg(&r, 0, 88.f, 6.f, 88.f); leg(&r, 1, 88.f, 6.f, 88.f); foot(&r, 0, 40.f); foot(&r, 1, 40.f); made(&r);
    back(&r, v3(1.f, 0.f, 0.f), 40.f); arm(&r, 0, down, 10.f); arm(&r, 1, down, 10.f); made(&r);
    return r.out;
}

/// A kick to the chest with either leg, drawn in and out, and a deep crouch: a thigh goes up to the ribs there. None if it is no person.
Poses rig_high_poses(Mem *m, const Figure *f) {
    static const char *const names[2][2] = {{"thigh_l", "calf_l"}, {"thigh_r", "calf_r"}};
    Ranging r = {.m = m, .f = f, .names = moved_plains(m, f), .rest = rig_stands(m, f)};
    for (int s = 0; s < 2; s++) for (int k = 0; k < 2; k++) if ((r.leg[s][k] = moved_find(r.names, names[s][k])) == NO_BONE) return r.out;
    for (int i = 0; i < 2; i++) {
        back(&r, v3(1.f, 0.f, 0.f), -15.f); leg(&r, i, 100.f, 4.f, 110.f); made(&r);
        back(&r, v3(1.f, 0.f, 0.f), -15.f); leg(&r, i, 118.f, 0.f, 10.f); made(&r);
    }
    back(&r, v3(1.f, 0.f, 0.f), 20.f); leg(&r, 0, 115.f, 10.f, 125.f); leg(&r, 1, 115.f, 10.f, 125.f); made(&r);
    return r.out;
}
