// Codes of as many bits as a thing is rare (Huffman's), the first bit of each lowest, as ETC1S files have them.
#include <stdlib.h>
#include "small/in.h"

void slim_end(SlimOut *o) { if (o->have) slim_put(o, 0, 8 - o->have); }

typedef struct { uint64_t often; uint32_t what; } Rare;
static int by_often(const void *a, const void *b) {
    const Rare *x = a, *y = b;
    return x->often != y->often ? (x->often < y->often ? -1 : 1) : x->what < y->what ? -1 : x->what > y->what;
}
bool slim_bits(Mem *m, SlimCode *c) {
    uint32_t many[17] = {0}, next[17] = {0}, room = 0, used = 0;
    for (size_t i = 0; i < c->len.n; i++) { if (c->len.p[i] > 16) return false; many[c->len.p[i]]++; used += c->len.p[i] > 0; }
    for (unsigned l = 1; l <= 16; l++) { next[l] = l == 1 ? 0 : (next[l - 1] + (l > 1 ? many[l - 1] : 0)) << 1; room += many[l] << (16 - l); }
    if (room > 65536 || (room != 65536 && used > 1)) return false;
    SIZED(m, c->bits, c->len.n);
    for (size_t i = 0; i < c->len.n; i++) {
        const unsigned l = c->len.p[i];
        uint32_t x = l ? next[l]++ : 0, back = 0;
        for (unsigned k = 0; k < l; k++, x >>= 1) back = back << 1 | (x & 1);
        c->bits.p[i] = (uint16_t)back;
    }
    return true;
}
void slim_code(Mem *m, Ids often, unsigned most, SlimCode *out) {
    Mem own;
    mem_open(&own);
    LIST(Rare, Rares);
    Rares by = {0};
    Ids up = {0};
    *out = (SlimCode){0};
    SIZED(m, out->len, often.n);
    memset(out->len.p, 0, often.n);
    for (size_t i = 0; i < often.n; i++) if (often.p[i]) PUSH(&own, by, ((Rare){often.p[i], (uint32_t)i}));
    if (!by.n && often.n) PUSH(&own, by, ((Rare){1, 0}));
    if (!by.n) { mem_close(&own); return; }
    qsort(by.p, by.n, sizeof *by.p, by_often);
    const size_t n = by.n;
    if (n == 1) out->len.p[by.p[0].what] = 1;
    // The two rarest become one that is as often as both: again and again; how deep each lies then is how long it is.
    while (n > 1) {
        LIST(uint64_t, Longs);
        Longs of = {0};
        SIZED(&own, up, 2 * n);
        size_t leaf = 0, node = 0;
        for (size_t made = 0; made + 1 < n; made++) {
            uint64_t sum = 0;
            for (int k = 0; k < 2; k++) {
                if (leaf < n && (node >= made || by.p[leaf].often <= AT(of, node))) { sum += by.p[leaf].often; AT(up, leaf) = (uint32_t)(n + made); leaf++; }
                else { sum += AT(of, node); AT(up, n + node) = (uint32_t)(n + made); node++; }
            }
            PUSH(&own, of, sum);
        }
        unsigned deepest = 0;
        Ids deep = {0};
        SIZED(&own, deep, 2 * n);
        AT(deep, 2 * n - 2) = 0;
        for (size_t i = 2 * n - 2; i--;) { deep.p[i] = AT(deep, up.p[i]) + 1; if (i < n && deep.p[i] > deepest) deepest = deep.p[i]; }
        if (deepest <= most) { for (size_t i = 0; i < n; i++) AT(out->len, by.p[i].what) = (uint8_t)deep.p[i]; break; }
        for (size_t i = 0; i < n; i++) by.p[i].often = (by.p[i].often + 1) / 2 + 1;      // less apart, and once more
    }
    if (often.n && !slim_bits(m, out)) give_up("a code that is none");
    mem_close(&own);
}
bool slim_ears(Mem *m, SlimCode *c, SlimHear *out) {
    *out = (SlimHear){0};
    if (!slim_bits(m, c)) return false;
    for (size_t i = 0; i < c->len.n; i++) if (c->len.p[i] > out->most) out->most = c->len.p[i];
    if (!out->most) return true;
    SIZED(m, out->at, (size_t)1 << out->most);
    memset(out->at.p, 0, out->at.n * sizeof *out->at.p);
    for (size_t i = 0; i < c->len.n; i++) if (c->len.p[i]) for (size_t k = c->bits.p[i]; k < out->at.n; k += (size_t)1 << c->len.p[i]) AT(out->at, k) = (uint32_t)i | (uint32_t)c->len.p[i] << 24;
    // One thing alone has a code of one bit; the other bit means it too.
    size_t used = 0;
    for (size_t i = 0; i < c->len.n; i++) used += c->len.p[i] > 0;
    if (used == 1) for (size_t k = 0; k < out->at.n; k++) if (!out->at.p[k]) out->at.p[k] = out->at.p[0];
    return true;
}
