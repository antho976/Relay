// src/rig/beast/nap.rs in C: short hair in a skin's own picture. A game draws no strand on a leg or a face, so what the strands show there is
// baked: small hairs, each lying the way and as long as the coat has it, one over the next like slates, and at a place of the picture the one
// on top. They run over a texture's seams.
#include "beast/work.h"
#include "tex/eight.h"

/// So many hairs at most, whatever beast in whatever picture: on a larger one each is wider.
#define HAIRS 420000.f
/// How many lie over each other at a place, by the skin each covers.
#define DEEP 3.4f
/// Wider than this, in metres, one is no hair any more but a lock, and stands out less from those beside it.
#define FINE 0.0012f
/// How long the seen end of one is at most, in its widths.
#define LONGEST 13.f

typedef struct { V3 c[3], n; float area, wide, long_; } Face;
LIST(Face, Faces);
typedef struct { Faces of; NapAsk like; uint32_t seed; Ats start; NapHairs hairs; } Growing;
static void long_some(void *data, size_t a, size_t to) {
    Growing *w = data;
    for (size_t i = a; i < to; i++) { Face *f = &AT(w->of, i); f->long_ = w->like.at(w->like.of, mul(add(add(f->c[0], f->c[1]), f->c[2]), 1.f / 3.f), f->n).long_; }
}
static float many_by(const Face *f) { return DEEP / (0.62f * f->wide * leastf(f->long_, LONGEST * f->wide)); }
static uint32_t many_on(const Growing *w, size_t t) {
    const Face *f = &AT(w->of, t);
    float want = leastf(f->area * many_by(f), HAIRS);
    return to_u32(want) + (thrown((uint32_t)t, 1, w->seed) < want - truncf(want));
}
static NapHair hair_of(const Growing *w, uint32_t t, uint32_t k) {
    const Face *f = &AT(w->of, t);
    float d[7], wide = f->wide, clump = 5.5f * wide;
    for (uint32_t j = 0; j < 7; j++) d[j] = thrown(t, k * 8 + j + 2, w->seed + 311);
    float u = sqrtf(d[0]), v = d[1];
    V3 n = f->n, p = add(mul(f->c[0], 1.f - u), add(mul(f->c[1], u * (1.f - v)), mul(f->c[2], u * v))), mid;
    NapLike l = w->like.at(w->like.of, p, n);
    float long_ = mostf(leastf(l.long_, LONGEST * wide) * (0.70f + 0.55f * d[2]), 2.5f * wide);
    // Those that grow side by side run together to a point, a little.
    BoxAt b = boxed(p, clump);
    uint32_t own = stirred(stirred((uint32_t)b.c[0]) + (uint32_t)b.c[1]) + (uint32_t)b.c[2];
    for (uint32_t c = 0; c < 3; c++) mid.c[c] = ((float)b.c[c] + 0.25f + 0.5f * thrown(own, c, w->seed)) * clump;
    V3 side = cross(n, l.way), way = add(add(mul(l.way, long_), mul(side, long_ * 0.34f * (d[3] - 0.5f))), mul(side, 0.55f * dot(sub(mid, p), side))), to = flat(way, n);
    return (NapHair){p, n, mul(to, long_), cross(n, to), wide * (0.36f + 0.30f * d[4]), long_ * 0.16f * (d[5] - 0.5f), d[6], withinf(FINE / wide, 0.3f, 1.f)};
}
static void grow_some(void *data, size_t a, size_t to) {
    Growing *w = data;
    for (size_t t = a; t < to; t++) {
        size_t from = AT(w->start, t), many = AT(w->start, t + 1) - from;
        for (uint32_t k = 0; k < many; k++) AT(w->hairs, from + k) = hair_of(w, (uint32_t)t, k);
    }
}

// ---- the boxes of space each passes
enum { PASSED = 48 };
typedef struct { uint32_t n, b[PASSED]; } Passes;
LIST(Passes, PassesList);
typedef struct { const NapHairs *hairs; float cell; size_t buckets; PassesList all; } Passing;
static void pass(const Passing *w, Passes *o, V3 p) {
    uint32_t b = (uint32_t)bucket_of(boxed(p, w->cell), w->buckets);
    if (o->n == PASSED) return;
    for (uint32_t i = 0; i < o->n; i++) if (o->b[i] == b) return;
    o->b[o->n++] = b;
}
static void pass_some(void *data, size_t a, size_t to) {
    Passing *w = data;
    for (size_t i = a; i < to; i++) {
        const NapHair *h = &AT(*w->hairs, i);
        Passes *o = &AT(w->all, i);
        o->n = 0;
        size_t steps = place((double)ceilf(len(h->to) / (0.5f * w->cell)));
        steps = steps < 1 ? 1 : steps > 9 ? 9 : steps;
        for (size_t k = 0; k <= steps; k++) {
            float t = (float)k / (float)steps;
            V3 p = add(h->at, add(mul(h->to, t), mul(h->side, h->bow * t * t)));
            pass(w, o, p);
            pass(w, o, sub(p, mul(h->n, 0.45f * w->cell * t)));
            pass(w, o, add(p, mul(h->side, h->wide)));
            pass(w, o, sub(p, mul(h->side, h->wide)));
        }
    }
}

