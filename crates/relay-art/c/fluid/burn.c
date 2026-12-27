// Fire that burns: air that rises through a bed of fuel, and in it, on places twice as fine, how much of what left the fuel is still
// to burn. That runs down by the clock and not by thinning out, so a tongue ends where it is burnt up, in an edge, and is torn by the
// same air that carries it. The C of src/fluid/burn.rs.
#include <float.h>
#include "fluid/fluid.h"

enum { FINE = 2, BLOCK = 8 };            // places to a cell of the air; and so many of those are looked at or passed over together
#define HIGH 3.6f                        // how far over a fire's foot its fuel may lie, in a tongue's thickness

static float ease(float a, float b, float x) { float t = withinf((x - a) / (b - a), 0.f, 1.f); return t * t * (3.f - 2.f * t); }

// ---- fuel: how much of what left it is still to burn at a place, and a number of its own that goes along with it
typedef struct { const V2 *v; size_t n[3]; } Lies;
typedef struct { V2 e[8]; float f[3]; } Eight;
/// The eight round a place (a place's middle at a half), and how far on it is from the first.
static inline bool eight(const Lies *l, V3 p, Eight *out) {
    size_t i[3], w = l->n[0], s = w * l->n[1];
    for (int k = 0; k < 3; k++) {
        float q = p.c[k] - 0.5f;
        if (!(q >= 0.f && q < (float)l->n[k] - 1.f)) return false;
        i[k] = (size_t)q;
        out->f[k] = q - (float)i[k];
    }
    const V2 *v = l->v + i[0] + w * i[1] + s * i[2];
    size_t row[4] = {0, w, s, s + w};
    for (int k = 0; k < 4; k++) { out->e[k * 2] = v[row[k]]; out->e[k * 2 + 1] = v[row[k] + 1]; }
    return true;
}
static inline V2 mixed(const Eight *q) {
    V2 o;
    for (int k = 0; k < 2; k++) {
#define L(a, t) (q->e[a].c[k] + (q->e[(a) + 1].c[k] - q->e[a].c[k]) * (t))
        float a = L(0, q->f[0]), b = L(2, q->f[0]), c = L(4, q->f[0]), d = L(6, q->f[0]);
#undef L
        a = a + (b - a) * q->f[1];
        c = c + (d - c) * q->f[1];
        o.c[k] = a + (c - a) * q->f[2];
    }
    return o;
}
static inline V2 lies_at(const Lies *l, V3 p) { Eight q; return eight(l, p, &q) ? mixed(&q) : (V2){{0.f, 0.f}}; }

typedef struct {
    const Burn *b;
    Flow *air;
    const Stir *stir, *lots;
    size_t n[3], fine[3], blocks[3], slab, low[2];
    V3 foot;
    float t, base, slim, parts, most;
    V2s fuel, there, next;
    V3s from;
    Cell4s wind;
    Flags some, on;
    AirLook look;
    Lies lies, again;
} Fire;

