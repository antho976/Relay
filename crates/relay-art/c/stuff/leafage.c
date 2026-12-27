#include "stuff/leafage.h"
#include "base/sort.h"
#include "stuff/scan.h"
#include "tex/noise.h"

#define TAU 6.28318530717958647692528676655900577f
#define T (1.f / 3.f)
enum { SIDE = 2048, LEAF = 512 };  // pixels a side of a whole picture of needles; of a leaf
#define BEHIND 0.12f               // how far an ivy leaf goes behind its stalk: crate::world::leaf::BEHIND

const LeafTile leaf_shoots[4] = {{{0.f, 0.f, 0.5f, 0.1875f}}, {{0.5f, 0.f, 0.5f, 0.1875f}}, {{0.f, 0.1875f, 0.5f, 0.1875f}}, {{0.5f, 0.1875f, 0.5f, 0.1875f}}};
const LeafTile leaf_boughs[2] = {{{0.f, 0.375f, 0.5f, 0.375f}}, {{0.5f, 0.375f, 0.5f, 0.375f}}};
const LeafTile leaf_tufts[4] = {{{0.f, 0.75f, 0.25f, 0.25f}}, {{0.25f, 0.75f, 0.25f, 0.25f}}, {{0.5f, 0.75f, 0.25f, 0.25f}}, {{0.75f, 0.75f, 0.25f, 0.25f}}};
const LeafTile leaf_sprigs[3][3] = {
    {{{0.f, 0.f, T, T}}, {{T, 0.f, T, T}}, {{2.f * T, 0.f, T, T}}},
    {{{0.f, T, T, T}}, {{T, T, T, T}}, {{2.f * T, T, T, T}}},
    {{{0.f, 2.f * T, T, T}}, {{T, 2.f * T, T, T}}, {{2.f * T, 2.f * T, T, T}}},
};
LeafTile leaf_fell_at(size_t k) { return (LeafTile){{(float)(k % 4) * 0.25f, (float)(k / 4 % 2) * 0.5f, 0.25f, 0.5f}}; }
V2 leaf_on(LeafTile tile, double t, double s) {
    float edge = 1.5f / (float)SIDE, x = tile.c[0], y = tile.c[1], w = tile.c[2], h = tile.c[3];
    return (V2){{x + edge + (w - 2.f * edge) * (float)within(t, 0., 1.), 1.f - (y + edge + (h - 2.f * edge) * (0.5f + 0.5f * (float)within(s, -1., 1.)))}};
}
const char *leaf_word(Leafage of) {
    static const char *const words[] = {"Shoots", "Needles", "Sprigs", "Ivy", "Fronds", "Fallen"};
    return SPOT(words, of);
}

// ---- the same numbers from the same seed on any machine: src/model/mod.rs, Dice

typedef struct { uint64_t s; } Dice;
static Dice dice(uint64_t seed, uint64_t k) { return (Dice){(seed * 0xD6E8FEB86659FD93u) ^ (k * 0x9E3779B97F4A7C15u) ^ 0x5851F42Du}; }
static double next(Dice *d) {
    d->s += 0x9E3779B97F4A7C15u;
    uint64_t z = d->s;
    z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9u;
    z = (z ^ z >> 27) * 0x94D049BB133111EBu;
    return (double)((z ^ z >> 31) >> 11) / 9007199254740992.;
}
static double from_to(Dice *d, double a, double b) { return a + (b - a) * next(d); }

static V3 mix(V3 a, V3 b, float t) { return lerp(a, b, t); }
static float eased(float a, float b, float x) { float t = withinf((x - a) / (b - a), 0.f, 1.f); return t * t * (3.f - 2.f * t); }
/// `x` a multiple of 256ths, as a byte.
static uint8_t byte(float x) { return (uint8_t)(withinf(x, 0.f, 1.f) * 255.f + 0.5f); }

