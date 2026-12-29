#include "live/live.h"

const char *const live_WORDS[LIVE_HOWS] = {"", "blink", "strobe", "pulse", "flicker", "steps"};
LiveHow live_how(const char *p, size_t n) {
    for (int i = 1; i < LIVE_HOWS; i++) if (strlen(live_WORDS[i]) == n && !memcmp(live_WORDS[i], p, n)) return (LiveHow)i;
    return LIVE_NONE;
}
float live_every(LiveHow how) { return how == LIVE_FLICKER ? 3.f : how == LIVE_PULSE ? 2.f : 1.f; }

/// 0 to 1, another for each number: the same rule as in relay_art_live.gdshader, where whole numbers are dear.
static double luck(double n) { double x = sin(n * 12.9898) * 43758.5453; return x - floor(x); }
float live_now(const Live *l, double t) {
    if (l->how == LIVE_NONE || !(l->every > 0.f) || !isfinite(l->every)) return 1.f;
    double x = (t + (double)l->late) / (double)l->every;
    if (!isfinite(x)) return 1.f;
    const double turn = floor(x);
    x -= turn;
    switch (l->how) {
        case LIVE_BLINK: return x < .5 ? 1.f : 0.f;
        case LIVE_STROBE: return x < .1 || (x >= .2 && x < .3) ? 1.f : 0.f;
        case LIVE_PULSE: return (float)(.6 + .4 * cos(x * 6.283185307179586));
        case LIVE_FLICKER: {
            // A tube that will not last: steady with a hum, and in each round a bad moment somewhere of a few short failings.
            const double from = .25 + .45 * luck(turn - 64. * floor(turn / 64.) + 1.), cell = floor((x - from) * 40.);
            if (cell < 0. || cell >= 10.) return (float)(.96 + .04 * cos(x * (double)l->every * 60.));
            const double k = luck(cell + 17. * (turn - 64. * floor(turn / 64.)) + 5.);
            return k < .45 ? .08f : k < .7 ? .5f : 1.f;
        }
        case LIVE_STEPS: {
            const double s = x * (double)l->every;
            // Before the first of them it is as the last one left it.
            float much = l->n ? l->much[l->n - 1] : 1.f;
            for (uint32_t i = 0; i < l->n && i < LIVE_MOST; i++) if (s >= (double)l->at[i] - 1e-6) much = l->much[i];
            return much;
        }
        default: return 1.f;
    }
}
