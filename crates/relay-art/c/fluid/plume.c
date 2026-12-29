// What rises from a place: points let go there and carried by the air, a million of them, so that a wisp stays as thin as it was and
// folds over itself instead of blurring away with the air's cells. The C of src/fluid/plume.rs; how the points become a cloud is in
// laid.c.
#include <stdio.h>
#include <time.h>
#include "file/json.h"
#include "fluid/near.h"

enum { WIDER = 16 };             // how many cells wider a step is that a box may get under a ceiling, and by how much more air in all
#define MORE 1.3f

const char *const plume_kinds[PLUME_KINDS + 1] = {"incense", "smoke", "steam", "chimney", "dust", "fire", "torch", "explosion", "magic", NULL};

static const Plume wisp = {
    .n = {48, 48, 128}, .fine = 3, .from = 0.8f, .tall = 0.3f, .rim = 0.85f, .heat = 1.f, .rise = 0.10f, .curl = 0.014f, .cool = 0.006f, .drag = 0.004f, .gust = 0.06f, .gusts = 30.f, .stir = 0.10f, .stirs = 9.f, .calm = 40.f,
    .stray = 0.012f, .thins = {150.f, 110.f}, .points = 1600000, .full = 225, .open = true, .seed = 1,
};
static bool is(Text t, const char *word) { return t.n == strlen(word) && !memcmp(t.p, word, t.n); }
#define BOX(w, h, d) p.n[0] = w, p.n[1] = h, p.n[2] = d
#define THINS(a, b) p.thins[0] = a, p.thins[1] = b
bool plume_named(Text kind, Plume *out) {
    Plume p = wisp;
    if (!kind.n) return false;
    bool blast = is(kind, "blast");
    if (is(kind, "incense")) {
        // A thread that stands straight, then sways, then folds.
    } else if (is(kind, "smoke")) {
        // Stirred no harder than its billows hold together: more makes lace of it.
        BOX(64, 64, 128), p.from = 5.f, p.tall = 0.7f, p.rim = 0.1f, p.rise = 0.035f, p.curl = 0.034f, p.stir = 0.42f, p.stirs = 7.f, p.calm = -4.f, p.gust = 0.12f, p.stray = 0.05f, THINS(50.f, 70.f), p.points = 2200000, p.full = 200;
    } else if (is(kind, "steam")) {
        BOX(64, 64, 96), p.from = 6.f, p.tall = 0.5f, p.rim = 0.1f, p.rise = 0.024f, p.curl = 0.030f, p.cool = 0.02f, p.stir = 0.32f, p.stirs = 6.f, p.calm = -5.f, p.gust = 0.05f, p.stray = 0.09f, THINS(45.f, 40.f), p.full = 160;
    } else if (is(kind, "chimney")) {
        BOX(80, 64, 128), p.from = 5.5f, p.tall = 0.4f, p.rim = 0.1f, p.rise = 0.055f, p.curl = 0.035f, p.stir = 0.30f, p.stirs = 6.f, p.calm = 0.f, p.gust = 0.05f, p.stray = 0.05f, THINS(200.f, 200.f), p.points = 2600000, p.full = 190;
    } else if (is(kind, "dust")) {
        BOX(96, 80, 56), p.from = 7.f, p.tall = 0.4f, p.rim = 0.2f, p.heat = 0.7f, p.rise = 0.02f, p.curl = 0.05f, p.cool = 0.03f, p.drag = 0.03f, p.stir = 0.55f, p.stirs = 6.f, p.calm = -8.f, p.gust = 0.10f, p.gusts = 14.f, p.stray = 0.09f;
        THINS(26.f, 26.f), p.points = 1800000, p.burst = 10, p.blast = 0.95f, p.full = 90, p.tongues = 0.9f, p.open = false;
    } else if (is(kind, "fire")) {
        // It burns on a bed and not in a ball: flat at its foot, torn above it.
        BOX(64, 64, 96), p.from = 11.f, p.tall = 0.14f, p.rim = 0.1f, p.rise = 0.13f, p.curl = 0.075f, p.cool = 0.04f, p.drag = 0.02f, p.stir = 0.70f, p.stirs = 6.f, p.calm = 1.f, p.gust = 0.22f, p.gusts = 14.f, p.stray = 0.04f;
        THINS(16.f, 6.f), p.full = 100, p.tongues = 1.1f, p.burns = true, p.open = false;
    } else if (is(kind, "torch")) {
        BOX(48, 48, 96), p.from = 5.f, p.tall = 0.4f, p.rim = 0.1f, p.rise = 0.17f, p.curl = 0.045f, p.cool = 0.045f, p.drag = 0.02f, p.stir = 0.42f, p.stirs = 5.f, p.calm = 1.f, p.gust = 0.10f, p.gusts = 12.f, p.stray = 0.02f;
        THINS(14.f, 5.f), p.points = 1200000, p.full = 90, p.tongues = 0.8f, p.burns = true;
    } else if (is(kind, "explosion") || blast) {
        BOX(96, 96, 104), p.from = 8.f, p.tall = 1.f, p.rim = 0.1f, p.heat = 1.6f, p.rise = 0.08f, p.curl = 0.05f, p.cool = 0.016f, p.drag = 0.02f, p.stir = 0.8f, p.stirs = 9.f, p.calm = 0.f, p.gust = 0.08f, p.gusts = 14.f, p.stray = 0.03f;
        THINS(130.f, 60.f), p.points = 2400000, p.burst = 12, p.blast = 1.7f, p.swells = 0.7f, p.bursts = 24, p.throws = 6.f, p.lean = 1.f, p.clumps[0] = 22.f, p.clumps[1] = 110.f, p.frays = 0.03f, p.full = 64, p.tongues = 1.5f, p.burns = true;
        p.cools = 58.f, p.open = false, p.ground = blast ? 6.5f : 0.f;       // the same by the ground
    } else if (is(kind, "magic")) {
        BOX(64, 64, 96), p.from = 17.f, p.tall = 0.05f, p.rim = 1.f, p.heat = 0.1f, p.rise = 0.02f, p.curl = 0.01f, p.cool = 0.05f, p.drag = 0.02f, p.stir = 0.75f, p.stirs = 12.f, p.calm = -4.f, p.gust = 0.1f, p.stray = 0.06f;
        THINS(46.f, 22.f), p.swirl = 1.3f, p.arms = 3, p.full = 130, p.burns = true;
    } else return false;
    *out = p;
    return true;
}

