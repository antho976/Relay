// See see.h.
#include "review/see.h"
#include "file/png.h"
#include "mesh/bvh.h"
#if defined(__AVX512F__) && !defined(WIDE_LANES)
#define WIDE_LANES 16
#endif
#include "base/eight.h"
#include <float.h>

enum { BAND = 32, LAMP = 512 };          // rows drawn by one thread at a time; pixels a side of the main light's own view
static const Rgba GROUND = {{46, 48, 52, 255}};
static float sq(float x) { return x * x; }
static float cube(float x) { return x * (x * x); }
static float fifth(float x) { return x * ((x * x) * (x * x)); }
static float degrees(float x) { return x * 57.295779513082320876798154814105170332405472466564f; }

// ---- cameras
SeeCam see_crop(const SeeCam *c, const float b[4]) {
    float mx = b[0] + b[2] - 1.f, my = 1.f - b[1] - b[3], hx = mostf(b[2] - b[0], 1e-6f), hy = mostf(b[3] - b[1], 1e-6f);
    SeeCam o = {c->eye, {(c->off[0] + mx) / hx, (c->off[1] + my) / hy}};
    o.eye.half[0] = c->eye.half[0] * hx;
    o.eye.half[1] = c->eye.half[1] * hy;
    return o;
}
V2 see_at(const SeeCam *c, V3 p) {
    float q[2];
    eye_see(&c->eye, p, q);
    return (V2){{q[0] - c->off[0] / 2.f, q[1] + c->off[1] / 2.f}};
}
void see_ray(const SeeCam *c, float x, float y, V3 *o, V3 *d) {
    float at[2];
    const Eye *e = &c->eye;
    eye_slope(e, x + c->off[0] / 2.f, y - c->off[1] / 2.f, at);
    V3 across = add(mul(e->right, at[0]), mul(e->up, at[1]));
    *o = e->flat ? add(e->at, across) : e->at;
    *d = e->flat ? mul(e->back, -1.f) : unit(sub(across, e->back));
}
float see_far(const SeeCam *c, V3 p) { return -dot(sub(p, c->eye.at), c->eye.back); }
float see_pixel(const SeeCam *c, size_t w, float z) { return 2.f * c->eye.half[0] * (c->eye.flat ? 1.f : z) / (float)w; }
static bool is_finite(V3 p) { return isfinite(p.c[0]) && isfinite(p.c[1]) && isfinite(p.c[2]); }
SeeCam see_around(Mem *m, const V3 *points, size_t n, const View *v, const size_t size[2]) {
    V3s all = {0};
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX), mid = {{0}};
    float reach = 1.f;
    for (size_t i = 0; i < n; i++) if (is_finite(points[i])) { PUSH(m, all, points[i]); lo = lower(lo, points[i]); hi = upper(hi, points[i]); }
    if (!(lo.c[0] > hi.c[0])) { mid = mul(add(lo, hi), 0.5f); reach = len(sub(hi, lo)) / 2.f; }
    return (SeeCam){eye_fit(v, (uint32_t[2]){(uint32_t)size[0], (uint32_t)size[1]}, all.p, all.n, mid, mostf(reach, 1e-3f)), {0.f, 0.f}};
}
SeeCam see_eye(Mem *m, const Mesh *s, float turn, float tilt, const size_t size[2], float fill) {
    View v = eye_view();
    v.turn = turn;
    v.tilt = tilt;
    v.fill = fill;
    v.lens = 100.f;
    return see_around(m, s->at.p, s->at.n, &v, size);
}

