// A packed picture (small/ktx.c): a .ktx2 at each of its sizes, and the same bytes as what Zstandard packed. What is changed at random is now and then one
// that is well, of each way there is, as the part itself writes it.
#include "fuzz/fuzz.h"
#include "small/in.h"
/// A picture of colours that go over into each other, an edge and some noise, packed.
static void well(Mem *m, unsigned seed, Bytes *out) {
    static const uint32_t SIDES[][2] = {{4, 4}, {8, 16}, {16, 16}, {32, 8}, {24, 24}, {48, 48}};
    static const int BLOCKS[] = {4, 5, 6, 8};
    SlimPic of = {.wide = SIDES[seed % 6][0], .high = SIDES[seed % 6][1]};
    for (uint32_t y = 0; y < of.high; y++) for (uint32_t x = 0; x < of.wide; x++) {
        const uint32_t noise = (x * 7919u + y * 104729u + seed) * 2654435761u >> 27;
        const uint8_t px[4] = {(uint8_t)(x * 5 + noise), (uint8_t)(y * 5), x > y ? 200 : 40, (uint8_t)(255 - noise * (seed / 6 % 3))};
        for (int k = 0; k < 4; k++) PUSH(m, of.px, px[k]);
    }
    const SlimAsk ask = {.how = (SlimHow)(seed / 18 % 3), .is = (SlimIs)(seed / 54 % 3), .fine = 1 + (int)(seed / 162 % 100), .side = BLOCKS[seed / 7 % 4], .clear = seed / 11 % 2, .one = seed / 13 % 2, .threads = 1};
    if (slim_ktx(m, &of, &ask, out)) *out = (Bytes){0};
    // By itself, too, what Zstandard packs.
    if (seed % 17 == 0) { Bytes o = {0}; slim_squeeze(m, of.px.p, of.px.n, &o); *out = o; }
}
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) {
    if (!n || seed % 61 == 0) {
        Mem m;
        mem_open(&m);
        Bytes b = {0};
        well(&m, seed / 61, &b);
        if (b.n && b.n <= most_) { copy(p, b.p, b.n); n = b.n; }
        mem_close(&m);
        if (n && seed % 3) return n;
    }
    return LLVMFuzzerMutate(p, n, most_);
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    for (uint32_t level = 0; level < 3; level++) {
        Mem m;
        mem_open(&m);
        SlimPic o = {0};
        SlimTold told = {0};
        const char *why = slim_unktx(&m, p, n, level, &o, &told);
        if (why) { if (!*why) give_up("refused without a reason"); }
        else { if (o.px.n != (size_t)o.wide * o.high * 4 || !o.px.n) give_up("not as many pixels as it says"); LOOK(o.px); }
        mem_close(&m);
    }
    Mem m;
    mem_open(&m);
    Bytes out = {0};
    if (!slim_unsqueeze(&m, p, n, (size_t)1 << 20, &out)) LOOK(out);
    mem_close(&m);
    return 0;
}
