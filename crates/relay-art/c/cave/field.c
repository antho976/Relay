// How deep in the rock a place under the ground is: tubes along the ways, domes for rooms, a floor in both, and what the rock itself is like.
#include <float.h>
#include "cave/cave.h"
#include "base/sort.h"
#include "world/ground.h"
#include "solid/hull.h"

static const float SHELL = 1.3f;            // how thick the rock is that is made round it all
static inline float wild(const CavernPlan *p, V3 q, float wide_, uint32_t k) { return noise_smooth(mul(q, 1.f / wide_), p->seed + k, (Wrap){0}); }
static inline float met(float a, float b, float k) { return grid_melt(a, b, k); }              // the lesser of two, run together
static inline float parted(float a, float b, float k) { return -grid_melt(-a, -b, k); }        // the greater

CavernNear cavern_near(Mem *m, const CavernPlan *p, V3 lo, V3 hi) {
    CavernNear n = {.of = p};
    for (size_t w = 0; w < p->ways.n; w++) for (size_t i = 0; i < p->ways.p[w].n; i++) {
        const Bead b = AT(p->beads, p->ways.p[w].first + i); const float far = b.half + 3.5f; bool in = true;
        for (int k = 0; k < 2; k++) in &= b.at.c[k] + far > lo.c[k] && b.at.c[k] - far < hi.c[k];
        if (in && b.at.c[2] + b.high + 4.f > lo.c[2] && b.at.c[2] - 4.f < hi.c[2]) { PUSH(m, n.beads, b); PUSH(m, n.way, (uint32_t)w); }
    }
    for (size_t i = 0; i < p->rooms.n; i++) { const CavernRoom *r = &p->rooms.p[i]; bool in = true; for (int k = 0; k < 2; k++) in &= r->at.c[k] + r->r * 1.4f + 4.f > lo.c[k] && r->at.c[k] - r->r * 1.4f - 4.f < hi.c[k]; if (in) PUSH(m, n.rooms, *r); }
    n.mouths = p->mouths;
    return n;
}

