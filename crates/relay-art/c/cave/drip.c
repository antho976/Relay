// What water leaves in a cave: stalactites, stalagmites under them, columns where the two met, straws, curtains along the roof; and the water itself.
#include <float.h>
#include "cave/cave.h"
#include "world/ground.h"

typedef enum { HANGS, STANDS, COLUMN, STRAW, CURTAIN } DripKind;
/// `at`: where it is fast to the rock; `to`: its tip, or a column's other end; a curtain's far end. `r`: how thick at its root.
typedef struct { DripKind kind; V3 at, to; float r; uint32_t seed; } Drip;
LIST(Drip, Drips);

static const float APART = 0.62f;
static float seen(const CavernPlan *p, float x, float y, float z, float wide_, uint32_t k) { return noise_smooth(v3(x / wide_, y / wide_, z / wide_), p->seed + k, (Wrap){0}); }
/// The heights at which a place on the map may be in the open: that of each way and room there.
static size_t levels(const CavernNear *n, float x, float y, float out[8], float off[8], bool in_room[8]) {
    size_t many = 0;
    for (size_t i = 0; i < n->rooms.n && many < 4; i++) { const CavernRoom *r = &n->rooms.p[i]; if (hypotf(x - r->at.c[0], y - r->at.c[1]) < r->r * 1.25f) { out[many] = r->at.c[2] + mostf(r->high * 0.35f, 1.2f); off[many] = FLT_MAX; in_room[many++] = true; } }
    for (size_t i = 0, j; i < n->beads.n && many < 8; i = j) {
        float best = FLT_MAX; const Bead *at = NULL;
        for (j = i; j < n->beads.n && n->way.p[j] == n->way.p[i]; j++) { const Bead *b = &n->beads.p[j]; const float d = hypotf(x - b->at.c[0], y - b->at.c[1]); if (d < best) { best = d; at = b; } }
        if (!at) continue;
        for (size_t k = 0; k < many; k++) if (in_room[k] && fabsf(out[k] - at->at.c[2] - 1.2f) < 6.f) off[k] = leastf(off[k], best);
        if (best < at->half * 1.4f) { out[many] = at->at.c[2] + at->high * 0.5f; off[many] = best; in_room[many++] = false; }
    }
    return many;
}
/// How much of a root `r` wide there is rock for all round it, 1 the whole, 0 not a third: over an edge its top would stand cut off in the air.
static float rooted(const CavernNear *n, V3 at, float r, bool hangs) {
    for (float much = 1.f; much > 0.3f; much *= 0.7f) {
        bool all = true;
        for (int k = 0; k < 8 && all; k++) {
            const float a = 0.785398f * (float)k, far = r * much * 2.2f, slack = 0.12f + far * 0.9f; const V3 q = v3(at.c[0] + cosf(a) * far, at.c[1] + sinf(a) * far, at.c[2] + (hangs ? -0.35f : 0.35f)); const float z = hangs ? cavern_roof(n, q, 1.2f) : cavern_floor(n, q, 1.2f);
            all = fabsf(z) < 1e9f && fabsf(z - at.c[2]) < slack;
        }
        if (all) return much;
    }
    return 0.f;
}
/// Everything of one piece. The same whichever part or level asks.
static Drips dripped(Mem *m, const CavernPlan *p, const RCave *c, V3 lo, V3 hi) {
    Drips o = {0}; const CavernNear n = cavern_near(m, p, lo, hi); const uint32_t s = p->seed ^ 0xD419;
    if (!(c->drip > 0.) || p->mine) return o;
    for (int32_t j = (int32_t)floorf(lo.c[1] / APART); (float)j * APART < hi.c[1]; j++) for (int32_t i = (int32_t)floorf(lo.c[0] / APART); (float)i * APART < hi.c[0]; i++) {
        #define LOT(k) noise_unit(noise_hash(i, j, k, s))
        const float x = ((float)i + LOT(1)) * APART, y = ((float)j + LOT(2)) * APART; float z[8], off[8]; bool room[8]; const size_t many = levels(&n, x, y, z, off, room); float last = -FLT_MAX;
        for (size_t k = 0; k < many; k++) {
            // It grows in places, and there it is thick.
            const float much = (float)c->drip * (0.15f + 1.35f * grid_smoothstep(-0.10f, 0.50f, seen(p, x, y, z[k], 4.6f, 90)));
            if (LOT(3) > much * (room[k] ? 1.f : 0.8f)) continue;
            const V3 q = v3(x, y, z[k]); const float top = cavern_roof(&n, q, 24.f), floor_ = cavern_floor(&n, q, 24.f);
            if (top == FLT_MAX || floor_ == -FLT_MAX || top - floor_ < 0.5f || fabsf(top - last) < 0.3f) continue;
            if (cavern_seat(p, v3(x, y, floor_ + 1.f)) >= p->seats.n) continue;
            last = top;
            bool open = false;
            // Nothing hangs in a hole to the sky, nor in the light of a mouth.
            for (size_t h = 0; h < n.rooms.n; h++) { const CavernRoom *r = &n.rooms.p[h]; open |= r->sky > 0.f && hypotf(x - r->hole.c[0], y - r->hole.c[1]) < r->sky * 1.5f + 0.4f; }
            for (size_t h = 0; h < n.mouths.n; h++) open |= cavern_out(&n.mouths.p[h], v3(x, y, z[k])) > -3.5f;
            if (open) continue;
            const float span = top - floor_, size = LOT(4) * LOT(5), lane = 0.75f; const uint32_t own = noise_hash(i, j, 9, s);
            const bool walked = off[k] < lane + 0.25f;
            float long_ = span * (0.10f + 0.62f * size) + 0.10f, thick = leastf(0.035f + long_ * (0.085f + 0.07f * LOT(6)), 0.17f + 0.045f * long_);
            if (LOT(7) < 0.24f) { PUSH(m, o, (Drip){STRAW, v3(x, y, top), v3(x, y, top - 0.12f - 0.55f * LOT(8)), 0.011f, own}); continue; }
            if (walked) { const float room_ = span - 2.25f; if (room_ < 0.12f) continue; long_ = leastf(long_, room_); }
            if (LOT(10) < 0.13f && !walked) {
                // A curtain follows the roof to where it is lower.
                float best = top; V3 to = v3(x, y, top);
                for (int a = 0; a < 12; a++) { const float w = (float)TAU64 * (float)a / 12.f, l = 0.8f + 1.1f * LOT(11); const V3 e = v3(x + cosf(w) * l, y + sinf(w) * l, z[k]); const float t = cavern_roof(&n, e, 24.f); if (t != FLT_MAX && t < best && t > top - l * 1.6f) { best = t; to = v3(e.c[0], e.c[1], t); } }
                if (best < top - 0.12f) { PUSH(m, o, (Drip){CURTAIN, v3(x, y, top), to, leastf(0.25f + 0.55f * LOT(12), span * 0.3f), own}); continue; }
            }
            const float under = LOT(13) < 0.62f && !walked ? long_ * (0.25f + 0.75f * LOT(14)) : 0.f;
            if (!walked && (long_ + under > span * 0.86f || (span < 4.5f && LOT(15) < 0.10f * much))) {
                const float r = 0.07f + span * (0.035f + 0.05f * LOT(16)), least_ = mostf(leastf(rooted(&n, v3(x, y, top), r * 0.7f, true), rooted(&n, v3(x, y, floor_), r * 0.7f, false)), 0.35f);
                PUSH(m, o, (Drip){COLUMN, v3(x, y, top), v3(x, y, floor_), r * least_, own});
                continue;
            }
            const float hold = rooted(&n, v3(x, y, top), thick, true);
            if (hold == 0.f) continue;
            long_ *= hold; thick *= hold;
            PUSH(m, o, (Drip){HANGS, v3(x, y, top), v3(x, y, top - long_), thick, own});
            // One that is old has younger ones round its root.
            if (thick > 0.085f) for (uint32_t a = 0; a < 5; a++) {
                const float w = 6.2832f * ((float)a + 0.8f * noise_unit(noise_hash(i, j, 20 + (int32_t)a, s))) / 5.f, far = thick * (1.0f + 1.1f * noise_unit(noise_hash(i, j, 30 + (int32_t)a, s))), l = long_ * (0.12f + 0.5f * squaref(noise_unit(noise_hash(i, j, 40 + (int32_t)a, s)))); const V3 e = v3(x + cosf(w) * far, y + sinf(w) * far, top - 0.35f); const float t = cavern_roof(&n, e, 1.2f);
                if (noise_unit(noise_hash(i, j, 50 + (int32_t)a, s)) < 0.75f && t != FLT_MAX && rooted(&n, v3(e.c[0], e.c[1], t), 0.022f + l * 0.10f, true) > 0.9f) PUSH(m, o, (Drip){HANGS, v3(e.c[0], e.c[1], t), v3(e.c[0], e.c[1], t - l), 0.022f + l * 0.10f, own + a + 1});
            }
            if (under > 0.12f && rooted(&n, v3(x, y, floor_), (thick * 1.15f + 0.05f) * 0.8f, false) > 0.9f) PUSH(m, o, (Drip){STANDS, v3(x, y, floor_), v3(x, y, floor_ + under), thick * 1.15f + 0.05f, own ^ 77});
        }
        #undef LOT
    }
    return o;
}

