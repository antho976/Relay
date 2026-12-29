// A raised land as it lies on the shelf (fuzz_kept.c has the first kinds). What is changed at random is now and then one that is well, as the part itself writes it.
#include "road/road.h"
#include "world/course.h"
#include "fuzz/fuzz.h"
/// A land of two places a side, with one stream, a pond, a fall's foot and a stone.
static Ground land(Mem *m) {
    Ground g = {.n = 2, .step = 1.f, .lake = true, .level = .5f};
    Floats *all[] = {&g.h, &g.flow, &g.soil, &g.rock, &g.wet, &g.way};
    for (int i = 0; i < 6; i++) for (int k = 0; k < 4; k++) PUSH(m, *all[i], (float)(i + k) / 8.f);
    Course c = {.step = 1.f, .ragged = .1f, .seed = 3, .first = .4f, .gentle = .01f, .width = .5f};
    for (int k = 0; k < 2; k++) { PUSH(m, c.p, ((V2){{(float)k, 0.f}})); PUSH(m, c.z, .5f - (float)k / 4.f); PUSH(m, c.half, .2f); }
    PUSH(m, c.leaps, ((Leap){.5f, .1f, .2f}));
    PUSH(m, g.lines, c);
    Still pond = {.at = {{0.f, 0.f, .3f}}};
    for (int k = 0; k < 8; k++) PUSH(m, pond.rim, .4f);
    PUSH(m, g.stills, pond);
    PUSH(m, g.feet, ((Splash){{{1.f, 0.f, 0.f}}, .2f, .2f}));
    PUSH(m, g.stones, ((Boulder){{{.5f, 0.f, 0.f}}, {{.1f, .1f, .1f}}, 1.f, .1f, 2}));
    // Two ways that meet at a knot, one of them over a bridge, and a square at the end of the other.
    for (uint32_t k = 0; k < 2; k++) {
        RoadWay w = {.step = 1.f, .half = .3f, .walk = .1f, .is = k ? ROAD_PATH : ROAD_STREET, .bridge = ROAD_WOOD, .knot = {0, k ? 1 : -1}, .cut = {.2f, .1f}};
        for (int i = 0; i < 3; i++) { PUSH(m, w.p, uv2((float)i * (k ? 1.f : -1.f), 0.f)); PUSH(m, w.z, .5f); PUSH(m, w.bank, 0.f); }
        if (!k) PUSH(m, w.over, ((RoadSpan){.5f, 1.5f}));
        PUSH(m, g.roads.ways, w);
    }
    RoadKnot a = {.at = {{0.f, 0.f, .5f}}, .is = ROAD_STREET}, b = {.at = {{2.f, 0.f, .5f}}, .is = ROAD_SQUARE, .half = 3.f};
    PUSH(m, a.arms, 0); PUSH(m, a.arms, 2); PUSH(m, b.arms, 3);
    PUSH(m, b.rim, uv2(1.5f, -.5f)); PUSH(m, b.rim, uv2(2.5f, -.5f)); PUSH(m, b.rim, uv2(2.f, .5f));
    PUSH(m, g.roads.knots, a); PUSH(m, g.roads.knots, b);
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
        for (size_t i = 0; i < g.roads.ways.n; i++) {
            const RoadWay *w = &g.roads.ways.p[i]; float s, x;
            LOOK(w->p); LOOK(w->z); LOOK(w->bank); LOOK(w->over);
            (void)lane_at(w, (double)lane_long(w) / 2., 1., 0.); (void)lane_over(w, 1.f); (void)lane_edge(w);
            if (w->p.n < 1000) lane_seen(w, uv2(0.f, 0.f), &s, &x);
        }
        for (size_t i = 0; i < g.roads.knots.n && i < 100; i++) { const RoadKnot *k = &g.roads.knots.p[i]; LOOK(k->arms); LOOK(k->rim); if (k->arms.n < 100) (void)lane_holds(lane_rim(&m, &g.roads, i, true), 0.f, 0.f); }
        // And asked as the water's own surface asks it.
        for (size_t i = 0; i < g.lines.n; i++) for (int k = -1; k < 4; k++) {
            const Course *c = &g.lines.p[i];
            const float s = brook_long(c) * (float)k / 2.f;
            const V2 q = brook_across(c, s, brook_half(c, s));
            const float z = brook_high(c, s) + brook_shift(c, q) + brook_flat(c, s, brook_after(c, s));
            fuzz_look(&z, sizeof z);
        }
        for (size_t i = 0; i < g.stills.n; i++) for (int k = -2; k < 9; k++) { const float r = still_out(&g.stills.p[i], (float)k); fuzz_look(&r, sizeof r); }
        for (int k = 0; k < 9; k++) { const float z = terra_at(&g, (double)(k % 3 - 1), (double)(k / 3 - 1)); fuzz_look(&z, sizeof z); }
        // As a place asks how far each spot is from water and way (place/lay.c).
        if (g.lines.n || g.stills.n || g.lake) { const Floats wet = brook_off(&m, g.wet, g.n, g.step), way = brook_off(&m, g.way, g.n, g.step); LOOK(wet); LOOK(way); }
        // What was read is written as it was: all of it was understood.
        Bytes again = {0};
        terra_pack(&m, &again, &g);
        if (again.n != n) give_up("a land read back is not as long as it was");
    }
    mem_close(&m);
    return 0;
}
