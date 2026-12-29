// Land: raised by a map of uplift, cut by its own rivers (the stream-power law, solved downstream to up, so valleys branch and all of it
// drains), its slopes let slide, from a coarse map to a fine one. What comes out is a height for each place and where water runs, soil
// lies and rock is bare. The first half of src/world/land.rs; its model is made in terrain.c.
#include <time.h>
#include "base/sort.h"
#include "road/road.h"
#include "world/course.h"
#include "world/raise.h"

float land_fbm(float x, float y, uint32_t octaves, uint32_t seed) {
    float s = 0.f, by = 1.f, f = 1.f, all = 0.f;
    for (uint32_t o = 0; o < octaves; o++) { s += by * noise2(x * f, y * f, (float)o * 3.7f + 0.31f, seed + o * 131); all += by; by *= 0.5f; f *= 2.03f; }
    return s / all * 1.5f;
}
static void weights(float t, float o[4]) { o[0] = ((-0.5f * t + 1.f) * t - 0.5f) * t; o[1] = (1.5f * t - 2.5f) * t * t + 1.f; o[2] = ((-1.5f * t + 2.f) * t + 0.5f) * t; o[3] = (0.5f * t - 0.5f) * t * t; }
/// Between what is around a place on a square map.
static float cubic(Floats h, size_t n, float x, float y) {
    float a[4], b[4], sum = -0.f;
    x = withinf(x, 0.f, (float)(n - 1));
    y = withinf(y, 0.f, (float)(n - 1));
    size_t i = lower_n(place((double)x), n - 2), j = lower_n(place((double)y), n - 2);
    weights(x - (float)i, a);
    weights(y - (float)j, b);
    for (size_t q = 0; q < 4; q++) {
        size_t row = (j + q < 1 ? 0 : lower_n(j + q - 1, n - 1)) * n; float in = -0.f;
        for (size_t p = 0; p < 4; p++) in += a[p] * AT(h, row + (i + p < 1 ? 0 : lower_n(i + p - 1, n - 1)));
        sum += b[q] * in;
    }
    return sum;
}
float terra_at(const Ground *g, double x, double y) { float half = g->step * (float)(g->n - 1) / 2.f; return cubic(g->h, g->n, ((float)x + half) / g->step, ((float)y + half) / g->step); }

typedef struct { Floats from, to; size_t n, many; float k; } Grown_;
static void grow_job(void *of, size_t a, size_t b) { Grown_ *g = of; for (size_t o = a; o < b; o++) AT(g->to, o) = cubic(g->from, g->n, (float)(o % g->many) * g->k, (float)(o / g->many) * g->k); }
Floats land_grown(Mem *m, Floats h, size_t n, size_t to, unsigned threads) {
    Grown_ g = {.from = h, .n = n, .many = to, .k = (float)(n - 1) / (float)(to - 1)};
    SIZED(m, g.to, to * to);
    share(to * to, 4096, threads, grow_job, &g);
    return g.to;
}

// ---- a map that is not square to the land
/// Water goes from a place of the map to one of the eight round it, so on a plain map every stream ran along its rows, down its columns or
/// across them, and all ridges between them too: a land laid out with a ruler. So the map water runs over is bent: where its place x, y lies in
/// the land, in places; `far`: how many it is off at most, about, 0 for a plain one. Its rim is the land's.
typedef struct { size_t n; float far; uint32_t seed; } Bent;
static V2 bent_at(Bent b, V2 p) {
    if (b.far <= 0.f) return p;
    float x = p.c[0], y = p.c[1], end = (float)(b.n - 1), in = grid_smoothstep(0.f, 20.f, leastf(leastf(x, y), leastf(end - x, end - y))) * b.far, o[2];
    for (uint32_t k = 0; k < 2; k++) o[k] = in * (1.9f * noise2(x / 47.f, y / 47.f, 0.13f, b.seed + 4 + k) + 0.85f * noise2(x / 21.f, y / 21.f, 0.37f, b.seed + k) + 0.24f * noise2(x / 8.f, y / 8.f, 0.71f, b.seed + 2 + k));
    return uv2(x + o[0], y + o[1]);
}
/// Which place of the map lies there.
static V2 bent_from(Bent b, V2 to) {
    V2 p = to;
    if (b.far > 0.f) for (int i = 0; i < 24; i++) { V2 q = bent_at(b, p); const float x = to.c[0] - q.c[0], y = to.c[1] - q.c[1]; if (fabsf(x) + fabsf(y) < 0.03f) break; p = uv2(p.c[0] + x * 0.9f, p.c[1] + y * 0.9f); }
    return p;
}
/// The places of one map in another, each fourth of them looked for and the rest between those: it bends far more slowly than that.
typedef struct { Floats from, to; Bent was, is; V2s at; size_t many; } Rebent;
static void rebend_look(void *of, size_t a, size_t b) {
    Rebent *g = of; float k = (float)(g->was.n - 1) / (float)(g->is.n - 1);
    for (size_t o = a; o < b; o++) { V2 p = bent_at(g->is, uv2((float)(o % g->many * 4), (float)(o / g->many * 4))); AT(g->at, o) = bent_from(g->was, uv2(p.c[0] * k, p.c[1] * k)); }
}
static void rebend_job(void *of, size_t a, size_t b) {
    Rebent *g = of; const size_t n = g->is.n, many = g->many;
    for (size_t o = a; o < b; o++) {
        size_t x = o % n, y = o / n, i = lower_n(x / 4, many - 2), j = lower_n(y / 4, many - 2); float u = (float)(x - i * 4) / 4.f, v = (float)(y - j * 4) / 4.f, at[2];
        V2 p = AT(g->at, j * many + i), q = AT(g->at, j * many + i + 1), r = AT(g->at, (j + 1) * many + i), s = AT(g->at, (j + 1) * many + i + 1);
        for (int c = 0; c < 2; c++) at[c] = (p.c[c] * (1.f - u) + q.c[c] * u) * (1.f - v) + (r.c[c] * (1.f - u) + s.c[c] * u) * v;
        AT(g->to, o) = cubic(g->from, g->was.n, at[0], at[1]);
    }
}
/// Both maps of it, from one that is bent so to one that is bent otherwise.
static void rebent(Mem *m, Floats *const of[2], Bent was, Bent is, unsigned threads) {
    Rebent g = {.was = was, .is = is, .many = (is.n - 1) / 4 + 1};
    SIZED(m, g.at, g.many * g.many);
    share(g.at.n, 512, threads, rebend_look, &g);
    for (int i = 0; i < 2; i++) { g.from = *of[i]; g.to = (Floats){0}; SIZED(m, g.to, is.n * is.n); share(g.to.n, 4096, threads, rebend_job, &g); *of[i] = g.to; }
}

typedef enum { MOUNTAINS, HILLS, VALLEY, CANYON, ISLAND, VOLCANO, DUNES } LandIs;
/// How a kind of land is made.
typedef struct {
    float cut, steep, creep;                // how fast water cuts against how fast it is raised; the steepest it stays, as rise over run; how soft its ground creeps, 0 to 1
    size_t rounds;                          // on the coarse map
    bool rising;                            // it is raised while it is cut; or it stood high and water has only begun
    float gully, crag;                      // how deep its slopes are gullied; how broken the rock of what is steep is
} Way_;
static const Way_ WAYS[] = {
    [MOUNTAINS] = {1.f, 1.25f, 0.03f, 110, true, 0.17f, 1.f}, [HILLS] = {0.7f, 0.55f, 0.5f, 70, true, 0.05f, 0.f}, [VALLEY] = {1.f, 1.15f, 0.05f, 90, true, 0.15f, 1.f}, [CANYON] = {1.1f, 2.4f, 0.02f, 40, false, 0.08f, 0.f},
    [ISLAND] = {0.9f, 0.95f, 0.12f, 90, true, 0.13f, 0.6f}, [VOLCANO] = {0.35f, 0.80f, 0.12f, 10, false, 0.15f, 0.45f}, [DUNES] = {1.f, 1.25f, 0.03f, 110, true, 0.17f, 1.f},
};
static LandIs land_is(const RLand *l) { static const char *const KINDS[] = {"mountains", "hills", "valley", "canyon", "island", "volcano", "dunes"}; for (size_t i = 0; i < COUNT(KINDS); i++) if (IS(l->kind, KINDS[i])) return (LandIs)i; return MOUNTAINS; }
float land_crag(const RLand *l) { return l->erode > 0. ? WAYS[land_is(l)].crag : 0.f; }

