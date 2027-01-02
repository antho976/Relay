// src/tex/pack.rs in C: flat pieces put side by side in a square, as large as they all fit. Each is drawn on a coarse grid as rows of
// bits, and tried against a row of the square at every place across at once.
#include "paint/uv.h"
#include <float.h>
#include <stdatomic.h>
#ifdef __SSE2__
#include <immintrin.h>
#endif
#include "base/sort.h"

enum { CELLS = 1024, COARSE = 512, CROWD = 1400, WORDS = CELLS / 64, TRIES = 8, AGAINS = 4, AGAINS_FEW = 12, HOLDS = 16, FEW = 40 };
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
/// How long a free run each of its rows needs at least; its rows with those that need most first, as they are the soonest to say no; the first and last cell of each run of a row with the gap (row `y` has those
/// from `from[y]` on); the cells themselves without. `middle`: where the piece's middle is in it, in cells. `like`: a number for its outline. No `h`: it is
/// larger than the grid.
LIST(uint16_t, Shorts);
typedef struct { Shorts need, first; Ids from; Reaches wide; Rows own; size_t w, h; V2 middle; uint64_t like; bool known; } Mask;
LIST(Mask, Masks);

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
/// Every place across moved down by `by`: what is at `x + by` comes to `x`. A row is one wide thing all the way: written and read again a word further
/// on, the processor waits for the write, and most of the time went there.
typedef uint64_t Wide __attribute__((vector_size(sizeof(Row))));
_Static_assert(WORDS == 16, "a row is sixteen words");
static inline void words_down(const Wide *r, size_t by, Wide *to) {
    const Wide none = {0};
#define DOWN(n) case n: *to = __builtin_shufflevector(*r, none, n, n + 1, n + 2, n + 3, n + 4, n + 5, n + 6, n + 7, n + 8, n + 9, n + 10, n + 11, n + 12, n + 13, n + 14, n + 15); break
    switch (by) { case 0: *to = *r; break; DOWN(1); DOWN(2); DOWN(3); DOWN(4); DOWN(5); DOWN(6); DOWN(7); DOWN(8); DOWN(9); DOWN(10); DOWN(11); DOWN(12); DOWN(13); DOWN(14); DOWN(15); default: *to = none; }
#undef DOWN
}
static inline void row_down(const Wide *r, size_t by, Wide *to) {
    const size_t w = by / 64, b = by % 64;
    Wide low, high;
    words_down(r, w, &low);
    if (!b) { *to = low; return; }
    words_down(r, w + 1, &high);
    *to = low >> b | high << (64 - b);
}
static inline bool wide_none(const Wide *r) {
#ifdef __AVX512F__
    __m512i h[2];
    memcpy(h, r, sizeof h);
    h[0] = _mm512_or_si512(h[0], h[1]);
    return !_mm512_test_epi64_mask(h[0], h[0]);
#else
    uint64_t any = 0;
    for (int i = 0; i < WORDS; i++) any |= (*r)[i];
    return !any;
#endif
}
/// Which of the first rows of a piece needs a longer free run than there is, any of them; `h` for none.
static inline size_t too_long(const uint16_t *need, const uint16_t *free, size_t h) {
    size_t r = 0;
#ifdef __SSE2__
    for (; r + 8 <= h; r += 8) {
        const __m128i over = _mm_subs_epu16(_mm_loadu_si128((const __m128i *)(const void *)(need + r)), _mm_loadu_si128((const __m128i *)(const void *)(free + r)));
        const unsigned none = (unsigned)_mm_movemask_epi8(_mm_cmpeq_epi8(over, _mm_setzero_si128()));
        if (none != 0xffffu) return r + (size_t)__builtin_ctz(~none) / 2;
    }
#endif
    for (; r < h; r++) if (need[r] > free[r]) return r;
    return h;
}

