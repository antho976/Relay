// src/hide/marks.rs in C.
#include "hide/hide.h"
#include "hide/in.h"
#include "base/sort.h"

static uint64_t number(BoxAt b) {
    uint64_t n = 0;
    for (int k = 0; k < 3; k++) n = n << 21 | ((uint64_t)(int64_t)(int32_t)((uint32_t)b.c[k] + (1u << 20)) & 0x1fffff);
    return n;
}
static float bit_reach(const HideBit *b) {
    static const float by[] = {[HIDE_LINE_CREASE] = 4.2f, [HIDE_LINE_FOLD] = 3.4f, [HIDE_LINE_VEIN] = 2.8f, [HIDE_LINE_CORD] = 1.7f, [HIDE_LINE_SCAR] = 2.2f, [HIDE_LINE_CUT] = 5.f,
        [HIDE_LINE_THREAD] = 1.3f, [HIDE_LINE_RUN] = 1.3f, [HIDE_LINE_STREAK] = 1.3f, [HIDE_LINE_INK] = 1.3f};
    return mostf(mostf(b->wide[0], b->wide[1]), 1.5e-4f) * SPOT(by, b->line);
}
static float dot_reach(const HideDot *d) {
    float by = 1.4f;
    switch (d->spot) {
        case HIDE_SPOT_WART: case HIDE_SPOT_PIT: by = 1.7f; break;
        case HIDE_SPOT_BOIL: case HIDE_SPOT_SORE: by = 2.7f; break;
        case HIDE_SPOT_NAIL: by = 1.75f; break;
        case HIDE_SPOT_BLOTCH: case HIDE_SPOT_BRUISE: case HIDE_SPOT_PALE: by = 1.6f; break;
        default: break;
    }
    return d->r * mostf(d->long_, 1.f) * by;
}

