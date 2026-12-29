// What lies on the ground as a model: strips led along each way, each of its own stuff, kerbs and pavements round every corner, the middle of
// each knot, sleepers and rails. All of one land's roads are one thing, a part for each material.
#include <string.h>
#include "road/road.h"

/// A place on a surface: how trodden it is (what A says) and how dirty (B).
typedef struct { D3 p; float a, b; V2 uv; } Dot;
typedef struct { Mem *m; uint32_t want; uint8_t level; V3s p; Floats a, b, soft; Tris tris; V2s uv; } Lay;
static void lay_tri(Lay *l, uint32_t of, const Dot *a, const Dot *b, const Dot *c) {
    if (of != l->want) return;
    const Dot *d[3] = {a, b, c}; const D3 n = dcross(dsub(b->p, a->p), dsub(c->p, a->p)); const uint32_t first = (uint32_t)l->p.n;
    if (ddot(n, n) < 1e-12) return;
    for (int i = 0; i < 3; i++) { PUSH(l->m, l->p, small(d[i]->p)); PUSH(l->m, l->a, d[i]->a * 0.5f); PUSH(l->m, l->b, d[i]->b); PUSH(l->m, l->uv, d[i]->uv); }
    PUSH(l->m, l->tris, (Tri){{first, first + 1, first + 2}});
    PUSH(l->m, l->soft, of == R_ASPHALT || of == R_SETTS || of == R_GRAVEL || of == R_EARTH || of == R_BALLAST ? 1.f : 0.f);
}
static void lay_quad(Lay *l, uint32_t of, const Dot *a, const Dot *b, const Dot *c, const Dot *d) { lay_tri(l, of, a, b, c); lay_tri(l, of, a, c, d); }

/// Across a way, from its right to its left: a place `x` to its left, `up` over it, and what lies from there to the next one.
typedef struct { float x, up, a, b; uint32_t of; } Col;
typedef struct { Col p[40]; size_t n; } Cross;
static void col(Cross *c, float x, float up, float a, float b, uint32_t of) { if (c->n < 40) c->p[c->n++] = (Col){x, up, a, b, of}; }
LIST(Dot, Dots);
typedef struct { Dots at; Ids of; Floats x; } Row;
/// Two rows of it, one after the other: as many places in both, or else sewn together by where they are across.
static void rows(Lay *l, const Row *a, const Row *b) {
    if (a->at.n == b->at.n) { for (size_t i = 0; i + 1 < a->at.n; i++) lay_quad(l, AT(a->of, i), &AT(a->at, i), &AT(b->at, i), &AT(b->at, i + 1), &AT(a->at, i + 1)); return; }
    size_t i = 0, j = 0; const Row *few = a->at.n < b->at.n ? a : b;
    while (i + 1 < a->at.n || j + 1 < b->at.n) {
        const uint32_t of = AT(few->of, lower_n(few == a ? i : j, few->of.n - 2)); const bool up = j + 1 >= b->at.n || (i + 1 < a->at.n && AT(a->x, i + 1) < AT(b->x, j + 1));
        if (up) { lay_tri(l, of, &AT(a->at, i), &AT(b->at, j), &AT(a->at, i + 1)); i++; } else { lay_tri(l, of, &AT(a->at, i), &AT(b->at, j), &AT(b->at, j + 1)); j++; }
    }
}

