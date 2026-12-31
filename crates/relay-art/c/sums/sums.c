// Arrays in, arrays out, on all threads: see sums.h. Everything is worked out some places at a time (HAND), in plain loops a compiler lays side by side.
#include "sums/sums.h"
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <string.h>

enum { HAND = 64, STEP = 16, LOT = 1 << 14, MOST = 256, DEEP = 24 };
uint32_t sums_is(void) { return SUMS_IS; }

static inline float least(float a, float b) { return a < b ? a : b; }
static inline float most(float a, float b) { return a > b ? a : b; }

// ---- threads: begun for one call and gone with it, so that a Python that forks finds none missing
typedef struct { void (*job)(void *of, size_t from, size_t to, uint32_t who); void *of; size_t n; atomic_size_t next; atomic_uint who; } Shared;
static void *lots(void *of) {
    Shared *s = of;
    const uint32_t who = atomic_fetch_add(&s->who, 1);
    for (size_t at; (at = atomic_fetch_add(&s->next, LOT)) < s->n;) s->job(s->of, at, s->n - at < LOT ? s->n : at + LOT, who);
    return NULL;
}
static uint32_t threads_of(uint32_t asked) { return asked < 1 ? 1 : asked > MOST ? MOST : asked; }
static void shared(size_t n, uint32_t threads, void (*job)(void *of, size_t from, size_t to, uint32_t who), void *of) {
    Shared s = {.job = job, .of = of, .n = n};
    pthread_t t[MOST];
    uint32_t many = 0;
    const size_t all = n / LOT + (n % LOT != 0);
    // One that cannot be had is no matter: the others do its share.
    for (threads = threads_of(threads); many + 1 < threads && many + 1 < all && !pthread_create(&t[many], NULL, lots, &s);) many++;
    lots(&s);
    for (uint32_t i = 0; i < many; i++) pthread_join(t[i], NULL);
}

// ---- places
typedef struct { atomic_llong bad; } Bad;
static void is_bad(Bad *b, size_t at) { long long was = atomic_load(&b->bad); while ((was < 0 || (long long)at < was) && !atomic_compare_exchange_weak(&b->bad, &was, (long long)at)) { } }
/// `n` places from `from` on, as doubles; false, and told, where one of them is none.
static bool places(const SumsAt *at, size_t from, size_t n, double *restrict x, double *restrict y, double *restrict z, Bad *bad) {
    const size_t w = at->wide;
    if (at->fine) { const double *p = (const double *)at->p + from * w; for (size_t i = 0; i < n; i++) { x[i] = p[i * w]; y[i] = p[i * w + 1]; z[i] = w == 3 ? p[i * w + 2] : 0.; } }
    else { const float *p = (const float *)at->p + from * w; for (size_t i = 0; i < n; i++) { x[i] = (double)p[i * w]; y[i] = (double)p[i * w + 1]; z[i] = w == 3 ? (double)p[i * w + 2] : 0.; } }
    int good = 1;
    for (size_t i = 0; i < n; i++) good &= (fabs(x[i]) <= SUMS_FAR) & (fabs(y[i]) <= SUMS_FAR) & (fabs(z[i]) <= SUMS_FAR);
    for (size_t i = 0; i < n && !good; i++) if (!(fabs(x[i]) <= SUMS_FAR && fabs(y[i]) <= SUMS_FAR && fabs(z[i]) <= SUMS_FAR)) { is_bad(bad, from + i); return false; }
    return true;
}
/// Up to a whole STEP, so that every loop is whole; what stands there is worked out and thrown away.
static size_t whole(size_t n) { return (n + STEP - 1) / STEP * STEP; }

// ---- noise and cells: a grid of numbers nobody could guess
static inline uint32_t stir(uint32_t h) { h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; return h ^ h >> 15; }
enum { GX = 0x9e3779b1, GY = 0x85ebca77, GZ = 0xc2b2ae3d };
/// Which cell of the grid, by its number round 2^32, and how far into it.
static inline float into(double x, uint32_t *cell) {
    const double f = floor(x), k = f - 4294967296. * floor(f * (1. / 4294967296.) + .5);
    // Beyond 2^84 a double has no whole numbers left to tell cells apart by, and k may be any.
    *cell = (uint32_t)(int32_t)(k >= -2147483648. && k <= 2147483647. ? k : 0.);
    return (float)(x - f);
}
static inline float ease(float t) { return t * t * t * (t * (t * 6.f - 15.f) + 10.f); }
static inline float mixed(float a, float b, float t) { return a + (b - a) * t; }
static inline float way(uint32_t h, int shift) { return (float)(int32_t)(h >> shift & 1023u) * (2.f / 1023.f) - 1.f; }
static inline float lean3(uint32_t h, float x, float y, float z) { h = stir(h); return way(h, 0) * x + way(h, 10) * y + way(h, 20) * z; }
static inline float lean2(uint32_t h, float x, float y) { h = stir(h); return way(h, 0) * x + way(h, 10) * y; }
typedef struct { const SumsAt *at; Bad bad; double by[3]; uint32_t octaves, seed; bool ridge; float share[32], even; float *out, *next, *which; float jitter; } Grid;

