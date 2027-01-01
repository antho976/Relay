#pragma once
// For the test.c of motion, act and roam alone: bodies of every kind, and recipes for clips made up by chance, sound or spoilt. Each of the three
// asks for its own kinds of act; all go through made_clip as a recipe's do.
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "roam/roam.h"

typedef struct { uint32_t s; bool bad; Mem *m; uint64_t sum; size_t made, refused; } Trial;
// What two compilers draw must not hang on which of a call's words they work out first: chance goes by where it is asked for (`__COUNTER__`) and by a
// number that only `turn` moves, between statements.
static inline uint32_t mixed(uint32_t s, uint32_t salt) { uint32_t x = s * 2654435761u ^ (salt + 1u) * 2246822519u; x ^= x >> 15; x *= 3266489917u; return x ^ x >> 13; }
static inline void turn(Trial *t) { t->s = t->s * 1664525u + 1013904223u; }
static inline Trial within_(const Trial *t, uint32_t salt) { Trial u = *t; u.s = mixed(t->s, salt); return u; }
static inline uint32_t any_at(const Trial *t, uint32_t n, uint32_t salt) { return (mixed(t->s, salt) >> 8) % n; }
#define any(t, n) any_at(t, n, __COUNTER__)
static inline double real_at(const Trial *of, uint32_t salt) { Trial own = within_(of, salt), *t = &own;  return (double)any(t, 1u << 20) / 1048576.; }
#define real(t) real_at(t, __COUNTER__)
static inline double both_at(const Trial *of, uint32_t salt) { Trial own = within_(of, salt), *t = &own;  return real(t) * 2. - 1.; }
#define both(t) both_at(t, __COUNTER__)
// (No length or speed so small or large that a clip would be of a million frames: the calls of a recipe let none through.)
static inline double odd_at(const Trial *of, double x, uint32_t salt) { Trial own = within_(of, salt), *t = &own;  static const double BAD[7] = {0., -1., NAN, -1000., .05, 9., 40.}; return t->bad && any(t, 25) == 0 ? BAD[any(t, 7)] : x; }
#define odd(t, x) odd_at(t, x, __COUNTER__)
static inline void put(Trial *t, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) t->sum = (t->sum ^ b[i]) * 1099511628211u; }
static inline void num(Trial *t, float x) { uint32_t b; if (x != x) x = 0.f; memcpy(&b, &x, 4); put(t, &b, 4); }
static inline void words(Trial *t, const char *s) { put(t, s, strlen(s)); }
static inline void *one_of(Trial *t, size_t n) { size_t cap = 0; void *p = mem_grow(t->m, NULL, &cap, 1, n); return memset(p, 0, n); }
static inline D2 d2_of(double x, double y) { return (D2){{x, y}}; }
static inline Text said(const char *s) { return (Text){s, strlen(s)}; }
static inline RTextOpt maybe_at(const Trial *of, uint32_t one, const char *s, uint32_t salt) { Trial own = within_(of, salt), *t = &own;  return (RTextOpt){any(t, one) == 0, said(s)}; }
#define maybe(t, one, s) maybe_at(t, one, s, __COUNTER__)
static inline RRealOpt sometimes_at(const Trial *of, uint32_t one, double x, uint32_t salt) { Trial own = within_(of, salt), *t = &own;  const bool is = any(t, one) == 0; return (RRealOpt){is, odd(t, x)}; }
#define sometimes(t, one, x) sometimes_at(t, one, x, __COUNTER__)
static inline D3 d3_of_at(const Trial *of, double by, uint32_t salt) { Trial own = within_(of, salt), *t = &own;  return d3(odd(t, both(t) * by), odd(t, both(t) * by), odd(t, both(t) * by)); }
#define d3_of(t, by) d3_of_at(t, by, __COUNTER__)
static inline const char *near_any(void *of, const char *name, const char *const *names, size_t n) { (void)of; (void)name; return n ? names[0] : NULL; }
static inline bool stands(void *of, Mem *m, const Figure *f, const char *s, Pose *out, const char **why) {
    (void)of;
    Clip c = {.fps = 30.f, .frames = member_still(m, f, 1)};
    const RPlay p = {.what = PLAY_WHAT_STANCE, .kind = said(s), .seconds = {true, .1}, .power = 1., .seed = 1, .count = 1};
    const PlayHelp h = {{NULL, near_any}, 1, NULL, NULL};
    if (!show_play(m, f, &c, &p, 1, true, false, (Pose){0}, &h, why)) return false;
    *out = c.frames.p[0];
    return true;
}
static inline void lap_thighs(void *of, Mem *m, const Figure *f, Pose r, Poses p, const size_t (*a)[3], size_t n, const Floats *w, bool fell, float fps) { (void)of; (void)m; (void)f; (void)r; (void)p; (void)a; (void)n; (void)w; (void)fell; (void)fps; }
static inline void lap_flat(void *of, Mem *m, const Figure *f, Pose r, Poses p, const size_t (*a)[3], size_t n, const Floats *w) { (void)of; (void)m; (void)f; (void)r; (void)p; (void)a; (void)n; (void)w; }
static inline void lap_calm(void *of, Mem *m, Poses p, const size_t (*a)[3], size_t n, const Floats *h, float most) { (void)of; (void)m; (void)p; (void)a; (void)n; (void)h; (void)most; }

