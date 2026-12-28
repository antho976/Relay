// The strips and pictures of a figure's hair as they lie on the shelf (fuzz_once.c has the rest of a figure). What is changed at random is now and
// then one that is well, as the part itself writes it.
#include "groom/cards.h"
#include "fuzz/fuzz.h"
static GroomCardsList strips(Mem *m) {
    GroomCardsList all = {0};
    GroomCards c = {.mat = "M_A_Hair", .size = 8, .drawings = 1, .said = {.kind = JSON_NULL}};
    GroomPiece p = {0};
    for (int i = 0; i < 3; i++) {
        PUSH(m, p.at, v3((float)i, 0.f, 0.f)); PUSH(m, p.up, v3(0.f, 0.f, 1.f)); PUSH(m, p.side, v3(1.f, 0.f, 0.f)); PUSH(m, p.uv, ((V2){{0.f, 0.f}})); PUSH(m, p.hang, (Hang){0});
        PUSH(m, p.open, 1.f); PUSH(m, p.tone, ((V4){{1.f, 1.f, 1.f, 1.f}}));
    }
    PUSH(m, p.tris, ((Tri){{0, 1, 2}}));
    PUSH(m, p.stir, ((GroomStirred){0, 1, {{0.f, 0.f, 0.f}}}));
    PUSH(m, c.lods, p);
    Bytes png = {0};
    bytes_put(m, &png, "PNG", 3);
    PUSH(m, c.files, ((GroomPic){GROOM_NORMAL, png}));
    PUSH(m, all, c);
    return all;
}
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) {
    if (!n || seed % 61 == 0) {
        Mem m;
        mem_open(&m);
        Bytes b = {0};
        const GroomCardsList c = strips(&m);
        groom_cards_pack(&m, &b, &c);
        if (b.n <= most_) { copy(p, b.p, b.n); n = b.n; }
        mem_close(&m);
        if (n && seed % 3) return n;
    }
    return LLVMFuzzerMutate(p, n, most_);
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    GroomCardsList c;
    const Bytes b = {(uint8_t *)(uintptr_t)p, n, n};
    if (n && groom_cards_unpack(&m, &b, &c)) for (size_t i = 0; i < c.n; i++) {
        const GroomCards *x = &c.p[i];
        fuzz_look(x->mat, strlen(x->mat));
        for (size_t k = 0; k < x->lods.n; k++) { LOOK(x->lods.p[k].at); LOOK(x->lods.p[k].tris); LOOK(x->lods.p[k].tone); }
        for (size_t k = 0; k < x->files.n; k++) LOOK(x->files.p[k].png);
    }
    mem_close(&m);
    return 0;
}