Text plume_told(Mem *mem, const Plume *p) {
    JsonOut o = json_out(mem, false);
#define WHOLE(name, x) json_key(&o, name), json_whole(&o, x)
#define REAL(name) json_key(&o, #name), json_real32(&o, p->name)
#define REALS(name, of, many) do { json_key(&o, name); json_open(&o, '['); for (int i = 0; i < many; i++) json_real32(&o, (of)[i]); json_close(&o, ']'); } while (0)
#define FLAG(name) json_key(&o, #name), json_word(&o, p->name ? "true" : "false")
    json_open(&o, '{');
    json_key(&o, "n");
    json_open(&o, '[');
    for (int i = 0; i < 3; i++) json_whole(&o, p->n[i]);
    json_close(&o, ']');
    WHOLE("short", p->brief), WHOLE("fine", p->fine);
    REAL(from), REAL(tall), REAL(rim), REAL(heat), REAL(rise), REAL(curl), REAL(cool), REAL(drag), REAL(gust), REAL(gusts), REAL(stir), REAL(stirs), REAL(calm), REAL(stray);
    REALS("thins", p->thins, 2);
    WHOLE("points", p->points), WHOLE("burst", p->burst), REAL(blast), REAL(swells), WHOLE("bursts", p->bursts), REAL(throws), REAL(ground), REAL(lean);
    REALS("clumps", p->clumps, 2);
    REAL(frays), REAL(swirl), WHOLE("arms", p->arms), REAL(tongues);
    REALS("wind", p->wind.c, 3);
    WHOLE("full", p->full), FLAG(burns), REAL(cools), FLAG(open), WHOLE("seed", p->seed), REAL(shutter);
    json_close(&o, '}');
#undef WHOLE
#undef REAL
#undef REALS
#undef FLAG
    return (Text){(const char *)o.to.p, o.to.n};
}

// ---- its box
float plume_tall_in(const Plume *p) { return (float)(p->n[2] + p->brief); }       // how high, as high as it would be with nothing above it
V3 plume_source(const Plume *p) {
    V3 out;
    // What is blown aside starts by the side the wind comes from.
    for (int k = 0; k < 2; k++) {
        float n = (float)p->n[k];
        out.c[k] = withinf(n / 2.f - withinf(p->wind.c[k] * 8.f, -0.32f, 0.32f) * n, p->from + 2.f, n - p->from - 2.f);
    }
    out.c[2] = p->ground > 0.f ? p->ground : p->blast > 1.f ? mostf((float)p->n[2] * 0.35f, p->from + 1.f)
        // Air comes to a fire from under it too, or it spreads along the floor.
        : p->burns && !p->open ? p->from * p->tall + 9.f : p->from * p->tall + 2.5f;
    return out;
}
float plume_high(const Plume *p) { return plume_tall_in(p) - plume_source(p).c[2]; }
Plume plume_wider(const Plume *p, size_t steps) {
    Plume out = *p;
    out.n[0] += steps * WIDER;
    out.n[1] += steps * WIDER;
    return out;
}
void plume_room(const Plume *p, V3 out[2]) {
    Plume most_ = p->blast > 0.f ? *p : plume_wider(p, PLUME_WIDTHS - 1);
    V3 src = plume_source(&most_);
    float k = 1.f / plume_high(&most_);
    for (int i = 0; i < 3; i++) { out[0].c[i] = -src.c[i] * k; out[1].c[i] = ((float)most_.n[i] - src.c[i]) * k; }
}

