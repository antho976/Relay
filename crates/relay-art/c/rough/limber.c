// Bones brought into a stance, and the skin that goes with them. The bones stand with no turn of their own, so a turn in the world is all there is
// to tell; the skin goes by two quaternions a bone (a turn and a way), mixed, which keeps a knee that is folded shut as thick as it was.
#include "rough/in.h"

size_t limber_bone(const RoughPose *p, const char *name) {
    for (size_t i = 0; i < p->bones.n; i++) if (!strcmp(AT(p->bones, i).name, name)) return i;
    return NO_BONE;
}
size_t limber_up(const RoughPose *p, size_t b) { const char *on = AT(p->bones, b).on; return on ? limber_bone(p, on) : NO_BONE; }
RoughPose limber_still(Mem *m, SkelBones bones) {
    RoughPose p = {.bones = bones};
    for (size_t i = 0; i < bones.n; i++) { PUSH(m, p.turn, STILL); PUSH(m, p.at, AT(bones, i).at); }
    return p;
}
V3 limber_at(const RoughPose *p, size_t b, V3 rest) { return add(AT(p->at, b), quat_turn(AT(p->turn, b), sub(rest, AT(p->bones, b).at))); }
void limber_settle(RoughPose *p) {
    for (size_t i = 0; i < p->bones.n; i++) { size_t up = limber_up(p, i); if (up != NO_BONE && up < i) AT(p->at, i) = limber_at(p, up, AT(p->bones, i).at); }
}
/// Whether a bone hangs on this one, itself among them.
static bool hangs(const RoughPose *p, size_t b, size_t on) { while (b != NO_BONE && b != on) b = limber_up(p, b); return b == on; }
void limber_turn(RoughPose *p, size_t b, Quat q) {
    if (b == NO_BONE) return;
    Quat by = quat_mul(q, quat_inv(AT(p->turn, b)));
    for (size_t i = b; i < p->bones.n; i++) if (hangs(p, i, b)) AT(p->turn, i) = quat_norm(quat_mul(by, AT(p->turn, i)));
    limber_settle(p);
}
void limber_turned(RoughPose *p, const RoughTurns *by) {
    for (size_t i = 0; i < by->n; i++) {
        const RoughTurn *t = &AT(*by, i);
        size_t b = limber_bone(p, t->bone);
        if (b != NO_BONE) limber_turn(p, b, quat_mul(quat_euler(d3((double)t->by.c[0], (double)t->by.c[1], (double)t->by.c[2])), AT(p->turn, b)));
    }
}
void limber_shift(RoughPose *p, V3 by) { for (size_t i = 0; i < p->at.n; i++) AT(p->at, i) = add(AT(p->at, i), by); }
Quat limber_pitch(float degrees) { return quat_axis(v3(1.f, 0.f, 0.f), -to_radians(degrees)); }

typedef struct { const RoughPose *p; HumanGroup *g; Quats way; } Skinning;
static void skin_some(void *of, size_t a, size_t to) {
    Skinning *w = of;
    for (size_t v = a; v < to; v++) {
        const Shares *on = &AT(w->g->hang, v);
        Quat r = {{0.f, 0.f, 0.f, 0.f}}, d = r, first = STILL;
        float most_ = 0.f;
        for (size_t i = 0; i < on->n; i++) { Share x = AT(*on, i); if (x.by > most_ && x.bone < w->p->turn.n) most_ = x.by, first = AT(w->p->turn, x.bone); }
        if (!(most_ > 0.f)) continue;
        for (size_t i = 0; i < on->n; i++) {
            Share x = AT(*on, i);
            if (x.bone >= w->p->turn.n || !(x.by > 0.f)) continue;
            Quat q = AT(w->p->turn, x.bone), e = AT(w->way, x.bone);
            float by = quat_dot(q, first) < 0.f ? -x.by : x.by;
            for (int k = 0; k < 4; k++) r.c[k] += by * q.c[k], d.c[k] += by * e.c[k];
        }
        float l = sqrtf(quat_dot(r, r));
        if (!(l > 1e-6f)) continue;
        for (int k = 0; k < 4; k++) r.c[k] /= l, d.c[k] /= l;
        Quat t = quat_mul(d, quat_inv(r));
        AT(w->g->at, v) = add(quat_turn(r, AT(w->g->at, v)), mul(v3(t.c[0], t.c[1], t.c[2]), 2.f));
    }
}
void limber_skin(const RoughPose *p, HumanGroup *g, unsigned threads) {
    Mem own;
    mem_open(&own);
    Skinning w = {.p = p, .g = g};
    for (size_t b = 0; b < p->bones.n; b++) {
        Quat q = AT(p->turn, b);
        V3 t = sub(AT(p->at, b), quat_turn(q, AT(p->bones, b).at));
        Quat e = quat_mul((Quat){{t.c[0], t.c[1], t.c[2], 0.f}}, q);
        for (int k = 0; k < 4; k++) e.c[k] *= 0.5f;
        PUSH(&own, w.way, e);
    }
    if (g->hang.n == g->at.n) share(g->at.n, 1024, threads, skin_some, &w);
    mem_close(&own);
}
