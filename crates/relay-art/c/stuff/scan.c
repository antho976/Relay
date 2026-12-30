#include "stuff/scan.h"
#include "base/eight.h"
#include "mesh/mesh.h"
#include <string.h>
#include "src/webp/decode.h"

#define TAU 6.28318530717958647692528676655900577f
enum { KEEP = 4, SCANS = 16, LEVELS = 16 };        // made ones that are kept; no more than so many in the file; sizes of one

typedef struct { const char *word; size_t len; float metres, rough; V3 mean; const unsigned char *files[3]; size_t bytes[3]; } Packed;
/// One size of it: colour in linear light with the roughness, and metres it stands out.
typedef struct { float c[4]; } Four;
/// The largest has its colours as they are in the file, `raw`, red, green, blue and the roughness: as light they are four times as long, and
/// are worked out where they are read. The others have them as light.
typedef struct { size_t side; const Rgba *raw; Four *at; float *high; } Level;
/// `light`: what each step of a colour is as light. `mud`: see `four`.
struct ScanMade { float metres; V3 mean; float light[256], usual; bool mud; size_t n; Level levels[LEVELS]; };
typedef enum { NOT_YET, MAKING, READY } State;
typedef struct { State state; unsigned held; uint64_t used; Mem mem; ScanMade made; } Slot;
struct ScanShelf { pthread_mutex_t lock; pthread_cond_t done; uint64_t clock; Slot slots[SCANS]; };

/// Reads the list of what is packed, from the front to the `number`th; false when there are not so many.
static bool packed(int number, Packed *out) {
    const unsigned char *p = stuff_ground.p, *end = p + stuff_ground.n;
    uint32_t many, len;
#define TAKE(n) ({ size_t n_ = (n); if (n_ > (size_t)(end - p)) give_up("the scans in the program are cut short"); const unsigned char *at_ = p; p += n_; at_; })
    TAKE(8);
    memcpy(&many, TAKE(4), 4);
    if (number < 0 || (uint32_t)number >= many || number >= SCANS) return false;
    for (int i = 0; i <= number; i++) {
        float k[5];
        out->len = *TAKE(1);
        out->word = (const char *)TAKE(out->len);
        memcpy(k, TAKE(sizeof k), sizeof k);
        out->metres = k[0];
        out->mean = v3(k[1], k[2], k[3]);
        out->rough = k[4];
        for (int f = 0; f < 3; f++) {
            memcpy(&len, TAKE(4), 4);
            out->bytes[f] = len;
            out->files[f] = TAKE(len);
        }
    }
#undef TAKE
    return true;
}
int scan_number(const char *word) {
    Packed p;
    for (int i = 0; packed(i, &p); i++) if (p.len == strlen(word) && !memcmp(p.word, word, p.len)) return i;
    return -1;
}
double scan_metres(int number) { Packed p; return packed(number, &p) ? (double)p.metres : 0.; }
double scan_rough(int number) { Packed p; return packed(number, &p) ? (double)p.rough : 0.85; }

ScanPicture scan_picture(Mem *m, const unsigned char *file, size_t n) {
    WebPBitstreamFeatures is;
    if (WebPGetFeatures(file, n, &is) != VP8_STATUS_OK || is.width <= 0 || is.height <= 0) give_up("a picture in the program that is none");
    ScanPicture out = {.wide = (size_t)is.width, .high = (size_t)is.height, .channels = is.has_alpha ? 4 : 3};
    size_t row = out.wide * out.channels;
    SIZED(m, out.px, row * out.high);
    if (!(is.has_alpha ? WebPDecodeRGBAInto : WebPDecodeRGBInto)(file, n, out.px.p, out.px.n, (int)row)) give_up("a picture in the program that is not whole");
    return out;
}

static float bright(V3 c) { return 0.2126f * c.c[0] + 0.7152f * c.c[1] + 0.0722f * c.c[2]; }