typedef struct { const Wide *tree; Tri3s tris; Plume p; V3 src; float high; Floats met; } Roofs;
/// Into something, not out of what it starts in.
static bool into(void *of, const Met *m) { const Roofs *r = of; Tri3 t = AT(r->tris, m->tri); return cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0])).c[2] < 0.f; }
static void roofed(void *of, size_t from, size_t to) {
    Roofs *r = of;
    size_t w = r->p.n[0] / 2;
    for (size_t c = from; c < to; c++) {
        Met m;
        V3 o = v3((float)(c % w * 2 + 1) - r->src.c[0], (float)(c / w * 2 + 1) - r->src.c[1], 0.f);
        AT(r->met, c) = wide_first(r->tree, 0, o, v3(0.f, 0.f, 1.f), r->high, into, r, &m) ? m.t : INFINITY;
    }
}
void plume_roofs(const Plume *p, Tri3s tris, unsigned threads, float out[PLUME_WIDTHS]) {
    Mem own;
    mem_open(&own);
    float high = plume_high(p);
    Tri3s put = {0};
    SIZED(&own, put, tris.n);
    for (size_t i = 0; i < tris.n; i++) for (int k = 0; k < 3; k++) AT(put, i).p[k] = mul(AT(tris, i).p[k], high);
    Bvh tree = bvh_new(&own, put, threads);
    Wide wide_ = bvh_wide(&own, &tree, threads);
    for (size_t i = 0; i < PLUME_WIDTHS; i++) {
        Roofs r = {.tree = &wide_, .tris = tree.tris, .p = plume_wider(p, i), .high = high};
        r.src = plume_source(&r.p);
        // By every other cell: a gap no wider lets little through.
        size_t all = r.p.n[0] * r.p.n[1] / 4;
        SIZED(&own, r.met, all);
        share(all, 256, threads, roofed, &r);
        out[i] = 0.f;
        for (size_t c = 0; c < all; c++) out[i] = mostf(out[i], AT(r.met, c));
    }
    mem_close(&own);
}
/// As it is under a ceiling: its box no higher than that and as much wider, for there it spreads.
Plume plume_under(const Plume *p, const float roofs[PLUME_WIDTHS]) {
    if (!(p->blast > 0.f)) for (size_t i = PLUME_WIDTHS; i-- > 0;) if (isfinite(roofs[i])) {
        Plume q = plume_wider(p, i);
        size_t tall = (whole_of(plume_source(&q).c[2] + roofs[i] + 2.f) + 1 + 15) / 16 * 16;
        if (tall < 32) tall = 32;
        if (tall <= q.n[2] && (float)(q.n[0] * q.n[1] * tall) <= (float)(p->n[0] * p->n[1] * p->n[2]) * MORE) {
            q.brief = q.n[2] - tall;
            q.n[2] = tall;
            return q;
        }
    }
    return *p;
}

// ---- the bursts it goes off in
/// Where from the middle, how wide, from which step on and until which, how fast it is thrown, and how much of all it has.
typedef struct { V3 off; float wide; size_t on[2]; V3 way; float room; } Burst;
LIST(Burst, Bursts);
/// A large one has more, and the one in the middle less, which has nowhere to go.
static float room(const Burst *b) { return powf(b->wide, 2.2f) * (b->way.c[0] == 0.f && b->way.c[1] == 0.f && b->way.c[2] == 0.f ? 0.4f : 1.f); }
/// The first and widest in the middle, the others thrown out of it, each a little later.
static Bursts bursts_of(Mem *mem, const Plume *p) {
    Bursts out = {0};
    for (uint32_t i = 0; i < p->bursts; i++) {
        Burst b = {.wide = p->from * 0.62f, .on = {0, p->burst / 3}};
        if (i) {
#define R(k) strewn_at(i, k, p->seed)
            // Shared out round it, or two go the same way; by a floor none goes down: every third runs along it, and every third
            // straight up and faster.
            bool floor_ = p->ground > 0.f;
            float turn = ((float)i + 0.7f * R(41)) * 2.399963f, z = R(42);
            z = !floor_ ? z * 1.7f - 0.8f : i % 3 == 0 ? 0.62f + 0.36f * z : i % 3 == 1 ? 0.03f + 0.15f * z : 0.28f + 0.34f * z;
            float flat = sqrtf(mostf(1.f - z * z, 0.f));
            V3 d = v3(flat * cosf(turn), flat * sinf(turn), z);
            b.wide = p->from * (0.24f + 0.30f * R(43));
            size_t late = whole_of(R(44) * (float)p->burst * 0.45f), end = late + p->burst * 2 / 5;
            b.on[0] = late;
            b.on[1] = end < p->burst ? end : p->burst;
            b.off = mul(d, p->from * (0.45f + 0.75f * R(45)));
            if (floor_) b.off.c[2] = mostf(b.off.c[2], b.wide * 0.5f - p->ground);
            float r = R(46);
            b.way = mul(d, p->throws * (0.45f + 1.3f * (r * r)) * (1.3f - 0.8f * (b.wide / p->from - 0.24f) / 0.30f) * (floor_ ? i % 3 == 0 ? 1.25f : i % 3 == 1 ? 0.95f : 1.15f : 1.f));
#undef R
        }
        b.room = room(&b);
        PUSH(mem, out, b);
    }
    return out;
}

