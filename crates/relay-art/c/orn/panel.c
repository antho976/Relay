#include <float.h>
#include "orn/in.h"

/// How large a hole is that is none of a panel's edges, metres.
#define HOLE 0.014f

typedef struct { V2 lo, hi; } Hole;
LIST(Hole, Holes);
typedef struct { float d; uint32_t s; } Nearest;     // how far the nearest piece of edge is, and which
LIST(Nearest, Nearests);

/// Two triangles' corners that are one point have one number.
static uint32_t point_at(Mem *m, Table *points, V2 p) {
    bool made;
    return *table_at(m, points, (uint64_t)whole((double)roundf(p.c[0] / 2e-5f)), (uint64_t)whole((double)roundf(p.c[1] / 2e-5f)), (uint32_t)points->many, &made);
}
static uint64_t pair(uint32_t i, uint32_t j) { return i < j ? (uint64_t)i << 32 | j : (uint64_t)j << 32 | i; }

static bool hole_has(Hole h, V2 p) {
    for (int k = 0; k < 2; k++) if (!(p.c[k] >= h.lo.c[k] - 1e-5f && p.c[k] <= h.hi.c[k] + 1e-5f)) return false;
    return true;
}
static uint32_t root(Ids up, uint32_t x) { while (AT(up, x) != x) { up.p[x] = AT(up, up.p[x]); x = up.p[x]; } return x; }

/// Where the small holes of a panel are: edges that hang together and go no further than a hole does.
static Holes small_holes(Mem *m, Sides rim, V2 size) {
    Holes out = {0};
    if (leastf(size.c[0], size.c[1]) < HOLE * 2.f) return out;
    Table points = {0};
    Ids up = {0}, ends = {0};
    for (size_t i = 0; i < rim.n; i++) {
        uint32_t a = point_at(m, &points, rim.p[i].a), b = point_at(m, &points, rim.p[i].b);
        while (up.n < points.many) PUSH(m, up, (uint32_t)up.n);
        uint32_t x = root(up, a), y = root(up, b);
        AT(up, x) = y;
        PUSH(m, ends, a);
    }
    Holes all = {0};
    SIZED(m, all, up.n);
    FILL(all, ((Hole){v2(FLT_MAX, FLT_MAX), v2(-FLT_MAX, -FLT_MAX)}));
    for (size_t i = 0; i < rim.n; i++) {
        Hole *h = &AT(all, root(up, AT(ends, i)));
        V2 p[2] = {rim.p[i].a, rim.p[i].b};
        for (int e = 0; e < 2; e++) for (int k = 0; k < 2; k++) { h->lo.c[k] = leastf(h->lo.c[k], p[e].c[k]); h->hi.c[k] = mostf(h->hi.c[k], p[e].c[k]); }
    }
    for (size_t i = 0; i < all.n; i++) {
        Hole h = all.p[i];
        float x = h.hi.c[0] - h.lo.c[0], y = h.hi.c[1] - h.lo.c[1];
        if (AT(up, i) == i && x < HOLE && y < HOLE && (x > 4e-4f || y > 4e-4f)) PUSH(m, out, h);
    }
    return out;
}

typedef struct { V2 from; float cell; } Grid;
static V2 grid_place(const Grid *g, size_t x, size_t y) { return add2(g->from, v2((float)x * g->cell, (float)y * g->cell)); }
static float away(const Side *rim, V2 p) {
    V2 e = sub2(rim->b, rim->a);
    float t = withinf(dot2(sub2(p, rim->a), e) / mostf(dot2(e, e), 1e-14f), 0.f, 1.f);
    return len2(sub2(p, add2(rim->a, mul2(e, t))));
}

