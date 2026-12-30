// Each joint of a skeleton bent once, and what that does to the skin: how far it is drawn out, whether it goes thin where it bends or is turned about itself.
#include <float.h>
#include <stdlib.h>
#include "bones/in.h"

static int by_size(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return x < y ? -1 : x > y; }
/// The way a bone lies: to the bones on it, or to the middle of the skin it holds.
static V3 lies(const Figure *f, const Pose *g, size_t j, V3 mid, bool any) {
    V3 to = v3(0.f, 0.f, 0.f); size_t n = 0;
    for (size_t k = j + 1; k < f->joints.n; k++) if (f->joints.p[k].parent == j) { to = add(to, g->p[k].t); n++; }
    V3 d = n ? unit(sub(mul(to, 1.f / (float)n), g->p[j].t)) : v3(0.f, 0.f, 0.f);
    if (len(d) < 0.5f && any) d = unit(sub(mid, g->p[j].t));
    return len(d) < 0.5f ? v3(0.f, 0.f, 1.f) : d;
}
static Pose bent_by(Mem *m, const Figure *f, const Pose *g, size_t j, V3 axis, float degrees) {
    Pose p = {0}; const size_t up = AT(f->joints, j).parent; const Quat on = up == NO_BONE ? STILL : AT(*g, up).r;
    for (size_t k = 0; k < f->joints.n; k++) PUSH(m, p, f->joints.p[k].rest);
    // In the figure's own ways, whatever way the bone before it is turned.
    p.p[j].r = quat_norm(quat_mul(quat_mul(quat_inv(on), quat_mul(quat_axis(axis, to_radians(degrees)), on)), p.p[j].r));
    return p;
}
BonesBent bones_bend(Mem *to, const Figure *f, float degrees, size_t most_, unsigned threads) {
    Mem own, *m = &own; BonesBent o = {.degrees = degrees}; Box3 box; const size_t n = f->skin.n < f->mesh.at.n ? f->skin.n : f->mesh.at.n, nj = f->joints.n;
    mem_open(m);
    if (!mesh_box(&f->mesh, &box) || !n) { mem_close(m); return o; }
    const Pose g = rig_stands(m, f); const float size = len(sub(box.hi, box.lo)), least_ = 0.002f * size;
    const EdgeMap e = edges_of(m, &f->mesh, threads);
    // What each bone holds, and where that is.
    Floats much = {0}; V3s mid = {0}; Flags drives = {0};
    SIZED(m, much, nj); FILL(much, 0.f); SIZED(m, mid, nj); FILL(mid, v3(0.f, 0.f, 0.f)); SIZED(m, drives, nj); FILL(drives, 0);
    for (size_t v = 0; v < n; v++) for (int k = 0; k < HANGS; k++) { const Share *x = &f->skin.p[v].c[k]; if (x->by > 0.f && x->bone < nj) { much.p[x->bone] += x->by; mid.p[x->bone] = add(mid.p[x->bone], mul(f->mesh.at.p[v], x->by)); } }
    for (size_t j = 0; j < nj; j++) if (much.p[j] > 0.f) mid.p[j] = mul(mid.p[j], 1.f / much.p[j]);
    for (size_t i = 0; i < f->driven.n; i++) AT(drives, f->driven.p[i].joint) = 1;
    Ats all = {0}; V3s axis = {0};
    // Those that hold something, but for the first that does: that takes all of it along.
    for (size_t j = 1; j < nj; j++) {
        bool before = false;
        for (size_t p = f->joints.p[j].parent; p != NO_BONE; p = f->joints.p[p].parent) before |= much.p[p] > 1.f;
        if (!(much.p[j] > 1.f) || drives.p[j] || !before) continue;
        const V3 d = lies(f, &g, j, mid.p[j], true), was = lies(f, &g, f->joints.p[j].parent, mid.p[f->joints.p[j].parent], true); V3 a = cross(was, d);
        // As it is bent already, else ahead or behind, else to a side.
        if (len(a) < 0.25f) a = cross(d, v3(0.f, -1.f, 0.f));
        if (len(a) < 0.25f) a = cross(d, v3(0.f, 0.f, 1.f));
        PUSH(m, all, j); PUSH(m, axis, unit(a));
    }
    Clip bent = {.name = "Bent", .fps = 1.f}, rolled = {.name = "Rolled", .fps = 1.f};
    { Pose p = {0}; for (size_t k = 0; k < nj; k++) PUSH(m, p, f->joints.p[k].rest); PUSH(m, bent.frames, p); }
    for (size_t i = 0; i < all.n; i++) {
        const Pose p = bent_by(m, f, &g, all.p[i], axis.p[i], degrees), q = bent_by(m, f, &g, all.p[i], lies(f, &g, all.p[i], mid.p[all.p[i]], true), degrees);
        PUSH(m, bent.frames, p); PUSH(m, rolled.frames, q);
    }
    rig_drive(m, f, &bent); rig_drive(m, f, &rolled);
    for (size_t i = 0; i < all.n; i++) {
        Mem one; BonesBend x = {.joint = all.p[i], .axis = axis.p[i], .stretch = 1.f, .typical = 1.f, .thin = 1.f, .twisted = 1.f};
        mem_open(&one);
        const size_t j = all.p[i]; const V3 at = g.p[j].t, d = lies(f, &g, j, mid.p[j], true); Floats on = {0}, long_ = {0};
        const V3s a = rig_posed(&one, f, bent.frames.p[i + 1], (Floats){0}, threads), b = rig_posed(&one, f, rolled.frames.p[i], (Floats){0}, threads);
        // How much of each point goes along.
        for (size_t v = 0; v < n; v++) { float s = 0.f; for (int k = 0; k < HANGS; k++) if (f->skin.p[v].c[k].by > 0.f && rig_under(f, f->skin.p[v].c[k].bone, j)) s += f->skin.p[v].c[k].by; PUSH(&one, on, s); }
        for (size_t k = 0; k < e.ends.n; k++) {
            const uint32_t p = e.ends.p[k].v[0], q = e.ends.p[k].v[1];
            if (p >= n || q >= n || (on.p[p] < 0.01f && on.p[q] < 0.01f) || (on.p[p] > 0.99f && on.p[q] > 0.99f)) continue;
            const float l = (len(sub(AT(a, p), AT(a, q))) + least_) / (len(sub(f->mesh.at.p[p], f->mesh.at.p[q])) + least_);
            PUSH(&one, long_, l);
            if (l > x.stretch) { x.stretch = l; x.at = lerp(f->mesh.at.p[p], f->mesh.at.p[q], 0.5f); }
        }
        if (long_.n) { qsort(long_.p, long_.n, sizeof *long_.p, by_size); x.typical = mostf(long_.p[(long_.n - 1) * 99 / 100], 1.f); }
        // A slice of skin through the joint, across the bone: how far it is from the joint, and from the bone's line where that is only turned.
        float wide_ = 0.f, sum = 0.f, was = 0.f, now = 0.f, held = 0.f, round = 0.f;
        for (size_t v = 0; v < n; v++) if (on.p[v] > 0.25f && on.p[v] < 0.75f) { const V3 r = sub(f->mesh.at.p[v], at); wide_ += len(sub(r, mul(d, dot(r, d)))); sum += 1.f; }
        wide_ = sum > 0.f ? wide_ / sum : 0.f;
        for (size_t v = 0; v < n; v++) {
            const V3 r = sub(f->mesh.at.p[v], at);
            if (!(on.p[v] > 0.1f && on.p[v] < 0.9f) || fabsf(dot(r, d)) > 0.4f * wide_) continue;
            const V3 q = sub(AT(a, v), at), t = sub(AT(b, v), at);
            was += len(r); now += len(q);
            held += len(sub(r, mul(d, dot(r, d)))); round += len(sub(t, mul(d, dot(t, d))));
        }
        if (was > 0.f) x.thin = now / was;
        if (held > 0.f) x.twisted = round / held;
        x.torn = x.typical > 2.6f || x.stretch > 6.f || x.thin < 0.62f || x.twisted < 0.5f;
        o.broken += x.torn;
        PUSH(m, o.of, x);
        mem_close(&one);
    }
    if (bent.frames.n > most_ + 1) {
        // No more pictures than can be read: the worst of them, in their order.
        Floats bad = {0}, sorted = {0}; Poses some = {0}; BonesBends left = {0};
        for (size_t i = 0; i < o.of.n; i++) { const BonesBend *x = &o.of.p[i]; const float w = x->typical + 0.3f * x->stretch + 2.f * (1.f - x->thin) + (1.f - x->twisted) - 1e-5f * (float)i; PUSH(m, bad, w); PUSH(m, sorted, w); }
        qsort(sorted.p, sorted.n, sizeof *sorted.p, by_size);
        PUSH(m, some, bent.frames.p[0]);
        for (size_t i = 0; i < o.of.n; i++) if (bad.p[i] >= sorted.p[sorted.n - most_]) { PUSH(m, some, bent.frames.p[i + 1]); PUSH(m, left, o.of.p[i]); }
        bent.frames = some; o.of = left;
    }
    o.clip = bent;
    MEM_KEEP(to, m, MEM_ROOT(o));
    return o;
}
