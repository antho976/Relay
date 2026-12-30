// Points that lie together made one: src/weld.rs of crates/relay-mesh.
#include "base/sort.h"
#include "mesh/mesh.h"

typedef struct { int64_t c[3]; } Cell;
typedef struct { Cell at; uint32_t v; } Celled;
LIST(Celled, Celleds);
typedef struct { int64_t low[3], high[3]; } Reach;
LIST(Reach, Reaches);
enum { GRAIN = 512, LARGE = 8192 };
typedef struct { const Mesh *m; double near, cell; float dist2; Cell *cells; Celleds in; Ids best; Keyeds keyed; int axis, shift[3]; int64_t low[3]; Reaches reach; } Weld;

static Cell cell_of(const Weld *w, V3 p) {
    Cell c;
    for (int k = 0; k < 3; k++) c.c[k] = whole(floor((double)p.c[k] / w->cell));
    return c;
}
static int cells(Cell a, Cell b) {
    for (int k = 0; k < 3; k++) if (a.c[k] != b.c[k]) return a.c[k] < b.c[k] ? -1 : 1;
    return 0;
}

static void find_cells(void *of, size_t from, size_t to) {
    Weld *w = of;
    Reach r = {{INT64_MAX, INT64_MAX, INT64_MAX}, {INT64_MIN, INT64_MIN, INT64_MIN}};
    for (size_t v = from; v < to; v++) {
        Cell c = cell_of(w, AT(w->m->at, v));
        for (int k = 0; k < 3; k++) { if (c.c[k] < r.low[k]) r.low[k] = c.c[k]; if (c.c[k] > r.high[k]) r.high[k] = c.c[k]; }
        w->cells[v] = c;
        AT(w->keyed, v).v = (uint32_t)v;
    }
    AT(w->reach, from / LARGE) = r;
}
static void by_axis(void *of, size_t from, size_t to) {
    Weld *w = of;
    for (size_t i = from; i < to; i++) { Keyed *k = &AT(w->keyed, i); k->key = (uint64_t)w->cells[k->v].c[w->axis] ^ (uint64_t)1 << 63; }
}
static void by_all(void *of, size_t from, size_t to) {
    Weld *w = of;
    for (size_t i = from; i < to; i++) {
        Keyed *k = &AT(w->keyed, i);
        k->key = 0;
        for (int a = 0; a < 3; a++) k->key |= ((uint64_t)w->cells[k->v].c[a] - (uint64_t)w->low[a]) << w->shift[a];
    }
}
static void put_in(void *of, size_t from, size_t to) {
    Weld *w = of;
    for (size_t i = from; i < to; i++) { uint32_t v = AT(w->keyed, i).v; AT(w->in, i) = (Celled){w->cells[v], v}; }
}

/// For each point the lowest-numbered one within `dist`, in its own cell or one it lies beside.
static void find_near(void *of, size_t from, size_t to) {
    Weld *w = of;
    for (size_t i = from; i < to; i++) {
        Celled own = AT(w->in, i);
        V3 p = AT(w->m->at, own.v);
        uint32_t best = own.v;
        int64_t lo[3], hi[3];
        for (int k = 0; k < 3; k++) {
            double f = (double)p.c[k] / w->cell - (double)own.at.c[k];
            lo[k] = f * w->cell <= w->near ? -1 : 0;
            hi[k] = (1. - f) * w->cell <= w->near ? 1 : 0;
        }
        for (int64_t x = lo[0]; x <= hi[0]; x++) for (int64_t y = lo[1]; y <= hi[1]; y++) for (int64_t z = lo[2]; z <= hi[2]; z++) {
            Cell c;
            // Beside the last cell a number can tell there is none.
            if (__builtin_add_overflow(own.at.c[0], x, &c.c[0]) || __builtin_add_overflow(own.at.c[1], y, &c.c[1]) || __builtin_add_overflow(own.at.c[2], z, &c.c[2])) continue;
            size_t a = 0, b = w->in.n;
            while (a < b) { size_t mid = a + (b - a) / 2; if (cells(w->in.p[mid].at, c) < 0) a = mid + 1; else b = mid; }
            // In a cell the points are in order, so what comes after one that is no lower is not either.
            for (; a < w->in.n && w->in.p[a].v < best && !cells(w->in.p[a].at, c); a++) {
                V3 d = sub(p, AT(w->m->at, w->in.p[a].v));
                if (dot(d, d) <= w->dist2) { best = w->in.p[a].v; break; }
            }
        }
        AT(w->best, own.v) = best;
    }
}

static uint32_t top(Ids up, uint32_t v) { while (AT(up, v) != v) { AT(up, v) = AT(up, AT(up, v)); v = AT(up, v); } return v; }