static inline Four four(const ScanMade *s, const Level *l, size_t i) {
    if (!l->raw) return l->at[i];
    const uint8_t *q = l->raw[i].c;
    const V3 c = v3(s->light[q[0]], s->light[q[1]], s->light[q[2]]);
    // The scan of mud says one roughness for wet earth and dry: it shines where it is wet, which is where it is dark.
    const float wet = s->mud ? 0.10f * (1.f - at_most(bright(c) / s->usual, 1.6f)) : 0.f;
    return (Four){{c.c[0], c.c[1], c.c[2], (float)q[3] / 255.f - wet}};
}

// ---- the height whose slopes are nearest to those pressed (Frankot and Chellappa): both slopes go through one transform as the two
//      halves of a complex number

/// The first `bits` bits of `i` the other way round.
static size_t backward(size_t i, unsigned bits) {
    size_t o = 0;
    for (unsigned b = 0; b < bits; b++) o |= (i >> b & 1) << (bits - 1 - b);
    return o;
}
/// `turn`: of the steps of each length one after another, from two on. `swap`: the pairs of places that change over first.
typedef struct { V2 *f, *to; const V2 *turn; const Edge *swap; size_t swaps, side; } Rows;
HOT void scan_waves_body(const Rows *w, V2 *r) {
    const size_t side = w->side;
    for (size_t i = 0; i < w->swaps; i++) { const uint32_t *v = w->swap[i].v; V2 a = r[v[0]]; r[v[0]] = r[v[1]]; r[v[1]] = a; }
    const V2 *turn = w->turn;
    for (size_t n = 2; n <= side; turn += n / 2, n *= 2) for (size_t g = 0; g < side; g += n) {
        V2 *a = r + g, *b = a + n / 2;
        if (n < 8) {
            for (size_t k = 0; k < n / 2; k++) {
                V2 t = turn[k], p = a[k], q = b[k];
                float x = q.c[0] * t.c[0] - q.c[1] * t.c[1], y = q.c[0] * t.c[1] + q.c[1] * t.c[0];
                b[k] = (V2){{p.c[0] - x, p.c[1] - y}};
                a[k] = (V2){{p.c[0] + x, p.c[1] + y}};
            }
            continue;
        }
        // Four at once, each by the same sums.
        for (size_t k = 0; k < n / 2; k += 4) {
            F8 t, p, q;
            memcpy(&t, turn + k, sizeof t); memcpy(&p, a + k, sizeof p); memcpy(&q, b + k, sizeof q);
            const F8 on = __builtin_shufflevector(t, t, 0, 0, 2, 2, 4, 4, 6, 6), up = __builtin_shufflevector(t, t, 1, 1, 3, 3, 5, 5, 7, 7), over = __builtin_shufflevector(q, q, 1, 0, 3, 2, 5, 4, 7, 6);
            const U8 less = {1u << 31, 0, 1u << 31, 0, 1u << 31, 0, 1u << 31, 0};
            const F8 x = q * on + (F8)((U8)(over * up) ^ less), lo = p - x, hi = p + x;
            memcpy(b + k, &lo, sizeof lo);
            memcpy(a + k, &hi, sizeof hi);
        }
    }
}
TWICE(scan_waves, (const Rows *w, V2 *r), (w, r))
static void rows(void *of, size_t from, size_t to) { Rows *w = of; for (size_t y = from; y < to; y++) scan_waves(w, w->f + y * w->side); }
static void turned(void *of, size_t from, size_t to) {
    Rows *w = of;
    for (size_t x0 = 0; x0 < w->side; x0 += 32) for (size_t y = from; y < to; y++) for (size_t x = x0; x < x0 + 32 && x < w->side; x++) w->to[y * w->side + x] = w->f[x * w->side + y];
}
static void both(Rows *w, unsigned threads) {
    for (int k = 0; k < 2; k++) {
        share(w->side, 64, threads, rows, w);
        share(w->side, 32, threads, turned, w);
        V2 *f = w->f;
        w->f = w->to;
        w->to = f;
    }
}
typedef struct { const V2 *f; V2 *h; float *k; size_t side; } Heights;
static float wave(size_t k, size_t side) { return TAU * (k > side / 2 ? (float)k - (float)side : (float)k) / (float)side; }
/// What a wave of so many turns across and down is taken by; those of as many the other way are of the same.
static void much(void *of, size_t from, size_t to) {
    Heights *w = of;
    const size_t side = w->side, half = side / 2 + 1;
    for (size_t y = from; y < to; y++) for (size_t x = 0; x < half; x++) {
        float u = wave(x, side), v = wave(y, side), d = u * u + v * v;
        // A slope read off two neighbours loses the finest: that much is given back.
        float r = at_most(sqrtf(d), 2.2f);
        w->k[y * half + x] = d == 0.f ? 0.f : at_most(r / sinf(r), 1.5f) / d;
    }
}
static void heights(void *of, size_t from, size_t to) {
    Heights *w = of;
    size_t side = w->side, half = side / 2 + 1;
    for (size_t y = from; y < to; y++) for (size_t x = 0; x < side; x++) {
        size_t i = y * side + x, j = (side - y) % side * side + (side - x) % side;
        float u = wave(x, side), v = wave(y, side), d = u * u + v * v;
        w->h[i] = (V2){{0.f, 0.f}};
        if (d == 0.f) continue;
        float a0 = w->f[i].c[0], a1 = w->f[i].c[1], b0 = w->f[j].c[0], b1 = -w->f[j].c[1];
        // Of the slope to the right, and of the one down.
        float p0 = (a0 + b0) / 2.f, p1 = (a1 + b1) / 2.f, q0 = (a1 - b1) / 2.f, q1 = (b0 - a0) / 2.f;
        float k = w->k[(y < half ? y : side - y) * half + (x < half ? x : side - x)];
        // Back again goes by the same way: the other way round of a transform is that of the number turned over.
        w->h[i] = (V2){{(p1 * u + q1 * v) * k, -(-(p0 * u + q0 * v) * k)}};
    }
}
static void risen(Mem *m, V2 *f, V2 *spare, size_t side, unsigned threads, float *out) {
    size_t cap = 0;
    V2s turn = {0};
    Edges swap = {0};
    SIZED(m, turn, side);
    for (size_t n = side, step = 1; n >= 2; n /= 2, step *= 2) for (size_t k = 0; k < n / 2; k++) {
        const float a = -TAU * (float)k / (float)side;
        AT(turn, n / 2 - 1 + k) = step == 1 ? (V2){{cosf(a), sinf(a)}} : AT(turn, side / 2 - 1 + k * step);
    }
    for (size_t i = 0; i < side; i++) { size_t j = backward(i, (unsigned)__builtin_ctzll(side)); if (i < j) PUSH(m, swap, ((Edge){{(uint32_t)i, (uint32_t)j}})); }
    Rows w = {f, spare, turn.p, swap.p, swap.n, side};
    both(&w, threads);
    Heights h = {w.f, w.to, mem_grow(m, NULL, &cap, (side / 2 + 1) * (side / 2 + 1), sizeof(float)), side};
    share(side / 2 + 1, 16, threads, much, &h);
    share(side, 16, threads, heights, &h);
    V2 *had = w.f;
    w.f = w.to;
    w.to = had;
    both(&w, threads);
    float all = (float)(side * side);
    for (size_t i = 0; i < side * side; i++) out[i] = w.f[i].c[0] / all;
}