/// The nearest of these pieces of edge to each place, and how far it is: handed on from place to place.
static Nearests nearest(Mem *m, V2 lo, V2 hi, float cell, const size_t n[2], Sides rim) {
    Grid g = {sub2(lo, v2(cell * 2.f, cell * 2.f)), cell};
    Nearests out = {0};
    size_t w = n[0], h = n[1];
    SIZED(m, out, w * h);
    FILL(out, ((Nearest){FLT_MAX, UINT32_MAX}));
    for (size_t s = 0; s < rim.n; s++) {
        V2 a = rim.p[s].a, b = rim.p[s].b;
        if (mostf(a.c[0], b.c[0]) < g.from.c[0] || leastf(a.c[0], b.c[0]) > hi.c[0] + cell * 3.f) continue;
        size_t steps = at_f(mostf(ceilf(len2(sub2(b, a)) / cell), 1.f));
        for (size_t k = 0; k <= steps; k++) {
            V2 p = mul2(sub2(lerp2(a, b, (float)k / (float)steps), g.from), 1.f / cell);
            if (p.c[0] < 0.f || p.c[1] < 0.f) continue;
            for (size_t c = 0; c < 4; c++) {
                size_t x = least_n(at_f(p.c[0]) + (c & 1), w - 1), y = least_n(at_f(p.c[1]) + (c >> 1), h - 1);
                float d = away(&rim.p[s], grid_place(&g, x, y));
                if (d < AT(out, y * w + x).d) AT(out, y * w + x) = (Nearest){d, (uint32_t)s};
            }
        }
    }
    static const int way[8][2] = {{-1, 0}, {-1, -1}, {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}};
    Nearest *near = SPAN(out, 0, w * h);
    for (int pass = 0; pass < 4; pass++) for (size_t j = 0; j < h; j++) for (size_t i = 0; i < w; i++) {
        size_t x = pass & 1 ? w - 1 - i : i, y = pass & 1 ? h - 1 - j : j;
        V2 p = grid_place(&g, x, y);
        Nearest own = near[y * w + x];
        for (int k = 0; k < 8; k++) {
            int64_t a = (int64_t)x + way[k][0], b = (int64_t)y + way[k][1];
            if (a < 0 || b < 0 || a >= (int64_t)w || b >= (int64_t)h) continue;
            uint32_t s = near[(size_t)b * w + (size_t)a].s;
            if (s == UINT32_MAX || s == own.s) continue;
            float d = away(&AT(rim, s), p);
            if (d < own.d) own = (Nearest){d, s};
        }
        near[y * w + x] = own;
    }
    return out;
}

float panel_deep(const Panel *p, V2 at) {
    float x = (at.c[0] - (p->lo.c[0] - p->cell * 2.f)) / p->cell, y = (at.c[1] - (p->lo.c[1] - p->cell * 2.f)) / p->cell;
    if (!(x >= 0.f && y >= 0.f && x < (float)(p->n[0] - 1) && y < (float)(p->n[1] - 1))) return -1e3f;
    size_t i = (size_t)x, j = (size_t)y, w = p->n[0];
    float fx = x - (float)i, fy = y - (float)j;
    const float *a = SPAN(p->deep, j * w + i, 2), *b = SPAN(p->deep, (j + 1) * w + i, 2);
    return (a[0] * (1.f - fx) + a[1] * fx) * (1.f - fy) + (b[0] * (1.f - fx) + b[1] * fx) * fy;
}

/// From its edge's pieces and which places are on it.
static Panel edged(Mem *mem, Mem *own, V2 lo, V2 hi, float cell, const size_t n[2], Sides rim, Flags on, bool ring) {
    V2 size = sub2(hi, lo);
    Panel p = {.lo = lo, .hi = hi, .cell = cell, .n = {n[0], n[1]}, .ring = ring};
    Nearests near = nearest(own, lo, hi, cell, n, rim);
    SIZED(mem, p.deep, near.n);
    for (size_t i = 0; i < near.n; i++) { float d = leastf(near.p[i].d, size.c[0] + size.c[1]); p.deep.p[i] = AT(on, i) ? d : -d; }
    // Turned over, does it still lie on itself?
    Grid g = {sub2(lo, v2(cell * 2.f, cell * 2.f)), cell};
    float mid = panel_mid(&p);
    size_t step = most_n(n[0] * n[1] / 4000, 1) | 1, odd = 0, all = 0;
    for (size_t i = 0; i < n[0] * n[1]; i += step) {
        V2 q = grid_place(&g, i % n[0], i / n[0]);
        float d = panel_deep(&p, q);
        if (!(d > 0.f)) continue;
        all++;
        if (fabsf(d - panel_deep(&p, v2(2.f * mid - q.c[0], q.c[1]))) > size.c[0] * 0.03f) odd++;
    }
    p.even = all > 0 && odd * 50 < all;
    return p;
}

