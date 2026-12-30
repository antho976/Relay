#include "stuff/grain.h"

#define N ((size_t)PLOT)

int grain_number(const char *name) {
    if (!strcmp(name, "none")) return 0;
    for (int i = 0; i < GRAIN_TILES; i++) if (!strcmp(grain_tiles[i].name, name)) return i + 1;
    return -1;
}

static uint8_t byte(float x, float by) { return (uint8_t)fwithin(128.5f + x * by, 1.f, 255.f); }

/// Each half as large behind the first, down to one pixel, in the room that `to` has for them.
/// One half the size of the other. A plain mean of four keeps threads finer than its pixels as threads of another width: 44 of them in 64 pixels
/// were ribs of twice their size. This one, twelve pixels wide (Lanczos), lets them go.
static void halved(const Rgba *from, size_t n, Rgba *to) {
    static const float much[6] = {0.446385f, 0.135505f, -0.066637f, -0.033999f, 0.015056f, 0.003689f};
    const size_t half = n / 2;
    Mem own;
    mem_open(&own);
    typedef struct { float c[4]; } Four;
    Four *rows = NULL;
    size_t cap = 0;
    rows = mem_grow(&own, NULL, &cap, half * n, sizeof *rows);
    for (size_t y = 0; y < n; y++) for (size_t x = 0; x < half; x++) for (int c = 0; c < 4; c++) {
        float sum = 0.f;
        for (size_t k = 0; k < 6; k++) sum += much[k] * (float)(from[y * n + (x * 2 + 1 + k) % n].c[c] + from[y * n + (x * 2 + n * 6 - k) % n].c[c]);
        rows[y * half + x].c[c] = sum;
    }
    for (size_t y = 0; y < half; y++) for (size_t x = 0; x < half; x++) for (int c = 0; c < 4; c++) {
        float sum = 0.f;
        for (size_t k = 0; k < 6; k++) sum += much[k] * (rows[(y * 2 + 1 + k) % n * half + x].c[c] + rows[(y * 2 + n * 6 - k) % n * half + x].c[c]);
        to[y * half + x].c[c] = (uint8_t)fwithin(sum + 0.5f, 0.f, 255.f);
    }
    mem_close(&own);
}
/// The tiles from before `halved` keep the copies they had: what is painted with them stays as it was.
static void copied(GrainDrawn *d, Rgba *to, bool old) {
    d->copies[0] = to;
    size_t n = N;
    for (int k = 1; k < GRAIN_COPIES; k++) {
        const Rgba *from = to;
        to += n * n;
        size_t half = n / 2;
        if (!old) halved(from, n, to);
        else for (size_t y = 0; y < half; y++) for (size_t x = 0; x < half; x++) for (int c = 0; c < 4; c++) {
            const Rgba *q = from + y * 2 * n + x * 2;
            to[y * half + x].c[c] = (uint8_t)((float)((unsigned)q[0].c[c] + q[1].c[c] + q[n].c[c] + q[n + 1].c[c]) / 4.f + 0.5f);
        }
        d->copies[k] = to;
        n = half;
    }
    double first = 0.;
    for (int k = 0; k < GRAIN_COPIES; k++) {
        double sum = 0.;
        const size_t all = (N >> k) * (N >> k);
        for (size_t i = 0; i < all; i++) for (int c = 0; c < 2; c++) { const double x = ((double)d->copies[k][i].c[c] - 128.) / 127.; sum += x * x; }
        if (!k) first = sum / (double)all;
        d->lost[k] = (float)most(first - sum / (double)all, 0.);
    }
}
GrainDrawn grain_given(Mem *m, const Rgba *px, const float size[2]) {
    GrainDrawn d = {.size = {size[0], size[1]}};
    Rgba *to = NULL;
    size_t cap = 0;
    to = mem_grow(m, NULL, &cap, (PLOT_ALL * 4 - 1) / 3, sizeof *to);
    copy(to, px, PLOT_ALL * sizeof *px);
    copied(&d, to, false);
    return d;
}

