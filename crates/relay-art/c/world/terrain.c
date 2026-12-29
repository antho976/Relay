// A land's model: many triangles where it is broken and few where it is even, and the pictures an engine's own terrain takes. The second
// half of src/world/land.rs.
#include "base/sort.h"
#include "file/png.h"
#include "world/raise.h"

/// Fewer places a side of the same land: what its model is made of.
static Ground thinner(Mem *m, const Ground *g, size_t n, unsigned threads) {
#define G(v) (g->v.n ? land_grown(m, g->v, g->n, n, threads) : (Floats){0})
    return (Ground){.n = n, .step = g->step * (float)(g->n - 1) / (float)(n - 1), .h = G(h), .flow = G(flow), .soil = G(soil), .rock = G(rock), .wet = G(wet), .way = G(way), .roads = g->roads};
#undef G
}

/// Right triangles halved wherever the ground is farther from them than `most` (the map of errors from the smallest up, so that no two that
/// touch disagree): each three places of the map.
typedef struct { size_t n; Floats off; } Halved;
typedef struct { size_t x, y; } Place;
typedef struct { Place a, b, c; } Corner3;
static Place middle(Place a, Place b) { return (Place){(a.x + b.x) >> 1, (a.y + b.y) >> 1}; }
/// A height is off by as far as the ground is aside, less the steeper it is; and where water runs or people go it is held closer, or the
/// ground between two far places would stand over the stream in it. So are the banks, where an eye stands: with a corner every seven metres
/// they were flat boards laid to the water.
static float held_at(const Ground *g, Floats bank, Floats road, size_t c) {
    size_t n = g->n, x = c % n, y = c / n;
    // A road and what lies along it must meet: its slopes and ditches are as sharp as the map has them.
    if (road.n && AT(road, c) < 4.f) return 9.f;
    if (g->wet.n && AT(g->wet, c) + AT(g->way, c) > 0.01f) return 5.f;
    if (bank.n && AT(bank, c) < 16.f) return 4.f;
    float s = (squaref(AT(g->h, y * n + lower_n(x + 1, n - 1)) - AT(g->h, y * n + (x ? x - 1 : 0))) + squaref(AT(g->h, lower_n(y + 1, n - 1) * n + x) - AT(g->h, (y ? y - 1 : 0) * n + x))) / (4.f * g->step * g->step);
    return 1.f / sqrtf(1.f + s);
}
static float gap_at(Floats v, size_t a, size_t b, size_t c) { return fabsf((AT(v, a) + AT(v, b)) / 2.f - AT(v, c)); }
static Halved halved(Mem *m, const Ground *g) {
    size_t n = g->n, side = n - 1, all = side * side * 2 - 2, parents = all - side * side; Halved o = {.n = n}; Floats bank = {0}, road = {0};
    floats_to(m, &o.off, n * n, 0.f);
    if (g->wet.n) bank = brook_off(m, g->wet, n, g->step);
    if (g->roads.ways.n) road = brook_off(m, g->way, n, g->step);
    for (size_t i = all; i-- > 0;) {
        // Where the triangle of this number lies, from the whole square down.
        size_t id = i + 2; Place a = {0, 0}, b = {side, side}, c = {side, 0};
        if (!(id & 1)) { a = (Place){side, side}; b = (Place){0, 0}; c = (Place){0, side}; }
        for (id >>= 1; id > 1; id >>= 1) { Place mid = middle(a, b); if (id & 1) { b = a; a = c; } else { a = b; b = c; } c = mid; }
#define K(p) ((p).y * n + (p).x)
        Place mid = middle(a, b); size_t ka = K(a), kb = K(b), k = K(mid);
        // As far off in what is painted by as in height, each in its own measure.
        float e = mostf(AT(o.off, k), gap_at(g->h, ka, kb, k) * held_at(g, bank, road, k) + (gap_at(g->flow, ka, kb, k) * 0.5f + gap_at(g->rock, ka, kb, k) * 0.35f + (g->wet.n ? gap_at(g->wet, ka, kb, k) + gap_at(g->way, ka, kb, k) : 0.f)) * g->step * 0.5f);
        if (i < parents) { Place p = middle(a, c), q = middle(b, c); e = mostf(mostf(e, AT(o.off, K(p))), AT(o.off, K(q))); }
        o.off.p[k] = e;
    }
    return o;
}
/// Those that are left at so much off: how many; `out`, where there is one, gets them.
static size_t cut_at(Mem *m, const Halved *h, float most_, Tris *out) {
    size_t n = h->n, s = n - 1, left = 2, count = 0; Corner3 todo[96] = {{{0, 0}, {s, s}, {s, 0}}, {{s, s}, {0, 0}, {0, s}}};
    while (left) {
        Corner3 t = SPOT(todo, --left); Place mid = middle(t.a, t.b);
        size_t far = (t.a.x > t.c.x ? t.a.x - t.c.x : t.c.x - t.a.x) + (t.a.y > t.c.y ? t.a.y - t.c.y : t.c.y - t.a.y);
        if (far > 1 && AT(h->off, K(mid)) > most_) { SPOT(todo, left++) = (Corner3){t.c, t.a, mid}; SPOT(todo, left++) = (Corner3){t.b, t.c, mid}; continue; }
        count++;
        if (!out) continue;
        uint32_t a = (uint32_t)K(t.a), b = (uint32_t)K(t.b), c = (uint32_t)K(t.c); int64_t up = ((int64_t)t.b.x - (int64_t)t.a.x) * ((int64_t)t.c.y - (int64_t)t.a.y) - ((int64_t)t.b.y - (int64_t)t.a.y) * ((int64_t)t.c.x - (int64_t)t.a.x);
        PUSH(m, *out, up > 0 ? (Tri){{a, b, c}} : (Tri){{a, c, b}});
    }
    return count;
}
#undef K
/// About so many triangles, no more.
static Tris so_many(Mem *m, const Halved *h, size_t count) {
    float lo = 0.f, hi = 0.f; Tris out = {0};
    if (!h->off.p) return out;
    for (size_t i = 0; i < h->off.n; i++) hi = mostf(hi, h->off.p[i]);
    if (cut_at(m, h, 0.f, NULL) > count) for (int i = 0; i < 18; i++) { float e = (lo + hi) / 2.f; if (cut_at(m, h, e, NULL) > count) lo = e; else hi = e; }
    else hi = 0.f;
    cut_at(m, h, hi, &out);
    return out;
}

