// Pictures as blocks of four by four pixels, each one colour of five bits a channel in four shades of it (ETC1S): which few colours and which few patterns of shades
// a picture gets by with, and which of them each block has, so that it is told in few bits and looks as it did.
// First the best for each block by itself, then the like put together (k-means), then each block once more in the order it is told in: what a neighbour has, or
// what was had lately, costs a bit or two where a new one costs ten, and is taken where the eye loses less than that is worth.
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include "small/in.h"

const int slim_SHADES[8][4] = {{-8, -2, 2, 8}, {-17, -5, 5, 17}, {-29, -9, 9, 29}, {-42, -13, 13, 42}, {-60, -18, 18, 60}, {-80, -24, 24, 80}, {-106, -33, 33, 106}, {-183, -47, 47, 183}};
/// What a step in each channel counts, of 10.
static const int WEIGHS[3][3] = {[SLIM_COLOR] = {3, 5, 2}, [SLIM_NORMAL] = {4, 4, 2}, [SLIM_DATA] = {2, 5, 3}};
enum { SHAPE_WIDE = 16, NEAR = 12, LATE = 64 };

typedef struct { int16_t c[3][16]; } Px;
typedef struct { int32_t e[4][16]; } Offs;            // how far each pixel is from each of the four shades
HOT int full(int five) { return five << 3 | five >> 2; }
HOT void shades(SlimEnds e, int out[4][3]) { for (int s = 0; s < 4; s++) for (int k = 0; k < 3; k++) out[s][k] = slim_in(full(e.c[k]) + slim_SHADES[e.t][s], 0, 255); }
void slim_etc_shown(SlimEnds e, uint32_t shape, uint8_t out[16][3]) {
    int c[4][3];
    shades(e, c);
    for (int i = 0; i < 16; i++) for (int k = 0; k < 3; k++) out[i][k] = (uint8_t)c[shape >> 2 * i & 3][k];
}
HOT void offs(const Px *p, SlimEnds e, const int w[3], Offs *o) {
    int c[4][3];
    shades(e, c);
    for (int s = 0; s < 4; s++) {
        for (int i = 0; i < 16; i++) { const int32_t d = p->c[0][i] - c[s][0]; o->e[s][i] = d * d * w[0]; }
        for (int k = 1; k < 3; k++) for (int i = 0; i < 16; i++) { const int32_t d = p->c[k][i] - c[s][k]; o->e[s][i] += d * d * w[k]; }
    }
}
HOT int64_t least_off(const Offs *o, uint32_t *shape) {
    int32_t e[16], at[16];
    int64_t sum = 0;
    for (int i = 0; i < 16; i++) { e[i] = o->e[0][i]; at[i] = 0; }
    for (int s = 1; s < 4; s++) for (int i = 0; i < 16; i++) { const bool less = o->e[s][i] < e[i]; e[i] = less ? o->e[s][i] : e[i]; at[i] = less ? s : at[i]; }
    if (shape) { *shape = 0; for (int i = 0; i < 16; i++) *shape |= (uint32_t)at[i] << 2 * i; }
    for (int i = 0; i < 16; i++) sum += e[i];
    return sum;
}
HOT int64_t off_by(const Offs *o, uint32_t shape) { int64_t sum = 0; for (int i = 0; i < 16; i++) sum += o->e[shape >> 2 * i & 3][i]; return sum; }

