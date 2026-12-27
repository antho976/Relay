// The upper: one sheet of leather over the last, in rows that go right round it, from the sole to the top. Pieces sewn on it (a toe cap, a counter,
// the facings of its laces) are parts of the same sheet that stand higher, with an edge: nothing lies hidden under them. A line to sew along is found
// on the finished sheet. The C of src/rig/shoe/sheet.rs.
#include "shoe/in.h"

static V3 stands(const Pt *p) { return add(p->p, mul(p->n, p->h)); }
static Pt mixed(const Pt *a, const Pt *b, float t) { return (Pt){lerp(a->p, b->p, t), unit(lerp(a->n, b->n, t)), a->h + (b->h - a->h) * t}; }
float shoe_top_at(const Top *t, float c) {
    c = withinf(c, 0.f, 1.f);
    return t->back + (t->front - t->back) * ease(c) - t->dip * powf(4.f * c * (1.f - c), 1.3f);
}

// ---- the sheet
/// One of its rows: through a place in front and one behind; `s` how far up the foot it is, `q` how far up the leg, below 0 on the foot.
typedef struct { V3 a, b; float s, q; } Plan;
LIST(Plan, Plans);
typedef struct { const Last *l; Top top; float base; bool tall; size_t many; Plans plan; Pts rows; } Rowing;
typedef struct { const Rowing *of; Plan p; float span; } Sweep;
static float swept(const void *of, float y) {
    const Sweep *w = of;
    const Rowing *r = w->of;
    const Plan *p = &w->p;
    const float c = (y - p->b.c[1]) / w->span;
    if (p->q >= 0.f) return r->base + (shoe_top_at(&r->top, c) - r->base) * p->q;
    const float flat = p->b.c[2] + (p->a.c[2] - p->b.c[2]) * withinf(c, -0.05f, 1.1f) - (r->tall ? 0.f : r->top.dip * powf(mostf(4.f * c * (1.f - c), 0.f), 1.3f) * p->s * p->s);
    // Low down it follows the sole, through its own front and back.
    const float from = shoe_seat(r->l, p->b.c[1]), to = shoe_seat(r->l, p->a.c[1]);
    return flat + (shoe_seat(r->l, y) - from - (to - from) * withinf(c, 0.f, 1.f)) * (1.f - ease(p->s / 0.16f));
}
enum { FINE = 72 };
/// The ring round the last on a sheet of heights: from the front, by the outer side, to the back and round again.
static void ring(const Last *l, V3 front, V3 back, const High *high, size_t many, V3 *o) {
    const V3 mid = lerp(front, back, 0.5f);
    const float a = atan2f(front.c[0] - mid.c[0], front.c[1] - mid.c[1]), b = atan2f(back.c[0] - mid.c[0], back.c[1] - mid.c[1]), k = l->foot.k;
    for (int e = 0; e < 2; e++) {
        // From the front round to the back by this side.
        const float way = e ? -1.f : 1.f;
        float turn = (b - a) * way;
        while (turn <= 0.f) turn += TAU_;
        V3 out[FINE + 1];
        out[0] = front;
        for (int i = 1; i < FINE; i++) {
            // A long foot's ends are far off: more of the rays go there.
            const float s = (float)i / (float)FINE;
            const float r = s + 0.105f * sinf(s * TAU_) * leastf(len(sub(front, back)) / (0.2f * k), 1.f);
            const float q = a + turn * withinf(r, 0.f, 1.f) * way;
            out[i] = shoe_meet(l, mid, v3(sinf(q), cosf(q), 0.f), high, shoe_foot_reach(&l->foot, mid.c[2], 0.19f));
        }
        out[FINE] = back;
        // Even along itself, closer where it turns.
        float far[FINE + 1] = {0.f};
        for (int i = 1; i <= FINE; i++) {
            const V3 d = sub(out[i], out[i - 1]);
            float bend = 0.f;
            if (i < FINE) { const V3 f = sub(out[i + 1], out[i]); const float x = len(d), y = len(f); if (x * y > 1e-12f) bend = acosf(withinf(dot(d, f) / (x * y), -1.f, 1.f)); }
            far[i] = far[i - 1] + len(d) + 0.016f * k * bend;
        }
        // The second side, but for its ends, backwards after the first.
        for (size_t i = 0; i <= many / 2; i++) {
            const float want = far[FINE] * (float)i / (float)(many / 2);
            const size_t j = between(PARTED((size_t)FINE + 1, x, SPOT(far, x) < want), 1, FINE);
            const V3 p = lerp(SPOT(out, j - 1), SPOT(out, j), (want - SPOT(far, j - 1)) / mostf(SPOT(far, j) - SPOT(far, j - 1), 1e-9f));
            if (!e) o[i] = p;
            else if (i > 0 && i < many / 2) o[many - i] = p;
        }
    }
}
static void row_some(void *of, size_t from, size_t to) {
    const Rowing *r = of;
    Mem own;
    mem_open(&own);
    V3s at = {0};
    SIZED(&own, at, r->many);
    for (size_t i = from; i < to; i++) {
        const Plan *p = &AT(r->plan, i);
        const Sweep w = {r, *p, mostf(p->a.c[1] - p->b.c[1], 1e-4f)};
        ring(r->l, p->a, p->b, &(High){&w, swept}, r->many, at.p);
        for (size_t j = 0; j < r->many; j++) {
            const V3 was = AT(at, j);
            FittedSpot on = shoe_on(r->l, was);
            if (p->s == 0.f) on.at.c[2] = was.c[2];
            AT(r->rows, i * r->many + j) = (Pt){on.at, on.out, 0.f};
        }
    }
    mem_close(&own);
}
Sheet shoe_sheet(Mem *m, const Last *l, Top top, float fine, unsigned threads) {
    const Foot *f = &l->foot;
    const float k = f->k;
    // Up to here its rows tilt with the foot; above they go level round the leg.
    const float base = f->ankle.c[2] + 0.046f * k;
    const bool tall = leastf(top.front, top.back) > base + 0.008f * k;
    const float end_f = tall ? base : top.front, end_b = tall ? base : top.back;
    Mem own;
    mem_open(&own);
    const V3s front = shoe_profile(&own, l, false, end_f), back = shoe_profile(&own, l, true, end_b);
    Floats far = {0};
    PUSH(&own, far, 0.f);
    for (size_t i = 1; i < front.n; i++) { const float x = AT(far, i - 1) + len(sub(AT(front, i), AT(front, i - 1))); PUSH(&own, far, x); }
    const float whole_ = AT(far, far.n - 1);
    const size_t low = between(place((double)ceilf(whole_ / (fine * 1.75f))), 8, 60), many = (between(place((double)roundf(0.62f * k / fine)), 24, 160) + 3) / 4 * 4;
    Rowing r = {.l = l, .top = top, .base = base, .tall = tall, .many = many};
    const float z0 = AT(back, 0).c[2];
    float was = z0;
    for (size_t i = 0; i <= low; i++) {
        const float s = (float)i / (float)low;
        const size_t j = between(PARTED(far.n, x, AT(far, x) < s * whole_), 1, far.n - 1);
        const V3 p = lerp(AT(front, j - 1), AT(front, j), (s * whole_ - AT(far, j - 1)) / mostf(AT(far, j) - AT(far, j - 1), 1e-9f));
        // How steeply the front goes up there, on the way back.
        const V3 c = AT(front, j < 4 ? 0 : j - 4), d = AT(front, least_of(j + 3, front.n - 1));
        const float slope = (d.c[2] - c.c[2]) / mostf(fabsf(c.c[1] - d.c[1]), 1e-4f);
        // Never flatter against the toes than half their own slope, or a row would cut in and out of them.
        const float want = z0 + (end_b - z0) * powf(s, 0.8f);
        const float z = leastf(mostf(leastf(want, p.c[2] + 0.55f * mostf(slope, 0.f) * (p.c[1] - AT(back, 0).c[1])), was + 0.0002f * k), end_b);
        was = z;
        const float at = i == low ? end_b : z;
        const size_t q = between(PARTED(back.n, x, AT(back, x).c[2] < at), 1, back.n - 1);
        const V3 a = AT(back, q - 1), b = AT(back, q);
        PUSH(&own, r.plan, (Plan){p, lerp(a, b, withinf((at - a.c[2]) / mostf(b.c[2] - a.c[2], 1e-6f), 0.f, 1.f)), s, -1.f});
    }
    if (tall) {
        const float up = (top.front + top.back) / 2.f - base, ankle = leastf(up, 0.11f * k);
        // Closer together over the ankle, where it bends and folds.
        const size_t more = most_of(place((double)ceilf(ankle / (fine * 0.85f) + mostf(up - 0.11f * k, 0.f) / (fine * 1.9f))), 2), near = place((double)ceilf(ankle / (fine * 0.85f)));
        for (size_t i = 1; i <= more; i++) {
            float q;
            if (i <= near) q = (float)i * (ankle / (float)near) / up;
            else { const float a = 0.11f * k / up; q = a + (1.f - a) * (float)(i - near) / (float)(more - near); }
            const float zf = base + (shoe_top_at(&top, 1.f) - base) * q, zb = base + (shoe_top_at(&top, 0.f) - base) * q;
            PUSH(&own, r.plan, (Plan){shoe_meet(l, shoe_foot_axis(f, zf), v3(0.f, 1.f, 0.f), NULL, shoe_foot_reach(f, zf, 0.16f)), shoe_meet(l, shoe_foot_axis(f, zb), v3(0.f, -1.f, 0.f), NULL, shoe_foot_reach(f, zb, 0.16f)), 1.f, q});
        }
    }
    const size_t n = r.plan.n;
    Sheet out = {0};
    SIZED(m, out.pts, n * many);
    r.rows = out.pts;
    share(n, 1, threads, row_some, &r);
    for (size_t j = 0; j + 1 < n; j++) for (size_t i = 0; i < many; i++) {
        const uint32_t a = (uint32_t)(j * many + i), b = (uint32_t)(j * many + (i + 1) % many), c = a + (uint32_t)many, d = b + (uint32_t)many;
        const bool cut = len(sub(AT(out.pts, a).p, AT(out.pts, d).p)) <= len(sub(AT(out.pts, b).p, AT(out.pts, c).p));
        // Round by the outer side from the front, up a row: seen from outside that goes to the left.
        PUSH(m, out.tris, cut ? ((Tri){{a, d, b}}) : ((Tri){{a, c, b}}));
        PUSH(m, out.tris, cut ? ((Tri){{a, c, d}}) : ((Tri){{b, c, d}}));
    }
    SIZED(m, out.of, out.tris.n);
    FILL(out.of, FIT_UPPER);
    for (uint32_t i = 0; i < many; i++) { PUSH(m, out.foot, i); PUSH(m, out.top, i + (uint32_t)((n - 1) * many)); }
    mem_close(&own);
    return out;
}

