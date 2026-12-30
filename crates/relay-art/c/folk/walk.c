// A walk that was made once in each gait, on the legs of whoever has that gait.
#include "folk/in.h"

const char *folk_gait(Mem *m, const char *is, Text gait) {
    char *on = (char *)(uintptr_t)rig_words(m, "%s%.*s", is, (int)gait.n, gait.p); const size_t at = strlen(is);
    if (on[at] >= 'a' && on[at] <= 'z') on[at] = (char)(on[at] - 'a' + 'A');
    return on;
}
static size_t place_of(const Joints *all, const char *name) { for (size_t i = 0; i < all->n; i++) if (!strcmp(all->p[i].name, name)) return i; return NO_BONE; }
/// Brings an ankle to where it is to be by its hip and knee; the foot stays turned as it was.
static void reach(const Joints *of, Pose *p, Pose *all, const size_t leg[3], V3 to) {
    const V3 h = AT(*all, leg[0]).t, k = AT(*all, leg[1]).t, a = AT(*all, leg[2]).t; const float up = len(sub(k, h)), low = len(sub(a, k)), was = len(sub(a, h)), far = withinf(len(sub(to, h)), fabsf(up - low) + 1e-3f, (up + low) * 0.9995f);
    if (!(up > 1e-4f) || !(low > 1e-4f) || !(was > 1e-4f)) return;
    // The knee bends more or less in the plane it bends in, then all of the leg turns to where it is to go.
    const float open_ = acosf(withinf((up * up + low * low - was * was) / (2.f * up * low), -1.f, 1.f)), wants = acosf(withinf((up * up + low * low - far * far) / (2.f * up * low), -1.f, 1.f)); const V3 side = cross(sub(h, k), sub(a, k)); const Quat foot = AT(*all, leg[2]).r;
    const float over = len(side); const Quat bend = over > 1e-6f ? quat_axis(mul(side, 1.f / over), wants - open_) : STILL; const V3 now = add(k, quat_turn(bend, sub(a, k))); const Quat aim = quat_between(unit(sub(now, h)), unit(sub(to, h)));
    const size_t hip = AT(*of, leg[0]).parent; const Quat thigh = quat_norm(quat_mul(aim, AT(*all, leg[0]).r)), calf = quat_norm(quat_mul(aim, quat_mul(bend, AT(*all, leg[1]).r)));
    AT(*p, leg[0]).r = quat_norm(quat_mul(quat_inv(hip == NO_BONE ? STILL : AT(*all, hip).r), thigh));
    AT(*p, leg[1]).r = quat_norm(quat_mul(quat_inv(thigh), calf));
    AT(*p, leg[2]).r = quat_norm(quat_mul(quat_inv(calf), foot));
}
Clip folk_walk(Mem *m, const Clip *of, const Joints *from, const Joints *to, const FolkGirth *girth, float lift, float pace, float step, const char *name) {
    Clip o = {.name = name, .fps = of->fps, .looped = of->looped, .thin = of->thin, .roam = of->roam}; const size_t a = place_of(from, "pelvis"), b = place_of(to, "pelvis"); Ats goes = {0};
    if (a == NO_BONE || b == NO_BONE || !of->frames.n) return *of;
    // Its hips over the ground without its shoes: how much longer its legs are, and so its step.
    const float legs = (to->p[b].rest.t.c[2] - lift) / mostf(from->p[a].rest.t.c[2], 1e-3f); const size_t many = of->frames.n;
    for (size_t j = 0; j < to->n; j++) PUSH(m, goes, place_of(from, to->p[j].name));
    size_t n = many > 1 ? place((double)((float)(many - 1) / pace) + 0.5) + 1 : 1;
    if (n < 2 && many > 1) n = 2;
    size_t own[2][3], theirs[2][3]; bool legged = true; Pose at_rest[2] = {{0}}, his0 = {0}, mine0 = {0};
    static const char *const LEG[2][3] = {{"thigh_l", "calf_l", "foot_l"}, {"thigh_r", "calf_r", "foot_r"}};
    for (int s = 0; s < 2; s++) for (int k = 0; k < 3; k++) { own[s][k] = place_of(to, LEG[s][k]); theirs[s][k] = place_of(from, LEG[s][k]); legged &= own[s][k] != NO_BONE && theirs[s][k] != NO_BONE; }
    for (size_t j = 0; j < from->n; j++) PUSH(m, at_rest[0], from->p[j].rest);
    for (size_t j = 0; j < to->n; j++) PUSH(m, at_rest[1], to->p[j].rest);
    rig_globals(m, from, at_rest[0], &his0); rig_globals(m, to, at_rest[1], &mine0);
    // As a foot tilts it goes round what it stands on, its ball or its heel: that lies elsewhere under another ankle, and lower in a shoe.
    V3 about[2][2][2] = {{{{{0}}}}};
    for (int s = 0; s < 2 && legged; s++) {
        const size_t a = place_of(from, s ? "ball_r" : "ball_l"), b_ = place_of(to, s ? "ball_r" : "ball_l"); const V3 h = AT(his0, theirs[s][2]).t, i = AT(mine0, own[s][2]).t;
        for (int k = 0; k < 2; k++) { about[0][s][k] = v3(0.f, 0.f, -h.c[2] * legs); about[1][s][k] = v3(0.f, 0.f, -i.c[2]); }
        if (a != NO_BONE && b_ != NO_BONE) { about[0][s][0].c[1] = (AT(his0, a).t.c[1] - h.c[1]) * legs; about[1][s][0].c[1] = AT(mine0, b_).t.c[1] - i.c[1]; }
    }
    // Where a leg is short for his step, the hips go lower through all of it, by as much as the longest reach needs: a foot that is let go slides.
    float sinks = 0.f, opens[2] = {0.f, 0.f}; Floats went[2] = {{0}}; const bool round_ = of->looped && n > 2;
    const size_t arm[2] = {place_of(to, "upperarm_l"), place_of(to, "upperarm_r")}, hand[2] = {place_of(to, "hand_l"), place_of(to, "hand_r")}, finger[2] = {place_of(to, "middle_01_l"), place_of(to, "middle_01_r")};
    for (int turn = 0; turn < 2; turn++) for (size_t i = 0; i < n; i++) {
        Pose was = {0}, is = {0};
        clip_at(m, of, n > 1 ? (float)i / (float)(n - 1) * (float)(many - 1) / of->fps : 0.f, &was);
        for (size_t j = 0; j < to->n; j++) {
            Trs x = to->p[j].rest;
            if (goes.p[j] != NO_BONE) {
                const Trs y = AT(was, goes.p[j]);
                x.r = y.r;
                if (to->p[j].parent == NO_BONE) x.t = mul(y.t, legs);
                if (j == b) x.t = add(mul(y.t, legs), v3(0.f, 0.f, lift - sinks));
            }
            PUSH(m, is, x);
        }
        // Between a stout body and its hand there is less room than there was on who walked.
        for (int s = 0; s < 2; s++) if (arm[s] != NO_BONE && hand[s] != NO_BONE && finger[s] != NO_BONE) {
            Pose at = {0}; const float side = s ? -1.f : 1.f;
            if (turn && !(opens[s] > 0.f)) continue;
            rig_globals(m, to, is, &at);
            const V3 mid = AT(at, b).t, top = AT(at, arm[s]).t;
            if (turn) { const size_t up = to->p[arm[s]].parent; const Quat was = AT(at, arm[s]).r, now = quat_mul(quat_axis(v3(0.f, 1.f, 0.f), -side * opens[s]), was); AT(is, arm[s]).r = quat_norm(quat_mul(quat_inv(up == NO_BONE ? STILL : AT(at, up).r), now)); continue; }
            for (int k = 0; k < 3; k++) {
                const V3 h = AT(at, hand[s]).t, f = AT(at, finger[s]).t, p = sub(add(h, mul(sub(f, h), 0.75f * (float)k)), v3(mid.c[0], mid.c[1], 0.f)); const size_t z = p.c[2] > lift ? (size_t)((p.c[2] - lift) / FOLK_SLICE) : 0;
                if (z >= girth->wide.n || !(girth->wide.p[z] > 0.f)) continue;
                const float wide_ = girth->wide.p[z] + 0.035f, deep = AT(girth->deep, z) + 0.035f, y = p.c[1] / deep, need = fabsf(y) < 1.f ? wide_ * sqrtf(1.f - y * y) - side * p.c[0] : 0.f, l = top.c[2] - AT(at, hand[s]).t.c[2];
                if (need > 0.f && l > 0.1f) opens[s] = mostf(opens[s], leastf(atanf(need / l), 0.4f));
            }
        }
        // Another thigh to another calf and the same knee is another place of the foot: it goes where his step has it.
        if (legged) {
            Pose his = {0}, mine = {0};
            rig_globals(m, from, was, &his); rig_globals(m, to, is, &mine);
            for (int s = 0; s < 2; s++) {
                const V3 there = AT(his, theirs[s][2]).t, a = AT(his0, theirs[s][2]).t, b_ = AT(mine0, own[s][2]).t;
                V3 goal = v3(there.c[0] * legs, there.c[1] * legs * step + (b_.c[1] - a.c[1] * legs), b_.c[2] + (there.c[2] - a.c[2]) * legs), hip = AT(mine, own[s][0]).t; V3 off;
                // How far a tilt takes the ankle from over that place is of the foot, and not of how long the step is.
                const Quat tilt = quat_mul(AT(his, theirs[s][2]).r, quat_inv(AT(his0, theirs[s][2]).r)); const V3 toe = quat_turn(tilt, v3(0.f, -1.f, 0.f)), flat = v3(toe.c[0], toe.c[1], 0.f); const int k = toe.c[2] > 0.f;
                if (len(flat) > 1e-3f) {
                    const Quat way = quat_between(v3(0.f, -1.f, 0.f), unit(flat)); V3 his_ = sub(quat_turn(tilt, about[0][s][k]), quat_turn(way, about[0][s][k])), own_ = sub(quat_turn(tilt, about[1][s][k]), quat_turn(way, about[1][s][k]));
                    his_.c[1] *= step;
                    goal = add(goal, sub(his_, own_));
                }
                // In a shoe a toe is longer than his was: once a foot goes forward it is held clear of the ground.
                if (turn && n > 2) { const float *y = went[s].p, d = y[i ? i - 1 : round_ ? n - 2 : 0] - y[i + 1 < n ? i + 1 : round_ ? 1 : n - 1], x = withinf(d * of->fps * 0.5f / 0.7f, 0.f, 1.f); goal.c[2] += 0.011f * legs * x * x * (3.f - 2.f * x); }
                off = sub(hip, goal);
                const float all = 0.999f * (len(sub(AT(mine, own[s][1]).t, hip)) + len(sub(AT(mine, own[s][2]).t, AT(mine, own[s][1]).t))), side = off.c[0] * off.c[0] + off.c[1] * off.c[1];
                if (!turn) { PUSH(m, went[s], goal.c[1]); if (side < all * all) sinks = mostf(sinks, leastf(off.c[2] - sqrtf(all * all - side), 0.05f)); }
                else reach(to, &is, &mine, own[s], goal);
            }
        }
        if (turn) PUSH(m, o.frames, is);
    }
    o.roam.goes = mul(of->roam.goes, legs * step);
    for (size_t i = 0; i < of->events.n; i++) { Event e = of->events.p[i]; e.t /= pace; if (e.long_ > 0.f) e.long_ /= pace; PUSH(m, o.events, e); }
    return o;
}