/// Several blocks that share their ends: the best ones, from what they are now on.
typedef struct { const Px *const *of; size_t n; } Some;
static int64_t together(const Some *b, SlimEnds e, const int w[3], int64_t enough, float mean[3]) {
    int64_t sum = 0, all[3] = {0};
    int64_t shade = 0;
    for (size_t i = 0; i < b->n && sum < enough; i++) {
        Offs o;
        uint32_t s;
        offs(b->of[i], e, w, &o);
        sum += least_off(&o, &s);
        for (int k = 0; k < 16; k++) shade += slim_SHADES[e.t][s >> 2 * k & 3];
        for (int k = 0; k < 3; k++) for (int q = 0; q < 16; q++) all[k] += b->of[i]->c[k][q];
    }
    // The colour that would do best if each pixel kept its shade.
    for (int k = 0; k < 3; k++) mean[k] = (float)(all[k] - shade) / (float)(16 * b->n);
    return sum;
}
HOT uint8_t five_of(float x) { return (uint8_t)slim_in((int)(x * 31.f / 255.f + .5f), 0, 31); }
static SlimEnds ends_for(const Some *b, const int w[3], bool grey, int lo, int hi, const SlimEnds *had, int64_t *off) {
    SlimEnds best = had ? *had : (SlimEnds){0};
    float mean[3], none[3];
    *off = had ? together(b, *had, w, INT64_MAX, mean) : INT64_MAX;
    float all[3] = {0.f};
    for (size_t i = 0; i < b->n; i++) for (int k = 0; k < 3; k++) for (int q = 0; q < 16; q++) all[k] += b->of[i]->c[k][q];
    for (int k = 0; k < 3; k++) all[k] /= (float)(16 * b->n);
    for (int t = lo; t <= hi; t++) {
        SlimEnds e = {{five_of(all[0]), five_of(all[1]), five_of(all[2])}, (uint8_t)t};
        for (int again = 0; again < 3; again++) {
            const int64_t is = together(b, e, w, INT64_MAX, mean);
            if (is < *off) { *off = is; best = e; }
            const SlimEnds to = {{five_of(mean[0]), five_of(mean[1]), five_of(mean[2])}, (uint8_t)t};
            if (!memcmp(&to, &e, sizeof e)) break;
            e = to;
        }
    }
    // A step to each side of it.
    for (int k = 0; k < (grey ? 1 : 3); k++) for (int d = -1; d <= 1; d += 2) {
        SlimEnds e = best;
        const int x = e.c[k] + d;
        if (x < 0 || x > 31) continue;
        if (grey) e.c[0] = e.c[1] = e.c[2] = (uint8_t)x; else e.c[k] = (uint8_t)x;
        const int64_t is = together(b, e, w, *off, none);
        if (is < *off) { *off = is; best = e; }
    }
    return best;
}

