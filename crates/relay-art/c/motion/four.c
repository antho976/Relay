#include "motion/move.h"

// How bodies on four legs go: which foot comes down when, how long it stands, and what the back, the hips and the head make of it. A dog and a
// horse have their own by their speed (tread.c) and none of this unless one is asked for by name; an elephant, a camel, a hare, a frog, a
// crocodile and an ape go in ways of their own.
const char *const four_WORDS[FOUR_GAITS] = {"walk", "amble", "pace", "trot", "canter", "gallop", "hop", "leap", "crawl", "knuckle"};

static double from_to(double a, double b, double x) { return a + (b - a) * clamp01(x); }
static int word_of(const char *said, size_t n) {
    for (int i = 0; i < FOUR_GAITS; i++) if (strlen(four_WORDS[i]) == n && !memcmp(said, four_WORDS[i], n)) return i;
    return -1;
}
bool four_word(Text said) { return word_of(said.p, said.n) >= 0; }
bool four_of(const Figure *f, const RWalk *w, double high, double stretched, FourWay *out, double *long_) {
    int is = w->gait.is ? word_of(w->gait.v.p, w->gait.v.n) : f->gait ? word_of(f->gait, strlen(f->gait)) : -1;
    if (is < 0) return false;
    // How long its legs are for that: as high as its hips are. One whose knees stand out to its sides, or that is folded up to leap, has more.
    *long_ = is == FOUR_CRAWL || is == FOUR_LEAP || is == FOUR_HOP ? most(high, 0.55 * stretched) : high;
    const double froude = w->speed * w->speed / (9.81 * *long_);
    // Its own way of going is that of its own speeds: one that trots walks when it is slow, and canters and gallops when it is fast, a camel in a hurry gallops as a horse does, and so, on its knuckles, does an ape.
    if (!w->gait.is && is == FOUR_TROT) is = froude < 0.5 ? FOUR_WALK : froude < 2.2 ? FOUR_TROT : froude < 3.6 ? FOUR_CANTER : FOUR_GALLOP;
    if (!w->gait.is && ((is == FOUR_PACE && froude > 2.6) || (is == FOUR_KNUCKLE && froude > 1.3))) is = FOUR_GALLOP;
    bool shell = false;
    for (size_t i = 0; i < f->mats.n; i++) shell |= !strcmp(f->mats.p[i], "Shell");
    double x = froude / 0.5;
    FourWay o = {.is = (FourGait)is, .when = {0., 0.5, 0.25, 0.75}, .stand = 0.66, .least_ = 0.52, .lift = 0.05, .bob = 0.022, .sway = 0.025, .fold = {32., 50.}, .twist = 5., .bow = 1., .rock = 1., .stride = 1.};
#define PUTS2(at, a, b) memcpy(at, (double[2]){a, b}, 2 * sizeof(double))
#define WHEN(a, b, c, d) memcpy(o.when, (double[4]){a, b, c, d}, sizeof o.when)
    switch (o.is) {
        case FOUR_WALK: break;
        // One foot after another however fast, and one always on the ground: what weighs so much never flies.
        case FOUR_AMBLE: o.stand = from_to(0.70, 0.40, froude / 1.4); o.least_ = 0.31; o.lift = from_to(0.055, 0.09, x); o.bob = 0.010; o.sway = 0.030; o.twist = 3.; o.roll = 1.6; o.nod = 2.2; PUTS2(o.fold, 24., 34.); break;
        // Both legs of a side at once, and the body rolls over to the other: the ship of the desert.
        case FOUR_PACE: { double late = from_to(0.17, 0.04, x); WHEN(0., 0.5, late, 0.5 + late); o.stand = from_to(0.66, 0.46, x); o.least_ = 0.34; o.lift = from_to(0.06, 0.12, x); o.bob = 0.018; o.sway = 0.075; o.twist = 3.5; o.roll = 3.4; o.nod = 4.; break; }
        case FOUR_TROT: WHEN(0., 0.5, 0.5, 0.); o.quick = true; o.stand = 0.45; o.least_ = 0.15; o.lift = 0.2; o.bob = 0.045; o.sway = 0.012; o.twist = 8.; PUTS2(o.fold, 44., 74.); break;
        // Three beats: a hind foot, the other with the fore foot across from it, and the fore foot that leads; then all four are up.
        case FOUR_CANTER: WHEN(0., 0.29, 0.31, 0.57); o.quick = o.leaps = o.once = true; o.stand = 0.35; o.least_ = 0.15; o.lift = 0.18; o.bob = 0.040; o.sway = 0.010; o.twist = 5.; PUTS2(o.fold, 52., 78.); o.bow = 0.55; o.rock = 0.85; o.peak = 0.96; break;
        case FOUR_GALLOP: WHEN(0., 0.11, 0.5, 0.61); o.quick = o.leaps = true; o.stand = from_to(0.28, 0.19, (froude - 2.5) / 3.); o.least_ = 0.15; o.lift = 0.2; o.bob = 0.045; o.sway = 0.012; o.twist = 8.; PUTS2(o.fold, 58., 84.); break;
        // The hind feet together, thrown out ahead of where the fore feet stood, those one after the other.
        case FOUR_HOP: WHEN(0., 0.02, 0.47, 0.55); o.quick = o.leaps = o.once = true; o.stand = from_to(0.30, 0.21, (froude - 0.5) / 2.); o.least_ = 0.12; o.lift = 0.16; o.twist = 0.; o.sway = 0.; PUTS2(o.fold, 30., 60.); o.bow = 1.75; o.rock = 0.7; o.peak = 0.38; o.air = 0.20; break;
        // Off both hind feet at once, stretched out through the air, and down on its hands.
        case FOUR_LEAP: WHEN(0., 0., 0.58, 0.58); o.quick = o.leaps = o.once = true; o.stand = from_to(0.34, 0.22, (froude - 0.3) / 1.5); o.least_ = 0.12; o.lift = 0.10; o.twist = 0.; o.sway = 0.; PUTS2(o.fold, 26., 20.); o.bow = 0.3; o.rock = 2.6; o.peak = 0.46; o.air = 0.27; o.stride = 1.3; o.splay = true; break;
        // Its elbows and knees out to its sides, a hind foot nearly with the fore foot across from it, and its back swings from side to side.
        case FOUR_CRAWL: WHEN(0., 0.5, 0.58, 0.08); o.stand = from_to(0.70, 0.55, froude / 0.6); o.least_ = 0.40; o.lift = 0.10; o.bob = 0.006; o.sway = shell ? 0.05 : 0.03; o.twist = shell ? 2.2 : 13.; o.roll = shell ? 2.6 : 0.; o.wag = shell ? 0. : 26.; PUTS2(o.fold, 16., 14.); o.splay = true; break;
        // On the knuckles of long arms: its hind foot comes down beside its hand, and the weight goes from shoulder to shoulder.
        case FOUR_KNUCKLE: WHEN(0., 0.5, 0.62, 0.12); o.stand = from_to(0.64, 0.50, x); o.least_ = 0.34; o.lift = from_to(0.07, 0.13, x); o.bob = 0.024; o.sway = 0.050; o.twist = 7.; o.roll = 2.4; o.nod = 1.5; PUTS2(o.fold, 20., 12.); break;
        case FOUR_GAITS: break;
    }
    *out = o;
    return true;
}
/// How many degrees lie between two turns.
static float apart(Quat a, Quat b) { return 2.f * to_degrees(acosf(leastf(fabsf(a.c[0] * b.c[0] + a.c[1] * b.c[1] + a.c[2] * b.c[2] + a.c[3] * b.c[3]), 1.f))); }
/// A joint that turns far in a frame, `from` degrees or more, and little in those beside it, is turned over more of them. `down`: frames it keeps as they are, or NULL.
bool four_evened(const Clip *c, size_t j, const Flags *down, float from, int rounds) {
    const size_t n = c->frames.n, last = n - 1;
    if (n < 4) return false;
    bool any = false;
    for (int round = 0; round < rounds; round++) {
        // As it was before this round: the one before, and the first, which the last of a loop goes on to.
        const Quat first = AT(c->frames.p[0], j).r, second = AT(c->frames.p[1], j).r;
        Quat was = c->looped ? AT(c->frames.p[last - 1], j).r : first;
        for (size_t i = 0; i < n; i++) {
            const Quat own = AT(c->frames.p[i], j).r, next = i < last ? AT(c->frames.p[i + 1], j).r : c->looped ? second : own;
            const float quick_ = mostf(apart(was, own), apart(own, next)) * c->fps / 30.f, by = clamp01f((quick_ - from) / 12.f);
            if (!(down && AT(*down, i)) && by > 0.f && (c->looped || (i && i < last))) { AT(c->frames.p[i], j).r = quat_slerp(own, quat_slerp(was, next, 0.5f), 0.5f * by); any = true; }
            was = own;
        }
    }
    return any;
}
/// A leg in the air is flung and folded in a frame or two where its foot must be here now and there next: there it swings through more evenly
/// instead, no lower than it was, and is where it was as it leaves the ground and as it comes down. `down`: whether that foot stands, a frame.
void four_eased(Mem *m, const Figure *f, const Clip *c, const size_t bones[4], const Flags *down, int rounds) {
    const size_t n = c->frames.n;
    if (n < 4) return;
    LIST(Trs, Places);
    Places feet = {0}, toes = {0};
    for (size_t i = 0; i < n; i++) { PUSH(m, feet, member_at(f, c->frames.p[i], bones[2])); PUSH(m, toes, bones[3] == NO_BONE ? AT(feet, i) : member_at(f, c->frames.p[i], bones[3])); }
    bool any = false;
    for (int b = 0; b < 2; b++) any |= four_evened(c, bones[b], down, 13.f, rounds);
    for (size_t i = 0; any && i < n; i++) {
        if (AT(*down, i)) continue;
        const Pose p = c->frames.p[i];
        const V3 to = member_at(f, p, bones[2]).t;
        const float low = AT(feet, i).t.c[2];
        if (to.c[2] < low) member_bend(f, p, bones, v3(to.c[0], to.c[1], low), NULL, 1.f, 0.f);
        member_turned(f, p, bones[2], AT(feet, i).r, 1.f);
        if (bones[3] != NO_BONE) member_turned(f, p, bones[3], AT(toes, i).r, 1.f);
    }
    // What was too quick in the leg may now be so in its foot.
    if (any && rounds > 4) four_evened(c, bones[2], down, rounds > 5 ? 9.f : 13.f, rounds);
}
static void turn(const Gear *g, Pose p, size_t j, double x, double y, double z) { member_give(g->rest, p, j, quat_mul(turn_by(ZWAY, (float)z), quat_mul(turn_by(YWAY, (float)y), turn_by(XWAY, (float)x)))); }
/// What more of it goes with such a gait than neck, tail and ears do in any: a trunk that swings, a tail that is dragged from side to side, a head
/// that goes on ahead though the chest is turned, and level though it is pitched down by so many degrees.
void four_follow(const FourWay *w, const Gear *g, Pose p, double beat, double dives) {
    double n = (double)(g->neck.n ? g->neck.n : 1);
    for (size_t k = 0; k < g->neck.n; k++) {
        // At a gallop a horse's neck goes down ahead of it; one whose neck is short and low already has it nearly as it stands.
        double ahead = w->is == FOUR_CRAWL ? -w->twist * 1.6 * cos(beat) / n : 0., nod = w->nod * cos(2. * beat - 0.9 - 0.3 * (double)k) / n;
        turn(g, p, g->neck.p[k], nod - 0.35 * dives / n - (w->leaps && !w->splay ? 7. / n : 0.), 0., ahead);
    }
    if (g->head != NO_BONE && (w->nod != 0. || dives != 0.)) turn(g, p, g->head, -0.8 * w->nod * cos(2. * beat - 1.2) - 0.35 * dives, 0., 0.);
    n = (double)(g->tail.n ? g->tail.n : 1);
    for (size_t k = 0; w->wag != 0. && k < g->tail.n; k++) turn(g, p, g->tail.p[k], 0., 0., w->wag * 3. / n * cos(beat + 0.5 - 2.6 * (double)k / n));
    n = (double)(g->trunk.n ? g->trunk.n : 1);
    for (size_t k = 0; k < g->trunk.n; k++) {
        double late = 1.9 * (double)k / n, much = w->quick ? 1.6 : 1.;
        turn(g, p, g->trunk.p[k], much * 14. / n * cos(2. * beat - 0.8 - late) - (12. + 40. * (double)k / n) / n, much * 26. / n * sin(beat - 0.6 - late), 0.);
    }
}