/// Where fuel burns now: patches of it that wander, more in the middle than at the rim, some of it higher up.
static V2 gives(const Fire *g, V3 p) {
    const V2 none = {{0.f, 0.f}};
    float q0 = p.c[0] - g->foot.c[0], q1 = p.c[1] - g->foot.c[1], q2 = p.c[2] - g->foot.c[2], slim = g->slim, parts = g->parts, t = g->t;
    float r = hypotf(q0, q1) / (g->base + slim * 0.7f), f = 2.1f / slim;
    if (r > 1.3f) return none;
    // It is no level sheet: it burns higher up here than there, and at its rim climbs what it burns on, so that a flame has roots and
    // no lower edge.
    V3 l = stir_at(g->lots, v3(p.c[0] * f * 0.55f + 31.f, p.c[1] * f * 0.55f, t * 0.008f));
    float up = q2 / slim - r * r * (0.9f + 0.7f * l.c[0]) - 0.8f * l.c[1] * parts;
    if (!(up >= -1.f && up <= 1.2f)) return none;
    V3 a = stir_at(g->lots, v3(p.c[0] * f, p.c[1] * f, t * 0.06f)), h = stir_at(g->lots, v3(p.c[0] * f * 0.4f + 9.f, p.c[1] * f * 0.4f, t * 0.035f));
    // Thick in its middle and nothing at its rim, above and below: it has no edge of its own. As thick through more than the air
    // goes in a step, or that would show in it as ribs.
    float r2 = r * r, thin = mostf(fabsf(up - 0.25f * a.c[1]) - 0.36f * mostf(1.f - 0.75f * r * r, 0.f), 0.f);
    float much = 0.78f + 0.10f * (1.f - parts) + (0.50f * a.c[0] + 0.34f * h.c[1]) * parts - 0.75f * (r2 * r2) - 2.4f * (thin * thin);
    if (much < 0.25f) return none;
    // Its threads come up out of the fuel as fast as it does, or they would lie across it in ribs.
    V3 own = stir_at(g->lots, v3(p.c[0] * f * 2.6f + 3.f, p.c[1] * f * 2.6f, (p.c[2] - 2.6f * t) * 0.03f));
    return (V2){{leastf((much - 0.25f) * 1.45f, 1.12f), withinf(0.5f + 0.55f * own.c[2] + 0.18f * own.c[0], 0.f, 1.f)}};
}
/// The air as the fuel feels it: with whirls of its own, wider and stronger the higher and the faster it goes.
static void felt(void *of, size_t from, size_t to) {
    const Fire *g = of;
    size_t w = g->n[0], s = w * g->n[1];
    for (size_t z = from; z < to; z++) {
        const Cell4 *v = SPAN(g->air->v, z * s, s);
        Cell4 *o = SPAN(g->wind, z * s, s);
        for (size_t i = 0; i < s; i++) {
            const float *m = v[i].c;
            V3 q = v3((float)(i % w) + 0.5f, (float)(i / w) + 0.5f, (float)z + 0.5f);
            float up = withinf((q.c[2] - g->foot.c[2]) / g->b->cells, 0.f, 1.2f);
            float much = leastf(sqrtf(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]), 4.f) * g->b->churn * (0.09f + 0.26f * up), f = 0.36f;
            if (much < 1e-3f) { o[i] = v[i]; continue; }
            V3 a = stir_at(g->stir, v3(q.c[0] * f, q.c[1] * f, q.c[2] * f * 0.6f - g->t * 0.55f));
            V3 b = stir_at(g->stir, v3(q.c[0] * f * 2.2f + 5.f, q.c[1] * f * 2.2f, q.c[2] * f * 1.5f - g->t * 1.1f));
            for (int k = 0; k < 3; k++) o[i].c[k] = m[k] + (a.c[k] + 0.55f * b.c[k]) * much;
            o[i].c[3] = 0.f;
        }
    }
}
static inline V3 goes(const Fire *g, V3 p) {
    const float k = (float)FINE;
    Cell4 m = f4_to(air_at(&g->look, f4_at(v3(p.c[0] / k, p.c[1] / k, p.c[2] / k))));
    return v3(m.c[0] * k, m.c[1] * k, m.c[2] * k);
}
static inline V3 middle(const Fire *g, size_t i, size_t z) { return v3((float)(i % g->fine[0]) + 0.5f, (float)(i / g->fine[0]) + 0.5f, (float)z + 0.5f); }
/// Only where there is fuel, or some may come to in a step, is there anything to work out.
static bool wanted(const Fire *g, size_t b) {
    const size_t *n = g->blocks;
    size_t q[3] = {b % n[0], b / n[0] % n[1], b / (n[0] * n[1])};
    if (q[2] >= g->low[0] && q[2] <= g->low[1]) return true;
    for (size_t z = q[2] < 2 ? 0 : q[2] - 2; z < q[2] + 2 && z < n[2]; z++) for (size_t y = q[1] ? q[1] - 1 : 0; y < q[1] + 2 && y < n[1]; y++) for (size_t x = q[0] ? q[0] - 1 : 0; x < q[0] + 2 && x < n[0]; x++) if (AT(g->some, x + n[0] * (y + n[1] * z))) return true;
    return false;
}
static inline bool on_at(const Fire *g, size_t i, size_t z) { return AT(g->on, i % g->fine[0] / BLOCK + g->blocks[0] * (i / g->fine[0] / BLOCK + g->blocks[1] * (z / BLOCK))); }
static void goes_on(void *of, size_t from, size_t to) {
    const Fire *g = of;
    for (size_t z = from; z < to; z++) {
        V2 *o = SPAN(g->there, z * g->slab, g->slab);
        V3 *came = SPAN(g->from, z * g->slab, g->slab);
        for (size_t i = 0; i < g->slab; i++) {
            if (!on_at(g, i, z)) { o[i] = (V2){{0.f, 0.f}}; continue; }
            V3 p = middle(g, i, z), v = goes(g, p);
            v = goes(g, v3(p.c[0] - v.c[0] * 0.5f, p.c[1] - v.c[1] * 0.5f, p.c[2] - v.c[2] * 0.5f));
            came[i] = sub(p, v);
            o[i] = lies_at(&g->lies, came[i]);
        }
    }
}
/// There and back again, and what that loses is put back, within what was there. It burns down by the clock, sooner where there is
/// little of it round.
static void burnt(void *of, size_t from, size_t to) {
    const Fire *g = of;
    for (size_t z = from; z < to; z++) {
        V2 *out = SPAN(g->next, z * g->slab, g->slab);
        const V2 *owns = SPAN(g->fuel, z * g->slab, g->slab), *was = SPAN(g->there, z * g->slab, g->slab);
        const V3 *came = SPAN(g->from, z * g->slab, g->slab);
        float up = ((float)z / (float)FINE - g->foot.c[2]) / g->slim;
        bool fed = up >= -1.3f && up < HIGH + 0.15f;
        for (size_t i = 0; i < g->slab; i++) {
            if (!on_at(g, i, z)) { out[i] = (V2){{0.f, 0.f}}; continue; }
            V3 p = middle(g, i, z);
            V2 own = owns[i], now = was[i];
            if (own.c[0] > 0.f || was[i].c[0] > 0.f) {
                Eight e;
                if (eight(&g->lies, came[i], &e)) {
                    V3 v = goes(g, p);
                    v = goes(g, v3(p.c[0] + v.c[0] * 0.5f, p.c[1] + v.c[1] * 0.5f, p.c[2] + v.c[2] * 0.5f));
                    V2 b = lies_at(&g->again, add(p, v));
                    for (int j = 0; j < 2; j++) {
                        float lo = FLT_MAX, hi = -FLT_MAX;
                        for (int k = 0; k < 8; k++) { lo = leastf(lo, e.e[k].c[j]); hi = mostf(hi, e.e[k].c[j]); }
                        now.c[j] = withinf(was[i].c[j] + (own.c[j] - b.c[j]) * 0.38f, lo, hi);
                    }
                }
                now.c[0] = mostf(now.c[0] - (0.75f + 0.9f * mostf(1.f - now.c[0], 0.f)) / g->b->burns, 0.f);
            }
            V2 fresh = {{0.f, 0.f}};
            if (fed) fresh = gives(g, v3(p.c[0] / (float)FINE, p.c[1] / (float)FINE, p.c[2] / (float)FINE));
            out[i] = fresh.c[0] > now.c[0] ? fresh : now;
        }
    }
}
static void marked(void *of, size_t from, size_t to) {
    const Fire *g = of;
    const size_t *n = g->blocks, *f = g->fine;
    for (size_t b = from; b < to; b++) {
        size_t q[3] = {b % n[0] * BLOCK, b / n[0] % n[1] * BLOCK, b / (n[0] * n[1]) * BLOCK}, wide = f[0] - q[0] < BLOCK ? f[0] - q[0] : BLOCK;
        bool any = false;
        if (AT(g->on, b)) for (size_t z = q[2]; z < q[2] + BLOCK && z < f[2] && !any; z++) for (size_t y = q[1]; y < q[1] + BLOCK && y < f[1] && !any; y++) {
            const V2 *row = SPAN(g->fuel, q[0] + f[0] * (y + f[1] * z), wide);
            for (size_t x = 0; x < wide; x++) any |= row[x].c[0] > 0.f;
        }
        AT(g->some, b) = any;
    }
}
/// What burns is hot, and what is hot rises. A draught that feeds itself would end as a jet, too quick for what it carries to be
/// followed.
static void draught(void *of, size_t from, size_t to) {
    const Fire *g = of;
    size_t w = g->n[0], s = w * g->n[1];
    float most_ = g->most, k = (float)FINE;
    for (size_t z = from; z < to; z++) {
        Cell4 *layer = SPAN(g->air->v, z * s, s);
        for (size_t i = 0; i < s; i++) {
            float *c = layer[i].c;
            V3 p = v3((float)(i % w) + 0.5f, (float)(i / w) + 0.5f, (float)z + 0.5f);
            c[3] = mostf(c[3], ease(0.f, 0.35f, lies_at(&g->lies, mul(p, k)).c[0]));
            V3 a = stir_at(g->stir, v3(p.c[0] * 0.13f, p.c[1] * 0.13f + 20.f, p.c[2] * 0.13f - g->t * 0.12f));
            for (int j = 0; j < 3; j++) c[j] += a.c[j] * 0.035f * g->b->churn;
            float v = sqrtf(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]);
            if (v > most_ * 0.7f) {
                float by = (most_ * 0.7f + most_ * 0.3f * (1.f - expf(-(v / most_ - 0.7f) / 0.3f))) / v;
                for (int j = 0; j < 3; j++) c[j] *= by;
            }
        }
    }
}