// ---- the like put together: `wide` numbers a thing, `many` groups
typedef struct { const float *of; size_t n, wide; Floats mid; size_t many; Ids in; const float *much; unsigned threads; struct Shelves *by; } Groups;
/// The middles put on shelves of what lies near each other, so that few of many are asked: `at` those of a shelf beside each other, `name` which each was, `mid` the shelves' own.
typedef struct Shelves { Floats at, mid; Ids name, from; size_t many; } Shelves;
/// Groups cut in two where they spread most, until there are enough.
typedef struct { size_t from, to; double spread; int by; float at; } Cut;
static Cut cut_of(const Groups *g, const Ids *order, size_t from, size_t to) {
    Cut c = {from, to, 0., 0, 0.f};
    for (size_t d = 0; d < g->wide; d++) {
        double sum = 0., two = 0., all = 0.;
        for (size_t i = from; i < to; i++) { const size_t k = order->p[i]; const double x = (double)g->of[k * g->wide + d], w = g->much ? (double)g->much[k] : 1.; sum += x * w; two += x * x * w; all += w; }
        const double s = all > 0. ? two - sum * sum / all : 0.;
        if (s > c.spread) { c.spread = s; c.by = (int)d; c.at = (float)(sum / all); }
    }
    return c;
}
LIST(Cut, Cuts);
static void sink(Cuts *h, size_t i) {
    for (;;) {
        size_t l = 2 * i + 1, top = i;
        if (l < h->n && h->p[l].spread > h->p[top].spread) top = l;
        if (l + 1 < h->n && h->p[l + 1].spread > h->p[top].spread) top = l + 1;
        if (top == i) return;
        const Cut t = h->p[i]; h->p[i] = h->p[top]; h->p[top] = t;
        i = top;
    }
}
static void rise(Cuts *h, size_t i) { while (i && h->p[(i - 1) / 2].spread < h->p[i].spread) { const Cut t = h->p[i]; h->p[i] = h->p[(i - 1) / 2]; h->p[(i - 1) / 2] = t; i = (i - 1) / 2; } }
static void begun(Mem *m, Groups *g, size_t want) {
    Ids order = {0};
    Cuts heap = {0};
    SIZED(m, order, g->n);
    for (size_t i = 0; i < g->n; i++) order.p[i] = (uint32_t)i;
    PUSH(m, heap, cut_of(g, &order, 0, g->n));
    while (heap.n < want && heap.p[0].spread > 0.) {
        const Cut c = heap.p[0];
        size_t a = c.from, b = c.to;
        while (a < b) { const uint32_t k = order.p[a]; if (g->of[k * g->wide + (size_t)c.by] < c.at) a++; else { order.p[a] = order.p[--b]; order.p[b] = k; } }
        if (a == c.from || a == c.to) { heap.p[0].spread = 0.; sink(&heap, 0); continue; }
        heap.p[0] = cut_of(g, &order, c.from, a);
        sink(&heap, 0);
        PUSH(m, heap, cut_of(g, &order, a, c.to));
        rise(&heap, heap.n - 1);
    }
    g->many = heap.n;
    SIZED(m, g->mid, g->many * g->wide);
    SIZED(m, g->in, g->n);
    for (size_t h = 0; h < heap.n; h++) for (size_t i = heap.p[h].from; i < heap.p[h].to; i++) g->in.p[order.p[i]] = (uint32_t)h;
}
static void middles(Mem *m, Groups *g) {
    Reals sum = {0}, all = {0};
    SIZED(m, sum, g->many * g->wide);
    SIZED(m, all, g->many);
    FILL(sum, 0.);
    FILL(all, 0.);
    for (size_t i = 0; i < g->n; i++) {
        const size_t k = AT(g->in, i);
        const double w = g->much ? (double)g->much[i] : 1.;
        double *to = SPAN(sum, k * g->wide, g->wide);
        for (size_t d = 0; d < g->wide; d++) to[d] += (double)g->of[i * g->wide + d] * w;
        AT(all, k) += w;
    }
    // Lying by number and not by group, so that many groups are asked at once.
    for (size_t k = 0; k < g->many; k++) for (size_t d = 0; d < g->wide; d++) if (all.p[k] > 0.) AT(g->mid, d * g->many + k) = (float)(sum.p[k * g->wide + d] / all.p[k]); else AT(g->mid, d * g->many + k) = 1e9f;
}
HOT void slim_away_body(const float *x, const float *mid, size_t row, size_t many, size_t wide_, float *out) {
    for (size_t k = 0; k < many; k++) out[k] = 0.f;
    for (size_t d = 0; d < wide_; d++) {
        const float v = x[d], *c = mid + d * row;
        for (size_t k = 0; k < many; k++) { const float e = v - c[k]; out[k] += e * e; }
    }
}
TWICE(slim_away, (const float *x, const float *mid, size_t row, size_t many, size_t wide_, float *out), (x, mid, row, many, wide_, out))
/// Shelves for the middles there are now; with few of them, none.
static void shelved(Mem *m, Groups *g) {
    g->by = NULL;
    if (g->many < 400) return;
    size_t cap = 0;
    Shelves *b = mem_grow(m, NULL, &cap, 1, sizeof *b);
    *b = (Shelves){0};
    Mem own;
    mem_open(&own);
    Floats row = {0};
    SIZED(&own, row, g->many * g->wide);
    for (size_t k = 0; k < g->many; k++) for (size_t d = 0; d < g->wide; d++) row.p[k * g->wide + d] = g->mid.p[d * g->many + k];
    Groups top = {.of = row.p, .n = g->many, .wide = g->wide, .threads = 1};
    begun(&own, &top, (size_t)(1.4 * sqrt((double)g->many)));
    middles(&own, &top);
    b->many = top.many;
    SIZED(m, b->mid, top.mid.n);
    copy(b->mid.p, top.mid.p, top.mid.n * sizeof *top.mid.p);
    SIZED(m, b->from, top.many + 1);
    FILL(b->from, 0);
    for (size_t k = 0; k < g->many; k++) AT(b->from, top.in.p[k] + 1)++;
    for (size_t k = 0; k < top.many; k++) b->from.p[k + 1] += b->from.p[k];
    SIZED(m, b->name, g->many);
    SIZED(m, b->at, g->mid.n);
    Ids next = {0};
    SIZED(&own, next, top.many);
    copy(next.p, b->from.p, top.many * sizeof *next.p);
    for (size_t k = 0; k < g->many; k++) { const size_t to = AT(next, top.in.p[k])++; AT(b->name, to) = (uint32_t)k; for (size_t d = 0; d < g->wide; d++) b->at.p[d * g->many + to] = g->mid.p[d * g->many + k]; }
    mem_close(&own);
    g->by = b;
}
/// The nearest few of the middles, the nearest first. `d`: room for as many as there are.
static size_t nearest(const Groups *g, const float *x, float *d, uint32_t out[NEAR], size_t want) {
    enum { ASKED = 9 };
    float far[NEAR], top_far[ASKED];
    uint32_t top[ASKED] = {0};
    size_t n = 0, tops = 1;
    const Shelves *b = g->by;
    if (b) {
        tops = 0;
        slim_away(x, b->mid.p, b->many, b->many, g->wide, d);
        for (size_t k = 0; k < b->many; k++) {
            if (tops == ASKED && d[k] >= top_far[ASKED - 1]) continue;
            size_t at = tops < ASKED ? tops++ : ASKED - 1;
            while (at && top_far[at - 1] > d[k]) { top_far[at] = top_far[at - 1]; top[at] = top[at - 1]; at--; }
            top_far[at] = d[k];
            top[at] = (uint32_t)k;
        }
    }
    for (size_t t = 0; t < tops; t++) {
        const size_t from = b ? b->from.p[top[t]] : 0, to = b ? b->from.p[top[t] + 1] : g->many;
        slim_away(x, (b ? b->at.p : g->mid.p) + from, g->many, to - from, g->wide, d);
        for (size_t k = 0; k < to - from; k++) {
            if (n == want && d[k] >= far[n - 1]) continue;
            size_t at = n < want ? n++ : n - 1;
            while (at && far[at - 1] > d[k]) { far[at] = far[at - 1]; out[at] = out[at - 1]; at--; }
            far[at] = d[k];
            out[at] = b ? b->name.p[from + k] : (uint32_t)k;
        }
    }
    return n;
}
static void gathered(void *of, size_t from, size_t to) {
    Groups *g = of;
    Mem m;
    mem_open(&m);
    Floats d = {0};
    SIZED(&m, d, g->many);
    for (size_t i = from; i < to; i++) { uint32_t k[NEAR]; if (nearest(g, g->of + i * g->wide, d.p, k, 1)) g->in.p[i] = k[0]; }
    mem_close(&m);
}
static void grouped(Mem *m, Groups *g, size_t want, int rounds) {
    begun(m, g, want);
    middles(m, g);
    for (int i = 0; i < rounds; i++) { shelved(m, g); share(g->n, 256, g->threads, gathered, g); middles(m, g); }
}

