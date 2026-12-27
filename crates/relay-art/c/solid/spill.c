// Something wet let go on a thing: src/spill.rs in C.
#include "solid/in.h"

enum { SIDE = 144 };                    // cells a side of the ground it looks for its way out of a hollow in
static const float HOLLOW = 0.012f;     // shallower than this a hollow is a rough face's, not a bowl
typedef struct { V3 at, up; } Spot;
LIST(Spot, Spots);
typedef struct { Bvh of; float far; } On;
typedef struct { Mem *mem; V3s p; Tris t; Floats wet; } Skin;
static const V3 DOWN = {{0.f, 0.f, -1.f}};

static float share_of(uint32_t h) { return (float)h / (float)UINT32_MAX; }
static float sq(float x) { return x * x; }

/// What is there, and which way it faces: towards where it was looked at from.
static bool hit(const On *on, V3 o, V3 d, float far, Spot *out) {
    // Where two faces meet a look may slip between them: a second one goes by it, a hair aside.
    Hit a, b;
    bool x = bvh_ray(&on->of, o, d, far, &a), y = bvh_ray(&on->of, add(o, v3(1.3e-5f, -0.9e-5f, 0.7e-5f)), d, far, &b);
    if (!x && !y) return false;
    if (!x || (y && b.t < a.t - 1e-3f)) a = b;
    Tri3 t = AT(on->of.tris, a.tri);
    V3 n = unit(cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0])));
    *out = (Spot){add(o, mul(d, a.t)), dot(n, d) > 0.f ? mul(n, -1.f) : n};
    return true;
}
static bool under(const On *on, V3 p, Spot *out) { return hit(on, p, DOWN, on->far, out); }

static uint32_t put(Skin *s, V3 p, float wet) {
    PUSH(s->mem, s->p, p);
    PUSH(s->mem, s->wet, wet);
    return (uint32_t)s->p.n - 1;
}
/// Rings of points: the first point's place, and how far on the next ring's and the next in a ring are.
typedef struct { uint32_t first, ring, next; size_t rings, n; } Round;
/// A round body: from its top out over its rings, and shut from below.
static void rounded(Skin *s, uint32_t top, Round r, uint32_t foot) {
#define R(j, k) (r.first + (uint32_t)(j) * r.ring + (uint32_t)(k) * r.next)
    for (size_t k = 0; k < r.n; k++) {
        size_t l = (k + 1) % r.n, last = r.rings - 1;
        PUSH(s->mem, s->t, (Tri){{top, R(0, k), R(0, l)}});
        for (size_t j = 0; j < last; j++) {
            PUSH(s->mem, s->t, (Tri){{R(j, k), R(j + 1, k), R(j + 1, l)}});
            PUSH(s->mem, s->t, (Tri){{R(j, k), R(j + 1, l), R(j, l)}});
        }
        PUSH(s->mem, s->t, (Tri){{foot, R(last, l), R(last, k)}});
    }
#undef R
}
/// A body whose faces are those from `begins` on faces outward.
static void outward(Skin *s, size_t begins) {
    if (begins >= s->t.n) return;
    V3 o = AT(s->p, s->t.p[begins].v[0]);
    float room = -0.f;
    for (size_t i = begins; i < s->t.n; i++) {
        const uint32_t *v = s->t.p[i].v;
        room += dot(sub(AT(s->p, v[0]), o), cross(sub(AT(s->p, v[1]), o), sub(AT(s->p, v[2]), o)));
    }
    if (room < 0.f) for (size_t i = begins; i < s->t.n; i++) { uint32_t *v = s->t.p[i].v, x = v[1]; v[1] = v[2]; v[2] = x; }
}

