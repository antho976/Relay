// See apart.h.
#include "review/apart.h"
#include "base/sort.h"

static float sq(float x) { return x * x; }
static size_t to_place(float x) { return place((double)x); }
static size_t less(size_t a, size_t b) { return a > b ? a - b : 0; }
static const float TURN = 57.295779513082320876798154814105170332405472466564f;

ApartSide sides_side(Mem *m, Rgbas px, Flags on, unsigned threads) {
    ApartSide s = {.px = px, .on = on};
    SIZED(m, s.lab, px.n);
    subject_labs(px.p, px.n, threads, s.lab.p);
    return s;
}
/// The first and the last row there is any of the reference in.
static bool rows_of(const ApartGround *g, size_t *first, size_t *last) {
    size_t i = 0, n = g->want.on.n;
    while (i < n && !g->want.on.p[i]) i++;
    if (i == n) return false;
    while (!g->want.on.p[n - 1]) n--;
    *first = i / g->w;
    *last = (n - 1) / g->w;
    return true;
}
float sides_high(const ApartGround *g) { size_t a, b; return rows_of(g, &a, &b) ? (float)(b - a + 1) : 1.f; }
float sides_meets(const ApartGround *g) {
    size_t both = 0, any = 0;
    for (size_t i = 0; i < g->want.on.n; i++) { bool a = g->want.on.p[i], b = AT(g->mine.on, i); both += a && b; any += a || b; }
    return (float)both / (float)(any ? any : 1);
}

