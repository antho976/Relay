// One step's sums. Each line holds together by a band: a place to the two before it. What one turn does to another lies outside the band and is brought in by conjugate gradients, which the
// bands, each solved outright, make short.
#include "cord/in.h"

CordSums cord_sums(Mem *m, const CordLays *l) {
    CordSums s = {.m = m};
    size_t room = 0;
    for (size_t i = 0; i < l->n; i++) {
        const size_t n = (size_t)(l->p[i].to - l->p[i].from) * l->p[i].dim, wide_ = l->p[i].dim * 2 + l->p[i].dim;
        PUSH(m, s.band, ((CordBand){.from = s.n, .n = n, .wide = wide_}));
        for (size_t k = 0; k < n; k++) PUSH(m, s.of, (uint32_t)i);
        s.n += n; room += n * wide_;
    }
    SIZED(m, s.held, s.n); SIZED(m, s.g, s.n); SIZED(m, s.all, room); SIZED(m, s.cut, room);
    FILL(s.held, 0);
    size_t at = 0;
    for (size_t i = 0; i < s.band.n; i++) { CordBand *b = &s.band.p[i]; const size_t has = b->n * b->wide; b->all = SPAN(s.all, at, has); b->cut = SPAN(s.cut, at, has); at += has; }
    return s;
}
void cord_sums_clear(CordSums *s) { FILL(s->g, 0.); FILL(s->all, 0.); s->ties.n = 0; }
/// Row a, column b, or the other way round: the lower half is kept.
static void put(CordSums *s, size_t a, size_t b, double v) {
    if (a < b) { const size_t t = a; a = b; b = t; }
    if (AT(s->held, a) || AT(s->held, b)) return;
    const CordBand *w = &AT(s->band, AT(s->of, a));
    if (b < w->from || a - b >= w->wide) return;
    w->all[(a - w->from) * w->wide + (a - b)] += v;
}
static bool in_band(const CordSums *s, size_t a, size_t b) { const CordBand *w = &AT(s->band, AT(s->of, a)); const size_t far = a > b ? a - b : b - a; return AT(s->of, a) == AT(s->of, b) && far + 3 <= w->wide; }
static void tie(CordSums *s, size_t a, size_t b, double k, D3 n) { PUSH(s->m, s->ties, ((CordTie){.a = {(uint32_t)a, UINT32_MAX}, .b = {(uint32_t)b, UINT32_MAX, UINT32_MAX, UINT32_MAX}, .ca = {1., 0.}, .cb = {1., 0., 0., 0.}, .k = k, .n = n})); }
void cord_even(CordSums *s, size_t a, size_t b, double k) {
    if (a == b || in_band(s, a, b)) for (size_t c = 0; c < 3; c++) put(s, a + c, b + c, k);
    else for (int c = 0; c < 3; c++) tie(s, a, b, k, d3(c == 0, c == 1, c == 2));
}
void cord_along(CordSums *s, size_t a, size_t b, double k, D3 n) {
    if (a != b && !in_band(s, a, b)) { tie(s, a, b, k, n); return; }
    for (size_t i = 0; i < 3; i++) for (size_t j = 0; j < 3; j++) if (a != b || i >= j) put(s, a + i, b + j, k * n.c[i] * n.c[j]);
}
void cord_row(CordSums *s, const size_t *at, const D3 *u, size_t n, double is, double k) {
    for (size_t a = 0; a < n; a++) {
        for (size_t c = 0; c < 3; c++) AT(s->g, at[a] + c) += k * is * u[a].c[c];
        for (size_t b = 0; b <= a; b++) if (in_band(s, at[a], at[b])) for (size_t i = 0; i < 3; i++) for (size_t j = 0; j < 3; j++) if (a != b || i >= j) put(s, at[a] + i, at[b] + j, k * u[a].c[i] * u[b].c[j]);
    }
}
typedef struct { CordSums *s; const double *from; double *to; } Bands;
static void cut_some(void *of, size_t from, size_t to) {
    const Bands *o = of;
    for (size_t i = from; i < to; i++) {
        const CordBand *b = &o->s->band.p[i];
        const size_t w = b->wide;
        const uint8_t *held = SPAN(o->s->held, b->from, b->n);
        copy(b->cut, b->all, b->n * w * sizeof(double));
        for (size_t r = 0; r < b->n; r++) {
            double *x = b->cut + r * w;
            if (held[r]) { x[0] = 1.; continue; }
            for (size_t k = r < w - 1 ? r : w - 1; k > 0; k--) {
                const size_t c = r - k;                         // column
                const double *y = b->cut + c * w;
                double sum = x[k];
                for (size_t j = 1; j + k < w && j <= c; j++) sum -= x[k + j] * y[j];
                x[k] = sum / y[0];
            }
            double sum = x[0];
            for (size_t k = 1; k < w && k <= r; k++) sum -= x[k] * x[k];
            x[0] = sqrt(most(sum, 1e-12));
        }
    }
}
static void solve_some(void *of, size_t from, size_t to) {
    const Bands *o = of;
    for (size_t i = from; i < to; i++) {
        const CordBand *b = &o->s->band.p[i];
        const size_t w = b->wide;
        const double *g = o->from + b->from;
        double *x = o->to + b->from;
        for (size_t r = 0; r < b->n; r++) {
            const double *l = b->cut + r * w;
            double sum = g[r];
            for (size_t k = 1; k < w && k <= r; k++) sum -= l[k] * x[r - k];
            x[r] = sum / l[0];
        }
        for (size_t r = b->n; r-- > 0;) {
            const double *l = b->cut + r * w, v = x[r] / l[0];
            x[r] = v;
            for (size_t k = 1; k < w && k <= r; k++) x[r - k] -= l[k] * v;
        }
    }
}
static double held_along(const CordTie *t, const Reals *x, bool b) {
    double sum = 0.;
    for (size_t i = 0; i < (b ? 4u : 2u); i++) {
        const uint32_t at = b ? SPOT(t->b, i) : SPOT(t->a, i);
        if (at == UINT32_MAX) continue;
        const double *v = SPAN(*x, at, 3);
        sum += (b ? SPOT(t->cb, i) : SPOT(t->ca, i)) * (v[0] * t->n.c[0] + v[1] * t->n.c[1] + v[2] * t->n.c[2]);
    }
    return sum;
}
static void give(const CordTie *t, Reals *y, bool b, double f) {
    for (size_t i = 0; i < (b ? 4u : 2u); i++) {
        const uint32_t at = b ? SPOT(t->b, i) : SPOT(t->a, i);
        if (at == UINT32_MAX) continue;
        double *v = SPAN(*y, at, 3);
        const double c = f * (b ? SPOT(t->cb, i) : SPOT(t->ca, i));
        for (size_t k = 0; k < 3; k++) v[k] += c * t->n.c[k];
    }
}
static void times(const CordSums *s, const Reals *x, Reals *y) {
    for (size_t i = 0; i < s->band.n; i++) {
        const CordBand *b = &s->band.p[i];
        const double *v = SPAN(*x, b->from, b->n);
        double *o = SPAN(*y, b->from, b->n);
        for (size_t r = 0; r < b->n; r++) o[r] = 0.;
        for (size_t r = 0; r < b->n; r++) {
            const double *l = b->all + r * b->wide;
            double sum = l[0] * v[r];
            for (size_t k = 1; k < b->wide && k <= r; k++) { sum += l[k] * v[r - k]; o[r - k] += l[k] * v[r]; }
            o[r] += sum;
        }
    }
    // What each does to the other; what it does to itself is in its band.
    for (size_t i = 0; i < s->ties.n; i++) { const CordTie *t = &s->ties.p[i]; const double a = held_along(t, x, false), b = held_along(t, x, true); give(t, y, false, t->k * b); give(t, y, true, t->k * a); }
    for (size_t i = 0; i < s->n; i++) if (s->held.p[i]) y->p[i] = 0.;
}
static double product(const Reals *a, const Reals *b) { double sum = 0.; for (size_t i = 0; i < a->n; i++) sum += a->p[i] * b->p[i]; return sum; }
void cord_solve(CordSums *s, Mem *m, unsigned threads, Reals *x) {
    Mem own;
    mem_open(&own);
    Reals r = {0}, z = {0}, p = {0}, q = {0};
    SIZED(m, *x, s->n);
    SIZED(&own, r, s->n); SIZED(&own, z, s->n); SIZED(&own, p, s->n); SIZED(&own, q, s->n);
    for (size_t i = 0; i < s->n; i++) { x->p[i] = 0.; r.p[i] = s->held.p[i] ? 0. : -s->g.p[i]; z.p[i] = 0.; }
    Bands o = {.s = s, .from = r.p, .to = z.p};
    share(s->band.n, 1, threads, cut_some, &o);
    share(s->band.n, 1, threads, solve_some, &o);
    copy(p.p, z.p, s->n * sizeof(double));
    double rz = product(&r, &z);
    const double begun = rz;
    for (int k = 0; k < 20 && rz > begun * 1e-4 && rz > 1e-300; k++) {
        times(s, &p, &q);
        const double pq = product(&p, &q);
        if (!(pq > 0.)) { if (!k) copy(x->p, z.p, s->n * sizeof(double)); break; }
        const double a = rz / pq;
        for (size_t i = 0; i < s->n; i++) { x->p[i] += a * p.p[i]; r.p[i] -= a * q.p[i]; }
        share(s->band.n, 1, threads, solve_some, &o);
        const double to = product(&r, &z), b = to / rz;
        rz = to;
        for (size_t i = 0; i < s->n; i++) p.p[i] = z.p[i] + b * p.p[i];
    }
    mem_close(&own);
}
