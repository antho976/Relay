// How a .glb is changed at random: by its text and its numbers each on their own, with the lengths put right again. Changed as mere bytes it is
// "cut short" nearly every time, and nothing behind that is ever reached.
#pragma once
#include "fuzz/fuzz_nest.h"

static uint32_t glb_word(const uint8_t *p) { uint32_t x; memcpy(&x, p, 4); return x; }
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) {
    if (n < 28 || memcmp(p, "glTF", 4) || seed % 16 == 0) return LLVMFuzzerMutate(p, n, most_);
    size_t long_ = glb_word(p + 12);
    if (!long_ || long_ > n - 28) return LLVMFuzzerMutate(p, n, most_);
    unsigned dice = seed;
    Mem m;
    mem_open(&m);
    Bytes text = {0}, bin = {0}, out = {0};
    bytes_put(&m, &text, p + 20, long_);
    bytes_put(&m, &bin, p + 28 + long_, n - 28 - long_);
    while (text.n > 1 && text.p[text.n - 1] == ' ') text.n--;
    for (unsigned times = 1 + nest_next(&dice) % 3; times; times--) switch (nest_next(&dice) % 8) {
        case 0: case 1: case 2: nest_number(&m, &text, &dice); break;
        case 3: case 4: nest_moved(&m, &text, &dice); break;
        case 5: {
            const size_t had = bin.n, room = had + 64;
            SIZED(&m, bin, room);
            bin.n = LLVMFuzzerMutate(bin.p, had, room);
            break;
        }
        default: {
            const size_t had = text.n, room = had + 256;
            SIZED(&m, text, room);
            text.n = LLVMFuzzerMutate(text.p, had, room);
            if (!text.n) PUSH(&m, text, ' ');
        }
    }
    while (text.n % 4) PUSH(&m, text, ' ');
    while (bin.n % 4) PUSH(&m, bin, 0);
    bytes_put(&m, &out, "glTF", 4);
    bytes_u32(&m, &out, 2);
    bytes_u32(&m, &out, (uint32_t)(28 + text.n + bin.n));
    bytes_u32(&m, &out, (uint32_t)text.n);
    bytes_put(&m, &out, "JSON", 4);
    bytes_put(&m, &out, text.p, text.n);
    bytes_u32(&m, &out, (uint32_t)bin.n);
    bytes_put(&m, &out, "BIN", 4);
    bytes_put(&m, &out, bin.p, bin.n);
    n = out.n <= most_ ? out.n : 0;
    copy(p, out.p, n);
    mem_close(&m);
    return n ? n : LLVMFuzzerMutate(p, 28, most_);
}