// ---- made into boxes
/// As far as a mark may be seen each way.
typedef struct { V3 lo, hi; } Reach;
static Reach reach_of(const HideMarks *h, size_t i) {
    V3 lo, hi;
    float r;
    if (i < h->bits.n) {
        const HideBit *b = &AT(h->bits, i);
        lo = lower(b->a, b->b), hi = upper(b->a, b->b), r = bit_reach(b);
    } else { const HideDot *d = &AT(h->dots, i - h->bits.n); lo = hi = d->at, r = dot_reach(d); }
    return (Reach){sub(lo, v3(r, r, r)), add(hi, v3(r, r, r))};
}
/// The first and the last box of a mark each way.
typedef struct { BoxAt lo, hi; } In;
LIST(In, Ins);
typedef struct { const HideMarks *h; Ins in; } Laying;
static void lie(void *data, size_t from, size_t to) {
    const Laying *o = data;
    for (size_t i = from; i < to; i++) {
        const Reach r = reach_of(o->h, i);
        AT(o->in, i) = (In){boxed(r.lo, o->h->side), boxed(r.hi, o->h->side)};
    }
}
/// How many of the marks `from` to `to` are held by a box, or with `all` put there from `at` on: box by box of each mark in turn. Only boxes
/// from `x[0]` to before `x[1]` across.
typedef struct { Ins in; size_t part; Ats at; Keyeds *all; int32_t x[2]; } Hold;
static void hold(void *data, size_t from, size_t to) {
    const Hold *o = data;
    for (size_t part = from; part < to; part++) {
        size_t n = o->all ? AT(o->at, part) : 0, end = (part + 1) * o->part < o->in.n ? (part + 1) * o->part : o->in.n;
        for (size_t i = part * o->part; i < end; i++) {
            BoxAt a = AT(o->in, i).lo, b = AT(o->in, i).hi;
            if (a.c[0] < o->x[0]) a.c[0] = o->x[0];
            if (b.c[0] >= o->x[1]) b.c[0] = o->x[1] - 1;
            if (b.c[0] < a.c[0]) continue;
            if (!o->all) {
                size_t many = 1;
                for (int k = 0; k < 3; k++) many *= b.c[k] < a.c[k] ? 0 : (size_t)((int64_t)b.c[k] - a.c[k] + 1);
                n += many;
                continue;
            }
            for (int64_t x = a.c[0]; x <= b.c[0]; x++) for (int64_t y = a.c[1]; y <= b.c[1]; y++) for (int64_t z = a.c[2]; z <= b.c[2]; z++)
                AT(*o->all, n++) = (Keyed){number((BoxAt){{(int32_t)x, (int32_t)y, (int32_t)z}}), (uint32_t)i};
        }
        if (!o->all) AT(o->at, part) = n;
    }
}
/// The one that has `nth` smaller ones before it, found by the upper half of its bits and then by the lower.
static float nth_reach(Mem *m, const HideMarks *h, size_t nth) {
    Ats many = {0};
    uint32_t top = 0;
    size_t before = 0;
    for (int half = 0; half < 2; half++) {
        size_t sum = before;
        SIZED(m, many, 1 << 16);
        FILL(many, 0);
        for (size_t i = 0; i < h->bits.n + h->dots.n; i++) {
            float r = i < h->bits.n ? bit_reach(&AT(h->bits, i)) : dot_reach(&AT(h->dots, i - h->bits.n));
            uint32_t k = (uint32_t)rank(r) + (1u << 31);
            if (!half) AT(many, k >> 16)++; else if (k >> 16 == top) AT(many, k & 0xffff)++;
        }
        for (uint32_t k = 0; k < 1 << 16; k++) {
            if (sum + AT(many, k) > nth) {
                if (!half) { top = k; before = sum; break; }
                float r;
                uint32_t x = (top << 16 | k) - (1u << 31);
                x ^= (uint32_t)((int32_t)x >> 31) >> 1;             // `rank` turned back
                copy(&r, &x, sizeof r);
                return r;
            }
            sum += AT(many, k);
        }
    }
    give_up("fewer marks than there are");
}
HideMarks hide_marks(Mem *m, const uint8_t key[32], HideStrokes strokes, HideDots dots, unsigned threads) {
    HideMarks h = {.dots = dots, .side = 1.f, .s = 1.f};
    copy(h.key, key, 32);
    Mem own;
    mem_open(&own);
    Floats far = {0};
    for (size_t k = 0; k < strokes.n; k++) {
        const HideStroke *s = &AT(strokes, k);
        float long_ = -0.f, from = 0.f;
        size_t n = s->at.n ? s->at.n - 1 : 0;
        SIZED(&own, far, n);
        for (size_t i = 0; i < n; i++) { AT(far, i) = len(sub(AT(s->at, i + 1), AT(s->at, i))); long_ += AT(far, i); }
        for (size_t i = 0; i < n; i++) {
            float d = AT(far, i);
            if (d > 1e-7f) PUSH(m, h.bits, (HideBit){s->line, (uint32_t)k, AT(s->at, i), AT(s->at, i + 1), {AT(s->wide, i), AT(s->wide, i + 1)}, {AT(s->deep, i), AT(s->deep, i + 1)}, from, long_, s->seed});
            from += d;
        }
    }
    size_t many = h.bits.n + dots.n;
    if (many >= UINT32_MAX) give_up("more marks on a skin than a number can tell");
    // Boxes about as large as the usual mark reaches.
    if (many) h.side = withinf(nth_reach(&own, &h, many * 3 / 4) * 1.6f, 0.002f, 0.03f);
    hide_boxed(m, &h, threads);
    mem_close(&own);
    return h;
}
void hide_boxed(Mem *m, HideMarks *h, unsigned threads) {
    if (!h->bits.n && !h->dots.n) return;
    size_t cap = 0;
    HideGrid *g = mem_grow(m, NULL, &cap, 1, sizeof *g);
    *g = (HideGrid){.threads = threads};
    if (pthread_mutex_init(&g->lock, NULL)) give_up("no lock to be had");
    mem_open(&g->mem);
    h->grid = g;
}
/// So many boxes there may be to all marks together: there have been sixty millions, of a skin full of them. A few marks that ask for as many were spoilt.
#define HELD_MOST 268435456.
#define HELD_FEW 16777216.
bool hide_marks_few(const HideMarks *h) {
    double sum = 0.;
    const double most_held = least(HELD_FEW + 4096. * (double)(h->bits.n + h->dots.n), HELD_MOST);
    for (size_t i = 0; i < h->bits.n + h->dots.n; i++) {
        const Reach r = reach_of(h, i);
        double in = 1.;
        for (int k = 0; k < 3; k++) {
            const double from = (double)r.lo.c[k] / (double)h->side, to = (double)r.hi.c[k] / (double)h->side;
            if (!(fabs(from) < 1e6 && fabs(to) < 1e6)) return false;
            in *= most(to - from, 0.) + 2.;
        }
        if (!((sum += in) < most_held)) return false;
    }
    return true;
}
void hide_marks_done(const HideMarks *h) {
    HideGrid *g = h->grid;
    if (!g) return;
    pthread_mutex_destroy(&g->lock);
    mem_close(&g->mem);
}
static void laid_in(const HideMarks *h, HideGrid *g) {
    const size_t many = h->bits.n + h->dots.n;
    const unsigned threads = g->threads;
    Mem own;
    mem_open(&own);
    enum { EDGE = 1 << 20, FEW = 1 << 20 };                         // as far as a box's number tells its place; so many are put in order at once
    Keyeds all = {0}, spare = {0};
    Laying l = {h, {0}};
    SIZED(&own, l.in, many);
    share(many, 4096, threads, lie, &l);
    Hold o = {l.in, 4096, {0}, NULL, {INT32_MIN, INT32_MAX}};
    SIZED(&own, o.at, (many + o.part - 1) / o.part);
    share(o.at.n, 1, threads, hold, &o);
    size_t sum = 0;
    for (size_t i = 0; i < o.at.n; i++) sum += AT(o.at, i);
    SIZED(&g->mem, g->held, sum);
    // There can be sixty millions: slab by slab across, which is what a box's number begins with.
    int32_t first = 0, last = 0;
    for (size_t i = 0; i < many; i++) {
        const In r = AT(l.in, i);
        first = !i || r.lo.c[0] < first ? r.lo.c[0] : first;
        last = !i || r.hi.c[0] > last ? r.hi.c[0] : last;
    }
    const bool slabs = sum > FEW && first > -EDGE && last < EDGE && first < last;
    const int32_t wide = slabs ? (last - first) / 16 + 1 : 0;
    size_t done = 0;
    for (int32_t x = first; slabs ? x <= last : x == first; x += slabs ? wide : 1) {
        if (slabs) { o.x[0] = x; o.x[1] = x + wide; }
        o.all = NULL;
        share(o.at.n, 1, threads, hold, &o);
        size_t n = 0;
        for (size_t i = 0; i < o.at.n; i++) { const size_t k = AT(o.at, i); AT(o.at, i) = n; n += k; }
        SIZED(&own, all, n);
        o.all = &all;
        share(o.at.n, 1, threads, hold, &o);
        // Those of one box stay in the order they were put in, which is that of their numbers.
        sort_keyed(&own, &all, &spare, threads);
        for (size_t i = 0; i < n; i++, done++) {
            const Keyed k = AT(all, i);
            AT(g->held, done) = k.v;
            if (g->boxes.n && AT(g->boxes, g->boxes.n - 1).box == k.key) AT(g->boxes, g->boxes.n - 1).to = (uint32_t)done + 1;
            else if (g->boxes.n && AT(g->boxes, g->boxes.n - 1).box > k.key) give_up("boxes of marks out of their order");
            else PUSH(&g->mem, g->boxes, (HideBox){k.key, (uint32_t)done, (uint32_t)done + 1});
        }
    }
    if (done != sum) give_up("marks that are in no slab");
    mem_close(&own);
}
static const HideGrid *grid_of(const HideMarks *h) {
    HideGrid *g = h->grid;
    if (!g || atomic_load_explicit(&g->made, memory_order_acquire)) return g;
    pthread_mutex_lock(&g->lock);
    if (!atomic_load_explicit(&g->made, memory_order_relaxed)) { laid_in(h, g); atomic_store_explicit(&g->made, true, memory_order_release); }
    pthread_mutex_unlock(&g->lock);
    return g;
}

