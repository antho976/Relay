// src/tex/pack.rs in C: flat pieces put side by side in a square, as large as they all fit. Each is drawn on a coarse grid as rows of
// bits, and tried against a row of the square at every place across at once.
#include "paint/uv.h"
#include <float.h>
#include <stdatomic.h>
#include "base/sort.h"

enum { CELLS = 512, WORDS = CELLS / 64, TRIES = 8 };
typedef struct { uint64_t w[WORDS]; } Row;
typedef struct { uint16_t a, b; } Reach;
LIST(Row, Rows);
LIST(Reach, Reaches);
LIST(uint64_t, Longs);

static inline V2 v2(float x, float y) { return (V2){{x, y}}; }
static inline V2 turn_by(V2 p, V2 t) { return v2(p.c[0] * t.c[0] - p.c[1] * t.c[1], p.c[0] * t.c[1] + p.c[1] * t.c[0]); }
static const V2 QUARTER[4] = {{{1.f, 0.f}}, {{0.f, 1.f}}, {{-1.f, 0.f}}, {{0.f, -1.f}}};

V2 uv_place(const UvPut *u, V2 p, float scale) {
    float x = (p.c[0] - u->middle.c[0]) * scale, y = (p.c[1] - u->middle.c[1]) * scale;
    return v2(x * u->turn.c[0] - y * u->turn.c[1] + u->to.c[0], x * u->turn.c[1] + y * u->turn.c[0] + u->to.c[1]);
}

// ---- a piece
static inline float side_of(V2 a, V2 b, V2 c) { return (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]); }
static inline float unranked(uint32_t r) { int32_t b = (int32_t)(r ^ 0x80000000u); b ^= (int32_t)((uint32_t)(b >> 31) >> 1); float x; memcpy(&x, &b, 4); return x; }
static V2s hull_of(Mem *m, V2s at) {
    Longs k = {0};
    SIZED(m, k, at.n);
    for (size_t i = 0; i < at.n; i++) k.p[i] = (uint64_t)((uint32_t)rank(at.p[i].c[0]) ^ 0x80000000u) << 32 | ((uint32_t)rank(at.p[i].c[1]) ^ 0x80000000u);
    sort_numbers(k.p, k.n);
    V2s p = {0};
    SIZED(m, p, at.n);
    size_t n = 0;
    for (size_t i = 0; i < k.n; i++) {
        V2 q = v2(unranked((uint32_t)(k.p[i] >> 32)), unranked((uint32_t)k.p[i]));
        if (n && p.p[n - 1].c[0] == q.c[0] && p.p[n - 1].c[1] == q.c[1]) continue;
        p.p[n++] = q;
    }
    p.n = n;
    if (n < 3) return p;
    V2s out = {0};
    for (int pass = 0; pass < 2; pass++) {
        size_t floor = out.n + 1;
        for (size_t i = 0; i < n; i++) {
            V2 q = p.p[pass ? n - 1 - i : i];
            while (out.n > floor && side_of(AT(out, out.n - 2), AT(out, out.n - 1), q) <= 0.f) out.n--;
            PUSH(m, out, q);
        }
        out.n--;
    }
    return out;
}
static void box_of(V2s p, V2 t, V2 *lo, V2 *hi) {
    *lo = v2(FLT_MAX, FLT_MAX); *hi = v2(-FLT_MAX, -FLT_MAX);
    for (size_t i = 0; i < p.n; i++) {
        V2 q = turn_by(p.p[i], t);
        for (int k = 0; k < 2; k++) { lo->c[k] = leastf(lo->c[k], q.c[k]); hi->c[k] = mostf(hi->c[k], q.c[k]); }
    }
}
Shape uv_shape(Mem *mem, V2s at, float dense) {
    Mem own;
    mem_open(&own);
    V2s hull = hull_of(&own, at);
    // One side of the tightest box round a hull lies along one of its edges.
    float best = FLT_MAX;
    V2 turn = v2(1.f, 0.f), lo, hi;
    for (size_t i = 0; i < hull.n; i++) {
        V2 a = hull.p[i], b = hull.p[(i + 1) % hull.n];
        float dx = b.c[0] - a.c[0], dy = b.c[1] - a.c[1], l = hypotf(dx, dy);
        if (l < 1e-9f) continue;
        V2 t = v2(dx / l, -dy / l);
        box_of(hull, t, &lo, &hi);
        float area = (hi.c[0] - lo.c[0]) * (hi.c[1] - lo.c[1]);
        if (area < best * 0.999f) { best = area; turn = t; }
    }
    box_of(hull, turn, &lo, &hi);
    V2 c = v2((lo.c[0] + hi.c[0]) / 2.f, (lo.c[1] + hi.c[1]) / 2.f);
    Shape s = {.middle = turn_by(c, v2(turn.c[0], -turn.c[1])), .turn = turn, .size = v2((hi.c[0] - lo.c[0]) * dense, (hi.c[1] - lo.c[1]) * dense), .area = -0.f};
    SIZED(mem, s.tris, at.n / 3 * 3);
    for (size_t i = 0; i < s.tris.n; i++) s.tris.p[i] = turn_by(v2((at.p[i].c[0] - s.middle.c[0]) * dense, (at.p[i].c[1] - s.middle.c[1]) * dense), turn);
    for (size_t i = 0; i < s.tris.n; i += 3) s.area += fabsf(side_of(s.tris.p[i], s.tris.p[i + 1], s.tris.p[i + 2])) / 2.f;
    mem_close(&own);
    return s;
}