// ---- the whole
typedef struct {
    Mem *m;
    const Px *px;
    size_t n;
    const int *w;
    bool grey;
    unsigned threads;
    SlimEndss own;                     // each block's own ends
    Floats by_ends, by_shape, much;     // each block as a place among ends, and among patterns
    Groups ends, shapes;
    SlimEndss book;                    // the ends there are, and the patterns
    Ids code, end, shape;
    Ids first, order;                   // the blocks of each group, one group after another
} All;
static void ends_some(void *of, size_t from, size_t to) {
    All *a = of;
    for (size_t i = from; i < to; i++) {
        const Px *p = &a->px[i];
        int64_t off;
        AT(a->own, i) = ends_for(&(Some){&p, 1}, a->w, a->grey, 0, 7, NULL, &off);
    }
}
static void ends_place(const All *a, SlimEnds e, float out[4]) {
    for (int k = 0; k < 3; k++) out[k] = (float)full(e.c[k]) * sqrtf((float)a->w[k] / 10.f);
    out[3] = (float)slim_SHADES[e.t][3] * .75f;
}
static void in_order(All *a, const Ids *in, size_t many) {
    SIZED(a->m, a->first, many + 1);
    SIZED(a->m, a->order, a->n);
    FILL(a->first, 0);
    for (size_t i = 0; i < a->n; i++) AT(a->first, AT(*in, i) + 1)++;
    for (size_t k = 0; k < many; k++) a->first.p[k + 1] += a->first.p[k];
    Ids at = {0};
    SIZED(a->m, at, many);
    copy(at.p, a->first.p, many * sizeof *at.p);
    for (size_t i = 0; i < a->n; i++) AT(a->order, AT(at, AT(*in, i))++) = (uint32_t)i;
}
static void book_some(void *of, size_t from, size_t to) {
    All *a = of;
    Mem m;
    mem_open(&m);
    LIST(const Px *, These);
    These l = {0};
    for (size_t k = from; k < to; k++) {
        l.n = 0;
        // Of a very large group every so many of them say enough.
        const size_t first = AT(a->first, k), end = AT(a->first, k + 1), by = 1 + (end - first) / 512;
        for (size_t i = first; i < end; i += by) PUSH(&m, l, &a->px[AT(a->order, i)]);
        if (!l.n) continue;
        int64_t off;
        const int t = AT(a->book, k).t;
        AT(a->book, k) = ends_for(&(Some){l.p, l.n}, a->w, a->grey, t > 1 ? t - 2 : 0, t < 6 ? t + 2 : 7, NULL, &off);
    }
    mem_close(&m);
}
static void pick_ends(void *of, size_t from, size_t to) {
    All *a = of;
    Mem m;
    mem_open(&m);
    Floats d = {0};
    SIZED(&m, d, a->ends.many);
    for (size_t i = from; i < to; i++) {
        uint32_t few[NEAR];
        const size_t n = nearest(&a->ends, a->by_ends.p + 4 * i, d.p, few, NEAR);
        int64_t best = INT64_MAX;
        for (size_t k = 0; k < n; k++) {
            Offs o;
            offs(&a->px[i], AT(a->book, few[k]), a->w, &o);
            const int64_t is = least_off(&o, NULL);
            if (is < best) { best = is; AT(a->end, i) = few[k]; }
        }
    }
    mem_close(&m);
}
/// Where a block's pixels lie between the darkest and the lightest shade of its ends: the shades themselves are at -1, -.28, .28 and 1.
static const float LIES[4] = {-1.f, -.28f, .28f, 1.f};
static void shape_place(void *of, size_t from, size_t to) {
    All *a = of;
    for (size_t i = from; i < to; i++) {
        const SlimEnds e = AT(a->book, AT(a->end, i));
        const float far = (float)slim_SHADES[e.t][3], sum = (float)(a->w[0] + a->w[1] + a->w[2]);
        for (int q = 0; q < 16; q++) {
            float x = 0.f;
            for (int k = 0; k < 3; k++) x += (float)((a->px[i].c[k][q] - full(e.c[k])) * a->w[k]);
            a->by_shape.p[i * SHAPE_WIDE + (size_t)q] = withinf(x / sum / far, -1.1f, 1.1f);
        }
        a->much.p[i] = far * far * 1e-3f;
    }
}
static uint32_t shape_near(const float *x, size_t step) {
    uint32_t s = 0;
    for (int q = 0; q < 16; q++) { const float v = x[(size_t)q * step]; s |= (v < -.64f ? 0u : v < 0.f ? 1u : v < .64f ? 2u : 3u) << 2 * q; }
    return s;
}
static void code_some(void *of, size_t from, size_t to) {
    All *a = of;
    for (size_t k = from; k < to; k++) {
        const size_t first = AT(a->first, k), end = AT(a->first, k + 1);
        int64_t off[4][16] = {{0}};
        for (size_t i = first; i < end; i++) {
            const size_t b = AT(a->order, i);
            Offs o;
            offs(&a->px[b], AT(a->book, AT(a->end, b)), a->w, &o);
            for (int s = 0; s < 4; s++) for (int q = 0; q < 16; q++) off[s][q] += o.e[s][q];
        }
        uint32_t code = 0;
        for (int q = 0; q < 16; q++) { int s = 0; for (int t = 1; t < 4; t++) if (off[t][q] < off[s][q]) s = t; code |= (uint32_t)s << 2 * q; }
        if (first < end) AT(a->code, k) = code;
    }
}
static void pick_shapes(void *of, size_t from, size_t to) {
    All *a = of;
    Mem m;
    mem_open(&m);
    Floats d = {0};
    SIZED(&m, d, a->shapes.many);
    for (size_t i = from; i < to; i++) {
        uint32_t few[NEAR];
        const size_t n = nearest(&a->shapes, a->by_shape.p + SHAPE_WIDE * i, d.p, few, NEAR);
        int64_t best = INT64_MAX;
        Offs o;
        offs(&a->px[i], AT(a->book, AT(a->end, i)), a->w, &o);
        for (size_t k = 0; k < n; k++) { const int64_t is = off_by(&o, AT(a->code, few[k])); if (is < best) { best = is; AT(a->shape, i) = few[k]; } }
    }
    mem_close(&m);
}
static void shape_middles(All *a) { for (size_t k = 0; k < a->shapes.many; k++) for (int q = 0; q < 16; q++) AT(a->shapes.mid, (size_t)q * a->shapes.many + k) = LIES[AT(a->code, k) >> 2 * q & 3]; }
static void ends_middles(All *a) { for (size_t k = 0; k < a->ends.many; k++) { float x[4]; ends_place(a, AT(a->book, k), x); for (size_t d = 0; d < 4; d++) AT(a->ends.mid, d * a->ends.many + k) = x[d]; } }

