// The points of a plume made into a cloud: each laid between the eight places it is near, what is there made soft, cut to what is
// seen, and for what bursts rolled up in billows. The C of `laid` and what it calls in src/fluid/plume.rs.
#include <float.h>
#include "fluid/near.h"

enum { DEEP = 8, PART = 1 << 16 };       // layers of a heap, and points sorted into heaps together

void plume_left(const Plume *p, const PlumePoint *q, size_t step, float out[2]) {
    float been = mostf((float)step + 1.f - q->born, 0.f), age = been / q->lasts;
    // A little is lost by each at its own time, so nothing goes out all at once.
    float old = mostf((p->clumps[0] > 0.f ? been / q->lives : age) - p->thins[0] * (0.7f + 0.15f * withinf(q->off.c[0] + 2.f, 0.f, 4.f)), 0.f) / mostf(p->thins[1], 1.f), fresh = 1.f;
    // A flame comes up out of nothing.
    if (p->burns && !p->burst) { float a = leastf(age / (p->thins[0] * 0.3f), 1.f); fresh = 0.1f + 0.9f * a * a; }
    out[0] = expf(-old * 0.7f) * fresh;
    out[1] = p->cools > 0.f ? withinf(1.f - age / p->cools, 0.f, 1.f) : p->burns ? withinf(1.f - age / (p->thins[0] * 1.25f + p->thins[1] * 1.6f), 0.f, 1.f) : 0.f;
}

/// A point in one place of its heap: which, how far on it is from there, and how much of it there is, and of its heat.
typedef struct { uint32_t at; float f[3], much[2]; } Drop;
LIST(Drop, Drops);
LIST(Drops, Heaps);
typedef struct {
    const Plume *p;
    PlumePoints points;
    size_t step, n[3], slab, heaps;
    const Walls *walls;
    Mem *own;
    Heaps sorted;                        // by part of the points, then by heap
    size_t odd;
    V2s both;
} Laid;

static void sorted(void *of, size_t from, size_t to) {
    Laid *g = of;
    const Plume *o = g->p;
    const Walls *w = g->walls;
    float k = (float)o->fine;
    Drops *heap = SPAN(g->sorted, from / PART * g->heaps, g->heaps);
    for (size_t j = from; j < to; j++) {
        const PlumePoint *p = &AT(g->points, j);
        float left[2];
        plume_left(o, p, g->step, left);
        if (left[0] < 0.004f) continue;
        float far = o->stray * sqrtf(mostf((float)g->step + 1.f - p->born, 0.f)) + 0.12f;
        V3 at = v3(p->at.c[0] + p->off.c[0] * far, p->at.c[1] + p->off.c[1] * far, p->at.c[2] + p->off.c[2] * far);
        if (w) {
            size_t c = near_cell(w, p->at);
            if (near_meets(w, c, near_aside(w, c, p->at), mul(p->off, far).c)) at = walls_until(w, p->at, at);
        }
        // While the lens is open it goes on: laid along its way, a place of the grid at a time.
        V3 way = mul(p->went, o->shutter);
        float many = o->shutter > 0.f ? withinf(ceilf(sqrtf(way.c[0] * way.c[0] + way.c[1] * way.c[1] + way.c[2] * way.c[2]) * k), 1.f, 12.f) : 1.f;
        for (size_t t = 0, all = whole_of(many); t < all; t++) {
            float on = ((float)t + 0.5f) / many - 0.5f;
            size_t i[3];
            Drop d;
            bool in = true;
            for (int a = 0; a < 3 && in; a++) {
                float q = (at.c[a] + way.c[a] * on) * k - 0.5f;
                in = q >= 0.f && q < (float)g->n[a] - 1.f;
                if (!in) break;
                i[a] = (size_t)q;
                d.f[a] = q - (float)i[a];
            }
            if (!in) continue;
            d.at = (uint32_t)(i[0] + g->n[0] * i[1] + g->slab * (i[2] % DEEP));
            d.much[0] = left[0] / many;
            d.much[1] = left[0] * left[1] / many;
            PUSH(g->own, heap[i[2] / DEEP], d);          // a heap for every eight layers there are
        }
    }
}
/// The points are put in heaps by height, and each heap is laid by one thread, those next to each other never at once, for a heap's
/// points reach one layer into the next one's: so the sums are the same whichever thread is first, and no two want one place.
static void heaped(void *of, size_t from, size_t to) {
    Laid *g = of;
    size_t w = g->n[0], s = g->slab;
    for (size_t j = from; j < to; j++) {
        size_t z = j * 2 + g->odd, base = z * DEEP * s, room = g->both.n - base;
        if (room > 2 * DEEP * s) room = 2 * DEEP * s;
        V2 *own = SPAN(g->both, base, room);
        for (size_t part = 0; part < g->sorted.n / g->heaps; part++) {
            const Drops *some = &AT(g->sorted, part * g->heaps + z);
            for (size_t i = 0; i < some->n; i++) {
                const Drop *d = some->p + i;
                float x = d->f[0], y = d->f[1], u = d->f[2], by[4] = {(1.f - y) * (1.f - u), y * (1.f - u), (1.f - y) * u, y * u};
                size_t a = d->at, at[4] = {a, a + w, a + s, a + s + w};
                if (at[3] + 1 >= room) out_of_list(__FILE__, __LINE__, at[3] + 1, room);
                for (int k = 0; k < 4; k++) {
                    V2 *o = own + at[k];
                    float one = by[k] * (1.f - x), two = by[k] * x;
                    o[0].c[0] += one * d->much[0];
                    o[0].c[1] += one * d->much[1];
                    o[1].c[0] += two * d->much[0];
                    o[1].c[1] += two * d->much[1];
                }
            }
        }
    }
}