// ---- what they say at a place
static void tell(float *out, RHideMarkIs i, float v) {
    float *o = &out[i];
    *o = i == HIDE_IS_TALL ? *o + v : *o + (1.f - *o) * withinf(v, 0.f, 1.f);
}
#define SAY(i, v) tell(out, i, v)
static float dome(float q) { return mostf(1.f - q * q, 0.f); }
/// 1 at `at`, 0 from `wide` off it on.
static float ring(float x, float at, float wide) { return mostf(1.f - sq((x - at) / wide), 0.f); }
/// How far round a spot its edge is at a turn, 1 for a disc; `wild` of it moves.
static float edge(float turn, uint32_t seed, float wild) {
    float a = chance(seed, 1) * TAU_F, b = chance(seed, 2) * TAU_F, c = chance(seed, 3) * TAU_F, d = chance(seed, 4) * TAU_F;
    return 1.f + wild * (0.5f * sinf(2.f * turn + a) + 0.35f * sinf(3.f * turn + b) + 0.25f * sinf(5.f * turn + c) + 0.18f * sinf(9.f * turn + d));
}
/// One line's say at a place: x: its widths off; faint: for one finer than a pixel.
typedef struct { float x, faint, t; const HideBit *b; } Best;
static void draw_line(Best k, float *out) {
    const HideBit *b = k.b;
    float x = k.x, faint = k.faint, t = k.t;
    float deep = mixed(b->deep[0], b->deep[1], t) * faint;
    float along = b->from + len(sub(b->b, b->a)) * t;
    float wide = mixed(b->wide[0], b->wide[1], t);
    switch (b->line) {
        case HIDE_LINE_CREASE: {
            float cut = 1.f / sq(1.f + 1.6f * x * x), puff = ring(x, 2.2f, 1.9f);
            SAY(HIDE_IS_TALL, deep * (0.32f * puff * puff - cut));
            // Fine ones are seen by how they catch the light, deep ones are dark besides.
            float q = leastf(deep / 9e-4f, 1.f);
            SAY(HIDE_IS_DARK, 0.42f * cut * q);
            SAY(HIDE_IS_RED, 0.18f * q * mostf(1.f - x / 3.f, 0.f));
            break;
        }
        case HIDE_LINE_FOLD: {
            float cut = sq(mostf(1.f - sq(x / 1.7f), 0.f)), puff = ring(x, 2.3f, 1.1f);
            SAY(HIDE_IS_TALL, deep * (0.25f * puff * puff - cut));
            SAY(HIDE_IS_DARK, 0.35f * cut * leastf(deep / 6e-4f, 1.f));
            break;
        }
        case HIDE_LINE_CORD: SAY(HIDE_IS_TALL, deep * powf(mostf(1.f - sq(x / 1.7f), 0.f), 1.6f)); break;
        case HIDE_LINE_VEIN: {
            // Skin drawn over it: no edge where it begins, and it does not lie equally high all along.
            SAY(HIDE_IS_TALL, deep * powf(mostf(1.f - sq(x / 2.4f), 0.f), 2.4f) * (0.78f + 0.34f * wave(along / wide / 7.f, b->seed)));
            float ends = ease(leastf(along, b->long_ - along) / mostf(b->long_ * 0.22f, 1e-6f));
            SAY(HIDE_IS_BLUE, sq(mostf(1.f - sq(x / 2.8f), 0.f)) * ends * (0.22f + 0.78f * leastf(deep / 8e-4f, 1.f)));
            break;
        }
        case HIDE_LINE_SCAR: {
            x = x + 0.22f * wave(along / wide / 1.4f, b->seed) + 0.10f * wave(along / wide / 0.45f, b->seed + 1);
            float there = ease((1.15f - x) / 0.35f);
            // Drawn together: small bars across it, and a lip on its edge.
            float bars = 0.5f + 0.5f * wave(along / wide / 0.55f, b->seed + 2);
            SAY(HIDE_IS_TALL, deep * (there * (0.55f + 0.45f * bars) - 0.35f * ring(x, 1.35f, 0.4f)));
            SAY(HIDE_IS_PALE, there * (0.75f + 0.2f * bars) * faint);
            SAY(HIDE_IS_RED, 0.5f * ring(x, 1.2f, 0.7f) * faint);
            break;
        }
        case HIDE_LINE_CUT: {
            x = x + 0.25f * wave(along / wide / 0.9f, b->seed) * leastf(x / 0.6f, 1.f);
            float open = ease((1.f - x) / 0.35f), lip = ring(x, 1.7f, 1.1f);
            SAY(HIDE_IS_TALL, deep * (0.45f * lip * lip - open));
            SAY(HIDE_IS_RAW, open * faint);
            SAY(HIDE_IS_RED, 0.85f * powf(mostf(1.f - x / 4.6f, 0.f), 1.5f) * faint);
            break;
        }
        case HIDE_LINE_THREAD: {
            float up = sqrtf(mostf(1.f - x * x, 0.f));
            // Two strands laid round each other.
            float ply = 0.8f + 0.2f * sinf(along / wide * 2.2f + x);
            SAY(HIDE_IS_TALL, deep * up * ply);
            SAY(HIDE_IS_INK, ease((1.1f - x) / 0.25f) * faint);
            break;
        }
        case HIDE_LINE_RUN: {
            x = x + 0.14f * wave(along / wide / 2.2f, b->seed);
            float far = along / mostf(b->long_, 1e-6f);
            SAY(HIDE_IS_TALL, deep * sqrtf(mostf(1.f - x * x, 0.f)));
            // Thin where most of it has gone by.
            SAY(HIDE_IS_INK, ease((1.05f - x) / 0.3f) * faint * (0.72f + 0.28f * mostf(fabsf(wave(along / wide / 5.f, b->seed + 3)), far)));
            SAY(HIDE_IS_RED, mostf(1.f - x * x, 0.f) * (0.35f + 0.5f * far) * faint);
            SAY(HIDE_IS_DARK, ring(x, 0.86f, 0.2f) * faint);
            break;
        }
        case HIDE_LINE_STREAK: {
            // It breaks up as it runs out: `deep` says how much of it is left.
            float left = withinf(deep, 0.f, 1.f) + 0.42f * wave(along / wide / 3.f, b->seed) + 0.25f * wave(along / wide / 0.9f, b->seed + 1);
            float there = ease((1.05f - x) / 0.6f) * ease((left - 0.16f) / 0.45f) * faint;
            SAY(HIDE_IS_TALL, 4e-5f * there);
            SAY(HIDE_IS_INK, there * (0.35f + 0.6f * withinf(deep, 0.f, 1.f)));
            SAY(HIDE_IS_RED, there * withinf(deep, 0.f, 1.f) * 0.5f);
            break;
        }
        case HIDE_LINE_INK: SAY(HIDE_IS_INK, ease((1.05f - x) / 0.3f) * faint); break;
    }
}
#undef SAY