// ---- letting it rise
typedef struct {
    const Plume *p;
    Flow *flow;
    const Stir *gust, *stir;
    Bursts going;                // those that go off now
    float rooms;                 // and how much of all they have
    V3 src;
    size_t s;
    bool on, bursts;
    PlumePoints points;
    size_t first;
    const Walls *walls;
    AirLook look;
} Blow;

/// The room's own air, slowly changing, so that nothing is quite even; and what comes from the source.
static void stirred(void *of, size_t from, size_t to) {
    const Blow *g = of;
    const Plume *o = g->p;
    size_t w = g->flow->n[0], slab = w * g->flow->n[1];
    // It is as fast as said from the first, and kept so against what slows it.
    float t = (float)g->s, k = 1.f / mostf(o->gusts, 1.f), r2 = mostf(o->from, 1.6f), part = g->s == 0 ? 1.f : o->drag;
    V3 src = g->src;
    for (size_t z = from; z < to; z++) {
        Cell4 *layer = SPAN(g->flow->v, z * slab, slab);
        for (size_t j = 0; j < slab; j++) {
            float *c = layer[j].c;
            V3 p = v3((float)(j % w) + 0.5f, (float)(j / w) + 0.5f, (float)z + 0.5f);
            V3 a = stir_at(g->gust, v3(p.c[0] * k * 4.f + t * 0.011f, p.c[1] * k * 4.f - t * 0.007f, p.c[2] * k * 4.f - t * 0.05f));
            for (int i = 0; i < 3; i++) c[i] += (a.c[i] * o->gust + (g->s == 0 ? o->wind.c[i] : 0.f)) * part;
            if (o->lean > 0.f) c[0] += o->lean * mostf((p.c[2] - src.c[2]) / (float)g->flow->n[2], 0.f) * part;
            for (size_t n = 0; n < g->going.n; n++) {
                const Burst *b = &AT(g->going, n);
                V3 q = v3(p.c[0] - src.c[0] - b->off.c[0], p.c[1] - src.c[1] - b->off.c[1], p.c[2] - src.c[2] - b->off.c[2]);
                float l = sqrtf(q.c[0] * q.c[0] + q.c[1] * q.c[1] + q.c[2] * q.c[2]), near = withinf(1.4f - l / b->wide, 0.f, 1.f);
                if (near > 0.f) {
                    c[3] += mostf(o->heat - c[3], 0.f) * near;
                    // A small one is thrown on, not blown apart.
                    float out = o->blast * sqrtf(b->wide / o->from) / mostf(l, 0.5f);
                    for (int i = 0; i < 3; i++) c[i] += (q.c[i] * out + b->way.c[i]) * near;
                }
            }
            if (!g->on || g->bursts) continue;
            V3 q = v3(p.c[0] - src.c[0], p.c[1] - src.c[1], p.c[2] - src.c[2]);
            float u = q.c[2] / (r2 * mostf(o->tall, 0.25f) + 0.8f), near = withinf(1.4f - sqrtf((q.c[0] * q.c[0] + q.c[1] * q.c[1]) / (r2 * r2) + u * u), 0.f, 1.f);
            if (near > 0.f) {
                c[3] += mostf(o->heat - c[3], 0.f) * near;
                if (o->blast > 0.f) {
                    float l = mostf(sqrtf(q.c[0] * q.c[0] + q.c[1] * q.c[1] + q.c[2] * q.c[2]), 0.5f);
                    for (int i = 0; i < 3; i++) c[i] += q.c[i] / l * o->blast * near * (i == 2 && o->blast < 1.f ? 0.2f : 1.f);
                }
            }
        }
    }
}