GrainDrawn grain_draw(Mem *m, uint32_t number) {
    if (!number || number > GRAIN_TILES) give_up("no such fine tile");
    const GrainTile *t = &grain_tiles[number - 1];
    GrainDrawn d = {.size = {t->size[0] * MM, t->size[1] * MM}};
    Mem own;
    mem_open(&own);
    Plot p = plot_new(&own, d.size[0], d.size[1], 7919u * number);
    t->draw(&p);
    // Nothing broader than an eighth of it stays, or a wall of them would show their edges as a pattern.
    float broad = fleast(d.size[0], d.size[1]) / 8.f, *planes[3] = {p.h, p.tone, p.rough};
    for (int k = 0; k < 3; k++) plot_fine(&p, planes[k], broad);
    // As much over the middle as under it, so that from afar it changes nothing.
    for (int k = 1; k < 3; k++) for (int again = 0; again < 3; again++) {
        double sum = 0.;
        for (size_t i = 0; i < PLOT_ALL; i++) sum += (double)fwithin(planes[k][i], -0.49f, 0.49f);
        float mid = (float)(sum / (double)PLOT_ALL);
        for (size_t i = 0; i < PLOT_ALL; i++) planes[k][i] -= mid;
    }
    float px[2] = {p.along / 512.f, p.across / 512.f}, *lean[2] = {plot_plane(&own), plot_plane(&own)};
    double all[2] = {0., 0.};
    for (size_t i = 0; i < PLOT_ALL; i++) {
        size_t x = i % N, y = i / N;
        float a = (p.h[y * N + (x + N - 1) % N] - p.h[y * N + (x + 1) % N]) / (2.f * px[0]), b = (p.h[(y + 1) % N * N + x] - p.h[(y + N - 1) % N * N + x]) / (2.f * px[1]);
        float l = sqrtf(1.f + a * a + b * b);
        lean[0][i] = a / l;
        lean[1][i] = b / l;
        all[0] += (double)lean[0][i];
        all[1] += (double)lean[1][i];
    }
    // Steep one way and gentle the other, it would lean as a whole.
    float whole[2] = {(float)(all[0] / (double)PLOT_ALL), (float)(all[1] / (double)PLOT_ALL)};
    Rgba *to = NULL;
    size_t cap = 0;
    to = mem_grow(m, NULL, &cap, (PLOT_ALL * 4 - 1) / 3, sizeof *to);
    for (size_t i = 0; i < PLOT_ALL; i++) to[i] = (Rgba){{byte(lean[0][i] - whole[0], 127.f), byte(lean[1][i] - whole[1], 127.f), byte(p.tone[i], 256.f), byte(p.rough[i], 256.f)}};
    mem_close(&own);
    copied(&d, to, number <= GRAIN_FIRST);
    return d;
}

void grain_open(GrainShelf *s) {
    memset(s, 0, sizeof *s);
    if (pthread_mutex_init(&s->lock, NULL)) give_up("no lock to be had");
    mem_open(&s->mem);
}
void grain_close(GrainShelf *s) {
    mem_close(&s->mem);
    pthread_mutex_destroy(&s->lock);
}

typedef struct { GrainShelf *s; uint32_t which[GRAIN_TILES]; } Drawing;
static void draw_some(void *of, size_t from, size_t to) {
    Drawing *d = of;
    for (size_t i = from; i < to; i++) d->s->tiles[d->which[i] - 1] = grain_draw(&d->s->mem, d->which[i]);
}
void grain_ready(GrainShelf *s, uint64_t which, unsigned threads) {
    Drawing d = {.s = s};
    size_t n = 0;
    pthread_mutex_lock(&s->lock);
    for (uint32_t k = 1; k <= GRAIN_TILES; k++) if (which >> k & 1 && !s->tiles[k - 1].copies[0]) d.which[n++] = k;
    share(n, 1, threads, draw_some, &d);
    pthread_mutex_unlock(&s->lock);
}
const GrainDrawn *grain_drawn(GrainShelf *s, uint32_t number) {
    if (!number || number > GRAIN_TILES) return NULL;
    grain_ready(s, 1ull << number, 1);
    return &s->tiles[number - 1];
}

static bool written(Mem *m, const Rgba *px, size_t side, const char *text, Bytes *out, Wrong *w) {
    PngAsk ask = {.wide = (uint32_t)side, .high = (uint32_t)side, .kind = PNG_RGBA, .bits = 8, .how = PNG_QUICK, .key = text ? "relay_grain" : NULL, .text = text};
    return png_write(m, &ask, px, side * side * 4, out, w);
}
bool grain_png(Mem *m, const GrainDrawn *d, Bytes *out, Wrong *w) { return written(m, d->copies[0], N, NULL, out, w); }

