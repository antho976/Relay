// A head of hair as it lies on the shelf (fuzz_kept.c has the first kinds). What is changed at random is now and then one that is well, as the part
// itself writes it.
#include "groom/near.h"
#include "fuzz/fuzz.h"
static Groom hair(Mem *m) {
    Groom g = {.kind = "fur", .mat = "Hair", .seed = 3, .cm = .01f, .n = 1, .wind = {{1.f, 0.f, 0.f}}, .has_room = true};
    g.style = (RStyle){0};
    for (int i = 0; i < 4; i++) { PUSH(m, g.guides, v3(0.f, 0.f, (float)i)); PUSH(m, g.ground, ((V4){{0.f, 0.f, 1.f, 0.f}})); }
    PUSH(m, g.hang, (Hang){0});
    PUSH(m, g.roots, ((GroomRoot){.at = {{0.f, 0.f, 0.f}}, .w = {1.f}, .long_ = 1.f, .wide = 1.f}));
    PUSH(m, g.tones, v3(1.f, 1.f, 1.f));
    return g;
}
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) {
    if (!n || seed % 61 == 0) {
        Mem m;
        mem_open(&m);
        Bytes b = {0};
        const Groom g = hair(&m);
        groom_near_pack(&m, &b, &g);
        if (b.n <= most_) { copy(p, b.p, b.n); n = b.n; }
        mem_close(&m);
        if (n && seed % 3) return n;
    }
    return LLVMFuzzerMutate(p, n, most_);
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    Groom *g;
    const Bytes b = {(uint8_t *)(uintptr_t)p, n, n};
    if (n && groom_near_unpack(&m, &b, &g)) { LOOK(g->guides); LOOK(g->hang); LOOK(g->tones); fuzz_look(g->kind, strlen(g->kind)); }
    mem_close(&m);
    return 0;
}