/// Paints the places a triangle covers.
static void cover(Flags *on, const size_t n[2], const Flat3 *t, V2 from, float cell) {
    V2 g[3];
    for (int k = 0; k < 3; k++) g[k] = mul2(sub2(t->p[k], from), 1.f / cell);
    float area = (g[1].c[0] - g[0].c[0]) * (g[2].c[1] - g[0].c[1]) - (g[1].c[1] - g[0].c[1]) * (g[2].c[0] - g[0].c[0]);
    if (fabsf(area) < 1e-9f) return;
    size_t a[2], b[2];
    for (int k = 0; k < 2; k++) {
        float lo = FLT_MAX, hi = 0.f;
        for (int c = 0; c < 3; c++) { lo = leastf(lo, g[c].c[k]); hi = mostf(hi, g[c].c[k]); }
        a[k] = at_f(mostf(ceilf(lo), 0.f));
        b[k] = least_n(at_f(hi), n[k] - 1);
    }
    for (size_t y = a[1]; y <= b[1]; y++) for (size_t x = a[0]; x <= b[0]; x++) {
        float px = (float)x, py = (float)y;
        bool in = true;
        for (int k = 0; k < 3 && in; k++) {
            V2 q = g[k], r = g[(k + 1) % 3];
            in = ((r.c[0] - q.c[0]) * (py - q.c[1]) - (r.c[1] - q.c[1]) * (px - q.c[0])) / area >= -1e-4f;
        }
        if (in) AT(*on, y * n[0] + x) = 1;
    }
}

/// Up one of a ring's two ends, not across from one to the other.
static bool at_seam(Side s, V2 lo, V2 hi, float wide) {
    float ends[2] = {lo.c[0], hi.c[0]};
    for (int k = 0; k < 2; k++) if (fabsf(s.a.c[0] - ends[k]) < wide * 2e-3f && fabsf(s.b.c[0] - ends[k]) < wide * 2e-3f) return true;
    return false;
}

/// By their first end, then their second: along, then up.
static void sort_sides(Mem *m, Sides *of) {
    Keyeds order = {0}, spare = {0};
    Sides was = {0};
    SIZED(m, order, of->n); SIZED(m, was, of->n);
    copy(was.p, of->p, of->n * sizeof *of->p);
    for (size_t i = 0; i < of->n; i++) order.p[i] = (Keyed){(uint64_t)rising(was.p[i].b.c[0]) << 32 | rising(was.p[i].b.c[1]), (uint32_t)i};
    sort_keyed(m, &order, &spare, 1);
    for (size_t i = 0; i < of->n; i++) { V2 a = AT(was, order.p[i].v).a; order.p[i].key = (uint64_t)rising(a.c[0]) << 32 | rising(a.c[1]); }
    sort_keyed(m, &order, &spare, 1);
    for (size_t i = 0; i < of->n; i++) of->p[i] = AT(was, order.p[i].v);
}

typedef struct { Side s; uint64_t key; uint32_t count; bool sewn; } Rim;
LIST(Rim, Rims);