// ---- only the part with something in it is kept, a little air round it
typedef struct { const Laid *g; pthread_mutex_t lock; bool any; size_t lo[3], hi[3]; } Bounds;
static void bounds(void *of, size_t from, size_t to) {
    Bounds *b = of;
    const Laid *g = b->g;
    size_t w = g->n[0], lo[3] = {SIZE_MAX, SIZE_MAX, SIZE_MAX}, hi[3] = {0};
    bool any = false;
    for (size_t z = from; z < to; z++) for (size_t y = 0; y < g->n[1]; y++) {
        const V2 *row = SPAN(g->both, z * g->slab + y * w, w);
        size_t first = 0, last = w;
        while (first < w && !(row[first].c[0] > 0.05f)) first++;
        if (first == w) continue;
        while (!(row[last - 1].c[0] > 0.05f)) last--;
        size_t a[3] = {first, y, z}, c[3] = {last - 1, y, z};
        for (int k = 0; k < 3; k++) { if (a[k] < lo[k]) lo[k] = a[k]; if (c[k] > hi[k]) hi[k] = c[k]; }
        any = true;
    }
    if (!any) return;
    pthread_mutex_lock(&b->lock);
    for (int k = 0; k < 3; k++) { if (!b->any || lo[k] < b->lo[k]) b->lo[k] = lo[k]; if (!b->any || hi[k] > b->hi[k]) b->hi[k] = hi[k]; }
    b->any = true;
    pthread_mutex_unlock(&b->lock);
}

/// One step of a bell each way: single points no longer show.
typedef struct { const Laid *g; const size_t *m, *lo; int which; Floats v, t; size_t step; } Soft;
static void cut(void *of, size_t from, size_t to) {
    const Soft *f = of;
    for (size_t z = from; z < to; z++) for (size_t y = 0; y < f->m[1]; y++) {
        const V2 *row = SPAN(f->g->both, (f->lo[2] + z) * f->g->slab + (f->lo[1] + y) * f->g->n[0] + f->lo[0], f->m[0]);
        float *o = SPAN(f->v, f->m[0] * (y + f->m[1] * z), f->m[0]);
        for (size_t x = 0; x < f->m[0]; x++) o[x] = row[x].c[f->which];
    }
}
static void softer(void *of, size_t from, size_t to) {
    const Soft *f = of;
    size_t w = f->m[0], h = f->m[1], d = f->m[2], s = f->step;
    const float *all = SPAN(f->v, 0, w * h * d);
    float *t = SPAN(f->t, 0, w * h * d);
    for (size_t z = from; z < to; z++) for (size_t y = 0; y < h; y++) {
        const float *v = all + w * (y + h * z);
        float *restrict o = t + w * (y + h * z);
#define LOW(there, x) ((there) ? *(v + (x) - s) * 0.25f : 0.f)
#define HIGH(there, x) ((there) ? v[(x) + s] * 0.25f : 0.f)
        if (s == 1) {
            o[0] = v[0] * 0.5f + 0.f + HIGH(w > 1, 0);
            for (size_t x = 1; x + 1 < w; x++) o[x] = v[x] * 0.5f + v[x - 1] * 0.25f + v[x + 1] * 0.25f;
            if (w > 1) o[w - 1] = v[w - 1] * 0.5f + LOW(true, w - 1) + 0.f;
        } else {
            bool low = s == w ? y > 0 : z > 0, high = s == w ? y + 1 < h : z + 1 < d;
            if (low && high) for (size_t x = 0; x < w; x++) o[x] = v[x] * 0.5f + *(v + x - s) * 0.25f + v[x + s] * 0.25f;
            else for (size_t x = 0; x < w; x++) o[x] = v[x] * 0.5f + LOW(low, x) + HIGH(high, x);
        }
#undef LOW
#undef HIGH
    }
}
static Floats softened(Mem *mem, const Laid *g, const size_t m[3], const size_t lo[3], int which, unsigned threads) {
    Soft f = {.g = g, .m = m, .lo = lo, .which = which};
    SIZED(mem, f.v, m[0] * m[1] * m[2]);
    SIZED(mem, f.t, m[0] * m[1] * m[2]);
    share(m[2], 1, threads, cut, &f);
    size_t step[3] = {1, m[0], m[0] * m[1]};
    for (int k = 0; k < 3; k++) {
        f.step = step[k];
        share(m[2], 1, threads, softer, &f);
        Floats t = f.v;
        f.v = f.t;
        f.t = t;
    }
    return f.v;
}