/// Small round heads close together: 1 on the middle of one, 0 in the clefts.
static float lobes(float x, float y, uint32_t seed) {
    float gx = x * 2.6f, gy = y * 2.6f, cx = floorf(gx), cy = floorf(gy), best = 9.f;
    for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) {
        float kx = cx + (float)i, ky = cy + (float)j;
        uint32_t s = seed ^ (uint32_t)to_i32(kx) * 7919u ^ (uint32_t)to_i32(ky) * 104729u;
        float ox = kx + 0.15f + 0.7f * chance(s, 1) - gx, oy = ky + 0.15f + 0.7f * chance(s, 2) - gy;
        best = leastf(best, ox * ox + oy * oy);
    }
    return withinf(1.f - best / 0.55f, 0.f, 1.f);
}
static void tell_by(float *out, RHideMarkIs i, float v, float faint) {
    float *o = &out[i];
    *o = i == HIDE_IS_TALL ? *o + v * faint : *o + (1.f - *o) * withinf(v * faint, 0.f, 1.f);
}
#define SAY(i, v) tell_by(out, i, v, faint)
static void draw_nail(const HideDot *d, V3 n, float a, float b, float shown, float faint, float *out) {
    // Round at its root, nearly straight at its edge.
    float u = a / shown, w = fabsf(b / shown);
    float q = u < 0.f ? powf(powf(fabsf(u), 2.2f) + powf(w, 2.6f), 1.f / 2.4f) : powf(powf(u, 3.6f) + powf(w, 2.9f), 1.f / 3.2f);
    float plate = ease((1.f - q) / 0.09f);
    // The fold round its root and sides, none at its edge, and the groove between.
    float face = ease((dot(n, d->up) - 0.30f) / 0.30f);
    // Of what the skin under it has of lines, veins and hollows nothing is seen on it.
    float bare = 1.f - plate * face * faint;
    out[HIDE_IS_TALL] *= bare; out[HIDE_IS_DARK] *= bare; out[HIDE_IS_RED] *= bare; out[HIDE_IS_BLUE] *= bare; out[HIDE_IS_BROWN] *= bare;
#define NAIL(i, v) tell(out, i, (v) * face * faint)
    float round_ = ease((0.92f - u) / 0.35f), fold = ring(q, 1.17f, 0.24f) * round_, groove = ring(q, 1.f, 0.07f);
    float ribs = 0.5f + 0.5f * wave(b / shown * 9.f, d->seed);
    // The plate is bent over the finger's end and dives under the fold at its root; past its free edge it stands off the skin.
    float bent = (1.f - w * w) * ease((u + 1.05f) / 0.9f);
    NAIL(HIDE_IS_TALL, d->tall * (1.25f * fold - 1.1f * groove * round_ + plate * (0.20f + 1.35f * bent + 0.03f * ribs)));
    NAIL(HIDE_IS_DARK, 0.75f * groove * (0.55f + 0.45f * round_));
    NAIL(HIDE_IS_RED, 0.35f * fold);
    NAIL(HIDE_IS_NAIL, plate);
    float moon = ease((0.42f - sqrtf(sq(u + 1.02f) + sq(w * 0.62f))) / 0.10f) * 0.45f * ease((d->r - 0.0050f) / 0.0024f);
    // Its free edge is a thin one that follows its end, and nothing of it runs back along the sides.
    float rim = ease((u - 0.86f + 0.16f * w * w) / 0.05f) * ease((0.86f - w) / 0.12f) * 0.8f;
    NAIL(HIDE_IS_QUICK, plate * mostf(rim, moon));
#undef NAIL
}
static void draw_dot(const HideDot *d, V3 p, V3 n, float px, float *out) {
    V3 v = sub(p, d->at);
    float up = dot(v, d->up);
    if (fabsf(up) > 0.003f + d->r * 1.3f || dot(n, d->up) < -0.2f) return;
    V3 across = cross(d->up, d->way);
    float a = dot(v, d->way) / d->long_, b = dot(v, across), shown = mostf(d->r, 0.8f * px), faint = sq(d->r / shown);
    float q = sqrtf(a * a + b * b) / shown;
    if (q > 3.f) return;
    float turn = atan2f(b, a), tall = d->tall;
    uint32_t seed = d->seed;
    switch (d->spot) {
        case HIDE_SPOT_MOLE:
            q = q / edge(turn, seed, 0.12f);
            SAY(HIDE_IS_TALL, tall * sqrtf(dome(q)));
            SAY(HIDE_IS_BROWN, ease((1.08f - q) / 0.3f) * (0.75f + 0.25f * chance(seed, 9)));
            break;
        case HIDE_SPOT_WART: {
            q = q / edge(turn, seed, 0.16f);
            // Grown of many small heads, parted by clefts.
            float head = lobes(a / shown, b / shown, seed), high = powf(dome(q / 1.05f), 0.6f);
            SAY(HIDE_IS_TALL, tall * (high * (0.72f + 0.28f * head) - 0.10f * ring(q, 1.25f, 0.3f)));
            float there = ease((1.15f - q) / 0.3f);
            SAY(HIDE_IS_DARK, there * (0.55f * (1.f - head) + 0.10f) + 0.35f * ring(q, 1.1f, 0.22f));
            SAY(HIDE_IS_BROWN, there * 0.30f);
            SAY(HIDE_IS_RED, 0.3f * ring(q, 1.25f, 0.4f));
            break;
        }
        case HIDE_SPOT_PIT: {
            q = q / edge(turn, seed, 0.2f);
            float rim = ring(q, 1.2f, 0.4f);
            SAY(HIDE_IS_TALL, tall * (0.16f * rim - powf(dome(q), 1.3f)));
            SAY(HIDE_IS_DARK, 0.65f * dome(q));
            SAY(HIDE_IS_RED, 0.25f * rim);
            break;
        }
        case HIDE_SPOT_BOIL:
            q = q / edge(turn, seed, 0.08f);
            SAY(HIDE_IS_TALL, tall * powf(dome(q / 1.1f), 1.2f));
            SAY(HIDE_IS_RED, 0.9f * powf(mostf(1.f - q / 2.6f, 0.f), 1.3f));
            SAY(HIDE_IS_PALE, ease((0.42f - q) / 0.18f));
            break;
        case HIDE_SPOT_SORE: {
            q = q / edge(turn, seed, 0.26f);
            float rough = lobes(a / shown * 1.7f, b / shown * 1.7f, seed + 5), rim = ring(q, 1.02f, 0.24f);
            SAY(HIDE_IS_TALL, tall * (0.7f * rim * (0.6f + 0.4f * rough) - sqrtf(dome(q)) * (0.7f + 0.3f * rough)));
            SAY(HIDE_IS_RAW, ease((0.96f - q) / 0.18f) * (0.7f + 0.3f * rough));
            SAY(HIDE_IS_BROWN, rim * 0.8f);
            SAY(HIDE_IS_RED, 0.9f * mostf(1.f - q / 2.5f, 0.f));
            break;
        }
        case HIDE_SPOT_BUMP:
            SAY(HIDE_IS_TALL, tall * powf(dome(q / edge(turn, seed, 0.1f)), 1.4f));
            SAY(HIDE_IS_RED, 0.12f * dome(q));
            break;
        case HIDE_SPOT_FRECKLE: SAY(HIDE_IS_BROWN, ease((1.1f - q / edge(turn, seed, 0.3f)) / 0.6f) * (0.35f + 0.5f * chance(seed, 8))); break;
        case HIDE_SPOT_BLOTCH: case HIDE_SPOT_BRUISE: case HIDE_SPOT_PALE: {
            float there = ease((1.35f - q / edge(turn, seed, 0.22f)) / 0.9f) * withinf(tall, 0.f, 1.f);
            if (d->spot == HIDE_SPOT_BLOTCH) SAY(HIDE_IS_RED, there);
            else if (d->spot == HIDE_SPOT_PALE) SAY(HIDE_IS_PALE, there);
            // Old blood in the middle, yellow brown where it goes.
            else { SAY(HIDE_IS_BLUE, there * ease((1.f - q) / 0.7f)); SAY(HIDE_IS_RED, there * 0.5f); SAY(HIDE_IS_BROWN, 0.45f * there * ease(q / 0.8f)); }
            break;
        }
        case HIDE_SPOT_NAIL: draw_nail(d, n, a, b, shown, faint, out); break;
        case HIDE_SPOT_DROP:
            q = q / edge(turn, seed, 0.1f + 0.25f * chance(seed, 7));
            SAY(HIDE_IS_TALL, tall * sqrtf(dome(q)));
            SAY(HIDE_IS_INK, ease((1.06f - q) / 0.2f));
            // Large ones stand thick in the middle, and what dries gathers at the rim.
            SAY(HIDE_IS_RED, dome(q) * (0.25f + 0.75f * ease(d->r / 0.0045f)));
            SAY(HIDE_IS_DARK, ring(q, 0.88f, 0.16f) * ease(d->r / 0.0012f));
            break;
    }
}
#undef SAY