/// A tube of six sides round each bone.
static inline Figure trial_body(Trial *t, int kind) {
    Mem *m = t->m;
    Build b = {1. + .6 * both(t), 1., 1., 1., 1., 1., 1., false, 0};
    b.fingers = kind != 0 && any(t, 4) > 0;
    b.tail = any(t, 4);
    SkelBones bones;
    Figure f = {.name = "body", .lift = .02f};
    const char *why;
    if (!skel_template(m, skel_KINDS[kind], &b, (NearAsk){NULL, near_any}, &bones, &why)) give_up(why);
    if (t->bad && any(t, 5) == 0) bones.n = 1 + any(t, (uint32_t)bones.n);              // half a body
    if (!skel_hang(m, bones, (NearAsk){NULL, near_any}, &f.joints, &why)) { words(t, why); bones.n = 1; bones.p[0] = (SkelBone){"root", NULL, v3(0.f, 0.f, 0.f)}; if (!skel_hang(m, bones, (NearAsk){0}, &f.joints, &why)) give_up(why); }
    if (t->bad && any(t, 6) == 0) f.joints.p[any(t, (uint32_t)f.joints.n)].rest.t.c[any(t, 3)] = any(t, 2) ? NAN : 0.f;
    const Pose g = rig_stands(m, &f);
    V3s at = {0};
    Tris tris = {0};
    if (!t->bad || any(t, 6)) for (size_t j = 1; j < f.joints.n; j++) {
        const size_t up = f.joints.p[j].parent;
        if (up == NO_BONE) continue;
        const V3 a = g.p[up].t, e = g.p[j].t;
        const uint32_t from = (uint32_t)at.n;
        for (uint32_t r = 0; r < 4; r++) for (uint32_t k = 0; k < 6; k++) {
            const float w = (float)r / 3.f, o = (float)k * 1.0472f;
            PUSH(m, at, add(lerp(a, e, w), v3(cosf(o) * .03f, sinf(o) * .03f, sinf(o) * .01f)));
            Share h[3] = {{(uint16_t)up, 1.f - w * .5f}, {(uint16_t)j, w * .5f}, {0}};
            PUSH(m, f.skin, rig_hang((Shares){h, 2, 3}));
            if (r) for (int q = 0; q < 2; q++) { const uint32_t i = from + r * 6 + k, n = from + r * 6 + (k + 1) % 6; PUSH(m, tris, q ? (Tri){{i - 6, n, i}} : (Tri){{i - 6, n - 6, n}}); }
        }
    }
    f.mesh = mesh_of_tris(m, at, tris);
    if (at.n) for (int k = 0; k < 2; k++) { Morph o = {.name = k ? "blink_l" : "smile"}; PUSH(m, o.moves, (Move){(uint32_t)k, v3(.01f, 0.f, 0.f)}); PUSH(m, f.morphs, o); }
    PUSH(m, f.mats, "skin");
    return f;
}
static inline Mesh trial_box(Mem *m, V3 at, V3 half) {
    static const uint32_t F[12][3] = {{0, 2, 3}, {0, 3, 1}, {4, 5, 7}, {4, 7, 6}, {0, 1, 5}, {0, 5, 4}, {2, 6, 7}, {2, 7, 3}, {0, 4, 6}, {0, 6, 2}, {1, 3, 7}, {1, 7, 5}};
    V3s p = {0};
    Tris t = {0};
    for (uint32_t k = 0; k < 8; k++) PUSH(m, p, v3(at.c[0] + (k & 1 ? half.c[0] : -half.c[0]), at.c[1] + (k & 2 ? half.c[1] : -half.c[1]), at.c[2] + (k & 4 ? half.c[2] : -half.c[2])));
    for (int k = 0; k < 12; k++) PUSH(m, t, (Tri){{F[k][0], F[k][1], F[k][2]}});
    return mesh_of_tris(m, p, t);
}
static inline Stage trial_stage(Trial *t) {
    Stage s = {0};
    if (any(t, 3) == 0) return s;
    Mesh table = trial_box(t->m, v3(0.f, -.62f, .78f), v3(.5f, .25f, .02f)), cup = trial_box(t->m, v3(-.14f, -.55f, .85f), v3(.03f, .03f, .05f)), none = {0};
    stage_put(t->m, &s, "table", &table, false);
    stage_put(t->m, &s, "cup", &cup, false);
    if (t->bad && any(t, 4) == 0) stage_put(t->m, &s, "nothing", &none, false);
    s.floored = any(t, 3) == 0;
    s.floor = (float)odd(t, .1);
    return s;
}

