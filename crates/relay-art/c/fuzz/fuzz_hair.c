// A head of hair as it lies on the shelf (fuzz_kept.c has the first kinds). What is changed at random is now and then one that is well, as the part
// itself writes it.
#include "groom/near.h"
#include "fuzz/fuzz.h"
#define ZEROED(m, list, want) do { SIZED(m, list, want); memset((list).p, 0, (list).n * sizeof *(list).p); } while (0)
/// `more`: a head's, with all that such hair may have.
static Groom hair(Mem *m, bool more) {
    Groom g = {.kind = "fur", .mat = "Hair", .seed = 3, .cm = .01f, .n = 4, .wind = {{1.f, 0.f, 0.f}}, .has_room = true};
    g.style = (RStyle){0};
    for (int i = 0; i < 4; i++) { PUSH(m, g.guides, v3(0.f, 0.f, (float)i)); PUSH(m, g.ground, ((V4){{0.f, 0.f, 1.f, 0.f}})); }
    for (int i = 0; i < 4; i++) { PUSH(m, g.hang, (Hang){0}); PUSH(m, g.roof, 1.f); }
    PUSH(m, g.free, 1.f);
    ZEROED(m, g.tie, 1); ZEROED(m, g.side, 1);
    PUSH(m, g.roots, ((GroomRoot){.at = {{0.f, 0.f, 0.f}}, .w = {1.f}, .long_ = 1.f, .wide = 1.f}));
    PUSH(m, g.tones, v3(1.f, 1.f, 1.f));
    if (!more) return g;
    static GroomCap cap;
    GroomShape lid = {.shape = 1};
    cap = (GroomCap){.mid = {{0.f, 0.f, 1.f}}};
    PUSH(m, cap.at, v3(0.f, 0.f, 0.f)); PUSH(m, cap.up, v3(0.f, 0.f, 1.f)); PUSH(m, cap.much, 1.f); PUSH(m, cap.hang, (Hang){0}); PUSH(m, cap.tris, (Tri){{0, 0, 0}});
    ZEROED(m, lid.by, 1);
    PUSH(m, g.stir, lid);
    for (int k = 0; k < 2; k++) PUSH(m, g.locks[k], g.roots.p[0]);
    g.cap = &cap; g.tris = (RU32Opt){true, 400}; g.swings = true; g.float_ = true; g.varied = true;
    return g;
}
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) {
    if (!n || seed % 61 == 0) {
        Mem m;
        mem_open(&m);
        Bytes b = {0};
        const Groom g = hair(&m, seed / 61 % 2);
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
    if (n && groom_near_unpack(&m, &b, &g)) { LOOK(g->guides); LOOK(g->hang); LOOK(g->tones); if (g->cap) { LOOK(g->cap->at); LOOK(g->cap->tris); } for (size_t i = 0; i < g->stir.n; i++) LOOK(g->stir.p[i].by); fuzz_look(g->kind, strlen(g->kind)); }
    mem_close(&m);
    return 0;
}
