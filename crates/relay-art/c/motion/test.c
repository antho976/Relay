// Walks, turns and what is done to a clip that is there, by themselves for the checkers (roam/trial.h makes them up):
//   test all <threads>   on four bodies            test bad <n>   on n spoilt ones: halves of bodies, numbers that are none, clips and bones that are not there
//   test hill                                    a bear up a hill and down one        test within   whether a point is in a skin, both ways
//   test cloak                                   a hand does not keep off a cloak, which goes aside for it
//   test gaits                                   each kind that has a way of its own, slow and fast, and each way by its name on a horse
//   test seam                                    one round of a walk that nobody said goes round stands through its seam: held, it ends as it began
// run: hill
// run: seam
// run: cloak
// run: within
// run: gaits
// run: all 1
// run: bad 16
// threads: all 8
#include "act/floor.h"
#include "dress/swing.h"

static void makes(Trial *t, const Figure *f, Clips done, bool beast, RClipRecipe *r, double long_) {
    (void)beast; (void)f;
    switch (any(t, 5)) {
        case 0: r->seconds = (RRealOpt){true, long_}; break;
        case 1: act_on(t, r, (RAct){.is = ACT_TURN, .turn = {odd(t, both(t) * 170.), said(any(t, 2) ? "" : clip_before(t, done))}}); break;
        default: act_on(t, r, (RAct){.is = ACT_WALK, .walk = walk_of(t, done)});
    }
}
static int seam(void) {
    Mem m;
    mem_open(&m);
    const Figure f = floor_person(&m, "human");
    size_t cap = 0;
    RWalk *w = mem_grow(&m, NULL, &cap, 1, sizeof *w);
    *w = (RWalk){.speed = 1.4, .cycles = 1, .narrow = 1.};
    const Clip c = floor_clip(&m, &f, "Walk", (RAct){.is = ACT_WALK, .walk = w}, NULL, (Clips){0}, true);
    V3 way;
    const Stands stands = motion_stands(&m, &f, &c, true, NULL, &way);
    Clip once = member_clip(&m, &c);
    once.looped = false;
    if (!motion_comes_round(&f, &once)) { puts("a walk of one round does not come round"); return 1; }
    sole_hold(&m, &f, &once, stands, way);
    if (once.looped || !motion_comes_round(&f, &once)) { puts("held on the floor, one round of a walk ends otherwise than it began"); return 1; }
    // An arm moved off a flask at its end is no matter; a leg is.
    const size_t limb[2] = {rig_joint(&f, "upperarm_l"), rig_joint(&f, "calf_l")};
    for (int k = 0; k < 2; k++) {
        Clip part = member_clip(&m, &c);
        Trs *of = &AT(part.frames.p[part.frames.n - 1], limb[k]);
        of->r = quat_norm(quat_mul(of->r, quat_axis(v3(1.f, 0.f, 0.f), .3f)));
        if (motion_comes_round(&f, &part) != !k) { printf("%s that ends elsewhere %s\n", k ? "a leg" : "an arm", k ? "comes round" : "keeps a walk from coming round"); return 1; }
    }
    // One that begins in the midst of the walk says what came before it, and that leads into its first frame.
    *w = (RWalk){.speed = 1.4, .cycles = 1, .narrow = 1., .travel = true, .stop = {.is = true}};
    const Clip ends = floor_clip(&m, &f, "Walk_Stop", (RAct){.is = ACT_WALK, .walk = w}, NULL, (Clips){0}, false);
    if (ends.before.n != f.joints.n) { puts("a walk that stops does not say what came before it"); return 1; }
    const size_t calf = rig_joint(&f, "calf_l");
    const float turn = quat_degrees(quat_mul(quat_inv(AT(ends.before, calf).r), AT(ends.frames.p[0], calf).r));
    if (!(turn < 25.f)) { printf("its calf turns %.1f degrees into its first frame\n", (double)turn); return 1; }
    mem_close(&m);
    puts("it ends as it began");
    return 0;
}
/// Up a hill no paw goes through it on its way: the ground is the hill, not the level.
static int hill(void) {
    Mem m;
    mem_open(&m);
    const Figure f = floor_beast(&m, "bear");
    for (int k = 0; k < 2; k++) {
        size_t cap = 0;
        RWalk *w = mem_grow(&m, NULL, &cap, 1, sizeof *w);
        *w = (RWalk){.speed = 1.4, .cycles = 1, .narrow = 1., .slope = d2_of(k ? -12. : 12., 0.)};
        const Clip c = floor_clip(&m, &f, "Hill", (RAct){.is = ACT_WALK, .walk = w}, NULL, (Clips){0}, true);
        floor_most(k ? "down a hill, in the ground" : "up a hill, in the ground", floor_in(&f, &c, k ? -12.f : 12.f), 0.01f);
    }
    mem_close(&m);
    puts("looked at");
    return floor_bad != 0;
}
/// A hand goes out of what hangs at its side, and not for a cloak that gives way: an arm stood off to the side for where that had lain.
static int cloak(void) {
    Mem own, *m = &own;
    mem_open(m);
    float went[2] = {0};
    for (int gives = 0; gives < 2; gives++) {
        Figure f = floor_person(m, "human");
        const size_t hand = rig_joint(&f, "hand_l"), hips = rig_joint(&f, "pelvis");
        // Its arm goes down to where that hangs, as it does at rest nowhere.
        Pose low = rig_rest(m, &f), now = {0};
        const size_t arm = rig_joint(&f, "upperarm_l");
        V3 at = v3(0.f, 0.f, 9.f);
        for (int way = 0; way < 6; way++) {
            Pose p = rig_rest(m, &f), g = {0};
            V3 axis = v3(0.f, 0.f, 0.f);
            axis.c[way / 2] = 1.f;
            p.p[arm].r = quat_norm(quat_mul(p.p[arm].r, quat_axis(axis, way % 2 ? -0.5f : 0.5f)));
            rig_globals(m, &f.joints, p, &g);
            if (AT(g, hand).t.c[2] < at.c[2]) { at = AT(g, hand).t; low = p; }
        }
        V3s p = {0}; Tris t = {0}; Ids swing = {0};
        const size_t skin = faces_of(&f.mesh);
        // The hand is by the outer side of a fold of it that is shut all round.
        static const uint32_t BOX[12][3] = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4}, {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};
        for (int i = 0; i < 8; i++) PUSH(m, p, add(at, v3(i & 1 ? 0.07f : -0.15f, i & 2 ? 0.2f : -0.2f, i & 4 ? 0.2f : -0.3f)));
        for (int i = 0; i < 12; i++) PUSH(m, t, ((Tri){{BOX[i][0], BOX[i][1], BOX[i][2]}}));
        const Mesh sheet = mesh_of_tris(m, p, t);
        mesh_add(m, &f.mesh, &sheet);
        for (size_t i = 0; i < p.n; i++) PUSH(m, f.skin, rig_whole(hips));
        for (size_t i = 0; i < faces_of(&f.mesh); i++) PUSH(m, swing, i >= skin);
        Data d = {.kind = OF_U32, .u32 = swing};
        if (!mesh_set(m, &f.mesh, "swing", BY_FACE, &d)) give_up("no such layer");
        PUSH(m, f.sways, ((struct Sway){.name = "cloak", .gives = gives}));
        Poses frames = {0};
        for (int i = 0; i < 16; i++) { Pose p = {0}; for (size_t j = 0; j < low.n; j++) PUSH(m, p, low.p[j]); PUSH(m, frames, p); }
        clear_hands(m, &f, frames, 15.f, true, (bool[2]){false, false}, false, (MuchAsk){0}, 2);
        rig_globals(m, &f.joints, AT(frames, 8), &now);
        went[gives] = len(sub(AT(now, hand).t, at));
    }
    mem_close(m);
    printf("a hand goes %.3f m out of what hangs there, %.3f for a cloak\n", (double)went[0], (double)went[1]);
    return !(went[0] > 0.01f && went[1] < 0.001f);
}
/// The quick way to ask whether a point is in a skin says what the winding number says: of balls that are whole, open, inside out or in one another,
/// at places all about, on their very points and where there is none; and it is the number itself that is asked there where it is near a half.
static int inside_or_not(void) {
    size_t in = 0, near = 0;
    for (uint32_t i = 0; i < 60; i++) {
        Mem own, *m = &own;
        mem_open(m);
        Tri3s all = {0};
        for (uint32_t ball = 0; ball <= i % 3; ball++) {
            const uint32_t round_ = 5 + (i * 7 + ball * 3) % 40, high = 4 + (i * 5 + ball) % 21;
#define ON(a, b) v3((1.f - (float)ball * 0.3f) * sinf((float)(b) / (float)high * PIf) * cosf((float)(a) / (float)round_ * 2.f * PIf), (1.f - (float)ball * 0.3f) * sinf((float)(b) / (float)high * PIf) * sinf((float)(a) / (float)round_ * 2.f * PIf), cosf((float)(b) / (float)high * PIf))
            for (uint32_t a = 0; a < round_; a++) for (uint32_t b = 0; b < high; b++) {
                if (i % 4 == 1 && b < high / 2) continue;
                const V3 p = ON(a, b), q = ON(a, b + 1), r = ON(a + 1, b), s = ON(a + 1, b + 1);
                PUSH(m, all, i % 5 == 4 ? ((Tri3){{p, r, q}}) : ((Tri3){{p, q, r}}));
                PUSH(m, all, i % 5 == 4 ? ((Tri3){{r, s, q}}) : ((Tri3){{r, q, s}}));
            }
        }
        all.n -= i % 7;
        for (uint32_t k = 0; k < 400; k++) {
            V3 p = v3((float)(k * 37 % 101) / 50.f - 1.f, (float)(k * 53 % 103) / 51.f - 1.f, (float)(k * 71 % 107) / 53.f - 1.f);
            // Through the open side of half a ball it goes from in to out by and by.
            if (k % 8 == 0) p = v3(0.f, 0.f, (float)k / 4000.f - 0.05f);
            if (k % 50 == 1) p = all.p[k % all.n].p[k % 3];
            if (k == 399) p.c[1] = NAN;
            const float is = clear_around(all, p);
            in += is > 0.5f;
            near += fabsf(is - 0.5f) < 0.01f;
            if (clear_inside(all, p) != (is > 0.5f)) { printf("ball %u, place %u: %g, and the other way\n", i, k, (double)is); return 1; }
        }
        mem_close(m);
    }
    printf("%zu inside, %zu nearly on the edge of it\n", in, near);
    return in < 1000 || !near;
}
/// Whoever goes its own way on four feet keeps them out of the ground, and those that stand where they are.
static int gaits(void) {
    static const struct { const char *kind; double speed; const char *gait; } ALL[] = {{"cow", 1.2, ""}, {"elephant", 1.5, ""}, {"elephant", 5., ""}, {"camel", 1.4, ""}, {"camel", 4., ""}, {"rabbit", .8, ""}, {"rabbit", 2., ""}, {"frog", .5, ""},
        {"crocodile", .5, ""}, {"turtle", .2, ""}, {"ape", 1.2, ""}, {"ape", 3.5, ""}, {"horse", 1.5, "amble"}, {"horse", 3., "pace"}, {"horse", 3., "trot"}, {"horse", 5., "canter"}, {"horse", 8., "gallop"}};
    Mem m;
    mem_open(&m);
    Figure f = {0};
    for (size_t k = 0; k < sizeof ALL / sizeof *ALL; k++) {
        if (!k || strcmp(ALL[k].kind, ALL[k - 1].kind)) f = floor_beast(&m, ALL[k].kind);
        size_t cap = 0;
        RWalk *w = mem_grow(&m, NULL, &cap, 1, sizeof *w);
        *w = (RWalk){.speed = ALL[k].speed, .cycles = 1, .narrow = 1., .gait = {*ALL[k].gait != 0, said(ALL[k].gait)}};
        const Clip c = floor_clip(&m, &f, "Gait", (RAct){.is = ACT_WALK, .walk = w}, NULL, (Clips){0}, true);
        floor_most(rig_words(&m, "a %s at %g m/s%s%s, in the ground", ALL[k].kind, ALL[k].speed, *ALL[k].gait ? ", " : "", ALL[k].gait), floor_in(&f, &c, 0.f), 0.016f);
    }
    mem_close(&m);
    puts("looked at");
    return floor_bad != 0;
}
int main(int argc, char **argv) { if (argc == 2 && !strcmp(argv[1], "within")) return inside_or_not(); if (argc == 2 && !strcmp(argv[1], "cloak")) return cloak(); if (argc == 2 && !strcmp(argv[1], "seam")) return seam(); return argc == 2 && !strcmp(argv[1], "gaits") ? gaits() : argc == 2 && !strcmp(argv[1], "hill") ? hill() : trial_main(argc, argv, makes, 14); }
