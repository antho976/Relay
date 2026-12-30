// Sculpting, the whole of it: src/sculpt/mod.rs.
#include "solid/in.h"
#include "tex/noise.h"

/// Whether a shape's skin is a sculpted one, too fine for a game as it is.
bool sculpt_is_fine(const Shape *s, const Makers *by) {
    if (s->is == SHAPE_SCULPT) return true;
    if (s->is == SHAPE_MODEL) return by->fine && by->fine(by->of, s);
    if (s->is == SHAPE_MIX) for (size_t i = 0; i < s->mix.with.n; i++) if (sculpt_is_fine(&AT(s->mix.with, i), by)) return true;
    return s->is >= SHAPE_MIX && s->is <= SHAPE_BURST && s->is != SHAPE_FEWER && sculpt_is_fine(s->of, by);
}
/// How many triangles a stone wants which nobody asked a number of.
static uint32_t usual(const Shape *s, const Makers *by) {
    while (s->is == SHAPE_MOVED) s = s->of;
    return s->is == SHAPE_MODEL && by->usual ? by->usual(by->of, s) : 0;
}
bool sculpt_said(const Shape *s) {
    while (s->is == SHAPE_MOVED) s = s->of;
    return s->is == SHAPE_FEWER && s->fewer.tris > 0;
}
bool sculpt_fine(Mem *mem, const Shape *s, const Makers *by, Shape *out, uint32_t *tris) {
    if (sculpt_is_fine(s, by)) { *out = *s; *tris = usual(s, by); return true; }
    if (s->is == SHAPE_FEWER && s->fewer.tris) {
        // What is laid in rows has all its own form baked onto them, sculpted or not.
        if (!sculpt_fine(mem, s->of, by, out, tris)) { if (!s->fewer.rows) return false; *out = *s->of; }
        *tris = s->fewer.tris;
        return true;
    }
    Shape in;
    if (s->is != SHAPE_MOVED || !sculpt_fine(mem, s->of, by, &in, tris)) return false;
    typedef struct { Shape *p; size_t n, cap; } One;
    One one = {0};
    PUSH(mem, one, in);
    *out = *s;
    out->of = one.p;
    return true;
}
const ShapeRows *sculpt_rows(const Shape *s, Xf *lies) {
    *lies = xf_none();
    while (s->is == SHAPE_MOVED) { *lies = xf_after(lies, &s->moved); s = s->of; }
    return s->is == SHAPE_FEWER && s->fewer.tris ? s->fewer.rows : NULL;
}
Shape sculpt_shared(Mem *mem, const Shape *s, uint32_t by) {
    Shape o = *s;
    Shapes of = {0};
    if (s->is >= SHAPE_MIX && s->is <= SHAPE_BURST) {
        Shape in = sculpt_shared(mem, s->of, by);
        PUSH(mem, of, in);
        o.of = of.p;
    }
    if (s->is == SHAPE_MIX) {
        Shapes with = {0};
        for (size_t i = 0; i < s->mix.with.n; i++) { Shape in = sculpt_shared(mem, &AT(s->mix.with, i), by); PUSH(mem, with, in); }
        o.mix.with = with;
    }
    if (s->is == SHAPE_SCULPT) {
        typedef struct { Sculpt *p; size_t n, cap; } One;
        One one = {0};
        Shape in = sculpt_shared(mem, s->of, by);
        PUSH(mem, of, in);
        PUSH(mem, one, *s->sculpt);
        one.p->share = by;
        o.of = of.p;
        o.sculpt = one.p;
    }
    return o;
}

// ---- doing it
/// How a body was before anything was done to it: what sizes left out go by. `scale`: 1 for a block of stone about 60 cm through,
/// less for what is held; `wall`: twice its room over its skin, how thick its walls are.
typedef struct { V3 lo, hi; float scale, wall; Sharps sharp; } Start;
static Start start_of(Mem *mem, const Net *n, unsigned threads) {
    Box3 b = net_box(n);
    float s[3];
    for (int k = 0; k < 3; k++) s[k] = mostf(b.hi.c[k] - b.lo.c[k], 1e-5f);
    float mid = cbrtf(s[0] * s[1] * s[2]);
    return (Start){b.lo, b.hi, powf(withinf(mid / 0.6f, 0.06f, 1.6f), 0.85f), mostf(2.f * fabsf(net_volume(n, threads)) / mostf(net_area(n, threads), 1e-12f), 1e-5f), net_sharp(mem, n, 32.f, threads)};
}
static float start_least(const Start *s) {
    float x = 3.40282347e+38f;
    for (int k = 0; k < 3; k++) x = leastf(x, s->hi.c[k] - s->lo.c[k]);
    return x;
}
/// The way a body is longest: how its grain runs when nothing says.
static uint32_t start_long(const Start *s) {
    uint32_t l = 0;
    for (uint32_t k = 1; k < 3; k++) if (rank(s->hi.c[k] - s->lo.c[k]) >= rank(s->hi.c[l] - s->lo.c[l])) l = k;
    return l;
}

/// The same numbers from the same seed on any machine.
typedef struct { uint64_t at; } Dice;
static Dice dice_new(uint32_t seed, uint64_t k) { return (Dice){(uint64_t)seed << 32 ^ k * 0x9E3779B97F4A7C15u ^ 0x5851F42Du}; }
static float dice(Dice *d) {
    d->at += 0x9E3779B97F4A7C15u;
    return (float)(stirred(d->at) >> 40) / 16777216.f;
}
static float dice_from(Dice *d, float a, float b) { return a + (b - a) * dice(d); }
/// One of `n`, each as likely.
static size_t dice_one(Dice *d, size_t n) {
    size_t k = place((double)(dice(d) * (float)n));
    return k < n ? k : n - 1;
}
/// Several parts chosen from, each as likely as it is large.
static size_t dice_pick(Dice *d, Floats sums) {
    float x = dice(d) * AT(sums, sums.n - 1);
    size_t a = 0, b = sums.n;
    while (a < b) { size_t m = a + (b - a) / 2; if (sums.p[m] < x) a = m + 1; else b = m; }
    return a < sums.n ? a : sums.n - 1;
}

