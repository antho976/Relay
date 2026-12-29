// The ground itself: how it lies before anything goes over it, what goes over it in turn, the water in what is low, and all that as a model.
#include "trod/in.h"
#include "world/built.h"
#include "world/course.h"

const char *const trod_kinds[TROD_KINDS] = {"mud", "sand", "snow", "earth"};
enum { MUD, SAND, SNOW, EARTH };
static const Soft SOFT[TROD_KINDS] = {
    {{0.45f, 0.62f}, {2.0f, 0.95f}, {1.9f, 3.0f}, {0.012f, 0.043f}, {0.0006f, 0.0026f}, {0.60f, 0.20f}, {0.15f, 0.55f}, {0.f, 0.011f}, {0.0002f, 0.0030f}},
    {{0.65f, 0.50f}, {0.62f, 1.7f}, {2.4f, 2.0f}, {0.034f, 0.026f}, {0.0060f, 0.0018f}, {0.12f, 0.35f}, {0.28f, 0.18f}, {0.004f, 0.f}, {0.f, 0.0006f}},
    {{0.10f, 0.16f}, {1.9f, 1.7f}, {1.5f, 1.7f}, {0.062f, 0.050f}, {0.0040f, 0.0024f}, {0.22f, 0.12f}, {0.40f, 0.25f}, {0.f, 0.f}, {0.0010f, 0.0016f}},
    {{0.35f, 0.55f}, {1.3f, 1.8f}, {2.2f, 2.4f}, {0.010f, 0.030f}, {0.0028f, 0.0026f}, {0.85f, 0.65f}, {0.20f, 0.35f}, {0.f, 0.f}, {0.0010f, 0.0030f}}};
static int kind_of(const RGround *g) { for (int i = 0; i < TROD_KINDS; i++) if (IS(g->kind, trod_kinds[i])) return i; return -1; }

RRealOpt trod_level(const RGround *g) {
    if (g->water.is) return g->water;
    const int k = kind_of(g);
    if (k < 0 || k == SNOW || g->wet < 0.6) return (RRealOpt){0};
    // Some of its prints hold water and some do not, till it is wet through.
    const float deep = SOFT[k].deep[0] + (SOFT[k].deep[1] - SOFT[k].deep[0]) * (float)g->wet;
    return (RRealOpt){true, -(double)deep * (1.12 - 0.85 * (g->wet - 0.6) / 0.4)};
}
enum { BLOCK = 128, MOST_SIDE = 2048 };
double trod_cell(const RGround *g) { const double a = most(g->size.c[0], g->size.c[1]); return within(a / 1024., 0.0025, a > 4. ? most(a / 2048., 0.0035) : 0.0035); }

// ---- as it lies before
typedef struct { Bed *b; const RGround *g; bool land; } Lie;
static float edge_of(const Bed *b, size_t x, size_t y) { return leastf((float)lower_n(x, b->nx - 1 - x) * b->dx, (float)lower_n(y, b->ny - 1 - y) * b->dy); }
static void lie_job(void *of, size_t from, size_t to) {
    const Lie *q = of; Bed *b = q->b;
    for (size_t i = from; i < to; i++) {
        const float x = trod_bed_x(b, i % b->nx), y = trod_bed_y(b, i / b->nx), w = fbm(v3(x * 0.9f, y * 0.9f, 0.2f), b->seed + 1, 3); float h = 0.f;
#define N(each, k) noise_smooth(v3(x / (each), y / (each), 0.37f), b->seed + (k), (Wrap){0})
        switch (b->kind) {
            case MUD: h = 0.036f * w + 0.0110f * N(0.17f, 2) + (0.0040f * N(0.045f, 3) + 0.0014f * N(0.015f, 4)) * (1.f - 0.5f * b->wet); break;
            case SAND: h = 0.014f * w + 0.0035f * N(0.16f, 2) + 0.0010f * N(0.045f, 3) + 0.0005f * N(0.011f, 4); break;
            case SNOW: h = 0.022f * w + 0.0040f * N(0.30f, 2) + 0.0006f * N(0.012f, 3); break;
            default: h = 0.014f * w + 0.0060f * N(0.09f, 2) + 0.0032f * N(0.028f, 3) + 0.0016f * N(0.012f, 4); break;
        }
#undef N
        AT(b->base, i) += h * ramp(0.f, 0.30f, edge_of(b, i % b->nx, i / b->nx));
    }
}

