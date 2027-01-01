// Any body moved by hand, by itself for the checkers (odd.h and roam/trial.h make the bodies up):
//   test feet           legs of every number: what stands stays, nothing is in the ground, a loop meets
//   test poses          an end is where it was told to be, feet nothing was said of stay, both sides are alike
//   test weight         what is carried over what stands
//   test all <threads>  what one says of clips by chance on four templates and on odd bodies          test bad <n>   on n spoilt ones
// run: feet
// run: poses
// run: weight
// run: numbers
// run: all 1
// run: bad 24
// threads: all 8
#include <float.h>
#include "keys/odd.h"

static int wrong_;
static void most_(const char *what, double is, double at_most) { if (!(is <= at_most)) { printf("%s: %.4f, and at most %.4f is right\n", what, is, at_most); wrong_++; } }
static Clip done_of(Mem *m, const Figure *f, const char *name, const RAct *acts, size_t n, double seconds, bool looped, Clips had) {
    Clip c = {0};
    const char *why = "";
    if (!odd_clip(m, f, name, acts, n, seconds, looped, had, NULL, &c, &why)) { printf("%s: %s\n", name, why); exit(1); }
    return c;
}
static RAct walk_act(Trial *t, double speed, double cycles) {
    RWalk *w = one_of(t, sizeof *w);
    *w = (RWalk){.speed = speed, .cycles = (uint32_t)cycles, .narrow = 0.75};
    return (RAct){.is = ACT_WALK, .walk = w};
}
static float lowest(Mem *m, const Figure *f, const Pose p) { float low = FLT_MAX; const V3s at = rig_posed(m, f, p, (Floats){0}, 1); for (size_t k = 0; k < at.n; k++) low = leastf(low, at.p[k].c[2]); return low; }