/// How far out of an upright egg that is as wide as `half` and goes from its floor up to `high`; its widest place is some way up.
static float egg(float side, float z, float half, float high, float square) {
    const float mid = high * 0.38f, up = z - mid, tall = up > 0.f ? high - mid : mid * 1.5f, far = hypotf(side, up);
    if (far < 1e-3f) return -leastf(half, tall);
    const float k = powf(powf(side / half, square) + powf(fabsf(up) / tall, square), 1.f / square);
    return far * (1.f - 1.f / mostf(k, 1e-3f));
}
/// A mined way: upright sides that lean in a little, a flat arch over them.
static float bored(float side, float z, float half, float high) {
    const float lean = side + (z - high * 0.5f) * 0.07f - half, over = z + squaref(side / half) * high * 0.11f - high, a = mostf(lean, 0.f), b = mostf(over, 0.f);
    return a > 0.f && b > 0.f ? hypotf(a, b) : mostf(lean, over);
}
/// What the ways and rooms come to at a place: how deep in the rock, how deep under its floor alone, and what lies nearest.
typedef struct { float deep, wall, floor, off; } Shape_;     // `off`: how far from the middle of the nearest way, in halves of its width
static float bumpy(const CavernPlan *p, V3 q) { return 0.10f * wild(p, v3(q.c[0], q.c[1], 0.3f), 1.7f, 50) + 0.05f * wild(p, v3(q.c[0], q.c[1], 1.3f), 0.55f, 51); }
static Shape_ of_way(const CavernNear *n, V3 q, V3 as, uint32_t way, size_t from, size_t to, float *clear) {
    const CavernPlan *p = n->of; float near = FLT_MAX, side = FLT_MAX, sum = 0.f, floor_ = 0.f, half = 0.f, high = 0.f;
    (void)way;
    for (int turn = 0; turn < 2; turn++) for (size_t i = from; i < to; i++) {
        const Bead *b = &n->beads.p[i]; const float dx = b->at.c[0] - as.c[0], dy = b->at.c[1] - as.c[1], dz = mostf(fabsf(as.c[2] - b->at.c[2] - b->high * 0.5f) - b->high * 0.5f, 0.f) * 1.4f, d = dx * dx + dy * dy + dz * dz;
        if (!turn) { near = leastf(near, d); continue; }
        if (d > near + 6.f) continue;
        const float w = expf((near - d) * 2.2f); float s = sqrtf(dx * dx + dy * dy);
        sum += w; floor_ += w * b->at.c[2]; half += w * b->half; high += w * b->high;
        // To the line from this bead to the next.
        if (i + 1 < to && n->beads.p[i + 1].run - b->run < 1.f) { const Bead *c = b + 1; const float ex = c->at.c[0] - b->at.c[0], ey = c->at.c[1] - b->at.c[1], l = mostf(ex * ex + ey * ey, 1e-9f), t = withinf(-(dx * ex + dy * ey) / l, 0.f, 1.f); s = leastf(s, hypotf(dx + ex * t, dy + ey * t)); }
        if (d < near + 1.5f) side = leastf(side, s);
    }
    floor_ /= sum; half /= sum; high /= sum;
    if (side == FLT_MAX) side = sqrtf(near);
    const float own = half;
    // No stretch of it is like the next: here it is wide and low, there a cleft.
    if (!p->mine) { const float a = wild(p, v3(q.c[0], q.c[1], floor_), 4.2f, 59), b = wild(p, v3(q.c[0], q.c[1], floor_), 5.1f, 60); half *= 1.f + 0.38f * a; high *= 1.f + 0.34f * b; }
    const float z = q.c[2] - floor_;
    Shape_ o = {0};
    o.wall = p->mine ? bored(side, z, half, high) : egg(side, z, half, high, 2.4f);
    // Its floor: trodden in the middle, rising to its sides.
    const float u = withinf(side / half, 0.f, 1.2f), rise = (p->mine ? 0.10f : 0.34f) * half * grid_smoothstep(0.5f, 1.1f, u) * (0.6f + wild(p, q, 1.9f, 52));
    o.floor = floor_ + (n->plain ? 0.f : bumpy(p, q) * (p->mine ? 0.5f : 0.45f + 0.8f * u) + rise) - q.c[2];
    o.deep = parted(o.wall, o.floor, p->mine ? 0.10f : 0.30f);
    o.off = side / own;
    // As much as somebody needs to go through upright is always free.
    if (clear) *clear = mostf(mostf(side - leastf(own * 0.68f, 0.72f), z - leastf(2.35f, high * 0.96f)), 0.13f - z);
    return o;
}
static Shape_ of_room(const CavernNear *n, const CavernRoom *r, V3 q, V3 as) {
    const CavernPlan *p = n->of; const float x = as.c[0] - r->at.c[0], y = as.c[1] - r->at.c[1], far = hypotf(x, y), z = q.c[2] - r->at.c[2], l = mostf(far, 1e-3f);
    // No room is round: its wall goes in and out.
    const float half = r->r * (1.f + (p->mine ? 0.16f : 0.30f) * noise_smooth(v3(x / l * 1.1f + r->at.c[0], y / l * 1.1f + r->at.c[1], 0.6f), p->seed + 53, (Wrap){0}) + 0.10f * noise_smooth(v3(x / l * 2.9f, y / l * 2.9f, z * 0.2f), p->seed + 54, (Wrap){0})), u = withinf(far / half, 0.f, 1.2f);
    Shape_ o = {0};
    o.wall = p->mine ? bored(far, z, half, r->high) : egg(far, z, half, r->high * (1.f + 0.22f * noise_smooth(v3(x / r->r * 1.3f, y / r->r * 1.3f, 0.2f), p->seed + 55, (Wrap){0})), 2.2f);
    float ground = r->at.c[2];
    if (!n->plain) {
        ground += bumpy(p, q) * (0.6f + u) + (p->mine ? 0.12f : 0.26f) * r->r * 0.55f * powf(grid_smoothstep(0.45f, 1.1f, u), 1.5f) * (0.7f + 1.2f * wild(p, q, 2.6f, 56));
        // Ledges: what lies high at its sides lies in steps.
        const float step = 0.42f, over = ground - r->at.c[2] - 0.25f;
        if (over > 0.f && !p->mine) { const float i = floorf(over / step), f = over / step - i; ground += ((i + grid_smoothstep(0.55f, 0.95f, f)) - over / step) * step * 0.8f; }
        if (r->wet > 0.f) { const float d = hypotf(q.c[0] - r->pool.c[0], q.c[1] - r->pool.c[1]) / (r->wet * (1.f + 0.35f * wild(p, v3(q.c[0], q.c[1], 0.7f), 1.4f, 57))); ground += (r->at.c[2] - 0.75f - ground) * grid_smoothstep(1.05f, 0.45f, d); }
    }
    o.floor = ground - q.c[2];
    o.deep = parted(o.wall, o.floor, p->mine ? 0.12f : 0.35f);
    if (r->sky > 0.f) {
        // The hole over it is worn: wider below, grooved, and leans.
        const float up = z - r->high * 0.6f, dx = as.c[0] - r->hole.c[0] - up * 0.05f, dy = as.c[1] - r->hole.c[1] + up * 0.03f, wide_ = r->sky * (1.f + 0.7f * expf(-mostf(z - r->high * 0.8f, 0.f) * 0.5f)) * (1.f + 0.28f * wild(p, q, r->sky * 1.6f, 58)), shaft = mostf(hypotf(dx, dy) - wide_, -up);
        o.wall = met(o.wall, shaft, 0.9f);
        o.deep = met(o.deep, shaft, 0.9f);
    }
    return o;
}
/// All of it at a place; `clear`: what must stay free of any stone.
static Shape_ shape_at(const CavernNear *n, V3 q, V3 as, float *clear) {
    Shape_ o = {FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX}; float free = FLT_MAX;
    for (size_t i = 0, j; i < n->beads.n; i = j) {
        for (j = i; j < n->beads.n && n->way.p[j] == n->way.p[i];) j++;
        float c; const Shape_ w = of_way(n, q, as, n->way.p[i], i, j, &c);
        const float off = leastf(o.off, w.off);
        if (o.deep == FLT_MAX) o = w; else { o.floor = w.deep < o.deep ? w.floor : o.floor; o.deep = met(o.deep, w.deep, 0.5f); o.wall = met(o.wall, w.wall, 0.5f); }
        o.off = off;
        free = leastf(free, c);
    }
    for (size_t i = 0; i < n->rooms.n; i++) {
        Shape_ w = of_room(n, &n->rooms.p[i], q, as);
        w.off = o.off;
        if (o.deep == FLT_MAX) { o = w; continue; }
        o.floor = w.deep < o.deep ? w.floor : o.floor; o.deep = met(o.deep, w.deep, 0.8f); o.wall = met(o.wall, w.wall, 0.8f);
    }
    if (clear) *clear = free;
    return o;
}
static V3 warped(const CavernPlan *p, V3 q) {
    if (p->mine) return q;
    const float s = 0.9f * (0.4f + p->rough);
    return v3(q.c[0] + s * wild(p, q, 3.1f, 1), q.c[1] + s * wild(p, q, 3.1f, 2), q.c[2]);
}