static void noise_lot(void *of, size_t from, size_t to, uint32_t who) {
    Grid *g = of;
    (void)who;
    const bool flat = g->at->wide == 2, ridge = g->ridge;
    for (size_t at = from; at < to; at += HAND) {
        const size_t n = to - at < HAND ? to - at : HAND, m = whole(n);
        double x[HAND] = {0}, y[HAND] = {0}, z[HAND] = {0};
        float sum[HAND] = {0};
        if (!places(g->at, at, n, x, y, z, &g->bad)) return;
        double fine = 1.;
        for (uint32_t o = 0; o < g->octaves; o++, fine *= 2.) {
            // Each octave has a grid of its own, its lines nowhere on those of the others, nor on those a maker's own grid of places has.
            const uint32_t s = stir(g->seed * 0x9e3779b9u + o * 0x7f4a7c15u + 0x3c6ef372u);
            const double kx = g->by[0] * fine, ky = g->by[1] * fine, kz = g->by[2] * fine, sx = (s & 1023) / 1024. + .000317, sy = (s >> 10 & 1023) / 1024. + .000271, sz = (s >> 20 & 1023) / 1024. + .000193;
            const float share = g->share[o];
            float v[HAND];
            if (flat) for (size_t i = 0; i < m; i++) {
                uint32_t cx, cy;
                const float a = into(x[i] * kx + sx, &cx), b = into(y[i] * ky + sy, &cy);
                const uint32_t h = cx * GX + cy * GY + s;
                v[i] = 1.96f * mixed(mixed(lean2(h, a, b), lean2(h + GX, a - 1.f, b), ease(a)), mixed(lean2(h + GY, a, b - 1.f), lean2(h + GX + GY, a - 1.f, b - 1.f), ease(a)), ease(b));
            } else for (size_t i = 0; i < m; i++) {
                uint32_t cx, cy, cz;
                const float a = into(x[i] * kx + sx, &cx), b = into(y[i] * ky + sy, &cy), c = into(z[i] * kz + sz, &cz), u = ease(a), w = ease(b);
                const uint32_t h = cx * GX + cy * GY + cz * GZ + s, k = h + GZ;
                const float low = mixed(mixed(lean3(h, a, b, c), lean3(h + GX, a - 1.f, b, c), u), mixed(lean3(h + GY, a, b - 1.f, c), lean3(h + GX + GY, a - 1.f, b - 1.f, c), u), w);
                const float high = mixed(mixed(lean3(k, a, b, c - 1.f), lean3(k + GX, a - 1.f, b, c - 1.f), u), mixed(lean3(k + GY, a, b - 1.f, c - 1.f), lean3(k + GX + GY, a - 1.f, b - 1.f, c - 1.f), u), w);
                v[i] = 1.72f * mixed(low, high, ease(c));
            }
            if (ridge) for (size_t i = 0; i < m; i++) { const float t = 1.f - fabsf(v[i]), r = t > 0.f ? t : 0.f; sum[i] += share * r * r; }
            else for (size_t i = 0; i < m; i++) sum[i] += share * v[i];
        }
        for (size_t i = 0; i < n; i++) g->out[at + i] = sum[i] * g->even;
    }
}
int64_t sums_noise(const SumsAt *at, const double size[3], uint32_t octaves, double rough, uint32_t seed, uint32_t ridge, float *out) {
    Grid g = {.at = at, .bad = {-1}, .by = {1. / size[0], 1. / size[1], 1. / size[2]}, .octaves = octaves < 32 ? octaves : 32, .seed = seed, .ridge = ridge, .out = out};
    double all = 0., k = 1.;
    for (uint32_t o = 0; o < g.octaves; o++, k *= rough) { g.share[o] = (float)k; all += ridge ? k : k * k; }
    // The same spread however many octaves there are; ridges stay within 0 and 1.
    g.even = (float)(ridge ? 1. / all : 1. / sqrt(all));
    shared(at->n, at->threads, noise_lot, &g);
    return atomic_load(&g.bad.bad);
}