// ---- their shapes
typedef struct { Mem *m; Skin *k; const CavernNear *n; uint8_t level; } Made;
/// A ring round an axis that is no circle: ribbed, and leaning where it grew.
static V3 round_at(const Drip *d, float a, float r, float z, float t) {
    const float s = (float)(d->seed & 1023) * 0.731f, rib = 0.17f * noise_smooth(v3(cosf(a) * 1.3f + s, sinf(a) * 1.3f, t * 1.6f), 7, (Wrap){0}) + 0.09f * noise_smooth(v3(cosf(a) * 4.f + s, sinf(a) * 4.f, t * 0.8f), 8, (Wrap){0}), rr = r * (1.f + 2.f * rib), bow = leastf(d->r, 0.12f) * 0.7f * t;
    return v3(d->at.c[0] + cosf(a) * rr + bow * noise_smooth(v3(s, t * 1.4f, 0.f), 9, (Wrap){0}), d->at.c[1] + sinf(a) * rr + bow * noise_smooth(v3(s, 5.f + t * 1.4f, 0.f), 9, (Wrap){0}), z);
}
static float bead_of(const Drip *d, float along) { const float s = (float)(d->seed >> 10 & 1023) * 0.37f; return 1.f + 0.12f * noise_smooth(v3(s, along / 0.055f, 0.5f), 11, (Wrap){0}) + 0.24f * noise_smooth(v3(s, along / 0.19f, 1.5f), 12, (Wrap){0}); }
static void turned(Made *q, const Drip *d) {
    static const size_t SEG[] = {16, 9, 6, 4}, ROWS[] = {18, 9, 5, 3}; Mem *m = q->m;
    const float long_ = fabsf(d->to.c[2] - d->at.c[2]), way = d->to.c[2] < d->at.c[2] ? -1.f : 1.f; const uint8_t l = q->level < 3 ? q->level : 3; const size_t seg = d->r > 0.18f ? SEG[l] * 3 / 2 : d->r > 0.09f ? SEG[l] : upper_n(SEG[l] / 2, 4), rows = long_ > 2.f ? ROWS[l] * 3 / 2 : long_ > 0.7f ? ROWS[l] : upper_n(ROWS[l] / 2, 3);
    V3s *rings = (V3s *)mem_grow(m, NULL, &(size_t){0}, rows + 2, sizeof(V3s)); Floats us = {0}, vs = {0};
    const float foot = d->r * (d->kind == STANDS ? 1.55f : 2.0f);
    for (size_t i = 0; i < rows + 2; i++) {
        // The first ring lies in the rock, so that none of it hangs in the air.
        const float even = i ? (float)(i - 1) / (float)rows : 0.f, t = d->kind == COLUMN ? even : d->kind == STANDS ? 1.f - powf(1.f - even, 2.2f) : 1.f - powf(1.f - even, 1.25f); float r, z = d->at.c[2] + way * long_ * t; V3s ring = {0};
        if (d->kind == COLUMN) { const float u = fabsf(t - 0.5f) * 2.f; r = d->r * (0.62f + 0.38f * u * u + 0.9f * powf(u, 7.f)); }
        else if (d->kind == STANDS) r = d->r * (powf(mostf(1.f - t, 0.f), 0.42f) * (1.05f - 0.35f * t) + 0.5f * expf(-t * 7.f));
        else r = d->r * (0.92f * powf(mostf(1.f - t, 0.f), 0.72f) + 0.9f * expf(-t * long_ / (d->r * 1.1f)));
        r *= bead_of(d, t * long_);
        if (i == rows + 1 && d->kind != COLUMN) { V3 tip = round_at(d, 0.f, 0.f, d->to.c[2], 1.f); PUSH(m, ring, tip); }
        else for (size_t k = 0; k < seg; k++) {
            const float a = (float)TAU64 * (float)k / (float)seg; V3 p = round_at(d, a, i ? mostf(r, 0.004f) : foot, z, t);
            // Its root and its foot follow the rock there.
            if (i < 2 || (d->kind == COLUMN && i > rows)) {
                const bool up = i < 2 ? way < 0.f : way > 0.f; const float end = i < 2 ? d->at.c[2] : d->to.c[2], at = up ? cavern_roof(q->n, v3(p.c[0], p.c[1], end - 0.35f), 1.2f) : cavern_floor(q->n, v3(p.c[0], p.c[1], end + 0.35f), 1.2f);
                if (up) p.c[2] = at == FLT_MAX ? p.c[2] + 0.05f : at; else p.c[2] = at == -FLT_MAX ? p.c[2] - 0.05f : at;
                p.c[2] += (i ? (i > rows ? 0.06f : 0.f) : 0.06f) * (up ? 1.f : -1.f);
            }
            PUSH(m, ring, p);
        }
        rings[i] = ring;
        PUSH(m, us, t * long_ + (i ? 0.08f : 0.f));
    }
    for (size_t k = 0; k <= seg; k++) PUSH(m, vs, (float)k / (float)seg * roundf(mostf(d->r * 6.28f, 0.2f) / 0.2f) * 0.2f);
    if (way > 0.f) for (size_t i = 0; i < rows + 2; i++) for (size_t a = 0, b = rings[i].n - 1; a < b; a++, b--) { const V3 t = rings[i].p[a]; rings[i].p[a] = rings[i].p[b]; rings[i].p[b] = t; }
    skin_rings(m, q->k, rings, rows + 2, us, vs, false);
}
static void straws(Made *q, const Drip *d) {
    if (q->level > 1) return;
    Rolls r = rolls_new(d->seed, 3); const size_t n = q->level ? 3 : 4 + rolls_below(&r, 7);
    for (size_t i = 0; i < n; i++) {
        const double a = FROM(r, 0., TAU64), far = FROM(r, 0., 0.34), l = FROM(r, 0.35, 1.1); Drip one = *d;
        one.at.c[0] += (float)(cos(a) * far); one.at.c[1] += (float)(sin(a) * far);
        const float top = cavern_roof(q->n, v3(one.at.c[0], one.at.c[1], d->at.c[2] - 0.4f), 1.f);
        if (top == FLT_MAX) continue;
        one.at.c[2] = top; one.to.c[2] = top - (d->at.c[2] - d->to.c[2]) * (float)l;
        Bar bars[3]; double rs[3]; Floats us = {0};
        for (int k = 0; k < 3; k++) { const float t = (float)k / 2.f; bars[k] = (Bar){d3((double)one.at.c[0], (double)one.at.c[1], (double)(top + 0.05f + (one.to.c[2] - top - 0.05f) * t)), d3(0., -1., 0.), d3(1., 0., 0.)}; rs[k] = k ? 0.0065 + 0.0015 * (2 - k) : 0.016; PUSH(q->m, us, t * 0.4f); }
        curve_bar(q->m, q->k, bars, rs, 3, q->level ? 3 : 5, us, 0.f, true, false);
    }
}
/// A sheet that hangs from the roof along a line down it, in folds, thicker at its hem.
static void curtain(Made *q, const Drip *d) {
    static const size_t ALONG[] = {22, 12, 6, 3}, DOWN[] = {5, 3, 2, 1}; Mem *m = q->m; const uint8_t l = q->level < 3 ? q->level : 3; const size_t n = ALONG[l], rows = DOWN[l] + 1; const V3 go = sub(d->to, d->at); const float far = hypotf(go.c[0], go.c[1]), s = (float)(d->seed & 511) * 0.61f; const V3 side = v3(-go.c[1] / mostf(far, 1e-4f), go.c[0] / mostf(far, 1e-4f), 0.f);
    V3s *rings = (V3s *)mem_grow(m, NULL, &(size_t){0}, n + 1, sizeof(V3s)); Floats us = {0}, vs = {0};
    for (size_t i = 0; i <= n; i++) {
        const float u = (float)i / (float)n, ends = sqrtf(mostf(sinf((float)PI64 * withinf(u, 0.03f, 0.97f)), 0.f)); V3s ring = {0};
        // Down its one face and up the other.
        for (size_t j = 0; j < 2 * rows; j++) {
            const bool back_ = j >= rows; const float t = (float)(back_ ? 2 * rows - 1 - j : j) / (float)(rows - 1), wave = sinf(u * far * 13.f + s) * 0.055f * (0.4f + t) + 0.05f * noise_smooth(v3(u * 2.f, s, t * 0.6f), 21, (Wrap){0}); V3 p = add(add(d->at, mul(go, u)), mul(side, wave * ends));
            const float top = cavern_roof(q->n, v3(p.c[0], p.c[1], leastf(d->at.c[2], d->to.c[2]) - 0.25f), 2.5f);
            p.c[2] = (top == FLT_MAX ? p.c[2] : top) + 0.05f - t * (0.05f + d->r * ends * (0.75f + 0.35f * noise_smooth(v3(u * 3.f + s, 0.3f, 0.1f), 22, (Wrap){0})));
            PUSH(m, ring, add(p, mul(side, (back_ ? -1.f : 1.f) * (0.008f + 0.012f * grid_smoothstep(0.8f, 1.f, t)) * (0.35f + 0.65f * ends))));
        }
        rings[i] = ring;
        PUSH(m, us, u * far);
    }
    for (size_t j = 0; j <= 2 * rows; j++) PUSH(m, vs, (float)j / (float)(rows - 1) * d->r);
    skin_rings(m, q->k, rings, n + 1, us, vs, false);
}
static Drips own_drops(Mem *m, const CavernPlan *p, const RCave *c, size_t piece, V3 *lo, V3 *hi) {
    Drips o = {0};
    if (!cavern_box(p, piece, lo, hi)) return o;
    const Drips all = dripped(m, p, c, *lo, *hi);
    for (size_t i = 0; i < all.n; i++) if (cavern_seat(p, all.p[i].kind == STANDS || all.p[i].kind == COLUMN ? all.p[i].to : all.p[i].at) == piece) PUSH(m, o, all.p[i]);
    return o;
}
bool cavern_dripping(Mem *m, const CavernPlan *p, const RCave *c, size_t piece) { V3 lo, hi; return own_drops(m, p, c, piece, &lo, &hi).n > 0; }
Mesh cavern_drip(Mem *m, const CavernPlan *p, const RCave *c, size_t piece, uint8_t level) {
    V3 lo, hi; Skin k = {.soft = true}; const Drips all = own_drops(m, p, c, piece, &lo, &hi); const V3 pad = v3(2.f, 2.f, 2.f); const CavernNear n = cavern_near(m, p, sub(lo, pad), add(hi, pad)); Made q = {m, &k, &n, level};
    for (size_t i = 0; i < all.n; i++) {
        const Drip *d = &all.p[i];
        // Far off only what is large is there.
        if (level == 3 && len(sub(d->to, d->at)) < 0.8f) continue;
        if (d->kind == STRAW) straws(&q, d); else if (d->kind == CURTAIN) curtain(&q, d); else turned(&q, d);
    }
    return skin_mesh(m, &k);
}