/// A pixel of the `k`th copy, between its four nearest, all round 0.
static void pixel(const GrainDrawn *d, int k, V2 p, float out[4]) {
    size_t n = N >> k;
    const Rgba *c = d->copies[k];
    float x = (p.c[0] - floorf(p.c[0])) * (float)n - 0.5f, y = (p.c[1] - floorf(p.c[1])) * (float)n - 0.5f, i = floorf(x), j = floorf(y), u = x - i, v = y - j;
#define Q(a, b) c[(size_t)rest(plus(to_i32(j), b), (int32_t)n) * n + (size_t)rest(plus(to_i32(i), a), (int32_t)n)]
    Rgba q[4] = {Q(0, 0), Q(1, 0), Q(0, 1), Q(1, 1)};
#undef Q
    float m[4];
    for (int l = 0; l < 4; l++) m[l] = ((float)q[0].c[l] * (1.f - u) + (float)q[1].c[l] * u) * (1.f - v) + ((float)q[2].c[l] * (1.f - u) + (float)q[3].c[l] * u) * v - 128.f;
    out[0] = m[0] / 127.f;
    out[1] = -m[1] / 127.f;
    out[2] = m[2] / 256.f;
    out[3] = m[3] / 256.f;
}
/// What it adds at a place, in tiles, seen by a pixel `wide` metres across.
static void seen_at(const GrainDrawn *d, V2 p, float wide, float out[4], float *lost) {
    float px = sqrtf(d->size[0] * d->size[1]) / 512.f, small = at_most(log2f(at_least(wide / px, 1.f)), 9.f), t = small - truncf(small), b[4];
    int k = (int)small;
    *lost = d->lost[k] + (d->lost[k + 1 < GRAIN_COPIES ? k + 1 : GRAIN_COPIES - 1] - d->lost[k]) * t;
    pixel(d, k, p, out);
    if (t < 0.02f) return;
    pixel(d, k + 1 < GRAIN_COPIES ? k + 1 : GRAIN_COPIES - 1, p, b);
    for (int i = 0; i < 4; i++) out[i] = out[i] + (b[i] - out[i]) * t;
}

float grain_share(const GrainFine *f, uint8_t of) { return f->near * ((1.f - f->over) * (f->is[0] == of ? 1.f : 0.f) + f->over * (f->is[1] == of ? 1.f : 0.f)); }

/// The set's picture as its four bytes a pixel.
static bool pixels(Mem *m, const void *png, size_t n, Png *out) {
    Wrong w;
    return png_read(m, png, n, false, out, &w) && out->kind == PNG_RGBA && out->bits == 8 && out->wide == out->high;
}
bool grain_read(Mem *m, const void *png, size_t n, const float size[2], GrainDrawn *out) {
    Png p;
    Mem own;
    mem_open(&own);
    const bool ok = pixels(&own, png, n, &p) && p.wide == N;
    if (ok) *out = grain_given(m, (const Rgba *)(const void *)p.px.p, size);
    mem_close(&own);
    return ok;
}
bool grain_laid(Mem *m, GrainShelf *s, const void *png, size_t n, float metres, float strength, unsigned threads, GrainLaid *out) {
    Png p;
    Mem own;
    mem_open(&own);
    if (!pixels(&own, png, n, &p)) { mem_close(&own); return false; }
    *out = (GrainLaid){.side = p.wide, .metres = metres, .strength = strength};
    SIZED(m, out->px, p.px.n / 4);
    copy(out->px.p, p.px.p, out->px.n * 4);
    mem_close(&own);
    uint64_t used = 0;
    for (size_t i = 0; i < out->px.n; i++) used |= 1ull << (out->px.p[i].c[0] & 63) | 1ull << (out->px.p[i].c[1] & 63);
    grain_ready(s, used & ~1ull, threads);
    for (uint32_t k = 1; k <= GRAIN_TILES; k++) if (used >> k & 1) out->tiles[k] = &s->tiles[k - 1];
    return true;
}
void grain_owned(GrainLaid *l, int which, GrainDrawn d) { SPOT(l->own, which) = d; l->tiles[GRAIN_OWN + which] = &l->own[which]; }

/// Where what is under a coat is looked for, in pixels.
static const int32_t beside[17][2] = {{0, 0}, {5, 0}, {-5, 0}, {0, 5}, {0, -5}, {14, 14}, {-14, 14}, {14, -14}, {-14, -14}, {40, 0}, {-40, 0}, {0, 40}, {0, -40}, {80, 80}, {-80, 80}, {80, -80}, {-80, -80}};
static size_t pixel_of(float x, size_t side) { size_t i = place((double)x); return i < side - 1 ? i : side - 1; }

