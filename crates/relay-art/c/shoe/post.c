// What a foot in a high heel stands on: a thin sole that goes down over its shank to the ball, a heel of one shape or another under its back, a
// platform under the ball, or a wedge under all of it. A sole lies along the foot and is made on the flat one; what goes down to the floor is made as it
// stands there and brought back (`shoe_arch_back`). The C of src/rig/shoe/post.rs.
#include "shoe/in.h"

#define WALLS(of, ...) ({ Rows rows_ = {0}; const V3s list_[] = {__VA_ARGS__}; for (size_t r_ = 0; r_ < sizeof list_ / sizeof *list_; r_++) PUSH(&own, rows_, list_[r_]); shoe_walls(m, o, rows_, of); })

/// A place on the shoe as it was made, `base` its sole's thickness, as it stands: up from the floor.
static V3 stood(const Stand *s, float base, V3 p) { float q[2]; shoe_arch_to(&s->arch, (const float[2]){p.c[1], p.c[2] - base}, q); return v3(p.c[0], q[0], q[1] + s->floor); }
static V3 laid(const Stand *s, float base, V3 p) { float q[2]; shoe_arch_back(&s->arch, (const float[2]){p.c[1], p.c[2] - s->floor}, q); return v3(p.c[0], q[0], q[1] + base); }

/// A thin sole that hardly shows: over the ball a hair wider than the upper, drawn in under the waist.
void shoe_thin(Mem *m, FittedBits *o, const Last *l, const Design *d, V3s line) {
    Mem own;
    mem_open(&own);
    const float k = l->foot.k, e1 = 0.0006f * k;
    const Outline e = shoe_outline(&own, line);
#define SEAT shoe_seat(l, y)
#define DOWN shoe_under(l, d, y)
#define OUT ((0.0006f - 0.0032f * ease((0.62f - last_share(l, y)) / 0.14f) + 0.0014f * ease((0.26f - last_share(l, y)) / 0.1f)) * k)
    WALLS(FIT_UPPER, ROW(e, 0.0002f * k, SEAT + 0.0004f * k), ROW(e, OUT + -0.0002f * k, SEAT - 0.0002f * k));
    shoe_shut(m, o, WALLS(FIT_SOLE, ROW(e, OUT + -0.0002f * k, SEAT - 0.0002f * k), ROW(e, OUT + 0.f, SEAT - 0.0002f * k - e1), ROW(e, OUT + 0.f, DOWN + e1), ROW(e, OUT + -1.4f * e1, DOWN)), FIT_SOLE);
    mem_close(&own);
}

static V3 crossed(V3 a, V3 b, float face) { return lerp(a, b, withinf((face - a.c[1]) / (b.c[1] - a.c[1]), 0.f, 1.f)); }
/// The part of an outline behind `face`, or ahead of it, and its two corners there, going round as it does.
static V3s part(Mem *m, V3s at, float face, bool ahead, float near) {
#define ON(i) ((AT(at, i).c[1] > face) == ahead)
    const size_t n = at.n;
    size_t first = 0, many = 0;
    while (first < n && !(ON(first) && !ON((first + n - 1) % n))) first++;
    if (first == n) first = 0;
    while (many < n && ON((first + many) % n)) many++;
    V3s ring = {0};
    PUSH(m, ring, crossed(AT(at, (first + n - 1) % n), AT(at, first % n), face));
    for (size_t i = 0; i < many; i++) { const V3 p = AT(at, (first + i) % n); if (fabsf(p.c[1] - face) > near) PUSH(m, ring, p); }
    PUSH(m, ring, crossed(AT(at, (first + many) % n), AT(at, (first + many + n - 1) % n), face));
    return ring;
}
/// Shuts a ring that starts at one corner of its straight side, whose other is `back - 1`.
static void shut_ring(Mem *m, FittedBits *o, Ids r, size_t back, size_t across, FittedOf of) {
    Mem own;
    mem_open(&own);
    Ids turned = {0};
    for (size_t i = 0; i < r.n; i++) PUSH(&own, turned, AT(r, (i + back + across / 2) % r.n));
    shoe_shut(m, o, turned, of);
    mem_close(&own);
}
/// How thick a platform is there: all it is under the ball, nothing under the waist.
static float thick(const Last *l, const Stand *s, float y) { return s->platform * ease((last_share(l, y) - 0.43f) / 0.20f); }