static void mask_of(Mem *mem, Mask *m, const Shape *s, int quarter, float scale, size_t gap, size_t cells) {
    V2 t = QUARTER[quarter], half = quarter % 2 ? v2(s->size.c[1], s->size.c[0]) : s->size;
    m->middle = v2(half.c[0] * scale / 2.f + (float)gap, half.c[1] * scale / 2.f + (float)gap);
    size_t w = m->w = place((double)ceilf(2.f * m->middle.c[0])), h = m->h = place((double)ceilf(2.f * m->middle.c[1]));
    m->known = true;
    if (w > cells || h > cells || !w || !h) { m->h = 0; return; }    // none only for what is no number
    SIZED(mem, m->own, h);
    SIZED(mem, m->need, h);
    SIZED(mem, m->first, h);
    SIZED(mem, m->from, h + 1);
    memset(m->own.p, 0, h * sizeof *m->own.p);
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
                if (from <= to) set_cells(&AT(m->own, y), from, to);
            }
        }
    }
    m->wide.n = 0;
    for (size_t y = 0; y < h; y++) {
        Row row = {0};
        size_t from = y > gap ? y - gap : 0, to = y + gap < h - 1 ? y + gap : h - 1, had = m->wide.n;
        for (size_t r = from; r <= to; r++) for (int k = 0; k < WORDS; k++) row.w[k] |= m->own.p[r].w[k];
        m->from.p[y] = (uint32_t)had;
        m->need.p[y] = 0;
        for (size_t k = 0; k < WORDS; k++) for (uint64_t left = row.w[k]; left; left &= left - 1) {
            size_t x = k * 64 + (size_t)__builtin_ctzll(left);
            uint16_t a = (uint16_t)(x > gap ? x - gap : 0), b = (uint16_t)(x + gap < w - 1 ? x + gap : w - 1);
            if (m->wide.n > had && a <= m->wide.p[m->wide.n - 1].b + 1) m->wide.p[m->wide.n - 1].b = b; else PUSH(mem, m->wide, (Reach){a, b});
        }
        for (size_t r = had; r < m->wide.n; r++) { uint16_t n = (uint16_t)(m->wide.p[r].b - m->wide.p[r].a + 1); if (n > m->need.p[y]) m->need.p[y] = n; }
    }
    m->from.p[h] = (uint32_t)m->wide.n;
    uint16_t many[CELLS + 2] = {0};
    for (size_t y = 0; y < h; y++) SPOT(many, CELLS - m->need.p[y] + 1)++;
    for (size_t i = 1; i < CELLS + 2; i++) many[i] = (uint16_t)(many[i] + many[i - 1]);
    for (size_t y = 0; y < h; y++) AT(m->first, SPOT(many, CELLS - m->need.p[y])++) = (uint16_t)y;
    uint64_t like = (uint64_t)w << 32 | h;
    for (size_t r = 0; r < m->wide.n; r++) like = (like ^ ((uint64_t)m->wide.p[r].a << 16 | m->wide.p[r].b)) * 0x9e3779b97f4a7c15u, like ^= like >> 29;
    for (size_t r = 0; r < h; r++) like = (like ^ m->from.p[r]) * 0x9e3779b97f4a7c15u;
    m->like = like;
}
/// Each row of the square with every filled cell drawn out as long as 1, 2, 4 .. cells, made when it is first asked for: a run of any length is two of them, one over
/// the other. What was put in the square takes its rows' away. Every place down a piece is tried at asks for the same rows again.
enum { LONGS = 11 };
typedef struct { Row at[CELLS][LONGS]; uint16_t has[CELLS]; } Drawn;            // Rows, for the memory of a call is not laid out for a Wide
static inline void drawn(Drawn *d, const Row *square, size_t y, unsigned k, Wide *to) {
    Row *of = SPOT(d->at, y);
    if (!d->has[y]) of[0] = square[y], d->has[y] = 1;
    unsigned i = (unsigned)__builtin_popcount(d->has[y]);
    memcpy(to, &SPOT(d->at[y], i > k ? k : i - 1), sizeof *to);
    for (; i <= k; i++) {
        Wide s;
        row_down(to, (size_t)1 << (i - 1), &s);
        *to |= s;
        memcpy(&SPOT(d->at[y], i), to, sizeof *to);
        d->has[y] |= (uint16_t)(1u << i);
    }
}
/// The lowest place it fits, from the row `from` on, then the leftmost. `free`: the longest free run of each row of the square.
static bool mask_find(const Mask *m, const Row *square, Drawn *longs, const uint16_t *free, size_t cells, size_t from, size_t under, size_t *at_x, size_t *at_y) {
    Row all = {0};
    set_cells(&all, 0, cells - m->w);
    size_t last = SIZE_MAX, end = cells - m->h, below = under > m->h ? under - m->h : 0;
    if (below < end) end = below;
    for (size_t y = from; y <= end; y++) {
        // The row that said no the last time is asked first.
        if (last < m->h && m->need.p[last] > free[y + last]) continue;
        const size_t no = too_long(m->need.p, free + y, m->h);
        if (no < m->h) { last = no; continue; }
        Wide open;
        memcpy(&open, &all, sizeof open);
        for (size_t o = 0; o < m->h; o++) {
            const size_t r = m->first.p[o];
            if (free[y + r] == cells) continue;                // nothing lies in it
            for (uint32_t i = m->from.p[r]; i < m->from.p[r + 1]; i++) {
                const size_t a = m->wide.p[i].a, along = (size_t)m->wide.p[i].b - a + 1;
                const unsigned k = 63u - (unsigned)__builtin_clzll(along);
                const size_t rest = along - ((size_t)1 << k);
                Wide d, s;
                drawn(longs, square, y + r, k, &d);
                row_down(&d, a, &s);
                open &= ~s;
                if (rest) { row_down(&d, a + rest, &s); open &= ~s; }
            }
            if (wide_none(&open)) break;
        }
        if (wide_none(&open)) continue;
        Row left;
        memcpy(&left, &open, sizeof left);
        for (size_t k = 0; k < WORDS; k++) if (left.w[k]) { *at_x = k * 64 + (size_t)__builtin_ctzll(left.w[k]); *at_y = y; return true; }
    }
    return false;
}