/// What stands on a level place: round, but nowhere quite, and no further than the place goes.
static float pool_turn(uint32_t seed, uint32_t i) { return share_of(mixed(seed ^ mixed(i + 991))) * TAU32; }
static bool level_at(const On *on, V3 mid, float c, float s, float d, float *z) {
    Spot h;
    if (!hit(on, v3(mid.c[0] + c * d, mid.c[1] + s * d, mid.c[2] + 0.02f), DOWN, 0.04f, &h) || !(fabsf(h.at.c[2] - mid.c[2]) < 0.006f + d * 0.05f)) return false;
    *z = h.at.c[2];
    return true;
}
static void pool(const On *on, V3 mid, float r, uint32_t seed, Skin *skin) {
    // A drop is seen to be round with fewer.
    uint32_t around = r > 0.03f ? 40 : 12, deep = r > 0.03f ? 6 : 3;
    float high = withinf(r * 0.05f, 0.0004f, 0.0022f), turn[4];
    for (uint32_t i = 0; i < 4; i++) turn[i] = pool_turn(seed, i + 1);
    uint32_t top = put(skin, add(mid, v3(0.f, 0.f, high)), 1.f), foot = put(skin, add(mid, v3(0.f, 0.f, -0.001f)), 0.f), first = (uint32_t)skin->p.n;
    for (uint32_t k = 0; k < around; k++) {
        float t = (float)k / (float)around * TAU32, s = sinf(t), c = cosf(t), z = 0.f, reach = 0.f;
        float want = r * (1.f + 0.20f * sinf(2.f * t + turn[0]) + 0.15f * sinf(3.f * t + turn[1]) + 0.09f * sinf(5.f * t + turn[2]) + 0.05f * sinf(9.f * t + turn[3]));
        // Up to where the ground is no more, or stands up.
        for (int j = 1; j <= 16; j++) {
            float d = want * (float)j / 16.f;
            if (!level_at(on, mid, c, s, d, &z)) break;
            reach = d;
        }
        reach = mostf(reach, r * 0.02f);
        for (uint32_t j = 0; j < deep; j++) {
            float x = powf((float)(j + 1) / (float)deep, 0.7f), x2 = x * x, x4 = x2 * x2;
            if (!level_at(on, mid, c, s, reach * x, &z)) z = mid.c[2];
            // A skin that stands up at its edge as water does, and is dry there first.
            put(skin, v3(mid.c[0] + c * reach * x, mid.c[1] + s * reach * x, z + high * sqrtf(mostf(1.f - x2 * x4, 0.f)) - 0.0001f), x > 0.999f ? 0.f : leastf(1.25f * (1.f - x4), 1.f));
        }
        if (!level_at(on, mid, c, s, reach, &z)) z = mid.c[2];
        put(skin, v3(mid.c[0] + c * reach, mid.c[1] + s * reach, z - 0.001f), 0.f);
    }
    size_t begins = skin->t.n;
    rounded(skin, top, (Round){first, 1, deep + 1, deep + 1, around}, foot);
    outward(skin, begins);
}

/// The next cell to look at, the lowest first, and of two alike the one that is first.
typedef struct { int64_t z; uint32_t i; } Low;
LIST(Low, Lows);
static bool lower_of(Low a, Low b) { return a.z != b.z ? a.z < b.z : a.i < b.i; }
static void low_in(Mem *mem, Lows *h, Low x) {
    PUSH(mem, *h, x);
    size_t at = h->n - 1;
    for (; at && lower_of(x, h->p[(at - 1) / 2]); at = (at - 1) / 2) h->p[at] = h->p[(at - 1) / 2];
    h->p[at] = x;
}
static Low low_out(Lows *h) {
    Low top = AT(*h, 0), x = h->p[--h->n];
    size_t at = 0;
    for (size_t kid; (kid = at * 2 + 1) < h->n; at = kid) {
        if (kid + 1 < h->n && lower_of(h->p[kid + 1], h->p[kid])) kid++;
        if (!lower_of(h->p[kid], x)) break;
        h->p[at] = h->p[kid];
    }
    h->p[at] = x;
    return top;
}
static int64_t low_key(float z, float bed) { return whole((double)(mostf(z, bed - 1.f) * 1e6f)); }