/// Where it is raised, 0 to 1.
static float plan(const RLand *l, LandIs is, float u, float v) {
    uint32_t s = folded(l->seed); float x = u - 0.5f, y = v - 0.5f, wx, wy, edge = 1.f - (mostf(fabsf(x), fabsf(y)) * 2.f);
#define WARP(k) (land_fbm(u * 2.2f, v * 2.2f, 3, s ^ (k)) * 0.16f)
#define F(k, o, by) land_fbm(u * k, v * k, o, by)
    if (l->plan.is) { float n = (float)(l->plan.v.a - 1); return withinf(cubic(l->plan.v.b, l->plan.v.a, u * n, v * n), 0.f, 1.f); }
    if (is == ISLAND || is == VOLCANO) { wx = x + WARP(5); wy = y + WARP(9); } else wx = wy = 0.f;
    switch (is) {
        case HILLS: return withinf(0.55f + 0.6f * F(2.6f, 3, s), 0.08f, 1.f);
        case VALLEY: {
            // High on both sides of a way that winds through.
            float mid = land_fbm(u * 1.6f, 0.4f, 2, s ^ 3) * 0.2f, off = mostf(fabsf(y - mid) * 2.6f - 0.10f, 0.f);
            return withinf(off * off * (3.f - 2.f * leastf(off, 1.f)) * (0.75f + 0.5f * F(3.f, 3, s)), 0.01f, 1.f);
        }
        case ISLAND: {
            // Its shore runs in and out; round it the ground goes on down under the sea.
            float r = sqrtf(wx * wx + wy * wy) * 2.25f + F(5.f, 3, s ^ 21) * 0.16f, up = mostf(1.f - r, 0.f);
            return withinf(0.035f * withinf(edge * 2.f, 0.f, 1.f) + powf(up, 1.15f) * (1.f + 0.6f * F(3.f, 3, s)), 0.f, 1.f);
        }
        case VOLCANO: {
            float r = hypotf(wx * 0.35f + x * 0.65f, wy * 0.35f + y * 0.65f) * 2.15f;
            // Steeper the higher it is, and never quite level at its foot.
            return powf(mostf(1.f - r, 0.f), 2.1f) * (1.f + 0.16f * F(6.f, 3, s ^ 23)) + 0.02f * F(4.f, 3, s ^ 24);
        }
        case CANYON: return 0.86f + 0.16f * F(2.4f, 3, s);
        case MOUNTAINS: case DUNES: default: {
            // A range: ridges of high ground, low at two of its sides.
            float ridge = 1.f - fabsf(land_fbm(u * 1.7f + WARP(31), v * 1.7f + WARP(33), 3, s)) * 1.7f;
            return withinf((0.30f + 0.85f * powf(mostf(ridge, 0.f), 1.5f)) * withinf(edge * 3.6f, 0.18f, 1.f), 0.03f, 1.f);
        }
    }
#undef WARP
#undef F
}

// ---- how water finds its way
/// The ground with its hollows filled, the places from low to high, and the one each runs to (itself where it leaves).
typedef struct { Floats full; Ids order, to; } Run;
static const int ROUND[8][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}, {1, 1}, {-1, 1}, {-1, -1}, {1, -1}};
/// The place beside another, or n * n where the map ends.
static inline size_t next_to(size_t i, size_t n, int k) {
    ptrdiff_t x = (ptrdiff_t)(i % n) + ROUND[k][0], y = (ptrdiff_t)(i / n) + ROUND[k][1];
    return x < 0 || y < 0 || x >= (ptrdiff_t)n || y >= (ptrdiff_t)n ? n * n : (size_t)y * n + (size_t)x;
}
LIST(uint64_t, Heap);
static void heap_put(Mem *m, Heap *h, uint64_t x) {
    size_t i = h->n;
    PUSH(m, *h, x);
    for (; i && h->p[(i - 1) / 2] > x; i = (i - 1) / 2) h->p[i] = h->p[(i - 1) / 2];
    h->p[i] = x;
}
static uint64_t heap_take(Heap *h) {
    uint64_t least_ = AT(*h, 0), x = h->p[--h->n]; size_t i = 0, n = h->n;
    for (size_t c; (c = i * 2 + 1) < n; i = c) { if (c + 1 < n && h->p[c + 1] < h->p[c]) c++; if (h->p[c] >= x) break; h->p[i] = h->p[c]; }
    if (n) h->p[i] = x;
    return least_;
}
/// `loose`: a step across is as long as it is only on the whole, longer at one place and shorter at the next (Fairfield and Leymarie's way). By the
/// steepest of eight alone the water of an even slope ran in lines side by side to its foot; so it wanders, meets and is a tree.
typedef struct { const Run *r; const Flags *out; size_t n; bool loose; } Falling;
static void falling(void *of, size_t from, size_t to) {
    Falling *q = of; size_t n = q->n;
    for (size_t i = from; i < to; i++) {
        float best = 0.f, z = AT(q->r->full, i); uint32_t at = (uint32_t)i;
        if (!AT(*q->out, i)) for (int k = 0; k < 8; k++) {
            size_t j = next_to(i, n, k);
            if (j == n * n) continue;
            // The numbers of the place keep even ground from draining in rows.
            float luck = noise_unit(noise_hash((int32_t)i, k, 5, 9)), fall = (z - AT(q->r->full, j)) * (k < 4 ? 1.f : q->loose ? 1.f / (2.f - luck) : 0.707106781186547524400844362104849039f) * (0.94f + 0.12f * luck);
            if (fall > best) { best = fall; at = (uint32_t)j; }
        }
        AT(q->r->to, i) = at;
    }
}
static Run runs(Mem *m, Floats h, size_t n, float step, Flags out, bool loose, unsigned threads) {
    // Low to high from where water leaves, every hollow filled to its brim and a hair more (Barnes' flood).
    Run r = {0}; float low = 3.40282347e38f, hair = step * 1e-4f, z; Heap heap = {0}; uint32_t bits;
    for (size_t i = 0; i < h.n; i++) low = leastf(low, h.p[i]);
    SIZED(m, r.full, h.n); SIZED(m, r.to, h.n); SIZED(m, r.order, h.n); SIZED(m, heap, n * 8);
    r.order.n = heap.n = 0;
#define KEY(at, i) (z = mostf((at) - low, 0.f) + 1.f, memcpy(&bits, &z, 4), (uint64_t)bits << 32 | (i))
    for (size_t i = 0; i < h.n; i++) { r.full.p[i] = out.p[i] ? h.p[i] : 3.40282347e38f; if (out.p[i]) heap_put(m, &heap, KEY(h.p[i], i)); }
    while (heap.n) {
        size_t i = (uint32_t)heap_take(&heap);
        PUSH(m, r.order, (uint32_t)i);
        for (int k = 0; k < 8; k++) {
            size_t j = next_to(i, n, k);
            if (j == n * n || AT(r.full, j) < 3.40282347e38f) continue;
            r.full.p[j] = mostf(h.p[j], r.full.p[i] + hair);
            heap_put(m, &heap, KEY(r.full.p[j], j));
        }
    }
#undef KEY
    Falling q = {&r, &out, n, loose};
    share(h.n, 4096, threads, falling, &q);
    return r;
}
static bool on_rim(size_t i, size_t n) { size_t x = i % n, y = i / n; return !x || !y || x == n - 1 || y == n - 1; }
static Flags rims(Mem *m, size_t n) { Flags o = {0}; SIZED(m, o, n * n); for (size_t i = 0; i < n * n; i++) o.p[i] = on_rim(i, n); return o; }
Ids terra_drains(Mem *m, const Ground *g, unsigned threads) { return runs(m, g->h, g->n, g->step, rims(m, g->n), false, threads).to; }
/// How much land drains through each place, in square metres.
static Floats drained(Mem *m, const Run *r, float step) {
    Floats a = {0};
    floats_to(m, &a, r->to.n, step * step);
    for (size_t k = r->order.n; k-- > 0;) { uint32_t i = r->order.p[k], t = AT(r->to, i); if (t != i) AT(a, t) += AT(a, i); }
    return a;
}

