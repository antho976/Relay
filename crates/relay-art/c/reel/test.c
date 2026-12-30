// Pictures of clips, by themselves for the checkers, on bodies of over/dressed.h:
//   test strips <n>   n strips of all kinds, sound and spoilt        test shared   the same from many threads at once
// run: strips 40
// threads: shared
#include "over/dressed.h"
#include "reel/reel.h"

static uint64_t strip(uint32_t seed, size_t *drawn, unsigned threads) {
    static const char *const VIEWS[12] = {"front", "side", "top", "solid", "back", "45", "60/-30", "", "/", "nan/inf", "-1e30/200", " 3 / 4 "};
    Mem m;
    mem_open(&m);
    Trial own = {.s = mixed(seed, 9), .bad = seed % 3 == 2, .m = &m, .sum = 14695981039346656037u}, *t = &own;
    Figure f = trial_dressed(t);
    turn(t);
    Clip c = trial_moved(t, &f, any(t, 9) ? 1 + any(t, 12) : 0);
    if (any(t, 3) == 0) { Mesh box = trial_box(&m, v3(.4f, 0.f, .3f), v3(.1f, .1f, .3f)); size_t cap = 0; Stage *s = mem_grow(&m, NULL, &cap, 1, sizeof *s); *s = (Stage){.floored = true}; stage_put(&m, s, "box", &box, false); c.stage = s; c.things = 1; }
    ReelAsk a = {.paint = (ReelPaint)any(t, 3), .cell = 24 + any(t, 60), .follow = any(t, 2), .onion = any(t, 4) == 0, .close = any(t, 4) == 0, .near = any(t, (uint32_t)f.joints.n), .reach = any(t, 2) ? (float)odd(t, .3) : 0.f, .open = any(t, 5) ? 0.f : .03f};
    for (int k = 0; k < 2; k++) { turn(t); ReelSight v; if (reel_sight(VIEWS[any(t, 12)], &v)) PUSH(&m, a.views, v); else words(t, "no"); }
    for (uint32_t k = any(t, 4); k--;) { turn(t); PUSH(&m, a.times, (float)odd(t, real(t) * .5)); }
    for (uint32_t k = any(t, 3); k--;) { turn(t); PUSH(&m, a.trails, any(t, (uint32_t)f.joints.n)); if (any(t, 2)) PUSH(&m, a.tips, ((ReelTip){any(t, 2), any(t, (uint32_t)f.joints.n), v3(.1f, 0.f, .2f), !any(t, 3)})); }
    if (a.tips.n > a.trails.n) a.tips.n = a.trails.n;
    Ats only = {0};
    for (size_t j = 0; j < f.joints.n; j += 3) PUSH(&m, only, j);
    if (any(t, 4) == 0) a.only = &only;
    ViewSheet s = reel_strip(&m, &f, any(t, 8) ? &c : NULL, &a, threads);
    put(t, s.rgba.p, s.rgba.n);
    put(t, &s.wide, 4);
    put(t, &s.high, 4);
    *drawn += s.rgba.n / 4;
    uint64_t sum = own.sum;
    mem_close(&m);
    return sum;
}
typedef struct { uint64_t sum[8]; size_t drawn[8]; } Shared;
static void some(void *of, size_t from, size_t to) { Shared *s = of; for (size_t i = from; i < to; i++) s->sum[i] = strip((uint32_t)i, &s->drawn[i], 1); }
int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "shared")) {
        Shared a = {0};
        share(8, 1, 3, some, &a);
        for (uint32_t i = 0; i < 8; i++) { size_t w = 0; if (strip(i, &w, 3) != a.sum[i]) { printf("%u is not the same from many threads\n", i); return 1; } }
        printf("8 the same\n");
        return 0;
    }
    uint64_t sum = 0;
    size_t drawn = 0, n = argc > 2 ? strtoul(argv[2], NULL, 10) : 10;
    for (uint32_t i = 0; i < n; i++) sum = sum * 31 + strip(i, &drawn, 1);
    printf("%zu strips, %zu pixels, %016lx\n", n, drawn, sum);
    return drawn ? 0 : 1;
}