typedef struct {
    const Plume *p;
    const Laid *g;
    size_t m[3], lo[3];
    Floats thick, heat, ex, ey;
    V3 src;
    float one, frays, wide, firm;
    V3 mid;
    const Stir *torn, *bent;
} Done;
/// The box's own sides are never seen: what comes near them is gone.
static float edge(const Done *g, size_t i, int k) {
    float a = (float)(i + g->lo[k]), b = k == 2 ? plume_tall_in(g->p) * (float)g->p->fine : (float)g->g->n[k];
    float side = k == 2 ? g->p->open || a > b * 0.5f ? withinf((b - a) / (b * 0.22f), 0.f, 1.f) : 1.f : withinf(leastf(a, b - a) / (b * 0.10f), 0.f, 1.f);
    return side * side * (3.f - 2.f * side);
}
/// How far out toward its box's side a place is, from the source.
static float outward(const Done *g, size_t i, int k, float from, float to) {
    float a = (float)(i + g->lo[k]);
    return mostf(a - from, 0.f) / mostf(to - from, 1.f) + mostf(from - a, 0.f) / (k == 2 ? FLT_MAX : mostf(from, 1.f));
}
static void finished(void *of, size_t from, size_t to) {
    const Done *g = of;
    const Plume *p = g->p;
    size_t w = g->m[0], slab = w * g->m[1];
    float k = (float)p->fine;
    for (size_t z = from; z < to; z++) {
        float ez = edge(g, z, 2) / g->one, *layer = SPAN(g->thick, z * slab, slab);
        for (size_t i = 0; i < slab; i++) {
            float *t = layer + i;
            *t *= AT(g->ex, i % w) * AT(g->ey, i / w) * ez;
            // What bursts comes near all of them at once, and shows a box: it is eaten away from outside, more in some places than
            // in others, its thin places first.
            if (!(p->cools > 0.f && *t > 0.f)) continue;
            float a = outward(g, i % w, 0, g->src.c[0] * k, (float)g->g->n[0]), b = outward(g, i / w, 1, g->src.c[1] * k, (float)g->g->n[1]), c = outward(g, z, 2, g->src.c[2] * k, plume_tall_in(p) * k), u = 0.16f / k;
            V3 s = stir_at(g->torn, v3((float)(i % w + g->lo[0]) * u, (float)(i / w + g->lo[1]) * u, (float)(z + g->lo[2]) * u - (float)g->g->step * 0.01f));
            float far = sqrtf(a * a + b * b + c * c) * (1.f + 0.42f * s.c[0]), left = 1.f - withinf((far - 0.6f) / 0.36f, 0.f, 1.f);
            *t = mostf(*t - 0.4f * (1.f - left), 0.f) * left;
            // By how thin it is and not from some edge on, which would show as one.
            *t *= *t / mostf(*t + g->frays, 1e-6f);
        }
    }
}
static void heated(void *of, size_t from, size_t to) {
    const Done *g = of;
    const float *t = SPAN(g->thick, from, to - from);
    float *h = SPAN(g->heat, from, to - from);
    for (size_t i = 0; i < to - from; i++) h[i] = t[i] > 1e-3f ? withinf(h[i] / t[i], 0.f, 1.f) : 0.f;
}

