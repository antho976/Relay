// Lines on a land made into roads: bent as such a road bends, joined where they meet, laid as high as they can go, bridged where the ground or
// the water is far under them.
#include "base/sort.h"
#include "road/road.h"

/// One line of the recipe's, whole. `g`: how high the ground is under it; `need`: how high it must lie at least, over water.
typedef struct { const RRoad *said; uint32_t is, of, seed; RoadBridge bridge; D2s raw; V2s p; Floats z, g, need; float step, half, walk, plots, high, trim[2]; bool closed; } Line;
LIST(Line, Lines);
typedef struct { size_t line; float s; } Entry;
LIST(Entry, Entries);
/// Where some of them meet. `cross`: one of them is a railway, and what lies there is laid through: a road over it, or its rails through those of another.
typedef struct { V2 at; Entries in; float z; bool square, cross; V2s rim; uint32_t is; float half; } Meet;
LIST(Meet, Meets);
typedef struct { Mem *m; const Ground *g; Lines lines; Meets meets; float land; } Plan;      // `land`: half its width

#define KIND(l) SPOT(road_kinds, (l)->is)
static float apart(V2 a, V2 b) { return hypotf(a.c[0] - b.c[0], a.c[1] - b.c[1]); }
static float long_of(const Line *l) { return l->step * (float)(l->p.n - 1); }
static V2 line_at(const Line *l, float s) {
    const float x = withinf(s / l->step, 0.f, (float)(l->p.n - 1)); const size_t i = lower_n(place((double)x), l->p.n - 2); const V2 a = AT(l->p, i), b = AT(l->p, i + 1); const float t = x - (float)i;
    return uv2(a.c[0] + (b.c[0] - a.c[0]) * t, a.c[1] + (b.c[1] - a.c[1]) * t);
}
static float value_at(const Line *l, Floats v, float s) { const float x = withinf(s / l->step, 0.f, (float)(v.n - 1)); const size_t i = lower_n(place((double)x), v.n - 2); return AT(v, i) + (AT(v, i + 1) - AT(v, i)) * (x - (float)i); }

// ---- its curve
/// Straight from place to place, each corner gone round in an arc as wide as there is room for, up to `round`.
static D2s eased(Mem *m, D2s at, double round_) {
    D2s o = {0};
    PUSH(m, o, AT(at, 0));
    for (size_t i = 1; i + 1 < at.n; i++) {
        const D2 a = at.p[i - 1], b = at.p[i], c = at.p[i + 1]; const double la = hypot(a.c[0] - b.c[0], a.c[1] - b.c[1]), lc = hypot(c.c[0] - b.c[0], c.c[1] - b.c[1]);
        const D2 u = d2((a.c[0] - b.c[0]) / la, (a.c[1] - b.c[1]) / la), v = d2((c.c[0] - b.c[0]) / lc, (c.c[1] - b.c[1]) / lc);
        const double turn = PI64 - acos(within(u.c[0] * v.c[0] + u.c[1] * v.c[1], -1., 1.));
        if (turn < 0.01 || turn > 3.1) { PUSH(m, o, b); continue; }
        const double k = tan(turn / 2.), t = least(least(la * (i == 1 ? 0.92 : 0.5), lc * (i + 2 == at.n ? 0.92 : 0.5)), round_ * k * (1. + 30. * square(within(1.1 - turn, 0., 1.)))), r = t / k, sx = u.c[0] + v.c[0], sy = u.c[1] + v.c[1], sl = hypot(sx, sy), far = hypot(r, t);
        const D2 mid = d2(b.c[0] + sx / sl * far, b.c[1] + sy / sl * far), from = d2(b.c[0] + u.c[0] * t - mid.c[0], b.c[1] + u.c[1] * t - mid.c[1]); const double way = u.c[0] * v.c[1] - u.c[1] * v.c[0] > 0. ? -1. : 1.;
        const size_t n = many_of(ceil(within(turn * 14., 2., 48.)));
        for (size_t j = 0; j <= n; j++) { const double e = way * turn * (double)j / (double)n, sn = sin(e), cs = cos(e); PUSH(m, o, d2(mid.c[0] + from.c[0] * cs - from.c[1] * sn, mid.c[1] + from.c[0] * sn + from.c[1] * cs)); }
    }
    PUSH(m, o, LAST(at));
    return o;
}
/// A place each so many metres of it, both ends among them.
static void evened(Mem *m, Line *l, D2s fine, double about) {
    double long_ = 0., left = 0.;
    for (size_t i = 0; i + 1 < fine.n; i++) long_ += hypot(fine.p[i + 1].c[0] - fine.p[i].c[0], fine.p[i + 1].c[1] - fine.p[i].c[1]);
    const size_t n = upper_n(many_of(round(long_ / about)), 2); const double step = long_ / (double)n;
    l->step = (float)step;
    l->p = (V2s){0};
    for (size_t i = 0; i + 1 < fine.n; i++) {
        const D2 a = fine.p[i], b = fine.p[i + 1]; const double d = hypot(b.c[0] - a.c[0], b.c[1] - a.c[1]);
        while (left <= d && l->p.n < n) { const double t = d > 0. ? left / d : 0.; PUSH(m, l->p, uv2((float)(a.c[0] + (b.c[0] - a.c[0]) * t), (float)(a.c[1] + (b.c[1] - a.c[1]) * t))); left += step; }
        left -= d;
    }
    while (l->p.n <= n) PUSH(m, l->p, uv2((float)LAST(fine).c[0], (float)LAST(fine).c[1]));
}
static void curved(Plan *q, Line *l) {
    static const float WINDS[ROAD_KINDS] = {[ROAD_GRAVEL] = 0.12f, [ROAD_TRACK] = 0.32f, [ROAD_PATH] = 0.6f, [ROAD_LANE] = 0.14f};
    const RoadKind *k = &KIND(l); const bool street = l->is == ROAD_STREET || l->is == ROAD_COBBLE || l->is == ROAD_LANE, line = road_line(l->is);
    evened(q->m, l, eased(q->m, l->raw, line ? k->bend : street ? k->bend * 1.4 : k->bend * 7.), within(least(k->width / 5., (double)q->g->step * 1.2), 0.25, 1.));
    // Nobody laid it out with a cord.
    const float by = SPOT(WINDS, l->is) * l->half * 2.f, all = long_of(l), wide_ = l->half * 2.f;
    if (by > 0.f) for (size_t i = 0; i < l->p.n; i++) {
        const float d = (float)i * l->step, e = grid_smoothstep(0.f, wide_ * 6.f, leastf(d, all - d)) * by;
        for (int c = 0; c < 2; c++) l->p.p[i].c[c] = withinf(l->p.p[i].c[c] + e * noise2(d / (wide_ * 6.f), c ? 7.7f : 0.4f, 0.2f, l->seed), -q->land, q->land);
    }
}

