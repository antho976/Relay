// Small things the makers of strips share.
#include "groom/strip.h"

GroomLock groom_lock_new(Mem *m, size_t n) {
    V3s all = {0};
    SIZED(m, all, n * 4 + (n + 2) / 3);
    return (GroomLock){.line = all.p, .side = all.p + n, .up = all.p + 2 * n, .out = all.p + 3 * n, .wide = (float *)(void *)(all.p + 4 * n), .n = n, .dense = 1.f};
}
GroomHeaps groom_heaps(Mem *m, Ids to, size_t many) {
    GroomHeaps h = {0};
    SIZED(m, h.start, many + 1);
    FILL(h.start, 0);
    for (size_t i = 0; i < to.n; i++) if (AT(to, i) != UINT32_MAX) AT(h.start, AT(to, i) + 1)++;
    for (size_t k = 0; k < many; k++) AT(h.start, k + 1) += AT(h.start, k);
    SIZED(m, h.of, AT(h.start, many));
    // Put where the list before it ends, each start goes on to its own end: then all are moved back by one.
    for (size_t i = 0; i < to.n; i++) if (AT(to, i) != UINT32_MAX) { uint32_t *at = &AT(h.start, AT(to, i)); AT(h.of, *at) = (uint32_t)i; (*at)++; }
    for (size_t k = many; k > 0; k--) AT(h.start, k) = AT(h.start, k - 1);
    AT(h.start, 0) = 0;
    return h;
}
GroomCells groom_cells(Mem *m, const V3 *at, size_t n, float cell) {
    GroomCells c = {.cell = cell};
    Mem own;
    mem_open(&own);
    Ids to = {0};
    SIZED(&own, to, n);
    uint32_t many = 0;
    for (size_t i = 0; i < n; i++) {
        int32_t k[3];
        cell_key(at[i], cell, k);
        uint32_t own_ = map_get(&c.at, (uint32_t)k[0], (uint32_t)k[1], (uint32_t)k[2]);
        if (own_ == UINT32_MAX) { own_ = many++; map_set(m, &c.at, (uint32_t)k[0], (uint32_t)k[1], (uint32_t)k[2], own_); }
        AT(to, i) = own_;
    }
    c.in = groom_heaps(m, to, many);
    mem_close(&own);
    return c;
}
