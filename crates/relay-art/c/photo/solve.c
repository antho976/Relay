// See solve.h.
#include "photo/solve.h"
#include <float.h>

enum { CAM = 7, RING = 4, TOUCH = 12, MOST = 720 };
enum { TURN, TILT, ROLL, LENS, SIZE, ATX, ATY };                // of a camera; LENS and SIZE are logarithms, SIZE of picture heights a unit is at the middle
#define DEG 0.017453292519943295
static double sq(double x) { return x * x; }

// ---- one camera
typedef struct { D3 right, up, back; } Ways;
/// As eye_ways has them.
static Ways ways_of(double turn, double tilt, double roll) {
    const double st = sin(turn), ct = cos(turn), sp = sin(tilt), cp = cos(tilt), s = sin(roll), c = cos(roll);
    const D3 right = d3(ct, st, 0.), up = d3(-sp * st, sp * ct, cp);
    return (Ways){dadd(dmul(right, c), dmul(up, s)), dsub(dmul(up, c), dmul(right, s)), d3(st * cp, -ct * cp, sp)};
}
/// Where a place is on the picture, in its heights from the middle, right and down.
static void on(const double *c, D3 p, double out[2]) {
    const Ways w = ways_of(c[TURN], c[TILT], c[ROLL]);
    const double f = exp(c[LENS]), far = most(f / exp(c[SIZE]) - ddot(p, w.back), 1e-3);
    out[0] = f * (ddot(p, w.right) - c[ATX]) / far;
    out[1] = -f * (ddot(p, w.up) - c[ATY]) / far;
}
void solve_on(const SolveCam *c, const SolveShot *s, D3 p, double out[2]) {
    const double x[CAM] = {c->turn * DEG, c->tilt * DEG, c->roll * DEG, log(c->f), log(c->f / c->away), c->at[0], c->at[1]};
    double q[2];
    on(x, p, q);
    out[0] = q[0] * s->high + s->wide / 2.;
    out[1] = q[1] * s->high + s->high / 2.;
}

// ---- what is to be made small
/// One thing that should be nought, in errors of its usual size. `at`: the numbers it goes by.
typedef enum { SEEN_X, SEEN_Y, NEAR, PAIR_X, PAIR_Y, KNOWN, SPAN_, LEVEL, ROUND, SAME } Kind;
typedef struct { Kind is; int at[TOUCH], n, k; double to, by; size_t seen; } Term;
LIST(Term, Terms);
typedef struct {
    Mem *m;
    const SolveAsk *ask;
    size_t n, cams, points, rings, all;          // all: the numbers sought. cams, the lens they share, points, rings, then log(metres a unit), and how far along the middle plane and how high (0, 0, 0) lies
    Terms terms;
    Reals x, step, h, g, was, inv;
    const uint8_t *left;                        // which of what was seen is left out
    const uint8_t *flip;                        // photos whose left and right are taken the other way round
    double loose;                               // how much more than usual a point may be off without being thought wrong
} Work;
static size_t cam_(size_t i) { return i * CAM; }
static size_t point_(const Work *w, size_t i) { return w->cams * CAM + 1 + i * 3; }
static size_t ring_(const Work *w, size_t i) { return point_(w, w->points) + i * RING; }
static size_t metres_(const Work *w) { return ring_(w, w->rings); }
static D3 place_(const Work *w, const Reals *x, size_t i) { const size_t p = point_(w, i); return d3(AT(*x, p), AT(*x, p + 1), AT(*x, p + 2)); }
/// The point a reading is of: its mirror image, where the two were exchanged.
static size_t of_(const Work *w, const SolveSeen *s) { const int q = AT(*w->ask->points, s->point).pair; return w->flip && w->flip[s->shot] && q >= 0 ? (size_t)q : s->point; }