bool panel_sewn(Mem *mem, Flat3s tris, bool ring, Sides seams, Panel *out) {
    V2 lo = v2(FLT_MAX, FLT_MAX), hi = v2(-FLT_MAX, -FLT_MAX);
    for (size_t t = 0; t < tris.n; t++) for (int c = 0; c < 3; c++) for (int k = 0; k < 2; k++) {
        float x = tris.p[t].p[c].c[k];
        if (!isfinite(x)) return false;
        lo.c[k] = leastf(lo.c[k], x); hi.c[k] = mostf(hi.c[k], x);
    }
    V2 size = sub2(hi, lo);
    if (!tris.n || leastf(size.c[0], size.c[1]) < 1e-4f) return false;
    // Sides that long are no longer finite: nothing has them, and no picture could be made.
    if (!isfinite(size.c[0]) || !isfinite(size.c[1])) return false;
    float cell = mostf(mostf(size.c[0], size.c[1]) / 420.f, 2e-4f);
    Mem own;
    mem_open(&own);
    // Edges one triangle has, by where their ends are.
    Table points = {0}, edges = {0};
    Rims all = {0};
    bool made;
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) {
        V2 a = tris.p[t].p[k], b = tris.p[t].p[(k + 1) % 3];
        uint32_t i = point_at(&own, &points, a), j = point_at(&own, &points, b);
        if (i == j) continue;
        uint32_t e = *table_at(&own, &edges, pair(i, j), 0, (uint32_t)all.n, &made);
        if (made) PUSH(&own, all, (Rim){{a, b}, pair(i, j), 0, false});
        AT(all, e).count++;
    }
    for (size_t s = 0; s < seams.n; s++) {
        uint32_t i = point_at(&own, &points, seams.p[s].a), j = point_at(&own, &points, seams.p[s].b);
        const uint32_t *e = table_find(&edges, pair(i, j), 0);
        if (e) AT(all, *e).sewn = true;
    }
    Sides rim = {0};
    for (size_t e = 0; e < all.n; e++) {
        Rim r = all.p[e];
        if (r.count == 1 && !r.sewn && !(ring && at_seam(r.s, lo, hi, size.c[0]))) PUSH(&own, rim, r.s);
    }
    // A breath of a visor, a rivet's hole, a lace's: no border is drawn round one so small, the drawing goes on over it and is pierced there.
    Holes small = small_holes(&own, rim, size);
    size_t hems = 0;
    for (size_t i = 0; i < rim.n; i++) {
        bool in = false;
        for (size_t h = 0; h < small.n && !in; h++) in = hole_has(small.p[h], rim.p[i].a) && hole_has(small.p[h], rim.p[i].b);
        if (!in) rim.p[hems++] = rim.p[i];
    }
    rim.n = hems;
    V2 from = sub2(lo, v2(cell * 2.f, cell * 2.f));
    size_t n[2];
    for (int k = 0; k < 2; k++) n[k] = at_f(ceilf(size.c[k] / cell)) + 5;
    Flags on = {0};
    SIZED(&own, on, n[0] * n[1]);
    FILL(on, 0);
    for (size_t t = 0; t < tris.n; t++) cover(&on, n, &tris.p[t], from, cell);
    // Past its seam a ring goes on with its other end.
    for (int turn = 0; turn < 2 && ring; turn++) {
        float d = turn ? size.c[0] : -size.c[0], first = lo.c[0] - cell * 4.f, last = hi.c[0] + cell * 4.f;
        for (size_t i = 0; i < hems; i++) {
            Side s = AT(rim, i);
            s.a.c[0] += d; s.b.c[0] += d;
            if (mostf(s.a.c[0], s.b.c[0]) > first && leastf(s.a.c[0], s.b.c[0]) < last) PUSH(&own, rim, s);
        }
        for (size_t t = 0; t < tris.n; t++) {
            Flat3 f = tris.p[t];
            bool near = false;
            for (int c = 0; c < 3; c++) { f.p[c].c[0] += d; near |= f.p[c].c[0] > first && f.p[c].c[0] < last; }
            if (near) cover(&on, n, &f, from, cell);
        }
    }
    sort_sides(&own, &rim);
    for (size_t h = 0; h < small.n; h++) {
        size_t a[2], b[2];
        for (int k = 0; k < 2; k++) {
            a[k] = least_n(at_f(mostf(floorf((small.p[h].lo.c[k] - from.c[k]) / cell), 0.f)), n[k] - 1);
            b[k] = least_n(at_f(mostf(ceilf((small.p[h].hi.c[k] - from.c[k]) / cell), 0.f)), n[k] - 1);
        }
        for (size_t y = a[1]; y <= b[1]; y++) for (size_t x = a[0]; x <= b[0]; x++) AT(on, y * n[0] + x) = 1;
    }
    if (hems > 0 && seams.n) {
        // Past a seam it goes on as far as that is the nearest of its edges.
        Sides both = {0};
        for (size_t i = 0; i < rim.n; i++) PUSH(&own, both, rim.p[i]);
        for (size_t e = 0; e < all.n; e++) if (all.p[e].count == 1 && all.p[e].sewn) PUSH(&own, both, all.p[e].s);
        Nearests near = nearest(&own, lo, hi, cell, n, both);
        for (size_t i = 0; i < near.n; i++) if (near.p[i].s != UINT32_MAX && near.p[i].s >= rim.n) AT(on, i) = 1;
    }
    *out = edged(mem, &own, lo, hi, cell, n, rim, on, ring);
    mem_close(&own);
    return true;
}

