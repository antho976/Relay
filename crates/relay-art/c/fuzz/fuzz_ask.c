// What a picture is asked for with, or a set of them: JSON, read as `render` does, and its lamps and world.
#include "fuzz/fuzz_nest.h"
#include "ask/ask.h"
#include "sheet2d/deck.h"
/// A text of it, quotes and all, becomes another that stands elsewhere.
static void nest_said(Mem *m, Bytes *t, unsigned *seed) {
    size_t at[2], end[2];
    for (int i = 0; i < 2; i++) {
        size_t a = nest_next(seed) % t->n;
        while (a < t->n && t->p[a] != '"') a++;
        size_t e = a + 1;
        while (e < t->n && t->p[e] != '"') e++;
        if (e >= t->n) return;
        at[i] = a; end[i] = e + 1;
    }
    nest_put(m, t, at[0], end[0] - at[0], t->p + at[1], end[1] - at[1]);
}
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) {
    if (n < 2 || seed % 3 == 0) return LLVMFuzzerMutate(p, n, most_);
    unsigned dice = seed;
    Mem m;
    mem_open(&m);
    Bytes t = {0};
    bytes_put(&m, &t, p, n);
    for (unsigned times = 1 + nest_next(&dice) % 3; times; times--) switch (nest_next(&dice) % 5) {
        case 0: case 1: nest_number(&m, &t, &dice); break;
        case 2: case 3: nest_moved(&m, &t, &dice); break;
        default: nest_said(&m, &t, &dice);
    }
    const size_t to = t.n <= most_ ? t.n : 0;
    copy(p, t.p, to);
    mem_close(&m);
    return to ? to : LLVMFuzzerMutate(p, n, most_);
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    Json j;
    JsonWrong w;
    StarRules r = star_rules();
    if (json_read(&m, p, n, &j, &w)) {
        Star *s = star_open(&m, &r);
        Ask a;
        if (ask_read(s, &j, &a)) {
            Lamps lamps = {0};
            World world;
            ask_lights(&m, &a.light, v3(0.f, 0.f, 0.f), 1.f, v3(0.f, -1.f, 0.f), &lamps, &world);
            for (size_t i = 0; i < a.lights.n; i++) (void)ask_light(&a.lights.p[i], v3(0.f, 0.f, 0.f));
            if (a.has_env && a.env.kind != ENV_FILE) (void)ask_world(&m, &a.env);
        } else if (!star_wrong(s)->why.n) give_up("refused without a reason");
        // The same as a set of pictures; what is left of it is an ask of one.
        Star *z = star_open(&m, &r);
        DeckAsk d;
        Json rest;
        if (json_get(&j, "set")->kind != JSON_NULL) { if (!deck_read(z, &j, &d, &rest)) { if (!star_wrong(z)->why.n) give_up("a set refused without a reason"); } else if (json_get(&rest, "set")->kind != JSON_NULL) give_up("a set in a set"); }
    }
    mem_close(&m);
    return 0;
}