/// How long a hair is, by itself: as `nap_on` has it, to the last bit.
static inline float square_of(V3 to) { float long_ = len(to); return long_ * long_; }

/// `like` says which way hair lies at a place and how long it is, `px` how wide a pixel of the picture is on each triangle, `fine` how wide the
/// thinnest hair may be, in metres.
Nap nap_over(Mem *m, V3s at, Tris tris, NapAsk like, Floats px, float fine, uint32_t seed, unsigned threads) {
    Mem own;
    mem_open(&own);
    Growing w = {.like = like, .seed = seed};
    for (size_t t = 0; t < tris.n; t++) {
        // Narrower than the picture can show, all of them would be one grey.
        Face f = {.wide = mostf(fine, 1.7f * (t < px.n ? AT(px, t) : 0.001f))};
        for (int k = 0; k < 3; k++) f.c[k] = AT(at, AT(tris, t).v[k]);
        V3 n = cross(sub(f.c[1], f.c[0]), sub(f.c[2], f.c[0]));
        f.n = unit(n), f.area = len(n) / 2.f;
        PUSH(&own, w.of, f);
    }
    share(w.of.n, 128, threads, long_some, &w);
    for (int i = 0; i < 4; i++) {
        float all = -0.f;
        for (size_t t = 0; t < w.of.n; t++) all += AT(w.of, t).area * many_by(&AT(w.of, t));
        if (all <= HAIRS) break;
        for (size_t t = 0; t < w.of.n; t++) AT(w.of, t).wide *= sqrtf(all / HAIRS) * 1.02f;
    }
    float widest = 1e-6f;
    SIZED(&own, w.start, w.of.n + 1);
    AT(w.start, 0) = 0;
    for (size_t t = 0; t < w.of.n; t++) {
        widest = mostf(widest, AT(w.of, t).wide);
        AT(w.start, t + 1) = AT(w.start, t) + many_on(&w, t);
    }
    size_t n = AT(w.start, w.of.n);
    SIZED(m, w.hairs, n);
    share(w.of.n, 64, threads, grow_some, &w);
    // Each goes in every box it passes, and in those just under it: skin falls away from a straight line.
    Nap s = {.hairs = w.hairs, .cell = 3.6f * widest};
    Passing p = {.hairs = &s.hairs, .cell = s.cell, .buckets = power_over((n > 1 ? n : 1) * 4)};
    SIZED(&own, p.all, n);
    share(n, 1024, threads, pass_some, &p);
    SIZED(m, s.from, p.buckets + 1);
    FILL(s.from, 0);
    for (size_t i = 0; i < n; i++) { const Passes *o = &AT(p.all, i); for (uint32_t k = 0; k < o->n; k++) AT(s.from, o->b[k] + (size_t)1)++; }
    for (size_t k = 0; k < p.buckets; k++) AT(s.from, k + 1) += AT(s.from, k);
    Ids next = {0};
    SIZED(&own, next, p.buckets);
    copy(next.p, s.from.p, p.buckets * sizeof *next.p);
    SIZED(m, s.of, AT(s.from, p.buckets));
    for (size_t i = 0; i < n; i++) { const Passes *o = &AT(p.all, i); for (uint32_t k = 0; k < o->n; k++) AT(s.of, AT(next, o->b[k])++) = (uint32_t)i; }
    SIZED(m, s.eights, (s.of.n + 7) / 8);
    FILL(s.eights, (NapEight){0});
    for (size_t i = 0; i < s.of.n; i++) {
        const NapHair *h = &AT(s.hairs, AT(s.of, i));
        NapEight *e = &AT(s.eights, i / 8);
        for (int k = 0; k < 3; k++) { e->at[k][i % 8] = h->at.c[k]; e->to[k][i % 8] = h->to.c[k]; e->side[k][i % 8] = h->side.c[k]; }
        e->far[i % 8] = square_of(h->to);
        e->reach[i % 8] = 1.0001f * (h->wide + fabsf(h->bow)) + 1e-7f;
    }
    mem_close(&own);
    return s;
}

