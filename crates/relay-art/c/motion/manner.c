// A word for how a body carries itself, as numbers: src/rig/manner.rs, whose table this is.
#include "motion/move.h"

#define NONE {.long_ = 1., .lift = 1., .bob = 1., .sway = 1., .twist = 1., .list = 1., .turn = 1., .roll = 1., .swing = 1., .strike = 1., .push = 1.}
const Manner manner_NONE = NONE;
const char *const manner_STYLES[19] = {"", "sneak", "limp", "tired", "heavy", "proud", "scared", "drunk", "old", "elegant", "wounded", "cocky", "wary", "angry", "happy", "sad", "pushing", "wading", "balancing"};
static const struct { const char *word; Manner is; } WORDS_OF[] = {
    {"sneak", {.long_ = 0.9, .stand = {true, 0.66}, .lift = 2.1, .bob = 0.4, .sway = 0.8, .twist = 0.8, .list = 0.6, .turn = 0.6, .roll = 1., .swing = 0.35, .narrow = {true, 0.85}, .crouch = 0.13, .strike = 1., .push = 0.6, .lands = {true, 5.}, .lean = 11., .hunch = 14., .nod = 2., .up = 3., .fore = 6., .out = 5., .fold = 48., .look = 0.4}},
    {"limp", {.long_ = 0.8, .stand = {true, 0.66}, .lift = 0.7, .bob = 0.6, .sway = 1.2, .twist = 0.7, .list = 0.5, .turn = 0.7, .roll = 1., .swing = 0.6, .narrow = {true, 0.95}, .crouch = 0.01, .strike = 0.7, .push = 0.7, .hunch = 6., .nod = 4., .out = 3., .fold = 12.}},
    {"tired", {.long_ = 0.9, .stand = {true, 0.68}, .lift = 0.6, .bob = 1.15, .sway = 1.7, .twist = 0.8, .list = 1.5, .turn = 0.8, .roll = 1.4, .swing = 0.6, .narrow = {true, 1.}, .crouch = 0.02, .strike = 0.5, .push = 0.7, .lean = 2., .hunch = 17., .nod = 28., .up = -5., .fore = 9., .fold = -5., .wrist = 6.}},
    {"heavy", {.long_ = 1.02, .stand = {true, 0.67}, .lift = 1.2, .bob = 1.8, .sway = 2.6, .twist = 1.5, .list = 1.2, .turn = 1.3, .roll = 1.6, .swing = 0.8, .narrow = {true, 1.35}, .crouch = 0.03, .strike = 0.6, .push = 0.8, .toes = 7., .lean = -1., .hunch = -1., .up = 1., .fore = 5., .out = 17., .fold = 12.}},
    {"proud", {.long_ = 1., .stand = {true, 0.6}, .lift = 1.1, .bob = 1.1, .sway = 1.1, .twist = 1.4, .list = 1., .turn = 1.6, .roll = 1., .swing = 1.25, .narrow = {true, 0.6}, .strike = 1., .push = 1., .lean = -1.5, .hunch = -8., .nod = -3., .up = -1., .fore = -8., .out = 4.}},
    {"scared", {.long_ = 0.8, .stand = {true, 0.64}, .lift = 1., .bob = 0.6, .sway = 0.6, .twist = 0.4, .list = 0.5, .turn = 0.4, .roll = 1., .swing = 0.2, .narrow = {true, 0.65}, .crouch = 0.05, .strike = 0.5, .push = 0.7, .lean = 3., .hunch = 12., .nod = 2., .up = 9., .fore = 9., .look = 1.}},
    {"drunk", {.long_ = 0.82, .stand = {true, 0.66}, .lift = 1.1, .bob = 1., .sway = 2.2, .twist = 1.3, .list = 1.5, .turn = 1.3, .roll = 1.8, .swing = 0.8, .narrow = {true, 1.3}, .crouch = 0.02, .strike = 0.5, .push = 0.75, .toes = 6., .lean = 1., .hunch = 6., .nod = 17., .up = -4., .fore = 3., .out = 13., .fold = 14., .wrist = 10., .wander = 1.3}},
    {"old", {.long_ = 0.68, .stand = {true, 0.70}, .lift = 0.4, .bob = 0.6, .sway = 1.3, .twist = 0.5, .list = 0.8, .turn = 0.5, .roll = 1., .swing = 0.45, .narrow = {true, 1.15}, .crouch = 0.05, .strike = 0.4, .push = 0.5, .toes = 5., .lean = 4., .hunch = 24., .nod = 9., .up = 2., .fore = 10., .out = 3., .fold = 24., .wrist = 6.}},
    {"elegant", {.long_ = 1., .stand = {true, 0.61}, .lift = 1., .bob = 0.9, .sway = 1.2, .twist = 1.7, .list = 1.6, .turn = 1.1, .roll = 1., .swing = 0.9, .narrow = {true, 0.3}, .strike = 1., .push = 1.05, .lean = -0.5, .hunch = -6., .nod = -3., .up = -3., .fore = -4., .out = 3., .wrist = -12.}},
    {"wounded", {.long_ = 0.74, .stand = {true, 0.68}, .lift = 0.55, .bob = 0.9, .sway = 1.5, .twist = 0.6, .list = 0.9, .turn = 0.6, .roll = 1., .swing = 0.5, .narrow = {true, 1.05}, .crouch = 0.04, .strike = 0.4, .push = 0.6, .lean = 5., .hunch = 19., .tilt = 7., .nod = 17., .up = 3., .fore = 7., .fold = 10., .wander = 0.25}},
    {"cocky", {.long_ = 1., .stand = {true, 0.63}, .lift = 1., .bob = 1.3, .sway = 2.0, .twist = 1.2, .list = 1.2, .turn = 2.1, .roll = 3.3, .swing = 1.15, .narrow = {true, 1.1}, .strike = 1., .push = 1., .toes = 6., .lean = -3., .hunch = -5., .nod = -5., .up = 1., .fore = -3., .out = 12., .fold = 6.}},
    {"wary", {.long_ = 0.92, .stand = {true, 0.64}, .lift = 1., .bob = 0.6, .sway = 0.8, .twist = 0.7, .list = 0.7, .turn = 0.6, .roll = 1., .swing = 0.5, .narrow = {true, 0.9}, .crouch = 0.045, .strike = 0.6, .push = 0.8, .lean = 4., .hunch = 7., .nod = -1., .up = 3., .fore = 5., .out = 6., .fold = 34., .look = 1., .fist = 0.3}},
    {"angry", {.long_ = 1.05, .lift = 1., .bob = 1.35, .sway = 1.1, .twist = 1.2, .list = 1., .turn = 1.3, .roll = 1.4, .swing = 1.05, .narrow = {true, 0.95}, .strike = 1.1, .push = 1., .lean = 5., .hunch = 7., .nod = 7., .up = 7., .fore = 5., .out = 9., .fold = 18., .fist = 1.}},
    {"happy", {.long_ = 1., .lift = 1.2, .bob = 1.6, .sway = 1., .twist = 1., .list = 1.3, .turn = 1.3, .roll = 1.6, .swing = 1.3, .narrow = {true, 0.75}, .strike = 1., .push = 1.1, .lean = -1., .hunch = -5., .nod = -4., .up = 1., .fore = -3., .out = 5., .fold = 8.}},
    {"sad", {.long_ = 0.84, .stand = {true, 0.66}, .lift = 0.5, .bob = 0.7, .sway = 1.1, .twist = 0.7, .list = 1., .turn = 0.6, .roll = 1., .swing = 0.45, .narrow = {true, 0.7}, .crouch = 0.01, .strike = 0.5, .push = 0.7, .lean = 1., .hunch = 13., .nod = 35., .up = -2., .fore = 11., .wrist = 6.}},
    {"pushing", {.long_ = 0.88, .stand = {true, 0.70}, .lift = 0.6, .bob = 0.4, .sway = 1.3, .twist = 0.8, .list = 0.8, .turn = 0.35, .roll = 1., .swing = 0., .narrow = {true, 1.05}, .crouch = 0.10, .strike = 0.3, .push = 1.1, .lands = {true, 4.}, .lean = 27., .hunch = -2., .nod = -14., .up = 2., .fore = 13., .fist = -1., .behind = 0.42, .has_arms = true, .arms = {{-2.f, -11.f, 0.78f, 30.f}, {-2.f, -11.f, 0.76f, 30.f}}, .palms = true}},
    {"wading", {.long_ = 0.86, .stand = {true, 0.66}, .lift = 4.2, .bob = 0.8, .sway = 2.2, .twist = 1.9, .list = 0.9, .turn = 1.9, .roll = 1.5, .swing = 0., .narrow = {true, 1.25}, .crouch = 0.02, .strike = 0.3, .push = 0.8, .lands = {true, 2.}, .lean = 7., .hunch = 5., .nod = 5., .up = 5., .has_arms = true, .arms = {{64.f, -34.f, 0.74f, 34.f}, {68.f, -30.f, 0.72f, 34.f}}}},
    {"balancing", {.long_ = 0.52, .stand = {true, 0.70}, .lift = 1.1, .bob = 0.5, .sway = 0.35, .twist = 0.5, .list = 0.5, .turn = 0.4, .roll = 1., .swing = 0., .narrow = {true, 0.}, .crouch = 0.03, .strike = 0.2, .push = 0.6, .lands = {true, 3.}, .lean = 1., .hunch = 3., .nod = 34., .up = 2., .wander = 0.12, .fist = -0.4, .has_arms = true, .arms = {{82.f, 2.f, 0.92f, 12.f}, {80.f, -2.f, 0.92f, 12.f}}}},
};