/// What is drawn, one thing over another; colours are kept times how much of them is there.
typedef struct { float c[4]; } Four;
LIST(Four, Fours);
typedef struct { size_t wide, high; Fours at; V2s way; } Sheet;
static Sheet sheet(Mem *m, size_t wide_, size_t high) {
    Sheet s = {.wide = wide_, .high = high};
    SIZED(m, s.at, wide_ * high);
    SIZED(m, s.way, wide_ * high);
    return s;                      // new memory is all 0

}
/// The colour `c` and the way `w` over what is there, `k` of it.
static void lay(Sheet *s, size_t i, V3 c, V2 w, float k) {
    Four *a = &AT(s->at, i);
    V2 *b = &AT(s->way, i);
    for (int j = 0; j < 3; j++) a->c[j] = a->c[j] * (1.f - k) + c.c[j] * k;
    a->c[3] = a->c[3] * (1.f - k) + k;
    for (int j = 0; j < 2; j++) b->c[j] = b->c[j] * (1.f - k) + w.c[j] * k;
}
typedef struct { size_t from, to; } Across;
static Across across_(float lo, float hi, size_t most_) {
    size_t a = place((double)floorf(lo)), b = place((double)ceilf(hi));
    return (Across){a, b < most_ ? b : most_};
}

/// A needle or a twig from `a` to `b`, in pixels, half as wide as `r0` and `r1` at its ends, light in its middle as something round is.
static void draw(Sheet *s, V2 a, V2 b, float r0, float r1, V3 c0, V3 c1) {
    float dx = b.c[0] - a.c[0], dy = b.c[1] - a.c[1], l = mostf(hypotf(dx, dy), 1e-3f), ex = dx / l, ey = dy / l, sx = -dy / l, sy = dx / l, far = mostf(r0, r1) + 1.f;
    Across xs = across_(leastf(a.c[0], b.c[0]) - far, mostf(a.c[0], b.c[0]) + far, s->wide), ys = across_(leastf(a.c[1], b.c[1]) - far, mostf(a.c[1], b.c[1]) + far, s->high);
    for (size_t y = ys.from; y < ys.to; y++) for (size_t x = xs.from; x < xs.to; x++) {
        float qx = (float)x + 0.5f - a.c[0], qy = (float)y + 0.5f - a.c[1], t = (qx * ex + qy * ey) / l, across = qx * sx + qy * sy;
        float u = withinf(t, 0.f, 1.f), half = r0 + (r1 - r0) * u, past = (t - u) * l;
        // Past its edge by more than a pixel there is nothing of it, and no root need be drawn.
        if (fabsf(across) > half + 1.f) continue;
        float k = withinf(half + 0.5f - hypotf(across, past), 0.f, 1.f) * at_most(half * 2.f, 1.f) * 1.f;
        if (k <= 0.f) continue;
        float side = withinf(across / mostf(half, 0.5f), -1.f, 1.f), light = 1.08f - 0.34f * side * side;
        Four *at = &AT(s->at, y * s->wide + x);
        V2 *way = &AT(s->way, y * s->wide + x);
        V3 c = mul(mix(c0, c1, u), light);
        for (int j = 0; j < 3; j++) at->c[j] = at->c[j] * (1.f - k) + c.c[j] * k;
        at->c[3] = at->c[3] * (1.f - k) + k;
        way->c[0] = way->c[0] * (1.f - k) + sx * side * 0.85f * k;
        way->c[1] = way->c[1] * (1.f - k) + sy * side * 0.85f * k;
    }
}

static void png(Mem *m, const uint8_t *px, size_t wide_, size_t high, PngKind kind, Bytes *out) {
    PngAsk ask = {.wide = (uint32_t)wide_, .high = (uint32_t)high, .kind = (uint8_t)kind, .bits = 8, .how = PNG_QUICK};
    Wrong w;
    if (!png_write(m, &ask, px, wide_ * high * png_channels(kind), out, &w)) give_up(w.why);
}
/// Colour and way as PNGs. Where nothing is, the colour of what is there on the whole: else a dark line comes in from the side.
static void done(Mem *m, Mem *own, const Sheet *s, bool holes, Bytes out[2]) {
    size_t n = s->wide * s->high;
    double sum[4] = {0., 0., 0., 0.};
    for (size_t i = 0; i < n; i++) for (int k = 0; k < 4; k++) sum[k] += (double)s->at.p[i].c[k];
    float rest_[3];
    for (int k = 0; k < 3; k++) rest_[k] = (float)(sum[k] / most(sum[3], 1e-9));
    Bytes color = {0}, way = {0};
    SIZED(own, color, n * 4);
    SIZED(own, way, n * 3);
    for (size_t i = 0; i < n; i++) {
        const float *c = s->at.p[i].c, *w = s->way.p[i].c;
        float k = mostf(c[3], 0.f);
        for (int j = 0; j < 3; j++) color.p[i * 4 + j] = byte(scan_srgb(withinf((c[j] + rest_[j] * 0.02f) / (k + 0.02f), 0.f, 1.f)));
        // A needle finer than a pixel is there all the same: so its edge is where half of it is.
        color.p[i * 4 + 3] = holes ? byte(k * 1.15f) : 255;
        way.p[i * 3] = byte(w[0] * 0.5f + 0.5f);
        way.p[i * 3 + 1] = byte(-w[1] * 0.5f + 0.5f);
        way.p[i * 3 + 2] = byte(sqrtf(mostf(1.f - w[0] * w[0] - w[1] * w[1], 0.05f)) * 0.5f + 0.5f);
    }
    png(m, color.p, s->wide, s->high, PNG_RGBA, &out[0]);
    png(m, way.p, s->wide, s->high, PNG_RGB, &out[1]);
}

