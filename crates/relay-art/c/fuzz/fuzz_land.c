// A raised land as it lies on the shelf (fuzz_kept.c has the first kinds). What is changed at random is now and then one that is well, as the part itself writes it.
#include "world/course.h"
#include "fuzz/fuzz.h"
/// A land of two places a side, with one stream, a pond, a fall's foot and a stone.
static Ground land(Mem *m) {
    Ground g = {.n = 2, .step = 1.f, .lake = true, .level = .5f};
    Floats *all[] = {&g.h, &g.flow, &g.soil, &g.rock, &g.wet};       // no way on it
    for (int i = 0; i < 5; i++) for (int k = 0; k < 4; k++) PUSH(m, *all[i], (float)(i + k) / 8.f);
    Course c = {.step = 1.f, .ragged = .1f, .seed = 3, .first = .4f, .gentle = .01f, .width = .5f};
    for (int k = 0; k < 2; k++) { PUSH(m, c.p, ((V2){{(float)k, 0.f}})); PUSH(m, c.z, .5f - (float)k / 4.f); PUSH(m, c.half, .2f); }
    PUSH(m, c.leaps, ((Leap){.5f, .1f, .2f}));
    PUSH(m, g.lines, c);
    Still pond = {.at = {{0.f, 0.f, .3f}}};
    for (int k = 0; k < 8; k++) PUSH(m, pond.rim, .4f);
    PUSH(m, g.stills, pond);
    PUSH(m, g.feet, ((Splash){{{1.f, 0.f, 0.f}}, .2f, .2f}));
    PUSH(m, g.stones, ((Boulder){{{.5f, 0.f, 0.f}}, {{.1f, .1f, .1f}}, 1.f, .1f, 2}));
    return g;
}
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) {
    if (!n || seed % 61 == 0) {
        Mem m;
        mem_open(&m);
        Bytes b = {0};
        const Ground g = land(&m);
        terra_pack(&m, &b, &g);
        if (b.n <= most_) { copy(p, b.p, b.n); n = b.n; }
        mem_close(&m);
        if (n && seed % 3) return n;
    }
    return LLVMFuzzerMutate(p, n, most_);
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    Ground g;
    if (terra_unpack(&m, &(ShelfRead){p, n}, &g)) {
        LOOK(g.h); LOOK(g.flow); LOOK(g.soil); LOOK(g.rock); LOOK(g.wet); LOOK(g.way); LOOK(g.feet);
        for (size_t i = 0; i < g.lines.n; i++) { const Course *c = &g.lines.p[i]; LOOK(c->p); LOOK(c->z); LOOK(c->half); LOOK(c->leaps); }
        for (size_t i = 0; i < g.stills.n; i++) LOOK(g.stills.p[i].rim);
        // What was read is written as it was: all of it was understood.
        Bytes again = {0};
        terra_pack(&m, &again, &g);
        if (again.n != n) give_up("a land read back is not as long as it was");
    }
    mem_close(&m);
    return 0;
}
