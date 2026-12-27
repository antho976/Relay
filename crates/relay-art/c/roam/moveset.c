#include "roam/roam.h"

typedef struct { const char *name; double way; } Way8;
static const Way8 WAYS[8] = {{"F", 0.}, {"FL", 45.}, {"L", 90.}, {"BL", 135.}, {"B", 180.}, {"BR", -135.}, {"R", -90.}, {"FR", -45.}};
static Text said(const char *s) { return (Text){s, strlen(s)}; }
/// People go slower sideways, and slower still back.
static double pace(double way, bool run) {
    const double a = fabs(way);
    return run ? (a < 60. ? 0.92 : a < 100. ? 0.8 : 0.68) : a < 60. ? 1. : a < 100. ? 0.9 : 0.85;
}
typedef struct { Mem *m; const SetAsk *ask; RClipRecipes *clips; RBlendSamples *at; } Kit;
static const char *called(const Kit *k, const char *what, const char *more) { return rig_words(k->m, "%s%s%s", k->ask->name, what, more); }
static void *own(Mem *m, const void *what, size_t n) { size_t cap = 0; void *p = mem_grow(m, NULL, &cap, 1, n); return memcpy(p, what, n); }
static void adds(const Kit *k, const char *name, bool looped, RAct a, const RAct *then) {
    RClipRecipe r = {.name = said(name), .fps = 30., .looped = looped};
    PUSH(k->m, r.acts, ((RActNoSpan){.a = a}));
    if (then) PUSH(k->m, r.acts, ((RActNoSpan){.a = *then}));
    PUSH(k->m, *k->clips, r);
}
static RAct plays(const Kit *k, RPlayWhat what, RRealOpt seconds, const char *kind) {
    const RPlay p = {.what = what, .kind = said(kind), .seconds = seconds, .power = 1., .stance = k->ask->stance, .style = k->ask->style, .seed = k->ask->seed, .count = 1};
    return (RAct){.is = ACT_PLAY, .play = own(k->m, &p, sizeof p)};
}
/// A walk of `RWalk::at`, held and mannered as asked.
static RWalk goes(const Kit *k, double speed, double way) { return (RWalk){.speed = speed, .cycles = 1, .narrow = 0.75, .way = way, .style = k->ask->style, .stance = k->ask->stance}; }
static RAct walks(const Kit *k, const RWalk *w) { return (RAct){.is = ACT_WALK, .walk = own(k->m, w, sizeof *w)}; }
static double cents(double x) { return round(x * 100.) / 100.; }

void moveset_clips(Mem *m, const SetAsk *ask, RClipRecipes *clips, RBlendSamples *at) {
    const Kit k = {m, ask, clips, at};
    *clips = (RClipRecipes){0};
    *at = (RBlendSamples){0};
    const char *idle = called(&k, "Idle", "");
    const RAct root = {.is = ACT_ROOT_MOTION, .root_motion = {false}}, stands = plays(&k, PLAY_WHAT_IDLE, (RRealOpt){true, 6.}, "");
    adds(&k, idle, true, stands, NULL);
    PUSH(m, *at, ((RBlendSample){said(idle), 0., 0.}));
    for (int run = 0; run < 2; run++) {
        const char *gait = run ? "Run" : "Walk";
        if (run && !ask->run.is) continue;
        const double speed = run ? ask->run.v : ask->walk;
        for (int i = 0; i < 8; i++) {
            if (ask->ways == 4 ? i % 2 : ask->ways == 8 ? 0 : i) continue;
            const double way = WAYS[i].way, fast = speed * (i ? pace(way, run) : 1.);
            const char *clip = i ? called(&k, gait, rig_words(m, "_%s", WAYS[i].name)) : called(&k, gait, "");
            RWalk w = goes(&k, fast, way);
            if (ask->root) w.travel = true;
            adds(&k, clip, true, walks(&k, &w), ask->root ? &root : NULL);
            PUSH(m, *at, ((RBlendSample){said(clip), cents(fast), way == 180. ? 180. : 0. - way}));
            // Straight back is at both ends of the way round.
            if (way == 180.) PUSH(m, *at, ((RBlendSample){said(clip), cents(fast), -180.}));
        }
        for (int stop = 0; stop < 2 && ask->starts; stop++) {
            RWalk w = goes(&k, speed, 0.);
            w.cycles = run ? 2 : 1;
            w.travel = true;
            *(stop ? &w.stop : &w.start) = (RTextOpt){true, said(idle)};
            adds(&k, called(&k, gait, stop ? "_Stop" : "_Start"), false, walks(&k, &w), &root);
        }
    }
    static const struct { const char *name; double by; } TURNS[4] = {{"Turn_L90", 90.}, {"Turn_R90", -90.}, {"Turn_L180", 180.}, {"Turn_R180", -180.}};
    for (int i = 0; i < 4 && ask->turns; i++) adds(&k, called(&k, TURNS[i].name, ""), false, (RAct){.is = ACT_TURN, .turn = {TURNS[i].by, said(idle)}}, &(RAct){.is = ACT_ROOT_MOTION, .root_motion = {true}});
    static const struct { const char *name, *part; bool looped; } JUMPS[3] = {{"Jump_Start", "start", false}, {"Jump_Loop", "loop", true}, {"Jump_Land", "land", false}};
    for (int i = 0; i < 3 && ask->jump; i++) { const RAct a = plays(&k, PLAY_WHAT_JUMP, (RRealOpt){0}, JUMPS[i].part); adds(&k, called(&k, JUMPS[i].name, ""), JUMPS[i].looped, a, NULL); }
}
