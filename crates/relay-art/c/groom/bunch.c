// The strips of a coat grown by a maker's own numbers (own.h), and of lines that are hairs themselves. No layers lie under them: they are the coat, each
// a small lock of it, as wide as suits its length, two or three over each other, more and slimmer where the skin turns away and they are its outline.
#include "groom/strip.h"

/// How many times over they lie on the skin, where hair is long: what is a few millimetres short is told from the skin's own picture at its outline only.
/// SLIM_: how wide one is beside its length, where there are triangles enough.
#define OVER_ 3.6f
#define SLIM_ 0.20f
static float over_for(float long_, float turns) { return OVER_ * mix(0.22f * turns, 1.f, ease((long_ - 0.006f) / 0.009f)); }
typedef struct { const Groom *g; V3s lie; size_t n; Floats long_, room, turns; } Bunches;
static uint32_t pieces_for(float long_) { return long_ < 0.007f ? 1 : long_ < 0.016f ? 2 : long_ < 0.035f ? 3 : long_ < 0.08f ? 4 : PIECES; }
static float wide_for(const Bunches *b, size_t i, float slim) { const float l = AT(b->long_, i); return mostf(slim * powf(l, 0.8f) * powf(0.02f, 0.2f), 4e-4f) / (1.f + 0.5f * AT(b->turns, i)); }
/// How many strips each small lock is to have at such a width: a share of one, or one.
static float share_for(const Bunches *b, size_t i, float slim) { return AT(b->room, i) * over_for(AT(b->long_, i), AT(b->turns, i)) * (1.f + 1.2f * AT(b->turns, i)) / (wide_for(b, i, slim) * mostf(AT(b->long_, i), 1e-4f)); }
static double tris_for(const Bunches *b, float slim) {
    double all = 0.;
    for (size_t i = 0; i < b->long_.n; i++) if (AT(b->long_, i) > 0.f) all += (double)(leastf(share_for(b, i, slim), 1.f) * 2.f * (float)pieces_for(AT(b->long_, i)));
    return all;
}
static void across(GroomStrip *s, uint32_t pieces, V3 ground, float turn) {
    for (size_t j = 0; j <= pieces; j++) {
        const V3 way = way_of(s->line, j, pieces + 1);
        V3 side = cross(way, ground);
        side = len(side) > 1e-4f ? unit(side) : unit(cross(way, fabsf(way.c[2]) < 0.8f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f)));
        s->side[j] = unit(add(mul(side, cosf(turn)), mul(cross(side, way), sinf(turn))));
        const V3 up = cross(s->side[j], way);
        s->up[j] = unit(add(mul(dot(up, ground) < 0.f ? mul(up, -1.f) : up, 0.12f), mul(ground, 0.88f)));
    }
}
static V3 place_on(const V3 *l, size_t n, float u) { const Along x = along_of(withinf(u, 0.f, 1.f), n); return lerp(l[x.k], l[x.k + 1], x.t); }
/// One for each line, as wide as it is, solid.
static GroomStrips lone(Mem *m, const Groom *g, const GroomPosed *p, size_t tris) {
    GroomStrips out = {0};
    const size_t every = most_of((g->roots.n * 2 * PIECES + tris - 1) / most_of(tris, 1), 1);
    for (uint32_t i = 0; i < g->roots.n; i += (uint32_t)every) {
        GroomStrip s = {.rows = 0, .pieces = PIECES, .n_hairs = 1};
        const V3 *l = SPAN(p->at, (size_t)i * p->n, p->n);
        Ids own = {0};
        PUSH(m, own, i);
        s.hairs = own.p;
        for (size_t j = 0; j <= PIECES; j++) {
            const float v = (float)j / (float)PIECES;
            s.line[j] = place_on(l, p->n, v);
            // No slimmer than shows from half a metre.
            s.wide[j] = mostf(AT(g->roots, i).wide * 1e-6f, 1.1e-4f) * (1.f - 0.7f * v);
            s.of[j] = (GroomFollows){i, v};
        }
        across(&s, PIECES, v3(0.f, 0.f, 1.f), 0.f);
        if (i < g->tones.n) s.tone = AT(g->tones, i);
        PUSH(m, out, s);
    }
    return out;
}
GroomStrips groom_bunches(Mem *m, const Groom *g, const GroomPosed *p, size_t tris, unsigned threads) {
    if (g->lone) return lone(m, g, p, tris);
    GroomStrips out = {0};
    const size_t all = g->locks[1].n;
    Mem own;
    mem_open(&own);
    Bunches b = {.g = g, .lie = groom_lies(&own, g, p, threads), .n = p->n};
    V3s at = {0}, up = {0};
    Ids first = {0}, hairs = {0}, from = {0};
    SIZED(&own, first, all + 1);
    FILL(first, UINT32_MAX);
    for (size_t i = g->roots.n; i-- > 0;) AT(first, AT(g->roots, i).lock[1]) = (uint32_t)i;
    AT(first, all) = (uint32_t)g->roots.n;
    for (size_t i = all; i-- > 0;) if (AT(first, i) == UINT32_MAX) AT(first, i) = AT(first, i + 1);
    float mean = 0.f;
    for (size_t i = 0; i < all; i++) {
        const V3 *l = SPAN(b.lie, i * b.n, b.n);
        PUSH(&own, at, l[0]);
        PUSH(&own, up, unit(v4_way(&AT(p->ground, (size_t)AT(g->locks[1], i).by[0] * p->n))));
        PUSH(&own, b.long_, groom_long(l, b.n));
        mean += AT(b.long_, i) / (float)all;
    }
    // The skin is some two thirds of the cells it goes through; what is in one has its room among them.
    const float cell = mostf(0.4f * mean, 1e-3f);
    const GroomCells near = groom_cells(&own, at.p, all, cell);
    SIZED(&own, b.room, all);
    SIZED(&own, b.turns, all);
    for (uint32_t c = 0; c + 1 < near.in.start.n; c++) {
        const uint32_t *in = heap_at(&near.in, c);
        const size_t n = heap_n(&near.in, c);
        V3 sum = {{0.f, 0.f, 0.f}};
        for (size_t k = 0; k < n; k++) sum = add(sum, AT(up, in[k]));
        for (size_t k = 0; k < n; k++) {
            AT(b.room, in[k]) = cell * cell / 1.5f / (float)n;
            AT(b.turns, in[k]) = ease(6.f * (1.f - len(sum) / (float)n));
        }
    }
    // As slim as the triangles are enough for.
    float slim = SLIM_, most_ = 40.f;
    if (tris_for(&b, slim) > (double)tris) for (int t = 0; t < 24; t++) { const float mid = sqrtf(slim * most_); if (tris_for(&b, mid) > (double)tris) slim = mid; else most_ = mid; }
    // From cell to cell, one wherever their shares come to one: as even as can be, where luck would leave the skin bare here and heap them there.
    size_t had = 0;
    float owed = 0.5f;
    for (uint32_t at_ = 0; at_ < near.in.of.n; at_++) {
        const uint32_t i = AT(near.in.of, at_);
        const float long_ = AT(b.long_, i), much = share_for(&b, i, slim);
        const uint32_t a = AT(first, i), z = AT(first, i + 1);
        if (a == z || long_ < 2e-4f || (owed += leastf(much, 1.f)) < 1.f) continue;
        owed -= 1.f;
        const uint32_t pieces = pieces_for(long_);
        if ((had += 2 * (size_t)pieces) > tris + tris / 50) break;
        const V3 *l = SPAN(b.lie, (size_t)i * b.n, b.n), ground = AT(up, i);
        GroomStrip s = {.rows = 1, .pieces = pieces};
        // Where there is less than one for each lock they are wider, and all of it is under one still.
        const float half = 0.5f * leastf(wide_for(&b, i, slim) * mostf(much, 1.f), 0.9f * long_), high = 0.01f + 0.07f * luck_of(g->seed, i, 123), turn = 0.3f * (luck_of(g->seed, i, 121) - 0.5f), dips = half * fabsf(sinf(turn));
        for (size_t j = 0; j <= pieces; j++) {
            const float v = (float)j / (float)pieces;
            s.line[j] = add(place_on(l, b.n, v), mul(ground, long_ * high * v + (dips + 0.02f * long_) * ease(v / 0.6f) - 0.05f * long_ * (1.f - ease(v / 0.3f))));
            s.wide[j] = half * mix(0.8f, 1.f, ease(v / 0.3f)) * mix(1.f, 0.85f, ease((v - 0.5f) / 0.5f));
            s.of[j] = (GroomFollows){i, v};
        }
        across(&s, pieces, ground, turn);
        PUSH(&own, from, (uint32_t)hairs.n);
        V3 tone = {{0.f, 0.f, 0.f}};
        for (uint32_t h = a; h < z && h < a + 24; h++) { PUSH(m, hairs, h); s.n_hairs++; if (g->tones.n) tone = add(tone, AT(g->tones, h)); }
        s.tone = mul(tone, 1.f / (float)s.n_hairs);
        PUSH(m, out, s);
    }
    for (size_t i = 0; i < out.n; i++) AT(out, i).hairs = SPAN(hairs, AT(from, i), AT(out, i).n_hairs);
    mem_close(&own);
    return out;
}

