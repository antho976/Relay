// Walks, turns and what is done to a clip that is there, by themselves for the checkers (roam/trial.h makes them up):
//   test all <threads>   on four bodies            test bad <n>   on n spoilt ones: halves of bodies, numbers that are none, clips and bones that are not there
//   test hill                                    a bear up a hill and down one
// run: hill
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
int main(int argc, char **argv) { return argc == 2 && !strcmp(argv[1], "hill") ? hill() : trial_main(argc, argv, makes, 14); }