/// Each slice in the order it is told in: `worth` is what a bit less is worth, in what a block is off.
typedef struct { All *a; SlimSlices slices; double worth; } Lined;
static void lined_some(void *of, size_t from, size_t to) {
    Lined *l = of;
    All *a = l->a;
    const double new_end = 2. + log2((double)a->ends.many + 1.) * .85, new_shape = 1.5 + log2((double)a->shapes.many + 1.) * .9;
    for (size_t s = from; s < to; s++) {
        const SlimSlice *c = &AT(l->slices, s);
        uint32_t late[LATE] = {0};
        size_t at = LATE / 2;
        for (size_t y = 0; y < c->high; y++) for (size_t x = 0; x < c->wide; x++) {
            const size_t i = c->from + y * c->wide + x;
            uint32_t ends[4] = {AT(a->end, i), x ? AT(a->end, i - 1) : UINT32_MAX, y ? AT(a->end, i - c->wide) : UINT32_MAX, x && y ? AT(a->end, i - c->wide - 1) : UINT32_MAX};
            double best = DBL_MAX;
            uint32_t end = ends[0], shape = AT(a->shape, i);
            int was = -1;
            for (int e = 0; e < 4; e++) {
                if (ends[e] == UINT32_MAX || (e > 1 && ends[e] == ends[1]) || (e == 3 && ends[3] == ends[2])) continue;
                Offs o;
                offs(&a->px[i], AT(a->book, ends[e]), a->w, &o);
                const bool same = ends[e] == ends[1] || ends[e] == ends[2] || ends[e] == ends[3];
                const double bits = same ? e == 1 || !e ? 1. : 2. : new_end;
                // The pattern it has, and those had lately.
                const double is = (double)off_by(&o, AT(a->code, AT(a->shape, i))) + (bits + new_shape) * l->worth;
                if (is < best) { best = is; end = ends[e]; shape = AT(a->shape, i); was = -1; }
                for (int k = 0; k < LATE; k++) {
                    const double by = (double)off_by(&o, AT(a->code, late[k])) + (bits + (k ? 3. + log2(k + 1.) * .7 : 1.5)) * l->worth;
                    if (by < best) { best = by; end = ends[e]; shape = late[k]; was = k; }
                }
            }
            for (int k = 0; was < 0 && k < LATE; k++) if (late[k] == shape) was = k;
            a->end.p[i] = end;
            a->shape.p[i] = shape;
            if (was < 0) { late[at++] = shape; if (at == LATE) at = LATE / 2; }
            else if (was) { const uint32_t t = late[was / 2]; late[was / 2] = late[was]; late[was] = t; }
        }
    }
}

