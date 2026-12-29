// See body.h.
#include "godot/body.h"
#include "dress/swing.h"
#include "physics/physics.h"

Figure groom_in_strands(Mem *m, const Figure *f);                          // groom/cards.h, which does not stand beside a motion's

static double r(double x) { double y = round(x * 1e4) / 1e4; return y == 0. ? 0. : y; }
static V3 y_up(V3 p) { return v3(p.c[0], p.c[2], -p.c[1]); }
static Tree *list(Mem *m, const float *p, size_t n) { Tree *l = jot_list(m); for (size_t i = 0; i < n; i++) jot_push(m, l, jot_real(m, r((double)p[i]))); return l; }
static float long_of(V3 d) { return sqrtf(d.c[0] * d.c[0] + d.c[1] * d.c[1] + d.c[2] * d.c[2]); }
/// A capsule between two points of a bone's space, Z up, as Godot has one: its middle, the turn that lays its Y along it, and its radius and whole
/// height. Put into `v`.
static void capsule(Mem *m, Tree *v, V3 from, V3 to, double radius) {
    const V3 a = y_up(from), b = y_up(to), d = sub(b, a);
    const float far = long_of(d);
    const Quat turn = far > 1e-6f ? quat_between(v3(0.f, 1.f, 0.f), v3(d.c[0] / far, d.c[1] / far, d.c[2] / far)) : (Quat){{0.f, 0.f, 0.f, 1.f}};
    Tree *at = jot_list(m), *size = jot_list(m);
    for (int k = 0; k < 3; k++) jot_push(m, at, jot_real(m, r((double)(a.c[k] + b.c[k]) / 2.)));
    jot_push(m, size, jot_real(m, r(radius)));
    jot_push(m, size, jot_real(m, r((double)far + radius * 2.)));
    jot_set(m, v, "at", at);
    jot_set(m, v, "turn", list(m, turn.c, 4));
    jot_set(m, v, "capsule", size);
}
/// The bone a game moves the whole body by, when a clip does: a root that carries nothing itself.
static const char *root_motion(Mem *m, const Figure *f) {
    size_t i = 0;
    while (i < f->joints.n && f->joints.p[i].parent != NO_BONE) i++;
    if (i == f->joints.n || strcmp(moved_plain(m, f->joints.p[i].name), "root")) return NULL;
    for (size_t v = 0; v < f->skin.n; v++) for (int k = 0; k < HANGS; k++) if (f->skin.p[v].c[k].bone == i && f->skin.p[v].c[k].by > 0.f) return NULL;
    for (size_t c = 0; c < f->clips.n; c++) {
        const Poses *all = &f->clips.p[c].frames;
        for (size_t t = 0; t < all->n; t++) {
            const Trs *p = &AT(all->p[t], i), *first = &AT(all->p[0], i);
            bool goes = quat_degrees(quat_mul(quat_inv(first->r), p->r)) > 0.1f;
            for (int k = 0; k < 3; k++) goes |= fabsf(p->t.c[k] - first->t.c[k]) > 1e-3f;
            if (goes) return f->joints.p[i].name;
        }
    }
    return NULL;
}
static V3 within_bone(const Trs *rest, V3 p) { return quat_turn(quat_inv(rest->r), sub(p, rest->t)); }

