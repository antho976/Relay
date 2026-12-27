// What a stuff's skin is like: src/sculpt/skin.rs in C. Sizes are metres, and nothing here is finer than the net can hold.
#include "solid/in.h"
#include "tex/noise.h"

static const Wrap FREE = {{0, 0, 0}};
static float soft_at(V3 p, float size, uint32_t seed) { return noise_smooth(mul(p, 1.f / size), seed, FREE); }
typedef struct { float d, e; uint32_t own; } Celled;
static Celled celled(V3 p, uint32_t seed) {
    Celled c;
    noise_cells((V3s){&p, 1, 1}, seed, FREE, (Floats){&c.d, 1, 1}, (Floats){&c.e, 1, 1}, (Numbers){&c.own, 1, 1});
    return c;
}
#define step_of grid_smoothstep
/// Over itself, down to what the net can hold; about -1 to 1.
static float layered(V3 p, float size, uint32_t octaves, uint32_t seed, float cell) {
    float s = 0.f, all = 0.f, by = 1.f;
    for (uint32_t i = 0; i < octaves; i++) {
        if (i > 0 && size < cell * 3.f) break;
        s += by * soft_at(p, size, seed + i * 131);
        all += by;
        by *= 0.55f;
        size *= 0.5f;
    }
    return s / all * 1.5f;
}

/// A place: where, which way it faces, and whether it is broken.
typedef struct { V3 p, n; float broken; } Spot;
/// Out by so much, how low it lies, and how rubbed it is.
typedef struct { float out, low, rub; } Moved3;

