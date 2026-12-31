#include <stdlib.h>
#include <time.h>
#include "render/blank.h"
#include "render/sample.h"
#include "render/shoot.h"

#define TILE 16
/// Samples every pixel gets before anything is made of them, and of those so many however late it is: with fewer it is no picture.
#define FIRST 16u
#define EVER 4u
/// How much less noise is let pass in a draft on those few.
#define QUIET .45f
/// The same where anything goes by while the lens is open and a pixel is not all one surface; and how much it counts there that what is
/// clear of the pixel is itself found by luck.
#define BLUR 32u
#define THIN .3f
/// How much more noise is let pass on a plain surface that is to be cleaned.
#define PLAIN 1.6f
/// How samples grow with the noise. With 2 every pixel would end up as noisy as the next; with less the worst are left a little noisier
/// than the rest, and a whole picture's error costs far fewer.
#define POWER 1.5f
/// The noise asked for is what is left when all is done; pixels are aimed a little under it for that.
#define AIM .85f
/// Fewest pixels sampled together; a picture of no more than WHOLE is one band.
#define BAND 250000
#define WHOLE ((size_t)1 << 20)
/// How many rows off a pixel the cleaning looks: 7 to settle colours, 9 for those that lead astray, 4 for specks, 9 for fine work, 2 + 4 + 8 + 16 + 32 going wider and
/// one more each time for the noise there, six the first two times.
#define MARGIN 106

double shoot_now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec * 1e-9; }

/// `shades`: of the floor's light, as it is squared, times as it would be, and that squared. `n`, `want`: samples taken, and asked for.
typedef struct { V3 light; float square, clear, subject, shade[2]; V3 color, normal; float dull, hair[2]; V3 glow, air; float veil, squares[3], shades[3]; uint32_t n, want; } Sum;
typedef struct { uint32_t of; double went; } Spent;
LIST(Spent, Spents);
typedef struct { size_t x, y, wide, n; Sum px[TILE * TILE]; float error; Spents spent; } Tile;
LIST(Tile, Tiles);

/// How much a screen changes for a change in light, at this light. Past white there is nothing left to see.
static float seen_as(float l) { return l > 2.f ? .15f : .4545f * powf(mostf(l, .02f), -.545f); }

static void put(Sum *s, const PathSeen *got, float exposure) {
    V3 l = got->light;
    for (int k = 0; k < 3; k++) if (!isfinite(l.c[k]) || !isfinite(got->air.c[k])) return;
    // Past all a screen or a halo shows, more is only a jagged edge and specks.
    float top = mostf(mostf(l.c[0], l.c[1]), l.c[2]) * exposure;
    if (top > 10.f) l = mul(l, 10.f / top);
    float b = lum(l);
    s->light = add(s->light, l); s->color = add(s->color, got->color); s->normal = add(s->normal, got->normal); s->glow = add(s->glow, got->glow); s->air = add(s->air, got->air);
    s->dull += got->dull; s->square += b * b;
    s->squares[0] += dot(got->color, got->color); s->squares[1] += dot(got->normal, got->normal); s->squares[2] += got->clear * got->clear;
    s->clear += got->clear; s->veil += got->veil; s->subject += got->subject;
    float a = got->shade[0], c = got->shade[1];
    s->shade[0] += a; s->shade[1] += c;
    s->shades[0] += a * a; s->shades[1] += a * c; s->shades[2] += c * c;
}
static inline uint32_t over_n(const Sum *s, uint32_t least_) { return s->n > least_ ? s->n : least_; }
/// Every sample met the same colour, facing the same way: no edge, no glass, nothing fine.
static bool plain(const Sum *s) {
    float k = 1.f / (float)s->n;
    return s->squares[0] * k - dot(s->color, s->color) * k * k < 2e-3f && s->squares[1] * k - dot(s->normal, s->normal) * k * k < 2e-3f;
}
/// How a pixel's first few samples lie: all on one thing as good as smooth, on one that is rough or painted, or on an edge.
typedef enum { LIES_PLAIN, LIES_ROUGH, LIES_EDGE } Lying;
static Lying lying(const Sum *s) {
    const float k = 1.f / (float)over_n(s, 1), clear = s->clear * k, color = s->squares[0] * k - dot(s->color, s->color) * k * k, way = s->squares[1] * k - dot(s->normal, s->normal) * k * k;
    if (color < 5e-4f && way < 5e-4f) return LIES_PLAIN;
    return color < .02f && way < .02f && (clear == 0.f || clear == 1.f) ? LIES_ROUGH : LIES_EDGE;
}
static float spread_of(const Sum *s) { float n = (float)over_n(s, 2), m = lum(s->light) / n; return mostf(s->square / n - m * m, 0.f) / (n - 1.f); }
/// The variance of how much of the floor's light gets there.
static float doubt_of(const Sum *s) {
    float a = s->shade[0], b = s->shade[1];
    if (b <= 0.f) return 0.f;
    float k = a / b;
    return mostf((s->shades[0] - 2.f * k * s->shades[1] + k * k * s->shades[2]) / (b * b), 0.f);
}
static float error_of(const Sum *s, float exposure) {
    float l = (lum(s->light) + lum(s->air)) / (float)over_n(s, 1) * exposure, light = sqrtf(spread_of(s)) * exposure * seen_as(l);
    // A shadow on nothing is noise too.
    return light + sqrtf(doubt_of(s)) * .7f;
}
/// The variance of how much of the pixel anything is in.
static float thin_of(const Sum *s) { float k = 1.f / (float)over_n(s, 1), c = s->clear * k; return mostf(s->squares[2] * k - c * c, 0.f) / (float)(over_n(s, 2) - 1); }

