// run: noise
// run: cells
// run: strokes 60
// run: ovals 80
// run: outline 60
// run: balls 60
// run: relief 60
// run: melt
// run: through 40
// run: skin 12
// run: nearest 60
// run: cracks 40
// run: odd
// threads: strokes 6
// threads: ovals 6
// threads: balls 6
// threads: outline 6
// threads: relief 6
// threads: through 6
// threads: skin 2
// threads: nearest 6
// threads: cracks 6
// threads: noise
// threads: odd
// Each sum against the plain formula, worked out in doubles over every piece; and that a place is answered alike, to the bit, whatever is asked with it.
#include "base/safe.h"
#include "sums/sums.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t seed = 7;
static double chance(void) { seed = seed * 6364136223846793005u + 1442695040888963407u; return (double)(seed >> 34) / 1073741824.; }
static double about(double wide) { return (chance() * 2. - 1.) * wide; }
static double dleast(double a, double b) { return a < b ? a : b; }
static double dmost(double a, double b) { return a > b ? a : b; }
static size_t bad = 0;
#define SAY(...) do { if (bad++ < 12) printf(__VA_ARGS__); } while (0)
LIST(double, Doubles);
LIST(float, Floats);
LIST(int32_t, Numbers);
LIST(uint32_t, Firsts);
LIST(uint8_t, Room);
/// Of all that was answered: the same on every processor and by every compiler.
static uint64_t told = 0;
static void marked(const Floats *o) { for (size_t i = 0; i < o->n; i++) { uint32_t b; memcpy(&b, &o->p[i], 4); told = (told ^ b) * 0x9e3779b97f4a7c15u; told ^= told >> 29; } }
typedef struct { Mem m; Doubles p; Floats f; uint32_t wide; size_t n; } Places;

/// Some lie in rows as a grid's do, some anywhere, some all at one place, some on the pieces themselves.
static void strewn(Places *a, uint32_t wide, size_t n, double size, const Doubles *on) {
    mem_open(&a->m);
    a->p = (Doubles){0};
    a->f = (Floats){0};
    a->wide = wide;
    a->n = n;
    SIZED(&a->m, a->p, n * wide);
    SIZED(&a->m, a->f, n * wide);
    const int how = (int)(chance() * 4.);
    const size_t row = (size_t)ceil(pow((double)n, 1. / wide));
    for (size_t i = 0; i < n; i++) for (uint32_t k = 0; k < wide; k++) {
        size_t at = i;
        for (uint32_t j = 0; j < k; j++) at /= row;
        double x = how == 0 ? ((double)(at % row) / (double)row * 2.4 - 1.2) * size : how == 1 ? about(1.3) * size : how == 2 ? .1 * size : AT(*on, (i * wide + k) % on->n) + (i % 3 ? about(.02) * size : 0.);
        AT(a->f, i * wide + k) = (float)x;
        AT(a->p, i * wide + k) = i % 2 ? (double)(float)x : x;
    }
}
static SumsAt at_of(const Places *a, bool fine, uint32_t threads) { return (SumsAt){.p = fine ? (const void *)a->p.p : (const void *)a->f.p, .n = a->n, .wide = a->wide, .fine = fine, .threads = threads}; }
static void near_to(const char *what, double is, double should, double room, const double *p, uint32_t wide) {
    if (!(fabs(is - should) <= room)) SAY("%s: %.9g and should be %.9g at %g %g %g\n", what, is, should, p[0], p[1], wide == 3 ? p[2] : 0.);
}
static void *room_of(Places *a, Room *r, size_t pieces, uint32_t threads) {
    SIZED(&a->m, *r, sums_room(pieces, threads) + 64);
    return r->p + (64 - (uintptr_t)r->p % 64) % 64;
}

static uint32_t stirred(uint32_t h) { h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; return h ^ h >> 15; }
static uint32_t at_cell(double x, double y, double z) { return (uint32_t)(int64_t)x * 0x9e3779b1u + (uint32_t)(int64_t)y * 0x85ebca77u + (uint32_t)(int64_t)z * 0xc2b2ae3du; }
static double plain_noise(const double *p, uint32_t wide, const double size[3], uint32_t octaves, double rough, uint32_t s0, bool ridge) {
    double sum = 0., all = 0., share = 1., fine = 1.;
    for (uint32_t o = 0; o < octaves; o++, share *= rough, fine *= 2.) {
        const uint32_t s = stirred(s0 * 0x9e3779b9u + o * 0x7f4a7c15u + 0x3c6ef372u);
        static const double MORE[] = {.000317, .000271, .000193};
        double c[3] = {0}, t[3] = {0}, v = 0.;
        for (uint32_t k = 0; k < wide; k++) { const double x = p[k] * (1. / size[k]) * fine + (s >> 10 * k & 1023) / 1024. + MORE[k]; c[k] = floor(x); t[k] = x - c[k]; }
        for (int e = 0; e < (wide == 3 ? 8 : 4); e++) {
            const uint32_t h = stirred(at_cell(c[0] + (e & 1), c[1] + (e >> 1 & 1), c[2] + (e >> 2)) + s);
            double by = 1., lean = 0.;
            for (uint32_t k = 0; k < wide; k++) { const int on = e >> k & 1; const double f = t[k] * t[k] * t[k] * (t[k] * (t[k] * 6. - 15.) + 10.); by *= on ? f : 1. - f; lean += ((h >> 10 * k & 1023) * 2. / 1023. - 1.) * (t[k] - on); }
            v += by * lean;
        }
        v *= wide == 3 ? 1.72 : 1.96;
        if (ridge) { v = 1. - fabs(v); v = v > 0. ? v * v : 0.; }
        sum += share * v;
        all += ridge ? share : share * share;
    }
    return ridge ? sum / all : sum / sqrt(all);
}
static void noise(void) {
    for (int round = 0; round < 24; round++) {
        Places a;
        Mem m;
        mem_open(&m);
        Floats o = {0}, o2 = {0};
        Doubles none = {0};
        SIZED(&m, none, 3);
        FILL(none, .5);
        const uint32_t wide = round % 2 ? 3 : 2, octaves = 1 + (uint32_t)(chance() * 9.);
        const bool ridge = round % 3 == 0;
        const double size[3] = {.01 + chance(), .01 + chance(), .01 + chance()}, rough = round % 5 ? .5 : chance();
        strewn(&a, wide, 1 + (size_t)(chance() * 40000.), 3., &none);
        SIZED(&m, o, a.n);
        SIZED(&m, o2, a.n);
        SumsAt at = at_of(&a, true, 1 + round % 5);
        if (sums_noise(&at, size, octaves, rough, (uint32_t)round, ridge, o.p) != -1) SAY("noise: a place is refused\n");
        marked(&o);
        double sum = 0., sq = 0.;
        for (size_t i = 0; i < a.n; i++) {
            const double y = (double)AT(o, i);
            near_to("noise", y, plain_noise(&AT(a.p, i * wide), wide, size, octaves, rough, (uint32_t)round, ridge), 1e-5, &AT(a.p, i * wide), wide);
            sum += y;
            sq += y * y;
            if (ridge && !(y >= 0. && y <= 1.)) SAY("a ridge is %g\n", y);
        }
        (void)sum; (void)sq;
        // One by one from the back, and it is the same to the bit.
        for (size_t i = a.n; i-- > 0 && i + 300 > a.n;) { SumsAt one = {.p = &AT(a.p, i * wide), .n = 1, .wide = wide, .fine = 1, .threads = 1}; sums_noise(&one, size, octaves, rough, (uint32_t)round, ridge, &AT(o2, i)); if (memcmp(&AT(o, i), &AT(o2, i), 4)) SAY("noise: a place by itself is answered otherwise\n"); }
        mem_close(&m);
        mem_close(&a.m);
    }
    // Round 0 and a third to either side, whatever the octaves; and it does not leap from one cell to the next.
    for (uint32_t k = 0; k < 8; k++) {
        const size_t N = 200000;
        Mem m;
        mem_open(&m);
        Doubles p = {0};
        Floats o = {0};
        const uint32_t wide = 2 + k % 2;
        SIZED(&m, p, N * wide);
        SIZED(&m, o, N);
        for (size_t i = 0; i < p.n; i++) AT(p, i) = about(400.);
        SumsAt at = {.p = p.p, .n = N, .wide = wide, .fine = 1, .threads = 4};
        sums_noise(&at, (const double[]){1., 1., 1.}, 1 + k, .5, k, false, o.p);
        double sum = 0., sq = 0.;
        for (size_t i = 0; i < N; i++) { sum += (double)AT(o, i); sq += (double)AT(o, i) * (double)AT(o, i); }
        const double mid = sum / (double)N, wide_ = sqrt(sq / (double)N - mid * mid);
        if (fabs(mid) > .01 || fabs(wide_ - .333) > .02) SAY("noise of %u octaves in %u: round %.4f, %.4f to either side\n", 1 + k, wide, mid, wide_);
        for (size_t i = 0; i < N * wide; i++) AT(p, i) = i % wide ? .3 : (double)(i / wide) * 1e-4;
        sums_noise(&at, (const double[]){1., 1., 1.}, 1, .5, k, false, o.p);
        for (size_t i = 1; i < N; i++) if (fabsf(AT(o, i) - AT(o, i - 1)) > 1e-3f) SAY("noise leaps at %zu\n", i);
        mem_close(&m);
    }
}
static void cells(void) {
    for (int round = 0; round < 16; round++) {
        Places a;
        Mem m;
        mem_open(&m);
        Floats near = {0}, next = {0}, which = {0};
        Doubles none = {0};
        SIZED(&m, none, 3);
        FILL(none, .5);
        const uint32_t wide = round % 2 ? 3 : 2, s = stirred((uint32_t)round * 0x9e3779b9u + 0x1b873593u);
        const double size[3] = {.1 + chance(), .1 + chance(), .1 + chance()}, jitter = round % 4 ? 1. : chance();
        strewn(&a, wide, 1 + (size_t)(chance() * 9000.), 3., &none);
        SIZED(&m, near, a.n);
        SIZED(&m, next, a.n);
        SIZED(&m, which, a.n);
        SumsAt at = at_of(&a, true, 3);
        if (sums_cells(&at, size, (uint32_t)round, jitter, near.p, next.p, which.p) != -1) SAY("cells: a place is refused\n");
        marked(&near); marked(&next); marked(&which);
        for (size_t i = 0; i < a.n; i++) {
            const double *p = &AT(a.p, i * wide);
            double c[3] = {0}, t[3] = {0}, one = 1e9, two = 1e9, id = 0.;
            for (uint32_t k = 0; k < wide; k++) { const double x = p[k] * (1. / size[k]); c[k] = floor(x); t[k] = x - c[k]; }
            for (int z = wide == 3 ? -3 : 0; z <= (wide == 3 ? 3 : 0); z++) for (int y = -3; y <= 3; y++) for (int x = -3; x <= 3; x++) {
                const uint32_t h = stirred(at_cell(c[0] + x, c[1] + y, c[2] + z) + s);
                const int o[3] = {x, y, z};
                double d = 0.;
                for (uint32_t k = 0; k < wide; k++) { const double u = o[k] + .5 + jitter * (((h >> 10 * k & 1023) + .5) / 1024. - .5) - t[k]; d += u * u; }
                d = sqrt(d);
                if (d < one) { two = one; one = d; id = (stirred(h + 0x5bd1e995u) >> 8) / 16777216.; } else if (d < two) two = d;
            }
            near_to("cells, near", (double)AT(near, i), one, 2e-6, p, wide);
            near_to("cells, next", (double)AT(next, i), two, 2e-6, p, wide);
            if (two - one > 1e-5) near_to("cells, which", (double)AT(which, i), id, 1e-6, p, wide);
        }
        mem_close(&m);
        mem_close(&a.m);
    }
}