typedef struct { float a[HAND], b[HAND], c[HAND], near[HAND], next[HAND]; uint32_t h[HAND], who[HAND]; } Hand;
static inline float seat(uint32_t h, int shift, float jitter) { return .5f + jitter * (((float)(int32_t)(h >> shift & 1023u) + .5f) * (1.f / 1024.f) - .5f); }
/// The point of the cell that lies so many cells off, held against the nearest two of each place.
static inline void one_cell(Hand *restrict q, size_t m, int i, int j, int k, bool flat, float jitter) {
    const uint32_t off = (uint32_t)i * GX + (uint32_t)j * GY + (uint32_t)k * GZ;
    const float x = (float)i, y = (float)j, z = (float)k;
    for (size_t e = 0; e < m; e++) {
        const uint32_t h = stir(q->h[e] + off);
        const float u = x + seat(h, 0, jitter) - q->a[e], v = y + seat(h, 10, jitter) - q->b[e], w = flat ? 0.f : z + seat(h, 20, jitter) - q->c[e], d = u * u + v * v + w * w;
        const float was = q->near[e], then = d < was ? was : d;
        q->next[e] = then < q->next[e] ? then : q->next[e];
        q->who[e] = d < was ? h : q->who[e];
        q->near[e] = d < was ? d : was;
    }
}
static void cells_lot(void *of, size_t from, size_t to, uint32_t who) {
    Grid *g = of;
    (void)who;
    const bool flat = g->at->wide == 2;
    const uint32_t s = stir(g->seed * 0x9e3779b9u + 0x1b873593u);
    for (size_t at = from; at < to; at += HAND) {
        const size_t n = to - at < HAND ? to - at : HAND, m = whole(n);
        double x[HAND] = {0}, y[HAND] = {0}, z[HAND] = {0};
        Hand q, far;
        if (!places(g->at, at, n, x, y, z, &g->bad)) return;
        for (size_t i = 0; i < HAND; i++) {
            uint32_t cx, cy, cz;
            q.a[i] = into(x[i] * g->by[0], &cx); q.b[i] = into(y[i] * g->by[1], &cy); q.c[i] = into(z[i] * g->by[2], &cz);
            q.h[i] = cx * GX + cy * GY + cz * GZ + s; q.who[i] = 0; q.near[i] = q.next[i] = 99.f;
        }
        for (int k = flat ? 0 : -1; k <= (flat ? 0 : 1); k++) for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
            if (flat) one_cell(&q, m, i, j, 0, true, g->jitter); else one_cell(&q, m, i, j, k, false, g->jitter);
        }
        // A cell farther off can have the second nearest, seldom the nearest, where that is farther than the edge of what was looked at.
        size_t of_[HAND], many = 0;
        for (size_t i = 0; i < n; i++) {
            const float a = least(q.a[i], 1.f - q.a[i]), b = least(q.b[i], 1.f - q.b[i]), c = flat ? 1.f : least(q.c[i], 1.f - q.c[i]), edge = 1.f + least(least(a, b), c);
            if (q.next[i] <= edge * edge * .9999f) continue;
            far.a[many] = q.a[i]; far.b[many] = q.b[i]; far.c[many] = q.c[i]; far.h[many] = q.h[i]; far.who[many] = q.who[i]; far.near[many] = q.near[i]; far.next[many] = q.next[i];
            of_[many++] = i;
        }
        if (many) {
            for (size_t i = many; i < whole(many); i++) { far.a[i] = far.a[0]; far.b[i] = far.b[0]; far.c[i] = far.c[0]; far.h[i] = far.h[0]; far.who[i] = far.who[0]; far.near[i] = far.near[0]; far.next[i] = far.next[0]; }
            for (int k = flat ? 0 : -2; k <= (flat ? 0 : 2); k++) for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) if (i * i == 4 || j * j == 4 || k * k == 4) {
                if (flat) one_cell(&far, whole(many), i, j, 0, true, g->jitter); else one_cell(&far, whole(many), i, j, k, false, g->jitter);
            }
            for (size_t i = 0; i < many; i++) { q.near[of_[i]] = far.near[i]; q.next[of_[i]] = far.next[i]; q.who[of_[i]] = far.who[i]; }
        }
        for (size_t i = 0; i < n; i++) { g->out[at + i] = sqrtf(q.near[i]); g->next[at + i] = sqrtf(q.next[i]); g->which[at + i] = (float)(int32_t)(stir(q.who[i] + 0x5bd1e995u) >> 8) * (1.f / 16777216.f); }
    }
}
int64_t sums_cells(const SumsAt *at, const double size[3], uint32_t seed, double jitter, float *near, float *next, float *which) {
    Grid g = {.at = at, .bad = {-1}, .by = {1. / size[0], 1. / size[1], 1. / size[2]}, .seed = seed, .jitter = (float)jitter, .out = near, .next = next, .which = which};
    shared(at->n, at->threads, cells_lot, &g);
    return atomic_load(&g.bad.bad);
}

// ---- distances to many pieces: a lot of places is halved until few are left close together, and at each halving the pieces that none of them can be
// nearest to are left out. What is left out never says anything of a place it is left out for, so the answer is the one all pieces together give.
/// A place in two floats, whose difference to another such is as good as one of doubles.
typedef struct { float *x[3], *l[3]; uint32_t *no; } Lay;
typedef struct { const uint32_t *p; size_t n; const uint32_t *cross; size_t crosses; bool in; } Few;       // cross, in: outline's alone
/// A piece of a line from `a` on, `e` its way and `len` how long; a ball: its middle and its axes, each by one through its half axis.
typedef struct { float a[3], l[3], e[3], len, r, slope, lean, at, per; uint32_t line; } Piece;
typedef struct { float a[3], l[3], e[9], by[3], least, most; } Ball;
typedef struct { float a[2], l[2], b[2], bl[2], e[2], by; } Edge;       // from a to b; by: one through its length squared
typedef struct Sum Sum;
struct Sum {
    const SumsAt *at;
    Bad bad;
    size_t n;
    const Piece *pieces; const Ball *balls; const Edge *edges;
    const float *melt;
    bool melts;
    float large;                                                        // the largest radius: what is worked out with it is off by so much more
    void (*fewer)(const Sum *s, const float c[3], const float half[3], const Few *of, Few *to, uint32_t *room, float *say);
    void (*hand)(const Sum *s, const Lay *at, size_t from, size_t n, const Few *of, size_t base);
    float *out, *along, *wide; int32_t *which;
    uint8_t *room; size_t each;
};
/// Of a room: the lay, a float a piece, and the lists of all the halvings: each is at most three quarters of the one before it, or that one itself.
static size_t room_each(size_t n) { return ((size_t)LOT * 7 + n * (1 + 2 * 5) + 256) / 16 * 64; }
size_t sums_room(size_t pieces, uint32_t threads) { return (size_t)threads_of(threads) * room_each(pieces) + 64 + pieces * sizeof(Ball); }

