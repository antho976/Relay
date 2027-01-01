// A skin over a grid, the grid evened, and asked at places (sums/): any numbers a maker's own program may hand over, those that are none among them.
#include "sums/sums.h"
#include "fuzz/fuzz.h"
#include <math.h>
#include <string.h>
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (n < 12) return 0;
    const SumsGrid g = {{1u + p[0] % 50, 1u + p[1] % 14, 1u + p[2] % 14}, 1u + p[3] % 3, (p[4] + 1) * (p[5] & 1 ? 1e-4 : .1)};
    const size_t all = (size_t)g.many[0] * g.many[1] * g.many[2];
    const uint32_t each = p[5] >> 1 & 1;
    const double most_ = p[6] / 10. * g.cell, wide = p[7] / 25.;
    float *in = malloc(all * 4), *ball = malloc(all * 4), *out = malloc(all * 4), *room = malloc(all * 4);
    void *work = malloc(sums_skin_room(&g, most_) + 1);
    if (!in || !ball || !out || !room || !work) abort();
    const uint8_t *q = p + 8;
    const size_t left = n - 8;
    // Smooth from a few of them, or each as it comes, or the bytes themselves as a number.
    for (size_t i = 0; i < all; i++) {
        const uint8_t a = q[i % left], b = q[(i / 7 + 1) % left];
        in[i] = (float)((a - 128) * g.cell * (p[5] & 4 ? .1 : 1.)); ball[i] = (float)(b / 255. * most_);
        if (p[5] & 8 && i + 4 <= left) memcpy(&in[i], q + i, 4);
        if (p[5] & 16 && i + 4 <= left) memcpy(&ball[i], q + i, 4);
    }
    if (sums_skin(&g, in, ball, each, most_, work, out) < 0) for (size_t i = 0; i < all; i++) if (!isfinite(out[i])) abort();
    if (wide > 0. && sums_evened(&g, in, wide, (float)(8. * g.cell), room, out) < 0) for (size_t i = 0; i < all; i++) if (!isfinite(out[i])) abort();
    float at[24][3], said[24];
    for (size_t i = 0; i < 24; i++) { said[i] = 0.f; for (size_t k = 0; k < 3; k++) at[i][k] = (float)((q[(3 * i + k) % left] / 4. - 4.) * g.cell); }
    if (p[5] & 32 && left >= sizeof at) memcpy(at, q, sizeof at);
    const SumsAt where = {at[0], 24, 3, 0, g.threads};
    sums_within(&where, &g, (const double[3]){0., 0., 0.}, out, said);
    free(in); free(ball); free(out); free(room); free(work);
    return 0;
}
