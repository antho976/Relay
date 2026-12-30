// Bodies and moves nobody would make: bones of any place on any other, skin on any of them, and what is said of their parts; a skeleton comes from a file
// and names of parts from a recipe. Each byte is a small choice, so that what is changed at random is still a body.
#include "fuzz/fuzz.h"
#include "keys/odd.h"

typedef struct { const uint8_t *p, *end; } Bites;
static uint32_t bite(Bites *b) { return b->p < b->end ? *b->p++ : 0u; }
/// A number about as large as `by`; now and then one that is none.
static double much(Bites *b, double by) {
    const uint32_t x = bite(b);
    static const double ODD[6] = {NAN, INFINITY, -1e30, 1e30, 1e-30, 0.};
    return x > 249u ? ODD[x - 250u] : ((double)x - 125.) / 125. * by;
}
static V3 spot(Bites *b, double by) { V3 o; for (int k = 0; k < 3; k++) o.c[k] = (float)much(b, by); return o; }
static const char *const NAMES[] = {"body_01", "body_02", "leg_1_01_l", "leg_1_02_l", "leg_1_01_r", "leg_1_02_r", "leg_2_01", "leg_2_02", "tail", "tail_02", "arm_a_01_l", "arm_a_02_l", "head", "upperarm_l", "hand_l", "ik_x", "clavicle_r", "x", "leg_01", "neck_01"};
static const char *const SAID[] = {"body", "back", "chest", "legs", "legs_l", "tail", "arms", "leg_1_l", "leg_2", "head", "root", "", "s", "_l", "wing"};
static const char *const HOW[] = {"turn", "lean", "curl", "twist", "move", "fold", "rest"}, *const WAY[] = {"ahead", "back", "left", "right", "up", "down", "in", "out"};
static const char *const GAIT[] = {"walk", "trot", "pace", "crawl", "hop", "leap", "amble", "gallop"};
#define ONE(b, all) (all)[bite(b) % (sizeof(all) / sizeof *(all))]