typedef struct { const Packed *p; Mem *m; ScanPicture pic[3]; } Reading;
static void read_some(void *of, size_t from, size_t to) { Reading *r = of; for (size_t i = from; i < to; i++) r->pic[i] = scan_picture(r->m, r->p->files[i], r->p->bytes[i]); }

typedef struct { const Reading *r; float steep[256], px; V2 *slopes; Rgba *at; } First;
static void first(void *of, size_t from, size_t to) {
    First *w = of;
    const ScanPicture *color = &w->r->pic[0], *lean = &w->r->pic[1], *rough = &w->r->pic[2];
    size_t side = color->wide, small = rough->wide, by = side / small, n = side * side;
    for (size_t i = from * side; i < to * side; i++) {
        // A normal leans down the slope; rows go down, green up, and it lies under the other half of the picture.
        w->slopes[i] = (V2){{-w->steep[lean->px.p[i * 3]] * w->px, w->steep[lean->px.p[(n + i) * 3]] * w->px}};
        const uint8_t *q = color->px.p + i * 3;
        w->at[i] = (Rgba){{q[0], q[1], q[2], rough->px.p[(i / side / by * small + i % side / by) * 3]}};
    }
}
static void make(Slot *s, const Packed *p, unsigned threads) {
    Mem own, files;
    mem_open(&own);
    mem_open(&files);
    mem_open(&s->mem);
    Reading r = {.p = p, .m = &files};
    share(3, 1, threads, read_some, &r);
    size_t side = r.pic[0].wide, n = side * side, cap = 0;
    if (r.pic[0].high != side || !side || side & (side - 1) || r.pic[1].wide != side || r.pic[1].high != side * 2 || r.pic[2].wide != r.pic[2].high || r.pic[2].wide > side || side % r.pic[2].wide || r.pic[0].channels != 3 || r.pic[1].channels != 3 || r.pic[2].channels != 3) give_up("a scan in the program of another shape than a scan's");
    First f = {.r = &r, .px = p->metres / (float)side};
    ScanMade *to = &s->made;
    *to = (ScanMade){.metres = p->metres, .mean = p->mean, .usual = bright(p->mean), .mud = p->len == 3 && !memcmp(p->word, "mud", 3), .n = 1};
    // As make.py pressed it: how steep, finer near level.
    for (int b = 0; b < 256; b++) {
        float x = ((float)b - 127.5f) / 127.5f;
        f.steep[b] = copysignf(1.f, x) * 2.5f * powf(fabsf(x), 1.f / 0.7f);
        to->light[b] = scan_linear((float)b / 255.f);
    }
    f.slopes = mem_grow(&own, NULL, &cap, n, sizeof(V2));
    cap = 0;
    f.at = mem_grow(&s->mem, NULL, &cap, n, sizeof(Rgba));
    cap = 0;
    to->levels[0] = (Level){side, f.at, NULL, mem_grow(&s->mem, NULL, &cap, n, sizeof(float))};
    share(side, 32, threads, first, &f);
    mem_close(&files);
    cap = 0;
    V2 *spare = mem_grow(&own, NULL, &cap, n, sizeof(V2));
    risen(&own, f.slopes, spare, side, threads, to->levels[0].high);
    for (Level l = to->levels[0]; l.side > 1; l = to->levels[to->n - 1]) {
        size_t h = l.side / 2;
        if (to->n == LEVELS) give_up("a scan in the program larger than any");
        cap = 0;
        Level less = {.side = h, .at = mem_grow(&s->mem, NULL, &cap, h * h, sizeof(Four))};
        cap = 0;
        less.high = mem_grow(&s->mem, NULL, &cap, h * h, sizeof(float));
        for (size_t y = 0; y < h; y++) for (size_t x = 0; x < h; x++) {
            size_t j = y * 2 * l.side + x * 2;
            const Four a = four(to, &l, j), b = four(to, &l, j + 1), c = four(to, &l, j + l.side), d = four(to, &l, j + l.side + 1);
            for (int k = 0; k < 4; k++) less.at[y * h + x].c[k] = (a.c[k] + b.c[k] + c.c[k] + d.c[k]) / 4.f;
            less.high[y * h + x] = (l.high[j] + l.high[j + 1] + l.high[j + l.side] + l.high[j + l.side + 1]) / 4.f;
        }
        to->levels[to->n++] = less;
    }
    mem_close(&own);
}