// ---- what comes down
/// Slopes steeper than they can be let some of themselves down, some rounds of it. `laid`: what came to rest where. `hold`: the steepest each place stays, or `steep` when there is none.
typedef struct { Floats h, new, laid, hold; size_t n; float step, steep, creep; } Slide;
static void slid(void *of, size_t from, size_t to) {
    Slide *q = of; size_t n = q->n; const float *h = q->h.p; float step = q->step;
    if (q->h.n != n * n || q->new.n != n * n || q->laid.n != n * n || (q->hold.n && q->hold.n != n * n)) give_up("a slope of another size");
    for (size_t i = from; i < to; i++) {
        float sum = 0.f, own = q->hold.n ? q->hold.p[i] : q->steep;
        for (int k = 0; k < 8; k++) {
            size_t j = next_to(i, n, k);
            if (j == n * n) continue;
            float far = step * (k < 4 ? 1.f : 1.41421356237309504880f), d = h[j] - h[i], most_ = far * (own + (q->hold.n ? q->hold.p[j] : q->steep)) * 0.5f, over = mostf(fabsf(d) - most_, 0.f) * signumf(d);
            sum += (over * 0.11f + d * q->creep * 0.07f) * (k < 4 ? 1.f : 0.7f);
        }
        q->new.p[i] = h[i] + sum;
        q->laid.p[i] += mostf(sum, 0.f);
    }
}
static void slide(Floats *h, size_t n, float step, float steep, Floats hold, float creep, int rounds, Floats laid, unsigned threads) {
    Slide q = {.h = *h, .laid = laid, .hold = hold, .n = n, .step = step, .steep = steep, .creep = creep};
    Mem own;
    mem_open(&own);
    SIZED(&own, q.new, h->n);
    for (int i = 0; i < rounds; i++) { share(n * n, 4096, threads, slid, &q); Floats t = q.h; q.h = q.new; q.new = t; }
    if (q.h.p != h->p) copy(h->p, q.h.p, h->n * sizeof(float));
    mem_close(&own);
}
#define EVEN ((Floats){0})

/// Gullies down every slope: waves whose crests run downhill, each lot turned by the ones before it, so that small ones branch off the
/// large. `apart` is how far from one to the next, in places of the map; `hard`: 0 round as in earth, 1 as rock breaks, two flat sides that
/// meet in an edge.
typedef struct Gullies Gullies;
struct Gullies {
    Floats h, old;
    size_t n;
    float step, apart, hard;
    uint32_t seed;
    float (*by)(const Gullies *q, size_t i, float slope);
    float deep, steep;                      // of `by`: on a slope
    const struct Crags *of;                 // and in rock
    float k, o;
};
static float old_at(Floats old, size_t n, ptrdiff_t x, ptrdiff_t y) { ptrdiff_t e = (ptrdiff_t)n - 1; x = x < 0 ? 0 : x > e ? e : x; y = y < 0 ? 0 : y > e ? e : y; return AT(old, (size_t)y * n + (size_t)x); }
static void gullied(void *of, size_t from, size_t to) {
    Gullies *q = of; size_t n = q->n; float long_ = q->apart; uint32_t seed = q->seed;
    for (size_t i = from; i < to; i++) {
        // The way down, as the ground at large has it.
        ptrdiff_t x = (ptrdiff_t)(i % n), y = (ptrdiff_t)(i / n), r = (ptrdiff_t)mostf(long_ * 0.35f, 1.f);
        float gx = (old_at(q->old, n, x + r, y) - old_at(q->old, n, x - r, y)) / (float)(2 * r) / q->step, gy = (old_at(q->old, n, x, y + r) - old_at(q->old, n, x, y - r)) / (float)(2 * r) / q->step, slope = hypotf(gx, gy), k = q->by(q, i, slope), re = 0.f, im = 0.f;
        if (k <= 0.f || slope < 1e-4f) continue;
        float sx = -gy / slope, sy = gx / slope, px = (float)x / long_, py = (float)y / long_, cx = floorf(px), cy = floorf(py);
        for (int b = -1; b <= 2; b++) for (int a = -1; a <= 2; a++) {
            float qx = cx + (float)a, qy = cy + (float)b; uint32_t id = noise_hash(to_i32(qx), to_i32(qy), to_i32(long_), seed);
            float ox = px - qx - noise_unit(id) + 0.5f, oy = py - qy - noise_unit(noise_hash((int32_t)id, 1, 2, seed)) + 0.5f, w = squaref(mostf(1.f - (ox * ox + oy * oy) / 2.4f, 0.f)), t = (ox * sx + oy * sy) * (float)TAU64 + noise_unit(noise_hash((int32_t)id, 3, 4, seed)) * 2.f;
            re += w * cosf(t);
            im += w * sinf(t);
        }
        // Sharp crests and round beds.
        float wave = re / mostf(hypotf(re, im), 0.25f);
        wave = wave + ((1.f - acosf(withinf(wave, -1.f, 1.f)) * 0.636619772367581343075535053490057448f) - wave) * q->hard;
        AT(q->h, i) += (wave * 0.5f - (1.f - fabsf(wave)) * 0.25f) * k * long_ * q->step;
    }
}
static Floats floats_like(Mem *m, Floats of) { Floats o = {0}; SIZED(m, o, of.n); copy(o.p, of.p, of.n * sizeof *o.p); return o; }
static void gullies(Gullies q, unsigned threads) { Mem own; mem_open(&own); q.old = floats_like(&own, q.h); share(q.h.n, 1024, threads, gullied, &q); mem_close(&own); }
static float on_slope(const Gullies *q, size_t i, float s) { (void)i; return q->deep * grid_smoothstep(0.10f, 0.8f, s / leastf(q->steep, 1.2f)) * leastf(s, 1.2f); }

/// Ground in beds, hard and soft by turns: steps a canyon's sides fall in.
static float beds(float z, float x, float y, float high, uint32_t seed) {
    float wave = land_fbm(x * 1.5f, y * 1.5f, 2, seed ^ 91) * 0.25f, t = mostf(z / high * 6.5f + wave, 0.f), i = floorf(t), f = t - i, hard = 0.35f + 0.4f * noise_unit(noise_hash(to_i32(i), 3, 3, seed));
    // Up a cliff, then along a bench that rises a little.
    float g = f < hard ? f / hard * 0.24f : 0.24f + (f - hard) / (1.f - hard) * 0.76f;
    g = grid_smoothstep(0.f, 1.f, g) * 0.55f + g * 0.45f;
    return (i + g - wave) / 6.5f * high;
}