typedef struct { const Fire *g; const float *lo, *wide; const size_t *size; BurnSeens out; } Looked;
static void looked(void *of, size_t from, size_t to) {
    const Looked *l = of;
    const Fire *g = l->g;
    const float k = (float)FINE, cells = g->b->cells, slim = g->b->slim;
    // How much a place hides: a tongue's thickness of it nearly all.
    float much = 8.f / (slim * cells * 2.f) / k;
    for (size_t i = from; i < to; i++) {
        float x = (float)(i % l->size[0]) + 0.5f, y = (float)(i / l->size[0]) + 0.5f;
        float at = l->lo[0] + x / (float)l->size[0] * l->wide[0], up = l->lo[1] + (1.f - y / (float)l->size[1]) * l->wide[1];
        float qx = (at * cells + g->foot.c[0]) * k, qz = (up * cells + g->foot.c[2]) * k, lets = 1.f, all = 0.f;
        BurnSeen out = {0};
        for (size_t j = 0; j < g->fine[1] * 2; j++) {
            V3 p = v3(qx, (float)j * 0.5f + 0.25f, qz);
            Eight e;
            if (!eight(&g->lies, p, &e)) continue;
            bool any = false;
            for (int n = 0; n < 8; n++) any |= !(e.e[n].c[0] <= 0.f);
            if (!any) continue;
            V2 m = mixed(&e);
            float there = ease(0.02f, 0.16f, m.c[0]) * (0.06f + 0.94f * ease(-0.4f * slim, 2.2f * slim, up + 0.35f * slim * (m.c[1] - 0.5f)));
            if (there <= 0.f) continue;
            // Its own threads, drawn out as it goes: hot here, dark there.
            float hot = m.c[0] * (0.42f + 1.0f * m.c[1]) * (1.f - 0.25f * ease(0.3f, 1.1f, up)), by = there * much * (0.25f + 1.1f * hot) * 0.5f, stays = expf(-by), some = lets * (1.f - stays);
            // Deep red where it goes out, its main colour in its body, white hot where most of it still burns.
            float a = ease(0.08f, 0.40f, hot), b = ease(0.60f, 1.20f, hot);
            out.c[0] += some * (2.6f * b * b);
            out.c[1] += some * ((0.25f + 1.55f * hot) * a * (1.f - 0.55f * b));
            out.c[2] += some * ((0.30f + 0.5f * hot) * (1.f - a));
            Cell4 v = f4_to(air_at(&g->look, f4_at(v3(p.c[0] / k, p.c[1] / k, p.c[2] / k))));
            out.way[0] += v.c[0] * some;
            out.way[1] += v.c[2] * some;
            all += some;
            lets *= stays;
            if (lets < 4e-3f) break;
        }
        out.c[3] = 1.f - lets;
        for (int n = 0; n < 2; n++) out.way[n] = all > 0.f ? out.way[n] / all / cells : 0.f;
        AT(l->out, i) = out;
    }
}