typedef enum { OP_WORN, OP_BREAK, OP_DRIPS, OP_SKIN, OP_PUSH, OP_MARK, OP_BRUSH } OpIs;
/// What is really done, its sizes known.
typedef struct { OpIs is; float r, uneven, length, pool; uint32_t seed; size_t n; Bites bites; Touches stuff; const Step *step; } Op;
LIST(Op, Ops);
typedef struct { Mem *mem; const Start *start; const Net *net; float cell; unsigned threads; Ops ops; float edges, area; } Planning;

/// Where three sharp edges and more meet, and which way out.
typedef struct { V3 at, n; } Corner;
LIST(Corner, Corners);
static Corners corners_of(Mem *mem, const Start *s) {
    Corners ends = {0}, out = {0};
    Keyeds order = {0}, spare = {0};
    for (size_t e = 0; e < s->sharp.n; e++) for (int k = 0; k < 2; k++) {
        const Sharp *x = &s->sharp.p[e];
        PUSH(mem, ends, (Corner){x->ends[k], add(x->n[0], x->n[1])});
    }
#define KEY(x) ((uint32_t)rank((x) + 0.f) ^ 0x80000000u)
    // By z, and then by x and y: like stays in the order it was in.
    for (uint32_t i = 0; i < ends.n; i++) PUSH(mem, order, (Keyed){KEY(ends.p[i].at.c[2]), i});
    if (order.n) sort_keyed(mem, &order, &spare, 1);
    for (size_t i = 0; i < order.n; i++) { V3 p = AT(ends, order.p[i].v).at; order.p[i].key = two(KEY(p.c[0]), KEY(p.c[1])); }
    if (order.n) sort_keyed(mem, &order, &spare, 1);
#undef KEY
    for (size_t a = 0, b; a < order.n; a = b) {
        V3 at = AT(ends, order.p[a].v).at, sum = v3(0.f, 0.f, 0.f);
        for (b = a; b < order.n; b++) {
            Corner e = AT(ends, order.p[b].v);
            if (e.at.c[0] != at.c[0] || e.at.c[1] != at.c[1] || e.at.c[2] != at.c[2]) break;
            sum = add(sum, e.n);
        }
        if (b == a) b++;
        if (b - a >= 3) PUSH(mem, out, (Corner){at, unit(sum)});
    }
    return out;
}
/// What breaks off: where, how deep and which way, off edges by their length and off corners.
static Bites chips(const Planning *w, size_t n, float size, uint32_t seed) {
    const Start *s = w->start;
    Mem *mem = w->mem;
    Dice d = dice_new(seed, 11);
    size = leastf(size, start_least(s) * 0.3f);
    float sum = 0.f;
    Floats lengths = {0};
    for (size_t e = 0; e < s->sharp.n; e++) { sum += len(sub(s->sharp.p[e].ends[1], s->sharp.p[e].ends[0])); PUSH(mem, lengths, sum); }
    Corners corners = corners_of(mem, s);
    // A body with no edge at all chips anywhere.
    V3s ways = {0};
    if (!lengths.n) { Around a = net_round(mem, w->net); ways = net_normals(mem, w->net, &a, w->threads); }
    Bites out = {0};
    for (size_t k = 0; k < n; k++) {
        float deep = size * (0.24f + 0.76f * powf(dice(&d), 1.5f));
        V3 tilt;
        for (int i = 0; i < 3; i++) tilt.c[i] = dice_from(&d, -0.45f, 0.45f);
        Bite b = {.deep = deep, .seed = seed * 31 + (uint32_t)k * 7};
        if (!lengths.n) {
            size_t v = dice_one(&d, w->net->p.n);
            b.at = AT(w->net->p, v);
            b.n = AT(ways, v);
            b.along = unit(cross(b.n, v3(0.3f, 0.5f, 0.8f)));
        } else if (corners.n && dice(&d) < 0.3f) {
            Corner c = AT(corners, dice_one(&d, corners.n));
            b.at = c.at;
            b.n = unit(add(c.n, tilt));
            b.along = unit(add(tilt, v3(0.1f, 0.2f, 0.3f)));
        } else {
            const Sharp *e = &AT(s->sharp, dice_pick(&d, lengths));
            b.along = unit(sub(e->ends[1], e->ends[0]));
            float x = dice_from(&d, 0.3f, 1.f), y = dice_from(&d, 0.3f, 1.f);
            b.at = lerp(e->ends[0], e->ends[1], dice(&d));
            b.n = unit(add(add(mul(e->n[0], x), mul(e->n[1], y)), mul(b.along, tilt.c[0] * 0.6f)));
        }
        b.wide[0] = deep * dice_from(&d, 2.4f, 6.5f);
        b.wide[1] = deep * dice_from(&d, 1.5f, 2.8f);
        b.far = mostf(b.wide[0], b.wide[1]) * 2.f;
        b.rough = deep * dice_from(&d, 0.16f, 0.3f);
        PUSH(mem, out, b);
    }
    return out;
}