/// A bed of the rock is as hard as its own number says.
static float hard(const CavernPlan *p, float i) { return noise_unit(noise_hash((int32_t)i, 7, 7, p->seed)); }
/// How far its face stands in or out there, metres, more is more rock.
static float broken(const CavernPlan *p, V3 q, float under) {
    const float r = p->rough * 2.f; float d;
    if (p->mine) {
        // Blown and hewn: flat faces, few of them large.
        d = r * (0.10f * wild(p, q, 1.5f, 11) + 0.20f * (noise_facet(mul(q, 1.f / 0.62f), p->seed ^ 0x71) - 0.5f) + 0.08f * (noise_facet(mul(q, 1.f / 0.24f), p->seed ^ 0x72) - 0.5f));
        return d * (1.f - 0.8f * under);
    }
    // Beds, that lie a little aslant and are not alike all along; the crack under each.
    const float bed = 0.62f, l = (q.c[2] + q.c[0] * 0.05f - q.c[1] * 0.03f + 0.5f * wild(p, q, 6.f, 12)) / bed, i = floorf(l), f = l - i, along = grid_smoothstep(-0.25f, 0.25f, wild(p, v3(q.c[0], q.c[1], i * 5.f), 3.4f, 13));
    const float own = hard(p, i) + (hard(p, i + 1.f) - hard(p, i)) * grid_smoothstep(0.78f, 1.f, f), beds = 0.75f * (own - 0.5f) - 0.13f * (1.f - grid_smoothstep(0.f, 0.14f, f));
    d = 0.55f * wild(p, q, 2.6f, 14) + beds * (0.15f + 0.85f * along);
    const V3 tall = v3(q.c[0], q.c[1], q.c[2] * 0.8f);
    d += 0.62f * (noise_facet(mul(tall, 1.f / 1.25f), p->seed ^ 0x61) - 0.5f) + 0.26f * (noise_facet(mul(tall, 1.f / 0.46f), p->seed ^ 0x62) - 0.5f) + 0.07f * (noise_facet(mul(tall, 1.f / 0.19f), p->seed ^ 0x63) - 0.5f);
    // Water has worn hollows into it, one beside the other.
    const Celled g = noise_cell(mul(q, 1.f / 0.8f), p->seed ^ 0x64); const float worn = grid_smoothstep(-0.05f, 0.30f, wild(p, q, 4.4f, 15));
    d += worn * 0.16f * (g.a * g.a - 0.35f);
    return r * d * (1.f - 0.86f * under);
}
/// Blocks that fell from the roof and lie at the sides, sunk in: how deep in one of them a place is, less than 0 in none. `up`: over the floor.
static float fallen(const CavernPlan *p, V3 q, float up, float off) {
    static const float EVERY_ = 1.15f;
    if (up > 1.4f || up < -0.6f || off < 0.5f) return -1.f;
    float best = -1.f;
    const float x = floorf(q.c[0] / EVERY_), y = floorf(q.c[1] / EVERY_);
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
        const uint32_t h = p->seed ^ 0xB10C; const int32_t cx = (int32_t)x + i, cy = (int32_t)y + j; const float a = noise_unit(noise_hash(cx, cy, 1, h)), b = noise_unit(noise_hash(cx, cy, 2, h)), size = noise_unit(noise_hash(cx, cy, 3, h)), turn = noise_unit(noise_hash(cx, cy, 4, h)) * 6.2832f, lean = noise_unit(noise_hash(cx, cy, 5, h)) - 0.5f, tall = noise_unit(noise_hash(cx, cy, 6, h));
        const V3 at = v3(((float)cx + 0.15f + 0.7f * a) * EVERY_, ((float)cy + 0.15f + 0.7f * b) * EVERY_, 0.f); const float much = grid_smoothstep(-0.25f, 0.35f, wild(p, at, 3.8f, 61)) * (0.35f + p->rough);
        if (noise_unit(noise_hash(cx, cy, 7, h)) > much * 0.8f) continue;
        const float r = 0.16f + 0.50f * size * size, dx = q.c[0] - at.c[0], dy = q.c[1] - at.c[1], u = dx * cosf(turn) + dy * sinf(turn), v = dy * cosf(turn) - dx * sinf(turn), z = up - r * (0.15f + 0.3f * tall) + u * lean * 0.9f;
        // A block: split along flat faces, longer than it is high.
        const float k = mostf(mostf(fabsf(u) / 1.15f, fabsf(v + u * 0.2f) / 0.85f), fabsf(z) / (0.42f + 0.35f * tall)), round_ = sqrtf(u * u + v * v + z * z * 2.f);
        best = mostf(best, r - (0.72f * k + 0.28f * round_) - 0.10f * r);
    }
    // None where one walks.
    return best - grid_smoothstep(0.95f, 0.55f, off) * 0.6f;
}
float cavern_deep(const CavernNear *n, V3 q) {
    const CavernPlan *p = n->of; float clear; const Shape_ s = shape_at(n, q, warped(p, q), &clear);
    if (n->plain || fabsf(s.deep) > 1.9f * (0.5f + p->rough)) return s.deep;
    const float under = grid_smoothstep(-0.45f, 0.05f, s.floor - s.wall);
    return met(parted(s.deep, p->mine ? -1.f : fallen(p, q, -s.floor, s.off), 0.04f) + broken(p, q, under), clear, 0.12f);
}