// ---- needles

typedef struct { V3 old, young, twig, dry; } Tones;
/// A twig through some places, with needles all round it.
typedef struct { const V2 *p; size_t n; float length, wide, step, open[2], bark, young, dry; } Twig;
/// One needle: how high it lies, its two ends, its two colours, how thick it is.
typedef struct { float up; V2 a, b; V3 c0, c1; float thick; } Hair;
LIST(Hair, Hairs);

static void needles_of(Sheet *s, Hairs all, const Keyed *order, size_t n, float wide_) {
    for (size_t i = 0; i < n; i++) {
        const Hair *h = &AT(all, order[i].v);
        draw(s, h->a, h->b, wide_ * h->thick * 0.5f, wide_ * h->thick * 0.24f, h->c0, h->c1);
    }
}
static void twig(Mem *own, Sheet *s, const Twig *of, const Tones *c, Dice *d) {
    enum { RUNS = 8 };
    float runs[RUNS], all_long = -0.f;
    size_t many = of->n - 1;
    if (many > RUNS) give_up("a twig of more bends than any");
    for (size_t i = 0; i < many; i++) { SPOT(runs, i) = hypotf(of->p[i + 1].c[0] - of->p[i].c[0], of->p[i + 1].c[1] - of->p[i].c[1]); all_long += runs[i]; }
    all_long = mostf(all_long, 1e-3f);
    Hairs all = {0};
    Keyeds order = {0}, spare = {0};
    size_t n = place((double)ceilf(all_long / of->step));
    for (size_t i = 0; i < n; i++) {
        float t = ((float)i + (float)next(d)) / (float)n;
        // Some have fallen where the twig is oldest.
        if ((float)next(d) < of->dry * mostf(1.f - t * 2.2f, 0.f)) continue;
        float at = withinf(t, 0.f, 1.f) * all_long;
        size_t r = 0;
        while (at > SPOT(runs, r) && r + 1 < many) at -= runs[r++];
        V2 a = of->p[r], b = of->p[r + 1];
        float l_ = mostf(runs[r], 1e-3f), k = at_most(at / l_, 1.f), ex = (b.c[0] - a.c[0]) / l_, ey = (b.c[1] - a.c[1]) / l_;
        V2 on = {{a.c[0] + (b.c[0] - a.c[0]) * k, a.c[1] + (b.c[1] - a.c[1]) * k}};
        float turn = (float)from_to(d, 0., (double)TAU), up = cosf(turn), out = sinf(turn);
        // Toward its end they lie closer along it, and shorter.
        float open = (of->open[0] + (of->open[1] - of->open[0]) * (float)next(d)) * (1.f - 0.45f * t * t);
        float l = of->length * (float)from_to(d, 0.78, 1.12) * (1.f - 0.32f * eased(0.8f, 1.f, t)), sn = sinf(open), cs = cosf(open);
        V2 to = {{on.c[0] + l * (ex * cs - ey * sn * out), on.c[1] + l * (ey * cs + ex * sn * out)}};
        float fresh = at_most(eased(0.62f, 1.f, t) * of->young + 0.35f * (float)next(d), 1.f);
        V3 tone = mix(c->old, c->young, fresh);
        for (int j = 0; j < 3; j++) tone.c[j] = tone.c[j] * (0.30f + 0.40f * (up + 1.f)) * (float)from_to(d, 0.82, 1.18);
        if ((float)next(d) < of->dry * 0.35f * (1.f - t)) tone = c->dry;
        float thick = (float)from_to(d, 0.85, 1.15);
        PUSH(own, order, (Keyed){(uint32_t)rank(up) ^ 0x80000000u, (uint32_t)all.n});
        PUSH(own, all, (Hair){up, on, to, mul(tone, 0.72f), mul(tone, 1.10f), thick});
    }
    // Those under it first and darker, those on top last.
    sort_keyed(own, &order, &spare, 1);
    size_t half = 0;
    while (half < order.n && AT(all, order.p[half].v).up < 0.15f) half++;
    needles_of(s, all, order.p, half, of->wide);
    for (size_t i = 0; i < many; i++) draw(s, of->p[i], of->p[i + 1], of->bark * (1.f - 0.7f * (float)i / (float)many), of->bark * (1.f - 0.7f * (float)(i + 1) / (float)many), c->twig, c->twig);
    if (half < order.n) needles_of(s, all, order.p + half, order.n - half, of->wide);
}
/// A line that bends a little on its way, from `from` toward `a` and turning by `turn`; `p` has room for `n` + 1.
static void bent(V2 *p, V2 from, float a, float turn, float length, size_t n) {
    p[0] = from;
    for (size_t i = 0; i < n; i++) {
        float b = a + turn * (float)i / (float)n;
        p[i + 1] = (V2){{p[i].c[0] + cosf(b) * length / (float)n, p[i].c[1] + sinf(b) * length / (float)n}};
    }
}