static float given(Maybe m, float usual_) { return m.has ? (float)m.x : usual_; }
/// As many as its edges have room for, or its skin when it has none.
static size_t many(const Planning *w, float every) { return place((double)withinf((w->edges > 0.f ? w->edges : w->area / (every * 2.f)) / every, 1.f, 260.f)); }
static void op_worn(Planning *w, float r, float uneven, uint32_t seed) { PUSH(w->mem, w->ops, (Op){.is = OP_WORN, .r = r, .uneven = uneven, .seed = seed}); }
static void op_break(Planning *w, Bites b) { PUSH(w->mem, w->ops, (Op){.is = OP_BREAK, .bites = b}); }
static void op_skin(Planning *w, const Touch *of, size_t n) {
    Op o = {.is = OP_SKIN};
    for (size_t i = 0; i < n; i++) PUSH(w->mem, o.stuff, of[i]);
    PUSH(w->mem, w->ops, o);
}
#define SKIN(...) do { const Touch s_[] = {__VA_ARGS__}; op_skin(w, s_, sizeof s_ / sizeof *s_); } while (0)

/// All that years do to a stuff.
static void weathered(Planning *w, const Step *x) {
    const Start *start = w->start;
    float a = (float)x->age, s = start->scale * (float)x->scale, cell = w->cell, thin = start->wall * 0.16f;
    uint32_t seed = x->seed;
#define DEEP(x) leastf(x, thin)
    switch (x->what) {
        case WEATHER_WOOD: {
            int32_t g = (int32_t)(x->has_grain ? x->grain : start_long(start));
            float size = (0.012f + 0.02f * a) * s;
            s = mostf(s, 0.25f);
            op_worn(w, mostf((0.003f + 0.011f * a) * s, cell), 0.75f, seed);
            op_break(w, chips(w, place((double)((float)many(w, size * 40.f) * a)), size, seed + 3));
            SKIN({.is = TOUCH_DENTS, .size = 0.09f * s, .deep = DEEP(0.0026f * s * a), .share = 0.35f, .seed = seed + 5},
                {.is = TOUCH_GRAIN, .deep = DEEP((0.0004f + 0.0011f * a) * mostf(s, 0.5f)), .grain = g, .seed = seed + 6},
                {.is = TOUCH_CRACKS, .size = 0.085f * s, .deep = DEEP(0.008f * s * (0.4f + a)), .share = 0.08f + 0.24f * a, .grain = g, .ended = true, .ends = {start->lo.c[g], start->hi.c[g]}, .seed = seed + 7});
            return;
        }
        case WEATHER_METAL: {
            // By how thick it is, not how long.
            s = withinf(start->wall / 0.012f, 0.25f, 2.2f) * (float)x->scale;
            SKIN({.is = TOUCH_LUMPS, .size = 0.05f * s, .deep = DEEP(0.0006f * s * (0.3f + a)), .seed = seed + 1},
                {.is = TOUCH_DENTS, .size = 0.03f * s, .deep = DEEP(0.0011f * s * a), .share = 0.4f, .seed = seed + 2},
                {.is = TOUCH_NICKS, .size = 0.017f * mostf(s, 0.6f), .deep = leastf(0.003f * mostf(s, 0.6f) * a, start->wall * 0.3f), .soft = DEEP(0.0005f * s * a), .seed = seed + 3},
                {.is = TOUCH_EATEN, .size = 0.06f * s, .deep = DEEP(0.0006f * s * a), .share = 0.42f * a, .seed = seed + 4});
            return;
        }
        case WEATHER_CLAY: {
            float size = (0.012f + 0.022f * a) * mostf(s, 0.3f);
            op_worn(w, mostf((0.003f + 0.007f * a) * s, cell), 0.6f, seed);
            op_break(w, chips(w, place((double)((float)many(w, size * 14.f) * a * 0.8f)), leastf(size, start->wall * 1.3f), seed + 3));
            op_worn(w, mostf(0.0025f * s * a, cell * 1.2f), 0.8f, seed + 4);
            SKIN({.is = TOUCH_LUMPS, .size = 0.13f * s, .deep = DEEP(0.004f * s), .seed = seed + 5},
                {.is = TOUCH_PITS, .size = mostf(0.012f * s, cell * 4.f), .deep = DEEP(0.0018f * s), .share = 0.35f * a, .seed = seed + 6},
                {.is = TOUCH_CRACKS, .size = 0.24f * s, .deep = DEEP(0.006f * s * (0.4f + a)), .share = 0.2f + 0.4f * a, .grain = -1, .seed = seed + 7},
                {.is = TOUCH_RAW, .size = 0.03f * s, .deep = DEEP(0.0016f * s)});
            return;
        }
        case WEATHER_STONE: break;
    }
    float size = (0.018f + 0.05f * a) * s;
    op_worn(w, mostf((0.005f + 0.016f * a) * s, cell), 0.8f, seed);
    op_break(w, chips(w, place((double)((float)many(w, size * 7.f) * (0.25f + a))), size, seed + 3));
    op_worn(w, mostf(0.006f * s * a, cell * 1.2f), 0.9f, seed + 4);
    SKIN({.is = TOUCH_LUMPS, .size = 0.3f * s, .deep = DEEP(0.009f * s * (0.4f + a)), .seed = seed + 5},
        {.is = TOUCH_TOOLED, .deep = DEEP(0.0032f * s), .size = mostf(0.021f * s, cell * 4.f), .seed = seed + 6},
        {.is = TOUCH_PITS, .size = mostf(0.017f * s, cell * 4.f), .deep = DEEP(0.0034f * s), .share = 0.55f * a, .seed = seed + 7},
        {.is = TOUCH_PITS, .size = 0.062f * s, .deep = DEEP(0.0075f * s), .share = 0.2f * a, .seed = seed + 8},
        {.is = TOUCH_CRACKS, .size = 0.42f * s, .deep = DEEP(0.0075f * s), .share = 0.12f + 0.36f * a, .grain = -1, .seed = seed + 9},
        {.is = TOUCH_RAW, .size = 0.045f * s, .deep = DEEP(0.0034f * s)});
#undef DEEP
}
/// What one step comes to on a body.
static void planned(Planning *w, const Step *x) {
    const Start *start = w->start;
    float s = start->scale, cell = w->cell;
    switch (x->is) {
        case STEP_PUSH: PUSH(w->mem, w->ops, (Op){.is = OP_PUSH, .step = x}); return;
        case STEP_MARK: PUSH(w->mem, w->ops, (Op){.is = OP_MARK, .step = x}); return;
        case STEP_BRUSH: PUSH(w->mem, w->ops, (Op){.is = OP_BRUSH, .step = x}); return;
        case STEP_WORN: op_worn(w, mostf(given(x->r, 0.012f * s), cell), (float)x->uneven, x->seed); return;
        case STEP_CHIPS: {
            float size = given(x->size, 0.034f * s);
            op_break(w, chips(w, x->has_n ? x->n : many(w, size * 13.f), size, x->seed));
            return;
        }
        case STEP_SNAP: {
            V3 way = unit(narrow(x->way)), at = narrow(x->at);
            // How thick it is across the break.
            float small = 0.f, large = 0.f;
            bool any = false;
            for (int k = 0; k < 3; k++) {
                float l = (start->hi.c[k] - start->lo.c[k]) * (1.f - fabsf(way.c[k]));
                if (!(l > 1e-5f)) continue;
                small = any ? leastf(small, l) : l;
                large = any ? mostf(large, l) : l;
                any = true;
            }
            float thick = sqrtf((any ? small : 0.1f) * (any ? large : 0.1f));
            Bite b = {.at = at, .n = way, .along = way, .far = len(sub(start->hi, start->lo)) * 2.f + len(sub(at, start->lo)), .rough = given(x->rough, x->has_grain ? thick * 0.62f : thick * 0.07f), .splinter = x->has_grain ? mostf(thick * 0.12f, cell * 4.f) : 0.f, .seed = x->seed};
            Bites one = {0};
            PUSH(w->mem, one, b);
            op_break(w, one);
            return;
        }
        case STEP_DRIPS: {
            float r = given(x->r, ((start->hi.c[0] - start->lo.c[0]) + (start->hi.c[1] - start->lo.c[1])) * 0.036f);
            PUSH(w->mem, w->ops, (Op){.is = OP_DRIPS, .n = x->has_n ? x->n : 14, .r = mostf(r, cell * 1.5f), .length = (float)x->length, .pool = (float)x->pool, .seed = x->seed});
            return;
        }
        case STEP_TOOLED: SKIN({.is = TOUCH_TOOLED, .deep = given(x->deep, 0.0022f * s), .size = mostf(given(x->wide, 0.017f * s), cell * 4.f), .seed = x->seed}); return;
        case STEP_PITS: {
            float size = mostf(given(x->size, 0.016f * s), cell * 4.f);
            SKIN({.is = TOUCH_PITS, .size = size, .deep = given(x->deep, size * 0.22f), .share = (float)x->share, .seed = x->seed});
            return;
        }
        case STEP_CRACKS: SKIN({.is = TOUCH_CRACKS, .size = given(x->size, 0.36f * s), .deep = given(x->deep, 0.007f * s), .share = (float)x->share, .grain = x->has_grain ? (int32_t)x->grain : -1, .seed = x->seed}); return;
        case STEP_DENTS: {
            float size = mostf(given(x->size, 0.07f * s), cell * 6.f);
            SKIN({.is = TOUCH_DENTS, .size = size, .deep = given(x->deep, size * 0.06f), .share = (float)x->share, .seed = x->seed});
            return;
        }
        case STEP_WEATHER: weathered(w, x); return;
    }
}