bool panel_outline(Mem *mem, Loops loops, Panel *out) {
    V2 lo = v2(FLT_MAX, FLT_MAX), hi = v2(-FLT_MAX, -FLT_MAX);
    for (size_t l = 0; l < loops.n; l++) for (size_t i = 0; i < loops.p[l].n; i++) for (int k = 0; k < 2; k++) {
        float x = loops.p[l].p[i].c[k];
        if (!isfinite(x)) return false;
        lo.c[k] = leastf(lo.c[k], x); hi.c[k] = mostf(hi.c[k], x);
    }
    V2 size = sub2(hi, lo);
    if (!(leastf(size.c[0], size.c[1]) > 1e-4f && isfinite(mostf(size.c[0], size.c[1])))) return false;
    float cell = mostf(mostf(size.c[0], size.c[1]) / 600.f, 2e-4f);
    Mem own;
    mem_open(&own);
    Sides rim = {0};
    for (size_t l = 0; l < loops.n; l++) for (size_t i = 0; i < loops.p[l].n; i++) {
        V2 a = loops.p[l].p[i], b = AT(loops.p[l], (i + 1) % loops.p[l].n);
        if (a.c[0] != b.c[0] || a.c[1] != b.c[1]) PUSH(&own, rim, (Side){a, b});
    }
    V2 from = sub2(lo, v2(cell * 2.f, cell * 2.f));
    size_t n[2];
    for (int k = 0; k < 2; k++) n[k] = at_f(ceilf(size.c[k] / cell)) + 5;
    Flags on = {0};
    SIZED(&own, on, n[0] * n[1]);
    Floats at = {0};
    for (size_t y = 0; y < n[1]; y++) {
        float v = from.c[1] + (float)y * cell;
        at.n = 0;
        for (size_t i = 0; i < rim.n; i++) {
            V2 a = rim.p[i].a, b = rim.p[i].b;
            if ((a.c[1] > v) == (b.c[1] > v)) continue;
            float x = a.c[0] + (b.c[0] - a.c[0]) * (v - a.c[1]) / (b.c[1] - a.c[1]);
            // In its place among those before it: a row crosses few.
            PUSH(&own, at, x);
            size_t j = at.n - 1;
            for (; j && at.p[j - 1] > x; j--) at.p[j] = at.p[j - 1];
            at.p[j] = x;
        }
        size_t past = 0;
        for (size_t x = 0; x < n[0]; x++) {
            float u = from.c[0] + (float)x * cell;
            while (past < at.n && at.p[past] < u) past++;
            AT(on, y * n[0] + x) = past % 2;
        }
    }
    *out = edged(mem, &own, lo, hi, cell, n, rim, on, false);
    mem_close(&own);
    return true;
}

