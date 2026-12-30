// Whether marks were strewn: how many there are from place to place, how large and how strong.
#include "caught/in.h"

typedef struct { uint32_t chart, px, x, y; float strong, long_, wide, clear, noise, way; } Spot_;
LIST(Spot_, Spots_);
enum { LEAST_PX = 5, STRONG = 23 /* .09 */, MANY = 40 };
/// The light marks, each as one: pixels that touch, corner to corner too.
static Spots_ spots(Mem *m, const CaughtStuff *s, const Flags *marked) {
    Spots_ out = {0};
    Flags had = {0};
    Ids open = {0};
    SIZED(m, had, marked->n);
    FILL(had, 0);
    for (size_t i = 0; i < marked->n; i++) {
        if (had.p[i] || marked->p[i] < STRONG || marked->p[i] > 127) continue;
        double n = 0., sx = 0., sy = 0., xx = 0., xy = 0., yy = 0., strong = 0.;
        const int64_t x0 = (int64_t)(i % s->w), y0 = (int64_t)(i / s->w);
        open.n = 0;
        PUSH(m, open, (uint32_t)i);
        had.p[i] = 1;
        for (size_t k = 0; k < open.n; k++) {
            const int64_t x = (int64_t)(open.p[k] % s->w), y = (int64_t)(open.p[k] / s->w);
            const double u = (double)(x - x0), v = (double)(y - y0);
            n += 1.; sx += u; sy += v; xx += u * u; xy += u * v; yy += v * v; strong += (double)marked->p[open.p[k]];
            for (int b = 0; b < 9; b++) {
                const int64_t X = x + b % 3 - 1, Y = y + b / 3 - 1;
                if (X < 0 || Y < 0 || X >= (int64_t)s->w || Y >= (int64_t)s->h) continue;
                const size_t j = (size_t)Y * s->w + (size_t)X;
                if (had.p[j] || marked->p[j] < STRONG || marked->p[j] > 127) continue;
                had.p[j] = 1;
                PUSH(m, open, (uint32_t)j);
            }
        }
        if (n < (double)LEAST_PX) continue;
        sx /= n; sy /= n; xx = xx / n - sx * sx + 1. / 12.; yy = yy / n - sy * sy + 1. / 12.; xy = xy / n - sx * sy;
        const double half = (xx + yy) / 2., off = sqrt(most(half * half - (xx * yy - xy * xy), 0.));
        const uint32_t own = s->own.p[i];
        // How light it is, and how light and how uneven it is right round it.
        V3 sum = v3(0.f, 0.f, 0.f);
        int64_t lo[2] = {(int64_t)s->w, (int64_t)s->h}, hi[2] = {0, 0};
        for (size_t k = 0; k < open.n; k++) { const int64_t q[2] = {(int64_t)(open.p[k] % s->w), (int64_t)(open.p[k] / s->w)}; for (int d = 0; d < 2; d++) { lo[d] = q[d] < lo[d] ? q[d] : lo[d]; hi[d] = q[d] > hi[d] ? q[d] : hi[d]; } sum = add(sum, caught_linear(s, (size_t)q[0], (size_t)q[1])); }
        const float light = caught_eye(mul(sum, 1.f / (float)n)).c[0];
        double g = 0., gl = 0., gg = 0.;
        const int64_t step = 1 + (hi[0] - lo[0] + hi[1] - lo[1]) / 24;
        for (int64_t y = lo[1] - 4; y <= hi[1] + 4; y += step) for (int64_t x = lo[0] - 4; x <= hi[0] + 4; x += step) {
            const uint32_t t = caught_own(s, x, y);
            if (t == CAUGHT_NONE || x < 0 || y < 0 || x >= (int64_t)s->w || y >= (int64_t)s->h || marked->p[(size_t)y * s->w + (size_t)x]) continue;
            const double l = (double)caught_eye(caught_linear(s, (size_t)x, (size_t)y)).c[0];
            g += 1.; gl += l; gg += l * l;
        }
        if (g < 4.) continue;
        gl /= g;
        PUSH(m, out, ((Spot_){.clear = light - (float)gl, .noise = (float)sqrt(most(gg / g - gl * gl, 0.)), .way = .5f * atan2f(2.f * (float)xy, (float)(xx - yy)), .chart = own == CAUGHT_NONE || s->tiled ? 0 : AT(s->chart, own), .px = (uint32_t)n, .x = (uint32_t)((double)x0 + sx), .y = (uint32_t)((double)y0 + sy), .strong = (float)(strong / n / 254.), .long_ = (float)sqrt(12. * (half + off)), .wide = (float)sqrt(12. * most(half - off, 1. / 12.))}));
    }
    return out;
}
static int by_chart(const void *a, const void *b) { const Spot_ *x = a, *y = b; return x->chart != y->chart ? (x->chart > y->chart) - (x->chart < y->chart) : x->y != y->y ? (x->y > y->y) - (x->y < y->y) : (x->x > y->x) - (x->x < y->x); }
static int by_float(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return (x > y) - (x < y); }
CaughtStrewns caught_strewn(Mem *m, const CaughtStuff *s, const Flags *marked) {
    CaughtStrewns out = {0};
    Spots_ all = spots(m, s, marked);
    if (all.n > 1) qsort(all.p, all.n, sizeof *all.p, by_chart);
    Ids px = {0}, dark = {0};   // of each piece: its pixels, and those of dark marks as strong as the light ones that are counted
    SIZED(m, px, s->tiled ? 1 : s->chart.n);
    FILL(px, 0);
    SIZED(m, dark, px.n);
    FILL(dark, 0);
    size_t used = 0;
    for (size_t i = 0; i < s->own.n; i++) if (s->own.p[i] != CAUGHT_NONE) { const uint32_t c = s->tiled ? 0 : s->chart.p[s->own.p[i]]; px.p[c]++; dark.p[c] += marked->p[i] >= 128 + STRONG; used++; }
    for (size_t from = 0, to; from < all.n; from = to) {
        const uint32_t c = all.p[from].chart;
        for (to = from; to < all.n && all.p[to].chart == c; to++);
        const size_t n = to - from;
        if (n < MANY) continue;
        // Squares that hold four each if they are strewn evenly.
        const size_t side = (size_t)withinf(sqrtf(4.f * (float)px.p[c] / (float)n), 8.f, 512.f), across = (s->w + side - 1) / side, down = (s->h + side - 1) / side;
        Ids count = {0}, room = {0};
        SIZED(m, count, across * down); FILL(count, 0);
        SIZED(m, room, across * down); FILL(room, 0);
        uint32_t lo = UINT32_MAX, hi = 0;
        Floats l = {0};
        double ln = 0., ln2 = 0., st = 0., st2 = 0., on = 0., slim = 0., clear = 0., noise = 0., cx = 0., cy = 0.;
        for (size_t i = from; i < to; i++) {
            const Spot_ *q = &all.p[i];
            const double a = log((double)q->px);
            AT(count, q->y / side * across + q->x / side)++;
            ln += a; ln2 += a * a; st += (double)q->strong; st2 += (double)(q->strong * q->strong); on += (double)q->px; slim += (double)(q->long_ / q->wide);
            clear += (double)q->clear; noise += (double)q->noise; cx += cos(2. * (double)q->way); cy += sin(2. * (double)q->way);
            PUSH(m, l, q->long_);
            lo = lo < q->y ? lo : q->y; hi = hi > q->y ? hi : q->y;
        }
        for (size_t y = lo; y <= hi && y < s->h; y++) for (size_t x = 0; x < s->w; x++) { const uint32_t own = s->own.p[y * s->w + x]; if (own != CAUGHT_NONE && (s->tiled || s->chart.p[own] == c)) room.p[y / side * across + x / side]++; }
        double k = 0., sum = 0., two = 0.;
        size_t best = 0;
        for (size_t i = 0; i < room.n; i++) {
            if ((double)room.p[i] < .6 * (double)(side * side)) continue;
            const double x = (double)count.p[i] * (double)(side * side) / (double)room.p[i];
            k += 1.; sum += x; two += x * x;
            if (count.p[i] > count.p[best] || !room.p[best]) best = i;
        }
        qsort(l.p, l.n, sizeof *l.p, by_float);
        if (k < 6. || !(sum > 0.)) continue;
        const double N = (double)n, mean = sum / k;
        CaughtStrewn q = {.dark = (double)dark.p[c] / on, .clear = clear / N, .noise = noise / N, .ways = 1. - hypot(cx, cy) / N, .n = n, .cells = (size_t)k, .long_ = (double)(l.p[l.n / 2] * s->pixel), .slim = slim / N, .sizes = sqrt(most(ln2 / N - ln / N * (ln / N), 0.)), .strengths = sqrt(most(st2 / N - st / N * (st / N), 0.)) / (st / N),
            .even = (two / k - mean * mean) / mean, .share = on / (double)px.p[c], .area = (double)px.p[c] / (double)used, .chart = c};
        q.x = (uint32_t)(best % across * side + side / 2); q.y = (uint32_t)(best / across * side + side / 2);
        if (q.x >= s->w) q.x = (uint32_t)s->w - 1;
        if (q.y >= s->h) q.y = (uint32_t)s->h - 1;
        PUSH(m, out, q);
    }
    return out;
}