static inline float two(double x, float *low) { const float h = (float)x; *low = (float)(x - (double)h); return h; }
static inline float melted(float a, float b, float k) {
    const float d = fabsf(a - b), h = d < k ? (k - d) / k : 0.f;
    return least(a, b) - h * h * h * k * (1.f / 6.f);
}
static void halved(const Sum *s, Lay *l, size_t from, size_t to, const Few *of, uint32_t *room, float *say, size_t base, int deep) {
    float c[3], half[3];
    int wide = 0;
    for (int k = 0; k < 3; k++) {
        const float *x = l->x[k];
        float a = x[from], b = x[from];
        for (size_t i = from; i < to; i++) { a = least(a, x[i]); b = most(b, x[i]); }
        c[k] = a + (b - a) * .5f;
        // With what the low halves have, and what was lost in these three lines.
        half[k] = (b - a) * .5f + (fabsf(a) + fabsf(b)) * 3e-7f;
        if (b - a > half[wide] * 2.f) wide = k;
    }
    Few few;
    s->fewer(s, c, half, of, &few, room, say);
    if (few.p != of->p) room += few.n;
    if (few.cross != of->cross) room += few.crosses;
    if (to - from <= HAND || few.n + few.crosses <= 6 || deep == DEEP) { for (size_t i = from; i < to; i += HAND) s->hand(s, l, i, to - i < HAND ? to - i : HAND, &few, base); return; }
    size_t i = from, j = to;
    const float *x = l->x[wide];
    while (i < j) {
        if (x[i] < c[wide]) { i++; continue; }
        j--;
        for (int k = 0; k < 3; k++) { float t = l->x[k][i]; l->x[k][i] = l->x[k][j]; l->x[k][j] = t; t = l->l[k][i]; l->l[k][i] = l->l[k][j]; l->l[k][j] = t; }
        const uint32_t t = l->no[i]; l->no[i] = l->no[j]; l->no[j] = t;
    }
    if (i == from || i == to) { for (i = from; i < to; i += HAND) s->hand(s, l, i, to - i < HAND ? to - i : HAND, &few, base); return; }
    halved(s, l, from, i, &few, room, say, base, deep + 1);
    halved(s, l, i, to, &few, room, say, base, deep + 1);
}
static void sum_lot(void *of, size_t from, size_t to, uint32_t who) {
    Sum *s = of;
    float *f = (float *)(void *)(s->room + who * s->each);
    Lay l;
    for (int k = 0; k < 3; k++) { l.x[k] = f; f += LOT; l.l[k] = f; f += LOT; }
    l.no = (uint32_t *)(void *)f; f += LOT;
    float *say = f; f += s->n;
    for (size_t at = from; at < to; at += HAND) {
        double p[3][HAND];
        const size_t n = to - at < HAND ? to - at : HAND;
        if (!places(s->at, at, n, p[0], p[1], p[2], &s->bad)) return;
        for (int k = 0; k < 3; k++) for (size_t i = 0; i < n; i++) l.x[k][at - from + i] = two(p[k][i], &l.l[k][at - from + i]);
        for (size_t i = 0; i < n; i++) l.no[at - from + i] = (uint32_t)(at - from + i);
    }
    uint32_t *room = (uint32_t *)(void *)f;
    for (uint32_t i = 0; i < s->n; i++) room[i] = i;
    const Few all = {.p = room, .n = s->n, .cross = s->edges ? room : NULL, .crosses = s->edges ? s->n : 0};
    halved(s, &l, 0, to - from, &all, room + s->n, say, from, 0);
}
/// A list that lost less than a quarter is not worth a new one: the old one stands.
static void kept(Few *to, const Few *of, uint32_t *room, size_t n) { const bool worth = n + n / 3 <= of->n; to->p = worth ? room : of->p; to->n = worth ? n : of->n; }
static float across(const float half[3]) { return sqrtf(half[0] * half[0] + half[1] * half[1] + half[2] * half[2]) * 1.000001f; }

/// Those that can matter, by the least and the most each says over a ball of places. 
typedef struct { float best, under; size_t n; } Run;
/// One more thing (a line, a ball) that says `low` to `high` and flows over `k`: whether it can matter; `*anew`: nothing before it does.
static bool matters(Run *r, float low, float high, float k, float large, bool *anew) {
    const float slack = (fabsf(low) + fabsf(high) + k + large) * 4e-6f;
    *anew = false;
    if (low - slack >= r->best + k) return false;
    if (high + slack <= r->under - k) { *anew = true; r->under = low - slack; }
    else r->under = r->under < 1e30f ? melted(r->under, low, k) - slack : low - slack;
    r->best = least(r->best, high + slack);
    return true;
}

