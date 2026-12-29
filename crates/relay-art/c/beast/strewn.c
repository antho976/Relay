// src/rig/beast/strewn.rs in C: places strewn evenly over a skin, each its own size from the next: the roots of locks of hair and the middles
// of scales. What is drawn from them runs over the seams of a texture and is the same at any size of picture.
#include <stdlib.h>
#include "beast/work.h"

/// So many tries at most, whatever sizes are asked for: a pattern of a million scales is none.
#define TRIES 600000.f
/// Thrown one after another, and only what lands clear of the others stays.
enum { PASSES = 7 };

typedef struct { uint32_t t; V3 c[3], n; float area, size; } Face;
LIST(Face, Faces);
typedef struct { Faces of; StrewnAsk like; float fewer; uint32_t seed; Ats start; Spots thrown; } Throwing;
static void size_some(void *data, size_t a, size_t to) {
    Throwing *w = data;
    for (size_t i = a; i < to; i++) { Face *f = &AT(w->of, i); f->size = w->like.at(w->like.of, mul(add(add(f->c[0], f->c[1]), f->c[2]), 1.f / 3.f), f->n).size; }
}
/// `i`: a face of a pass, all faces of the first before those of the second.
static uint32_t many_on(const Throwing *w, size_t i) {
    const Face *f = &AT(w->of, i % w->of.n);
    uint32_t pass = (uint32_t)(i / w->of.n);
    float want = f->area / (f->size * f->size) * w->fewer;
    return to_u32(want) + (thrown(f->t, pass * 977 + 1, w->seed) < want - truncf(want));
}
static void throw_some(void *data, size_t a, size_t to) {
    Throwing *w = data;
    for (size_t i = a; i < to; i++) {
        const Face *f = &AT(w->of, i % w->of.n);
        uint32_t pass = (uint32_t)(i / w->of.n), seed = w->seed + 77;
        size_t from = AT(w->start, i), many = AT(w->start, i + 1) - from;
        for (uint32_t k = 0; k < many; k++) {
            uint32_t j = (pass * 4096 + k) * 5;
            float u = sqrtf(thrown(f->t, j, seed)), v = thrown(f->t, j + 1, seed);
            V3 p = add(mul(f->c[0], 1.f - u), add(mul(f->c[1], u * (1.f - v)), mul(f->c[2], u * v)));
            StrewnLike l = w->like.at(w->like.of, p, f->n);
            AT(w->thrown, from + k) = (Spot){p, f->n, l.way, l.size, thrown(f->t, j + 2, seed)};
        }
    }
}

/// The spots round a place, box by box; in a box in the order they were put there.
typedef struct { const Strewn *s; BoxAt c; int box; uint32_t last, at; } Round;
static Round round_of(const Strewn *s, V3 p) { return (Round){s, boxed(p, s->cell), 0, UINT32_MAX, UINT32_MAX}; }
static const Spot *next_of(Round *r) {
    if (r->at != r->last) r->at = AT(r->s->next, r->at);
    else {
        r->last = UINT32_MAX;
        while (r->box < 27 && r->last == UINT32_MAX) {
            int i = r->box++;
            r->last = map_get(&r->s->cells, (uint32_t)r->c.c[0] + (uint32_t)(i % 3 - 1), (uint32_t)r->c.c[1] + (uint32_t)(i / 3 % 3 - 1), (uint32_t)r->c.c[2] + (uint32_t)(i / 9 - 1));
        }
        if (r->last == UINT32_MAX) return NULL;
        r->at = AT(r->s->next, r->last);
    }
    return &AT(r->s->spots, r->at);
}
static void put(Mem *m, Strewn *s, Spot x) {
    BoxAt c = boxed(x.at, s->cell);
    uint32_t own = (uint32_t)s->spots.n, last = map_set(m, &s->cells, (uint32_t)c.c[0], (uint32_t)c.c[1], (uint32_t)c.c[2], own);
    PUSH(m, s->spots, x);
    PUSH(m, s->next, last == UINT32_MAX ? own : AT(s->next, last));
    if (last != UINT32_MAX) AT(s->next, last) = own;
}