static Figure body_of(Mem *m, Bites *b) {
    Figure f = {.name = "body"};
    Joint root = {.name = "root", .parent = NO_BONE, .rest = TRS_HERE};
    PUSH(m, f.joints, root);
    V3s at = {0}, where = {0};
    Tris tris = {0};
    PUSH(m, where, v3(0.f, 0.f, 0.f));
    const uint32_t n = bite(b) % 40u, skin = bite(b);
    for (uint32_t j = 0; j < n; j++) {
        const uint32_t of = bite(b), up = of > 200u ? 0u : of % (uint32_t)f.joints.n;
        Joint one = {.parent = of & 1u ? f.joints.n - 1 : up, .rest = TRS_HERE};
        one.name = ONE(b, NAMES);
        one.rest.t = spot(b, 1.);
        const V3 from = AT(where, one.parent), to = add(from, one.rest.t);
        PUSH(m, where, to);
        PUSH(m, f.joints, one);
        if ((skin >> (j % 8u)) & 1u) odd_skin(m, &at, &f.skin, &tris, j + 1, from, to, 0.02f);
    }
    f.mesh = mesh_of_tris(m, at, tris);
    PUSH(m, f.mats, "skin");
    return f;
}
static RAct act_of(Mem *m, Bites *b, const Figure *f) {
    Trial t = {.m = m};
    const uint32_t kind = bite(b) % 8u;
    if (kind < 3) {
        RWalk *w = one_of(&t, sizeof *w);
        *w = (RWalk){.narrow = .75};
        w->speed = within(fabs(much(b, 3.)), .01, 40.);
        w->cycles = 1 + bite(b) % 4u;
        w->crouch = much(b, .1);
        const uint32_t has = bite(b);
        w->travel = has & 1u;
        if (has & 2u) w->gait = (RTextOpt){true, said(ONE(b, GAIT))};
        if (has & 4u) { w->start.is = true; w->stop.is = true; }
        if (has & 8u) w->turn = much(b, 180.);
        if (has & 16u) for (uint32_t i = 0; i < 3; i++) { const double x = much(b, 2.), y = much(b, 4.); PUSH(m, w->path, d2_of(x, y)); }
        if (has & 32u) { const double x = much(b, 30.), y = much(b, 30.); w->slope = d2_of(x, y); }
        if (has & 64u) {
            w->stand = (RRealOpt){true, within(fabs(much(b, 1.)), .1, .95)};
            w->lift = (RRealOpt){true, much(b, .3)};
            w->way = much(b, 180.);
        }
        if (has & 128u) for (uint32_t i = 0, e = bite(b) % 4u; i < e; i++) {
            RTextReal l = {0};
            const bool word = bite(b) & 1u;
            l.a = said(word ? ONE(b, SAID) : f->joints.p[bite(b) % f->joints.n].name);
            l.b = much(b, 1.);
            PUSH(m, w->legs, l);
        }
        return (RAct){.is = ACT_WALK, .walk = w};
    }
    if (kind == 3) return (RAct){.is = ACT_PLANT, .plant = {.weight = within(fabs(much(b, 1.)), 0., 1.), .fade = .1}};
    if (kind == 4) return (RAct){.is = ACT_SPRING, .spring = {.stiff = 150., .damp = 8.}};
    if (kind == 5) return (RAct){.is = ACT_MIRROR};
    RPosed *p = one_of(&t, sizeof *p);
    const uint32_t how = bite(b);
    *p = (RPosed){.add = how & 1u, .hold = how & 2u, .arc = how & 4u ? 1. : within(fabs(much(b, 2.)), 0., 2.)};
    for (uint32_t i = 0, e = 1 + bite(b) % 4u; i < e; i++) {
        RPosedAt at = {.t = fabs(much(b, 1.))};
        at.ease = (REase)(bite(b) % 8u);
        for (uint32_t k = 0, all = 1 + bite(b) % 4u; k < all; k++) {
            const uint32_t has = bite(b);
            RPosedPart q = {.free = has & 1u};
            q.part = said(has & 2u ? ONE(b, SAID) : f->joints.p[bite(b) % f->joints.n].name);
            if (has & 4u) { const V3 r = spot(b, 180.); q.rot = (RD3Opt){true, d3(r.c[0], r.c[1], r.c[2])}; }
            if (has & 8u) for (uint32_t s = 0; s < 2; s++) {
                const char *does = ONE(b, HOW);
                RPosedSay y = {.how = said(does)};
                y.way = said(!strcmp(does, "twist") || !strcmp(does, "fold") || !strcmp(does, "rest") ? "" : ONE(b, WAY));
                y.much = much(b, does[0] == 'f' || does[0] == 'm' ? 1. : 200.);
                PUSH(m, q.says, y);
            }
            if (has & 16u) { RSpot *s = one_of(&t, sizeof *s); const V3 r = spot(b, 2.); *s = (RSpot){.is = SPOT_AT, .at = d3(r.c[0], r.c[1], r.c[2])}; q.to = s; }
            PUSH(m, at.parts, q);
        }
        PUSH(m, p->at, at);
    }
    return (RAct){.is = ACT_POSED, .posed = p};
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    Bites b = {p, p + n};
    const Figure f = body_of(&m, &b);
    RAct acts[4];
    const uint32_t many = 1 + bite(&b) % 4u, how = bite(&b);
    for (uint32_t i = 0; i < many; i++) acts[i] = act_of(&m, &b, &f);
    Clip c = {0};
    const char *why = NULL;
    if (odd_clip(&m, &f, "Odd", acts, many, how & 1u ? 1. : 0., how & 2u, (Clips){0}, NULL, &c, &why)) { for (size_t i = 0; i < c.frames.n; i++) LOOK(c.frames.p[i]); }
    else if (!why || !*why) give_up("refused, and nobody knows why");
    mem_close(&m);
    return 0;
}