/// What is steep is rock, and rock does not lie even: buttresses with gullies between them, smaller ones on their sides, each broken in flat
/// faces along its joints, beds that stand as cliffs over ledges, and fans of rubble at the foot. Without it a mountain is what sand would
/// be, a heap as steep as it holds.
typedef struct Crags {
    Floats h, old, steep;
    V2s way;
    size_t n, r;
    float step, wide, much, l, k, thick, tx, ty;
    uint32_t seed, s;
    int o;
} Crags;
static void ways_job(void *of, size_t from, size_t to) {
    Crags *q = of; size_t n = q->n, r = q->r;
    for (size_t i = from; i < to; i++) {
        size_t x = i % n, y = i / n, a = lower_n(x + r, n - 1), b = x < r ? 0 : x - r, c = lower_n(y + r, n - 1), d = y < r ? 0 : y - r;
        AT(q->way, i) = uv2((AT(q->old, y * n + a) - AT(q->old, y * n + b)) / ((float)(a - b) * q->step), (AT(q->old, c * n + x) - AT(q->old, d * n + x)) / ((float)(c - d) * q->step));
    }
}
static float in_rock(const Gullies *g, size_t i, float s) {
    const Crags *q = g->of; float x = (float)(i % q->n) * q->step, y = (float)(i / q->n) * q->step;
    // Deep in one part of a wall and shallow in the next.
    float own = 0.55f + 0.9f * withinf(0.5f + 0.7f * noise2(x / q->wide * 0.35f, y / q->wide * 0.35f, 0.7f + g->o, q->seed ^ 0x31), 0.f, 1.f);
    return q->much * g->k * AT(q->steep, i) * own * leastf(s, 1.f);
}
static void faces_job(void *of, size_t from, size_t to) {
    Crags *q = of; size_t n = q->n; float l = q->l, step = q->step; uint32_t s = q->s;
    for (size_t i = from; i < to; i++) {
        float m = AT(q->steep, i), x = (float)(i % n) * step, y = (float)(i / n) * step, sum = 0.f, all = 0.f, met[9][2], near = 3.40282347e38f;
        if (m <= 0.02f) continue;
        // Its sides are cracks, never quite straight.
        float qx = x / l + 0.16f * noise2(x / l * 1.9f, y / l * 1.9f, 0.1f, s), qy = y / l + 0.16f * noise2(x / l * 1.9f, y / l * 1.9f, 0.9f, s); int32_t cx = to_i32(floorf(qx)), cy = to_i32(floorf(qy));
        // Farther down it than across it, as rock splits; the nearest and the next, with what lies between them drawn together.
        V2 g = AT(q->way, i); float sl = mostf(hypotf(g.c[0], g.c[1]), 1e-4f), dx = g.c[0] / sl, dy = g.c[1] / sl;
        for (int b = -1; b <= 1; b++) for (int a = -1; a <= 1; a++) {
            int32_t ix = plus(cx, a), iy = plus(cy, b), r = (int32_t)noise_hash(ix, iy, q->o, s);
#define U(k) noise_unit(noise_hash(r, k, 1, s))
            float mx = (float)ix + 0.5f + (U(1) - 0.5f) * 0.9f, my = (float)iy + 0.5f + (U(2) - 0.5f) * 0.9f, ex = qx - mx, ey = qy - my, down = ex * dx + ey * dy, side = ey * dx - ex * dy, dist = hypotf(down * 0.72f, side * 1.25f);
            size_t j = lower_n(place((double)mostf(roundf(my * l / step), 0.f)), n - 1) * n + lower_n(place((double)mostf(roundf(mx * l / step), 0.f)), n - 1); V2 w = AT(q->way, j);
            met[(b + 1) * 3 + a + 1][0] = dist;
            met[(b + 1) * 3 + a + 1][1] = AT(q->old, j) + (w.c[0] * (0.82f + 0.5f * U(3)) + (U(4) - 0.5f) * 0.55f * sl) * (x - (float)(j % n) * step) + (w.c[1] * (0.82f + 0.5f * U(5)) + (U(6) - 0.5f) * 0.55f * sl) * (y - (float)(j / n) * step);
            near = leastf(near, dist);
#undef U
        }
        float soft = mostf(step * 0.9f / l, 0.02f);
        for (int k = 0; k < 9; k++) { float w = expf(-(met[k][0] - near) / soft); sum += met[k][1] * w; all += w; }
        // No face stands so far off that it would be a wall of its own.
        AT(q->h, i) += withinf(sum / all - AT(q->old, i), -l * 0.6f, l * 0.6f) * q->k * m * q->much;
    }
}
static void ledges_job(void *of, size_t from, size_t to) {
    Crags *q = of; size_t n = q->n; float thick = q->thick;
    for (size_t i = from; i < to; i++) {
        float m = AT(q->steep, i), x = (float)(i % n) * q->step, y = (float)(i / n) * q->step, *z = &AT(q->h, i);
        if (m <= 0.f) continue;
        float bent = thick * (1.1f * noise2(x / thick * 0.12f, y / thick * 0.12f, 0.3f, q->seed ^ 0x83 ^ (uint32_t)q->o) + 0.35f * noise2(x / thick * 0.6f, y / thick * 0.6f, 0.8f, q->seed ^ 0x85)), off = x * q->tx + y * q->ty + bent, t = (*z + off) / thick, b = floorf(t), f = t - b, hard = 0.30f + 0.45f * noise_unit(noise_hash(to_i32(b), 9, q->o, q->seed));
        float g = f < hard ? f / hard * 0.80f : 0.80f + (f - hard) / (1.f - hard) * 0.20f;
        // Where it has fallen away there is no ledge.
        float whole_ = grid_smoothstep(-0.35f, 0.25f, noise2(x / thick * 0.22f, y / thick * 0.22f, b * 0.37f, q->seed ^ 0x87));
        *z += (g - f) * thick * q->k * q->much * m * whole_;
    }
}
static void crags(Floats *h, size_t n, float step, float high, float much, uint32_t seed, unsigned threads) {
    Mem own, *m = &own;
    mem_open(m);
    Crags q = {.h = *h, .old = *h, .n = n, .step = step, .much = much, .seed = seed}; float wide_ = withinf(high * 0.16f, step * 6.f, (float)(n - 1) * step * 0.12f), long_ = wide_ * 1.7f; Floats none = {0};
    q.wide = wide_;
    SIZED(m, q.way, n * n);
    // How steep it is at large, for a gully's own sides count for nothing; and which way.
    q.r = within_n(place((double)(wide_ * 0.3f / step)), 1, 40);
    share(n * n, 4096, threads, ways_job, &q);
    for (size_t i = 0; i < n * n; i++) PUSH(m, q.steep, grid_smoothstep(0.42f, 0.95f, hypotf(q.way.p[i].c[0], q.way.p[i].c[1])));
    for (int o = 0; o < 3 && !(long_ < step * 4.f); o++, long_ *= 0.42f) { static const float K[] = {0.40f, 0.22f, 0.10f}; gullies((Gullies){.h = *h, .n = n, .step = step, .apart = long_ / step, .hard = 0.85f, .by = in_rock, .of = &q, .k = K[o], .o = (float)o, .seed = seed ^ 0x71 ^ ((uint32_t)o * 977)}, threads); }
    // Faces: what lies about one middle is one plane, leaned a little its own way, and a step where two meet that lie apart.
    q.l = wide_ * 0.62f;
    q.old = (Floats){0};
    for (q.o = 0; q.o < 3 && !(q.l < step * 3.f); q.o++, q.l *= 0.40f) {
        static const float K[] = {0.85f, 0.8f, 0.7f};
        SIZED(m, q.old, h->n);
        copy(q.old.p, h->p, h->n * sizeof(float));
        q.r = upper_n(place((double)(q.l * 0.35f / step)), 1);
        share(n * n, 4096, threads, ways_job, &q);
        q.k = K[q.o];
        q.s = seed ^ 0xFACE ^ ((uint32_t)q.o * 7919);
        share(n * n, 1024, threads, faces_job, &q);
    }
    // Beds, tilted a little, thick and thin: a cliff, then a ledge that catches snow and scree.
    q.tx = (noise_unit(noise_hash(1, 2, 3, seed)) - 0.5f) * 0.36f;
    q.ty = (noise_unit(noise_hash(4, 5, 6, seed)) - 0.5f) * 0.36f;
    for (q.o = 0; q.o < 2; q.o++) {
        q.thick = q.o ? high * 0.030f : high * 0.085f;
        q.k = q.o ? 0.85f : 0.95f;
        if (!(q.thick < step * 1.5f)) share(n * n, 2048, threads, ledges_job, &q);
    }
    // What stands steeper than rock can comes down.
    floats_to(m, &none, n * n, 0.f);
    slide(h, n, step, 2.6f, EVEN, 0.f, 3, none, threads);
    mem_close(m);
}

