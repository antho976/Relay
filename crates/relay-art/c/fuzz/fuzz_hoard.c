// The small pieces of a figure as they lie in a hoard: the whole of it, how something swung through a clip, moves of points, what was seen of a
// pose, scraps. The first byte says which. What is changed at random is now and then one that is well.
#include "dress/swept.h"
#include "flex/flex.h"
#include "fuzz/fuzz.h"

enum { POINTS = 3, FRAMES = 2, FACES = 21 };
static void well(Mem *m, uint8_t which, Bytes *to) {
    const uint8_t yes = 1;
    const float far = 0.5f;
    if (which == 0) {
        Hoard h;
        hoard_open(&h, (Bytes){0});
        for (uint32_t i = 0; i < 3; i++) { HoardAsk a = hoard_ask("one"); HOARD_ONE(&a, i); const HoardKey key = hoard_key(&a); Bytes b = {0}; for (uint32_t k = 0; k < i; k++) SHELF_ONE(m, &b, k); hoard_keep(&h, &key, &b); }
        hoard_fill(m, to, &h);
        hoard_close(&h);
    } else if (which == 1) {
        SHELF_ONE(m, to, yes); SHELF_ONE(m, to, far); SHELF_ONE(m, to, far);
        for (int i = 0; i < FRAMES; i++) { V3s x = {0}; for (int k = 0; k < POINTS; k++) PUSH(m, x, v3(0.f, 1.f, 2.f)); SHELF_LIST(m, to, x); }
        for (int i = 0; i < FRAMES; i++) { Floats x = {0}; for (int k = 0; k < POINTS; k++) PUSH(m, x, 1.f); SHELF_LIST(m, to, x); }
    } else if (which == 2) {
        MoveList l = {0};
        for (uint32_t i = 0; i < POINTS; i++) PUSH(m, l, (Move){i, v3(0.f, 0.f, 1.f)});
        SHELF_ONE(m, to, yes); SHELF_LIST(m, to, l);
    } else if (which == 3) {
        Floats some = {0};
        PUSH(m, some, 1.f); PUSH(m, some, 2.f);
        SHELF_ONE(m, to, far); SHELF_LIST(m, to, some);
        for (int k = 0; k < 2; k++) { Bytes on = {0}, is = {0}; for (int i = 0; i < FACES / 8 + 1; i++) PUSH(m, on, i ? 0 : 5); PUSH(m, is, 0); PUSH(m, is, 255); PUSH(m, is, 1); PUSH(m, is, 0); SHELF_LIST(m, to, on); SHELF_LIST(m, to, is); }
    } else {
        Ids layers = {0};
        V3s at = {0};
        PUSH(m, layers, 1u); PUSH(m, at, v3(0.f, 1.f, 2.f));
        SHELF_LIST(m, to, layers); SHELF_LIST(m, to, at);
    }
}
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) {
    if (!n || seed % 61 == 0) {
        Mem m;
        mem_open(&m);
        Bytes b = {0};
        const uint8_t which = (uint8_t)(seed / 61 % 5);
        bytes_put(&m, &b, &which, 1);
        well(&m, which, &b);
        if (b.n <= most_) { copy(p, b.p, b.n); n = b.n; }
        mem_close(&m);
        if (n && seed % 3) return n;
    }
    return LLVMFuzzerMutate(p, n, most_);
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (!n) return 0;
    Mem mem, *m = &mem;
    mem_open(m);
    const ShelfRead r = {p + 1, n - 1};
    switch (p[0] % 5) {
    case 0: {
        Hoard h;
        ShelfRead is;
        Bytes all = {0};
        hoard_open(&h, (Bytes){(uint8_t *)(uintptr_t)r.p, r.n, r.n});
        for (size_t i = 0; i < h.all.n; i++) { const HoardKey key = h.all.p[i].key; if (!hoard_had(&h, &key, &is)) give_up("what is there is not found"); fuzz_look(is.p, is.n); }
        hoard_fill(m, &all, &h);
        if (all.n > r.n || hoard_grew(&h)) give_up("more than there was");
        LOOK(all);
        hoard_close(&h);
        break;
    }
    case 1: {
        SweptRun o = {0};
        const bool rope = n % 2;
        if (swept_kept(m, r, POINTS, FRAMES, rope, &o)) { if (o.at.n != FRAMES || o.counts.n != (rope ? 0 : FRAMES)) give_up("not what was asked for"); for (size_t i = 0; i < o.at.n; i++) LOOK(o.at.p[i]); for (size_t i = 0; i < o.counts.n; i++) LOOK(o.counts.p[i]); }
        break;
    }
    case 2: {
        MoveList l;
        bool better;
        if (flex_moves_kept(m, r, POINTS, &better, &l)) for (size_t i = 0; i < l.n; i++) if (l.p[i].v >= POINTS) give_up("a point that is not there");
        break;
    }
    case 3: {
        Floats came = {0}, shown = {0};
        float through;
        SIZED(m, came, FACES);
        SIZED(m, shown, FACES);
        if (flex_told_kept(m, r, &through, came, shown)) { LOOK(came); LOOK(shown); fuzz_look(&through, sizeof through); }
        break;
    }
    default: {
        Ids layers;
        V3s at;
        if (flex_scraps_kept(m, r, &layers, &at)) { LOOK(layers); LOOK(at); }
    }
    }
    mem_close(m);
    return 0;
}
