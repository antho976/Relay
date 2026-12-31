// What is to be known of a mesh before anyone looks at it: src/edges.rs and src/report.rs of crates/relay-mesh.
#include "base/sort.h"
#include "mesh/mesh.h"

// ---- every edge
EdgeMap edges_of(Mem *mem, const Mesh *m, unsigned threads) {
    Mem own;
    mem_open(&own);
    EdgeMap o = {0};
    size_t n = m->corners.n;
    SIZED(mem, o.corner_face, n);
    SIZED(mem, o.corner_edge, n);
    SIZED(mem, o.corners, n);
    Keyeds keyed = {0}, spare = {0};
    SIZED(&own, keyed, n);
    for (size_t f = 0; f < faces_of(m); f++) {
        uint32_t from = AT(m->from, f), to = AT(m->from, f + 1);
        for (uint32_t c = from; c < to; c++) {
            uint32_t a = AT(m->corners, c), b = AT(m->corners, c + 1 < to ? c + 1 : from);
            AT(o.corner_face, c) = (uint32_t)f;
            AT(keyed, c) = (Keyed){(uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a), c};
        }
    }
    sort_keyed(&own, &keyed, &spare, threads);
    LET_GO(&own, spare);
    for (size_t i = 0; i < n; i++) {
        Keyed k = keyed.p[i];
        if (!i || k.key != keyed.p[i - 1].key) {
            PUSH(mem, o.start, (uint32_t)i);
            PUSH(mem, o.ends, (Edge){{(uint32_t)(k.key >> 32), (uint32_t)k.key}});
        }
        AT(o.corner_edge, k.v) = (uint32_t)o.ends.n - 1;
        AT(o.corners, i) = k.v;
    }
    PUSH(mem, o.start, (uint32_t)n);
    mem_close(&own);
    return o;
}

EdgeKind edge_kind(const EdgeMap *e, const Mesh *m, size_t i) {
    Edge v = AT(e->ends, i);
    if (v.v[0] == v.v[1]) return EDGE_NONE;
    uint32_t from = AT(e->start, i), n = AT(e->start, i + 1) - from;
    if (n == 1) return EDGE_OPEN;
    if (n > 2) return EDGE_CROWDED;
    return AT(m->corners, AT(e->corners, from)) != AT(m->corners, AT(e->corners, from + 1)) ? EDGE_WHOLE : EDGE_FLIPPED;
}

bool edge_twins(const EdgeMap *e, size_t i, uint32_t out[2]) {
    uint32_t from = AT(e->start, i);
    if (AT(e->start, i + 1) - from != 2) return false;
    out[0] = AT(e->corner_face, AT(e->corners, from));
    out[1] = AT(e->corner_face, AT(e->corners, from + 1));
    return true;
}

// ---- edges counted without that: each under its lower point, a few to a point
typedef struct { size_t edges, open, crowded, flipped; bool leaks; Edge leak; } Counts;
LIST(Counts, Many);
LIST(uint64_t, Slots);
typedef struct { Ids start; Slots slots; Many out; size_t n; } Count;
enum { CHUNK = 1 << 14 };

static void count_edges(void *of, size_t from, size_t to) {
    Count *w = of;
    Counts c = {0};
    for (size_t v = from; v < to; v++) {
        uint32_t a = AT(w->start, v), end = AT(w->start, v + 1);
        if (a == end) continue;
        sort_numbers(&AT(w->slots, a), end - a);
        while (a < end) {
            uint64_t hi = AT(w->slots, a) >> 1;
            uint32_t n = 0, forward = 0;
            for (; a < end && AT(w->slots, a) >> 1 == hi; a++) { forward += (uint32_t)(AT(w->slots, a) & 1); n++; }
            c.edges++;
            if (n == 2 && forward == 1) continue;
            if (n == 1) c.open++; else if (n == 2) c.flipped++; else c.crowded++;
            if (!c.leaks) { c.leaks = true; c.leak = (Edge){{(uint32_t)v, (uint32_t)hi}}; }
        }
    }
    AT(w->out, from / CHUNK) = c;
}