Strewn strewn_over(Mem *m, V3s at, Tris tris, Flags on, StrewnAsk like, float reach, uint32_t seed, unsigned threads) {
    Mem own;
    mem_open(&own);
    Throwing w = {.like = like, .seed = seed};
    for (size_t t = 0; t < tris.n; t++) {
        if (on.n && !AT(on, t)) continue;
        Face f = {.t = (uint32_t)t};
        for (int k = 0; k < 3; k++) f.c[k] = AT(at, AT(tris, t).v[k]);
        V3 n = cross(sub(f.c[1], f.c[0]), sub(f.c[2], f.c[0]));
        f.n = unit(n), f.area = len(n) / 2.f;
        PUSH(&own, w.of, f);
    }
    share(w.of.n, 128, threads, size_some, &w);
    float most_ = 1e-6f, all = -0.f;
    for (size_t i = 0; i < w.of.n; i++) {
        const Face *f = &AT(w.of, i);
        most_ = mostf(most_, f->size);
        all += f->area / (f->size * f->size);
    }
    all = all * (float)PASSES;
    w.fewer = leastf(TRIES / mostf(all, 1.f), 1.f);
    size_t many = w.of.n * PASSES;
    SIZED(&own, w.start, many + 1);
    AT(w.start, 0) = 0;
    for (size_t i = 0; i < many; i++) AT(w.start, i + 1) = AT(w.start, i) + many_on(&w, i);
    SIZED(&own, w.thrown, AT(w.start, many));
    share(many, 256, threads, throw_some, &w);
    Strewn s = {.cell = most_ * reach};
    for (size_t i = 0; i < w.thrown.n; i++) {
        Spot x = AT(w.thrown, i);
        bool clear = true;
        Round r = round_of(&s, x.at);
        for (const Spot *o; clear && (o = next_of(&r));) clear = len(sub(o->at, x.at)) > 0.80f * leastf(x.size, o->size) || dot(o->n, x.n) < 0.f;
        if (clear) put(m, &s, x);
    }
    mem_close(&own);
    return s;
}

LIST(Ids, IdLists);
typedef struct { Mem *m; const Strewn *s; float long_, cell; size_t buckets; IdLists passes; } Locking;
static int by_number(const void *a, const void *b) { uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b; return (x > y) - (x < y); }
static float wide_of(V3 w) { return -0.f + fabsf(w.c[0]) + fabsf(w.c[1]) + fabsf(w.c[2]); }
static void lock_some(void *data, size_t a, size_t to) {
    Locking *w = data;
    float cell = w->cell, long_ = w->long_;
    for (size_t i = a; i < to; i++) {
        const Spot *o = &AT(w->s->spots, i);
        // All that `strewn_lock` takes for its own: along it, to its sides with how far it bends, and over and under it.
        V3 side = cross(o->n, o->way), ways[3] = {o->way, side, o->n};
        float ahead = 0.38f * long_ * o->size, r[3] = {0.5f * long_ * o->size, 1.14f * o->size, o->size};
        // Hair that stands off the skin: what is so far along one of the ways and no way along the others.
        float lean = dot(o->way, o->n), k = 1.f / mostf(1.f - lean * lean, 0.05f);
        V3 alone[3] = {mul(sub(o->way, mul(o->n, lean)), k), mul(side, k), mul(sub(o->n, mul(o->way, lean)), k)}, mid = add(o->at, mul(alone[0], ahead)), half;
        for (int c = 0; c < 3; c++) {
            float sum = -0.f;
            for (int j = 0; j < 3; j++) sum += fabsf(alone[j].c[c]) * r[j];
            half.c[c] = sum * 1.001f;
        }
        BoxAt lo = boxed(sub(mid, half), cell), hi = boxed(add(mid, half), cell);
        Ids out = {0};
        for (int64_t z = lo.c[2]; z <= hi.c[2]; z++) for (int64_t y = lo.c[1]; y <= hi.c[1]; y++) for (int64_t x = lo.c[0]; x <= hi.c[0]; x++) {
            V3 d = sub(v3(((float)x + 0.5f) * cell, ((float)y + 0.5f) * cell, ((float)z + 0.5f) * cell), mid);
            // A box of space wholly to one side of it is not passed.
            bool in = true;
            for (int j = 0; j < 3; j++) in = in && fabsf(dot(d, ways[j])) <= (r[j] + 0.5f * cell * wide_of(ways[j])) * 1.001f;
            if (in) PUSH(w->m, out, (uint32_t)bucket_of((BoxAt){{(int32_t)x, (int32_t)y, (int32_t)z}}, w->buckets));
        }
        if (out.n) qsort(out.p, out.n, sizeof *out.p, by_number);
        size_t kept = 0;
        for (size_t j = 0; j < out.n; j++) if (!j || AT(out, j) != AT(out, j - 1)) out.p[kept++] = AT(out, j);
        out.n = kept;
        AT(w->passes, i) = out;
    }
}
void strewn_as_locks(Mem *m, Strewn *s, float long_, unsigned threads) {
    size_t n = s->spots.n;
    if (!n) return;
    Mem own;
    mem_open(&own);
    float sum = -0.f;
    for (size_t i = 0; i < n; i++) sum += AT(s->spots, i).size;
    Locking w = {.m = &own, .s = s, .long_ = long_, .cell = 1.2f * sum / (float)n, .buckets = power_over(n * 4)};
    SIZED(&own, w.passes, n);
    share(n, 64, threads, lock_some, &w);
    StrewnLocks l = {.is = true, .long_ = long_, .cell = w.cell};
    SIZED(m, l.from, w.buckets + 1);
    FILL(l.from, 0);
    for (size_t i = 0; i < n; i++) for (size_t j = 0; j < AT(w.passes, i).n; j++) AT(l.from, AT(AT(w.passes, i), j) + (size_t)1)++;
    for (size_t k = 0; k < w.buckets; k++) AT(l.from, k + 1) += AT(l.from, k);
    Ids next = {0};
    SIZED(&own, next, w.buckets);
    copy(next.p, l.from.p, w.buckets * sizeof *next.p);
    SIZED(m, l.of, AT(l.from, w.buckets));
    for (size_t i = 0; i < n; i++) for (size_t j = 0; j < AT(w.passes, i).n; j++) AT(l.of, AT(next, AT(AT(w.passes, i), j))++) = (uint32_t)i;
    s->locks = l;
    mem_close(&own);
}