/// How far out of its even face steep rock stands at a place, in metres: blocks, each its own way out and a little askew, down to `least_`
/// metres wide, on beds that lie nearly level. By where it is in all three ways, so that a wall too steep for a map of heights to say
/// anything about is broken as rock is and does not hang in folds like cloth.
static float bits_of(uint32_t h, int b) { return (float)(h >> b & 1023) / 1023.f - 0.5f; }
static float stands_out(V3 p, float wide_, float least_, const float tilt[2], uint32_t seed) {
    float sum = 0.f, l = wide_; const float *a = p.c;
    for (uint32_t o = 0; l > least_; o++, l *= 0.42f) {
        uint32_t s = seed ^ 0xB10C ^ (o * 7919); float z = a[2] + a[0] * tilt[0] + a[1] * tilt[1], near = 3.40282347e38f, next = near, out = 0.f;
#define W(k) (0.22f * noise2(a[0] / l * 1.3f, a[1] / l * 1.3f, z / l * 1.3f + (k), s))
        // Taller than wide in one place, slabs in the next.
        float tall = 1.25f + 0.7f * noise2(a[0] / l * 0.21f, a[1] / l * 0.21f, z / l * 0.21f, s ^ 5), q[3] = {a[0] / l + W(0.3f), a[1] / l + W(5.1f), z / (l * tall) + 0.5f * W(9.7f)}; int32_t c[3];
#undef W
        for (int k = 0; k < 3; k++) c[k] = to_i32(floorf(q[k]));
        for (int k = -1; k <= 1; k++) for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
            int32_t x = plus(c[0], i), y = plus(c[1], j), w = plus(c[2], k); uint32_t h = noise_hash(x, y, w, s);
            float e[3] = {q[0] - (float)x - 0.5f - bits_of(h, 0) * 0.8f, q[1] - (float)y - 0.5f - bits_of(h, 10) * 0.8f, q[2] - (float)w - 0.5f - bits_of(h, 20) * 0.5f}, d = -0.f;
            // Squarer than round.
            for (int b = 0; b < 3; b++) { float f = e[b] * e[b]; d += f * f; }
            d = sqrtf(sqrtf(d));
            if (d < near) {
                uint32_t t = noise_hash((int32_t)h, 3, 1, s);
                next = near;
                near = d;
                out = bits_of(t, 0) * 0.62f + (e[0] * bits_of(t, 10) + e[1] * bits_of(t, 20) + e[2] * -0.35f) * 0.55f;
            } else if (d < next) next = d;
        }
        // A crack between two.
        float crack = 1.f - grid_smoothstep(0.f, 0.10f, next - near);
        sum += (out - crack * 0.12f) * l * 0.34f;
    }
    return sum;
}