// ---- lines on it
static void quad(Mem *m, Sheet *s, uint32_t a, uint32_t b, uint32_t c, uint32_t d, FittedOf of) {
    const bool cut = len(sub(AT(s->pts, a).p, AT(s->pts, c).p)) <= len(sub(AT(s->pts, b).p, AT(s->pts, d).p));
    PUSH(m, s->tris, cut ? ((Tri){{a, b, c}}) : ((Tri){{a, b, d}}));
    PUSH(m, s->tris, cut ? ((Tri){{a, c, d}}) : ((Tri){{b, c, d}}));
    PUSH(m, s->of, of);
    PUSH(m, s->of, of);
}
/// Splits it along the line where `g` is `at`, its points near that line moved onto it; how far each point is from it, in `own`.
static Floats split(Mem *m, Mem *own, Sheet *s, const Last *l, Side g, float at) {
    Floats d = {0};
    for (size_t i = 0; i < s->pts.n; i++) { const float x = g.at(g.of, AT(s->pts, i).p) - at; PUSH(own, d, x); }
    const size_t many = s->pts.n;
    Map3 sides = {0}, twins = {0}, made = {0};
    for (size_t t = 0; t < s->tris.n; t++) for (int k = 0; k < 3; k++) map_set(own, &sides, AT(s->tris, t).v[k], AT(s->tris, t).v[(k + 1) % 3], 0, 0);
    // Points on an edge stay on it, and those that are held.
    Flags fixed = {0};
    SIZED(own, fixed, many);
    for (size_t v = 0; v < many && v < s->held.n; v++) AT(fixed, v) = AT(s->held, v);
    // Nor one that has a wall over it, or the wall would lean.
    for (size_t v = 0; v < many; v++) { const V3 p = AT(s->pts, v).p; const uint32_t n = map_get3(&twins, p); map_set3(own, &twins, p, n == UINT32_MAX ? 1 : n + 1); }
    V2s near = {0};
    Ids to = {0};
    SIZED(own, near, many);
    SIZED(own, to, many);
    for (size_t v = 0; v < many; v++) AT(near, v).c[0] = 1.f;
    for (size_t t = 0; t < s->tris.n; t++) for (int k = 0; k < 3; k++) {
        const uint32_t e[2] = {AT(s->tris, t).v[k], AT(s->tris, t).v[(k + 1) % 3]};
        if (map_get(&sides, e[1], e[0], 0) == UINT32_MAX) AT(fixed, e[0]) = AT(fixed, e[1]) = true;
        const float x = AT(d, e[0]), y = AT(d, e[1]);
        if (x * y >= 0.f) continue;
        const float u = x / (x - y);
        // Of two as near the one with the smaller number, so that the same comes of any order.
        V2 *n = &AT(near, e[0]);
        if (u < n->c[0] || (u == n->c[0] && e[1] < AT(to, e[0]))) { n->c[0] = u; AT(to, e[0]) = e[1]; }
    }
    Pts was = {0};
    SIZED(own, was, many);
    copy(was.p, s->pts.p, many * sizeof(Pt));
    for (size_t v = 0; v < many; v++) {
        const float u = AT(near, v).c[0];
        if (u > 0.28f || AT(fixed, v) || map_get3(&twins, AT(was, v).p) > 1) continue;
        const FittedSpot on = shoe_on(l, mixed(&AT(was, v), &AT(was, AT(to, v)), u).p);
        AT(s->pts, v) = (Pt){on.at, on.out, AT(was, v).h};
        AT(d, v) = 0.f;
    }
    const Tris tris = s->tris;
    const FittedOfs of = s->of;
    s->tris = (Tris){0};
    s->of = (FittedOfs){0};
    for (size_t t = 0; t < tris.n; t++) {
        const uint32_t *v = AT(tris, t).v;
        const FittedOf o = AT(of, t);
        uint32_t poly[6], turned[6];
        size_t n = 0, cut = 0;
        for (int k = 0; k < 3; k++) {
            const uint32_t a = v[k], b = v[(k + 1) % 3];
            SPOT(poly, n) = a;
            n++;
            if (AT(d, a) * AT(d, b) >= 0.f) continue;
            const uint32_t lo = a < b ? a : b, hi = a < b ? b : a;
            uint32_t w = map_get(&made, lo, hi, 0);
            if (w == UINT32_MAX) {
                const float x = AT(d, lo), y = AT(d, hi);
                const Pt p = mixed(&AT(s->pts, lo), &AT(s->pts, hi), x / (x - y));
                w = (uint32_t)s->pts.n;
                PUSH(m, s->pts, p);
                PUSH(own, d, 0.f);
                map_set(own, &made, lo, hi, 0, w);
            }
            SPOT(poly, n) = w;
            n++;
            cut++;
        }
        if (!cut) { PUSH(m, s->tris, AT(tris, t)); PUSH(m, s->of, o); continue; }
        // From a point on the line, so that no triangle lies across it.
        size_t first = 0;
        while (first < n && AT(d, SPOT(poly, first)) != 0.f) first++;
        if (first == n) first = 0;
        for (size_t i = 0; i < n; i++) turned[i] = SPOT(poly, (i + first) % n);
        if (n == 5) {
            // Two cuts: the corner between them, and the rest as two, by the shorter way.
            size_t other = 1;
            while (other < 5 && AT(d, turned[other]) != 0.f) other++;
            if (other == 5) other = 2;
            // The first's own is said after those of the two, as they all are of one.
            if (other == 2) { PUSH(m, s->tris, ((Tri){{turned[0], turned[1], turned[2]}})); quad(m, s, turned[0], turned[2], turned[3], turned[4], o); }
            else { PUSH(m, s->tris, ((Tri){{turned[0], turned[3], turned[4]}})); quad(m, s, turned[0], turned[1], turned[2], turned[3], o); }
            PUSH(m, s->of, o);
        } else for (size_t i = 2; i < n; i++) { PUSH(m, s->tris, ((Tri){{turned[0], turned[i - 1], turned[i]}})); PUSH(m, s->of, o); }
    }
    return d;
}
void shoe_sheet_hold(Mem *m, Sheet *s, const Last *l, Side g) {
    Mem own;
    mem_open(&own);
    s->held = (Flags){0};
    const Floats d = split(m, &own, s, l, g, 0.f);
    for (size_t i = 0; i < d.n; i++) PUSH(m, s->held, AT(d, i) == 0.f);
    mem_close(&own);
}
static int by_edge(const void *a, const void *b) {
    const Edge *x = a, *y = b;
    if (x->v[0] != y->v[0]) return x->v[0] < y->v[0] ? -1 : 1;
    return x->v[1] < y->v[1] ? -1 : x->v[1] > y->v[1];
}
static bool is_side(const Map3 *whose, uint32_t a, uint32_t b) { return map_get(whose, a, b, 0) != UINT32_MAX || map_get(whose, b, a, 0) != UINT32_MAX; }
void shoe_sheet_piece(Mem *m, Sheet *s, const Last *l, Side g, float thick, const FittedOf *of) {
    Mem own;
    mem_open(&own);
    const Floats d = split(m, &own, s, l, g, 0.f);
    Flags on = {0}, low = {0};
    bool some = false, others = false;
    for (size_t t = 0; t < s->tris.n; t++) {
        float far = 0.f;
        for (int k = 0; k < 3; k++) { const float x = AT(d, AT(s->tris, t).v[k]); if (fabsf(x) > fabsf(far)) far = x; }
        PUSH(&own, on, far > 0.f);
        if (far > 0.f) some = true; else others = true;
    }
    if (!some || !others) {
        if (some) for (size_t i = 0; i < s->pts.n; i++) AT(s->pts, i).h += thick;
        mem_close(&own);
        return;
    }
    // The line between the two: its points are there twice.
    const size_t many = s->pts.n;
    SIZED(&own, low, many);
    Ids up = {0};
    SIZED(&own, up, many);
    FILL(up, UINT32_MAX);
    Map3 whose = {0};
    for (size_t t = 0; t < on.n; t++) for (int k = 0; k < 3; k++) {
        const uint32_t *v = AT(s->tris, t).v;
        if (!AT(on, t)) AT(low, v[k]) = true;
        map_set(&own, &whose, v[k], v[(k + 1) % 3], 0, AT(on, t));
    }
    Edges line = {0};
    for (size_t i = 0; i < whose.slots.n; i++) { const MapSlot *e = &AT(whose.slots, i); if (e->v == 1 && map_get(&whose, e->k[1], e->k[0], 0) == 0) PUSH(&own, line, ((Edge){{e->k[0], e->k[1]}})); }
    if (line.n) qsort(line.p, line.n, sizeof(Edge), by_edge);
    for (size_t t = 0; t < on.n; t++) {
        if (!AT(on, t)) continue;
        for (int k = 0; k < 3; k++) {
            const uint32_t v = AT(s->tris, t).v[k];
            if (AT(up, v) == UINT32_MAX) {
                Pt p = AT(s->pts, v);
                p.h += thick;
                if (AT(low, v)) { AT(up, v) = (uint32_t)s->pts.n; PUSH(m, s->pts, p); } else { AT(s->pts, v) = p; AT(up, v) = v; }
            }
            AT(s->tris, t).v[k] = AT(up, v);
        }
        if (of) AT(s->of, t) = *of;
    }
    const FittedOf mine = of ? *of : FIT_UPPER;
    for (size_t i = 0; i < line.n; i++) {
        const uint32_t a = AT(line, i).v[0], b = AT(line, i).v[1], c = AT(up, a), e = AT(up, b);
        PUSH(m, s->tris, ((Tri){{a, b, c}}));
        PUSH(m, s->tris, ((Tri){{b, e, c}}));
        PUSH(m, s->of, mine);
        PUSH(m, s->of, mine);
    }
    for (int z = 0; z < 2; z++) {
        // The edges go up the step and down it again.
        Ids *edge = z ? &s->top : &s->foot, to = {0};
        for (size_t i = 0; i < edge->n; i++) {
            const uint32_t a = AT(*edge, i), b = AT(*edge, (i + 1) % edge->n);
            // What was put in between two of its points.
            uint32_t way[3] = {a, b, b};
            int n = 2;
            if (!is_side(&whose, a, b)) for (uint32_t x = 0; x < many; x++) if (AT(d, x) == 0.f && is_side(&whose, a, x) && is_side(&whose, b, x)) { way[1] = x; n = 3; break; }
            for (int w = 0; w + 1 < n; w++) {
                uint32_t high = map_get(&whose, way[w], way[w + 1], 0);
                if (high == UINT32_MAX) high = map_get(&whose, way[w + 1], way[w], 0);
                for (int e = 0; e < 2; e++) { const uint32_t v = high == 1 ? AT(up, way[w + e]) : way[w + e]; if (!to.n || AT(to, to.n - 1) != v) PUSH(m, to, v); }
            }
        }
        if (to.n > 1 && AT(to, 0) == AT(to, to.n - 1)) to.n--;
        *edge = to;
    }
    mem_close(&own);
}