/// A loop on its spot goes over the ground as far as it says: a foot that stands, seen from there, does not move.
static void feet(void) {
    size_t looked = 0;
    for (uint32_t legs = 0; legs < 13; legs++) for (uint32_t joints = 1; joints < 5; joints++) for (int kind = 0; kind < 4; kind++) {
        if (!legs && joints > 1) continue;
        Trial t = {.s = 3};
        Mem own, *m = &own;
        mem_open(m);
        t.m = m;
        const OddAsk ask = {.legs = legs, .joints = joints, .star = kind == 1, .tail = kind == 2, .foot = kind == 3, .high = kind == 2 ? 0.1f : 1.f, .fat = 0.08f};
        const Figure f = odd_body(m, &ask);
        const KeysBody b = keys_body(m, &f);
        const char *what = rig_words(m, "%u legs of %u, kind %d", legs, joints, kind);
        if (b.legs.n != legs) { printf("%s: %zu legs found\n", what, b.legs.n); wrong_++; mem_close(m); continue; }
        RAct a = walk_act(&t, 0.5 * sqrt(9.81 * (double)ask.high) * (joints > 1 ? 0.6 : 0.25), 2.);
        const Clip c = done_of(m, &f, what, &a, 1, 0., true, (Clips){0});
        const double size = (double)ask.high;
        double slid = 0., in = 0., stood = 0.;
        const size_t n = c.frames.n;
        V3s was = {0};
        for (size_t i = 0; i < n; i++) {
            const Pose g = rig_where(m, &f, c.frames.p[i]);
            const V3 gone = mul(c.roam.goes, (float)i / (float)(n - 1));
            V3s now = {0};
            size_t on = 0;
            for (size_t k = 0; k < b.legs.n; k++) {
                const V3 p = add(keys_tip(&b.rows.p[b.legs.p[k]], g), gone);
                PUSH(m, now, p);
                const float floor_ = b.rows.p[b.legs.p[k]].tip.c[2] + 0.0004f * ask.high;
                const bool down = p.c[2] < floor_;
                on += down;
                if (i && down && was.p[k].c[2] < floor_) slid = most(slid, (double)hypotf(p.c[0] - was.p[k].c[0], p.c[1] - was.p[k].c[1]));
            }
            was = now;
            stood += (double)on;
            in = most(in, -(double)lowest(m, &f, c.frames.p[i]));
        }
        // Stiff legs all round it, or an odd one, cannot all be lifted by rocking: those skim the ground.
        if (joints > 1 || (kind != 1 && legs % 2 == 0)) most_(rig_words(m, "%s, a foot that stands goes", what), slid / size, joints > 1 ? 0.002 : 0.02);
        // The side of a thick stiff leg that is tilted, or of a foot's end, is a little in it.
        most_(rig_words(m, "%s, in the ground", what), in / size, 0.03);
        if (legs > 1 && stood < 0.2 * (double)(legs * n)) { printf("%s: hardly any foot is ever down\n", what); wrong_++; }
        double off = 0.;
        const Pose a_ = rig_where(m, &f, c.frames.p[0]), z = rig_where(m, &f, c.frames.p[n - 1]);
        for (size_t j = 0; j < a_.n; j++) off = most(off, (double)len(sub(a_.p[j].t, z.p[j].t)));
        most_(rig_words(m, "%s, the end of its loop from its start", what), off / size, 0.001);
        for (size_t i = 0; i < c.notes.n; i++) { printf("%s: %s\n", what, c.notes.p[i]); wrong_++; }
        looked++;
        mem_close(m);
    }
    printf("%zu walks\n", looked);
}
static RPosedPart part_(const char *name) { return (RPosedPart){.part = said(name)}; }
static RAct pose_act(Trial *t, RPosedAts at) { RPosed *p = one_of(t, sizeof *p); *p = (RPosed){.at = at, .hold = true, .arc = 1.}; return (RAct){.is = ACT_POSED, .posed = p}; }
static void poses(void) {
    Trial t = {.s = 3};
    Mem own, *m = &own;
    mem_open(m);
    t.m = m;
    const Figure f = odd_body(m, &(OddAsk){.legs = 6, .joints = 3, .tail = true, .arms = true, .high = 1.f, .fat = .1f});
    const KeysBody b = keys_body(m, &f);
    const char *why = "";
    KeysRows tail, arm[2], legs;
    if (!keys_find(m, &b, "tail", &tail, &why) || !keys_find(m, &b, "arm_a_l", &arm[0], &why) || !keys_find(m, &b, "arm_a_r", &arm[1], &why) || !keys_find(m, &b, "legs_l", &legs, &why)) { printf("%s\n", why); exit(1); }
    if (legs.n != 3 || tail.p[0].bones.n != 4 || keys_find(m, &b, "wing", &legs, &why)) { printf("parts: %zu left legs, a tail of %zu, or a wing\n", legs.n, tail.p[0].bones.n); wrong_++; }
    RPosedAts at = {0};
    RPosedAt one = {.t = 0.}, two = {.t = 1.};
    RSpot *there = one_of(&t, sizeof *there);
    *there = (RSpot){.is = SPOT_AT, .at = d3(.55, -.75, .8)};
    PUSH(m, one.parts, part_("tail"));
    RPosedPart up = part_("tail"), led = part_("arm_a_l"), down = part_("body"), other = part_("arm_a_r");
    PUSH(m, up.says, ((RPosedSay){said("curl"), said("up"), 60.}));
    PUSH(m, down.says, ((RPosedSay){said("move"), said("down"), .2}));
    PUSH(m, down.says, ((RPosedSay){said("turn"), said("left"), 15.}));
    PUSH(m, other.says, ((RPosedSay){said("turn"), said("up"), 40.}));
    led.to = there;
    PUSH(m, two.parts, up); PUSH(m, two.parts, led); PUSH(m, two.parts, down); PUSH(m, two.parts, other);
    PUSH(m, at, one); PUSH(m, at, two);
    const RAct a = pose_act(&t, at);
    const Clip c = done_of(m, &f, "Pose", &a, 1, 1., false, (Clips){0});
    const Pose first = rig_where(m, &f, c.frames.p[0]), last = rig_where(m, &f, c.frames.p[c.frames.n - 1]);
    most_("an arm from where it was told to be", (double)len(sub(keys_tip(&arm[0].p[0], last), v3(.55f, -.75f, .8f))), .002);
    most_("the tail's end, no higher by less than", (double)(keys_tip(&tail.p[0], first).c[2] + .15f - keys_tip(&tail.p[0], last).c[2]), 0.);
    most_("the other arm's end, no higher by less than", (double)(keys_tip(&arm[1].p[0], b.rest).c[2] - keys_tip(&arm[1].p[0], last).c[2]), 0.);
    for (size_t k = 0; k < b.legs.n; k++) most_("a foot nothing was said of", (double)len(sub(keys_tip(&b.rows.p[b.legs.p[k]], first), keys_tip(&b.rows.p[b.legs.p[k]], last))), .002);
    if (c.notes.n) { printf("%s\n", c.notes.p[0]); wrong_++; }
    // Its mirror's: names that say no side would go by place too.
    Clips done = {0};
    PUSH(m, done, c);
    const RAct both[2] = {{.is = ACT_USE, .use = {.clip = {true, said("Pose")}}}, {.is = ACT_MIRROR}};
    const Clip d = done_of(m, &f, "Mirrored", both, 2, 0., false, done);
    const V3 q = keys_tip(&arm[1].p[0], rig_where(m, &f, d.frames.p[d.frames.n - 1]));
    most_("the mirrored arm from the other's place", (double)len(sub(q, v3(-.55f, -.75f, .8f))), .002);
    printf("poses\n");
    mem_close(m);
}
static void weight(void) {
    for (uint32_t legs = 2; legs < 7; legs++) {
        Trial t = {.s = 3};
        Mem own, *m = &own;
        mem_open(m);
        t.m = m;
        const Figure f = odd_body(m, &(OddAsk){.legs = legs, .joints = 3, .star = legs % 2 == 1, .high = 1.f, .fat = .15f});
        const KeysBody b = keys_body(m, &f);
        // Pushed off its feet to one side, and one leg up.
        RPosedAts at = {0};
        RPosedAt one = {.t = 0.};
        RPosedPart up = part_(b.rows.p[b.legs.p[0]].name);
        PUSH(m, up.says, ((RPosedSay){said("move"), said("up"), .3}));
        PUSH(m, one.parts, up);
        PUSH(m, at, one);
        const RAct acts[2] = {pose_act(&t, at), {.is = ACT_PLANT, .plant = {.weight = 1.}}};
        const Clip c = done_of(m, &f, "Stand", acts, 2, .5, false, (Clips){0});
        const V3s skin = rig_posed(m, &f, c.frames.p[7], (Floats){0}, 1);
        V3 mid = v3(0.f, 0.f, 0.f), stand = v3(0.f, 0.f, 0.f);
        for (size_t k = 0; k < 8; k++) mid = add(mid, mul(skin.p[k], .125f));
        const Pose g = rig_where(m, &f, c.frames.p[7]);
        for (size_t k = 1; k < b.legs.n; k++) stand = add(stand, mul(keys_tip(&b.rows.p[b.legs.p[k]], g), 1.f / (float)(b.legs.n - 1)));
        // On one leg it is over that; on more, not beyond the farthest.
        most_(rig_words(m, "%u legs, one up: its body from over those that stand", legs), (double)hypotf(mid.c[0] - stand.c[0], mid.c[1] - stand.c[1]), legs == 2 ? .12 : .4);
        mem_close(m);
    }
    printf("weight\n");
}