ScanShelf *scan_open(Mem *m) {
    size_t cap = 0;
    ScanShelf *s = mem_grow(m, NULL, &cap, 1, sizeof *s);
    if (pthread_mutex_init(&s->lock, NULL) || pthread_cond_init(&s->done, NULL)) give_up("no lock to be had");
    return s;
}
void scan_close(ScanShelf *s) {
    for (int i = 0; i < SCANS; i++) if (s->slots[i].state == READY) { mem_close(&s->slots[i].mem); s->slots[i].state = NOT_YET; }
    pthread_cond_destroy(&s->done);
    pthread_mutex_destroy(&s->lock);
}

/// Lets go of those used longest ago that nobody holds, until no more than so many are kept.
static void tidy(ScanShelf *s, int most_) {
    for (;;) {
        int many = 0, old = -1;
        for (int i = 0; i < SCANS; i++) if (s->slots[i].state == READY) {
            many++;
            if (!s->slots[i].held && (old < 0 || s->slots[i].used < s->slots[old].used)) old = i;
        }
        if (many <= most_ || old < 0) return;
        mem_close(&s->slots[old].mem);
        s->slots[old].state = NOT_YET;
    }
}

void scan_rest(ScanShelf *s) { pthread_mutex_lock(&s->lock); tidy(s, 0); pthread_mutex_unlock(&s->lock); }

