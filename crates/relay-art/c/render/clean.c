// The cleaning of a film, and its halo: the rest of src/render/shoot.rs, up to where it goes to a screen. Its steps are in tidy_steps.h, for many pixels at once.
#include <stdatomic.h>
#define TIDY_FOR
#include "render/tidy_many.h"
/// The system's own, one after another.
TIDY void exps(F8 *x) { float e[LANES]; memcpy(e, x, sizeof e); for (int l = 0; l < LANES; l++) e[l] = expf(e[l]); memcpy(x, e, sizeof e); }
#include "render/tidy_steps.h"
TIDY_ROWS(tidy_rows_plain)

// ------------------------------------------------------------------ one pixel by itself
#define ONE(list, x, y) (*tidy_at(s, list, x, y))
static inline bool in(const Tidy *s, int x, int y) { return x >= 0 && y >= 0 && x < s->w && y < s->h; }
static inline bool there(const Tidy *s, int x, int y) { uint32_t m; memcpy(&m, tidy_at(s, TIDY_THERE, x, y), sizeof m); return m; }
static inline float sq(float x) { return x * x; }
static inline float over(float d, float a, float b) { return mostf(d - 4.f * (a + b), 0.f); }
static inline float far_(const Tidy *s, int list, int x, int y, int qx, int qy) {
    return sq(ONE(list, x, y) - ONE(list, qx, qy)) + sq(ONE(list + 1, x, y) - ONE(list + 1, qx, qy)) + sq(ONE(list + 2, x, y) - ONE(list + 2, qx, qy));
}
/// As `aparts` has it.
static float apart(const Tidy *s, int x, int y, int qx, int qy) {
    return over(far_(s, TIDY_LEAN, x, y, qx, qy), ONE(TIDY_UNSURE + 1, x, y), ONE(TIDY_UNSURE + 1, qx, qy)) * 24.f + over(far_(s, TIDY_COLOR, x, y, qx, qy), ONE(TIDY_UNSURE, x, y), ONE(TIDY_UNSURE, qx, qy)) * 60.f * (1.f - .95f * ONE(TIDY_STRAY, x, y))
        + over(sq(ONE(TIDY_CLEAR, x, y) - ONE(TIDY_CLEAR, qx, qy)), ONE(TIDY_UNSURE + 2, x, y), ONE(TIDY_UNSURE + 2, qx, qy)) * 60.f
        + (sq(ONE(TIDY_HAIR, x, y) - ONE(TIDY_HAIR, qx, qy)) + sq(ONE(TIDY_HAIR + 1, x, y) - ONE(TIDY_HAIR + 1, qx, qy))) * 4.f;
}
/// How bright the light of one is by the colour of another, as that takes it (TAKEN).
static float bright(const Tidy *s, int qx, int qy, int x, int y) {
    const float a = ONE(TIDY_STRAY, x, y);
    V3 l, b;
    for (int c = 0; c < 3; c++) { b.c[c] = ONE(TIDY_BASE + c, x, y); l.c[c] = ONE(TIDY_LIGHT + c, qx, qy) * (1.f - a + a / b.c[c] * ONE(TIDY_BASE + c, qx, qy)); }
    return lum(each_mul(l, b)) / ONE(TIDY_LUM, x, y);
}
bool tidy_strand(const Tidy *s, int x, int y, float way[2]) {
    const float a = ONE(TIDY_HAIR, x, y), b = ONE(TIDY_HAIR + 1, x, y), all = sqrtf(a * a + b * b);
    if (!(all > .35f)) return false;
    way[0] = sqrtf(mostf((1.f + a / all) / 2.f, 0.f)); way[1] = copysignf(sqrtf(mostf((1.f - a / all) / 2.f, 0.f)), b);
    return true;
}
/// The pixel so many further on along a hair; false: past the picture.
static bool on(const Tidy *s, int x, int y, const float way[2], int by, int to[2]) {
    to[0] = x + (int)floorf(way[0] * (float)by + .5f); to[1] = y + (int)floorf(way[1] * (float)by + .5f);
    return in(s, to[0], to[1]);
}
/// One sample too bright in a hundred leaves a speck no filter believes: it is brought down to the brightest it stands by, where noise explains it, and what it had over that goes to those
/// round it. Thrown away, a room lit by few such samples would come out darker than it is.
void tidy_speck(const Tidy *s, int x, int y) {
    float near[8], way[2];
    int k = 0, q[2];
    // A hair is as bright as itself further on, not as the next one.
    if (tidy_strand(s, x, y, way)) { for (int o = -4; o <= 4; o++) if (o && on(s, x, y, way, o, q) && there(s, q[0], q[1])) SPOT(near, k++) = bright(s, q[0], q[1], x, y); }
    else for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) if ((dx || dy) && in(s, x + dx, y + dy) && there(s, x + dx, y + dy)) SPOT(near, k++) = bright(s, x + dx, y + dy, x, y);
    for (int a = 1; a < k; a++) { float v = near[a]; int b = a; for (; b && rank(near[b - 1]) > rank(v); b--) near[b] = near[b - 1]; near[b] = v; }
    float l = bright(s, x, y, x, y), top = k > 2 ? near[k - 2] : l, all = 0.f;
    if (!(l > top * 1.2f && sqrtf(ONE(TIDY_LIGHT + 4, x, y)) > l * .15f)) return;
    for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) if (in(s, x + dx, y + dy) && there(s, x + dx, y + dy)) all += BELL(dx) * BELL(dy) * expf(-apart(s, x + dx, y + dy, x, y));
    ONE(TIDY_OVER, x, y) = top / mostf(l, 1e-9f);
    ONE(TIDY_OVER + 1, x, y) = 1.f / all;
}
void tidy_along(const Tidy *s, int x, int y, const float way[2]) {
    const int step = 1 << s->level;
    const bool is = there(s, x, y), floor = ONE(TIDY_FLOOR, x, y) != 0.f;
    const float lp = bright(s, x, y, x, y);
    float sum[5] = {0.f}, all = 0.f, dark[2] = {0.f}, darks = 0.f;
    int q[2];
    for (int c = 0; c < 5; c++) ONE(TIDY_NEXT + c, x, y) = ONE(TIDY_LIGHT + c, x, y);
    for (int c = 0; c < 2; c++) ONE(TIDY_NEXT + 5 + c, x, y) = ONE(TIDY_SHADE + c, x, y);
    if (s->level > 3) return;
    for (int e = -2; e <= 2; e++) {
        if (!on(s, x, y, way, e * step, q)) continue;
        const float bell = BELL(e);
        if (floor && ONE(TIDY_FLOOR, q[0], q[1]) != 0.f) {
            const float a = ONE(TIDY_SHADE, q[0], q[1]), d = fabsf(ONE(TIDY_SHADE, x, y) - a) / (3.f * sqrtf(leastf(ONE(TIDY_NEAR + 1, x, y), ONE(TIDY_NEAR + 1, q[0], q[1]) * 4.f)) + .003f), k = bell * expf(-d);
            dark[0] += a * k; dark[1] += ONE(TIDY_SHADE + 1, q[0], q[1]) * k * k;
            darks += k;
        }
        if (!is || !there(s, q[0], q[1])) continue;
        const float noise = leastf(ONE(TIDY_NEAR, x, y), ONE(TIDY_NEAR, q[0], q[1]) * 2.f), l = fabsf(lp - bright(s, q[0], q[1], x, y)) / (2.5f * sqrtf(noise) + 1e-4f + fabsf(lp) * .004f), k = bell * expf(-(apart(s, x, y, q[0], q[1]) + l));
        for (int c = 0; c < 4; c++) sum[c] += ONE(TIDY_LIGHT + c, q[0], q[1]) * k;
        sum[4] += ONE(TIDY_LIGHT + 4, q[0], q[1]) * k * k;
        all += k;
    }
    if (all > 0.f) { for (int c = 0; c < 4; c++) ONE(TIDY_NEXT + c, x, y) = sum[c] / all; ONE(TIDY_NEXT + 4, x, y) = sum[4] / (all * all); }
    if (darks > 0.f) { ONE(TIDY_NEXT + 5, x, y) = dark[0] / darks; ONE(TIDY_NEXT + 6, x, y) = dark[1] / (darks * darks); }
}