/// A body being worked: as a grid while things are taken off or put on, else as a net. Each has memory of its own, let go when the
/// other is made of it: a grid is hundreds of megabytes.
typedef struct { Mem mem[2], grids; int in; bool gridded, split, whole; Net net; Grid grid; float cell, band; V3 pad; unsigned threads; Mem *say; } Work;
static Mem *held(Work *w) { return &w->mem[w->in]; }
static Mem *other(Work *w) { return &w->mem[!w->in]; }
/// `n`, made in the other memory, is the body's net from here on.
static void now(Work *w, Net n) {
    mem_close(held(w));
    mem_open(held(w));
    w->in = !w->in;
    w->net = n;
}
static Why as_grid(Work *w) {
    V3 p;
    if (w->gridded) return NULL;
    if (!net_closed(&w->net, w->threads, &p)) return solid_why(w->say, "the solid is not closed (an open edge at [%.3f, %.3f, %.3f]), so nothing can be broken off or worn round; cap it, or give a sheet a thickness with thicken()", (double)p.c[0], (double)p.c[1], (double)p.c[2]);
    Why bad = grid_of(&w->grids, &w->net, w->cell, w->pad, w->band, w->threads, &w->grid);
    w->gridded = !bad;
    return bad;
}
static void grid_gone(Work *w) {
    mem_close(&w->grids);
    mem_open(&w->grids);
    w->gridded = false;
}
/// Its skin, no edge of it longer than asked.
static Net *as_net(Work *w) {
    if (w->gridded) {
        Mem *mem = other(w);
        Net n = grid_net(mem, &w->grid, w->whole, w->threads);
        grid_gone(w);
        // What ran has no edge finer than itself.
        net_soften(mem, &n, "run", 6, w->threads);
        if (w->net.marks.n) {
            Mem own;
            mem_open(&own);
            Mesh old = net_mesh(&own, &w->net), to = mesh_of_tris(&own, n.p, n.tris);
            const Mesh *from = &old;
            net_carry(&own, &from, 1, &to, 0.02f, w->threads);
            // Not where it is new skin.
            Floats fresh = zeroes(&own, n.p.n);
            static const char *const NEW[2] = {"broken", "run"};
            for (int k = 0; k < 2; k++) {
                const Floats *m = net_mark(&n, NEW[k]);
                for (size_t v = 0; m && v < fresh.n; v++) fresh.p[v] = mostf(fresh.p[v], AT(*m, v));
            }
            NetMarks marks = net_marks_of(&own, &to);
            for (size_t k = 0; k < marks.n; k++) {
                Floats v = marks.p[k].v;
                for (size_t i = 0; i < v.n && i < fresh.n; i++) v.p[i] *= 1.f - fresh.p[i];
                net_write(mem, &n, marks.p[k].name, v, false);
            }
            mem_close(&own);
        }
        now(w, n);
    } else if (!w->split) net_split(held(w), &w->net, w->cell * 1.9f, w->threads);
    w->split = true;
    return &w->net;
}