bool scan_lay(ScanShelf *s, int number, double scale, float tile, float px, unsigned threads, ScanLaid *out) {
    Packed p;
    if (!packed(number, &p)) return false;
    Slot *t = &s->slots[number];
    pthread_mutex_lock(&s->lock);
    t->held++;
    t->used = ++s->clock;
    while (t->state == MAKING) pthread_cond_wait(&s->done, &s->lock);
    if (t->state == NOT_YET) {
        t->state = MAKING;
        pthread_mutex_unlock(&s->lock);
        make(t, &p, threads);
        pthread_mutex_lock(&s->lock);
        t->state = READY;
        pthread_cond_broadcast(&s->done);
        tidy(s, KEEP);
    }
    pthread_mutex_unlock(&s->lock);
    const ScanMade *scan = &t->made;
    float own = scan->metres * (float)scale, turn = tile > 0.f ? tile / fmost(roundf(tile / own), 1.f) : own;
    size_t level = place((double)(log2f(fmost(px / turn * (float)scan->levels[0].side, 1.f)) + 0.35f));
    bool bark = p.len >= 4 && !memcmp(p.word + p.len - 4, "bark", 4);
    *out = (ScanLaid){scan, level < scan->n - 1 ? level : scan->n - 1, turn, turn / scan->metres, tile > 0.f && bark, s, number};
    return true;
}
void scan_let_go(ScanLaid *l) {
    pthread_mutex_lock(&l->shelf->lock);
    l->shelf->slots[l->number].held--;
    tidy(l->shelf, KEEP);
    pthread_mutex_unlock(&l->shelf->lock);
    l->scan = NULL;
}

/// The four pixels round a place and their shares: `u` to the right, `v` up, in turns of the picture.
typedef struct { size_t at[4]; float w[4]; } Around;
static size_t around(float i, size_t side) {
    int64_t k = i >= 9.2e18f ? INT64_MAX : i >= -9.2e18f ? (int64_t)i : i < 0.f ? INT64_MIN : 0;
    return (size_t)k & (side - 1);
}
static Around places(const Level *l, float u, float v) {
    float n = (float)l->side, x = (u - floorf(u)) * n - 0.5f, y = (1.f - (v - floorf(v))) * n - 0.5f, i = floorf(x), j = floorf(y), fx = x - i, fy = y - j;
    size_t x0 = around(i, l->side), x1 = around(i + 1.f, l->side), y0 = around(j, l->side) * l->side, y1 = around(j + 1.f, l->side) * l->side;
    return (Around){{y0 + x0, y0 + x1, y1 + x0, y1 + x1}, {(1.f - fx) * (1.f - fy), fx * (1.f - fy), (1.f - fx) * fy, fx * fy}};
}
/// The sides of it a place is seen from, each with its share.
typedef struct { float u, v, w; } Side;
static void sides(const ScanLaid *l, V3 p, V3 n, Side out[3]) {
    float w[3], q[3];
    for (int k = 0; k < 3; k++) { float x = at_least(fabsf(n.c[k]) - 0.35f, 0.f); w[k] = x * x * x; q[k] = p.c[k] / l->turn; }
    float all = fmost(w[0] + w[1] + w[2], 1e-9f);
    // A trunk's pictures run along it by their first side, a scan of bark up and down.
    if (l->along) { out[0] = out[1] = (Side){0.f, 0.f, 0.f}; out[2] = (Side){q[1], q[0], 1.f}; return; }
    out[0] = (Side){q[1], q[2], w[0] / all};
    out[1] = (Side){q[0] + 0.37f, q[2], w[1] / all};
    out[2] = (Side){q[0], q[1], w[2] / all};
}