static void say_at(const HideMarks *h, const uint32_t *held, size_t many, V3 p, V3 n, float px, float *out) {
    // The nearest piece of each line, by its own width; pieces of one line are next to each other.
    Best best = {0};
    uint32_t whole = UINT32_MAX;
    for (size_t k = 0; k < many; k++) {
        size_t i = held[k];
        if (i >= h->bits.n) {
            if (best.b) { draw_line(best, out); best.b = NULL; }
            draw_dot(&AT(h->dots, i - h->bits.n), p, n, px, out);
            continue;
        }
        const HideBit *b = &h->bits.p[i];
        if (b->whole != whole) {
            if (best.b) { draw_line(best, out); best.b = NULL; }
            whole = b->whole;
        }
        V3 e = sub(b->b, b->a), v = sub(p, b->a);
        float t = withinf(dot(v, e) / dot(e, e), 0.f, 1.f);
        V3 d = sub(v, mul(e, t));
        float up = dot(d, n), wide = mostf(mixed(b->wide[0], b->wide[1], t), 1e-6f);
        // Under or over it by more than it is wide is another fold of the skin.
        if (fabsf(up) > 0.004f + wide * 2.f) continue;
        float off = sqrtf(mostf(dot(d, d) - up * up, 0.f));
        // Finer than a pixel it is drawn a pixel wide, and as much fainter.
        float shown = mostf(wide, 0.7f * px), x = off / shown;
        if (!best.b || x < best.x) best = (Best){x, wide / shown, t, b};
    }
    if (best.b) draw_line(best, out);
}
void hide_run(const HideMarks *h, V3s p, V3s n, float px, float (*out)[MARKED_SAYS]) {
    uint64_t last = UINT64_MAX;
    size_t from = 0, to = 0;
    const HideGrid *g = grid_of(h);
    for (size_t i = 0; i < p.n && i < n.n; i++) {
        memset(out[i], 0, sizeof out[i]);
        if (!g) continue;
        V3 at = AT(p, i);
        uint64_t b = number(boxed(at, h->side));
        if (b != last) {
            size_t lo = 0, hi = g->boxes.n;
            while (lo < hi) { size_t mid = lo + (hi - lo) / 2; if (AT(g->boxes, mid).box < b) lo = mid + 1; else hi = mid; }
            last = b; from = to = 0;
            if (lo < g->boxes.n && AT(g->boxes, lo).box == b) { from = AT(g->boxes, lo).from; to = AT(g->boxes, lo).to; }
        }
        if (to > from) say_at(h, SPAN(g->held, from, to - from), to - from, at, AT(n, i), px, out[i]);
    }
}
static void run(const void *of, V3s p, V3s n, float px, float (*out)[MARKED_SAYS]) { hide_run(of, p, n, px, out); }