static Moved3 tooled(const Touch *s, const Spot *a, float cell) {
    float deep = s->deep, wide_ = s->size;
    uint32_t seed = s->seed, k = 0;
    for (uint32_t i = 1; i < 3; i++) if (rank(fabsf(a->n.c[i])) >= rank(fabsf(a->n.c[k]))) k = i;
    float flat = step_of(0.93f, 0.985f, fabsf(a->n.c[k])) * (1.f - a->broken);
    if (flat <= 0.f) return (Moved3){0.f, 0.f, 0.f};
    V3 p = a->p;
    float turn = 0.75f + 0.5f * noise_unit(noise_hash((int32_t)k, a->n.c[k] > 0.f, 3, seed));
    float u = p.c[(k + 1) % 3], v = p.c[(k + 2) % 3], across = u * cosf(turn) + v * sinf(turn), along = v * cosf(turn) - u * sinf(turn);
    float x = across / wide_ + 0.5f * soft_at(p, wide_ * 6.f, seed + 1) + 0.12f * soft_at(p, wide_ * 1.3f, seed + 2), row = floorf(x);
    float y = along / (wide_ * 5.5f) + 7.f * noise_unit(noise_hash(to_i32(row), 1, (int32_t)k, seed)) + 0.25f * soft_at(p, wide_ * 4.f, seed + 3);
    float blow = noise_unit(noise_hash(to_i32(row), to_i32(floorf(y)), (int32_t)k, seed + 4));
    // Each blow digs in and lifts out; its floor is round, its ridges sharp.
    float f = x - row, g = y - floorf(y);
    float dig = powf(4.f * f * (1.f - f), 0.8f) * step_of(0.f, 0.12f, g) * step_of(1.f, 0.45f, g) * (0.35f + 0.65f * blow);
    float left = step_of(-0.42f, 0.2f, layered(p, wide_ * 16.f, 3, seed + 5, cell)) * flat;
    return (Moved3){-deep * dig * left, dig * left * 0.55f, 0.f};
}
static float pit(V3 p, float size, uint32_t seed, float often, float bend, float cell) {
    if (size < cell * 3.f) return 0.f;
    Celled c = celled(mul(p, 1.f / size), seed);
    if (noise_unit(c.own) > often) return 0.f;
    float r = 0.2f + 0.26f * noise_unit(c.own * 0x9e3779b9u);
    return step_of(r, r * 0.25f, c.d + bend) * (0.4f + 0.6f * r / 0.46f);
}
static Moved3 eaten(const Touch *f, V3 p, float cell) {
    // Ragged: its fine layers are nearly as strong as its large ones.
    float s = 0.f, all = 0.f, by = 1.f, w = f->size, deep = f->deep, share_ = f->share;
    for (uint32_t i = 0; i < 6; i++) {
        if (w < cell * 2.5f) break;
        s += by * soft_at(p, w, f->seed + i * 131);
        all += by * by;
        by *= 0.8f;
        w *= 0.47f;
    }
    float gone = step_of(0.52f - share_ * 0.8f, 0.72f - share_ * 0.8f, s / sqrtf(mostf(all, 1e-6f)) + 0.4f * soft_at(p, f->size * 4.f, f->seed + 9));
    return (Moved3){-deep * gone * (0.7f + 0.5f * soft_at(p, mostf(f->size * 0.12f, cell * 3.f), f->seed + 5)), gone * 0.8f, 0.f};
}
static Moved3 cracked(const Touch *f, const Spot *a, float cell) {
    V3 p = a->p, q = p, w = mul(q, 1.f / f->size);
    float size = f->size, deep = f->deep;
    uint32_t seed = f->seed;
    bool grain = f->grain >= 0;
    size_t g = grain && f->grain < 3 ? (size_t)f->grain : 0;
    if (grain) { q.c[g] *= 0.09f; w = mul(q, 1.f / size); }
    // Bent far, then jagged.
    float by = grain ? 0.09f : 0.17f;
    for (uint32_t k = 0; k < 3; k++) w.c[k] += by * soft_at(q, size * 0.6f, seed + 20 + k) + by * 0.42f * soft_at(q, size * 0.16f, seed + 30 + k) + by * 0.2f * soft_at(q, mostf(size * 0.05f, cell * 3.f), seed + 40 + k);
    Celled c = celled(w, seed);
    float open = soft_at(q, size * 1.15f, seed + 50) * 0.9f + f->share - 0.5f + 0.1f * soft_at(q, size * 0.3f, seed + 51);
    if (grain && f->ended) {
        float lo = f->ends[0], hi = f->ends[1], off = mostf(leastf(p.c[g] - lo, hi - p.c[g]), 0.f) / mostf(hi - lo, 1e-6f);
        open += 0.45f * mostf(1.f - off * 5.f, 0.f);
        // Across its end only the few that run in from the sides.
        open -= 0.25f * step_of(0.6f, 0.9f, fabsf(a->n.c[g]));
    }
    open = step_of(0.f, 0.32f, open);
    if (open <= 0.f) return (Moved3){0.f, 0.f, 0.f};
    float half = mostf(deep * 0.42f * (0.35f + 0.65f * open), cell * 1.25f) / size, off = (c.e - c.d) / (2.f * half);
    // Its lips are a little worn.
    float line = mostf(1.f - off, 0.f) * open, lip = step_of(6.f, 1.f, off) * open;
    return (Moved3){-deep * line - deep * 0.09f * lip, leastf(line * 1.8f + lip * 0.25f, 1.f), 0.f};
}
static Moved3 grained(const Touch *f, const Spot *a, float cell) {
    size_t axis = f->grain >= 0 && f->grain < 3 ? (size_t)f->grain : 0;
    uint32_t seed = f->seed;
    float deep = f->deep, end = step_of(0.5f, 0.85f, fabsf(a->n.c[axis]));
    V3 q = a->p, wave;
    q.c[axis] *= 0.045f;
    // Rings cut lengthwise, and the fibres in them.
    for (uint32_t k = 0; k < 3; k++) wave.c[k] = q.c[k] + 0.012f * soft_at(q, 0.05f, seed + 1 + k);
    float ring = 1.f - fabsf(layered(wave, mostf(0.021f, cell * 5.f), 2, seed + 4, cell)) * 1.7f, fibre = layered(q, mostf(0.008f, cell * 3.f), 3, seed + 5, cell);
    float h = 0.75f * mostf(ring, -0.6f) + 0.55f * fibre;
    return (Moved3){deep * h * (1.f - 0.7f * end) - deep * 0.5f, step_of(0.15f, -0.75f, h) * 0.6f * (1.f - end), 0.f};
}
static Moved3 stuffed(const Touch *s, const Spot *a, float cell) {
    V3 p = a->p;
    float size = s->size, deep = s->deep;
    uint32_t seed = s->seed;
    switch (s->is) {
        case TOUCH_LUMPS: return (Moved3){deep * (0.75f * layered(p, size, 3, seed, cell) + 0.35f * layered(p, size * 0.22f, 3, seed + 7, cell)), 0.f, 0.f};
        case TOUCH_TOOLED: return tooled(s, a, cell);
        case TOUCH_PITS: {
            float near = step_of(-0.35f, 0.35f, soft_at(p, size * 7.f, seed + 9));
            if (near * s->share <= 0.f) break;
            float bend = 0.16f * soft_at(p, size * 0.42f, seed + 3), often = s->share * near;
            float d = mostf(pit(p, size, seed, often, bend, cell), 0.55f * pit(p, size * 0.47f, seed + 1, often, bend, cell));
            return (Moved3){-deep * d, leastf(d * 1.3f, 1.f), 0.f};
        }
        case TOUCH_EATEN: return eaten(s, p, cell);
        case TOUCH_DENTS: {
            Celled c = celled(mul(p, 1.f / size), seed);
            if (noise_unit(c.own) > s->share) break;
            float r = 0.24f + 0.24f * noise_unit(c.own * 0x9e3779b9u), dent = step_of(r, 0.f, c.d + 0.05f * soft_at(p, size * 0.4f, seed + 2));
            return (Moved3){-deep * dent, dent * 0.25f, 0.f};
        }
        case TOUCH_CRACKS: return cracked(s, a, cell);
        case TOUCH_GRAIN: return grained(s, a, cell);
        case TOUCH_RAW: return (Moved3){a->broken * deep * (0.7f * layered(p, size, 4, 171, cell) + 0.5f * (1.f - 2.f * fabsf(layered(p, size * 2.2f, 2, 172, cell)))), 0.f, 0.f};
        case TOUCH_NICKS: break;
    }
    return (Moved3){0.f, 0.f, 0.f};
}