Panel panel_rect(Mem *mem, float w, float h) {
    float x = w / 2.f, y = h / 2.f;
    Flat3 t[2] = {{{v2(-x, -y), v2(x, -y), v2(x, y)}}, {{v2(-x, -y), v2(x, y), v2(-x, y)}}};
    Panel p;
    if (!panel_sewn(mem, (Flat3s){t, 2, 2}, false, (Sides){0}, &p)) give_up("a panel without a size");
    return p;
}
static V2 rim_at(int i, float w, float h) { float a = (float)i / 96.f * ORN_TAU; return v2(cosf(a) * w / 2.f, sinf(a) * h / 2.f); }
Panel panel_round(Mem *mem, float w, float h) {
    Flat3 t[96];
    for (int i = 0; i < 96; i++) t[i] = (Flat3){{v2(0.f, 0.f), rim_at(i, w, h), rim_at(i + 1, w, h)}};
    Panel p;
    if (!panel_sewn(mem, (Flat3s){t, 96, 96}, false, (Sides){0}, &p)) give_up("a panel without a size");
    return p;
}

V2 panel_heart(const Panel *p, float *deep) {
    Grid g = {sub2(p->lo, v2(p->cell * 2.f, p->cell * 2.f)), p->cell};
    float mid = panel_mid(p), across = p->hi.c[0] - p->lo.c[0], tall = p->hi.c[1] - p->lo.c[1], most = 0.f, best = -FLT_MAX;
    V2 at = v2(mid, 0.f);
    for (size_t i = 0; i < p->deep.n; i++) most = mostf(most, p->deep.p[i]);
    for (size_t i = 0; i < p->deep.n; i++) {
        float d = p->deep.p[i];
        if (d < most * 0.96f - p->cell) continue;
        V2 q = grid_place(&g, i % p->n[0], i / p->n[0]);
        float s = -fabsf(q.c[0] - mid) / across * 2.f - fabsf((q.c[1] - p->lo.c[1]) / tall - 0.5f) + d / most * 0.1f;
        if (s > best) { best = s; at = q; }
    }
    if (p->even && fabsf(at.c[0] - mid) < across * 0.02f) at.c[0] = mid;
    if (deep) *deep = mostf(panel_deep(p, at), 0.f);
    return at;
}

// ---- lines along the edge
float line2_long(V2s l, bool shut) {
    float s = -0.f;
    for (size_t i = 1; i < l.n; i++) s += len2(sub2(l.p[i], l.p[i - 1]));
    return s + (shut && l.n > 1 ? len2(sub2(l.p[0], l.p[l.n - 1])) : 0.f);
}

V2s line2_walk(Mem *mem, V2s l, bool shut, size_t n) {
    V2s out = {0};
    if (!l.n) return out;
    float all = line2_long(l, shut), past = 0.f;
    size_t k = l.n, count = shut ? n : n + 1, i = 0;
    SIZED(mem, out, count);
    for (size_t s = 0; s < count; s++) {
        float to = all * (float)s / (float)n;
        for (;; i++) {
            V2 a = AT(l, i % k), b = AT(l, (i + 1) % k);
            float d = len2(sub2(b, a));
            if (past + d >= to || i + 2 >= k + shut) {
                out.p[s] = lerp2(a, b, d > 0.f ? withinf((to - past) / d, 0.f, 1.f) : 0.f);
                break;
            }
            past += d;
        }
    }
    return out;
}

/// The same line with its corners rounded by about `by`.
static V2s eased(Mem *mem, Mem *own, V2s l, bool shut, float by) {
    size_t n = within_n(at_f(roundf(line2_long(l, shut) / (by * 0.5f))), 8, 4000);
    V2s at = line2_walk(mem, l, shut, n), had = {0};
    size_t k = at.n;
    SIZED(own, had, k);
    for (int turn = 0; turn < 6; turn++) {
        copy(had.p, at.p, k * sizeof *at.p);
        for (size_t i = 0; i < k; i++) {
            if (!shut && (i == 0 || i == k - 1)) continue;
            at.p[i] = add2(mul2(had.p[i], 0.5f), mul2(add2(had.p[(i + k - 1) % k], had.p[(i + 1) % k]), 0.25f));
        }
    }
    return at;
}

