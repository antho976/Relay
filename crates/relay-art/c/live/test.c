// Light that changes as time goes, by itself for the checkers (check.sh).
//   test words          each of its words read and nothing else, what a round of each looks like, and that steps go as they are said
//   test odd <n>        n of them of numbers nobody would say: never brighter than what it may be, and always a number
// run: words
// run: odd 20000
#include <stdio.h>
#include <stdlib.h>
#include "live/live.h"

#define SAY(...) do { printf(__VA_ARGS__); fflush(stdout); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }

static void words(void) {
    for (int i = 1; i < LIVE_HOWS; i++) if (live_how(live_WORDS[i], strlen(live_WORDS[i])) != (LiveHow)i) SAY("%s is not known\n", live_WORDS[i]);
    if (live_how("", 0) || live_how("blin", 4) || live_how("blinks", 6)) SAY("a word that is none is taken\n");
    const Live none = {.how = LIVE_NONE, .every = 1.f};
    if (live_now(&none, 3.3) != 1.f) SAY("what does not change does\n");
    for (int i = 1; i < LIVE_STEPS; i++) {
        const Live l = {.how = (LiveHow)i, .every = 2.f};
        float low = 9.f, high = -9.f, sum = 0.f;
        for (int k = 0; k < 4000; k++) { const float a = live_now(&l, k * .005); low = leastf(low, a); high = mostf(high, a); sum += a / 4000.f; }
        if (live_now(&l, 0.) < .95f) SAY("%s is off at its start: %g\n", live_WORDS[i], (double)live_now(&l, 0.));
        if (high > 1.001f || high < .99f || low > .25f || low < 0.f) SAY("%s goes from %g to %g\n", live_WORDS[i], (double)low, (double)high);
        if (i == LIVE_FLICKER && sum < .8f) SAY("a tube that flickers is out too long: %g\n", (double)sum);
        printf("%s %.2f to %.2f, %.2f\n", live_WORDS[i], (double)low, (double)high, (double)sum);
        // Half a round late it is where the other will be half a round on, and a round of its own swings the same again.
        const Live late = {.how = (LiveHow)i, .every = 2.f, .late = 1.f};
        for (int k = 0; k < 40; k++) if (fabsf(live_now(&late, k * .26) - live_now(&l, k * .26 + 1.)) > 1e-4f) SAY("%s: late is not later\n", live_WORDS[i]);
    }
    const Live s = {.how = LIVE_STEPS, .every = 4.f, .n = 3, .at = {.5f, 1.f, 3.f}, .much = {1.f, 0.f, 2.f}};
    static const float AT[][2] = {{0.f, 2.f}, {.6f, 1.f}, {1.f, 0.f}, {2.9f, 0.f}, {3.f, 2.f}, {4.f, 2.f}, {4.6f, 1.f}, {41.f, 0.f}};
    for (size_t i = 0; i < sizeof AT / sizeof *AT; i++) if (live_now(&s, (double)AT[i][0]) != AT[i][1]) SAY("at %g it is %g\n", (double)AT[i][0], (double)live_now(&s, (double)AT[i][0]));
}
static void odd(uint32_t n) {
    static const float OF[] = {0.f, -1.f, 1e-30f, 1e30f, INFINITY, -INFINITY, NAN, .05f, 600.f, 3.f};
    uint32_t s = 7;
    for (uint32_t i = 0; i < n; i++) {
        Live l = {.how = (LiveHow)(next(&s) % LIVE_HOWS), .every = OF[next(&s) % 10], .late = OF[next(&s) % 10], .n = next(&s) % (LIVE_MOST + 1)};
        for (uint32_t k = 0; k < l.n; k++) { l.at[k] = (float)k * .5f; l.much[k] = (float)(next(&s) % 11); }
        const float is = live_now(&l, (double)OF[next(&s) % 10] * (double)(next(&s) % 1000));
        if (!(is >= 0.f && is <= 10.f)) SAY("%u: %g\n", i, (double)is);
    }
}
int main(int argc, char **argv) {
    if (argc > 2 && !strcmp(argv[1], "odd")) odd((uint32_t)atoi(argv[2])); else words();
    printf("good\n");
    return 0;
}