// ---- water
static V2 stream_near(const Course *c, V2 p, float *s, float *d) {
    float best = 3.40282347e38f; size_t at = 0;
    for (size_t i = 0; i < c->p.n; i++) { const float x = squaref(c->p.p[i].c[0] - p.c[0]) + squaref(c->p.p[i].c[1] - p.c[1]); if (x < best) { best = x; at = i; } }
    *s = (float)at * c->step; *d = sqrtf(best);
    return AT(c->p, at);
}
/// Whether water stands or runs at a place or within `by` metres of it: how high, and how wide it is there.
static bool watered(const Ground *g, V2 p, float by, float *high, float *wide_) {
    bool any = false; float s, d;
    *high = -3.40282347e38f; *wide_ = 0.f;
    for (size_t i = 0; i < g->lines.n; i++) {
        const Course *c = &g->lines.p[i];
        stream_near(c, p, &s, &d);
        if (d > brook_half(c, s) + by) continue;
        any = true; *high = mostf(*high, brook_high(c, s)); *wide_ = mostf(*wide_, brook_half(c, s) * 2.f);
    }
    for (size_t i = 0; i < g->stills.n; i++) {
        const Still *w = &g->stills.p[i]; const float x = p.c[0] - w->at.c[0], y = p.c[1] - w->at.c[1];
        if (hypotf(x, y) > still_out(w, atan2f(y, x)) + by) continue;
        any = true; *high = mostf(*high, w->at.c[2]); *wide_ = mostf(*wide_, 12.f);
    }
    if (g->lake && terra_at(g, (double)p.c[0], (double)p.c[1]) < g->level + by * 0.12f) { any = true; *high = mostf(*high, g->level); *wide_ = mostf(*wide_, 12.f); }
    return any;
}

// ---- a road that finds its own way
typedef struct { uint64_t *p; size_t n, cap; } Heap;
static void heap_put(Mem *m, Heap *h, uint64_t x) { size_t i = h->n; PUSH(m, *h, x); for (; i && h->p[(i - 1) / 2] > x; i = (i - 1) / 2) h->p[i] = h->p[(i - 1) / 2]; h->p[i] = x; }
static uint64_t heap_take(Heap *h) {
    const uint64_t least_ = AT(*h, 0), x = h->p[--h->n]; size_t i = 0; const size_t n = h->n;
    for (size_t c; (c = i * 2 + 1) < n; i = c) { if (c + 1 < n && h->p[c + 1] < h->p[c]) c++; if (h->p[c] >= x) break; h->p[i] = h->p[c]; }
    if (n) h->p[i] = x;
    return least_;
}
/// Farther from a line between its ends than `by`: kept (Douglas and Peucker's).
static void kept(const D2s *at, size_t a, size_t b, double by, Flags *keep) {
    double far = 0.; size_t best = a; const D2 p = at->p[a], r = at->p[b]; const double x = r.c[0] - p.c[0], y = r.c[1] - p.c[1], l = most(hypot(x, y), 1e-9);
    for (size_t i = a + 1; i < b; i++) { const double d = fabs((at->p[i].c[0] - p.c[0]) * y - (at->p[i].c[1] - p.c[1]) * x) / l; if (d > far) { far = d; best = i; } }
    if (far <= by) return;
    AT(*keep, best) = 1;
    kept(at, a, best, by, keep); kept(at, best, b, by, keep);
}
/// From each place said to the next, over ground it can go up, round what is steep and over water where that is narrow.
static D2s found(Plan *q, const Line *l) {
    static const int GO[16][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}, {1, 1}, {-1, 1}, {-1, -1}, {1, -1}, {2, 1}, {1, 2}, {-1, 2}, {-2, 1}, {-2, -1}, {-1, -2}, {1, -2}, {2, -1}};
    const Ground *g = q->g; const size_t hop = upper_n((g->n - 1) / 160, 1), n = (g->n - 1) / hop + 1; const float cell = g->step * (float)hop, half = g->step * (float)(g->n - 1) / 2.f, steep = (float)KIND(l).grade; Mem own; D2s out = {0};
    mem_open(&own);
    Floats h = {0}, wet = {0}, cost = {0}; Ids from = {0};
    SIZED(&own, h, n * n); SIZED(&own, wet, n * n); SIZED(&own, cost, n * n); SIZED(&own, from, n * n);
    for (size_t i = 0; i < n * n; i++) {
        const V2 p = uv2((float)(i % n) * cell - half, (float)(i / n) * cell - half); float z, w;
        h.p[i] = terra_at(g, (double)p.c[0], (double)p.c[1]);
        // It goes over water where that is soonest over, and else keeps off its banks.
        wet.p[i] = !g->wet.n ? 1.f : watered(g, p, cell * 0.3f, &z, &w) ? 7.f : watered(g, p, l->half + 4.f, &z, &w) ? 2.5f : 1.f;
    }
    PUSH(q->m, out, l->raw.p[0]);
    for (size_t leg = 0; leg + 1 < l->raw.n; leg++) {
        size_t end[2]; Heap heap = {0}; D2s back = {0}; Flags keep = {0};
        for (int k = 0; k < 2; k++) { const D2 p = l->raw.p[leg + (size_t)k]; end[k] = lower_n(place((double)roundf(((float)p.c[1] + half) / cell)), n - 1) * n + lower_n(place((double)roundf(((float)p.c[0] + half) / cell)), n - 1); }
        FILL(cost, 3.40282347e38f);
        cost.p[end[0]] = 0.f; from.p[end[0]] = (uint32_t)end[0];
        heap_put(&own, &heap, end[0]);
        while (heap.n) {
            const uint64_t top = heap_take(&heap); const size_t i = (uint32_t)top; uint32_t bits = (uint32_t)(top >> 32); float was;
            memcpy(&was, &bits, 4);
            if (i == end[1]) break;
            if (was > cost.p[i]) continue;
            for (int k = 0; k < 16; k++) {
                const ptrdiff_t x = (ptrdiff_t)(i % n) + GO[k][0], y = (ptrdiff_t)(i / n) + GO[k][1];
                if (x < 1 || y < 1 || x >= (ptrdiff_t)n - 1 || y >= (ptrdiff_t)n - 1) continue;
                const size_t j = (size_t)y * n + (size_t)x; const float far = cell * hypotf((float)GO[k][0], (float)GO[k][1]), up = fabsf(h.p[j] - h.p[i]) / far / steep;
                // A little up is nothing; as steep as it may be costs three times the way, and what is steeper must be cut out of the hill.
                const float c = cost.p[i] + far * (1.f + 2.f * up * up + (up > 1.f ? 14.f * (up - 1.f) : 0.f)) * wet.p[j];
                if (c >= cost.p[j]) continue;
                cost.p[j] = c; from.p[j] = (uint32_t)i;
                memcpy(&bits, &c, 4);
                heap_put(&own, &heap, (uint64_t)bits << 32 | j);
            }
        }
        if (cost.p[end[1]] < 3.40282347e38f) for (size_t i = end[1], many = 0; many < n * n; many++) { PUSH(&own, back, d2((double)((float)(i % n) * cell - half), (double)((float)(i / n) * cell - half))); if (i == end[0]) break; i = from.p[i]; }
        if (back.n > 2) {
            SIZED(&own, keep, back.n);
            FILL(keep, 0);
            kept(&back, 0, back.n - 1, (double)cell * 0.9, &keep);
            for (size_t i = back.n - 1; i-- > 1;) if (keep.p[i]) {
                const D2 p = back.p[i], b = LAST(out), e = l->raw.p[leg + 1];
                if (hypot(p.c[0] - b.c[0], p.c[1] - b.c[1]) > (double)cell * 2. && hypot(p.c[0] - e.c[0], p.c[1] - e.c[1]) > (double)cell * 2.) PUSH(q->m, out, p);
            }
        }
        PUSH(q->m, out, l->raw.p[leg + 1]);
    }
    mem_close(&own);
    return out;
}

