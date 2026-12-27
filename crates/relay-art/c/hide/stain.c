// src/hide/stain.rs in C, but for its coats (coats.c).
#include "hide/work.h"

/// How a kind is made of drops, runs and streaks: how many a square metre. wide: radii in millimetres, few of the largest; tall: how tall
/// for that; blots: large ones with an uneven edge; long_: how much longer than wide along the way it flew; patchy: 0 even to 1.
typedef struct { const char *kind; float drops, wide[2], tall, blots, runs, streaks, long_, patchy; } Make;
static const Make MAKES[] = {
    {"blood", 15000.f, {0.2f, 4.2f}, 0.14f, 150.f, 110.f, 0.f, 1.0f, 1.0f},
    {"spatter", 24000.f, {0.16f, 3.6f}, 0.14f, 16.f, 10.f, 0.f, 2.6f, 1.0f},
    {"runs", 500.f, {0.3f, 2.0f}, 0.14f, 25.f, 260.f, 0.f, 0.6f, 0.6f},
    {"smear", 900.f, {0.2f, 1.6f}, 0.14f, 0.f, 0.f, 5200.f, 1.6f, 0.6f},
    {"soaked", 2500.f, {0.25f, 3.0f}, 0.14f, 0.f, 45.f, 0.f, 0.6f, 0.8f},
    {"wet", 26000.f, {0.35f, 2.3f}, 0.42f, 0.f, 55.f, 0.f, 0.25f, 0.5f},
    {"sweat", 60000.f, {0.18f, 1.0f}, 0.5f, 0.f, 14.f, 0.f, 0.15f, 0.6f},
    {"mud", 3500.f, {0.6f, 7.0f}, 0.3f, 30.f, 0.f, 0.f, 0.8f, 0.6f},
    {NULL, 0.f, {0.2f, 2.f}, 0.14f, 0.f, 0.f, 0.f, 0.6f, 0.6f},
};
enum { GRAIN = 256, SMALL_GRAIN = 8 };
static const uint32_t STRIDE = 2654435761u;

static float clumped(V3 p, uint32_t seed) {
    static const uint32_t of[3] = {73856093u, 19349663u, 83492791u};
    V3 c, t;
    float sum = 0.f;
    for (int k = 0; k < 3; k++) { c.c[k] = floorf(p.c[k]); t.c[k] = ease(p.c[k] - c.c[k]); }
    for (uint32_t i = 0; i < 8; i++) {
        uint32_t h = seed;
        float by = 1.f;
        for (int k = 0; k < 3; k++) {
            uint32_t b = i >> k & 1;
            h = rotl(h, 9) ^ ((uint32_t)to_i32(c.c[k]) + b) * of[k];
            by *= b ? t.c[k] : 1.f - t.c[k];
        }
        sum += chance(h, 3) * by;
    }
    return sum;
}
/// Clumps some centimetres wide, 0 to 1, for what does not fall evenly.
static float clump(V3 p, float size, uint32_t seed) {
    V3 a = v3(p.c[0] / size, p.c[1] / size, p.c[2] / size);
    return 0.65f * clumped(a, seed) + 0.35f * clumped(mul(a, 2.3f), seed ^ 0x77);
}
/// Up over the skin, turned: the frame a `turn` is said in.
static V3 way_of(V3 up, float turn) {
    V3 y = flat(fabsf(up.c[2]) > 0.96f ? v3(0.f, -signf(up.c[2]), 0.f) : v3(0.f, 0.f, 1.f), up), x = cross(y, up);
    float t = to_radians(turn);
    return add(mul(y, cosf(t)), mul(x, sinf(t)));
}