// ---- its picture
enum { WOOL = 44, GUARDS = 54, STEPS = 10 };
GroomSheet groom_bunch_sheet(Mem *m, const Groom *g, const GroomStrip *s, uint32_t seed, size_t wide_, size_t high, float rough) {
    GroomSheet out = groom_sheet_new(m, wide_, high);
    if (!s->n_hairs) return out;
    const float w = (float)wide_, h = (float)high;
    float bright = 0.f, all = 0.f;
    // Wool first, short and close, then the long hairs over it, not from one side to the other but here and there.
    for (uint32_t k = 0; k < WOOL + GUARDS; k++) {
        const bool guard = k >= WOOL;
        const uint32_t many = guard ? GUARDS : WOOL, at = (guard ? k - WOOL : k) * 17 % many;
#define OWN(i) luck_of(seed, k, i)
        const float x = ((float)at + OWN(1)) / (float)many * 2.f - 1.f, begin = h * (guard ? 0.60f : 0.45f) * OWN(2);
        // The longest in the middle, and few of them to the end of it: its tip is hairs and no edge.
        const float end = h * (guard ? mix(0.55f, 1.f, OWN(3)) * (1.f - 0.15f * x * x) : mix(0.50f, 0.80f, OWN(3)));
        const float half = w / (float)many * (guard ? mix(0.30f, 0.62f, OWN(4)) : 0.62f), shade = guard ? mix(0.88f, 1.12f, OWN(5)) : mix(0.86f, 1.f, OWN(5));
        const float bends = 0.30f * (OWN(6) - 0.5f), waves = guard ? 0.f : 0.05f * (OWN(7) - 0.5f);
        const GroomTint tint = groom_tint(g, s->hairs[least_of(of_many(OWN(8), s->n_hairs), s->n_hairs - 1)]);
        V2 was = {{0.f, 0.f}};
        for (int j = 0; j <= STEPS; j++) {
            const float t = (float)j / (float)STEPS, closes = 1.f - 0.15f * ease(t);
            const V2 now = {{w * (0.5f + 0.47f * (x * closes + bends * t * t + waves * sinf(9.f * t))), begin + (end - begin) * t}};
            if (j) {
                // Half of each strip lies open to its root, which is dark on a hair that stands among others.
                V3 glow, color = groom_look_at(&g->look, &tint, mix(0.45f, 1.f, t), &glow);
                const float thick = half * (1.f - 0.85f * t * t), light = shade * mix(1.f, 1.06f, t);
                bright += bright_of(color) * thick;
                all += thick;
                const GroomInk ink = {mul(groom_among(color), light), glow, 1.f, OWN(9), rough, 0.3f * x};
                groom_sheet_line(&out, was, now, mostf(thick, 0.6f), 1.f, &ink);
            }
            was = now;
        }
    }
#undef OWN
    groom_sheet_lit(&out, bright / mostf(all, 1e-6f));
    groom_sheet_fill(&out);
    return out;
}