// ---- where they meet
/// The nearest place of a line.
static float nearest_on(const Line *l, V2 p, float *d) {
    float best = 3.40282347e38f, s = 0.f;
    for (size_t i = 0; i + 1 < l->p.n; i++) {
        const V2 a = l->p.p[i], b = l->p.p[i + 1]; const float ex = b.c[0] - a.c[0], ey = b.c[1] - a.c[1], qx = p.c[0] - a.c[0], qy = p.c[1] - a.c[1], t = withinf((qx * ex + qy * ey) / mostf(ex * ex + ey * ey, 1e-12f), 0.f, 1.f), x = squaref(qx - ex * t) + squaref(qy - ey * t);
        if (x < best) { best = x; s = ((float)i + t) * l->step; }
    }
    *d = sqrtf(best);
    return s;
}
static bool in_meet(const Meet *k, size_t line, float s, float by) { for (size_t i = 0; i < k->in.n; i++) if (k->in.p[i].line == line && fabsf(k->in.p[i].s - s) < by) return true; return false; }
/// One more line, or one more place of it, at a meeting; an end is the end itself.
static void enters(Plan *q, Meet *k, size_t line, float s) {
    const Line *l = &AT(q->lines, line); const float all = long_of(l), by = l->half * 2.5f + 1.f;
    s = s < by ? 0.f : s > all - by ? all : s;
    if (in_meet(k, line, s, by * 1.2f)) return;
    PUSH(q->m, k->in, (Entry){line, s});
    if (KIND(l).rank >= road_kinds[k->is].rank && !k->square) k->is = l->is;
    if (!k->square) k->half = mostf(k->half, l->half);
}
static void meet_at(Plan *q, V2 at, size_t a, float sa, size_t b, float sb) {
    const Line *x = &AT(q->lines, a), *y = &AT(q->lines, b); const bool cross = x->is == ROAD_RAIL || y->is == ROAD_RAIL; Meet *to = NULL;
    for (size_t i = 0; i < q->meets.n && !to; i++) {
        Meet *k = &q->meets.p[i];
        if (k->cross == cross && (k->square ? lane_holds(k->rim, at.c[0], at.c[1]) : apart(k->at, at) < (mostf(k->half, mostf(x->half, y->half)) + leastf(x->half, y->half)) * 1.3f + 1.f)) to = k;
    }
    if (!to) { PUSH(q->m, q->meets, (Meet){.at = at, .cross = cross, .is = ROAD_PATH}); to = &LAST(q->meets); }
    enters(q, to, a, sa); enters(q, to, b, sb);
}
static bool meets(const Line *l) { return !road_line(l->is) && l->is != ROAD_SQUARE; }
static bool crossing(V2 a, V2 b, V2 c, V2 d, float *t, float *u) {
    const float rx = b.c[0] - a.c[0], ry = b.c[1] - a.c[1], sx = d.c[0] - c.c[0], sy = d.c[1] - c.c[1], k = rx * sy - ry * sx, qx = c.c[0] - a.c[0], qy = c.c[1] - a.c[1];
    if (fabsf(k) < 1e-9f) return false;
    *t = (qx * sy - qy * sx) / k; *u = (qx * ry - qy * rx) / k;
    return *t >= 0.f && *t < 1.f && *u >= 0.f && *u < 1.f;
}
static void box_of(const Line *l, size_t from, size_t to, float o[4]) {
    o[0] = o[1] = 3.40282347e38f; o[2] = o[3] = -3.40282347e38f;
    for (size_t i = from; i <= to; i++) for (int c = 0; c < 2; c++) { o[c] = leastf(o[c], AT(l->p, i).c[c]); o[c + 2] = mostf(o[c + 2], AT(l->p, i).c[c]); }
}
static void crossings(Plan *q, size_t a, size_t b) {
    enum { HOP = 24 };
    const Line *x = &AT(q->lines, a), *y = &AT(q->lines, b); float p[4], r[4], t, u;
    for (size_t i = 0; i + 1 < x->p.n; i += HOP) {
        const size_t ie = lower_n(i + HOP, x->p.n - 1);
        box_of(x, i, ie, p);
        for (size_t j = 0; j + 1 < y->p.n; j += HOP) {
            const size_t je = lower_n(j + HOP, y->p.n - 1);
            box_of(y, j, je, r);
            if (p[0] > r[2] || r[0] > p[2] || p[1] > r[3] || r[1] > p[3]) continue;
            for (size_t k = i; k < ie; k++) for (size_t l = j; l < je; l++) {
                if (a == b && (l <= k + 2 || (float)(l - k) * x->step < x->half * 6.f || (float)(x->p.n - 1 - (l - k)) * x->step < x->half * 6.f)) continue;
                if (!crossing(x->p.p[k], x->p.p[k + 1], y->p.p[l], y->p.p[l + 1], &t, &u)) continue;
                const V2 at = uv2(x->p.p[k].c[0] + (x->p.p[k + 1].c[0] - x->p.p[k].c[0]) * t, x->p.p[k].c[1] + (x->p.p[k + 1].c[1] - x->p.p[k].c[1]) * t);
                meet_at(q, at, a, ((float)k + t) * x->step, b, ((float)l + u) * y->step);
            }
        }
    }
}
/// The outline of a square, to the left round: straight sides, or round.
static V2s square_rim(Mem *m, const RRoad *r) {
    V2s o = {0}; const double turn = radians(r->turn), cs = cos(turn), sn = sin(turn), w = r->width / 2., h = (r->long_ > 0. ? r->long_ : r->width) / 2.; Rolls d = rolls_new(r->seed, 0x59);
    static const double AT_[4][2] = {{-1., -1.}, {1., -1.}, {1., 1.}, {-1., 1.}}; const bool round_ = IS(r->style, "round"), old = IS(r->style, "old");
    for (int i = 0; i < (round_ ? 40 : 4); i++) {
        double x = round_ ? w * cos(TAU64 * i / 40.) : w * AT_[i][0], y = round_ ? h * sin(TAU64 * i / 40.) : h * AT_[i][1];
        if (old) { const double a = FROM(d, -0.13, 0.05), b = FROM(d, -0.13, 0.05); x *= 1. + a; y *= 1. + b; }
        PUSH(m, o, uv2((float)(r->at.p[0].c[0] + x * cs - y * sn), (float)(r->at.p[0].c[1] + x * sn + y * cs)));
    }
    return o;
}
static float rim_far(V2s rim, V2 p) {
    float best = 3.40282347e38f;
    for (size_t i = 0, j = rim.n - 1; i < rim.n; j = i++) {
        const V2 a = rim.p[j], b = rim.p[i]; const float ex = b.c[0] - a.c[0], ey = b.c[1] - a.c[1], qx = p.c[0] - a.c[0], qy = p.c[1] - a.c[1], t = withinf((qx * ex + qy * ey) / mostf(ex * ex + ey * ey, 1e-12f), 0.f, 1.f);
        best = leastf(best, hypotf(qx - ex * t, qy - ey * t));
    }
    return best;
}
static void joined(Plan *q) {
    const size_t n = q->lines.n;
    for (size_t i = 0; i < n; i++) if (q->lines.p[i].is == ROAD_SQUARE) PUSH(q->m, q->meets, (Meet){.at = q->lines.p[i].p.p[0], .square = true, .half = q->lines.p[i].plots, .rim = square_rim(q->m, q->lines.p[i].said), .is = ROAD_SQUARE});
    // An end that all but touches another line, or a square, is drawn on to it.
    for (size_t i = 0; i < n; i++) {
        Line *l = &q->lines.p[i]; bool moved = false;
        if (!meets(l) || l->is == ROAD_RAIL) continue;
        for (int e = 0; e < 2; e++) {
            const V2 p = e ? LAST(l->p) : l->p.p[0]; float near = 3.40282347e38f, d; V2 to = p; bool square = false;
            for (size_t k = 0; k < q->meets.n && !square; k++) if (q->meets.p[k].square && (lane_holds(q->meets.p[k].rim, p.c[0], p.c[1]) || rim_far(q->meets.p[k].rim, p) < l->half + 3.f)) square = true;
            if (square) continue;
            for (size_t j = 0; j < n; j++) {
                const Line *o = &q->lines.p[j];
                if (j == i || !meets(o) || o->is == ROAD_RAIL) continue;
                const float s = nearest_on(o, p, &d);
                if (d < l->half + o->half + o->walk + 2.f && d < near) { near = d; to = line_at(o, s); }
            }
            if (near > 0.02f && near < 1e9f) { D2 *raw = e ? &LAST(l->raw) : &AT(l->raw, 0); *raw = d2((double)to.c[0], (double)to.c[1]); moved = true; }
        }
        if (moved && hypot(l->raw.p[0].c[0] - l->raw.p[1].c[0], l->raw.p[0].c[1] - l->raw.p[1].c[1]) > 0.5) curved(q, l);
    }
    for (size_t k = 0; k < q->meets.n; k++) {
        Meet *s = &q->meets.p[k];
        for (size_t i = 0; i < n; i++) {
            const Line *l = &q->lines.p[i]; float d;
            if (!meets(l) || l->is == ROAD_RAIL) continue;
            bool in = false;
            for (size_t j = 0; j < l->p.n && !in; j += 2) in = lane_holds(s->rim, l->p.p[j].c[0], l->p.p[j].c[1]);
            for (int e = 0; e < 2; e++) in |= rim_far(s->rim, e ? LAST(l->p) : l->p.p[0]) < l->half + 3.2f;
            if (in) { const float at = nearest_on(l, s->at, &d); enters(q, s, i, at); }
        }
    }
    for (size_t i = 0; i < n; i++) for (size_t j = i; j < n; j++) if (meets(&q->lines.p[i]) && meets(&q->lines.p[j])) {
        crossings(q, i, j);
        if (i == j) continue;
        for (int side = 0; side < 2; side++) {
            const size_t a = side ? j : i, b = side ? i : j; const Line *l = &q->lines.p[a], *o = &q->lines.p[b]; float d;
            for (int e = 0; e < 2; e++) {
                const V2 p = e ? LAST(l->p) : l->p.p[0]; const float s = nearest_on(o, p, &d);
                if (d < 0.6f + (l->is == ROAD_RAIL ? 0.f : 0.3f * o->half)) meet_at(q, line_at(o, s), a, e ? long_of(l) : 0.f, b, s);
            }
        }
    }
    // A ring ends where it begins.
    for (size_t i = 0; i < n; i++) if (q->lines.p[i].closed && meets(&q->lines.p[i])) {
        const Line *l = &q->lines.p[i]; bool there = false;
        for (size_t k = 0; k < q->meets.n && !there; k++) if (apart(q->meets.p[k].at, l->p.p[0]) < l->half * 2.f + 1.f && !q->meets.p[k].cross) { there = true; enters(q, &q->meets.p[k], i, 0.f); enters(q, &q->meets.p[k], i, long_of(l)); }
        if (!there) { PUSH(q->m, q->meets, (Meet){.at = l->p.p[0], .is = l->is, .half = l->half, .cross = l->is == ROAD_RAIL}); PUSH(q->m, LAST(q->meets).in, (Entry){i, 0.f}); PUSH(q->m, LAST(q->meets).in, (Entry){i, long_of(l)}); }
    }
}

