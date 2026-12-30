// Where the joints of a changed part belong, and a second set of them.
#include "open/in.h"

/// The turn, size and move that takes points nearest to where they are now, weighed: Horn's, by the largest of a small matrix of four.
typedef struct { D3 a, b; double w, aa, m[3][3]; } Sums;
static void counted(Sums *s, V3 was, V3 now, double w) {
    const D3 a = wide(was), b = wide(now);
    s->w += w; s->a = dadd(s->a, dmul(a, w)); s->b = dadd(s->b, dmul(b, w)); s->aa += w * ddot(a, a);
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) s->m[i][j] += w * a.c[i] * b.c[j];
}
static bool fitted(const Sums *s, Trs *out) {
    if (!(s->w > 1e-9)) return false;
    const D3 a = dmul(s->a, 1. / s->w), b = dmul(s->b, 1. / s->w); double m[3][3], n[4][4], q[4][4] = {{1., 0., 0., 0.}, {0., 1., 0., 0.}, {0., 0., 1., 0.}, {0., 0., 0., 1.}}; const double spread = s->aa / s->w - ddot(a, a);
    if (!(spread > 1e-10)) return false;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) m[i][j] = s->m[i][j] / s->w - a.c[i] * b.c[j];
    // Points on a line say nothing of a turn about it.
    const double tr = m[0][0] + m[1][1] + m[2][2];
    n[0][0] = tr; n[0][1] = m[1][2] - m[2][1]; n[0][2] = m[2][0] - m[0][2]; n[0][3] = m[0][1] - m[1][0];
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) n[i + 1][j + 1] = m[i][j] + m[j][i] - (i == j ? tr : 0.);
    for (int i = 1; i < 4; i++) n[i][0] = n[0][i];
    // Jacobi's turns: a dozen rounds are more than four numbers want.
    for (int round = 0; round < 24; round++) for (int i = 0; i < 4; i++) for (int j = i + 1; j < 4; j++) {
        if (fabs(n[i][j]) < 1e-300) continue;
        const double t0 = (n[j][j] - n[i][i]) / (2. * n[i][j]), t = (t0 >= 0. ? 1. : -1.) / (fabs(t0) + sqrt(t0 * t0 + 1.)), c = 1. / sqrt(t * t + 1.), d = t * c;
        for (int k = 0; k < 4; k++) { const double x = n[k][i], y = n[k][j]; n[k][i] = c * x - d * y; n[k][j] = d * x + c * y; }
        for (int k = 0; k < 4; k++) { const double x = n[i][k], y = n[j][k]; n[i][k] = c * x - d * y; n[j][k] = d * x + c * y; }
        for (int k = 0; k < 4; k++) { const double x = q[k][i], y = q[k][j]; q[k][i] = c * x - d * y; q[k][j] = d * x + c * y; }
    }
    int top = 0;
    for (int i = 1; i < 4; i++) if (n[i][i] > n[top][top]) top = i;
    const Quat r = quat_norm((Quat){{(float)q[1][top], (float)q[2][top], (float)q[3][top], (float)q[0][top]}});
    // How much larger: what lies along each other of both, over what there was.
    double along = 0.;
    for (int i = 0; i < 3; i++) { V3 e = v3(0.f, 0.f, 0.f); e.c[i] = 1.f; const V3 t = quat_turn(r, e); for (int j = 0; j < 3; j++) along += (double)t.c[j] * m[i][j]; }
    const double k = along / spread;
    if (!(k > 1e-3) || !(k < 1e3)) return false;
    const float z = fabs(k - 1.) < 1e-4 ? 1.f : (float)k;
    const V3 mid = v3((float)a.c[0], (float)a.c[1], (float)a.c[2]), to = v3((float)b.c[0], (float)b.c[1], (float)b.c[2]);
    *out = (Trs){sub(to, mul(quat_turn(r, mid), z)), r, v3(z, z, z)};
    return true;
}
/// Flat or along a line: no telling how it is turned.
static bool stands_wide(const OpenSkin *s, size_t j) {
    Sums x = {0}; double c[3][3];
    for (size_t v = 0; v < s->was.n; v++) if (s->own.p[v]) for (int k = 0; k < HANGS; k++) if (s->skin.p[v].c[k].by > 0.f && s->skin.p[v].c[k].bone == j) counted(&x, s->was.p[v], s->was.p[v], (double)s->skin.p[v].c[k].by);
    if (!(x.w > 0.)) return false;
    const D3 a = dmul(x.a, 1. / x.w);
    for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) c[i][k] = x.m[i][k] / x.w - a.c[i] * a.c[k];
    const double tr = c[0][0] + c[1][1] + c[2][2], two = c[0][0] * c[1][1] - c[0][1] * c[0][1] + c[1][1] * c[2][2] - c[1][2] * c[1][2] + c[0][0] * c[2][2] - c[0][2] * c[0][2];
    return tr > 1e-10 && two > 1e-4 * tr * tr;
}
Pose open_went(Mem *m, const Figure *from, const OpenSkin *s, Flags limb) {
    Pose o = {0}; Mem own; Sums *of, all = {0}; size_t cap = 0; Trs whole = TRS_HERE;
    SIZED(m, o, from->joints.n);
    FILL(o, TRS_HERE);
    if (!o.n) return o;
    mem_open(&own);
    of = mem_grow(&own, NULL, &cap, from->joints.n, sizeof *of);
    for (size_t v = 0; v < s->was.n; v++) {
        if (!AT(s->own, v)) continue;
        counted(&all, s->was.p[v], AT(s->mesh.at, v), 1.);
        for (int k = 0; k < HANGS; k++) { const Share h = AT(s->skin, v).c[k]; if (h.by > 0.f && h.bone < o.n) counted(&of[h.bone], s->was.p[v], s->mesh.at.p[v], (double)h.by); }
    }
    (void)fitted(&all, &whole);
    for (size_t j = 0; j < o.n; j++) {
        const size_t up = from->joints.p[j].parent;
        if (!AT(limb, j)) continue;
        // A bone that holds little or a flat thing goes as the one it hangs on.
        if (!(of[j].w > 2.) || !stands_wide(s, j) || !fitted(&of[j], &o.p[j])) o.p[j] = up != NO_BONE && AT(limb, up) ? AT(o, up) : whole;
    }
    mem_close(&own);
    return o;
}
/// The limb's own joints from the bones they hang on, once each has gone where `went` says. `up`: by joint, the place of what it hangs on.
static Trs rest_of(const Pose *g, const Pose *went, size_t j, const Trs *up) {
    Trs t = trs_then(&AT(*went, j), &AT(*g, j));
    // A joint is a place and a turn: the size went into the skin.
    t.s = AT(*g, j).s;
    return up ? trs_from(&t, up) : t;
}
/// A pose's joint as far from its new rest as it was from the old.
static Trs carried(const Trs *was, const Trs *now, const Trs *pose, float large) {
    Trs o = *pose;
    o.r = quat_norm(quat_mul(now->r, quat_mul(quat_inv(was->r), pose->r)));
    const V3 d = quat_turn(quat_mul(now->r, quat_inv(was->r)), sub(pose->t, was->t));
    o.t = add(now->t, mul(d, large));
    return o;
}
void open_rest(Mem *m, Figure *f, Flags limb, Pose went) {
    const Pose g = rig_stands(m, f); Pose now = COPY_OF(m, g); const Joints was = f->joints; bool any = false;
    f->joints = COPY_OF(m, f->joints);
    for (size_t j = 0; j < f->joints.n; j++) {
        const size_t up = f->joints.p[j].parent; const Trs still = TRS_HERE;
        if (!AT(limb, j) || !memcmp(&AT(went, j), &still, sizeof still)) {
            // One beside the limb hangs where it did.
            if (up != NO_BONE && memcmp(&AT(now, up), &AT(g, up), sizeof(Trs))) f->joints.p[j].rest = trs_from(&AT(g, j), &AT(now, up));
            continue;
        }
        f->joints.p[j].rest = rest_of(&g, &went, j, up != NO_BONE ? &AT(now, up) : NULL);
        now.p[j] = up != NO_BONE ? trs_then(&AT(now, up), &f->joints.p[j].rest) : f->joints.p[j].rest;
        any = true;
    }
    if (!any) return;
    f->clips = COPY_OF(m, f->clips);
    for (size_t c = 0; c < f->clips.n; c++) {
        Clip *k = &f->clips.p[c];
        k->frames = COPY_OF(m, k->frames);
        for (size_t i = 0; i < k->frames.n; i++) {
            Pose *p = &k->frames.p[i];
            *p = COPY_OF(m, *p);
            for (size_t j = 0; j < p->n && j < was.n; j++) if (memcmp(&was.p[j].rest, &f->joints.p[j].rest, sizeof(Trs))) p->p[j] = carried(&was.p[j].rest, &f->joints.p[j].rest, &p->p[j], AT(went, j).s.c[0]);
        }
    }
}
void open_echo(Mem *m, const Figure *f, Clip *c) {
    if (!f->echo.n) return;
    Poses *frames[2] = {&c->frames, NULL}; Poses before = {&c->before, 1, 1}; Flags said = {0};
    if (c->before.n) frames[1] = &before;
    c->frames = COPY_OF(m, c->frames);
    SIZED(m, said, f->joints.n);
    FILL(said, 0);
    for (int s = 0; s < 2 && frames[s]; s++) for (size_t i = 0; i < frames[s]->n; i++) {
        Pose p = COPY_OF(m, frames[s]->p[i]);
        while (p.n < f->joints.n) PUSH(m, p, f->joints.p[p.n].rest);
        frames[s]->p[i] = p;
        for (size_t k = 0; k < f->echo.n; k++) {
            const size_t j = f->echo.p[k].joint; const Trs *is = &AT(p, j), *rest = &AT(f->joints, j).rest;
            if (len(sub(is->t, rest->t)) > 1e-5f || fabsf(quat_dot(is->r, rest->r)) < 0.999999f) said.p[j] = 1;
        }
    }
    for (int s = 0; s < 2 && frames[s]; s++) for (size_t i = 0; i < frames[s]->n; i++) for (size_t k = 0; k < f->echo.n; k++) {
        const Echo *e = &f->echo.p[k]; Pose *p = &frames[s]->p[i];
        if (e->of != NO_BONE && !said.p[e->joint]) p->p[e->joint] = carried(&AT(f->joints, e->of).rest, &f->joints.p[e->joint].rest, &AT(*p, e->of), e->large);
    }
}
OpenWhy open_twice(Mem *m, Figure *f, const Figure *from, Flags limb, Pose went, size_t on, const char *end, Ats *to) {
    const Pose g = rig_stands(m, from); Pose now = rig_stands(m, f); const size_t first = f->joints.n;
    *to = (Ats){0};
    for (size_t j = 0; j < from->joints.n; j++) PUSH(m, *to, j < first && !strcmp(f->joints.p[j].name, from->joints.p[j].name) ? j : rig_joint(f, from->joints.p[j].name));
    f->joints = COPY_OF(m, f->joints);
    f->echo = COPY_OF(m, f->echo);
    for (size_t j = 0; j < from->joints.n; j++) {
        const Joint *x = &from->joints.p[j];
        if (!AT(limb, j)) continue;
        const char *name = rig_words(m, "%s%s", x->name, end);
        if (rig_joint(f, name) != NO_BONE) return rig_words(m, "there is a bone \"%s\" already: say name= for another end of theirs than \"%s\"", name, end);
        size_t up = x->parent != NO_BONE && AT(limb, x->parent) ? AT(*to, x->parent) : on != NO_BONE ? on : x->parent != NO_BONE ? AT(*to, x->parent) : 0;
        if (up == NO_BONE) return rig_words(m, "it has no bone \"%s\" for \"%s\" to hang on: say bone=", from->joints.p[x->parent].name, x->name);
        const Trs rest = rest_of(&g, &went, j, &AT(now, up));
        const size_t is = f->joints.n;
        if (is >= UINT16_MAX) return "it has more bones than can be told apart";
        PUSH(m, f->joints, ((Joint){name, up, rest}));
        PUSH(m, now, trs_then(&AT(now, up), &rest));
        PUSH(m, f->echo, ((Echo){is, from == f || rig_joint(f, x->name) != NO_BONE ? rig_joint(f, x->name) : NO_BONE, AT(went, j).s.c[0]}));
        to->p[j] = is;
    }
    // Bones another moves: the second set's by the second set.
    f->driven = COPY_OF(m, f->driven);
    for (size_t i = 0; i < from->driven.n; i++) {
        Driven d = from->driven.p[i];
        if (!AT(limb, d.joint)) continue;
        d.joint = AT(*to, d.joint);
        d.of = AT(*to, d.of);
        if (d.joint != NO_BONE && d.of != NO_BONE) PUSH(m, f->driven, d);
    }
    f->clips = COPY_OF(m, f->clips);
    for (size_t c = 0; c < f->clips.n; c++) open_echo(m, f, &f->clips.p[c]);
    return NULL;
}
