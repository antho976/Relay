// The pictures hair wears: strips of hairs, blades of grass, feathers, and the slices of a pile. Drawn hair by hair, root at the top.
#include <float.h>
#include "comb/in.h"
#include "groom/strip.h"

/// Hairs: seven strips and at the right a column with no gap, for what is a rod. Blades: eight of them, then four tufts. Slices: four rows of four.
CombTile comb_tile(CombPicture of, CombHow how, uint32_t k) {
    static const float EDGE = 2.f / (float)COMB_SIDE;
    float x = 0.f, y = 0.f, w = 1.f, h = 1.f, pad = EDGE;
    switch (of) {
    case COMB_OF_HAIR: w = 0.125f; x = how == COMB_STRANDS ? 0.875f : (float)(k % COMB_CARDS) * w; break;
    case COMB_OF_BLADES: w = how == COMB_STRANDS ? 0.0625f : 0.125f; x = how == COMB_STRANDS ? (float)(k % COMB_BLADE_TILES) * w : 0.5f + (float)(k % 4) * w; break;
    case COMB_OF_FEATHERS: w = 0.25f; x = (float)(k % COMB_VANES) * w; break;
    case COMB_OF_SLICES: default: w = h = 0.25f; x = (float)(k % 4) * w; y = (float)(k / 4 % 4) * h; pad = 8.f / (float)COMB_SIDE; break;
    }
    return (CombTile){{x + pad, y + pad, w - 2.f * pad, h - 2.f * pad}};
}
V2 comb_on(CombTile t, float x, float v) { return (V2){{t.c[0] + withinf(x, 0.f, 1.f) * t.c[2], 1.f - t.c[1] - withinf(v, 0.f, 1.f) * t.c[3]}}; }