// ---- water
typedef struct { float x0, y0, z, cell; int nx, ny; } Lake;
/// One sheet of water at a height: a square wherever the open reaches, a little into the rock beside it.
static void lie(Mem *m, const CavernPlan *p, V2 lo, V2 hi, float z, float cell, V2 round_, float far, V3s *at, Tris *tris) {
    const int nx = (int)ceilf((hi.c[0] - lo.c[0]) / cell), ny = (int)ceilf((hi.c[1] - lo.c[1]) / cell);
    if (nx < 1 || ny < 1 || (double)nx * ny > 4e6) return;
    Ids own = {0}; Flags open = {0};
    SIZED(m, own, (size_t)(nx + 1) * (size_t)(ny + 1)); FILL(own, UINT32_MAX); SIZED(m, open, own.n);
    // Asked in blocks, so that each asks only of what is near it.
    for (int by = 0; by <= ny; by += 16) for (int bx = 0; bx <= nx; bx += 16) {
        Mem mine; mem_open(&mine);
        const V3 a = v3(lo.c[0] + (float)bx * cell, lo.c[1] + (float)by * cell, z), b = v3(a.c[0] + 16.f * cell, a.c[1] + 16.f * cell, z); const CavernNear n = cavern_near(&mine, p, sub(a, v3(1.f, 1.f, 3.f)), add(b, v3(1.f, 1.f, 3.f)));
        if (n.beads.n || n.rooms.n) for (int j = by; j < by + 16 && j <= ny; j++) for (int i = bx; i < bx + 16 && i <= nx; i++) { const V3 q = v3(lo.c[0] + (float)i * cell, lo.c[1] + (float)j * cell, z); bool in = hypotf(q.c[0] - round_.c[0], q.c[1] - round_.c[1]) < far && cavern_deep(&n, q) < 0.f; for (size_t k = 0; k < n.mouths.n && in; k++) in = cavern_out(&n.mouths.p[k], q) < 0.5f; AT(open, (size_t)j * (size_t)(nx + 1) + (size_t)i) = in; }
        mem_close(&mine);
    }
    for (int j = 0; j < ny; j++) for (int i = 0; i < nx; i++) {
        bool any = false; uint32_t v[4];
        for (int dy = -1; dy <= 2; dy++) for (int dx = -1; dx <= 2; dx++) { const int x = i + dx, y = j + dy; if (x >= 0 && y >= 0 && x <= nx && y <= ny && (dx + dy > -2) && AT(open, (size_t)y * (size_t)(nx + 1) + (size_t)x)) any = true; }
        if (!any) continue;
        for (int k = 0; k < 4; k++) { const int x = i + (k == 1 || k == 2), y = j + (k > 1); uint32_t *o = &AT(own, (size_t)y * (size_t)(nx + 1) + (size_t)x); if (*o == UINT32_MAX) { *o = (uint32_t)at->n; PUSH(m, *at, v3(lo.c[0] + (float)x * cell, lo.c[1] + (float)y * cell, z)); } v[k] = *o; }
        PUSH(m, *tris, (Tri){{v[0], v[1], v[2]}}); PUSH(m, *tris, (Tri){{v[0], v[2], v[3]}});
    }
}
Mesh cavern_sheet(Mem *m, V3s at, Tris tris) {
    Mesh o = mesh_of_tris(m, at, tris); V2s uv = {0}; Floats soft = {0}, none = {0};
    for (size_t t = 0; t < tris.n; t++) { PUSH(m, soft, 1.f); for (int k = 0; k < 3; k++) { const V3 q = at.p[tris.p[t].v[k]]; PUSH(m, uv, uv2(q.c[0], q.c[1])); } }
    set_v2(m, &o, "uv", BY_CORNER, uv); set_f32(m, &o, "soft", BY_FACE, soft);
    floats_to(m, &none, tris.n, 0.f);
    set_f32(m, &o, "wear", BY_FACE, none);
    Floats still = {0};
    floats_to(m, &still, at.n, 0.f);
    set_f32(m, &o, "mark:own_r", BY_POINT, still); set_f32(m, &o, "mark:own_g", BY_POINT, still); set_f32(m, &o, "mark:own_b", BY_POINT, still);
    return o;
}
Mesh cavern_water(Mem *m, const CavernPlan *p, const RCave *c, uint8_t level) {
    V3s at = {0}; Tris tris = {0}; const float times_ = level ? (float)(1u << (level < 3 ? level : 3)) : 1.f;
    if (c->water.is) {
        V2 lo = uv2(FLT_MAX, FLT_MAX), hi = uv2(-FLT_MAX, -FLT_MAX);
        for (size_t i = 0; i < p->beads.n; i++) for (int k = 0; k < 2; k++) { lo.c[k] = leastf(lo.c[k], p->beads.p[i].at.c[k] - 8.f); hi.c[k] = mostf(hi.c[k], p->beads.p[i].at.c[k] + 8.f); }
        for (size_t i = 0; i < p->rooms.n; i++) for (int k = 0; k < 2; k++) { lo.c[k] = leastf(lo.c[k], p->rooms.p[i].at.c[k] - p->rooms.p[i].r * 1.5f); hi.c[k] = mostf(hi.c[k], p->rooms.p[i].at.c[k] + p->rooms.p[i].r * 1.5f); }
        const float cell = mostf(0.5f, sqrtf((hi.c[0] - lo.c[0]) * (hi.c[1] - lo.c[1]) / 2e6f)) * times_;
        lie(m, p, lo, hi, (float)c->water.v, cell, uv2(0.f, 0.f), FLT_MAX, &at, &tris);
    }
    for (size_t i = 0; i < p->rooms.n; i++) {
        const CavernRoom *r = &p->rooms.p[i]; const float z = r->at.c[2] - 0.20f, far = r->wet * 1.7f;
        if (r->wet > 0.f && !(c->water.is && (float)c->water.v > z - 0.05f)) lie(m, p, uv2(r->pool.c[0] - far, r->pool.c[1] - far), uv2(r->pool.c[0] + far, r->pool.c[1] + far), z, 0.3f * times_, r->pool, far, &at, &tris);
    }
    return cavern_sheet(m, at, tris);
}