typedef struct { int quarter; V2 to; } Spots;
LIST(Spots, SpotList);
/// The lowest row where one of this outline could still be: what is put there only grows, so the next like it need not look below.
typedef struct { uint64_t like; size_t from; } Known;
typedef struct { Row square[CELLS]; uint16_t free[CELLS]; } Square;
/// `masks`: four of each piece, made when they are first asked for. `held`: the square as it was when `after` pieces lay in it, now and then: what is put
/// in another order from there on begins there.
typedef struct { Square now, held[HOLDS]; size_t after[HOLDS], holds; Masks masks; Known known[1024]; Drawn longs; } Table;
LIST(Table, Tables);
/// Every piece put at this scale (cells a metre); false when one does not fit. `same`: so many of them are as they were the last time.
static bool at_scale(Mem *mem, Table *t, Shapes shapes, Ids order, float scale, size_t gap, size_t cells, const atomic_int *first, int mine, size_t same, SpotList out, size_t *failed) {
    while (t->holds && t->after[t->holds - 1] > same) t->holds--;
    size_t begin = 0;
    if (t->holds) {
        begin = t->after[t->holds - 1];
        t->now = t->held[t->holds - 1];
    } else {
        memset(t->now.square, 0, sizeof t->now.square);
        for (size_t i = 0; i < cells; i++) SPOT(t->now.free, i) = (uint16_t)cells;
    }
    memset(t->known, 0, sizeof t->known);
    memset(t->longs.has, 0, sizeof t->longs.has);
    for (size_t o = begin; o < order.n; o++) {
        if (t->holds < HOLDS && o > begin && o == begin + begin / 2 + 1) {
            t->held[t->holds] = t->now;
            t->after[t->holds++] = begin = o;
        }
        uint32_t i = order.p[o];
        if (atomic_load_explicit(first, memory_order_relaxed) < mine) { *failed = SIZE_MAX; return false; }     // a larger one fits: nobody asks for this
        int q_best = -1;
        size_t top = 0, bx = 0, by = 0;
        for (int q = 0; q < 4; q++) {
            Mask *m = &AT(t->masks, (size_t)i * 4 + (size_t)q);
            size_t x, y;
            if (!m->known) mask_of(mem, m, &AT(shapes, i), q, scale, gap, cells);
            if (!m->h) continue;
            const uint64_t like = m->like;
            // Turned half round it is often what it was, and lies no better.
            if (q > 1 && AT(t->masks, (size_t)i * 4 + (size_t)q - 2).like == like) continue;
            if (q_best >= 0 && top < m->h) continue;
            Known *k = &SPOT(t->known, like >> 54);
            const size_t from = k->like == like ? k->from : 0, below = q_best < 0 ? cells : (top - m->h) / 2 + 1 + m->h;
            const bool is = mask_find(m, t->now.square, &t->longs, t->now.free, cells, from, below, &x, &y);
            *k = (Known){like, is ? y : below > m->h ? below - m->h + 1 : from};
            if (!is) continue;
            // Its middle as low as can be.
            size_t high = 2 * y + m->h;
            if (q_best < 0 || high < top || (high == top && (y < by || (y == by && x < bx)))) { top = high; by = y; bx = x; q_best = q; }
        }
        if (q_best < 0) { *failed = o; return false; }
        const Mask *m = &AT(t->masks, (size_t)i * 4 + (size_t)q_best);
        size_t w = bx / 64, b = bx % 64;
        for (size_t r = 0; r < m->h; r++) {
            Row *to = &SPOT(t->now.square, by + r);
            for (size_t k = WORDS; k-- > w;) to->w[k] |= m->own.p[r].w[k - w] << b | (b && k > w ? m->own.p[r].w[k - w - 1] >> (64 - b) : 0);
            SPOT(t->longs.has, by + r) = 0;
            t->now.free[by + r] = open_run(to, cells);
        }
        AT(out, i) = (Spots){q_best, v2((float)bx + m->middle.c[0], (float)by + m->middle.c[1])};
    }
    return true;
}