/// One place of one call.
typedef struct { HideStroke run; HideDot end; } Ran;
LIST(Ran, Rans);
typedef struct {
    Mem *m; const HideGround *g; const RStainRecipe *h; const HideWhere *at; Make k; uint32_t seed; float s, much, size, mm, rim, reach; bool clear, runs;
    HideDots *dots; Rans *ran; HideStrokes *strokes;
} Lays;
static bool here(const Lays *a, uint32_t i, uint32_t salt, HideFoot *f) {
    const HideWhere *w = a->at;
#define OWN(j) chance(a->seed ^ salt, i * 8 + (j))
    if (w->word) *f = hide_any(a->g, a->seed ^ salt, i);
    else {
        // Thick in the middle and thrown past the edge a little.
        float t = OWN(0) * TAU_F, off = a->rim + powf(OWN(1), 0.75f) * w->r * 1.15f;
        V3 x = way_of(w->up, 0.f);
        if (!hide_near(a->g, on(on(w->at, x, off * cosf(t)), cross(w->up, x), off * sinf(t)), (w->r + a->rim) * 0.8f, f)) return false;
    }
    float by;
    if (w->word) { HideHung hang; hide_hang(a->g, f, &hang); by = hide_on(w, a->g, f, &hang); }
    else by = dot(f->up, w->up) < -0.35f ? 0.f : powf(withinf(1.15f - mostf(len(sub(f->at, w->at)) - a->rim, 0.f) / w->r, 0.f, 1.f), 0.7f);
    float c = clump(f->at, 0.045f * a->s, a->seed ^ 0xb1);
    by = by * (1.f - a->k.patchy + a->k.patchy * ease((c - 0.42f) / 0.22f) * 1.6f);
    return OWN(2) < by;
#undef OWN
}
/// Which way a drop at a place flew: as said, or out from the middle.
static V3 flew(const Lays *a, const HideFoot *f, float own) {
    if (a->h->turn.is) return way_of(f->up, (float)a->h->turn.v + 24.f * (own - 0.5f));
    if (!a->at->word) { V3 d = sub(f->at, a->at->at); if (len(d) > 1e-4f) return flat(d, f->up); }
    return way_of(f->up, 360.f * own);
}
static void drops(void *of, size_t from, size_t to) {
    const Lays *a = of;
    HideFoot f;
    for (size_t q = from; q < to; q++) {
        uint32_t i = (uint32_t)q;
        if (!here(a, i, 0x11, &f)) continue;
        float own[4];
        for (uint32_t j = 0; j < 4; j++) own[j] = chance(a->seed ^ 0x3c, i * 8 + j);
        // Mist, many small, a few large.
        float r = a->mm * a->k.wide[0] * powf(a->k.wide[1] / a->k.wide[0], powf(own[0], 2.6f));
        float far = a->at->word ? 0.5f : withinf((len(sub(f.at, a->at->at)) - a->rim) / a->reach, 0.f, 1.2f);
        float long_ = 1.f + a->k.long_ * own[1] * own[1] * (0.4f + far);
        float tall = leastf(r * a->k.tall, 0.55e-3f * mostf(a->s, 1.f)) * (a->clear ? 1.f : 0.5f + 0.5f * own[3]);
        PUSH(a->m, a->dots[from / GRAIN], (HideDot){HIDE_SPOT_DROP, f.at, f.up, flew(a, &f, own[2]), long_, r / sqrtf(long_), tall, a->seed ^ i * STRIDE});
    }
}
/// A blot is some drops run into one another.
static void blots(void *of, size_t from, size_t to) {
    const Lays *a = of;
    HideFoot f, n;
    for (size_t q = from; q < to; q++) {
        uint32_t i = (uint32_t)q;
        float r = a->mm * (3.f + 15.f * sq(chance(a->seed ^ 0x91, i * 80)));
        if (!here(a, i, 0x22, &f)) continue;
        for (uint32_t j = 0; j < 16; j++) {
            float own[5];
            for (uint32_t k = 0; k < 5; k++) own[k] = chance(a->seed ^ 0x91 ^ j * 7919, i * 80 + 8 + k);
            // Close round its middle, and thrown off it.
            if (!hide_near(a->g, on(f.at, way_of(f.up, 360.f * own[0]), j ? r * (0.45f + 1.7f * sq(own[1])) : 0.f), r, &n)) continue;
            PUSH(a->m, a->dots[from / SMALL_GRAIN], (HideDot){HIDE_SPOT_DROP, n.at, n.up, way_of(n.up, 360.f * own[2]), 1.f + 0.5f * own[3], r * (j ? 0.08f + 0.5f * own[4] * own[4] : 0.8f), 0.3e-3f * a->s, a->seed ^ (i * 16 + j) * STRIDE});
        }
    }
}
/// One run: down as the skin lies, wandering, to where it dries or would fall off, with a bead at its end.
static bool run(Mem *m, const HideGround *g, const HideFoot *from, float wide, float long_, uint32_t seed, float tall, Ran *out) {
    float step = leastf(0.004f * g->s, long_ / 5.f), side = 0.f;
    HideFoot at = *from, n;
    V3s p = {0};
    PUSH(m, p, at.at);
    V3 d = v3(0.f, 0.f, -1.f);
    uint32_t steps = to_u32(long_ / step);
    for (uint32_t k = 0; k < steps; k++) {
        side = side * 0.75f + (chance(seed, k) - 0.5f) * 0.55f;
        V3 down = sub(v3(0.f, 0.f, -1.f), mul(at.up, -at.up.c[2]));
        // On a flat top it stands; it clings on under an edge, until that is a ceiling.
        if (len(down) < 0.12f || at.up.c[2] < -0.94f) break;
        d = unit(add(mul(d, 0.35f), add(unit(down), mul(cross(at.up, unit(down)), side))));
        // Over the lip of a fold it goes on below it.
        if (!hide_step(g, &at, d, step, &n) && !(hide_near(g, add(on(at.at, d, step), v3(0.f, 0.f, -step)), 1.6f * step, &n) && n.at.c[2] < at.at.c[2] - 0.3f * step && dot(n.up, at.up) > -0.5f)) break;
        at = n;
        PUSH(m, p, at.at);
    }
    if (p.n < 5) return false;
    p = hide_smooth(m, p, 2);
    float all = (float)p.n - 1.f;
    out->run = (HideStroke){.line = HIDE_LINE_RUN, .at = p, .seed = seed};
    for (size_t i = 0; i < p.n; i++) {
        float t = (float)i / all, w = wide * (0.8f + 0.4f * chance(seed ^ 0x19, (uint32_t)i / 5)) * (1.15f - 0.45f * t);
        PUSH(m, out->run.wide, w);
        PUSH(m, out->run.deep, w * tall * (0.55f + 0.45f * t));
    }
    out->end = (HideDot){HIDE_SPOT_DROP, at.at, at.up, flat(d, at.up), 1.5f, wide * 1.05f, wide * (tall * 2.2f), seed};
    return true;
}
/// Down over the skin from where enough of it lies.
static void running(void *of, size_t from, size_t to) {
    const Lays *a = of;
    HideFoot f;
    for (size_t q = from; q < to; q++) {
        uint32_t i = (uint32_t)q;
        if (!here(a, i, 0x33, &f)) continue;
        float o = chance(a->seed ^ 0x57, i * 64), l = chance(a->seed ^ 0x57, i * 64 + 1);
        float wide = a->mm * (0.7f + 2.0f * o * o) * (a->clear ? 1.2f : a->runs ? 1.9f : 1.3f);
        float long_ = (0.02f + 0.16f * l * l) * a->s * (0.5f + a->much) * (a->runs ? 1.7f : 1.f);
        Ran one;
        if (run(a->m, a->g, &f, wide, long_, a->seed ^ i * 40503, a->clear ? 0.35f : 0.16f, &one)) PUSH(a->m, a->ran[from / SMALL_GRAIN], one);
    }
}
/// One wipe is a hand's width of thin streaks side by side.
static void wiping(void *of, size_t from, size_t to) {
    const Lays *a = of;
    const HideGround *g = a->g;
    HideFoot f, at, n;
    for (size_t q = from; q < to; q++) {
        uint32_t i = (uint32_t)q;
#define OWN(j) chance(a->seed ^ 0xa3, i * 16 + (j))
        float turn = (float)(a->h->turn.is ? a->h->turn.v : 180.) + 34.f * (OWN(0) - 0.5f), long_ = (0.05f + 0.13f * OWN(1)) * a->s * a->size, broad = (0.016f + 0.05f * OWN(2)) * a->s * a->size;
#undef OWN
        if (!here(a, i, 0x44, &f)) continue;
        V3 side = cross(f.up, way_of(f.up, turn));
        for (uint32_t j = 0; j < 40; j++) {
            float own[3];
            for (uint32_t k = 0; k < 3; k++) own[k] = chance(a->seed ^ 0xa3 ^ i * 977, j * 8 + k);
            float across = own[0] * 2.f - 1.f;
            if (!hide_near(g, on(f.at, side, across * broad / 2.f), broad, &at)) continue;
            float l = long_ * (0.35f + 0.65f * own[1]) * (1.f - 0.45f * across * across), step = mostf(l / 16.f, 1e-4f);
            V3s p = {0};
            PUSH(a->m, p, at.at);
            for (uint32_t k = 0; k < 16; k++) {
                V3 d = way_of(at.up, turn + 10.f * (chance(a->seed ^ i, k / 4 + 90) - 0.5f) + 30.f * ((float)k / 16.f - 0.5f) * (chance(a->seed ^ i, 77) - 0.5f));
                if (!hide_step(g, &at, d, step, &n)) break;
                at = n;
                PUSH(a->m, p, at.at);
            }
            if (p.n < 5) continue;
            float all = (float)p.n - 1.f, wide = a->mm * (0.35f + 1.3f * own[2] * own[2]);
            // Thick where it was put on, thin where it ran out.
            HideStroke s = {.line = HIDE_LINE_STREAK, .at = p, .seed = a->seed ^ (i * 40 + j)};
            for (size_t k = 0; k < p.n; k++) {
                float t = 1.f - (float)k / all;
                PUSH(a->m, s.wide, wide * (0.55f + 0.45f * t));
                PUSH(a->m, s.deep, 0.12f + 0.88f * powf(t, 0.8f));
            }
            PUSH(a->m, a->strokes[from], s);
        }
    }
}