/// A block under the ball that goes along with the sole and thins away under the waist.
typedef struct { const Last *l; const Design *d; const Stand *s; V3s ring; V3 mid; float k; } Under;
static V3s block_row(Mem *m, const Under *w, float z, float by) {
    V3s r = {0};
    for (size_t i = 0; i < w->ring.n; i++) {
        const V3 p = AT(w->ring, i), c = sub(p, w->mid);
        const float x = 1.f - by / mostf(hypotf(c.c[0], c.c[1]), 0.01f);
        PUSH(m, r, v3(w->mid.c[0] + c.c[0] * x, w->mid.c[1] + c.c[1] * x, shoe_under(w->l, w->d, p.c[1]) + 0.0006f * w->k - (thick(w->l, w->s, p.c[1]) + 0.0006f * w->k) * z));
    }
    return r;
}
static void platform(Mem *m, FittedBits *o, const Last *l, const Design *d, const Stand *s, const Outline *e) {
    Mem own;
    mem_open(&own);
    const float k = l->foot.k, out = s->covered ? 0.0002f * k : d->welt - 0.0004f * k;
    Under w = {.l = l, .d = d, .s = s, .k = k, .ring = part(&own, ROW(*e, out, 0.f), l->y0 + (l->y1 - l->y0) * 0.43f, true, 0.002f * k)};
    const size_t back = w.ring.n;
    const V3 a = AT(w.ring, back - 1), b = AT(w.ring, 0);
    for (int i = 1; i < 6; i++) PUSH(&own, w.ring, lerp(a, b, (float)i / 6.f));
    V3 sum = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < w.ring.n; i++) sum = add(sum, AT(w.ring, i));
    w.mid = mul(sum, 1.f / (float)w.ring.n);
#define R(z, by) block_row(&own, &w, z, by)
    const float tread = leastf(0.0030f * k / s->platform, 0.4f), r = leastf(0.0022f * k / s->platform, 0.2f);
    WALLS(s->covered ? FIT_UPPER : FIT_WELT, R(0.f, 0.f), R(0.35f, -0.0003f * k), R(1.f - tread - r, 0.f), R(1.f - tread, 0.0006f * k));
    const Ids last = WALLS(FIT_SOLE, R(1.f - tread, 0.0006f * k), R(1.f - tread * 0.9f, 0.0001f * k), R(1.f - tread * 0.3f, 0.0002f * k), R(1.f, 0.0013f * k));
#undef R
    shut_ring(m, o, last, back, 5, FIT_SOLE);
    mem_close(&own);
}