// ---- how high
static void smoothed(Mem *m, Floats v, size_t wide_, int rounds) {
    Reals sum = {0};
    SIZED(m, sum, v.n + 1);
    for (int k = 0; k < rounds; k++) {
        sum.p[0] = 0.;
        for (size_t i = 0; i < v.n; i++) sum.p[i + 1] = sum.p[i] + (double)v.p[i];
        for (size_t i = 0; i < v.n; i++) { const size_t w = lower_n(lower_n(wide_, i), v.n - 1 - i); v.p[i] = (float)((sum.p[i + w + 1] - sum.p[i - w]) / (double)(2 * w + 1)); }
    }
}
/// No steeper than `most_`: as much cut from what is too high as is laid under what is too low.
static void graded(Mem *m, Floats z, float most_) {
    Floats up = {0}, low = {0};
    for (size_t i = 0; i < z.n; i++) { PUSH(m, up, z.p[i]); PUSH(m, low, z.p[i]); }
    for (size_t i = 1; i < z.n; i++) { up.p[i] = mostf(up.p[i], up.p[i - 1] - most_); low.p[i] = leastf(low.p[i], low.p[i - 1] + most_); }
    for (size_t i = z.n - 1; i-- > 0;) { up.p[i] = mostf(up.p[i], up.p[i + 1] - most_); low.p[i] = leastf(low.p[i], low.p[i + 1] + most_); }
    for (size_t i = 0; i < z.n; i++) z.p[i] = (up.p[i] + low.p[i]) * 0.5f;
}
/// Over the water with room to spare, and no steeper on its way there and back.
static void lifted(Mem *m, Line *l, float most_) {
    Floats up = {0}; bool any = false;
    for (size_t i = 0; i < l->need.n; i++) { PUSH(m, up, l->need.p[i]); any |= l->need.p[i] > -1e9f; }
    if (!any) return;
    for (size_t i = 1; i < up.n; i++) up.p[i] = mostf(up.p[i], up.p[i - 1] - most_);
    for (size_t i = up.n - 1; i-- > 0;) up.p[i] = mostf(up.p[i], up.p[i + 1] - most_);
    for (size_t i = 0; i < up.n; i++) up.p[i] = mostf(up.p[i], l->z.p[i]);
    smoothed(m, up, place((double)((float)KIND(l).ease * 0.16f / l->step)), 2);
    for (size_t i = 0; i < up.n; i++) l->z.p[i] = mostf(up.p[i], l->need.p[i]);
}
static void grounded(Plan *q, Line *l) {
    const Ground *g = q->g; Floats raw = {0}, wide_ = {0};
    l->z = l->g = l->need = (Floats){0};
    for (size_t i = 0; i < l->p.n; i++) {
        const V2 p = l->p.p[i], a = AT(l->p, i ? i - 1 : 0), b = AT(l->p, lower_n(i + 1, l->p.n - 1)); const float x = b.c[0] - a.c[0], y = b.c[1] - a.c[1], k = l->half * 0.7f / mostf(hypotf(x, y), 1e-6f); float sum = 0.f, high, w;
        for (int s = -1; s < 2; s++) sum += terra_at(g, (double)(p.c[0] - y * k * (float)s), (double)(p.c[1] + x * k * (float)s));
        PUSH(q->m, l->g, sum / 3.f);
        const bool wet = (meets(l) || l->is == ROAD_BANK) && watered(g, p, l->is == ROAD_BANK ? 3.f : 0.4f, &high, &w);
        PUSH(q->m, raw, wet ? high + (float)KIND(l).clear + leastf(w * 0.10f, 2.f) + (l->bridge == ROAD_STONE ? leastf(w * 0.05f, 0.8f) : 0.f) : -1e10f);
        PUSH(q->m, wide_, sum / 3.f);
    }
    // A step to each side of the water as high as over it: the ends of its bridge.
    const size_t r = place((double)((0.5f + l->half * 0.3f) / l->step));
    for (size_t i = 0; i < raw.n; i++) { float v = -1e10f; for (size_t j = i < r ? 0 : i - r; j <= lower_n(i + r, raw.n - 1); j++) v = mostf(v, raw.p[j]); PUSH(q->m, l->need, v); }
    l->z = wide_;
}
static void heights(Plan *q) {
    Mem *m = q->m;
    for (size_t i = 0; i < q->lines.n; i++) {
        Line *l = &q->lines.p[i];
        if (l->is == ROAD_SQUARE) continue;
        grounded(q, l);
        const float most_ = (float)KIND(l).grade * 0.92f * l->step;
        // A bed that water has cut is not followed down: it goes over that as if the ground went on.
        for (size_t a = 0; a < l->need.n; a++) if (l->need.p[a] > -1e9f) { size_t b = a; while (b + 1 < l->need.n && l->need.p[b + 1] > -1e9f) b++; const size_t from = a ? a - 1 : 0, to = lower_n(b + 1, l->need.n - 1); for (size_t j = a; j <= b; j++) l->z.p[j] = l->z.p[from] + (l->z.p[to] - l->z.p[from]) * (float)(j - from) / (float)upper_n(to - from, 1); a = b; }
        if (l->is == ROAD_WALL || l->is == ROAD_FENCE) continue;
        smoothed(m, l->z, place((double)((float)KIND(l).ease * 0.33f / l->step)), 3);
        if (!road_line(l->is)) graded(m, l->z, most_);
        lifted(m, l, most_);
    }
    for (int turn = 0; turn < 7; turn++) {
        for (size_t k = 0; k < q->meets.n; k++) {
            Meet *x = &q->meets.p[k]; float sum = 0.f, all = 0.f;
            if (x->square) { float n = 0.f; for (int i = -4; i <= 4; i++) for (int j = -4; j <= 4; j++) { const V2 p = uv2(x->at.c[0] + (float)i * 4.f, x->at.c[1] + (float)j * 4.f); if (lane_holds(x->rim, p.c[0], p.c[1])) { sum += terra_at(q->g, (double)p.c[0], (double)p.c[1]); n++; } } if (n > 0.f) { sum = sum / n * 6.f; all = 6.f; } else { sum = 0.f; all = 0.f; } }
            for (size_t i = 0; i < x->in.n; i++) { const Line *l = &q->lines.p[x->in.p[i].line]; const float w = raisedf((float)KIND(l).rank, 2); sum += value_at(l, l->z, x->in.p[i].s) * w; all += w; }
            x->z = all > 0.f ? sum / all : terra_at(q->g, (double)x->at.c[0], (double)x->at.c[1]);
        }
        for (size_t i = 0; i < q->lines.n; i++) {
            Line *l = &q->lines.p[i]; Entries at = {0}; Floats to = {0};
            if (!meets(l)) continue;
            for (size_t k = 0; k < q->meets.n; k++) for (size_t j = 0; j < q->meets.p[k].in.n; j++) if (q->meets.p[k].in.p[j].line == i) { const Entry e = q->meets.p[k].in.p[j]; size_t b = at.n; PUSH(m, at, e); PUSH(m, to, 0.f); for (; b && at.p[b - 1].s > e.s; b--) { at.p[b] = at.p[b - 1]; to.p[b] = to.p[b - 1]; } at.p[b] = e; to.p[b] = q->meets.p[k].z - value_at(l, l->z, e.s); }
            if (!at.n) continue;
            // What each meeting asks, and between two of them so much of each.
            for (size_t j = 0; j < l->z.n; j++) {
                const float s = (float)j * l->step; size_t b = 0; float by;
                while (b < at.n && at.p[b].s < s) b++;
                if (!b || b == at.n) { const size_t e = b ? at.n - 1 : 0; by = to.p[e] * (1.f - grid_smoothstep(0.f, 60.f, fabsf(s - at.p[e].s))); } else { const float t = (s - at.p[b - 1].s) / mostf(at.p[b].s - at.p[b - 1].s, 1e-3f); by = to.p[b - 1] + (to.p[b] - to.p[b - 1]) * t; }
                l->z.p[j] += by;
            }
            if (turn < 6) { const float most_ = (float)KIND(l).grade * 0.92f * l->step; smoothed(m, l->z, place((double)((float)KIND(l).ease * 0.12f / l->step)), 1); graded(m, l->z, most_); lifted(m, l, most_); }
        }
    }
    // Over a railway it lies as the rails do, from one side of them to the other, and they stand out of it by a finger.
    for (size_t k = 0; k < q->meets.n; k++) {
        const Meet *x = &q->meets.p[k]; const Line *r = NULL; float at = 0.f;
        if (!x->cross) continue;
        for (size_t i = 0; i < x->in.n; i++) if (q->lines.p[x->in.p[i].line].is == ROAD_RAIL) { r = &q->lines.p[x->in.p[i].line]; at = x->in.p[i].s; }
        if (!r) continue;
        const V2 a = line_at(r, at - 1.f), b = line_at(r, at + 1.f); const float z = value_at(r, r->z, at), rise = (value_at(r, r->z, at + 1.f) - value_at(r, r->z, at - 1.f)) * 0.5f;
        for (size_t i = 0; i < x->in.n; i++) {
            Line *l = &q->lines.p[x->in.p[i].line]; const float s0 = x->in.p[i].s;
            if (l == r) continue;
            if (l->is == ROAD_RAIL) {
                // So do those that branch off it, until they are clear of it.
                for (int way = -1; way < 2; way += 2) for (ptrdiff_t j = (ptrdiff_t)lower_n(place((double)(s0 / l->step)), l->z.n - 1) + (way > 0); j >= 0 && j < (ptrdiff_t)l->z.n; j += way) {
                    float d; const float on = nearest_on(r, l->p.p[j], &d), t = 1.f - grid_smoothstep(3.f, 14.f, d);
                    if (t <= 0.f) break;
                    l->z.p[j] += (value_at(r, r->z, on) - l->z.p[j]) * t;
                }
                continue;
            }
            const V2 c = line_at(l, s0 - 1.f), d = line_at(l, s0 + 1.f); const float n = mostf(apart(a, b) * apart(c, d), 1e-4f), along = ((b.c[0] - a.c[0]) * (d.c[0] - c.c[0]) + (b.c[1] - a.c[1]) * (d.c[1] - c.c[1])) / n, low = 0.02f + (road_paved(l->is) && l->is != ROAD_LANE ? 0.028f * l->half : 0.01f), flat = (r->half + 0.3f + l->half * fabsf(along)) / sqrtf(mostf(1.f - along * along, 0.1f));
            for (size_t j = 0; j < l->z.n; j++) { const float s = (float)j * l->step - s0, t = 1.f - grid_smoothstep(flat, flat + 8.f, fabsf(s)); if (t > 0.f) l->z.p[j] += (z - low + rise * along * s - l->z.p[j]) * t; }
        }
    }
}

