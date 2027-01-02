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
static inline double dleast(double a, double b) { return a < b ? a : b; }
static inline double dmost(double a, double b) { return a > b ? a : b; }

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
/// A piece whose section is no circle. [0] at `a`, [1] at its other end: `v` which way is over (square to e), `w` half as wide as it is across, `h` how far it goes over and under
/// its line, `cap` along it. least, most: of all these; `more`: how much farther a place may lie from the point of the line it is measured from than from the line itself, times.
typedef struct { float a[3], l[3], e[3], len, at, per, v[2][3], w[2], h[2][2], cap[2], least, most, more; uint32_t line, twisted; } Oval;
typedef struct { float a[2], l[2], b[2], bl[2], e[2], by; } Edge;       // from a to b; by: one through its length squared
/// A piece of a stroke of relief: from `a` on by `d`; two of each are at its beginning and how much more at its end. from, to: what stands across the line at either end, so that where it
/// bends a place lies in one piece, however high over it. before, behind: how far out of the piece a place may lie there and still be its own: all of them at a line's end or a
/// corner, next to none where the line goes on.
typedef struct { float a[3], l[3], d[3], n[3], dn[3], from[3], to[3], w[2], h[2], lift[2], deep[2], over[2], at, len, whole, reach, by, before, behind; uint32_t line; } Drawn;
typedef struct Sum Sum;
struct Sum {
    const SumsAt *at;
    Bad bad;
    size_t n;
    const Piece *pieces; const Ball *balls; const Edge *edges; const Oval *ovals; const Drawn *drawn;
    const SumsRelief *relief; const uint32_t *below; float *side;
    const float *melt;
    bool melts, flat;
    float reach;                                                        // how far beside a place it is looked how two things run there: half the largest melt
    float large;                                                        // the largest radius: what is worked out with it is off by so much more
    void (*fewer)(const Sum *s, const float c[3], const float half[3], const Few *of, Few *to, uint32_t *room, float *say);
    void (*hand)(const Sum *s, const Lay *at, size_t from, size_t n, const Few *of, size_t base);
    float *out, *along, *wide; int32_t *which;
    uint8_t *room; size_t each;
};
/// Of a room: the lay, a float a piece, and the lists of all the halvings: each is at most three quarters of the one before it, or that one itself.
static size_t room_each(size_t n) { return ((size_t)LOT * 7 + n * (1 + 2 * 5) + 256) / 16 * 64; }
size_t sums_room(size_t pieces, uint32_t threads) { return (size_t)threads_of(threads) * room_each(pieces) + 64 + pieces * (sizeof(Drawn) > sizeof(Oval) ? sizeof(Drawn) : sizeof(Oval)); }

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

// ---- how far places are from one piece, `o` beside where they are
typedef struct { float x[3][HAND], l[3][HAND]; } Close;
#define FROM(k) ((q->x[k][i] - p->a[k]) + (q->l[k][i] - p->l[k]) + o[k])
#define EACH static inline __attribute__((always_inline)) void
/// `alike`: the square of how far it is from the line, and no radius taken off.
EACH piece_far(const Piece *restrict p, const Close *restrict q, const float o[3], size_t m, bool alike, float *restrict far, float *restrict at) {
    for (size_t i = 0; i < m; i++) {
        const float x = FROM(0), y = FROM(1), z = FROM(2);
        const float u = x * p->e[0] + y * p->e[1] + z * p->e[2], a = x - u * p->e[0], b = y - u * p->e[1], c = z - u * p->e[2], h = a * a + b * b + c * c;
        float t = alike ? u : u + sqrtf(h) * p->lean;
        t = t > 0.f ? t : 0.f;
        t = t < p->len ? t : p->len;
        const float d2 = h + (t - u) * (t - u);
        far[i] = alike ? d2 : sqrtf(d2) - (p->r + p->slope * t);
        at[i] = t;
    }
}
/// As an ellipsoid has it: k (k - 1) / |q / r r|, k = |q / r|, of that ellipsoid along the line in which the place lies deepest. All of them together are its skin,
/// and where two pieces meet they have one in common: no bump where a limb grows thinner, no gap where it bends.
EACH oval_some(const Oval *restrict p, const Close *restrict q, const float o[3], size_t m, bool twisted, float *restrict far, float *restrict at) {
    const float small = p->least, dw = p->w[1] - p->w[0], du = p->h[0][1] - p->h[0][0], dn = p->h[1][1] - p->h[1][0], dc = p->cap[1] - p->cap[0], per = p->per;
    const float vx = p->v[1][0] - p->v[0][0], vy = p->v[1][1] - p->v[0][1], vz = p->v[1][2] - p->v[0][2];
    for (size_t i = 0; i < m; i++) {
        const float x = FROM(0), y = FROM(1), z = FROM(2), u = x * p->e[0] + y * p->e[1] + z * p->e[2];
        float t = u > 0.f ? u : 0.f, deep = 3e38f, t0 = 0.f, a0 = 0.f, b0 = 0.f, c0 = 0.f, aw = 1.f, bh = 1.f, ac = 1.f, thin = small;
        for (int k = 0; k < 2; k++) {
            t = t < p->len ? t : p->len;
            const float f = t * per;
            float v0 = p->v[0][0], v1 = p->v[0][1], v2 = p->v[0][2];
            if (twisted) {
                v0 += vx * f; v1 += vy * f; v2 += vz * f;
                const float by = 1.f / sqrtf(v0 * v0 + v1 * v1 + v2 * v2);
                v0 *= by; v1 *= by; v2 *= by;
            }
            const float over = x * v0 + y * v1 + z * v2, across = x * (p->e[1] * v2 - p->e[2] * v1) + y * (p->e[2] * v0 - p->e[0] * v2) + z * (p->e[0] * v1 - p->e[1] * v0);
            const float dh = over > 0.f ? du : dn;
            const float w = p->w[0] + dw * f, h = (over > 0.f ? p->h[0][0] : p->h[1][0]) + dh * f, cap = p->cap[0] + dc * f;
            const float all = 1.f / (w * h * cap), wa = h * cap * all, hb = w * cap * all, ca = w * h * all;     // one division for three
            const float a = across * wa, b = over * hb, c = (u - t) * ca, sq = a * a + b * b, all_ = sq + c * c;
            // The second is the one, but where it was guessed so badly that a place inside would be told as outside.
            const bool in = !((deep < 1.f) & (all_ >= 1.f));
            deep = in ? all_ : deep; t0 = in ? t : t0; a0 = in ? a : a0; b0 = in ? b : b0; c0 = in ? c : c0; aw = in ? wa : aw; bh = in ? hb : bh; ac = in ? ca : ac; thin = in ? least(w, least(h, cap)) : thin;
            if (!k) {       // from here straight out of the skin goes, and how far that lies along the line
                const float g = cap * (a * a * dw * wa + b * b * dh * hb) * per / (sq + 1e-20f);
                t = u + cap * g * sqrtf(sq / most(1.f - g * g, .01f));
                t = t > 0.f ? t : 0.f;
            }
        }
        const float one = sqrtf(deep), i0 = a0 * small * aw, i1 = b0 * small * bh, i2 = c0 * small * ac, next = sqrtf(i0 * i0 + i1 * i1 + i2 * i2);
        far[i] = next > 1e-15f ? one * (one - 1.f) * small / next : -thin;
        at[i] = t0;
    }
}
EACH oval_far(const Oval *p, const Close *q, const float o[3], size_t m, float *restrict far, float *restrict at) { if (p->twisted) oval_some(p, q, o, m, true, far, at); else oval_some(p, q, o, m, false, far, at); }
EACH ball_far(const Ball *restrict p, const Close *restrict q, const float o[3], size_t m, bool turned, float *restrict far) {
    const float small = p->least, bx = small * p->by[0], by = small * p->by[1], bz = small * p->by[2];
    for (size_t i = 0; i < m; i++) {
        const float x = FROM(0), y = FROM(1), z = FROM(2);
        const float a = (turned ? x * p->e[0] + y * p->e[1] + z * p->e[2] : x) * p->by[0], b = (turned ? x * p->e[3] + y * p->e[4] + z * p->e[5] : y) * p->by[1], c = (turned ? x * p->e[6] + y * p->e[7] + z * p->e[8] : z) * p->by[2];
        // The second is the first with each axis once more by its own, the least of them held out of it so that it stays a number.
        const float u = a * bx, v = b * by, w = c * bz, one = sqrtf(a * a + b * b + c * c), next = sqrtf(u * u + v * v + w * w);
        far[i] = next > 1e-15f ? one * (one - 1.f) * small / next : -small;
    }
}
static uint32_t line_of(const Sum *s, uint32_t i) { return s->pieces ? s->pieces[i].line : s->ovals ? s->ovals[i].line : i; }
/// The pieces from `j` on in the list that are of one line: where the next line begins.
static size_t line_ends(const Sum *s, const Few *of, size_t j) { const uint32_t l = line_of(s, of->p[j]); while (++j < of->n && line_of(s, of->p[j]) == l) { } return j; }

/// What k (k - 1) / |q / r r| can say of places within `wide` of one that lies `far` from the middle: never more than far less the least half axis, for (q / r)^2 is no more than
/// |q| |q / r r|, and never less than far less the most of them but for the first part, which is as much smaller as the axes differ (Kantorovich).
static inline void round_says(float small, float large, float far, float wide, float more, float *low, float *high) {
    const float off = (far + wide + large) * 4e-6f;
    *low = most(far - wide, 0.f) * (2.f * small * large / (small * small + large * large)) - large - off;
    *high = (far + wide) * more - small + off * more;
}

