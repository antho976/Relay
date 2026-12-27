// What a body acts, takes and holds, by itself for the checkers (roam/trial.h makes it up):
//   test all <threads>   on four bodies            test bad <n>   on n spoilt ones
// run: all 1
// run: bad 16
// threads: all 8
#include "roam/trial.h"

static void makes(Trial *t, const Figure *f, Clips done, bool beast, RClipRecipe *r, double long_) {
    if (any(t, 3) == 0) r->seconds = (RRealOpt){true, long_};
    if (any(t, 3) == 0) act_on(t, r, (RAct){.is = ACT_GRAB, .grab = grab_of(t, long_)});
    else for (uint32_t i = 0, n = 1 + any(t, 3); i < n; i++) act_on(t, r, (RAct){.is = ACT_PLAY, .play = play_of(t, f, done, beast)});
    if (any(t, 4) == 0) act_on(t, r, (RAct){.is = ACT_GRAB, .grab = grab_of(t, long_)});
}
int main(int argc, char **argv) { return trial_main(argc, argv, makes, 12); }