// ---- outlines
/// One pixel of an outline: how far off, whether nothing of the reference is there, where, and its size in metres.
typedef struct { bool is, none; uint32_t part, region; ApartWay way; float by, metre; V2 at; } Edging;
typedef struct { const ApartGround *g; const ApartKnown *k; const uint8_t *theirs; int32_t reach, r; bool (*whole)(const void *, uint32_t, ApartWay); const void *of; Edging *out; } Walk;
static bool on_at(const Walk *k, const uint8_t *m, int32_t x, int32_t y) { return x >= 0 && y >= 0 && x < (int32_t)k->g->w && y < (int32_t)k->g->h && m[(size_t)y * k->g->w + (size_t)x]; }
static void go(int32_t x, int32_t y, V2 n, float t, int32_t *u, int32_t *v) { *u = (int32_t)roundf((float)x + n.c[0] * t); *v = (int32_t)roundf((float)y + n.c[1] * t); }
static Edging hit_at(const Walk *k, size_t i) {
    const uint8_t *mine = k->g->mine.on.p, *theirs = k->theirs;
    int32_t w = (int32_t)k->g->w, h = (int32_t)k->g->h, x = (int32_t)(i % k->g->w), y = (int32_t)(i / k->g->w), u, v;
    Edging no = {0}, out = {.is = true};
    if (!mine[i] || !x || !y || x == w - 1 || y == h - 1) return no;
    if (on_at(k, mine, x + 1, y) && on_at(k, mine, x - 1, y) && on_at(k, mine, x, y + 1) && on_at(k, mine, x, y - 1)) return no;
    float gx = 0.f, gy = 0.f;
    for (int32_t dy = -k->r; dy <= k->r; dy++) for (int32_t dx = -k->r; dx <= k->r; dx++) if (on_at(k, mine, x + dx, y + dy)) { gx -= (float)dx; gy -= (float)dy; }
    float l = hypotf(gx, gy);
    if (l < 1.f) return no;
    V2 n = {{gx / l, gy / l}};
    if (on_at(k, theirs, x, y)) {
        out.by = (float)k->reach;
        for (int32_t t = 1; t <= k->reach; t++) {
            go(x, y, n, (float)t, &u, &v);
            // Another part of mine is reached first: nothing is said of the gap between.
            if (t > 2 && on_at(k, mine, u, v)) return no;
            if (u <= 0 || v <= 0 || u >= w - 1 || v >= h - 1) return no;
            if (!on_at(k, theirs, u, v)) { out.by = (float)t - 1.f; break; }
        }
    } else {
        out.by = -(float)k->reach;
        out.none = true;
        for (int32_t t = 1; t <= k->reach; t++) {
            go(x, y, n, -(float)t, &u, &v);
            if (on_at(k, theirs, u, v)) { out.by = -(float)t + 0.5f; out.none = false; break; }
            if (!on_at(k, mine, u, v)) { out.by = -(float)t; break; }
        }
    }
    out.way = fabsf(n.c[0]) > fabsf(n.c[1]) ? (n.c[0] > 0.f ? WAY_RIGHT : WAY_LEFT) : n.c[1] > 0.f ? WAY_DOWN : WAY_UP;
    out.part = k->k->part.p[i];
    if (out.part == UINT32_MAX) return no;
    out.region = k->whole && k->whole(k->of, out.part, out.way) ? UINT32_MAX : k->k->region.p[i];
    out.at = (V2){{(float)x, (float)y}};
    out.metre = k->k->metre.p[i];
    return out;
}
static void walk_some(void *of, size_t from, size_t to) { const Walk *k = of; for (size_t i = from; i < to; i++) k->out[i] = hit_at(k, i); }
static bool same_run(const Edging *a, const Edging *b) { return a->part == b->part && a->region == b->region && a->way == b->way; }
ApartOffs sides_outline(Mem *m, const ApartGround *g, const ApartKnown *k, const Flags *apart, bool (*whole)(const void *, uint32_t, ApartWay), const void *of) {
    Mem own;
    mem_open(&own);
    ApartOffs out = {0};
    float high = sides_high(g);
    size_t n = g->w * g->h;
    struct { Edging *p; size_t n, cap; } hits = {0};
    Flags theirs = {0};
    SIZED(&own, hits, n);
    SIZED(&own, theirs, n);
    for (size_t i = 0; i < n; i++) theirs.p[i] = g->want.on.p[i] && !AT(*apart, i);
    Walk walk = {g, k, theirs.p, (int32_t)mostf(high * 0.16f, 6.f), (int32_t)withinf(roundf(high / 120.f), 2.f, 5.f), whole, of, hits.p};
    share(n, 4096, g->threads, walk_some, &walk);
    // By part, region and way, within each by how far off, like in the order they are met.
    Keyeds a = {0}, b = {0};
    for (size_t i = 0; i < n; i++) if (hits.p[i].is) PUSH(&own, a, (Keyed){(uint64_t)((int64_t)rank(hits.p[i].by) + 2147483648) << 2 | hits.p[i].way, (uint32_t)i});
    for (size_t i = 0; i < a.n; i++) a.p[i].key = (a.p[i].key & 3) << 32 | a.p[i].key >> 2;
    sort_keyed(&own, &a, &b, 1);
    for (size_t i = 0; i < a.n; i++) a.p[i].key = (uint64_t)hits.p[a.p[i].v].part << 32 | hits.p[a.p[i].v].region;
    sort_keyed(&own, &a, &b, 1);
    size_t short_ = to_place(mostf(high * 0.018f, 6.f));
    for (size_t from = 0, to; from < a.n; from = to) {
        const Edging *first = &hits.p[a.p[from].v];
        for (to = from + 1; to < a.n && same_run(first, &hits.p[a.p[to].v]); ) to++;
        size_t many = to - from, none = 0;
        if (many < short_) continue;
        const Edging *mid = &hits.p[a.p[from + many / 2].v];
        float q1 = hits.p[a.p[from + many / 4].v].by, q3 = hits.p[a.p[from + many * 3 / 4].v].by;
        // As much off all along, or it is a wobble and no size.
        if (fabsf(mid->by) < mostf(high * 0.006f, 1.6f) || q1 * q3 <= 0.f) continue;
        float x = -0.f, y = -0.f;
        for (size_t i = from; i < to; i++) { const Edging *q = &hits.p[a.p[i].v]; x += q->at.c[0]; y += q->at.c[1]; none += q->none; }
        ApartOff o = {first->part, first->region, first->way, mid->by * mid->metre, none * 2 > many, many, {{x / (float)many, y / (float)many}}};
        PUSH(m, out, o);
        size_t j = out.n - 1;
        for (; j && rank(fabsf(out.p[j - 1].by) * (float)out.p[j - 1].len) < rank(fabsf(o.by) * (float)many); j--) out.p[j] = out.p[j - 1];
        out.p[j] = o;
    }
    mem_close(&own);
    return out;
}