// ---- which triangle is at each pixel
/// The place on the picture, and how near: larger is nearer, and even across a triangle on the picture.
typedef struct { float x, y, near; } At;
typedef struct { At p[3]; uint32_t t; } Tile3;
typedef struct { Tile3 *p; size_t n, cap; } Tiles3;
/// Every point as the camera has it, `n` of each: where it is on the picture and how near, and between the middles of which two pixels, across and down: no number on the
/// middle of one, and for all that is not before the camera.
typedef struct { size_t n; float *x, *y, *near, *across, *down; } Points3;
typedef struct { const Mesh *s; const SeeCam *cam; const SeeAsk *ask; size_t w, h; Points3 at; Tiles3 made; Ids *bins; uint32_t *tri; float *depth; } Draw;
#define NEAR 1e-4f
static inline At put(const Draw *d, V3 c) {
    const Eye *e = &d->cam->eye;
    float z = e->flat ? 1.f : c.c[2];
    return (At){(c.c[0] / z / e->half[0] + 1.f - d->cam->off[0]) / 2.f * (float)d->w, (1.f - c.c[1] / z / e->half[1] + d->cam->off[1]) / 2.f * (float)d->h, e->flat ? -c.c[2] : 1.f / c.c[2]};
}
static inline V3 seen_by(const Eye *e, V3 p) { const V3 q = sub(p, e->at); return v3(dot(q, e->right), dot(q, e->up), -dot(q, e->back)); }
static void draw_points(void *of, size_t from, size_t to) {
    const Draw d = *(const Draw *)of;
    const SeeCam cam = *d.cam;
    const V3 *restrict p = SPAN(d.s->at, 0, to);
    float *restrict x = d.at.x, *restrict y = d.at.y, *restrict near = d.at.near, *restrict across = d.at.across, *restrict down = d.at.down;
    Draw own = d;
    own.cam = &cam;
    for (size_t i = from; i < to; i++) {
        const V3 c = seen_by(&cam.eye, p[i]);
        const At a = put(&own, c);
        // What is no number is so here too, times nothing.
        const float is = (c.c[0] + c.c[1] + c.c[2]) * 0.f == 0.f && c.c[2] > NEAR ? 0.f : NAN, u = a.x - 0.5f, v = a.y - 0.5f, fu = floorf(u), fv = floorf(v);
        x[i] = a.x;
        y[i] = a.y;
        near[i] = a.near;
        across[i] = fu == u ? NAN : fu + is;
        down[i] = fv == v ? NAN : fv + is;
    }
}
enum { FLOCK = 64 };
/// Of the triangles from `t` on those that may be on the picture, at most FLOCK. Most are done with here: all three points between the same two rows or columns of
/// pixels, as they are in a fine model seen small.
static size_t some_of(const Draw *d, size_t t, size_t many, uint32_t out[FLOCK]) {
    const uint32_t *restrict k = SPAN(d->s->corners, t * 3, many * 3);
    const float *restrict x = d->at.across, *restrict y = d->at.down;
    uint32_t may[FLOCK];
    size_t n = 0;
    for (size_t i = 0; i < many; i++) {
        const uint32_t a = k[i * 3], b = k[i * 3 + 1], c = k[i * 3 + 2];
        may[i] = !(((x[a] == x[b]) & (x[b] == x[c])) | ((y[a] == y[b]) & (y[b] == y[c])));
    }
    for (size_t i = 0; i < many; i++) { out[n] = (uint32_t)(t + i); n += may[i]; }
    return n;
}
/// Whether a triangle is drawn: 0 not, as it is no number or behind; 1 whole; 2 cut where the camera stands.
static int tile_of(const Draw *d, size_t t, Tile3 *o) {
    const uint32_t *k = SPAN(d->s->corners, t * 3, 3);
    int before = 0;
    if (d->ask && d->ask->only && !d->ask->only(d->ask->of, (uint32_t)t)) return 0;
    for (int i = 0; i < 3; i++) { o->p[i] = (At){d->at.x[k[i]], d->at.y[k[i]], d->at.near[k[i]]}; before += !isnan(d->at.across[k[i]]); }
    o->t = (uint32_t)t;
    if (before == 3) return 1;
    // On the middle of a pixel, or not before the camera.
    before = 0;
    for (int i = 0; i < 3; i++) { const V3 c = seen_by(&d->cam->eye, d->s->at.p[k[i]]); if (!is_finite(c)) return 0; before += c.c[2] > NEAR; }
    return before == 3 ? 1 : before ? 2 : 0;
}
#if WIDE_LANES == 16
static const U8 STEPS = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
#else
static const U8 STEPS = {0, 1, 2, 3, 4, 5, 6, 7};
#endif
/// Four side by side, wherever they begin.
typedef float R4 __attribute__((vector_size(16), aligned(4)));
typedef int32_t I4 __attribute__((vector_size(16), aligned(4), may_alias));
#if WIDE_LANES == 16
#define TWO(a, b) __builtin_shufflevector(a, b, 0, 1, 2, 3, 4, 5, 6, 7)
#define FOUR(a, b) __builtin_shufflevector(a, b, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15)
#endif
static inline float less_of(float a, float b) { return a < b ? a : b; }
static inline float more_of(float a, float b) { return a > b ? a : b; }
typedef F8 LineF __attribute__((aligned(4)));
typedef U8 LineU __attribute__((aligned(4)));
/// The pixels whose middles lie in the box round a triangle: across, then down from `top` to before `end`. False: there are none, or it is no number.
static inline bool boxed(const Draw *d, const Tile3 *q, size_t top, size_t end, uint32_t from[2], uint32_t to[2]) {
    const At *a = &q->p[0], *b = &q->p[1], *c = &q->p[2];
    const float x0 = ceilf(more_of(less_of(less_of(a->x, b->x), c->x) - 0.5f, 0.f)), x1 = floorf(less_of(more_of(more_of(a->x, b->x), c->x) - 0.5f, (float)(int32_t)d->w - 1.f));
    const float y0 = ceilf(more_of(less_of(less_of(a->y, b->y), c->y) - 0.5f, (float)(int32_t)top)), y1 = floorf(less_of(more_of(more_of(a->y, b->y), c->y) - 0.5f, (float)(int32_t)end - 1.f));
    if (!(x1 >= x0) || !(y1 >= y0)) return false;
    from[0] = (uint32_t)(int32_t)x0; from[1] = (uint32_t)(int32_t)y0;
    to[0] = (uint32_t)(int32_t)x1; to[1] = (uint32_t)(int32_t)y1;
    return true;
}
/// Draws one triangle that is more than two pixels wide or high, or one of which each place is asked for: `from` and `to` as `boxed` has them, `by`: one over its area, twice.
static __attribute__((noinline)) void fill_more(const Draw *d, const Tile3 *q, const uint32_t from[2], const uint32_t to[2], float by, bool lets) {
    const At a = q->p[0], b = q->p[1], c = q->p[2];
    const size_t w = d->w, fx = from[0], ex = to[0], fy = from[1], ey = to[1];
#if WIDE_LANES == 16
    // Most are four pixels wide and high at most: all of it at once. A row that is not its own is as near as can be, so that nothing is drawn there.
    if (ex - fx < 4 && ey - fy < 4 && w >= 4 && !lets) {
        const size_t left = fx + 4 <= w ? fx : w - 4, rows = ey - fy + 1;
        float *z = d->depth + fy * w + left;
        uint32_t *of = d->tri + fy * w + left;
        const U8 lane = (STEPS & 3u) + (uint32_t)left, in = (U8)(lane >= (uint32_t)fx) & (U8)(lane <= (uint32_t)ex);
        const F8 px = __builtin_convertvector((I8)lane, F8) + 0.5f, py = __builtin_convertvector((I8)((STEPS >> 2) + (uint32_t)fy), F8) + 0.5f;
        const F8 ax = a.x - px, bx = b.x - px, cx = c.x - px, ay = a.y - py, by_ = b.y - py, cy = c.y - py;
        const F8 u = (bx * cy - by_ * cx) * by, v = (cx * ay - cy * ax) * by, r = 1.f - u - v, near = u * a.near + v * b.near + r * c.near;
        const U8 on = in & ~((U8)(u < 0.f) | (U8)(v < 0.f) | (U8)(r < 0.f));
        const R4 none = {INFINITY, INFINITY, INFINITY, INFINITY}, r0 = *(const R4 *)z, r1 = rows > 1 ? *(const R4 *)(z + w) : none, r2 = rows > 2 ? *(const R4 *)(z + 2 * w) : none, r3 = rows > 3 ? *(const R4 *)(z + 3 * w) : none;
        const F8 was = FOUR(TWO(r0, r1), TWO(r2, r3));
        const U8 is = on & (U8)(near > was);
        const F8 now = PICK(is, near, was);
#define ROW(y) do { \
            *(R4 *)(z + y * w) = __builtin_shufflevector(now, now, y * 4, y * 4 + 1, y * 4 + 2, y * 4 + 3); \
            const I4 is_ = (I4)__builtin_shufflevector(is, is, y * 4, y * 4 + 1, y * 4 + 2, y * 4 + 3), t_ = *(const I4 *)(of + y * w); \
            *(I4 *)(of + y * w) = (is_ & (int32_t)q->t) | (t_ & ~is_); \
        } while (0)
        ROW(0);
        if (rows > 1) ROW(1);
        if (rows > 2) ROW(2);
        if (rows > 3) ROW(3);
#undef ROW
        return;
    }
