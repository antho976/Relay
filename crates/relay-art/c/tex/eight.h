// Eight places side by side, of what base/eight.h has: what noise is worked out for.
#pragma once
#include "base/eight.h"
#include "tex/vec.h"

/// Eight places from `from` on; past the end they are nowhere, and nobody asks what is found there.
HOT void eight(const V3 *p, size_t from, size_t n, P8 *out) {
    if (n - from >= LANES) {
        p += from;
#if WIDE_LANES == 16
        for (int k = 0; k < 3; k++) out->c[k] = (F8){p[0].c[k], p[1].c[k], p[2].c[k], p[3].c[k], p[4].c[k], p[5].c[k], p[6].c[k], p[7].c[k], p[8].c[k], p[9].c[k], p[10].c[k], p[11].c[k], p[12].c[k], p[13].c[k], p[14].c[k], p[15].c[k]};
#else
        for (int k = 0; k < 3; k++) out->c[k] = (F8){p[0].c[k], p[1].c[k], p[2].c[k], p[3].c[k], p[4].c[k], p[5].c[k], p[6].c[k], p[7].c[k]};
#endif
        return;
    }
    *out = (P8){0};
    for (size_t l = 0; l < n - from; l++) for (int k = 0; k < 3; k++) out->c[k][l] = p[from + l].c[k];
}
HOT void put(const F8 *v, float *out, size_t from, size_t n) {
    if (n - from >= LANES) { memcpy(out + from, v, sizeof *v); return; }
    for (size_t l = 0; l < n - from; l++) out[from + l] = (*v)[l];
}