static double value(const Work *w, const Term *t, const double *x) {
    #define X(i) x[t->at[i]]
    switch (t->is) {
        case SEEN_X: case SEEN_Y: {
            const SolveSeen *s = &w->ask->seen[t->seen];
            const SolveShot *shot = &w->ask->shots->p[s->shot];
            double q[2];
            on(x + t->at[0], d3(X(7), X(8), X(9)), q);
            return t->is == SEEN_X ? (q[0] * shot->high + shot->wide / 2. - s->at[0]) / t->by : (q[1] * shot->high + shot->high / 2. - s->at[1]) / t->by;
        }
        case NEAR: return (X(0) - t->to) / t->by;
        case PAIR_X: return (X(0) + X(1)) / t->by;
        case PAIR_Y: case SAME: return (X(0) - X(1) - t->to) / t->by;
        // Across the middle plane, or along it and up, where nought is sought too.
        case KNOWN: return (X(0) - (t->n > 2 ? X(2) : 0.) - t->to * exp(-X(1))) / t->by;
        case SPAN_: return ((X(0) - X(1)) * exp(X(2)) / t->to - 1.) / t->by;
        case LEVEL: return (X(0) - X(1)) / t->by;
        case ROUND: return (hypot(X(0) - X(2), X(1) - X(3)) - exp(X(4))) / t->by;
    }
    return 0.;
    #undef X
}
static void near_(Work *w, size_t at, double to, double by) { PUSH(w->m, w->terms, ((Term){.is = NEAR, .at = {(int)at}, .n = 1, .to = to, .by = by})); }
static void two(Work *w, Kind is, size_t a, size_t b, double by) { PUSH(w->m, w->terms, ((Term){.is = is, .at = {(int)a, (int)b}, .n = 2, .by = by})); }
/// What is known and what is usual, for a start in `x`. In units of about the thing's own size.
static void terms_of(Work *w, const double *turn) {
    const SolveAsk *a = w->ask;
    w->terms.n = 0;
    for (size_t i = 0; i < a->n; i++) for (int k = 0; k < 2; k++) {
        const SolveSeen *s = &a->seen[i];
        Term t = {.is = k ? SEEN_Y : SEEN_X, .n = CAM + 3, .by = AT(*a->shots, s->shot).sharp, .seen = i};
        for (int q = 0; q < CAM; q++) t.at[q] = (int)cam_(s->shot) + q;
        for (int q = 0; q < 3; q++) t.at[CAM + q] = (int)point_(w, of_(w, s)) + q;
        PUSH(w->m, w->terms, t);
    }
    const size_t shared = w->cams * CAM, metres = metres_(w);
    near_(w, shared, log(70. / 36.), .5);
    for (size_t i = 0; i < w->cams; i++) {
        const SolveShot *s = &a->shots->p[i];
        const size_t c = cam_(i);
        const double wide = log(most(s->wide / s->high, 1.));
        near_(w, c + TURN, turn[i] * DEG, 12. * DEG);
        near_(w, c + TILT, s->tilted ? s->tilt * DEG : 7. * DEG, (s->tilted ? 4. : 10.) * DEG);
        near_(w, c + ROLL, 0., 1.5 * DEG);
        // Pictures of one thing are taken with much the same lens.
        if (s->lensed) near_(w, c + LENS, log(s->lens / 36.) + wide, .04);
        else { two(w, SAME, c + LENS, shared, a->one ? .002 : .15); AT(w->terms, w->terms.n - 1).to = wide; }
        near_(w, c + SIZE, AT(w->x, c + SIZE), .5);
        near_(w, c + ATX, 0., 2.); near_(w, c + ATY, 0., 2.);
    }
    for (size_t i = 0; i < w->points; i++) {
        const SolvePoint *p = &a->points->p[i];
        const size_t at = point_(w, i);
        for (size_t k = 0; k < 3; k++) near_(w, at + k, 0., .5);
        if (p->pair > (int)i) { const size_t q = point_(w, (size_t)p->pair); const size_t x = a->mirror, y = 1 - x; two(w, PAIR_X, at + x, q + x, .012); two(w, PAIR_Y, at + y, q + y, .012); two(w, PAIR_Y, at + 2, q + 2, .012); }
        for (size_t k = 0; k < 3; k++) if (p->has[k]) {
            Term t = {.is = KNOWN, .at = {(int)(at + k), (int)metres, (int)(metres + (k == 2 ? 2 : 1))}, .n = k == a->mirror ? 2 : 3, .to = p->known[k], .by = .005};
            PUSH(w->m, w->terms, t);
        }
        if (p->ring >= 0) {
            const size_t r = ring_(w, (size_t)p->ring);
            two(w, LEVEL, at + 2, r + 2, .006);
            PUSH(w->m, w->terms, ((Term){.is = ROUND, .at = {(int)at, (int)at + 1, (int)r, (int)r + 1, (int)r + 3}, .n = 5, .by = .006}));
        }
    }
    for (size_t i = 0; i < w->rings; i++) { const size_t r = ring_(w, i); near_(w, r + a->mirror, 0., .03); near_(w, r + 1 - a->mirror, 0., .5); near_(w, r + 2, 0., .5); near_(w, r + 3, log(.3), 1.5); }
    near_(w, metres, AT(w->x, metres), 3.);
    near_(w, metres + 1, 0., 2.); near_(w, metres + 2, 0., 2.);
    for (int k = 0; k < 3; k++) if (a->size[k] > 0.) PUSH(w->m, w->terms, ((Term){.is = SPAN_, .n = 3, .k = k, .to = a->size[k], .by = .003}));
}
/// Which points are the farthest apart now.
static void spans(Work *w, const Reals *x) {
    for (size_t i = 0; i < w->terms.n; i++) {
        Term *t = &w->terms.p[i];
        if (t->is != SPAN_) continue;
        size_t lo = 0, hi = 0;
        for (size_t p = 0; p < w->points; p++) { const double v = place_(w, x, p).c[t->k]; if (v < place_(w, x, lo).c[t->k]) lo = p; if (v > place_(w, x, hi).c[t->k]) hi = p; }
        t->at[0] = (int)point_(w, hi) + t->k; t->at[1] = (int)point_(w, lo) + t->k; t->at[2] = (int)metres_(w);
    }
}
/// A reading's square, with what goes beyond a few of its usual errors told off ever less (Cauchy); `weight` as least squares take it.
static double soft(double square, double *weight) { const double c = 6.; *weight = 1. / (1. + square / c); return c * log1p(square / c); }
static double cost(Work *w, const Reals *x) {
    double sum = 0., k = 1. / w->loose, one;
    spans(w, x);
    for (size_t i = 0; i < w->terms.n; i++) {
        const Term *t = &w->terms.p[i];
        if (t->is != SEEN_X) { sum += sq(value(w, t, x->p)); continue; }
        // Both ways of one reading together.
        if (!(w->left && w->left[t->seen])) sum += soft(sq(value(w, t, x->p) * k) + sq(value(w, t + 1, x->p) * k), &one);
        i++;
    }
    return isfinite(sum) ? sum : DBL_MAX;
}
static void add_to(Work *w, const Term *t, double r, const double *d, double weight) {
    for (int a = 0; a < t->n; a++) {
        w->g.p[t->at[a]] += weight * d[a] * r;
        for (int b = 0; b < t->n; b++) if (t->at[b] <= t->at[a]) w->h.p[(size_t)t->at[a] * w->all + (size_t)t->at[b]] += weight * d[a] * d[b];
    }
}
static double slopes(Work *w, const Term *t, Reals *x, double *d) {
    for (int a = 0; a < t->n; a++) {
        double *v = &AT(*x, (size_t)t->at[a]);
        const double is = *v, by = 1e-6;
        *v = is + by;
        const double up = value(w, t, x->p);
        *v = is - by;
        d[a] = (up - value(w, t, x->p)) / (2. * by);
        *v = is;
    }
    return value(w, t, x->p);
}
static void sums(Work *w, Reals *x) {
    double d[2][TOUCH], r[2], weight = 1.;
    const double k = 1. / w->loose;
    SIZED(w->m, w->h, w->all * w->all);
    SIZED(w->m, w->g, w->all);
    FILL(w->h, 0.);
    FILL(w->g, 0.);
    spans(w, x);
    for (size_t i = 0; i < w->terms.n; i++) {
        const Term *t = &w->terms.p[i];
        r[0] = slopes(w, t, x, d[0]);
        if (t->is != SEEN_X) { add_to(w, t, r[0], d[0], 1.); continue; }
        r[1] = slopes(w, t + 1, x, d[1]);
        i++;
        if (w->left && w->left[t->seen]) continue;
        (void)soft(sq(r[0] * k) + sq(r[1] * k), &weight);
        for (int q = 0; q < 2; q++) add_to(w, t + q, r[q], d[q], weight * k * k);
    }
}
/// h = l l', in place, below and on the diagonal; `more` is added to that first. False: it is none.
static bool halved(double *h, size_t n, double more) {
    for (size_t i = 0; i < n; i++) h[i * n + i] *= 1. + more;
    for (size_t j = 0; j < n; j++) {
        for (size_t i = j; i < n; i++) {
            double s = h[i * n + j];
            const double *a = h + i * n, *b = h + j * n;
            for (size_t k = 0; k < j; k++) s -= a[k] * b[k];
            if (i == j) { if (!(s > 1e-300) || !isfinite(s)) return false; h[j * n + j] = sqrt(s); }
            else h[i * n + j] = s / h[j * n + j];
        }
    }
    return true;
}
static void solved(const double *l, size_t n, double *b) {
    for (size_t i = 0; i < n; i++) { double s = b[i]; for (size_t k = 0; k < i; k++) s -= l[i * n + k] * b[k]; b[i] = s / l[i * n + i]; }
    for (size_t i = n; i--;) { double s = b[i]; for (size_t k = i + 1; k < n; k++) s -= l[k * n + i] * b[k]; b[i] = s / l[i * n + i]; }
}
/// Downhill from `x`, at most `steps`. What it comes to.
static double down(Work *w, Reals *x, int steps) {
    double is = cost(w, x), damp = 1e-3;
    Reals *l = &w->was, *to = &w->step;
    SIZED(w->m, *l, w->all * w->all);
    SIZED(w->m, *to, w->all);
    for (int i = 0; i < steps && is < DBL_MAX; i++) {
        sums(w, x);
        bool went = false;
        double next = is;
        for (int tries = 0; tries < 8 && !went; tries++) {
            copy(l->p, w->h.p, w->all * w->all * sizeof(double));
            copy(to->p, w->g.p, w->all * sizeof(double));
            if (halved(l->p, w->all, damp)) {
                solved(l->p, w->all, to->p);
                for (size_t k = 0; k < w->all; k++) to->p[k] = x->p[k] - to->p[k];
                // No lens and no size beyond all that there is.
                for (size_t c = 0; c < w->cams; c++) { double *v = to->p + cam_(c); v[TILT] = within(v[TILT], -89. * DEG, 89. * DEG); v[LENS] = within(v[LENS], -1.5, 5.); v[SIZE] = within(v[SIZE], -8., v[LENS] - .1); }
                next = cost(w, to);
                went = next <= is;
            }
            damp = went ? most(damp * .3, 1e-9) : damp * 6.;
        }
        if (!went) break;
        copy(x->p, to->p, w->all * sizeof(double));
        const bool done = is - next < 1e-7 * (1. + is);
        is = next;
        if (done) break;
    }
    return is;
}
/// A start: every camera as it is said to stand, the points at the middle of what they could be.
static void begun(Work *w, Reals *x, const double *turn, double tilt) {
    const SolveAsk *a = w->ask;
    SIZED(w->m, *x, w->all);
    FILL(*x, 0.);
    x->p[w->cams * CAM] = log(70. / 36.);
    double known = 0.;
    for (int k = 0; k < 3; k++) known = most(known, a->size[k]);
    for (size_t i = 0; i < w->points; i++) for (int k = 0; k < 3; k++) if (a->points->p[i].has[k]) known = most(known, fabs(a->points->p[i].known[k]));
    x->p[metres_(w)] = known > 0. ? log(known) : 0.;
    for (size_t i = 0; i < w->rings; i++) x->p[ring_(w, i) + 3] = log(.3);
    for (size_t i = 0; i < w->cams; i++) {
        const SolveShot *s = &a->shots->p[i];
        double lo[2] = {DBL_MAX, DBL_MAX}, hi[2] = {-DBL_MAX, -DBL_MAX}, *c = x->p + cam_(i);
        for (size_t k = 0; k < a->n; k++) if (a->seen[k].shot == i) for (int q = 0; q < 2; q++) { lo[q] = least(lo[q], a->seen[k].at[q]); hi[q] = most(hi[q], a->seen[k].at[q]); }
        const double lens = log((s->lensed ? s->lens : 70.) / 36. * most(s->wide / s->high, 1.)), size = most(most(hi[0] - lo[0], hi[1] - lo[1]) / s->high, .02);
        c[TURN] = turn[i] * DEG;
        c[TILT] = (s->tilted ? s->tilt : tilt) * DEG;
        c[LENS] = lens;
        c[SIZE] = least(log(size), lens - .2);
        c[ATX] = -((lo[0] + hi[0]) / 2. - s->wide / 2.) / s->high / size;
        c[ATY] = ((lo[1] + hi[1]) / 2. - s->high / 2.) / s->high / size;
    }
}
/// The whole way from a start: first as if every reading could be far off, so that none that is wrong decides which way it goes.
static double found(Work *w, Reals *x, const double *turn, double tilt) {
    static const double LOOSE[] = {64., 16., 4., 1.};
    double is = DBL_MAX;
    begun(w, x, turn, tilt);
    copy(w->x.p, x->p, w->all * sizeof(double));
    terms_of(w, turn);
    for (int i = 0; i < 4; i++) { w->loose = LOOSE[i]; is = down(w, x, i < 3 ? 25 : 80); }
    return is;
}
static double best_of(Work *w, Reals *x, const double *turn) {
    static const double TILTS[] = {7., 30., -12.};
    double is = DBL_MAX;
    Reals one = {0};
    for (int i = 0; i < 3; i++) { const double c = found(w, &one, turn, TILTS[i]); if (c < is) { is = c; copy(x->p, one.p, w->all * sizeof(double)); } }
    return is;
}
/// What the terms were for the start of `turn` again: another start came between.
static void again(Work *w, const double *turn) { Reals x = {0}; begun(w, &x, turn, 7.); copy(w->x.p, x.p, w->all * sizeof(double)); terms_of(w, turn); w->loose = 1.; }
static double reading(const Work *w, size_t i, const Reals *x, double by[2]) {
    const SolveSeen *s = &w->ask->seen[i];
    const SolveShot *shot = &w->ask->shots->p[s->shot];
    double q[2];
    on(x->p + cam_(s->shot), place_(w, x, of_(w, s)), q);
    by[0] = q[0] * shot->high + shot->wide / 2.;
    by[1] = q[1] * shot->high + shot->high / 2.;
    return hypot(by[0] - s->at[0], by[1] - s->at[1]);
}
/// Readings the rest does not bear out, the worst first, each left out before the next is looked for.
static double odd_ones(Work *w, Reals *x, uint8_t *left, double is, Solved *out) {
    const SolveAsk *a = w->ask;
    enum { TRIED = 24 };
    Reals one = {0}, gain = {0}, far = {0};
    SIZED(w->m, one, w->all);
    SIZED(w->m, far, a->n);
    SIZED(w->m, gain, a->n);
    for (size_t round_ = 0; round_ * 5 < a->n && round_ < 6; round_++) {
        double top = 0., by[2];
        size_t which = SIZE_MAX;
        FILL(gain, 0.);
        FILL(far, 0.);
        // Those farthest off first: what is wrong is seldom the one that fits best.
        Ids order = {0};
        for (size_t i = 0; i < a->n; i++) if (!left[i]) PUSH(w->m, order, (uint32_t)i);
        for (size_t i = 1; i < order.n; i++) for (size_t k = i; k && reading(w, order.p[k], x, by) / a->shots->p[a->seen[order.p[k]].shot].sharp > reading(w, order.p[k - 1], x, by) / a->shots->p[a->seen[order.p[k - 1]].shot].sharp; k--) { const uint32_t t = order.p[k]; order.p[k] = order.p[k - 1]; order.p[k - 1] = t; }
        for (size_t k = 0; k < order.n && k < TRIED; k++) {
            const size_t i = order.p[k];
            copy(one.p, x->p, w->all * sizeof(double));
            left[i] = 1;
            const double now = down(w, &one, 25), off = reading(w, i, &one, by) / a->shots->p[a->seen[i].shot].sharp;
            left[i] = 0;
            if (off < 5.) continue;
            gain.p[i] = is - now;
            far.p[i] = off;
            if (gain.p[i] > top) { top = gain.p[i]; which = i; }
        }
        if (which == SIZE_MAX || top < 7.) break;
        // Two readings of one point that are at odds: which is wrong the rest may not know. The one that need be wrong by less, then.
        const size_t first = which;
        for (size_t i = 0; i < a->n; i++) if (a->seen[i].point == a->seen[first].point && gain.p[i] > .7 * top && far.p[i] < far.p[which]) which = i;
        copy(one.p, x->p, w->all * sizeof(double));
        SolveOdd o = {.seen = which, .twin = SIZE_MAX};
        for (size_t i = 0; i < a->n; i++) if (i != which && a->seen[i].point == a->seen[which].point && gain.p[i] > .7 * top) o.twin = a->seen[i].shot;
        left[which] = 1;
        copy(x->p, one.p, w->all * sizeof(double));
        is = down(w, x, 80);
        o.off = reading(w, which, x, o.by);
        PUSH(w->m, out->odd, o);
    }
    for (size_t i = 0; i < out->odd.n; i++) out->odd.p[i].off = reading(w, out->odd.p[i].seen, x, out->odd.p[i].by);
    return is;
}
/// The error of a sum of the numbers sought.
static double spread(Work *w, const double *l, Reals *v) {
    double s = 0.;
    // Half the way of `solved` is enough: the square of what comes of it.
    for (size_t i = 0; i < w->all; i++) { double t = v->p[i]; for (size_t k = 0; k < i; k++) t -= l[i * w->all + k] * v->p[k]; v->p[i] = t / l[i * w->all + i]; s += sq(v->p[i]); }
    return sqrt(s);
}
static bool told(Work *w, Reals *x, const uint8_t *left, Solved *out, const char **why) {
    const SolveAsk *a = w->ask;
    const size_t metres = metres_(w);
    sums(w, x);
    double *l = w->h.p, by[2], sum = 0.;
    size_t many = 0;
    if (!halved(l, w->all, 1e-12)) { *why = "these points say nothing of a camera: give more of them, far from each other"; return false; }
    Reals mean = {0};
    SIZED(w->m, out->off, a->n);
    SIZED(w->m, out->mean, w->cams);
    SIZED(w->m, mean, w->cams);
    FILL(out->mean, 0.);
    FILL(mean, 0.);
    for (size_t i = 0; i < a->n; i++) {
        out->off.p[i] = reading(w, i, x, by);
        if (left[i]) continue;
        const size_t s = a->seen[i].shot;
        out->mean.p[s] += sq(out->off.p[i]); mean.p[s] += 1.;
        sum += sq(out->off.p[i] / a->shots->p[s].sharp); many++;
    }
    for (size_t i = 0; i < w->cams; i++) out->mean.p[i] = sqrt(out->mean.p[i] / most(mean.p[i], 1.));
    // Points that are off by more than is usual make all of it less sure.
    const double worse = most(1., sqrt(sum / most((double)many, 1.))), unit_ = exp(x->p[metres]);
    // Where nobody said where nought is: the lowest at 0, the middle of them over it.
    double lo[3] = {DBL_MAX, DBL_MAX, DBL_MAX}, hi[3] = {-DBL_MAX, -DBL_MAX, -DBL_MAX}, nought[3] = {0., 0., x->p[metres + 2]};
    const size_t across = a->mirror, along = 1 - across;
    nought[along] = x->p[metres + 1];
    bool set[3] = {false, false, false}, turned = false;
    out->sized = false;
    for (int k = 0; k < 3; k++) out->sized |= a->size[k] > 0.;
    for (size_t i = 0; i < w->points; i++) {
        const SolvePoint *p = &a->points->p[i];
        const D3 q = place_(w, x, i);
        turned |= p->pair >= 0 || p->ring >= 0;
        for (int k = 0; k < 3; k++) { set[k] |= p->has[k]; out->sized |= p->has[k] && p->known[k] != 0.; lo[k] = least(lo[k], q.c[k]); hi[k] = most(hi[k], q.c[k]); }
    }
    if (!set[across] && !turned) nought[across] = (lo[across] + hi[across]) / 2.;
    if (!set[along]) nought[along] = (lo[along] + hi[along]) / 2.;
    if (!set[2]) nought[2] = lo[2];
    const D3 zero = d3(nought[0], nought[1], nought[2]);
    Reals v = {0};
    SIZED(w->m, v, w->all);
    for (size_t i = 0; i < w->points; i++) {
        SolvePlace p = {.at = dmul(dsub(place_(w, x, i), zero), unit_)};
        for (size_t k = 0; k < 3; k++) {
            FILL(v, 0.);
            // Against the others, for all of them together may lie anywhere.
            const double n = (double)w->points;
            for (size_t q = 0; q < w->points && n > 1.; q++) { const double by = q == i ? 1. : -1. / (n - 1.); AT(v, point_(w, q) + k) = by; AT(v, metres) += by * place_(w, x, q).c[k]; }
            p.sure.c[k] = spread(w, l, &v) * unit_ * worse;
        }
        PUSH(w->m, out->places, p);
        for (int k = 0; k < 3; k++) if (!isfinite(p.at.c[k]) || !isfinite(p.sure.c[k])) { *why = "no camera fits these points: look at their places again"; return false; }
    }
    // Every camera round the answer's nought.
    for (size_t i = 0; i < w->cams; i++) {
        const double *c = x->p + cam_(i), f = exp(c[LENS]);
        const Ways o = ways_of(c[TURN], c[TILT], c[ROLL]);
        SolveCam q = {.turn = c[TURN] / DEG, .tilt = c[TILT] / DEG, .roll = c[ROLL] / DEG, .f = f, .away = (f / exp(c[SIZE]) - ddot(zero, o.back)) * unit_};
        q.at[0] = (c[ATX] - ddot(zero, o.right)) * unit_;
        q.at[1] = (c[ATY] - ddot(zero, o.up)) * unit_;
        static const int OF[3] = {TURN, TILT, LENS};
        for (int k = 0; k < 3; k++) { FILL(v, 0.); AT(v, cam_(i) + (size_t)OF[k]) = 1.; q.sure[k] = spread(w, l, &v) * worse / (k < 2 ? DEG : 1.); }
        if (!isfinite(q.away) || !(q.away > 0.) || !isfinite(q.at[0]) || !isfinite(q.at[1])) { *why = "no camera fits these points: look at their places again"; return false; }
        PUSH(w->m, out->cams, q);
    }
    return true;
}
static double turned(double d) { const double r = fmod(d + 180., 360.); return (r < 0. ? r + 360. : r) - 180.; }