static uint32_t word_at(const StuffFile *f, size_t at) { uint32_t x; if (at > f->n || f->n - at < 4) give_up("a file in the program that is cut short"); memcpy(&x, f->p + at, 4); return x; }
/// Two pictures one after the other, each with its length before it.
static void two(Mem *m, const StuffFile *f, size_t at, ScanPicture out[2]) {
    for (int k = 0; k < 2; k++) {
        size_t n = word_at(f, at);
        at += 4;
        if (n > f->n - at) give_up("a file in the program that is cut short");
        out[k] = scan_picture(m, f->p + at, n);
        at += n;
    }
}
static float bright(V3 c) { return 0.2126f * c.c[0] + 0.7152f * c.c[1] + 0.0722f * c.c[2]; }
/// Lays scanned twigs (Poly Haven, CC0; assets/ground/shoots.py) where nothing is yet, their needles in these tones; the wood keeps its own.
static void scanned(Mem *own, Sheet *s, const Tones *c) {
    V3 mean;
    for (int k = 0; k < 3; k++) { uint32_t b = word_at(&stuff_shoots, 8 + (size_t)k * 4); memcpy(&mean.c[k], &b, 4); }
    ScanPicture pic[2];
    two(own, &stuff_shoots, 20, pic);
    size_t n = pic[0].wide * pic[0].high;
    if (pic[0].channels != 4 || pic[1].channels != 3 || pic[1].px.n < n * 6 || n > s->at.n) give_up("a file in the program of another shape");
    float light[256];
    for (int b = 0; b < 256; b++) light[b] = scan_linear((float)b / 255.f);
    for (size_t i = 0; i < n; i++) {
        const uint8_t *q = pic[0].px.p + i * 4, *w = pic[1].px.p;
        float k = (float)q[3] / 255.f;
        if (k <= 0.f) continue;
        V3 is = v3(light[q[0]], light[q[1]], light[q[2]]);
        float by = bright(is) / bright(mean), grown = eased(0.98f, 1.16f, is.c[1] / mostf(is.c[0], 1e-4f));
        V3 at = mix(is, mul(mix(c->old, c->young, eased(0.7f, 2.2f, by)), at_most(by * 1.12f, 2.6f)), grown);
        s->at.p[i] = (Four){{at.c[0] * k, at.c[1] * k, at.c[2] * k, k}};
        s->way.p[i] = (V2){{((float)w[i * 3] / 127.5f - 1.f) * k, -(((float)w[(n + i) * 3] / 127.5f - 1.f) * k)}};
    }
}
static void needles(Mem *m, Mem *own, V3 color, V3 other, bool pine, Bytes out[2]) {
    Tones c = {mul(color, 0.74f), mul(mix(color, other, 0.62f), 1.02f), {{0.105f, 0.062f, 0.036f}}, {{0.190f, 0.098f, 0.040f}}};
    Sheet s = sheet(own, SIDE, SIDE);
    scanned(own, &s, &c);
    for (size_t k = 0; k < 4; k++) {
        const float *t = leaf_tufts[k].c, x = t[0] * (float)SIDE, y = t[1] * (float)SIDE, w = t[2] * (float)SIDE, h = t[3] * (float)SIDE;
        static const float few[4] = {1.f, 0.8f, 1.f, 0.62f};
        Dice d = dice(k + 1, 0x5B02);
        V2 p[4];
        bent(p, (V2){{x + 6.f, y + h / 2.f}}, (float)from_to(&d, -0.08, 0.08), 0.f, w * 0.36f, 3);
        // Long, in bundles, fanned out: what stands from its end goes farthest.
        twig(own, &s, &(Twig){p, 4, w * (pine ? 0.56f : 0.40f), 3.4f, w * 0.36f / 170.f / few[k], {0.12f, 0.98f}, 5.f, 0.7f, 0.10f}, &c, &d);
    }
    done(m, own, &s, true, out);
}