// ---- things only one has
/// How far apart two colours are where light is counted for less than hue: a shade is not a paint.
static float apart(V3 a, V3 b) { return sqrtf(sq(0.6f * (a.c[0] - b.c[0])) + sq(1.6f * (a.c[1] - b.c[1])) + sq(1.6f * (a.c[2] - b.c[2]))); }
/// Which of `v` most of the pixels have: of two as many the larger; `at`: where each looks, or NULL for itself.
static uint32_t nearest(Mem *m, const Ids *px, const uint32_t *at, const Ids *v) {
    struct { uint64_t *p; size_t n, cap; } all = {0};
    size_t step = px->n / 400 ? px->n / 400 : 1, best = 0;
    uint32_t is = UINT32_MAX;
    for (size_t i = 0; i < px->n; i += step) { size_t q = at ? at[px->p[i]] : px->p[i]; if (q < v->n && v->p[q] != UINT32_MAX) PUSH(m, all, v->p[q]); }
    sort_numbers(all.p, all.n);
    for (size_t i = 0, j; i < all.n; i = j) {
        for (j = i + 1; j < all.n && all.p[j] == all.p[i]; ) j++;
        if (j - i >= best) { best = j - i; is = (uint32_t)all.p[i]; }
    }
    return is;
}
/// Whether the way from a pixel to the nearest of mine goes over ground.
static bool gap(const ApartSide *s, size_t w, size_t p, size_t q) {
    if (q >= s->on.n) return false;
    float ax = (float)(p % w), ay = (float)(p / w), bx = (float)(q % w), by = (float)(q / w);
    for (int k = 1; k < 10; k++) {
        float t = (float)k / 10.f;
        if (!AT(s->on, to_place(roundf(ay + (by - ay) * t)) * w + to_place(roundf(ax + (bx - ax) * t)))) return true;
    }
    return false;
}
ApartOnlys sides_only(Mem *m, const ApartGround *g, const ApartKnown *k, float metre, Flags *away_px) {
    Mem own;
    mem_open(&own);
    size_t w = g->w, h = g->h, n = w * h, count = 0;
    float high = sides_high(g), all;
    ApartOnlys out = {0};
    Floats to_mine, to_want, d;
    Ids near_mine, at, of, px = {0};
    Flags off = {0};
    *away_px = (Flags){0};
    SIZED(m, *away_px, n);
    FILL(*away_px, 0);
    SIZED(&own, off, n);
    for (size_t i = 0; i < n; i++) count += g->want.on.p[i] != 0;
    all = (float)(count ? count : 1);
    subject_far(&own, g->mine.on.p, w, h, g->threads, &to_mine, &near_mine);
    subject_far(&own, g->want.on.p, w, h, g->threads, &to_want, &at);
    bool any = false;
    for (int pass = 0; pass < 2; pass++) {
        const ApartSide *side = pass ? &g->mine : &g->want;
        const Floats *away = pass ? &to_want : &to_mine;
        CutLumps lumps;
        // What is a little wide of the outline is that part's, and said there.
        for (size_t i = 0; i < n; i++) off.p[i] = side->on.p[i] && away->p[i] > high * 0.012f;
        subject_pieces(&own, off.p, w, h, true, &of, &lumps);
        for (size_t i = 0; i < lumps.n; i++) {
            const CutLump *l = &lumps.p[i];
            if (!((float)l->n > all * 0.006f)) continue;
            float deep = 0.f, best = 0.f;
            size_t mid = 0;
            V3s c = {0};
            px.n = 0;
            for (size_t y = l->b[1]; y < l->b[3]; y++) for (size_t x = l->b[0]; x < l->b[2]; x++) if (of.p[y * w + x] == i) PUSH(&own, px, (uint32_t)(y * w + x));
            for (size_t j = 0; j < px.n; j++) {
                size_t p = px.p[j];
                deep = mostf(deep, away->p[p]);
                float e = hypotf((float)(p % w) - l->mid[0], (float)(p / w) - l->mid[1]);
                if (!j || rank(e) < rank(best)) { best = e; mid = p; }
                PUSH(&own, c, side->lab.p[p]);
            }
            if (deep < high * 0.055f) continue;
            V3 blend = sides_blend(c.p, c.n);
            if (!pass) {
                size_t by = to_place(high * 0.05f) + 2, gaps = 0;
                V3s round = {0};
                for (size_t y = less(l->b[1], by); y < l->b[3] + by && y < h; y++) for (size_t x = less(l->b[0], by); x < l->b[2] + by && x < w; x++) {
                    size_t q = y * w + x;
                    if (side->on.p[q] && g->mine.on.p[q] && to_mine.p[q] == 0.f) PUSH(&own, round, side->lab.p[q]);
                }
                // A pale gold ring round a head may be as near to skin as skin is, and shows the ground inside it. What has the colours of
                // what it grows from, with no ground between the two, is that thing being larger.
                if (deep < high * 0.15f) {
                    for (size_t j = 0; j < px.n; j++) gaps += gap(side, w, px.p[j], near_mine.p[px.p[j]]);
                    if (gaps * 10 < px.n * 3 && round.n && sides_share(&round, blend) > 0.5f && apart(sides_colours(&own, &round, 3).p[0].lab, blend) < 0.09f) continue;
                }
                for (size_t j = 0; j < px.n; j++) away_px->p[px.p[j]] = 1;
                any = true;
            }
            ApartOnly o = {.want = !pass, .size = {{(float)(l->b[2] - l->b[0]) * metre, (float)(l->b[3] - l->b[1]) * metre}}, .part_of = (float)l->n / all, .at = {{(float)(mid % w), (float)(mid / w)}},
                .region = nearest(&own, &px, pass ? NULL : near_mine.p, &k->region), .part = nearest(&own, &px, pass ? NULL : near_mine.p, &k->part), .colour = sides_called(blend)};
            memcpy(o.b, l->b, sizeof o.b);
            PUSH(m, out, o);
            size_t j = out.n - 1;
            for (; j && rank(out.p[j - 1].part_of) < rank(o.part_of); j--) out.p[j] = out.p[j - 1];
            out.p[j] = o;
        }
    }
    // And the thin edge of them that was left as somebody's outline.
    if (any) {
        subject_far(&own, away_px->p, w, h, g->threads, &d, &at);
        for (size_t i = 0; i < n; i++) away_px->p[i] |= g->want.on.p[i] && !g->mine.on.p[i] && d.p[i] < high * 0.02f;
    }
    mem_close(&own);
    return out;
}