/// A hair's colour along it: root, middle, tip, a little darker or lighter than the next.
static V3 hue(const CombDraw *d, float u, float luck) {
    V3 c = u < 0.5f ? lerp(d->root, d->color, comb_ease(0.f, 0.45f, u)) : lerp(d->color, d->tip, comb_ease(0.5f, 1.f, u));
    float by = (0.78f + 0.44f * luck) * (1.f - 0.4f * d->wet);
    for (int k = 0; k < 3; k++) c.c[k] = withinf(c.c[k] * by, 0.f, 1.f);
    return c;
}
typedef struct { float x0, wide; } Column;
/// One column of hairs: they begin beside each other, run together in a few points and wave.
static void hairs(GroomSheet *s, const CombDraw *d, Column c, uint32_t own, uint32_t many, float full, float thick) {
    const float high = (float)s->high;
    const uint32_t points = 3 + (uint32_t)(comb_luck(d->seed, own, 1) * 3.f);
    const int steps = 40;
    // Those under the others first, darker.
    for (uint32_t i = 0; i < many; i++) {
        uint32_t id = own * 4096 + i;
        float deep = (float)i / (float)many, luck = comb_luck(d->seed, id, 2), x = (comb_luck(d->seed, id, 3) * 0.9f + 0.05f), to = ((float)(uint32_t)(x * (float)points) + 0.5f + 0.35f * comb_side(d->seed, own * 64 + (uint32_t)(x * (float)points), 4)) / (float)points;
        // Shorter to the sides, and no two alike: no strip ends in a line.
        float side = fabsf(x * 2.f - 1.f), end = full > 0.5f ? 1.05f : (0.98f - 0.34f * luck * luck - 0.24f * side * side) * (1.f - 0.1f * comb_luck(d->seed, own * 64 + (uint32_t)(x * (float)points), 5));
        if (d->blunt > 0.5f && full < 0.5f) end = 0.93f + 0.06f * luck;
        // Hairs that run together wind together, and no two such bundles alike: else the strip is a saw blade.
        const uint32_t bundle = d->curl > 0.3f && full < 0.5f ? own * 64 + (uint32_t)(x * (float)points) : own;
        float phase = comb_luck(d->seed, id, 6) * (bundle == own ? 1.2f : 2.2f) + comb_luck(d->seed, bundle, 7) * COMB_TURN, turns = (1.5f + d->curl * 3.5f) * (bundle == own ? 1.f : 0.75f + 0.5f * comb_luck(d->seed, bundle, 11)), swing = (0.02f + 0.11f * d->curl) * (full > 0.5f ? 0.5f : 1.f);
        float clump = full > 0.5f ? d->clump * 0.4f : withinf(d->clump + 0.4f * d->wet, 0.f, 0.95f), rough = comb_mix(0.42f, 0.22f, d->wet) + 0.12f * comb_luck(d->seed, id, 8), bow = comb_side(d->seed, id, 9) * 0.06f;
        V2 last = {{0.f, 0.f}};
        // Nor does it begin in one: a root line shows on every strip that lies over others.
        const float begin = full > 0.5f ? 0.f : 0.13f * comb_luck(d->seed, id, 10) * comb_luck(d->seed, id, 10);
        for (int j = 0; j <= steps; j++) {
            float u = comb_mix(begin, end, (float)j / (float)steps), px = comb_mix(x, to, clump * comb_ease(0.05f, 1.f, u)) + swing * sinf(phase + u * turns * COMB_TURN) * leastf(u * 5.f, 1.f) + bow * u;
            px = full > 0.5f ? px - floorf(px) : withinf(px, 0.01f, 0.99f);
            V2 now = {{c.x0 + px * c.wide, u * high}};
            if (j && fabsf(now.c[0] - last.c[0]) < c.wide * 0.5f) {
                float mid = u - 0.5f * end / (float)steps, light = (0.5f + 0.5f * deep) * comb_mix(0.72f, 1.f, comb_ease(0.f, 0.35f, mid));
                GroomInk ink = {.color = mul(hue(d, mid, luck), 0.62f + 0.38f * deep), .light = light, .id = luck, .rough = rough, .lean = (px * 2.f - 1.f) * 0.35f};
                float w = thick * (0.8f + 0.5f * luck) * comb_mix(1.f, 0.35f, comb_ease(0.55f, 1.f, mid / end));
                groom_sheet_line(s, last, now, w * 0.5f, 1.f, &ink);
            }
            last = now;
        }
    }
}
static void sheet_of_hair(GroomSheet *s, const CombDraw *d) {
    const float w = (float)s->wide / 8.f;
    uint32_t many = d->many ? d->many : 58;
    for (uint32_t k = 0; k < COMB_CARDS; k++) hairs(s, d, (Column){(float)k * w + 2.f, w - 4.f}, k, many, 0.f, w * 1.75f / (float)many);
    // The last column holds hair and no gap.
    for (size_t y = 0; y < s->high; y++) for (size_t x = (size_t)(7.f * w); x < s->wide; x++) {
        AT(s->there, y * s->wide + x) = 1.f;
        AT(s->color, y * s->wide + x) = mul(hue(d, (float)y / (float)s->high, 0.4f), 0.75f);
        AT(s->more, y * s->wide + x) = (GroomMore){{0.75f, 0.5f, 0.45f, 0.f, 0.f}};
    }
    CombDraw rod = *d;
    rod.curl *= 0.3f;
    hairs(s, &rod, (Column){7.f * w, w}, 7, 40, 1.f, w * 0.05f);
}
/// A blade with its rib and its veins; `x0` to `x1` where it is widest, the whole column when `full`.
static void blade(GroomSheet *s, const CombDraw *d, uint32_t own, V2 root, V2 tip, float bend, float wide_, bool full) {
    const float high = (float)s->high;
    const int steps = 48, lines = full ? 13 : 7;
    float luck = comb_luck(d->seed, own, 1);
    for (int i = 0; i < lines; i++) {
        float x = lines > 1 ? (float)i / (float)(lines - 1) * 2.f - 1.f : 0.f, rib = fabsf(x) < 0.12f ? 1.f : 0.f;
        V2 last = {{0.f, 0.f}};
        for (int j = 0; j <= steps; j++) {
            float u = (float)j / (float)steps, r = full ? 1.f : (0.55f + 1.3f * u * (1.f - u)) * (1.f - u * u * u);
            V2 now = {{comb_mix(root.c[0], tip.c[0], u) + bend * u * u + x * r * wide_ * 0.5f, comb_mix(root.c[1], tip.c[1], u) * high}};
            if (j) {
                V3 c = hue(d, u, 0.25f + 0.5f * luck + (i % 2 ? 0.12f : -0.06f));
                GroomInk ink = {.color = lerp(c, v3(leastf(c.c[0] * 1.5f + 0.02f, 1.f), leastf(c.c[1] * 1.4f + 0.02f, 1.f), c.c[2]), rib * 0.5f), .light = 0.5f + 0.5f * comb_ease(0.f, 0.5f, u), .id = luck, .rough = comb_mix(0.6f, 0.25f, d->wet), .lean = x * 0.6f};
                groom_sheet_line(s, last, now, mostf(r * wide_ / (float)lines * 0.62f, 0.4f), 1.f, &ink);
            }
            last = now;
        }
    }
}
static void sheet_of_blades(GroomSheet *s, const CombDraw *d) {
    const float w = (float)s->wide / 16.f;
    for (uint32_t k = 0; k < COMB_BLADE_TILES; k++) {
        float x = ((float)k + 0.5f) * w;
        blade(s, d, k, (V2){{x, -0.01f}}, (V2){{x, 1.01f}}, 0.f, w, true);
    }
    for (uint32_t k = 0; k < 4; k++) for (uint32_t i = 0; i < 13; i++) {
        uint32_t own = 100 + k * 32 + i;
        float x0 = (float)s->wide * (0.5f + 0.125f * (float)k), wide_ = (float)s->wide * 0.125f, x = comb_luck(d->seed, own, 2), end = comb_luck(d->seed, own, 3);
        float to = withinf(x + comb_side(d->seed, own, 4) * 0.42f, 0.07f, 0.93f);
        blade(s, d, own, (V2){{x0 + (0.18f + 0.64f * x) * wide_, 0.f}}, (V2){{x0 + to * wide_, 0.98f - 0.5f * end * end}}, 0.f, wide_ * (0.10f + 0.05f * comb_luck(d->seed, own, 5)), false);
    }
}
/// A feather: a shaft, the barbs to both sides of it, here and there parted, soft ones at its root.
static void sheet_of_feathers(GroomSheet *s, const CombDraw *d) {
    const float w = (float)s->wide / (float)COMB_VANES, high = (float)s->high;
    for (uint32_t k = 0; k < COMB_VANES; k++) {
        const float mid = ((float)k + 0.5f) * w, half = w * 0.5f - 3.f, curve = comb_side(d->seed, k, 1) * 0.05f;
        const int barbs = 430;
        for (int q = 0; q < 2; q++) for (int i = 0; i < barbs; i++) {
            uint32_t own = 1000 + k * 2048 + (uint32_t)q * 1024 + (uint32_t)i;
            float t = (float)i / (float)(barbs - 1), luck = comb_luck(d->seed, own, 2), sign = q ? 1.f : -1.f;
            // Widest at two thirds, round at its end; the parts of a vane that hang together end as one.
            float wide_ = powf(withinf(t * 3.2f + 0.12f, 0.f, 1.f), 0.6f) * sqrtf(withinf((1.03f - t) * 3.f, 0.f, 1.f)), soft = 1.f - comb_ease(0.02f, 0.22f, t);
            uint32_t part = 60 + k * 64 + (uint32_t)q * 32 + (uint32_t)(t * 9.f + 0.8f * comb_luck(d->seed, k, 3));
            float pulls = comb_luck(d->seed, part, 4) > 0.72f ? 0.06f * comb_ease(0.55f, 1.f, fract(t * 9.f + 0.8f * comb_luck(d->seed, k, 3))) : 0.f;
            float long_ = half * wide_ * (0.965f + 0.05f * luck - soft * 0.35f * luck) * (q ? 1.f : 0.86f), y0 = (0.03f + 0.87f * t) * high, rise = high * (0.085f + pulls) * (1.f - 0.4f * soft);
            V2 last = {{0.f, 0.f}};
            for (int j = 0; j <= 10; j++) {
                float u = (float)j / 10.f, lie = u * (1.35f - 0.35f * u);
                float x = mid + curve * t * half + sign * long_ * lie + soft * 5.f * sinf(u * 9.f + luck * 6.f), y = y0 + rise * u * u + rise * 0.35f * u + soft * 7.f * sinf(u * 7.f + luck * 9.f) * u;
                V2 now = {{x, leastf(y, high * 0.985f)}};
                if (j) {
                    V3 c = lerp(hue(d, comb_mix(t, 1.f, 0.35f * u), 0.4f + 0.2f * luck), d->tip, 0.55f * comb_ease(0.78f, 1.f, u) * (1.f - soft));
                    GroomInk ink = {.color = c, .light = 0.62f + 0.38f * comb_ease(0.f, 0.4f, t), .id = luck, .rough = comb_mix(0.66f, 0.3f, d->wet) + 0.2f * soft, .lean = sign * (0.15f + 0.35f * u)};
                    groom_sheet_line(s, last, now, soft > 0.5f ? 0.6f : 1.25f, soft > 0.6f ? 0.7f : 1.f, &ink);
                }
                last = now;
            }
        }
        V2 last = {{mid, 0.f}};
        for (int j = 1; j <= 40; j++) {
            float t = (float)j / 40.f;
            V2 now = {{mid + curve * t * half, t * 0.93f * high}};
            V3 c = lerp(d->color, v3(0.62f, 0.55f, 0.42f), 0.55f);
            GroomInk ink = {.color = c, .light = 1.f, .id = 0.5f, .rough = 0.35f, .lean = 0.f};
            groom_sheet_line(s, last, now, comb_mix(w * 0.022f, 1.f, t), 1.f, &ink);
            last = now;
        }
    }
}
/// Twenty hairs each way, the same on the other side of each edge; higher up fewer of them, thinner, nearer to their lock's middle.
static void sheet_of_slices(GroomSheet *s, const CombDraw *d) {
    enum { EACH = 20, LOCKS = 5 };
    const float side = (float)s->wide / 4.f, pad = 8.f, inner = side - 2.f * pad, pitch = inner / (float)EACH;
    for (uint32_t k = 0; k < COMB_SLICES; k++) {
        const float u = (float)k / (float)(COMB_SLICES - 1), x0 = (float)(k % 4) * side, y0 = (float)(k / 4) * side;
        const size_t px = (size_t)side;
        // The lowest has no gap: what is under the pile does not show.
        for (size_t y = 0; y < px; y++) for (size_t x = 0; x < px; x++) {
            size_t at = ((size_t)y0 + y) * s->wide + (size_t)x0 + x;
            AT(s->color, at) = mul(hue(d, u, 0.3f), 0.8f);
            AT(s->there, at) = k ? 0.f : 1.f;
            AT(s->more, at) = (GroomMore){{0.35f + 0.65f * u, 0.5f, 0.7f, 0.f, 0.f}};
        }
        for (uint32_t i = 0; i < EACH * EACH; i++) {
            float luck = comb_luck(d->seed, i, 11), end = 1.f - 0.5f * luck * luck;
            if (u >= end || !k) continue;
            float gx = (float)(i % EACH) + 0.5f + 0.42f * comb_side(d->seed, i, 12), gy = (float)(i / EACH) + 0.5f + 0.42f * comb_side(d->seed, i, 13);
            // The lock whose middle is nearest, on this tile or, over its edge, on the next one: no two locks part along a line of the grid.
            const float cell = (float)EACH / (float)LOCKS;
            int hx = (int)(gx / cell), hy = (int)(gy / cell);
            uint32_t lock = 0;
            float mx = gx, my = gy, best = FLT_MAX;
            for (int wx = hx - 2; wx <= hx + 2; wx++) for (int wy = hy - 2; wy <= hy + 2; wy++) {
                uint32_t own = (uint32_t)((wy + 2 * LOCKS) % LOCKS * LOCKS + (wx + 2 * LOCKS) % LOCKS);
                float x = ((float)wx + 0.5f + 0.48f * comb_side(d->seed, own, 14)) * cell, y = ((float)wy + 0.5f + 0.48f * comb_side(d->seed, own, 15)) * cell, r2 = (x - gx) * (x - gx) + (y - gy) * (y - gy);
                if (r2 < best) { best = r2; mx = x; my = y; lock = own; }
            }
            float run = withinf(d->clump + 0.4f * d->wet, 0.f, 1.f) * 0.8f * u, turn = comb_luck(d->seed, lock, 16) * COMB_TURN + u * COMB_TURN * 1.2f, r = d->curl * 1.1f * leastf(u * 2.f, 1.f);
            gx = comb_mix(gx, mx, run) + r * cosf(turn);
            gy = comb_mix(gy, my, run) + r * sinf(turn);
            float t = u / end, thick = 0.62f * sqrtf(1.f - t * t) + 0.14f;
            GroomInk ink = {.color = hue(d, u, 0.3f + 0.5f * comb_luck(d->seed, i, 17)), .light = 0.35f + 0.65f * u, .id = luck, .rough = comb_mix(0.7f, 0.3f, d->wet), .lean = 0.f};
            for (int wx = -1; wx <= 1; wx++) for (int wy = -1; wy <= 1; wy++) {
                float qx = (gx + (float)(wx * EACH)) * pitch, qy = (gy + (float)(wy * EACH)) * pitch, reach = pad + pitch;
                if (qx < -reach || qy < -reach || qx > inner + reach || qy > inner + reach) continue;
                // A round spot, row by row, within its own tile.
                float rr = thick * pitch;
                int from = (int)floorf(qy + pad - rr), to = (int)ceilf(qy + pad + rr);
                for (int y = from; y <= to; y++) {
                    float dy = (float)y + 0.5f - (qy + pad);
                    if (y < 0 || y >= (int)side) continue;
                    int left = (int)floorf(qx + pad - rr), right = (int)ceilf(qx + pad + rr);
                    for (int x = left < 0 ? 0 : left; x <= right && x < (int)side; x++) {
                        float dx = (float)x + 0.5f - (qx + pad), c = withinf(rr + 0.5f - sqrtf(dx * dx + dy * dy), 0.f, 1.f);
                        if (c <= 0.f) continue;
                        size_t at = ((size_t)y0 + (size_t)y) * s->wide + (size_t)x0 + (size_t)x;
                        float had = AT(s->there, at);
                        AT(s->there, at) = had + (1.f - had) * c;
                        c /= mostf(AT(s->there, at), 1e-6f);
                        AT(s->color, at) = lerp(AT(s->color, at), ink.color, c);
                        AT(s->more, at).c[0] = comb_mix(AT(s->more, at).c[0], ink.light, c);
                        AT(s->more, at).c[1] = ink.id;
                        AT(s->more, at).c[2] = ink.rough;
                    }
                }
            }
        }
    }
}
void comb_draw(Mem *m, const CombDraw *d, unsigned threads, CombPictures *out) {
    Mem own;
    mem_open(&own);
    GroomSheet s = groom_sheet_new(&own, COMB_SIDE, COMB_SIDE);
    switch (d->of) {
    case COMB_OF_BLADES: sheet_of_blades(&s, d); break;
    case COMB_OF_FEATHERS: sheet_of_feathers(&s, d); break;
    case COMB_OF_SLICES: sheet_of_slices(&s, d); break;
    case COMB_OF_HAIR: case COMB_PICTURES: default: sheet_of_hair(&s, d); break;
    }
    if (d->of != COMB_OF_SLICES) groom_sheet_fill(&s);
    GroomPics p = groom_sheet_pictures(m, &s, threads);
    *out = (CombPictures){AT(p, 0).png, AT(p, 1).png, AT(p, 2).png};
    mem_close(&own);
}