// ------------------------------------------------------------------ which way it goes
#if defined(__x86_64__)
/// Whether numbers worked out many at a time are the system's: another C library may round otherwise, and then its own is asked each time.
static bool alike(void (*many)(const float *from, float *to, size_t n)) {
    enum { ASKED = 4096 };
    float x[ASKED], y[ASKED];
    for (int i = 0; i < ASKED; i++) x[i] = i < 64 ? -100.f - (float)i * .07f : -20.f * (float)(sample_hash((uint32_t)i) >> 8) / 16777216.f * ((float)(i & 7) + .01f) / 7.f;
    many(x, y, ASKED);
    for (int i = 0; i < ASKED; i++) { const float is = expf(x[i]); if (memcmp(&is, &y[i], sizeof is)) return false; }
    return true;
}
TidyRows tidy_rows(void) {
    static atomic_int which;
    int is = atomic_load(&which);
    if (!is) {
        is = 1;
        if (__builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma") && alike(tidy_exp_wide)) is = 2;
        if (__builtin_cpu_supports("avx512f") && __builtin_cpu_supports("avx512dq") && __builtin_cpu_supports("avx512bw") && __builtin_cpu_supports("avx512vl") && alike(tidy_exp_broad)) is = 3;
        atomic_store(&which, is);
    }
    return is == 3 ? tidy_rows_broad : is == 2 ? tidy_rows_wide : tidy_rows_plain;
}
#else
TidyRows tidy_rows(void) { return tidy_rows_plain; }
#endif

typedef struct { const Tidy *s; TidyStep step; TidyRows by; V3s *light; Floats *clear; V2s *shade; } Some;
static void some_rows(void *of, size_t from, size_t to) { const Some *w = of; w->by(w->s, w->step, (int)from, (int)to); }
/// Lists into lists, by rows.
static void laid(void *of, size_t from, size_t to) {
    const Tidy *s = ((const Some *)of)->s;
    const Film *f = s->f;
    for (size_t row = from; row < to; row++) for (int x = 0, y = (int)row; x < s->w; x++) {
        const size_t i = row * (size_t)s->w + (size_t)x;
        const V3 l = f->light.p[i], c = f->color.p[i], n = f->normal.p[i], u = f->unsure.p[i];
        const V2 h = f->hair.p[i], d = f->shade.p[i];
        const float clear = f->clear.p[i];
        const uint32_t all = UINT32_MAX;
        memcpy(tidy_at(s, TIDY_IS, x, y), &all, sizeof all);
        // Nothing is where no sample met a thing, nor any light. It has no part in the cleaning. Light given to it is a dot beside the thing, as far off as the cleaning looks, and what it gave
        // would be missing on the edge. Its colour says nothing: a ray that met nothing brings white.
        if (!(clear > 1.f - 1e-6f && l.c[0] == 0.f && l.c[1] == 0.f && l.c[2] == 0.f)) memcpy(tidy_at(s, TIDY_THERE, x, y), &all, sizeof all);
        if (d.c[1] > 0.f) memcpy(tidy_at(s, TIDY_FLOOR, x, y), &all, sizeof all);
        for (int k = 0; k < 3; k++) { ONE(TIDY_LIGHT + k, x, y) = l.c[k]; ONE(TIDY_COLOR + k, x, y) = c.c[k]; ONE(TIDY_LEAN + k, x, y) = n.c[k]; ONE(TIDY_NEXT + k, x, y) = u.c[k]; }
        ONE(TIDY_LEAN + 3, x, y) = f->dull.p[i] * .5f;
        ONE(TIDY_HAIR, x, y) = h.c[0]; ONE(TIDY_HAIR + 1, x, y) = h.c[1];
        ONE(TIDY_CLEAR, x, y) = ONE(TIDY_LIGHT + 3, x, y) = clear;
        ONE(TIDY_LIGHT + 4, x, y) = f->spread.p[i];
        ONE(TIDY_SHADE, x, y) = d.c[1] > 0.f ? withinf(d.c[0] / d.c[1], 0.f, 1.f) : 1.f;
        ONE(TIDY_SHADE + 1, x, y) = d.c[1] > 0.f ? f->doubt.p[i] : 0.f;
    }
}
/// What goes with fine work out of the light, or in again.
static void without(void *of, size_t from, size_t to) {
    const Tidy *s = ((const Some *)of)->s;
    for (size_t y = from; y < to; y++) for (int c = 0; c < 3; c++) { float *a = tidy_at(s, TIDY_LIGHT + c, 0, (int)y); const float *b = tidy_at(s, TIDY_WORK + c, 0, (int)y); for (int x = 0; x < s->w; x++) a[x] -= b[x]; }
}
static void told(void *of, size_t from, size_t to) {
    const Some *w = of;
    const Tidy *s = w->s;
    for (size_t row = from; row < to; row++) for (int x = 0, y = (int)row; x < s->w; x++) {
        const size_t i = row * (size_t)s->w + (size_t)x;
        const V2 d = s->f->shade.p[i];
        for (int c = 0; c < 3; c++) w->light->p[i].c[c] = mostf(ONE(TIDY_LIGHT + c, x, y) + ONE(TIDY_WORK + c, x, y), 0.f) * ONE(TIDY_BASE + c, x, y);
        w->clear->p[i] = ONE(TIDY_LIGHT + 3, x, y);
        w->shade->p[i] = d.c[1] > 0.f ? (V2){{ONE(TIDY_SHADE, x, y) * d.c[1], d.c[1]}} : d;
    }
}
static void changed(Tidy *s, int list, int next, int n) { for (int k = 0; k < n; k++) { const size_t t = SPOT(s->at, list + k); SPOT(s->at, list + k) = SPOT(s->at, next + k); SPOT(s->at, next + k) = t; } }

/// Noise taken out by looking wider and wider round each pixel (an a-trous filter, as in Dammertz 2010 and Schied 2017): what is of the
/// same colour, faces the same way and is no brighter than the noise there explains counts as the same surface. Colour is divided out
/// first and put back, so pictures on surfaces stay sharp.
void shoot_cleaned(Mem *out, const Film *f, unsigned threads, V3s *light, Floats *clear, V2s *shade) { tidy_film(out, f, tidy_rows(), threads, light, clear, shade); }
void tidy_film(Mem *out, const Film *f, TidyRows by, unsigned threads, V3s *light, Floats *clear, V2s *shade) {
    size_t n = f->size[0] * f->size[1];
    if (f->size[0] > 1 << 20 || f->size[1] > 1 << 20) give_up("a picture too large to clean");
    const size_t is[12] = {f->light.n, f->spread.n, f->clear.n, f->shade.n, f->doubt.n, f->color.n, f->normal.n, f->dull.n, f->hair.n, f->unsure.n, n, n};
    for (int k = 0; k < 12; k++) if (is[k] != n) give_up("a film without all its lists");
    SIZED(out, *light, n); SIZED(out, *clear, n); SIZED(out, *shade, n);
    if (!n) return;
    Mem own, *m = &own;
    mem_open(m);
    Tidy s = {.f = f, .w = (int)f->size[0], .h = (int)f->size[1], .stride = (f->size[0] + 2 * TIDY_EDGE + 15) / 16 * 16};
    // Lists of one length one after another would all come to lie in the same few places of a processor's nearest memory: each begins a little farther on.
    const size_t each = s.stride * f->size[1] + 16 * 5;
    SIZED(m, s.all, each * TIDY_LISTS);
    for (int k = 0; k < TIDY_LISTS; k++) s.at[k] = each * (size_t)k;
    SIZED(m, s.sparks, f->size[1]);
    for (size_t i = 0; i < n && !s.hairs; i++) s.hairs = f->hair.p[i].c[0] != 0.f || f->hair.p[i].c[1] != 0.f;
    // Sixty places in a round of nine pixels, on no lattice that threads could fall in step with.
    for (int k = 1; k <= 60; k++) { float far = 9.f * sqrtf((float)k / 60.f), turn = (float)k * 2.399963f; s.rest[k - 1][0] = (int)roundf(far * cosf(turn)); s.rest[k - 1][1] = (int)roundf(far * sinf(turn)); }
    Some w = {.s = &s, .by = by, .light = light, .clear = clear, .shade = shade};
    #define ROWS(job) share(f->size[1], 4, threads, job, &w)
    #define GO(step_) do { w.step = step_; ROWS(some_rows); } while (0)
    ROWS(laid);
    GO(TIDY_UNSURES);
    for (s.step = 1; s.step <= 2; s.step++) { GO(TIDY_SETTLES); changed(&s, TIDY_COLOR, TIDY_NEXT, 3); }
    GO(TIDY_BEGINS); GO(TIDY_STRAYS); GO(TIDY_SPECKS); GO(TIDY_SHARES);
    changed(&s, TIDY_LIGHT, TIDY_NEXT, 5);
    GO(TIDY_WORKS);
    ROWS(without);
    for (s.level = 0; s.level < 5; s.level++) { GO(TIDY_NEARS); GO(TIDY_EVENS); changed(&s, TIDY_LIGHT, TIDY_NEXT, 7); }
    ROWS(told);
    mem_close(m);
}

// ------------------------------------------------------------------ the halo
enum { SOME = 16 };
/// Rows blurred and laid down as columns: twice over, both ways are done and it stands as it did.
typedef struct { const V3 *px; V3 *out; size_t w, h, r; } Box;
static void boxes(void *of, size_t from, size_t to) {
    const Box *b = of;
    size_t w = b->w, h = b->h, r = b->r;
    double all = (double)(2 * r + 1);
    for (size_t g = from; g < to; g++) for (size_t y = g * SOME; y < h && y < (g + 1) * SOME; y++) {
        const V3 *row = b->px + y * w;
        bool any = false;
        for (size_t x = 0; x < w && !any; x++) any = row[x].c[0] != 0.f || row[x].c[1] != 0.f || row[x].c[2] != 0.f;
        if (!any) { for (size_t x = 0; x < w; x++) b->out[x * h + y] = v3(0.f, 0.f, 0.f); continue; }
        double sum[3] = {0.};
        for (size_t x = 0; x < r && x < w; x++) for (int k = 0; k < 3; k++) sum[k] += (double)row[x].c[k];
        for (size_t x = 0; x < w; x++) {
            if (x + r < w) for (int k = 0; k < 3; k++) sum[k] += (double)row[x + r].c[k];
            if (x > r) for (int k = 0; k < 3; k++) sum[k] -= (double)row[x - r - 1].c[k];
            b->out[x * h + y] = v3((float)(sum[0] / all), (float)(sum[1] / all), (float)(sum[2] / all));
        }
    }
}
/// The light over white, spread over the picture. Past the edge is dark.
void shoot_bloom(Film *f, float by, float exposure, float long_, unsigned threads) {
    size_t w = f->size[0], h = f->size[1], n = w * h;
    if (f->light.n != n) give_up("a film without its light");
    if (!n) return;
    Mem own, *m = &own;
    mem_open(m);
    V3s all = {0}, over_ = {0}, a = {0}, b = {0};
    SIZED(m, all, n); SIZED(m, over_, n); SIZED(m, a, n); SIZED(m, b, n);
    for (size_t i = 0; i < n; i++) {
        V3 l = f->light.p[i];
        float top = mostf(mostf(l.c[0], l.c[1]), l.c[2]) * exposure;
        all.p[i] = v3(0.f, 0.f, 0.f);
        over_.p[i] = mul(l, leastf(mostf(top - 1.f, 0.f) / mostf(top, 1e-6f), 8.f / mostf(top, 1e-6f)));
    }
    static const float share_[4] = {.004f, .012f, .035f, .08f};
    for (int s = 0; s < 4; s++) {
        size_t r = place((double)mostf(roundf(share_[s] * long_), 1.f));
        // Three boxes one after another are as good as a bell.
        for (int k = 0; k < 3; k++) {
            share((h + SOME - 1) / SOME, 1, threads, boxes, &(Box){k ? b.p : over_.p, a.p, w, h, r});
            share((w + SOME - 1) / SOME, 1, threads, boxes, &(Box){a.p, b.p, h, w, r});
        }
        for (size_t i = 0; i < n; i++) all.p[i] = add(all.p[i], mul(b.p[i], .25f));
    }
    for (size_t i = 0; i < n; i++) f->light.p[i] = add(f->light.p[i], mul(all.p[i], by));
    mem_close(m);
}