typedef struct { Shapes shapes; Ids order, other; float tries[TRIES]; size_t gap, cells; int again; SpotList hits[TRIES]; atomic_int first; } Trying;
static void try_scales(void *of, size_t from, size_t to) {
    Trying *t = of;
    for (size_t i = from; i < to; i++) {
        if (atomic_load(&t->first) < (int)i) continue;
        Mem own;
        mem_open(&own);
        Ids order = {0};
        SIZED(&own, order, t->order.n);
        copy(order.p, t->order.p, order.n * sizeof *order.p);
        bool fits = false;
        Tables tables = {0};
        SIZED(&own, tables, 1);
        tables.p->holds = 0;
        tables.p->masks = (Masks){0};
        SIZED(&own, tables.p->masks, order.n * 4);
        FILL(tables.p->masks, (Mask){0});
        size_t same = 0;
        for (int again = 0; again < t->again && !fits; again++) {
            size_t o;
            fits = at_scale(&own, tables.p, t->shapes, order, t->tries[i], t->gap, t->cells, &t->first, (int)i, same, t->hits[i], &o);
            if (fits || o == SIZE_MAX || !o) break;
            // A few pieces are tried in another order too.
            if (again + 1 == AGAINS_FEW / 2) { same = 0; copy(order.p, t->other.p, order.n * sizeof *order.p); continue; }
            // What found no room goes sooner.
            const uint32_t x = order.p[o];
            const size_t to = same = o / 2;
            memmove(order.p + to + 1, order.p + to, (o - to) * sizeof *order.p);
            order.p[to] = x;
        }
        if (fits) {
            int was = atomic_load(&t->first);
            while ((int)i < was && !atomic_compare_exchange_weak(&t->first, &was, (int)i)) {}
        }
        mem_close(&own);
    }
}
static float to_the(float a, int n) { float r = 1.f; for (;;) { if (n & 1) r *= a; n /= 2; if (!n) return r; a *= a; } }