/// One point of a land's model: where it is, which way rock stands out there and how much it may, and what the land has there (flow, soil, rock,
/// wet, way, high).
typedef struct { V3 p, out; float much, has[6]; } Spot;
LIST(Spot, Spots);
static Spot halfway(const Spot *a, const Spot *b) {
    Spot o = {.much = (a->much + b->much) * 0.5f};
    for (int k = 0; k < 3; k++) { o.p.c[k] = (a->p.c[k] + b->p.c[k]) * 0.5f; o.out.c[k] = (a->out.c[k] + b->out.c[k]) * 0.5f; }
    for (int k = 0; k < 6; k++) o.has[k] = (a->has[k] + b->has[k]) * 0.5f;
    return o;
}
/// Sides that are split, each with its new point: a table of 2^n places, 0 for none (no side is from 0 to 0).
LIST(uint64_t, Sides);
typedef struct { Sides key, all; Ids id; } Split;
static uint64_t side_key(uint32_t a, uint32_t b) { return a < b ? (uint64_t)a << 32 | b : (uint64_t)b << 32 | a; }
static size_t side_at(const Split *s, uint64_t key) { size_t mask = s->key.n - 1, i = (size_t)(key * 0x9E3779B97F4A7C15u >> 24) & mask; while (AT(s->key, i) && s->key.p[i] != key) i = (i + 1) & mask; return i; }
static bool side_has(const Split *s, uint64_t key) { return s->key.p[side_at(s, key)] != 0; }
static bool side_put(Mem *m, Split *s, uint64_t key) { size_t i = side_at(s, key); if (s->key.p[i]) return false; s->key.p[i] = key; PUSH(m, s->all, key); return true; }
static float long2(const Spots *s, uint32_t a, uint32_t b) { V3 p = AT(*s, a).p, q = AT(*s, b).p; float o = -0.f; for (int k = 0; k < 3; k++) o += squaref(p.c[k] - q.c[k]); return o; }