/// A side of a square: its lower corner, and whether it goes up. As one number they are in order by x, then y, then that.
static size_t side_of(const Panel *p, size_t x, size_t y, bool up) { return (x * p->n[1] + y) * 2 + up; }
static V2 crossed(const Panel *p, V2 from, float d, size_t side) {
    size_t up = side & 1, x = side / 2 / p->n[1], y = side / 2 % p->n[1], w = p->n[0];
    float a = AT(p->deep, y * w + x) - d, b = AT(p->deep, up ? (y + 1) * w + x : y * w + x + 1) - d;
    float t = withinf(a / (a - b), 0.f, 1.f);
    return add2(from, mul2(up ? v2((float)x, (float)y + t) : v2((float)x + t, (float)y), p->cell));
}

Line2s panel_along(Mem *mem, const Panel *p, float d) {
    V2 from = sub2(p->lo, v2(p->cell * 2.f, p->cell * 2.f));
    size_t w = p->n[0], h = p->n[1];
    Mem own;
    mem_open(&own);
    // Where a line goes on from each side it crosses, plus one; which sides are gone to.
    Ids next = {0};
    Flags to = {0};
    SIZED(&own, next, w * h * 2); SIZED(&own, to, w * h * 2);
    FILL(next, 0); FILL(to, 0);
    for (size_t y = 0; y + 1 < h; y++) for (size_t x = 0; x + 1 < w; x++) {
        const float *a = SPAN(p->deep, y * w + x, 2), *b = SPAN(p->deep, (y + 1) * w + x, 2);
        bool c[4] = {a[0] - d > 0.f, a[1] - d > 0.f, b[1] - d > 0.f, b[0] - d > 0.f};
        if (c[0] == c[1] && c[1] == c[2] && c[2] == c[3]) continue;
        size_t sides[4] = {side_of(p, x, y, false), side_of(p, x + 1, y, true), side_of(p, x, y + 1, false), side_of(p, x, y, true)};
        // Inside is kept on the left.
        size_t outs[2], ins[2], no = 0, ni = 0;
        for (int k = 0; k < 4; k++) {
            if (c[k] && !c[(k + 1) % 4]) SPOT(outs, no++) = sides[k];
            if (!c[k] && c[(k + 1) % 4]) SPOT(ins, ni++) = sides[k];
        }
        for (size_t k = 0; k < no && k < ni; k++) { AT(next, outs[k]) = (uint32_t)ins[k] + 1; AT(to, ins[k]) = 1; }
    }
    // Lines with an end first, then those that go round; each from the lowest side left.
    Line2s lines = {0};
    for (int round = 0; round < 2; round++) for (size_t first = 0; first < next.n; first++) {
        if (!next.p[first] || (!round && to.p[first])) continue;
        Line2 l = {{0}, false};
        PUSH(&own, l.at, crossed(p, from, d, first));
        for (size_t k = first; AT(next, k);) {
            size_t n = next.p[k] - 1;
            next.p[k] = 0;
            if (n == first) { l.shut = true; break; }
            PUSH(&own, l.at, crossed(p, from, d, n));
            k = n;
        }
        if (l.at.n > 3) PUSH(&own, lines, l);
    }
    Keyeds order = {0}, spare = {0};
    for (size_t i = 0; i < lines.n; i++) {
        Line2 *l = &lines.p[i];
        l->at = eased(mem, &own, l->at, l->shut, mostf(d * 0.35f, p->cell * 2.f));
        PUSH(&own, order, (Keyed){~rising(line2_long(l->at, l->shut)), (uint32_t)i});
    }
    sort_keyed(&own, &order, &spare, 1);
    Line2s out = {0};
    for (size_t i = 0; i < order.n; i++) if (AT(lines, order.p[i].v).at.n > 3) PUSH(mem, out, AT(lines, order.p[i].v));
    mem_close(&own);
    return out;
}