typedef struct { const On *on; V3 bed; float cell; float *high; } Ground;
static void heights(void *of, size_t from, size_t to) {
    Ground *g = of;
    for (size_t i = from; i < to; i++) {
        Spot h;
        V3 o = v3(g->bed.c[0] + ((float)(i % SIDE) - (float)SIDE / 2.f + 0.5f) * g->cell, g->bed.c[1] + ((float)(i / SIDE) - (float)SIDE / 2.f + 0.5f) * g->cell, g->bed.c[2] + 1.f);
        g->high[i] = hit(g->on, o, DOWN, 2.f, &h) ? h.at.c[2] : -3.40282347e+38f;
    }
}
/// Fills the hollow a place is in up to its brim, and says where it leaves that, and which way. Nothing on what is flat.
static Spots filled(Mem *own, const On *on, V3 bed, float size, unsigned threads, Skin *skin) {
    enum { CELLS = SIDE * SIDE, RINGS = 5 };
    Spots none = {0}, leaves = {0};
    Floats high = {0};
    Flags seen_ = {0};
    Ids inside = {0};
    Lows heap = {0};
    SIZED(own, high, CELLS);
    SIZED(own, seen_, CELLS);
    float room = 0.10f, cell, level;
    // As wide as it has to be to hold the hollow, and no wider: its cells are to be fine.
    for (;;) {
        cell = 2.f * room / (float)SIDE;
        Ground g = {on, bed, cell, high.p};
        share(CELLS, SIDE, threads, heights, &g);
        // The way out whose highest place is lowest.
        uint32_t start = SIDE / 2 * SIDE + SIDE / 2;
        float low = high.p[start];
        level = low;
        memset(seen_.p, 0, CELLS);
        seen_.p[start] = 1;
        heap.n = inside.n = 0;
        low_in(own, &heap, (Low){low_key(low, bed.c[2]), start});
        bool out = false;
        while (heap.n) {
            uint32_t i = low_out(&heap).i;
            float z = AT(high, i);
            // Lower than what it had to go over: it is out of this hollow. One that is only the face's roughness fills, and it goes on from there.
            if (z < level - 0.004f && level > low + 0.004f) {
                if (level - low >= HOLLOW) { out = true; break; }
                if (z == -3.40282347e+38f) break;
                level = low = z;
                inside.n = 0;
            }
            low = leastf(low, z);
            level = mostf(level, z);
            PUSH(own, inside, i);
            uint32_t x = i % SIDE, y = i / SIDE;
            if (x == 0 || y == 0 || x + 1 == SIDE || y + 1 == SIDE) break;
            const uint32_t next[4] = {i - 1, i + 1, i - SIDE, i + SIDE};
            for (int k = 0; k < 4; k++) if (!AT(seen_, next[k])) { seen_.p[next[k]] = 1; low_in(own, &heap, (Low){low_key(high.p[next[k]], bed.c[2]), next[k]}); }
        }
        if (out) break;
        if (!(room < size)) return none;
        room *= 1.6f;
    }
    float lowest = 3.40282347e+38f;
    for (size_t i = 0; i < inside.n; i++) lowest = leastf(lowest, high.p[inside.p[i]]);
    float deep = level - lowest;
    if (deep < HOLLOW) return none;
    // As far as it stands under the brim, and into the wall by a cell, so that no gap is seen.
    float top = level - withinf(deep * 0.05f, 0.0006f, 0.004f);
    Flags wet = flags(own, CELLS);
    size_t many = 0;
    for (size_t i = 0; i < inside.n; i++) if (high.p[inside.p[i]] < top && !wet.p[inside.p[i]]) { wet.p[inside.p[i]] = 1; many++; }
    // Its brim, where that is lowest: a place on it and which way is out.
    V2 mid = {{0.f, 0.f}};
    for (size_t i = 0; i < CELLS; i++) if (wet.p[i]) {
        mid.c[0] = mid.c[0] + (bed.c[0] + ((float)(i % SIDE) - (float)SIDE / 2.f) * cell) / (float)many;
        mid.c[1] = mid.c[1] + (bed.c[1] + ((float)(i / SIDE) - (float)SIDE / 2.f) * cell) / (float)many;
    }
    Spots brim = {0};
    for (int k = 0; k < 180; k++) {
        float t = (float)k / 180.f * TAU32, s = sinf(t), c = cosf(t);
        // Outward from its middle: the last of it that is under the brim, and the highest just past that.
        int j = SIDE - 1;
        for (; j >= 0; j--) {
            float r = (float)j * cell, x = (mid.c[0] + c * r - bed.c[0]) / cell + (float)SIDE / 2.f, y = (mid.c[1] + s * r - bed.c[1]) / cell + (float)SIDE / 2.f;
            if (x >= 0.f && y >= 0.f && x < (float)SIDE && y < (float)SIDE && AT(wet, (size_t)y * SIDE + (size_t)x)) break;
        }
        if (j < 0) continue;
        float r = (float)j * cell + cell * 1.5f;
        Spot q;
        if (hit(on, v3(mid.c[0] + c * r, mid.c[1] + s * r, level + 0.5f), DOWN, 0.6f, &q)) PUSH(own, brim, (Spot){q.at, v3(c, s, 0.f)});
    }
    // Its face: from its middle out to where it goes into the wall.
    size_t begins = skin->t.n;
    if (brim.n > 24) {
        uint32_t middle = put(skin, v3(mid.c[0], mid.c[1], top), 1.f), foot = put(skin, v3(mid.c[0], mid.c[1], top - 0.002f), 0.f), first = (uint32_t)skin->p.n;
        for (int j = 1; j <= RINGS + 1; j++) for (size_t i = 0; i < brim.n; i++) {
            float k = j > RINGS ? 1.f : powf((float)j / (float)RINGS, 0.6f);
            V2 o = {{brim.p[i].at.c[0] - mid.c[0], brim.p[i].at.c[1] - mid.c[1]}};
            put(skin, v3(mid.c[0] + o.c[0] * k, mid.c[1] + o.c[1] * k, j <= RINGS ? top : top - 0.002f), j >= RINGS ? 0.12f : 1.f);
        }
        rounded(skin, middle, (Round){first, (uint32_t)brim.n, 1, RINGS + 1, brim.n}, foot);
        outward(skin, begins);
    }
    float least_ = 3.40282347e+38f;
    for (size_t i = 0; i < brim.n; i++) least_ = leastf(least_, brim.p[i].at.c[2]);
    // By the lowest places first, and by others nearly as low, for it stands a little over its brim.
    for (size_t i = 0; i < brim.n; i++) if (brim.p[i].at.c[2] < least_ + 0.010f) PUSH(own, leaves, brim.p[i]);
    return leaves;
}