// ---- one job for each thing said of every place
typedef struct { const RLand *l; LandIs is; Floats h, a, b; size_t n; uint32_t seed; float x, y, z, w; Bent bent; } Each;
/// A desert's ground: waves with a long side to the wind and a short steep one away from it.
static float dune(float u, float v, float k, float turn, uint32_t seed) {
    float sn = sinf(turn), cs = cosf(turn), a = u * cs + v * sn, b = v * cs - u * sn;
    // Crests wander, run out, and start again.
    float t = a * k + land_fbm(a * 2.4f, b * 2.2f, 3, seed) * 1.5f, f = t - floorf(t), c = 0.72f, up;
    if (f < c) { float x = f / c; up = x * x * (3.f - 2.f * x) * 0.92f + 0.08f * x; } else { float x = (1.f - f) / (1.f - c); up = x * (0.86f + 0.14f * x); }
    return up * (0.35f + 0.65f * withinf(0.5f + land_fbm(a * 3.f + floorf(t) * 0.37f, b * 2.6f, 2, seed ^ 41), 0.f, 1.f));
}
#define U_OF(i) ((float)((i) % n) / (float)(n - 1))
#define V_OF(i) ((float)((i) / n) / (float)(n - 1))
static void dunes(void *of, size_t from, size_t to) {
    Each *q = of; size_t n = q->n; uint32_t s = q->seed;
    for (size_t i = from; i < to; i++) {
        float u = U_OF(i), v = V_OF(i), big = dune(u, v, 9.f, 0.25f, s), fine = dune(u, v, 9.f * 3.1f, 0.6f, s ^ 77), ground = 0.5f + 0.5f * land_fbm(u * 1.4f, v * 1.4f, 2, s ^ 5);
        AT(q->h, i) = (big * 0.62f + fine * 0.10f * (0.3f + big) + ground * 0.42f) * (float)q->l->high;
    }
}
static void base_job(void *of, size_t from, size_t to) { Each *q = of; size_t n = q->n; for (size_t i = from; i < to; i++) { V2 p = bent_at(q->bent, uv2((float)(i % n), (float)(i / n))); AT(q->h, i) = plan(q->l, q->is, p.c[0] / (float)(n - 1), p.c[1] / (float)(n - 1)); } }
static float rough(size_t i, size_t n, uint32_t seed) { return noise2((float)(i % n) * 0.43f, (float)(i / n) * 0.43f, 0.2f, seed); }
/// Ground is as uneven as it is steep.
static void uneven_job(void *of, size_t from, size_t to) {
    Each *q = of; size_t n = q->n;
    for (size_t i = from; i < to; i++) {
        size_t x = i % n, y = i / n; float s = hypotf(AT(q->a, y * n + lower_n(x + 1, n - 1)) - AT(q->a, y * n + (x ? x - 1 : 0)), AT(q->a, lower_n(y + 1, n - 1) * n + x) - AT(q->a, (y ? y - 1 : 0) * n + x)) * 0.5f;
        AT(q->h, i) += rough(i, n, q->seed ^ (uint32_t)n) * s * 0.30f;
    }
}
static void hold_job(void *of, size_t from, size_t to) { Each *q = of; size_t n = q->n; for (size_t i = from; i < to; i++) AT(q->h, i) = q->x * withinf(0.95f + 0.5f * land_fbm(U_OF(i) * 9.f, V_OF(i) * 9.f, 3, q->seed ^ 47), 0.6f, 1.5f); }
static void beds_job(void *of, size_t from, size_t to) { Each *q = of; size_t n = q->n; for (size_t i = from; i < to; i++) { float *z = &AT(q->h, i); *z = beds(*z, (float)(i % n) / (float)n, (float)(i / n) / (float)n, q->x, q->seed); } }
static void crater_job(void *of, size_t from, size_t to) {
    Each *q = of; size_t n = q->n; float ci = ((float)n - 1.f) / 2.f;
    for (size_t i = from; i < to; i++) {
        float u = ((float)(i % n) - ci) / (float)n, v = ((float)(i / n) - ci) / (float)n, a = atan2f(v, u), r = hypotf(u, v) / (0.085f * (1.f + 0.16f * land_fbm(cosf(a) * 1.5f, sinf(a) * 1.5f, 3, q->seed ^ 8)));
        float bowl = q->x * (0.60f + 0.30f * r * r + 0.05f * land_fbm(u * 60.f, v * 60.f, 3, q->seed ^ 4) + 0.04f * cosf(a - 1.f));
        if (r < 1.6f) AT(q->h, i) = leastf(AT(q->h, i), bowl);
    }
}
static void pad_job(void *of, size_t from, size_t to) {
    Each *q = of; size_t n = q->n;
    for (size_t i = from; i < to; i++) { float d = hypotf((float)(i % n) - q->x, (float)(i / n) - q->y), t = 1.f - grid_smoothstep(q->z, q->z + q->w, d), *z = &AT(q->h, i); *z += (AT(q->a, 0) - *z) * t; }
}
/// What is bare rock: `h` from the heights `a`.
static void bare_job(void *of, size_t from, size_t to) {
    Each *q = of; size_t n = q->n;
    for (size_t i = from; i < to; i++) {
        size_t x = i % n, y = i / n, a = lower_n(x + 1, n - 1), b = x ? x - 1 : 0, c = lower_n(y + 1, n - 1), d = y ? y - 1 : 0;
        float slope = hypotf((AT(q->a, y * n + a) - AT(q->a, y * n + b)) / ((float)(a - b) * q->x), (AT(q->a, c * n + x) - AT(q->a, d * n + x)) / ((float)(c - d) * q->x));
        AT(q->h, i) = grid_smoothstep(0.55f, 0.95f, slope + 0.12f * noise2((float)(i % n) * 0.11f, (float)(i / n) * 0.11f, 0.6f, q->seed ^ 61));
    }
}