// ---- strokes
static inline float to_piece(const Piece *q, float x, float y, float z) {
    const float u = x * q->e[0] + y * q->e[1] + z * q->e[2], a = x - u * q->e[0], b = y - u * q->e[1], c = z - u * q->e[2], h = a * a + b * b + c * c;
    float t = u + sqrtf(h) * q->lean;
    t = t > 0.f ? t : 0.f;
    t = t < q->len ? t : q->len;
    return sqrtf(h + (t - u) * (t - u)) - (q->r + q->slope * t);
}
static void strokes_fewer(const Sum *s, const float c[3], const float half[3], const Few *of, Few *to, uint32_t *room, float *say) {
    const float wide = across(half);
    float top = 3e38f;
    size_t n = 0;
    for (size_t i = 0; i < of->n; i++) { const Piece *q = &s->pieces[of->p[i]]; say[i] = to_piece(q, c[0] - q->a[0], c[1] - q->a[1], c[2] - q->a[2]); top = least(top, say[i]); }
    *to = (Few){0};
    if (!s->melts) {
        const float edge = top + 2.f * wide + (fabsf(top) + wide + s->large) * 1e-5f;
        for (size_t i = 0; i < of->n; i++) { room[n] = of->p[i]; n += say[i] - fabsf(say[i]) * 1e-5f <= edge; }
        kept(to, of, room, n);
        return;
    }
    Run r = {.best = 3e38f, .under = 3e38f};
    for (size_t i = 0, j; i < of->n; i = j) {
        const uint32_t line = s->pieces[of->p[i]].line;
        float near = 3e38f;
        for (j = i; j < of->n && s->pieces[of->p[j]].line == line; j++) near = least(near, say[j]);
        bool anew;
        if (!matters(&r, near - wide, near + wide, s->melt[line], s->large, &anew)) continue;
        if (anew) n = 0;
        const float edge = near + 2.f * wide + (fabsf(near) + wide + s->large) * 1e-5f;
        for (size_t k = i; k < j; k++) if (say[k] - fabsf(say[k]) * 1e-5f <= edge) room[n++] = of->p[k];
    }
    kept(to, of, room, n);
}
typedef struct { float x[3][HAND], l[3][HAND]; } Close;
static void close_by(Close *q, const Lay *at, size_t from, size_t n) {
    for (int k = 0; k < 3; k++) {
        memcpy(q->x[k], at->x[k] + from, n * sizeof(float));
        memcpy(q->l[k], at->l[k] + from, n * sizeof(float));
        for (size_t i = n; i < whole(n); i++) { q->x[k][i] = q->x[k][0]; q->l[k][i] = q->l[k][0]; }
    }
}
/// `alike`: the least of the squares is found first, and the one radius taken off at the end. `where`: also which and where on it.
static inline __attribute__((always_inline)) void strokes_some(const Sum *s, const Lay *at, size_t from, size_t n, const Few *of, size_t base, bool alike, bool where, bool melts) {
    Close q;
    close_by(&q, at, from, n);
    const size_t m = whole(n);
    float best[HAND], here[HAND], sum[HAND], along[HAND];
    int32_t no[HAND];
    for (size_t i = 0; i < HAND; i++) { best[i] = here[i] = sum[i] = 3e38f; along[i] = 0.f; no[i] = 0; }
    for (size_t j = 0; j < of->n; j++) {
        const Piece *restrict p = &s->pieces[of->p[j]];
        const int32_t me = (int32_t)of->p[j];
        for (size_t i = 0; i < m; i++) {
            const float x = (q.x[0][i] - p->a[0]) + (q.l[0][i] - p->l[0]), y = (q.x[1][i] - p->a[1]) + (q.l[1][i] - p->l[1]), z = (q.x[2][i] - p->a[2]) + (q.l[2][i] - p->l[2]);
            const float u = x * p->e[0] + y * p->e[1] + z * p->e[2], a = x - u * p->e[0], b = y - u * p->e[1], c = z - u * p->e[2], h = a * a + b * b + c * c;
            float t = alike ? u : u + sqrtf(h) * p->lean;
            t = t > 0.f ? t : 0.f;
            t = t < p->len ? t : p->len;
            const float d2 = h + (t - u) * (t - u), d = alike ? d2 : sqrtf(d2) - (p->r + p->slope * t);
            if (where) { along[i] = d < best[i] ? t : along[i]; no[i] = d < best[i] ? me : no[i]; }
            best[i] = d < best[i] ? d : best[i];
            if (melts) here[i] = d < here[i] ? d : here[i];
        }
        if (melts && (j + 1 == of->n || s->pieces[of->p[j + 1]].line != p->line)) {
            const float k = s->melt[p->line], r = p->r;
            for (size_t i = 0; i < m; i++) { const float d = alike ? sqrtf(here[i]) - r : here[i]; sum[i] = melted(sum[i], d, k); here[i] = 3e38f; }
        }
    }
    if (!melts) { const float r = s->pieces[0].r; for (size_t i = 0; i < m; i++) sum[i] = alike ? sqrtf(best[i]) - r : best[i]; }
    for (size_t i = 0; i < n; i++) s->out[base + at->no[from + i]] = sum[i];
    if (where) for (size_t i = 0; i < n; i++) {
        const size_t to = base + at->no[from + i];
        const Piece *p = &s->pieces[no[i]];
        s->which[to] = (int32_t)p->line;
        s->along[to] = p->at + least(along[i] * p->per, 1.f);
        s->wide[to] = p->r + p->slope * along[i];
    }
}
#define HANDS(name, alike, where, melts) static void name(const Sum *s, const Lay *at, size_t from, size_t n, const Few *of, size_t base) { strokes_some(s, at, from, n, of, base, alike, where, melts); }
HANDS(strokes_0, false, false, false) HANDS(strokes_1, true, false, false) HANDS(strokes_2, false, true, false) HANDS(strokes_3, true, true, false)
HANDS(strokes_4, false, false, true) HANDS(strokes_5, true, false, true) HANDS(strokes_6, false, true, true) HANDS(strokes_7, true, true, true)
static int64_t summed(Sum *s, void *room, size_t held) {
    s->each = room_each(held);
    s->room = room;
    shared(s->at->n, s->at->threads, sum_lot, s);
    return atomic_load(&s->bad.bad);
}
/// Behind what the threads have: the pieces, as they are worked with.
static void *behind(void *room, size_t held, uint32_t threads) { return (uint8_t *)room + (size_t)threads_of(threads) * room_each(held); }
int64_t sums_strokes(const SumsAt *at, const double *points, const double *radius, const uint32_t *first, uint32_t lines, const float *melt, void *room, float *out, int32_t *which, float *along, float *wide) {
    static void (*const BY[])(const Sum *, const Lay *, size_t, size_t, const Few *, size_t) = {strokes_0, strokes_1, strokes_2, strokes_3, strokes_4, strokes_5, strokes_6, strokes_7};
    const size_t held = first[lines];
    Piece *p = behind(room, held, at->threads);
    size_t n = 0;
    bool alike = true, melts = false;
    float large = 0.f;
    for (uint32_t i = 0; i < lines; i++) {
        const uint32_t from = first[i], many = first[i + 1] - from;
        melts |= melt[i] > 0.f;
        for (uint32_t j = 0; j < (many > 1 ? many - 1 : 1); j++) {
            const size_t a = from + j, b = many > 1 ? a + 1 : a;
            const double *u = points + a * 3, *v = points + b * 3, x = v[0] - u[0], y = v[1] - u[1], z = v[2] - u[2], len = sqrt(x * x + y * y + z * z), more = radius[b] - radius[a];
            large = most(large, most((float)radius[a], (float)radius[b]));
            alike &= radius[a] == radius[0] && radius[b] == radius[0];
            Piece q = {.line = i, .at = (float)j};
            // One end's ball holds all the rest in it, or there is no rest.
            const bool ball = len < 1e-12 || fabs(more) >= len * .999999, end = ball && more > 0.;
            for (int k = 0; k < 3; k++) q.a[k] = two(end ? v[k] : u[k], &q.l[k]);
            q.r = (float)(end ? radius[b] : radius[a]);
            if (end) q.at += 1.f;
            if (!ball) {
                const double slope = more / len;
                q.e[0] = (float)(x / len); q.e[1] = (float)(y / len); q.e[2] = (float)(z / len);
                q.len = (float)len; q.per = (float)(1. / len); q.slope = (float)slope; q.lean = (float)(slope / sqrt(1. - slope * slope));
            }
            p[n++] = q;
        }
    }
    Sum s = {.at = at, .bad = {-1}, .n = n, .pieces = p, .melt = melt, .melts = melts, .large = large, .fewer = strokes_fewer, .hand = BY[alike + 2 * (which != NULL) + 4 * melts], .out = out, .which = which, .along = along, .wide = wide};
    return summed(&s, room, held);
}