// ---- asked of it
float cavern_floor(const CavernNear *n, V3 p, float down) {
    if (cavern_deep(n, p) >= 0.f) return -FLT_MAX;
    for (float z = 0.f; z < down;) { const float d = -cavern_deep(n, v3(p.c[0], p.c[1], p.c[2] - z)); if (d < 0.01f) { float a = z - 0.2f, b = z; for (int i = 0; i < 9; i++) { const float c = (a + b) / 2.f; if (cavern_deep(n, v3(p.c[0], p.c[1], p.c[2] - c)) < 0.f) a = c; else b = c; } return p.c[2] - a; } z += withinf(d * 0.6f, 0.02f, 0.2f); }
    return -FLT_MAX;
}
float cavern_roof(const CavernNear *n, V3 p, float up) {
    if (cavern_deep(n, p) >= 0.f) return FLT_MAX;
    for (float z = 0.f; z < up;) { const float d = -cavern_deep(n, v3(p.c[0], p.c[1], p.c[2] + z)); if (d < 0.01f) { float a = z - 0.2f, b = z; for (int i = 0; i < 9; i++) { const float c = (a + b) / 2.f; if (cavern_deep(n, v3(p.c[0], p.c[1], p.c[2] + c)) < 0.f) a = c; else b = c; } return p.c[2] + a; } z += withinf(d * 0.6f, 0.02f, 0.2f); }
    return FLT_MAX;
}
float cavern_way(const CavernNear *n, V3 p) {
    float d = FLT_MAX;
    for (size_t i = 0; i < n->beads.n; i++) { const V3 a = n->beads.p[i].at; if (p.c[2] > a.c[2] - 1.f && p.c[2] < a.c[2] + n->beads.p[i].high + 1.f) d = leastf(d, hypotf(a.c[0] - p.c[0], a.c[1] - p.c[1])); }
    return d;
}