/// Splits what is longer than `most` metres where rock is steep, the longest side first, so that no triangle is a splinter. A map of heights
/// has a point for so many metres of ground, and on a wall hardly any.
static void finer(Mem *m, Spots *spots, Tris *tris, float most_) {
    for (int round = 0; round < 7; round++) {
        Split s = {0}; size_t room = 64; Tris out = {0}; Mem own;
        mem_open(&own);
        while (room < tris->n * 6) room *= 2;
        SIZED(&own, s.key, room); SIZED(&own, s.id, room);
        for (size_t i = 0; i < tris->n; i++) {
            // Each triangle's longest side first of the three; of two as long the one both its triangles would name.
            Tri t = tris->p[i]; float l[3]; uint64_t key[3]; int k = 0;
            for (int j = 0; j < 3; j++) { l[j] = long2(spots, t.v[j], t.v[(j + 1) % 3]); key[j] = side_key(t.v[j], t.v[(j + 1) % 3]); }
            for (int j = 1; j < 3; j++) if (l[j] > l[k] || (l[j] == l[k] && key[j] >= key[k])) k = j;
            tris->p[i] = (Tri){{t.v[k], t.v[(k + 1) % 3], t.v[(k + 2) % 3]}};
            for (int j = 0; j < 3; j++) if (l[j] > most_ * most_ && mostf(spots->p[t.v[j]].much, spots->p[t.v[(j + 1) % 3]].much) > 0.02f) side_put(&own, &s, key[j]);
        }
        if (!s.all.n) { mem_close(&own); return; }
        // Where one side is split the longest is too.
        for (bool more = true; more;) {
            more = false;
            for (size_t i = 0; i < tris->n; i++) { const uint32_t *t = tris->p[i].v; if (!side_has(&s, side_key(t[0], t[1])) && (side_has(&s, side_key(t[1], t[2])) || side_has(&s, side_key(t[2], t[0])))) more |= side_put(&own, &s, side_key(t[0], t[1])); }
        }
        sort_numbers(s.all.p, s.all.n);
        for (size_t i = 0; i < s.all.n; i++) { uint64_t k = s.all.p[i]; Spot p = halfway(&AT(*spots, k >> 32), &AT(*spots, (uint32_t)k)); s.id.p[side_at(&s, k)] = (uint32_t)spots->n; PUSH(m, *spots, p); }
        for (size_t i = 0; i < tris->n; i++) {
            const uint32_t a = tris->p[i].v[0], b = tris->p[i].v[1], c = tris->p[i].v[2]; uint32_t mid[3]; bool is[3];
            for (int k = 0; k < 3; k++) { uint32_t v[4] = {a, b, c, a}; size_t at = side_at(&s, side_key(v[k], v[k + 1])); is[k] = s.key.p[at] != 0; mid[k] = s.id.p[at]; }
            if (!is[0]) { PUSH(m, out, tris->p[i]); continue; }
            if (is[1]) { PUSH(m, out, (Tri){{mid[0], b, mid[1]}}); PUSH(m, out, (Tri){{mid[0], mid[1], c}}); } else PUSH(m, out, (Tri){{mid[0], b, c}});
            if (is[2]) { PUSH(m, out, (Tri){{mid[0], c, mid[2]}}); PUSH(m, out, (Tri){{mid[0], mid[2], a}}); } else PUSH(m, out, (Tri){{mid[0], c, a}});
        }
        *tris = out;
        mem_close(&own);
    }
}