typedef struct { const RenderScene *s; const Eye *eye; const Shot *shot; const Stop *stop; uint32_t most; double until; Tiles *tiles; Mem *m; bool moves, first; const Blank *blank; } Takes;

/// What so many samples of a pixel come to that has nothing in it: each brings what the last one did, so one path is followed for all of a tile's.
typedef struct { bool is; PathSeen one; Sum sum; } Nothing;
static void take_nothing(const Takes *w, Nothing *a, Sum *s, uint32_t x, uint32_t y, uint32_t want) {
    if (!a->is) {
        Sampler r = sampler(x, y, w->shot->seed, 0);
        V3 o, d;
        eye_ray(w->eye, ((float)x + .5f) / (float)w->shot->size[0], ((float)y + .5f) / (float)w->shot->size[1], r.when, &r, &o, &d);
        a->one = trace_path(w->s, o, d, NULL, &w->shot->rules, &r);
        a->is = true;
    }
    if (a->sum.n > want) a->sum = (Sum){0};
    for (; a->sum.n < want; a->sum.n++) put(&a->sum, &a->one, w->shot->exposure);
    want = s->want;
    *s = a->sum;
    s->want = want;
}
/// Every pixel gets the samples it still wants, up to so many.
static void take(const Takes *w, Tile *t, uint32_t upto) {
    float wd = (float)w->shot->size[0], hd = (float)w->shot->size[1];
    const Eye *eye = w->eye;
    Nothing none = {0};
    for (size_t i = 0; i < t->n; i++) {
        Sum *s = &t->px[i];
        uint32_t x = (uint32_t)(t->x + i % t->wide), y = (uint32_t)(t->y + i / t->wide), want = s->want < upto ? s->want : upto, of = 0;
        if (s->n >= want) continue;
        if (blank_at(w->blank, x, y)) { take_nothing(w, &none, s, x, y, want); continue; }
        double from = shoot_now();
        for (uint32_t k = s->n; k < want; k++) {
            Sampler r = sampler(x, y, w->shot->seed, k);
            if (w->moves) r = sampler_timed(r);
            V2 u = draw_two(&r);
            float px = ((float)x + .5f + shoot_tent(u.c[0])) / wd, py = ((float)y + .5f + shoot_tent(u.c[1])) / hd;
            V3 o, d, pin[2];
            eye_ray(eye, px, py, r.when, &r, &o, &d);
            bool pinned = w->s->glows && eye->lens > 0.f;
            if (pinned) eye_ray(eye, px, py, r.when, NULL, &pin[0], &pin[1]);
            PathSeen got = trace_path(w->s, o, d, pinned ? pin : NULL, &w->shot->rules, &r);
            if (NOT_ALIKE(got.hair)) { float a[2]; eye_along(eye, got.hair, d, a); s->hair[0] += a[0]; s->hair[1] += a[1]; }
            of = got.of;
            put(s, &got, w->shot->exposure);
        }
        s->n = want;
        double went = shoot_now() - from;
        size_t k = 0;
        while (k < t->spent.n && t->spent.p[k].of != of) k++;
        if (k < t->spent.n) t->spent.p[k].went += went; else PUSH(w->m, t->spent, (Spent){of, went});
    }
}
/// What each pixel wants now.
static void guess(const Takes *w, Tile *t) {
    // One pixel's own guess at its noise is itself noisy: those round it have their say.
    size_t high = t->n / t->wide;
    float own[TILE * TILE], some = 0.f, count = 0.f, left = 0.f;
    bool even[TILE * TILE];
    for (size_t i = 0; i < t->n; i++) {
        const Sum *s = &t->px[i];
        even[i] = plain(s);
        float e = error_of(s, w->shot->exposure) + (w->moves ? THIN * sqrtf(thin_of(s)) : 0.f);
        own[i] = e * e * (float)s->n / (w->shot->clean && even[i] ? PLAIN * PLAIN : 1.f);
        // Where light comes by rarely, most pixels of a wall saw none yet and think themselves done: what all the plain ones of a tile saw
        // between them counts for each.
        if (even[i]) { some += own[i]; count += 1.f; }
    }
    float shared = some / mostf(count, 1.f);
    static const int8_t near[9][3] = {{0, 0, 4}, {-1, 0, 2}, {1, 0, 2}, {0, -1, 2}, {0, 1, 2}, {-1, -1, 1}, {1, -1, 1}, {-1, 1, 1}, {1, 1, 1}};
    for (size_t i = 0; i < t->n; i++) {
        size_t x = i % t->wide, y = i / t->wide;
        float sum = 0.f, all = 0.f;
        for (int k = 0; k < 9; k++) {
            size_t qx = x + (size_t)near[k][0], qy = y + (size_t)near[k][1];
            if (qx < t->wide && qy < high) { sum += own[qy * t->wide + qx] * (float)near[k][2]; all += (float)near[k][2]; }
        }
        // The deviation of one sample, over what is let pass.
        Sum *s = &t->px[i];
        float much = sqrtf(mostf(mostf(sum / all, own[i] * .5f), even[i] ? shared : 0.f)) / mostf(w->shot->noise * AIM, 1e-5f);
        uint32_t need = s->n;
        // So few samples, where they differ at all, leave stains the cleaning takes for shape: a draft stays with them only where all is quiet.
        if (w->shot->quick && s->n < FIRST && s->n < w->most && much > QUIET * 4.f * powf((float)s->n / (float)FIRST, 1.f / POWER)) {
            const uint32_t to = s->n < EVER * 2 && much <= QUIET * 4.f * powf((float)(EVER * 2) / (float)FIRST, 1.f / POWER) ? EVER * 2 : FIRST;
            s->want = to < w->most ? to : w->most;
            left = mostf(left, 1.f);
            continue;
        }
        if (s->n < w->most) { size_t k = place((double)leastf((float)FIRST * powf(much / 4.f, POWER), (float)w->most)); need = (uint32_t)((k + 3) / 4 * 4); }
        uint32_t blur = BLUR < w->most ? BLUR : w->most;
        if (w->moves && !even[i] && need < blur) need = blur;
        if (need <= s->n) s->want = s->n;
        else { uint32_t to = need < s->n + 4 ? s->n + 4 : need > s->n * 2 ? s->n * 2 : need; s->want = to < w->most ? to : w->most; }
        left = mostf(left, (float)(s->want - s->n));
    }
    t->error = left;
}
/// A draft's: what is plain has enough with its first few samples, unless its light says otherwise (`guess`), and what is rough with twice as many; a pixel on an edge or next to one has as
/// many as any picture's. Asked of all tiles between two rounds, when nobody adds to them.
static void borders(void *of, size_t from, size_t to) {
    const Takes *w = of;
    const size_t across = (w->shot->size[0] + TILE - 1) / TILE, rows = w->tiles->n / across;
    for (size_t i = from; i < to; i++) {
        Tile *t = &AT(*w->tiles, i);
        const size_t tx = i % across, ty = i / across, high = t->n / t->wide;
        for (size_t k = 0; k < t->n; k++) {
            const Lying own = lying(&t->px[k]);
            bool edge = own == LIES_EDGE;
            for (int dy = -1; dy <= 1 && !edge; dy++) for (int dx = -1; dx <= 1 && !edge; dx++) {
                // One further on, in this tile or the next.
                size_t x = k % t->wide + (size_t)(TILE + dx), y = k / t->wide + (size_t)(TILE + dy);
                const Tile *q = t;
                if (x < TILE || x >= TILE + t->wide || y < TILE || y >= TILE + high) {
                    const size_t qx = tx + x / TILE, qy = ty + y / TILE;
                    if (qx < 1 || qx > across || qy < 1 || qy > rows) continue;
                    q = &AT(*w->tiles, (qy - 1) * across + qx - 1);
                }
                x %= TILE; y %= TILE;
                if (x < q->wide && y < q->n / q->wide) edge = lying(&SPOT(q->px, y * q->wide + x)) == LIES_EDGE;
            }
            const uint32_t want = edge ? FIRST : own == LIES_ROUGH ? EVER * 2 : EVER;
            t->px[k].want = want < w->most ? want : w->most;
        }
    }
}
static void takes(void *of, size_t from, size_t to) {
    const Takes *w = of;
    for (size_t i = from; i < to; i++) {
        Tile *t = &AT(*w->tiles, i);
        if (w->stop && w->stop->stop(w->stop->of)) { t->error = 0.f; continue; }
        if (w->first) { take(w, t, EVER); continue; }
        if (!(t->error > 0.f) || (w->until > 0. && shoot_now() >= w->until)) continue;
        take(w, t, w->most);
        guess(w, t);
    }
}