// ---- made rock
/// The rock that is made round the hollow: less than 0 in it. Cut off where a mouth or a hole comes out into the open.
typedef struct { CavernNear near; float cell; } Rock;
static float skin_at(const void *of, V3 q, const size_t i[3]) {
    (void)i;
    const Rock *r = of; const CavernPlan *p = r->near.of; float clear; const Shape_ s = shape_at(&r->near, q, warped(p, q), &clear); float thick = SHELL, deep = s.deep, out = -FLT_MAX;
    // Round a mouth lies a crag that stands out of the hill, and the cave comes out of its face.
    for (size_t k = 0; k < r->near.mouths.n; k++) {
        const CavernMouth *a = &r->near.mouths.p[k]; const V3 d = sub(q, a->at); const float off = d.c[0] * a->out.c[0] + d.c[1] * a->out.c[1], far = sqrtf(squaref(leastf(off, 0.f)) + squaref(d.c[0] * a->out.c[1] - d.c[1] * a->out.c[0]) + squaref(d.c[2] - a->high * 0.4f));
        if (far > 14.f || fabsf(off) > 12.f) continue;
        const float much = grid_smoothstep(11.f, 1.f, far + mostf(-off, 0.f) * 0.8f), face = off + (d.c[2] - a->high * 0.5f) * 0.28f + 1.1f * wild(p, q, 3.4f, 70) + 0.45f * (noise_facet(mul(q, 1.f / 1.1f), p->seed ^ 0x65) - 0.5f) + 0.16f * (noise_facet(mul(q, 1.f / 0.4f), p->seed ^ 0x66) - 0.5f);
        thick += much * (2.6f + 1.6f * wild(p, q, 3.f, 71) + 0.8f * (noise_facet(mul(q, 1.f / 1.3f), p->seed ^ 0x67) - 0.5f));
        out = mostf(out, face);
    }
    for (size_t k = 0; k < r->near.rooms.n; k++) {
        const CavernRoom *a = &r->near.rooms.p[k]; const float far = hypotf(q.c[0] - a->hole.c[0], q.c[1] - a->hole.c[1]);
        if (a->sky > 0.f && far < a->sky * 2.f + 5.f) { const float top = a->at.c[2] + a->high + mostf(2.6f, a->sky * 1.6f); out = mostf(out, q.c[2] - top - 0.55f * wild(p, q, 1.6f, 72) - 0.35f * (noise_facet(mul(q, 1.f / 0.8f), p->seed ^ 0x68) - 0.5f)); }
    }
    const float whole_ = deep - thick;
    if (fabsf(deep) < 1.9f * (0.5f + p->rough) + r->cell * 5.f) deep = met(parted(deep, p->mine ? -1.f : fallen(p, q, -s.floor, s.off), 0.04f) + broken(p, q, grid_smoothstep(-0.45f, 0.05f, s.floor - s.wall)), clear, 0.12f);
    // However deep a crack goes, there is rock behind it.
    deep = mostf(deep, whole_ + 0.55f);
    return mostf(mostf(-deep, whole_), out);
}