// ---- outlines
static void edges_fewer(const Sum *s, const float c[3], const float half[3], const Few *of, Few *to, uint32_t *room, float *say) {
    const float wide = sqrtf(half[0] * half[0] + half[1] * half[1]) * 1.000001f;
    float top = 3e38f;
    size_t n = 0;
    for (size_t i = 0; i < of->n; i++) {
        const Edge *q = &s->edges[of->p[i]];
        const float x = c[0] - q->a[0], y = c[1] - q->a[1];
        float t = (x * q->e[0] + y * q->e[1]) * q->by;
        t = t > 0.f ? t : 0.f;
        t = t < 1.f ? t : 1.f;
        const float u = x - t * q->e[0], v = y - t * q->e[1];
        say[i] = sqrtf(u * u + v * v);
        top = least(top, say[i]);
    }
    const float edge = (top + 2.f * wide) * 1.00001f + (fabsf(c[0]) + fabsf(c[1])) * 1e-6f;
    for (size_t i = 0; i < of->n; i++) { room[n] = of->p[i]; n += say[i] * .99999f <= edge; }
    *to = (Few){.in = of->in};
    kept(to, of, room, n);
    if (to->p != of->p) room += n;
    // Of the edges a ray to the right meets: those beside or above all of these places say nothing, and those that it meets from every one of them are counted here.
    const float left = c[0] - half[0], right = c[0] + half[0], low = c[1] - half[1], high = c[1] + half[1];
    bool in = of->in;
    n = 0;
    for (size_t i = 0; i < of->crosses; i++) {
        const Edge *q = &s->edges[of->cross[i]];
        const float slack = (fabsf(q->a[0]) + fabsf(q->a[1]) + fabsf(q->b[0]) + fabsf(q->b[1])) * 1e-6f, a = least(q->a[1], q->b[1]), b = most(q->a[1], q->b[1]);
        if (b + slack < low || a - slack > high || most(q->a[0], q->b[0]) + slack < left) continue;
        if (a + slack < low && b - slack > high && least(q->a[0], q->b[0]) - slack > right) { in = !in; continue; }
        room[n++] = of->cross[i];
    }
    const bool worth = n + n / 3 <= of->crosses;
    to->cross = worth ? room : of->cross;
    to->crosses = worth ? n : of->crosses;
    if (worth) to->in = in;
}
static void edges_hand(const Sum *s, const Lay *at, size_t from, size_t n, const Few *of, size_t base) {
    Close q;
    close_by(&q, at, from, n);
    const size_t m = whole(n);
    float best[HAND];
    uint32_t in[HAND];
    for (size_t i = 0; i < HAND; i++) { best[i] = 3e38f; in[i] = of->in; }
    for (size_t j = 0; j < of->n; j++) {
        const Edge *restrict p = &s->edges[of->p[j]];
        for (size_t i = 0; i < m; i++) {
            const float x = (q.x[0][i] - p->a[0]) + (q.l[0][i] - p->l[0]), y = (q.x[1][i] - p->a[1]) + (q.l[1][i] - p->l[1]);
            float t = (x * p->e[0] + y * p->e[1]) * p->by;
            t = t > 0.f ? t : 0.f;
            t = t < 1.f ? t : 1.f;
            const float u = x - t * p->e[0], v = y - t * p->e[1], d = u * u + v * v;
            best[i] = d < best[i] ? d : best[i];
        }
    }
    for (size_t j = 0; j < of->crosses; j++) {
        const Edge *restrict p = &s->edges[of->cross[j]];
        const float up = p->e[1] > 0.f ? 1.f : -1.f;
        for (size_t i = 0; i < m; i++) {
            // Two edges that meet ask the same of the point they share, so a ray through it goes through one of them.
            const float x = (q.x[0][i] - p->a[0]) + (q.l[0][i] - p->l[0]), y = (q.x[1][i] - p->a[1]) + (q.l[1][i] - p->l[1]), y1 = (q.x[1][i] - p->b[1]) + (q.l[1][i] - p->bl[1]);
            const uint32_t over = (y < 0.f) ^ (y1 < 0.f), before = (x * p->e[1] - y * p->e[0]) * up < 0.f;
            in[i] ^= over & before;
        }
    }
    for (size_t i = 0; i < n; i++) { const float d = sqrtf(best[i]); s->out[base + at->no[from + i]] = in[i] ? -d : d; }
}
int64_t sums_outline(const SumsAt *at, const double *points, const uint32_t *first, uint32_t lines, void *room, float *out) {
    const size_t held = first[lines];
    Edge *p = behind(room, held, at->threads);
    for (uint32_t i = 0; i < lines; i++) for (uint32_t j = first[i]; j < first[i + 1]; j++) {
        const double *u = points + (size_t)j * 2, *v = points + (size_t)(j + 1 < first[i + 1] ? j + 1 : first[i]) * 2, x = v[0] - u[0], y = v[1] - u[1], len = x * x + y * y;
        Edge q = {.e = {(float)x, (float)y}, .by = len < 1e-24 ? 0.f : (float)(1. / len)};
        for (int k = 0; k < 2; k++) { q.a[k] = two(u[k], &q.l[k]); q.b[k] = two(v[k], &q.bl[k]); }
        p[j] = q;
    }
    Sum s = {.at = at, .bad = {-1}, .n = held, .edges = p, .fewer = edges_fewer, .hand = edges_hand, .out = out};
    return summed(&s, room, held);
}