// ---- something thick that ran down from the top edges: each run follows the skin as it falls
typedef struct { V3 at, n; } Pace;
LIST(Pace, Paces);
typedef struct { float drop; Paces path; uint32_t k; } Fall;
LIST(Fall, Falls);
typedef struct { Mem *mem; const Net *n; const Bvh *tree; const Ids *ask; V3s ways; Falls falls; float step, far, floor, high, r; uint32_t seed; } Falling;
static void falling(void *of, size_t from, size_t to) {
    Falling *w = of;
    Mem own;
    mem_open(&own);
    Paces was = {0};
    for (size_t k = from; k < to; k++) {
        uint32_t v = AT(*w->ask, k);
        V3 at = AT(w->n->p, v);
        Paces path = {0};
        PUSH(w->mem, path, (Pace){at, AT(w->ways, v)});
        for (size_t i = 0, most_ = place((double)(w->high * 3.f / w->step)); i < most_; i++) {
            Near h;
            if (!bvh_nearest(w->tree, at, w->far, &h)) break;
            const V3 *t = AT(w->tree->tris, h.tri).p;
            V3 n = unit(cross(sub(t[1], t[0]), sub(t[2], t[0])));
            n = unit(lerp(path.p[path.n - 1].n, n, 0.35f));
            V3 down = add(v3(0.f, 0.f, -1.f), mul(n, n.c[2]));
            // On flat ground, or hanging under a ledge, it stops.
            if (len(down) < 0.25f || n.c[2] < -0.55f) break;
            V3 side = cross(n, unit(down));
            float sway = noise_smooth(mul(at, 0.16f / w->r), w->seed + (uint32_t)k * 3, (Wrap){{0, 0, 0}}) * 0.4f;
            if (!bvh_nearest(w->tree, add(at, mul(unit(add(unit(down), mul(side, sway))), w->step)), w->far, &h)) break;
            at = h.at;
            PUSH(w->mem, path, (Pace){at, n});
            if (at.c[2] < w->floor + w->r * 0.3f) break;
        }
        // The skin's own facets are not its way.
        for (int t = 0; t < 6; t++) {
            SIZED(&own, was, path.n);
            copy(was.p, path.p, path.n * sizeof *was.p);
            for (size_t i = 1; i + 1 < path.n; i++) {
                const Pace *q = &was.p[i];
                path.p[i] = (Pace){lerp(q->at, lerp(q[-1].at, q[1].at, 0.5f), 0.6f), unit(lerp(q->n, lerp(q[-1].n, q[1].n, 0.5f), 0.6f))};
            }
        }
        AT(w->falls, k) = (Fall){path.p[0].at.c[2] - path.p[path.n - 1].at.c[2], path, (uint32_t)k};
    }
    mem_close(&own);
}
static Why drips(Work *w, const Start *start, const Op *o) {
    Why bad = as_grid(w);
    if (bad) return bad;
    float r = o->r, floor_ = start->lo.c[2], high = start->hi.c[2] - start->lo.c[2], step = r * 0.4f;
    Mem own;
    mem_open(&own);
    Net net = grid_net(&own, &w->grid, w->whole, w->threads);
    Around round_ = net_round(&own, &net);
    V3s ways = net_normals(&own, &net, &round_, w->threads);
    Dice d = dice_new(o->seed, 23);
    // Shoulders: where the top turns over into a side.
    Ids some = {0}, ask = {0};
    for (uint32_t v = 0; v < net.p.n; v++) if (AT(ways, v).c[2] >= 0.15f && ways.p[v].c[2] < 0.85f && net.p.p[v].c[2] > floor_ + high * 0.45f) PUSH(&own, some, v);
    if (!some.n) { mem_close(&own); return "drips() found no edge at its top to run down from"; }
    for (size_t k = 0; k < o->n * 14; k++) PUSH(&own, ask, AT(some, dice_one(&d, some.n)));
    Tri3s tris = {0};
    SIZED(&own, tris, net.tris.n);
    for (size_t f = 0; f < tris.n; f++) for (int k = 0; k < 3; k++) tris.p[f].p[k] = AT(net.p, net.tris.p[f].v[k]);
    Bvh tree = bvh_new(&own, tris, w->threads);
    Falling f = {.mem = &own, .n = &net, .tree = &tree, .ask = &ask, .ways = ways, .step = step, .far = len(sub(start->hi, start->lo)), .floor = floor_, .high = high, .r = r, .seed = o->seed};
    SIZED(&own, f.falls, ask.n);
    share(ask.n, 1, w->threads, falling, &f);
    // Those that fall farthest, and not side by side.
    Runs runs = {0};
    V3s tops = {0};
    Lands lands = {0};
    for (size_t k = 0; k < f.falls.n; k++) {
        const Fall *l = &f.falls.p[k];
        if (!(l->drop > high * 0.25f)) continue;
        if (runs.n == o->n) break;
        const Paces *path = &l->path;
        bool beside = false;
        for (size_t t = 0; t < tops.n && !beside; t++) beside = len(sub(tops.p[t], path->p[0].at)) < r * dice_from(&d, 0.7f, 2.2f);
        if (beside) continue;
        PUSH(&own, tops, path->p[0].at);
        float goes = leastf(o->length * dice_from(&d, 0.25f, 1.35f), 1.f), thick_ = r * (0.5f + 1.1f * powf(dice(&d), 1.6f));
        size_t last = place((double)((float)path->n * goes)), least_ = path->n < 3 ? path->n : 3;
        last = last < least_ ? least_ : last > path->n ? path->n : last;
        // A short one is thin: thick, it would be a lump.
        thick_ = leastf(thick_, mostf((float)last * step * 0.12f, r * 0.35f));
        if (goes >= 1.f) PUSH(&own, lands, (Land){{{path->p[last - 1].at.c[0], path->p[last - 1].at.c[1]}}, thick_ * 1.6f});
        Drops run = {0};
        for (size_t i = 0; i < last; i++) {
            // Thick where it leaves, thin along its way, with a drop at its end.
            float from = (float)i * step / thick_, left = (float)(last - 1 - i) * step / thick_, e = (left - 0.9f) / 1.3f;
            float t = 0.72f + 0.25f * expf(-from / 4.f) - 0.55f * expf(-from / 0.9f) + (goes < 1.f ? 0.5f * expf(-(e * e)) : 0.f) + 0.2f * noise_smooth(v3((float)i * step / thick_ * 0.32f, (float)l->k * 7.3f, 0.f), o->seed, (Wrap){{0, 0, 0}});
            float by = thick_ * t;
            PUSH(&own, run, (Drop){sub(path->p[i].at, mul(path->p[i].n, by * 0.42f)), by});
        }
        PUSH(&own, runs, run);
    }
    Pool pool = {floor_, leastf(r * 1.5f, o->pool * 0.35f), o->pool, lands, o->seed};
    grid_run_over(&w->grids, &w->grid, runs, o->pool > 0.f ? &pool : NULL, w->threads);
    mem_close(&own);
    return NULL;
}