typedef struct { uint64_t key; uint32_t at; } Keyed;
static int by_key(const void *a, const void *b) { const Keyed *x = a, *y = b; return x->key != y->key ? (x->key < y->key ? -1 : 1) : x->at < y->at ? -1 : x->at > y->at; }
/// The ends that are had, each once, in an order in which those that follow each other in the picture lie near each other; and the patterns, each like the one before.
static void put_in_order(Mem *own, Mem *m, All *a, SlimSlices slices, SlimEtc *out) {
    LIST(Keyed, Keyeds);
    Keyeds l = {0};
    Ids to = {0};
    // Ends that came out the same are one.
    for (size_t i = 0; i < a->n; i++) { const SlimEnds e = AT(a->book, AT(a->end, i)); PUSH(own, l, ((Keyed){(uint64_t)e.t << 15 | (uint64_t)e.c[1] << 10 | (uint64_t)e.c[0] << 5 | e.c[2], (uint32_t)i})); }
    qsort(l.p, l.n, sizeof *l.p, by_key);
    SIZED(m, out->end, a->n);
    SIZED(m, out->shape, a->n);
    size_t ends = 0;
    for (size_t i = 0; i < l.n; i++) { if (i && l.p[i].key != l.p[i - 1].key) ends++; AT(out->end, l.p[i].at) = (uint32_t)ends; }
    ends++;
    // Which follow which: a new one after what the block before had.
    Ids next = {0}, place_ = {0}, seen = {0};
    SIZED(own, next, ends * ends <= (size_t)1 << 26 ? ends * ends : 0);
    FILL(next, 0);
    for (size_t s = 0; next.n && s < slices.n; s++) {
        const SlimSlice *c = &slices.p[s];
        uint32_t before = UINT32_MAX;
        for (size_t y = 0; y < c->high; y++) for (size_t x = 0; x < c->wide; x++) {
            const size_t i = c->from + y * c->wide + x;
            const uint32_t e = AT(out->end, i);
            const bool new = !(x && AT(out->end, i - 1) == e) && !(y && AT(out->end, i - c->wide) == e) && !(x && y && AT(out->end, i - c->wide - 1) == e);
            if (new && before != UINT32_MAX && before != e) { AT(next, before * ends + e)++; AT(next, e * ends + before)++; }
            before = e;
        }
    }
    LIST(int64_t, Pulls);
    Pulls pull = {0};
    Ids left = {0}, right = {0};
    SIZED(own, pull, ends);
    SIZED(own, seen, ends);
    FILL(pull, 0);
    FILL(seen, 0);
    for (size_t k = 0; k < ends; k++) {
        size_t best = SIZE_MAX;
        for (size_t e = 0; e < ends; e++) if (!seen.p[e] && (best == SIZE_MAX || pull.p[e] > pull.p[best])) best = e;
        seen.p[best] = 1;
        // To the side where its likes are nearer to the end.
        double l_ = 0., r_ = 0.;
        for (size_t e = 0; next.n && e < ends; e++) {
            const uint32_t w = next.p[best * ends + e];
            pull.p[e] += w;
        }
        if (next.n) {
            const size_t look_l = left.n < 32 ? left.n : 32, look_r = right.n < 32 ? right.n : 32;
            for (size_t q = 0; q < look_l; q++) l_ += (double)next.p[best * ends + left.p[left.n - 1 - q]] / (double)(q + 1);
            for (size_t q = 0; q < look_r; q++) r_ += (double)next.p[best * ends + right.p[right.n - 1 - q]] / (double)(q + 1);
        }
        if (l_ > r_) PUSH(own, left, (uint32_t)best); else PUSH(own, right, (uint32_t)best);
    }
    SIZED(own, place_, ends);
    for (size_t i = 0; i < left.n; i++) place_.p[left.p[i]] = (uint32_t)(left.n - 1 - i);
    for (size_t i = 0; i < right.n; i++) place_.p[right.p[i]] = (uint32_t)(left.n + i);
    SIZED(m, out->ends, ends);
    for (size_t i = 0; i < l.n; i++) { const SlimEnds e = AT(a->book, AT(a->end, l.p[i].at)); const uint32_t k = AT(place_, AT(out->end, l.p[i].at)); AT(out->ends, k) = e; }
    for (size_t i = 0; i < a->n; i++) out->end.p[i] = AT(place_, out->end.p[i]);

    l.n = 0;
    for (size_t i = 0; i < a->n; i++) PUSH(own, l, ((Keyed){AT(a->code, AT(a->shape, i)), (uint32_t)i}));
    qsort(l.p, l.n, sizeof *l.p, by_key);
    Ids shapes = {0};
    for (size_t i = 0; i < l.n; i++) { if (!i || l.p[i].key != l.p[i - 1].key) PUSH(own, shapes, (uint32_t)l.p[i].key); AT(out->shape, l.p[i].at) = (uint32_t)shapes.n - 1; }
    SIZED(own, to, shapes.n);
    SIZED(own, seen, shapes.n);
    FILL(seen, 0);
    uint32_t is = 0;
    for (size_t k = 0; k < shapes.n; k++) {
        size_t best = SIZE_MAX;
        int least_ = 99;
        for (size_t e = 0; e < shapes.n; e++) {
            if (seen.p[e]) continue;
            const uint32_t x = shapes.p[e] ^ is;
            const int d = ((x & 0xff) != 0) + ((x & 0xff00) != 0) + ((x & 0xff0000) != 0) + ((x & 0xff000000) != 0), far = 4 * d + __builtin_popcount(x) / 4;
            if (far < least_) { least_ = far; best = e; }
        }
        seen.p[best] = 1;
        is = shapes.p[best];
        to.p[best] = (uint32_t)k;
        PUSH(m, out->shapes, is);
    }
    for (size_t i = 0; i < a->n; i++) out->shape.p[i] = AT(to, out->shape.p[i]);
}