// ---- ellipsoids: about how far, as everybody has it: k (k - 1) / |q / r r|, k = |q / r|. It is 0 on the skin, right close to it and too little or too much
// farther off, by no more than the axes differ.
static void balls_fewer(const Sum *s, const float c[3], const float half[3], const Few *of, Few *to, uint32_t *room, float *say) {
    const float wide = across(half);
    size_t n = 0;
    for (size_t i = 0; i < of->n; i++) {
        const Ball *q = &s->balls[of->p[i]];
        const float x = c[0] - q->a[0], y = c[1] - q->a[1], z = c[2] - q->a[2];
        const float a = (x * q->e[0] + y * q->e[1] + z * q->e[2]) * q->by[0], b = (x * q->e[3] + y * q->e[4] + z * q->e[5]) * q->by[1], d = (x * q->e[6] + y * q->e[7] + z * q->e[8]) * q->by[2];
        say[i] = sqrtf(a * a + b * b + d * d);
    }
    Run r = {.best = 3e38f, .under = 3e38f};
    for (size_t i = 0; i < of->n; i++) {
        const Ball *q = &s->balls[of->p[i]];
        const float more = wide / q->least, l = say[i] * .99999f - more - 1.f - 1e-5f, h = say[i] * 1.00001f + more - 1.f + 1e-5f;
        bool anew;
        if (!matters(&r, l * (l > 0.f ? q->least : q->most), h * (h > 0.f ? q->most : q->least), s->melt[of->p[i]], 0.f, &anew)) continue;
        if (anew) n = 0;
        room[n++] = of->p[i];
    }
    *to = (Few){0};
    kept(to, of, room, n);
}
static inline __attribute__((always_inline)) void balls_some(const Sum *s, const Lay *at, size_t from, size_t n, const Few *of, size_t base, bool turned) {
    Close q;
    close_by(&q, at, from, n);
    const size_t m = whole(n);
    float best[HAND], sum[HAND];
    int32_t no[HAND];
    for (size_t i = 0; i < HAND; i++) { best[i] = sum[i] = 3e38f; no[i] = 0; }
    for (size_t j = 0; j < of->n; j++) {
        const Ball *restrict p = &s->balls[of->p[j]];
        const int32_t me = (int32_t)of->p[j];
        const float k = s->melt[of->p[j]], small = p->least, bx = small * p->by[0], by = small * p->by[1], bz = small * p->by[2];
        for (size_t i = 0; i < m; i++) {
            const float x = (q.x[0][i] - p->a[0]) + (q.l[0][i] - p->l[0]), y = (q.x[1][i] - p->a[1]) + (q.l[1][i] - p->l[1]), z = (q.x[2][i] - p->a[2]) + (q.l[2][i] - p->l[2]);
            const float a = (turned ? x * p->e[0] + y * p->e[1] + z * p->e[2] : x) * p->by[0], b = (turned ? x * p->e[3] + y * p->e[4] + z * p->e[5] : y) * p->by[1], c = (turned ? x * p->e[6] + y * p->e[7] + z * p->e[8] : z) * p->by[2];
            // The second is the first with each axis once more by its own, the least of them held out of it so that it stays a number.
            const float u = a * bx, v = b * by, w = c * bz, one = sqrtf(a * a + b * b + c * c), next = sqrtf(u * u + v * v + w * w);
            const float d = next > 1e-15f ? one * (one - 1.f) * small / next : -small;
            no[i] = d < best[i] ? me : no[i];
            best[i] = d < best[i] ? d : best[i];
            sum[i] = melted(sum[i], d, k);
        }
    }
    for (size_t i = 0; i < n; i++) s->out[base + at->no[from + i]] = sum[i];
    if (s->which) for (size_t i = 0; i < n; i++) s->which[base + at->no[from + i]] = no[i];
}
static void balls_0(const Sum *s, const Lay *at, size_t from, size_t n, const Few *of, size_t base) { balls_some(s, at, from, n, of, base, false); }
static void balls_1(const Sum *s, const Lay *at, size_t from, size_t n, const Few *of, size_t base) { balls_some(s, at, from, n, of, base, true); }
int64_t sums_balls(const SumsAt *at, const double *middle, const double *radius, const double *turn, uint32_t balls, const float *melt, void *room, float *out, int32_t *which) {
    Ball *p = behind(room, balls, at->threads);
    for (size_t i = 0; i < balls; i++) {
        const double *r = radius + i * 3;
        Ball q = {.e = {1.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f}, .least = least(least((float)r[0], (float)r[1]), (float)r[2]), .most = most(most((float)r[0], (float)r[1]), (float)r[2])};
        for (int k = 0; k < 3; k++) { q.a[k] = two(middle[i * 3 + (size_t)k], &q.l[k]); q.by[k] = (float)(1. / r[k]); }
        for (size_t k = 0; turn && k < 9; k++) q.e[k] = (float)turn[i * 9 + k % 3 * 3 + k / 3];
        p[i] = q;
    }
    Sum s = {.at = at, .bad = {-1}, .n = balls, .balls = p, .melt = melt, .fewer = balls_fewer, .hand = turn ? balls_1 : balls_0, .out = out, .which = which};
    return summed(&s, room, balls);
}

