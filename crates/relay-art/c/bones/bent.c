// Each joint of a skeleton bent once, and what that does to the skin: how far it is drawn out, whether it goes thin where it bends or is turned about itself.
#include <float.h>
#include <stdlib.h>
#include <strings.h>
#include "bones/in.h"

static int by_size(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return x < y ? -1 : x > y; }
static int by_kind(const void *a, const void *b) { const BonesFault *x = a, *y = b; return x->kind != y->kind ? (x->kind < y->kind ? -1 : 1) : x->much > y->much ? -1 : x->much < y->much; }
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
static Floats along_with(Mem *m, const Figure *f, size_t n, size_t j) {
    Floats o = {0};
    for (size_t v = 0; v < n; v++) { float s = 0.f; for (int k = 0; k < HANGS; k++) if (f->skin.p[v].c[k].by > 0.f && rig_under(f, f->skin.p[v].c[k].bone, j)) s += f->skin.p[v].c[k].by; PUSH(m, o, s); }
    return o;
}
/// How far it can go: a length of a back as thick as it is long, does not bend as a knee does, and a jaw or a shoulder blade goes a quarter of that.
static float reaches(const Figure *f, const Pose *g, size_t j, V3 mid, float thick, float bent, float degrees) {
    float far = 0.f; const char *name = f->joints.p[j].name;
    for (size_t k = j + 1; k < f->joints.n; k++) if (f->joints.p[k].parent == j) far = mostf(far, len(sub(g->p[k].t, g->p[j].t)));
    far = mostf(far, 2.f * len(sub(mid, g->p[j].t)));
    for (const char *c = name; *c; c++) if (!strncasecmp(c, "jaw", 3) || !strncasecmp(c, "scapula", 7) || !strncasecmp(c, "clavicle", 8) || !strncasecmp(c, "shoulder_", 9)) return leastf(degrees, 25.f);
    // What stands bent as it is, a head on a neck, has less to go; a limb that hangs back from where its bone came goes all the way.
    if (bent > 20.f && bent < 120.f) degrees = leastf(degrees, mostf(100.f - bent, 35.f));
    return degrees * withinf(far / mostf(2.2f * thick, 1e-9f), 0.3f, 1.f);
}
typedef struct { const Figure *f; size_t n; const Ats *all; const Pose *g; const V3s *mid; Floats *thick, *slim; } Thickness;
static void measured(void *of, size_t from, size_t to) {
    const Thickness *w = of;
    for (size_t i = from; i < to; i++) {
        Mem one; mem_open(&one);
        const size_t j = w->all->p[i]; const Floats on = along_with(&one, w->f, w->n, j); const V3 at = AT(*w->g, j).t, d = lies(w->f, w->g, j, AT(*w->mid, j), true); Floats off = {0};
        // How far the skin that is of both sides is from the bone's line; where none is of both, each point being of one bone alone, that of the faces between.
        for (int again = 0; again < 2 && !off.n; again++) for (size_t c = 0; c < (again ? w->f->mesh.corners.n : w->n); c++) {
            const size_t v = again ? w->f->mesh.corners.p[c] : c; bool is = AT(on, v) > 0.25f && on.p[v] < 0.75f;
            for (size_t k = c - c % 3; again && !is && k < c - c % 3 + 3; k++) is = (AT(on, AT(w->f->mesh.corners, k)) > 0.5f) != (on.p[v] > 0.5f);
            if (is) { const V3 r = sub(w->f->mesh.at.p[v], at); PUSH(&one, off, len(sub(r, mul(d, dot(r, d))))); }
        }
        // Not the mean: a patch that hangs on this bone by mistake, far off, says nothing of how thick it is here.
        if (off.n) qsort(off.p, off.n, sizeof *off.p, by_size);
        w->thick->p[i] = off.n ? off.p[off.n * 9 / 20] : 0.f; w->slim->p[i] = off.n ? off.p[off.n / 5] : 0.f;
        mem_close(&one);
    }
}
typedef struct { const Figure *f; const Pose *g; const EdgeMap *e; const BonesLook *look; const Ats *all; const V3s *axis, *mid; const Floats *thick, *slim, *goes; const Clip *bent, *rolled; float least_; size_t n; BonesBends *out; Mem *keep; } Bending;
static void bending(void *of, size_t from, size_t to) {
    const Bending *w = of; const Figure *f = w->f; const EdgeMap *e = w->e; const size_t n = w->n;
    for (size_t i = from; i < to; i++) {
        Mem one; const size_t j = AT(*w->all, i); BonesBend x = {.joint = j, .axis = AT(*w->axis, i), .stretch = 1.f, .typical = 1.f, .room = 1.f, .rolled = 1.f}; 
        mem_open(&one);
        const V3 at = AT(*w->g, j).t; const Floats on = along_with(&one, f, n, j); Floats long_ = {0};
        const V3s a = rig_posed(&one, f, AT(w->bent->frames, i + 1), (Floats){0}, 1), b = rig_posed(&one, f, AT(w->rolled->frames, i), (Floats){0}, 1);
        for (size_t k = 0; k < e->ends.n; k++) {
            const uint32_t p = e->ends.p[k].v[0], q = e->ends.p[k].v[1];
            if (p >= n || q >= n || (on.p[p] < 0.01f && on.p[q] < 0.01f) || (on.p[p] > 0.99f && on.p[q] > 0.99f)) continue;
            const float l = (len(sub(AT(a, p), AT(a, q))) + w->least_) / (len(sub(f->mesh.at.p[p], f->mesh.at.p[q])) + w->least_);
            PUSH(&one, long_, l);
            x.stretch = mostf(x.stretch, l);
        }
        if (long_.n) { qsort(long_.p, long_.n, sizeof *long_.p, by_size); x.typical = mostf(long_.p[(long_.n - 1) * 99 / 100], 1.f); }
        x.thick = AT(*w->thick, i); x.slim = AT(*w->slim, i); x.degrees = AT(*w->goes, i);
        bones_judge(&one, w->look, a, b, on, at, x.thick, quat_axis(x.axis, to_radians(x.degrees)), &x);
        if (x.faults.n > 1) qsort(x.faults.p, x.faults.n, sizeof *x.faults.p, by_kind);
        w->out->p[i] = x;
        w->out->p[i].faults = (BonesFaults){0};
        for (size_t k = 0; k < x.faults.n; k++) PUSH(&w->keep[i], w->out->p[i].faults, x.faults.p[k]);
        mem_close(&one);
    }
}
BonesBent bones_bend(Mem *to, const Figure *f, float degrees, unsigned threads) {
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
    Ats all = {0}; V3s axis = {0}; Floats stands = {0};
    // Those that hold something, but for the first that does: that takes all of it along.
    for (size_t j = 1; j < nj; j++) {
        bool before = false;
        for (size_t p = f->joints.p[j].parent; p != NO_BONE; p = f->joints.p[p].parent) before |= much.p[p] > 1.f;
        if (!(much.p[j] > 1.f) || drives.p[j] || !before) continue;
        const V3 d = lies(f, &g, j, mid.p[j], true), was = lies(f, &g, f->joints.p[j].parent, mid.p[f->joints.p[j].parent], true); V3 a = cross(was, d);
        // As it is bent already, else ahead or behind, else to a side.
        if (len(a) < 0.25f) a = cross(d, v3(0.f, -1.f, 0.f));
        if (len(a) < 0.25f) a = cross(d, v3(0.f, 0.f, 1.f));
        // A jaw goes open, not into the head.
        for (const char *c = f->joints.p[j].name; *c; c++) if (!strncasecmp(c, "jaw", 3)) { if (dot(cross(a, sub(mid.p[j], g.p[j].t)), sub(mid.p[f->joints.p[j].parent], mid.p[j])) > 0.f) a = mul(a, -1.f); break; }
        // What is folded together as it stands opens: a spider's knee.
        if (dot(was, d) < -0.5f && len(cross(was, d)) >= 0.25f) a = mul(a, -1.f);
        PUSH(m, all, j); PUSH(m, axis, unit(a)); PUSH(m, stands, acosf(withinf(dot(was, d), -1.f, 1.f)) * 57.29578f);
    }
    Floats thick = {0}, slim = {0}, goes = {0};
    SIZED(m, thick, all.n); SIZED(m, slim, all.n);
    share(all.n, 1, threads, measured, &(Thickness){f, n, &all, &g, &mid, &thick, &slim});
    for (size_t i = 0; i < all.n; i++) PUSH(m, goes, reaches(f, &g, AT(all, i), AT(mid, AT(all, i)), AT(thick, i), AT(stands, i), degrees));
    Clip bent = {.name = "Bent", .fps = 1.f}, rolled = {.name = "Rolled", .fps = 1.f};
    { Pose p = {0}; for (size_t k = 0; k < nj; k++) PUSH(m, p, f->joints.p[k].rest); PUSH(m, bent.frames, p); }
    for (size_t i = 0; i < all.n; i++) {
        const Pose p = bent_by(m, f, &g, all.p[i], axis.p[i], goes.p[i]), q = bent_by(m, f, &g, all.p[i], lies(f, &g, all.p[i], mid.p[all.p[i]], true), goes.p[i]);
        PUSH(m, bent.frames, p); PUSH(m, rolled.frames, q);
    }
    rig_drive(m, f, &bent); rig_drive(m, f, &rolled);
    const BonesLook *look = bones_look(m, f, threads); LIST(Mem, Mems); Mems keep = {0};
    SIZED(m, keep, all.n); SIZED(m, o.of, all.n);
    for (size_t i = 0; i < all.n; i++) mem_open(&keep.p[i]);
    share(all.n, 1, threads, bending, &(Bending){f, &g, &e, look, &all, &axis, &mid, &thick, &slim, &goes, &bent, &rolled, least_, n, &o.of, keep.p});
    for (size_t i = 0; i < all.n; i++) { o.broken += o.of.p[i].faults.n > 0; mem_over(m, &keep.p[i]); mem_close(&keep.p[i]); }
    o.clip = bent;
    MEM_KEEP(to, m, MEM_ROOT(o));
    return o;
}