/// Everything one call lays on a figure at one place.
static void laid(Mem *m, const HideGround *g, const RStainRecipe *h, const HideWhere *at, uint32_t seed, unsigned threads, HideStrokes *strokes, HideDots *dots) {
    const Make *k = MAKES;
    while (k->kind && !hide_says(h->kind, k->kind)) k++;
    float s = g->s, much = (float)h->much, size = (float)h->size, per = 1.f / (s * s * size * size);
    Lays a = {.m = m, .g = g, .h = h, .at = at, .k = *k, .seed = seed, .s = s, .much = much, .size = size, .mm = 1e-3f * s * size, .rim = at->word ? 0.f : at->rim, .reach = at->word ? 0.f : at->r,
        .clear = hide_says(h->kind, "wet") || hide_says(h->kind, "sweat"), .runs = hide_says(h->kind, "runs")};
    float area = at->word ? hide_area(g) : PI_F * at->r * (at->r + 2.f * a.rim) * 1.3f;
#define MANY_OF(n) to_u32(roundf(withinf((n) * per * much * 2.f * area, 0.f, 250000.f)))
    size_t n = MANY_OF(k->drops);
    a.dots = HIDE_PIECES(m, HideDots, n, GRAIN);
    share(n, GRAIN, threads, drops, &a);
    HIDE_JOINED(m, a.dots, n, GRAIN, *dots);
    n = MANY_OF(k->blots);
    a.dots = HIDE_PIECES(m, HideDots, n, SMALL_GRAIN);
    share(n, SMALL_GRAIN, threads, blots, &a);
    HIDE_JOINED(m, a.dots, n, SMALL_GRAIN, *dots);
    n = MANY_OF(k->runs);
    Rans ran = {0};
    a.ran = HIDE_PIECES(m, Rans, n, SMALL_GRAIN);
    share(n, SMALL_GRAIN, threads, running, &a);
    HIDE_JOINED(m, a.ran, n, SMALL_GRAIN, ran);
    for (size_t i = 0; i < ran.n; i++) { PUSH(m, *strokes, AT(ran, i).run); PUSH(m, *dots, AT(ran, i).end); }
    n = MANY_OF(k->streaks) / 40;
    a.strokes = HIDE_PIECES(m, HideStrokes, n, 1);
    share(n, 1, threads, wiping, &a);
    HIDE_JOINED(m, a.strokes, n, 1, *strokes);
#undef MANY_OF
}