// ---- a piece on the grid
/// How long a free run each of its rows needs at least; the first and last cell of each run of a row with the gap (row `y` has those
/// from `from[y]` on); the cells themselves without. `middle`: where the piece's middle is in it, in cells.
typedef struct { uint16_t need[CELLS]; uint32_t from[CELLS + 1]; Reaches wide; Row own[CELLS]; size_t w, h; V2 middle; } Mask;

static inline void set_cells(Row *row, size_t from, size_t to) {
    for (size_t w = from / 64; w <= to / 64; w++) {
        size_t a = w == from / 64 ? from % 64 : 0, b = w == to / 64 ? to % 64 : 63;
        SPOT(row->w, w) |= (UINT64_MAX >> (63 - (b - a))) << a;
    }
}
/// The longest run of free places in a row.
static uint16_t open_run(const Row *row, size_t cells) {
    size_t longest = 0, i = 0;
    while (i < cells) {
        uint64_t rest = ~(row->w[i / 64] >> i % 64);
        size_t taken = rest ? (size_t)__builtin_ctzll(rest) : 64, left = 64 - i % 64;
        if (taken) { i += taken < left ? taken : left; continue; }
        size_t from = i;
        while (i < cells) {
            uint64_t had = row->w[i / 64] >> i % 64;
            size_t run = had ? (size_t)__builtin_ctzll(had) : 64;
            left = 64 - i % 64;
            if (run > left) run = left;
            i += run;
            if (!run || i % 64) break;
        }
        size_t to = i < cells ? i : cells;
        if (to - from > longest) longest = to - from;
    }
    return (uint16_t)longest;
}
/// Every place across moved down by `by`: what is at `x + by` comes to `x`.
static inline Row row_down(const Row *r, size_t by) {
    size_t w = by / 64, b = by % 64;
    Row o = {0};
    for (size_t i = 0; i + w < WORDS; i++) o.w[i] = r->w[i + w] >> b | (b && i + w + 1 < WORDS ? r->w[i + w + 1] << (64 - b) : 0);
    return o;
}
static inline bool row_none(const Row *r) { uint64_t any = 0; for (int i = 0; i < WORDS; i++) any |= r->w[i]; return !any; }

