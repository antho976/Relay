#include "orn/in.h"

void ink_push(Mem *m, Strokes *out, Stroke s) { PUSH(m, *out, s); }

void ink_even(Mem *m, Strokes *out, const V2 *p, size_t n, float half) {
    Stroke s = {0};
    for (size_t i = 0; i < n; i++) dab(m, &s, p[i], half);
    ink_push(m, out, s);
}

void ink_taper(Mem *m, Strokes *out, const V2 *p, size_t n, float a, float b) {
    float k = (float)most_n(n, 2) - 1.f;
    Stroke s = {0};
    for (size_t i = 0; i < n; i++) dab(m, &s, p[i], a + (b - a) * (float)i / k);
    ink_push(m, out, s);
}

void ink_dot(Mem *m, Strokes *out, V2 at, float r) { ink_even(m, out, (V2[2]){at, at}, 2, r); }

void ink_leaf(Mem *m, Strokes *out, V2 from, V2 to, float half, float bend) {
    V2 side = mul2(left2(sub2(to, from)), bend);
    Stroke s = {0};
    for (int i = 0; i <= 8; i++) {
        float t = (float)i / 8.f;
        // Widest a third of the way, and to a point.
        float w = leastf(powf(t, 0.6f) * powf(1.f - t, 0.9f) * 2.1f, 1.f);
        dab(m, &s, add2(lerp2(from, to, t), mul2(side, 4.f * t * (1.f - t))), half * mostf(w, 0.06f));
    }
    ink_push(m, out, s);
}

void ink_twins(Mem *m, Strokes *out, size_t from, float mid) {
    size_t n = out->n;
    for (size_t i = from; i < n; i++) {
        Stroke was = AT(*out, i), s = {.over = was.over};
        for (size_t k = 0; k < was.at.n; k++) { Dab d = AT(was.at, k); dab(m, &s, v2(2.f * mid - d.p.c[0], d.p.c[1]), d.r * 1.f); }
        ink_push(m, out, s);
    }
}

Drawn ink_new(Mem *mem, V2 lo, V2 hi, float cell, float reach) {
    Drawn d = {.lo = lo, .cell = cell, .reach = reach};
    for (int k = 0; k < 2; k++) d.n[k] = at_f(mostf(ceilf((hi.c[k] - lo.c[k]) / cell), 1.f)) + 1;
    size_t n;
    if (__builtin_mul_overflow(d.n[0], d.n[1], &n) || n > UINT32_MAX / 2) give_up("a picture of an ornament larger than can be");
    SIZED(mem, d.off, n); SIZED(mem, d.crest, n); SIZED(mem, d.ground, n);
    FILL(d.off, reach); FILL(d.crest, 0.f); FILL(d.ground, -reach);
    return d;
}

static float mix(const Drawn *d, const Floats *v, V2 p, float out) {
    float x = (p.c[0] - d->lo.c[0]) / d->cell, y = (p.c[1] - d->lo.c[1]) / d->cell;
    if (!(x >= 0.f && y >= 0.f && x <= (float)(d->n[0] - 1) && y <= (float)(d->n[1] - 1))) return out;
    size_t i = least_n((size_t)x, d->n[0] < 2 ? 0 : d->n[0] - 2), j = least_n((size_t)y, d->n[1] < 2 ? 0 : d->n[1] - 2);
    float fx = x - (float)i, fy = y - (float)j;
    size_t i1 = least_n(i + 1, d->n[0] - 1), j1 = least_n(j + 1, d->n[1] - 1), w = d->n[0];
    return (AT(*v, j * w + i) * (1.f - fx) + AT(*v, j * w + i1) * fx) * (1.f - fy) + (AT(*v, j1 * w + i) * (1.f - fx) + AT(*v, j1 * w + i1) * fx) * fy;
}
float ink_off(const Drawn *d, V2 p) { return mix(d, &d->off, p, d->reach); }
float ink_crest(const Drawn *d, V2 p) { return mix(d, &d->crest, p, 0.f); }
float ink_ground(const Drawn *d, V2 p) { return mix(d, &d->ground, p, -d->reach); }

// ---- drawing
/// A piece of a line: its ends, how wide it is at each, and whether it goes over what it crosses.
typedef struct { V2 a, b; float ra, rb; bool over; } Bit;
LIST(Bit, Bits);
LIST(Bits, Bands);
enum { BAND = 48 };
typedef struct { Drawn *d; Bands bands; float full, gap; } Drawing;

