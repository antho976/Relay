// Down and up again, stairs, ladders, ledges, water and the air, by themselves for the checkers (trial.h makes them up):
//   test all <threads>   on four bodies            test bad <n>   on n spoilt ones
// run: all 1
// run: bad 16
// threads: all 8
#include "roam/trial.h"

static void makes(Trial *t, const Figure *f, Clips done, bool beast, RClipRecipe *r, double long_) {
    (void)long_;
    if (any(t, 12) == 0) r->seconds = (RRealOpt){true, long_};
    if (any(t, 8) == 0) act_on(t, r, (RAct){.is = ACT_USE, .use = {.clip = maybe(t, 1, clip_before(t, done))}});
    if (any(t, 6) == 0) for (uint32_t i = 0, n = any(t, 4) ? 1 : 2; i < n; i++) act_on(t, r, (RAct){.is = ACT_GO, .go = go_of(t, done)});
    else for (uint32_t i = 0, n = 1 + any(t, 2); i < n; i++) act_on(t, r, (RAct){.is = ACT_ROAM, .roam = roam_of(t, done, beast)});
    if (any(t, 6) == 0) act_on(t, r, (RAct){.is = ACT_PLAY, .play = play_of(t, f, done, beast)});
}
int main(int argc, char **argv) { return trial_main(argc, argv, makes, 12); }