static float cleared(float x, float all, float clear) { return all + (x - all) * clear; }
/// Whether hair `h` grows over a place this side of the skin; `a`: how far along it that is.
static inline bool over_it(const NapHair *h, V3 p, V3 n, V3 *d, float *a) {
    *d = sub(p, h->at);
    float long_ = len(h->to);
    *a = dot(*d, h->to) / (long_ * long_);
    return *a >= 0.f && *a < 1.f && !(dot(n, h->n) < 0.25f || fabsf(dot(*d, h->n)) > 0.45f * long_);
}
typedef struct { Row4 best; float clear; bool coat; } Top;
static inline void top_with(const Nap *s, size_t i, V3 p, V3 n, Top *o) {
    const NapHair *h = &AT(s->hairs, AT(s->of, i));
    V3 d;
    float a;
    if (!over_it(h, p, n, &d, &a)) return;
    o->coat = true;
    float most = 0.18f + 0.44f * a + 0.38f * h->own;
    if (most <= o->best.c[0]) return;
    float w = h->wide * (0.55f + 0.45f * leastf(a * 4.f, 1.f)) * (1.f - a * a * a), k = (dot(d, h->side) - h->bow * a * a) / mostf(w, 1e-7f);
    if (fabsf(k) >= 1.f) return;
    // Its end lies over the roots of the next; which of two beside each other is on top is luck.
    float high = most - 0.16f * k * k;
    if (high > o->best.c[0]) o->best = (Row4){{high, a, h->own, k}}, o->clear = h->clear;
}
/// Which hairs of one eight may lie at a place, a bit each: those it is beside, no farther to a side than they are wide and bent.
static inline __attribute__((always_inline)) void may_body(const NapEight *e, const V3 *p, unsigned *out) {
    F8 along = ALL8(0.f), side = ALL8(0.f), far, reach;
    for (int k = 0; k < 3; k++) {
        F8 at, to, by, d;
        load8(e->at[k], &at); load8(e->to[k], &to); load8(e->side[k], &by);
        d = ALL8(p->c[k]) - at;
        if (k) { along += d * to; side += d * by; } else { along = d * to; side = d * by; }
    }
    load8(e->far, &far); load8(e->reach, &reach);
    I8 is = (along >= ALL8(0.f)) & (along < far) & (ABS8(side) <= reach);
    unsigned bits = 0;
#if defined(__AVX__)
    bits = (unsigned)__builtin_ia32_movmskps256((F8)is);
#else
    for (unsigned l = 0; l < LANES; l++) bits |= (unsigned)(is[l] & 1) << l;
#endif
    *out = bits;
}
static inline __attribute__((always_inline)) void nap_top_body(const Nap *s, size_t from, size_t to, const V3 *p, const V3 *n, Top *o) {
    for (size_t b = from / 8; b * 8 < to; b++) {
        unsigned bits;
        may_body(&AT(s->eights, b), p, &bits);
        if (b * 8 < from) bits &= 255u << (from - b * 8);
        if (b * 8 + 8 > to) bits &= 255u >> (b * 8 + 8 - to);
        for (; bits; bits &= bits - 1) top_with(s, b * 8 + (unsigned)__builtin_ctz(bits), *p, *n, o);
    }
}
TWICE(nap_top, (const Nap *s, size_t from, size_t to, const V3 *p, const V3 *n, Top *o), (s, from, to, p, n, o))
/// The hair on top at a place: how high it lies there (0 none, 1 the top of all), how far along it that is, its own number, and where across it,
/// -1 to 1.
Row4 nap_on(const Nap *s, V3 p, V3 n) {
    size_t b = bucket_of(boxed(p, s->cell), s->from.n - 1), from = AT(s->from, b), to = AT(s->from, b + 1);
    // Between the hairs of a coat their roots show softly; where none grows on this side there is nothing.
    Top o = {{{0.f, 0.f, 0.5f, 0.f}}, 0.6f, false};
    nap_top(s, from, to, &p, &n, &o);
    // None lies on it: does one grow beside it, however far to its side?
    for (size_t i = from; i < to && !o.coat; i++) { V3 d; float a; o.coat = over_it(&AT(s->hairs, AT(s->of, i)), p, n, &d, &a); }
    if (!o.coat) return o.best;
    return (Row4){{cleared(o.best.c[0], 0.72f, o.clear), cleared(o.best.c[1], 0.7f, o.clear), cleared(o.best.c[2], 0.5f, o.clear), o.best.c[3]}};
}