static Counts edge_counts(const Mesh *m, unsigned threads) {
    Mem own;
    mem_open(&own);
    Count w = {.n = m->at.n};
    Ids fill = {0};
    SIZED(&own, w.start, w.n + 1);
    SIZED(&own, fill, w.n + 1);
#define EACH(DO) for (size_t f = 0; f < faces_of(m); f++) { \
        uint32_t from = AT(m->from, f), to = AT(m->from, f + 1); \
        if (from == to) continue; \
        uint32_t a = AT(m->corners, to - 1); \
        for (uint32_t c = from; c < to; c++) { uint32_t b = AT(m->corners, c); if (a != b) { DO; } a = b; } }
    EACH(AT(fill, (a < b ? a : b))++)
    uint32_t sum = 0;
    for (size_t v = 0; v <= w.n; v++) { uint32_t n = AT(fill, v); AT(w.start, v) = AT(fill, v) = sum; sum += n; }
    SIZED(&own, w.slots, sum);
    EACH(AT(w.slots, AT(fill, (a < b ? a : b))++) = (uint64_t)(a < b ? b : a) << 1 | (a < b))
#undef EACH
    SIZED(&own, w.out, w.n / CHUNK + 1);
    share(w.n, CHUNK, threads, count_edges, &w);
    Counts all = {0};
    for (size_t i = 0; i < w.out.n; i++) {
        Counts c = w.out.p[i];
        all.edges += c.edges; all.open += c.open; all.crowded += c.crowded; all.flipped += c.flipped;
        if (!all.leaks && c.leaks) { all.leaks = true; all.leak = c.leak; }
    }
    mem_close(&own);
    return all;
}

// ---- the rest
typedef struct { double volume, area; bool flat; } Size;
LIST(Size, Sizes);
typedef struct { const Mesh *m; Sizes out; } Sizing;

static void size_faces(void *of, size_t from, size_t to) {
    Sizing *w = of;
    for (size_t f = from; f < to; f++) {
        D3 way = wide(face_way(w->m, f)), p = {{0., 0., 0.}};
        uint32_t c = AT(w->m->from, f);
        if (c < AT(w->m->from, f + 1)) p = wide(AT(w->m->at, AT(w->m->corners, c)));
        double area = hypot(hypot(way.c[0], way.c[1]), way.c[2]);
        AT(w->out, f) = (Size){ddot(p, way) / 3., area, area < 1e-12};
    }
}

static uint32_t top(Ids up, uint32_t v) { while (AT(up, v) != v) { AT(up, v) = AT(up, AT(up, v)); v = AT(up, v); } return v; }

static Report report(const Mesh *m, Counts c, unsigned threads) {
    Mem own;
    mem_open(&own);
    size_t n = m->at.n, faces = faces_of(m);
    Report r = {.points = n, .faces = faces, .tris = mesh_tris(m), .edges = c.edges, .open = c.open, .crowded = c.crowded, .flipped = c.flipped, .leaks = c.leaks};
    if (c.leaks) r.leak = mul(add(AT(m->at, c.leak.v[0]), AT(m->at, c.leak.v[1])), 0.5f);
    // Shells: points joined by faces.
    Ids up = {0}, shell = {0};
    Flags used = {0};
    SIZED(&own, up, n);
    for (size_t v = 0; v < n; v++) up.p[v] = (uint32_t)v;
    SIZED(&own, used, n);
    for (size_t f = 0; f < faces; f++) {
        uint32_t from = AT(m->from, f), to = AT(m->from, f + 1);
        for (uint32_t k = from; k < to; k++) {
            uint32_t first = AT(m->corners, from), v = AT(m->corners, k);
            AT(used, v) = 1;
            if (k == from) continue;
            uint32_t a = top(up, first), b = top(up, v);
            if (a != b) AT(up, a < b ? b : a) = a < b ? a : b;
        }
    }
    SIZED(&own, shell, n);
    FILL(shell, UINT32_MAX);
    int64_t points_used = 0;
    for (size_t v = 0; v < n; v++) {
        if (!used.p[v]) continue;
        points_used++;
        uint32_t t = top(up, (uint32_t)v);
        if (AT(shell, t) == UINT32_MAX) AT(shell, t) = (uint32_t)r.shells++;
        shell.p[v] = AT(shell, t);
    }
    Sizing w = {.m = m};
    SIZED(&own, w.out, faces);
    share(faces, 2048, threads, size_faces, &w);
    Reals volumes = {0};
    SIZED(&own, volumes, r.shells);
    FILL(volumes, 0.);
    for (size_t f = 0; f < faces; f++) {
        Size s = w.out.p[f];
        r.volume += s.volume; r.area += s.area; r.flat += s.flat;
        uint32_t from = AT(m->from, f);
        if (from < AT(m->from, f + 1)) AT(volumes, AT(shell, AT(m->corners, from))) += s.volume;
    }
    r.closed = !c.open && !c.crowded && !c.flipped && faces;
    if (r.closed) {
        r.genus = (2 * (int64_t)r.shells - (points_used - (int64_t)c.edges + (int64_t)faces)) / 2;
        for (size_t s = 0; s < volumes.n; s++) r.inside_out += volumes.p[s] < 0.;
    }
    Box3 b;
    if (mesh_box(m, &b)) { r.lo = b.lo; r.hi = b.hi; }
    mem_close(&own);
    return r;
}