/// The heel as it stands: its top is the back of the sole, its foot a small one of its own on the floor.
typedef struct { const Stand *s; V3s top; float base, half[2], mid[2], foot[2], wide, deep; } Post;
/// Where one of its points is at the height `z`, `by` further out.
static V3 post_at(const Post *w, size_t i, float z, float by) {
    const V3 p = AT(w->top, i);
    const float u = (p.c[0] - w->mid[0]) / w->half[0], v = (p.c[1] - w->mid[1]) / w->half[1], x = w->foot[0] + u * w->wide, y = w->foot[1] + v * w->deep;
    // Behind it comes in in a long curve, in front at once, so that the shank runs down into it.
    const float pow_ = w->s->shape == SHOE_STILETTO ? (v > 0.f ? 3.3f + 2.6f * v : 3.3f + 0.5f * v) : w->s->shape == SHOE_CONE ? (v > 0.f ? 1.35f + 1.1f * v : 1.35f) : 1.f;
    const float far = powf(withinf(z / p.c[2], 0.f, 1.f), pow_);
    const float c0 = x + (p.c[0] - x) * far - w->foot[0], c1 = y + (p.c[1] - y) * far - w->foot[1], m = 1.f + by / mostf(hypotf(c0, c1), 0.002f);
    return v3(w->foot[0] + c0 * m, w->foot[1] + c1 * m, z);
}
/// A row of it: at the height `z`, or where its top is lower at that; or, with `u`, that share of the way down to `z`.
static V3s flat(Mem *m, const Post *w, float z, float by) {
    V3s r = {0};
    for (size_t i = 0; i < w->top.n; i++) PUSH(m, r, laid(w->s, w->base, post_at(w, i, leastf(z, AT(w->top, i).c[2]), by)));
    return r;
}
static V3s sloped(Mem *m, const Post *w, float z, float u) {
    V3s r = {0};
    for (size_t i = 0; i < w->top.n; i++) PUSH(m, r, laid(w->s, w->base, post_at(w, i, z + (AT(w->top, i).c[2] - z) * (1.f - u), 0.f)));
    return r;
}
static void heel(Mem *m, FittedBits *o, const Last *l, const Design *d, const Stand *s, const Outline *e) {
    enum { ACROSS = 7, MANY = 15 };
    Mem own;
    mem_open(&own);
    const float k = l->foot.k;
    const bool slim = s->shape == SHOE_STILETTO, cone = s->shape == SHOE_CONE;
    const float face = l->y0 + (l->y1 - l->y0) * (slim || cone ? 0.235f : 0.225f), out = s->covered ? -0.0001f * k : d->welt - 0.0007f * k;
    V3s ring = part(&own, ROW(*e, out, 0.f), face, false, 0.002f * k);
    const size_t back = ring.n;
    const V3 a = AT(ring, back - 1), b = AT(ring, 0);
    for (int i = 1; i <= ACROSS; i++) { const float t = (float)i / (float)(ACROSS + 1); V3 p = lerp(a, b, t); p.c[1] -= 0.0036f * k * (4.f * t * (1.f - t)); PUSH(&own, ring, p); }
    // Its upper side: under the sole, and where it is covered up over the sole's edge to the upper.
    Post w = {.s = s, .base = d->sole};
    float lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX}, level = FLT_MAX;
    for (size_t i = 0; i < ring.n; i++) {
        const V3 p = AT(ring, i);
        const float low = shoe_under(l, d, p.c[1]) + 0.0006f * k;
        const V3 q = stood(s, d->sole, v3(p.c[0], p.c[1], s->covered && i < back ? low + (shoe_seat(l, p.c[1]) - 0.0004f * k - low) * ease((face - p.c[1]) / (0.014f * k)) : low));
        for (int c = 0; c < 2; c++) { lo[c] = leastf(lo[c], q.c[c]); hi[c] = mostf(hi[c], q.c[c]); }
        level = leastf(level, q.c[2]);
        PUSH(&own, w.top, q);
    }
    const float long_ = hi[1] - lo[1];
    for (int c = 0; c < 2; c++) { w.half[c] = (hi[c] - lo[c]) / 2.f; w.mid[c] = (lo[c] + hi[c]) / 2.f; }
    // What it stands on: how wide and long, and how far ahead of its rearmost its middle is.
    w.wide = slim ? 0.0048f * k : cone ? w.half[0] * 0.44f : w.half[0] * 0.82f;
    w.deep = slim ? 0.0050f * k : cone ? w.half[1] * 0.44f : w.half[1] * 0.82f;
    w.foot[0] = w.mid[0];
    w.foot[1] = lo[1] + long_ * (slim ? 0.40f : cone ? 0.42f : 0.45f);
    level = level - 0.0012f * k;
    const float tap = leastf((slim ? 0.0062f : 0.0055f) * k, level * 0.4f);
    Rows rows = {0};
#define F(z, by) flat(&own, &w, z, by)
    PUSH(&own, rows, sloped(&own, &w, 0.f, 0.f));
    if (s->shape == SHOE_STACKED) {
        // The first is cut to the foot, the rest lie level.
        const size_t many = between(place((double)roundf((level - tap) / (0.0058f * k))), 2, 24);
        const float g = 0.0005f * k;
        PUSH(&own, rows, F(level + g, 0.f));
        for (size_t i = 0; i < many; i++) {
            const float x = level - (level - tap) * (float)i / (float)many, y = level - (level - tap) * (float)(i + 1) / (float)many;
            PUSH(&own, rows, F(x, -0.0004f * k));
            PUSH(&own, rows, F(x - g, 0.f));
            PUSH(&own, rows, F(y + g, 0.f));
        }
    } else if (slim || cone) {
        // Closer together where it curves.
        for (int i = 1; i <= MANY; i++) { const float u = (float)i / (float)MANY; PUSH(&own, rows, sloped(&own, &w, tap, slim ? 0.35f * u + 0.65f * u * u : u)); }
    } else for (int i = 0; i < 4; i++) PUSH(&own, rows, F(level + (tap + 0.0005f * k - level) * (float)i / 3.f, 0.f));
    PUSH(&own, rows, F(tap, -0.0004f * k));
    shoe_walls(m, o, rows, !s->covered && d->lugs > 0.f ? FIT_SOLE : FIT_HEEL);
    const float g = 0.0006f * k;
    const Ids last = WALLS(FIT_SOLE, F(tap, -0.0004f * k), F(tap - g, 0.0003f * k), F(g, 0.0003f * k), F(0.f, -0.0005f * k));