static double plain_melt(double a, double b, double k) { const double h = k > 0. && fabs(a - b) < k ? (k - fabs(a - b)) / k : 0.; return (a < b ? a : b) - h * h * h * k / 6.; }
/// The least over balls rolled along a piece: three times closer round the best so far.
static double plain_piece(const double *a, const double *b, double ra, double rb, const double *p, double *where) {
    double low = 0., high = 1., best = 1e30, at = 0.;
    for (int turn = 0; turn < 7; turn++) {
        for (int i = 0; i <= 24; i++) {
            const double t = low + (high - low) * i / 24.;
            double d = 0.;
            for (int k = 0; k < 3; k++) { const double x = a[k] + (b[k] - a[k]) * t - p[k]; d += x * x; }
            d = sqrt(d) - (ra + (rb - ra) * t);
            if (d < best) { best = d; at = t; }
        }
        const double w = (high - low) / 20.;
        low = at - w < 0. ? 0. : at - w;
        high = at + w > 1. ? 1. : at + w;
    }
    *where = at;
    return best;
}
/// All of them flown into one, one after another: each rounded by as much less as it runs like those before it, told from four places half its melt off.
typedef double (*Far)(const void *of, uint32_t one, const double *p);
static double plain_sum(Far far, const void *of, uint32_t many, const float *melt, const double *p, bool flat) {
    static const double WAY[4][3] = {{1., 1., 1.}, {1., -1., -1.}, {-1., 1., -1.}, {-1., -1., 1.}};
    double sum = 1e30;
    for (uint32_t i = 0; i < many; i++) {
        const double d = far(of, i, p), k = (double)melt[i];
        double share = 1.;
        if (fabs(sum - d) < k) {
            double a[3] = {0.}, b[3] = {0.}, ab = 0., aa = 0., bb = 0.;
            for (int w = 0; w < 4; w++) {
                double q[3], x = 1e30;
                for (int c = 0; c < 3; c++) q[c] = p[c] + (flat && c == 2 ? 0. : WAY[w][c] * k * .5 / sqrt(3.));
                for (uint32_t j = 0; j < i; j++) x = plain_melt(x, far(of, j, q), (double)melt[j]);
                const double y = far(of, i, q);
                for (int c = 0; c < (flat ? 2 : 3); c++) { a[c] += WAY[w][c] * x; b[c] += WAY[w][c] * y; }
            }
            for (int c = 0; c < 3; c++) { ab += a[c] * b[c]; aa += a[c] * a[c]; bb += b[c] * b[c]; }
            share = ab > 0. ? dmost(1. - ab * ab / (aa * bb + 1e-6 * pow(k * 2. / sqrt(3.), 4.)), 0.) : 1.;
            share = 1.2 * share / (sqrt(share) + .2);
        }
        sum = plain_melt(sum, d, k * share);
    }
    return sum;
}
typedef struct { const double *v, *r; const uint32_t *first; } Strung;
static double far_line(const void *of, uint32_t l, const double *p) {
    const Strung *s = of;
    const uint32_t from = s->first[l], to = s->first[l + 1];
    double one = 1e30, t;
    for (uint32_t j = from; j < (to - from > 1 ? to - 1 : to); j++) { const uint32_t e = to - from > 1 ? j + 1 : j; const double x = plain_piece(s->v + j * 3, s->v + e * 3, s->r[j], s->r[e], p, &t); one = x < one ? x : one; }
    return one;
}
typedef struct { const double *v, *r, *turn; } Egg;
static double far_ball(const void *of, uint32_t j, const double *p) {
    const Egg *s = of;
    double one = 0., two = 0., small = 1e30;
    for (int k = 0; k < 3; k++) {
        double q = 0.;
        for (int e = 0; e < 3; e++) q += (p[e] - s->v[j * 3 + (uint32_t)e]) * (s->turn ? s->turn[j * 9 + (uint32_t)(e * 3 + k)] : e == k);
        const double u = s->r[j * 3 + (uint32_t)k];
        one += q * q / u / u;
        two += q * q / u / u / u / u;
        small = u < small ? u : small;
    }
    one = sqrt(one);
    return two > 0. ? one * (one - 1.) / sqrt(two) : -small;
}
/// The same places again, some of them in another order, on one thread and in floats where they were floats: the same to the bit.
#define AGAIN(a, out, call) do { \
    Places b_; \
    mem_open(&b_.m); \
    b_.p = (Doubles){0}; b_.f = (Floats){0}; b_.wide = (a).wide; b_.n = (a).n / 3 + 1; \
    SIZED(&b_.m, b_.p, b_.n * b_.wide); \
    Firsts from_ = {0}; Floats o_ = {0}; \
    SIZED(&b_.m, from_, b_.n); SIZED(&b_.m, o_, b_.n); \
    for (size_t y_ = 0; y_ < b_.n; y_++) { AT(from_, y_) = (uint32_t)(chance() * (double)(a).n); for (uint32_t x_ = 0; x_ < b_.wide; x_++) AT(b_.p, y_ * b_.wide + x_) = AT((a).p, AT(from_, y_) * b_.wide + x_); } \
    const SumsAt again = at_of(&b_, true, 1); float *to = o_.p; \
    call; \
    for (size_t y_ = 0; y_ < b_.n; y_++) if (memcmp(&AT(o_, y_), &AT(out, AT(from_, y_)), 4)) SAY("%s: a place is answered otherwise among others: %.9g, %.9g\n", __func__, (double)AT(o_, y_), (double)AT(out, AT(from_, y_))); \
    mem_close(&b_.m); } while (0)

