#pragma once
// For the test.c of act and motion alone: what one can say of a clip by looking at it: how far any of it is in the floor, how far a foot that stands is
// drawn along, how a joint is bent.
#include "roam/trial.h"
// What a beast is made of has a word in common with how a body moves.
#define Flesh FleshOfBeast
#include "beast/beast.h"
#undef Flesh
// Of human/head.h and human/skull.h just this: the rest of them has more words in common with motion/move.h.
typedef struct HeadLore HeadLore;
const HeadLore *skull_lore(Mem *m, unsigned threads);
bool whole_make(Mem *m, const HeadLore *l, const HumanRecipe *h, HumanMores more, unsigned threads, Human *out, const char **why);

static int floor_bad;
/// What a body is, its bones and its skin on them: bodies as a recipe has them, for tubes round bones have no soles to stand on nor palms to hold with.
static inline Figure floor_body(Mem *m, const SkelBones *bones, const Human *made) {
    Figure f = {.name = "body"};
    const char *why;
    V3s at = {0};
    Tris tris = {0};
    if (!skel_hang(m, *bones, (NearAsk){NULL, near_any}, &f.joints, &why)) give_up(why);
    // Its skin alone: a tuft or a tooth of its own stands where it likes.
    for (size_t i = 0; i < 1 && i < made->parts.n; i++) {
        const HumanGroup *g = &made->parts.p[i];
        const uint32_t from = (uint32_t)at.n;
        for (size_t v = 0; v < g->at.n; v++) {
            Shares w = g->hang.p[v];
            for (size_t k = 0; k < w.n; k++) { const size_t j = rig_joint(&f, made->names.p[w.p[k].bone]); w.p[k].bone = (uint16_t)(j == NO_BONE ? 0 : j); }
            PUSH(m, at, g->at.p[v]);
            PUSH(m, f.skin, rig_hang(w));
        }
        for (size_t t = 0; t < g->tris.n; t++) PUSH(m, tris, (Tri){{g->tris.p[t].v[0] + from, g->tris.p[t].v[1] + from, g->tris.p[t].v[2] + from}});
    }
    f.mesh = mesh_of_tris(m, at, tris);
    PUSH(m, f.mats, "skin");
    return f;
}
static inline Figure floor_beast(Mem *m, const char *kind) {
    RBeastRecipe r;
    SkelBones b;
    Human made;
    const char *why = "";
    if (!beast_of(kind, &r)) exit(1);
    r.tris = 3000;
    if (!beast_make(m, &r, (HumanMores){0}, 2, &made, &why) || !beast_bones(m, &r, &b, &why)) { printf("%s: %s\n", kind, why); exit(1); }
    Figure f = floor_body(m, &b, &made);
    f.gait = beast_kind(r.kind)->gait;
    return f;
}
static inline Figure floor_person(Mem *m, const char *kind) {
    HumanRecipe h;
    SkelBones b;
    Human made;
    const char *why = "";
    if (!human_of(kind, &h)) exit(1);
    h.tris = 5000;
    if (!whole_make(m, skull_lore(m, 2), &h, (HumanMores){0}, 2, &made, &why) || !human_bones(m, &h, &b, &why)) { printf("%s: %s\n", kind, why); exit(1); }
    return floor_body(m, &b, &made);
}
/// Says what is over its limit; all of them, for it to be seen which.
static inline void floor_most(const char *what, float is, float most_) { if (!(is <= most_)) { printf("%s: %.3f, and at most %.3f is right\n", what, (double)is, (double)most_); floor_bad++; } }
/// One act of a body, or a walk, from a clip that is there or from how it stands.
static inline Clip floor_clip(Mem *m, const Figure *f, const char *name, RAct a, const Stage *stage, Clips done, bool looped) {
    const StandAsk stand = {NULL, stands};
    const NearAsk near = {NULL, near_any};
    const MadeHelp help = {.act = {.near = near, .threads = 1, .stand = stand}, .roam = {near, stand, {NULL, lap_thighs, lap_flat, lap_calm}, 1}};
    RClipRecipe r = {.name = said(name), .fps = 30., .looped = looped};
    const Stage none = {0};
    Clip c = {0};
    size_t at;
    const char *why = "";
    PUSH(m, r.acts, ((RActNoSpan){.a = a}));
    if (!made_clip(m, f, &r, stage ? stage : &none, done, &help, &c, &at, &why)) { printf("%s: %s\n", name, why); exit(1); }
    return c;
}
static inline RAct floor_play(Mem *m, RPlayWhat what, const char *kind, const char *start) {
    size_t cap = 0;
    RPlay *p = mem_grow(m, NULL, &cap, 1, sizeof *p);
    *p = (RPlay){.what = what, .kind = said(kind), .power = 1., .seed = 1, .count = 1, .start = said(start)};
    return (RAct){.is = ACT_PLAY, .play = p};
}
/// How far the lowest of its skin is in the ground, which is as steep ahead as said, against how it stands.
static inline float floor_in(const Figure *f, const Clip *c, float steep) {
    Mem m;
    mem_open(&m);
    float in = 0.f, s = tanf(to_radians(steep)), own = 1e9f;
    const V3s still = rig_posed(&m, f, rig_rest(&m, f), (Floats){0}, 1);
    for (size_t k = 0; k < still.n; k++) own = leastf(own, still.p[k].c[2]);
    for (size_t i = 0; i < c->frames.n; i++) {
        const V3s at = rig_posed(&m, f, c->frames.p[i], (Floats){0}, 1);
        for (size_t k = 0; k < at.n; k++) in = mostf(in, own - at.p[k].c[1] * s - at.p[k].c[2]);
    }
    mem_close(&m);
    return in;
}
/// How far any foot goes along the floor while it is on it, all in all: by the one of its points that goes least. From frame `from` to `to`.
static inline float floor_slid(const Figure *f, const Clip *c, size_t from, size_t to) {
    static const char *const FEET[4] = {"foot_l", "foot_r", "forefoot_l", "forefoot_r"};
    Mem m;
    mem_open(&m);
    float all[4] = {0.f}, o = 0.f, on = 1e9f;
    V3s last = {0};
    const V3s still = rig_posed(&m, f, rig_rest(&m, f), (Floats){0}, 1);
    for (size_t k = 0; k < still.n; k++) on = leastf(on, still.p[k].c[2] + 0.005f);
    for (size_t i = from; i < to && i < c->frames.n; i++) {
        const V3s at = rig_posed(&m, f, c->frames.p[i], (Floats){0}, 1);
        for (int k = 0; k < 4 && last.n; k++) {
            const size_t foot = rig_joint(f, FEET[k]);
            float least_ = 1e9f;
            if (foot == NO_BONE) continue;
            for (size_t v = 0; v < at.n; v++) if (rig_under(f, f->skin.p[v].c[0].bone, foot) && at.p[v].c[2] < on && last.p[v].c[2] < on) least_ = leastf(least_, hypotf(at.p[v].c[0] - last.p[v].c[0], at.p[v].c[1] - last.p[v].c[1]));
            if (least_ < 1e9f) all[k] += least_;
        }
        last = at;
    }
    for (int k = 0; k < 4; k++) o = mostf(o, all[k]);
    mem_close(&m);
    return o;
}
/// How far a joint is bent: from the line of the bone before it to that of the next, in degrees.
static inline float floor_bent(const Figure *f, const Pose p, const char *a, const char *b, const char *c) {
    const V3 u = member_at(f, p, rig_joint(f, a)).t, v = member_at(f, p, rig_joint(f, b)).t, w = member_at(f, p, rig_joint(f, c)).t;
    return to_degrees(acosf(withinf(dot(unit(sub(v, u)), unit(sub(w, v))), -1.f, 1.f)));
}