// ---- drawings
static float sheet_at(const HideSheet *s, const float p[2]) {
    float x = (p[0] - s->from[0]) / s->step, y = (p[1] - s->from[1]) / s->step;
    if (x < 0.f || y < 0.f || x >= (float)(s->size[0] - 1) || y >= (float)(s->size[1] - 1)) return -1.f;
    size_t i = place(x), j = place(y), w = s->size[0];
    float u = x - truncf(x), v = y - truncf(y);
    return (AT(s->far, j * w + i) * (1.f - u) + AT(s->far, j * w + i + 1) * u) * (1.f - v) + (AT(s->far, (j + 1) * w + i) * (1.f - u) + AT(s->far, (j + 1) * w + i + 1) * u) * v;
}
static float chart_within(const void *of, size_t k, const Round *at) {
    const HideMarks *h = of;
    const HideChart *a = &AT(h->charts, k);
    V2 c[3];
    for (int i = 0; i < 3; i++) {
        uint32_t v = at->v[i];
        if (v >= a->uv.n || !isfinite(a->uv.p[v].c[0])) return -1.f;
        c[i] = a->uv.p[v];
    }
    if (a->round > 0.f) for (int i = 1; i < 3; i++) c[i].c[0] += roundf((c[0].c[0] - c[i].c[0]) / a->round) * a->round;
    float p[2];
    for (int i = 0; i < 2; i++) p[i] = -0.f + c[0].c[i] * at->w[0] + c[1].c[i] * at->w[1] + c[2].c[i] * at->w[2];
    if (a->every > 0.f) p[0] = remf(p[0], a->every);
    return sheet_at(&a->sheet, p);
}
static float chart_cover(const void *of, size_t k, float far, float px) {
    const HideMarks *h = of;
    float soft = mostf(AT(h->charts, k).soft, 0.75f * px);
    return ease(0.5f + far / soft / 2.f);
}
static void ready(const void *of) { grid_of(of); }
Marked hide_marked(const HideMarks *h) { return (Marked){.of = h, .s = h->s, .skin = h->skin, .charts = h->charts.n, .within = chart_within, .cover = chart_cover, .run = run, .ready = ready}; }