/// False when it is larger than the grid.
static bool mask_of(Mem *mem, Mask *m, const Shape *s, int quarter, float scale, size_t gap, size_t cells) {
    V2 t = QUARTER[quarter], half = quarter % 2 ? v2(s->size.c[1], s->size.c[0]) : s->size;
    m->middle = v2(half.c[0] * scale / 2.f + (float)gap, half.c[1] * scale / 2.f + (float)gap);
    size_t w = m->w = place((double)ceilf(2.f * m->middle.c[0])), h = m->h = place((double)ceilf(2.f * m->middle.c[1]));
    if (w > cells || h > cells || !w || !h) return false;    // none only for what is no number
    memset(m->own, 0, h * sizeof *m->own);
    for (size_t i = 0; i < s->tris.n; i += 3) {
        V2 p[3] = {0};
        for (size_t k = 0; k < 3; k++) { V2 q = turn_by(s->tris.p[i + k], t); p[k] = v2(q.c[0] * scale + m->middle.c[0], q.c[1] * scale + m->middle.c[1]); }
        float low = leastf(leastf(p[0].c[1], p[1].c[1]), p[2].c[1]), high = mostf(mostf(p[0].c[1], p[1].c[1]), p[2].c[1]);
        size_t end = place((double)high);
        if (end > h - 1) end = h - 1;
        for (size_t y = place((double)low); y <= end; y++) {
            float edge[2] = {(float)y, (float)y + 1.f}, left = FLT_MAX, right = -FLT_MAX;
            for (int k = 0; k < 3; k++) {
                V2 a = p[k], b = p[(k + 1) % 3];
                if (a.c[1] >= edge[0] && a.c[1] <= edge[1]) { left = leastf(left, a.c[0]); right = mostf(right, a.c[0]); }
                for (int j = 0; j < 2; j++) if ((a.c[1] - edge[j]) * (b.c[1] - edge[j]) < 0.f) {
                    float x = a.c[0] + (b.c[0] - a.c[0]) * (edge[j] - a.c[1]) / (b.c[1] - a.c[1]);
                    left = leastf(left, x); right = mostf(right, x);
                }
            }
            if (left <= right) {
                size_t from = place((double)left), to = place((double)right);
                if (to > w - 1) to = w - 1;
                if (from <= to) set_cells(&m->own[y], from, to);
            }
        }
    }
    m->wide.n = 0;
    for (size_t y = 0; y < h; y++) {
        Row row = {0};
        size_t from = y > gap ? y - gap : 0, to = y + gap < h - 1 ? y + gap : h - 1, had = m->wide.n;
        for (size_t r = from; r <= to; r++) for (int k = 0; k < WORDS; k++) row.w[k] |= m->own[r].w[k];
        m->from[y] = (uint32_t)had;
        m->need[y] = 0;
        for (size_t k = 0; k < WORDS; k++) for (uint64_t left = row.w[k]; left; left &= left - 1) {
            size_t x = k * 64 + (size_t)__builtin_ctzll(left);
            uint16_t a = (uint16_t)(x > gap ? x - gap : 0), b = (uint16_t)(x + gap < w - 1 ? x + gap : w - 1);
            if (m->wide.n > had && a <= m->wide.p[m->wide.n - 1].b + 1) m->wide.p[m->wide.n - 1].b = b; else PUSH(mem, m->wide, (Reach){a, b});
        }
        for (size_t r = had; r < m->wide.n; r++) { uint16_t n = (uint16_t)(m->wide.p[r].b - m->wide.p[r].a + 1); if (n > m->need[y]) m->need[y] = n; }
    }
    m->from[h] = (uint32_t)m->wide.n;
    return true;
}
/// The lowest place it fits, then the leftmost. `free`: the longest free run of each row of the square.
static bool mask_find(const Mask *m, const Row *square, const uint16_t *free, size_t cells, size_t under, size_t *at_x, size_t *at_y) {
    Row all = {0};
    set_cells(&all, 0, cells - m->w);
    size_t end = cells - m->h, below = under > m->h ? under - m->h : 0;
    if (below < end) end = below;
    for (size_t y = 0; y <= end; y++) {
        bool full = false;
        for (size_t r = 0; r < m->h && !full; r++) full = m->need[r] > free[y + r];
        if (full) continue;
        Row left = all;
        for (size_t r = 0; r < m->h; r++) {
            const Row *row = &square[y + r];
            if (row_none(row)) continue;
            for (uint32_t i = m->from[r]; i < m->from[r + 1]; i++) {
                // The row with every filled cell drawn out as long as the run, by doubling.
                size_t a = m->wide.p[i].a, along = (size_t)m->wide.p[i].b - a + 1, had = 1;
                Row d = *row;
                while (had < along) {
                    size_t by = had < along - had ? had : along - had;
                    Row s = row_down(&d, by);
                    for (int k = 0; k < WORDS; k++) d.w[k] |= s.w[k];
                    had += by;
                }
                Row s = row_down(&d, a);
                for (int k = 0; k < WORDS; k++) left.w[k] &= ~s.w[k];
            }
            if (row_none(&left)) break;
        }
        for (size_t k = 0; k < WORDS; k++) if (left.w[k]) { *at_x = k * 64 + (size_t)__builtin_ctzll(left.w[k]); *at_y = y; return true; }
    }
    return false;
}

