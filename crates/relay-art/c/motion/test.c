// Walks, turns and what is done to a clip that is there, by themselves for the checkers (roam/trial.h makes them up):
//   test all <threads>   on four bodies            test bad <n>   on n spoilt ones: halves of bodies, numbers that are none, clips and bones that are not there
//   test hill                                    a bear up a hill and down one        test within   whether a point is in a skin, both ways
// run: hill
// run: within
// run: all 1
// run: bad 16
// threads: all 8
#include "act/floor.h"

static void makes(Trial *t, const Figure *f, Clips done, bool beast, RClipRecipe *r, double long_) {
    (void)beast; (void)f;
    switch (any(t, 5)) {
        case 0: r->seconds = (RRealOpt){true, long_}; break;
        case 1: act_on(t, r, (RAct){.is = ACT_TURN, .turn = {odd(t, both(t) * 170.), said(any(t, 2) ? "" : clip_before(t, done))}}); break;
        default: act_on(t, r, (RAct){.is = ACT_WALK, .walk = walk_of(t, done)});
    }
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
int main(int argc, char **argv) { if (argc == 2 && !strcmp(argv[1], "within")) return inside_or_not(); return argc == 2 && !strcmp(argv[1], "hill") ? hill() : trial_main(argc, argv, makes, 14); }