/// Everything of the land while it is being raised.
typedef struct {
    Mem *m;
    const RLand *l;
    Way_ w;
    LandIs is;
    unsigned threads;
    size_t n;
    float step, high, k, lift;
    uint32_t seed;
    Floats h, up, laid;
    Flags out;
    Bent bent;
} Rising;
static void each(Rising *q, Job job, Each e) { e.l = q->l; e.is = q->is; e.n = q->n; e.seed = q->seed; e.bent = q->bent; share(q->n * q->n, 1024, q->threads, job, &e); }
static Floats base(Rising *q) { Floats o = {0}; SIZED(q->m, o, q->n * q->n); each(q, base_job, (Each){.h = o}); return o; }
/// Water leaves at the sides, but where they are high.
static Flags leaves(Rising *q) {
    size_t n = q->n; Floats rim = {0}; Flags o = {0}; Keyeds s = {0}, spare = {0};
    for (size_t i = 0; i < n; i++) { float t = (float)i / (float)(n - 1); PUSH(q->m, rim, plan(q->l, q->is, t, 0.f)); PUSH(q->m, rim, plan(q->l, q->is, t, 1.f)); PUSH(q->m, rim, plan(q->l, q->is, 0.f, t)); PUSH(q->m, rim, plan(q->l, q->is, 1.f, t)); }
    for (size_t i = 0; i < rim.n; i++) PUSH(q->m, s, (Keyed){(uint64_t)((int64_t)rank(rim.p[i]) + 2147483648), (uint32_t)i});
    sort_keyed(q->m, &s, &spare, 1);
    float part = q->is == VALLEY ? 0.10f : q->is == CANYON ? 0.05f : q->is == MOUNTAINS && IS(q->l->kind, "mountains") ? 0.55f : 1.f, cut = AT(rim, AT(s, place((double)((float)(s.n - 1) * part))).v);
    SIZED(q->m, o, n * n);
    for (size_t i = 0; i < n * n; i++) o.p[i] = on_rim(i, n) && plan(q->l, q->is, U_OF(i), V_OF(i)) <= cut;
    return o;
}
static void deepen(Rising *q, float lift, float keep) {
    Mem own;
    mem_open(&own);
    size_t n = q->n; Run r = runs(&own, q->h, n, q->step, q->out, true, q->threads); Floats a = drained(&own, &r, q->step); float *h = q->h.p, low = q->w.rising ? 0.f : -0.02f * q->high;
    for (size_t j = 0; j < r.order.n; j++) {
        size_t i = r.order.p[j], t = AT(r.to, i);
        if (t == i) { if (!q->w.rising) h[i] = leastf(h[i], h[i] * 0.94f + low * 0.06f); continue; }
        // A hollow fills with what is washed into it.
        float z = h[i] + (r.full.p[i] - h[i]) * 0.7f + lift * AT(q->up, i), hard = 1.f;
        AT(q->laid, i) += r.full.p[i] - h[i];
        size_t d = i > t ? i - t : t - i; float far = q->step * (d == 1 || d == n ? 1.f : 1.41421356237309504880f);
        // A canyon's hard beds hold water up.
        if (q->is == CANYON) hard = rest32(z / q->high * 7.f, 1.f) < 0.4f ? 0.45f : 1.5f;
        float f = q->k * hard * powf(a.p[i], 0.45f) / far * keep;
        h[i] = (z + f * leastf(h[t], z)) / (1.f + f);
    }
    mem_close(&own);
}
static float highest(Floats h) { float o = 0.f; for (size_t i = 0; i < h.n; i++) o = mostf(o, h.p[i]); return o; }

/// What comes down a mountain comes to rest at its foot: gravel fills what lies between the last spurs, and the floor runs up to the walls in even
/// fans. Water alone left a comb of thin ridges out over it from both sides. The ground at large, by twice the mean of what is `r` places round.
typedef struct { Floats h, wide, half; size_t n, r; float step; } Wash;
static void mean_row(const float *of, size_t by, float *to, size_t n, size_t r) {
    double sum = 0.;
    for (size_t i = 0; i < r && i < n; i++) sum += (double)of[i * by];
    for (size_t i = 0; i < n; i++) {
        if (i + r < n) sum += (double)of[(i + r) * by];
        if (i > r) sum -= (double)of[(i - r - 1) * by];
        const size_t a = i < r ? 0 : i - r, b = lower_n(i + r, n - 1);
        to[i] = (float)(sum / (double)(b - a + 1));
    }
}
/// Along each row, and turned over as it is written: twice is back again.
static void mean_job(void *of, size_t from, size_t to) {
    Wash *q = of; const size_t n = q->n; Mem own; Floats row = {0};
    mem_open(&own);
    SIZED(&own, row, n);
    for (size_t y = from; y < to; y++) { mean_row(&AT(q->wide, y * n), 1, row.p, n, q->r); for (size_t x = 0; x < n; x++) AT(q->half, x * n + y) = row.p[x]; }
    mem_close(&own);
}
static void wash_job(void *of, size_t from, size_t to) {
    Wash *q = of; const size_t n = q->n;
    for (size_t i = from; i < to; i++) {
        const size_t x = i % n, y = i / n, a = lower_n(x + 2, n - 1), b = x < 2 ? 0 : x - 2, c = lower_n(y + 2, n - 1), d = y < 2 ? 0 : y - 2;
        const float slope = hypotf((AT(q->wide, y * n + a) - AT(q->wide, y * n + b)) / ((float)(a - b) * q->step), (AT(q->wide, c * n + x) - AT(q->wide, d * n + x)) / ((float)(c - d) * q->step));
        // The top of a ridge and the bed of a ravine are level on the whole too, but far off it.
        const float off = AT(q->wide, i) - AT(q->h, i), far = fabsf(off) / ((float)q->r * q->step);
        AT(q->h, i) += off * 0.92f * (1.f - grid_smoothstep(0.14f, 0.46f, slope)) * (1.f - grid_smoothstep(0.08f, 0.24f, far));
    }
}
static void washed(Floats h, size_t n, float step, unsigned threads) {
    Mem own;
    mem_open(&own);
    Wash q = {.h = h, .n = n, .r = upper_n(n / 80, 1), .step = step};
    q.wide = floats_like(&own, h);
    SIZED(&own, q.half, h.n);
    for (int turn = 0; turn < 4; turn++) { share(n, 16, threads, mean_job, &q); const Floats t = q.wide; q.wide = q.half; q.half = t; }
    share(h.n, 1024, threads, wash_job, &q);
    mem_close(&own);
}