// ---- what a way is like across
/// What lies beside a road, from its edge out: a kerb so high, a pavement to `walk`, a verge to `side` of its own stuff.
typedef struct { float high, walk, side, a; uint32_t verge; } Beside_;
static uint32_t top_of(uint32_t is) {
    static const uint8_t OF[ROAD_KINDS] = {[ROAD_ASPHALT] = R_ASPHALT, [ROAD_STREET] = R_ASPHALT, [ROAD_COBBLE] = R_SETTS, [ROAD_LANE] = R_SETTS, [ROAD_GRAVEL] = R_GRAVEL, [ROAD_TRACK] = R_EARTH, [ROAD_PATH] = R_EARTH, [ROAD_RAIL] = R_BALLAST, [ROAD_SQUARE] = R_SETTS};
    return SPOT(OF, is);
}
static Beside_ beside_of(const RoadWay *w) {
    const float side = (float)SPOT(road_kinds, w->is).side;
    if (w->is == ROAD_STREET || w->is == ROAD_COBBLE) return w->walk > 0.3f ? (Beside_){road_kerb(w), w->walk + side, w->walk + side, 1.f, R_SLABS} : (Beside_){0.f, 0.18f, side, 1.f, R_KERB};
    return (Beside_){0.f, 0.f, side, w->is == ROAD_LANE ? 1.f : 0.12f, w->is == ROAD_ASPHALT || w->is == ROAD_GRAVEL ? R_GRAVEL : w->is == ROAD_LANE ? R_SETTS : R_EARTH};
}
static Beside_ beside_mixed(Beside_ a, Beside_ b, float t) {
    const uint32_t v = a.verge == b.verge ? a.verge : a.verge == R_GRAVEL || b.verge == R_GRAVEL ? R_GRAVEL : a.verge == R_EARTH || b.verge == R_EARTH ? R_EARTH : a.verge;
    return (Beside_){a.high + (b.high - a.high) * t, a.walk + (b.walk - a.walk) * t, a.side + (b.side - a.side) * t, a.a + (b.a - a.a) * t, v};
}
enum { BESIDE_COLS = 7 };
/// Its places from the edge outward, `far` being how far out: kerb, pavement, verge, and down into the ground.
static void beside_cols(const Beside_ *s, Col to[BESIDE_COLS]) {
    const bool kerb = s->walk > 0.02f; const float h = s->high, k = leastf(0.16f, s->walk * 0.6f), round_ = leastf(0.022f, h * 0.4f), out = mostf(s->side, s->walk);
    const float low = kerb ? h + 0.02f * mostf(s->walk - k, 0.f) : -0.045f;
    to[0] = (Col){0.f, 0.f, 1.f, 0.f, R_KERB}; to[1] = (Col){0.f, h - round_, 0.f, 0.f, R_KERB}; to[2] = (Col){leastf(round_, k), h, 0.f, 0.f, R_KERB};
    to[3] = (Col){k, h, 0.f, 0.f, R_SLABS}; to[4] = (Col){s->walk, kerb ? low : 0.f, kerb ? 0.f : 1.f, 0.f, s->verge};
    to[5] = (Col){out, low, s->a, 0.f, s->verge}; to[6] = (Col){out + (kerb ? 0.f : 0.35f), low - 0.42f, 0.f, 0.f, 0};
}
static float crown(const RoadWay *w, float x) {
    // As the places across have it, straight between them, so that what is painted lies on it.
    const float h = w->half, k = leastf(fabsf(x) / h, 1.f), top = w->is == ROAD_LANE ? -0.035f : w->is == ROAD_ASPHALT ? 0.022f * h : 0.028f * h;
    return top * (k < 0.5f ? 1.f - 0.5f * k : 1.5f - 1.5f * k);
}
static float wavy(const RoadWay *w, float s, float k, float by) { return noise2(s / by, k, 0.3f, w->seed ^ 0x77); }
/// The part that is driven on, from edge to edge. `paint`: whether the line in its middle is there, here.
static void driven(const RoadWay *w, Cross *c, float s, bool paint, uint8_t level) {
    const float h = w->half; const uint32_t top = top_of(w->is);
    switch (w->is) {
        case ROAD_ASPHALT: case ROAD_STREET: {
            const bool edge = w->is == ROAD_ASPHALT && h > 2.4f && level < 3, line = h > 2.4f && level < 3; const float mid = level > 1 ? 0.03f : 0.06f;
            col(c, -h, crown(w, -h), 1.f, 0.55f, top);
            if (edge) { col(c, -h + 0.16f, crown(w, -h + 0.16f), 1.f, 0.15f, R_PAINT); col(c, -h + 0.28f, crown(w, -h + 0.28f), 1.f, 0.1f, top); } else col(c, -h + 0.32f, crown(w, -h + 0.32f), 1.f, 0.2f, top);
            col(c, -h * 0.5f, crown(w, h * 0.5f), 1.f, 0.f, top);
            if (line) { col(c, -mid, crown(w, mid), 1.f, 0.05f, paint ? R_PAINT : top); col(c, mid, crown(w, mid), 1.f, 0.05f, top); } else col(c, 0.f, crown(w, 0.f), 1.f, 0.05f, top);
            col(c, h * 0.5f, crown(w, h * 0.5f), 1.f, 0.f, top);
            if (edge) { col(c, h - 0.28f, crown(w, h - 0.28f), 1.f, 0.1f, R_PAINT); col(c, h - 0.16f, crown(w, h - 0.16f), 1.f, 0.15f, top); } else col(c, h - 0.32f, crown(w, h - 0.32f), 1.f, 0.2f, top);
            col(c, h, crown(w, h), 1.f, 0.55f, top);
            return;
        }
        case ROAD_COBBLE: case ROAD_LANE:
            for (int i = -4; i <= 4; i++) { static const float AT_[5] = {0.f, 0.28f, 0.55f, 0.85f, 1.f}; const float x = AT_[i < 0 ? -i : i] * h * (i < 0 ? -1.f : 1.f), k = fabsf(x) / h; col(c, x, crown(w, x) + (level ? 0.f : 0.012f * wavy(w, s, x * 0.7f, 2.2f)), 1.f, w->is == ROAD_LANE ? 0.3f * (1.f - k) : 0.5f * raisedf(k, 6), top); }
            return;
        case ROAD_GRAVEL: case ROAD_TRACK: {
            // Two wheel tracks, worn bare, and between them what no wheel touches: loose stones, or grass.
            const bool track = w->is == ROAD_TRACK; const float gauge = leastf(0.74f, h * 0.55f), r = leastf(0.24f, h * 0.2f), deep = (track ? 0.065f : 0.03f) * (1.f + 0.7f * wavy(w, s, 3.1f, 4.f)), sway = 0.10f * wavy(w, s, 5.5f, 9.f), mid = track ? 0.10f + 0.25f * wavy(w, s, 7.7f, 6.f) : 0.72f + 0.35f * wavy(w, s, 7.7f, 7.f), rim = track ? 0.42f : 0.85f;
            col(c, -h, 0.f, rim * (0.8f + 0.5f * wavy(w, s, 1.2f, 3.f)), 0.f, top);
            for (int e = -1; e < 2; e += 2) {
                const float a = (float)e * gauge + sway, wet = track ? 0.12f + 0.3f * mostf(wavy(w, s, (float)e * 9.f, 5.f), 0.f) : 0.05f;
                if (e > 0) col(c, 0.02f + sway, track ? 0.035f : 0.03f, withinf(mid, 0.f, 1.f), 0.f, top);
                col(c, a - r * 1.5f, 0.012f, e < 0 ? rim : mostf(mid, 0.45f), 0.f, top); col(c, a - r * 0.5f, -deep, 1.f, wet, top); col(c, a + r * 0.5f, -deep, 1.f, wet, top); col(c, a + r * 1.5f, 0.012f, e > 0 ? rim : mostf(mid, 0.45f), 0.f, top);
            }
            col(c, h, 0.f, rim * (0.8f + 0.5f * wavy(w, s, 2.8f, 3.f)), 0.f, top);
            return;
        }
        case ROAD_RAIL: for (int i = -2; i <= 2; i++) { static const float X[3] = {0.f, 0.62f, 1.f}; const int k = i < 0 ? -i : i; col(c, X[k] * h * (i < 0 ? -1.f : 1.f), k ? -0.23f - (k == 2 ? 0.03f : 0.f) : -0.21f, 1.f, 0.f, top); } return;
        default: {
            const float hollow = 0.035f * (1.f + 0.6f * wavy(w, s, 3.3f, 3.f));
            col(c, -h, 0.f, 0.35f + 0.3f * wavy(w, s, 1.2f, 2.f), 0.f, top); col(c, -h * 0.55f, -hollow * 0.6f, 0.95f, 0.f, top); col(c, 0.05f * h, -hollow, 1.f, 0.08f, top); col(c, h * 0.6f, -hollow * 0.5f, 0.95f, 0.f, top); col(c, h, 0.f, 0.35f + 0.3f * wavy(w, s, 2.6f, 2.f), 0.f, top);
        }
    }
}
/// All of it across: what is beside it on its right, turned over, what is driven on, and what is beside it on its left.
static Row across(Lay *l, const RoadWay *w, float s, bool paint, bool over, float down) {
    Cross c = {0}; Row o = {0}; Beside_ b = beside_of(w); Col side[BESIDE_COLS]; const bool rough = !road_paved(w->is) && w->is != ROAD_RAIL; const float deck = (float)road_deck(w);
    if (over && b.walk < 0.02f) { b.side = mostf(deck - w->half, 0.f); b.a = 1.f; if (w->is == ROAD_ASPHALT) b.verge = R_ASPHALT; }
    beside_cols(&b, side);
    if (w->is == ROAD_RAIL) { for (int i = 0; i < 5; i++) side[i] = (Col){0.f, -0.26f, 1.f, 0.f, R_BALLAST}; side[4].of = side[5].of = R_BALLAST; side[5] = (Col){b.side * 0.75f, -0.62f, 1.f, 0.f, R_BALLAST}; side[6] = (Col){b.side + 0.2f, -0.95f, 1.f, 0.f, 0}; if (over) for (int i = 4; i < 7; i++) side[i] = (Col){0.12f, -0.26f - 0.15f * (float)(i - 4), 1.f, 0.f, R_BALLAST}; }
    for (int i = BESIDE_COLS; i-- > 1;) {
        const Col k = side[i]; float x = -w->half - k.x;
        if (rough && !over && i == 5) x += 0.14f * wavy(w, s, 11.f, 1.7f);
        // What lies from one place to the next is said by the inner one of the two here.
        col(&c, x, over && i == 6 ? k.up + 0.25f : k.up, k.a, k.b, side[i - 1].of);
    }
    driven(w, &c, s, paint, l->level);
    if (c.n) c.p[c.n - 1].of = side[0].of;
    for (int i = 1; i < BESIDE_COLS; i++) {
        const Col k = side[i]; float x = w->half + k.x;
        if (rough && !over && i == 5) x -= 0.14f * wavy(w, s, 13.f, 1.7f);
        col(&c, x, over && i == 6 ? k.up + 0.25f : k.up, k.a, k.b, k.of);
    }
    for (size_t i = 0; i < c.n; i++) {
        const Col *k = &c.p[i];
        PUSH(l->m, o.at, (Dot){lane_at(w, (double)s, (double)k->x, (double)(k->up - down)), k->a * (down > 0.f && rough ? 0.2f : 1.f), k->b, l->want == R_KERB ? uv2(s, fabsf(k->x) + k->up) : uv2(k->x, s)}); PUSH(l->m, o.of, k->of); PUSH(l->m, o.x, k->x);
    }
    return o;
}
/// How much it turns a metre there.
static float bent(const RoadWay *w, float s) { const V2 a = lane_on(w, s - 0.6f), b = lane_on(w, s + 0.6f); return fabsf(atan2f(a.c[0] * b.c[1] - a.c[1] * b.c[0], a.c[0] * b.c[0] + a.c[1] * b.c[1])) / 1.2f; }
/// Where its rows are from `a` to `b`: closer where it bends.
static Floats stops(Mem *m, const RoadWay *w, float a, float b, float step) {
    Floats o = {0}; const size_t n = upper_n(place((double)roundf((b - a) / step)), 1);
    PUSH(m, o, a);
    for (size_t i = 0; i < n; i++) {
        const float x = a + (b - a) * (float)i / (float)n, y = a + (b - a) * (float)(i + 1) / (float)n, turn = mostf(bent(w, x + (y - x) * 0.25f), bent(w, x + (y - x) * 0.75f)) * (y - x); const size_t k = within_n(place((double)ceilf(turn / 0.14f)), 1, 8);
        for (size_t j = 1; j <= k; j++) PUSH(m, o, x + (y - x) * (float)j / (float)k);
    }
    return o;
}
/// A crossing for who walks: bars of paint across it, from `a` to `b`, between two rows as they were.
static Row barred(Lay *l, const RoadWay *w, float s) {
    Row o = across(l, w, s, false, false, 0.f), n = {0}; const float h = w->half, bar = 0.5f; const int many = (int)floorf((h * 2.f - 0.5f) / bar) | 1; const float from = -(float)many * bar / 2.f;
    size_t k = 0;
    for (size_t i = 0; i < o.at.n; i++) {
        const float x = o.x.p[i];
        if (fabsf(x) >= h - 1e-4f) { PUSH(l->m, n.at, o.at.p[i]); PUSH(l->m, n.of, o.of.p[i]); PUSH(l->m, n.x, x); }
        if (fabsf(x + h) < 1e-4f && !k && (i + 1 < o.at.n && o.x.p[i + 1] > x + 1e-4f)) for (k = 1; k <= (size_t)many + 1; k++) {
            const float at = from + bar * (float)(k - 1);
            PUSH(l->m, n.at, (Dot){lane_at(w, (double)s, (double)at, (double)crown(w, at)), 1.f, 0.05f, uv2(at, s)}); PUSH(l->m, n.of, k <= (size_t)many && k % 2 ? R_PAINT : R_ASPHALT); PUSH(l->m, n.x, at);
        }
    }
    return n;
}
static bool bare_over(const RoadWay *w) { return w->bridge == ROAD_WOOD || (w->is == ROAD_RAIL && w->bridge != ROAD_STONE); }     // its planks are what one goes on
static void lay_way(Lay *l, const RoadNet *net, const RoadWay *w) {
    Mem *m = l->m; const float all = lane_long(w), a = w->knot[0] >= 0 ? w->cut[0] : 0.f, b = all - (w->knot[1] >= 0 ? w->cut[1] : 0.f); const bool rough = !road_paved(w->is) && w->is != ROAD_RAIL;
    if (b - a < 0.05f) return;
    // In pieces: on the ground, and on each bridge.
    typedef struct { float from, to; bool over; } Piece;
    Piece pieces[64]; size_t n = 0; float at = a;
    for (size_t i = 0; i < w->over.n && n < 62; i++) { const RoadSpan o = w->over.p[i]; if (o.from > at + 0.02f) pieces[n++] = (Piece){at, o.from, false}; pieces[n++] = (Piece){mostf(o.from, a), leastf(o.to, b), true}; at = o.to; }
    if (b > at + 0.02f) pieces[n++] = (Piece){at, b, false};
    static const float STEP[4] = {1.5f, 3.f, 6.f, 12.f}; const float step = SPOT(STEP, lower_n(l->level, 3)) * (rough || w->is == ROAD_COBBLE || w->is == ROAD_LANE ? 0.6f : 1.f), dash = w->is == ROAD_ASPHALT ? 9.f : 6.f;
    for (size_t i = 0; i < n; i++) {
        const Piece *q = &pieces[i];
        if (q->over && bare_over(w)) continue;
        const bool first = (i == 0 && w->knot[0] < 0) || (i && pieces[i - 1].over && bare_over(w)), last = (i + 1 == n && w->knot[1] < 0) || (i + 1 < n && pieces[i + 1].over && bare_over(w)); float from = q->from, to = q->to; Row was = {0}; bool any = false;
        // Where ways meet in a town one may cross on foot.
        for (int e = 0; e < 2; e++) {
            const int32_t k = w->knot[e];
            if (w->is != ROAD_STREET || w->half < 2.4f || l->level > 2 || k < 0 || q->over || (e ? i + 1 != n : i != 0) || AT(net->knots, k).arms.n < 3 || to - from < 11.f) continue;
            const float x = e ? to - 3.6f : from + 0.8f, y = x + 2.8f; const Row r0 = barred(l, w, x), r1 = barred(l, w, y), o0 = across(l, w, e ? x - 0.4f : from, false, false, 0.f), o1 = across(l, w, e ? to : y + 0.4f, false, false, 0.f);
            rows(l, &o0, &r0); rows(l, &r0, &r1); rows(l, &r1, &o1);
            if (e) to = x - 0.4f; else from = y + 0.4f;
        }
        const Floats s = stops(m, w, from, to, step);
        for (size_t j = 0; j < s.n; j++) {
            const float x = s.p[j], mid = j + 1 < s.n ? (x + s.p[j + 1]) * 0.5f : x; const bool paint = l->level > 1 || (w->is == ROAD_ASPHALT ? rest32(mid, dash) < 3.05f : rest32(mid, dash) < 1.6f); float down = 0.f;
            if (rough && !q->over) { if (first && i == 0) down = 0.30f * (1.f - grid_smoothstep(0.f, 1.4f, x - q->from)); if (last && i + 1 == n) down = mostf(down, 0.30f * (1.f - grid_smoothstep(0.f, 1.4f, q->to - x))); }
            const Row r = across(l, w, x, paint, q->over, down);
            if (!any && first) { const Row low = across(l, w, x, false, q->over, 0.5f + down); rows(l, &low, &r); }
            if (any) rows(l, &was, &r);
            was = r; any = true;
        }
        if (any && last) { const Row low = across(l, w, LAST(s), false, q->over, 0.8f); rows(l, &was, &low); }
    }
}