uint8_t grain_number_at(const GrainLaid *l, V2 uv, uint64_t coats) {
    float side = (float)l->side;
    int32_t x = (int32_t)pixel_of((uv.c[0] - floorf(uv.c[0])) * side, l->side), y = (int32_t)pixel_of((uv.c[1] - floorf(uv.c[1])) * side, l->side), n = (int32_t)l->side;
    for (int k = 0; k < 17; k++) {
        Rgba p = AT(l->px, (size_t)rest(y + beside[k][1], n) * l->side + (size_t)rest(x + beside[k][0], n));
        int first = p.c[3] >= 128 ? 0 : 1;
        for (int i = 0; i < 2; i++) { uint8_t t = p.c[first ^ i] & 63; if (t > 0 && !(coats >> t & 1)) return t; }
    }
    return 0;
}

bool grain_at(const GrainLaid *l, V2 uv, const V2 *by, float wide, GrainFine *out) {
    // Fades where a pixel holds more than a tile can show.
    float seen = fwithin((GRAIN_LOST - wide) / (GRAIN_LOST * 0.5f), 0.f, 1.f), much = l->strength * seen;
    if ((much <= 0.f && !l->rests) || (l->second && !by)) return false;
    float n = (float)l->side, x = (uv.c[0] - floorf(uv.c[0])) * n, y = (uv.c[1] - floorf(uv.c[1])) * n;
    Rgba p = AT(l->px, pixel_of(y, l->side) * l->side + pixel_of(x, l->side));
    uint8_t one = p.c[0] & 63, two = p.c[1] & 63;
    if (!(one | two)) return false;
    // How much of the second lies over the first: softly, between the pixels.
    x -= 0.5f;
    y -= 0.5f;
    float i = floorf(x), j = floorf(y), u = x - i, v = y - j;
    int32_t side = (int32_t)l->side;
#define Q(a, b) (float)AT(l->px, (size_t)rest(plus(to_i32(j), b), side) * l->side + (size_t)rest(plus(to_i32(i), a), side)).c[3]
    float a = (Q(0, 0) * (1.f - u) + Q(1, 0) * u) * (1.f - v) + (Q(0, 1) * (1.f - u) + Q(1, 1) * u) * v;
#undef Q
    float over = fwithin((255.f - a) / 254.f, 0.f, 1.f);
    // Metres on the surface, turned the way the grain runs.
    float step = (float)(p.c[0] >> 6 << 2 | p.c[1] >> 6), fine = l->rests ? wide * .5f : wide, size = l->metres / exp2f((step - 8.f) / 4.f), angle = (float)p.c[2] / 254.f * 3.14159265358979323846f;
    float s = sinf(angle), c = cosf(angle), mx = (l->second ? by->c[0] : uv.c[0]) * size, my = (l->second ? by->c[1] : uv.c[1]) * size, at[2] = {mx * c + my * s, my * c - mx * s};
    float of[2][4] = {{0.f}, {0.f}}, g[4], lost[2] = {0.f, 0.f};
    const GrainDrawn *t = over < 0.996f ? l->tiles[one] : NULL, *q = over > 0.004f ? l->tiles[two] : NULL;
    if (t) seen_at(t, (V2){{at[0] / t->size[0], at[1] / t->size[1]}}, fine, of[0], &lost[0]);
    if (q) seen_at(q, (V2){{at[0] / q->size[0], at[1] / q->size[1]}}, fine, of[1], &lost[1]);
    for (int k = 0; k < 4; k++) g[k] = (of[0][k] + (of[1][k] - of[0][k]) * over) * much;
    // Back into the picture's frame; its rows go down, and green goes up.
    *out = (GrainFine){{g[0] * c - g[1] * s, -(g[0] * s + g[1] * c)}, 1.f + 2.f * g[2], g[3], {one, two}, over, seen, 0.f};
    if (l->rests) {
        // Of all it leans by, what is not drawn here: what the smaller copy lost, and the rest where it fades.
        const float all[2] = {t ? t->lost[GRAIN_COPIES - 1] : 0.f, q ? q->lost[GRAIN_COPIES - 1] : 0.f};
        float rest_[2];
        for (int k = 0; k < 2; k++) rest_[k] = all[k] - seen * seen * (all[k] - lost[k]);
        out->spread = l->strength * l->strength * (rest_[0] + (rest_[1] - rest_[0]) * over);
    }
    return true;
}