#define BENT 3.4f
static void carved(Rising *q, size_t full, float size) {
    Mem *m = q->m; const RLand *l = q->l; Way_ w = q->w; size_t n = q->n; float high = q->high, erode = (float)l->erode; unsigned threads = q->threads; uint32_t seed = q->seed;
    q->bent = (Bent){n, l->erode > 0. ? BENT : 0.f, seed ^ 0xBE17};
    q->up = base(q);
    q->out = leaves(q);
    // So that a stream from across the map cuts ten times what one at its head does.
    q->k = 0.16f * w.cut * mostf((float)within(l->erode, 0., 4.), 1e-3f);
    for (size_t i = 0; i < n * n; i++) PUSH(m, q->h, w.rising && l->erode > 0. ? 0.02f * size * 1e-3f * (1.f + rough(i, n, seed ^ 1)) : (q->up.p[i] + 0.012f * rough(i, n, seed ^ 1)) * high);
    q->lift = w.rising ? size / (float)n * 0.5f : 0.f;
    size_t rounds = l->erode > 0. ? w.rounds : 0;
    floats_to(m, &q->laid, n * n, 0.f);
    for (size_t i = 0; i < rounds; i++) {
        deepen(q, q->lift, 1.f);
        // What is raised is drawn up or down to its height below: so are its slopes.
        float k = w.rising ? highest(q->h) / high : 1.f;
        slide(&q->h, n, q->step, w.steep * mostf(k, 1e-4f), EVEN, w.creep, 1, q->laid, threads);
    }
    if (w.rising && rounds) {
        // As high as was asked; what raises it is as much more.
        float most_ = mostf(highest(q->h), 1e-6f);
        for (size_t i = 0; i < q->h.n; i++) q->h.p[i] *= high / most_;
        q->lift *= high / most_;
    }
    FILL(q->laid, 0.f);
    while (n < full) {
        size_t to = (n - 1) * 2 + 1;
        // The last one is plain: what cuts there cuts little, and nothing fine is lost by laying it straight.
        Bent is = {to, l->erode > 0. && to < full ? BENT : 0.f, q->bent.seed + 7};
        rebent(m, (Floats *[]){&q->h, &q->laid}, q->bent, is, threads);
        q->bent = is;
        q->n = n = to;
        q->step = size / (float)(n - 1);
        q->up = base(q);
        q->out = leaves(q);
        each(q, uneven_job, (Each){.h = q->h, .a = floats_like(m, q->h)});
        if (!(l->erode > 0.)) continue;
        // Some ground holds steeper than the rest.
        Floats hold = {0}; int cut, let;
        SIZED(m, hold, n * n);
        each(q, hold_job, (Each){.h = hold, .x = w.steep});
        Gullies g = {.h = q->h, .n = n, .step = q->step, .apart = 22.f, .by = on_slope, .deep = w.gully * leastf(erode, 2.f), .steep = w.steep, .seed = seed ^ 0x61};
        if (n == 257) gullies(g, threads);
        g.apart = 11.f;
        g.seed = seed ^ 0x62 ^ (uint32_t)n;
        gullies(g, threads);
        if (!w.rising && n > 257) { cut = 0; let = 3; } else { cut = n <= 257 ? 12 : n <= 513 ? 5 : n <= 1025 ? 2 : 1; let = n <= 1025 ? 2 : 3; }
        // Each round stands for as long as ground of that height takes to come and go.
        for (int i = 0; i < cut; i++) { deepen(q, q->lift * 0.5f, 0.5f); slide(&q->h, n, q->step, 0.f, hold, mostf(w.creep, 0.12f), 1, q->laid, threads); }
        slide(&q->h, n, q->step, 0.f, hold, mostf(w.creep, 0.25f), let, q->laid, threads);
    }
    if (q->bent.far > 0.f) { const Bent plain = {.n = n}; rebent(m, (Floats *[]){&q->h, &q->laid}, q->bent, plain, threads); q->bent = plain; }
    if (w.crag > 0.f && l->erode > 0.) washed(q->h, n, q->step, threads);
    if (w.crag > 0.f && l->erode > 0.) crags(&q->h, n, q->step, high, w.crag, seed, threads);
    if (q->is == CANYON) { each(q, beds_job, (Each){.h = q->h, .x = high}); slide(&q->h, n, q->step, 3.f, EVEN, 0.05f, 3, q->laid, threads); }
    // Its top fell in: a rim, broken lower at one side, and a floor.
    if (q->is == VOLCANO && !l->plan.is) { each(q, crater_job, (Each){.h = q->h, .x = highest(q->h)}); slide(&q->h, n, q->step, 1.2f, EVEN, 0.1f, 4, q->laid, threads); }
}

static Why raise_land(Mem *m, const RLand *l, unsigned threads, Ground *g) {
    size_t res = within_n(l->res, 33, 8193), full = 32, n;
    while (full < res - 1) full *= 2;
    full++;
    // Halves again and again down to a map water can be run over a hundred times.
    for (n = full; n > 129;) n = (n - 1) / 2 + 1;
    float size = (float)l->size, high = (float)l->high; LandIs is = land_is(l); Mem own; Why why = NULL;
    if (l->plan.is && (l->plan.v.a < 2 || l->plan.v.b.n != (size_t)l->plan.v.a * l->plan.v.a)) return "a plan of land that is not as many heights as it says";
    mem_open(&own);
    Rising q = {.m = &own, .l = l, .w = WAYS[is], .is = is, .threads = threads, .n = n, .step = size / (float)(n - 1), .high = high, .seed = folded(l->seed)};
    Floats soil = {0};
    if (is == DUNES && !l->plan.is) {
        q.n = full;
        q.step = size / (float)(full - 1);
        SIZED(&own, q.h, full * full);
        each(&q, dunes, (Each){.h = q.h});
        floats_to(&own, &q.laid, full * full, 0.f);
        slide(&q.h, full, q.step, 0.66f, EVEN, 0.f, 12, q.laid, threads);
        FILL(q.laid, 1.f);
    } else carved(&q, full, size);
    n = q.n;
    // Level places, with what they were run out into.
    for (size_t i = 0; i < l->pads.n; i++) {
        const double *p = l->pads.p[i].c; float cx = (float)(p[0] / l->size + 0.5) * (float)(n - 1), cy = (float)(p[1] / l->size + 0.5) * (float)(n - 1), to = cubic(q.h, n, cx, cy);
        each(&q, pad_job, (Each){.h = q.h, .a = {&to, 1, 0}, .x = cx, .y = cy, .z = (float)p[2] / q.step, .w = mostf((float)p[3] / q.step, 1.f)});
    }
    // From 0 at its lowest, as high as was asked.
    float lo = 3.40282347e38f, hi = -3.40282347e38f;
    for (size_t i = 0; i < q.h.n; i++) { lo = leastf(lo, q.h.p[i]); hi = mostf(hi, q.h.p[i]); }
    float k = hi > lo ? high / (hi - lo) : 1.f;
    for (size_t i = 0; i < q.h.n; i++) q.h.p[i] = (q.h.p[i] - lo) * k;
    soil = q.laid;
    if (n != res) { q.h = land_grown(&own, q.h, n, res, threads); soil = land_grown(&own, soil, n, res, threads); q.n = n = res; q.step = size / (float)(n - 1); }
    *g = (Ground){.n = n, .step = q.step, .h = floats_like(m, q.h)};
    if (!brook_none(&l->marks)) why = brook_lay(m, g, &l->marks, q.seed, threads);
    if (!why && l->marks.roads.n) why = road_lay(m, g, &l->marks.roads, q.seed ^ 0x40AD);
    if (!why) {
        // What water is there, on the ground as it now lies.
        Run r = runs(&own, g->h, n, g->step, rims(&own, n), false, threads); Floats a = drained(&own, &r, g->step);
        // Water still finds its way off every ledge: what would hold a puddle is full of what came down.
        if (q.w.crag > 0.f && l->erode > 0. && brook_none(&l->marks)) copy(g->h.p, r.full.p, r.full.n * sizeof(float));
        float all = logf(size * size * 0.25f), first = logf(g->step * g->step * 24.f), deep = mostf(high * 0.02f, 1e-6f);
        SIZED(m, g->flow, n * n); SIZED(m, g->rock, n * n); SIZED(m, g->soil, n * n);
        each(&q, bare_job, (Each){.h = g->rock, .a = g->h, .x = g->step});
        for (size_t i = 0; i < n * n; i++) { g->flow.p[i] = withinf((logf(a.p[i]) - first) / (all - first), 0.f, 1.f); g->soil.p[i] = withinf(soil.p[i] / deep, 0.f, 1.f) * (1.f - g->rock.p[i]); }
    }
    mem_close(&own);
    return why;
}