// ---- how two things run where they flow into one. Where the lesser of two is rounded they both grow by a sixth of k, and where they are the same skin, two pieces of one limb in
// its joint, there is nothing to round: that was a swelling. So k is as much less as they look the same way: its share is about the sine of the angle between
// them (so the rounding is k wide along the skin at any angle), its square near none, and all of it from a right angle on. Which way they look is told by four places k / 2 off: so far, that an edge of one of them moves k slowly and leaves no step.
typedef struct { float f[4][HAND], half; size_t upto; } Run4;     // what all before `upto` in the list say there
static void line_far(const Sum *s, const Few *of, size_t j, size_t end, const Close *q, const float o[3], size_t m, float *restrict far) {
    float d[HAND], at[HAND];
    for (size_t i = 0; i < m; i++) far[i] = 3e38f;
    for (; j < end; j++) {
        if (s->pieces) piece_far(&s->pieces[of->p[j]], q, o, m, false, d, at); else if (s->ovals) oval_far(&s->ovals[of->p[j]], q, o, m, d, at); else ball_far(&s->balls[of->p[j]], q, o, m, true, d);
        for (size_t i = 0; i < m; i++) far[i] = least(far[i], d[i]);
    }
}
static void bends(const Sum *s, const Few *of, size_t j, size_t end, const Close *q, size_t m, Run4 *r, float *restrict ks) {
    static const float WAY[4][3] = {{1.f, 1.f, 1.f}, {1.f, -1.f, -1.f}, {-1.f, 1.f, -1.f}, {-1.f, -1.f, 1.f}};
    const float k = s->melt[line_of(s, of->p[j])], half = k * .5f, side = half * .57735027f, all = side * side * 16.f, none = all * all * 1e-6f + 1e-37f;        // of what runs nowhere, in its middle, nothing is known
    float g[4][HAND];
    if (r->half != half) { r->half = half; r->upto = 0; for (int w = 0; w < 4; w++) for (size_t i = 0; i < HAND; i++) r->f[w][i] = 3e38f; }
    while (r->upto <= j) {
        const size_t from = r->upto, to = from == j ? end : line_ends(s, of, from);
        const float soft = s->melt[line_of(s, of->p[from])];
        for (int w = 0; w < 4; w++) line_far(s, of, from, to, q, (float[3]){WAY[w][0] * side, WAY[w][1] * side, s->flat ? 0.f : WAY[w][2] * side}, m, g[w]);
        if (from == j) for (size_t i = 0; i < m; i++) {
            const float *const f0 = r->f[0], *const f1 = r->f[1], *const f2 = r->f[2], *const f3 = r->f[3];
            const float ax = f0[i] + f1[i] - f2[i] - f3[i], ay = f0[i] - f1[i] + f2[i] - f3[i], az = s->flat ? 0.f : f0[i] - f1[i] - f2[i] + f3[i];
            const float bx = g[0][i] + g[1][i] - g[2][i] - g[3][i], by = g[0][i] - g[1][i] + g[2][i] - g[3][i], bz = s->flat ? 0.f : g[0][i] - g[1][i] - g[2][i] + g[3][i];
            const float both = ax * bx + ay * by + az * bz, sizes = (ax * ax + ay * ay + az * az) * (bx * bx + by * by + bz * bz), same = both > 0.f ? both * both / (sizes + none) : 0.f;
            const float x = most(1.f - same, 0.f);
            ks[i] = k * 1.2f * x / (sqrtf(x) + .2f);
        }
        for (int w = 0; w < 4; w++) for (size_t i = 0; i < m; i++) r->f[w][i] = melted(r->f[w][i], g[w][i], soft);
        r->upto = to;
    }
}
/// One line or ball more, `d` far, into the sum of those before it.
static inline void flown(const Sum *s, const Few *of, size_t j, size_t end, const Close *q, size_t m, Run4 *r, const float *restrict d, float *restrict sum) {
    const float k = s->melt[line_of(s, of->p[j])];
    float ks[HAND];
    int near = 0;
    for (size_t i = 0; i < m; i++) { near |= fabsf(sum[i] - d[i]) < k; ks[i] = 0.f; }
    if (near) bends(s, of, j, end, q, m, r, ks);
    for (size_t i = 0; i < m; i++) sum[i] = melted(sum[i], d[i], ks[i]);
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
    const float wide = across(half) + s->reach;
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
static void close_by(Close *q, const Lay *at, size_t from, size_t n) {
    for (int k = 0; k < 3; k++) {
        memcpy(q->x[k], at->x[k] + from, n * sizeof(float));
        memcpy(q->l[k], at->l[k] + from, n * sizeof(float));
        for (size_t i = n; i < whole(n); i++) { q->x[k][i] = q->x[k][0]; q->l[k][i] = q->l[k][0]; }
    }
}
/// `alike`: the least of the squares is found first, and the one radius taken off at the end. `where`: also which and where on it.
static inline __attribute__((always_inline)) void strokes_some(const Sum *s, const Lay *at, size_t from, size_t n, const Few *of, size_t base, bool alike, bool where, bool melts, bool oval) {
    static const float HERE[3] = {0.f, 0.f, 0.f};
    Close q;
    close_by(&q, at, from, n);
    const size_t m = whole(n);
    Run4 run = {.half = -1.f};
    float best[HAND], here[HAND], sum[HAND], along[HAND], d[HAND], t[HAND];
    int32_t no[HAND];
    for (size_t i = 0; i < HAND; i++) { best[i] = here[i] = sum[i] = 3e38f; along[i] = 0.f; no[i] = 0; }
    for (size_t j = 0, first = 0; j < of->n; j++) {
        const int32_t me = (int32_t)of->p[j];
        if (oval) oval_far(&s->ovals[me], &q, HERE, m, d, t); else piece_far(&s->pieces[me], &q, HERE, m, alike, d, t);
        for (size_t i = 0; i < m; i++) {
            if (where) { along[i] = d[i] < best[i] ? t[i] : along[i]; no[i] = d[i] < best[i] ? me : no[i]; }
            best[i] = d[i] < best[i] ? d[i] : best[i];
            if (melts) here[i] = d[i] < here[i] ? d[i] : here[i];
        }
        if (melts && (j + 1 == of->n || line_of(s, of->p[j + 1]) != line_of(s, of->p[j]))) {
            if (alike) { const float r = s->pieces[me].r; for (size_t i = 0; i < m; i++) here[i] = sqrtf(here[i]) - r; }
            flown(s, of, first, j + 1, &q, m, &run, here, sum);
            for (size_t i = 0; i < m; i++) here[i] = 3e38f;
            first = j + 1;
        }
    }
    if (!melts) { const float r = alike ? s->pieces[0].r : 0.f; for (size_t i = 0; i < m; i++) sum[i] = alike ? sqrtf(best[i]) - r : best[i]; }
    for (size_t i = 0; i < n; i++) s->out[base + at->no[from + i]] = sum[i];
    if (where) for (size_t i = 0; i < n; i++) {
        const size_t to = base + at->no[from + i];
        if (oval) {
            const Oval *p = &s->ovals[no[i]];
            const float f = least(along[i] * p->per, 1.f);
            s->which[to] = (int32_t)p->line;
            s->along[to] = p->at + f;
            s->wide[to] = p->w[0] + (p->w[1] - p->w[0]) * f;
            continue;
        }
        const Piece *p = &s->pieces[no[i]];
        s->which[to] = (int32_t)p->line;
        s->along[to] = p->at + least(along[i] * p->per, 1.f);
        s->wide[to] = p->r + p->slope * along[i];
    }
}
#define HANDS(name, alike, where, melts, oval) static void name(const Sum *s, const Lay *at, size_t from, size_t n, const Few *of, size_t base) { strokes_some(s, at, from, n, of, base, alike, where, melts, oval); }
HANDS(strokes_0, false, false, false, false) HANDS(strokes_1, true, false, false, false) HANDS(strokes_2, false, true, false, false) HANDS(strokes_3, true, true, false, false)
HANDS(strokes_4, false, false, true, false) HANDS(strokes_5, true, false, true, false) HANDS(strokes_6, false, true, true, false) HANDS(strokes_7, true, true, true, false)
HANDS(ovals_0, false, false, false, true) HANDS(ovals_1, false, true, false, true) HANDS(ovals_2, false, false, true, true) HANDS(ovals_3, false, true, true, true)
static void ovals_fewer(const Sum *s, const float c[3], const float half[3], const Few *of, Few *to, uint32_t *room, float *say) {
    const float wide = across(half) + s->reach;
    size_t n = 0;
    for (size_t i = 0; i < of->n; i++) {
        const Oval *q = &s->ovals[of->p[i]];
        const float x = c[0] - q->a[0], y = c[1] - q->a[1], z = c[2] - q->a[2], u = x * q->e[0] + y * q->e[1] + z * q->e[2], v = u - (u > 0.f ? least(u, q->len) : 0.f);
        const float a = x - u * q->e[0], b = y - u * q->e[1], d = z - u * q->e[2];
        say[i] = sqrtf(a * a + b * b + d * d + v * v);
    }
    Run r = {.best = 3e38f, .under = 3e38f};
    for (size_t i = 0, j; i < of->n; i = j) {
        float low = 3e38f, high = 3e38f, l, h;
        j = s->melts ? line_ends(s, of, i) : of->n;
        for (size_t k = i; k < j; k++) { { const Oval *q = &s->ovals[of->p[k]]; round_says(q->least, q->most, say[k], wide, q->more, &l, &h); } low = least(low, l); high = least(high, h); }
        bool anew = false;
        if (s->melts && !matters(&r, low, high, s->melt[line_of(s, of->p[i])], s->large, &anew)) continue;
        if (anew) n = 0;
        const float edge = high + (fabsf(high) + s->large) * 1e-5f;
        for (size_t k = i; k < j; k++) { { const Oval *q = &s->ovals[of->p[k]]; round_says(q->least, q->most, say[k], wide, q->more, &l, &h); } if (l <= edge) room[n++] = of->p[k]; }
    }
    *to = (Few){0};
    kept(to, of, room, n);
}
static int64_t summed(Sum *s, void *room, size_t held) {
    s->each = room_each(held);
    s->room = room;
    shared(s->at->n, s->at->threads, sum_lot, s);
    return atomic_load(&s->bad.bad);
}
/// Behind what the threads have: the pieces, as they are worked with.
static void *behind(void *room, size_t held, uint32_t threads) { return (uint8_t *)room + (size_t)threads_of(threads) * room_each(held); }
static float reach_of(const float *melt, uint32_t n) { float o = 0.f; for (uint32_t i = 0; i < n; i++) o = most(o, melt[i]); return o * .5f; }
static double dot3(const double a[3], const double b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static int64_t ovals(const SumsAt *at, const double *points, const double *radius, const double *up, const uint32_t *first, uint32_t lines, const float *melt, void *room, float *out, int32_t *which, float *along, float *wide) {
    static void (*const BY[])(const Sum *, const Lay *, size_t, size_t, const Few *, size_t) = {ovals_0, ovals_1, ovals_2, ovals_3};
    const size_t held = first[lines];
    Oval *p = behind(room, held, at->threads);
    size_t n = 0;
    bool melts = false;
    float large = 0.f;
    for (uint32_t i = 0; i < lines; i++) {
        const uint32_t from = first[i], many = first[i + 1] - from;
        melts |= melt[i] > 0.f;
        double was[3] = {0., 0., 0.};           // which way the piece before it goes
        for (uint32_t j = 0; j < (many > 1 ? many - 1 : 1); j++) {
            const size_t a = from + j, b = many > 1 ? a + 1 : a;
            Oval q = {.line = i, .at = (float)j};
            double e[3], next[3];
            for (int k = 0; k < 3; k++) { e[k] = points[b * 3 + (size_t)k] - points[a * 3 + (size_t)k]; q.a[k] = two(points[a * 3 + (size_t)k], &q.l[k]); }
            const double len = sqrt(dot3(e, e));
            if (len < 1e-12) {      // no way of its own: any that is square to over
                const double *v = up + a * 3;
                const int k = fabs(v[0]) < .6 ? 0 : 1;
                double o[3] = {0., 0., 0.};
                o[k] = 1.;
                for (int c = 0; c < 3; c++) e[c] = o[c] - v[c] * v[k];
                const double l = sqrt(dot3(e, e));
                for (int c = 0; c < 3; c++) e[c] /= l;
            } else for (int k = 0; k < 3; k++) e[k] /= len;
            for (int k = 0; k < 3; k++) q.e[k] = (float)e[k];
            q.len = len < 1e-12 ? 0.f : (float)len; q.per = len < 1e-12 ? 0.f : (float)(1. / len);
            // Which way the next one goes: along the line that is so round where it bends as the section is in that plane, on the side that is stretched.
            double l = 0.;
            if (j + 2 < many) { for (int k = 0; k < 3; k++) next[k] = points[(b + 1) * 3 + (size_t)k] - points[b * 3 + (size_t)k]; l = sqrt(dot3(next, next)); }
            for (int k = 0; k < 3; k++) next[k] = l < 1e-12 ? 0. : next[k] / l;
            q.least = 3e38f;
            double steep = 0., thin = 1e300;
            for (int end = 0; end < 2; end++) {
                const double *v = up + (end ? b : a) * 3, *r0 = radius + (end ? b : a) * 3, *r1 = len < 1e-12 ? radius + b * 3 : r0, *r2 = len < 1e-12 ? radius + a * 3 : r0;
                const double r[3] = {dmost(r1[0], r2[0]), dmost(r1[1], r2[1]), dmost(r1[2], r2[2])}, in = dot3(v, e), *before = end ? e : was, *after = end ? next : e;
                double o[3], s[3], m[3];
                for (int k = 0; k < 3; k++) o[k] = v[k] - e[k] * in;
                const double by = sqrt(dot3(o, o));
                for (int k = 0; k < 3; k++) { o[k] /= by; q.v[end][k] = (float)o[k]; }
                s[0] = e[1] * o[2] - e[2] * o[1]; s[1] = e[2] * o[0] - e[0] * o[2]; s[2] = e[0] * o[1] - e[1] * o[0];
                double cap = dleast(r[0], .5 * (r[1] + r[2]));
                if (dot3(before, before) > .5 && dot3(after, after) > .5) {
                    for (int k = 0; k < 3; k++) m[k] = before[k] - after[k];
                    double x = dot3(m, s), y = dot3(m, o);
                    const double turn = sqrt(x * x + y * y);
                    if (turn > 1e-3) { x *= r[0] / turn; y *= (y > 0. ? r[1] : r[2]) / turn; cap = sqrt(x * x + y * y); }
                }
                q.w[end] = (float)r[0]; q.h[0][end] = (float)r[1]; q.h[1][end] = (float)r[2]; q.cap[end] = (float)cap;
                q.least = least(q.least, (float)dleast(dleast(r[0], cap), dleast(r[1], r[2])));
                q.most = most(q.most, (float)dmost(dmost(r[0], cap), dmost(r[1], r[2])));
            }
            for (int k = 0; k < 3; k++) { const double *r = radius + a * 3, *t = radius + b * 3; steep = dmost(steep, fabs(t[k] - r[k]) * (double)q.per / dleast(t[k], r[k])); thin = dleast(thin, dleast(t[k], r[k])); was[k] = len < 1e-12 ? 0. : e[k]; }
            for (int k = 0; k < 3; k++) q.twisted |= fabsf(q.v[1][k] - q.v[0][k]) > 1e-6f;
            { const double cap = dmost((double)q.cap[0], (double)q.cap[1]), far = cap * cap * steep / thin; q.more = (float)(sqrt(1. + far * far) * 1.00001); }
            large = most(large, q.most);
            p[n++] = q;
        }
    }
    Sum s = {.at = at, .bad = {-1}, .n = n, .ovals = p, .melt = melt, .melts = melts, .reach = reach_of(melt, lines), .large = large, .fewer = ovals_fewer, .hand = BY[(which != NULL) + 2 * melts], .out = out, .which = which, .along = along, .wide = wide};
    return summed(&s, room, held);
}
int64_t sums_strokes(const SumsAt *at, const double *points, const double *radius, const double *up, const uint32_t *first, uint32_t lines, const float *melt, void *room, float *out, int32_t *which, float *along, float *wide) {
    static void (*const BY[])(const Sum *, const Lay *, size_t, size_t, const Few *, size_t) = {strokes_0, strokes_1, strokes_2, strokes_3, strokes_4, strokes_5, strokes_6, strokes_7};
    const size_t held = first[lines];
    if (up) return ovals(at, points, radius, up, first, lines, melt, room, out, which, along, wide);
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
    Sum s = {.at = at, .bad = {-1}, .n = n, .pieces = p, .melt = melt, .melts = melts, .flat = at->wide == 2, .reach = reach_of(melt, lines), .large = large, .fewer = strokes_fewer, .hand = BY[alike + 2 * (which != NULL) + 4 * melts], .out = out, .which = which, .along = along, .wide = wide};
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
    const float wide = across(half) + s->reach;
    size_t n = 0;
    for (size_t i = 0; i < of->n; i++) {
        const Ball *q = &s->balls[of->p[i]];
        const float x = c[0] - q->a[0], y = c[1] - q->a[1], z = c[2] - q->a[2];
        say[i] = sqrtf(x * x + y * y + z * z);
    }
    Run r = {.best = 3e38f, .under = 3e38f};
    for (size_t i = 0; i < of->n; i++) {
        const Ball *q = &s->balls[of->p[i]];
        float low, high;
        bool anew;
        round_says(q->least, q->most, say[i], wide, 1.f, &low, &high);
        if (!matters(&r, low, high, s->melt[of->p[i]], 0.f, &anew)) continue;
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
    static const float HERE[3] = {0.f, 0.f, 0.f};
    Run4 run = {.half = -1.f};
    float best[HAND], sum[HAND], d[HAND];
    int32_t no[HAND];
    for (size_t i = 0; i < HAND; i++) { best[i] = sum[i] = 3e38f; no[i] = 0; }
    for (size_t j = 0; j < of->n; j++) {
        const int32_t me = (int32_t)of->p[j];
        ball_far(&s->balls[me], &q, HERE, m, turned, d);
        for (size_t i = 0; i < m; i++) { no[i] = d[i] < best[i] ? me : no[i]; best[i] = d[i] < best[i] ? d[i] : best[i]; }
        if (s->melt[me] > 0.f) flown(s, of, j, j + 1, &q, m, &run, d, sum); else for (size_t i = 0; i < m; i++) sum[i] = least(sum[i], d[i]);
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
    Sum s = {.at = at, .bad = {-1}, .n = balls, .balls = p, .melt = melt, .reach = reach_of(melt, balls), .fewer = balls_fewer, .hand = turn ? balls_1 : balls_0, .out = out, .which = which};
    return summed(&s, room, balls);
}

// ---- relief: strokes drawn on a form. A place is held against each stroke that reaches it, in the order they were drawn; of one stroke the piece counts that it lies nearest
// to, as a share of half its width there. How far a place is from a line is measured along the form: what lies between them straight out of it is left out.
static void drawn_fewer(const Sum *s, const float c[3], const float half[3], const Few *of, Few *to, uint32_t *room, float *say) {
    const float wide = across(half);
    size_t n = 0;
    (void)say;
    for (size_t i = 0; i < of->n; i++) {
        const Drawn *q = &s->drawn[of->p[i]];
        const float x = c[0] - q->a[0], y = c[1] - q->a[1], z = c[2] - q->a[2];
        float t = (x * q->d[0] + y * q->d[1] + z * q->d[2]) * q->by;
        t = t > 0.f ? t : 0.f;
        t = t < 1.f ? t : 1.f;
        const float u = x - t * q->d[0], v = y - t * q->d[1], w = z - t * q->d[2], far = sqrtf(u * u + v * v + w * w);
        room[n] = of->p[i];
        n += far - far * 1e-5f <= wide + q->reach;
    }
    *to = (Few){0};
    kept(to, of, room, n);
}
/// The nearest piece of one stroke to each place: how far off it lies across (in halves of its width), and what it has there.
typedef struct { float u[HAND], far[HAND], t[HAND], out[HAND], w[HAND], side[HAND]; int32_t no[HAND]; } Under;
/// Only a piece that does something there counts: one too far off across or straight out may have been left out for these places and not for others, and a place has one answer.
static inline void drawn_near(const Drawn *restrict p, int32_t me, const Close *restrict q, size_t m, float foot, Under *restrict o) {
    for (size_t i = 0; i < m; i++) {
        const float x = (q->x[0][i] - p->a[0]) + (q->l[0][i] - p->l[0]), y = (q->x[1][i] - p->a[1]) + (q->l[1][i] - p->l[1]), z = (q->x[2][i] - p->a[2]) + (q->l[2][i] - p->l[2]);
        const float in_ = x * p->from[0] + y * p->from[1] + z * p->from[2], past = (x - p->d[0]) * p->to[0] + (y - p->d[1]) * p->to[1] + (z - p->d[2]) * p->to[2], all = in_ - past;
        float t = fabsf(all) > 1e-20f ? in_ / all : .5f;
        t = in_ <= 0.f && past <= 0.f ? 0.f : in_ >= 0.f && past >= 0.f ? 1.f : t;
        t = t > 0.f ? t : 0.f;
        t = t < 1.f ? t : 1.f;
        const float a = x - t * p->d[0], b = y - t * p->d[1], c = z - t * p->d[2];
        const float n0 = p->n[0] + t * p->dn[0], n1 = p->n[1] + t * p->dn[1], n2 = p->n[2] + t * p->dn[2], by = 1.f / most(n0 * n0 + n1 * n1 + n2 * n2, 1e-12f);
        const float over = (a * n0 + b * n1 + c * n2) * by, e = a - over * n0, f = b - over * n1, g = c - over * n2;
        const float far = sqrtf(e * e + f * f + g * g), w = p->w[0] + t * p->w[1], u = far / most(w, 1e-12f);
        // Its right is where the way it goes, and out, turn to.
        const float right = e * (p->d[1] * n2 - p->d[2] * n1) + f * (p->d[2] * n0 - p->d[0] * n2) + g * (p->d[0] * n1 - p->d[1] * n0);
        const float out = over * sqrtf(1.f / by);
        const bool in = (u < o->u[i]) & (in_ >= p->before) & (past <= p->behind) & ((u < 1.f) | (far - w < foot)) & (out > -(p->deep[0] + t * p->deep[1])) & (out < (p->over[0] + t * p->over[1]) * 1.25f);
        o->far[i] = in ? far : o->far[i]; o->t[i] = in ? t : o->t[i]; o->w[i] = in ? w : o->w[i]; o->no[i] = in ? me : o->no[i];
        o->out[i] = in ? out : o->out[i];
        o->side[i] = in ? right : o->side[i];
        o->u[i] = in ? u : o->u[i];
    }
}
static float section_at(const SumsRelief *r, uint32_t line, float u, float along) {
    const uint32_t R = r->rows[line], C = r->columns[line];
    const float x = most(least((u + 1.f) * .5f, 1.f), 0.f) * (float)(C - 1), y = most(least(along, 1.f), 0.f) * (float)(R - 1);
    const uint32_t i = x < (float)(C - 1) ? (uint32_t)x : C - (C > 1 ? 2 : 1), j = y < (float)(R - 1) ? (uint32_t)y : R - (R > 1 ? 2 : 1);
    const float *p = r->section + r->from[line] + (size_t)j * C + i, a = x - (float)i, b = y - (float)j;
    const uint32_t right = C > 1, down = R > 1 ? C : 0;
    return mixed(mixed(p[0], p[right], a), mixed(p[down], p[down + right], a), b);
}
/// Two that meet, neither below 0: the larger of them, and a fifth more where they are alike; whichever comes first.
static inline float met(float a, float b) {
    const float m = most(a, b), r = m > 0.f ? least(a, b) / m : 0.f;
    return m * sqrtf(sqrtf(1.f + r * r * r * r));
}
/// The last eighth of half its width, in which a stroke comes down to what is under it.
#define EDGE 8.f
static void drawn_hand(const Sum *s, const Lay *at, size_t from, size_t n, const Few *of, size_t base) {
    const SumsRelief *r = s->relief;
    Close q;
    close_by(&q, at, from, n);
    const size_t m = whole(n);
    float high[HAND], cut[HAND], along[HAND], side[HAND], up[HAND], down[HAND];
    int32_t which[HAND];
    uint32_t flow = 0;
    for (size_t i = 0; i < HAND; i++) { high[i] = cut[i] = along[i] = side[i] = up[i] = down[i] = 0.f; which[i] = -1; }
    for (size_t j = 0, k; j < of->n; j = k) {
        Under o;
        for (size_t i = 0; i < HAND; i++) { o.u[i] = 3e38f; o.far[i] = o.t[i] = o.out[i] = o.w[i] = o.side[i] = 0.f; o.no[i] = 0; }
        const uint32_t line = s->drawn[of->p[j]].line;
        const float foot = r->foot[line];
        for (k = j; k < of->n && s->drawn[of->p[k]].line == line; k++) drawn_near(&s->drawn[of->p[k]], (int32_t)of->p[k], &q, m, foot, &o);
        const uint8_t way = r->way[line];
        const uint32_t own_ = way == SUMS_FLOW ? r->flow[line] : 0;
        if (own_ != flow) {
            for (size_t i = 0; flow && i < n; i++) { high[i] += up[i] - down[i]; up[i] = down[i] = 0.f; }
            flow = own_;
        }
        for (size_t i = 0; i < n; i++) {
            const float past = o.far[i] - o.w[i];
            if (!(o.u[i] < 1.f || (o.u[i] < 3e37f && past < foot)) || (s->below && line >= s->below[base + at->no[from + i]])) continue;
            const Drawn *p = &s->drawn[o.no[i]];
            const float t = o.t[i], deep = p->deep[0] + t * p->deep[1], over = p->over[0] + t * p->over[1], h = p->h[0] + t * p->h[1], out = o.out[i];
            // Whole near the line, none where the form's other side or another part of it may be.
            const float in = most(least(least((out + deep) / (deep * .25f), ((over * 1.25f) - out) / (over * .25f)), 1.f), 0.f);
            if (!(in > 0.f)) continue;
            if (o.u[i] >= 1.f) { cut[i] = most(cut[i], in * (foot - past)); continue; }
            const float u = o.side[i] < 0.f ? -o.u[i] : o.u[i], on = p->at + t * p->len, own = h * section_at(r, line, u, on * p->whole), whole_ = in * least((1.f - o.u[i]) * EDGE, 1.f);
            if (way == SUMS_CUT) cut[i] = most(cut[i], -own * in);
            else if (way == SUMS_ON) high[i] += own * in;
            else if (way == SUMS_FLOW) { if (own > 0.f) up[i] = met(up[i], own * in); else down[i] = met(down[i], -own * in); }
            else {
                high[i] += (p->lift[0] + t * p->lift[1] + own - high[i]) * whole_;
                cut[i] = most(cut[i], foot * in) * (1.f - whole_);
            }
            which[i] = (int32_t)line; along[i] = on; side[i] = u;
        }
    }
    for (size_t i = 0; i < n; i++) s->out[base + at->no[from + i]] = high[i] + (up[i] - down[i]) - cut[i];
    if (s->which) for (size_t i = 0; i < n; i++) { const size_t to = base + at->no[from + i]; s->which[to] = which[i]; s->along[to] = along[i]; s->side[to] = side[i]; }
}
/// The way of a line from one point to the next, 1 long; none where they lie in one place.
static bool way_of(const double *a, const double *b, double e[3]) {
    for (int k = 0; k < 3; k++) e[k] = b[k] - a[k];
    const double l = sqrt(dot3(e, e));
    if (l < 1e-12) return false;
    for (int k = 0; k < 3; k++) e[k] /= l;
    return true;
}
/// What stands across a line at a point: halfway between the ways into it and out of it, and along the form. At a corner each side has its own.
static bool across_line(const double *in, const double *out, const double *up, bool first, float to[3]) {
    const double *own = first ? out : in;
    double o[3];
    const bool bent = dot3(in, out) < .9;
    for (int k = 0; k < 3; k++) o[k] = bent ? own[k] : in[k] + out[k];
    if (up) { const double by = dot3(o, up); for (int k = 0; k < 3; k++) o[k] -= up[k] * by; }
    const double l = sqrt(dot3(o, o));
    for (int k = 0; k < 3; k++) to[k] = (float)(l > 1e-9 ? o[k] / l : own[k]);
    return bent;
}
int64_t sums_relief(const SumsAt *at, const SumsRelief *of, const uint32_t *below, void *room, float *out, int32_t *which, float *along, float *side) {
    const size_t held = of->first[of->lines];
    Drawn *p = behind(room, held, at->threads);
    size_t n = 0;
    for (uint32_t i = 0; i < of->lines; i++) {
        const size_t begin = n, last = of->first[i + 1] - 1u;
        double long_ = 0., before[3], after[3], e[3];
        const double *const all = of->points;
        // One that closes goes on in itself.
        const bool closes = last > of->first[i] + 1u && !way_of(all + (size_t)of->first[i] * 3, all + last * 3, e) && way_of(all + (last - 1) * 3, all + last * 3, before);
        if (!closes) way_of(all + (size_t)of->first[i] * 3, all + (size_t)of->first[i] * 3 + 3, before);
        for (uint32_t j = of->first[i]; j + 1 < of->first[i + 1]; j++) {
            Drawn q = {.line = i, .at = (float)long_};
            const double *a = of->points + (size_t)j * 3;
            const float *w = of->of + (size_t)j * 5;
            double square = 0.;
            for (size_t k = 0; k < 3; k++) {
                const double d = a[k + 3] - a[k], u = of->up ? of->up[(size_t)j * 3 + k] : k == 2, v = of->up ? of->up[(size_t)j * 3 + 3 + k] : k == 2;
                q.a[k] = two(a[k], &q.l[k]);
                q.d[k] = (float)d; q.n[k] = (float)u; q.dn[k] = (float)(v - u);
                square += d * d;
            }
            const double len = sqrt(square);
            q.len = (float)len;
            if (!way_of(a, a + 3, e)) memcpy(e, before, sizeof e);
            if (j + 2 <= last ? !way_of(a + 3, a + 6, after) : !closes || !way_of(all + (size_t)of->first[i] * 3, all + (size_t)of->first[i] * 3 + 3, after)) memcpy(after, e, sizeof e);
            const bool corner = across_line(before, e, of->up ? of->up + (size_t)j * 3 : NULL, true, q.from), next = across_line(e, after, of->up ? of->up + (size_t)j * 3 + 3 : NULL, false, q.to);
            q.before = corner || (j == of->first[i] && !closes) ? -3e38f : -1e-3f * q.len; q.behind = next || (j + 1 == last && !closes) ? 3e38f : 1e-3f * q.len;
            memcpy(before, e, sizeof e);
            q.by = len > 1e-12 ? (float)(1. / square) : 0.f;
            float *const two_[] = {q.w, q.h, q.lift, q.deep, q.over};
            for (size_t k = 0; k < 5; k++) { two_[k][0] = w[k]; two_[k][1] = w[k + 5] - w[k]; }
            const float across_ = most(w[0], w[5]) + of->foot[i], out_ = most(most(w[3], w[8]), most(w[4], w[9]) * 1.25f);
            q.reach = sqrtf(across_ * across_ + out_ * out_) * 1.00001f;
            long_ += len;
            p[n++] = q;
        }
        for (size_t k = begin; k < n; k++) p[k].whole = long_ > 0. ? (float)(1. / long_) : 0.f;
    }
    Sum s = {.at = at, .bad = {-1}, .n = n, .drawn = p, .relief = of, .below = below, .fewer = drawn_fewer, .hand = drawn_hand, .out = out, .which = which, .along = along, .side = side};
    return summed(&s, room, held);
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

// ---- the smoothest field through points: distance cubed of each. Every point tells everywhere, so all are summed for each place, in doubles: they all but cancel.
typedef struct { const SumsAt *at; const double *p, *share, *even; size_t many; float *out; Bad bad; } Smooth;
static void through_lot(void *of, size_t from, size_t to, uint32_t who) {
    Smooth *s = of;
    (void)who;
    for (size_t at = from; at < to; at += HAND) {
        const size_t n = to - at < HAND ? to - at : HAND;
        double x[HAND] = {0}, y[HAND] = {0}, z[HAND] = {0}, sum[HAND];
        if (!places(s->at, at, n, x, y, z, &s->bad)) return;
        for (size_t i = 0; i < HAND; i++) sum[i] = s->even[0] + s->even[1] * x[i] + s->even[2] * y[i] + s->even[3] * z[i];
        for (size_t k = 0; k < s->many; k++) {
            const double px = s->p[k * 3], py = s->p[k * 3 + 1], pz = s->p[k * 3 + 2], w = s->share[k];
            for (size_t i = 0; i < HAND; i++) { const double a = x[i] - px, b = y[i] - py, c = z[i] - pz, r = a * a + b * b + c * c; sum[i] += w * (r * sqrt(r)); }
        }
        for (size_t i = 0; i < n; i++) s->out[at + i] = (float)sum[i];
    }
}
int64_t sums_through(const SumsAt *at, const double *point, const double *share, size_t many, const double even[4], float *out) {
    Smooth s = {.at = at, .p = point, .share = share, .even = even, .many = many, .out = out, .bad = {-1}};
    shared(at->n, at->threads, through_lot, &s);
    return atomic_load(&s.bad.bad);
}

// ---- the nearest of many points: halved by the widest way again and again until few are left; the middle one of each lot is where it parts
enum { LEAF = 8 };
typedef struct { double *p; uint32_t *no; uint8_t *way; } Tree;
static Tree tree_of(void *room, size_t n) { double *p = room; uint32_t *no = (uint32_t *)(p + n * 3); return (Tree){p, no, (uint8_t *)(no + n)}; }
size_t sums_tree_room(size_t n) { return n * (3 * sizeof(double) + sizeof(uint32_t) + 1); }
static void tree_swap(const Tree *t, size_t i, size_t j) {
    for (size_t k = 0; k < 3; k++) { const double x = t->p[i * 3 + k]; t->p[i * 3 + k] = t->p[j * 3 + k]; t->p[j * 3 + k] = x; }
    const uint32_t x = t->no[i]; t->no[i] = t->no[j]; t->no[j] = x;
}
void sums_tree(const double *points, size_t n, void *room) {
    const Tree t = tree_of(room, n);
    memcpy(t.p, points, n * 3 * sizeof(double));
    for (size_t i = 0; i < n; i++) { t.no[i] = (uint32_t)i; t.way[i] = 0; }
    size_t from[64], to[64], left = 0;
    if (n > LEAF) { from[0] = 0; to[0] = n; left = 1; }
    while (left) {
        const size_t a = from[--left], b = to[left], mid = a + (b - a) / 2;
        double lo[3], hi[3];
        for (size_t k = 0; k < 3; k++) lo[k] = hi[k] = t.p[a * 3 + k];
        for (size_t i = a + 1; i < b; i++) for (size_t k = 0; k < 3; k++) { const double x = t.p[i * 3 + k]; lo[k] = dleast(lo[k], x); hi[k] = dmost(hi[k], x); }
        size_t w = hi[1] - lo[1] > hi[0] - lo[0] ? 1 : 0;
        if (hi[2] - lo[2] > hi[w] - lo[w]) w = 2;
        // The middle one to its place, none before it larger and none behind it smaller.
        for (size_t i = a, j = b - 1; i < j;) {
            const double x = t.p[(i + (j - i) / 2) * 3 + w];
            size_t u = i, v = j;
            for (;;) {
                while (t.p[u * 3 + w] < x) u++;
                while (t.p[v * 3 + w] > x) v--;
                if (u >= v) break;
                tree_swap(&t, u++, v--);
            }
            // All up to v are no larger than x, all from v + 1 on no smaller.
            if (mid <= v) j = v; else i = v + 1;
        }
        t.way[mid] = (uint8_t)w;
        if (mid - a > LEAF) { from[left] = a; to[left++] = mid; }
        if (b - mid - 1 > LEAF) { from[left] = mid + 1; to[left++] = b; }
    }
}
typedef struct { const SumsAt *at; Tree t; size_t n; int32_t *which; float *far; Bad bad; } Nearest;
static void nearest_lot(void *of, size_t from, size_t to, uint32_t who) {
    Nearest *s = of;
    (void)who;
    const Tree t = s->t;
    for (size_t at = from; at < to; at += HAND) {
        const size_t n = to - at < HAND ? to - at : HAND;
        double x[3][HAND];
        if (!places(s->at, at, n, x[0], x[1], x[2], &s->bad)) return;
        for (size_t i = 0; i < n; i++) {
            const double q[3] = {x[0][i], x[1][i], x[2][i]};
            struct { size_t a, b; double off; } lot[64];
            size_t left = 1;
            double best = INFINITY;
            uint32_t no = 0;
            lot[0].a = 0; lot[0].b = s->n; lot[0].off = 0.;
            while (left) {
                left--;
                const size_t a = lot[left].a, b = lot[left].b, mid = a + (b - a) / 2;
                if (lot[left].off > best) continue;
                const bool whole_ = b - a <= LEAF;
                for (size_t j = whole_ ? a : mid; j < (whole_ ? b : mid + 1); j++) {
                    const double u = q[0] - t.p[j * 3], v = q[1] - t.p[j * 3 + 1], w = q[2] - t.p[j * 3 + 2], d = u * u + v * v + w * w;
                    if (d < best || (d == best && t.no[j] < no)) { best = d; no = t.no[j]; }
                }
                if (whole_) continue;
                const double off = q[t.way[mid]] - t.p[mid * 3 + t.way[mid]];
                const bool low = off < 0.;
                // The side it lies on last, so that it is looked at first.
                lot[left].a = low ? mid + 1 : a; lot[left].b = low ? b : mid; lot[left++].off = off * off;
                lot[left].a = low ? a : mid + 1; lot[left].b = low ? mid : b; lot[left++].off = 0.;
            }
            if (s->which) s->which[at + i] = (int32_t)no;
            if (s->far) s->far[at + i] = (float)sqrt(best);
        }
    }
}
int64_t sums_nearest(const SumsAt *at, const void *tree, size_t n, int32_t *which, float *far) {
    Nearest s = {.at = at, .t = tree_of((void *)(uintptr_t)tree, n), .n = n, .which = which, .far = far, .bad = {-1}};
    shared(at->n, at->threads, nearest_lot, &s);
    return atomic_load(&s.bad.bad);
}

// ---- the nearest crack: bits by the cell their middle lies in, first by small cells, and where nothing is so near by large ones
/// from[h] to from[h + 1] of no: those whose cell stirs to h.
typedef struct { uint32_t *from, *no, mask; double cell; } Bins;
static uint32_t bins_of(size_t n) { uint32_t k = 64; while (k < n && k < 1u << 28) k *= 2; return k; }
static size_t bins_room(size_t n) { return (size_t)bins_of(n) + 2 + n; }
size_t sums_cracks_room(size_t bits, size_t sites) { return (bins_room(bits) * 2 + bins_room(sites)) * sizeof(uint32_t); }
static uint32_t bin_at(const Bins *b, const uint32_t c[3]) { return stir(c[0] * GX + c[1] * GY + c[2] * GZ) & b->mask; }
/// Middles of two ends, or places themselves.
static uint32_t bin_of(const Bins *b, const float *p, bool ends) {
    uint32_t c[3];
    for (int k = 0; k < 3; k++) (void)into((ends ? ((double)p[k] + (double)p[3 + k]) * .5 : (double)p[k]) / b->cell, &c[k]);
    return bin_at(b, c);
}
static Bins bins_made(uint32_t **room, const float *p, size_t n, size_t wide, bool ends, double cell) {
    Bins b = {*room, *room + bins_of(n) + 2, bins_of(n) - 1, cell};
    *room += bins_room(n);
    memset(b.from, 0, ((size_t)b.mask + 3) * sizeof *b.from);
    for (size_t i = 0; i < n; i++) b.from[bin_of(&b, p + i * wide, ends) + 2]++;
    for (size_t i = 2; i <= (size_t)b.mask + 2; i++) b.from[i] += b.from[i - 1];
    for (size_t i = 0; i < n; i++) b.no[b.from[bin_of(&b, p + i * wide, ends) + 1]++] = (uint32_t)i;
    return b;
}
/// Those round a cell, kept while the places stay in it, as the pixels of a picture do.
typedef struct { uint32_t c[3], many, a[27], b[27]; bool any; } Round;
static void round_of(const Bins *b, const double p[3], Round *r) {
    uint32_t c[3];
    for (int k = 0; k < 3; k++) (void)into(p[k] / b->cell, &c[k]);
    if (r->any && c[0] == r->c[0] && c[1] == r->c[1] && c[2] == r->c[2]) return;
    memcpy(r->c, c, sizeof c);
    r->any = true; r->many = 0;
    for (uint32_t i = 0; i < 27; i++) {
        const uint32_t e[3] = {c[0] + i % 3 - 1, c[1] + i / 3 % 3 - 1, c[2] + i / 9 - 1}, h = bin_at(b, e), from = b->from[h], to = b->from[h + 1];
        bool twice = from == to;
        for (uint32_t k = 0; k < r->many; k++) twice |= r->a[k] == from;
        if (!twice) { r->a[r->many] = from; r->b[r->many++] = to; }
    }
}
typedef struct { const SumsAt *at; const float *normal; const SumsCracks *of; Bins small, large, sites; double half, wide; float *far, *loose; int32_t *which, *site, *seen; Bad bad; } Cracks;
/// The nearest of those round p. Where two are as near, as at the end of one that stops on another, the one that p lies beside and not behind its end.
static double crack_near(const Cracks *s, const Bins *b, const Round *r, const double p[3], const float *n, int32_t *which, int32_t *seen, double *loose) {
    const double reach = s->of->deep * s->of->deep;
    const float *wide = s->of->half;
    double best = INFINITY, edge = INFINITY, most_ = INFINITY, sum = 0., is = INFINITY;
    for (uint32_t k = 0; k < r->many; k++) for (uint32_t i = r->a[k]; i < r->b[k]; i++) {
        const uint32_t no = b->no[i];
        const float *q = s->of->bit + (size_t)no * 9;
        if (n && n[0] * q[6] + n[1] * q[7] + n[2] * q[8] < .2f) continue;
        const double a[3] = {p[0] - (double)q[0], p[1] - (double)q[1], p[2] - (double)q[2]}, l[3] = {(double)q[3] - (double)q[0], (double)q[4] - (double)q[1], (double)q[5] - (double)q[2]};
        const double ll = l[0] * l[0] + l[1] * l[1] + l[2] * l[2], t = (a[0] * l[0] + a[1] * l[1] + a[2] * l[2]) / (ll > 0. ? ll : 1.), e = dmost(0., dleast(1., t));
        const double u = a[0] - l[0] * e, v = a[1] - l[1] * e, w = a[2] - l[2] * e, o = u * u + v * v + w * w, d = o * (e == t ? 1. : 1.002);
        // Along a straight line of them from -deep to deep this comes to 32 / 35 of its deep.
        if (o < reach) { const double k = 1. - o / reach; sum += k * k * k * sqrt(ll) * (double)s->of->much[no]; }
        // No root is taken of what is farther than the best, were it as wide as any.
        if (wide && d < most_) {
            const double to = sqrt(d) - (double)wide[no];
            if (to < edge) { edge = to; is = d; *seen = (int32_t)no; most_ = (to + s->wide) * (to + s->wide); }
        }
        if (!(d < best)) continue;
        best = d;
        const double side = (double)q[6] * (l[1] * a[2] - l[2] * a[1]) + (double)q[7] * (l[2] * a[0] - l[0] * a[2]) + (double)q[8] * (l[0] * a[1] - l[1] * a[0]);
        *which = (int32_t)(no * 2 + (side < 0.));
    }
    *loose = sum * (35. / 32.) / s->of->deep;
    if (!wide) { is = best; *seen = *which < 0 ? -1 : *which >> 1; }
    return sqrt(is);
}
static void cracks_lot(void *of, size_t from, size_t to, uint32_t who) {
    Cracks *s = of;
    (void)who;
    Round small = {.any = false}, large = {.any = false}, sites = {.any = false};
    for (size_t at = from; at < to; at += HAND) {
        const size_t n = to - at < HAND ? to - at : HAND;
        double x[3][HAND];
        if (!places(s->at, at, n, x[0], x[1], x[2], &s->bad)) return;
        for (size_t i = 0; i < n; i++) {
            const double p[3] = {x[0][i], x[1][i], x[2][i]};
            const float *way = s->normal ? s->normal + (at + i) * 3 : NULL;
            int32_t which = -1, site = -1, seen = -1;
            double loose = 0., less;
            round_of(&s->small, p, &small);
            double far = crack_near(s, &s->small, &small, p, way, &which, &seen, &loose);
            if (!(far <= s->small.cell - s->half - s->wide)) { round_of(&s->large, p, &large); which = seen = -1; far = crack_near(s, &s->large, &large, p, way, &which, &seen, &less); }
            if (!(far <= s->large.cell - s->half - s->wide)) {
                double best = INFINITY;
                far = s->large.cell - s->half - s->wide; which = seen = -1;
                round_of(&s->sites, p, &sites);
                for (uint32_t k = 0; k < sites.many; k++) for (uint32_t j = sites.a[k]; j < sites.b[k]; j++) {
                    const float *q = s->of->site + (size_t)s->sites.no[j] * 3;
                    const double u = p[0] - (double)q[0], v = p[1] - (double)q[1], w = p[2] - (double)q[2], d = u * u + v * v + w * w;
                    if (d < best) { best = d; site = (int32_t)s->sites.no[j]; }
                }
            }
            s->loose[at + i] = (float)loose; s->far[at + i] = (float)far; s->which[at + i] = which; s->site[at + i] = site; s->seen[at + i] = seen;
        }
    }
}
int64_t sums_cracks(const SumsAt *at, const float *normal, const SumsCracks *of, void *room, float *far, int32_t *which, int32_t *site, float *loose, int32_t *seen) {
    Cracks s = {.seen = seen, .loose = loose, .at = at, .normal = normal, .of = of, .far = far, .which = which, .site = site, .bad = {-1}};
    uint32_t *r = room;
    for (size_t i = 0; i < of->bits; i++) { const float *q = of->bit + i * 9; const double a = (double)q[3] - (double)q[0], b = (double)q[4] - (double)q[1], c = (double)q[5] - (double)q[2]; s.half = dmost(s.half, sqrt(a * a + b * b + c * c) * .5); }
    s.half *= 1.001;
    for (size_t i = 0; of->half && i < of->bits; i++) s.wide = dmost(s.wide, (double)of->half[i]);
    s.small = bins_made(&r, of->bit, of->bits, 9, true, of->deep * 1.1 + s.half + s.wide);
    s.large = bins_made(&r, of->bit, of->bits, 9, true, of->deep * 6. + s.half + s.wide);
    s.sites = bins_made(&r, of->site, of->sites, 3, false, of->apart);
    shared(at->n, at->threads, cracks_lot, &s);
    return atomic_load(&s.bad.bad);
}

// ---- a skin over a grid: out from what is there by the ball, and back again (a closing). Worked out a block at a time with so much round it as the ball reaches: which
// block a place is in says what is done there, and threads only who does it. Ways in cells, to the nearest place of a skin that lies between two cells.
enum { BLOCK = 32, HELD = 7 };       // floats a cell: what is there, how far out of it, the ball, the way to the nearest (3) and its square
typedef struct { const SumsGrid *g; const float *in, *ball; uint32_t each, reach; float *room; float *out; Bad bad; } Drawing;
static uint32_t reach_in(const SumsGrid *g, double most_) { const double k = ceil(most_ / g->cell); return (uint32_t)dleast(dmost(k, 0.), (double)SUMS_BALL) + 3u; }
static size_t skin_cells(uint32_t reach) { const size_t w = BLOCK + 2 * (size_t)reach; return w * w * w; }
size_t sums_skin_room(const SumsGrid *g, double most_) { return skin_cells(reach_in(g, most_)) * HELD * sizeof(float) * threads_of(g->threads); }

typedef struct { float *x, *y, *z, *d; const float *q; size_t w; } Ways;
/// The places of the skin next to each cell inside (q below 0) that has one outside beside it, or the other way round.
static void ways_begin(const Ways *o, bool inside) {
    const size_t w = o->w, step[3] = {1, w, w * w};
    for (size_t k = 0; k < w; k++) for (size_t j = 0; j < w; j++) for (size_t i = 0; i < w; i++) {
        const size_t c = (k * w + j) * w + i, at[3] = {i, j, k};
        o->x[c] = o->y[c] = o->z[c] = 0.f;
        o->d[c] = 1e9f;
        const float a = o->q[c];
        if ((a < 0.f) != inside) continue;
        float to[3] = {0.f, 0.f, 0.f}, sum = 0.f;
        for (int e = 0; e < 3; e++) {
            float best = 2.f;
            for (int s = -1; s <= 1; s += 2) {
                if (s < 0 ? at[e] == 0 : at[e] + 1 == w) continue;
                const float b = o->q[s < 0 ? c - step[e] : c + step[e]];
                if ((b < 0.f) == inside) continue;
                const float t = most(a / (a - b), 1e-3f);        // a and b are of two signs, or b is 0 and a is not, or the other way round
                if (t < best) { best = t; to[e] = (float)s * t; }
            }
            if (best < 2.f) sum += 1.f / (best * best);
        }
        if (!(sum > 0.f)) continue;
        // The plane through the places on the three ways: its nearest point.
        float v[3], g[3], up = 0.f, d = 1.f / sum;
        for (int e = 0; e < 3; e++) v[e] = to[e] != 0.f ? 1.f / (to[e] * sum) : 0.f;
        // That plane cuts off what is round. Where the numbers round it say how they rise, and much the same of how far off it is, they are nearer to the truth.
        for (int e = 0; e < 3; e++) { g[e] = at[e] == 0 || at[e] + 1 == w ? 9.f : .5f * (o->q[c + step[e]] - o->q[c - step[e]]); up += g[e] * g[e]; }
        if (up > .36f && up < 2.6f) {
            const float k = a / up, n = k * a;
            if (n > .3f * d && n < 1.1f * d) { d = n; for (int e = 0; e < 3; e++) v[e] = -g[e] * k; }
        }
        o->x[c] = v[0]; o->y[c] = v[1]; o->z[c] = v[2]; o->d[c] = d;
    }
}
static inline void ways_row(const Ways *o, size_t c, size_t from, float ey, float ez) {        // a whole row from the one beside it
    float *restrict x = o->x + c, *restrict y = o->y + c, *restrict z = o->z + c, *restrict d = o->d + c;
    const float *restrict fx = o->x + from, *restrict fy = o->y + from, *restrict fz = o->z + from, *restrict fd = o->d + from;
    for (size_t i = 0; i < o->w; i++) {
        const float b = fy[i] + ey, e = fz[i] + ez, n = fd[i] < 1e8f ? fx[i] * fx[i] + b * b + e * e : 1e9f;
        const bool it = n < d[i];
        x[i] = it ? fx[i] : x[i]; y[i] = it ? b : y[i]; z[i] = it ? e : z[i]; d[i] = it ? n : d[i];
    }
}
static inline void ways_one(const Ways *o, size_t c, size_t from, float ex) {
    if (!(o->d[from] < 1e8f)) return;
    const float a = o->x[from] + ex, n = a * a + o->y[from] * o->y[from] + o->z[from] * o->z[from];
    if (n < o->d[c]) { o->x[c] = a; o->y[c] = o->y[from]; o->z[c] = o->z[from]; o->d[c] = n; }
}
static void ways_along(const Ways *o, size_t row) { for (size_t i = 1; i < o->w; i++) ways_one(o, row + i, row + i - 1, -1.f); for (size_t i = o->w - 1; i-- > 0;) ways_one(o, row + i, row + i + 1, 1.f); }
static void ways_go(const Ways *o) {
    const size_t w = o->w, l = w * w;
    for (int back = 0; back < 2; back++) for (size_t kk = 0; kk < w; kk++) {
        const size_t k = back ? w - 1 - kk : kk, at = k * l;
        if (kk) for (size_t j = 0; j < w; j++) ways_row(o, at + j * w, (back ? at + l : at - l) + j * w, 0.f, back ? 1.f : -1.f);
        for (size_t j = 0; j < w; j++) { if (j) ways_row(o, at + j * w, at + (j - 1) * w, -1.f, 0.f); ways_along(o, at + j * w); }
        for (size_t j = w - 1; j-- > 0;) { ways_row(o, at + j * w, at + (j + 1) * w, 1.f, 0.f); ways_along(o, at + j * w); }
    }
}
/// How far a cell is off that skin. Each way ends at one place a cell, so right at the skin it is a little too long: there the numbers themselves say it, where they rise as a distance does.
static float ways_far(const Ways *o, size_t c, float none) {
    const float d = o->d[c] < 1e8f ? sqrtf(o->d[c]) : none, a = fabsf(o->q[c]);
    const size_t w = o->w, at[3] = {c % w, c / w % w, c / w / w}, step[3] = {1, w, w * w};
    if (d >= none || a > 2.5f) return d;
    float up = 0.f;
    for (int e = 0; e < 3; e++) { if (at[e] == 0 || at[e] + 1 == w) return d; const float g = .5f * (o->q[c + step[e]] - o->q[c - step[e]]); up += g * g; }
    if (up < .64f || up > 1.56f) return d;
    const float n = a / sqrtf(up), t = least(most((n - 1.f) * (1.f / 1.5f), 0.f), 1.f);
    return n > d ? d : n + (d - n) * t * t * (3.f - 2.f * t);
}
static size_t held_at(size_t at, size_t i, uint32_t reach, uint32_t many) { const size_t p = at + i; return p < reach ? 0 : p - reach >= many ? many - 1 : p - reach; }
static void skin_lot(void *of, size_t from, size_t to, uint32_t who) {
    Drawing *s = of;
    const SumsGrid *g = s->g;
    const size_t nx = g->many[0], ny = g->many[1], nz = g->many[2], bx = (nx + BLOCK - 1) / BLOCK, by = (ny + BLOCK - 1) / BLOCK;
    (void)to;
    const size_t me = from / LOT, ox = me % bx * BLOCK, oy = me / bx % by * BLOCK, oz = me / bx / by * BLOCK;
    const float one = (float)(1. / g->cell);
    const size_t ex = nx - ox < BLOCK ? nx - ox : BLOCK, ey = ny - oy < BLOCK ? ny - oy : BLOCK, ez = nz - oz < BLOCK ? nz - oz : BLOCK;
    // As much round it as the largest ball there reaches, and no more: a thin limb beside a broad trunk asks for little.
    float large = 0.f;
    for (size_t k = oz > s->reach ? oz - s->reach : 0; s->each && k < nz && k < oz + BLOCK + s->reach; k++) for (size_t j = oy > s->reach ? oy - s->reach : 0; j < ny && j < oy + BLOCK + s->reach; j++)
        for (size_t i = ox > s->reach ? ox - s->reach : 0, p = (k * ny + j) * nx; i < nx && i < ox + BLOCK + s->reach; i++) {
            const float b = s->ball[p + i] * one;
            if (!(b >= 0.f && b <= (float)SUMS_BALL)) { is_bad(&s->bad, p + i); return; }
            large = most(large, b);
        }
    const uint32_t reach = s->each ? (uint32_t)least(ceilf(large) + 3.f, (float)s->reach) : s->reach;
    const size_t w = BLOCK + 2 * (size_t)reach, all = w * w * w, room = BLOCK + 2 * (size_t)s->reach;
    // Nothing is filled up deep within, nor farther off than a ball reaches.
    float low = 1e9f, high = -1e9f;
    for (size_t k = 0; k < ez; k++) for (size_t j = 0; j < ey; j++) for (size_t i = 0, p = ((oz + k) * ny + oy + j) * nx + ox; i < ex; i++) {
        const float a = s->in[p + i] * one;
        if (!(fabsf(s->in[p + i]) <= (float)SUMS_FAR)) { is_bad(&s->bad, p + i); return; }
        low = least(low, a); high = most(high, a);
    }
    if (high < -3.f || low > 2.f * (float)reach) {
        for (size_t k = 0; k < ez; k++) for (size_t j = 0; j < ey; j++) { const size_t p = ((oz + k) * ny + oy + j) * nx + ox; memcpy(s->out + p, s->in + p, ex * sizeof(float)); }
        return;
    }
    float *in = s->room + (size_t)who * room * room * room * HELD, *far = in + all, *ball = far + all;
    const Ways o = {ball + all, ball + 2 * all, ball + 3 * all, ball + 4 * all, in, w};
    bool inside = false;
    for (size_t k = 0, c = 0; k < w; k++) for (size_t j = 0; j < w; j++) {
        const size_t row = (held_at(oz, k, reach, g->many[2]) * ny + held_at(oy, j, reach, g->many[1])) * nx;
        for (size_t i = 0; i < w; i++, c++) {
            const size_t p = row + held_at(ox, i, reach, g->many[0]);
            const float a = s->in[p], b = s->ball[s->each ? p : 0] * one;
            if (!(fabsf(a) <= (float)SUMS_FAR) || !(b >= 0.f && b <= (float)SUMS_BALL)) { is_bad(&s->bad, p); return; }
            in[c] = a * one; ball[c] = b; inside |= a < 0.f;
        }
    }
    if (inside) {
        ways_begin(&o, false);
        ways_go(&o);
        // Out of it as far as the ball is wide. What lies farther off than the block knows of may have a nearer one beyond it: there what was given stays.
        const float most_ = (float)reach;
        for (size_t c = 0; c < all; c++) { const float d = ways_far(&o, c, most_); far[c] = in[c] < 0.f ? in[c] : d < most_ ? d : most(in[c], most_); }
        for (size_t c = 0; c < all; c++) { in[c] = far[c] - ball[c]; if (in[c] == 0.f) in[c] = 1e-6f; }
        ways_begin(&o, true);
        ways_go(&o);
        // By rows and columns alone the nearest is missed here and there, by up to a third of a cell: where the skin will be, all 26 round a cell are asked, twice.
        for (int again = 0; again < 2; again++) for (size_t k = 1; k + 1 < w; k++) for (size_t j = 1; j + 1 < w; j++) for (size_t i = 1; i + 1 < w; i++) {
            const size_t c = (k * w + j) * w + i;
            if (!(fabsf(far[c]) < 2.5f) || in[c] >= 0.f) continue;
            for (int q = 0; q < 27; q++) {
                const int a = q % 3 - 1, b = q / 3 % 3 - 1, e = q / 9 - 1;
                const size_t n = (size_t)((ptrdiff_t)c + (e * (ptrdiff_t)w + b) * (ptrdiff_t)w + a);
                if (!(o.d[n] < 1e8f)) continue;
                const float x = o.x[n] + (float)a, y = o.y[n] + (float)b, z = o.z[n] + (float)e, d = x * x + y * y + z * z;
                if (d < o.d[c]) { o.x[c] = x; o.y[c] = y; o.z[c] = z; o.d[c] = d; }
            }
        }
    }
    for (size_t k = 0; k < ez; k++) for (size_t j = 0; j < ey; j++) for (size_t i = 0; i < ex; i++) {
        const size_t c = ((k + reach) * w + j + reach) * w + i + reach, p = ((oz + k) * ny + oy + j) * nx + ox + i;
        float a = inside ? far[c] : in[c];
        if (inside && in[c] < 0.f && ball[c] > 0.f) {
            // What is filled up; the last tenth of a cell of it is how finely a grid can tell, and is none.
            const float h = a - (ball[c] - ways_far(&o, c, (float)reach + ball[c])), t = least(most((h - .1f) * 2.5f, 0.f), 1.f);
            a -= h * t * t * (3.f - 2.f * t);
        }
        s->out[p] = a * (float)g->cell;
    }
}
int64_t sums_skin(const SumsGrid *g, const float *in, const float *ball, uint32_t each, double most_, void *room, float *out) {
    Drawing s = {.g = g, .in = in, .ball = ball, .each = each, .reach = reach_in(g, most_), .room = room, .out = out, .bad = {-1}};
    size_t n = 1;
    for (int k = 0; k < 3; k++) n *= (g->many[k] + (size_t)BLOCK - 1) / BLOCK;
    shared(n * LOT, g->threads, skin_lot, &s);
    return atomic_load(&s.bad.bad);
}

typedef struct { const SumsGrid *g; const float *in; float *out; const float *share; uint32_t reach, axis; float far; Bad bad; } Evening;
static void even_lot(void *of, size_t from, size_t to, uint32_t who) {
    Evening *s = of;
    (void)who;
    const size_t step = s->axis == 0 ? 1 : s->axis == 1 ? s->g->many[0] : (size_t)s->g->many[0] * s->g->many[1], many = s->g->many[s->axis], nx = s->g->many[0];
    for (size_t at = from; at < to;) {
        // As far as the row goes: all of it but along x is as far from both edges.
        const size_t i = at % nx, n = nx - i < to - at ? nx - i : to - at, place = at / step % many;
        float *restrict o = s->out + at;
        for (size_t k = 0; k < n; k++) o[k] = 0.f;
        for (uint32_t r = 0; r <= 2 * s->reach; r++) {
            const float w = s->share[r];
            if (s->axis) {
                const size_t q = held_at(place, r, s->reach, (uint32_t)many);
                const float *restrict a = s->in + at - place * step + q * step;
                for (size_t k = 0; k < n; k++) o[k] += w * most(-s->far, least(s->far, a[k]));
            } else for (size_t k = 0; k < n; k++) o[k] += w * most(-s->far, least(s->far, s->in[at - i + held_at(i + k, r, s->reach, (uint32_t)many)]));
        }
        for (size_t k = 0; k < n && !s->axis; k++) if (!(fabsf(s->in[at + k]) <= (float)SUMS_FAR)) { is_bad(&s->bad, at + k); return; }
        at += n;
    }
}
int64_t sums_evened(const SumsGrid *g, const float *in, double wide, float far, float *room, float *out) {
    float share[2 * SUMS_BALL + 1];
    const uint32_t reach = (uint32_t)dleast(ceil(3. * wide), (double)SUMS_BALL);
    double sum = 0.;
    for (uint32_t i = 0; i <= 2 * reach; i++) { const double x = ((double)i - (double)reach) / wide; sum += exp(-.5 * x * x); }
    for (uint32_t i = 0; i <= 2 * reach; i++) { const double x = ((double)i - (double)reach) / wide; share[i] = (float)(exp(-.5 * x * x) / sum); }
    Evening s = {.g = g, .in = in, .out = out, .share = share, .reach = reach, .far = far, .bad = {-1}};
    const size_t n = (size_t)g->many[0] * g->many[1] * g->many[2];
    for (s.axis = 0; s.axis < 3 && atomic_load(&s.bad.bad) < 0; s.axis++) {
        shared(n, g->threads, even_lot, &s);
        s.in = s.out;
        s.out = s.out == out ? room : out;
    }
    return atomic_load(&s.bad.bad);
}

typedef struct { const SumsAt *at; const SumsGrid *g; const double *from; const float *in; float *out; Bad bad; } Within;
static void within_lot(void *of, size_t from, size_t to, uint32_t who) {
    Within *s = of;
    (void)who;
    const size_t nx = s->g->many[0], ny = s->g->many[1];
    for (size_t at = from; at < to; at += HAND) {
        const size_t n = to - at < HAND ? to - at : HAND;
        double x[3][HAND];
        if (!places(s->at, at, n, x[0], x[1], x[2], &s->bad)) return;
        for (size_t i = 0; i < n; i++) {
            size_t c[3];
            float w[3][3];
            bool in = true;
            for (int e = 0; e < 3; e++) {
                const double q = (x[e][i] - s->from[e]) / s->g->cell, m = floor(q + .5);
                if (!(m >= 1. && m + 2. <= (double)s->g->many[e])) { in = false; break; }
                const float t = (float)(q - m);
                c[e] = (size_t)m - 1;
                w[e][0] = .5f * (.5f - t) * (.5f - t); w[e][1] = .75f - t * t; w[e][2] = .5f * (.5f + t) * (.5f + t);
            }
            if (!in) continue;
            float sum = 0.f;
            for (size_t k = 0; k < 3; k++) for (size_t j = 0; j < 3; j++) {
                const float *r = s->in + ((c[2] + k) * ny + c[1] + j) * nx + c[0];
                sum += w[2][k] * w[1][j] * (w[0][0] * r[0] + w[0][1] * r[1] + w[0][2] * r[2]);
            }
            s->out[at + i] = sum;
        }
    }
}
int64_t sums_within(const SumsAt *at, const SumsGrid *g, const double from[3], const float *in, float *out) {
    Within s = {.at = at, .g = g, .from = from, .in = in, .out = out, .bad = {-1}};
    shared(at->n, at->threads, within_lot, &s);
    return atomic_load(&s.bad.bad);
}