/// Fallen leaves, scanned (Poly Haven, CC0; assets/ground/leaves.py), `to` their colour on the whole; each keeps its own beside the next.
static void fell(Mem *m, Mem *own, V3 to, Bytes out[2]) {
    ScanPicture pic[2];
    two(own, &stuff_leaves, 8, pic);
    size_t n = pic[0].wide * pic[0].high, of = pic[0].channels;
    if (pic[1].channels != 3 || pic[1].wide != pic[0].wide || pic[1].high != pic[0].high) give_up("a file in the program of another shape");
    float light[256], by[3];
    double sum[3] = {0., 0., 0.};
    for (int b = 0; b < 256; b++) light[b] = scan_linear((float)b / 255.f);
    for (size_t i = 0; i < n; i++) for (int k = 0; k < 3; k++) sum[k] += (double)light[pic[0].px.p[i * of + (size_t)k]];
    for (int k = 0; k < 3; k++) by[k] = to.c[k] / (float)most(sum[k] / (double)n, 1e-4);
    Bytes px = {0};
    SIZED(own, px, n * 4);
    for (size_t i = 0; i < n; i++) {
        for (int k = 0; k < 3; k++) px.p[i * 4 + (size_t)k] = (uint8_t)place((double)(scan_srgb(at_most(light[pic[0].px.p[i * of + (size_t)k]] * by[k], 1.f)) * 255.f + 0.5f));
        px.p[i * 4 + 3] = 255;
    }
    png(m, px.p, pic[0].wide, pic[0].high, PNG_RGBA, &out[0]);
    png(m, pic[1].px.p, pic[0].wide, pic[0].high, PNG_RGB, &out[1]);
}

// ---- the leaves of a broad tree

/// How far a leaf goes to its side at `t` of its length, as a share of that.
static float outline(LeafEdge edge, float t) {
    float egg = powf(mostf(mostf(t, 0.f) * powf(mostf(1.f - t, 0.f), 0.86f) * 4.f, 0.f), 0.72f);
    // Four lobes a side, the widest past the middle, deep bays between them.
    return edge == LEAF_WHOLE ? 0.29f * egg * (1.12f - 0.34f * t) : edge == LEAF_LONG ? 0.078f * egg
        : (0.34f * egg * (0.55f + 0.75f * t)) * (0.58f + 0.42f * powf(0.5f + 0.5f * cosf(t * TAU * 4.1f - 1.9f), 0.7f));
}
/// One leaf from `at` along `a`, `length` pixels: its middle line, the veins that leave it, a side in the light and one away from it.
typedef struct { V2 at; float a, length; LeafEdge edge; V3 tones[3]; float lean[2], squint; uint32_t seed; } OneLeaf;
static void leaf(Sheet *s, const OneLeaf *l) {
    float sn = sinf(l->a), cs = cosf(l->a), length = l->length, reach = length * 1.02f, bend = (noise_unit(noise_hash((int32_t)l->seed, 3, 5, 77)) - 0.5f) * 0.30f;
    float ax = l->at.c[0], ay = l->at.c[1], dx = cs * reach, dy = sn * reach;
    Across xs = across_(leastf(ax, ax + dx) - length * 0.42f, mostf(ax, ax + dx) + length * 0.42f, s->wide), ys = across_(leastf(ay, ay + dy) - length * 0.42f, mostf(ay, ay + dy) + length * 0.42f, s->high);
    // Veins leave the middle at a slant, one side a little after the other.
    float n = l->edge == LEAF_WHOLE ? 7.5f : l->edge == LEAF_LOBED ? 4.1f : 13.f, slant = l->edge == LEAF_LONG ? 2.6f : 0.95f;
    for (size_t y = ys.from; y < ys.to; y++) for (size_t x = xs.from; x < xs.to; x++) {
        float qx = ((float)x + 0.5f - ax) / length, qy = ((float)y + 0.5f - ay) / length, t = qx * cs + qy * sn;
        if (!(t >= 0.f && t <= 1.f)) continue;
        float side = (qy * cs - qx * sn - bend * t * (1.f - t)) / l->squint, half = outline(l->edge, t), far = fabsf(side);
        float k = withinf((half - far) * length * l->squint + 0.5f, 0.f, 1.f);
        if (k <= 0.f) continue;
        float run = (t - far * slant) * n + (side > 0.f ? 0.18f : 0.f), by = fabsf(run - roundf(run)) / n * length, share_ = far / mostf(half, 1e-3f);
        float vein = (1.f - eased(0.45f, 1.9f, by)) * 0.55f * sqrtf(mostf(1.f - share_, 0.f)), mid = 1.f - eased(0.6f, 2.6f, far * length * (0.7f + 0.8f * t)), line = mostf(vein, mid);
        float cloud = noise_smooth(v3(qx * 5.f + (float)l->seed, qy * 5.f, 0.3f), l->seed, (Wrap){{0, 0, 0}}), rim = eased(0.72f, 1.f, share_);
        V3 c = mix(l->tones[0], l->tones[1], withinf(0.35f + 0.8f * cloud + 0.25f * t, 0.f, 1.f));
        // The blade rises between its veins, and falls away from the middle on both sides.
        float swell = cosf(run * TAU) * 0.10f * (1.f - mid);
        for (int j = 0; j < 3; j++) c.c[j] = c.c[j] * (1.f - swell) * (side > 0.f ? 1.07f : 0.92f) * (1.f - 0.18f * rim);
        c = mix(c, l->tones[2], line * 0.62f);
        float across = copysignf(1.f, side) * (0.30f + 0.25f * far / mostf(half, 1e-3f)) * (1.f - mid) + swell * 0.6f;
        lay(s, y * s->wide + x, c, (V2){{l->lean[0] - sn * across, l->lean[1] + cs * across}}, k);
    }
}
/// How far there is to go from `c` on the way `d` before an end.
static float room(float c, float d, float lo, float hi) { return d > 0.f ? (hi - c) / d : d < 0.f ? (lo - c) / d : __FLT_MAX__; }