uint32_t grain_library_of(const void *png, size_t n) {
    Png p;
    Mem own;
    uint32_t is = GRAIN_OLDER;
    mem_open(&own);
    if (pixels(&own, png, n, &p)) for (size_t i = 0; i + 3 < p.px.n; i += 4) if ((p.px.p[i] & 63) > GRAIN_FIRST || (p.px.p[i + 1] & 63) > GRAIN_FIRST) { is = GRAIN_LIBRARY; break; }
    mem_close(&own);
    return is;
}
void grain_words(JsonOut *o, float metres, float strength, uint32_t library) {
    json_open(o, '{');
    json_key(o, "metres");
    json_real(o, round((double)metres * 1e5) / 1e5);
    json_key(o, "strength");
    json_real(o, round((double)strength * 1e3) / 1e3);
    json_key(o, "library");
    json_whole(o, library);
    json_close(o, '}');
}
bool grain_file(Mem *m, const void *png, size_t n, float metres, float strength, Bytes *out, Wrong *w) {
    Png p;
    if (!pixels(m, png, n, &p)) { bytes_put(m, out, png, n); return true; }
    JsonOut o = json_out(m, false);
    grain_words(&o, metres, strength, grain_library_of(png, n));
    PUSH(m, o.to, 0);
    return written(m, (const Rgba *)p.px.p, p.wide, (const char *)o.to.p, out, w);
}

// ---- as files, for a game

void grain_array(Mem *m, GrainShelf *s, unsigned threads, Bytes *out) {
    grain_ready(s, ~1ull, threads);
    bytes_put(m, out, "DDS ", 4);
    // Its own size, what is said, height, width, bytes a row, depth, copies; eleven words of nothing. Then a format of the newer
    // header; a texture with copies; then that header: RGBA8, flat, no flags, how many.
    static const uint32_t words[] = {124, 0x2100f, PLOT, PLOT, PLOT * 4, 0, GRAIN_COPIES, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 4, 0x30315844, 0, 0, 0, 0, 0, 0x401008, 0, 0, 0, 0, 28, 3, 0, GRAIN_TILES, 0};
    for (size_t i = 0; i < sizeof words / sizeof *words; i++) bytes_u32(m, out, words[i]);
    for (int t = 0; t < GRAIN_TILES; t++) for (int k = 0; k < GRAIN_COPIES; k++) bytes_put(m, out, s->tiles[t].copies[k], (N >> k) * (N >> k) * 4);
}
void grain_png_name(size_t number, char to[64]) {
    if (!number || number > GRAIN_TILES) give_up("no such fine tile");
    const char *name = grain_tiles[number - 1].name;
    memcpy(to, "T_ArtGrain_", 11);
    to[11] = (char)('0' + number / 10);
    to[12] = (char)('0' + number % 10);
    to[13] = '_';
    size_t n = strlen(name);
    memcpy(to + 14, name, n);
    memcpy(to + 14 + n, ".png", 5);
}
void grain_list(Mem *m, GrainShelf *shelf, Bytes *out) {
    JsonOut o = json_out(m, true);
    json_open(&o, '{');
    json_key(&o, "library"); json_whole(&o, GRAIN_LIBRARY);
    json_key(&o, "side"); json_whole(&o, PLOT);
    json_key(&o, "lost"); json_real32(&o, GRAIN_LOST);
    json_key(&o, "file"); json_say(&o, "T_ArtGrain.dds");
    json_key(&o, "none"); json_say(&o, "T_ArtGrain_None.png");
    json_key(&o, "tiles");
    json_open(&o, '[');
    for (size_t i = 0; i < GRAIN_TILES; i++) {
        json_open(&o, '{');
        json_key(&o, "number"); json_whole(&o, i + 1);
        json_key(&o, "name"); json_say(&o, grain_tiles[i].name);
        json_key(&o, "metres");
        json_open(&o, '[');
        for (int k = 0; k < 2; k++) json_real(&o, round((double)grain_tiles[i].size[k]) / 1000.);
        json_close(&o, ']');
        // How much it leans by in all, for who makes a surface rougher by it where it is too far off to be seen.
        const GrainDrawn *d = grain_drawn(shelf, (uint32_t)i + 1);
        json_key(&o, "leans"); json_real(&o, round((d ? (double)d->lost[GRAIN_COPIES - 1] : 0.) * 1e5) / 1e5);
        json_close(&o, '}');
    }
    json_close(&o, ']');
    json_close(&o, '}');
    *out = o.to;
}
