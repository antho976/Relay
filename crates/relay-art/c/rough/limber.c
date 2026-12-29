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
RoughPose limber_laid(Mem *m, const RoughPose *p, Quat q, V3 by, float size) {
    RoughPose o = {.bones = p->bones};
    for (size_t i = 0; i < p->at.n; i++) { PUSH(m, o.turn, quat_norm(quat_mul(q, AT(p->turn, i)))); PUSH(m, o.at, mul(add(quat_turn(q, AT(p->at, i)), by), size)); }
    return o;
}
void limber_point(RoughPose *p, size_t b, size_t next, V3 to) {
    if (b == NO_BONE || next == NO_BONE) return;
    limber_turn(p, b, quat_between(unit(sub(AT(p->bones, next).at, AT(p->bones, b).at)), unit(to)));
}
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

typedef struct { const HumanGroup *g; const Ids *from, *to; const Floats *much; V3s out; } Evening;
static void even_some(void *of, size_t a, size_t to) {
    Evening *w = of;
    for (size_t v = a; v < to; v++) {
        V3 p = AT(w->g->at, v), sum = v3(0.f, 0.f, 0.f);
        uint32_t f = AT(*w->from, v), e = AT(*w->from, v + 1);
        if (AT(*w->much, v) > 0.f && e > f) {
            for (uint32_t i = f; i < e; i++) sum = add(sum, AT(w->g->at, AT(*w->to, i)));
            p = lerp(p, mul(sum, 1.f / (float)(e - f)), 0.6f * AT(*w->much, v));
        }
        AT(w->out, v) = p;
    }
}
void limber_even(HumanGroup *g, const Floats *much, int times, unsigned threads) {
    Mem own;
    mem_open(&own);
    Ids from = {0}, to = {0}, room = {0};
    size_t n = g->at.n;
    SIZED(&own, from, n + 1); FILL(from, 0);
    SIZED(&own, to, g->tris.n * 6); FILL(to, 0);
    for (size_t t = 0; t < g->tris.n; t++) for (int i = 0; i < 3; i++) AT(from, AT(g->tris, t).v[i] + 1) += 2;
    for (size_t i = 0; i < n; i++) AT(from, i + 1) += AT(from, i);
    for (size_t i = 0; i < n; i++) PUSH(&own, room, AT(from, i));
    for (size_t t = 0; t < g->tris.n; t++) for (int i = 0; i < 3; i++) for (int k = 1; k < 3; k++) AT(to, AT(room, AT(g->tris, t).v[i])++) = AT(g->tris, t).v[(i + k) % 3];
    Evening w = {.g = g, .from = &from, .to = &to, .much = much};
    SIZED(&own, w.out, n);
    for (int i = 0; i < times; i++) { share(n, 4096, threads, even_some, &w); for (size_t v = 0; v < n; v++) AT(g->at, v) = AT(w.out, v); }
    mem_close(&own);
}