// ---- lines
V3s hide_smooth(Mem *m, V3s p, size_t times) {
    V3s out = {0};
    if (p.n < 3 || times < 2) { SIZED(m, out, p.n); copy(out.p, p.p, p.n * sizeof *p.p); return out; }
    SIZED(m, out, (p.n - 1) * times + 1);
    size_t n = 0;
    for (size_t i = 0; i + 1 < p.n; i++) {
        V3 a = AT(p, i ? i - 1 : 0), b = AT(p, i), c = AT(p, i + 1), d = AT(p, i + 2 < p.n ? i + 2 : p.n - 1), q;
        for (size_t k = 0; k < times; k++) {
            float t = (float)k / (float)times;
            for (int j = 0; j < 3; j++) q.c[j] = 0.5f * (2.f * b.c[j] + (c.c[j] - a.c[j]) * t + (2.f * a.c[j] - 5.f * b.c[j] + 4.f * c.c[j] - d.c[j]) * t * t + (3.f * b.c[j] - a.c[j] - 3.f * c.c[j] + d.c[j]) * t * t * t);
            AT(out, n) = q; n++;
        }
    }
    AT(out, n) = AT(p, p.n - 1);
    return out;
}
HideStroke hide_stroke(Mem *m, HideLine line, V3s at, float wide, float deep, uint32_t seed) {
    HideStroke s = {.line = line, .at = at, .seed = seed};
    float n = (float)(at.n > 2 ? at.n : 2) - 1.f;
    SIZED(m, s.wide, at.n);
    SIZED(m, s.deep, at.n);
    for (size_t i = 0; i < at.n; i++) {
        float t = (float)i / n, k = ease(leastf(leastf(t, 1.f - t) * 3.4f, 1.f));
        // Uneven, as nothing in skin is ruled.
        float own = 1.f + 0.28f * wave((float)i * 0.9f, seed ^ 0x51);
        AT(s.wide, i) = wide * (0.55f + 0.45f * k) * own;
        AT(s.deep, i) = deep * k * own;
    }
    return s;
}
HideStroke hide_even(Mem *m, HideLine line, V3s at, float wide, float deep, uint32_t seed) {
    HideStroke s = {.line = line, .at = at, .seed = seed};
    SIZED(m, s.wide, at.n);
    SIZED(m, s.deep, at.n);
    FILL(s.wide, wide);
    FILL(s.deep, deep);
    return s;
}