// ---- on the disk: each call is a process of its own, and a place asks for its land in every one
void terra_pack(Mem *m, Bytes *to, const Ground *g) {
    const uint32_t lake = g->lake;
    const uint64_t n = g->n, lines = g->lines.n, stills = g->stills.n;
    SHELF_ONE(m, to, n); SHELF_ONE(m, to, g->step); SHELF_ONE(m, to, lake); SHELF_ONE(m, to, g->level); SHELF_ONE(m, to, lines); SHELF_ONE(m, to, stills);
    const Floats all[] = {g->h, g->flow, g->soil, g->rock, g->wet, g->way};
    for (int i = 0; i < 6; i++) SHELF_LIST(m, to, all[i]);
    for (size_t i = 0; i < g->lines.n; i++) {
        const Course *c = &g->lines.p[i];
        SHELF_LIST(m, to, c->p); SHELF_LIST(m, to, c->z); SHELF_LIST(m, to, c->half); SHELF_LIST(m, to, c->leaps);
        SHELF_ONE(m, to, c->step); SHELF_ONE(m, to, c->ragged); SHELF_ONE(m, to, c->seed); SHELF_ONE(m, to, c->first); SHELF_ONE(m, to, c->gentle); SHELF_ONE(m, to, c->width);
    }
    for (size_t i = 0; i < g->stills.n; i++) { SHELF_ONE(m, to, g->stills.p[i].at); SHELF_LIST(m, to, g->stills.p[i].rim); }
    SHELF_LIST(m, to, g->feet);
    // By their parts: what lies between them in memory is nothing's.
    const uint64_t stones = g->stones.n;
    SHELF_ONE(m, to, stones);
    for (size_t i = 0; i < g->stones.n; i++) { const Boulder *b = &g->stones.p[i]; SHELF_ONE(m, to, b->at); SHELF_ONE(m, to, b->half); SHELF_ONE(m, to, b->yaw); SHELF_ONE(m, to, b->wet); SHELF_ONE(m, to, b->kind); }
    if (g->roads.ways.n || g->roads.knots.n) road_pack(m, to, &g->roads);
}
bool terra_unpack(Mem *m, ShelfRead *r, Ground *g) {
    uint32_t lake;
    uint64_t n, lines, stills, stones;
    *g = (Ground){0};
    if (!SHELF_THAT(r, n) || !SHELF_THAT(r, g->step) || !SHELF_THAT(r, lake) || !SHELF_THAT(r, g->level) || !SHELF_THAT(r, lines) || !SHELF_THAT(r, stills) || n < 2 || n > 8193) return false;
    g->n = n;
    g->lake = lake != 0;
    Floats *all[] = {&g->h, &g->flow, &g->soil, &g->rock, &g->wet, &g->way};
    for (int i = 0; i < 6; i++) if (!SHELF_NEXT(m, r, *all[i]) || !(all[i]->n == n * n || (i > 3 && !all[i]->n))) return false;
    // Land with water or a way on it says of each place how near it is to either (brook_lay); other land says neither.
    if (g->wet.n != g->way.n || ((lines || stills || lake) && !g->wet.n)) return false;
    for (uint64_t i = 0; i < lines; i++) {
        Course c = {0};
        if (!SHELF_NEXT(m, r, c.p) || !SHELF_NEXT(m, r, c.z) || !SHELF_NEXT(m, r, c.half) || !SHELF_NEXT(m, r, c.leaps) || c.p.n < 2 || c.z.n != c.p.n || c.half.n != c.p.n) return false;
        if (!SHELF_THAT(r, c.step) || !SHELF_THAT(r, c.ragged) || !SHELF_THAT(r, c.seed) || !SHELF_THAT(r, c.first) || !SHELF_THAT(r, c.gentle) || !SHELF_THAT(r, c.width)) return false;
        PUSH(m, g->lines, c);
    }
    for (uint64_t i = 0; i < stills; i++) { Still w = {0}; if (!SHELF_THAT(r, w.at) || !SHELF_NEXT(m, r, w.rim) || !w.rim.n) return false; PUSH(m, g->stills, w); }
    if (!SHELF_NEXT(m, r, g->feet) || !SHELF_THAT(r, stones)) return false;
    for (uint64_t i = 0; i < stones; i++) { Boulder b = {0}; if (!SHELF_THAT(r, b.at) || !SHELF_THAT(r, b.half) || !SHELF_THAT(r, b.yaw) || !SHELF_THAT(r, b.wet) || !SHELF_THAT(r, b.kind)) return false; PUSH(m, g->stones, b); }
    if (r->n && !road_unpack(m, r, &g->roads)) return false;
    return !r->n;
}
/// Raised, or as an earlier call left it.
static Why land_had(Mem *m, const RLand *l, Text name, Shelf *shelf, unsigned threads, Ground *g) {
    if (!shelf || !shelf->dir) return raise_land(m, l, threads, g);
    Mem own;
    Bytes b = {0};
    mem_open(&own);
    const ShelfKey key = shelf_key(name.p, name.n);
    const bool is = shelf_get(&own, shelf, "land", &key, &b) && terra_unpack(m, &(ShelfRead){b.p, b.n}, g);
    Why why = NULL;
    if (!is) {
        struct timespec a, z;
        clock_gettime(CLOCK_MONOTONIC, &a);
        why = raise_land(m, l, threads, g);
        clock_gettime(CLOCK_MONOTONIC, &z);
        if (!why && (double)(z.tv_sec - a.tv_sec) * 1e3 + (double)(z.tv_nsec - a.tv_nsec) * 1e-6 >= shelf->worth / 5. && g->n * g->n * 6 * sizeof(float) < SHELF_MOST) {
            b = (Bytes){0};
            terra_pack(&own, &b, g);
            shelf_put(shelf, "land", &key, &b);
        }
    }
    mem_close(&own);
    return why;
}

// ---- the last ones, kept: a thing's parts are asked for one by one
Why terra_of(Mem *m, const RLand *l, const WorldNeeds *needs, const Ground **out, int *held) {
    WorldKept *k = needs->kept; Ground *g = NULL; size_t cap = 0; RLand key = *l; int at = -1; Why why;
    *held = -1;
    key.tris = 0;
    if (!k) { *out = g = mem_grow(m, NULL, &cap, 1, sizeof *g); return raise_land(m, l, needs->threads, g); }
    Text name = recipe_debug(m, recipe_way_RLand(), &key);
    pthread_mutex_lock(&k->lock);
    for (int i = 0; i < 2; i++) if (k->had[i].land && recipe_alike(k->had[i].name, name)) at = i;
    if (at < 0) {
        // The one asked for longest ago goes first, and none that is being looked at.
        for (int i = 0; i < 2; i++) if (!k->had[i].held && (at < 0 || k->had[i].when < k->had[at].when)) at = i;
        if (at < 0) { pthread_mutex_unlock(&k->lock); *out = g = mem_grow(m, NULL, &cap, 1, sizeof *g); return raise_land(m, l, needs->threads, g); }
        if (k->had[at].open) mem_close(&k->had[at].mem);
        mem_open(&k->had[at].mem);
        k->had[at].open = true;
        k->had[at].land = NULL;
        g = mem_grow(&k->had[at].mem, NULL, &cap, 1, sizeof *g);
        if ((why = land_had(&k->had[at].mem, l, name, k->shelf, needs->threads, g))) { why = wild_why(m, "%s", why); pthread_mutex_unlock(&k->lock); return why; }
        cap = 0;
        char *text = mem_grow(&k->had[at].mem, NULL, &cap, name.n + 1, 1);
        copy(text, name.p, name.n);
        k->had[at].name = (Text){text, name.n};
        k->had[at].land = g;
    }
    k->had[at].held++;
    k->had[at].when = ++k->asked;
    *out = k->had[at].land;
    *held = at;
    pthread_mutex_unlock(&k->lock);
    return NULL;
}
void terra_done(const WorldNeeds *needs, int held) {
    if (held < 0) return;
    pthread_mutex_lock(&needs->kept->lock);
    needs->kept->had[held].held--;
    pthread_mutex_unlock(&needs->kept->lock);
}