static Why asked(Work *w, const Makers *by, Mem *own, V3s normals, const Step *x, Floats *got) {
    if (!by->sculpt || !by->sculpt->numbers) return "nothing here works out fields on a sculpted skin";
    typedef struct { const struct Field **p; size_t n, cap; } Many;
    Many of = {0};
    PUSH(own, of, x->by);
    if (x->is == STEP_PUSH) for (size_t i = 0; i < x->marks.n; i++) PUSH(own, of, x->marks.p[i].by);
    Why bad = by->sculpt->numbers(by->sculpt->of, own, &w->net, normals, of.p, of.n, w->cell, w->threads, got);
    if (bad) return solid_why(w->say, "%s", bad);
    for (size_t i = 0; i < of.n; i++) if (got[i].n != w->net.p.n) return "a field of another length than the skin it was asked for";
    return NULL;
}
static void shares_only(Floats v) { for (size_t i = 0; i < v.n; i++) v.p[i] = withinf(v.p[i], 0.f, 1.f); }
static Why pushed(Work *w, const Makers *by, Mem *own, const Step *x) {
    Net *net = as_net(w);
    Around round_ = net_round(own, net);
    V3s normals = net_normals(own, net, &round_, w->threads);
    typedef struct { Floats *p; size_t n, cap; } Several;
    Several got = {0};
    SIZED(own, got, x->is == STEP_PUSH ? x->marks.n + 1 : 1);
    FILL(got, ((Floats){0}));
    Why bad = asked(w, by, own, normals, x, got.p);
    if (bad) return bad;
    Floats h = got.p[0];
    if (x->is == STEP_MARK) {
        shares_only(h);
        net_write(held(w), net, x->name, h, true);
        return NULL;
    }
    for (size_t k = 1; k < got.n; k++) {
        shares_only(got.p[k]);
        net_write(held(w), net, AT(x->marks, k - 1).name, got.p[k], false);
    }
    float far = 0.f;
    V3 at;
    for (size_t i = 0; i < h.n; i++) {
        if (!isfinite(h.p[i])) return solid_why(w->say, "the field gives something that is no number: what it is worked out from is too large");
        far = mostf(far, fabsf(h.p[i]));
    }
    // Every place within that far of the skin is looked at: a box of a metre pushed out by kilometres, for a field that was meant as a share, took minutes.
    const Box3 b = net_box(net);
    const float size = len(sub(b.hi, b.lo));
    if (!(far <= size * 10.f)) return solid_why(w->say, "the field pushes %.4g m, and the body is %.4g m across: it is in metres, and no more than ten times the body", (double)far, (double)size);
    if (!(far > w->cell * 2.5f && net_steep(net, h) && net_closed(net, w->threads, &at))) {
        net_push(held(w), net, normals, &round_, h, w->threads);
        return NULL;
    }
    net_held(net, normals, h, w->threads);
    // So far that points moved each by itself would pass through one another.
    Grid g;
    bad = grid_pushed(&w->grids, net, h, w->cell, w->threads, &g);
    if (bad) return bad;
    Net n = grid_net(other(w), &g, w->whole, w->threads);
    grid_gone(w);
    if (net->marks.n) {
        for (size_t i = 0; i < h.n; i++) net->p.p[i] = add(net->p.p[i], mul(AT(normals, i), h.p[i]));
        Mesh old = net_mesh(own, net), to = mesh_of_tris(own, n.p, n.tris);
        const Mesh *from = &old;
        net_carry(own, &from, 1, &to, 0.05f, w->threads);
        n.marks = net_marks_of(other(w), &to);
    }
    now(w, n);
    return NULL;
}
/// On the skin as it is: a net is not split for it, it sees to that itself where it goes.
static Why brushed(Work *w, const Makers *by, const Step *x) {
    if (w->gridded) (void)as_net(w);
    const Brush *b = x->brush;
    const Why bad = sculpt_brushed(held(w), &w->net, b, by->sculpt, by->look != 0.f ? w->cell : 0.f, w->threads, w->say);
    // An asset's mistakes are told at the line that adds it: which stroke of many it was is told here.
    return !bad || !b->line ? bad : b->row ? solid_why(w->say, "line %u, row %u: %s", b->line, b->row, bad) : solid_why(w->say, "line %u: %s", b->line, bad);
}
static void skinned(Work *w, Mem *own, const Op *o, const Start *start) {
    Net *net = as_net(w);
    Around round_ = net_round(own, net);
    V3s normals = net_normals(own, net, &round_, w->threads);
    Moves m = sculpt_moves(own, net, normals, o->stuff, start->sharp, w->cell, w->threads);
    net_write(held(w), net, "low", m.low, false);
    net_write(held(w), net, "edge", m.edge, false);
    if (m.back.p) {
        for (size_t i = 0; i < net->p.n; i++) net->p.p[i] = add(net->p.p[i], AT(m.back, i));
        normals = net_normals(own, net, &round_, w->threads);
    }
    net_push(held(w), net, normals, &round_, m.out, w->threads);
}