// ---- two into one
typedef struct { const float *a, *b, *r; size_t ea, eb, er; float *out; Bad bad; } Two;
static void melt_lot(void *of, size_t from, size_t to, uint32_t who) {
    Two *t = of;
    (void)who;
    for (size_t at = from; at < to; at += HAND) {
        const size_t n = to - at < HAND ? to - at : HAND;
        float a[HAND], b[HAND], r[HAND];
        int good = 1;
        if (t->ea) memcpy(a, t->a + at, n * sizeof(float)); else for (size_t i = 0; i < n; i++) a[i] = *t->a;
        if (t->eb) memcpy(b, t->b + at, n * sizeof(float)); else for (size_t i = 0; i < n; i++) b[i] = *t->b;
        if (t->er) memcpy(r, t->r + at, n * sizeof(float)); else for (size_t i = 0; i < n; i++) r[i] = *t->r;
        for (size_t i = 0; i < n; i++) good &= (a[i] == a[i]) & (b[i] == b[i]) & (r[i] >= 0.f) & (r[i] < 3e38f);
        for (size_t i = 0; i < n && !good; i++) if (!(a[i] == a[i] && b[i] == b[i] && r[i] >= 0.f && r[i] < 3e38f)) { is_bad(&t->bad, at + i); return; }
        for (size_t i = 0; i < n; i++) t->out[at + i] = melted(a[i], b[i], r[i]);
    }
}
int64_t sums_melt(const float *a, const float *b, const float *r, const uint32_t each[3], size_t n, uint32_t threads, float *out) {
    Two t = {.a = a, .b = b, .r = r, .ea = each[0], .eb = each[1], .er = each[2], .out = out, .bad = {-1}};
    shared(n, threads, melt_lot, &t);
    return atomic_load(&t.bad.bad);
}
