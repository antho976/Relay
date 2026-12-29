#include "motion/move.h"

void meet_ends(Mem *m, Clip *c, double blend) {
    c->looped = true;
    size_t n = c->frames.n;
    if (n < 2) give_up("a clip of one frame led into its start");
    size_t k = place(round(blend * (double)c->fps));
    k = k < 1 ? 1 : k > n - 1 ? n - 1 : k;
    Mem own;
    mem_open(&own);
    Pose first = member_copy(&own, c->frames.p[0]), last = member_copy(&own, c->frames.p[n - 1]);
    bool moves = c->morphs.n > 0;
    Floats m0 = {0}, z0 = {0};
    for (size_t i = n - k; i < n; i++) {
        float x = (float)(i + k + 1 - n) / (float)k;
        x = soft01f(x);
        Pose p = c->frames.p[i];
        for (size_t j = 0; j < p.n && j < first.n && j < last.n; j++) {
            Trs *q = &p.p[j];
            q->r = quat_norm(quat_mul(quat_slerp(STILL, quat_mul(first.p[j].r, quat_inv(last.p[j].r)), x), q->r));
            q->t = add(q->t, mul(sub(first.p[j].t, last.p[j].t), x));
        }
        if (moves) {
            // As they are now: the last frame is its own end, and is led on last.
            m0.n = z0.n = 0;
            for (size_t j = 0; j < c->morphs.p[0].n; j++) PUSH(&own, m0, c->morphs.p[0].p[j]);
            for (size_t j = 0; j < AT(c->morphs, n - 1).n; j++) PUSH(&own, z0, c->morphs.p[n - 1].p[j]);
            Floats v = AT(c->morphs, i);
            for (size_t j = 0; j < v.n && j < m0.n && j < z0.n; j++) v.p[j] += (m0.p[j] - z0.p[j]) * x;
        }
    }
    copy(c->frames.p[n - 1].p, first.p, first.n * sizeof *first.p);
    mem_close(&own);
    (void)m;
}
bool meet_root(Mem *mem, const Figure *f, Clip *c, const char **why) {
    (void)mem;
    Mem own, *m = &own;
    mem_open(m);
    size_t body = member_find(moved_plains(m, f), "pelvis"), n = c->frames.n;
    if (body == NO_BONE || f->joints.p[body].parent == NO_BONE) { mem_close(m); *why = "root_motion() and in_place() need a pelvis under a root"; return false; }
    Poses g = {0};
    V3s way = {0};
    for (size_t i = 0; i < n; i++) {
        PUSH(m, g, rig_where(m, f, c->frames.p[i]));
        V3 d = sub(AT(g.p[i], body).t, AT(g.p[0], body).t);
        // A root that turns keeps its hips where they were on it.
        const Quat by = quat_yaw(quat_mul(AT(g.p[i], 0).r, quat_inv(AT(g.p[0], 0).r)));
        if (fabsf(by.c[2]) > 1e-4f) { const V3 on = sub(AT(g.p[0], body).t, AT(g.p[0], 0).t); d = sub(add(d, on), quat_turn(by, on)); }
        PUSH(m, way, v3(d.c[0], d.c[1], 0.f));
    }
    if (n) {
        V3 last = way.p[n - 1], from = g.p[0].p[0].t;
        if (!c->looped) way = sole_eased(m, way, place((double)roundf(c->fps * 0.3f)));
        for (size_t i = 0; i < n; i++) {
            V3 d = c->looped ? mul(last, (float)i / (float)(n > 2 ? n - 1 : 1)) : way.p[i];
            Pose w = g.p[i], p = c->frames.p[i];
            w.p[0].t = v3(from.c[0] + d.c[0], from.c[1] + d.c[1], w.p[0].t.c[2]);
            // Only what hangs on the root itself moves back to where it was.
            for (size_t j = 0; j < p.n; j++) { size_t up = f->joints.p[j].parent; if (j == 0 || up == 0) p.p[j] = up == NO_BONE ? w.p[j] : trs_from(&w.p[j], &AT(w, up)); }
        }
    }
    mem_close(m);
    return true;
}
bool meet_in_place(Mem *m, const Figure *f, Clip *c, const char **why) {
    if (!meet_root(m, f, c, why)) return false;
    V3 at = f->joints.p[0].rest.t;
    for (size_t i = 0; i < c->frames.n; i++) { Trs *r = &AT(c->frames.p[i], 0); r->t = v3(at.c[0], at.c[1], r->t.c[2]); }
    return true;
}
