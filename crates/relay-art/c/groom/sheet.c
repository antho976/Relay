// The picture hair cards share. The C of src/groom/sheet.rs.
#include "groom/strip.h"
#include "file/png.h"
#include "base/sort.h"

// ---- where each lies in the whole
typedef struct { size_t x, y, wide, high; } Free4;
LIST(Free4, Frees4);
static bool freer(const Free4 *a, const Free4 *b) { return a->high != b->high ? a->high < b->high : a->y != b->y ? a->y < b->y : a->x < b->x; }
size_t groom_room(GroomSpots *at) {
    Mem own;
    mem_open(&own);
    LIST(uint64_t, Keys);
    Keys order = {0};
    SIZED(&own, order, at->n);
    for (size_t i = 0; i < at->n; i++) {
        const GroomSpot *s = &AT(*at, i);
        if (s->wide >= 1 << 20 || s->high >= 1 << 20 || i >= 1 << 20) give_up("a picture too large to lay with others");
        AT(order, i) = (uint64_t)((1 << 20) - s->high) << 42 | (uint64_t)((1 << 20) - s->wide) << 21 | i;
    }
    sort_numbers(order.p, order.n);
    Frees4 room = {0};
    size_t side = 256;
    for (;; side *= 2) {
        // The tallest first, each in the highest corner that has room; what is left beside it and under it is room again.
        room.n = 0;
        PUSH(&own, room, (Free4){0, 0, side, side});
        bool fits = true;
        for (size_t o = 0; o < order.n && fits; o++) {
            GroomSpot *s = &AT(*at, AT(order, o) & ((1 << 21) - 1));
            size_t k = SIZE_MAX;
            for (size_t i = 0; i < room.n; i++) { const Free4 *f = &AT(room, i); if (f->wide >= s->wide && f->high >= s->high && (k == SIZE_MAX || freer(f, &AT(room, k)))) k = i; }
            if (k == SIZE_MAX) { fits = false; break; }
            Free4 f = AT(room, k);
            AT(room, k) = AT(room, room.n - 1);
            room.n--;
            s->x = f.x;
            s->y = f.y;
            if (f.wide > s->wide && s->high) PUSH(&own, room, (Free4){f.x + s->wide, f.y, f.wide - s->wide, s->high});
            if (f.wide && f.high > s->high) PUSH(&own, room, (Free4){f.x, f.y + s->high, f.wide, f.high - s->high});
        }
        if (fits) break;
    }
    for (size_t i = 0; i < at->n; i++) AT(*at, i).side = side;
    mem_close(&own);
    return side;
}