static size_t sixteens(float cells) { return (whole_of(ceilf(cells)) + 15) / 16 * 16; }
void burn_looks(const Burn *b, PlumeSteps steps, const float lo[2], const float wide_[2], const size_t size[2], unsigned threads, BurnEach each, void *of) {
    Mem own;
    mem_open(&own);
    Fire g = {.b = b, .base = b->base * b->cells, .slim = b->slim * b->cells, .most = 4.4f * b->cells / 77.f};
    g.n[0] = g.n[1] = sixteens(b->side * 2.f * b->cells);
    g.n[2] = sixteens((b->high + b->low) * b->cells);
    size_t all = 1, blocks = 1;
    for (int k = 0; k < 3; k++) {
        if (!g.n[k] || g.n[k] > FLOW_WIDE) give_up("a fire with no room, or too much");
        g.fine[k] = g.n[k] * FINE;
        g.blocks[k] = (g.fine[k] + BLOCK - 1) / BLOCK;
        all *= g.fine[k];
        blocks *= g.blocks[k];
    }
    g.slab = g.fine[0] * g.fine[1];
    g.foot = v3((float)g.n[0] / 2.f, (float)g.n[1] / 2.f, b->low * b->cells);
    g.air = flow_new(&own, g.n, true, threads);
    g.stir = stir_new(&own, b->seed ^ 0x6275726eu);
    g.lots = stir_new(&own, b->seed ^ 0x6675656cu);
    SIZED(&own, g.fuel, all);
    SIZED(&own, g.there, all);
    SIZED(&own, g.next, all);
    SIZED(&own, g.from, all);
    SIZED(&own, g.wind, g.air->v.n);
    SIZED(&own, g.some, blocks);
    SIZED(&own, g.on, blocks);
    FlowPush push = {.rise = 0.27f * b->cells / 77.f, .curl = 0.10f * b->churn, .cool = 0.10f, .drag = 0.045f};
    // One no wider than a tongue or two has no parts that go out while others burn.
    g.parts = withinf((b->base / b->slim - 1.f) / 1.6f, 0.3f, 1.f);
    g.low[0] = whole_of(mostf((g.foot.c[2] - g.slim * 0.95f) * (float)FINE / (float)BLOCK, 0.f));
    g.low[1] = whole_of(mostf((g.foot.c[2] + g.slim * HIGH) * (float)FINE / (float)BLOCK, 0.f));
    size_t last = 0, told = 0;
    for (size_t i = 0; i < steps.n; i++) if (AT(steps, i) > last) last = AT(steps, i);
    for (size_t s = 0; s <= last; s++) {
        g.t = (float)s;
        share(g.n[2], 1, threads, felt, &g);
        g.look = air_look(g.wind, g.n);
        g.lies = (Lies){g.fuel.p, {g.fine[0], g.fine[1], g.fine[2]}};
        g.again = (Lies){g.there.p, {g.fine[0], g.fine[1], g.fine[2]}};
        for (size_t i = 0; i < blocks; i++) AT(g.on, i) = wanted(&g, i);
        share(g.fine[2], 1, threads, goes_on, &g);
        share(g.fine[2], 1, threads, burnt, &g);
        V2s t = g.fuel;
        g.fuel = g.next;
        g.next = t;
        share(blocks, 64, threads, marked, &g);
        g.lies.v = g.fuel.p;
        share(g.n[2], 1, threads, draught, &g);
        flow_step(g.air, &push);
        for (; told < steps.n && AT(steps, told) == s; told++) {
            Mem mine;
            mem_open(&mine);
            Looked l = {&g, lo, wide_, size, {0}};
            g.look = air_look(g.air->v, g.n);
            SIZED(&mine, l.out, size[0] * size[1]);
            share(l.out.n, size[0] ? size[0] : 1, threads, looked, &l);
            each(of, told, l.out);
            mem_close(&mine);
        }
    }
    mem_close(&own);
}
