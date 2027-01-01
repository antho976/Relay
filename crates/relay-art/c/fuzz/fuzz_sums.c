// The rest of sums/ that fuzz_grid.c does not ask: noise, cells, strokes, outlines, balls, what flows into one, relief (`carve`, `wrinkles`, `around`), the
// smoothest field and the nearest point, by any numbers door/relay_art.py lets through: it looks at shapes and limits, and at places not at all.
// The first byte says which; each list is as long as the sums say, so that one step past it is seen.
#include "sums/sums.h"
#include "fuzz/fuzz.h"
#include <math.h>
#include <string.h>
typedef struct { const uint8_t *p; size_t n; } Left;
static uint8_t byte(Left *l) { if (!l->n) return 0; l->n--; return *l->p++; }
/// Small, or near nothing, or as far as any may lie.
static double number(Left *l, double most_) {
    const uint8_t a = byte(l), b = byte(l);
    const double x = ((double)(a << 8 | b) - 32768.) / 32768.;
    switch (b % 8) { case 0: return 0.; case 1: return x * most_; case 2: return x * 1e-9; case 3: return x * 1e3; default: return x < most_ ? x : most_; }
}
static double over(Left *l, double least_, double most_) { const double x = fabs(number(l, most_)); return x < least_ ? least_ : x; }
static void *list(size_t n, size_t each) { void *p = malloc(n * each + !(n * each)); if (!p) abort(); return p; }
static void unit3(Left *l, double *o) {
    for (int k = 0; k < 3; k++) o[k] = number(l, 1.);
    const double d = sqrt(o[0] * o[0] + o[1] * o[1] + o[2] * o[2]);
    if (d > 1e-9) for (int k = 0; k < 3; k++) o[k] /= d; else { o[0] = o[1] = 0.; o[2] = 1.; }
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (n < 6) return 0;
    Left l = {p + 6, n - 6};
    const uint32_t lines = 1u + p[1] % 6, threads = 1u + p[4] % 3, wide = p[0] % 10 == 8 || p[0] % 10 == 9 || p[0] % 10 == 4 ? 3 : p[0] % 10 == 3 ? 2 : 2u + (p[4] >> 2 & 1), few = p[0] % 10 == 5 ? 2 : p[0] % 10 == 3 ? 3 : 1;
    const size_t many = 1u + p[2] % 80;
    uint32_t *first = list(lines + 1, 4);
    first[0] = 0;
    for (uint32_t i = 0; i < lines; i++) first[i + 1] = first[i] + few + byte(&l) % (p[3] % 20 + 1);
    const size_t all = first[lines];
    double *at = list(all * 3, 8), *r = list(all * 3, 8), *up = list(all * 3, 8);
    for (size_t i = 0; i < all * 3; i++) at[i] = number(&l, 1e9);
    for (size_t i = 0; i < all * 3; i++) r[i] = over(&l, 1e-9, 1e9);
    for (size_t i = 0; i < all; i++) unit3(&l, up + i * 3);
    float *melt = list(lines, 4);
    for (uint32_t i = 0; i < lines; i++) melt[i] = p[5] & 1 ? 0.f : (float)over(&l, 0., 1e9);
    // Places: as they come, on what was given, or none.
    const bool fine = p[4] >> 3 & 1;
    void *places = list(many * wide, fine ? 8 : 4);
    for (size_t i = 0; i < many * wide; i++) {
        double x = p[5] & 2 ? at[i % (all * 3)] : number(&l, 1e9);
        if (p[5] & 4 && i == many) x = p[5] & 8 ? (double)NAN : (double)INFINITY;
        if (fine) ((double *)places)[i] = x; else ((float *)places)[i] = (float)x;
    }
    const SumsAt where = {places, many, wide, fine, threads};
    uint8_t *own = list(sums_room(all, threads) + 64, 1);
    void *room = own + (-(uintptr_t)own & 63);
    float *out = list(many, 4), *b = list(many, 4), *c = list(many, 4);
    int32_t *which = list(many, 4);
    memset(which, 0, many * 4);
    const double size[3] = {over(&l, 1e-9, 1e9), over(&l, 1e-9, 1e9), over(&l, 1e-9, 1e9)};
    const bool asked = p[5] >> 4 & 1;
    int64_t bad = 0;
    bool counts = false;
    switch (p[0] % 10) {
    case 0: bad = sums_noise(&where, size, 1u + byte(&l) % 32, byte(&l) / 64., byte(&l), p[5] >> 5 & 1, out); break;
    case 1: bad = sums_cells(&where, size, byte(&l), byte(&l) / 255., out, b, c); break;
    case 2: bad = sums_strokes(&where, at, r, NULL, first, lines, melt, room, out, asked ? which : NULL, asked ? b : NULL, asked ? c : NULL); counts = asked; break;
    case 4: bad = sums_strokes(&where, at, r, up, first, lines, melt, room, out, asked ? which : NULL, asked ? b : NULL, asked ? c : NULL); counts = asked; break;
    case 3: bad = sums_outline(&where, at, first, lines, room, out); break;
    case 5: {
        // No two of a line in one place, and its numbers as carve._packed has them.
        for (uint32_t i = 0; i < lines; i++) for (uint32_t j = first[i] + 1; j < first[i + 1]; j++) if (!(fabs(at[j * 3] - at[j * 3 - 3]) + fabs(at[j * 3 + 1] - at[j * 3 - 2]) > 1e-9)) at[j * 3] += 1. + fabs(at[j * 3]) * 1e-6;
        float *of = list(all * 5, 4), *foot = list(lines, 4);
        uint8_t *way = list(lines, 1);
        uint32_t *flow = list(lines, 4), *from = list(lines, 4), *rows = list(lines, 4), *columns = list(lines, 4), *below = list(many, 4), room_ = 0;
        for (size_t i = 0; i < all; i++) { const double w = over(&l, 1e-9, 1e6); of[i * 5] = (float)w; of[i * 5 + 1] = (float)number(&l, 1e6); of[i * 5 + 2] = (float)number(&l, 1e6); of[i * 5 + 3] = (float)over(&l, 1e-9, 1e6); of[i * 5 + 4] = (float)(2. * w + over(&l, 0., 1e6)); }
        for (uint32_t i = 0; i < lines; i++) { const uint8_t x = byte(&l); foot[i] = x & 1 ? (float)over(&l, 0., 1e6) : 0.f; way[i] = x >> 1 & 3; flow[i] = i ? flow[i - 1] + (x >> 3 & 1) : 1; from[i] = room_; rows[i] = 1u + (x >> 4 & 3); columns[i] = 1u + byte(&l) % 9; room_ += rows[i] * columns[i]; }
        float *section = list(room_, 4);
        for (uint32_t i = 0; i < room_; i++) section[i] = (float)number(&l, 1e6);
        for (size_t i = 0; i < many; i++) below[i] = byte(&l) % (lines + 2);
        const SumsRelief is = {.points = at, .up = wide == 2 ? NULL : up, .of = of, .first = first, .lines = lines, .way = way, .flow = flow, .foot = foot, .section = section, .from = from, .rows = rows, .columns = columns};
        bad = sums_relief(&where, &is, p[5] & 32 ? below : NULL, room, out, asked ? which : NULL, asked ? b : NULL, asked ? c : NULL);
        free(of); free(foot); free(way); free(flow); free(from); free(rows); free(columns); free(below); free(section);
        break; }
    case 6: {
        float *in[3];
        const uint32_t each[3] = {p[5] & 1, p[5] >> 1 & 1, p[5] >> 2 & 1};
        for (int k = 0; k < 3; k++) { in[k] = list(each[k] ? many : 1, 4); for (size_t i = 0; i < (each[k] ? many : 1); i++) { in[k][i] = (float)number(&l, 1e30); if (l.n > 4 && p[5] & 64) { memcpy(&in[k][i], l.p, 4); l.p += 4; l.n -= 4; } } }
        bad = sums_melt(in[0], in[1], in[2], each, many, threads, out);
        for (int k = 0; k < 3; k++) free(in[k]);
        break; }
    case 7: {
        void *tree = list((sums_tree_room(all) + 7) / 8, 8);
        sums_tree(at, all, tree);
        const SumsAt three = {places, many * wide / 3, 3, fine, threads};
        bad = sums_nearest(&three, tree, all, which, b);
        if (bad < 0) for (size_t i = 0; i < three.n; i++) if (which[i] < 0 || (size_t)which[i] >= all) give_up("the nearest of some points is none of them");
        free(tree);
        break; }
    case 8: bad = sums_through(&where, at, r, all, (const double[4]){number(&l, 1e9), number(&l, 1e9), number(&l, 1e9), number(&l, 1e9)}, out); break;
    default: {
        double *turn = list(all * 9, 8);
        for (size_t i = 0; i < all; i++) { double *t = turn + i * 9; unit3(&l, t); const double a[3] = {t[1], -t[0], 0.}, d = sqrt(a[0] * a[0] + a[1] * a[1]); const double s[3] = {d > 1e-6 ? a[0] / d : 1., d > 1e-6 ? a[1] / d : 0., 0.};
            memcpy(t + 3, s, sizeof s); t[6] = t[1] * s[2] - t[2] * s[1]; t[7] = t[2] * s[0] - t[0] * s[2]; t[8] = t[0] * s[1] - t[1] * s[0]; }
        float *each = list(all, 4);
        for (size_t i = 0; i < all; i++) each[i] = melt[i % lines];
        bad = sums_balls(&where, at, r, p[5] & 32 ? turn : NULL, (uint32_t)all, each, room, out, asked ? which : NULL);
        if (bad < 0 && asked) for (size_t i = 0; i < many; i++) if (which[i] < 0 || (size_t)which[i] >= all) give_up("the nearest of some balls is none of them");
        free(turn); free(each); }
    }
    if (bad < 0 && counts) for (size_t i = 0; i < many; i++) if (which[i] < 0 || (uint32_t)which[i] >= lines) give_up("the nearest of some lines is none of them");
    if (bad >= (int64_t)many * 2) give_up("a place that is refused is none of them");
    free(first); free(at); free(r); free(up); free(melt); free(places); free(own); free(out); free(b); free(c); free(which);
    return 0;
}