/// Which way what stands on a level place gets off it soonest, not far from the way it leaves: it fills what small hollows there are and goes on.
static V3 soonest(const On *on, V3 from, V3 out, float far) {
    V3 best = out;
    float least_ = 0.f;
    bool any = false;
    for (int k = -7; k <= 7; k++) {
        float t = (float)k * 0.2f, s = sinf(t), c = cosf(t);
        V3 w = v3(out.c[0] * c - out.c[1] * s, out.c[0] * s + out.c[1] * c, 0.f);
        for (int j = 1; j <= 48; j++) {
            float d = (float)j / 48.f * far;
            Spot h;
            if (hit(on, add(from, add(mul(w, d), v3(0.f, 0.f, 0.05f))), DOWN, 0.09f, &h)) continue;
            d = d * (1.f + 0.05f * (float)(k < 0 ? -k : k));
            if (!any || rank(d) < rank(least_)) { any = true; least_ = d; best = w; }
            break;
        }
    }
    return best;
}

static float own_share(uint32_t seed, uint32_t i) { return share_of(mixed(seed ^ i * 0x9e3779b9u)); }
static float ends_in(float x) { return sqrtf(1.f - sq(1.f - withinf(x, 0.f, 1.f))); }
/// One run: down, by the steepest way there is, wandering a little; and on from where it falls, as far as there is of it.
static void run(const On *on, V3 from, V3 out, float wide_, float length, float pools, uint32_t seed, Skin *skin) {
    float step = withinf(wide_ * 0.34f, 0.0025f, 0.014f);
    Spot now;
    if (!hit(on, add(from, v3(0.f, 0.f, 0.01f)), DOWN, 0.05f, &now)) return;
    V3 goal = soonest(on, now.at, out, leastf(length, 3.f)), way = out;
    float gone = 0.f;
    Mem own;
    mem_open(&own);
    Spots line = {0}, was = {0};
    PUSH(&own, line, now);
    Spot end = {0};
    bool ends = false;
    while (gone < length && line.n < 6000) {
        V3 p = now.at, n = now.up;
        float k = gone / wide_;
        V3 down = sub(DOWN, mul(n, -n.c[2]));
        float steep = len(down);
        V3 side = cross(n, way);
        float sway = 0.30f * (sinf(k * 0.55f + own_share(seed, 1) * 9.f) + 0.6f * sinf(k * 1.27f + own_share(seed, 2) * 9.f));
        // On what is level it goes where it gets off it, whatever small hollows lie there: they fill.
        float level = withinf((n.c[2] - 0.80f) / 0.12f, 0.f, 1.f);
        V3 pull = add(mul(down, (1.f - level) / mostf(steep, 1e-3f)), mul(goal, level));
        V3 d = add(add(mul(way, 0.75f), mul(pull, 0.25f + 0.5f * steep * (1.f - level))), mul(side, sway * 0.35f * (0.3f + steep)));
        d = unit(sub(d, mul(n, dot(d, n))));
        float lift = step * 1.5f;
        V3 above = add(p, mul(n, lift)), ahead_ = add(above, mul(d, step));
        Spot next;
        // On along it; round an edge, back at what is under it; or off it, and down.
        if (!hit(on, above, d, step * 1.2f, &next) && !hit(on, ahead_, mul(n, -1.f), lift + step * 1.2f, &next)
            && !hit(on, add(ahead_, mul(n, -lift - step * 1.5f)), mul(d, -1.f), step * 2.5f, &next)) {
            ends = under(on, add(p, add(mul(d, step * 1.5f), v3(0.f, 0.f, -step))), &end);
            break;
        }
        V3 q = next.at, m = next.up;
        // What turns up again has run into a corner.
        if (q.c[2] > p.c[2] + step * (level > 0.f ? 1.1f : 0.7f) || len(sub(q, p)) < step * 0.05f) { ends = true; end = now; break; }
        if (m.c[2] < -0.35f) { ends = under(on, add(q, v3(0.f, 0.f, -step)), &end); break; }
        way = unit(sub(d, mul(m, dot(d, m))));
        gone += len(sub(q, p)) * (n.c[2] > 0.95f && gone > wide_ * 4.f ? 1.4f : 1.f);
        now = next;
        PUSH(&own, line, now);
    }
    if (line.n < 6) { mem_close(&own); return; }
    // Its ways are smoothed, for it is one body, and its faces too.
    SIZED(&own, was, line.n);
    for (int k = 0; k < 4; k++) {
        copy(was.p, line.p, line.n * sizeof *line.p);
        for (size_t i = 1; i + 1 < line.n; i++) {
            line.p[i].at = add(mul(was.p[i].at, 0.5f), mul(add(was.p[i - 1].at, was.p[i + 1].at), 0.25f));
            line.p[i].up = unit(add(was.p[i].up, mul(add(was.p[i - 1].up, was.p[i + 1].up), 0.75f)));
        }
    }
    enum { ACROSS = 6, M = ACROSS + 1 };
    size_t last = line.n - 1;
    bool flat_end = line.p[last].up.c[2] > 0.9f || ends;
    uint32_t first = (uint32_t)skin->p.n;
    for (size_t i = 0; i <= last; i++) {
        V3 p = line.p[i].at, n = line.p[i].up;
        float k = (float)i / (float)last;
        V3 t = unit(sub(line.p[i < last ? i + 1 : last].at, line.p[i ? i - 1 : 0].at)), b = unit(cross(n, t));
        float on_way = (float)i * step / wide_;
        // Wider here and there, thin in its middle where it ran off, and a heavy drop at its end where it dried on its way.
        float w = wide_ * 0.5f * (0.72f - 0.30f * k + 0.16f * sinf(on_way * 0.9f + own_share(seed, 3) * 9.f) + 0.10f * sinf(on_way * 2.3f + own_share(seed, 4) * 9.f));
        float tail = (float)(last - i) * step, drop = flat_end ? 0.f : expf(-sq((tail - wide_ * 0.55f) / (wide_ * 0.5f)));
        w += wide_ * 0.30f * drop;
        w *= ends_in((float)i * step / (wide_ * 0.6f)) * (flat_end ? 1.f : ends_in(tail / (wide_ * 0.55f)));
        w = mostf(w, wide_ * 0.01f);
        float h = withinf(wide_ * 0.075f, 0.0004f, 0.003f) * (0.8f + 1.4f * drop) * leastf(w / (wide_ * 0.4f), 1.2f);
        for (int j = 0; j < ACROSS; j++) {
            float x = (float)j / (float)(ACROSS - 1) * 2.f - 1.f;
            V3 foot = add(p, mul(b, x * w));
            Spot q;
            if (hit(on, add(foot, mul(n, wide_)), mul(n, -1.f), wide_ * 2.f, &q)) foot = q.at;
            float over = h * powf(mostf(1.f - x * x, 0.f), 0.6f);
            put(skin, add(foot, mul(n, over - 0.0002f)), powf(1.f - fabsf(x), 0.6f) * (0.55f + 0.45f * mostf(1.f - k, drop)));
        }
        put(skin, add(p, mul(n, -0.0012f)), 0.f);
    }
    size_t begins = skin->t.n;
#define R(i, j) (first + (uint32_t)(i) * M + (uint32_t)(j))
    for (size_t i = 0; i < last; i++) for (size_t j = 0; j < M; j++) {
        size_t l = (j + 1) % M;
        PUSH(skin->mem, skin->t, (Tri){{R(i, j), R(i, l), R(i + 1, l)}});
        PUSH(skin->mem, skin->t, (Tri){{R(i, j), R(i + 1, l), R(i + 1, j)}});
    }
    for (size_t j = 1; j < M - 1; j++) {
        PUSH(skin->mem, skin->t, (Tri){{R(0, 0), R(0, j + 1), R(0, j)}});
        PUSH(skin->mem, skin->t, (Tri){{R(last, 0), R(last, j), R(last, j + 1)}});
    }
#undef R
    outward(skin, begins);
    Spot foot = line.p[last];
    mem_close(&own);
    if (!(pools > 0.f)) return;
    if (!ends && !(foot.up.c[2] > 0.9f)) return;
    Spot at = ends ? end : foot;
    if (!(at.up.c[2] > 0.6f)) return;
    V3 q = at.at;
    pool(on, q, wide_ * pools * (1.1f + 1.3f * own_share(seed, 9)), seed, skin);
    float left = length - gone;
    V3 on_ = v3(way.c[0], way.c[1], 0.f);
    if (ends && left > wide_ * 8.f && q.c[2] < foot.at.c[2] - wide_) run(on, q, len(on_) > 0.05f ? unit(on_) : goal, wide_ * 0.85f, left * 0.8f, pools, mixed(seed), skin);
    // And drops round where it falls.
    for (uint32_t i = 0, n = u32_of((double)(3.f + 5.f * own_share(seed, 8))); i < n; i++) {
        float t = TAU32 * own_share(seed, 20 + i), s = sinf(t), c = cosf(t), r = wide_ * pools * (2.2f + 3.5f * own_share(seed, 40 + i));
        Spot p;
        if (hit(on, add(q, v3(c * r, s * r, 0.02f)), DOWN, 0.04f, &p) && p.up.c[2] > 0.9f) pool(on, p.at, wide_ * (0.10f + 0.22f * sq(own_share(seed, 60 + i))), seed ^ i, skin);
    }
}