// ---- the water in it
typedef struct { size_t nx, ny, by; Ids pool; Floats level; Floats ref; bool any; } Pools;      // quads `by` places wide; the pool of each, or none
#define NO_POOL UINT32_MAX
static uint32_t root(uint32_t *up, uint32_t a) { while (up[a] != a) { up[a] = up[up[a]]; a = up[a]; } return a; }
/// Quads with a place under the level, those that touch being one pool; each pool as low as the lowest of the level over it.
static Pools pools_of(Mem *m, const Bed *b, Floats ref, float level, size_t by) {
    Pools o = {.by = by, .ref = ref}; Floats low = {0}, over = {0}; Ids up = {0};
    o.nx = (b->nx - 1) / by; o.ny = (b->ny - 1) / by;
    SIZED(m, o.pool, o.nx * o.ny); SIZED(m, low, o.pool.n); SIZED(m, over, o.pool.n); SIZED(m, up, o.pool.n);
    for (size_t i = 0; i < o.pool.n; i++) {
        float deep = BIG, least_ = BIG, h = BIG;
        for (size_t y = i / o.nx * by; y <= (i / o.nx + 1) * by; y++) for (size_t x = i % o.nx * by; x <= (i % o.nx + 1) * by; x++) { const size_t at = y * b->nx + x; const float r = AT(ref, at) + level; deep = leastf(deep, AT(b->h, at) - r); least_ = leastf(least_, r); h = leastf(h, b->h.p[at]); }
        up.p[i] = deep < 0.f ? (uint32_t)i : NO_POOL; low.p[i] = least_; over.p[i] = h;
    }
    for (size_t i = 0; i < o.pool.n; i++) {
        if (up.p[i] == NO_POOL) continue;
        const size_t x = i % o.nx, y = i / o.nx; const size_t near[4] = {i - 1, i - o.nx, i - o.nx - 1, i - o.nx + 1}; const bool is[4] = {x > 0, y > 0, x > 0 && y > 0, y > 0 && x + 1 < o.nx};
        for (int k = 0; k < 4; k++) if (is[k] && AT(up, near[k]) != NO_POOL) { const uint32_t c = root(up.p, (uint32_t)i), d = root(up.p, (uint32_t)near[k]); if (c < d) up.p[d] = c; else up.p[c] = d; }
    }
    SIZED(m, o.level, o.pool.n); FILL(o.level, BIG);
    Ids many = {0};
    SIZED(m, many, o.pool.n); FILL(many, 0);
    for (size_t i = 0; i < o.pool.n; i++) { o.pool.p[i] = up.p[i] == NO_POOL ? NO_POOL : root(up.p, (uint32_t)i); if (o.pool.p[i] != NO_POOL) { float *l = &AT(o.level, o.pool.p[i]); *l = leastf(*l, low.p[i]); } }
    for (size_t i = 0; i < o.pool.n; i++) { const uint32_t p = o.pool.p[i]; if (p == NO_POOL) continue; if (!(over.p[i] < o.level.p[p])) o.pool.p[i] = NO_POOL; else many.p[p]++; }
    // A drop is no puddle.
    const size_t least_n = place((double)(0.0016f / (b->dx * b->dy * (float)(by * by)))) + 1;
    for (size_t i = 0; i < o.pool.n; i++) { uint32_t *p = &o.pool.p[i]; if (*p != NO_POOL && AT(many, *p) < least_n) *p = NO_POOL; o.any |= *p != NO_POOL; }
    return o;
}
static float shore_off(const void *of, size_t a, size_t b, size_t mid) {
    const Pools *o = of; const size_t nx = o->nx + 1, x = mid % nx, y = mid / nx; uint32_t first = 0; bool any_ = false;
    (void)a; (void)b;
    for (int k = 0; k < 4; k++) {
        const bool l = k & 1, d = k & 2; uint32_t p = NO_POOL;
        if (!((l && !x) || (d && !y) || (!l && x >= o->nx) || (!d && y >= o->ny))) p = AT(o->pool, (d ? y - 1 : y) * o->nx + (l ? x - 1 : x));
        if (any_ && p != first) return 1.f;
        first = p; any_ = true;
    }
    return 0.f;
}
static void bare_layers(Mem *m, Mesh *o, const V3s *at, const Tris *tris, V3s ways) {
    V2s uv = {0}; Floats wear = {0}, soft = {0};
    for (size_t i = 0; i < tris->n; i++) for (int k = 0; k < 3; k++) { const V3 p = AT(*at, tris->p[i].v[k]); PUSH(m, uv, uv2(p.c[0], -p.c[1])); }
    floats_to(m, &wear, tris->n, 0.f); floats_to(m, &soft, tris->n, 1.f);
    set_v2(m, o, "uv", BY_CORNER, uv); set_f32(m, o, "wear", BY_FACE, wear); set_f32(m, o, "soft", BY_FACE, soft); set_v3(m, o, "normal", BY_POINT, ways);
}
static Mesh water_of(Mem *m, const Bed *b, const Pools *o) {
    V3s at = {0}, ways = {0}; Ids own = {0}; Tris some = {0};
    if (o->any) {
        const Halves h = half_of(m, o->nx + 1, o->ny + 1, BLOCK / o->by, shore_off, o, b->threads); const Tris all = half_within(m, &h, 0.5f); const size_t nx = o->nx + 1;
        SIZED(m, own, nx * (o->ny + 1)); FILL(own, NO_POOL);
        for (size_t i = 0; i < all.n; i++) {
            size_t cx = 0, cy = 0; Tri t;
            for (int k = 0; k < 3; k++) { cx += all.p[i].v[k] % nx; cy += all.p[i].v[k] / nx; }
            const uint32_t p = AT(o->pool, lower_n(cy / 3, o->ny - 1) * o->nx + lower_n(cx / 3, o->nx - 1));
            if (p == NO_POOL) continue;
            for (int k = 0; k < 3; k++) {
                uint32_t *v = &AT(own, all.p[i].v[k]);
                if (*v == NO_POOL) { *v = (uint32_t)at.n; PUSH(m, at, v3(trod_bed_x(b, all.p[i].v[k] % nx * o->by), trod_bed_y(b, all.p[i].v[k] / nx * o->by), AT(o->level, p))); PUSH(m, ways, v3(0.f, 0.f, 1.f)); }
                t.v[k] = *v;
            }
            PUSH(m, some, t);
        }
    }
    Mesh out = mesh_of_tris(m, at, some); Floats none = {0};
    bare_layers(m, &out, &at, &some, ways);
    floats_to(m, &none, at.n, 0.f);
    set_f32(m, &out, "mark:own_r", BY_POINT, none); set_f32(m, &out, "mark:own_g", BY_POINT, none); set_f32(m, &out, "mark:own_b", BY_POINT, none);
    return out;
}

