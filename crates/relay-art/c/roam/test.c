// Down and up again, stairs, ladders, ledges, water and the air, by themselves for the checkers (trial.h makes them up):
//   test all <threads>   on four bodies            test bad <n>   on n spoilt ones
// run: all 1
// run: bad 8
// threads: all 8
#include <unistd.h>
#include "roam/trial.h"

static void makes(Trial *t, const Figure *f, Clips done, bool beast, RClipRecipe *r, double long_) {
    (void)long_;
    if (any(t, 12) == 0) r->seconds = (RRealOpt){true, long_};
    if (any(t, 8) == 0) act_on(t, r, (RAct){.is = ACT_USE, .use = {.clip = maybe(t, 1, clip_before(t, done))}});
    if (any(t, 8) == 0) act_on(t, r, (RAct){.is = ACT_GO, .go = go_of(t, done)});
    else for (uint32_t i = 0, n = 1 + any(t, 2); i < n; i++) act_on(t, r, (RAct){.is = ACT_ROAM, .roam = roam_of(t, done, beast)});
    if (any(t, 6) == 0) act_on(t, r, (RAct){.is = ACT_PLAY, .play = play_of(t, f, done, beast)});
}
/// Steps of next to nothing: how many are taken at a time was counted without end.
static void tiny(Trial *t, const Figure *f, Clips done, bool beast, RClipRecipe *r, double long_) {
    (void)f; (void)done; (void)beast; (void)long_;
    RRoam *o = one_of(t, sizeof *o);
    *o = (RRoam){.how = ROAM_HOW_STAIRS, .count = 6, .high = {true, 1e-30}, .deep = {true, 1e-30}};
    act_on(t, r, (RAct){.is = ACT_ROAM, .roam = o});
}
int main(int argc, char **argv) {
    Trial t = {.s = 5};
    alarm(60);
    trial_clips(&t, tiny, 0, 2, 1);
    alarm(0);
    if (t.refused != 2) { printf("stairs no foot stands on\n"); return 1; }
    return trial_main(argc, argv, makes, 8);
}