static void strokes(int rounds) {
    for (int round = 0; round < rounds; round++) {
        Places a;
        Mem m;
        mem_open(&m);
        const uint32_t lines = 1 + (uint32_t)(chance() * (round % 4 ? 6. : 40.)), wide = round % 3 ? 3 : 2, threads = 1 + (uint32_t)round % 6;
        const double size = pow(10., about(3.)), all = round % 3 == 1 ? chance() * .1 * size : -1.;
        const bool melts = round % 2, flat = round % 5 == 0;
        Doubles v = {0}, r = {0}, on = {0};
        Firsts first = {0};
        Floats melt = {0}, d = {0}, along = {0}, broad = {0}, d2 = {0};
        Numbers which = {0};
        PUSH(&m, first, 0);
        for (uint32_t i = 0; i < lines; i++) {
            double x[3] = {about(size), about(size), wide == 3 ? about(size) : 0.};
            const int many = 1 + (int)(chance() * 9.);
            for (int j = 0; j < many; j++) {
                for (uint32_t k = 0; k < 3; k++) { PUSH(&m, v, x[k]); if (k < wide) PUSH(&m, on, x[k]); }
                PUSH(&m, r, flat ? 0. : all >= 0. ? all : chance() * chance() * .3 * size);
                if (chance() > .1) for (uint32_t k = 0; k < wide; k++) x[k] += about(.3) * size;       // else twice the same point
            }
            PUSH(&m, first, (uint32_t)r.n);
            PUSH(&m, melt, melts && chance() > .2 ? (float)(chance() * .3 * size) : 0.f);
        }
        strewn(&a, wide, 1 + (size_t)(chance() * 3000.) + (round % 7 ? 0 : 40000), size, &on);
        SIZED(&m, d, a.n);
        SIZED(&m, d2, a.n);
        SIZED(&m, along, a.n);
        SIZED(&m, broad, a.n);
        SIZED(&m, which, a.n);
        Room room = {0};
        void *held = room_of(&a, &room, r.n, threads);
        const SumsAt at = at_of(&a, true, threads);
        if (sums_strokes(&at, v.p, r.p, NULL, first.p, lines, melt.p, held, d.p, which.p, along.p, broad.p) != -1) SAY("strokes: a place is refused\n");
        sums_strokes(&at, v.p, r.p, NULL, first.p, lines, melt.p, held, d2.p, NULL, NULL, NULL);
        if (memcmp(d.p, d2.p, a.n * 4)) SAY("strokes: it is another distance when where is not asked\n");
        marked(&d);
        AGAIN(a, d, sums_strokes(&again, v.p, r.p, NULL, first.p, lines, melt.p, held, to, NULL, NULL, NULL));
        for (size_t i = 0; i < a.n; i += a.n > 5000 ? 17 : 1) {
            double p[3] = {0}, sum, best = 1e30, mine = 1e30;
            for (uint32_t k = 0; k < wide; k++) p[k] = AT(a.p, i * wide + k);
            const uint32_t w = (uint32_t)AT(which, i);
            if (w >= lines) { SAY("strokes: it is line %u of %u\n", w, lines); break; }
            const Strung all_ = {v.p, r.p, first.p};
            for (uint32_t l = 0; l < lines; l++) { const double one = far_line(&all_, l, p); best = one < best ? one : best; if (l == w) mine = one; }
            sum = plain_sum(far_line, &all_, lines, melt.p, p, wide == 2);
            near_to("strokes", (double)AT(d, i), sum, 3e-6 * size, p, 3);
            near_to("strokes, which", mine, best, 3e-6 * size, p, 3);
            // Where it says it is nearest, it is that near.
            const double u = (double)AT(along, i), last = AT(first, w + 1) - AT(first, w) - 1.;
            if (!(u >= 0. && u <= last)) { SAY("strokes: along is %g of %g\n", u, last); continue; }
            const size_t j = AT(first, w) + (size_t)(floor(u) < last ? floor(u) : last > 0. ? last - 1. : 0.), e = last > 0. ? j + 1 : j;
            const double f = u - (double)(j - AT(first, w));
            double far = 0.;
            for (int k = 0; k < 3; k++) { const double x = AT(v, j * 3 + k) * (1. - f) + AT(v, e * 3 + k) * f - p[k]; far += x * x; }
            near_to("strokes, wide", (double)AT(broad, i), AT(r, j) * (1. - f) + AT(r, e) * f, 3e-5 * size, p, 3);
            near_to("strokes, along", sqrt(far) - (double)AT(broad, i), best, 3e-5 * size, p, 3);
        }
        mem_close(&m);
        mem_close(&a.m);
    }
}
/// Strokes whose section is no circle. With a circle for one they are the round ones; and what is said to be inside lies in an ellipsoid that is rolled along the piece.
static void ovals(int rounds) {
    for (int round = 0; round < rounds; round++) {
        Places a;
        Mem m;
        mem_open(&m);
        const bool circle = round % 3 == 0, single = round % 3 == 1, melts = round % 2;
        const uint32_t lines = single ? 1 : 1 + (uint32_t)(chance() * 9.), threads = 1 + (uint32_t)round % 6;
        const double size = pow(10., about(3.));
        Doubles v = {0}, r = {0}, r3 = {0}, up = {0};
        Firsts first = {0};
        Floats melt = {0}, d = {0}, d2 = {0}, along = {0}, broad = {0}, o = {0};
        Numbers which = {0};
        PUSH(&m, first, 0);
        for (uint32_t i = 0; i < lines; i++) {
            double x[3] = {about(size), about(size), about(size)}, way = chance() * 6.28;
            const int many = single ? 2 : 1 + (int)(chance() * 9.);
            const double thick = (.03 + chance() * .2) * size;
            for (int j = 0; j < many; j++) {
                for (int k = 0; k < 3; k++) PUSH(&m, v, x[k]);
                const double e = thick * (1. + about(.2));
                PUSH(&m, r, e);
                for (int k = 0; k < 3; k++) PUSH(&m, r3, circle ? e : e * (.4 + chance()));
                // The line goes along x and bends in y and z by less than half a right angle: over is any way square to x.
                way += about(.6);
                PUSH(&m, up, 0.); PUSH(&m, up, cos(way)); PUSH(&m, up, sin(way));
                if (chance() > .1 || single) { x[0] += (.1 + chance() * .3) * size; x[1] += about(.06) * size; x[2] += about(.06) * size; }
            }
            PUSH(&m, first, (uint32_t)r.n);
            PUSH(&m, melt, melts && chance() > .2 ? (float)(chance() * .3 * size) : 0.f);
        }
        strewn(&a, 3, 1 + (size_t)(chance() * 3000.) + (round % 7 ? 0 : 40000), size, &v);
        SIZED(&m, d, a.n); SIZED(&m, d2, a.n); SIZED(&m, o, a.n); SIZED(&m, along, a.n); SIZED(&m, broad, a.n); SIZED(&m, which, a.n);
        Room room = {0};
        void *held = room_of(&a, &room, r.n, threads);
        const SumsAt at = at_of(&a, true, threads);
        if (sums_strokes(&at, v.p, r3.p, up.p, first.p, lines, melt.p, held, d.p, which.p, along.p, broad.p) != -1) SAY("ovals: a place is refused\n");
        sums_strokes(&at, v.p, r3.p, up.p, first.p, lines, melt.p, held, d2.p, NULL, NULL, NULL);
        if (memcmp(d.p, d2.p, a.n * 4)) SAY("ovals: it is another distance when where is not asked\n");
        marked(&d);
        AGAIN(a, d, sums_strokes(&again, v.p, r3.p, up.p, first.p, lines, melt.p, held, to, NULL, NULL, NULL));
        if (circle) sums_strokes(&at, v.p, r.p, NULL, first.p, lines, melt.p, held, o.p, NULL, NULL, NULL);
        for (size_t i = 0; i < a.n; i += a.n > 5000 ? 17 : 1) {
            const double *p = &AT(a.p, i * 3);
            const uint32_t w = (uint32_t)AT(which, i);
            if (w >= lines) { SAY("ovals: it is line %u of %u\n", w, lines); break; }
            const double u = (double)AT(along, i), last = AT(first, w + 1) - AT(first, w) - 1.;
            if (!(u >= 0. && u <= last)) SAY("ovals: along is %g of %g\n", u, last);
            if (circle) near_to("ovals that are round", (double)AT(d, i), (double)AT(o, i), 4e-3 * fabs((double)AT(o, i)) + 1e-5 * size, p, 3);
            if (!single) continue;
            double e[3], len = 0., deep = 1e30;
            for (int k = 0; k < 3; k++) { e[k] = AT(v, 3 + k) - AT(v, k); len += e[k] * e[k]; }
            len = sqrt(len);
            for (int k = 0; k < 3; k++) e[k] /= len;
            double way[2][3];
            for (int end = 0; end < 2; end++) {
                double in = 0., l = 0.;
                for (int k = 0; k < 3; k++) in += AT(up, end * 3 + k) * e[k];
                for (int k = 0; k < 3; k++) { way[end][k] = AT(up, end * 3 + k) - in * e[k]; l += way[end][k] * way[end][k]; }
                for (int k = 0; k < 3; k++) way[end][k] /= sqrt(l);
            }
            for (int j = 0; j <= 400; j++) {
                const double t = j / 400.;
                double x[3], o3[3], l = 0., over = 0., across = 0., on = 0., half[4];
                for (int k = 0; k < 3; k++) { x[k] = p[k] - AT(v, k) - e[k] * len * t; o3[k] = way[0][k] * (1. - t) + way[1][k] * t; l += o3[k] * o3[k]; }
                l = sqrt(l);
                const double s[3] = {(e[1] * o3[2] - e[2] * o3[1]) / l, (e[2] * o3[0] - e[0] * o3[2]) / l, (e[0] * o3[1] - e[1] * o3[0]) / l};
                for (int k = 0; k < 3; k++) { over += x[k] * o3[k] / l; across += x[k] * s[k]; on += x[k] * e[k]; half[k] = AT(r3, k) * (1. - t) + AT(r3, 3 + k) * t; }
                half[3] = dleast(AT(r3, 0), .5 * (AT(r3, 1) + AT(r3, 2))) * (1. - t) + dleast(AT(r3, 3), .5 * (AT(r3, 4) + AT(r3, 5))) * t;
                const double one = across / half[0], two = over / (over > 0. ? half[1] : half[2]), three = on / half[3];
                deep = dleast(deep, sqrt(one * one + two * two + three * three));
            }
            if (deep > 1.0001 && AT(d, i) < 0.f) SAY("ovals: %g %g %g is inside by %g, and lies in none (%g)\n", p[0], p[1], p[2], (double)AT(d, i) / size, deep);
            if (deep < .7 && AT(d, i) > 0.f) SAY("ovals: %g %g %g is outside by %g, and lies in one (%g)\n", p[0], p[1], p[2], (double)AT(d, i) / size, deep);
        }
        mem_close(&m);
        mem_close(&a.m);
    }
}
static void outline(int rounds) {
    for (int round = 0; round < rounds; round++) {
        Places a;
        Mem m;
        mem_open(&m);
        const uint32_t lines = 1 + (uint32_t)(chance() * 5.), threads = 1 + (uint32_t)round % 6;
        const double size = pow(10., about(3.));
        Doubles v = {0};
        Firsts first = {0};
        Floats d = {0};
        PUSH(&m, first, 0);
        for (uint32_t i = 0; i < lines; i++) {
            const int many = 3 + (int)(chance() * (round % 3 ? 12. : 400.));
            const double x = about(.6), y = about(.6), wide = chance();
            for (int j = 0; j < many; j++) {
                const double t = j * 6.283185307 / many, w = wide * (round % 2 ? 1. : .6 + chance());
                // Level edges, upright ones and points that lie at one height are among them.
                PUSH(&m, v, (round % 5 ? x + cos(t) * w : floor((x + cos(t) * w) * 8.) / 8.) * size);
                PUSH(&m, v, (round % 5 ? y + sin(t) * w : floor((y + sin(t) * w) * 8.) / 8.) * size);
            }
            PUSH(&m, first, (uint32_t)(v.n / 2));
        }
        strewn(&a, 2, 1 + (size_t)(chance() * 3000.) + (round % 7 ? 0 : 40000), size, &v);
        SIZED(&m, d, a.n);
        Room room = {0};
        void *held = room_of(&a, &room, v.n / 2, threads);
        const SumsAt at = at_of(&a, true, threads);
        if (sums_outline(&at, v.p, first.p, lines, held, d.p) != -1) SAY("outline: a place is refused\n");
        marked(&d);
        AGAIN(a, d, sums_outline(&again, v.p, first.p, lines, held, to));
        for (size_t i = 0; i < a.n; i += a.n > 5000 ? 5 : 1) {
            const double *p = &AT(a.p, i * 2);
            double best = 1e30;
            bool in = false;
            for (uint32_t l = 0; l < lines; l++) for (uint32_t j = AT(first, l); j < AT(first, l + 1); j++) {
                const uint32_t e = j + 1 < AT(first, l + 1) ? j + 1 : AT(first, l);
                const double x = AT(v, j * 2), y = AT(v, j * 2 + 1), u = AT(v, e * 2) - x, w = AT(v, e * 2 + 1) - y, len = u * u + w * w;
                double t = len > 0. ? ((p[0] - x) * u + (p[1] - y) * w) / len : 0.;
                t = t < 0. ? 0. : t > 1. ? 1. : t;
                const double far = hypot(p[0] - x - t * u, p[1] - y - t * w);
                best = far < best ? far : best;
                if ((y > p[1]) != (y + w > p[1]) && p[0] < u * (p[1] - y) / w + x) in = !in;
            }
            // On the line itself either side will do.
            if (best > 1e-6 * size) near_to("outline", (double)AT(d, i), in ? -best : best, 1e-6 * size, p, 2);
            else near_to("outline", fabs((double)AT(d, i)), best, 1e-6 * size, p, 2);
        }
        mem_close(&m);
        mem_close(&a.m);
    }
}
static void balls(int rounds) {
    for (int round = 0; round < rounds; round++) {
        Places a;
        Mem m;
        mem_open(&m);
        const uint32_t many = 1 + (uint32_t)(chance() * (round % 4 ? 8. : 80.)), threads = 1 + (uint32_t)round % 6;
        const double size = pow(10., about(3.));
        const bool turned = round % 2;
        Doubles v = {0}, r = {0}, turn = {0};
        Floats melt = {0}, d = {0}, d2 = {0};
        Numbers which = {0};
        for (uint32_t i = 0; i < many; i++) {
            const double x = chance() * 6.28, y = chance() * 6.28, c = cos(x), s = sin(x), e = cos(y), f = sin(y), way[9] = {c, -s * e, s * f, s, c * e, -c * f, 0., f, e}, same = chance();
            for (int k = 0; k < 3; k++) { PUSH(&m, v, about(size)); PUSH(&m, r, (.02 + (round % 3 ? chance() : same) * .5) * size); }
            for (int k = 0; k < 9; k++) PUSH(&m, turn, way[k]);
            PUSH(&m, melt, chance() > .3 ? (float)(chance() * .3 * size) : 0.f);
        }
        strewn(&a, 3, 1 + (size_t)(chance() * 3000.) + (round % 7 ? 0 : 40000), size, &v);
        SIZED(&m, d, a.n);
        SIZED(&m, d2, a.n);
        SIZED(&m, which, a.n);
        Room room = {0};
        void *held = room_of(&a, &room, many, threads);
        const SumsAt at = at_of(&a, true, threads);
        if (sums_balls(&at, v.p, r.p, turned ? turn.p : NULL, many, melt.p, held, d.p, which.p) != -1) SAY("balls: a place is refused\n");
        marked(&d);
        AGAIN(a, d, sums_balls(&again, v.p, r.p, turned ? turn.p : NULL, many, melt.p, held, to, NULL));
        for (size_t i = 0; i < a.n; i += a.n > 5000 ? 5 : 1) {
            const double *p = &AT(a.p, i * 3);
            double best = 1e30, mine = 1e30, large = 0.;
            const Egg all = {v.p, r.p, turned ? turn.p : NULL};
            for (uint32_t j = 0; j < many; j++) {
                const double x = far_ball(&all, j, p);
                best = x < best ? x : best;
                large = dmost(large, fabs(x) / dleast(AT(r, j * 3), dleast(AT(r, j * 3 + 1), AT(r, j * 3 + 2))));
                if ((int32_t)j == AT(which, i)) mine = x;
            }
            const double sum = plain_sum(far_ball, &all, many, melt.p, p, false);
            // Right at a middle it is told by which way one is off it, and nobody is by so little.
            near_to("balls", (double)AT(d, i), sum, (2e-6 + 4e-7 * large) * size, p, 3);
            near_to("balls, which", mine, best, (2e-6 + 4e-7 * large) * size, p, 3);
        }
        mem_close(&m);
        mem_close(&a.m);
    }
}
/// One straight stroke at a place: how far off its middle in halves of its width, below 0 to its left, how far past its side, and how much of it counts there; what it has is in h, lift.
static double plain_stroke(const double *a, const double *n, const float *of, const double *p, bool flat, double *past, double *in, double *h, double *lift, double *t) {
    double d[3], q[3], len = 0., on = 0., far = 0., over = 0., nn[3] = {0., 0., 1.}, w[5], c[3];
    for (int k = 0; k < 3; k++) { d[k] = a[3 + k] - a[k]; q[k] = p[k] - a[k]; if (!flat) nn[k] = n[k]; len += d[k] * d[k]; on += q[k] * d[k]; }
    *t = dmost(dleast(on / len, 1.), 0.);
    for (int k = 0; k < 5; k++) w[k] = (double)of[k] + *t * ((double)of[k + 5] - (double)of[k]);
    for (int k = 0; k < 3; k++) { c[k] = q[k] - *t * d[k]; over += c[k] * nn[k]; }
    double side = 0.;
    for (int k = 0; k < 3; k++) { c[k] -= over * nn[k]; far += c[k] * c[k]; }
    for (int k = 0; k < 3; k++) side += c[k] * (d[(k + 1) % 3] * nn[(k + 2) % 3] - d[(k + 2) % 3] * nn[(k + 1) % 3]);
    far = sqrt(far);
    *past = far - w[0];
    *in = dmost(dleast(dleast((over + w[3]) / (w[3] * .25), (w[4] * 1.25 - over) / (w[4] * .25)), 1.), 0.);
    *h = w[1]; *lift = w[2];
    return side < 0. ? -far / w[0] : far / w[0];
}
/// Straight strokes against the plain formula; bent and closed ones against themselves among other places.
/// A line that comes back beneath itself, and the places on its upper half: the lower one reaches none of them, and whether it is looked at hangs on what else is asked.
static void back_beneath(void) {
    Places a;
    Mem m;
    mem_open(&m);
    a.p = (Doubles){0}; a.f = (Floats){0}; a.wide = 3; a.n = 3000;
    mem_open(&a.m);
    SIZED(&a.m, a.p, a.n * 3);
    for (size_t i = 0; i < a.n; i++) { AT(a.p, i * 3) = about(1.); AT(a.p, i * 3 + 1) = about(.05); AT(a.p, i * 3 + 2) = .0; }
    const double v[4 * 3] = {-1., 0., 0., 1., 0., 0., 1., .01, -.3, -1., .01, -.3}, up[4 * 3] = {0., 0., 1., 0., 0., 1., 0., 0., 1., 0., 0., 1.};
    const float of[4 * 5] = {.1f, .05f, 0.f, .1f, .1f, .1f, .05f, 0.f, .1f, .1f, .1f, .05f, 0.f, .1f, .1f, .1f, .05f, 0.f, .1f, .1f}, foot = 0.f, cut = 1.f;
    const uint32_t first[2] = {0, 4}, from = 0, one = 1, flow = 0;
    const uint8_t way = SUMS_ON;
    const SumsRelief all = {v, up, of, first, 1, &way, &flow, &foot, &cut, &from, &one, &one};
    Floats d = {0};
    Room room = {0};
    SIZED(&m, d, a.n);
    void *held = room_of(&a, &room, 4, 1);
    const SumsAt at = at_of(&a, true, 1);
    if (sums_relief(&at, &all, NULL, held, d.p, NULL, NULL, NULL) != -1) SAY("relief: a place is refused\n");
    for (size_t i = 0; i < a.n; i++) near_to("relief over itself", (double)AT(d, i), .05, 1e-6, &AT(a.p, i * 3), 3);
    mem_close(&a.m);
    mem_close(&m);
}
static void relief(int rounds) {
    for (int round = 0; round < rounds; round++) {
        Places a;
        Mem m;
        mem_open(&m);
        const uint32_t lines = 1 + (uint32_t)(chance() * (round % 8 > 1 ? 8. : 80.)), threads = 1 + (uint32_t)round % 6, wide = round % 3 ? 3 : 2;
        const double size = pow(10., about(3.));
        const bool straight = round % 2;
        Doubles v = {0}, up = {0};
        Floats of = {0}, foot = {0}, cut = {0}, d = {0}, d2 = {0}, along = {0}, side = {0};
        Firsts first = {0}, from = {0}, rows = {0}, columns = {0}, below = {0}, flow = {0};
        Numbers which = {0};
        Room way = {0}, room = {0};
        uint32_t flows = 1;
        PUSH(&m, first, 0);
        for (uint32_t i = 0; i < lines; i++) {
            const uint32_t many = straight ? 2 : 2 + (uint32_t)(chance() * 6.), C = 1 + (uint32_t)(chance() * 5.), R = 1 + (uint32_t)(chance() * 3.);
            const double x = about(.8), y = about(.8), turn = chance() * 6.28, e = wide == 3 ? about(1.) : 0., f = chance() * 6.28;
            const bool closes = !straight && many > 3 && chance() < .4;
            double way_[3] = {cos(turn) * cos(e), sin(turn) * cos(e), sin(e)}, n[3] = {cos(f), sin(f), .3};
            const double by = way_[0] * n[0] + way_[1] * n[1] + way_[2] * n[2];
            double l = 0.;
            for (int k = 0; k < 3; k++) { n[k] -= way_[k] * by; l += n[k] * n[k]; }
            const uint8_t kind = (uint8_t)(chance() * 4.);
            for (uint32_t j = 0; j < many; j++) {
                const double z = (j + .1) * .15;
                const size_t begin = AT(first, i) * 3u;
                for (int k = 0; k < 3; k++) {
                    const double at = k == 2 && wide == 2 ? 0. : ((k ? k == 1 ? y : 0. : x) + way_[k] * z + (straight ? 0. : about(.05))) * size;
                    PUSH(&m, v, closes && j + 1 == many ? AT(v, begin + (size_t)k) : at);
                    PUSH(&m, up, wide == 2 ? k == 2 : n[k] / sqrt(l));
                }
                PUSH(&m, of, (float)((.01 + chance() * .1) * size));
                PUSH(&m, of, (float)((kind == SUMS_CUT ? -1. : 1.) * chance() * .05 * size));
                PUSH(&m, of, (float)(chance() * .03 * size));
                PUSH(&m, of, (float)((.02 + chance() * .1) * size));
                PUSH(&m, of, (float)((.02 + chance() * .1) * size));
            }
            PUSH(&m, first, (uint32_t)(v.n / 3));
            PUSH(&m, way, kind);
            flows += chance() < .4;
            PUSH(&m, flow, kind == SUMS_FLOW ? flows : 0);
            PUSH(&m, foot, chance() < .5 ? (float)(chance() * .03 * size) : 0.f);
            PUSH(&m, from, (uint32_t)cut.n); PUSH(&m, rows, R); PUSH(&m, columns, C);
            for (uint32_t k = 0; k < R * C; k++) PUSH(&m, cut, (float)(kind == SUMS_FLOW ? about(1.) : chance()));
        }
        // Of flat places the points on the strokes are pairs.
        Doubles on = {0};
        for (size_t i = 0; i < v.n / 3; i++) for (uint32_t k = 0; k < wide; k++) PUSH(&m, on, AT(v, i * 3 + k));
        strewn(&a, wide, 1 + (size_t)(chance() * 3000.) + (round % 7 ? 0 : 40000), size, &on);
        SIZED(&m, d, a.n); SIZED(&m, d2, a.n); SIZED(&m, along, a.n); SIZED(&m, side, a.n); SIZED(&m, which, a.n); SIZED(&m, below, a.n);
        FILL(below, lines / 2);
        void *held = room_of(&a, &room, v.n / 3, threads);
        const SumsAt at = at_of(&a, true, threads);
        SumsRelief all = {v.p, wide == 2 ? NULL : up.p, of.p, first.p, lines, way.p, flow.p, foot.p, cut.p, from.p, rows.p, columns.p};
        if (sums_relief(&at, &all, NULL, held, d.p, which.p, along.p, side.p) != -1) SAY("relief: a place is refused\n");
        marked(&d);
        AGAIN(a, d, sums_relief(&again, &all, NULL, held, to, NULL, NULL, NULL));
        for (size_t i = 0; straight && i < a.n; i += a.n > 5000 ? 5 : 1) {
            double p[3] = {0., 0., 0.}, high = 0., low = 0., up_ = 0., down_ = 0.;
            for (uint32_t k = 0; k < wide; k++) p[k] = AT(a.p, i * wide + k);
            int32_t last = -1;
            bool edge = false;
            for (uint32_t j = 0; j < lines; j++) {
                double past, in, h, lift, t;
                if (j && AT(flow, j) != AT(flow, j - 1)) { high += pow(up_, .25) - pow(down_, .25); up_ = down_ = 0.; }
                const double u = plain_stroke(v.p + (size_t)j * 6, up.p + (size_t)j * 6, of.p + (size_t)j * 10, p, wide == 2, &past, &in, &h, &lift, &t), foot_ = (double)AT(foot, j);
                // Past its end a stroke's left and right change places at once; and where its middle is nobody is by so little.
                const double x = (dleast(dmost(u, -1.), 1.) + 1.) / 2. * (AT(columns, j) - 1), y = t * (AT(rows, j) - 1);
                if (!(in > 0.)) continue;
                if (fabs(u) >= 1.) { if (past < foot_) low = dmost(low, in * (foot_ - past)); continue; }
                edge = edge || ((t <= 1e-4 || t >= 1. - 1e-4) && AT(columns, j) > 1);
                double own = 0.;
                for (uint32_t r = 0; r < AT(rows, j); r++) for (uint32_t c = 0; c < AT(columns, j); c++) own += dmost(1. - fabs(x - c), 0.) * dmost(1. - fabs(y - r), 0.) * (double)AT(cut, AT(from, j) + r * AT(columns, j) + c);
                own *= h;
                const double whole = in * dleast((1. - fabs(u)) * 8., 1.);
                if (AT(way, j) == SUMS_CUT) low = dmost(low, -own * in);
                else if (AT(way, j) == SUMS_ON) high += own * in;
                else if (AT(way, j) == SUMS_FLOW) *(own > 0. ? &up_ : &down_) += pow(own * in, 4.);
                else { high += (lift + own - high) * whole; low = dmost(low, foot_ * in) * (1. - whole); }
                last = (int32_t)j;
            }
            if (edge) continue;
            high += pow(up_, .25) - pow(down_, .25);
            near_to("relief", (double)AT(d, i), high - low, 2e-5 * size, p, 3);
            if (last != AT(which, i) && fabs(fabs((double)AT(side, i)) - 1.) > 1e-3 && AT(which, i) > last) SAY("relief: the last stroke is %d and not %d\n", AT(which, i), last);
        }
        // Only what was drawn before a line: as if there were no others.
        sums_relief(&at, &all, below.p, held, d.p, NULL, NULL, NULL);
        all.lines = lines / 2;
        if (all.lines) sums_relief(&at, &all, NULL, held, d2.p, NULL, NULL, NULL);
        for (size_t i = 0; i < a.n; i++) if (AT(d, i) != (all.lines ? AT(d2, i) : 0.f)) { SAY("relief: what is drawn later is looked at\n"); break; }
        mem_close(&m);
        mem_close(&a.m);
    }
}
static void melt(void) {
    Mem m;
    mem_open(&m);
    Floats a = {0}, b = {0}, r = {0}, o = {0};
    for (int round = 0; round < 40; round++) {
        const size_t n = 1 + (size_t)(chance() * 50000.);
        const uint32_t each[3] = {round % 2, round / 2 % 2, round / 4 % 2};
        SIZED(&m, a, each[0] ? n : 1);
        SIZED(&m, b, each[1] ? n : 1);
        SIZED(&m, r, each[2] ? n : 1);
        SIZED(&m, o, n);
        for (size_t i = 0; i < a.n; i++) AT(a, i) = chance() < .01 ? INFINITY : (float)about(1.);
        for (size_t i = 0; i < b.n; i++) AT(b, i) = chance() < .01 ? INFINITY : (float)about(1.);
        for (size_t i = 0; i < r.n; i++) AT(r, i) = chance() < .1 ? 0.f : (float)chance();
        if (sums_melt(a.p, b.p, r.p, each, n, 1 + (uint32_t)round % 4, o.p) != -1) SAY("melt: a place is refused\n");
        for (size_t i = 0; i < n; i++) {
            const double x = (double)AT(a, each[0] ? i : 0), y = (double)AT(b, each[1] ? i : 0), z = (double)AT(r, each[2] ? i : 0), should = isinf(x) && isinf(y) ? x : plain_melt(x, y, z);
            if (!(fabs((double)AT(o, i) - should) < 1e-6 || (double)AT(o, i) == should)) SAY("melt of %g and %g over %g is %g and not %g\n", x, y, z, (double)AT(o, i), should);
        }
    }
    const float nan[3] = {0.f, NAN, 1.f}, minus = -1.f;
    float to[3];
    if (sums_melt(nan, nan + 2, nan + 2, (const uint32_t[]){1, 0, 0}, 3, 1, to) != 1) SAY("melt: NaN is taken\n");
    if (sums_melt(nan + 2, nan + 2, &minus, (const uint32_t[]){0, 0, 0}, 3, 1, to) != 0) SAY("melt: less than nothing is taken\n");
    mem_close(&m);
}
/// Nothing asked, one place, the farthest there may be, and what is none: told by its first number, in whichever lot.
static void odd(void) {
    static const double FAR[] = {1e9, -1e9, 0., 1e-30, 999999937., -3., 5e-324, 1e8, 7e-12, 16777217.};
    const double one[3] = {1., 1., 1.}, tiny[3] = {1e-9, 1e-9, 1e-9}, line[] = {-1e9, -1e9, -1e9, 1e9, 1e9, 1e9, 1e9, 1e9, 1e9, 1e-20, 0., 0., 0., 1e-22, 0.}, wide[] = {1e9, 0., 1e-9, 1e9, 1.};
    const float melts[2] = {1e9f, 0.f};
    const double ovals_[15] = {1e9, 1e-9, 1e9, 1e-9, 1e9, 1., 1e9, 1., 1e-9, 1., 1., 1e-9, 1e-9, 1e9, 1e9}, ups[15] = {.8, -.6, 0., .6, 0., -.8, 0., 1., 0., 0., 0., 1., 0., 1., 0.};
    const float of[] = {1e9f, 1e9f, 0.f, 1e9f, 1e9f, 1e-9f, 1e9f, 1e9f, 1e-9f, 1e9f, 0.f, 0.f, 0.f, 1e-9f, 1e-9f, 1e9f, -1e9f, 1e9f, 1e9f, 1e9f, 1e-9f, -1.f, 0.f, 1.f, 1.f}, feet[] = {1e9f, 0.f}, cuts[] = {1.f, 0.f, 1.f};
    const SumsRelief drawn = {.points = line, .up = ups, .of = of, .first = (const uint32_t[]){0, 3, 5}, .lines = 2, .way = (const uint8_t[]){SUMS_LAID, SUMS_CUT}, .flow = (const uint32_t[]){0, 0}, .foot = feet, .section = cuts, .from = (const uint32_t[]){0, 1}, .rows = (const uint32_t[]){1, 1}, .columns = (const uint32_t[]){1, 2}};
    SumsRelief crossing = drawn;
    crossing.way = (const uint8_t[]){SUMS_FLOW, SUMS_FLOW};
    crossing.flow = (const uint32_t[]){1, 1};
    crossing.section = (const float[]){-1.f, 1.f, -1.f};
    Mem m;
    mem_open(&m);
    Doubles p = {0};
    Floats o = {0}, u = {0}, w = {0};
    Numbers k = {0};
    Room room = {0};
    enum { N = 70000 };
    SIZED(&m, p, N * 3);
    SIZED(&m, o, N);
    SIZED(&m, u, N);
    SIZED(&m, w, N);
    SIZED(&m, k, N);
    SIZED(&m, room, sums_room(5, 4) + 64);
    void *held = room.p + (64 - (uintptr_t)room.p % 64) % 64;
    for (size_t i = 0; i < p.n; i++) AT(p, i) = SPOT(FAR, chance() * 10.);
    for (int spoilt = 0; spoilt < 3; spoilt++) for (size_t n = 0; n < N + 1; n = n ? n * 41 % (N - 1) + (n > 30000 ? N : 1) : 1) {
        const size_t many = n > N ? N : n;
        int64_t should = -1;
        if (spoilt && many > 1) { should = (int64_t)(many / 2); AT(p, (many - 1) * 3) = NAN; AT(p, should * 3 + 1) = spoilt == 1 ? 1.0001e9 : INFINITY; }
        const SumsAt at = {.p = p.p, .n = many, .wide = 3, .fine = 1, .threads = 4};
        for (int job = 0; job < 11; job++) {
            FILL(o, 0.f);
            FILL(u, 0.f);
            FILL(w, 0.f);
            const uint32_t first[] = {0, 3, 5};
            const int64_t is = job == 0 ? sums_noise(&at, one, 32, 1., 1, 0, o.p) : job == 1 ? sums_noise(&at, tiny, 32, 4., 1, 1, o.p) : job == 2 ? sums_cells(&at, one, 1, 1., o.p, u.p, w.p) : job == 3 ? sums_cells(&at, tiny, 1, 0., o.p, u.p, w.p)
                : job == 4 ? sums_strokes(&at, line, wide, NULL, first, 2, melts, held, o.p, k.p, u.p, w.p) : job == 5 ? sums_balls(&at, line, (const double[]){1e9, 1e-9, 1., 1e-9, 1e-9, 1e-9}, NULL, 2, melts, held, o.p, k.p)
                : job == 8 ? sums_strokes(&at, line, ovals_, ups, first, 2, melts, held, o.p, k.p, u.p, w.p)
                : job >= 9 ? sums_relief(&at, job == 9 ? &drawn : &crossing, NULL, held, o.p, k.p, u.p, w.p)
                : job == 6 ? sums_strokes(&at, line, (const double[]){0., 0., 0., 0., 0.}, NULL, first, 2, (const float[]){0.f, 0.f}, held, o.p, NULL, NULL, NULL)
                : sums_outline(&(SumsAt){.p = p.p, .n = many * 3 / 2, .wide = 2, .fine = 1, .threads = 3}, line, (const uint32_t[]){0, 3, 7}, 2, held, u.p);
            if (job != 7 && is != should) SAY("sum %d of %zu places answers %lld and not %lld\n", job, many, (long long)is, (long long)should);
            if (should < 0) for (size_t i = 0; i < many; i++) if (!isfinite(AT(o, i)) || !isfinite(AT(u, i)) || !isfinite(AT(w, i))) { SAY("sum %d: no number at %g %g %g\n", job, AT(p, i * 3), AT(p, i * 3 + 1), AT(p, i * 3 + 2)); break; }
        }
        if (should >= 0) { AT(p, (many - 1) * 3) = 0.; AT(p, should * 3 + 1) = 0.; }
    }
    mem_close(&m);
}
static void through(int rounds) {
    for (int round = 0; round < rounds; round++) {
        const size_t many = (size_t)(chance() * 90.), n = 1 + (size_t)(chance() * 3000.);
        Mem m;
        mem_open(&m);
        Doubles v = {0}, share = {0};
        Floats o = {0}, o2 = {0};
        SIZED(&m, v, many * 3 + 3);
        SIZED(&m, share, many + 1);
        SIZED(&m, o, n);
        SIZED(&m, o2, n);
        for (size_t i = 0; i < v.n; i++) AT(v, i) = about(1.);
        for (size_t i = 0; i < share.n; i++) AT(share, i) = about(3.);
        const double even[4] = {about(1.), about(1.), about(1.), about(1.)};
        Places a;
        strewn(&a, 3, n, 1., &v);
        const SumsAt at = {.p = a.p.p, .n = n, .wide = 3, .fine = 1, .threads = 1 + (uint32_t)round % 5};
        if (sums_through(&at, v.p, share.p, many, even, o.p) != -1) SAY("through: a place is refused\n");
        for (size_t i = 0; i < n; i++) {
            const double *p = &AT(a.p, i * 3);
            double sum = even[0] + even[1] * p[0] + even[2] * p[1] + even[3] * p[2], most = fabs(sum) + 1.;
            for (size_t k = 0; k < many; k++) { const double r = sqrt(pow(p[0] - AT(v, k * 3), 2.) + pow(p[1] - AT(v, k * 3 + 1), 2.) + pow(p[2] - AT(v, k * 3 + 2), 2.)), x = AT(share, k) * pow(r, 3.); sum += x; most += fabs(x); }
            if (!(fabs((double)AT(o, i) - sum) <= most * 1e-6)) SAY("through: %g and not %g\n", (double)AT(o, i), sum);
            // Alone it is answered as among all the others.
            if (i % 97 == 0) { const SumsAt one = {.p = p, .n = 1, .wide = 3, .fine = 1, .threads = 1}; float x; sums_through(&one, v.p, share.p, many, even, &x); if (memcmp(&x, &AT(o, i), 4)) SAY("through: place %zu alone is answered otherwise\n", i); }
        }
        const SumsAt again = {.p = a.f.p, .n = n, .wide = 3, .fine = 0, .threads = 3};
        sums_through(&again, v.p, share.p, many, even, o2.p);
        for (size_t i = 0; i < n; i++) if (!(fabsf(AT(o, i) - AT(o2, i)) <= 1e-3f * (1.f + fabsf(AT(o, i))))) SAY("through: %g by doubles, %g by floats\n", (double)AT(o, i), (double)AT(o2, i));
        marked(&o);
        AT(a.p, (n - 1) * 3 + 2) = NAN;
        if (sums_through(&at, v.p, share.p, many, even, o.p) != (int64_t)n - 1) SAY("through: NaN is taken\n");
        mem_close(&a.m);
        mem_close(&m);
    }
}
/// The nearest of points strewn, in rows, on one plane, many of them in one place: as all of them looked at say it.
static void nearest(int rounds) {
    for (int round = 0; round < rounds; round++) {
        const size_t many = round < 20 ? 1 + (size_t)round : 1 + (size_t)(chance() * (round % 5 ? 900. : 30000.)), n = 1 + (size_t)(chance() * 2500.);
        const double size = pow(10., about(4.));
        Mem m;
        mem_open(&m);
        Doubles v = {0}, tree = {0};
        Numbers which = {0};
        Floats far = {0};
        SIZED(&m, v, many * 3);
        SIZED(&m, tree, (sums_tree_room(many) + 7) / 8);
        SIZED(&m, which, n);
        SIZED(&m, far, n);
        for (size_t i = 0; i < v.n; i++) AT(v, i) = round % 4 == 1 ? floor(about(4.)) * size : round % 4 == 2 && i % 3 == 1 ? size : round % 4 == 3 && i >= 3 && chance() < .6 ? AT(v, i - 3) : about(1.) * size;
        sums_tree(v.p, many, tree.p);
        Places a;
        strewn(&a, 3, n, size, &v);
        const SumsAt at = {.p = a.p.p, .n = n, .wide = 3, .fine = 1, .threads = 1 + (uint32_t)round % 5};
        if (sums_nearest(&at, tree.p, many, which.p, far.p) != -1) SAY("nearest: a place is refused\n");
        for (size_t i = 0; i < n; i += many > 2000 ? 23 : 1) {
            double best = INFINITY;
            size_t no = 0;
            for (size_t k = 0; k < many; k++) { double d = 0.; for (size_t c = 0; c < 3; c++) { const double x = AT(a.p, i * 3 + c) - AT(v, k * 3 + c); d += x * x; } if (d < best) { best = d; no = k; } }
            if (AT(which, i) != (int32_t)no || AT(far, i) != (float)sqrt(best)) SAY("nearest of %zu: %d at %g and not %zu at %g\n", many, AT(which, i), (double)AT(far, i), no, sqrt(best));
        }
        marked(&far);
        AT(a.p, (n - 1) * 3 + 1) = NAN;
        if (sums_nearest(&at, tree.p, many, which.p, NULL) != (int64_t)n - 1) SAY("nearest: NaN is taken\n");
        mem_close(&a.m);
        mem_close(&m);
    }
}
/// Cracks on both skins of a thin wall: as all of them looked at say it, how far, which, on which side of it; far from them all the nearest site; and no place sees those of the other skin.
static void cracks(int rounds) {
    for (int round = 0; round < rounds; round++) {
        const size_t many = round < 6 ? (size_t)round : 1 + (size_t)(chance() * 1500.), sites = 1 + (size_t)(chance() * 800.), n = 1 + (size_t)(chance() * 4000.);
        const double size = pow(10., about(2.)), deep = size * (.02 + .2 * chance());
        Mem m;
        mem_open(&m);
        Floats bit = {0}, much = {0}, half = {0}, site = {0}, normal = {0}, far = {0}, loose = {0};
        Numbers which = {0}, seen = {0}, by = {0}, room = {0};
        for (size_t i = 0; i < many; i++) {
            const double x = about(size), y = about(size), a = about(3.1415926), l = round % 7 == 3 ? 0. : .4 * deep * chance(), up = i % 2 ? 1. : -1., z = up * .01 * size;
            const double q[9] = {x, y, z, x + l * cos(a), y + l * sin(a), z, 0., 0., up};
            for (int k = 0; k < 9; k++) PUSH(&m, bit, (float)q[k]);
            PUSH(&m, much, (float)chance()); PUSH(&m, half, (float)(.15 * deep * chance()));
        }
        for (size_t i = 0; i < sites * 3; i++) PUSH(&m, site, i % 3 == 2 ? 0.f : (float)about(size));
        Doubles on = {0};
        Places a;
        for (size_t i = 0; i < 3 || i < many * 3; i++) PUSH(&m, on, many ? (double)AT(bit, i / 3 * 9 + i % 3) : 0.);
        strewn(&a, 3, n, size, &on);
        for (size_t i = 0; i < n; i++) { AT(a.p, i * 3 + 2) = (i % 3 ? 1. : -1.) * .01 * size; PUSH(&m, normal, 0.f); PUSH(&m, normal, 0.f); PUSH(&m, normal, i % 3 ? 1.f : -1.f); }
        SIZED(&m, far, n); SIZED(&m, loose, n); SIZED(&m, which, n); SIZED(&m, seen, n); SIZED(&m, by, n); SIZED(&m, room, sums_cracks_room(many, sites) / 4 + 1);
        const SumsAt at = {.p = a.p.p, .n = n, .wide = 3, .fine = 1, .threads = 1 + (uint32_t)round % 5};
        const SumsCracks of = {bit.p, much.p, many, site.p, sites, deep, size * 3., round % 2 ? half.p : NULL};
        if (sums_cracks(&at, normal.p, &of, room.p, far.p, which.p, by.p, loose.p, seen.p) != -1) SAY("cracks: a place is refused\n");
        for (size_t i = 0; i < n; i += 7) {
            const double *p = &AT(a.p, i * 3);
            double best = INFINITY, least_ = INFINITY, to = INFINITY, sum = 0., end = 1., near_ = INFINITY;
            int32_t no = -1, one = -1, edge_ = -1;
            for (size_t k = 0; k < many; k++) {
                const float *q = bit.p + k * 9;
                if ((q[8] > 0.f) != (i % 3 != 0)) continue;
                const double lx = (double)q[3] - (double)q[0], ly = (double)q[4] - (double)q[1], ax = p[0] - (double)q[0], ay = p[1] - (double)q[1], az = p[2] - (double)q[2], ll = lx * lx + ly * ly;
                const double t = ll > 0. ? (ax * lx + ay * ly) / ll : 0., e = dmost(0., dleast(1., t)), o = hypot(hypot(ax - e * lx, ay - e * ly), az), d = o * (e == t ? 1. : sqrt(1.002));
                if (o < deep) sum += pow(1. - o * o / deep / deep, 3.) * sqrt(ll) * (double)AT(much, k);
                const double edge = of.half ? d - (double)AT(half, k) : d;
                if (edge < least_) { least_ = edge; to = d; edge_ = (int32_t)k; }
                if (d < best) { best = d; no = (int32_t)(k * 2) + ((lx * ay - ly * ax) * (double)q[8] < 0.); end = e; }
            }
            for (size_t k = 0; k < sites; k++) { const double d = hypot(hypot(p[0] - (double)AT(site, k * 3), p[1] - (double)AT(site, k * 3 + 1)), p[2] - (double)AT(site, k * 3 + 2)); if (d < near_) { near_ = d; one = (int32_t)k; } }
            if (AT(which, i) < 0 ? best < deep * 6. || AT(by, i) != one : AT(which, i) != no || fabs((double)AT(far, i) - to) > 1e-4 * size || AT(seen, i) != edge_) SAY("cracks: %d (%d) at %g and not %d (%d) at %g, %g along it\n", AT(which, i), AT(by, i), (double)AT(far, i), no, one, best, end);
            if (fabs((double)AT(loose, i) - sum * 35. / 32. / deep) > 1e-3) SAY("cracks: loose %g and not %g\n", (double)AT(loose, i), sum * 35. / 32. / deep);
        }
        marked(&far); marked(&loose);
        AT(a.p, (n - 1) * 3 + 1) = NAN;
        if (sums_cracks(&at, normal.p, &of, room.p, far.p, which.p, by.p, loose.p, seen.p) != (int64_t)n - 1) SAY("cracks: NaN is taken\n");
        mem_close(&a.m);
        mem_close(&m);
    }
}
/// Two balls side by side and a skin over them, on grids of any shape: what stands out is as it was, between them it goes over as the ball of `wide` that lies on both, and a grid says at places what was put in.
static void skin(int rounds) {
    for (int round = 0; round < rounds; round++) {
        Mem m;
        mem_open(&m);
        const double cell = pow(10., about(2.)), r = 6. + chance() * 9., apart = r * (1.02 + chance() * .3), wide = round % 4 ? 2. + chance() * 10. : 0., slant = about(1.);
        SumsGrid g = {.many = {(uint32_t)(2. * (apart + r + wide) + 8.), (uint32_t)(2. * (r + wide) + 9. + chance() * 20.), (uint32_t)(2. * r + 2. * wide + 7.)}, .threads = 1, .cell = cell};
        const size_t n = (size_t)g.many[0] * g.many[1] * g.many[2];
        const double mid[3] = {g.many[0] * .5, g.many[1] * .5, g.many[2] * .5};
        Floats in = {0}, ball = {0}, o = {0}, o2 = {0}, tmp = {0}, room = {0};
        SIZED(&m, in, n);
        SIZED(&m, ball, n);
        SIZED(&m, o, n);
        SIZED(&m, o2, n);
        SIZED(&m, tmp, n);
#define SPOT3(i) ((double)((i) % g.many[0]) - mid[0]), ((double)((i) / g.many[0] % g.many[1]) - mid[1]), ((double)((i) / g.many[0] / g.many[1]) - mid[2])
        for (size_t i = 0; i < n; i++) {
            const double p[3] = {SPOT3(i)}, s = sqrt(p[1] * p[1] + p[2] * p[2]);
            AT(in, i) = (float)((dleast(hypot(p[0] - apart, s), hypot(p[0] + apart, s)) - r) * cell);
            AT(ball, i) = (float)(wide * cell);
        }
        SIZED(&m, room, sums_skin_room(&(SumsGrid){.many = {g.many[0], g.many[1], g.many[2]}, .threads = 4, .cell = cell}, wide * cell) / 4 + 1);
        if (sums_skin(&g, in.p, ball.p, 1, wide * cell, room.p, o.p) != -1) SAY("skin: refused\n");
        g.threads = 4;
        const float one = (float)(wide * cell);
        if (sums_skin(&g, in.p, &one, 0, wide * cell, room.p, o2.p) != -1 || memcmp(o.p, o2.p, n * 4)) SAY("skin: otherwise on four threads, or by one ball for all\n");
        marked(&o);
        // The ball that lies on both has its middle so high over the line between theirs; behind its touch nothing changes.
        const double up = sqrt(dmost((r + wide) * (r + wide) - apart * apart, 0.)), touch = apart * wide / (r + wide);
        for (size_t i = 0; i < n; i++) {
            const double p[3] = {SPOT3(i)}, s = sqrt(p[1] * p[1] + p[2] * p[2]), a = (double)AT(in, i) / cell, b = (double)AT(o, i) / cell;
            if (b > a + .3 + .01 * a && a > 0.) { SAY("skin: %g where %g was\n", b, a); break; }
            if (fabs(a) < 1.5 && fabs(p[0]) > touch + 1.5 && !(fabs(a - b) < .15 + .1 * fabs(a))) { SAY("skin: what stands out went from %g to %g cells at %g %g %g\n", a, b, p[0], p[1], p[2]); break; }
            const double should = up > wide ? wide - hypot(p[0], s - up) : -9.;
            if (wide > 4. && up > wide + 4. && fabs(p[0]) < touch * .6 && s < up && fabs(should) < 1. && !(fabs(b - should) < .6)) { SAY("skin: between them %g and should be %g at %g %g %g, r %g apart %g ball %g\n", b, should, p[0], p[1], p[2], r, apart, wide); break; }
        }
        // What is even stays so, and what a place among others is told it is told alone.
        for (size_t i = 0; i < n; i++) { const double p[3] = {SPOT3(i)}; AT(in, i) = (float)((p[0] * slant + p[1] * .5 - p[2] + 3.) * cell); }
        Doubles at = {0};
        Floats says = {0};
        enum { MANY = 500 };
        SIZED(&m, at, MANY * 3);
        SIZED(&m, says, MANY);
        const double from[3] = {about(3.) * cell, about(3.) * cell, about(3.) * cell};
        for (size_t i = 0; i < at.n; i++) AT(at, i) = from[i % 3] + (chance() * 1.2 - .1) * g.many[i % 3] * cell;
        for (size_t i = 0; i < MANY; i++) AT(says, i) = NAN;
        const SumsAt ask = {.p = at.p, .n = MANY, .wide = 3, .fine = 1, .threads = 3};
        if (sums_within(&ask, &g, from, in.p, says.p) != -1) SAY("within: refused\n");
        for (size_t i = 0; i < MANY; i++) {
            double q[3];
            bool inside = true;
            for (int k = 0; k < 3; k++) { q[k] = (AT(at, i * 3 + k) - from[k]) / cell; inside &= q[k] > .51 && q[k] < g.many[k] - 1.51; }
            const double should = ((q[0] - mid[0]) * slant + (q[1] - mid[1]) * .5 - (q[2] - mid[2]) + 3.) * cell;
            if (inside ? !(fabs((double)AT(says, i) - should) < 1e-4 * cell * 100.) : !isnan(AT(says, i)) && !(fabs((double)AT(says, i) - should) < 1e-2 * cell)) { SAY("within: %g and should be %g\n", (double)AT(says, i), should); break; }
        }
        const double soft = .4 + chance() * 3.;
        g.threads = 1;
        if (sums_evened(&g, in.p, soft, (float)(1e3 * cell), tmp.p, o.p) != -1) SAY("evened: refused\n");
        g.threads = 4;
        sums_evened(&g, in.p, soft, (float)(1e3 * cell), tmp.p, o2.p);
        if (memcmp(o.p, o2.p, n * 4)) SAY("evened: otherwise on four threads\n");
        const uint32_t edge = (uint32_t)ceil(3. * soft);
        for (uint32_t k = edge; k + edge < g.many[2]; k++) for (uint32_t j = edge; j + edge < g.many[1]; j++) for (uint32_t i = edge; i + edge < g.many[0]; i++) {
            const size_t c = ((size_t)k * g.many[1] + j) * g.many[0] + i;
            if (!(fabs((double)(AT(o, c) - AT(in, c))) < 2e-4 * cell * 100.)) SAY("evened: %g where %g was\n", (double)AT(o, c), (double)AT(in, c));
        }
        marked(&o);
        // No number, and a ball that is none.
        const size_t off = (size_t)(chance() * (double)n);
        const float was = AT(in, off);
        AT(in, off) = round % 2 ? NAN : INFINITY;
        if (sums_evened(&g, in.p, soft, (float)cell, tmp.p, o.p) < 0 || sums_skin(&g, in.p, ball.p, 1, wide * cell, room.p, o.p) < 0) SAY("skin: NaN is taken\n");
        AT(in, off) = was;
        AT(ball, off) = round % 2 ? -1.f : (float)(25. * cell);
        if (sums_skin(&g, in.p, ball.p, 1, wide * cell, room.p, o.p) < 0) SAY("skin: a ball of %g cells is taken\n", (double)AT(ball, off) / cell);
        mem_close(&m);
    }
}
int main(int argc, char **argv) {
    const char *what = argc > 1 ? argv[1] : "";
    const int many = argc > 2 ? atoi(argv[2]) : 20;
    if (!strcmp(what, "noise")) noise();
    else if (!strcmp(what, "cells")) cells();
    else if (!strcmp(what, "strokes")) strokes(many);
    else if (!strcmp(what, "ovals")) ovals(many);
    else if (!strcmp(what, "outline")) outline(many);
    else if (!strcmp(what, "balls")) balls(many);
    else if (!strcmp(what, "relief")) { relief(many); back_beneath(); }
    else if (!strcmp(what, "melt")) melt();
    else if (!strcmp(what, "through")) through(many);
    else if (!strcmp(what, "skin")) skin(many);
    else if (!strcmp(what, "nearest")) nearest(many);
    else if (!strcmp(what, "cracks")) cracks(many);
    else if (!strcmp(what, "odd")) odd();
    else return 2;
    printf("%s: %zu bad, %016llx\n", what, bad, (unsigned long long)told);
    return bad != 0;
}