static inline const char *bone_of_at(const Trial *of, const Figure *f, uint32_t salt) { Trial own = within_(of, salt), *t = &own; 
    static const char *const ENDS[7] = {"hand_l", "hand_r", "foot_l", "foot_r", "head", "pelvis", "nobody"};
    return any(t, 4) ? ENDS[any(t, any(t, 20) ? 6 : 7)] : f->joints.p[any(t, (uint32_t)f->joints.n)].name;
}
#define bone_of(t, f) bone_of_at(t, f, __COUNTER__)
static inline RSpot spot_of_at(const Trial *of, const Figure *f, uint32_t salt) { Trial own = within_(of, salt), *t = &own; 
    if (any(t, 3) == 0) return (RSpot){.is = SPOT_ON, .on = said(bone_of(t, f))};
    const D3 p = d3_of(t, .5);
    return (RSpot){.is = SPOT_AT, .at = d3(p.c[0], p.c[1] - .3, p.c[2] + 1.)};
}
#define spot_of(t, f) spot_of_at(t, f, __COUNTER__)
static inline RRealSpots spots_of_at(const Trial *of, const Figure *f, double long_, uint32_t salt) { Trial own = within_(of, salt), *t = &own; 
    RRealSpots all = {0};
    for (uint32_t i = 0, n = 1 + any(t, 3); i < n; i++) { turn(t); const double at = odd(t, real(t) * long_); PUSH(t->m, all, ((RRealSpot){at, spot_of(t, f)})); }
    return all;
}
#define spots_of(t, f, long_) spots_of_at(t, f, long_, __COUNTER__)
static inline const char *clip_before_at(const Trial *of, Clips done, uint32_t salt) { Trial own = within_(of, salt), *t = &own;  return any(t, 12) == 0 ? "nxt" : done.n ? done.p[any(t, (uint32_t)done.n)].name : "Idle"; }
#define clip_before(t, done) clip_before_at(t, done, __COUNTER__)
static inline RWalk *walk_of(Trial *t, Clips done) {
    RWalk *w = one_of(t, sizeof(RWalk));
    *w = (RWalk){.speed = odd(t, .4 + 4. * real(t)), .cycles = 1 + any(t, 3), .narrow = 1., .crouch = odd(t, .015), .travel = any(t, 2), .stand = sometimes(t, 6, .6), .lift = sometimes(t, 6, .1), .twist = sometimes(t, 6, 8.),
        .way = any(t, 3) ? 0. : odd(t, both(t) * 180.), .style = maybe(t, 3, manner_STYLES[any(t, 19)]), .stance = maybe(t, 3, stance_ALL[any(t, 13)]), .load = sometimes(t, 6, 20.)};
    if (any(t, 4) == 0) w->turn = odd(t, both(t) * 120.);
    w->gait = maybe(t, 5, four_WORDS[any(t, FOUR_GAITS)]);
    if (any(t, 5) == 0) for (int i = 0; i < 3; i++) { turn(t); PUSH(t->m, w->path, d2_of(odd(t, both(t)), odd(t, -1. - 1.5 * i))); }
    if (any(t, 4) == 0) w->start = (RTextOpt){true, said(any(t, 2) ? "" : clip_before(t, done))};
    if (any(t, 4) == 0) w->stop = (RTextOpt){true, said("")};
    if (any(t, 4) == 0) w->slope = d2_of(odd(t, both(t) * 15.), odd(t, both(t) * 10.));
    if (any(t, 8) == 0) w->over.is = true;
    return w;
}
static inline RPlay *play_of(Trial *t, const Figure *f, Clips done, bool beast) {
    RPlay *p = one_of(t, sizeof(RPlay));
    *p = (RPlay){.what = (RPlayWhat)any(t, 10), .hold = any(t, 3) ? 0. : odd(t, .3), .power = odd(t, .3 + 1.7 * real(t)), .seconds = sometimes(t, 4, .3 + 2. * real(t)), .far = sometimes(t, 4, 1.5 * real(t)), .high = sometimes(t, 4, .6 * real(t)),
        .way = sometimes(t, 4, both(t) * 180.), .stance = maybe(t, 4, stance_ALL[any(t, 13)]), .style = maybe(t, 4, manner_STYLES[any(t, 19)]), .seed = any(t, 9), .count = 1 + any(t, 3), .side = {any(t, 4) == 0, any(t, 2)}};
    const char *k = "";
    switch (p->what) {
        case PLAY_WHAT_STANCE: k = stance_ALL[any(t, 13)]; break;
        case PLAY_WHAT_STRIKE: k = beast ? creature_STRIKES[any(t, 5)] : show_STRIKES[any(t, 13)]; break;
        case PLAY_WHAT_BLOCK: k = show_BLOCKS[any(t, 6)]; break;
        case PLAY_WHAT_DODGE: k = show_DODGES[any(t, 5)]; break;
        case PLAY_WHAT_JUMP: k = (const char *const[]){"", "start", "loop", "land"}[any(t, 4)]; break;
        case PLAY_WHAT_HIT: k = (const char *const[]){"front", "back", "left", "right", "head"}[any(t, 5)]; break;
        case PLAY_WHAT_FALL: k = show_FALLS[any(t, 4)]; break;
        case PLAY_WHAT_GESTURE: k = beast ? creature_GESTURES[any(t, 10)] : show_GESTURES[any(t, 28)]; break;
        case PLAY_WHAT_IDLE: case PLAY_WHAT_LOOK: case PLAY_WHAT_FACE: break;
    }
    p->kind = said(t->bad && any(t, 20) == 0 ? "sideways" : k);
    if (any(t, 3) == 0) { p->at = one_of(t, sizeof(RSpot)); *p->at = spot_of(t, f); }
    if (any(t, 4) == 0) p->start = said(clip_before(t, done));
    return p;
}
static inline RGrab *grab_of(Trial *t, double long_) {
    RGrab *g = one_of(t, sizeof(RGrab));
    const double start = odd(t, real(t) * long_ * .6);
    *g = (RGrab){.hand = said(any(t, 2) ? "hand_l" : "hand_r"), .what = said(any(t, 3) ? "cup" : "table"), .pose = maybe(t, 5, any(t, 2) ? "fist" : "point"), .at = {any(t, 5) == 0, d3_of(t, .1)}, .axis = {any(t, 5) == 0, d3_of(t, 1.)},
        .kind = {any(t, 4) == 0, (RGripKind)any(t, 7)}, .roll = odd(t, 0.), .flip = any(t, 4) == 0, .start = start, .end = sometimes(t, 2, start + .4), .reach = sometimes(t, 4, .3), .leave = sometimes(t, 4, .3), .carry = any(t, 3) == 0, .much = odd(t, 1.)};
    if (any(t, 2)) for (uint32_t i = 0, n = 1 + any(t, 2); i < n; i++) { turn(t); const D3 p = d3_of(t, .3); PUSH(t->m, g->to, ((RRealD3D3Opt){start + .3 * (i + 1), d3(p.c[0], p.c[1] - .4, p.c[2] + 1.), {any(t, 2), d3_of(t, 60.)}})); }
    return g;
}
static inline RGo go_of(Trial *t, Clips done) {
    return (RGo){.to = (RGoTo)any(t, 8), .seconds = sometimes(t, 3, .5 + real(t)), .hold = odd(t, .2), .knee = any(t, 2), .hands = any(t, 2), .on = sometimes(t, 3, .45), .speed = odd(t, .5), .cycles = 1 + any(t, 2), .start = said(any(t, 5) ? "" : clip_before(t, done))};
}
static inline RRoam *roam_of(Trial *t, Clips done, bool beast) {
    RRoam *g = one_of(t, sizeof(RRoam));
    *g = (RRoam){.how = beast && any(t, 5) ? ROAM_HOW_FLY : (RRoamHow)any(t, 12), .seconds = sometimes(t, 5, .8 + real(t)), .count = 1 + any(t, 5), .high = sometimes(t, 3, .3 + 2. * real(t)), .deep = sometimes(t, 4, .3), .wide = sometimes(t, 4, 1.), .speed = sometimes(t, 4, 1. + real(t)),
        .hand = {any(t, 4) == 0, any(t, 2)}, .by = 1 + any(t, 2), .travel = any(t, 2), .power = odd(t, 1.), .bank = sometimes(t, 5, both(t) * 30.)};
    const char *part = "", *way = "";
    if (g->how == ROAM_HOW_SWIM) part = (const char *const[]){"crawl", "breast", "back", "tread", "dive", "wade"}[any(t, 6)];
    else if (g->how == ROAM_HOW_FLY) part = (const char *const[]){"", "hover", "glide", "take_off", "land", "fall", "parachute", "dive"}[any(t, 8)];
    if (any(t, 2)) way = (const char *const[]){"up", "down", "left", "right", "ahead", "back"}[any(t, 6)];
    g->part = said(part);
    g->way = said(way);
    if (any(t, 5) == 0) g->start = said(clip_before(t, done));
    if (any(t, 5) == 0) g->stop = said(clip_before(t, done));
    return g;
}
/// Something done to a clip that is there.
static inline RAct step_of(Trial *t, const Figure *f, Clips done, double long_) {
    const double start = any(t, 2) ? 0. : odd(t, real(t) * long_ * .6), fade = odd(t, any(t, 3) * .1);
    const RRealOpt end = sometimes(t, 2, start + real(t) * (long_ - start));
    RTexts bones = {0};
    for (uint32_t i = 0, n = any(t, 3); i < n; i++) { turn(t); PUSH(t->m, bones, said(bone_of(t, f))); }
    switch (any(t, 17)) {
        case 0: { RKeyAts k = {0}; for (uint32_t i = 0, n = 1 + any(t, 4); i < n; i++) { turn(t); const double at = odd(t, real(t) * long_); PUSH(t->m, k, ((RKeyAt){at, {any(t, 4) > 0, d3_of(t, 90.)}, {any(t, 3) == 0, d3_of(t, .1)}, (REase)any(t, 6)})); } return (RAct){.is = ACT_KEY, .key = {said(bone_of(t, f)), k, any(t, 2)}}; }
        case 1: { RRealReals k = {0}; for (int i = 0; i < 3; i++) { turn(t); const double at = odd(t, real(t) * long_); PUSH(t->m, k, ((RRealReal){at, odd(t, real(t))})); } return (RAct){.is = ACT_FACE, .face = {said(any(t, 9) ? "smile" : "smle"), k}}; }
        case 2: case 3: return (RAct){.is = ACT_REACH, .reach = {.bone = said(bone_of(t, f)), .to = spots_of(t, f, long_), .start = start, .end = end, .fade = fade, .rot = {any(t, 4) == 0, d3_of(t, 90.)}, .chain = any(t, 5) ? 0 : any(t, 6), .body = any(t, 3) == 0}};
        case 4: return (RAct){.is = ACT_AIM, .aim = {said("head"), spots_of(t, f, long_), start, end, fade, odd(t, 70.)}};
        case 5: return (RAct){.is = ACT_PLANT, .plant = {.bones = bones, .start = start, .end = end, .fade = fade}};
        case 6: { RTexts parts = {0}; static const char *const P[4] = {"hands", "feet", "seat", "knees"}; if (any(t, 2)) PUSH(t->m, parts, said(P[any(t, 4)])); return (RAct){.is = ACT_TOUCH, .touch = {parts, start, end, sometimes(t, 2, .1)}}; }
        case 7: return (RAct){.is = ACT_LAYER, .layer = {said(clip_before(t, done)), bones, odd(t, 1.), start, fade, any(t, 2), false}};
        case 8: return (RAct){.is = ACT_SPRING, .spring = {said(bone_of(t, f)), odd(t, 200.), odd(t, 10.), odd(t, 1.)}};
        case 9: return (RAct){.is = ACT_LOOP, .loop = {odd(t, .2)}};
        case 10: return (RAct){.is = ACT_SPEED, .speed = {.by = t->bad && any(t, 6) == 0 ? .2 : .6 + real(t)}};         // a recipe lets no other through
        case 11: return (RAct){.is = ACT_TRIM, .trim = {.start = start * .5, .end = any(t, 8) ? start * .5 + (long_ - start * .5) * (.4 + .6 * real(t)) : long_ * 2.}};
        case 12: return (RAct){.is = any(t, 2) ? ACT_REVERSE : ACT_MIRROR};
        case 13: return any(t, 2) ? (RAct){.is = ACT_ROOT_MOTION, .root_motion = {any(t, 2)}} : (RAct){.is = ACT_IN_PLACE, .in_place = {any(t, 2)}};
        case 14: return (RAct){.is = ACT_CLEAN, .clean = {any(t, 2), odd(t, 1.), any(t, 2), any(t, 2), {any(t, 5) == 0, d2_of(.3, 1.)}, sometimes(t, 3, .001)}};
        default: {
            RPolish *p = one_of(t, sizeof(RPolish));
            RTexts names = {0};
            for (int i = 0; i < 2; i++) { turn(t); PUSH(t->m, names, said(clip_before(t, done))); }
            *p = (RPolish){.how = (RPolishHow)any(t, 11), .bones = bones, .much = odd(t, real(t)), .start = start, .end = end, .fade = fade, .names = names};
            if (p->how == POLISH_HOW_BLEND) p->how = POLISH_HOW_THEN;
            return (RAct){.is = ACT_POLISH, .polish = p};
        }
    }
}
/// `makes` puts what makes a clip in its recipe; steps on it follow. All of them made and summed, `n` clips on each of the bodies.
typedef void (*MakesAsk)(Trial *t, const Figure *f, Clips done, bool beast, RClipRecipe *r, double long_);
static inline void act_on(Trial *t, RClipRecipe *r, RAct a) { PUSH(t->m, r->acts, ((RActNoSpan){.a = a})); turn(t); }
/// What a clip is, as one number: one that is made of another leaves that as it was.
static inline uint64_t clip_sum(const Clip *c) {
    Trial t = {.sum = 14695981039346656037u};
    for (size_t k = 0; k < c->frames.n; k++) for (size_t j = 0; j < c->frames.p[k].n; j++) { const Trs *p = &c->frames.p[k].p[j]; for (int q = 0; q < 3; q++) num(&t, p->t.c[q]); for (int q = 0; q < 4; q++) num(&t, p->r.c[q]); }
    for (size_t k = 0; k < c->morphs.n; k++) for (size_t j = 0; j < c->morphs.p[k].n; j++) num(&t, c->morphs.p[k].p[j]);
    return t.sum;
}
static inline void trial_clips(Trial *t, MakesAsk makes, int kind, size_t n, unsigned threads) {
    Mem own;
    mem_open(&own);
    t->m = &own;
    const Figure f = trial_body(t, kind);
    const bool beast = creature_acts(&own, &f);
    const StandAsk stand = {NULL, stands};
    const NearAsk near = {NULL, near_any};
    const MadeHelp help = {.act = {.near = near, .threads = threads, .stand = stand}, .roam = {near, stand, {NULL, lap_thighs, lap_flat, lap_calm}, threads}};
    Clips done = {0};
    LIST(uint64_t, Sums);
    Sums sums = {0};
    for (size_t i = 0; i <= n; i++) {
        turn(t);
        const double long_ = .4 + 1.2 * real(t);
        RClipRecipe r = {.name = said(rig_words(&own, "c%zu", i)), .fps = (const double[]){30., 24., 60.}[any(t, 3)], .looped = any(t, 3) == 0};
        const Stage stage = trial_stage(t);
        if (i == n) {
            // The last holds another beyond its end, and a bone of it swings: each of the frames held has to be its own.
            if (!done.n) break;
            const Clip *of = &done.p[done.n - 1];
            r.seconds = (RRealOpt){true, (double)clip_length(of) * 2. + .5};
            r.looped = false;
            act_on(t, &r, (RAct){.is = ACT_USE, .use = {.clip = {true, said(of->name)}}});
            act_on(t, &r, (RAct){.is = ACT_SPRING, .spring = {said(f.joints.p[f.joints.n / 2].name), 200., 3., 0.}});
        } else {
            makes(t, &f, done, beast, &r, long_);
            for (uint32_t k = 0, e = any(t, 3); k < e; k++) act_on(t, &r, step_of(t, &f, done, long_));
        }
        Clip c = {0};
        size_t at = 0;
        const char *why = "";
        if (getenv("TRIAL")) {                                              // which one it was
            fprintf(stderr, "body %d, clip %zu, sum so far %016llx, %ld ms:", kind, i, (unsigned long long)t->sum, (long)(clock() / (CLOCKS_PER_SEC / 1000)));
            for (size_t k = 0; k < r.acts.n; k++) { const RAct *a = &r.acts.p[k].a; fprintf(stderr, " %d", (int)a->is); if (a->is == ACT_WALK) { const Text w = recipe_debug(&own, recipe_way_RWalk(), a->walk); fprintf(stderr, " %.*s", (int)w.n, w.p); }
                if (a->is == ACT_ROAM) fprintf(stderr, "(%s %.*s %.*s)", roam_word(a->roam), (int)a->roam->part.n, a->roam->part.p, (int)a->roam->way.n, a->roam->way.p); }
            fprintf(stderr, "\n");
        }
        const bool went = made_clip(&own, &f, &r, &stage, done, &help, &c, &at, &why);
        for (size_t k = 0; k < done.n; k++) if (clip_sum(&done.p[k]) != sums.p[k]) { printf("body %d, clip %zu: %s is no more what it was\n", kind, i, done.p[k].name); exit(1); }
        if (!went) { words(t, why); t->refused++; continue; }
        t->made++;
        for (size_t k = 0; k < c.frames.n; k++) for (size_t j = 0; j < c.frames.p[k].n; j++) { const Trs *p = &c.frames.p[k].p[j]; for (int q = 0; q < 3; q++) num(t, p->t.c[q]); for (int q = 0; q < 4; q++) num(t, p->r.c[q]); }
        for (size_t k = 0; k < c.notes.n; k++) words(t, c.notes.p[k]);
        for (size_t k = 0; k < c.events.n; k++) { words(t, c.events.p[k].name); num(t, c.events.p[k].t); }
        PUSH(&own, done, c);
        PUSH(&own, sums, clip_sum(&c));
    }
    mem_close(&own);
    t->m = NULL;
}
static inline int trial_main(int argc, char **argv, MakesAsk makes, size_t clips) {
    if (argc < 3) { fprintf(stderr, "test all <threads> [from to] | bad <bodies> [from]\n"); return 2; }
    const bool bad = !strcmp(argv[1], "bad");
    const long given = atol(argv[2]);
    Trial t = {.s = 7, .bad = bad, .sum = 14695981039346656037u};
    // Each body has numbers of its own, so those from one to another can be a run by themselves.
    const int from = argc > 3 ? atoi(argv[3]) : 0, to = bad ? (int)given : argc > 4 ? atoi(argv[4]) : 4;
    for (int i = from; i < to; i++) { t.s = 7u + 101u * (uint32_t)i; trial_clips(&t, makes, i % 4, clips, bad ? 1 + (unsigned)i % 2 : (unsigned)given); }
    printf("%zu clips made, %zu refused, %016llx\n", t.made, t.refused, (unsigned long long)t.sum);
    return t.made && t.refused ? 0 : 1;
}