/// A side of the sheet that a line crosses, and the ones it goes on to from there.
typedef struct { uint32_t a, b; Ids next; bool seen; } Cross;
LIST(Cross, Crosses);
typedef struct { size_t n; uint32_t a, b, at; } CrossKey;
LIST(CrossKey, CrossKeys);
static int by_ends(const void *p, const void *q) {
    const CrossKey *x = p, *y = q;
    if (x->n != y->n) return x->n < y->n ? -1 : 1;
    if (x->a != y->a) return x->a < y->a ? -1 : 1;
    return x->b < y->b ? -1 : x->b > y->b;
}
static uint32_t crossing(Mem *m, Map3 *by, Crosses *all, Edge e) {
    uint32_t i = map_get(by, e.v[0], e.v[1], 0);
    if (i != UINT32_MAX) return i;
    i = (uint32_t)all->n;
    PUSH(m, *all, (Cross){.a = e.v[0], .b = e.v[1]});
    map_set(m, by, e.v[0], e.v[1], 0, i);
    return i;
}
SpotsList shoe_sheet_line(Mem *m, const Sheet *s, Side g, float at) {
    Mem own;
    mem_open(&own);
    Floats d = {0};
    for (size_t i = 0; i < s->pts.n; i++) { const float x = g.at(g.of, AT(s->pts, i).p) - at; PUSH(&own, d, x == 0.f ? 1e-9f : x); }
    Map3 by = {0};
    Crosses all = {0};
    for (size_t t = 0; t < s->tris.n; t++) {
        Edge cut[3];
        size_t n = 0;
        for (int k = 0; k < 3; k++) {
            const uint32_t a = AT(s->tris, t).v[k], b = AT(s->tris, t).v[(k + 1) % 3];
            if (AT(d, a) * AT(d, b) < 0.f) { SPOT(cut, n) = a < b ? (Edge){{a, b}} : (Edge){{b, a}}; n++; }
        }
        if (n != 2) continue;
        const uint32_t x = crossing(&own, &by, &all, cut[0]), y = crossing(&own, &by, &all, cut[1]);
        PUSH(&own, AT(all, x).next, y);
        PUSH(&own, AT(all, y).next, x);
    }
    // Ends first, then rings.
    CrossKeys keys = {0};
    for (uint32_t i = 0; i < all.n; i++) PUSH(&own, keys, (CrossKey){AT(all, i).next.n, AT(all, i).a, AT(all, i).b, i});
    if (keys.n) qsort(keys.p, keys.n, sizeof(CrossKey), by_ends);
    SpotsList out = {0};
#define PLACE(i) ({ const Cross *c_ = &AT(all, i); const float x_ = AT(d, c_->a), y_ = AT(d, c_->b); const Pt p_ = mixed(&AT(s->pts, c_->a), &AT(s->pts, c_->b), x_ / (x_ - y_)); (FittedSpot){stands(&p_), p_.n}; })
    for (size_t k = 0; k < keys.n; k++) {
        const uint32_t first = AT(keys, k).at;
        if (AT(all, first).seen) continue;
        AT(all, first).seen = true;
        FittedSpots way = {0};
        PUSH(m, way, PLACE(first));
        uint32_t on = first;
        for (;;) {
            const Ids next = AT(all, on).next;
            size_t i = 0;
            while (i < next.n && AT(all, AT(next, i)).seen) i++;
            if (i == next.n) break;
            on = AT(next, i);
            AT(all, on).seen = true;
            PUSH(m, way, PLACE(on));
        }
        bool round_ = false;
        const Ids next = AT(all, on).next;
        for (size_t i = 0; i < next.n; i++) round_ |= AT(next, i) == first;
        if (round_ && way.n > 3) { const FittedSpot p = AT(way, 0); PUSH(m, way, p); }
        if (way.n > 2) PUSH(m, out, way);
    }
    mem_close(&own);
    return out;
}