// ---- the reference's cut put right
static float gap_of(V3 a, V3 b) { return sqrtf(sq(a.c[0] - b.c[0]) + sq(1.8f * (a.c[1] - b.c[1])) + sq(1.8f * (a.c[2] - b.c[2]))); }
/// Of each patch: its own colour in the reference, mine there, and what is round it in neither and in both. Summed as they come.
typedef struct { V3 sum[4]; size_t n[4]; float rough; } Patch;
static void patch_add(Patch *p, int is, V3 c) { p->sum[is] = add(p->sum[is], c); p->n[is]++; }
static V3 patch_mid(const Patch *p, int is) { float n = mostf((float)p->n[is], 1.f); return v3(p->sum[is].c[0] / n, p->sum[is].c[1] / n, p->sum[is].c[2] / n); }
void sides_mend(ApartGround *g) {
    Mem own;
    mem_open(&own);
    size_t w = g->w, h = g->h, n = w * h;
    Flags odd = {0}, half = {0};
    Ids of, of2, near;
    CutLumps lumps, l2;
    Floats dist;
    SIZED(&own, odd, n);
    SIZED(&own, half, n);
    for (size_t i = 0; i < n; i++) { odd.p[i] = !g->want.on.p[i] != !g->mine.on.p[i]; half.p[i] = odd.p[i] && g->want.on.p[i]; }
    // Too much and too little apart: they may touch, and are two things.
    subject_pieces(&own, half.p, w, h, false, &of, &lumps);
    for (size_t i = 0; i < n; i++) half.p[i] = odd.p[i] && !g->want.on.p[i];
    subject_pieces(&own, half.p, w, h, false, &of2, &l2);
    size_t first = lumps.n;
    for (size_t i = 0; i < n; i++) if (half.p[i]) of.p[i] = of2.p[i] + (uint32_t)first;
    struct { Patch *p; size_t n, cap; } all = {0};
    SIZED(&own, all, first + l2.n);
    if (all.n) {
        for (size_t i = 0; i < all.n; i++) all.p[i] = (Patch){0};
        subject_far(&own, odd.p, w, h, g->threads, &dist, &near);
        float r = sides_high(g) / 40.f + 3.f;
        for (size_t i = 0; i < n; i++) {
            if (odd.p[i]) { Patch *p = &AT(all, of.p[i]); patch_add(p, 0, g->want.lab.p[i]); patch_add(p, 1, g->mine.lab.p[i]); }
            else if (dist.p[i] > 1.5f && dist.p[i] < r && near.p[i] != UINT32_MAX) patch_add(&AT(all, of.p[near.p[i]]), g->want.on.p[i] ? 3 : 2, g->want.lab.p[i]);
        }
        for (size_t i = 0; i < n; i++)
            if (!odd.p[i] && dist.p[i] > 1.5f && dist.p[i] < r && near.p[i] != UINT32_MAX && !g->want.on.p[i]) { Patch *p = &AT(all, of.p[near.p[i]]); p->rough += gap_of(g->want.lab.p[i], patch_mid(p, 2)); }
        Flags flip = {0};
        SIZED(&own, flip, all.n);
        for (size_t i = 0; i < all.n; i++) {
            const Patch *p = &all.p[i];
            flip.p[i] = 0;
            if (p->n[2] < 6 || p->n[0] < 4) continue;
            V3 mine = patch_mid(p, 0), out = patch_mid(p, 2);
            float rough = p->rough / (float)p->n[2], to_out = gap_of(mine, out), to_in = p->n[3] ? gap_of(mine, patch_mid(p, 3)) : 1.f, as_mine = gap_of(mine, patch_mid(p, 1));
            flip.p[i] = i < first ? to_out < 0.03f + rough && to_in > 2.f * to_out : (to_out > 0.06f + 1.5f * rough && to_in < to_out) || (to_out > 0.03f + 0.8f * rough && as_mine < 0.8f * to_out);
        }
        for (size_t i = 0; i < n; i++) if (odd.p[i] && AT(flip, of.p[i])) g->want.on.p[i] = g->mine.on.p[i];
    }
    mem_close(&own);
}
static float span(const Flags *on, size_t w, size_t y) {
    size_t a = 0, b = w;
    const uint8_t *r = SPAN(*on, y * w, w);
    while (a < w && !r[a]) a++;
    if (a == w) return 0.f;
    while (!r[b - 1]) b--;
    return (float)(b - a);
}
/// Over a few rows, so that one stray pixel is no width.
static float mid_span(const ApartGround *g, const Flags *on, size_t y) {
    float v[5] = {0.f};
    size_t n = 0;
    for (size_t q = less(y, 2); q <= y + 2 && q < g->h; q++) {
        size_t j = n++;
        float x = span(on, g->w, q);
        for (; j && v[j - 1] > x; j--) v[j] = v[j - 1];
        v[j] = x;
    }
    return SPOT(v, n / 2);
}
ApartWides sides_widths(Mem *m, const ApartGround *g, size_t rows) {
    ApartWides out = {0};
    size_t a, b;
    if (rows_of(g, &a, &b)) for (size_t i = 0; i < rows; i++) {
        float at = ((float)i + 0.5f) / (float)rows;
        size_t y = a + to_place((float)(b - a) * at);
        PUSH(m, out, (ApartWide){at, mid_span(g, &g->want.on, y), mid_span(g, &g->mine.on, y)});
    }
    return out;
}
Ids sides_spread(Mem *m, const ApartGround *g, const Ids *region) {
    Mem own;
    mem_open(&own);
    Flags on = {0};
    Floats d;
    Ids near, out = {0};
    SIZED(&own, on, region->n);
    for (size_t i = 0; i < on.n; i++) on.p[i] = region->p[i] != UINT32_MAX;
    subject_far(&own, on.p, g->w, g->h, g->threads, &d, &near);
    SIZED(m, out, region->n);
    for (size_t i = 0; i < out.n; i++) out.p[i] = near.p[i] == UINT32_MAX ? UINT32_MAX : region->p[near.p[i]];
    mem_close(&own);
    return out;
}