// ---- where they meet
static Dot spot_(D3 p, float a, float b, V2 uv) { return (Dot){p, a, b, uv}; }
static V2 turned_uv(const RoadKnot *k, float c, float s, D3 p) { const float x = (float)p.c[0] - k->at.c[0], y = (float)p.c[1] - k->at.c[1]; return uv2(x * c + y * s, y * c - x * s); }
static float plane_at(const RoadKnot *k, double x, double y) { return k->at.c[2] + k->lean.c[0] * ((float)x - k->at.c[0]) + k->lean.c[1] * ((float)y - k->at.c[1]); }
/// A strip that is led from one row of `BESIDE_COLS` places to the next, listed from the outside in.
static void side_rows(Lay *l, const Dots *a, const uint32_t of[BESIDE_COLS], const Dots *b) { for (size_t i = BESIDE_COLS - 1; i > 0; i--) lay_quad(l, of[i - 1], &AT(*a, i), &AT(*b, i), &AT(*b, i - 1), &AT(*a, i - 1)); }
/// From the left edge of one arm round to the right edge of the next. `line`, where there is one, gets the edge it goes along.
static void corner(Lay *l, const Arm *a, const Arm *b, Dots *line, size_t steps) {
    const Beside_ from = beside_of(a->w), to = beside_of(b->w); const V2 out = uv2(-a->on.c[0], -a->on.c[1]); Dots was = {0}; uint32_t of[BESIDE_COLS], ofs[BESIDE_COLS]; float run = 0.f;
    for (size_t j = 0; j <= steps; j++) {
        const float t = (float)j / (float)steps, u = grid_smoothstep(0.f, 1.f, t); const Beside_ s = beside_mixed(from, to, u); Col c[BESIDE_COLS], ca[BESIDE_COLS], cb[BESIDE_COLS]; Dots now = {0};
        beside_cols(&s, c); beside_cols(&from, ca); beside_cols(&to, cb);
        for (int i = 0; i < BESIDE_COLS; i++) {
            // Each line of it has a corner of its own, inside the next one's.
            const D3 p = lane_corner(lane_mouth(a, (double)(a->w->half + ca[i].x), 0.), out, lane_mouth(b, -(double)(b->w->half + cb[i].x), 0.), b->on, (double)t);
            PUSH(l->m, now, spot_(d3(p.c[0], p.c[1], p.c[2] + (double)c[i].up), ca[i].a + (cb[i].a - ca[i].a) * u, 0.f, uv2(0.f, 0.f)));
            ofs[i] = c[i].of;
        }
        if (j) run += (float)hypot(now.p[4].p.c[0] - was.p[4].p.c[0], now.p[4].p.c[1] - was.p[4].p.c[1]);
        for (int i = 0; i < BESIDE_COLS; i++) now.p[i].uv = i < 4 && l->want == R_KERB ? uv2(run, c[i].x + c[i].up) : uv2(c[i].x, run);
        if (j) side_rows(l, &was, of, &now);
        if (line && j < steps) PUSH(l->m, *line, now.p[0]);
        memcpy(of, ofs, sizeof of);
        was = now;
    }
}
/// The driven part of an arm at its cut, from its right edge to its left as seen from the knot.
static void mouth(Lay *l, const Arm *a, Dots *to, float cs, float sn, const RoadKnot *k) {
    Cross c = {0};
    driven(a->w, &c, a->cut, false, l->level);
    for (size_t i = 0; i < c.n; i++) { const Col *q = &c.p[a->end ? c.n - 1 - i : i]; const D3 p = lane_at(a->w, (double)a->cut, (double)q->x, (double)q->up); PUSH(l->m, *to, spot_(p, q->a, q->b, turned_uv(k, cs, sn, p))); }
}
static bool goes_on(const Arm *a, const Arm *b) { return a->on.c[0] * b->on.c[0] + a->on.c[1] * b->on.c[1] < -0.82f; }
static void lay_knot(Lay *l, const RoadNet *net, size_t at) {
    const RoadKnot *k = &AT(net->knots, at); Dots rim = {0}; const size_t n = k->arms.n, steps = l->level > 2 ? 3 : l->level ? 5 : 9;
    if (n < 2) return;
    // Its paint and its stones lie as those of the way that counts most do.
    uint32_t best = AT(k->arms, 0);
    for (size_t i = 0; i < n; i++) if (road_kinds[AT(net->ways, k->arms.p[i] / 2).is].rank > road_kinds[AT(net->ways, best / 2).is].rank) best = k->arms.p[i];
    const Arm lead = lane_arm(net, best); const float cs = lead.on.c[1], sn = -lead.on.c[0]; const uint32_t top = top_of(AT(net->ways, best / 2).is);
    for (size_t i = 0; i < n; i++) {
        const Arm a = lane_arm(net, k->arms.p[i]), b = lane_arm(net, k->arms.p[(i + 1) % n]);
        mouth(l, &a, &rim, cs, sn, k);
        rim.n--;                                                 // the corner's first place is its last
        corner(l, &a, &b, &rim, goes_on(&a, &b) ? upper_n(steps / 2, 2) : steps);
    }
    for (size_t i = 0; i < rim.n; i++) rim.p[i].uv = turned_uv(k, cs, sn, rim.p[i].p);
    if (rim.n < 3 || top != l->want) return;
    // Round its middle in rings, so that no triangle is a needle all the way across.
    const float high = road_paved(AT(net->ways, best / 2).is) ? 0.02f * k->half : 0.f; D3 mid = d3((double)k->at.c[0], (double)k->at.c[1], (double)(k->at.c[2] + high)); Dots in = {0}; const Dot c = spot_(mid, 1.f, 0.05f, uv2(0.f, 0.f));
    for (size_t i = 0; i < rim.n; i++) { Dot d = rim.p[i]; const float t = 0.55f; for (int q = 0; q < 2; q++) d.p.c[q] = mid.c[q] + (d.p.c[q] - mid.c[q]) * (double)t; d.p.c[2] = (double)(plane_at(k, d.p.c[0], d.p.c[1]) + high * 0.8f); d.a = 1.f; d.b *= 0.3f; d.uv = turned_uv(k, cs, sn, d.p); PUSH(l->m, in, d); }
    for (size_t i = 0; i < rim.n; i++) { const size_t j = (i + 1) % rim.n; lay_quad(l, top, &in.p[i], &rim.p[i], &rim.p[j], &in.p[j]); lay_tri(l, top, &c, &in.p[i], &in.p[j]); }
}