#define TAU 6.28318530717958647692528676655900577f
static PlumePoint let_go(const Blow *g, uint32_t id) {
    const Plume *p = g->p;
    uint32_t step = (uint32_t)g->s;
#define R(k) ((float)strewn(id ^ strewn(p->seed ^ step * 0x85ebca6bu ^ (uint32_t)(k) * 0x9e3779b9u)) / 4294967296.f)
    float turn, r3 = R(3), r4 = R(4), r5 = R(5);
    if (p->arms) {
        float some = floorf(R(1) * (float)p->arms) + (R(20) + R(21) + R(22) - 1.5f) * 0.09f;
        turn = (some / (float)p->arms - ((float)g->s + r5) * 0.004f) * TAU;
    } else turn = R(1) * TAU;
    float out = (R(2) < p->rim ? 0.86f + 0.14f * r3 : sqrtf(r3)) * p->from, o = out / mostf(p->from, 1e-3f);
    float up = (r4 * 2.f - 1.f) * p->from * p->tall * sqrtf(mostf(1.f - o * o * 0.8f, 0.05f));
    // A fire or a cloud of smoke has no edge where it starts: most of it comes from the middle.
    if (p->rim < 0.15f && !p->arms && !p->burst) {
        float far = sqrtf(-2.f * logf(1.f - 0.94f * r3)) * 0.42f, b = (r4 + R(15) + R(16)) * 2.f / 3.f - 1.f;
        out = far * p->from;
        up = (b * 1.5f + far * far * 0.8f) * p->from * p->tall;
    }
    float ct = cosf(turn), st = sinf(turn);
    V3 at = v3(g->src.c[0] + out * ct, g->src.c[1] + out * st, g->src.c[2] + up);
    if (p->bursts) {
        // From one of those that go off now, a large one more often; from all of its ball alike.
        float lot = R(17) * g->rooms, z = r4 * 2.f - 1.f, far = cbrtf(r3), flat = sqrtf(mostf(1.f - z * z, 0.f)) * far;
        const Burst *b = NULL;
        for (size_t i = 0; i < g->going.n; i++) { b = &AT(g->going, i); lot -= b->room; if (lot <= 0.f) break; }
        if (b) at = v3(g->src.c[0] + b->off.c[0] + b->wide * (flat * ct), g->src.c[1] + b->off.c[1] + b->wide * (flat * st), g->src.c[2] + b->off.c[2] + b->wide * (z * far));
    }
    if (p->ground > 0.f) at.c[2] = fabsf(at.c[2]);
    // Fuel comes in patches that wander: the more there is, the longer it burns.
    float lasts = 1.f;
    if (p->tongues > 0.f) {
        float k = 5.5f / p->from;
        V3 a = stir_at(g->stir, v3(at.c[0] * k, at.c[1] * k, at.c[2] * k + ((float)g->s + r5) * 0.09f));
        if (p->cools > 0.f) {
            // Large ones with small ones in them: what bursts is torn finer than what burns.
            V3 fine = stir_at(g->stir, v3(at.c[0] * k * 2.7f + 9.f, at.c[1] * k * 2.7f, at.c[2] * k * 2.7f));
            for (int i = 0; i < 3; i++) a.c[i] = a.c[i] * 0.8f + fine.c[i] * 0.55f;
        }
        // And there is less of it by the rim.
        float by = leastf(out / p->from, 1.f);
        lasts = withinf(1.f + p->tongues * (a.c[0] * 0.75f + a.c[1] * 0.3f), 0.18f, 2.4f) * (!p->burst ? 1.f - 0.7f * (by * by) : p->cools > 0.f ? 1.35f - 0.8f * leastf(sqrtf(out * out + up * up), p->from) / p->from : 1.f);
    }
    // Straying is as a bell: the sum of a few even ones.
#define BELL(k) ((R(k) + R((k) + 1) + R((k) + 2)) * 2.f - 3.f)
    return (PlumePoint){.at = at, .born = (float)g->s + r5, .off = v3(BELL(6), BELL(9), BELL(12)), .lasts = lasts, .lives = 1.f};
#undef BELL
#undef R
}
static void lets(void *of, size_t from, size_t to) {
    const Blow *g = of;
    for (size_t i = from; i < to; i++) {
        PlumePoint q = let_go(g, (uint32_t)(g->first + i));
        if (g->walls) q.at = walls_along(g->walls, g->src, q.at);
        AT(g->points, g->first + i) = q;
    }
}
static void out_of_it(void *of, size_t from, size_t to) { const Blow *g = of; for (size_t i = from; i < to; i++) { V3 *at = &AT(g->points, i).at; *at = walls_out(g->walls, *at); } }