// ---- colours
V3 sides_blend(const V3 *c, size_t n) {
    V3 s = {{0}};
    float many = 0.f;
    for (size_t i = 0; i < n; i++) { s = add(s, c[i]); many += 1.f; }
    many = mostf(many, 1.f);
    return v3(s.c[0] / many, s.c[1] / many, s.c[2] / many);
}
static float around(float x, float by) { float r = fmodf(x, by); return r < 0.f ? r + fabsf(by) : r; }
const char *sides_called(V3 c) {
    float l = c.c[0], chroma = hypotf(c.c[1], c.c[2]), hue = around(atan2f(c.c[2], c.c[1]) * TURN, 360.f);
    if (l < 0.2f || (l < 0.3f && chroma < 0.03f)) return "black";
    if (chroma < 0.028f) return l < 0.45f ? "dark grey" : l < 0.76f ? "grey" : l < 0.92f ? "light grey" : "white";
    if (!(hue >= 15.f && hue < 345.f)) return l > 0.68f ? "pink" : l < 0.38f ? "dark red" : "red";
    if (hue < 40.f) return l < 0.38f ? "dark red" : l > 0.72f && chroma < 0.13f ? "pink" : "red";
    if (hue < 70.f) return l < 0.52f ? "brown" : chroma > 0.125f ? "orange" : "tan";
    if (hue < 104.f) return chroma < 0.05f ? (l > 0.85f ? "cream" : l > 0.5f ? "beige" : "brown") : l < 0.45f ? "bronze" : l > 0.9f ? "yellow" : "gold";
    if (hue < 128.f) return l < 0.62f ? "olive" : "yellow green";
    if (hue < 172.f) return l < 0.38f ? "dark green" : "green";
    if (hue < 225.f) return l < 0.38f ? "dark teal" : "teal";
    if (hue < 285.f) return l < 0.38f ? "dark blue" : "blue";
    return hue < 320.f ? "purple" : "magenta";
}
bool sides_like(V3 a, V3 b) {
    float ca = hypotf(a.c[1], a.c[2]), cb = hypotf(b.c[1], b.c[2]);
    if (ca < 0.03f || cb < 0.03f) return ca < 0.045f && cb < 0.045f && fabsf(a.c[0] - b.c[0]) < 0.2f;
    float turn = (atan2f(a.c[2], a.c[1]) - atan2f(b.c[2], b.c[1])) * TURN;
    return fabsf(around(turn + 540.f, 360.f) - 180.f) < 16.f && fabsf(a.c[0] - b.c[0]) < 0.25f;
}
const char *sides_shade(Mem *m, V3 a, V3 b) {
    const char *say[3];
    int n = 0;
    float ca = hypotf(a.c[1], a.c[2]), cb = hypotf(b.c[1], b.c[2]);
    if (fabsf(b.c[0] - a.c[0]) > 0.06f) say[n++] = b.c[0] > a.c[0] ? "lighter" : "darker";
    if (fabsf(cb - ca) > 0.03f && fabsf(cb / mostf(ca, 0.01f) - 1.f) > 0.25f) say[n++] = cb > ca ? "stronger" : "duller";
    if (ca > 0.03f && cb > 0.03f && n < 2 && fabsf(b.c[2] - a.c[2]) > 0.03f) say[n++] = b.c[2] > a.c[2] ? "yellower" : "bluer";
    return !n ? NULL : n == 1 ? say[0] : ask_say(m, "%s and %s", say[0], say[1]);
}
ApartColours sides_colours(Mem *m, const V3s *px, size_t n) {
    ApartColours one = {0};
    if (!px->n) return one;
    Mem own;
    mem_open(&own);
    V3s few = {0}, mid = {0};
    Floats near = {0}, o = {0};
    for (size_t i = 0, step = px->n / 3000 ? px->n / 3000 : 1; i < px->n; i += step) PUSH(&own, few, px->p[i]);
    PUSH(&own, mid, sides_blend(few.p, few.n));
    SIZED(&own, near, few.n);
    SIZED(&own, o, few.n);
    for (size_t i = 0; i < few.n; i++) near.p[i] = apart(few.p[i], mid.p[0]);
    while (mid.n < n) {
        // Not the furthest of all: one odd pixel is no colour. The tenth from the top is; of those as far off, as they come.
        copy(o.p, near.p, near.n * sizeof *near.p);
        subject_sort(&own, &o);
        size_t left = few.n / 40 < o.n - 1 ? few.n / 40 : o.n - 1, over = 0, i = 0;
        float x = AT(o, o.n - 1 - left);
        for (size_t j = 0; j < o.n; j++) over += rank(o.p[j]) > rank(x);
        for (left -= over; rank(AT(near, i)) != rank(x) || left--; ) i++;
        if (near.p[i] < 0.05f) break;
        V3 c = few.p[i];
        PUSH(&own, mid, c);
        for (size_t j = 0; j < few.n; j++) near.p[j] = leastf(near.p[j], apart(few.p[j], c));
    }
    ApartColours out = {0}, sum = {0};
    for (int round = 0; round < 8; round++) {
        SIZED(&own, sum, mid.n);
        FILL(sum, (ApartColour){0});
        for (size_t j = 0; j < few.n; j++) {
            size_t i = 0;
            float best = apart(few.p[j], mid.p[0]);
            for (size_t k = 1; k < mid.n; k++) { float d = apart(few.p[j], mid.p[k]); if (rank(d) < rank(best)) { best = d; i = k; } }
            sum.p[i].lab = add(sum.p[i].lab, few.p[j]);
            sum.p[i].part += 1.f;
        }
        out.n = mid.n = 0;
        for (size_t i = 0; i < sum.n; i++) {
            float s = sum.p[i].part;
            if (!(s > 0.f)) continue;
            V3 c = v3(sum.p[i].lab.c[0] / s, sum.p[i].lab.c[1] / s, sum.p[i].lab.c[2] / s);
            PUSH(&own, out, (ApartColour){c, s / (float)few.n});
            PUSH(&own, mid, c);
        }
    }
    // Two shades of one paint are one colour here.
    for (size_t i = 1; i < out.n; i++) for (size_t j = i; j && rank(out.p[j - 1].part) < rank(out.p[j].part); j--) { ApartColour t = out.p[j]; out.p[j] = out.p[j - 1]; out.p[j - 1] = t; }
    for (size_t i = 0; i < out.n; i++) {
        ApartColour c = out.p[i];
        size_t j = 0;
        while (j < one.n && !(apart(one.p[j].lab, c.lab) < 0.055f || !strcmp(sides_called(one.p[j].lab), sides_called(c.lab)))) j++;
        if (j == one.n) { PUSH(m, one, c); continue; }
        ApartColour *q = &one.p[j];
        float t = q->part + c.part;
        for (int k = 0; k < 3; k++) q->lab.c[k] = (q->lab.c[k] * q->part + c.lab.c[k] * c.part) / t;
        q->part = t;
    }
    mem_close(&own);
    return one;
}
float sides_share(const V3s *px, V3 c) {
    size_t n = 0;
    for (size_t i = 0; i < px->n; i++) n += apart(px->p[i], c) < 0.1f;
    return (float)n / (float)(px->n ? px->n : 1);
}
static Floats run_of(Mem *m, const V3s *v, const float d[3]) {
    Floats o = {0};
    for (size_t i = 0, step = v->n / 2000 ? v->n / 2000 : 1; i < v->n; i += step) { const float *c = v->p[i].c; PUSH(m, o, 0.6f * c[0] * d[0] + 1.6f * c[1] * d[1] + 1.6f * c[2] * d[2]); }
    subject_sort(m, &o);
    return o;
}
float sides_moved(const V3s *a, const V3s *b) {
    static const float D = 0.577f, WAYS[7][3] = {{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}, {D, D, D}, {D, -D, D}, {D, D, -D}, {-D, D, D}};
    float all = -0.f;
    if (!a->n || !b->n) return 1.f;
    Mem own;
    mem_open(&own);
    for (int k = 0; k < 7; k++) {
        Floats x = run_of(&own, a, WAYS[k]), y = run_of(&own, b, WAYS[k]);
        float s = -0.f;
        for (int i = 0; i < 64; i++) { float at = ((float)i + 0.5f) / 64.f; s += fabsf(AT(x, to_place(at * (float)x.n)) - AT(y, to_place(at * (float)y.n))); }
        all += s / 64.f;
    }
    mem_close(&own);
    return all / 7.f;
}