/// The mesh over the points `kept`, `to` telling for each old point its new one. Corners that repeat go, and so do faces left with
/// fewer than three.
static Mesh remap(Mem *mem, Mem *own, const Mesh *m, Ids kept, Ids to) {
    Mesh o = {0};
    Ids faces = {0}, corners = {0};
    SIZED(mem, o.corners, m->corners.n);
    o.corners.n = 0;
    SIZED(own, corners, m->corners.n);
    corners.n = 0;
    SIZED(mem, o.from, faces_of(m) + 1);
    o.from.n = 0;
    PUSH(mem, o.from, 0);
    for (size_t f = 0; f < faces_of(m); f++) {
        size_t start = o.corners.n;
        for (uint32_t c = AT(m->from, f); c < AT(m->from, f + 1); c++) {
            uint32_t v = AT(to, AT(m->corners, c));
            if (o.corners.n > start && AT(o.corners, o.corners.n - 1) == v) continue;
            PUSH(mem, o.corners, v);
            PUSH(own, corners, c);
        }
        while (o.corners.n > start + 1 && AT(o.corners, o.corners.n - 1) == AT(o.corners, start)) o.corners.n--;
        if (o.corners.n - start < 3) o.corners.n = start;
        corners.n = o.corners.n;
        if (o.corners.n == start) continue;
        PUSH(own, faces, (uint32_t)f);
        PUSH(mem, o.from, (uint32_t)o.corners.n);
    }
    SIZED(mem, o.at, kept.n);
    for (size_t v = 0; v < kept.n; v++) o.at.p[v] = AT(m->at, kept.p[v]);
    o.layers = layers_pick(mem, m, kept, faces, corners);
    return o;
}

Mesh mesh_weld(Mem *mem, const Mesh *m, float dist, unsigned threads) {
    Mem own;
    mem_open(&own);
    size_t n = m->at.n, cap = 0;
    // Cells far wider than `dist`: a point looks into the next only when it lies that near its side, which almost none do.
    Weld w = {.m = m, .near = most((double)dist, 1e-12), .dist2 = dist * dist};
    w.cell = w.near * 256.;
    w.cells = mem_grow(&own, NULL, &cap, n ? n : 1, sizeof *w.cells);
    Keyeds spare = {0};
    SIZED(&own, w.keyed, n);
    SIZED(&own, w.reach, n / LARGE + 1);
    share(n, LARGE, threads, find_cells, &w);
    // All three axes in one number where they fit, which is nearly always; else one after another, the last first.
    int bits = 0;
    for (int k = 2; k >= 0; k--) {
        w.low[k] = INT64_MAX;
        int64_t high = INT64_MIN;
        for (size_t i = 0; i * LARGE < n; i++) { Reach x = AT(w.reach, i); if (x.low[k] < w.low[k]) w.low[k] = x.low[k]; if (x.high[k] > high) high = x.high[k]; }
        uint64_t wide_ = n ? (uint64_t)high - (uint64_t)w.low[k] : 0;
        w.shift[k] = bits;
        bits += wide_ ? 64 - __builtin_clzll(wide_) : 0;
    }
    if (bits < 64) { share(n, GRAIN, threads, by_all, &w); sort_keyed(&own, &w.keyed, &spare, threads); }
    else for (w.axis = 2; w.axis >= 0; w.axis--) { share(n, GRAIN, threads, by_axis, &w); sort_keyed(&own, &w.keyed, &spare, threads); }
    SIZED(&own, w.in, n);
    share(n, GRAIN, threads, put_in, &w);
    SIZED(&own, w.best, n);
    share(n, GRAIN, threads, find_near, &w);
    // Which points are one is found: what found it takes three times what is left to do.
    mem_drop(&own, w.cells);
    LET_GO(&own, w.keyed);
    LET_GO(&own, spare);
    LET_GO(&own, w.in);
    Ids up = {0}, to = {0}, kept = {0};
    SIZED(&own, up, n);
    for (size_t v = 0; v < n; v++) up.p[v] = (uint32_t)v;
    for (size_t v = 0; v < n; v++) {
        if (w.best.p[v] == v) continue;
        uint32_t a = top(up, (uint32_t)v), b = top(up, w.best.p[v]);
        if (a != b) AT(up, a < b ? b : a) = a < b ? a : b;
    }
    SIZED(&own, to, n);
    for (size_t v = 0; v < n; v++) if (top(up, (uint32_t)v) == v) { to.p[v] = (uint32_t)kept.n; PUSH(&own, kept, (uint32_t)v); }
    for (size_t v = 0; v < n; v++) to.p[v] = AT(to, top(up, (uint32_t)v));
    LET_GO(&own, up);
    LET_GO(&own, w.best);
    Mesh o = remap(mem, &own, m, kept, to);
    mem_close(&own);
    return o;
}

Mesh mesh_compact(Mem *mem, const Mesh *m) {
    Mem own;
    mem_open(&own);
    Ids to = {0}, kept = {0};
    SIZED(&own, to, m->at.n);
    FILL(to, UINT32_MAX);
    for (size_t c = 0; c < m->corners.n; c++) AT(to, m->corners.p[c]) = 0;
    for (size_t v = 0; v < m->at.n; v++) if (to.p[v] != UINT32_MAX) { to.p[v] = (uint32_t)kept.n; PUSH(&own, kept, (uint32_t)v); }
    Mesh o = remap(mem, &own, m, kept, to);
    mem_close(&own);
    return o;
}