// ---- ways and knots
static Floats cut_from(Mem *m, const Line *l, Floats v, float a, float step, size_t n) { Floats o = {0}; for (size_t i = 0; i < n; i++) PUSH(m, o, value_at(l, v, a + step * (float)i)); return o; }
static void split(Plan *q, RoadNet *net) {
    Mem *m = q->m; Ids to = {0};
    for (size_t k = 0; k < q->meets.n; k++) { const Meet *x = &q->meets.p[k]; PUSH(m, to, x->cross ? UINT32_MAX : (uint32_t)net->knots.n); if (!x->cross) PUSH(m, net->knots, (RoadKnot){.at = v3(x->at.c[0], x->at.c[1], x->z), .is = x->is, .half = x->half, .rim = x->rim}); }
    for (size_t i = 0; i < q->lines.n; i++) {
        const Line *l = &q->lines.p[i]; const float all = l->is == ROAD_SQUARE ? 0.f : long_of(l); Floats at = {0}; Ids of = {0};
        if (l->is == ROAD_SQUARE) continue;
        PUSH(m, at, 0.f); PUSH(m, of, UINT32_MAX); PUSH(m, at, all); PUSH(m, of, UINT32_MAX);
        for (size_t k = 0; k < q->meets.n; k++) for (size_t j = 0; j < q->meets.p[k].in.n; j++) {
            const Entry e = q->meets.p[k].in.p[j];
            if (e.line != i || q->meets.p[k].cross) continue;
            if (e.s <= 0.f) { of.p[0] = to.p[k]; continue; }
            if (e.s >= all) { of.p[at.n - 1] = to.p[k]; continue; }
            PUSH(m, at, 0.f); PUSH(m, of, 0);
            size_t b = at.n - 1;
            for (; at.p[b - 1] > e.s; b--) { at.p[b] = at.p[b - 1]; of.p[b] = of.p[b - 1]; }
            at.p[b] = e.s; of.p[b] = to.p[k];
        }
        for (size_t j = 0; j + 1 < at.n; j++) {
            const float a = at.p[j], b = at.p[j + 1];
            if (b - a < 0.3f) continue;
            const size_t n = upper_n(place((double)roundf((b - a) / l->step)), 2); const float step = (b - a) / (float)n;
            RoadWay w = {.step = step, .half = l->half, .walk = l->walk, .plots = l->plots, .high = l->high, .is = l->is, .bridge = l->bridge, .seed = l->seed + (uint32_t)j * 131, .of = l->of, .knot = {(int32_t)of.p[j], (int32_t)of.p[j + 1]}};
            for (size_t k = 0; k <= n; k++) PUSH(m, w.p, line_at(l, a + step * (float)k));
            for (int e = 0; e < 2; e++) if (w.knot[e] < 0 && j + (e ? 2 : 0) == (e ? at.n : 0)) w.cut[e] = l->trim[e];
            w.z = cut_from(m, l, l->z, a, step, n + 1);
            floats_to(m, &w.bank, n + 1, 0.f);
            for (int e = 0; e < 2; e++) if (w.knot[e] >= 0) PUSH(m, AT(net->knots, w.knot[e]).arms, (uint32_t)net->ways.n * 2 + (uint32_t)e);
            PUSH(m, net->ways, w);
        }
    }
}
/// Which way an arm leaves, seen from its knot over the first metres of it.
static V2 leaves(const RoadNet *n, const RoadKnot *k, uint32_t arm, float far) {
    const RoadWay *w = &AT(n->ways, arm / 2); const float all = lane_long(w), s = leastf(far, all * 0.9f); const V2 p = lane_place(w, arm % 2 ? all - s : s); const float x = p.c[0] - k->at.c[0], y = p.c[1] - k->at.c[1], l = mostf(hypotf(x, y), 1e-6f);
    return uv2(x / l, y / l);
}
static void cut_put(RoadNet *n, uint32_t arm, float c) { RoadWay *w = &AT(n->ways, arm / 2); w->cut[arm % 2] = leastf(c, lane_long(w) * (w->knot[!(arm % 2)] >= 0 ? 0.44f : 0.8f)); }
static void turned(Mem *m, RoadNet *n, RoadKnot *k) {
    // From the east round to the left.
    Floats a = {0};
    for (size_t i = 0; i < k->arms.n; i++) {
        const uint32_t arm = k->arms.p[i]; V2 d = leaves(n, k, arm, k->half * 2.f + 4.f);
        if (k->rim.n) {
            const RoadWay *w = &AT(n->ways, arm / 2); const float all = lane_long(w); float s = 0.f;
            // Until all of it is outside, the pavements beside it too.
            for (bool in = true; s < all && in; s += 0.1f) {
                in = false;
                for (int j = -1; j < 2; j++) { const D3 q = lane_at(w, (double)(arm % 2 ? all - s : s), (double)(lane_edge(w) * (float)j), 0.); in |= lane_holds(k->rim, (float)q.c[0], (float)q.c[1]); }
            }
            cut_put(n, arm, s);
            const V2 p = lane_place(w, arm % 2 ? all - s : s);
            d = uv2(p.c[0] - k->at.c[0], p.c[1] - k->at.c[1]);
        }
        size_t b = i; const float to = atan2f(d.c[1], d.c[0]);
        PUSH(m, a, 0.f);
        for (; b && a.p[b - 1] > to; b--) { a.p[b] = a.p[b - 1]; k->arms.p[b] = k->arms.p[b - 1]; }
        a.p[b] = to; k->arms.p[b] = arm;
    }
}
static void corners(RoadNet *n, RoadKnot *k) {
    if (k->rim.n || k->arms.n < 2) return;
    float need[64] = {0}; const size_t many = lower_n(k->arms.n, 64);
    for (size_t i = 0; i < many; i++) {
        const size_t j = (i + 1) % many; const RoadWay *a = &AT(n->ways, k->arms.p[i] / 2), *b = &AT(n->ways, k->arms.p[j] / 2);
        const float corner = (float)least(road_kinds[a->is].corner, road_kinds[b->is].corner);
        // Twice: how wide they stand apart where it is cut tells how far it has to be cut.
        const V2 u = leaves(n, k, k->arms.p[i], k->half * 1.5f + corner), v = leaves(n, k, k->arms.p[j], k->half * 1.5f + corner); float to = atan2f(u.c[0] * v.c[1] - u.c[1] * v.c[0], u.c[0] * v.c[0] + u.c[1] * v.c[1]);
        if (to <= 0.f) to += (float)TAU64;
        if (to > 2.88f) { need[i] = mostf(need[i], 0.4f); need[j] = mostf(need[j], 0.4f); continue; }
        to = mostf(to, 0.3f);
        const float sn = sinf(to), cs = cosf(to), ea = lane_edge(a), eb = lane_edge(b), r = corner / tanf(to / 2.f);
        need[i] = mostf(need[i], mostf((b->half + a->half * cs) / sn + r, (eb + ea * cs) / sn + 0.3f));
        need[j] = mostf(need[j], mostf((a->half + b->half * cs) / sn + r, (ea + eb * cs) / sn + 0.3f));
    }
    for (size_t i = 0; i < many; i++) cut_put(n, k->arms.p[i], leastf(need[i], 45.f));
}
/// How the ground of a knot leans: as its ways do, the one that counts most first; but nobody drives over a slope.
static void leaned(RoadNet *n, RoadKnot *k) {
    if (k->rim.n) {
        // A square lies as the streets round it do, whether they come into it or go by.
        double s[3][4] = {{0.}}; size_t many = 0;
        for (size_t i = 0; i < n->ways.n; i++) {
            const RoadWay *w = &n->ways.p[i];
            if (road_line(w->is) || w->is == ROAD_RAIL) continue;
            for (size_t j = 0; j < w->p.n; j++) {
                const V2 p = w->p.p[j]; const float far = rim_far(k->rim, p) - lane_edge(w);
                if (far > 6.f) continue;
                const double q[4] = {1., (double)(p.c[0] - k->at.c[0]), (double)(p.c[1] - k->at.c[1]), (double)(w->z.p[j] - k->at.c[2])};
                for (int a = 0; a < 3; a++) for (int b = 0; b < 4; b++) s[a][b] += q[a] * q[b];
                many++;
            }
        }
        if (many > 8) {
            // Held to be level by a little, where all of them lie on one line.
            s[1][1] += (double)many * 4.; s[2][2] += (double)many * 4.;
            for (int a = 0; a < 3; a++) for (int b = a + 1; b < 3; b++) { const double f = s[b][a] / s[a][a]; for (int c = a; c < 4; c++) s[b][c] -= f * s[a][c]; }
            const double y = s[2][3] / s[2][2], x = (s[1][3] - s[1][2] * y) / s[1][1], z = (s[0][3] - s[0][1] * x - s[0][2] * y) / s[0][0], l = hypot(x, y), by = l > 0.05 ? 0.05 / l : 1.;
            k->at.c[2] += (float)z; k->lean = uv2((float)(x * by), (float)(y * by));
            return;
        }
    }
    float a = 0.02f, b = 0.f, c = 0.02f, x = 0.f, y = 0.f; const bool paved = road_paved(k->is) || k->rim.n; const float most_ = paved ? 0.045f : 0.12f;
    for (size_t i = 0; i < k->arms.n; i++) {
        const uint32_t arm = k->arms.p[i]; const RoadWay *w = &AT(n->ways, arm / 2); const float all = lane_long(w), far = leastf(w->cut[arm % 2] + 8.f, all * 0.8f), g = (lane_high(w, arm % 2 ? all - far : far) - k->at.c[2]) / mostf(far, 0.5f), q = raisedf((float)road_kinds[w->is].rank / 10.f, 3); const V2 u = leaves(n, k, arm, far);
        a += q * u.c[0] * u.c[0]; b += q * u.c[0] * u.c[1]; c += q * u.c[1] * u.c[1]; x += q * g * u.c[0]; y += q * g * u.c[1];
    }
    const float d = a * c - b * b; V2 o = uv2((x * c - y * b) / d, (a * y - b * x) / d); const float l = hypotf(o.c[0], o.c[1]);
    k->lean = l > most_ ? uv2(o.c[0] * most_ / l, o.c[1] * most_ / l) : o;
}
/// Near a knot a way lies in the knot's own plane, and leaves it by an easy bend.
static void eased_into(RoadNet *n, const RoadKnot *k, uint32_t arm) {
    RoadWay *w = &AT(n->ways, arm / 2); const float all = lane_long(w), c = w->cut[arm % 2] + 0.4f, room = w->knot[!(arm % 2)] >= 0 ? all * 0.5f : all, run = withinf((float)road_kinds[w->is].ease * 0.55f, 3.f, mostf(room - c, 0.5f));
    for (size_t i = 0; i < w->p.n; i++) {
        const float s = (float)i * w->step, d = arm % 2 ? all - s : s, much = 1.f - grid_smoothstep(c, c + run, d);
        if (d > room || much <= 0.f) continue;
        const V2 p = w->p.p[i], on = lane_on(w, s); const float z = k->at.c[2] + k->lean.c[0] * (p.c[0] - k->at.c[0]) + k->lean.c[1] * (p.c[1] - k->at.c[1]);
        w->z.p[i] += (z - w->z.p[i]) * much;
        w->bank.p[i] = (k->lean.c[1] * on.c[0] - k->lean.c[0] * on.c[1]) * much;
    }
}
/// Where the ground is too far under a way for a bank of earth, or there is water: a bridge, from one firm side to the other.
static void bridged(Mem *m, const Ground *g, RoadWay *w) {
    const float all = lane_long(w), lo = w->knot[0] >= 0 ? w->cut[0] + 0.3f : 0.f, hi = all - (w->knot[1] >= 0 ? w->cut[1] + 0.3f : 0.f), deep = w->is == ROAD_PATH || w->is == ROAD_TRACK ? 2.2f : 4.5f; RoadSpans all_ = {0}; float high, wide_;
    if (road_line(w->is) || w->bridge == ROAD_NO_BRIDGE) return;
    for (size_t i = 0; i < w->p.n; i++) {
        const float s = (float)i * w->step; bool over = false;
        if (s < lo || s > hi) continue;
        for (int k = -1; k < 2 && !over; k++) {
            const D3 p = lane_at(w, (double)s, (double)(w->half * (float)k), 0.);
            over = watered(g, uv2((float)p.c[0], (float)p.c[1]), 0.5f, &high, &wide_) || (k == 0 && (float)p.c[2] - terra_at(g, p.c[0], p.c[1]) > deep);
        }
        if (!over) continue;
        if (all_.n && s - LAST(all_).to < 5.f) LAST(all_).to = s; else PUSH(m, all_, (RoadSpan){s, s});
    }
    for (size_t i = 0; i < all_.n; i++) {
        RoadSpan o = all_.p[i]; const float least_ = 1.f + w->half * 0.4f;
        // On to where the ground has come up to it, but not for ever.
        for (int e = 0; e < 2; e++) {
            float s = e ? o.to + least_ : o.from - least_;
            for (int n = 0; n < 60 && s > lo && s < hi; n++, s += e ? 0.5f : -0.5f) { const D3 p = lane_at(w, (double)s, 0., 0.); if ((float)p.c[2] - terra_at(g, p.c[0], p.c[1]) < 1.5f) break; }
            if (e) o.to = leastf(s, hi); else o.from = mostf(s, lo);
        }
        if (o.to - o.from < 1.5f) continue;
        if (w->over.n && o.from - LAST(w->over).to < 3.f) LAST(w->over).to = o.to; else PUSH(m, w->over, o);
    }
}