#undef F
    shut_ring(m, o, last, back, ACROSS, FIT_SOLE);
    mem_close(&own);
}

/// All that is under the sole filled, from the heel to the toes, on a tread of its own.
typedef struct { const Last *l; const Stand *s; V3s top, ring; float base, k, mid[2], lo; } Wedge;
/// `t` of the way from the foot down to `up` over the floor.
static V3s wedge_row(Mem *m, const Wedge *w, float t, float up, float by) {
    V3s r = {0};
    for (size_t i = 0; i < w->top.n; i++) {
        const V3 p = AT(w->top, i);
        // Under the toes it goes up with them; behind them it is flat on the floor.
        const float low = last_share(w->l, AT(w->ring, i).c[1]) > 0.74f ? mostf(p.c[2] - w->s->platform - 0.0006f * w->k, 0.f) : 0.f, z = p.c[2] + (low + up - p.c[2]) * t;
        const float c0 = p.c[0] - w->mid[0], c1 = p.c[1] - w->mid[1], x = 1.f - by / mostf(hypotf(c0, c1), 0.01f);
        // Its back leans in, the more the higher it is.
        const float back = ease((w->mid[1] - p.c[1]) / (w->mid[1] - w->lo) * 1.6f - 0.6f) * 0.16f * (p.c[2] - z);
        PUSH(m, r, laid(w->s, w->base, v3(w->mid[0] + c0 * x, w->mid[1] + c1 * x + back, z)));
    }
    return r;
}
static void wedge(Mem *m, FittedBits *o, const Last *l, const Design *d, const Stand *s, const Outline *e) {
    Mem own;
    mem_open(&own);
    const float k = l->foot.k;
    Wedge w = {.l = l, .s = s, .base = d->sole, .k = k, .ring = ROW(*e, mostf(d->welt, 0.0006f * k) + 0.0004f * k, DOWN + 0.0006f * k)};
    float lo = FLT_MAX, hi = -FLT_MAX, sum = -0.f;
    for (size_t i = 0; i < w.ring.n; i++) { const V3 p = stood(s, d->sole, AT(w.ring, i)); PUSH(&own, w.top, p); lo = leastf(lo, p.c[1]); hi = mostf(hi, p.c[1]); sum += p.c[0]; }
    w.lo = lo;
    w.mid[0] = sum / (float)w.top.n;
    w.mid[1] = (lo + hi) / 2.f;
    const float tread = leastf(0.004f * k, s->platform * 0.4f);
#define R(t, up, by) wedge_row(&own, &w, t, up, by)
    // Its layers follow the floor below and the foot above.
    WALLS(FIT_HEEL, R(0.f, tread, 0.0002f * k), R(0.03f, tread, 0.f), R(0.35f, tread, 0.0002f * k), R(0.7f, tread, 0.0008f * k), R(1.f, tread + 0.001f * k, 0.0016f * k), R(1.f, tread, 0.0022f * k));
    shoe_shut(m, o, WALLS(FIT_SOLE, R(1.f, tread, 0.0022f * k), R(1.f, tread * 0.86f, 0.0014f * k), R(1.f, tread * 0.2f, 0.0014f * k), R(1.f, 0.f, 0.0026f * k)), FIT_SOLE);
    mem_close(&own);
}
static float tread_at(const void *of, float y) { const Under *w = of; return shoe_under(w->l, w->d, y) - thick(w->l, w->s, y); }
void shoe_post(Mem *m, FittedBits *o, const Last *l, const Design *d, V3s line) {
    Mem own;
    mem_open(&own);
    const Outline e = shoe_outline(&own, line);
    const Stand *s = &d->stand;
    if (s->shape == SHOE_WEDGE) wedge(m, o, l, d, s, &e);
    else {
        if (s->platform > 0.f) platform(m, o, l, d, s, &e);
        heel(m, o, l, d, s, &e);
        if (d->lugs > 0.f) shoe_tread(m, o, l, d, &e, d->welt, &(High){&(Under){.l = l, .d = d, .s = s}, tread_at});
    }
    mem_close(&own);
}