static Why spilled(Mem *mem, Mem *own, const Mesh *thing, const Spill *a, unsigned threads, Mesh *out) {
    // Whatever its faces are, it is looked at in triangles.
    Mesh m = mesh_triangulate(own, thing);
    Box3 box;
    if (!mesh_box(&m, &box)) return "spill() needs something to lie on";
    On on = {solid_tree(own, &m, threads), box.hi.c[2] - box.lo.c[2] + 10.f};
    float w0 = (float)a->wide;
    V3 at = v3((float)a->at.c[0], (float)a->at.c[1], (float)a->at.c[2]);
#define U(i, k) share_of(mixed((i) ^ mixed(a->seed ^ (k) * 0x9e3779b9u)))
    Spot bed;
    if (!under(&on, add(at, v3(0.f, 0.f, 1e-3f)), &bed)) return "spill() is let go over nothing: say `at`, a place over what it falls on";
    Skin skin = {.mem = own};
    Spots leaves = filled(own, &on, bed.at, mostf(box.hi.c[0] - box.lo.c[0], box.hi.c[1] - box.lo.c[1]), threads, &skin);
    for (uint32_t i = 0; i < a->runs; i++) {
        // Out where the brim is lowest; all round when it stands in nothing.
        Spot from;
        if (!leaves.n) {
            float t = TAU32 * ((float)i + 0.7f * U(i, 1u)) / (float)a->runs, s = sinf(t), c = cosf(t);
            from = (Spot){add(bed.at, v3(c * w0, s * w0, 0.f)), v3(c, s, 0.f)};
        } else from = AT(leaves, place((double)(((float)i + U(i, 1u)) / (float)a->runs * (float)leaves.n)) % leaves.n);
        float w = w0 * (i == 0 ? 1.f : 0.35f + 0.5f * U(i, 2u)), length = (float)a->length * (i == 0 ? 1.f : 0.25f + 0.7f * U(i, 3u));
        run(&on, from.at, from.up, w, length, (float)a->pool * (w / w0), a->seed ^ mixed(i + 77), &skin);
    }
#undef U
    if ((a->runs == 0 && !skin.t.n) || (a->runs > 0 && !leaves.n && a->pool > 0.)) pool(&on, bed.at, (float)a->pool * w0 * 2.6f, a->seed, &skin);
    if (!skin.t.n) return "spill() found nothing to lie on";
    *out = mesh_of_tris(mem, skin.p, skin.t);
    set_f32(mem, out, "mark:wet", BY_POINT, skin.wet);
    return NULL;
}
Why solid_spill(Mem *mem, const Mesh *on, const Spill *how, unsigned threads, Mesh *out) {
    Mem own;
    mem_open(&own);
    Why bad = spilled(mem, &own, on, how, threads, out);
    mem_close(&own);
    return bad;
}
