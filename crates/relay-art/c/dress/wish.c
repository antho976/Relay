// Weights fitted to where points should be: for each point the shares of a few bones, none below zero and one in all, that bring it nearest
// to its places over many poses. src/rig/fit.rs in C.
#include "dress/in.h"

/// One place: how far each bone alone would leave the point from it, and how much it counts.
void dress_wish_place(Wish *w, const V3 *off, size_t n, double counts) {
    for (size_t i = 0; i < w->n && i < n; i++) for (size_t j = 0; j <= i; j++) {
        double s = -0.;
        for (int k = 0; k < 3; k++) s += (double)off[i].c[k] * (double)off[j].c[k];
        SPOT(w->m, i)[j] += s * counts;
    }
}

/// The same wish with only some of the bones.
Wish dress_wish_of(const Wish *w, const size_t *some, size_t n) {
    Wish out = wish_new(n);
    out.alone = w->alone;
    for (size_t i = 0; i < out.n; i++) for (size_t j = 0; j < out.n; j++) {
        size_t a = some[i], b = some[j];
        out.m[i][j] = SPOT(SPOT(w->m, a > b ? a : b), a > b ? b : a);
    }
    return out;
}

static int down(const void *a, const void *b) { return order64(*(const double *)b, *(const double *)a); }
/// The nearest shares to `w`: none below zero, one in all (Duchi 2008).
static void shares(double *w, size_t n) {
    double s[WISH_MOST] = {0}, sum = 0., by = 0.;
    copy(s, w, n * sizeof *w);
    if (n) qsort(s, n, sizeof *s, down);
    for (size_t i = 0; i < n; i++) {
        sum += s[i];
        double t = (sum - 1.) / (double)(i + 1);
        if (s[i] - t > 0.) by = t;
    }
    for (size_t i = 0; i < n; i++) w[i] = most(w[i] - by, 0.);
}

/// The best shares, from `own`, held to it by `hold` (square metres).
void dress_wish_best(const Wish *wish, const double own[WISH_MOST], double hold, double out[WISH_MOST]) {
    size_t n = wish->n;
    double m[WISH_MOST][WISH_MOST] = {{0}}, steep = 0.;
    for (size_t i = 0; i < n; i++) for (size_t j = 0; j < n; j++) m[i][j] = i >= j ? wish->m[i][j] : wish->m[j][i];
    for (size_t i = 0; i < n; i++) { double s = -0.; for (size_t j = 0; j < n; j++) s += fabs(m[i][j]); steep = most(steep, s); }
    steep += hold;
    copy(out, own, WISH_MOST * sizeof *own);
    if (steep <= 0.) return;
    // Steps down the slope, each brought back to shares that add up to one.
    double w[WISH_MOST], y[WISH_MOST], t = 1.;
    copy(w, own, sizeof w);
    copy(y, own, sizeof y);
    for (int k = 0; k < 80; k++) {
        double next[WISH_MOST] = {0};
        for (size_t i = 0; i < n; i++) {
            double s = -0.;
            for (size_t j = 0; j < n; j++) s += m[i][j] * y[j];
            double slope = s + wish->alone / 2. * wish->m[i][i] + hold * (y[i] - own[i]);
            next[i] = y[i] - slope / steep;
        }
        shares(next, n);
        double u = (1. + sqrt(1. + 4. * t * t)) / 2., far = 0.;
        for (size_t i = 0; i < n; i++) far = most(far, fabs(next[i] - w[i]));
        for (size_t i = 0; i < n; i++) y[i] = next[i] + (t - 1.) / u * (next[i] - w[i]);
        copy(w, next, sizeof w);
        t = u;
        if (far < 1e-5) break;
    }
    copy(out, w, sizeof w);
}