// ---- a square
typedef struct { V2 p, in; float run; } Edge_;
LIST(Edge_, Edges_);
/// Round a rim to the left in steps no longer than `step`, each place with the way in from there; from `from` metres along it to `to`.
static Edges_ rim_walk(Mem *m, V2s rim, float from, float to, float step) {
    Edges_ o = {0}; float run = 0.f;
    for (int turn = 0; turn < 2; turn++) for (size_t i = 0; i < rim.n; i++) {
        const V2 a = rim.p[i], b = rim.p[(i + 1) % rim.n], z = rim.p[(i + rim.n - 1) % rim.n]; const float x = b.c[0] - a.c[0], y = b.c[1] - a.c[1], l = mostf(hypotf(x, y), 1e-5f), zx = a.c[0] - z.c[0], zy = a.c[1] - z.c[1], zl = mostf(hypotf(zx, zy), 1e-5f); const size_t n = upper_n(place((double)ceilf(l / step)), 1);
        for (size_t j = 0; j < n; j++) {
            const float s = run + l * (float)j / (float)n; V2 in = uv2(-y / l, x / l);
            if (!j) { const float mx = in.c[0] - zy / zl, my = in.c[1] + zx / zl, k = 2.f / mostf(mx * mx + my * my, 0.5f); in = uv2(mx * k, my * k); }
            if (s > from && s < to) PUSH(m, o, (Edge_){uv2(a.c[0] + x * (float)j / (float)n, a.c[1] + y * (float)j / (float)n), in, s});
        }
        run += l;
    }
    return o;
}
static float rim_long(V2s rim) { float all = 0.f; for (size_t i = 0; i < rim.n; i++) { const V2 a = rim.p[i], b = rim.p[(i + 1) % rim.n]; all += hypotf(b.c[0] - a.c[0], b.c[1] - a.c[1]); } return all; }
/// The place `s` metres round it, and which way is in from the line between two such: a short side before a corner turns nothing back and forth.
static V2 rim_place(V2s rim, float s) {
    s = rest32(s, rim_long(rim));
    for (size_t i = 0;; i++) { const V2 a = rim.p[i], b = rim.p[(i + 1) % rim.n]; const float x = b.c[0] - a.c[0], y = b.c[1] - a.c[1], l = mostf(hypotf(x, y), 1e-5f); if (s < l || i + 1 == rim.n) return uv2(a.c[0] + x * leastf(s / l, 1.f), a.c[1] + y * leastf(s / l, 1.f)); s -= l; }
}
static V2 rim_over(V2s rim, float s, float on) {
    const V2 a = rim_place(rim, on < 0.f ? s + on : s), b = rim_place(rim, on < 0.f ? s : s + on); const float x = b.c[0] - a.c[0], y = b.c[1] - a.c[1], l = mostf(hypotf(x, y), 1e-5f);
    return uv2(-y / l, x / l);
}
/// Where who comes from `p` against the way `on` first meets it, or the nearest place of it to `p`: how far round that is too.
static V2 rim_met(V2s rim, D3 p, V2 on, float *at) {
    float best = 3.40282347e38f, near = best, run = 0.f; V2 o = rim.p[0]; bool met = false; const float px = (float)p.c[0], py = (float)p.c[1];
    for (size_t i = 0; i < rim.n; i++) {
        const V2 a = rim.p[i], b = rim.p[(i + 1) % rim.n]; const float x = b.c[0] - a.c[0], y = b.c[1] - a.c[1], l = hypotf(x, y), qx = px - a.c[0], qy = py - a.c[1], k = x * on.c[1] - y * on.c[0];
        if (fabsf(k) > 1e-6f) { const float u = (qx * on.c[1] - qy * on.c[0]) / k, t = (qx * y - qy * x) / -k; if (u >= 0.f && u <= 1.f && t > -0.3f && t < best) { best = t; met = true; o = uv2(a.c[0] + x * u, a.c[1] + y * u); *at = run + l * u; } }
        if (!met) { const float u = withinf((qx * x + qy * y) / mostf(l * l, 1e-9f), 0.f, 1.f), d = squaref(qx - x * u) + squaref(qy - y * u); if (d < near) { near = d; o = uv2(a.c[0] + x * u, a.c[1] + y * u); *at = run + l * u; } }
        run += l;
    }
    return o;
}
/// A line across a pavement that goes along the side of a square: from its outer edge, the way in to its kerb, as long as `s` is wide; `turns`: 1
/// where it still is the pavement of the street it comes from, 2 where it is already that of the next.
typedef struct { V2 o, in; Beside_ s; int turns; } Across_;
LIST(Across_, Across_s);
static V2 inner(const Across_ *a) { const float out = mostf(a->s.side, a->s.walk); return uv2(a->o.c[0] + a->in.c[0] * out, a->o.c[1] + a->in.c[1] * out); }
/// Where a corner turns towards its kerb the kerb would run back and cross itself: it is cut off there, and what lay between meets in that place.
static void across_met(Across_s *a, size_t reach) {
    for (size_t i = 0; i + 3 < a->n; i++) for (size_t j = lower_n(i + reach, a->n - 2); j > i + 1; j--) {
        const V2 p = inner(&a->p[i]), p1 = inner(&a->p[i + 1]), p2 = inner(&a->p[i + 2]), q0 = inner(&a->p[j - 1]), q = inner(&a->p[j]), q1 = inner(&a->p[j + 1]); const float ax = p1.c[0] - p.c[0], ay = p1.c[1] - p.c[1], bx = q1.c[0] - q.c[0], by = q1.c[1] - q.c[1], c = ax * by - ay * bx;
        // Where it goes back without a crossing, one of the two would have crossed it a little further on.
        const float back_ = (q.c[0] - q0.c[0]) * bx + (q.c[1] - q0.c[1]) * by < 0.f ? -2.5f / mostf(hypotf(bx, by), 0.05f) : 0.f, on = (p2.c[0] - p1.c[0]) * ax + (p2.c[1] - p1.c[1]) * ay < 0.f ? 1.f + 2.5f / mostf(hypotf(ax, ay), 0.05f) : 1.f;
        if (fabsf(c) < 1e-7f) continue;
        const float u = ((q.c[0] - p.c[0]) * by - (q.c[1] - p.c[1]) * bx) / c, v = ((q.c[0] - p.c[0]) * ay - (q.c[1] - p.c[1]) * ax) / c;
        if (u < 0.f || u > on || v < back_ || v > 1.f) continue;
        const V2 x = uv2(p.c[0] + ax * u, p.c[1] + ay * u); size_t to = i + 1;
        for (size_t k = i + 1; k <= j; k++) {
            Across_ one = a->p[k]; const float out = mostf(mostf(one.s.side, one.s.walk), 1e-3f);
            one.in = uv2((x.c[0] - one.o.c[0]) / out, (x.c[1] - one.o.c[1]) / out);
            if (to == i + 1 || hypotf(one.o.c[0] - a->p[to - 1].o.c[0], one.o.c[1] - a->p[to - 1].o.c[1]) > 0.02f) a->p[to++] = one;
        }
        for (size_t k = j + 1; k < a->n; k++) a->p[to++] = a->p[k];
        a->n = to;
        break;
    }
}
static void lay_square(Lay *l, const RoadNet *net, size_t at) {
    const RoadKnot *k = &AT(net->knots, at); const Beside_ own = {0.10f, 2.6f, 2.6f, 1.f, R_SLABS}; const float all = rim_long(k->rim), step = l->level > 1 ? 8.f : 3.f; Dots floor_ = {0}; Mem *m = l->m; const size_t n = k->arms.n;
    const V2 r0 = AT(k->rim, 0), r1 = AT(k->rim, 1); const float rl = mostf(hypotf(r1.c[0] - r0.c[0], r1.c[1] - r0.c[1]), 1e-5f), cs = (r1.c[0] - r0.c[0]) / rl, sn = (r1.c[1] - r0.c[1]) / rl;
    for (size_t i = 0; i < upper_n(n, 1); i++) {
        // The pavement between two ways that come in, or all the way round. Beside a way it goes on straight to the side of the square, turns
        // about the corner of the house there, and follows that side to the next.
        Arm a, b; Beside_ from = own, to = own; float s0 = 0.f, s1 = all + 1e-3f, run = 0.f; Dots was = {0}; uint32_t of[BESIDE_COLS] = {0}; Edges_ e = {0}; V2 pa = {{0.f, 0.f}}, pb = pa;
        if (n) {
            a = lane_arm(net, k->arms.p[i]); b = lane_arm(net, k->arms.p[(i + 1) % n]); from = beside_of(a.w); to = beside_of(b.w);
            mouth(l, &a, &floor_, cs, sn, k);
            pa = rim_met(k->rim, lane_mouth(&a, (double)(a.w->half + mostf(from.side, from.walk)), 0.), a.on, &s0); pb = rim_met(k->rim, lane_mouth(&b, -(double)(b.w->half + mostf(to.side, to.walk)), 0.), b.on, &s1);
            while (s1 < s0 - all * 0.02f || (n == 1 && s1 <= s0)) s1 += all;
        }
        const float long_ = mostf(s1 - s0, 0.f); Beside_ wide_ = own;
        if (n) { const float most_ = leastf(1.f, long_ / (2.3f * own.walk)); wide_.walk *= most_; wide_.side = wide_.walk; if (most_ < 0.2f) wide_.high *= most_ * 5.f; }
        e = rim_walk(m, k->rim, s0 + wide_.walk, s1 - wide_.walk, step);
        const size_t turns = l->level > 1 ? 2 : 6, rows_ = e.n + (n ? 2 * turns + 4 : 1);
        Across_s across = {0};
        for (size_t j = 0; j < rows_; j++) {
            Across_ x_ = {.s = wide_}; const bool tail = n && j >= rows_ - turns - 2;
            if (tail || (n && j < turns + 2)) {
                const Arm *w = tail ? &b : &a; const Beside_ *q = tail ? &to : &from; const size_t t = tail ? rows_ - 1 - j : j; const V2 way = tail ? uv2(-w->on.c[1], w->on.c[0]) : uv2(w->on.c[1], -w->on.c[0]);
                if (!t) { const D3 p = lane_mouth(w, (double)(w->w->half + mostf(q->side, q->walk)) * (tail ? -1. : 1.), 0.); x_ = (Across_){uv2((float)p.c[0], (float)p.c[1]), way, *q, tail ? 2 : 1}; }
                else {
                    const float u = (float)(t - 1) / (float)turns; const V2 side = rim_over(k->rim, tail ? s1 - 0.01f : s0 + 0.01f, (tail ? -1.7f : 1.7f) * wide_.walk); const float x = way.c[0] * (1.f - u) + side.c[0] * u, y = way.c[1] * (1.f - u) + side.c[1] * u, xl = mostf(hypotf(x, y), 1e-4f);
                    x_ = (Across_){tail ? pb : pa, uv2(x / xl, y / xl), beside_mixed(*q, wide_, u), tail ? 2 : 1};
                }
            } else { const Edge_ *q = &AT(e, n ? j - turns - 2 : j % e.n); x_.o = q->p; x_.in = q->in; }
            PUSH(m, across, x_);
        }
        if (n) across_met(&across, turns * 2 + 8);
        for (size_t j = 0; j < across.n; j++) {
            const V2 o = across.p[j].o, in = across.p[j].in; const Beside_ s = across.p[j].s; const bool head = across.p[j].turns == 1, tail = across.p[j].turns == 2;
            Col c[BESIDE_COLS]; uint32_t ofs[BESIDE_COLS]; Dots now = {0}; const float out = mostf(s.side, s.walk);
            beside_cols(&s, c);
            for (int q = 0; q < BESIDE_COLS; q++) { const float x = out - c[q].x, px = o.c[0] + in.c[0] * x, py = o.c[1] + in.c[1] * x; ofs[q] = c[q].of; PUSH(m, now, spot_(d3((double)px, (double)py, (double)(plane_at(k, (double)px, (double)py) + c[q].up)), c[q].a, 0.f, uv2(0.f, 0.f))); }
            if (j) run += (float)hypot(now.p[4].p.c[0] - was.p[4].p.c[0], now.p[4].p.c[1] - was.p[4].p.c[1]) + 0.3f * (float)hypot(now.p[0].p.c[0] - was.p[0].p.c[0], now.p[0].p.c[1] - was.p[0].p.c[1]) * (head || tail ? 1.f : 0.f);
            for (int q = 0; q < BESIDE_COLS; q++) now.p[q].uv = l->want == R_KERB ? uv2(run, c[q].x + c[q].up) : uv2(c[q].x, run);
            // It goes round with the ground of the square on its left, as a corner does. While it turns its slabs lie on as those of the street do,
            // to where they meet those along the side: drawn round the corner they would run to a point.
            if (j && l->want != R_KERB && across.p[j - 1].turns && across.p[j].turns == across.p[j - 1].turns) {
                const Arm *w = tail ? &b : &a; const D3 from_ = lane_mouth(w, (double)w->w->half * (tail ? -1. : 1.), 0.); Dots two[2] = {{0}, {0}};
                for (int e_ = 0; e_ < 2; e_++) for (int q = 0; q < BESIDE_COLS; q++) {
                    Dot d_ = (e_ ? &now : &was)->p[q]; const float dx = (float)(d_.p.c[0] - from_.c[0]), dy = (float)(d_.p.c[1] - from_.c[1]);
                    d_.uv = uv2((dx * w->on.c[1] - dy * w->on.c[0]) * (tail ? 1.f : -1.f), (dx * w->on.c[0] + dy * w->on.c[1]) * (tail ? 1.f : -1.f));
                    PUSH(m, two[e_], d_);
                }
                side_rows(l, &two[0], of, &two[1]);
            } else if (j) side_rows(l, &was, of, &now);
            if (j + 1 < across.n && (!n || j)) PUSH(m, floor_, now.p[0]);
            memcpy(of, ofs, sizeof of);
            was = now;
        }
    }
    if (l->want != R_SETTS || floor_.n < 3) return;
    D2s flat = {0};
    for (size_t i = 0; i < floor_.n; i++) { floor_.p[i].uv = turned_uv(k, cs, sn, floor_.p[i].p); floor_.p[i].b = 0.35f; PUSH(m, flat, d2(floor_.p[i].p.c[0], floor_.p[i].p.c[1])); }
    const Tris t = mesh_polygon(m, flat, (Ids){0}); double up = 0.;
    // All one way up: of three places in one line, as at the end of a street, none can be told by itself.
    for (size_t i = 0; i < t.n; i++) { const uint32_t *v = t.p[i].v; const D2 a = flat.p[v[0]], b = flat.p[v[1]], c = flat.p[v[2]]; up += (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (c.c[0] - a.c[0]) * (b.c[1] - a.c[1]); }
    for (size_t i = 0; i < t.n; i++) { const uint32_t *v = t.p[i].v; lay_tri(l, R_SETTS, &floor_.p[v[0]], &floor_.p[v[up > 0. ? 1 : 2]], &floor_.p[v[up > 0. ? 2 : 1]]); }
}

// ---- a railway
D3 site_along(const void *of, D3 p) {
    const Along *a = of; const D3 o = lane_at(a->w, a->s + p.c[0], p.c[1], p.c[2]);
    return a->level ? d3(o.c[0], o.c[1], (double)lane_high(a->w, (float)a->s) + p.c[2]) : o;
}
void site_block(Site *q, RoadMat of, D3 lo, D3 hi, const Cut *c, Map at) { if (of == q->want) mason_block(&q->w, of, lo, hi, c, at); }
void site_slab(Site *q, RoadMat of, const D2s *loops, size_t n, double y0, double y1, Map at) { if (of == q->want) mason_slab(&q->w, of, loops, n, y0, y1, at); }
static void one_rail(Lay *l, const D3 *at, const V2 *on, size_t n, double x0) {
    static const float FINE[12][3] = {{-.07f, -.155f, 0.f}, {-.07f, -.137f, 0.f}, {-.012f, -.120f, 0.f}, {-.012f, -.036f, 0.f}, {-.036f, -.030f, 0.f}, {-.036f, -.004f, .4f}, {.036f, -.004f, 1.f}, {.036f, -.030f, .4f}, {.012f, -.036f, 0.f}, {.012f, -.120f, 0.f}, {.07f, -.137f, 0.f}, {.07f, -.155f, 0.f}}, ROUGH_[4][3] = {{-.036f, -.155f, 0.f}, {-.036f, 0.f, 1.f}, {.036f, 0.f, 1.f}, {.036f, -.155f, 0.f}};
    const bool fine = !l->level; const size_t many = fine ? 12 : 4; Row was = {0}; float run = 0.f;
    if (l->want != R_STEEL) return;
    for (size_t i = 0; i < n; i++) {
        Row r = {0};
        if (i) run += (float)dlen(dsub(at[i], at[i - 1]));
        for (size_t k = 0; k < many; k++) { const float *q = fine ? FINE[k] : ROUGH_[k]; const double x = x0 + (double)q[0]; PUSH(l->m, r.at, spot_(d3(at[i].c[0] - (double)on[i].c[1] * x, at[i].c[1] + (double)on[i].c[0] * x, at[i].c[2] + (double)q[1]), q[2], 0.f, uv2(run, q[0] + q[1]))); PUSH(l->m, r.of, R_STEEL); PUSH(l->m, r.x, q[0]); }
        if (i) rows(l, &was, &r);
        was = r;
    }
}
#define GAUGE 0.7535                        // half of what is between the middles of two rails
static void rails(Lay *l, Site *q, const RoadWay *w) {
    const float all = lane_long(w), a = w->knot[0] >= 0 ? w->cut[0] : 0.f, b = all - (w->knot[1] >= 0 ? w->cut[1] : 0.f); const Floats s = stops(l->m, w, a, b, l->level > 2 ? 12.f : l->level ? 6.f : 3.f); LIST(D3, Ats); Ats at = {0}; V2s on = {0}; const Cut old = {.bevel = l->level ? 0. : 0.012, .rough = 0.006, .grain = 1, .knock = 0.03};
    for (size_t i = 0; i < s.n; i++) { PUSH(l->m, at, lane_at(w, (double)s.p[i], 0., 0.)); PUSH(l->m, on, lane_on(w, s.p[i])); }
    for (int e = -1; e < 2; e += 2) one_rail(l, at.p, on.p, at.n, (double)e * GAUGE);
    // As many as there are of them, whatever is near: they are what tells a railway from afar.
    const size_t n = place((double)((b - a) / 0.62f)), each = l->level > 2 ? 2 : 1;
    for (size_t i = 0; i < n; i += each) {
        const double x = (double)a + ((double)i + 0.5) * 0.62; const Along k = {w, x, false}; const double off = FROM(q->d, -0.03, 0.03), skew = FROM(q->d, -0.008, 0.008);
        site_block(q, R_SLEEPER, d3(-0.125 + skew, -1.28 + off, lane_over(w, (float)x) && bare_over(w) ? -0.42 : -0.36), d3(0.125 + skew, 1.28 + off, -0.152), &old, MAP(site_along, k));
    }
}
/// Where two railways join: the rails of each pair that go on into one another.
static void switched(Lay *l, const RoadNet *net, size_t at) {
    const RoadKnot *k = &AT(net->knots, at);
    for (size_t i = 0; i < k->arms.n; i++) for (size_t j = i + 1; j < k->arms.n; j++) {
        const Arm a = lane_arm(net, k->arms.p[i]), b = lane_arm(net, k->arms.p[j]); D3 p[13]; V2 on[13];
        if (!goes_on(&a, &b)) continue;
        for (int t = 0; t < 13; t++) p[t] = lane_corner(lane_mouth(&a, 0., 0.), uv2(-a.on.c[0], -a.on.c[1]), lane_mouth(&b, 0., 0.), b.on, t / 12.);
        for (int t = 0; t < 13; t++) { const D3 d = dsub(p[t < 12 ? t + 1 : 12], p[t ? t - 1 : 0]); const double n = most(hypot(d.c[0], d.c[1]), 1e-9); on[t] = t == 0 ? uv2(-a.on.c[0], -a.on.c[1]) : t == 12 ? b.on : uv2((float)(d.c[0] / n), (float)(d.c[1] / n)); }
        for (int e = -1; e < 2; e += 2) one_rail(l, p, on, 13, (double)e * GAUGE);
    }
}

Why road_mesh(Mem *m, const RRoadwork *of, uint8_t part, uint8_t level, const WorldNeeds *needs, Mesh *out) {
    const Ground *g; int held; Why why = terra_of(m, &of->of, needs, &g, &held); Mem own;
    if (why) return why;
    mem_open(&own);
    const RoadNet *net = &g->roads; Lay l = {.m = &own, .want = part, .level = level}; Site q = {.w = mason_new(&own, of->seed ^ folded(of->of.seed), 0x40AD, level, R_MATS), .want = part, .g = g, .net = net, .d = rolls_new(of->seed, 0x51DE)}; Floats none = {0}, half = {0}; Mesh sheet;
    for (size_t i = 0; i < net->ways.n; i++) {
        const RoadWay *w = &net->ways.p[i];
        if (road_line(w->is)) { road_fence(&q, w); continue; }
        lay_way(&l, net, w);
        if (w->is == ROAD_RAIL) rails(&l, &q, w);
        for (size_t k = 0; k < w->over.n; k++) road_bridge(&q, w, w->over.p[k]);
    }
    for (size_t i = 0; i < net->knots.n; i++) { if (net->knots.p[i].rim.n) lay_square(&l, net, i); else { lay_knot(&l, net, i); if (net->knots.p[i].is == ROAD_RAIL) switched(&l, net, i); } }
    *out = mason_lent(&q.w, part);
    if (l.tris.n) {
        sheet = mesh_of_tris(&own, l.p, l.tris);
        floats_to(&own, &none, l.tris.n, 0.f); floats_to(&own, &half, l.tris.n, 0.5f);
        set_v2(&own, &sheet, "uv", BY_CORNER, l.uv); set_f32(&own, &sheet, "wear", BY_FACE, none); set_f32(&own, &sheet, "soft", BY_FACE, l.soft); set_f32(&own, &sheet, "phase", BY_FACE, half);
        set_f32(&own, &sheet, "mark:own_b", BY_POINT, l.b); set_f32(&own, &sheet, WIND_LAYER, BY_POINT, l.a);
        sheet = mesh_weld(&own, &sheet, 1e-4f, 1);
        mesh_add(&own, out, &sheet);
    }
    MEM_KEEP(m, &own, MEM_ROOT(*out));
    terra_done(needs, held);
    return NULL;
}