// ---- detail and light
typedef struct { const float *v, *m, *k; float *a, *b; size_t w, h; int32_t r; bool along; } Pass;
/// Every pixel's sum in the order of `j`, as one pixel after the other would have it, but a stretch of a row at a time.
static void pass_some(void *of, size_t from, size_t to) {
    const Pass *p = of;
    const int64_t w = (int64_t)p->w, h = (int64_t)p->h;
    for (size_t at = from; at < to;) {
        const int64_t y = (int64_t)(at / p->w), x0 = (int64_t)(at % p->w), x1 = x0 + (int64_t)(to - at) < w ? x0 + (int64_t)(to - at) : w, row = y * w;
        float *restrict a = p->a + row, *restrict b = p->b + row;
        for (int64_t x = x0; x < x1; x++) a[x] = b[x] = 0.f;
        for (int64_t j = -p->r; j <= p->r; j++) {
            if (!p->along && (y + j < 0 || y + j >= h)) continue;
            const int64_t step = p->along ? j : 0, lo = x0 + step < 0 ? -step : x0, hi = x1 + step > w ? w - step : x1;
            const float *v = p->v + (p->along ? row : row + j * w), *m = p->m + (p->along ? row : row + j * w), k = p->k[j + p->r];
            for (int64_t x = lo; x < hi; x++) { a[x] += v[x + step] * k; b[x] += m[x + step] * k; }
        }
        at += (size_t)(x1 - x0);
    }
}
Floats sides_blur(Mem *m, const Floats *v, const Flags *on, size_t w, size_t h, float s, unsigned threads) {
    Mem own;
    mem_open(&own);
    int32_t r = (int32_t)ceilf(s * 2.5f);
    Floats k = {0}, held = {0}, mask = {0}, a = {0}, b = {0}, out = {0};
    for (int32_t i = -r; i <= r; i++) PUSH(&own, k, expf(-(float)(i * i) / (2.f * s * s)));
    SIZED(&own, held, w * h);
    SIZED(&own, mask, w * h);
    SIZED(&own, a, w * h);
    SIZED(&own, b, w * h);
    for (size_t i = 0; i < w * h; i++) { mask.p[i] = AT(*on, i) ? 1.f : 0.f; held.p[i] = AT(*v, i) * mask.p[i]; }
    share(w * h, 1024, threads, pass_some, &(Pass){held.p, mask.p, k.p, a.p, b.p, w, h, r, true});
    share(w * h, 1024, threads, pass_some, &(Pass){a.p, b.p, k.p, held.p, mask.p, w, h, r, false});
    SIZED(m, out, w * h);
    for (size_t i = 0; i < w * h; i++) out.p[i] = mask.p[i] > 1e-4f ? held.p[i] / mask.p[i] : 0.f;
    mem_close(&own);
    return out;
}
void sides_detail(Mem *m, const ApartSide *s, size_t w, size_t h, unsigned threads, Floats out[3]) {
    static const float R[4] = {0.6f, 1.2f, 2.4f, 4.8f}, IN[3] = {3.f, 4.5f, 7.f};
    Mem own;
    mem_open(&own);
    Floats l = {0}, g[4], deep;
    Flags not = {0};
    Ids at;
    SIZED(&own, l, s->lab.n);
    SIZED(&own, not, s->on.n);
    for (size_t i = 0; i < l.n; i++) { l.p[i] = s->lab.p[i].c[0]; not.p[i] = !AT(s->on, i); }
    for (int i = 0; i < 4; i++) g[i] = sides_blur(&own, &l, &s->on, w, h, R[i], threads);
    subject_far(&own, not.p, w, h, threads, &deep, &at);
    for (int b = 0; b < 3; b++) {
        out[b] = (Floats){0};
        SIZED(m, out[b], w * h);
        for (size_t i = 0; i < w * h; i++) out[b].p[i] = deep.p[i] > IN[b] ? fabsf(g[b].p[i] - g[b + 1].p[i]) : NAN;
    }
    mem_close(&own);
}
static bool faces(const V3 *n) { return n->c[0] != 0.f || n->c[1] != 0.f || n->c[2] != 0.f; }
bool sides_lit(const Floats *l, const V3s *n, const Flags *on, float out[3]) {
    size_t many = 0;
    double a[4][5] = {0};
    float mean = -0.f, left = 0.f, all = 0.f, b[4];
    for (size_t i = 0; i < l->n; i++) {
        if (!AT(*on, i) || !faces(&AT(*n, i))) continue;
        float t[4] = {1.f, n->p[i].c[0], n->p[i].c[1], n->p[i].c[2]};
        for (int r = 0; r < 4; r++) {
            for (int c = 0; c < 4; c++) a[r][c] += (double)(t[r] * t[c]);
            a[r][4] += (double)(t[r] * l->p[i]);
        }
        mean += l->p[i];
        many++;
    }
    if (many < 200) return false;
    for (int r = 0; r < 4; r++) a[r][r] += 1e-3 * (double)many;
    for (int r = 0; r < 4; r++) {
        double d = a[r][r];
        if (fabs(d) < 1e-12) return false;
        for (int c = 0; c < 5; c++) a[r][c] /= d;
        for (int o = 0; o < 4; o++) { double f = a[o][r]; if (o != r) for (int c = 0; c < 5; c++) a[o][c] -= f * a[r][c]; }
    }
    for (int r = 0; r < 4; r++) b[r] = (float)a[r][4];
    mean /= (float)many;
    for (size_t i = 0; i < l->n; i++) {
        const float *c = n->p[i].c;
        if (!on->p[i] || !faces(&n->p[i])) continue;
        left += sq(l->p[i] - (b[0] + b[1] * c[0] + b[2] * c[1] + b[3] * c[2]));
        all += sq(l->p[i] - mean);
    }
    float len_ = sqrtf(b[1] * b[1] + b[2] * b[2] + b[3] * b[3]);
    if (len_ < 1e-5f) return false;
    out[0] = atan2f(b[1], mostf(b[3], 0.02f)) * TURN;
    out[1] = asinf(withinf(b[2] / len_, -1.f, 1.f)) * TURN;
    out[2] = withinf(1.f - left / mostf(all, 1e-9f), 0.f, 1.f);
    return true;
}
float sides_together(const Floats *a, const Floats *b, const Flags *on) {
    size_t many = 0;
    float ma = -0.f, mb = -0.f, ab = 0.f, aa = 0.f, bb = 0.f;
    for (size_t i = 0; i < a->n; i++) if (AT(*on, i)) { ma += a->p[i]; mb += AT(*b, i); many++; }
    float n = (float)(many ? many : 1);
    ma /= n;
    mb /= n;
    for (size_t i = 0; i < a->n; i++) {
        if (!on->p[i]) continue;
        float x = a->p[i] - ma, y = b->p[i] - mb;
        ab += x * y;
        aa += x * x;
        bb += y * y;
    }
    return ab / mostf(sqrtf(aa * bb), 1e-9f);
}