static void draw_band(void *of, size_t first, size_t end) {
    const Drawing *g = of;
    Drawn *d = g->d;
    size_t w = d->n[0], h = d->n[1];
    float cell = d->cell, reach = d->reach;
    V2 lo = d->lo;
    for (size_t band = first; band < end; band++) {
        size_t top = band * BAND, rows = least_n(BAND, h - top);
        float *off = SPAN(d->off, top * w, rows * w), *crest = SPAN(d->crest, top * w, rows * w);
        const Bits *segs = &AT(g->bands, band);
        for (size_t s = 0; s < segs->n; s++) {
            Bit k = segs->p[s];
            V2 a = k.a, b = k.b;
            float far = mostf(k.ra, k.rb) + reach;
            size_t x0 = at_f(mostf((leastf(a.c[0], b.c[0]) - far - lo.c[0]) / cell, 0.f));
            size_t x1 = least_n(at_f(mostf((mostf(a.c[0], b.c[0]) + far - lo.c[0]) / cell, 0.f)), w - 1);
            size_t y0 = most_n(at_f(mostf((leastf(a.c[1], b.c[1]) - far - lo.c[1]) / cell, 0.f)), top);
            size_t y1 = least_n(at_f(mostf((mostf(a.c[1], b.c[1]) + far - lo.c[1]) / cell, 0.f)), top + rows - 1);
            x1 = least_n(most_n(x1, x0), w - 1);
            V2 e = sub2(b, a);
            float length = dot2(e, e);
            // y1 and x1 are the last row and column there are, at most.
            for (size_t y = y0; y <= y1; y++) for (size_t x = x0; x <= x1; x++) {
                V2 p = v2(lo.c[0] + (float)x * cell, lo.c[1] + (float)y * cell), v = sub2(p, a);
                float u = length > 1e-14f ? dot2(v, e) / length : 0.f, t = withinf(u, 0.f, 1.f), r = k.ra + (k.rb - k.ra) * t;
                float from = len2(sub2(v, mul2(e, t))), o = from - r;
                size_t i = (y - top) * w + x;
                if (k.over && u >= 0.f && u <= 1.f && from < r + g->gap) { off[i] = o; crest[i] = 0.f; }
                if (o < off[i]) off[i] = o;
                if (o < 0.f) {
                    float c = sqrtf(1.f - sq(from / r)) * sqrtf(leastf(r / g->full, 1.f));
                    if (c > crest[i]) crest[i] = c;
                }
            }
        }
    }
}

void ink_draw(Drawn *d, const Strokes *strokes, float full, float gap, unsigned threads) {
    size_t h = d->n[1];
    float cell = d->cell;
    Mem own;
    mem_open(&own);
    Drawing g = {.d = d, .full = full, .gap = gap};
    SIZED(&own, g.bands, (h - 1) / BAND + 1);
    FILL(g.bands, (Bits){0});
    // The pieces of line that touch each band of rows, in order.
    for (size_t i = 0; i < strokes->n; i++) {
        const Stroke *s = &strokes->p[i];
        for (size_t k = 1; k < s->at.n; k++) {
            Dab a = s->at.p[k - 1], b = s->at.p[k];
            float far = mostf(a.r, b.r) + d->reach;
            float y0 = (leastf(a.p.c[1], b.p.c[1]) - far - d->lo.c[1]) / cell, y1 = (mostf(a.p.c[1], b.p.c[1]) + far - d->lo.c[1]) / cell;
            if (y1 < 0.f || y0 > (float)h || !(isfinite(y0) && isfinite(y1))) continue;
            size_t from = at_f(mostf(y0, 0.f)) / BAND, to = least_n(at_f(y1), h - 1) / BAND;
            for (size_t n = from; n <= to; n++) PUSH(&own, AT(g.bands, n), (Bit){a.p, b.p, a.r, b.r, s->over});
        }
    }
    share(g.bands.n, 1, threads, draw_band, &g);
    mem_close(&own);
}

// ---- chance
Dice dice_new(uint32_t seed) { return (Dice){(uint64_t)seed * 0x9e3779b97f4a7c15u ^ 0x5851f42d4c957f2du}; }
float dice_roll(Dice *d) {
    d->at += 0x9e3779b97f4a7c15u;
    uint64_t z = d->at;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9u;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebu;
    return (float)((z ^ (z >> 31)) >> 40) / 16777216.f;
}
float dice_from(Dice *d, float a, float b) { return a + (b - a) * dice_roll(d); }

// ---- the table
static size_t slot(const Table *t, uint64_t a, uint64_t b) {
    uint64_t h = (a ^ (b * 0x9e3779b97f4a7c15u)) * 0xbf58476d1ce4e5b9u;
    size_t mask = t->in.n - 1, i = (size_t)(h ^ h >> 32) & mask;
    while (AT(t->in, i).on && (t->in.p[i].a != a || t->in.p[i].b != b)) i = (i + 1) & mask;
    return i;
}
uint32_t *table_at(Mem *m, Table *t, uint64_t a, uint64_t b, uint32_t fresh, bool *made) {
    if ((t->many + 1) * 2 > t->in.n) {
        Seens was = t->in;
        size_t n = was.n ? was.n * 2 : 64;
        t->in = (Seens){0};
        SIZED(m, t->in, n);
        FILL(t->in, (Seen){0});
        for (size_t i = 0; i < was.n; i++) if (was.p[i].on) AT(t->in, slot(t, was.p[i].a, was.p[i].b)) = was.p[i];
    }
    Seen *s = &AT(t->in, slot(t, a, b));
    *made = !s->on;
    if (*made) { *s = (Seen){a, b, fresh, 1}; t->many++; }
    return &s->v;
}
const uint32_t *table_find(const Table *t, uint64_t a, uint64_t b) {
    if (!t->in.n) return NULL;
    const Seen *s = &AT(t->in, slot(t, a, b));
    return s->on ? &s->v : NULL;
}