typedef struct { const HideGround *g; const HideFounds *found; bool dead; MarkedHere *out; } Covers;
static void covers(void *of, size_t from, size_t to) {
    static const char *const ends[5] = {"eyes", "lips", "ears", "toes", "knuckles"};
    const Covers *a = of;
    HideFoot f;
    HideHung hang;
    for (size_t v = from; v < to; v++) {
        MarkedHere *o = &a->out[v];
        *o = (MarkedHere){0};
        if (!hide_near(a->g, AT(a->g->mesh->at, v), 1e-4f, &f)) continue;
        hide_hang(a->g, &f, &hang);
        float by = 0.f, end = 0.f;
        for (size_t i = 0; i < a->found->n; i++) by = mostf(by, hide_on(&AT(*a->found, i).of, a->g, &f, &hang));
        // Where the blood has gone from, or sunk to: eyes, lips, ears, the ends of the limbs.
        for (int i = 0; a->dead && i < 5; i++) end = mostf(end, hide_word(a->g, ends[i], &f, &hang));
        o->is[0] = by;
        o->is[1] = end * by;
    }
}
bool hide_stained(Mem *m, const HideOver *a, const RStainRecipe *h, const uint8_t key[32], HideMarks *out, RSpan *where, const char **why) {
    HideGround g = hide_ground(m, a->f, a->mesh, a->hangs, a->face, a->is, a->threads);
    HideStrokes strokes = {0};
    HideDots dots = {0};
    HideFounds found = {0};
    if (!g.faces.n) { *out = hide_none(key); return true; }
    if (!hide_find(m, &g, a->places, &h->at, false, h->both, h->reach.is ? &h->reach.v : NULL, a->threads, &found, why)) { *where = h->span; *why = hide_named(m, *why, "skin()", "stain()"); return false; }
    for (size_t i = 0; i < found.n; i++) laid(m, &g, h, &AT(found, i).of, h->seed * 7919 + (uint32_t)i * 101, a->threads, &strokes, &dots);
    *out = hide_marks(m, key, strokes, dots, a->threads);
    SIZED(m, out->skin, a->mesh->at.n);
    Covers c = {&g, &found, hide_says(h->kind, "dead"), out->skin.p};
    share(a->mesh->at.n, GRAIN, a->threads, covers, &c);
    return true;
}
