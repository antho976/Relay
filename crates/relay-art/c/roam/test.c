// Down and up again, stairs, ladders, ledges, water and the air, by themselves for the checkers (trial.h makes them up):
//   test all <threads>   on four bodies            test bad <n>   on n spoilt ones            test ends   clips without an end, and made from others
// run: ends
// run: all 1 0 2
// run: all 1 2 4
// run: bad 6
// run: bad 8 6
// threads: ends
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
/// A walk to where nobody comes to, one that hardly goes, and one that hardly goes along a path: the first and the last asked for all the memory there is, the
/// second was worked on for hours.
static void endless(Trial *t, const Figure *f, Clips done, bool beast, RClipRecipe *r, double long_) {
    (void)f; (void)done; (void)beast; (void)long_;
    static int nth;
    RWalk *w = one_of(t, sizeof *w);
    *w = (RWalk){.speed = (const double[]){1.4, 1e-7, 1e-300}[nth % 3], .cycles = 4, .narrow = 1.};
    if (nth % 3 != 1) PUSH(t->m, w->path, ((D2){{0., nth % 3 ? -2. : -1e18}}));
    if (nth++ % 3 == 2) r->seconds = (RRealOpt){true, 2.};
    act_on(t, r, (RAct){.is = ACT_WALK, .walk = w});
}
/// A bone set down where nobody can be, and nowhere at all: what looks at the skin was at it for minutes a frame.
static void lost(Trial *t, const Figure *f, Clips done, bool beast, RClipRecipe *r, double long_) {
    (void)done; (void)beast; (void)long_;
    static int nth;
    RKeyAts k = {0};
    PUSH(t->m, k, ((RKeyAt){.t = .5, .at = {true, d3(nth++ % 2 ? 1e12 : (double)INFINITY, 0., 0.)}}));
    r->seconds = (RRealOpt){true, 1.};
    act_on(t, r, (RAct){.is = ACT_KEY, .key = {.bone = said(f->joints.p[1].name), .keys = k}});
}
/// One cut from long before it began, and one slowed down again and again: both asked for all the memory there is.
static void drawn_out(Trial *t, const Figure *f, Clips done, bool beast, RClipRecipe *r, double long_) {
    (void)f; (void)done; (void)beast; (void)long_;
    static int nth;
    r->seconds = (RRealOpt){true, 2.};
    if (nth++ % 2) for (int k = 0; k < 4; k++) act_on(t, r, (RAct){.is = ACT_SPEED, .speed = {.by = .02}}); else act_on(t, r, (RAct){.is = ACT_TRIM, .trim = {.start = -2147483648., .end = .1}});
}
/// All there is in a clip's lists.
static uint64_t in_it(const Clip *c) {
    Trial t = {.sum = 1};
    for (size_t k = 0; k < c->frames.n; k++) put(&t, c->frames.p[k].p, c->frames.p[k].n * sizeof(Trs));
    for (size_t k = 0; k < c->morphs.n; k++) put(&t, c->morphs.p[k].p, c->morphs.p[k].n * sizeof(float));
    for (size_t k = 0; k < c->free.n; k++) put(&t, c->free.p[k].by.p, c->free.p[k].by.n * sizeof(float));
    for (size_t k = 0; k < c->props.n; k++) { const Prop *p = &c->props.p[k]; put(&t, p->at.p, p->at.n * sizeof(Trs)); put(&t, &p->led.n, sizeof p->led.n); put(&t, &p->by.n, sizeof p->by.n); }
    for (size_t k = 0; k < c->events.n; k++) { words(&t, c->events.p[k].name); num(&t, c->events.p[k].t); }
    for (size_t k = 0; k < c->tossed.n; k++) put(&t, &c->tossed.p[k], sizeof(V2));
    for (size_t k = 0; k < c->notes.n; k++) words(&t, c->notes.p[k]);
    put(&t, c->before.p, c->before.n * sizeof(Trs));
    return t.sum;
}
static RAct smiles(Mem *m, double from, double to) {
    RRealReals k = {0};
    PUSH(m, k, ((RRealReal){0., from})); PUSH(m, k, ((RRealReal){1., to}));
    return (RAct){.is = ACT_FACE, .face = {said("smile"), k}};
}
/// A clip made from an earlier one leaves that as it was, and no two frames are one list: what is done to one was once done to both.
static void apart(void) {
    Mem own;
    mem_open(&own);
    size_t made = 0, held = 0;
    for (int kind = 0; kind < 4; kind++) {
        Trial t = {.m = &own, .s = 11u + (uint32_t)kind};
        Figure f = trial_body(&t, kind);
        // On four legs with wings; people fall.
        for (int k = 0; kind == 3 && k < 4; k++) {
            Joint j = {.name = (const char *const[]){"wing_01_l", "wing_02_l", "wing_01_r", "wing_02_r"}[k], .parent = k % 2 ? f.joints.n - 1 : 1, .rest = TRS_HERE};
            j.rest.t = v3(k < 2 ? .3f : -.3f, 0.f, .1f);
            PUSH(&own, f.joints, j);
        }
        const StandAsk stand = {NULL, stands};
        const NearAsk near = {NULL, near_any};
        const MadeHelp help = {.act = {.near = near, .threads = 1, .stand = stand}, .roam = {near, stand, {NULL, lap_thighs, lap_flat, lap_calm}, 1}};
        Clips done = {0};
        for (size_t i = 0; i < 40; i++) {
            RClipRecipe r = {.name = said(rig_words(&own, "c%zu", i)), .fps = 30., .looped = i % 3 == 2};
            if (i % 2 == 0) r.seconds = (RRealOpt){true, i % 4 ? 1.3 : 0.4};
            // Of those that hold something rather, when it is to hold one itself.
            size_t of = done.n ? i % done.n : 0;
            for (size_t k = 0; i % 2 && k < done.n; k++) if (done.p[k].props.n) of = k;
            if (i && i % 5 == 4) {
                RRoam *o = one_of(&t, sizeof *o);
                *o = (RRoam){.how = ROAM_HOW_FLY, .part = said(kind == 3 ? r.looped ? "flap" : "take_off" : "fall")};
                r.seconds.is = false;
                act_on(&t, &r, (RAct){.is = ACT_ROAM, .roam = o});
                RPolish *p = one_of(&t, sizeof *p);
                *p = (RPolish){.how = POLISH_HOW_THEN, .fade = .1};
                PUSH(&own, p->names, said("c0"));
                if (kind != 3) act_on(&t, &r, (RAct){.is = ACT_POLISH, .polish = p});
            } else if (i) act_on(&t, &r, (RAct){.is = ACT_USE, .use = {.clip = {true, said(done.n ? done.p[of].name : "c0")}}});
            act_on(&t, &r, smiles(&own, 0., 0.1 + 0.02 * (double)i));
            for (int k = 0; i && k < 2; k++) act_on(&t, &r, step_of(&t, &f, done, 0.4));
            const Stage stage = trial_stage(&t);
            if (i > 20 && i % 2) { act_on(&t, &r, (RAct){.is = ACT_GRAB, .grab = grab_of(&t, 0.4)}); }
            if (i % 7 == 6) act_on(&t, &r, smiles(&own, 1., 0.));
            uint64_t was[40];
            for (size_t k = 0; k < done.n; k++) was[k] = in_it(&done.p[k]);
            Clip c = {0};
            size_t at;
            const char *why = "";
            const bool is = made_clip(&own, &f, &r, &stage, done, &help, &c, &at, &why);
            for (size_t k = 0; k < done.n; k++) if (in_it(&done.p[k]) != was[k]) { printf("body %d: clip %zu changed clip %s\n", kind, i, done.p[k].name); exit(1); }
            if (!is) continue;
            for (size_t a = 0; a < c.frames.n; a++) for (size_t b = 0; b < a; b++) if (c.frames.p[a].p == c.frames.p[b].p) { printf("body %d, clip %zu: frames %zu and %zu are one\n", kind, i, b, a); exit(1); }
            for (size_t a = 0; a < c.morphs.n; a++) for (size_t b = 0; b < a; b++) if (c.morphs.p[a].p == c.morphs.p[b].p) { printf("body %d, clip %zu: the faces of %zu and %zu are one\n", kind, i, b, a); exit(1); }
            PUSH(&own, done, c);
            made++;
            held += c.props.n;
        }
    }
    mem_close(&own);
    if (made < 60 || !held) { printf("only %zu clips to look at, %zu things held\n", made, held); exit(1); }
}
static bool moves_it(void *of, Mem *m, const Figure *f, Clip *c, const RFaceAct *how, const char **why) { (void)of; (void)m; (void)f; (void)c; (void)how; (void)why; return true; }
static double three(Mem *m, Text said_) { (void)m; return said_.n ? 3. : 0.; }
/// A clip that only speaks is as long as that takes, and a moment more; one that was said to be shorter is not.
static void speaks(void) {
    Mem own;
    mem_open(&own);
    Trial t = {.m = &own, .s = 3u};
    Figure f = trial_body(&t, 0);
    const StandAsk stand = {NULL, stands};
    const NearAsk near = {NULL, near_any};
    const MadeHelp help = {.act = {.near = near, .threads = 1, .stand = stand, .face = moves_it}, .roam = {near, stand, {NULL, lap_thighs, lap_flat, lap_calm}, 1}, .speaks = three};
    for (int k = 0; k < 2; k++) {
        RClipRecipe r = {.name = said("Talk"), .fps = 30., .seconds = {k == 1, 1.}};
        RFaceAct *say = one_of(&t, sizeof *say);
        *say = (RFaceAct){.how = FACE_HOW_SAY, .start = 0.5, .text = said("a word of it")};
        act_on(&t, &r, (RAct){.is = ACT_FACE2, .face2 = say});
        const Stage stage = trial_stage(&t);
        Clip c = {0};
        size_t at;
        const char *why = "";
        const bool is = made_clip(&own, &f, &r, &stage, (Clips){0}, &help, &c, &at, &why);
        const double long_ = is ? (double)clip_length(&c) : -1.;
        if (fabs(long_ - (k ? 1. : 3.9)) > 0.05) { printf("a clip that speaks for 3 s from 0.5 s%s is %.2f s long %s\n", k ? ", said to be of 1 s," : "", long_, why); exit(1); }
    }
    mem_close(&own);
}
static int ends(void) {
    Trial t = {.s = 5};
    alarm(60);
    trial_clips(&t, tiny, 0, 2, 1);
    alarm(0);
    if (t.refused != 2) { printf("stairs no foot stands on\n"); return 1; }
    Trial far = {.s = 5};
    alarm(60);
    trial_clips(&far, endless, 0, 3, 1);
    trial_clips(&far, drawn_out, 0, 2, 1);
    trial_clips(&far, lost, 0, 2, 1);
    alarm(0);
    if (far.refused != 7) { printf("a clip without an end\n"); return 1; }
    apart();
    speaks();
    puts("each has an end, and leaves the others as they were");
    return 0;
}
int main(int argc, char **argv) { return argc > 1 && !strcmp(argv[1], "ends") ? ends() : trial_main(argc, argv, makes, 8); }