static void carried(void *of, size_t from, size_t to) {
    const Blow *g = of;
    const Plume *o = g->p;
    const Walls *w = g->walls;
    V3 src = g->src, drift = g->flow->drift;
    float t = (float)g->s, high = src.c[2], tall = plume_tall_in(o) * 0.8f;
    F4 drifts = f4_at(drift);
    PlumePoint *all = SPAN(g->points, from, to - from);
    for (size_t n = 0; n < to - from; n++) {
        PlumePoint *p = all + n;
        // One let go within this step has only the rest of it to go: or they rise in beads.
        float part = leastf(t + 1.f - p->born, 1.f);
        size_t cell = w ? near_cell(w, p->at) : 0;
        Cell4 m;
        if (w && near_beside(w, cell)) m = walls_look(w, &g->look, p->at);
        else { F4 at = f4_at(p->at); m = f4_to(air_at(&g->look, at + (air_at(&g->look, at) - drifts) * f4_all(0.5f * part))); }
        // Finer whirls come in with height, and are as strong as the air there is fast.
        float up = withinf((p->at.c[2] - high - o->calm) / (o->calm + 12.f), 0.f, 1.f), fast = leastf(sqrtf(m.c[0] * m.c[0] + m.c[1] * m.c[1] + m.c[2] * m.c[2]), 1.5f), much = o->stir * up * (0.35f + 0.65f * fast);
        V3 go = v3(m.c[0], m.c[1], m.c[2]);
        if (much > 0.f) {
            float k = 4.f / o->stirs;
            V3 a = stir_at(g->stir, v3(p->at.c[0] * k, p->at.c[1] * k, p->at.c[2] * k - t * 0.06f));
            V3 b = stir_at(g->stir, v3(p->at.c[0] * k * 2.3f + 7.1f, p->at.c[1] * k * 2.3f, p->at.c[2] * k * 2.3f - t * 0.1f));
            for (int i = 0; i < 3; i++) go.c[i] += (a.c[i] + b.c[i] * 0.45f) * much;
        }
        if (o->swirl > 0.f) {
            // Led round the middle and up whatever the air does, in a ring that draws in as it rises.
            float qx = p->at.c[0] - src.c[0], qy = p->at.c[1] - src.c[1], r = mostf(hypotf(qx, qy), 0.5f), rise = withinf((p->at.c[2] - high) / tall, 0.f, 1.f);
            float ring = o->from * (1.f - 0.6f * rise * (2.f - rise)) * (0.8f + 0.2f * (p->off.c[1] * 0.3f + 1.f)), turn = o->swirl / r, draw = (ring - r) * 0.06f / r;
            go.c[0] += -qy * turn + qx * draw;
            go.c[1] += qx * turn + qy * draw;
            go.c[2] += o->swirl * (0.55f + 0.3f * rise);
        }
        // Told from the box, which goes with what it comes from.
        V3 on = sub(go, drift);
        if (w && near_meets(w, cell, near_aside(w, cell, p->at), on.c)) {
            V3 to_ = walls_along(w, p->at, v3(p->at.c[0] + on.c[0] * part, p->at.c[1] + on.c[1] * part, p->at.c[2] + on.c[2] * part));
            for (int i = 0; i < 3; i++) p->went.c[i] = (to_.c[i] - p->at.c[i]) / mostf(part, 1e-3f) + drift.c[i];
            p->at = to_;
            continue;
        }
        p->went = go;
        for (int i = 0; i < 3; i++) p->at.c[i] += on.c[i] * part;
        if (o->ground > 0.f) p->at.c[2] = fabsf(p->at.c[2]);
    }
}
/// What it has thrown out by now hangs together in clumps, some of which are gone long before others.
static void clumped(void *of, size_t from, size_t to) {
    const Blow *g = of;
    float k = 4.f / g->p->clumps[0];
    for (size_t i = from; i < to; i++) {
        PlumePoint *p = &AT(g->points, i);
        V3 a = stir_at(g->stir, v3(p->at.c[0] * k + 3.1f, p->at.c[1] * k, p->at.c[2] * k)), b = stir_at(g->stir, v3(p->at.c[0] * k * 2.2f, p->at.c[1] * k * 2.2f + 5.7f, p->at.c[2] * k * 2.2f));
        p->lives = withinf(1.3f + 0.8f * a.c[0] + 0.35f * b.c[1], 0.5f, 2.4f);
    }
}

static Tri3s placed(Mem *mem, const Plume *p, Tri3s of) {
    V3 from = plume_source(p);
    float k = plume_high(p);
    Tri3s out = {0};
    SIZED(mem, out, of.n);
    for (size_t i = 0; i < of.n; i++) for (int c = 0; c < 3; c++) AT(out, i).p[c] = add(from, mul(AT(of, i).p[c], k));
    return out;
}
/// Puts up what stands there from now on, in memory of its own: `ours` is what the last one had.
static bool stands_now(Blow *g, const PlumeStand *stand, Mem *ours, unsigned threads) {
    const Plume *p = g->p;
    Flow *f = g->flow;
    mem_close(ours);
    mem_open(ours);
    f->walls = NULL;
    f->dragged = (FlowDrags){0};
    Tri3s tris = stand->tris(stand->of, ours), was = {0}, now = placed(ours, p, tris);
    f->drift = mul(stand->drift, plume_high(p));
    if (stand->was && tris.n) was = stand->was(stand->of, ours);
    bool moved = was.n && was.n == tris.n, lost = false;
    V3 src = plume_source(p);
    g->src = src;
    // Whether all of its box is within something, so that no side of it is there to be met: over open ground it is half of once round.
    if (now.n && !walls_any(p->n, now)) {
        Winding in = winding_new(ours, now, threads);
        lost = fabsf(winding_at(&in, src)) > 0.75f;
    } else if (now.n) {
        const Walls *w = walls_new(ours, p->n, p->open, now, threads);
        // Where it starts when its source is in or against something: straight up from there, where air is.
        V3 at;
        if (w && walls_free(w, src, 0.35f, &at) && at.c[2] < (float)p->n[2] * 0.5f) { f->walls = w; g->src = at; }
        else lost = w != NULL;
    }
    // How it goes is told from the box; the air's own speed is told from the room.
    if (f->walls && moved) {
        f->dragged = walls_dragged(ours, f->walls, placed(ours, p, was), now, stand->steps);
        for (size_t i = 0; i < f->dragged.n; i++) AT(f->dragged, i).by = add(AT(f->dragged, i).by, f->drift);
    }
    return lost;
}