// ---- drawing on one
GroomSheet groom_sheet_new(Mem *m, size_t wide_, size_t high) {
    GroomSheet s = {.m = m, .wide = wide_, .high = high, .long_ = 1.f};
    size_t n = wide_ * high;
    SIZED(m, s.color, n);
    SIZED(m, s.there, n);
    SIZED(m, s.more, n);
    FILL(s.more, ((GroomMore){{1.f, 0.5f, 0.5f, 0.f, 0.f, 0.f}}));
    return s;
}
void groom_sheet_ground(GroomSheet *s, V3 color, float light) {
    FILL(s->color, color);
    FILL(s->there, 1.f);
    FILL(s->more, ((GroomMore){{light, 0.5f, 0.6f, 0.f, 0.f, 0.f}}));
}
static inline float mix_(float a, float b, float t) { return a + (b - a) * t; }
float groom_sheet_aslant(V2 a, V2 b, V2 pixel) {
    const float x = b.c[0] - a.c[0], y = b.c[1] - a.c[1], l = hypotf(x, y) * pixel.c[1];
    return l > 1e-12f ? hypotf(x * pixel.c[0], y * pixel.c[1]) / l : 1.f;
}
void groom_sheet_line(GroomSheet *s, V2 a, V2 b, float half, float much, const GroomInk *ink) {
    float d[2] = {b.c[0] - a.c[0], b.c[1] - a.c[1]};
    bool down = fabsf(d[1]) >= fabsf(d[0]);
    int k = down ? 1 : 0, o = 1 - k;
    if (!(a.c[k] <= b.c[k])) { V2 x = a; a = b; b = x; }
    const int32_t size[2] = {(int32_t)s->wide, (int32_t)s->high};
    float long_ = b.c[k] - a.c[k], slope = long_ > 1e-6f ? (b.c[o] - a.c[o]) / long_ : 0.f;
    // Wider along a row where it runs aslant.
    half = half * sqrtf(1.f + slope * slope);
    // Which way it goes, whichever end is the first: a rod has none.
    float x = d[0], y = d[1] * s->long_, l = mostf(hypotf(x, y), 1e-9f);
    float run = y < 0.f || (y == 0.f && x < 0.f) ? -x / l : x / l;
    const size_t n = s->wide * s->high;
    if (!s->glow.n && (ink->glow.c[0] != 0.f || ink->glow.c[1] != 0.f || ink->glow.c[2] != 0.f)) { SIZED(s->m, s->glow, n); }
    V3 *color = SPAN(s->color, 0, n), *glow = s->glow.n ? SPAN(s->glow, 0, n) : NULL;
    float *there = SPAN(s->there, 0, n), round = mostf(half, 0.5f);
    GroomMore *more = SPAN(s->more, 0, n);
    int32_t first = to_i32(floorf(a.c[k])), last = to_i32(floorf(b.c[k]));
    first = first > 0 ? first : 0;
    last = last < size[k] - 1 ? last : size[k] - 1;
    for (int32_t i = first; i <= last; i++) {
        // The share of this row it is in: pieces that meet within one do not count twice.
        float part = withinf(leastf(b.c[k], (float)i + 1.f) - mostf(a.c[k], (float)i), 0.f, 1.f);
        if (part <= 0.f) continue;
        float mid = a.c[o] + slope * (withinf((float)i + 0.5f, a.c[k], b.c[k]) - a.c[k]);
        int32_t from = to_i32(floorf(mid - half - 0.5f)), to = to_i32(floorf(mid + half + 0.5f));
        from = from > 0 ? from : 0;
        to = to < size[o] - 1 ? to : size[o] - 1;
        for (int32_t j = from; j <= to; j++) {
            float off = (float)j + 0.5f - mid;
            float c = leastf(withinf(half + 0.5f - fabsf(off), 0.f, 1.f), 2.f * half) * part * much;
            if (c <= 0.f) continue;
            size_t at = down ? (size_t)i * s->wide + (size_t)j : (size_t)j * s->wide + (size_t)i;
            float had = there[at];
            there[at] = had + (1.f - had) * c;
            c = c / mostf(there[at], 1e-6f);
            for (int q = 0; q < 3; q++) color[at].c[q] = mix_(color[at].c[q], ink->color.c[q], c);
            if (glow) for (int q = 0; q < 3; q++) glow[at].c[q] = mix_(glow[at].c[q], ink->glow.c[q], c);
            // Each is round: from side to side it shines as a rod does, in a band across them all.
            float lean = down ? ink->lean + 0.8f * withinf(off / round, -1.f, 1.f) : ink->lean, *w = more[at].c;
            w[0] = mix_(w[0], ink->light, c);
            w[1] = mix_(w[1], ink->id, c);
            w[2] = mix_(w[2], ink->rough, c);
            w[3] = mix_(w[3], lean, c);
            w[4] = mix_(w[4], run, c);
            w[5] = mix_(w[5], ink->tilt, c);
        }
    }
}
/// Made as light all over as is said, by what is drawn on it.
void groom_sheet_lit(GroomSheet *s, float want) {
    float sum = 0.f, all = 0.f;
    for (size_t i = 0; i < s->color.n; i++) { sum += bright_of(AT(s->color, i)) * AT(s->there, i); all += AT(s->there, i); }
    if (sum <= 0.f || all <= 0.f) return;
    float by = withinf(want * all / sum, 0.5f, 3.f);
    for (size_t i = 0; i < s->color.n; i++) for (int k = 0; k < 3; k++) { float *c = &AT(s->color, i).c[k]; *c = leastf(*c * by, 1.f); }
}
/// Within a triangle of it so much is left of what is there as its corners say.
void groom_sheet_thin(GroomSheet *s, const V2 at[3], const float left[3]) {
    const float *a = at[0].c, *b = at[1].c, *c = at[2].c;
    float area = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]);
    if (fabsf(area) < 1e-9f) return;
    size_t from[2], to[2], n[2] = {s->wide, s->high};
    for (int k = 0; k < 2; k++) {
        float l = FLT_MAX, h = -FLT_MAX;
        for (int i = 0; i < 3; i++) { l = leastf(l, at[i].c[k]); h = mostf(h, at[i].c[k]); }
        from[k] = place((double)mostf(l, 0.f));
        to[k] = least_of(place((double)ceilf(mostf(h, 0.f))), n[k]);
    }
    for (size_t y = from[1]; y < to[1]; y++) for (size_t x = from[0]; x < to[0]; x++) {
        float p[2] = {(float)x + 0.5f, (float)y + 0.5f};
        float v = ((p[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (p[1] - a[1])) / area, w = ((b[0] - a[0]) * (p[1] - a[1]) - (p[0] - a[0]) * (b[1] - a[1])) / area;
        // A pixel on an edge is of one side alone.
        if (v < 0.f || w < 0.f || v + w >= 1.f) continue;
        AT(s->there, y * s->wide + x) *= left[0] * (1.f - v - w) + left[1] * v + left[2] * w;
    }
}
typedef struct { V3 c; GroomMore m; float t; } RowSum;
static float of_row(const RowSum *r, const RowSum *all, float a, float b, float t) { return mix_(b / all->t, r->t > 0.f ? a / r->t : 0.f, t); }
/// The colour of hair beside each gap, in it: what a smaller copy of the picture mixes in is hair too.
void groom_sheet_fill(GroomSheet *s) {
    LIST(RowSum, RowSums);
    Mem own;
    mem_open(&own);
    RowSums rows = {0};
    RowSum all = {0};
    const size_t w = s->wide;
    SIZED(&own, rows, s->high);
    for (size_t y = 0; y < s->high; y++) {
        RowSum r = {0};
        const V3 *color = SPAN(s->color, y * w, w);
        const GroomMore *more = SPAN(s->more, y * w, w);
        const float *there = SPAN(s->there, y * w, w);
        for (size_t i = 0; i < w; i++) {
            float t = there[i];
            for (int k = 0; k < 3; k++) r.c.c[k] += color[i].c[k] * t;
            for (int k = 0; k < 6; k++) r.m.c[k] += more[i].c[k] * t;
            r.t += t;
        }
        for (int k = 0; k < 3; k++) all.c.c[k] += r.c.c[k];
        for (int k = 0; k < 6; k++) all.m.c[k] += r.m.c[k];
        all.t += r.t;
        AT(rows, y) = r;
    }
    for (size_t y = 0; y < s->high && !(all.t <= 0.f); y++) {
        // A row with little on it goes by the whole.
        const RowSum *r = &AT(rows, y);
        float t = leastf(r->t / (0.05f * (float)w), 1.f);
        V3 c;
        GroomMore m;
        for (int k = 0; k < 3; k++) c.c[k] = of_row(r, &all, r->c.c[k], all.c.c[k], t);
        for (int k = 0; k < 6; k++) m.c[k] = k == 3 || k == 5 ? 0.f : of_row(r, &all, r->m.c[k], all.m.c[k], t);
        V3 *color = SPAN(s->color, y * w, w);
        GroomMore *more = SPAN(s->more, y * w, w);
        const float *there = SPAN(s->there, y * w, w);
        for (size_t i = 0; i < w; i++) {
            float x = leastf(there[i], 1.f);
            for (int k = 0; k < 3; k++) color[i].c[k] = mix_(c.c[k], color[i].c[k], x);
            for (int k = 0; k < 6; k++) more[i].c[k] = mix_(m.c[k], more[i].c[k], x);
        }
    }
    mem_close(&own);
}
float groom_sheet_power(const GroomSheet *s) {
    if (!s->glow.n) return 0.f;
    float p = AT(s->glow, 0).c[0];
    for (size_t i = 0; i < s->glow.n; i++) for (int k = 0; k < 3; k++) p = mostf(p, AT(s->glow, i).c[k]);
    return p > 0.f ? p : 0.f;
}
void groom_sheet_put(GroomSheet *s, const GroomSheet *one, const GroomSpot *at) {
    if (one->glow.n && !s->glow.n) SIZED(s->m, s->glow, s->color.n);
    const size_t w = one->wide;
    for (size_t y = 0; y < one->high; y++) {
        size_t to = (at->y + y) * s->wide + at->x, from = y * w;
        copy(SPAN(s->color, to, w), SPAN(one->color, from, w), w * sizeof(V3));
        copy(SPAN(s->there, to, w), SPAN(one->there, from, w), w * sizeof(float));
        copy(SPAN(s->more, to, w), SPAN(one->more, from, w), w * sizeof(GroomMore));
        if (one->glow.n) copy(SPAN(s->glow, to, w), SPAN(one->glow, from, w), w * sizeof(V3));
    }
}
/// How much of the picture is hidden there, by its place in it as a mesh says that.
float groom_sheet_covers(const GroomSheet *s, V2 uv) {
    size_t y = least_of(place((double)((1.f - uv.c[1]) * (float)s->high)), s->high - 1), x = least_of(place((double)(uv.c[0] * (float)s->wide)), s->wide - 1);
    return AT(s->there, y * s->wide + x);
}

// ---- its pictures: colour with its holes; the way out; light, roughness, which is every hair's own, and which way it goes across; its light
void groom_png(Mem *m, const uint8_t *px, size_t side, uint8_t kind, Bytes *out) {
    Wrong w;
    PngAsk ask = {.wide = (uint32_t)side, .high = (uint32_t)side, .kind = kind, .bits = 8, .how = PNG_QUICK};
    if (!png_write(m, &ask, px, side * side * png_channels(kind), out, &w)) give_up(w.why);
}
typedef struct { Mem *m; const GroomSheet *s; float most; Bytes px[4]; GroomPics *out; } Picturing;
static void pixels_of(void *of, size_t from, size_t to) {
    const Picturing *a = of;
    const GroomSheet *s = a->s;
    const size_t n = to - from;
    const V3 *color = SPAN(s->color, from, n), *glow = s->glow.n ? SPAN(s->glow, from, n) : NULL;
    const float *there = SPAN(s->there, from, n);
    const GroomMore *more = SPAN(s->more, from, n);
    uint8_t *c = SPAN(a->px[0], from * 4, n * 4), *v = SPAN(a->px[1], from * 3, n * 3), *o = SPAN(a->px[2], from * 3, n * 3), *g = glow ? SPAN(a->px[3], from * 3, n * 3) : NULL;
    for (size_t i = 0; i < n; i++) {
        const float *w = more[i].c;
        for (int k = 0; k < 3; k++) c[i * 4 + k] = byte_of(seen_of(color[i].c[k]));
        c[i * 4 + 3] = byte_of(there[i]);
        float x = withinf(w[3] * 0.8f, -0.9f, 0.9f);
        V3 way = unit(v3(x, w[5], sqrtf(1.f - x * x)));
        for (int k = 0; k < 3; k++) v[i * 3 + k] = byte_of(way.c[k] * 0.5f + 0.5f);
        o[i * 3] = byte_of(w[0]);
        o[i * 3 + 1] = byte_of(w[2] * (0.8f + 0.4f * w[1]));
        o[i * 3 + 2] = byte_of(w[4] * 0.5f + 0.5f);
        if (g) for (int k = 0; k < 3; k++) g[i * 3 + k] = byte_of(seen_of(glow[i].c[k] / a->most));
    }
}
static void png_of(void *of, size_t from, size_t to) {
    const Picturing *a = of;
    for (size_t k = from; k < to; k++) groom_png(a->m, SPOT(a->px, k).p, a->s->wide, k ? PNG_RGB : PNG_RGBA, &AT(*a->out, k).png);
}
GroomPics groom_sheet_pictures(Mem *m, const GroomSheet *s, unsigned threads) {
    GroomPics out = {0};
    Mem own;
    mem_open(&own);
    float power = groom_sheet_power(s);
    Picturing a = {.m = m, .s = s, .most = power > 0.f ? power : 1.f, .out = &out};
    size_t n = s->color.n, many = s->glow.n ? 4 : 3;
    SIZED(&own, a.px[0], n * 4);
    SIZED(&own, a.px[1], n * 3);
    SIZED(&own, a.px[2], n * 3);
    if (many > 3) SIZED(&own, a.px[3], n * 3);
    share(n, 16384, threads, pixels_of, &a);
    for (uint32_t k = 0; k < many; k++) PUSH(m, out, (GroomPic){.is = k});
    share(many, 1, threads, png_of, &a);
    mem_close(&own);
    return out;
}