void scan_read(const ScanLaid *l, ScanIs is, V3s p, V3s n, Floats out) {
    const Level *at = &l->scan->levels[l->level];
    if (n.n < out.n || p.n < out.n) give_up("a scan read at fewer places than are asked for");
    for (size_t i = 0; i < out.n; i++) {
        Side s[3];
        float sum = -0.f;
        sides(l, p.p[i], n.p[i], s);
        for (int k = 0; k < 3; k++) if (s[k].w > 0.f) {
            Around r = places(at, s[k].u, s[k].v);
            float one = -0.f;
            for (int j = 0; j < 4; j++) one += r.w[j] * (is == SCAN_HEIGHT ? at->high[r.at[j]] * l->large : four(l->scan, at, r.at[j]).c[3]);
            sum += s[k].w * one;
        }
        out.p[i] = sum;
    }
}

/// How far it is a blade, and not the earth between: what is `by` so much brighter than the whole.
static float grown_by(float by) { return fwithin((by - 0.3f) * 2.f, 0.f, 1.f); }
static V3 tinted(const ScanTint *t, V3 c, V3 mean) {
    if (!t->has) return c;
    V3 to = narrow(t->to), out;
    float by = bright(c) / bright(mean);
    if (t->grows) {
        // The palest of its blades are last year's.
        static const float dry[3] = {1.42f, 1.12f, 0.42f};
        float grown = grown_by(by), old = fwithin((by - 1.25f) * 1.2f, 0.f, 0.5f);
        for (int k = 0; k < 3; k++) {
            float e = (float)t->earth.c[k], straw = dry[k] * bright(to);
            out.c[k] = (e + (to.c[k] + (straw - to.c[k]) * old - e) * grown) * by * powf(c.c[k] / fmost(mean.c[k], 1e-3f) / fmost(by, 1e-3f), 0.6f);
        }
        return out;
    }
    // A quarter of what it is brighter by goes on all three alike, so that a leaf of another colour stays one.
    float all = bright(to) / bright(mean);
    for (int k = 0; k < 3; k++) out.c[k] = c.c[k] * (0.25f * all + 0.75f * fleast(to.c[k] / fmost(mean.c[k], 0.01f), all * 2.5f));
    return out;
}
void scan_color(const ScanLaid *l, const ScanTint *t, V3s p, V3s n, V3s out) {
    const Level *at = &l->scan->levels[l->level];
    if (n.n < out.n || p.n < out.n) give_up("a scan read at fewer places than are asked for");
    for (size_t i = 0; i < out.n; i++) {
        Side s[3];
        V3 c = {{0.f, 0.f, 0.f}};
        sides(l, p.p[i], n.p[i], s);
        for (int k = 0; k < 3; k++) if (s[k].w > 0.f) {
            Around r = places(at, s[k].u, s[k].v);
            for (int q = 0; q < 4; q++) { const Four a = four(l->scan, at, r.at[q]); for (int j = 0; j < 3; j++) c.c[j] += a.c[j] * r.w[q] * s[k].w; }
        }
        out.p[i] = tinted(t, c, l->scan->mean);
    }
}
D3 scan_usual(int number) {
    Packed p;
    return packed(number, &p) ? wide(p.mean) : (D3){{0.2, 0.2, 0.2}};
}
D3 scan_plain(const ScanTint *t, int number) {
    if (t->has && t->grows) return (D3){{t->to.c[0] * 0.85 + t->earth.c[0] * 0.15, t->to.c[1] * 0.85 + t->earth.c[1] * 0.15, t->to.c[2] * 0.85 + t->earth.c[2] * 0.15}};
    return t->has ? t->to : scan_usual(number);
}