void plume_blow(const Plume *p, PlumeSteps steps, PlumeStands stands, unsigned threads, PlumeEach each, void *of) {
    if (!p->fine || p->points > UINT32_MAX) give_up("a plume that is none");
    Mem own, ours, mine;
    mem_open(&own);
    mem_open(&ours);
    Blow g = {.p = p, .flow = flow_new(&own, p->n, p->open, threads), .gust = stir_new(&own, p->seed), .stir = stir_new(&own, p->seed ^ 0x5bd1e995u), .src = plume_source(p)};
    size_t last = 0, told = 0;
    for (size_t i = 0; i < steps.n; i++) if (AT(steps, i) > last) last = AT(steps, i);
    // Points that are never seen are not let go: what is left of them at the last step is too thin.
    size_t lasts = whole_of((p->thins[0] + p->thins[1] * 6.f) * (1.f + p->tongues * 0.7f)), alive = p->burst ? p->burst : last + 1;
    if (lasts < 1) lasts = 1;
    if (alive > lasts) alive = lasts;
    size_t over = alive < p->full ? alive : p->full, a_step = p->points / (over ? over : 1);
    if (!a_step) a_step = 1;
    SIZED(&own, g.points, a_step * (alive < last + 1 ? alive : last + 1));
    g.points.n = 0;
    FlowPush push = {p->rise, p->curl, p->cool, p->drag, p->wind};
    bool lost = false;
    Bursts bursts = bursts_of(&own, p);
    g.bursts = bursts.n > 0;
    float all_rooms = 0.f;
    for (size_t i = 0; i < bursts.n; i++) all_rooms += AT(bursts, i).room * (float)(AT(bursts, i).on[1] - AT(bursts, i).on[0]);
    all_rooms = mostf(all_rooms, 1e-6f);
    for (size_t s = 0; s <= last; s++) {
        g.s = s;
        for (size_t i = 0; i < stands.n; i++) if (AT(stands, i).from == s) {
            lost |= stands_now(&g, &AT(stands, i), &ours, threads);
            g.walls = g.flow->walls;
            if (g.walls) share(g.points.n, 4096, threads, out_of_it, &g);
            break;
        }
        g.on = !p->burst || s < p->burst;
        g.going.n = 0;
        g.rooms = 0.f;
        g.flow->swells.n = 0;
        if (p->swells > 0.f && !bursts.n && g.on) PUSH(&own, g.flow->swells, ((FlowSwell){g.src, p->from, p->swells}));
        for (size_t i = 0; i < bursts.n; i++) {
            Burst b = AT(bursts, i);
            if (b.on[0] > s || s >= b.on[1]) continue;
            PUSH(&own, g.going, b);
            g.rooms += b.room;
            PUSH(&own, g.flow->swells, ((FlowSwell){add(g.src, b.off), b.wide, p->swells}));
        }
        share(g.flow->n[2], 1, threads, stirred, &g);
        flow_step(g.flow, &push);
        if (g.on) {
            // As many as there is room for in what goes off now, or its last small ones would have a great part of all.
            size_t now = bursts.n ? whole_of(g.rooms / all_rooms * (float)(a_step * p->burst)) : a_step;
            g.first = g.points.n;
            SIZED(&own, g.points, g.first + now);
            share(now, 2048, threads, lets, &g);
        }
        g.look = air_look(g.flow->v, g.flow->n);
        share(g.points.n, 8192, threads, carried, &g);
        if (p->clumps[0] > 0.f && s == whole_of(p->clumps[1])) share(g.points.n, 8192, threads, clumped, &g);
        // Each strays by as much as its time, always the same way, so it blurs and never flickers.
        for (; told < steps.n && AT(steps, told) == s; told++) {
            mem_open(&mine);
            Cloud c = plume_laid(&mine, p, g.points, s, g.walls, threads);
            c.lost = lost;
            PlumeMoved moved = {p, g.points, s, threads};
            each(of, told, &c, &moved);
            mem_close(&mine);
        }
        // The oldest are let go of, some steps' worth at a time.
        if (g.points.n > a_step * (alive + 64)) {
            g.points.n -= a_step * 64;
            memmove(g.points.p, g.points.p + a_step * 64, g.points.n * sizeof *g.points.p);
        }
    }
    mem_close(&ours);
    mem_close(&own);
}