/// The whole of it onto a shoe, with a rolled top edge `thick` deep and a lining that goes `deep` down and shuts there.
void shoe_sheet_onto(Mem *m, const Sheet *s, const Last *l, FittedBits *o, float thick, float deep, FittedOf edge, FittedOf lining) {
    const uint32_t first = (uint32_t)o->at.n;
    for (size_t i = 0; i < s->pts.n; i++) fitted_point(m, o, stands(&AT(s->pts, i)), AT(s->pts, i).p, 0.f);
    for (size_t t = 0; t < s->tris.n; t++) { const uint32_t *v = AT(s->tris, t).v; fitted_tri(m, o, (Tri){{v[0] + first, v[1] + first, v[2] + first}}, AT(s->of, t), false); }
    // ---- over the edge and down inside
    static const float RISE[4] = {0.34f, 0.5f, 0.34f, -0.2f}, INN[4] = {0.10f, 0.48f, 0.88f, 1.0f};
    const size_t n = s->top.n;
    const float step = deep / 3.f;
    Mem own;
    mem_open(&own);
    Ids above = {0}, row = {0};
    SIZED(&own, above, n);
    SIZED(&own, row, n);
    for (size_t i = 0; i < n; i++) AT(above, i) = AT(s->top, i) + first;
    for (int j = 0; j < 7; j++) {
        for (size_t i = 0; i < n; i++) {
            const Pt *p = &AT(s->pts, AT(s->top, i));
            const V3 up = unit(sub(v3(0.f, 0.f, 1.f), mul(p->n, p->n.c[2])));
            if (j < 4) { AT(row, i) = fitted_point(m, o, add(add(p->p, mul(up, RISE[j] * thick)), mul(p->n, p->h - (p->h + thick) * INN[j])), p->p, 0.f); continue; }
            const FittedSpot on = shoe_on(l, add(p->p, mul(up, -step * (float)(j - 3))));
            AT(row, i) = fitted_point(m, o, sub(on.at, mul(on.out, thick)), on.at, 0.f);
        }
        for (size_t i = 0; i < n; i++) {
            const uint32_t a = AT(above, i), b = AT(above, (i + 1) % n), c = AT(row, i), d = AT(row, (i + 1) % n);
            fitted_tri(m, o, (Tri){{a, d, b}}, j < 3 ? edge : lining, j >= 3);
            fitted_tri(m, o, (Tri){{a, c, d}}, j < 3 ? edge : lining, j >= 3);
        }
        const Ids spare = above;
        above = row;
        row = spare;
    }
    // It is shut down there: from above one sees leather and never through it.
    V3 mid = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < n; i++) mid = add(mid, AT(o->at, AT(above, i)));
    mid = mul(mid, 1.f / (float)n);
    const uint32_t c = fitted_point(m, o, mid, mid, 0.f);
    for (size_t i = 0; i < n; i++) fitted_tri(m, o, (Tri){{AT(above, i), c, AT(above, (i + 1) % n)}}, lining, true);
    mem_close(&own);
}