#endif
    const bool some = w >= WIDE_LANES && !lets;
    // Many pixels of a row at once: also of one three pixels wide, for the same sums cost less so than one by one.
    for (size_t x = fx; some && x <= ex; x += WIDE_LANES) {
        const size_t at = x + WIDE_LANES <= w ? x : w - WIDE_LANES;
        const U8 lane = STEPS + (uint32_t)at, in = (U8)(lane >= (uint32_t)x) & (U8)(lane <= (uint32_t)ex);
        const F8 px = __builtin_convertvector((I8)lane, F8) + 0.5f, ax = a.x - px, bx = b.x - px, cx = c.x - px;
        for (size_t y = fy; y <= ey; y++) {
            const float py = (float)(int32_t)y + 0.5f, ay = a.y - py, by_ = b.y - py, cy = c.y - py;
            const F8 u = (bx * cy - by_ * cx) * by, v = (cx * ay - cy * ax) * by, r = 1.f - u - v, near = u * a.near + v * b.near + r * c.near;
            LineF *z = (LineF *)(d->depth + y * w + at);
            LineU *of = (LineU *)(d->tri + y * w + at);
            const F8 was = *z;
            const U8 is = in & ~((U8)(u < 0.f) | (U8)(v < 0.f) | (U8)(r < 0.f)) & (U8)(near > was);
            *z = PICK(is, near, was);
            *of = (q->t & is) | (*of & ~is);
        }
    }
    if (some) return;
    for (size_t y = fy; y <= ey; y++) {
        const float py = (float)y + 0.5f, ay = a.y - py, by_ = b.y - py, cy = c.y - py;
        float *depth = d->depth + y * w;
        uint32_t *tri = d->tri + y * w;
        for (size_t x = fx; x <= ex; x++) {
            const float px = (float)x + 0.5f, u = ((b.x - px) * cy - by_ * (c.x - px)) * by, v = ((c.x - px) * ay - cy * (a.x - px)) * by, r = 1.f - u - v;
            if (u < 0.f || v < 0.f || r < 0.f) continue;
            const float near = u * a.near + v * b.near + r * c.near;
            if (!(near > depth[x]) || (lets && !d->ask->lets(d->ask->of, q->t, v3(u, v, r), x, y))) continue;
            depth[x] = near;
            tri[x] = q->t;
        }
    }
}
/// Draws one triangle on the rows from `top` to before `end`.
static inline void fill_in(const Draw *d, const Tile3 *q, size_t top, size_t end) {
    const At a = q->p[0], b = q->p[1], c = q->p[2];
    const float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    uint32_t from[2], to[2];
    if (area == 0.f || !isfinite(area) || !boxed(d, q, top, end, from, to)) return;
    const float by = 1.f / area;
    const uint32_t wide = to[0] - from[0], high = to[1] - from[1];
    const bool lets = d->ask && d->ask->lets && (!d->ask->holed || d->ask->holed(d->ask->of, q->t));
    if (wide > 1 || high > 1 || lets) { fill_more(d, q, from, to, by, lets); return; }
    // Most of a fine model seen small are one or two pixels wide and high: those here, the same sums in as few steps as there are.
    const float px = (float)(int32_t)from[0] + 0.5f, py = (float)(int32_t)from[1] + 0.5f;
    float *z = d->depth + from[1] * d->w + from[0];
    uint32_t *of = d->tri + from[1] * d->w + from[0];
    if (!(wide | high)) {
        const float u = ((b.x - px) * (c.y - py) - (b.y - py) * (c.x - px)) * by, v = ((c.x - px) * (a.y - py) - (c.y - py) * (a.x - px)) * by, r = 1.f - u - v, near = u * a.near + v * b.near + r * c.near;
        if (u < 0.f || v < 0.f || r < 0.f || !(near > *z)) return;
        *z = near;
        *of = q->t;
        return;
    }
    const R4 x = {px, px + (float)(int32_t)wide, px, px + (float)(int32_t)wide}, y = {py, py, py + (float)(int32_t)high, py + (float)(int32_t)high}, cx = c.x - x, cy = c.y - y;
    const R4 u = ((b.x - x) * cy - (b.y - y) * cx) * by, v = (cx * (a.y - y) - cy * (a.x - x)) * by, r = 1.f - u - v, near = u * a.near + v * b.near + r * c.near;
    // A box one pixel wide or high has the same pixel twice, and draws it twice.
    const size_t at[4] = {0, wide, high * d->w, high * d->w + wide};
    const R4 was = {z[at[0]], z[at[1]], z[at[2]], z[at[3]]};
    const I4 is = ~((I4)(u < 0.f) | (I4)(v < 0.f) | (I4)(r < 0.f)) & (I4)(near > was);
    for (int k = 0; k < 4; k++) if (is[k]) { z[at[k]] = near[k]; of[at[k]] = q->t; }
}
/// One that the camera stands in, cut where it stands: one or two of them.
static size_t cut(const Draw *d, size_t t, Tile3 out[2]) {
    V3 c[3], poly[4];
    size_t n = 0, many = 0;
    for (size_t k = 0; k < 3; k++) c[k] = seen_by(&d->cam->eye, AT(d->s->at, AT(d->s->corners, t * 3 + k)));
    for (int k = 0; k < 3; k++) {
        V3 a = c[k], b = c[(k + 1) % 3];
        if (a.c[2] > NEAR) { SPOT(poly, n) = a; n++; }
        if ((a.c[2] > NEAR) != (b.c[2] > NEAR)) {
            float f = (NEAR - a.c[2]) / (b.c[2] - a.c[2]);
            SPOT(poly, n) = v3(a.c[0] + (b.c[0] - a.c[0]) * f, a.c[1] + (b.c[1] - a.c[1]) * f, NEAR * 1.001f);
            n++;
        }
    }
    for (size_t i = 1; i + 1 < n && many < 2; i++) out[many++] = (Tile3){{put(d, poly[0]), put(d, SPOT(poly, i)), put(d, SPOT(poly, i + 1))}, (uint32_t)t};
    return many;
}
static void draw_tris(void *of, size_t from, size_t to) {
    const Draw *d = of;
    uint32_t some[FLOCK];
    for (size_t t = from; t < to; t++) { d->made.p[t].t = SEE_NONE; d->made.p[t].p[0].near = 0.f; }
    for (size_t t = from; t < to; t += FLOCK) for (size_t i = 0, n = some_of(d, t, to - t < FLOCK ? to - t : FLOCK, some); i < n; i++) {
        Tile3 *o = &d->made.p[some[i]];
        // One that is to be cut is told by a place that is no number.
        const int is = tile_of(d, some[i], o);
        if (is != 1) { o->t = SEE_NONE; o->p[0].near = is ? NAN : 0.f; }
    }
}
static void bin(Mem *m, Draw *d, size_t i) {
    uint32_t from[2], to[2];
    if (!boxed(d, &AT(d->made, i), 0, d->h, from, to)) return;
    for (size_t k = from[1] / BAND, end = to[1] / BAND; k <= end; k++) PUSH(m, d->bins[k], (uint32_t)i);
}
static void draw_bands(void *of, size_t from, size_t to) {
    const Draw *d = of;
    for (size_t band = from; band < to; band++) {
        const size_t top = band * BAND, end = d->h - top < BAND ? d->h : top + BAND;
        for (size_t j = 0; j < d->bins[band].n; j++) fill_in(d, &AT(d->made, d->bins[band].p[j]), top, end);
    }
}
SeeSeen see_seen(Mem *m, const Mesh *s, const SeeCam *cam, const size_t size[2], const SeeAsk *ask, unsigned threads) {
    Mem own;
    mem_open(&own);
    size_t w = size[0], h = size[1], n = s->corners.n / 3, bands = (h + BAND - 1) / BAND;
    SeeSeen out = {.w = w, .h = h};
    Floats at = {0};
    Ids later = {0};
    Tile3 two[2];
    SIZED(m, out.tri, w * h);
    SIZED(m, out.z, w * h);
    FILL(out.tri, SEE_NONE);
    FILL(out.z, -FLT_MAX);
    const size_t many = s->at.n;
    SIZED(&own, at, many * 5);
    uint32_t last = 0;
    for (size_t i = 0; i < s->corners.n; i++) last = s->corners.p[i] > last ? s->corners.p[i] : last;
    if (s->corners.n) (void)AT(s->at, last);
    Draw d = {.s = s, .cam = cam, .ask = ask, .w = w, .h = h, .at = {many, at.p, SPAN(at, many, many), SPAN(at, many * 2, many), SPAN(at, many * 3, many), SPAN(at, many * 4, many)}, .tri = out.tri.p, .depth = out.z.p};
    share(s->at.n, 4096, threads, draw_points, &d);
    // Those that are cut come after all others, as many threads as there are.
    if (threads < 2 && w && h) {
        uint32_t some[FLOCK];
        for (size_t t = 0; t < n; t += FLOCK) for (size_t i = 0, k = some_of(&d, t, n - t < FLOCK ? n - t : FLOCK, some); i < k; i++) { const int is = tile_of(&d, some[i], two); if (is == 1) fill_in(&d, two, 0, h); else if (is) PUSH(&own, later, some[i]); }
        for (size_t i = 0; i < later.n; i++) for (size_t k = 0, pieces = cut(&d, later.p[i], two); k < pieces; k++) fill_in(&d, &two[k], 0, h);
    } else if (w && h) {
        struct { Ids *p; size_t n, cap; } bins = {0};
        SIZED(&own, bins, bands);
        FILL(bins, (Ids){0});
        d.bins = bins.p;
        SIZED(&own, d.made, n);
        share(n, 1024, threads, draw_tris, &d);
        for (size_t t = 0; t < n; t++) { const Tile3 *q = &d.made.p[t]; if (q->t != SEE_NONE) bin(&own, &d, t); else if (isnan(q->p[0].near)) PUSH(&own, later, (uint32_t)t); }
        for (size_t i = 0; i < later.n; i++) for (size_t k = 0, pieces = cut(&d, later.p[i], two); k < pieces; k++) { PUSH(&own, d.made, two[k]); bin(&own, &d, d.made.n - 1); }
        share(bands, 1, threads, draw_bands, &d);
    }
    float *z = out.z.p;
    if (cam->eye.flat) for (size_t i = 0; i < out.z.n; i++) z[i] = z[i] == -FLT_MAX ? INFINITY : -z[i];
    else for (size_t i = 0; i < out.z.n; i++) { const float far = 1.f / z[i]; z[i] = z[i] == -FLT_MAX ? INFINITY : far; }
    mem_close(&own);
    return out;
}
V3 see_weights(V3 p, V3 a, V3 b, V3 c) {
    V3 e0 = sub(b, a), e1 = sub(c, a), e2 = sub(p, a);
    float d00 = dot(e0, e0), d01 = dot(e0, e1), d11 = dot(e1, e1), d20 = dot(e2, e0), d21 = dot(e2, e1), den = d00 * d11 - d01 * d01;
    if (fabsf(den) < 1e-24f) return v3(1.f, 0.f, 0.f);
    float v = withinf((d11 * d20 - d01 * d21) / den, 0.f, 1.f), w = withinf((d00 * d21 - d01 * d20) / den, 0.f, 1.f - v);
    return v3(1.f - v - w, v, w);
}