static void sprigs(Mem *m, Mem *own, V3 color, V3 other, Bytes out[2]) {
    Sheet s = sheet(own, SIDE, SIDE);
    const V3 wood = {{0.110f, 0.075f, 0.040f}};
    for (size_t row = 0; row < 3; row++) for (size_t k = 0; k < 3; k++) {
        LeafEdge edge = (LeafEdge)row;
        const float *tile = leaf_sprigs[row][k].c, x = tile[0] * (float)SIDE, y = tile[1] * (float)SIDE, w = tile[2] * (float)SIDE, h = tile[3] * (float)SIDE;
        Dice d = dice(row * 7 + k + 1, 0x5B03);
        float sway = (float)from_to(&d, -0.16, 0.16);
        V2 p[9];
        bent(p, (V2){{x + 4.f, y + h / 2.f}}, sway, -2.2f * sway, w * 0.62f, 8);
        for (size_t i = 0; i < 8; i++) draw(&s, p[i], p[i + 1], 3.6f - 2.4f * (float)i / 8.f, 3.6f - 2.4f * (float)(i + 1) / 8.f, wood, wood);
        size_t n = row == 0 ? 11 : row == 1 ? 9 : 15;
        float length = row == 0 ? 0.36f : row == 1 ? 0.42f : 0.44f, wide_ = edge == LEAF_LONG ? 0.09f : 0.20f, over[15];
        // Those behind first, darker; then those that lie over them.
        uint64_t order[15];
        for (size_t i = 0; i < n; i++) { over[i] = (float)next(&d); order[i] = (uint64_t)((uint32_t)rank(over[i]) ^ 0x80000000u) << 32 | i; }
        sort_numbers(order, n);
        for (size_t o = 0; o < n; o++) {
            size_t i = order[o] & 0xffffffff;
            float t = 0.10f + 0.90f * (float)i / (float)(n - 1), q = t * 8.f;
            size_t j = place((double)q);
            if (j > 7) j = 7;
            float f = q - (float)j, side = i % 2 == 0 ? 1.f : -1.f, a;
            V2 at = {{p[j].c[0] + (p[j + 1].c[0] - p[j].c[0]) * f, p[j].c[1] + (p[j + 1].c[1] - p[j].c[1]) * f}};
            if (i + 1 == n) a = (float)from_to(&d, -0.15, 0.15);
            else a = side * (1.12f - 0.52f * t + (float)from_to(&d, -0.22, 0.22));
            float l = w * length * (0.72f + 0.34f * at_most(t * 2.2f, 1.f)) * (float)from_to(&d, 0.84, 1.08);
            // On a stalk of its own; none over the edge of its picture.
            float sn = sinf(a), cs = cosf(a), stalk = w * 0.030f;
            V2 from = {{at.c[0] + cs * stalk, at.c[1] + sn * stalk}};
            l = leastf(l, room(from.c[0], cs + wide_ * fabsf(sn), x, x + w - 6.f));
            l = leastf(l, room(from.c[1], sn + wide_ * fabsf(cs) * copysignf(1.f, sn), y + 6.f, y + h - 6.f));
            if (l < w * 0.08f) continue;
            float tone = (0.58f + 0.46f * over[i]) * (float)from_to(&d, 0.90, 1.10), young = at_most(eased(0.6f, 1.f, t) * 0.45f + 0.25f * (float)next(&d), 1.f);
            V3 is = mul(mix(color, other, young), tone), last = mix(is, other, 0.6f);
            for (int c = 0; c < 3; c++) last.c[c] = last.c[c] * 1.5f * tone + 0.008f;
            draw(&s, at, from, 1.7f, 1.4f, last, last);
            OneLeaf one = {from, a, l, edge, {mul(is, 0.86f), mix(is, mul(other, tone), 0.4f), last}, {0.f, 0.f}, 0.f, (uint32_t)(row * 64 + k * 16 + i) + 5};
            one.lean[0] = (float)from_to(&d, -0.28, 0.28);
            one.lean[1] = (float)from_to(&d, -0.28, 0.28);
            one.squint = (float)from_to(&d, 0.66, 1.);
            leaf(&s, &one);
        }
    }
    done(m, own, &s, true, out);
}