PackedUp uv_packed(Mem *mem, Shapes shapes, uint32_t size, uint32_t margin, float beat, unsigned threads) {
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
    // Each piece is a whole number of cells, and so is the room between two. Of a crowd each is a few cells wide and that is much of it: then, and where the room is to be less than a cell, they are half as wide.
    const size_t most_ = n > CROWD || margin * COARSE < size ? CELLS : COARSE, cells = size < most_ ? size : most_;
    // The outermost gap is half in each neighbour's; the grid's own coarseness is within it.
    Trying t = {.shapes = shapes, .gap = place((double)mostf(ceilf((float)margin * (float)cells / (float)size), 1.f)), .cells = cells};
    Keyeds keyed = {0}, spare = {0};
    SIZED(&own, keyed, n);
    // The largest and longest first.
    for (size_t i = 0; i < n; i++) { const Shape *s = &shapes.p[i]; keyed.p[i] = (Keyed){~((uint32_t)rank(s->size.c[0] * s->size.c[1] * uv_long(s)) ^ 0x80000000u), (uint32_t)i}; }
    sort_keyed(&own, &keyed, &spare, 1);
    SIZED(&own, t.order, n);
    SIZED(&own, t.other, n);
    float longest = 0.f;
    for (size_t i = 0; i < n; i++) {
        t.order.p[i] = keyed.p[i].v;
        const Shape *s = &shapes.p[i];
        longest = mostf(longest, mostf(leastf(s->size.c[0], s->size.c[1]), uv_long(s)));
    }
    if (n <= FEW) {
        for (size_t i = 0; i < n; i++) keyed.p[i] = (Keyed){~((uint32_t)rank(uv_long(&shapes.p[i])) ^ 0x80000000u), (uint32_t)i};
        sort_keyed(&own, &keyed, &spare, 1);
        for (size_t i = 0; i < n; i++) t.other.p[i] = keyed.p[i].v;
    }
    SpotList found = {0};
    SIZED(&own, found, n);
    for (int i = 0; i < TRIES; i++) SIZED(&own, t.hits[i], n);
    const int again = n <= FEW ? AGAINS_FEW : AGAINS;
    const float full = leastf(sqrtf(0.95f / area), 1.f / mostf(longest, 1e-9f)) * (float)cells;
    float high = full, step = 0.92f, scale = 1e-3f;
    bool any = false;
    // As large as another way of cutting them had it, or not at all: that is asked first, and most often it is the end.
    if (beat > 0.f) {
        t.tries[0] = beat * (float)cells;
        t.again = again;
        atomic_store(&t.first, 1);
        if (t.tries[0] <= full) try_scales(&t, 0, 1);
        if (atomic_load(&t.first) == 1) { out.scale = 0.f; mem_close(&own); return out; }
        any = true;
        scale = t.tries[0];
        copy(found.p, t.hits[0].p, n * sizeof *found.p);
        high = leastf(full, scale * powf(step, -.875f));
        step = powf(step, .125f);
    }
    // Eight scales at once, the largest that fits, then eight between it and the next.
    for (int round = 0; round < 12; round++) {
        for (int i = 0; i < TRIES; i++) t.tries[i] = high * to_the(step, i);
        atomic_store(&t.first, TRIES);
        t.again = step > .985f ? again : 1;
        share(TRIES, 1, threads, try_scales, &t);
        int i = atomic_load(&t.first);
        if (i < TRIES) {
            any = true;
            scale = SPOT(t.tries, i);
            copy(found.p, t.hits[i].p, n * sizeof *found.p);
            // Far better than the other way: it may be better still.
            if (!i && beat > 0.f && scale < full * .999f) { high = leastf(full, scale * powf(step, -7.f)); continue; }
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
