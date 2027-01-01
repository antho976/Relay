// A small body whose hand holds a stick, in armour, with a clip that lets go of it: all of a figure that says a place of another list, sound. For
// fuzz_held.c, which spoils it on the shelf, and for `torn` of fig/test.c, which does so one number at a time.
#pragma once
#include "act/act.h"
#include "dress/harness.h"
#include "dress/swung.h"
#include "fig/fig.h"
#include "fig/kept.h"
#include "fuzz/fuzz.h"
#ifndef NEW
#define NEW(m, T, ...) ({ size_t cap_ = 0; T *new_ = mem_grow(m, NULL, &cap_, 1, sizeof(T)); *new_ = (T)__VA_ARGS__; new_; })
#endif
static inline void held_box(Mem *m, V3s *at, Tris *t, V3 mid, V3 half) {
    static const uint8_t F[12][3] = {{0, 2, 3}, {0, 3, 1}, {4, 5, 7}, {4, 7, 6}, {0, 1, 5}, {0, 5, 4}, {2, 6, 7}, {2, 7, 3}, {0, 4, 6}, {0, 6, 2}, {1, 3, 7}, {1, 7, 5}};
    const uint32_t from = (uint32_t)at->n;
    for (int k = 0; k < 8; k++) PUSH(m, *at, v3(mid.c[0] + (k & 1 ? half.c[0] : -half.c[0]), mid.c[1] + (k & 2 ? half.c[1] : -half.c[1]), mid.c[2] + (k & 4 ? half.c[2] : -half.c[2])));
    for (int k = 0; k < 12; k++) PUSH(m, *t, (Tri){{from + F[k][0], from + F[k][1], from + F[k][2]}});
}
/// `digits`: how many of them it has.
static inline Figure held_body(Mem *m, size_t digits) {
    Figure f = {.name = "SK_H"};
    V3s at = {0};
    Tris tris = {0};
    PUSH(m, f.joints, ((Joint){.name = "root", .parent = NO_BONE, .rest = TRS_HERE}));
    PUSH(m, f.joints, ((Joint){.name = "lowerarm_l", .parent = 0, .rest = {v3(.2f, 0.f, 1.f), TRS_HERE.r, TRS_HERE.s}}));
    PUSH(m, f.joints, ((Joint){.name = "hand_l", .parent = 1, .rest = {v3(.25f, 0.f, 0.f), TRS_HERE.r, TRS_HERE.s}}));
    for (size_t d = 0; d < digits; d++) for (int k = 0; k < 3; k++) {
        static const char *const NAMES[5][3] = {{"thumb_01_l", "thumb_02_l", "thumb_03_l"}, {"index_01_l", "index_02_l", "index_03_l"}, {"middle_01_l", "middle_02_l", "middle_03_l"}, {"ring_01_l", "ring_02_l", "ring_03_l"}, {"pinky_01_l", "pinky_02_l", "pinky_03_l"}};
        const V3 first = d ? v3(.086f, .04f - .02f * (float)d, 0.f) : v3(.03f, .04f, -.01f);
        PUSH(m, f.joints, ((Joint){.name = NAMES[d][k], .parent = k ? f.joints.n - 1 : 2, .rest = {k ? v3(.03f, 0.f, 0.f) : first, TRS_HERE.r, TRS_HERE.s}}));
    }
    const Pose g = rig_stands(m, &f);
    for (size_t j = 1; j < f.joints.n; j++) {
        held_box(m, &at, &tris, add(g.p[j].t, v3(j < 3 ? .03f : .015f, 0.f, 0.f)), j < 3 ? v3(.04f, .035f, .012f) : v3(.015f, .008f, .008f));
        for (int k = 0; k < 8; k++) { Hang h = {0}; h.c[0] = (Share){(uint16_t)j, 1.f}; PUSH(m, f.skin, h); }
    }
    f.mesh = mesh_of_tris(m, at, tris);
    Data mat = {.kind = OF_U32}, part = {.kind = OF_U32}, uv = {.kind = OF_V2}, way = {.kind = OF_V3};
    for (size_t t = 0; t < tris.n; t++) { PUSH(m, mat.u32, 0); PUSH(m, part.u32, 0); }
    for (size_t c = 0; c < f.mesh.corners.n; c++) { const V3 p = at.p[f.mesh.corners.p[c]]; PUSH(m, uv.v2, (V2){{p.c[0], p.c[1]}}); PUSH(m, way.v3, v3(0.f, 0.f, 1.f)); }
    if (!mesh_set(m, &f.mesh, "mat", BY_FACE, &mat) || !mesh_set(m, &f.mesh, "part", BY_FACE, &part) || !mesh_set(m, &f.mesh, "uv", BY_CORNER, &uv) || !mesh_set(m, &f.mesh, "normal", BY_CORNER, &way)) give_up("no such layer");
    PUSH(m, f.mats, "Skin");
    PUSH(m, f.parts, "skin");
    Morph smile = {.name = "smile"};
    PUSH(m, smile.moves, ((Move){1, v3(.01f, 0.f, 0.f)}));
    PUSH(m, f.morphs, smile);
    return f;
}
static inline Mesh held_stick(Mem *m, const Figure *f) {
    V3s at = {0};
    Tris t = {0};
    held_box(m, &at, &t, add(rig_stands(m, f).p[2].t, v3(.08f, 0.f, -.03f)), v3(.012f, .2f, .012f));
    return mesh_of_tris(m, at, t);
}
static inline Figure held_all(Mem *m, size_t digits) {
    Figure f = held_body(m, digits);
    Hand *hand = NEW(m, Hand, {0});
    const char *why;
    if (!fingers_of(m, &f, "hand_l", (Ids){0}, hand, &why)) give_up(why);
    Hold *hold = NEW(m, Hold, {.hand = hand, .has_on = true, .joint = 0, .name = "stick", .always = true});
    PUSH(m, f.holds, hold);
    Lap lap = {.up = 1, .low = 2, .give = {.1f, .1f}};
    PUSH(m, lap.over, v3(0.f, 0.f, 0.f));
    PUSH(m, lap.pts, v3(0.f, 0.f, 0.f));
    struct SlideMore *more = NEW(m, struct SlideMore, {0});
    Soft soft = {.room = .01f};
    PUSH(m, soft.on, ((Share){1, 1.f}));
    PUSH(m, more->laps, lap);
    PUSH(m, more->soft, soft);
    PUSH(m, f.slides, ((struct Slide){.joint = 2, .of = {1, 0}, .share = .5f, .more = more}));
    struct Hung hung = {.base = 1};
    PUSH(m, hung.leaves, ((Leaf){.joint = 2, .axis = v3(1.f, 0.f, 0.f)}));
    PUSH(m, hung.laps, ((LeafLap){.lap = lap}));
    PUSH(m, f.hung, hung);
    Clip c = {.name = "Idle", .fps = 30.f, .frames = member_still(m, &f, 2)};
    Stage s = {.floored = true};
    const Mesh stick = held_stick(m, &f);
    stage_put(m, &s, "stick", &stick, false);
    PUSH(m, s.loose, 1);
    stage_give(m, &c, &s);
    Floats each = {0}, set = {0};
    for (int i = 0; i < 2; i++) PUSH(m, each, 1.f);
    PUSH(m, set, 0.f);
    for (int i = 0; i < 2; i++) { PUSH(m, c.morphs, set); PUSH(m, c.lap, (V2){{0.f, 0.f}}); }
    PUSH(m, c.free, ((Free){0, each}));
    PUSH(m, c.roam.away, 2);
    Prop p = {.name = "stick", .thing = 0};
    for (int i = 0; i < 2; i++) PUSH(m, p.at, TRS_HERE);
    PUSH(m, p.by, ((PropHold){hold, 0.f, 1.f}));
    PUSH(m, p.led, ((PropLed){{0, 1, 2}, each}));
    PUSH(m, c.props, p);
    PUSH(m, f.clips, c);
    return f;
}
/// What is done with each part of one that came back, as the program does it, without a look at the places first.
static inline void held_hand(Mem *m, const Figure *f, const Hand *h) {
    HandMoves by = fingers_moves(h, &fingers_LEAST);
    const Side s = side_hand(m, h, &by, 0xFFFFu, NULL);
    LOOK(s.rim);
    for (size_t i = 0; i < h->skin.n; i++) { const V3 p = fingers_point(h, i, &by); fuzz_look(&p, sizeof p); }
    for (size_t i = 0; i < h->inside.n; i++) (void)fingers_point(h, h->inside.p[i], &by);
    for (size_t d = 0; d < 5; d++) { V3 a, b; (void)fingers_tip(h, d, &by, &a, &b); for (size_t i = 0; i < h->digits[d].pad.n; i++) (void)fingers_point(h, h->digits[d].pad.p[i], &by); }
    const Flags slots = fingers_slots(m, f, h->joint, h->digits);
    LOOK(slots);
    const Mesh stick = held_stick(m, f);
    GripThing t;
    GripAsk ask = {.has_kind = true, .kind = GRIP_POWER, .seat = true, .now = TRS_HERE};
    if (grip_thing(m, &stick, &t)) (void)grip_close(m, h, &t, &ask);
}