typedef struct { const Ground *g; float half, high, crag, wide, least; size_t reach; float tilt[2]; uint32_t seed; Spots spots; Ids from; Tris tris; V3s ways; } Model;
static Spot spot_of(const Model *q, size_t i) {
    const Ground *g = q->g; size_t n = g->n, x = i % n, y = i / n, r = q->reach, a = lower_n(x + r, n - 1), b = x < r ? 0 : x - r, c = lower_n(y + r, n - 1), d = y < r ? 0 : y - r;
    float gx = (AT(g->h, y * n + a) - AT(g->h, y * n + b)) / ((float)(a - b) * g->step), gy = (AT(g->h, c * n + x) - AT(g->h, d * n + x)) / ((float)(c - d) * g->step);
    // Its sides stay where the land beside it goes on, and its water and its paths where they were laid.
    float rim = leastf((float)lower_n(lower_n(lower_n(x, y), n - 1 - x), n - 1 - y) / 4.f, 1.f), wet = g->wet.n ? AT(g->wet, i) : 0.f, way = g->wet.n ? AT(g->way, i) : 0.f;
    return (Spot){v3((float)x * g->step - q->half, (float)y * g->step - q->half, AT(g->h, i)), unit(v3(-gx, -gy, 0.7f)), q->crag * grid_smoothstep(0.62f, 1.25f, hypotf(gx, gy)) * rim * mostf(1.f - 3.f * (wet + way), 0.f), {AT(g->flow, i), AT(g->soil, i), AT(g->rock, i), wet, way, AT(g->h, i) / mostf(q->high, 1e-6f)}};
}
/// The points that are used, each with what the whole land has there.
static void used(Mem *m, Model *q, Tris tris) {
    Ids to = {0};
    SIZED(m, to, q->g->n * q->g->n); FILL(to, UINT32_MAX);
    q->from = (Ids){0};
    q->spots = (Spots){0};
    for (size_t i = 0; i < tris.n; i++) for (int k = 0; k < 3; k++) {
        uint32_t *v = &tris.p[i].v[k], *t = &AT(to, *v);
        if (*t == UINT32_MAX) { *t = (uint32_t)q->from.n; PUSH(m, q->from, *v); PUSH(m, q->spots, spot_of(q, *v)); }
        *v = *t;
    }
    q->tris = tris;
}
static float steep_sum(const Model *q, size_t from, size_t to) {
    float sum = -0.f;
    for (size_t i = from; i < to; i++) {
        const uint32_t *t = q->tris.p[i].v; V3 a = AT(q->spots, t[0]).p; bool some = false;
        for (int k = 0; k < 3; k++) some |= AT(q->spots, t[k]).much > 0.02f;
        if (!some) continue;
        V3 g = cross(sub(AT(q->spots, t[1]).p, a), sub(AT(q->spots, t[2]).p, a));
        sum += 0.5f * sqrtf(squaref(g.c[0]) + squaref(g.c[1]) + squaref(g.c[2]));
    }
    return sum;
}
static void stand_job(void *of, size_t from, size_t to) {
    Model *q = of;
    for (size_t i = from; i < to; i++) {
        Spot *s = &AT(q->spots, i);
        if (!(s->much > 0.f)) continue;
        s->p = add(s->p, mul(s->out, stands_out(s->p, q->wide, q->least, q->tilt, q->seed) * s->much));
    }
}
/// By the map where that is what it stands on, and by its own triangles where it is broken.
static void way_job(void *of, size_t from, size_t to) {
    Model *q = of; const Ground *g = q->g; size_t n = g->n;
    for (size_t i = from; i < to; i++) {
        V3 own = unit(AT(q->ways, i)); float much = AT(q->spots, i).much;
        if (i < q->from.n && much < 0.5f) {
            size_t x = AT(q->from, i) % n, y = AT(q->from, i) / n;
#define Z(x, y) AT(g->h, lower_n(y, n - 1) * n + lower_n(x, n - 1))
            V3 map = unit(v3(-(Z(x + 1, y) - Z(x ? x - 1 : 0, y)), -(Z(x, y + 1) - Z(x, y ? y - 1 : 0)), 2.f * g->step));
#undef Z
            for (int k = 0; k < 3; k++) own.c[k] = map.c[k] + (own.c[k] - map.c[k]) * much * 2.f;
            own = unit(own);
        }
        AT(q->ways, i) = own;
    }
}
static Floats has(Mem *m, const Model *q, int k, float by) { Floats o = {0}; SIZED(m, o, q->spots.n); for (size_t i = 0; i < o.n; i++) o.p[i] = withinf(q->spots.p[i].has[k], 0.f, 1.f) * by; return o; }