void slim_etc1s(Mem *m, const uint8_t *px, size_t blocks, SlimSlices slices, SlimIs is, int fine, unsigned threads, SlimEtc *out) {
    Mem own;
    mem_open(&own);
    LIST(Px, Pxs);
    Pxs l = {0};
    *out = (SlimEtc){0};
    SIZED(&own, l, blocks);
    bool grey = true;
    for (size_t b = 0; b < blocks; b++) for (int q = 0; q < 16; q++) {
        const uint8_t *p = px + (b * 16 + (size_t)q) * 3;
        for (int k = 0; k < 3; k++) l.p[b].c[k][q] = p[k];
        grey &= p[0] == p[1] && p[1] == p[2];
    }
    const double q = (double)slim_in(fine, 1, 100) / 100.;
    All a = {.m = &own, .px = l.p, .n = blocks, .w = WEIGHS[is], .grey = grey, .threads = threads};
    // How many of each: a share of the blocks that grows with how fine it is to be, as no picture has as many colours as blocks.
    const double some = (double)blocks;
    size_t n_ends = (size_t)within(some * (.008 + .16 * q * q) + 24. * q, 2., 8000.), n_shapes = (size_t)within(some * (.012 + .34 * q * q) + 32. * q, 2., 12000.);
    if (n_ends > blocks) n_ends = blocks;
    if (n_shapes > blocks) n_shapes = blocks;
    SIZED(&own, a.own, blocks);
    SIZED(&own, a.by_ends, blocks * 4);
    SIZED(&own, a.by_shape, blocks * SHAPE_WIDE);
    SIZED(&own, a.much, blocks);
    SIZED(&own, a.end, blocks);
    SIZED(&own, a.shape, blocks);
    share(blocks, 256, threads, ends_some, &a);
    for (size_t i = 0; i < blocks; i++) ends_place(&a, a.own.p[i], a.by_ends.p + 4 * i);
    a.ends = (Groups){.of = a.by_ends.p, .n = blocks, .wide = 4, .threads = threads};
    grouped(&own, &a.ends, n_ends, 3);
    SIZED(&own, a.book, a.ends.many);
    // The ends nearest to a group's middle, then the best for all of its blocks, and each block by what is truly best for it.
    for (size_t k = 0; k < a.ends.many; k++) {
        SlimEnds e;
        for (int c = 0; c < 3; c++) e.c[c] = five_of(AT(a.ends.mid, (size_t)c * a.ends.many + k) / sqrtf((float)a.w[c] / 10.f));
        const float far = AT(a.ends.mid, 3 * a.ends.many + k) / .75f;
        e.t = 0;
        for (int t = 1; t < 8; t++) if (fabsf((float)slim_SHADES[t][3] - far) < fabsf((float)slim_SHADES[e.t][3] - far)) e.t = (uint8_t)t;
        a.book.p[k] = e;
    }
    copy(a.end.p, a.ends.in.p, blocks * sizeof *a.end.p);
    for (int round = 0; round < 2; round++) {
        in_order(&a, &a.end, a.ends.many);
        share(a.ends.many, 16, threads, book_some, &a);
        ends_middles(&a);
        shelved(&own, &a.ends);
        share(blocks, 256, threads, pick_ends, &a);
    }
    share(blocks, 1024, threads, shape_place, &a);
    a.shapes = (Groups){.of = a.by_shape.p, .n = blocks, .wide = SHAPE_WIDE, .much = a.much.p, .threads = threads};
    grouped(&own, &a.shapes, n_shapes, 2);
    SIZED(&own, a.code, a.shapes.many);
    for (size_t k = 0; k < a.shapes.many; k++) a.code.p[k] = shape_near(a.shapes.mid.p + k, a.shapes.many);
    copy(a.shape.p, a.shapes.in.p, blocks * sizeof *a.shape.p);
    for (int round = 0; round < 2; round++) {
        in_order(&a, &a.shape, a.shapes.many);
        share(a.shapes.many, 16, threads, code_some, &a);
        shape_middles(&a);
        shelved(&own, &a.shapes);
        share(blocks, 256, threads, pick_shapes, &a);
    }
    // What a bit less is worth follows from how far off all of it is by now: twice as many bits for a pixel would halve that some six times over.
    double off = 0.;
    for (size_t i = 0; i < blocks; i++) { Offs o; offs(&a.px[i], AT(a.book, AT(a.end, i)), a.w, &o); off += (double)off_by(&o, AT(a.code, AT(a.shape, i))); }
    Lined line = {&a, slices, off / some * .087 * (.6 + 2. * (1. - q))};
    share(slices.n, 1, threads, lined_some, &line);
    put_in_order(&own, m, &a, slices, out);
    mem_close(&own);
}