/// The faces of a body made anew wear what the nearest of the old did: UVs, and what a cut made.
typedef struct { const Mesh *m; const Bvh *tree; float far; Ids own; const V2s *uv; V2s new; } Dressing;
static void dress(void *of, size_t from, size_t to) {
    Dressing *w = of;
    for (size_t f = from; f < to; f++) {
        Tri3 t = tri3_at(w->m, f);
        V3 mid = v3(0.f, 0.f, 0.f);
        for (int k = 0; k < 3; k++) mid = add(mid, t.p[k]);
        Near h;
        // By which way it faces too: at an edge the nearest is on either side.
        uint32_t own = bvh_nearest(w->tree, sub(mul(mid, 1.f / 3.f), mul(unit(face_way(w->m, f)), w->far * 1e-5f)), w->far, &h) ? h.tri : 0;
        AT(w->own, f) = own;
        if (!w->uv) continue;
        const V2 uv[3] = {AT(*w->uv, (size_t)own * 3), AT(*w->uv, (size_t)own * 3 + 1), AT(*w->uv, (size_t)own * 3 + 2)};
        for (size_t k = 0; k < 3; k++) AT(w->new, f * 3 + k) = solid_mix(t.p[k], &AT(w->tree->tris, own), uv);
    }
}
static void dressed(Mem *mem, Mesh *m, const Mesh *of, unsigned threads) {
    Mem own;
    mem_open(&own);
    Mesh weld = mesh_weld(&own, of, 1e-6f, threads), t = mesh_triangulate(&own, &weld);
    const V2s *uv = v2s(&t, "uv");
    const Floats *inner = f32s(&t, "inner");
    bool any = false;
    for (size_t i = 0; uv && i < uv->n && !any; i++) any = uv->p[i].c[0] != 0.f || uv->p[i].c[1] != 0.f;
    if (!any || uv->n < faces_of(&t) * 3) uv = NULL;
    any = false;
    for (size_t i = 0; inner && i < inner->n && !any; i++) any = inner->p[i] > 0.f;
    if (!any || inner->n < faces_of(&t)) inner = NULL;
    if (uv || inner) {
        Bvh tree = solid_tree(&own, &t, threads);
        Box3 b = bvh_box(&tree);
        Dressing w = {.m = m, .tree = &tree, .far = len(sub(b.hi, b.lo)), .uv = uv};
        size_t n = faces_of(m);
        SIZED(&own, w.own, n);
        if (uv) SIZED(mem, w.new, n * 3);
        share(n, 256, threads, dress, &w);
        if (uv) set_v2(mem, m, "uv", BY_CORNER, w.new);
        if (inner) {
            Floats in = {0};
            SIZED(mem, in, n);
            for (size_t f = 0; f < n; f++) in.p[f] = AT(*inner, w.own.p[f]);
            set_f32(mem, m, "inner", BY_FACE, in);
        }
    }
    mem_close(&own);
}