/// As a model about its middle: many triangles where it is broken and few where it is even.
Why land_mesh(Mem *m, const RLand *l, uint8_t level, const WorldNeeds *needs, Mesh *out) {
    const Ground *whole_; int held; Why why = terra_of(m, l, needs, &whole_, &held); size_t n = 1, count = upper_n(level > 15 ? 0 : (size_t)l->tris >> (2 * level), 200); Ground less;
    if (why) return why;
    while (n < whole_->n - 1) n *= 2;
    n = lower_n(n, 1024) + 1;
    Model q = {.g = whole_, .half = (float)l->size / 2.f, .high = (float)l->high, .crag = land_crag(l), .seed = folded(l->seed)};
    if (whole_->n != n) { less = thinner(m, whole_, n, needs->threads); q.g = &less; }
    float step = q.g->step, half = q.half, steep;
    q.wide = leastf(mostf(q.high * 0.10f, step * 5.f), mostf(step * 5.f, 46.f));
    q.reach = within_n(place((double)(q.wide * 0.18f / step)), 2, 8);
    Halved cut = halved(m, q.g);
    used(m, &q, so_many(m, &cut, q.crag > 0.f ? count * 11 / 20 : count));
    // In two halves, as the Rust adds them on one thread; on more it adds them as they come, and the last bits differ from run to run.
    steep = q.tris.n < 2 ? steep_sum(&q, 0, q.tris.n) : steep_sum(&q, 0, q.tris.n / 2) + steep_sum(&q, q.tris.n / 2, q.tris.n);
    if (steep > 0.f) {
        // As fine as what is left of its triangles goes.
        float most_ = sqrtf(steep / ((float)count * 0.55f) / 0.30f); Spots spots = q.spots; Tris tris = q.tris;
        for (;; most_ *= 1.12f) {
            q.spots = (Spots){0};
            q.tris = (Tris){0};
            SIZED(m, q.spots, spots.n); copy(q.spots.p, spots.p, spots.n * sizeof(Spot));
            SIZED(m, q.tris, tris.n); copy(q.tris.p, tris.p, tris.n * sizeof(Tri));
            finer(m, &q.spots, &q.tris, most_);
            if (q.tris.n <= count) break;
        }
        for (int k = 0; k < 2; k++) { int a = k ? 4 : 1; q.tilt[k] = (noise_unit(noise_hash(a, a + 1, a + 2, q.seed)) - 0.5f) * 0.36f; }
        q.least = most_ * 1.3f;
        share(q.spots.n, 256, needs->threads, stand_job, &q);
    } else if (q.crag > 0.f) used(m, &q, so_many(m, &cut, count));
    V3s at = {0}; V2s uv = {0}; Floats wear = {0}, soft = {0};
    SIZED(m, q.ways, q.spots.n); FILL(q.ways, v3(0.f, 0.f, 0.f));
    for (size_t i = 0; i < q.tris.n; i++) {
        const uint32_t *t = q.tris.p[i].v; V3 a = AT(q.spots, t[0]).p, g = cross(sub(AT(q.spots, t[1]).p, a), sub(AT(q.spots, t[2]).p, a));
        for (int k = 0; k < 3; k++) { V3 *w = &AT(q.ways, t[k]), p = AT(q.spots, t[k]).p; *w = add(*w, g); PUSH(m, uv, uv2(p.c[0] + half, half - p.c[1])); }
    }
    share(q.ways.n, 1024, needs->threads, way_job, &q);
    for (size_t i = 0; i < q.spots.n; i++) PUSH(m, at, q.spots.p[i].p);
    *out = mesh_of_tris(m, at, q.tris);
    floats_to(m, &wear, q.tris.n, 0.f);
    floats_to(m, &soft, q.tris.n, 1.f);
    set_v2(m, out, "uv", BY_CORNER, uv);
    set_f32(m, out, "wear", BY_FACE, wear);
    set_f32(m, out, "soft", BY_FACE, soft);
    set_v3(m, out, "normal", BY_POINT, q.ways);
    set_f32(m, out, MARK "flow", BY_POINT, has(m, &q, 0, 1.f));
    set_f32(m, out, MARK "soil", BY_POINT, has(m, &q, 1, 1.f));
    set_f32(m, out, MARK "rock", BY_POINT, has(m, &q, 2, 1.f));
    // Said in the colour of its points: B how wet, A how much of a path, halved so that a full A still says there is neither.
    if (q.g->wet.n) { set_f32(m, out, "mark:own_b", BY_POINT, has(m, &q, 3, 1.f)); set_f32(m, out, WIND_LAYER, BY_POINT, has(m, &q, 4, 0.5f)); }
    set_f32(m, out, MARK "high", BY_POINT, has(m, &q, 5, 1.f));
    terra_done(needs, held);
    return NULL;
}