// ---- the picture
static const float DITHER[16] = {0.03f, 0.53f, 0.16f, 0.66f, 0.78f, 0.28f, 0.91f, 0.41f, 0.22f, 0.72f, 0.09f, 0.59f, 0.97f, 0.47f, 0.84f, 0.34f};
static const Data *layer(const Mesh *s, const char *name, uint32_t kind) { const Layer *l = mesh_layer(s, name); return l && l->data.kind == kind ? &l->data : NULL; }
typedef struct {
    const BodyOf *b;
    const Mesh *s;
    const SeeCam *cam;
    const Ids *slot;
    const V2s *uv;
    const V3s *normal;
    const Rgbas *color;
    Linear line;
    const SeeSeen *g, *shade;
    const SeeCam *lamp;
    V3 key, rim;
    float reach, power;
    bool clean;
    V2 ring[12];
    size_t w, h, bw, bh, fine;
    float (*lit)[4];
    Rgba *out;
    float *bare;                                 // or NULL: the light alone
    const uint8_t *only;
    const SeeClay *clay;                         // or NULL: that light and no other
    const Wide *all;                             // or NULL: of a thing light goes about in, all its triangles
} Shot;
static const Material *mat_of(const Shot *s, size_t t) {
    size_t i = s->slot && t < s->slot->n ? s->slot->p[t] : 0;
    return i < s->b->looks.n ? &s->b->looks.p[i] : NULL;
}
static V2 uv_at(const Shot *s, size_t t, V3 c) {
    V2 o = {{0}};
    if (s->uv) for (int k = 0; k < 2; k++) o.c[k] = AT(*s->uv, t * 3).c[k] * c.c[0] + AT(*s->uv, t * 3 + 1).c[k] * c.c[1] + AT(*s->uv, t * 3 + 2).c[k] * c.c[2];
    return o;
}
static bool sheds(const void *of, uint32_t t) { const Material *m = mat_of(of, t); return m && material_sheds(m); }
static bool gone(const Material *m) { return m->holes != HOLES_NONE || m->glass > 0.f; }
/// What lets light through is not in the first picture: it is laid over it, or it would be a grid of dots.
static bool lets(const void *of, uint32_t t, V3 c, size_t x, size_t y) {
    const Shot *s = of;
    const Material *m = mat_of(s, t);
    return !m || !gone(m) || (!(m->glass > 0.f) && !material_sheds(m) && material_there(m, &s->line, uv_at(s, t, c), 1.f) > DITHER[y % 4 * 4 + x % 4]);
}
static bool holed(const void *of, uint32_t t) { const Material *m = mat_of(of, t); return m && gone(m); }
static bool pane(const void *of, uint32_t t) { const Material *m = mat_of(of, t); return m && m->glass > 0.f; }
/// Two large lamps, wider the rougher.
static float lamp_at(V3 d, float rough, V3 to, float wide_) { float k = 1.f + 60.f * cube(1.f - rough); return expf((dot(d, to) - 1.f) * k / wide_); }
/// The studio round a thing, as a mirror of a roughness sees it.
static float room(V3 d, float rough, V3 key, V3 rim, float power) {
    float soft = 0.12f + rough * 0.9f, up = withinf((d.c[2] + 0.12f) / soft, -1.f, 1.f) * 0.5f + 0.5f, base = 0.16f + (0.62f + 0.25f * mostf(d.c[2], 0.f)) * up;
    return base + power * (2.6f - 1.7f * rough) * lamp_at(d, rough, key, 5.f) + 1.1f * (1.f - 0.6f * rough) * lamp_at(d, rough, rim, 3.f);
}
static V3 mixed(const V3s *v, size_t k, V3 c) {
    V3 a = AT(*v, k), b = AT(*v, k + 1), d = AT(*v, k + 2), o;
    for (int j = 0; j < 3; j++) o.c[j] = a.c[j] * c.c[0] + b.c[j] * c.c[1] + d.c[j] * c.c[2];
    return o;
}
static V3 leaning(const Shot *s, size_t k, const Tri3 *q, V3 n, V3 bump) {
    V3 e1 = sub(q->p[1], q->p[0]), e2 = sub(q->p[2], q->p[0]);
    const float *a = AT(*s->uv, k).c, *b = AT(*s->uv, k + 1).c, *c = AT(*s->uv, k + 2).c;
    float d1[2] = {b[0] - a[0], b[1] - a[1]}, d2[2] = {c[0] - a[0], c[1] - a[1]}, det = d1[0] * d2[1] - d1[1] * d2[0];
    if (!(fabsf(det) > 1e-12f)) return n;
    V3 tan = mul(sub(mul(e1, d2[1]), mul(e2, d1[1])), 1.f / det);
    tan = unit(sub(tan, mul(n, dot(tan, n))));
    V3 bit = mul(cross(n, tan), copysignf(1.f, det));
    return unit(add(add(mul(tan, bump.c[0]), mul(bit, bump.c[1])), mul(n, bump.c[2])));
}
static float shadow(const Shot *s, V3 q, V3 n) {
    static const float J[4][2] = {{-0.7f, -0.7f}, {0.7f, -0.7f}, {-0.7f, 0.7f}, {0.7f, 0.7f}};
    V2 l = see_at(s->lamp, q);
    float zl = see_far(s->lamp, q), open = 0.f, off = s->reach * 0.004f;
    // A dot of the shadow is as deep as the surface leans under it.
    if (s->clean) { const float c = mostf(fabsf(dot(n, s->lamp->eye.back)), 0.12f); off += s->reach * 0.0045f * sqrtf(1.f - c * c) / c; }
    for (int i = 0; i < 4; i++) {
        int64_t x = whole((double)(l.c[0] * 512.f + J[i][0])), y = whole((double)(l.c[1] * 512.f + J[i][1]));
        bool hid = x >= 0 && x < LAMP && y >= 0 && y < LAMP && s->shade->z.p[y * LAMP + x] < zl - off;
        open += hid ? 0.f : 0.25f;
    }
    return open;
}
/// How much of what is just round a pixel stands nearer than it.
static float crease(const Shot *s, size_t i, V3 n) {
    const Eye *e = &s->cam->eye;
    size_t x = i % s->bw, y = i / s->bw;
    float z = s->g->z.p[i], near = mostf(see_pixel(s->cam, s->bw, z), 1e-9f), rad = withinf(s->reach * 0.03f / near, 2.f, (float)s->bh * 0.08f);
    // Clean, the same four ways in each pixel of the picture: no weave of its own.
    float turn = (s->clean ? (float)(y % 2 * 2 + x % 2) * 0.25f : DITHER[y % 4 * 4 + x % 4]) * 6.28318530717958647692528676655900577f, ts = sinf(turn), tc = cosf(turn), slope = rad * near, hid = 0.f;
    // Where the surface itself would be there, by how it faces.
    V3 nf = v3(dot(n, e->right), dot(n, e->up), mostf(dot(n, e->back), 0.15f));
    for (int k = 0; k < 12; k++) {
        float rx = s->ring[k].c[0], ry = s->ring[k].c[1], ox = (rx * tc - ry * ts) * rad, oy = (rx * ts + ry * tc) * rad, sx = (float)x + ox, sy = (float)y + oy;
        if (sx < 0.f || sy < 0.f || sx >= (float)s->bw || sy >= (float)s->bh) continue;
        float z2 = AT(s->g->z, (size_t)sy * s->bw + (size_t)sx);
        if (!isfinite(z2)) continue;
        float by = z + (ox * near * nf.c[0] - oy * near * nf.c[1]) / nf.c[2] - z2;
        if (by > slope * 0.06f) hid += mostf(1.f - leastf(by / (slope * 3.f), 1.f), 0.f);
    }
    return 1.f - leastf(hid / 12.f * 1.5f, 0.85f);
}
/// What the main light gives more, or less, by going about under a surface, for each colour, where on it alone it would be `own`: from a little under it towards the lamp, out where that ends, by how
/// thick it is there and how far each colour goes in it (render/trace.c, `wander`). So a thin edge glows from behind, and where the light ends is no hard line.
static V3 under(const Shot *s, const Material *m, V3 p, V3 flat, V3 color, float soft, float own) {
    const V3 in = sub(p, mul(flat, 0.3f * soft));
    float thick = 0.f, lit = 1.f;
    Hit h;
    if (wide_ray(s->all, in, s->key, FLT_MAX, &h)) {
        const V3 out = unit(face_way(s->s, h.tri));
        const float turn = dot(out, s->key);
        // A face met from outside first is another thing, that stands on it.
        lit = turn > 0.f && mat_of(s, h.tri) == m ? (0.3f + 0.7f * turn) * shadow(s, add(in, mul(s->key, h.t + s->reach * 0.002f)), out) : 0.f;
        thick = h.t;
    }
    V3 o;
    for (int j = 0; j < 3; j++) {
        const float a = withinf(color.c[j], 0.002f, 0.995f), far = soft * (0.25f + 0.75f * a) / (1.9f - a + 3.5f * sq(a - 0.8f));
        o.c[j] = -0.5f * own + 0.5f * lit * (0.25f * expf(-thick / far) + 0.75f * expf(-thick / (3.f * far)));
    }
    return o;
}
static const float CLAY[3] = {1.f, .98f, .94f};
/// `through`: of a pane, how much of what is behind it comes through; NULL: it is a thing like others.
static void light_pixel(const Shot *s, size_t i, float out[4], V3 *through) {
    const Eye *e = &s->cam->eye;
    size_t t = s->g->tri.p[i], x = i % s->bw, y = i / s->bw;
    out[0] = out[1] = out[2] = out[3] = 0.f;
    if (t == SEE_NONE) return;
    out[3] = 1.f;
    V3 o, d;
    see_ray(s->cam, ((float)x + 0.5f) / (float)s->bw, ((float)y + 0.5f) / (float)s->bh, &o, &d);
    V3 p = add(o, mul(d, e->flat ? s->g->z.p[i] : s->g->z.p[i] / mostf(-dot(d, e->back), 1e-6f)));
    Tri3 q = review_tri(s->s, t);
    V3 c = see_weights(p, q.p[0], q.p[1], q.p[2]), flat = unit(cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0])));
    V3 n = s->normal ? unit(mixed(s->normal, t * 3, c)) : flat;
    if (dot(n, flat) < 0.f && dot(n, flat) < -0.2f) n = flat;
    V3 tint = v3(1.f, 0.f, 0.f);
    if (s->color) {
        const uint8_t *a = AT(*s->color, t * 3).c, *b = AT(*s->color, t * 3 + 1).c, *f = AT(*s->color, t * 3 + 2).c;
        for (int j = 0; j < 3; j++) tint.c[j] = ((float)a[j] * c.c[0] + (float)b[j] * c.c[1] + (float)f[j] * c.c[2]) / 255.f;
    }
    const Material *m = mat_of(s, t);
    if (!m) { out[0] = out[1] = out[2] = 0.5f; return; }
    // What a figure was given no paint for is neither worn nor dirty; a painted one's own layer says wear and dirt, which its pictures already show;
    // a file with no colour on its corners has none to lay over its pictures.
    if (m->tint && ((s->b->painted && !m->dyed) || !s->color)) tint = v3(1.f, 1.f, 1.f);
    else if (!(m->tint || m->wear.is || m->dirt.is)) tint = v3(0.f, 0.f, 0.f);
    Read r;
    material_read(m, &s->line, uv_at(s, t, c), tint, m->ior, 0.02f, FLT_MAX, &r);
    if (r.bumped && s->uv) n = leaning(s, t * 3, &q, n, r.bump);
    V3 v = mul(d, -1.f);
    // The far side of a thin thing is lit as what is seen.
    bool behind = dot(flat, v) < 0.f;
    if (behind) n = mul(n, -1.f);
    // Through a hole one sees a thing's inside, which is darker: an eye's hole is a hole.
    if (s->clay) { const float is = see_clay(s->clay, i, n) * (behind ? .55f : 1.f); for (int j = 0; j < 3; j++) out[j] = is * CLAY[j]; return; }
    float nv = mostf(dot(n, v), 0.02f), lit = shadow(s, add(p, mul(flat, s->reach * 0.002f * (behind ? -1.f : 1.f))), flat), dark = crease(s, i, n);
    const Surface *f = &r.surface;
    V3 key = s->key, rim = s->rim;
    float rough = sqrtf(f->alpha);
    float dif = dark * (0.34f + 0.30f * (n.c[2] * 0.5f + 0.5f)) + s->power * 0.85f * mostf(dot(n, key), 0.f) * lit + 0.22f * mostf(dot(n, rim), 0.f) * dark;
    V3 more = {{0.f, 0.f, 0.f}};
    if (s->all && r.soft > 0.f && !behind && !through) more = mul(under(s, m, p, flat, f->color, r.soft, mostf(dot(n, key), 0.f) * lit), s->power * 0.85f);
    V3 back = sub(mul(n, 2.f * dot(n, v)), v), half = unit(add(key, v));
    // Clean, half of it: as bright as the lamps ask, metals came out twice as light as in Blender's studio.
    float env = room(back, rough, key, rim, s->power * (0.35f + 0.65f * lit)) * (0.35f + 0.65f * dark) * (s->clean ? 0.5f : 1.f);
    float nh = mostf(dot(n, half), 0.f), nl = mostf(dot(n, key), 0.f), a2 = mostf(f->alpha * f->alpha, 1e-4f);
    float glint = leastf(a2 / (3.14159265358979323846264338327950288f * sq(nh * nh * (a2 - 1.f) + 1.f)) * 0.25f / mostf(mostf(nv, nl), 0.1f), 6.f) * nl * lit * s->power;
    float fr5 = fifth(1.f - nv);
    // How much of the room a rough thing gives back (Karis's fit): along a rough skin far less than a mirror does, or every edge that turns away is white.
    const float fit[2] = {rough * -0.0275f + 0.0425f, rough * -0.572f + 1.04f}, a004 = leastf(sq(1.f - rough), exp2f(-9.28f * nv)) * (1.f - rough) + fit[0], sa = -1.04f * a004 + fit[1], sb = 1.04f * a004 + rough * 0.022f - 0.04f;
    if (through) {
        // Clear glass gives nothing back of its own but what is mirrored in it.
        const V3 k = material_tint(m, &s->line, uv_at(s, t, c));
        const float clear_ = withinf(material_clear(m, uv_at(s, t, c)), 0.f, 1.f) * (1.f - withinf(f->shine + (1.f - f->shine) * fr5, 0.f, 1.f));
        for (int j = 0; j < 3; j++) through->c[j] = clear_ * withinf(k.c[j], 0.f, 1.f);
        dif *= 1.f - withinf(material_clear(m, uv_at(s, t, c)), 0.f, 1.f);
    }
    // What a bump throws back into the skin itself does not come from the room.
    const float over = dot(back, behind ? mul(flat, -1.f) : flat), clear = over < 0.f ? sq(mostf(1.f + 2.f * over, 0.f)) : 1.f;
    for (int j = 0; j < 3; j++) {
        float f0 = f->shine * (1.f - f->metal) + f->color.c[j] * f->metal, fr = f0 + mostf(mostf(1.f - rough, f0), 0.f) * fr5 - f0 * fr5;
        out[j] = f->color.c[j] * (1.f - f->metal) * (dif + more.c[j]) + (f0 * sa + sb) * env * clear + fr * glint + r.emit.c[j] + f->coat * (0.04f + 0.96f * fr5) * env * 0.6f;
    }
}
typedef struct { const Shot *s; Shot over; const SeeSeen *under; } Panes;
/// The nearest pane before what stands there: what it throws back, and what comes through it, in its colour.
static void pane_some(void *of, size_t from, size_t to) {
    const Panes *w = of;
    const Shot *s = w->s;
    for (size_t i = from; i < to; i++) {
        const size_t t = w->over.g->tri.p[i];
        if (t == SEE_NONE || (s->only && !s->only[i]) || (w->under->tri.p[i] != SEE_NONE && w->under->z.p[i] < w->over.g->z.p[i])) continue;
        V3 through = v3(0.f, 0.f, 0.f);
        float *under = s->lit[i], own[4];
        light_pixel(&w->over, i, own, &through);
        const float holds = 1.f - (through.c[0] + through.c[1] + through.c[2]) / 3.f, all = withinf(mostf(holds + under[3] * (1.f - holds), mostf(mostf(own[0], own[1]), own[2])), 1e-3f, 1.f);
        for (int j = 0; j < 3; j++) under[j] = (own[j] + under[j] * under[3] * through.c[j]) / all;
        under[3] = all;
    }
}
/// Cards of light, every one before what stands there and in no order: their light is added up, and little of what is behind them is hidden.
/// `pane`: the nearest pane, or NULL; `before`: those before it and no others, else those behind it.
typedef struct { const Shot *s; const SeeSeen *under, *pane; bool before; Ids tris; const V2s *at; } Sheds;
static void shed_some(void *of, size_t from, size_t to) {
    const Sheds *w = of;
    const Shot *s = w->s;
    const Eye *e = &s->cam->eye;
    const size_t top = from / s->bw, end = to / s->bw;
    Mem m;
    mem_open(&m);
    struct { V3 *p; size_t n, cap; } sent = {0};
    Floats lets = {0};
    SIZED(&m, sent, to - from);
    SIZED(&m, lets, to - from);
    FILL(lets, 1.f);
    for (size_t k = 0; k < w->tris.n; k++) {
        const size_t t = w->tris.p[k];
        float lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX};
        bool behind = false;
        const Tri3 q = review_tri(s->s, t);
        for (size_t c = 0; c < 3; c++) {
            const V2 p = AT(*w->at, k * 3 + c);
            behind |= !e->flat && see_far(s->cam, q.p[c]) <= 1e-5f;
            for (int j = 0; j < 2; j++) { lo[j] = leastf(lo[j], p.c[j]); hi[j] = mostf(hi[j], p.c[j]); }
        }
        // One that reaches past the eye may be anywhere.
        const float W = (float)s->bw, H = (float)s->bh;
        const size_t x0 = behind ? 0 : place((double)withinf(lo[0] * W - 1.f, 0.f, W)), x1 = behind ? s->bw : place((double)withinf(hi[0] * W + 2.f, 0.f, W));
        size_t y0 = behind ? 0 : place((double)withinf(lo[1] * H - 1.f, 0.f, H)), y1 = behind ? s->bh : place((double)withinf(hi[1] * H + 2.f, 0.f, H));
        if (y0 < top) y0 = top;
        if (y1 > end) y1 = end;
        const V3 n = cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0]));
        const Material *a = mat_of(s, t);
        for (size_t y = y0; y < y1; y++) for (size_t x = x0; x < x1; x++) {
            const size_t i = y * s->bw + x;
            if (s->only && !s->only[i]) continue;
            V3 o, d;
            see_ray(s->cam, ((float)x + .5f) / W, ((float)y + .5f) / H, &o, &d);
            const float slant = dot(n, d), far = dot(n, sub(q.p[0], o)) / slant;
            if (!(fabsf(slant) > 0.f) || !(far > 0.f) || !(far < FLT_MAX)) continue;
            const float z = e->flat ? far : far * -dot(d, e->back);
            if (w->under->tri.p[i] != SEE_NONE && w->under->z.p[i] < z) continue;
            if (w->pane && (w->pane->tri.p[i] == SEE_NONE || z < w->pane->z.p[i]) != w->before) continue;
            const V3 p = add(o, mul(d, far));
            bool in = true;
            for (size_t j = 0; j < 3 && in; j++) in = dot(cross(sub(q.p[(j + 1) % 3], q.p[j]), sub(p, q.p[j])), n) >= 0.f;
            if (!in) continue;
            const V3 c = see_weights(p, q.p[0], q.p[1], q.p[2]);
            const V2 uv = uv_at(s, t, c);
            const float there = withinf(material_there(a, &s->line, uv, 1.f), 0.f, 1.f);
            if (there <= 0.f) continue;
            Read r;
            material_read(a, &s->line, uv, v3(1.f, 1.f, 1.f), a->ior, .02f, FLT_MAX, &r);
            for (int j = 0; j < 3; j++) sent.p[i - from].c[j] += there * (r.emit.c[j] + .5f * r.surface.color.c[j] * (1.f - r.surface.metal));
            lets.p[i - from] *= 1.f - there;
        }
    }
    for (size_t i = from; i < to; i++) {
        const float left = lets.p[i - from];
        V3 l = sent.p[i - from];
        float top_ = mostf(mostf(l.c[0], l.c[1]), l.c[2]);
        if (left >= 1.f) continue;
        // No brighter than keeps its colour, and what is brighter still seen to be.
        const float bent = 1.f - expf(-1.3f * top_);
        if (top_ > 0.f) { l = mul(l, bent / top_); top_ = bent; }
        float *under = s->lit[i];
        // As bright as it is, and no more there than that: over another ground it is as it is over this.
        const float all = withinf(mostf(1.f - left + under[3] * left, top_), 1e-3f, 1.f);
        for (int j = 0; j < 3; j++) under[j] = (l.c[j] + under[j] * under[3] * left) / all;
        under[3] = all;
    }
    mem_close(&m);
}
static void light_some(void *of, size_t from, size_t to) { const Shot *s = of; for (size_t i = from; i < to; i++) if (!s->only || s->only[i]) light_pixel(s, i, s->lit[i], NULL); else for (int k = 0; k < 4; k++) s->lit[i][k] = 0.f; }
static void shown_some(void *of, size_t from, size_t to) {
    const Shot *s = of;
    float k = 1.f / (float)(s->fine * s->fine);
    for (size_t i = from; i < to; i++) {
        size_t x = i % s->w, y = i / s->w;
        float sum[4] = {0};
        for (size_t yy = y * s->fine; yy < (y + 1) * s->fine; yy++) for (size_t xx = x * s->fine; xx < (x + 1) * s->fine; xx++) {
            const float *p = s->lit[yy * s->bw + xx];
            // Each held to what a screen shows, so one spark is not a whole pixel.
            for (int j = 0; j < 3; j++) sum[j] += leastf(p[j] / (1.f + mostf(p[j] - 0.75f, 0.f) * 0.8f), 1.f) * p[3];
            sum[3] += p[3];
        }
        if (s->bare) { s->bare[i] = sum[3] > 0.f ? (.2126f * sum[0] + .7152f * sum[1] + .0722f * sum[2]) / sum[3] : 0.f; continue; }
        s->out[i] = (Rgba){{0}};
        if (sum[3] <= 0.f) continue;
        // The grey that every surface shines with is taken off again, as art_render's neutral tone does.
        float mean[3] = {sum[0] / sum[3], sum[1] / sum[3], sum[2] / sum[3]}, low = leastf(leastf(mean[0], mean[1]), mean[2]), off = s->clay ? 0.f : low < 0.08f ? low - 6.25f * low * low : 0.04f;
        for (int j = 0; j < 3; j++) s->out[i].c[j] = (uint8_t)place((double)roundf(material_to_srgb(withinf(mean[j] - off, 0.f, 1.f)) * 255.f));
        s->out[i].c[3] = (uint8_t)place((double)roundf(sum[3] * k * 255.f));
    }
}
static V3 from_side(const Eye *e, float turn, float tilt) {
    float st = sinf(to_radians(turn)), ct = cosf(to_radians(turn)), sp = sinf(to_radians(tilt)), cp = cosf(to_radians(tilt));
    return unit(add(add(mul(e->right, st * cp), mul(e->back, ct * cp)), mul(e->up, sp)));
}
static SeePhoto shot_of(Mem *m, const BodyOf *b, const Mesh *s, const SeeCam *cam, const size_t size[2], size_t fine, SeeLight light, const Flags *only, unsigned threads, SeeSeen *seen, float *bare) {
    Mem own;
    mem_open(&own);
    fine = fine < 1 ? 1 : fine > 4 ? 4 : fine;
    SeePhoto out = {.w = size[0], .h = size[1]};
    Shot t = {.b = b, .s = s, .cam = cam, .w = size[0], .h = size[1], .bw = size[0] * fine, .bh = size[1] * fine, .fine = fine, .power = light.key, .clean = light.clean, .only = only ? SPAN(*only, 0, size[0] * fine * size[1] * fine) : NULL};
    const Data *l;
    if ((l = layer(s, "mat", OF_U32))) t.slot = &l->u32;
    if ((l = layer(s, "uv", OF_V2))) t.uv = &l->v2;
    if ((l = layer(s, "normal", OF_V3))) t.normal = &l->v3;
    if ((l = layer(s, "color", OF_RGBA8))) t.color = &l->rgba;
    material_linear(&t.line);
    bool asks = false, glass = false, soft = false;
    for (size_t i = 0; i < b->looks.n; i++) { asks |= gone(&b->looks.p[i]); glass |= b->looks.p[i].glass > 0.f; soft |= b->looks.p[i].soft > 0.f; }
    SeeSeen g = see_seen(&own, s, cam, (size_t[2]){t.bw, t.bh}, asks ? &(SeeAsk){&t, NULL, lets, holed} : NULL, threads);
    // The main light's own view, for shadows.
    t.key = from_side(&cam->eye, light.turn, light.tilt);
    t.rim = from_side(&cam->eye, 150.f, 30.f);
    View v = eye_view();
    v.turn = degrees(atan2f(t.key.c[0], -t.key.c[1]));
    v.tilt = degrees(asinf(withinf(t.key.c[2], -1.f, 1.f)));
    v.flat = true;
    v.fill = 0.98f;
    size_t side[2] = {LAMP, LAMP};
    SeeCam lamp = see_around(&own, s->at.p, s->at.n, &v, side);
    // Glass throws no shadow on what lies in it, and a leaf card that of its leaf.
    if (light.clay) see_clay_whole(&g);
    const SeeClay clay = light.clay ? see_clay_of(s, cam, &g, light) : (SeeClay){0};
    if (light.clay) t.clay = &clay;
    SeeSeen shade = light.clay ? (SeeSeen){0} : see_seen(&own, s, &lamp, side, asks ? &(SeeAsk){&t, NULL, lets, holed} : NULL, threads);
    Wide all;
    if (soft && !light.clay) { all = bvh_wide_of(&own, mesh_places(s->at, s->corners), threads); t.all = &all; }
    Box3 box;
    t.reach = mesh_box(s, &box) ? len(sub(box.hi, box.lo)) : 1.f;
    for (int i = 0; i < 12; i++) { float a = (float)i * 2.399963f, r = sqrtf(((float)i + 0.5f) / 12.f); t.ring[i] = (V2){{r * cosf(a), r * sinf(a)}}; }
    struct { float (*p)[4]; size_t n, cap; } lit = {0};
    SIZED(&own, lit, t.bw * t.bh);
    SIZED(m, out.px, t.w * t.h);
    t.g = &g;
    t.shade = &shade;
    t.lamp = &lamp;
    t.lit = lit.p;
    t.out = out.px.p;
    t.bare = bare;
    share(lit.n, 2048, threads, light_some, &t);
    Sheds cards = {.s = &t, .under = &g};
    V2s places = {0};
    for (uint32_t k = 0; !light.clay && asks && k < s->corners.n / 3; k++) if (sheds(&t, k)) {
        PUSH(&own, cards.tris, k);
        const Tri3 q = review_tri(s, k);
        for (size_t c = 0; c < 3; c++) PUSH(&own, places, see_at(cam, q.p[c]));
    }
    cards.at = &places;
    if (glass) {
        const SeeSeen before = see_seen(&own, s, cam, (size_t[2]){t.bw, t.bh}, &(SeeAsk){&t, pane, NULL, NULL}, threads);
        Panes over = {.s = &t, .over = t, .under = &g};
        over.over.g = &before;
        cards.pane = &before;
        if (cards.tris.n) share(lit.n, t.bw * 16, threads, shed_some, &cards);
        share(lit.n, 2048, threads, pane_some, &over);
        cards.before = true;
        if (cards.tris.n) share(lit.n, t.bw * 16, threads, shed_some, &cards);
    } else if (cards.tris.n) share(lit.n, t.bw * 16, threads, shed_some, &cards);
    share(out.px.n, 1024, threads, shown_some, &t);
    if (seen && asks) *seen = see_seen(m, s, cam, (size_t[2]){t.bw, t.bh}, NULL, threads);
    else if (seen) {
        *seen = (SeeSeen){.w = g.w, .h = g.h};
        SIZED(m, seen->tri, g.tri.n);
        SIZED(m, seen->z, g.z.n);
        copy(seen->tri.p, g.tri.p, g.tri.n * sizeof *g.tri.p);
        copy(seen->z.p, g.z.p, g.z.n * sizeof *g.z.p);
    }
    mem_close(&own);
    return out;
}
SeePhoto see_photo(Mem *m, const BodyOf *b, const Mesh *s, const SeeCam *cam, const size_t size[2], size_t fine, SeeLight light, unsigned threads) { return shot_of(m, b, s, cam, size, fine, light, NULL, threads, NULL, NULL); }
SeePhoto see_lit(Mem *m, const BodyOf *b, const Mesh *s, const SeeCam *cam, const size_t size[2], SeeLight light, const Flags *only, unsigned threads, SeeSeen *seen) { return shot_of(m, b, s, cam, size, 1, light, only, threads, seen, NULL); }
Floats see_bare(Mem *m, const BodyOf *b, const Mesh *s, const SeeCam *cam, const size_t size[2], size_t fine, SeeLight light, unsigned threads) {
    Floats out = {0};
    SIZED(m, out, size[0] * size[1]);
    (void)shot_of(m, b, s, cam, size, fine, light, NULL, threads, NULL, out.p);
    return out;
}
typedef struct { const Mesh *s; const SeeCam *cam; const SeeSeen *g; const V3s *normal; V3 *out; } Facing;
static void facing_some(void *of, size_t from, size_t to) {
    const Facing *f = of;
    const Eye *e = &f->cam->eye;
    for (size_t i = from; i < to; i++) {
        size_t t = f->g->tri.p[i];
        f->out[i] = (V3){{0}};
        if (t == SEE_NONE) continue;
        V3 o, d, n;
        Tri3 q = review_tri(f->s, t);
        see_ray(f->cam, ((float)(i % f->g->w) + 0.5f) / (float)f->g->w, ((float)(i / f->g->w) + 0.5f) / (float)f->g->h, &o, &d);
        V3 p = add(o, mul(d, e->flat ? f->g->z.p[i] : f->g->z.p[i] / mostf(-dot(d, e->back), 1e-6f)));
        if (f->normal) { V3 w = see_weights(p, q.p[0], q.p[1], q.p[2]); n = unit(add(add(mul(AT(*f->normal, t * 3), w.c[0]), mul(AT(*f->normal, t * 3 + 1), w.c[1])), mul(AT(*f->normal, t * 3 + 2), w.c[2]))); }
        else n = unit(cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0])));
        f->out[i] = v3(dot(n, e->right), dot(n, e->up), dot(n, e->back));
    }
}
V3s see_facing(Mem *m, const Mesh *s, const SeeCam *cam, const SeeSeen *g, unsigned threads) {
    V3s out = {0};
    const Data *l = layer(s, "normal", OF_V3);
    SIZED(m, out, g->w * g->h);
    share(out.n, 2048, threads, facing_some, &(Facing){s, cam, g, l ? &l->v3 : NULL, out.p});
    return out;
}