// ---- a leaf from its stalk at the left to its tip at the right: its veins, the blade raised between them, and what a summer leaves on it

typedef struct { V2 a, b; float r0, r1; } Vein;      // each with how thick it is at its two ends
LIST(Vein, Veins);
static void sprout(Mem *own, Veins *v, V2 a, V2 b, size_t many, float r, float open, float length) {
    float e = atan2f(b.c[1] - a.c[1], b.c[0] - a.c[0]), l = hypotf(b.c[0] - a.c[0], b.c[1] - a.c[1]);
    for (size_t i = 0; i < many; i++) {
        float t = 0.10f + 0.80f * (float)i / (float)many, reach = l * length * (1.15f - t);
        for (int side = 0; side < 2; side++) {
            // Drawn in three pieces, bent toward the tip.
            V2 p = {{a.c[0] + (b.c[0] - a.c[0]) * t, a.c[1] + (b.c[1] - a.c[1]) * t}};
            for (int j = 0; j < 3; j++) {
                float turn = e + (side ? -1.f : 1.f) * (open - 0.20f * (float)j);
                V2 q = {{p.c[0] + cosf(turn) * reach / 3.f, p.c[1] + sinf(turn) * reach / 3.f}};
                PUSH(own, *v, (Vein){p, q, r * (1.f - 0.3f * (float)j), r * (0.72f - 0.3f * (float)j)});
                p = q;
            }
        }
    }
}
static float around(V2 p, float k, uint32_t seed) { return noise_smooth(v3(p.c[0] * k, p.c[1] * k, 0.37f), seed, (Wrap){{0, 0, 0}}); }
static void blade(Mem *m, Mem *own, V3 color, V3 other, bool ivy, Bytes out[2]) {
    enum { N = LEAF };
    Veins veins = {0};
    if (ivy) {
#define ALONG(t) (((t) + BEHIND) / (1.f + BEHIND))
        V2 foot = {{ALONG(0.f), 0.5f}}, tips[5] = {{{ALONG(0.99f), 0.5f}}, {{ALONG(0.47f), 0.99f}}, {{ALONG(0.47f), 0.01f}}, {{ALONG(0.f), 0.92f}}, {{ALONG(0.f), 0.08f}}};
        for (int i = 0; i < 5; i++) {
            PUSH(own, veins, (Vein){foot, tips[i], 0.0105f, 0.0030f});
            sprout(own, &veins, foot, tips[i], 5, 0.0026f, 0.78f, 0.36f);
        }
    } else {
        V2 a = {{0.f, 0.5f}}, b = {{1.f, 0.5f}};
        PUSH(own, veins, (Vein){a, b, 0.0125f, 0.0030f});
        sprout(own, &veins, a, b, 9, 0.0052f, 0.98f, 0.62f);
    }
    Floats high = {0};
    SIZED(own, high, (size_t)N * N);
    Sheet s = sheet(own, N, N);
    V3 pale = mix(color, other, 0.7f);
    for (int k = 0; k < 3; k++) pale.c[k] = pale.c[k] * (ivy ? 2.0f : 1.7f) + 0.012f;
    for (size_t y = 0; y < N; y++) for (size_t x = 0; x < N; x++) {
        V2 p = {{((float)x + 0.5f) / (float)N, ((float)y + 0.5f) / (float)N}};
        // The nearest vein, and the nearest but for how thick it is.
        float line = 0.f, near = 1.f;
        for (size_t i = 0; i < veins.n; i++) {
            const Vein *v = &veins.p[i];
            float dx = v->b.c[0] - v->a.c[0], dy = v->b.c[1] - v->a.c[1], qx = p.c[0] - v->a.c[0], qy = p.c[1] - v->a.c[1];
            float t = withinf((qx * dx + qy * dy) / (dx * dx + dy * dy), 0.f, 1.f), d = hypotf(qx - dx * t, qy - dy * t), r = v->r0 + (v->r1 - v->r0) * t;
            line = mostf(line, (1.f - eased(r * 0.55f, r * 1.5f, d)) * withinf(r / 0.0075f, 0.45f, 1.f));
            near = leastf(near, d);
        }
        // The finest are a net between the others.
        float net = mostf(mostf(1.f - at_most(fabsf(around(p, 34.f, 7)) * 7.f, 1.f), 1.f - at_most(fabsf(around(p, 52.f, 8)) * 7.f, 1.f) * 1.1f), 0.f);
        float full = powf(at_most(near / 0.045f, 1.f), 0.6f);
        high.p[y * N + x] = 0.030f * full - 0.022f * line - 0.004f * net + 0.004f * around(p, 14.f, 9);
        float cloud = 0.5f + 0.5f * around(p, 3.2f, 3);
        V3 c = mix(color, other, withinf(0.10f + 0.42f * cloud * (1.f - 0.4f * full), 0.f, 1.f));
        c = mul(c, 0.90f + 0.16f * full + 0.10f * around(p, 22.f, 4));
        // A fern's lobes are dark and full where they come out of the rib, and thin and light at their ends.
        if (!ivy) c = mul(c, 0.62f + 0.62f * p.c[0]);
        c = mix(c, pale, at_most(line * (ivy ? 0.42f : 0.40f) + net * 0.10f, 1.f));
        // Dry at a place or two of its edge.
        float edge = ivy ? eased(0.80f, 1.0f, p.c[0]) : mostf(eased(0.36f, 0.5f, fabsf(p.c[1] - 0.5f)), eased(0.86f, 1.f, p.c[0]));
        c = mix(c, v3(0.150f, 0.080f, 0.028f), eased(0.42f, 0.62f, around(p, 5.5f, 5) * 0.8f + 0.30f * edge) * 0.8f);
        s.at.p[y * N + x] = (Four){{c.c[0], c.c[1], c.c[2], 1.f}};
    }
    for (size_t y = 0; y < N; y++) for (size_t x = 0; x < N; x++) {
        size_t x0 = x ? x - 1 : 0, x1 = x + 1 < N ? x + 1 : N - 1, y0 = y ? y - 1 : 0, y1 = y + 1 < N ? y + 1 : N - 1;
        float k = (float)N * 0.24f, dx = (high.p[y * N + x1] - high.p[y * N + x0]) * k, dy = (high.p[y1 * N + x] - high.p[y0 * N + x]) * k, l = sqrtf(1.f + dx * dx + dy * dy);
        s.way.p[y * N + x] = (V2){{-dx / l, -dy / l}};
    }
    done(m, own, &s, false, out);
}

void leaf_pictures(Mem *m, Leafage of, D3 color, D3 other, Bytes out[2]) {
    Mem own;
    mem_open(&own);
    V3 a = narrow(color), b = narrow(other);
    switch (of) {
        case LEAF_SPRUCE: case LEAF_PINE: needles(m, &own, a, b, of == LEAF_PINE, out); break;
        case LEAF_BROAD: sprigs(m, &own, a, b, out); break;
        case LEAF_IVY: case LEAF_FERN: blade(m, &own, a, b, of == LEAF_IVY, out); break;
        case LEAF_FALLEN: fell(m, &own, a, out); break;
    }
    mem_close(&own);
}