typedef struct { const Grid *g; const Net *net; V3s way; Floats edge, low; } Bends;
static float bend_of(const Grid *g, V3 p, float h) { float sum = 0.f; for (int k = 0; k < 3; k++) for (int s = 0; s < 2; s++) { V3 q = p; q.c[k] += s ? h : -h; sum += grid_value(g, q) / h; } return sum / 6.f; }
static void bent(void *of, size_t from, size_t to) {
    Bends *q = of; const float cell = q->g->cell;
    for (size_t i = from; i < to; i++) {
        const V3 p = AT(q->net->p, i); const float a = bend_of(q->g, p, cell * 1.5f), b = bend_of(q->g, p, cell * 3.f), c = bend_of(q->g, p, cell * 6.f); V3 n;
        for (int k = 0; k < 3; k++) { V3 x = p, y = p; x.c[k] += cell * 0.8f; y.c[k] -= cell * 0.8f; n.c[k] = grid_value(q->g, x) - grid_value(q->g, y); }
        AT(q->way, i) = unit(n);
        AT(q->edge, i) = withinf((a * 0.5f + b * 0.5f) * 4.f - 0.30f, 0.f, 1.f);
        AT(q->low, i) = withinf(-(a * 0.3f + b * 0.5f + c * 0.6f) * 3.f - 0.10f, 0.f, 1.f);
    }
}
/// Where a piece lies: what of the cave has it for its nearest seat, and some more.
bool cavern_box(const CavernPlan *p, size_t piece, V3 *lo, V3 *hi) {
    bool any = false;
    *lo = v3(FLT_MAX, FLT_MAX, FLT_MAX); *hi = mul(*lo, -1.f);
#define TAKE(at_, side_, down_, up_) do { const V3 c_ = (at_); const float s_ = (side_); *lo = lower(*lo, v3(c_.c[0] - s_, c_.c[1] - s_, c_.c[2] - (down_))); *hi = upper(*hi, v3(c_.c[0] + s_, c_.c[1] + s_, c_.c[2] + (up_))); any = true; } while (0)
    for (size_t i = 0; i < p->beads.n; i++) {
        const Bead *b = &p->beads.p[i]; const float far = b->half + SHELL + 1.2f; bool in = false;
        // A place at its side may be nearer to it than its middle is.
        for (int k = 0; k < 9 && !in; k++) { V3 q = b->at; q.c[2] += b->high * 0.4f; if (k) { const float a = (float)TAU64 * (float)k / 8.f; q.c[0] += cosf(a) * far; q.c[1] += sinf(a) * far; } in = cavern_seat(p, q) == piece; }
        if (in) TAKE(b->at, far, 2.2f, b->high * 1.1f + SHELL + 1.f);
    }
    for (size_t i = 0; i < p->rooms.n; i++) {
        const CavernRoom *r = &p->rooms.p[i]; const float far = r->r * 1.4f + SHELL;
        for (int a = 0; a < 16; a++) for (int k = 0; k <= 6; k++) { const float s = far * (float)k / 6.f; const V3 q = v3(r->at.c[0] + cosf((float)a * 0.3927f) * s, r->at.c[1] + sinf((float)a * 0.3927f) * s, r->at.c[2] + r->high * 0.4f); if (cavern_seat(p, q) == piece) TAKE(v3(q.c[0], q.c[1], r->at.c[2]), far / 5.f + 0.6f, 2.4f, r->high * 1.3f + SHELL + 0.8f + (r->sky > 0.f ? mostf(2.6f, r->sky * 1.6f) : 0.f)); }
    }
    for (size_t i = 0; i < p->mouths.n; i++) if (cavern_seat(p, add(p->mouths.p[i].at, v3(0.f, 0.f, 1.f))) == piece) TAKE(p->mouths.p[i].at, p->mouths.p[i].half + 6.f, 5.5f, p->mouths.p[i].high + 6.f);
#undef TAKE
    return any;
}
/// The points on the rim of a piece: a side of a triangle there has none beyond it.
static Flags rim_of(Mem *m, const Ids *index, size_t points) {
    Keyeds sides = {0}, spare = {0}; Flags o = {0};
    SIZED(m, o, points); FILL(o, 0);
    for (size_t c = 0; c < index->n; c++) { const uint32_t a = index->p[c], b = index->p[c - c % 3 + (c + 1) % 3]; PUSH(m, sides, (Keyed){(uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a), 0}); }
    sort_keyed(m, &sides, &spare, 1);
    for (size_t i = 0, j; i < sides.n; i = j) { for (j = i; j < sides.n && sides.p[j].key == sides.p[i].key;) j++; if (j - i == 1) { AT(o, sides.p[i].key >> 32) = 1; AT(o, (uint32_t)sides.p[i].key) = 1; } }
    return o;
}
Ids thin_checked(Mem *mem, Ids index, V3s at, Floats wears, Floats weights, Flags held, size_t aim, float error, uint32_t options);    // solid/in.h
/// Fewer triangles of those, no point of their rim moved: what lies beside it was thinned as if this were not there.
static void fewer(Mem *m, const V3s *at, const V3s *ways, const Ids *index, float a_metre, float error, Ids *out) {
    if (!index->n) return;
    double area = 0.;
    for (size_t c = 0; c < index->n; c += 3) area += (double)len(cross(sub(AT(*at, index->p[c + 1]), AT(*at, index->p[c])), sub(AT(*at, index->p[c + 2]), AT(*at, index->p[c])))) * 0.5;
    Floats wears = {0}, weights = {0};
    SIZED(m, wears, at->n * 3);
    for (size_t i = 0; i < at->n; i++) for (size_t k = 0; k < 3; k++) wears.p[i * 3 + k] = ways->p[i].c[k];
    for (int k = 0; k < 3; k++) PUSH(m, weights, 0.05f);
    enum { ABSOLUTE = 4 };
    const Ids kept = thin_checked(m, *index, *at, wears, weights, rim_of(m, index, at->n), place(area * (double)a_metre) * 3, error, ABSOLUTE);
    for (size_t i = 0; i < kept.n; i++) PUSH(m, *out, kept.p[i]);
}
/// The rock of one piece. Its triangles are those of the whole cave's skin whose middle is this piece's, so nothing is there twice and nothing is
/// missing; what is behind it is thinned to next to nothing, for nobody sees it: it keeps the sun out.
/// First as fine as it is: worked out once, and thinned for each distance.
typedef struct { const CavernPlan *p; size_t piece; } Whole_;
static Why whole_piece(Mem *to, const void *of, uint8_t level, const WorldNeeds *needs, Meshes *all) {
    const CavernPlan *p = ((const Whole_ *)of)->p; const size_t piece = ((const Whole_ *)of)->piece; const unsigned threads = needs->threads;
    (void)level;
    Mem own, *m = &own; V3 lo, hi; size_t n[3]; Rock r = {.cell = p->cell};
    if (!cavern_box(p, piece, &lo, &hi)) return "that piece of the cave has nothing in it";
    mem_open(m);
    const float cell = p->cell, pad = cell * 9.f;
    // All pieces are on one grid.
    for (int k = 0; k < 3; k++) { const float at = floorf((lo.c[k] - pad) / cell); n[k] = many_of((double)(ceilf((hi.c[k] + pad) / cell) - at)) + 1; lo.c[k] = at * cell; }
    if ((double)n[0] * (double)n[1] * (double)n[2] > 4e8) { mem_close(m); return "a piece of the cave is too large for how fine it is: a larger fine="; }
    sparse_whole(n);
    hi = v3(lo.c[0] + (float)n[0] * cell, lo.c[1] + (float)n[1] * cell, lo.c[2] + (float)n[2] * cell);
    r.near = cavern_near(m, p, lo, hi);
    Grid g = grid_filled(n, lo, cell, sparse_field(m, n, lo, cell, skin_at, &r, threads)); Net net = grid_net(m, &g, false, threads); Bends q = {.g = &g, .net = &net};
    // Rounded alike in every piece that has it.
    for (size_t i = 0; i < net.p.n; i++) for (int k = 0; k < 3; k++) net.p.p[i].c[k] = roundf(net.p.p[i].c[k] * 2048.f) / 2048.f;
    SIZED(m, q.edge, net.p.n); SIZED(m, q.low, net.p.n); SIZED(m, q.way, net.p.n);
    share(net.p.n, 256, threads, bent, &q);
    Ids kept = {0}, to_ = {0};
    Floats side = {0};
    CavernNear plain = r.near;
    plain.plain = true;
    for (size_t t = 0; t < net.tris.n; t++) {
        const uint32_t *v = net.tris.p[t].v; const V3 mid = mul(add(add(AT(net.p, v[0]), AT(net.p, v[1])), AT(net.p, v[2])), 1.f / 3.f);
        if (cavern_seat(p, mid) != piece) continue;
        bool shown = false;
        for (size_t k = 0; k < p->mouths.n && !shown; k++) shown = len(sub(mid, p->mouths.p[k].at)) < p->mouths.p[k].half + 8.f;
        for (size_t k = 0; k < p->rooms.n && !shown; k++) shown = p->rooms.p[k].sky > 0.f && mid.c[2] > p->rooms.p[k].at.c[2] + p->rooms.p[k].high + 1.f && hypotf(mid.c[0] - p->rooms.p[k].hole.c[0], mid.c[1] - p->rooms.p[k].hole.c[1]) < p->rooms.p[k].sky * 2.f + 2.f;
        if (!shown) shown = cavern_deep(&plain, mid) < SHELL * 0.62f;
        for (int k = 0; k < 3; k++) PUSH(m, kept, v[k]);
        PUSH(to, side, shown ? 1.f : -1.f);
    }
    if (!kept.n) { mem_close(m); return "that piece of the cave came to nothing"; }
    // Only the points that are left.
    SIZED(m, to_, net.p.n); FILL(to_, UINT32_MAX);
    V3s at = {0}, way = {0}; Tris tris = {0}; Floats edge = {0}, low = {0};
    for (size_t c = 0; c < kept.n; c++) {
        const uint32_t v = kept.p[c];
        if (AT(to_, v) == UINT32_MAX) { to_.p[v] = (uint32_t)at.n; PUSH(to, at, net.p.p[v]); PUSH(to, way, q.way.p[v]); PUSH(to, edge, q.edge.p[v]); PUSH(to, low, q.low.p[v]); }
        if (c % 3 == 2) { PUSH(to, tris, (Tri){{to_.p[kept.p[c - 2]], to_.p[kept.p[c - 1]], to_.p[v]}}); }
    }
    Mesh o = mesh_of_tris(to, at, tris);
    set_v3(to, &o, "normal", BY_POINT, way);
    set_f32(to, &o, SLAB_SKIN, BY_FACE, side);
    set_f32(to, &o, MARK "edge", BY_POINT, edge);
    set_f32(to, &o, MARK "low", BY_POINT, low);
    PUSH(to, *all, o);
    mem_close(m);
    return NULL;
}
static Why hewn(Mem *to, const RCave *c, const CavernPlan *p, uint8_t level, const WorldNeeds *needs, Mesh *out) {
    static const float SHARE[] = {1.f, 0.4f, 0.15f, 0.05f};
    Mem own, *m = &own; mem_open(m);
    Mesh fine; const Whole_ of = {p, c->piece}; const Text said = needs->kept ? recipe_debug(m, recipe_way_RCave(), c) : (Text){0}; const Why why = last_part(m, needs, said, 0, 0, whole_piece, &of, &fine);
    if (why) { Why w = wild_why(to, "%s", why); mem_close(m); return w; }
    const Floats *side = f32s(&fine, SLAB_SKIN), *edge = f32s(&fine, MARK "edge"), *low = f32s(&fine, MARK "low"); const V3s *way = v3s(&fine, "normal"); Ids near = {0}, back_ = {0}, kept = {0}, to_ = {0};
    if (!side || !edge || !low || !way) { mem_close(m); return "what is kept of the cave is not whole: empty the store, and it is worked out anew"; }
    for (size_t i = 0; i < fine.corners.n; i++) PUSH(m, *(AT(*side, i / 3) > 0.f ? &near : &back_), fine.corners.p[i]);
    const float much = SHARE[level < 3 ? level : 3];
    fewer(m, &fine.at, way, &near, 135.f * much, level ? 0.5f : 0.05f, &kept);
    const size_t face = kept.n / 3;
    fewer(m, &fine.at, way, &back_, 1.5f * much, 0.6f, &kept);
    if (!kept.n) { mem_close(m); return "that piece of the cave came to nothing"; }
    // Only the points that are left.
    SIZED(m, to_, fine.at.n); FILL(to_, UINT32_MAX);
    V3s at = {0}, up = {0}; Tris tris = {0}; Floats edges = {0}, lows = {0}, soft = {0}, sides = {0};
    for (size_t i = 0; i < kept.n; i++) {
        const uint32_t v = kept.p[i];
        if (AT(to_, v) == UINT32_MAX) { to_.p[v] = (uint32_t)at.n; PUSH(to, at, fine.at.p[v]); PUSH(to, up, AT(*way, v)); PUSH(to, edges, AT(*edge, v)); PUSH(to, lows, AT(*low, v)); }
        if (i % 3 == 2) { PUSH(to, tris, (Tri){{to_.p[kept.p[i - 2]], to_.p[kept.p[i - 1]], to_.p[v]}}); PUSH(to, soft, 1.f); PUSH(to, sides, i / 3 < face ? 1.f : -1.f); }
    }
    *out = mesh_of_tris(to, at, tris);
    set_v3(to, out, "normal", BY_POINT, up);
    set_f32(to, out, "soft", BY_FACE, soft);
    set_f32(to, out, SLAB_SKIN, BY_FACE, sides);
    set_f32(to, out, MARK "edge", BY_POINT, edges);
    set_f32(to, out, MARK "low", BY_POINT, lows);
    set_f32(to, out, "mark:own_r", BY_POINT, edges);
    set_f32(to, out, "mark:own_g", BY_POINT, lows);
    rock_bare(to, out);
    mem_close(m);
    return NULL;
}
const char *const cavern_mats[CAVERN_PARTS + 1] = {"Rock", "Dripstone", "Wood", "Iron", "Glass", "Lamp", "Water", NULL};
Why cavern_mesh(Mem *m, const RCave *c, uint8_t part, uint8_t level, const WorldNeeds *needs, Mesh *out) {
    const CavernPlan p = cavern_plan(m, c);
    if (recipe_is(c->what, "lantern")) { if (part < CAVERN_IRON || part > CAVERN_LAMP) return "there is no such part of a lantern"; *out = cavern_timber(m, &p, c, 0, part, level); return NULL; }
    if (c->piece >= p.seats.n) return "the cave has not so many pieces";
    if (part == CAVERN_ROCK) return hewn(m, c, &p, level, needs, out);
    if (part >= CAVERN_WOOD && part <= CAVERN_LAMP) *out = cavern_timber(m, &p, c, c->piece, part, level);
    else if (part == CAVERN_DRIP) *out = cavern_drip(m, &p, c, c->piece, level);
    else if (part == CAVERN_WATER) *out = cavern_water(m, &p, c, level);
    else return "there is no such part of a cave";
    return NULL;
}