/// A blend space as a file: where each clip lies by how fast it goes to the right and ahead, in metres a second (only ahead, when no clip goes any
/// other way).
typedef struct { const Sample *s; const Clip *c; double x, y; } Put;
LIST(Put, Puts);
static double long_clip(const Put *p) { return p->c ? (double)clip_length(p->c) : 1.; }
static const char *blend(Mem *m, const Figure *f, const Samples *all) {
    Puts some = {0};
    // Straight back is said twice, at both ends of the way round, and is one place here.
    for (size_t i = 0; i < all->n; i++) {
        const Sample *s = &all->p[i];
        bool had = false;
        for (size_t k = 0; k < some.n; k++) had |= !strcmp(some.p[k].s->clip, s->clip);
        if (had) continue;
        const double a = dto_radians(s->direction);
        Put p = {s, NULL, r(s->speed * sin(a)), r(s->speed * cos(a))};
        for (size_t k = 0; k < f->clips.n && !p.c; k++) if (!strcmp(f->clips.p[k].name, s->clip)) p.c = &f->clips.p[k];
        PUSH(m, some, p);
    }
    bool flat = true;
    // Godot keeps clips in step by giving each one round of the same time. Standing lasts as long as many steps, and blended so a slow walk would
    // creep: so each that goes has as many steps in its round as standing lasts.
    double still = 0., slowest = 0., most_[2] = {0., 0.};
    for (size_t i = 0; i < some.n; i++) {
        const Put *p = &some.p[i];
        flat &= p->s->direction == 0.;
        if (p->s->speed == 0.) still = most(still, long_clip(p));
        if (p->s->speed > 0. && p->c && p->c->looped) slowest = most(slowest, long_clip(p));
        most_[0] = most(most_[0], fabs(p->x));
        most_[1] = most(most_[1], fabs(p->y));
    }
    for (int k = 0; k < 2; k++) most_[k] = most(most_[k], 0.1);
    const double steps = still > 0. && slowest > 0. ? most(round(still / slowest), 1.) : 1.;
    const char *t = jot_fmt(m, "[gd_resource type=\"AnimationNodeBlendSpace%dD\" format=3]\n", flat ? 1 : 2);
    for (size_t i = 0; i < some.n; i++) {
        const Put *p = &some.p[i];
        t = jot_fmt(m, "%s\n[sub_resource type=\"AnimationNodeAnimation\" id=\"%zu\"]\nanimation = &%s\n", t, i + 1, jot_quoted(m, jot_t(p->s->clip)));
        if (steps > 1. && p->s->speed > 0.) t = jot_fmt(m, "%suse_custom_timeline = true\ntimeline_length = %s\nstretch_time_scale = false\nstart_offset = 0.0\nloop_mode = 1\n", t, jot_r64(m, round(long_clip(p) * steps * 1e6) / 1e6));
    }
    t = flat ? jot_fmt(m, "%s\n[resource]\nmin_space = 0.0\nmax_space = %s\nvalue_label = \"ahead\"\n", t, jot_d64(m, most_[1]))
        : jot_fmt(m, "%s\n[resource]\nmin_space = Vector2(%s, %s)\nmax_space = Vector2(%s, %s)\nx_label = \"right\"\ny_label = \"ahead\"\n", t, jot_r64(m, -most_[0]), jot_r64(m, -most_[1]), jot_r64(m, most_[0]), jot_r64(m, most_[1]));
    t = jot_fmt(m, "%ssync_mode = 2\n", t);
    for (size_t i = 0; i < some.n; i++) {
        const Put *p = &some.p[i];
        const char *at = flat ? jot_d64(m, p->y) : jot_fmt(m, "Vector2(%s, %s)", jot_r64(m, p->x), jot_r64(m, p->y));
        t = jot_fmt(m, "%sblend_point_%zu/node = SubResource(\"%zu\")\nblend_point_%zu/pos = %s\nblend_point_%zu/name = &%s\n", t, i, i + 1, i, at, i, jot_quoted(m, jot_t(p->s->clip)));
    }
    return t;
}

/// Where it aims as a space: a pose for each, by degrees to its right and up.
static const char *aimed(Mem *m, const MoveSet *s) {
    double most_[2] = {1., 1.};
    size_t n = 0;
    const char *t = "[gd_resource type=\"AnimationNodeBlendSpace2D\" format=3]\n", *points = "";
    for (size_t i = 0; i < s->of.n; i++) {
        const SetMove *a = &s->of.p[i];
        if (!a->aims) continue;
        for (int k = 0; k < 2; k++) most_[k] = most(most_[k], fabs(a->aim.c[k]));
        t = jot_fmt(m, "%s\n[sub_resource type=\"AnimationNodeAnimation\" id=\"%zu\"]\nanimation = &%s\n", t, n + 1, jot_quoted(m, jot_t(a->clip)));
        points = jot_fmt(m, "%sblend_point_%zu/node = SubResource(\"%zu\")\nblend_point_%zu/pos = Vector2(%s, %s)\nblend_point_%zu/name = &%s\n", points, n, n + 1, n, jot_r64(m, a->aim.c[0]), jot_r64(m, a->aim.c[1]), n, jot_quoted(m, jot_t(a->clip)));
        n++;
    }
    if (!n) return NULL;
    return jot_fmt(m, "%s\n[resource]\nmin_space = Vector2(%s, %s)\nmax_space = Vector2(%s, %s)\nx_label = \"right\"\ny_label = \"up\"\n%s", t, jot_r64(m, -most_[0]), jot_r64(m, -most_[1]), jot_r64(m, most_[0]), jot_r64(m, most_[1]), points);
}