typedef struct { int quarter; V2 to; } Spots;
LIST(Spots, SpotList);
typedef struct { Row square[CELLS]; uint16_t free[CELLS]; Mask mask[2]; } Table;
LIST(Table, Tables);
/// Every piece put at this scale (cells a metre); false when one does not fit.
static bool at_scale(Mem *mem, Shapes shapes, Ids order, float scale, size_t gap, size_t cells, const atomic_int *first, int mine, SpotList out) {
    Tables tables = {0};
    SIZED(mem, tables, 1);
    Table *t = tables.p;
    memset(t->square, 0, sizeof t->square);
    for (size_t i = 0; i < cells; i++) SPOT(t->free, i) = (uint16_t)cells;
    for (size_t o = 0; o < order.n; o++) {
        uint32_t i = order.p[o];
        if (atomic_load_explicit(first, memory_order_relaxed) < mine) return false;     // a larger one fits: nobody asks for this
        int now = 0, q_best = -1;
        size_t top = 0, bx = 0, by = 0;
        for (int q = 0; q < 4; q++) {
            Mask *m = &t->mask[now];
            size_t x, y;
            if (!mask_of(mem, m, &AT(shapes, i), q, scale, gap, cells) || !mask_find(m, t->square, t->free, cells, q_best < 0 ? cells : top, &x, &y)) continue;
            size_t high = y + m->h;
            if (q_best < 0 || high < top || (high == top && (y < by || (y == by && x < bx)))) { top = high; by = y; bx = x; q_best = q; now = !now; }
        }
        if (q_best < 0) return false;
        const Mask *m = &t->mask[!now];
        size_t w = bx / 64, b = bx % 64;
        for (size_t r = 0; r < m->h; r++) {
            Row *to = &SPOT(t->square, by + r);
            for (size_t k = WORDS; k-- > w;) to->w[k] |= m->own[r].w[k - w] << b | (b && k > w ? m->own[r].w[k - w - 1] >> (64 - b) : 0);
            t->free[by + r] = open_run(to, cells);
        }
        AT(out, i) = (Spots){q_best, v2((float)bx + m->middle.c[0], (float)by + m->middle.c[1])};
    }
    return true;
}