// ---- how its points move
typedef struct { const PlumeMoved *m; size_t n; PlumeTo to; void *of; V3 src; float k; Sum3s all; pthread_mutex_t lock; } Summed;
static void summed(void *of, size_t from, size_t to) {
    Summed *g = of;
    Mem own;
    mem_open(&own);
    Sum3s all = {0};
    SIZED(&own, all, g->n);
    for (size_t j = from; j < to; j++) {
        const PlumePoint *p = &AT(g->m->points, j);
        float left[2];
        plume_left(g->m->of, p, g->m->step, left);
        size_t i;
        int64_t v[3];
        if (left[0] > 0.02f && g->to(g->of, mul(sub(p->at, g->src), g->k), mul(p->went, g->k), left[0], &i, v)) for (int k = 0; k < 3; k++) AT(all, i).c[k] = (int64_t)((uint64_t)AT(all, i).c[k] + (uint64_t)v[k]);
    }
    // Whole numbers: which thread is first is all the same.
    pthread_mutex_lock(&g->lock);
    for (size_t i = 0; i < g->n; i++) for (int k = 0; k < 3; k++) AT(g->all, i).c[k] = (int64_t)((uint64_t)AT(g->all, i).c[k] + (uint64_t)AT(all, i).c[k]);
    pthread_mutex_unlock(&g->lock);
    mem_close(&own);
}
Sum3s plume_sums(Mem *mem, const PlumeMoved *m, size_t n, PlumeTo to, void *of) {
    Summed g = {.m = m, .n = n, .to = to, .of = of, .src = plume_source(m->of), .k = 1.f / plume_high(m->of), .lock = PTHREAD_MUTEX_INITIALIZER};
    SIZED(mem, g.all, n);
    memset(g.all.p, 0, n * sizeof *g.all.p);
    share(m->points.n, (size_t)1 << 17, m->threads, summed, &g);
    pthread_mutex_destroy(&g.lock);
    return g.all;
}

// ---- made once and kept
typedef struct { Mem *mem; const PlumeKeep *keep; Bytes keys; Clouds out; } Keeping;
static void kept(void *of, size_t i, const Cloud *c, const PlumeMoved *moved) {
    (void)moved;
    Keeping *g = of;
    g->keep->put(g->keep->of, SPAN(g->keys, i * 32, 32), c);
    PUSH(g->mem, g->out, cloud_copy(g->mem, c));
}
Clouds plume_at(Mem *mem, const Plume *p, PlumeSteps steps, PlumeStands stands, unsigned threads, const PlumeKeep *keep) {
    Keeping g = {.mem = mem, .keep = keep};
    Text told = plume_told(mem, p);
    // It is what stood there up to its step that made it so.
    for (size_t i = 0; i < steps.n; i++) {
        Bytes b = {0};
        char step[32];
        int n = snprintf(step, sizeof step, "|%zu", AT(steps, i));
        bytes_put(mem, &b, "plume 3|", 8);
        bytes_put(mem, &b, told.p, told.n);
        bytes_put(mem, &b, step, (size_t)n);
        for (size_t j = 0; j < stands.n; j++) {
            const PlumeStand *w = &AT(stands, j);
            if (w->from > AT(steps, i)) continue;
            uint64_t from = w->from;
            float ago = w->was ? w->steps : 0.f;
            bytes_put(mem, &b, &from, 8);
            bytes_put(mem, &b, w->key, 32);
            bytes_put(mem, &b, w->drift.c, 12);
            bytes_put(mem, &b, &ago, 4);
        }
        keep->sign(keep->of, b.p, b.n, bytes_more(mem, &g.keys, 32));
    }
    Clouds found = {0};
    for (size_t i = 0; i < steps.n; i++) {
        Cloud c;
        if (keep->had(keep->of, SPAN(g.keys, i * 32, 32), mem, &c)) PUSH(mem, found, c);
    }
    if (found.n == steps.n) return found;
    // A picture's one moment is on the disk too. Of a film the points are shared out over all its moments, so none is another's.
    bool one = steps.n == 1;
    Cloud c;
    if (one && keep->had_disk && keep->had_disk(keep->of, g.keys.p, mem, &c)) {
        keep->put(keep->of, g.keys.p, &c);
        PUSH(mem, g.out, c);
        return g.out;
    }
    struct timespec a, b;
    clock_gettime(CLOCK_MONOTONIC, &a);
    plume_blow(p, steps, stands, threads, kept, &g);
    clock_gettime(CLOCK_MONOTONIC, &b);
    if (one && keep->put_disk && g.out.n) keep->put_disk(keep->of, g.keys.p, &AT(g.out, 0), (double)(b.tv_sec - a.tv_sec) + (double)(b.tv_nsec - a.tv_nsec) * 1e-9);
    return g.out;
}