static bool solve(Mem *own, Mem *m, const SolveAsk *a, Solved *out, const char **why) {
    Work w = {.m = own, .ask = a, .cams = a->shots->n, .points = a->points->n, .loose = 1.};
    for (size_t i = 0; i < w.points; i++) if (a->points->p[i].ring >= (int)w.rings) w.rings = (size_t)a->points->p[i].ring + 1;
    w.all = metres_(&w) + 3;
    if (w.all > MOST) { *why = "that is more points and photographs than one needs: 6 to 12 points do"; return false; }
    SIZED(own, w.x, w.all);
    Reals turn = {0}, best = {0}, one = {0}, other = {0};
    Flags left = {0}, flip = {0}, some = {0};
    SIZED(own, turn, w.cams); SIZED(own, other, w.cams); SIZED(own, flip, w.cams); SIZED(own, left, a->n + 1); SIZED(own, best, w.all); SIZED(own, one, w.all);
    FILL(left, 0); FILL(flip, 0);
    Ids open = {0};
    SIZED(own, some, w.cams);
    FILL(some, 0);
    for (size_t i = 0; i < w.cams; i++) { turn.p[i] = a->shots->p[i].turn; if (!a->shots->p[i].turned) { PUSH(own, open, (uint32_t)i); turn.p[i] = 0.; } }
    if (open.n > 2) { *why = "say about which side each photograph shows: turn 0 the front, 90 its left, 180 the back, -90 its right"; return false; }
    w.left = left.p;
    w.flip = flip.p;
    *out = (Solved){.turned = SIZE_MAX, .swapped = SIZE_MAX};
    double is = DBL_MAX;
    size_t ways = 1;
    for (size_t i = 0; i < open.n; i++) ways *= 8;
    copy(other.p, turn.p, w.cams * sizeof(double));
    for (size_t k = 0; k < ways; k++) {
        if (open.n) other.p[open.p[0]] = 45. * (double)(k % 8);
        if (open.n > 1) other.p[open.p[1]] = 45. * (double)(k / 8);
        const double c = open.n ? found(&w, &one, other.p, 7.) : best_of(&w, &one, other.p);
        // Of two that fit alike the one that is nearer the front.
        if (c < is - .5) { is = c; copy(best.p, one.p, w.all * sizeof(double)); copy(turn.p, other.p, w.cams * sizeof(double)); }
    }
    if (!(is < DBL_MAX)) { *why = "no camera fits these points: look at their places again"; return false; }
    // A side that is said the wrong way round, and left and right exchanged in one photograph, are what goes wrong most: each is tried, and taken when it mends much.
    double held = is;
    size_t sided = 0;
    for (size_t i = 0; i < w.points; i++) sided += a->points->p[i].pair >= 0;
    for (size_t i = 0; i < w.cams && is > 12. && a->n >= 6; i++) for (int k = 0; k < (sided ? 3 : 2); k++) {
        const double t = turned(k ? turn.p[i] + 180. : -turn.p[i]);
        copy(other.p, turn.p, w.cams * sizeof(double));
        FILL(flip, 0);
        if (k == 2) flip.p[i] = 1; else { if (fabs(turned(t - turn.p[i])) < 30.) continue; other.p[i] = t; }
        const double c = best_of(&w, &one, other.p);
        if (c < .4 * is && c < held - 12.) { held = c; copy(best.p, one.p, w.all * sizeof(double)); out->turned = k == 2 ? SIZE_MAX : i; out->swapped = k == 2 ? i : SIZE_MAX; out->turn = t; }
    }
    FILL(flip, 0);
    if (out->swapped != SIZE_MAX) flip.p[out->swapped] = 1;
    if (out->turned != SIZE_MAX) turn.p[out->turned] = out->turn;
    again(&w, turn.p);
    is = down(&w, &best, 40);
    (void)odd_ones(&w, &best, left.p, is, out);
    (void)m;
    return told(&w, &best, left.p, out, why);
}
bool solve_shots(Mem *m, const SolveAsk *ask, Solved *out, const char **why) {
    Mem own;
    mem_open(&own);
    *why = NULL;
    const bool ok = solve(&own, m, ask, out, why);
    MEM_KEEP(m, &own, MEM_ROOT(*out), MEM_ROOT(*why));
    return ok;
}