static void lock_on(const Spot *o, V3 p, V3 n, float long_, Row5 *best) {
    V3 d = sub(p, o->at);
    if (dot(n, o->n) < 0.1f || fabsf(dot(d, o->n)) > o->size) return;
    float a = dot(d, o->way) / (o->size * long_) + 0.12f;
    if (!(a >= 0.f && a < 1.f)) return;
    // Bent a little to one side, as locks are.
    float x = dot(d, cross(o->n, o->way)) / o->size - (o->own - 0.5f) * 0.7f * a * a, most = (0.22f + 0.78f * a) * (0.86f + 0.14f * o->own);
    // Beside the widest a lock is, or under the one on top already: no need to know how wide this one is here.
    if (fabsf(x) > 0.7801f || most <= best->c[0]) return;
    float w = 0.78f * mostf(1.f - powf(a, 2.2f), 0.f) * (0.72f + 0.28f * leastf(a * 5.f, 1.f)), k = x / mostf(w, 1e-4f);
    if (fabsf(k) >= 1.f) return;
    float high = most - 0.22f * k * k;
    if (high > best->c[0]) *best = (Row5){{high, k, a, o->own, o->size}};
}
/// The lock that lies on top at a place: how high it stands (0 its root, 1 its tip), where in it across (-1 to 1) and along (0 to 1), its own
/// number and its size. `long_` is its length in its own widths.
Row5 strewn_lock(const Strewn *s, V3 p, V3 n, float long_) {
    Row5 best = {{0.f, 0.f, 0.f, 0.5f, 0.f}};
    const StrewnLocks *l = &s->locks;
    if (l->is && l->long_ == long_) {
        size_t b = bucket_of(boxed(p, l->cell), l->from.n - 1);
        for (size_t i = AT(l->from, b); i < AT(l->from, b + 1); i++) lock_on(&AT(s->spots, AT(l->of, i)), p, n, long_, &best);
        return best;
    }
    Round r = round_of(s, p);
    for (const Spot *o; (o = next_of(&r));) lock_on(o, p, n, long_, &best);
    return best;
}
/// The scale at a place: how high it stands there (0 between two, 1 at its top), its own number, how far back on it that is, -1 to 1, and how
/// far from the next.
Row4 strewn_scale(const Strewn *s, V3 p, V3 n) {
    float a = 9.f, b = 9.f, own = 0.5f, back = 0.f;
    Round r = round_of(s, p);
    for (const Spot *o; (o = next_of(&r));) {
        if (dot(n, o->n) < 0.f) continue;
        V3 d = sub(p, o->at);
        float along = dot(d, o->way), across = len(sub(d, mul(o->way, along))), far = hypotf(along / 1.22f, across) / o->size;
        if (far < a) b = a, a = far, own = o->own, back = along / o->size;
        else if (far < b) b = far;
    }
    // Each lies over the next behind it: low where it comes out from under one, high at its free edge, a ridge along it.
    float e = withinf((b - a) / 0.26f, 0.f, 1.f);
    return (Row4){{e * (2.f - e) * (0.42f + 0.58f * withinf(0.5f + 0.55f * back, 0.f, 1.f)), own, withinf(back, -1.f, 1.f), b - a}};
}