// ---- all of it
static Why inside(Plan *q, const Line *l) {
    for (size_t i = 0; i < l->raw.n; i++) if (fabs(l->raw.p[i].c[0]) > (double)q->land || fabs(l->raw.p[i].c[1]) > (double)q->land)
        return wild_why(q->m, "a %s at (%s, %s) is off the land, which goes %s metres each way from its middle", KIND(l).name, wild_shown(q->m, l->raw.p[i].c[0]), wild_shown(q->m, l->raw.p[i].c[1]), wild_shownf(q->m, q->land));
    return NULL;
}
/// A railway that begins or ends on another leaves it the way that one goes: nothing on rails turns a corner.
static void branched(Plan *q, Line *l) {
    for (int e = 0; e < 2; e++) {
        const D2 p = e ? LAST(l->raw) : l->raw.p[0], to = l->raw.p[e ? l->raw.n - 2 : 1]; double best = 3.; D2 on = d2(0., 0.), at = p;
        for (size_t i = 0; i < q->lines.n; i++) {
            const Line *o = &q->lines.p[i];
            if (o->is != ROAD_RAIL) continue;
            for (size_t k = 0; k + 1 < o->p.n; k++) {
                const V2 a = o->p.p[k], b = o->p.p[k + 1]; const double x = (double)(b.c[0] - a.c[0]), y = (double)(b.c[1] - a.c[1]), n = most(hypot(x, y), 1e-6), t = within(((p.c[0] - (double)a.c[0]) * x + (p.c[1] - (double)a.c[1]) * y) / (n * n), 0., 1.), far = hypot(p.c[0] - (double)a.c[0] - x * t, p.c[1] - (double)a.c[1] - y * t);
                if (far < best) { best = far; on = d2(x / n, y / n); at = d2((double)a.c[0] + x * t, (double)a.c[1] + y * t); }
            }
        }
        const double x = to.c[0] - p.c[0], y = to.c[1] - p.c[1], n = most(hypot(x, y), 1e-6), along = (on.c[0] * x + on.c[1] * y) / n, far = least(26., n * 0.4) * (along < 0. ? -1. : 1.);
        if (best >= 3. || fabs(along) < 0.5) continue;
        D2s raw = {0}; const D2 out = d2(at.c[0] + on.c[0] * far, at.c[1] + on.c[1] * far); const bool bent = fabs(along) < 0.995;
        for (size_t i = 0; i < l->raw.n; i++) { const bool end = i == (e ? l->raw.n - 1 : 0); if (e && end && bent) PUSH(q->m, raw, out); PUSH(q->m, raw, end ? at : l->raw.p[i]); if (!e && end && bent) PUSH(q->m, raw, out); }
        l->raw = raw;
    }
}
/// How far along each end of a railway what lies under its rails is that of the one it branches from.
static void trimmed(Plan *q) {
    for (size_t k = 0; k < q->meets.n; k++) for (size_t i = 0; i < q->meets.p[k].in.n; i++) for (size_t j = 0; j < q->meets.p[k].in.n; j++) {
        const Entry a = q->meets.p[k].in.p[i], b = q->meets.p[k].in.p[j]; Line *l = &q->lines.p[a.line]; const Line *o = &q->lines.p[b.line]; const float all = long_of(l); const bool end = a.s > all * 0.5f; float s = 0.f, d;
        if (l == o || l->is != ROAD_RAIL || o->is != ROAD_RAIL || (end ? all - a.s : a.s) > 1.f || (b.s < 1.f || b.s > long_of(o) - 1.f)) continue;
        for (; s < all * 0.8f; s += 0.5f) { nearest_on(o, line_at(l, end ? all - s : s), &d); if (d > 1.5f) break; }
        l->trim[end] = s;
    }
}
Why road_plan(Mem *m, const RRoads *said, const Ground *g, uint32_t seed, RoadNet *out) {
    Mem own; Why why = NULL; RoadNet net = {0};
    mem_open(&own);
    Plan q = {.m = &own, .g = g, .land = g->step * (float)(g->n - 1) / 2.f};
    for (size_t i = 0; i < said->n && !why; i++) {
        const RRoad *r = &said->p[i]; Line l = {.said = r, .is = road_kind(r->kind), .of = (uint32_t)i, .seed = seed ^ folded(r->seed) ^ ((uint32_t)i * 7919), .half = (float)r->width / 2.f, .walk = (float)r->walk, .plots = (float)r->plots, .high = (float)r->high};
        if (l.is >= ROAD_KINDS) { why = "a road of a kind there is not"; break; }
        for (size_t b = 0; b < ROAD_BRIDGES; b++) if (IS(r->bridge, road_bridges[b])) l.bridge = (RoadBridge)b;
        for (size_t k = 0; k < r->at.n; k++) if (!l.raw.n || hypot(r->at.p[k].c[0] - LAST(l.raw).c[0], r->at.p[k].c[1] - LAST(l.raw).c[1]) > 0.05) PUSH(&own, l.raw, r->at.p[k]);
        if ((why = inside(&q, &l))) break;
        if (!road_line(l.is) && r->width < (double)g->step * 1.6) { why = wild_why(&own, "a %s %s metres wide is too narrow for land with a height each %.2f metres: res=%zu or more, a smaller land, or a wider one", road_kinds[l.is].name, wild_shown(&own, r->width), (double)g->step, many_of(ceil((double)q.land * 2. * 1.6 / r->width)) + 1); break; }
        if (l.is == ROAD_SQUARE) { if (l.raw.n != 1) { why = "a square is at one place"; break; } PUSH(&own, l.p, uv2((float)l.raw.p[0].c[0], (float)l.raw.p[0].c[1])); PUSH(&own, l.p, l.p.p[0]); l.step = 1.f; PUSH(&own, q.lines, l); continue; }
        if (l.raw.n < 2) { why = wild_why(&own, "a %s goes through two places or more", road_kinds[l.is].name); break; }
        l.closed = l.raw.n > 3 && hypot(l.raw.p[0].c[0] - LAST(l.raw).c[0], l.raw.p[0].c[1] - LAST(l.raw).c[1]) < 0.5;
        if (r->find) l.raw = found(&q, &l);
        if (l.is == ROAD_RAIL && !l.closed) branched(&q, &l);
        curved(&q, &l);
        if (long_of(&l) < 1.f) { why = wild_why(&own, "a %s only %.2f metres long", road_kinds[l.is].name, (double)long_of(&l)); break; }
        PUSH(&own, q.lines, l);
    }
    if (!why) {
        joined(&q);
        trimmed(&q);
        heights(&q);
        split(&q, &net);
        for (size_t k = 0; k < net.knots.n; k++) turned(&own, &net, &net.knots.p[k]);
        for (size_t k = 0; k < net.knots.n; k++) corners(&net, &net.knots.p[k]);
        for (size_t k = 0; k < net.knots.n; k++) { leaned(&net, &net.knots.p[k]); for (size_t i = 0; i < net.knots.p[k].arms.n; i++) eased_into(&net, &net.knots.p[k], net.knots.p[k].arms.p[i]); }
        for (size_t i = 0; i < net.ways.n; i++) bridged(&own, g, &net.ways.p[i]);
        *out = net;
    }
    MEM_KEEP(m, &own, MEM_ROOT(*out), MEM_ROOT(why));
    return why;
}
Why road_lay(Mem *m, Ground *g, const RRoads *said, uint32_t seed) {
    RRoads all = {0}; Why why = road_towns(m, said, g, &all);
    if (!why) why = road_plan(m, &all, g, seed, &g->roads);
    if (!why) road_bed(g, &g->roads, seed);
    return why;
}