/// One byte or two a place, as a grey picture whose top row is the farthest in y: Unreal's Y runs the other way.
static float shown_at(const Ground *g, int what, size_t i, float high) {
    switch (what) {
        case 0: return AT(g->h, i) / high;
        case 1: return AT(g->rock, i);
        case 2: return AT(g->soil, i);
        case 3: return AT(g->flow, i);
        // Grass where it is neither bare, nor scree, nor a stream's bed.
        default: return (1.f - AT(g->rock, i)) * (1.f - AT(g->soil, i) * 0.7f) * (1.f - grid_smoothstep(0.45f, 0.75f, AT(g->flow, i))) * (g->roads.ways.n ? 1.f - AT(g->way, i) : 1.f);
    }
}
static double to_four(double x) { return round(x * 1e4) / 1e4; }
Why land_written(Mem *m, Text name, const RLand *l, const WorldNeeds *needs, LandFiles *out, JsonOut *o) {
    static const char *const WHAT[] = {"Height", "Rock", "Soil", "Flow", "Grass"}; const Ground *g; int held; Why why = terra_of(m, l, needs, &g, &held);
    if (why) return why;
    size_t n = g->n;
    for (int k = 0; k < 5 && !why; k++) {
        LandFile f = {.name = recipe_words(wild_why(m, "%.*s_%s.png", WHY_TEXT(name), WHAT[k]))}; Flags px = {0}; Wrong wrong = {0};
        SIZED(m, px, n * n * (k ? 1 : 2));
        for (size_t i = 0; i < n * n; i++) {
            float v = withinf(shown_at(g, k, (n - 1 - i / n) * n + i % n, (float)l->high), 0.f, 1.f);
            if (k) px.p[i] = (uint8_t)place((double)(v * 255.f + 0.5f)); else { size_t x = place((double)(v * 65535.f + 0.5f)); px.p[i * 2] = (uint8_t)(x >> 8); px.p[i * 2 + 1] = (uint8_t)x; }
        }
        PngAsk ask = {.wide = (uint32_t)n, .high = (uint32_t)n, .kind = PNG_GREY, .bits = k ? 8 : 16, .how = PNG_QUICK};
        if (!png_write(m, &ask, px.p, px.n, &f.data, &wrong)) why = "a land's picture could not be written";
        PUSH(m, *out, f);
    }
    terra_done(needs, held);
    if (why) return why;
    json_open(o, '{');
    json_key(o, "landscape"); json_say_n(o, name.p, name.n);
    json_key(o, "file"); json_say(o, out->p[out->n - 5].name.p);
    json_key(o, "masks"); json_open(o, '{');
    for (int k = 1; k < 5; k++) { json_key(o, WHAT[k]); json_say(o, out->p[out->n - 5 + (size_t)k].name.p); }
    json_close(o, '}');
    json_key(o, "res"); json_whole(o, n);
    json_key(o, "size_m"); json_real(o, l->size);
    json_key(o, "height_m"); json_real(o, l->high);
    // Unreal's heights run over 512 m at a Z scale of 100, with the middle grey at the actor's own height.
    double step = to_four((double)g->step * 100.), off = to_four(-l->size * 50.), six[6] = {step, step, to_four(l->high / 512. * 100.), off, off, to_four(l->high * 50.)};
    json_key(o, "unreal"); json_open(o, '{');
    for (int k = 0; k < 6; k++) { if (k % 3 == 0) { json_key(o, k ? "location" : "scale"); json_open(o, '['); } json_real(o, six[k]); if (k % 3 == 2) json_close(o, ']'); }
    json_close(o, '}');
    json_close(o, '}');
    return NULL;
}
