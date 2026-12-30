// What lies on a surface by how it faces. The C of src/render/cover.rs.
#include "render/cover.h"
#include "base/eight.h"
#include "render/sample.h"
#include "tex/noise.h"

// ---- tiles
static uint8_t eighth(float x) { return (uint8_t)roundf((withinf(x, 0.f, 1.f) * 255.f)); }
typedef struct { const Picture *color, *normal, *orm; bool holes; uint8_t own[256]; const TileDot *from; TileDot *to; size_t n, half; } Paving;
static void pave(void *of, size_t from, size_t to) {
    const Paving *w = of;
    const Rgba *c = w->color->px, *normal = w->normal ? w->normal->px : NULL, *orm = w->orm ? w->orm->px : NULL;
    for (size_t i = from * w->n; i < to * w->n; i++) {
        TileDot *o = &w->to[i];
        for (int j = 0; j < 3; j++) o->c[j] = w->own[c[i].c[j]];
        o->c[3] = normal ? normal[i].c[0] : 128;
        o->c[4] = normal ? normal[i].c[1] : 128;
        o->c[5] = orm ? orm[i].c[1] : 220;
        o->c[6] = w->holes ? c[i].c[3] : orm ? orm[i].c[0] : 255;
    }
}
/// One dot of four, `a` and `b` two in a row each. Light is added up as light.
HOT void laid_fewer_body(const TileDot *a, const TileDot *b, TileDot *to, size_t many) {
    for (size_t i = 0; i < many; i++) {
        uint8_t four[4][8], plain[8], light[8];
        memcpy(four, a + i * 2, 16);
        memcpy(four + 2, b + i * 2, 16);
        for (int c = 0; c < 8; c++) {
            float sum = -0.f;
            for (int j = 0; j < 4; j++) { float p = (float)four[j][c] / 255.f; sum += p * p; }
            // Rounded as roundf does: what is halfway goes up.
            const float x = sqrtf(sum / 4.f), y = (x > 1.f ? 1.f : x) * 255.f, down = (float)(int32_t)y;
            light[c] = (uint8_t)((int32_t)y + (y - down >= 0.5f));
            plain[c] = (uint8_t)((four[0][c] + four[1][c] + four[2][c] + four[3][c] + 2) >> 2);
        }
        memcpy(to[i].c, plain, 8);
        for (int c = 0; c < 3; c++) to[i].c[c] = light[c];
    }
}
TWICE(laid_fewer, (const TileDot *a, const TileDot *b, TileDot *to, size_t many), (a, b, to, many))
static void fewer_rows(void *of, size_t from, size_t to) {
    const Paving *w = of;
    const size_t n = w->n, half = w->half, whole_ = n / 2;
    for (size_t y = from; y < to; y++) {
        const TileDot *a = w->from + y * 2 % n * n, *b = w->from + (y * 2 + 1) % n * n;
        laid_fewer(a, b, w->to + y * half, whole_);
        // An odd one's last begins again on the other side.
        if (whole_ < half) { const TileDot l[2] = {a[n - 1], a[0]}, m[2] = {b[n - 1], b[0]}; laid_fewer(l, m, w->to + y * half + whole_, 1); }
    }
}
Tile *laid_tile(Mem *mem, const Picture *color, const Picture *normal, const Picture *orm, bool holes, unsigned threads) {
    size_t cap = 0, n = color->wide;
    Tile *t = mem_grow(mem, NULL, &cap, 1, sizeof *t);
    if (normal && (normal->wide != n || normal->high != n)) normal = NULL;
    if (orm && (orm->wide != n || orm->high != n)) orm = NULL;
    t->side[0] = n;
    SIZED(mem, t->px[0], n * n);
    Paving w = {.color = color, .normal = normal, .orm = orm, .holes = holes, .to = t->px[0].p, .n = n};
    for (int i = 0; i < 256; i++) w.own[i] = eighth(sqrtf(material_to_linear((float)i / 255.f)));
    share(n, 64, threads, pave, &w);
    for (t->levels = 1; t->side[t->levels - 1] > 1; t->levels++) {
        size_t k = t->levels, half = (n + 1) / 2;
        t->side[k] = half;
        SIZED(mem, t->px[k], half * half);
        w.from = t->px[k - 1].p; w.to = t->px[k].p; w.n = n; w.half = half;
        share(half, 64, threads, fewer_rows, &w);
        n = half;
    }
    return t;
}
typedef struct { const TileDot *px; Rgba *to[2]; } Halves;
static void halved(void *of, size_t from, size_t to) {
    const Halves *w = of;
    for (size_t i = from; i < to; i++) for (int k = 0; k < 2; k++) memcpy(w->to[k][i].c, w->px[i].c + k * 4, 4);
}
void laid_tight(Mem *mem, Tile *t, unsigned threads) {
    for (size_t l = 0; l < t->levels; l++) {
        const size_t n = t->px[l].n, side = t->side[l];
        if (n < 1 << 16) return;
        Mem own;
        mem_open(&own);
        Rgbas two[2] = {{0}, {0}};
        SIZED(&own, two[0], n);
        SIZED(&own, two[1], n);
        share(n, 1 << 16, threads, halved, &(Halves){t->px[l].p, {two[0].p, two[1].p}});
        Picture is[2];
        bool less = true;
        for (int k = 0; k < 2 && less; k++) less = picture_tight(mem, &(Picture){.wide = side, .high = side, .px = two[k].p}, threads, &is[k]);
        mem_close(&own);
        if (!less) continue;
        memcpy(t->tight[l], is, sizeof is);
        LET_GO(mem, t->px[l]);
    }
}
static inline TileDot dot_at(const Tile *t, size_t level, size_t x, size_t y) {
    const Picture *p = t->tight[level];
    const Rgba a = picture_dot(&p[0], x, y), b = picture_dot(&p[1], x, y);
    TileDot o;
    memcpy(o.c, a.c, 4);
    memcpy(o.c + 4, b.c, 4);
    return o;
}
size_t laid_bytes(const Tile *t) {
    size_t sum = 0;
    for (size_t i = 0; i < t->levels; i++) sum += t->tight[i][0].bits ? picture_bytes(&t->tight[i][0]) + picture_bytes(&t->tight[i][1]) : t->px[i].n * sizeof(TileDot);
    return sum;
}
/// Which two points of `n` a place lies between, and how far on from the first.
typedef struct { size_t a, b; float f; } Between;
static inline Between between(float x, size_t n) {
    x = (x - floorf(x)) * (float)n - 0.5f;
    float i = floorf(x);
    int64_t at = i != i ? 0 : (int64_t)i, m = (int64_t)n, a = at % m, b = (at + 1) % m;
    return (Between){(size_t)(a < 0 ? a + m : a), (size_t)(b < 0 ? b + m : b), x - i};
}
TileAt laid_at(const Tile *t, float u, float v, float foot) {
    size_t level = place((double)(log2f(mostf(foot * (float)t->side[0], 1.f)) + 0.35f));
    if (level > t->levels - 1) level = t->levels - 1;
    size_t n = t->side[level];
    // Its first row is its top.
    Between x = between(u, n), y = between(1.f - v, n);
    TileDot four[4];
    if (t->tight[level][0].bits) for (int k = 0; k < 4; k++) four[k] = dot_at(t, level, k & 1 ? x.b : x.a, k & 2 ? y.b : y.a);
    else for (int k = 0; k < 4; k++) four[k] = AT(t->px[level], (k & 2 ? y.b : y.a) * n + (k & 1 ? x.b : x.a));
    const uint8_t *a = four[0].c, *b = four[1].c, *c = four[2].c, *d = four[3].c;
    float wa = (1.f - x.f) * (1.f - y.f) / 255.f, wb = x.f * (1.f - y.f) / 255.f, wc = (1.f - x.f) * y.f / 255.f, wd = x.f * y.f / 255.f;
    TileAt o;
    for (int k = 0; k < 7; k++) o.c[k] = (float)a[k] * wa + (float)b[k] * wb + (float)c[k] * wc + (float)d[k] * wd;
    for (int k = 0; k < 3; k++) o.c[k] *= o.c[k];
    o.c[3] = o.c[3] * 2.f - 1.004f;
    o.c[4] = o.c[4] * 2.f - 1.004f;
    return o;
}