Report mesh_report(const Mesh *m, unsigned threads) { return report(m, edge_counts(m, threads), threads); }

Report mesh_report_with(const Mesh *m, const EdgeMap *e, unsigned threads) {
    Counts c = {.edges = e->ends.n};
    for (size_t i = 0; i < e->ends.n; i++) {
        EdgeKind k = edge_kind(e, m, i);
        if (k == EDGE_WHOLE || k == EDGE_NONE) continue;
        if (k == EDGE_OPEN) c.open++; else if (k == EDGE_FLIPPED) c.flipped++; else c.crowded++;
        if (!c.leaks) { c.leaks = true; c.leak = AT(e->ends, i); }
    }
    return report(m, c, threads);
}

bool mesh_shut_in(const Mesh *m, Ids piece, uint32_t which) {
    enum { ASKED = 31 };
    V3 at[ASKED];
    int deep[ASKED] = {0};
    size_t many = 0, n = 0, in = 0;
    const size_t faces = faces_of(m);
    if (piece.n != faces) give_up("pieces of another mesh");
    for (size_t f = 0; f < faces; f++) many += piece.p[f] == which;
    if (!many) return false;
    // Middles of its triangles, evenly over it.
    for (size_t f = 0, k = 0; f < faces && n < ASKED; f++) {
        if (piece.p[f] != which || k++ != n * many / ASKED) continue;
        const uint32_t *c = SPAN(m->corners, f * 3, 3);
        at[n++] = mul(add(add(AT(m->at, c[0]), AT(m->at, c[1])), AT(m->at, c[2])), 1.f / 3.f);
    }
    // From each straight along x: how many of the others' walls it goes out by, less those it goes in by.
    for (size_t f = 0; f < faces; f++) {
        if (piece.p[f] == which) continue;
        const uint32_t *c = SPAN(m->corners, f * 3, 3);
        const V3 a = AT(m->at, c[0]), b = AT(m->at, c[1]), d = AT(m->at, c[2]);
        const float lo = leastf(a.c[1], leastf(b.c[1], d.c[1])), hi = mostf(a.c[1], mostf(b.c[1], d.c[1])), low = leastf(a.c[2], leastf(b.c[2], d.c[2])), high = mostf(a.c[2], mostf(b.c[2], d.c[2])), far = mostf(a.c[0], mostf(b.c[0], d.c[0]));
        for (size_t i = 0; i < n; i++) {
            const V3 p = at[i];
            if (p.c[1] < lo || p.c[1] >= hi || p.c[2] < low || p.c[2] >= high || p.c[0] > far) continue;
            const V3 q[3] = {a, b, d};
            double w[3], all = 0., x = 0.;
            for (int k = 0; k < 3; k++) { const V3 e = q[(k + 1) % 3], g = q[(k + 2) % 3]; w[k] = ((double)e.c[1] - (double)p.c[1]) * ((double)g.c[2] - (double)p.c[2]) - ((double)e.c[2] - (double)p.c[2]) * ((double)g.c[1] - (double)p.c[1]); all += w[k]; x += w[k] * (double)q[k].c[0]; }
            if (all == 0. || (all > 0. ? (w[0] < 0. || w[1] < 0. || w[2] < 0.) : (w[0] > 0. || w[1] > 0. || w[2] > 0.)) || x / all <= (double)p.c[0]) continue;
            deep[i] += all > 0. ? 1 : -1;
        }
    }
    for (size_t i = 0; i < n; i++) in += deep[i] > 0;
    return in * 2 > n;
}