// ------------------------------------------------------------------ the film
static Film film_empty(size_t wide_) { return (Film){.size = {wide_, 0}, .done = true}; }
#define EACH_LIST(f, DO) DO(f->light) DO(f->spread) DO(f->clear) DO(f->subject) DO(f->shade) DO(f->doubt) DO(f->color) DO(f->normal) DO(f->dull) DO(f->hair) DO(f->glow) DO(f->unsure) DO(f->air) DO(f->veil)
/// Lets go of its first rows.
static void forget(Film *f, size_t rows) {
    size_t n = rows * f->size[0];
    #define DROP(l) do { if (n > l.n) give_up("more rows than there are"); if (n && l.n > n) memmove(l.p, l.p + n, (l.n - n) * sizeof *l.p); l.n -= n; } while (0);
    EACH_LIST(f, DROP)
    f->size[1] -= rows;
}
static V2 two(const float a[2], float k) { return (V2){{a[0] * k, a[1] * k}}; }

/// Adds the picture's next `rows` to it, sampled. How many went before is in its sums.
static void sample(Mem *m, Film *f, const RenderScene *s, const Eye *eye, const Shot *shot, size_t rows, double until, const Blank *blank, const Stop *stop, unsigned threads) {
    size_t w = f->size[0], top = place(f->sums[2]) / w, across = (w + TILE - 1) / TILE, n = rows * w, old = f->light.n;
    uint32_t most_ = shot->samples < 1 ? 1 : shot->samples > SAMPLE_MOST ? SAMPLE_MOST : shot->samples;
    const uint32_t first = shot->quick && shot->clean ? EVER : FIRST;
    Mem own;
    mem_open(&own);
    Tiles tiles = {0};
    SIZED(&own, tiles, (rows + TILE - 1) / TILE * across);
    for (size_t i = 0; i < tiles.n; i++) {
        Tile *t = &tiles.p[i];
        size_t x = i % across * TILE, y = i / across * TILE, wide_ = w - x < TILE ? w - x : TILE, high = rows - y < TILE ? rows - y : TILE;
        *t = (Tile){.x = x, .y = top + y, .wide = wide_, .n = wide_ * high, .error = 1.f};
        for (size_t k = 0; k < t->n; k++) t->px[k].want = most_ < first ? most_ : first;
    }
    Takes job = {s, eye, shot, stop, most_, until, &tiles, &own, scene_moves(s) || eye->goes, true, blank};
    share(tiles.n, 1, threads, takes, &job);
    job.first = false;
    if (first < FIRST) share(tiles.n, 1, threads, borders, &job);
    for (;;) {
        bool any = false;
        for (size_t i = 0; i < tiles.n && !any; i++) any = tiles.p[i].error > 0.f;
        if (!any) break;
        share(tiles.n, 1, threads, takes, &job);
        if (until > 0. && shoot_now() >= until) { for (size_t i = 0; i < tiles.n; i++) f->late |= tiles.p[i].error > 0.f; break; }
    }
    f->size[1] += rows;
    #define MORE(l) SIZED(m, l, old + n);
    EACH_LIST(f, MORE)
    for (size_t j = 0; j < tiles.n; j++) {
        const Tile *t = &tiles.p[j];
        for (size_t i = 0; i < t->spent.n; i++) {
            size_t k = t->spent.p[i].of;
            while (f->spent.n <= k) PUSH(m, f->spent, 0.);
            AT(f->spent, k) += t->spent.p[i].went;
        }
        // The worst quarter of a tile speaks for it: a speck in a corner is not lost in the rest.
        size_t high = t->n / t->wide;
        float part[4][2] = {{0.f}}, worst = 0.f;
        for (size_t i = 0; i < t->n; i++) {
            const Sum *a = &t->px[i];
            size_t at = old + (t->y - top + i / t->wide) * w + t->x + i % t->wide, half = i / t->wide * 2 / high;
            float k = 1.f / (float)over_n(a, 1), over = (float)(over_n(a, 2) - 1);
            AT(f->light, at) = mul(a->light, k); AT(f->spread, at) = spread_of(a); AT(f->clear, at) = a->clear * k; AT(f->subject, at) = a->subject * k;
            AT(f->shade, at) = two(a->shade, k); AT(f->doubt, at) = doubt_of(a);
            V3 c = mul(a->color, k), d = mul(a->normal, k);
            float cl = a->clear * k;
            AT(f->color, at) = c; AT(f->normal, at) = d; AT(f->dull, at) = a->dull * k; AT(f->hair, at) = two(a->hair, k);
            AT(f->glow, at) = mul(a->glow, k); AT(f->air, at) = mul(a->air, k); AT(f->veil, at) = a->clear > 0.f ? a->veil / a->clear : 1.f;
            AT(f->unsure, at) = v3(mostf(a->squares[0] * k - dot(c, c), 0.f) / over, mostf(a->squares[1] * k - dot(d, d), 0.f) / over, mostf(a->squares[2] * k - cl * cl, 0.f) / over);
            float e = error_of(a, shot->exposure), *q = part[(i % t->wide * 2 / t->wide) + (half < 1 ? half : 1) * 2];
            q[0] += e * e; q[1] += 1.f;
            f->sums[0] += (double)a->n; f->sums[1] += (double)e * (double)e; f->sums[2] += 1.;
            if (a->n > f->top) f->top = a->n;
        }
        for (int k = 0; k < 4; k++) if (part[k][1] > 0.f) worst = mostf(worst, sqrtf(part[k][0] / part[k][1]));
        if (worst > f->worst) { f->worst = worst; f->worst_at[0] = (uint32_t)t->x; f->worst_at[1] = (uint32_t)t->y; }
    }
    mem_close(&own);
    f->mean = (float)(f->sums[0] / f->sums[2]);
    f->noise = (float)sqrt(f->sums[1] / f->sums[2]);
    f->done = !f->late && (f->top < most_ || f->noise <= shot->noise);
}