// ---- the whole of it
static float ground_off(const void *of, size_t a, size_t b, size_t mid) {
    const Bed *q = of;
    return fabsf(AT(q->h, mid) - 0.5f * (AT(q->h, a) + AT(q->h, b))) + 0.004f * fabsf(AT(q->pack, mid) - 0.5f * (AT(q->pack, a) + AT(q->pack, b)));
}
static V3 way_of_it(const Bed *b, size_t i) {
    const size_t x = i % b->nx, y = i / b->nx, l = x ? x - 1 : x, r = lower_n(x + 1, b->nx - 1), d = y ? y - 1 : y, u = lower_n(y + 1, b->ny - 1);
    return unit(v3(-(AT(b->h, y * b->nx + r) - AT(b->h, y * b->nx + l)) / ((float)(r - l) * b->dx), -(AT(b->h, u * b->nx + x) - AT(b->h, d * b->nx + x)) / ((float)(u - d) * b->dy), 1.f));
}
/// Its places, with how it lies: on what, and what lies in it (kept for its dirt).
static Why bed_of(Mem *m, const RGround *g, const WorldNeeds *needs, Bed *b, Meshes *lie, Floats *ref) {
    *b = (Bed){.m = m, .threads = needs->threads, .seed = folded(g->seed), .kind = kind_of(g), .wet = withinf((float)g->wet, 0.f, 1.f)};
    if (b->kind < 0) return "there is no soft ground of that kind";
    if (!(g->size.c[0] >= 0.3 && g->size.c[1] >= 0.3 && g->size.c[0] <= 60. && g->size.c[1] <= 60.)) return "soft ground is 0.3 to 60 m a side";
    if (!in_range(g->wet, 0., 1.) || (g->water.is && !in_range(g->water.v, -2., 0.))) return "soft ground is wet 0 to 1, and its water stands -2 to 0 m from its top";
    for (size_t k = 0; k < sizeof(Soft) / sizeof(float[2]); k++) { const float *a = (const float *)&SOFT[b->kind] + 2 * k; ((float *)&b->s)[2 * k] = a[0] + (a[1] - a[0]) * b->wet; }
    // Nothing runs together that is not wet nearly all through.
    b->s.flow[0] = SOFT[b->kind].flow[0] + (SOFT[b->kind].flow[1] - SOFT[b->kind].flow[0]) * (b->kind == SAND ? b->wet : ramp(0.55f, 1.f, b->wet));
    const double cell = trod_cell(g); size_t n[2];
    for (int k = 0; k < 2; k++) { n[k] = within_n(place(g->size.c[k] / cell / (double)BLOCK + 0.5), 1, MOST_SIDE / BLOCK) * BLOCK; b->lo[k] = -(float)g->size.c[k] * 0.5f; }
    b->nx = n[0] + 1; b->ny = n[1] + 1; b->dx = (float)g->size.c[0] / (float)n[0]; b->dy = (float)g->size.c[1] / (float)n[1];
    const size_t all = b->nx * b->ny;
    SIZED(m, b->base, all); FILL(b->base, 0.f);
    SIZED(m, *ref, all); FILL(*ref, 0.f);
    if (g->on) {
        Mem own; Mesh land; const RLand *l = g->on;
        if (fabs(g->at.c[0]) + g->size.c[0] / 2. > l->size / 2. || fabs(g->at.c[1]) + g->size.c[1] / 2. > l->size / 2.) return "it lies over the edge of its land";
        mem_open(&own);
        Why why = land_mesh(&own, l, 0, needs, &land);
        if (why) { why = wild_why(m, "%s", why); mem_close(&own); return why; }
        for (size_t i = 0; i < land.at.n; i++) { land.at.p[i].c[0] -= (float)g->at.c[0]; land.at.p[i].c[1] -= (float)g->at.c[1]; }
        const Floats top = lies_under(&own, b, (Zone){0, 0, b->nx, b->ny}, &land, true);
        for (size_t i = 0; i < all; i++) b->base.p[i] = top.p[i] > -BIG ? top.p[i] : 0.f;
        mem_close(&own);
        // The land goes on under it: it swells over that by as much as anything goes down, from its edge in.
        float deep = 0.f; const float band = withinf(leastf((float)g->size.c[0], (float)g->size.c[1]) * 0.3f, 0.1f, 1.2f);
        for (size_t i = 0; i < g->pressed.n; i++) {
            const RTread *t = &g->pressed.p[i]; float load = 0.f;
            for (int k = 0; k < TROD_FEET; k++) if (IS(t->kind, trod_feet[k])) load = trod_beasts[k].load * (float)t->size * 1.7f;
            for (int k = 0; k < TROD_WHEELS; k++) if (IS(t->kind, trod_wheels[k])) load = trod_rollers[k].load * sqrtf((float)t->size) * 1.45f;
            deep = mostf(deep, load * (float)t->deep * b->s.deep[0]);
        }
        for (size_t i = 0; i < all; i++) b->base.p[i] += (deep + 0.012f) * ramp(0.f, band, edge_of(b, i % b->nx, i / b->nx));
    }
    copy(ref->p, b->base.p, all * sizeof(float));
    Lie lies = {.b = b, .g = g};
    share(all, 4096, b->threads, lie_job, &lies);
    SIZED(m, b->h, all); copy(b->h.p, b->base.p, all * sizeof(float));
    SIZED(m, b->before, all); copy(b->before.p, b->base.p, all * sizeof(float));
    SIZED(m, b->pack, all); FILL(b->pack, 0.f);
    SIZED(m, b->held, all); FILL(b->held, 0);
    for (size_t i = 0; i < g->pressed.n; i++) {
        const RTread *t = &g->pressed.p[i]; Why why = NULL;
        for (size_t k = 0; !why && k < t->of.n; k++) {
            Mesh one;
            why = needs->thinned ? needs->thinned(needs->of, m, &t->of.p[k], 120000, &one) : "nothing that lies in the ground can be made here";
            if (why) break;
            lies_in(b, &one);
            PUSH(m, *lie, one);
        }
        if (!why && !IS(t->kind, "solid")) why = trod_gait_over(b, t, noise_mix(b->seed + 101 * (uint32_t)i + 7));
        if (why) return why;
    }
    for (size_t i = 0; i < all; i++) b->sum.change += (double)(b->h.p[i] - b->before.p[i]) * (double)(b->dx * b->dy);
    // At its edge it is as the land beside it, whatever went over that.
    for (size_t i = 0; i < all; i++) { const float e = edge_of(b, i % b->nx, i / b->nx); if (e < 0.10f) b->h.p[i] = b->base.p[i] + (b->h.p[i] - b->base.p[i]) * ramp(0.f, 0.10f, e); }
    return NULL;
}
static Why whole_ground(Mem *m, const void *of, uint8_t level, const WorldNeeds *needs, Meshes *out) {
    const RGround *g = of; Mem own; Bed b; Meshes lie = {0}; Floats ref = {0};
    mem_open(&own);
    Why why = bed_of(&own, g, needs, &b, &lie, &ref);
    if (why) { why = wild_why(m, "%s", why); mem_close(&own); return why; }
    const RRealOpt stands = trod_level(g); const float at_level = stands.is ? (float)stands.v : -b.s.deep[0] * 1.3f; Pools pools = {0};
    if (stands.is) {
        pools = pools_of(&own, &b, ref, at_level, 4);
        if (!pools.any && g->water.is) {
            float least_ = BIG;
            for (size_t i = 0; i < b.h.n; i++) least_ = leastf(least_, b.h.p[i] - ref.p[i]);
            why = wild_why(m, "water=%g is under all of this ground, whose lowest place is at %.3f", g->water.v, (double)least_);
            mem_close(&own);
            return why;
        }
    }
    const size_t tris = upper_n(g->fine ? 700000 : level > 12 ? 0 : (size_t)g->tris >> (2 * level), 200); Dirt dirt = {0};
    if (level < 2) for (size_t i = 0; i < lie.n; i++) lies_dirt(&own, &b, &lie.p[i], b.kind == SNOW ? 0.012f : 0.012f + 0.045f * b.wet, level ? 0.03f : 0.013f, &dirt);
    const Halves h = half_of(&own, b.nx, b.ny, BLOCK, ground_off, &b, b.threads); Tris all = half_tris(&own, &h, tris > dirt.tris.n * 2 ? tris - dirt.tris.n : tris / 2);
    V3s at = {0}, ways = {0}; Floats wet = {0}, way = {0}, worn = {0}; Ids to = {0};
    if (g->on) { SIZED(&own, worn, b.pack.n); copy(worn.p, b.pack.p, b.pack.n * sizeof(float)); trod_bed_smeared(&own, &worn, b.nx, b.ny, place((double)(0.16f / b.dx)) + 1, place((double)(0.16f / b.dy)) + 1, b.threads); }
    SIZED(&own, to, b.h.n); FILL(to, UINT32_MAX);
    for (size_t i = 0; i < all.n; i++) for (int k = 0; k < 3; k++) {
        uint32_t *v = &all.p[i].v[k], *t = &AT(to, *v);
        if (*t == UINT32_MAX) {
            const size_t p = *v; const float x = trod_bed_x(&b, p % b.nx), y = trod_bed_y(&b, p / b.nx), up = AT(b.h, p) - AT(ref, p) - at_level, n = fbm(v3(x * 5.f, y * 5.f, 0.8f), b.seed + 71, 3);
            *t = (uint32_t)at.n;
            PUSH(m, at, v3(x, y, b.h.p[p]));
            PUSH(m, ways, way_of_it(&b, p));
            // Wet where the water stands, less and less above it, and a little wherever it is trodden or wet all through.
            const float by_it = b.kind == SNOW && !stands.is ? 0.f : 1.f - ramp(0.002f, 0.012f + 0.045f * b.wet + 0.012f * n, up), whole = (0.80f + 0.35f * n + 0.16f * AT(b.pack, p)) * b.wet;
            PUSH(m, wet, withinf(mostf(by_it * (stands.is ? 1.f : 0.75f * b.wet), whole), 0.f, 1.f));
            // Of a land's own turf only what is trodden shines.
            // On a land it is of its stuff: bare where it is trodden, with an edge that runs in and out.
            const float e = edge_of(&b, p % b.nx, p / b.nx), u = 2.f * x / (float)g->size.c[0], v = 2.f * y / (float)g->size.c[1];
            PUSH(m, way, 0.5f * (g->on ? ramp(0.20f, 0.55f, 2.4f * AT(worn, p) + 0.55f * (1.f - u * u - v * v) + 0.55f * n) * ramp(0.02f, 0.25f, e + 0.2f * n * e) : b.pack.p[p]));
            if (g->on) LAST(wet) *= ramp(0.f, 0.35f, LAST(way));
        }
        *v = *t;
    }
    for (size_t i = 0; i < dirt.p.n; i++) { PUSH(m, at, dirt.p.p[i]); PUSH(m, ways, dirt.way.p[i]); PUSH(m, wet, 0.35f + 0.4f * b.wet); PUSH(m, way, 0.25f); }
    const uint32_t more = (uint32_t)(at.n - dirt.p.n);
    for (size_t i = 0; i < dirt.tris.n; i++) { Tri t = dirt.tris.p[i]; for (int k = 0; k < 3; k++) t.v[k] += more; PUSH(&own, all, t); }
    Mesh o = mesh_of_tris(m, at, all);
    bare_layers(m, &o, &at, &all, ways);
    set_f32(m, &o, "mark:own_b", BY_POINT, wet);
    set_f32(m, &o, WIND_LAYER, BY_POINT, way);
    PUSH(m, *out, o);
    Mesh water = water_of(&own, &b, &pools);
    PUSH(m, *out, mesh_copy(m, &water));
    mem_close(&own);
    return NULL;
}
Why trod_grow(Mem *m, const RGrown *g, const WorldNeeds *needs, Mesh *out) {
    const RGround *o = g->what.ground; Text said = {0};
    if (g->part > 1) return "it has not so many parts";
    if (needs->kept) { said = recipe_debug(m, recipe_way_RGround(), o); const char *name = wild_why(m, "%d %.*s", g->level, WHY_TEXT(said)); said = (Text){name, strlen(name)}; }
    return last_part(m, needs, said, g->part, g->level, whole_ground, o, out);
}
Why trod_weigh(Mem *m, const RGround *g, const WorldNeeds *needs, TrodSum *out) {
    Bed b; Meshes lie = {0}; Floats ref = {0}; Why why = bed_of(m, g, needs, &b, &lie, &ref);
    if (!why) *out = b.sum;
    return why;
}
