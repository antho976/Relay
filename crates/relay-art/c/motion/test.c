// Walks, turns and what is done to a clip that is there, by themselves for the checkers (roam/trial.h makes them up):
//   test all <threads>   on four bodies            test bad <n>   on n spoilt ones: halves of bodies, numbers that are none, clips and bones that are not there
// run: all 1
// run: bad 16
// threads: all 8
#include "roam/trial.h"

static void makes(Trial *t, const Figure *f, Clips done, bool beast, RClipRecipe *r, double long_) {
    (void)beast; (void)f;
    switch (any(t, 5)) {
        case 0: r->seconds = (RRealOpt){true, long_}; break;
        case 1: act_on(t, r, (RAct){.is = ACT_TURN, .turn = {odd(t, both(t) * 170.), said(any(t, 2) ? "" : clip_before(t, done))}}); break;
        default: act_on(t, r, (RAct){.is = ACT_WALK, .walk = walk_of(t, done)});
    }
}
int main(int argc, char **argv) { return trial_main(argc, argv, makes, 14); }
