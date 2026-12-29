// Whether a finished colour picture reads as camouflage: patches with hard borders, all of one fine grain and of nothing larger. Measured by how far
// two pixels differ as they lie farther apart. A natural surface differs more and more; one of a single grain stops at the width of its patches.
#include "paint/paint.h"
#include <stdlib.h>

enum { AWAY = 12, LEVELS = 256 };
static const size_t AT_[AWAY] = {1, 2, 3, 4, 6, 8, 11, 16, 23, 32, 45, 64};
typedef struct { uint32_t many[AWAY][LEVELS]; } Differ;
typedef struct { const uint8_t *color, *kinds; size_t side, step; uint8_t kind; Differ *of; } Looking;
static void look(void *of, size_t from, size_t to) {
    const Looking *w = of;
    for (size_t r = from; r < to; r++) {
        const uint8_t *c = w->color + r * w->step * w->side * 3, *k = w->kinds + r * w->step * w->side;
        for (size_t x = 0; x < w->side; x++) {
            if (k[x] != w->kind) continue;
            for (size_t d = 0; d < AWAY && x + AT_[d] < w->side; d++) {
                const size_t y = x + AT_[d];
                if (k[y] != w->kind) continue;
                int far = 0;
                for (size_t j = 0; j < 3; j++) { const int one = abs((int)c[x * 3 + j] - (int)c[y * 3 + j]); if (one > far) far = one; }
                w->of[r].many[d][far]++;
            }
        }
    }
}
/// How wide its patches are, in pixels; 0 where it is no camouflage.
size_t paint_camouflaged(const uint8_t *color, const uint8_t *kinds, uint8_t kind, size_t side, unsigned threads) {
    enum { ROWS = 160 };
    Mem own;
    mem_open(&own);
    struct { Differ *p; size_t n, cap; } rows = {0};
    const size_t step = side / ROWS ? side / ROWS : 1, many = side / step;
    SIZED(&own, rows, many);
    FILL(rows, ((Differ){0}));
    share(many, 8, threads, look, &(Looking){color, kinds, side, step, kind, rows.p});
    uint64_t all[AWAY][LEVELS] = {{0}}, n[AWAY] = {0}, sum[AWAY] = {0};
    for (size_t r = 0; r < many; r++) for (size_t d = 0; d < AWAY; d++) for (size_t l = 0; l < LEVELS; l++) all[d][l] += rows.p[r].many[d][l];
    mem_close(&own);
    double mean[AWAY];
    for (size_t d = 0; d < AWAY; d++) {
        for (size_t l = 0; l < LEVELS; l++) { n[d] += all[d][l]; sum[d] += all[d][l] * l; }
        if (n[d] < 3000) return 0;
        mean[d] = (double)sum[d] / (double)n[d];
    }
    const double far = (mean[AWAY - 3] + mean[AWAY - 2] + mean[AWAY - 1]) / 3.;
    // Faint, or larger things in it too; or a pattern that comes again, bricks or squares.
    if (far < 15. || mean[AWAY - 1] > 1.12 * mean[AWAY - 4]) return 0;
    for (size_t d = 0; d < AWAY; d++) if (mean[d] > 1.15 * far) return 0;
    uint64_t under = 0, steep = 0, even = 0;
    size_t top = 0;
    while (top + 1 < LEVELS && (under += all[AWAY - 1][top]) * 10 < n[AWAY - 1] * 9) top++;
    for (size_t l = 0; l < LEVELS; l++) { if (l * 2 > top) steep += all[0][l] * l; if (l * 10 < top) even += all[0][l]; }
    if (steep * 2 <= sum[0] || even * 5 <= n[0] * 4) return 0;
    size_t wide = 0;
    while (wide + 1 < AWAY && mean[wide] < .8 * far) wide++;
    return AT_[wide] >= 3 ? AT_[wide] : 0;
}