// ---- on a sheet
/// Letters three wide and five high, row by row from the top.
static const uint16_t LETTER[128] = {
    ['0'] = 31599, ['1'] = 11415, ['2'] = 29671, ['3'] = 29391, ['4'] = 23497, ['5'] = 31183, ['6'] = 31215, ['7'] = 29330, ['8'] = 31727, ['9'] = 31695,
    ['A'] = 11245, ['B'] = 27566, ['C'] = 14627, ['D'] = 27502, ['E'] = 31143, ['F'] = 31140, ['G'] = 14699, ['H'] = 23533, ['I'] = 29847, ['J'] = 4714,
    ['K'] = 23469, ['L'] = 18727, ['M'] = 24557, ['N'] = 27501, ['O'] = 11114, ['P'] = 27556, ['Q'] = 11123, ['R'] = 27565, ['S'] = 14478, ['T'] = 29842,
    ['U'] = 23407, ['V'] = 23402, ['W'] = 23549, ['X'] = 23213, ['Y'] = 23186, ['Z'] = 29351, ['.'] = 2, [','] = 20, ['-'] = 448, ['+'] = 1488,
    [':'] = 1040, ['%'] = 21157, ['/'] = 4772, ['_'] = 7, ['#'] = 24445, ['('] = 5265, [')'] = 17556, ['='] = 3640, ['\''] = 9216
};
SeePaper see_paper(Mem *m, size_t w, size_t h) {
    SeePaper p = {.w = w, .h = h};
    SIZED(m, p.px, w * h);
    FILL(p.px, GROUND);
    return p;
}
void see_dot(SeePaper *p, int64_t x, int64_t y, Rgba c) {
    if (x < 0 || y < 0 || x >= (int64_t)p->w || y >= (int64_t)p->h) return;
    Rgba *d = &AT(p->px, (size_t)y * p->w + (size_t)x);
    uint32_t a = c.c[3];
    for (int k = 0; k < 3; k++) d->c[k] = (uint8_t)((c.c[k] * a + d->c[k] * (255 - a)) / 255);
    d->c[3] = 255;
}
void see_put(SeePaper *p, const SeePhoto *of, size_t x, size_t y) { for (size_t j = 0; j < of->h; j++) for (size_t i = 0; i < of->w; i++) see_dot(p, (int64_t)(x + i), (int64_t)(y + j), AT(of->px, j * of->w + i)); }
void see_fill(SeePaper *p, size_t x, size_t y, size_t w, size_t h, Rgba c) {
    for (size_t j = y; j < y + h && j < p->h; j++) for (size_t i = x; i < x + w && i < p->w; i++) see_dot(p, (int64_t)i, (int64_t)j, c);
}
void see_frame(SeePaper *p, int64_t x, int64_t y, int64_t w, int64_t h, Rgba c) {
    for (int64_t i = 0; i < w; i++) { see_dot(p, x + i, y, c); see_dot(p, x + i, y + h - 1, c); }
    for (int64_t j = 0; j < h; j++) { see_dot(p, x, y + j, c); see_dot(p, x + w - 1, y + j, c); }
}
int64_t see_say(SeePaper *p, const char *text, int64_t x, int64_t y, int64_t big, Rgba c) {
    int64_t n = 0, k = 0;
    for (const char *t = text; *t; t++) n += (*t & 0xc0) != 0x80;
    int64_t wide_ = n * 4 * big + big;
    for (int64_t j = 0; j < 7 * big; j++) for (int64_t i = 0; i < wide_; i++) see_dot(p, x + i, y + j, (Rgba){{18, 19, 22, 200}});
    for (const char *t = text; *t; t++) {
        uint8_t ch = (uint8_t)*t;
        if ((ch & 0xc0) == 0x80) continue;
        uint16_t bits = ch < 128 ? LETTER[ch >= 'a' && ch <= 'z' ? ch - 32 : ch] : 0;
        for (int64_t r = 0; r < 5; r++) for (int64_t q = 0; q < 3; q++) {
            if (!(bits >> (14 - (r * 3 + q)) & 1)) continue;
            for (int64_t j = 0; j < big; j++) for (int64_t i = 0; i < big; i++) see_dot(p, x + big + (k * 4 + q) * big + i, y + big + r * big + j, c);
        }
        k++;
    }
    return wide_;
}
static Bytes packed(Mem *m, size_t w, size_t h, uint8_t kind, const void *px, size_t n) {
    Bytes out = {0};
    Wrong why;
    if (!png_write(m, &(PngAsk){.wide = (uint32_t)w, .high = (uint32_t)h, .kind = kind, .bits = 8, .how = PNG_QUICK}, px, n, &out, &why)) give_up(why.why);
    return out;
}
Bytes see_png(Mem *m, const SeePaper *p) {
    Bytes rgb = {0};
    SIZED(m, rgb, p->px.n * 3);
    for (size_t i = 0; i < p->px.n; i++) memcpy(rgb.p + i * 3, p->px.p[i].c, 3);
    return packed(m, p->w, p->h, PNG_RGB, rgb.p, rgb.n);
}
Bytes see_clear(Mem *m, const SeePhoto *p) { return packed(m, p->w, p->h, PNG_RGBA, p->px.p, p->px.n * 4); }