static Why worked(Work *w, Mem *plan, Mem *mem, const Sculpt *s, const Mesh *of, const Makers *by, Mesh *out) {
    const double SQUARES = 620000.;         // a body's skin is laid out in so many when one alone is sculpted: over a million triangles
    Net *net = &w->net;
    *net = net_of(held(w), of, w->threads);
    if (!net->tris.n) return "there is nothing to sculpt";
    for (size_t i = 0; i < s->steps.n; i++) {
        const Step *x = &s->steps.p[i];
        if (x->has_grain && x->grain > 2) return "a grain runs along x, y or z";
        if ((x->is == STEP_PUSH || x->is == STEP_MARK) && !x->by) return "a step without its field";
        if (x->is == STEP_BRUSH && !x->brush) return "a brush that says nothing";
    }
    Start start = start_of(plan, net, w->threads);
    w->whole = net_pieces(net) == 1;
    float area = net_area(net, w->threads), usual_ = (float)sqrt((double)area / most(SQUARES / (double)(s->share ? s->share : 1), 90000.));
    // What is thin gets a finer net, or it could not be told from nothing.
    float cell = mostf(s->fine.has ? (float)s->fine.x : leastf(usual_, start_least(&start) / 7.f), 2e-5f);
    if (by->look != 0.f) { const V3 d = sub(start.hi, start.lo); cell = mostf(cell, solid_look(by, mostf(d.c[0], mostf(d.c[1], d.c[2])))); }
    const double asked = by->look != 0.f ? (double)cell : s->fine.x;
    Planning p = {.mem = plan, .start = &start, .net = net, .cell = cell, .threads = w->threads, .edges = -0.f, .area = area};
    for (size_t e = 0; e < start.sharp.n; e++) p.edges += len(sub(start.sharp.p[e].ends[1], start.sharp.p[e].ends[0]));
    for (size_t i = 0; i < s->steps.n; i++) planned(&p, &s->steps.p[i]);
    float band = 0.f;
    bool any = false;
    w->pad = v3(0.f, 0.f, 0.f);
    bool split = false;                     // brushes alone leave the skin as wide as it is
    for (size_t i = 0; i < p.ops.n; i++) {
        const Op *o = &p.ops.p[i];
        any |= o->is <= OP_DRIPS;
        split |= o->is != OP_BRUSH;
        if (o->is == OP_WORN) band = mostf(band, o->r * 1.6f);
        if (o->is != OP_DRIPS) continue;
        float wide_ = mostf(o->r * 2.5f, o->pool * 1.7f + o->r);
        w->pad = v3(mostf(w->pad.c[0], wide_), mostf(w->pad.c[1], wide_), mostf(w->pad.c[2], o->r * 2.f));
        band = mostf(band, o->r * 0.6f);
    }
    if (any) {
        cell = grid_cell_for(start.lo, start.hi, w->pad, cell);
        if (s->fine.has && cell > (float)asked * 1.02f) return solid_why(mem, "fine=%s makes too many points for a body this large; %.4f fits", solid_real(plan, s->fine.x), (double)cell);
    } else if (split) {
        // Its sides are halved until none is longer than asked, and a side of steel a kilometre long would be so until no memory is left. No
        // skin whose sides are so long at most has fewer faces than this: what may still fit is not refused.
        const double MOST = 5e7, side = (double)cell * 1.9, fits = sqrt((double)area / (0.4331 * MOST)) / 1.9;
        if (!((double)area / (0.4331 * side * side) <= MOST)) return s->fine.has ? solid_why(mem, "fine=%s makes too many points for a body this large; %.4f fits", solid_real(plan, s->fine.x), fits)
            : solid_why(mem, "a body this large and this thin has too many points to be sculpted; fine=%.4f fits", fits);
    }
    // A crack or a pit deeper than the body many times over leaves points that are no numbers.
    const float size = len(sub(start.hi, start.lo));
    for (size_t i = 0; i < p.ops.n; i++) for (size_t k = 0; p.ops.p[i].is == OP_SKIN && k < p.ops.p[i].stuff.n; k++) {
        const float deep = p.ops.p[i].stuff.p[k].deep;
        if (!(deep <= size * 10.f)) return solid_why(mem, "deep=%.4g on a body %.4g m across: it is in metres, and no more than ten times the body", (double)deep, (double)size);
    }
    w->cell = cell;
    w->band = band + cell * 3.f;
    for (size_t i = 0; i < p.ops.n; i++) {
        const Op *o = &p.ops.p[i];
        Why bad = NULL;
        if (by->go_on && !by->go_on(by->of)) return SOLID_LEFT;
        Mem own;
        mem_open(&own);
        switch (o->is) {
            case OP_WORN: if (!(bad = as_grid(w))) grid_worn(&w->grids, &w->grid, o->r, o->uneven, o->seed, w->threads); break;
            case OP_BREAK: if (o->bites.n && !(bad = as_grid(w))) grid_broken(&w->grids, &w->grid, o->bites, w->threads); break;
            case OP_DRIPS: bad = drips(w, &start, o); break;
            case OP_SKIN: skinned(w, &own, o, &start); break;
            case OP_PUSH: case OP_MARK: bad = pushed(w, by, &own, o->step); break;
            case OP_BRUSH: bad = brushed(w, by, o->step); break;
        }
        mem_close(&own);
        if (bad) return bad;
    }
    net = split || w->gridded ? as_net(w) : &w->net;
    if (!net->tris.n) return "nothing is left of it";
    // What broke off took the rest with it.
    const Floats *broken = net_mark(net, "broken");
    Floats *edge = net_mark(net, "edge");
    if (broken && edge) for (size_t i = 0; i < edge->n && i < broken->n; i++) edge->p[i] *= 1.f - broken->p[i] * 0.7f;
    Mesh m = net_mesh(plan, net);
    *out = mesh_copy(mem, &m);
    dressed(mem, out, of, w->threads);
    return NULL;
}
Why sculpt_run(Mem *mem, const Sculpt *s, const Mesh *of, const Makers *by, Mesh *out) {
    Work w = {.threads = by->threads, .say = mem};
    Mem plan;
    mem_open(&plan);
    mem_open(&w.mem[0]);
    mem_open(&w.mem[1]);
    mem_open(&w.grids);
    Why bad = worked(&w, &plan, mem, s, of, by, out);
    mem_close(&w.grids);
    mem_close(&w.mem[1]);
    mem_close(&w.mem[0]);
    mem_close(&plan);
    return bad;
}