typedef struct { Shapes shapes; Ids order; float tries[TRIES]; size_t gap, cells; SpotList hits[TRIES]; atomic_int first; } Trying;
static void try_scales(void *of, size_t from, size_t to) {
    Trying *t = of;
    for (size_t i = from; i < to; i++) {
        if (atomic_load(&t->first) < (int)i) continue;
        Mem own;
        mem_open(&own);
        if (at_scale(&own, t->shapes, t->order, t->tries[i], t->gap, t->cells, &t->first, (int)i, t->hits[i])) {
            int was = atomic_load(&t->first);
            while ((int)i < was && !atomic_compare_exchange_weak(&t->first, &was, (int)i)) {}
        }
        mem_close(&own);
    }
}
static float to_the(float a, int n) { float r = 1.f; for (;;) { if (n & 1) r *= a; n /= 2; if (!n) return r; a *= a; } }

PackedUp uv_packed(Mem *mem, Shapes shapes, uint32_t size, uint32_t margin, unsigned threads) {
    PackedUp out = {.scale = 1.f};
    size_t n = shapes.n;
    SIZED(mem, out.puts, n);
    float area = -0.f;
    for (size_t i = 0; i < n; i++) area += shapes.p[i].area;
    if (!n || area <= 0.f) {
        for (size_t i = 0; i < n; i++) out.puts.p[i] = (UvPut){shapes.p[i].middle, shapes.p[i].turn, v2(0.5f, 0.5f)};
        return out;
    }
    Mem own;
    mem_open(&own);
    size_t cells = size < CELLS ? size : CELLS;
    // The outermost gap is half in each neighbour's; the grid's own coarseness is within it.
    Trying t = {.shapes = shapes, .gap = place((double)mostf(ceilf((float)margin * (float)cells / (float)size), 1.f)), .cells = cells};
    Keyeds keyed = {0}, spare = {0};
    SIZED(&own, keyed, n);
    for (size_t i = 0; i < n; i++) keyed.p[i] = (Keyed){~((uint32_t)rank(uv_long(&shapes.p[i])) ^ 0x80000000u), (uint32_t)i};
    sort_keyed(&own, &keyed, &spare, 1);
    SIZED(&own, t.order, n);
    float longest = 0.f;
    for (size_t i = 0; i < n; i++) {
        t.order.p[i] = keyed.p[i].v;
        const Shape *s = &shapes.p[i];
        longest = mostf(longest, mostf(leastf(s->size.c[0], s->size.c[1]), uv_long(s)));
    }
    SpotList found = {0};
    SIZED(&own, found, n);
    for (int i = 0; i < TRIES; i++) SIZED(&own, t.hits[i], n);
    float high = leastf(sqrtf(0.95f / area), 1.f / mostf(longest, 1e-9f)) * (float)cells, step = 0.92f, scale = 1e-3f;
    bool any = false;
    // Eight scales at once, the largest that fits, then eight between it and the next.
    for (int round = 0; round < 12; round++) {
        for (int i = 0; i < TRIES; i++) t.tries[i] = high * to_the(step, i);
        atomic_store(&t.first, TRIES);
        share(TRIES, 1, threads, try_scales, &t);
        int i = atomic_load(&t.first);
        if (i < TRIES) {
            any = true;
            scale = SPOT(t.tries, i);
            copy(found.p, t.hits[i].p, n * sizeof *found.p);
            if (step > 0.985f) break;
            high = i ? t.tries[i - 1] * powf(step, 0.125f) : t.tries[0];
            step = powf(step, 0.125f);
        } else if (any) break;
        else high = t.tries[TRIES - 1] * step;
    }
    if (!any) FILL(found, ((Spots){0, v2((float)cells / 2.f, (float)cells / 2.f)}));
    for (size_t i = 0; i < n; i++) {
        Spots s = found.p[i];
        out.puts.p[i] = (UvPut){shapes.p[i].middle, turn_by(shapes.p[i].turn, SPOT(QUARTER, s.quarter)), v2(s.to.c[0] / (float)cells, s.to.c[1] / (float)cells)};
    }
    out.scale = scale / (float)cells;
    out.fill = area * out.scale * out.scale;
    mem_close(&own);
    return out;
}