Manner manner_of(Text word) {
    for (size_t i = 0; i < sizeof WORDS_OF / sizeof *WORDS_OF; i++) if (word.n == strlen(WORDS_OF[i].word) && !memcmp(word.p, WORDS_OF[i].word, word.n)) return WORDS_OF[i].is;
    return manner_NONE;
}
static bool says(RTextOpt t, const char *word) { return t.is && t.v.n == strlen(word) && !memcmp(t.v.p, word, t.v.n); }

Manner manner_by(const RWalk *w, double long_) {
    Manner m = w->style.is ? manner_of(w->style.v) : manner_NONE;
    bool before = says(w->stance, "carry"), shoulder = says(w->stance, "shoulder");
    // Thirty-five kilograms before it are much for a grown body, seventy over its shoulder; for a small one less.
    double k = long_ / 0.9, most = (before ? 35. : 70.) * (k * k * k), q;
    if (w->load.is) q = least(w->load.v / most, 1.5);
    else if (before) q = 0.35;
    else if (shoulder) q = 0.8;
    else return m;
    m.load = q;
    m.before = before;
    // Shorter steps, longer on both feet, softer knees; over each foot in turn, and hardly up between them.
    m.long_ *= 1. - 0.13 * q;
    m.stand = (RRealOpt){true, (m.stand.is ? m.stand.v : 0.62) + 0.035 * q};
    m.lift *= 1. - 0.25 * q;
    m.bob *= 1. - 0.25 * q;
    m.sway *= 1. + 0.55 * q;
    m.turn *= 1. - 0.4 * q;
    m.swing *= 1. - 0.3 * q;
    m.crouch += 0.022 * q;
    m.strike *= 1. - 0.35 * q;
    m.push *= 1. - 0.12 * q;
    m.narrow = (RRealOpt){true, (m.narrow.is ? m.narrow.v : 0.68) * (1. + 0.35 * q)};
    if (before) {
        // Leant back until it is over its feet with what it holds, that drawing its shoulders down.
        m.lean -= 8. * q; m.hunch -= 3.5 * q; m.nod += 7.5 * q; m.up -= 5. * q; m.fore += 6. * q;
    } else {
        // A pack is behind it all, and it goes under that; what lies on a shoulder is all but over its feet already.
        double under = shoulder ? 4. : 20.;
        m.lean += under * q; m.hunch += 5. * q; m.nod -= (1. + under * 0.9) * q; m.up += 2. * q;
    }
    return m;
}