GodotBody godot_body(Mem *m, const Figure *f, const FigNotes *sockets) {
    GodotBody o = {.said = jot_object(m)};
    const char *root = root_motion(m, f);
    if (root) jot_set(m, o.said, "root_motion", jot_words(m, jot_t(root)));
    if (sockets->n) { Tree *l = jot_list(m); for (size_t i = 0; i < sockets->n; i++) jot_push(m, l, jot_words(m, jot_t(sockets->p[i]))); jot_set(m, o.said, "sockets", l); }
    const Pose rest = rig_stands(m, f);
    if (f->chains.n) {
        Tree *v = jot_object(m), *chains = jot_list(m), *body = jot_list(m);
        for (size_t i = 0; i < f->chains.n; i++) {
            const ChainOf *c = &f->chains.p[i];
            Tree *x = jot_object(m), *bones = jot_list(m);
            for (size_t k = 0; k < c->bones.n; k++) jot_push(m, bones, jot_words(m, jot_t(c->bones.p[k])));
            const size_t j = c->bones.n ? rig_joint(f, c->bones.p[c->bones.n - 1]) : NO_BONE;
            jot_set(m, x, "bones", bones);
            jot_set(m, x, "tail", jot_real(m, j == NO_BONE ? 0.05 : r(sqrt((double)dot(f->joints.p[j].rest.t, f->joints.p[j].rest.t)))));
            jot_set(m, x, "radius", jot_real(m, r((double)c->chain->radius)));
            jot_push(m, chains, x);
        }
        const SwingLimbs limbs = swing_limbs(m, f);
        for (size_t i = 0; i < limbs.n; i++) {
            const SwingLimb *l = &limbs.p[i];
            const size_t b = rig_joint(f, l->bone);
            if (b == NO_BONE) continue;
            Tree *x = jot_object(m);
            jot_set(m, x, "bone", jot_words(m, jot_t(l->bone)));
            capsule(m, x, within_bone(&AT(rest, b), l->from), within_bone(&AT(rest, b), l->to), (double)l->radius);
            jot_push(m, body, x);
        }
        jot_set(m, v, "chains", chains);
        jot_set(m, v, "body", body);
        jot_set(m, o.said, "swing", v);
    }
    // One whose clips are all falls already has none to give.
    FleshSaid s;
    bool whole = false;
    for (size_t i = 0; i < f->clips.n; i++) whole |= baked_whole(&f->clips.p[i]);
    // Its hair weighs next to nothing.
    const Figure bare = f->hairy.n ? groom_in_strands(m, f) : *f;
    if (flop_said(m, &bare, &s) && !whole) {
        Tree *all = jot_list(m);
        for (size_t i = 0; i < s.bodies.n; i++) {
            const FleshBody *b = &s.bodies.p[i];
            Tree *v = jot_object(m);
            if (b->capsule) capsule(m, v, thin(b->a), thin(b->b), b->radius);
            else {
                Tree *turn = jot_list(m), *box = jot_list(m);
                const V3 at = y_up(thin(b->a));
                for (int k = 0; k < 4; k++) jot_push(m, turn, jot_whole(m, k == 3));
                for (int k = 0; k < 3; k++) jot_push(m, box, jot_real(m, r(b->b.c[k ? 3 - k : 0] * 2.)));
                jot_set(m, v, "at", list(m, at.c, 3));
                jot_set(m, v, "turn", turn);
                jot_set(m, v, "box", box);
            }
            jot_set(m, v, "bone", jot_words(m, jot_t(b->bone)));
            // Told to 10 g, so a trigger or a small feather is told as nothing, which Godot refuses for a kilogram.
            jot_set(m, v, "mass", jot_real(m, most(b->mass_kg, 0.002)));
            for (size_t k = 0; k < s.joints.n; k++) {
                const FleshJoint *j = &s.joints.p[k];
                if (strcmp(j->bone, b->bone)) continue;
                static const Quat UP = {{-0x1.6a09e6p-1f, 0.f, 0.f, 0x1.6a09e6p-1f}};
                const Quat q = quat_mul(UP, (Quat){{(float)j->frame.c[0], (float)j->frame.c[1], (float)j->frame.c[2], (float)j->frame.c[3]}});
                Tree *x = jot_object(m), *limits = jot_list(m);
                const D2 far[3] = {j->bend, j->side, j->twist};
                for (int a = 0; a < 3; a++) { Tree *l = jot_list(m); for (int e = 0; e < 2; e++) jot_push(m, l, jot_real(m, far[a].c[e])); jot_push(m, limits, l); }
                jot_set(m, x, "turn", list(m, q.c, 4));
                jot_set(m, x, "limits", limits);
                jot_set(m, v, "joint", x);
                break;
            }
            jot_push(m, all, v);
        }
        jot_set(m, o.said, "ragdoll", all);
    }
    Tree *spaces = jot_list(m);
    for (size_t i = 0; i < f->blend.n; i++) {
        const Blend *b = &f->blend.p[i];
        const char *file = jot_fmt(m, "%s_%sLocomotion.tres", f->name, b->name), *t = blend(m, f, &b->of);
        FigFile x = {file, {0}};
        bytes_put(m, &x.b, t, strlen(t));
        PUSH(m, o.spaces, x);
        Tree *v = jot_object(m);
        jot_set(m, v, "name", jot_say(m, "%sLocomotion", b->name));
        jot_set(m, v, "file", jot_words(m, jot_t(file)));
        jot_push(m, spaces, v);
    }
    for (size_t i = 0; i < f->sets.n; i++) {
        const char *t = aimed(m, &f->sets.p[i]);
        if (!t) continue;
        FigFile x = {jot_fmt(m, "%s_%sAim.tres", f->name, f->sets.p[i].name), {0}};
        bytes_put(m, &x.b, t, strlen(t));
        PUSH(m, o.spaces, x);
        Tree *v = jot_object(m);
        jot_set(m, v, "name", jot_say(m, "%sAim", f->sets.p[i].name));
        jot_set(m, v, "file", jot_words(m, jot_t(x.name)));
        jot_push(m, spaces, v);
    }
    if (spaces->n) jot_set(m, o.said, "blend_spaces", spaces);
    for (size_t i = 0; i < f->clips.n; i++) {
        const Clip *c = &f->clips.p[i];
        o.fps = i ? most(o.fps, (double)c->fps) : (double)c->fps;
        if (c->looped) PUSH(m, o.loops, c->name);
    }
    return o;
}