/// How far the nearest of points strewn about is, one to each unit of room.
static uint32_t cell(float x) { return (uint32_t)(int32_t)(x >= 2147483648.f ? INT32_MAX : x >= -2147483648.f ? (int32_t)x : x < 0.f ? INT32_MIN : 0); }
float plume_balls(V3 p, uint32_t seed) {
    uint32_t i[3];
    float f[3], near = 9.f;
    for (int k = 0; k < 3; k++) { float a = floorf(p.c[k]); f[k] = p.c[k] - a; i[k] = cell(a); }
    for (uint32_t k = 0; k < 27; k++) {
        uint32_t o[3] = {k % 3, k / 3 % 3, k / 9}, h = strewn((i[0] + o[0] - 1u) * 0x9e3779b1u ^ (i[1] + o[1] - 1u) * 0x85ebca77u ^ (i[2] + o[2] - 1u) * 0xc2b2ae3du ^ seed);
        float d[3];
        for (int a = 0; a < 3; a++) d[a] = (float)o[a] - 1.f + 0.1f + 0.8f * (float)(h >> 10 * a & 1023) / 1023.f - f[a];
        near = leastf(near, d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    }
    return sqrtf(near);
}
static float ease(float a, float b, float x) { float t = withinf((x - a) / (b - a), 0.f, 1.f); return t * t * (3.f - 2.f * t); }
/// What bursts rolls over itself in billows on billows, finer than the air here is worked out: round heads with sharp clefts between
/// them. The heads have met the air and are soot; in the clefts it is seen how hot it is within.
static void billowed(void *of, size_t from, size_t to) {
    const Done *g = of;
    const Plume *p = g->p;
    size_t w = g->m[0], slab = w * g->m[1];
    float firm = g->firm, age = mostf(1.05f - 0.9f * (float)g->g->step / p->cools, 0.f);
    for (size_t z = from; z < to; z++) {
        float *layer = SPAN(g->thick, z * slab, slab), *hot = SPAN(g->heat, z * slab, slab);
        for (size_t i = 0; i < slab; i++) {
            float *t = layer + i, *h = hot + i;
            size_t at[3] = {i % w, i / w, z};
            V3 q;
            for (int a = 0; a < 3; a++) q.c[a] = ((float)(at[a] + g->lo[a]) + 0.5f - g->mid.c[a]) / g->wide * 2.3f;
            // In its middle it is still at its hottest, and no one sees through it.
            V3 b = stir_at(g->bent, v3(q.c[0] * 1.7f, q.c[1] * 1.7f + 4.3f, q.c[2] * 1.7f));
            float heart = firm * (1.f - ease(0.9f, 2.1f, sqrtf(q.c[0] * q.c[0] + q.c[1] * q.c[1] + q.c[2] * q.c[2]) * (1.f + 0.2f * b.c[1])));
            if (heart > 0.f) { float own = 0.7f * heart; *h = (*h * *t + own * age) / (*t + own); *t += own; }
            if (*t <= 1e-3f) continue;
            b = stir_at(g->bent, v3(q.c[0] * 1.3f + 2.1f, q.c[1] * 1.3f, q.c[2] * 1.3f));
            for (int a = 0; a < 3; a++) q.c[a] = q.c[a] + 0.30f * b.c[a];
            // 1 on a head, 0 in a cleft, by three sizes of them.
            float large = 1.f - leastf(plume_balls(mul(q, 1.f), p->seed), 1.f), some = 1.f - leastf(plume_balls(mul(q, 2.3f), p->seed ^ 7), 1.f), small = 1.f - leastf(plume_balls(mul(q, 5.1f), p->seed ^ 13), 1.f);
            float head = 0.5f * large + 0.32f * some + 0.18f * small;
            // Eaten into where it is thin, so what is left ends at once and in heads.
            float eaten = 0.62f * firm * (1.f - head), left = mostf(*t - eaten * (1.f - ease(0.5f, 1.6f, *t)), 0.f);
            *t = left * (1.f + firm * 1.2f * ease(0.f, 0.25f, left));
            float open = 1.f - ease(0.28f, 0.66f, 0.55f * large + 0.45f * some);
            *h = withinf(*h * (0.40f + 0.95f * open) + 0.26f * (small - 0.5f) * firm, 0.f, 1.f) * firm + *h * (1.f - firm);
        }
    }
}
/// They go out with it: measured by how far it has come, from its middle, so that they grow and never swim.
static void billows(Done *g, unsigned threads) {
    const Plume *p = g->p;
    PlumePoints all = g->g->points;
    float k = (float)p->fine, sum[3] = {0}, off = 0.f;
    size_t some = all.n / 40000 ? all.n / 40000 : 1;
    float many = (float)((all.n + some - 1) / some);
    for (size_t i = 0; i < all.n; i += some) for (int a = 0; a < 3; a++) sum[a] += AT(all, i).at.c[a];
    for (int a = 0; a < 3; a++) g->mid.c[a] = sum[a] / many * k;
    for (size_t i = 0; i < all.n; i += some) {
        float d[3];
        for (int a = 0; a < 3; a++) { d[a] = AT(all, i).at.c[a] * k - g->mid.c[a]; d[a] *= d[a]; }
        off += d[0] + d[1] + d[2];
    }
    g->wide = mostf(sqrtf(off / many), 1.f);
    // As it ages it frays, and is wool and no crust any more.
    g->firm = 1.f - ease(0.9f, 2.6f, (float)g->g->step / p->cools);
    share(g->m[2], 1, threads, billowed, g);
}
/// How many points lie in a place where this kind is thick: as if all of a step's stood in the source's disc, going up at half a
/// cell a step.
static float full_thick(const Plume *p) {
    float k = (float)p->fine;
    if (p->burst) { float a = p->from * 2.6f * k; return (float)p->points / (4.f * (a * a * a)); }
    float a = mostf(p->from, 0.6f) + 0.5f;
    return (float)p->points / (float)p->full / (3.14159265358979323846264338327950288f * (a * a) * k * k * 0.6f * k);
}

Cloud plume_laid(Mem *mem, const Plume *p, PlumePoints points, size_t step, const Walls *walls, unsigned threads) {
    Mem own;
    mem_open(&own);
    float k = (float)p->fine;
    Laid g = {.p = p, .points = points, .step = step, .walls = walls, .own = &own};
    for (int a = 0; a < 3; a++) g.n[a] = p->n[a] * p->fine;
    g.slab = g.n[0] * g.n[1];
    g.heaps = (g.n[2] + DEEP - 1) / DEEP;
    if (g.slab * DEEP * 2 > UINT32_MAX) give_up("a cloud of more places than can be told");
    SIZED(&own, g.sorted, (points.n + PART - 1) / PART * g.heaps);
    share(points.n, PART, threads, sorted, &g);
    SIZED(&own, g.both, g.slab * g.n[2]);
    for (g.odd = 0; g.odd < 2; g.odd++) share((g.heaps + 1 - g.odd) / 2, 1, threads, heaped, &g);
    Bounds b = {.g = &g, .lock = PTHREAD_MUTEX_INITIALIZER};
    share(g.n[2], 4, threads, bounds, &b);
    pthread_mutex_destroy(&b.lock);
    float one = 1.f / (plume_high(p) * k);
    Cloud out = {.step = one};
    if (!b.any) {
        for (int a = 0; a < 3; a++) out.n[a] = 2;
        SIZED(mem, out.thick, 8);
        FILL(out.thick, 0.f);
        cloud_blocked(mem, &out);
        mem_close(&own);
        return out;
    }
    Done d = {.p = p, .g = &g, .src = plume_source(p), .one = full_thick(p)};
    for (int a = 0; a < 3; a++) {
        d.lo[a] = b.lo[a] < 3 ? 0 : b.lo[a] - 3;
        size_t end = b.hi[a] + 4 < g.n[a] ? b.hi[a] + 4 : g.n[a];
        out.n[a] = d.m[a] = end - d.lo[a];
        out.lo.c[a] = ((float)d.lo[a] - d.src.c[a] * k) * one;
    }
    d.thick = softened(mem, &g, d.m, d.lo, 0, threads);
    if (p->burns) { d.heat = softened(mem, &g, d.m, d.lo, 1, threads); share(d.heat.n, 16384, threads, heated, &d); }
    SIZED(&own, d.ex, d.m[0]);
    SIZED(&own, d.ey, d.m[1]);
    for (size_t i = 0; i < d.m[0]; i++) AT(d.ex, i) = edge(&d, i, 0);
    for (size_t i = 0; i < d.m[1]; i++) AT(d.ey, i) = edge(&d, i, 1);
    // Its thinnest threads are gone first, or it ends as a ball of hairs.
    d.frays = p->frays * withinf(((float)step - p->cools * 0.7f) / 60.f, 0.f, 1.f);
    if (p->cools > 0.f) { d.torn = stir_new(&own, p->seed ^ 0x746f726eu); d.bent = stir_new(&own, p->seed ^ 0x62696c6cu); }
    share(d.m[2], 1, threads, finished, &d);
    // Heat is only there for what burns; what cools and does not is no kind there is.
    if (p->cools > 0.f && d.heat.n) billows(&d, threads);
    out.thick = d.thick;
    out.heat = d.heat;
    cloud_blocked(mem, &out);
    mem_close(&own);
    return out;
}