/// The air's part put back, once the rest is clean.
static void aired(V3 *light, float *clear, const V3 *air, const float *veil, size_t n) { for (size_t i = 0; i < n; i++) { light[i] = add(light[i], air[i]); clear[i] *= veil[i]; } }

Film shoot_film(Mem *m, const RenderScene *s, const Eye *eye, const Shot *shot, const Stop *stop, unsigned threads) {
    Film f = film_empty(shot->size[0]);
    const Blank blank = blank_new(m, s, eye, shot->size, &shot->rules);
    sample(m, &f, s, eye, shot, shot->size[1], shot->until, &blank, stop, threads);
    aired(f.light.p, f.clear.p, f.air.p, f.veil.p, f.light.n);
    f.air = (V3s){0}; f.veil = (Floats){0};
    return f;
}
Film shoot_develop(Mem *m, const RenderScene *s, const Eye *eye, const Shot *shot, bool glow, const Stop *stop, unsigned threads) {
    size_t w = shot->size[0], h = shot->size[1], some = (BAND + w - 1) / w;
    return shoot_bands(m, s, eye, shot, glow, w * h <= WHOLE ? h : some > 8 * TILE ? some : 8 * TILE, stop, threads);
}
#define ADD(m, to, from_, a, many) do { size_t n_ = to.n; SIZED(m, to, n_ + (many)); copy(to.p + n_, SPAN(from_, a, many), (many) * sizeof *to.p); } while (0)
/// Light in a few steps, as a drawn thing has it: each point's light without its colour is taken to the nearest of them, between the shade and the
/// full light there is in the picture. Where two steps meet the edge is as soft as a pen's.
static int by_size(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return x < y ? -1 : x > y; }
static float bright(V3 c) { return .2126f * c.c[0] + .7152f * c.c[1] + .0722f * c.c[2]; }
/// How much light falls on each, evened out with its neighbours of the same colour: a step's edge is a line, and grain in it would be a fringe.
static Floats fallen(Mem *m, const V3s *light, const V3s *color, size_t wide) {
    Floats a = {0}, b = {0};
    SIZED(m, a, light->n);
    SIZED(m, b, light->n);
    const size_t high = light->n / wide;
    const int64_t r = 1 + (int64_t)high / 220;
    for (size_t i = 0; i < a.n; i++) { const float c = bright(AT(*color, i)); a.p[i] = c > .02f ? bright(light->p[i]) / c : -1.f; }
    for (int turn = 0; turn < 4; turn++) {
        const int64_t step = turn & 1 ? (int64_t)wide : 1;
        for (size_t i = 0; i < a.n; i++) {
            float sum = a.p[i], w = 1.f;
            const float c = bright(AT(*color, i));
            const int64_t at = turn & 1 ? (int64_t)(i / wide) : (int64_t)(i % wide), end = turn & 1 ? (int64_t)high : (int64_t)wide;
            for (int64_t k = -r; k <= r && a.p[i] >= 0.f; k++) {
                if (!k || at + k < 0 || at + k >= end) continue;
                const size_t j = (size_t)((int64_t)i + k * step);
                if (AT(a, j) < 0.f || fabsf(bright(AT(*color, j)) - c) > .12f * c) continue;
                sum += a.p[j]; w += 1.f;
            }
            b.p[i] = sum / w;
        }
        const Floats was = a;
        a = b; b = was;
    }
    return a;
}
static void stepped(V3s light, V3s color, Floats clear, size_t wide, unsigned steps) {
    Mem own;
    mem_open(&own);
    Floats all = {0};
    const Floats falls = fallen(&own, &light, &color, wide);
    for (size_t i = 0; i < light.n; i += 7) if (AT(clear, i) < .2f && AT(falls, i) >= 0.f) PUSH(&own, all, falls.p[i]);
    if (all.n > 50) {
        qsort(all.p, all.n, sizeof *all.p, by_size);
        const float hi = AT(all, all.n * 90 / 100), lo = AT(all, all.n * 8 / 100), low = mostf(lo, .30f * hi);
        for (size_t i = 0; i < light.n && hi > lo * 1.02f; i++) {
            const float c = bright(AT(color, i));
            if (c <= .02f || AT(clear, i) > .98f) continue;
            const float own_ = bright(light.p[i]) / c, was = falls.p[i];
            if (own_ <= 1e-6f || own_ > 3.f * hi) continue;                 // what shines by itself keeps its light
            const float t = withinf((was - lo) / (hi - lo), 0.f, 1.f) * (float)steps - .5f, k = floorf(t), on = smooth3(withinf((t - k - .5f) / .10f + .5f, 0.f, 1.f));
            const float to = steps < 2 ? 1.f : withinf((k + on) / (float)(steps - 1), 0.f, 1.f);
            light.p[i] = mul(light.p[i], (low + (hi - low) * to) / own_);
        }
    }
    mem_close(&own);
}
Film shoot_bands(Mem *m, const RenderScene *s, const Eye *eye, const Shot *shot, bool glow, size_t rows, const Stop *stop, unsigned threads) {
    size_t w = shot->size[0], h = shot->size[1], from = 0, end = 0;
    double whole_ = 0., own_ = 0.;
    rows = ((rows ? rows : 1) + TILE - 1) / TILE * TILE;
    // What is sampled and not yet done with, and the row it starts at.
    Film raw = film_empty(w), out = film_empty(w);
    Mem own;
    mem_open(&own);
    const Blank blank = blank_new(&own, s, eye, shot->size, &shot->rules);
    // All at once: grown as they fill, each would be held twice over while it moves.
    #define ROOM(l) do { SIZED(m, l, w * h); l.n = 0; } while (0)
    ROOM(out.light); ROOM(out.clear); ROOM(out.shade); ROOM(out.subject);
    if (glow) ROOM(out.glow);
    if (s->bands) ROOM(out.color);
    while (end < h) {
        size_t next = end + rows < h ? end + rows : h;
        // Each band has its share of the time left; what one does not need, the others get.
        double until = 0., begun = shoot_now();
        if (shot->until > 0.) until = begun + most(shot->until - begun, 0.) * ((double)(next - end) / (double)(h - end));
        sample(&own, &raw, s, eye, shot, next - end, until, &blank, stop, threads);
        double now = shoot_now();
        raw.took[0] += now - begun;
        end = next;
        size_t done = out.size[1], sure = end == h || !shot->clean ? end : end > MARGIN ? end - MARGIN : 0;
        if (sure <= done) continue;
        Mem one;
        mem_open(&one);
        // Clean into lists of its own: the next band wants these as they are.
        V3s light = {0}; Floats clear = {0}; V2s shade = {0};
        if (shot->clean) shoot_cleaned(&one, &raw, threads, &light, &clear, &shade);
        else { light = raw.light; clear = raw.clear; shade = raw.shade; }
        raw.took[1] += shoot_now() - now;
        size_t a = (done - from) * w, n = (sure - done) * w;
        ADD(m, out.light, light, a, n); ADD(m, out.clear, clear, a, n);
        aired(SPAN(out.light, done * w, n), SPAN(out.clear, done * w, n), SPAN(raw.air, a, n), SPAN(raw.veil, a, n), n);
        ADD(m, out.shade, shade, a, n); ADD(m, out.subject, raw.subject, a, n);
        if (glow) ADD(m, out.glow, raw.glow, a, n);
        if (s->bands) ADD(m, out.color, raw.color, a, n);
        // On an edge a ray that met nothing brings white: only what is all of the subject says how bright that is.
        for (size_t i = a; i < a + n; i++) if (AT(raw.subject, i) > .999f) { const V3 c = AT(raw.color, i); own_ += (double)(material_to_srgb(c.c[0]) * .2126f + material_to_srgb(c.c[1]) * .7152f + material_to_srgb(c.c[2]) * .0722f); whole_ += 1.; }
        mem_close(&one);
        out.size[1] = sure;
        size_t keep = sure > MARGIN + from ? sure - MARGIN : from;
        forget(&raw, keep - from);
        from = keep;
    }
    if (whole_ > 0.) out.own = (float)(own_ / whole_);
    if (s->bands) { stepped(out.light, out.color, out.clear, w, s->bands); out.color = (V3s){0}; }
    for (size_t i = 0; i < raw.spent.n; i++) PUSH(m, out.spent, raw.spent.p[i]);
    out.mean = raw.mean; out.top = raw.top; out.noise = raw.noise; out.worst = raw.worst; out.done = raw.done; out.late = raw.late;
    memcpy(out.worst_at, raw.worst_at, sizeof out.worst_at); memcpy(out.sums, raw.sums, sizeof out.sums); memcpy(out.took, raw.took, sizeof out.took);
    mem_close(&own);
    return out;
}