/// Edges that point about the same way, of 27: the nearest of each may move a place.
enum { WAYS = 27 };
typedef struct { Bvh tree; Sharps of; } Edged;
/// A sharp edge near a place: how far, where on it, how sharp (0 to 1), and which way it points.
typedef struct { float off, keen, by, deep; V3 on, way; } EdgeNear;
typedef struct { const Net *n; V3s ways; Touches of; const Touch *nick; Edged edge[WAYS]; size_t edges; const Floats *broken; float reach, cell; Moves *to; } Going;

/// Bites out of the edges near a place: which way and how far it goes with them, and how rubbed it is.
/// A point beside an edge goes with it: moved the way it faces alone, the edge would pass it by and fold.
static V3 nicked(EdgeNear *near, size_t n, V3 p, const Touch *f, float cell, float *rubbed) {
    float size = f->size, wide_ = mostf(size * 0.55f, cell * 3.f), rub = 0.f;
    uint32_t seed = f->seed;
    for (size_t i = 0; i < n; i++) {
        EdgeNear *e = &near[i];
        e->by = mostf(1.f - e->off / (wide_ * 1.4f), 0.f);
        // By where on the edge it is, so that a bite goes through it from one side to the other.
        float hit = step_of(0.2f, 0.42f, soft_at(e->on, size * 0.55f, seed) + 0.25f * soft_at(e->on, size * 3.f, seed + 4)) * e->keen;
        float wavy = 0.5f + 0.5f * layered(p, size * 2.5f, 2, seed + 1, cell);
        rub = mostf(mostf(rub, step_of(wide_ * (0.7f + 1.4f * wavy), wide_ * 0.25f, e->off) * step_of(-0.5f, 0.4f, layered(p, size * 5.f, 3, seed + 2, cell))), hit * e->by);
        e->deep = f->deep * hit + f->soft * e->by * (0.4f + 1.2f * wavy);
    }
    // Edges that point the same way count once, and those of a thin side together.
    V3 back = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < n; i++) {
        const EdgeNear *e = &near[i];
        float like = -0.f;
        for (size_t k = 0; k < n; k++) like += near[k].by * mostf(dot(e->way, near[k].way), 0.f);
        if (!(e->by <= 0.f)) back = add(back, mul(e->way, -e->deep * e->by * e->by / mostf(like, 1e-6f)));
    }
    *rubbed = leastf(rub, 1.f);
    return back;
}
static void going(void *of, size_t from, size_t to) {
    const Going *w = of;
    for (size_t v = from; v < to; v++) {
        Spot at = {AT(w->n->p, v), AT(w->ways, v), w->broken ? AT(*w->broken, v) : 0.f};
        Moved3 s = {0.f, 0.f, 0.f};
        for (size_t k = 0; k < w->of.n; k++) {
            Moved3 g = stuffed(&w->of.p[k], &at, w->cell);
            s = (Moved3){s.out + g.out, mostf(s.low, g.low), mostf(s.rub, g.rub)};
        }
        if (w->nick) {
            EdgeNear near[WAYS];
            size_t n = 0;
            for (size_t k = 0; k < w->edges; k++) {
                Near h;
                if (!bvh_nearest(&w->edge[k].tree, at.p, w->reach, &h)) continue;
                const Sharp *e = &AT(w->edge[k].of, h.tri);
                near[n++] = (EdgeNear){.off = h.d, .on = h.at, .keen = withinf((1.f - dot(e->n[0], e->n[1])) * 1.1f, 0.f, 1.f), .way = unit(add(e->n[0], e->n[1]))};
            }
            V3 back = v3(0.f, 0.f, 0.f);
            if (n) {
                float rub;
                back = nicked(near, n, at.p, w->nick, w->cell, &rub);
                s.rub = mostf(s.rub, rub);
            }
            AT(w->to->back, v) = back;
        }
        AT(w->to->out, v) = s.out;
        AT(w->to->low, v) = s.low;
        AT(w->to->edge, v) = s.rub;
    }
}
Moves sculpt_moves(Mem *mem, const Net *n, V3s ways, Touches of, Sharps sharp, float cell, unsigned threads) {
    Moves o = {0};
    Mem own;
    mem_open(&own);
    Going w = {.n = n, .ways = ways, .of = of, .broken = net_mark(n, "broken"), .cell = cell, .to = &o};
    for (size_t k = 0; k < of.n && !w.nick; k++) if (of.p[k].is == TOUCH_NICKS && sharp.n) w.nick = &of.p[k];
    if (w.nick) {
        Sharps by[WAYS] = {0};
        for (size_t s = 0; s < sharp.n; s++) {
            V3 way = unit(add(sharp.p[s].n[0], sharp.p[s].n[1]));
            int at = 0;
            for (int k = 0; k < 3; k++) { float x = roundf(way.c[k] * 1.4f); at = at * 3 + (x > 0.f ? 2 : x < 0.f ? 0 : 1); }
            PUSH(&own, SPOT(by, at), sharp.p[s]);
        }
        for (int k = 0; k < WAYS; k++) if (by[k].n) {
            Tri3s t = {0};
            for (size_t s = 0; s < by[k].n; s++) PUSH(&own, t, (Tri3){{by[k].p[s].ends[0], by[k].p[s].ends[1], by[k].p[s].ends[1]}});
            w.edge[w.edges++] = (Edged){bvh_new(&own, t, threads), by[k]};
        }
        w.reach = mostf(w.nick->size * 0.55f, cell * 3.f) * 2.2f;
        SIZED(mem, o.back, n->p.n);
    }
    SIZED(mem, o.out, n->p.n);
    SIZED(mem, o.low, n->p.n);
    SIZED(mem, o.edge, n->p.n);
    share(n->p.n, 256, threads, going, &w);
    mem_close(&own);
    return o;
}