// ---- by chance
static const char *const PARTS[] = {"body", "back", "chest", "tail", "legs", "legs_l", "arms", "leg_1_l", "leg_1", "arm_a_r", "head", "body_01", "arm_l", "leg_r", "root", "wing"};
static const char *const HOWS[] = {"turn", "lean", "curl", "twist", "move", "fold", "rest"}, *const WAYS[] = {"ahead", "back", "left", "right", "up", "down", "in", "out"};
static RAct posed_of(Trial *t, const Figure *f, const KeysBody *b, double long_) {
    RPosed *p = one_of(t, sizeof *p);
    *p = (RPosed){.add = any(t, 3) == 0, .hold = any(t, 4) != 0, .arc = odd(t, real(t))};
    for (uint32_t i = 0, n = 1 + any(t, 3); i < n; i++) {
        turn(t);
        RPosedAt at = {.t = odd(t, real(t) * long_), .ease = (REase)any(t, 8)};
        for (uint32_t k = 0, e = 1 + any(t, 3); k < e; k++) {
            turn(t);
            RPosedPart q = {.free = any(t, 9) == 0};
            for (int tries = 0; tries < 6; tries++) {
                turn(t);
                q.part = said(any(t, 6) ? PARTS[any(t, any(t, 9) ? 15 : 16)] : f->joints.p[any(t, (uint32_t)f->joints.n)].name);
                KeysRows rows;
                const char *why;
                if (keys_find(t->m, b, q.part.p, &rows, &why)) break;
            }
            if (any(t, 4) == 0) q.rot = (RD3Opt){true, d3_of(t, 60.)};
            else for (uint32_t s = 0, a = any(t, 3); s < a; s++) {
                turn(t);
                const char *how = HOWS[any(t, 7)];
                const bool move = !strcmp(how, "move"), fold = !strcmp(how, "fold"), none = fold || !strcmp(how, "twist") || !strcmp(how, "rest");
                PUSH(t->m, q.says, ((RPosedSay){said(how), said(none ? "" : WAYS[any(t, 8)]), odd(t, move ? both(t) * .3 : fold ? .5 + .6 * real(t) : both(t) * 90.)}));
            }
            if (any(t, 3) == 0) { RSpot *s = one_of(t, sizeof *s); *s = spot_of(t, f); q.to = s; }
            PUSH(t->m, at.parts, q);
        }
        PUSH(t->m, p->at, at);
    }
    return (RAct){.is = ACT_POSED, .posed = p};
}
static RAct walks_of(Trial *t) {
    RWalk *w = one_of(t, sizeof *w);
    static const char *const GAITS[] = {"walk", "trot", "pace", "crawl", "hop", "leap", "amble", "gallop"};
    *w = (RWalk){.speed = odd(t, .1 + 2. * real(t)), .cycles = 1 + any(t, 3), .narrow = odd(t, .5 + .5 * real(t)), .crouch = odd(t, .02 * real(t)), .travel = any(t, 2), .stand = sometimes(t, 6, .3 + .6 * real(t)),
        .lift = sometimes(t, 6, .1), .twist = sometimes(t, 6, 8.), .lean = sometimes(t, 6, 5.), .way = any(t, 3) ? 0. : odd(t, both(t) * 180.), .gait = maybe(t, 3, GAITS[any(t, any(t, 6) ? 7 : 8)])};
    if (any(t, 4) == 0) w->turn = odd(t, both(t) * 120.);
    if (any(t, 5) == 0) for (int i = 0; i < 3; i++) { turn(t); PUSH(t->m, w->path, d2_of(odd(t, both(t)), odd(t, -1. - 1.5 * i))); }
    if (any(t, 4) == 0) w->start = (RTextOpt){true, said("")};
    if (any(t, 4) == 0) w->stop = (RTextOpt){true, said("")};
    if (any(t, 4) == 0) w->slope = d2_of(odd(t, both(t) * 20.), odd(t, both(t) * 10.));
    if (any(t, 8) == 0) w->over.is = true;
    return (RAct){.is = ACT_WALK, .walk = w};
}
static void chance(Trial *t, const Figure *f, Clips done, bool beast, RClipRecipe *r, double long_) {
    (void)beast; (void)done;
    const KeysBody b = keys_body(t->m, f);
    if (any(t, 4) || beast) r->seconds = (RRealOpt){true, long_};
    const bool known = rig_joint(f, "pelvis") != NO_BONE;
    if (any(t, 3) == 0 || !r->seconds.is) act_on(t, r, known ? (RAct){.is = ACT_PLANT, .plant = {.weight = 1.}} : walks_of(t));
    turn(t);
    act_on(t, r, posed_of(t, f, &b, long_));
    if (any(t, 3) == 0) act_on(t, r, (RAct){.is = ACT_PLANT, .plant = {.weight = odd(t, real(t))}});
    if (any(t, 4) == 0) act_on(t, r, (RAct){.is = ACT_SPRING, .spring = {.stiff = 150., .damp = 8.}});
    if (any(t, 5) == 0) act_on(t, r, (RAct){.is = ACT_SPEED, .speed = {.by = odd(t, .5 + real(t)), .start = sometimes(t, 2, .1), .end = sometimes(t, 2, .3)}});
    if (any(t, 6) == 0) act_on(t, r, (RAct){.is = ACT_MIRROR});
}
static void odds(Trial *t, size_t bodies, size_t clips) {
    for (size_t i = 0; i < bodies; i++) {
        Mem own;
        mem_open(&own);
        t->m = &own;
        turn(t);
        const OddAsk ask = {.legs = any(t, 11), .joints = 1 + any(t, 4), .star = any(t, 3) == 0, .tail = any(t, 2), .arms = any(t, 2), .foot = any(t, 2), .high = (float)(.05 + 1.5 * real(t)), .fat = .05f + .2f * (float)real(t)};
        Figure f = odd_body(&own, &ask);
        if (t->bad && any(t, 2)) f.joints.p[any(t, (uint32_t)f.joints.n)].rest.t.c[any(t, 3)] = any(t, 2) ? NAN : 0.f;
        if (t->bad && any(t, 3) == 0) f.mesh.at.n = f.skin.n = 0;
        if (t->bad && any(t, 4) == 0) f.joints.n = 1 + any(t, (uint32_t)f.joints.n);
        if (t->bad && f.joints.n < 2) f.mesh.at.n = f.skin.n = 0;
        for (size_t v = 0; v < f.skin.n; v++) if (f.skin.p[v].c[0].bone >= f.joints.n) { f.mesh.at.n = f.skin.n = 0; break; }
        for (size_t k = 0; k < clips; k++) {
            turn(t);
            const double long_ = .3 + real(t);
            RClipRecipe r = {0};
            chance(t, &f, (Clips){0}, any(t, 3) == 0, &r, long_);
            RAct acts[16];
            size_t n = 0;
            for (; n < r.acts.n && n < 16; n++) acts[n] = r.acts.p[n].a;
            const Stage stage = trial_stage(t);
            Clip c = {0};
            const char *why = "";
            if (!odd_clip(&own, &f, "Odd", acts, n, r.seconds.is ? r.seconds.v : 0., any(t, 3) == 0, (Clips){0}, &stage, &c, &why)) { if (getenv("TRIAL")) printf("%s\n", why); words(t, why); t->refused++; continue; }
            t->made++;
            for (size_t q = 0; q < c.frames.n; q++) for (size_t j = 0; j < c.frames.p[q].n; j++) { const Trs *p = &c.frames.p[q].p[j]; for (int e = 0; e < 3; e++) num(t, p->t.c[e]); for (int e = 0; e < 4; e++) num(t, p->r.c[e]); if (!t->bad && !(fabsf(p->t.c[0]) < 1e6f && fabsf(p->r.c[0]) < 2.f)) { printf("a bone is nowhere\n"); exit(1); } }
            for (size_t q = 0; q < c.notes.n; q++) words(t, c.notes.p[q]);
        }
        mem_close(&own);
        t->m = NULL;
    }
}
/// A walk of a number that is none, or endless, is refused by that number's name; of one that is far too large or too small it is made, or refused in words.
static void numbers(void) {
    static const char *const NAME[] = {"speed", "narrow", "crouch", "turn", "way", "slope", "path", "legs", "stand", "lift", "bob", "sway", "twist", "swing", "lean"};
    enum { NAMES = sizeof NAME / sizeof *NAME };
    const double odd_[] = {(double)NAN, HUGE_VAL, -HUGE_VAL, 1e300, -1e300, 1e12, 1e-300, 0., -1.};
    size_t made = 0, refused = 0;
    for (size_t i = 0; i < NAMES; i++) for (size_t k = 0; k < sizeof odd_ / sizeof *odd_; k++) for (int way = 0; way < 6; way++) {
        Mem own, *m = &own;
        mem_open(m);
        const OddAsk ask = {.legs = way == 5 ? 0 : 4, .joints = 3, .high = .7f, .fat = .08f};
        const Figure f = odd_body(m, &ask);
        Trial t = {.s = 3, .m = m};
        RAct a = walk_act(&t, .8, 2.);
        RWalk *w = (RWalk *)(uintptr_t)a.walk;
        const double x = odd_[k];
        const RRealOpt is = {true, x};
        const char *what = NAME[i], *why = "";
        if (way == 1) w->travel = true;
        if (way == 2) { PUSH(m, w->path, d2_of(0., -1.)); PUSH(m, w->path, d2_of(.4, -2.)); }
        if (way == 3) w->start = w->stop = (RTextOpt){true, said("")};
        if (!strcmp(what, "speed")) w->speed = x;
        if (!strcmp(what, "narrow")) w->narrow = x;
        if (!strcmp(what, "crouch")) w->crouch = x;
        if (!strcmp(what, "turn")) w->turn = x;
        if (!strcmp(what, "way")) w->way = x;
        if (!strcmp(what, "slope")) w->slope = d2_of(0., x);
        if (!strcmp(what, "path")) PUSH(m, w->path, d2_of(x, -2.));
        if (!strcmp(what, "legs")) { const KeysBody b = keys_body(m, &f); for (size_t n = 0; n < b.legs.n; n++) PUSH(m, w->legs, ((RTextReal){said(b.rows.p[b.legs.p[n]].name), n ? .2 * (double)n : x})); if (!b.legs.n) { mem_close(m); continue; } }
        if (!strcmp(what, "stand")) w->stand = is;
        if (!strcmp(what, "lift")) w->lift = is;
        if (!strcmp(what, "bob")) w->bob = is;
        if (!strcmp(what, "sway")) w->sway = is;
        if (!strcmp(what, "twist")) w->twist = is;
        if (!strcmp(what, "swing")) w->swing = is;
        if (!strcmp(what, "lean")) w->lean = is;
        Clip c = {0};
        const bool ok = odd_clip(m, &f, "Walk", &a, 1, way == 4 ? 0. : 2., way == 0, (Clips){0}, NULL, &c, &why);
        made += ok; refused += !ok;
        if (!isfinite(x) && (ok || !strstr(why, what))) { printf("%s of %g, way %d: %s\n", what, x, way, ok ? "made" : why); wrong_++; }
        if (!ok && !*why) { printf("%s of %g, way %d: refused without a word\n", what, x, way); wrong_++; }
        mem_close(m);
    }
    printf("odd numbers: %zu made, %zu refused\n", made, refused);
}
int main(int argc, char **argv) {
    const char *how = argc > 1 ? argv[1] : "";
    if (!strcmp(how, "feet")) feet();
    else if (!strcmp(how, "poses")) poses();
    else if (!strcmp(how, "weight")) weight();
    else if (!strcmp(how, "numbers")) numbers();
    else {
        Trial t = {.s = 77, .bad = !strcmp(how, "bad"), .sum = 14695981039346656037u};
        odds(&t, t.bad && argc > 2 ? (size_t)atol(argv[2]) * 2 : 24, 5);
        printf("odd bodies: %zu clips made, %zu refused, %016llx\n", t.made, t.refused, (unsigned long long)t.sum);
        return !t.made || trial_main(argc, argv, chance, 6);
    }
    return wrong_ != 0;
}