// ---- what a cover is made of
/// `open`: how open each tile lies on the whole.
typedef struct { const RCover *of; const Tile *const *tiles; Floats open; float wide; } Laying;
static inline float step(float a, float b, float x) {
    float t = withinf((x - a) / (b - a), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}
static inline float smooth(V3 p, uint32_t seed) { return noise_smooth(p, seed, (Wrap){0}); }
static inline float wave(V3 p, float wide, uint32_t seed) { return smooth(mul(p, 1.f / wide), seed); }
static inline float part_of(float x) { return x - floorf(x); }
static inline V3 mixed(V3 a, V3 b, float t) { V3 o; for (int k = 0; k < 3; k++) o.c[k] = a.c[k] + (b.c[k] - a.c[k]) * t; return o; }
/// A number of each square's own, by the noise that all who draw this have.
static float of_square(const float at[2], uint32_t seed, float k, float z) { return smooth(v3(at[0] * 0.731f + k, at[1] * 0.617f - k, z), seed + 73) * 19.7f; }
/// The rings that drops make on water that stands, one in some squares and nowhere near the middle of each, and the breath of air over it:
/// which way its face leans there.
static V3 ringed(V3 p, uint32_t seed) {
    const float cell = 0.31f, at[2] = {floorf(p.c[0] / cell), floorf(p.c[1] / cell)};
    float turn = of_square(at, seed, 0.f, 0.5f);
    // Each time another falls there, elsewhere.
    float age = part_of(turn), z = 0.5f + 0.377f * floorf(turn);
    float d0 = p.c[0] - (at[0] + 0.22f + 0.56f * part_of(of_square(at, seed, 3.1f, z))) * cell, d1 = p.c[1] - (at[1] + 0.22f + 0.56f * part_of(of_square(at, seed, 7.7f, z))) * cell;
    float r = mostf(hypotf(d0, d1), 1e-4f), off = (r - age * 0.055f) / 0.0075f;
    float high = part_of(of_square(at, seed, 5.3f, z)) < 0.45f ? 0.30f * (1.f - age) * expf(-off * off * 0.5f) * sinf(off * 2.2f) : 0.f;
    float air = 0.022f * smooth(v3(p.c[0] / 0.19f + 0.f, p.c[1] / 0.13f, 0.4f), seed + 74), across = 0.022f * smooth(v3(p.c[0] / 0.19f + 9.7f, p.c[1] / 0.13f, 0.4f), seed + 74);
    return v3(d0 / r * high + air, d1 / r * high + across, 0.f);
}
static inline float dry_by(float age) { return step(-0.02f, 0.42f, age); }
static inline float lush_by(float age) { return step(0.05f, 0.50f, -age); }
void laid_dry(const RCover *of, V3 p, float out[2]) {
    const RCoat *c = &AT(of->coats, 0);
    float wide = (float)c->metres;
    float age = 0.45f * wave(p, wide * 47.f, of->seed + 4) + 0.40f * wave(p, wide * 17.f, of->seed + 3) + 0.28f * wave(p, wide * 4.1f, of->seed + 2) + 0.10f * wave(p, wide * 0.9f, of->seed + 1);
    out[0] = dry_by(age) * (float)c->dry;
    out[1] = lush_by(age) * (float)c->dry;
}
/// What grows, gone over to straw or to deep green.
static V3 aged(V3 color, float much, float age) {
    if (much <= 0.f) return color;
    V3 straw = mixed(color, v3(color.c[1] * 1.42f, color.c[1] * 1.12f, color.c[1] * 0.42f), dry_by(age) * much);
    return mixed(straw, v3(straw.c[0] * 0.42f, straw.c[1] * 0.66f, straw.c[2] * 0.62f), lush_by(age) * much * 0.75f);
}
/// How much larger the second reading of a tile is: it hides that the first repeats, and is what is seen from far. And the third, of what a
/// mountain's wall is made of (`far` of its stuff).
#define LARGER 7.3f
#define LARGEST (LARGER * LARGER)
/// The least part of a tile the large reading of what grows tells apart.
#define SOFT (1.f / 64.f)
/// How much of the large reading's relief there is where one look covers so many turns of the tile. It is for what is far off, where the
/// small one has gone flat. Near, stones and leaves seven times too large, drawn out and with no colour of their own, made every bank a
/// crumpled cloth.
static inline float afar(float foot) { return step(1.f / 700.f, 1.f / 90.f, foot); }
/// How light the large reading is there, of its whole: never its colour, or one red leaf reddens the ground for a pace.
static inline float light_of(const TileAt *c, const double *mean) {
    return withinf((c->c[0] + 2.f * c->c[1] + c->c[2]) / (float)most(mean[0] + 2. * mean[1] + mean[2], 0.04), 0.3f, 2.2f) - 1.f;
}
typedef struct { V3 color; float rough, open; V3 lean; } Side;
/// One tile from the three sides it is laid from: colour, roughness, openness, and what it adds to the way there.
static Side sides(const Laying *l, size_t i, V3 p, V3 w, float foot) {
    static const int across[3][2] = {{1, 2}, {0, 2}, {0, 1}};
    const RCoat *c = &AT(l->of->coats, i);
    const double *mean = c->mean.c;
    // A blade of grass seven times as long is a stick: of what grows the large reading has the tufts alone.
    float k = 1.f / (float)c->metres, least = c->dry > 0. ? SOFT : 0.f, wide = afar(foot * k), much = (float)c->far;
    Side o = {0};
    V3 tone = {{0.f, 0.f, 0.f}};
    for (int side = 0; side < 3; side++) {
        if (!(w.c[side] > 0.f)) continue;
        int a = across[side][0], b = across[side][1];
        const float sideways = (float)side, scale[3] = {1.f, 1.f / LARGER, 1.f / LARGEST}, off[3] = {sideways * 0.31f, sideways * 0.17f + 0.5f, sideways * 0.23f + 0.25f}, own[3] = {1.f, 1.f, much}, by_[3] = {1.f, 0.8f * wide, 0.9f * wide};
        TileAt t[3];
        // In the order they lean: a sum of floats goes by it.
        for (int j = 0; j < (much > 0.f ? 3 : 2); j++) {
            t[j] = laid_at(l->tiles[i], p.c[a] * k * scale[j] + off[j], p.c[b] * k * scale[j] + off[j] * 1.7f, mostf(foot * k * scale[j], scale[j] < 1.f ? least : 0.f));
            float g = w.c[side] * by_[j];
            o.lean.c[a] += t[j].c[3] * g * own[j];
            o.lean.c[b] += t[j].c[4] * g * own[j];
        }
        // The large one lightens and darkens the small one.
        float by = 1.f + (0.18f + 0.37f * wide) * light_of(&t[1], mean);
        for (int j = 0; j < 3; j++) o.color.c[j] += w.c[side] * t[0].c[j] * by;
        if (much > 0.f) for (int j = 0; j < 3; j++) tone.c[j] += w.c[side] * withinf(t[2].c[j] / mostf((float)mean[j], 0.01f), 0.35f, 1.8f);
        o.rough += w.c[side] * t[0].c[5];
        o.open += w.c[side] * (t[0].c[6] + (t[1].c[6] - t[0].c[6]) * 0.45f * wide);
    }
    if (much > 0.f) for (int j = 0; j < 3; j++) o.color.c[j] = o.color.c[j] * (1.f + 0.6f * much * wide * (tone.c[j] - 1.f));
    return o;
}
/// The first tile along the mesh's own UVs; `ways` are the ways they go.
static Side along_own(const Laying *l, V2 uv, const V3 ways[2], float foot) {
    const RCoat *c = &AT(l->of->coats, 0);
    float k = 1.f / (float)c->metres;
    TileAt near = laid_at(l->tiles[0], uv.c[0] * k, uv.c[1] * k, foot * k), far = laid_at(l->tiles[0], uv.c[0] * k / LARGER + 0.5f, uv.c[1] * k / LARGER + 0.3f, foot * k / LARGER);
    float by = 1.f + 0.4f * light_of(&far, c->mean.c);
    return (Side){v3(near.c[0] * by, near.c[1] * by, near.c[2] * by), near.c[5], near.c[6], add(mul(ways[0], near.c[3]), mul(ways[1], near.c[4]))};
}
static Side read_side(const Laying *l, size_t i, V3 p, V3 w, float foot, bool far) {
    if (!far) return sides(l, i, p, w, foot);
    const double *m = AT(l->of->coats, i).mean.c;
    return (Side){v3((float)m[0], (float)m[1], (float)m[2]), (float)m[3], AT(l->open, i), {{0.f, 0.f, 0.f}}};
}
static inline float stained(V3 p, float a, float wide, uint32_t seed) { return smooth(v3(p.c[0] / wide + a * 0.25f, p.c[1] / wide, p.c[2] / (wide * 16.f)), seed); }
/// How deep in its hollows a place is, by how open it lies.
static inline float hollow(float open) { return 0.5f - withinf((open - 0.55f) / 0.45f, 0.f, 1.f); }

static void lies(const void *of, V3 p, V3 n, const float marks[5], float foot, bool far, const V2 *uv, const V3 *ways, Lies *out) {
    const Laying *l = of;
    const RCover *c = l->of;
    const RCoat *base = &AT(c->coats, 0);
    uint32_t seed = c->seed;
    float a = wave(p, l->wide * 0.9f, seed + 1), b = wave(p, l->wide * 4.1f, seed + 2), d = wave(p, l->wide * 17.f, seed + 3);
    V3 w;
    for (int k = 0; k < 3; k++) { float x = n.c[k] * n.c[k]; w.c[k] = x * x; }
    float sum = w.c[0] + w.c[1] + w.c[2];
    for (int k = 0; k < 3; k++) { float x = w.c[k] / sum; w.c[k] = x < 0.04f ? 0.f : x; }
    sum = w.c[0] + w.c[1] + w.c[2];
    for (int k = 0; k < 3; k++) w.c[k] = w.c[k] / sum;
    Side first = uv && !far ? along_own(l, *uv, ways, foot) : read_side(l, 0, p, w, foot, far);
    float rough = first.rough, open = first.open;
    V3 lean = first.lean;
    // Less of the sky's light gets down into a cleft than onto a ridge: without it bark in the shade is one flat brown.
    V3 color = mul(first.color, 0.30f + 0.82f * open);
    // Where it is dry and where it is lush, in patches of ten metres and of a hundred.
    bool grows = false;
    for (size_t i = 0; i < c->coats.n; i++) grows |= c->coats.p[i].dry > 0.;
    float age = grows ? 0.45f * wave(p, l->wide * 47.f, seed + 4) + 0.40f * d + 0.28f * b + 0.10f * a : 0.f;
    color = aged(color, (float)base->dry, age);
    // Beds, each its own shade, bent a little.
    if (c->bands > 0.) {
        float bands = (float)c->bands, q = p.c[2] / (float)c->band + a * 0.10f + b * 0.45f;
        float s = smooth(v3(0.37f, 0.61f, q), seed + 11) * 1.3f + smooth(v3(0.13f, 0.7f, q * 3.1f), seed + 12) * 0.8f;
        float k = 1.f + bands * withinf(s, -1.f, 1.f) * 0.75f, warm = bands * smooth(v3(0.9f, 0.2f, q * 0.6f), seed + 13) * 0.35f;
        color = v3(color.c[0] * k * (1.f + warm), color.c[1] * k, color.c[2] * k * (1.f - warm));
    }
    // Each stone of a building is of its own shade.
    float own = marks[2] + marks[3] > 0.f ? 0.f : marks[4] - 0.5f, uneven = (float)c->uneven;
    color = mul(color, mostf(1.f + uneven * (0.18f * a + 0.38f * b + 0.42f * d + 0.9f * own), 0.15f));
    // What water left: long marks down what is steep, in some places and not in others.
    float steep = c->streaks > 0. ? 1.f - step(0.30f, 0.70f, fabsf(n.c[2])) : 0.f;
    if (steep > 0.f) {
        float streaks = (float)c->streaks, s = stained(p, a, l->wide * 0.55f, seed + 21) + 0.6f * stained(p, a, l->wide * 0.17f, seed + 22);
        float some = step(-0.35f, 0.35f, b * 0.6f + d * 0.7f + 0.1f), dark = step(0.05f, 0.62f, s) * some * steep * streaks;
        V3 to;
        for (int k = 0; k < 3; k++) to.c[k] = color.c[k] * leastf((float)c->stain.c[k] * 2.6f, 1.f);
        color = mixed(color, to, dark * 0.85f);
        rough -= 0.15f * dark;
        float pale = step(0.30f, 0.75f, stained(p, a, l->wide * 0.35f, seed + 23)) * step(0.0f, 0.5f, d - b * 0.5f) * steep * streaks;
        for (int k = 0; k < 3; k++) to.c[k] = leastf(color.c[k] * 1.5f + 0.05f, 0.8f);
        color = mixed(color, to, pale * 0.45f);
    }
    V3 worn;
    for (int k = 0; k < 3; k++) worn.c[k] = leastf(color.c[k] * 1.55f + 0.02f, 0.85f);
    color = mixed(color, worn, marks[0] * (float)c->wear * 0.7f);
    // Dirt is brown, not a shadow.
    static const float brown[3] = {0.70f, 0.76f, 0.83f};
    for (int k = 0; k < 3; k++) color.c[k] = color.c[k] * (1.f - brown[k] * marks[1] * (float)c->dirt);
    // What lies over it. A little of how it is broken near by counts for how it faces.
    V3 near = unit(add(n, mul(lean, 0.5f)));
    float up = n.c[2] * 0.6f + near.c[2] * 0.4f;
    for (size_t i = 1; i < c->coats.n; i++) {
        const RCoat *k = &c->coats.p[i];
        uint32_t own_seed = seed + (uint32_t)i;
        float ragged = (float)k->ragged, per = (float)k->patch;
        float t = step((float)least(k->up.c[0], k->up.c[1]), (float)most(k->up.c[0], k->up.c[1]), up + ragged * (0.10f * a + 0.12f * b));
        if (k->up.c[0] > k->up.c[1]) t = 1.f - t;
        t = leastf(t + (float)k->low * step(0.25f, 0.85f, marks[1] + 0.2f * a), 1.f);
        if (k->height.is) {
            double lo = k->height.v.c[0], hi = k->height.v.c[1];
            float z = p.c[2] + ragged * (float)within(fabs(hi - lo), 1., 30.) * 0.4f * (a * 0.5f + b);
            float s = step((float)least(lo, hi), (float)most(lo, hi) + 1e-3f, z);
            t *= lo > hi ? 1.f - s : s;
        }
        if (k->share < 1.) {
            float q = smooth(mul(p, 1.f / per), own_seed + 31) + 0.5f * smooth(mul(p, 3.1f / per), own_seed + 41);
            // Its edge is as ragged as what grows: clumps by the hand, not one line drawn round it.
            q = q + 0.42f * smooth(mul(p, 9.7f / per), own_seed + 51) + 0.30f * smooth(mul(p, 29.f / per), own_seed + 61);
            float cut = (0.5f - (float)k->share) * 1.3f;
            t *= step(cut - 0.30f, cut + 0.30f, q);
        }
        // No gravel lies on a bank as steep as stones roll down: there the earth it was cut into shows.
        const double much[2] = {k->bed * (double)step(0.60f, 0.80f, up + 0.08f * b), k->path};
        for (int j = 0; j < 2; j++) if (much[j] > 0. && marks[2 + j] > 0.f) t = mostf(t, (float)much[j] * step(0.30f, 0.62f, marks[2 + j] + 0.22f * a + 0.14f * b));
        if (t <= 0.004f) continue;
        // It fills what lies deep first.
        if (!far) t = step(0.30f, 0.70f, t + hollow(open) * 0.55f * (1.f - fabsf(2.f * t - 1.f)));
        if (t <= 0.004f) continue;
        Side o = read_side(l, i, p, w, foot, far);
        V3 over = mul(aged(o.color, (float)k->dry, age), mostf(1.f + uneven * (0.15f * a + 0.30f * b + 0.25f * d), 0.2f) * (0.70f + 0.30f * o.open));
        color = mixed(color, over, t);
        rough += (o.rough - rough) * t;
        lean = mixed(lean, o.lean, t);
    }
    if (c->wet.is) {
        float z = (float)c->wet.v, k = 1.f - step(z, z + 1.6f, p.c[2] + 0.8f * a);
        color = mul(color, 1.f - 0.5f * k);
        rough += (0.28f - rough) * 0.8f * k;
    }
    if (marks[2] > 0.f) {
        float k = step(0.35f, 0.95f, marks[2] + 0.15f * a);
        color = mul(color, 1.f - 0.45f * k);
        rough += (0.30f - rough) * 0.75f * k;
    }
    float smoothest = 0.12f, rain = c->rain.is ? (float)c->rain.v : 0.f;
    if (rain > 0.f) {
        // What faces the sky is wet through, and a wall down which it runs nearly so; what is rough drinks and darkens.
        float k = leastf(rain * 1.6f, 1.f) * step(-0.55f, 0.45f, n.c[2] + 0.25f * a);
        color = mul(color, 1.f - 0.52f * k * withinf(rough, 0.2f, 1.f));
        rough += (0.24f - rough) * 0.70f * k;
        // The film on it lies smoother than what it is on, and most where nothing runs off: light then lies in it as one long streak, and not
        // in crumbs.
        float level = step(0.90f, 0.985f, n.c[2]);
        lean = mul(lean, 1.f - (0.38f + 0.16f * level) * k);
        if (level > 0.f) {
            // It stands in the joints first, then in the hollows, then wide.
            float pool = 0.80f * wave(p, 2.7f, seed + 71) + 0.35f * wave(p, 0.75f, seed + 72);
            float water = step(0.f, 0.055f, pool + 0.62f * hollow(open) + 0.5f * marks[1] + 1.5f * (rain - 0.93f)) * level;
            if (water > 0.f) {
                color = mul(color, 1.f - 0.45f * water);
                rough += (0.035f - rough) * water;
                lean = mixed(lean, ringed(p, seed), water);
                smoothest = 0.12f - 0.09f * water;
            }
        }
    }
    for (int k = 0; k < 3; k++) out->color.c[k] = withinf(color.c[k], 0.002f, 0.92f);
    out->rough = withinf(rough, smoothest, 1.f);
    out->ns = far ? n : unit(add(n, lean));
}
Cover *laid_cover(Mem *mem, const RCover *of, const Tile *const *tiles, size_t n) {
    size_t cap = 0, one = 0;
    Laying *l = mem_grow(mem, NULL, &cap, 1, sizeof *l);
    Cover *c = mem_grow(mem, NULL, &one, 1, sizeof *c);
    *l = (Laying){.of = of, .tiles = tiles, .wide = (float)AT(of->coats, 0).metres};
    for (size_t i = 0; i < n; i++) PUSH(mem, l->open, (float)AT(tiles[i]->px[tiles[i]->levels - 1], 0).c[6] / 255.f);
    *c = (Cover){l, of->along, lies};
    return c;
}

GpuTile laid_tile_told(Mem *mem, const Tile *t) {
    LIST(const uint8_t *, Sides);
    Sides px = {0};
    for (size_t i = 0; i < t->levels; i++) {
        const TileDots *is = &SPOT(t->px, i);
        TileDots whole_ = {0};
        if (SPOT(t->tight, i)[0].bits) {
            SIZED(mem, whole_, t->side[i] * t->side[i]);
            for (size_t k = 0; k < whole_.n; k++) whole_.p[k] = dot_at(t, i, k % t->side[i], k / t->side[i]);
            is = &whole_;
        }
        PUSH(mem, px, is->p[0].c);
    }
    return (GpuTile){t->levels, t->side, px.p};
}
bool laid_cover_told(Mem *mem, const Cover *c, GpuCover *out) {
    if (c->lies != lies) return false;
    const Laying *l = c->of;
    const RCover *r = l->of;
    LIST(GpuCoat, Coats);
    Coats coats = {0};
    for (size_t i = 0; i < l->open.n; i++) {
        const RCoat *k = &AT(r->coats, i);
        GpuCoat a = {.tile = laid_tile_told(mem, l->tiles[i]), .high = k->height.is, .metres = k->metres, .up = {k->up.c[0], k->up.c[1]}, .share = k->share, .patch = k->patch, .ragged = k->ragged, .low = k->low, .bed = k->bed, .path = k->path, .dry = k->dry, .far = k->far, .open = AT(l->open, i)};
        if (a.high) memcpy(a.height, k->height.v.c, sizeof a.height);
        memcpy(a.mean, k->mean.c, sizeof a.mean);
        PUSH(mem, coats, a);
    }
    *out = (GpuCover){.seed = r->seed, .along = r->along, .is_wet = r->wet.is, .wide = l->wide, .bands = r->bands, .band = r->band, .streaks = r->streaks, .uneven = r->uneven, .wear = r->wear, .dirt = r->dirt,
        .wet = r->wet.is ? r->wet.v : 0., .stain = {r->stain.c[0], r->stain.c[1], r->stain.c[2]}, .rain = r->rain.is ? r->rain.v : 0., .coats = coats.p, .n = coats.n};
    return true;
}
