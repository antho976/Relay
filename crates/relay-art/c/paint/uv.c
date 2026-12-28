// src/tex/uv.rs in C. Pieces grow by joining neighbours whose faces still roll out flat together, then neighbours are tried together for
// real, and stay so if they unroll without folding over. Edges the shading breaks at are always cut: a normal map cannot cross one.
#include "paint/uv.h"
#include <float.h>
#include "base/sort.h"
#include "tex/vec.h"

LIST(uint64_t, Longs);
/// Faces that unroll together, in order. `twin`: the corner across the edge that leaves each corner, both counted within the piece
/// (three a face), or NONE where it is cut.
typedef struct { Ids faces, twin; } Piece;
/// A piece unrolled: its corners in metres, and how much it was stretched.
typedef struct { Piece piece; V2s at; float stretch, area; } Flat;
LIST(Flat, Flats);
LIST(Ids, Lists);

static inline uint32_t next(uint32_t c) { return c / 3 * 3 + (c + 1) % 3; }
static inline uint32_t prev(uint32_t c) { return c / 3 * 3 + (c + 2) % 3; }
static inline V2 v2(float x, float y) { return (V2){{x, y}}; }
static inline V3 point_of(const Mesh *m, uint32_t corner) { return AT(m->at, AT(m->corners, corner)); }
static inline float area_of(const Mesh *m, uint32_t f) { return len(face_way(m, f)); }
static uint32_t root(Ids o, uint32_t x) {
    while (AT(o, x) != x) { o.p[x] = AT(o, o.p[x]); x = o.p[x]; }
    return x;
}
/// Both are one from here on, under the lower of them.
static void one(Ids o, uint32_t a, uint32_t b) { a = root(o, a); b = root(o, b); o.p[a > b ? a : b] = a < b ? a : b; }
static Ids each_own(Mem *m, size_t n) { Ids o = {0}; SIZED(m, o, n); for (size_t i = 0; i < n; i++) o.p[i] = (uint32_t)i; return o; }
static Ids ids_of(Mem *m, size_t n, uint32_t x) { Ids o = {0}; SIZED(m, o, n); FILL(o, x); return o; }
static uint64_t to_u64(double x) { return x >= 18446744073709551616. ? UINT64_MAX : x > 0. ? (uint64_t)x : 0; }

// ---- the least of many first, by three numbers one after another
typedef struct { uint64_t a, b, c; } Wait;
LIST(Wait, Waits);
static inline bool sooner(const Wait *x, const Wait *y) { return x->a != y->a ? x->a < y->a : x->b != y->b ? x->b < y->b : x->c < y->c; }
static void wait_put(Mem *m, Waits *h, uint64_t a, uint64_t b, uint64_t c) {
    PUSH(m, *h, (Wait){0});
    Wait w = {a, b, c}, *p = h->p;
    size_t i = h->n - 1;
    for (; i && sooner(&w, &p[(i - 1) / 2]); i = (i - 1) / 2) p[i] = p[(i - 1) / 2];
    p[i] = w;
}
static bool wait_next(Waits *h, Wait *out) {
    if (!h->n) return false;
    Wait *p = h->p, w = p[--h->n];
    *out = h->n ? p[0] : w;
    size_t i = 0, n = h->n;
    for (;;) {
        size_t k = 2 * i + 1;
        if (k >= n) break;
        if (k + 1 < n && sooner(&p[k + 1], &p[k])) k++;
        if (!sooner(&p[k], &w)) break;
        p[i] = p[k];
        i = k;
    }
    if (n) p[i] = w;
    return true;
}
static inline float as_float(uint64_t bits) { uint32_t b = (uint32_t)bits; float x; memcpy(&x, &b, 4); return x; }
static inline uint64_t as_bits(float x) { uint32_t b; memcpy(&b, &x, 4); return b; }

// ---- what a mesh says of itself
typedef struct {
    const Mesh *m;
    size_t faces;
    const V3 *normal, *strip;                      // by corner; all of these NULL where the mesh has none
    const uint32_t *mat, *part, *close;            // by face
    const float *seen, *lay[3];                    // by face; by point
} Sheeted;
static const void *layer_of(const Mesh *m, const char *name, uint32_t kind, uint32_t by) {
    const Layer *l = mesh_layer(m, name);
    if (!l || l->data.kind != kind || l->by != by || data_len(&l->data) != mesh_len(m, by)) return NULL;
    return l->data.u32.p;
}
static Sheeted sheeted(const Mesh *m, Flags on) {
    size_t n = faces_of(m);
    if (m->corners.n != n * 3 || on.n != n) give_up("a surface to lay out that is not of triangles, or not told face by face");
    for (size_t f = 0; f < n; f++) if (m->from.p[f] != f * 3) give_up("a surface to lay out that is not of triangles");
    return (Sheeted){m, n, layer_of(m, "normal", OF_V3, BY_CORNER), layer_of(m, "strip", OF_V3, BY_CORNER),
        layer_of(m, "mat", OF_U32, BY_FACE), layer_of(m, "part", OF_U32, BY_FACE), layer_of(m, "close", OF_U32, BY_FACE), layer_of(m, "seen", OF_F32, BY_FACE),
        {layer_of(m, "mark:lay.u", OF_F32, BY_POINT), layer_of(m, "mark:lay.v", OF_F32, BY_POINT), layer_of(m, "mark:lay.n", OF_F32, BY_POINT)}};
}
/// Which corner lies across each corner's edge, wherever the surface goes on over it.
static Ids twins_of(Mem *mem, const Sheeted *s, Flags on, unsigned threads) {
    Ids twin = ids_of(mem, s->m->corners.n, NONE);
    Mem own;
    mem_open(&own);
    EdgeMap e = edges_of(&own, s->m, threads);
    for (size_t i = 0; i < e.ends.n; i++) {
        if (edge_kind(&e, s->m, i) != EDGE_WHOLE) continue;
        uint32_t a = AT(e.corners, e.start.p[i]), b = AT(e.corners, e.start.p[i] + 1), f = a / 3, g = b / 3;
        if (!on.p[f] || !on.p[g] || (s->mat && s->mat[f] != s->mat[g]) || (s->part && s->part[f] != s->part[g]) || (s->close && s->close[f] != s->close[g])) continue;
        if (s->normal && (dot(s->normal[a], s->normal[next(b)]) < 0.999f || dot(s->normal[next(a)], s->normal[b]) < 0.999f)) continue;
        twin.p[a] = b;
        twin.p[b] = a;
    }
    mem_close(&own);
    return twin;
}

Ids uv_twins(Mem *m, const Mesh *mesh, Flags on, unsigned threads) { Sheeted s = sheeted(mesh, on); return twins_of(m, &s, on, threads); }

// ------------------------------------------------------------------ cutting

/// How far a set of directions is from lying in one plane through the middle: 0 for a flat face or a cylinder, a third for a ball. The
/// sums of area, direction and direction by direction.
typedef struct { double c[7]; } Spread;
LIST(Spread, Spreads);
static Spread spread_of(V3 n3, float area) {
    double n[3] = {(double)n3.c[0], (double)n3.c[1], (double)n3.c[2]}, a = (double)area;
    return (Spread){{a, a * n[0] * n[0], a * n[1] * n[1], a * n[2] * n[2], a * n[0] * n[1], a * n[1] * n[2], a * n[0] * n[2]}};
}
static inline Spread both(const Spread *a, const Spread *b) { Spread o; for (int k = 0; k < 7; k++) o.c[k] = a->c[k] + b->c[k]; return o; }
/// The least eigenvalue of the directions' square, by its closed form.
static double round_of(const Spread *s) {
    double a = s->c[0];
    if (a <= 0.) return 0.;
    double xx = s->c[1] / a, yy = s->c[2] / a, zz = s->c[3] / a, xy = s->c[4] / a, yz = s->c[5] / a, xz = s->c[6] / a;
    double q = (xx + yy + zz) / 3., off = xy * xy + yz * yz + xz * xz;
    double p = sqrt(((xx - q) * (xx - q) + (yy - q) * (yy - q) + (zz - q) * (zz - q) + 2. * off) / 6.);
    if (p < 1e-12) return q;
    double bx = (xx - q) / p, by = (yy - q) / p, bz = (zz - q) / p, cx = xy / p, cy = yz / p, cz = xz / p;
    double r = (bx * (by * bz - cy * cy) - cx * (cx * bz - cy * cz) + cz * (cx * cy - by * cz)) / 2.;
    return most(q + 2. * p * cos((acos(within(r, -1., 1.)) + 6.28318530717958647692528676655900577) / 3.), 0.);
}
/// Past this the faces of a piece go too many ways to unroll well.
static const double ROUND = 0.06;
/// Two faces are in one plane when their directions are this near.
static const float PLANE = 0.99999f;

/// Who a piece has round it, by number, and how long the edge between them is.
typedef struct { uint32_t of; double l; } Beside;
LIST(Beside, Besides);
LIST(Besides, BesideLists);
typedef struct { Mem *m; Beside *p; size_t left; } Store;
static void besides_room(Store *s, Besides *b, size_t want) {
    if (want <= b->cap) return;
    size_t cap = b->cap * 2 > want ? b->cap * 2 : want;
    if (cap < 4) cap = 4;
    if (cap > s->left) {
        size_t got = 0;
        s->p = mem_grow(s->m, NULL, &got, cap > 4096 ? cap : 4096, sizeof *s->p);
        s->left = got;
    }
    copy(s->p, b->p, b->n * sizeof *b->p);
    b->p = s->p;
    b->cap = cap;
    s->p += cap;
    s->left -= cap;
}
static size_t beside_place(const Besides *b, uint32_t of) {
    size_t lo = 0, hi = b->n;
    while (lo < hi) { size_t k = (lo + hi) / 2; if (b->p[k].of < of) lo = k + 1; else hi = k; }
    return lo;
}
static void beside_add(Store *s, Besides *b, uint32_t of, double l) {
    size_t i = beside_place(b, of);
    if (i < b->n && b->p[i].of == of) { b->p[i].l += l; return; }
    besides_room(s, b, b->n + 1);
    memmove(b->p + i + 1, b->p + i, (b->n - i) * sizeof *b->p);
    b->p[i] = (Beside){of, l};
    b->n++;
}
static void beside_drop(Besides *b, uint32_t of) {
    size_t i = beside_place(b, of);
    if (i >= b->n || b->p[i].of != of) return;
    b->n--;
    memmove(b->p + i, b->p + i + 1, (b->n - i) * sizeof *b->p);
}

static double cost_of(const Spread *spread, const double *rim, uint32_t a, uint32_t b, double l, double upto) {
    Spread s = both(&spread[a], &spread[b]);
    return round_of(&s) + 0.2 * upto * (1. - least(l / most(least(rim[a], rim[b]), 1e-12), 1.));
}
/// Faces of a piece joined into smaller ones, cheapest join first, up to so round: each one's faces in order, by the lowest of them.
static Lists grow(Mem *mem, const Sheeted *sh, const Piece *piece, double upto) {
    Mem own;
    mem_open(&own);
    const Mesh *m = sh->m;
    size_t faces = piece->faces.n;
    V3s raw = {0}, way = {0};
    SIZED(&own, raw, faces);
    SIZED(&own, way, faces);
    for (size_t f = 0; f < faces; f++) { raw.p[f] = face_way(m, piece->faces.p[f]); way.p[f] = unit(raw.p[f]); }
    Ids owner = each_own(&own, faces);
    // Faces in one plane are one from the start.
    for (size_t c = 0; c < piece->twin.n; c++) {
        uint32_t t = piece->twin.p[c];
        if (t != NONE && (uint32_t)c < t && dot(way.p[c / 3], AT(way, t / 3)) > PLANE) one(owner, (uint32_t)(c / 3), t / 3);
    }
    Spreads spread = {0};
    Reals rim = {0};
    BesideLists near = {0};
    Store store = {&own, NULL, 0};
    SIZED(&own, spread, faces);
    SIZED(&own, rim, faces);
    SIZED(&own, near, faces);
    memset(spread.p, 0, faces * sizeof *spread.p);
    memset(rim.p, 0, faces * sizeof *rim.p);
    for (uint32_t f = 0; f < faces; f++) {
        uint32_t o = root(owner, f);
        Spread s = spread_of(way.p[f], len(raw.p[f]));
        spread.p[o] = both(&spread.p[o], &s);
        for (uint32_t k = 0; k < 3; k++) {
            uint32_t t = AT(piece->twin, f * 3 + k), other = t == NONE ? NONE : root(owner, t / 3);
            if (other == o) continue;
            uint32_t c = piece->faces.p[f] * 3;
            double l = (double)len(sub(point_of(m, c + k), point_of(m, c + (k + 1) % 3)));
            rim.p[o] += l;
            if (other != NONE) beside_add(&store, &near.p[o], other, l);
        }
    }
    Ids born = ids_of(&own, faces, 0);
    Waits heap = {0};
#define WAITING(c, x, y) wait_put(&own, &heap, to_u64((c) * 1e9), (uint64_t)(x) << 32 | (y), (uint64_t)AT(born, x) << 32 | AT(born, y))
    for (uint32_t a = 0; a < faces; a++) for (size_t i = 0; i < near.p[a].n; i++) {
        Beside b = near.p[a].p[i];
        if (a < b.of) WAITING(cost_of(spread.p, rim.p, a, b.of, b.l, upto), a, b.of);
    }
    const uint64_t last = to_u64(upto * 1e9);
    for (Wait w; wait_next(&heap, &w);) {
        uint32_t i = (uint32_t)(w.b >> 32), j = (uint32_t)w.b;
        if (owner.p[i] != i || owner.p[j] != j || born.p[i] != (uint32_t)(w.c >> 32) || born.p[j] != (uint32_t)w.c) continue;
        if (w.a > last) break;
        bool first = near.p[i].n >= near.p[j].n;
        uint32_t keep = first ? i : j, gone = first ? j : i;
        Besides *k = &near.p[keep], g = near.p[gone];
        size_t at = beside_place(k, gone);
        double shared = at < k->n && k->p[at].of == gone ? k->p[at].l : 0.;
        owner.p[gone] = keep;
        spread.p[keep] = both(&spread.p[keep], &spread.p[gone]);
        rim.p[keep] = most(rim.p[keep] + rim.p[gone] - 2. * shared, 1e-9);
        born.p[keep]++;
        near.p[gone] = (Besides){0};
        for (size_t x = 0; x < g.n; x++) {
            Beside o = g.p[x];
            beside_drop(&AT(near, o.of), gone);
            if (o.of != keep) { beside_add(&store, k, o.of, o.l); beside_add(&store, &near.p[o.of], keep, o.l); }
        }
        for (size_t x = 0; x < k->n; x++) {
            uint32_t o = k->p[x].of;
            double c = cost_of(spread.p, rim.p, keep, o, k->p[x].l, upto);
            if (c <= upto) WAITING(c, keep < o ? keep : o, keep > o ? keep : o);
        }
    }
#undef WAITING
    Lists out = {0};
    Ids name = ids_of(&own, faces, NONE), many = ids_of(&own, faces, 0);
    for (uint32_t f = 0; f < faces; f++) many.p[root(owner, f)]++;
    for (uint32_t f = 0; f < faces; f++) if (many.p[f]) { name.p[f] = (uint32_t)out.n; Ids l = {0}; SIZED(mem, l, many.p[f]); l.n = 0; PUSH(mem, out, l); }
    for (uint32_t f = 0; f < faces; f++) { Ids *l = &AT(out, name.p[root(owner, f)]); l->p[l->n++] = piece->faces.p[f]; }
    mem_close(&own);
    return out;
}

/// `faces` go up from the first to the last.
static Piece piece_new(Mem *mem, Ids faces, Ids twin) {
    Piece p = {.faces = faces};
    SIZED(mem, p.twin, faces.n * 3);
    if (!faces.n) return p;
    Mem own;
    mem_open(&own);
    // Where a face is in the piece: looked up in a table where they lie near one another, else sought.
    uint32_t lo = faces.p[0];
    size_t span = (size_t)(faces.p[faces.n - 1] - lo) + 1;
    Ids table = {0};
    if (span <= faces.n * 32 + 64) { table = ids_of(&own, span, NONE); for (size_t i = 0; i < faces.n; i++) AT(table, faces.p[i] - lo) = (uint32_t)i; }
    for (size_t c = 0; c < p.twin.n; c++) {
        uint32_t t = AT(twin, (size_t)faces.p[c / 3] * 3 + c % 3), f = t / 3, at = NONE;
        if (t == NONE || f < lo || f - lo >= span) { p.twin.p[c] = NONE; continue; }
        if (table.n) at = table.p[f - lo];
        else {
            size_t a = 0, b = faces.n;
            while (a < b) { size_t k = (a + b) / 2; if (faces.p[k] < f) a = k + 1; else b = k; }
            if (a < faces.n && faces.p[a] == f) at = (uint32_t)a;
        }
        p.twin.p[c] = at == NONE ? NONE : at * 3 + t % 3;
    }
    mem_close(&own);
    return p;
}
static Piece piece_copy(Mem *mem, const Piece *p) {
    Piece o = {0};
    SIZED(mem, o.faces, p->faces.n);
    SIZED(mem, o.twin, p->twin.n);
    copy(o.faces.p, p->faces.p, p->faces.n * 4);
    copy(o.twin.p, p->twin.p, p->twin.n * 4);
    return o;
}
/// Each corner's point of the piece: corners that meet over uncut edges are one.
static Ids points_of(Mem *mem, const Piece *p, size_t *count) {
    size_t n = p->twin.n;
    Ids to = each_own(mem, n), name = ids_of(mem, n, NONE), out = {0};
    for (uint32_t c = 0; c < n; c++) {
        uint32_t t = p->twin.p[c];
        if (t != NONE && c < t) { one(to, c, next(t)); one(to, next(c), t); }
    }
    SIZED(mem, out, n);
    uint32_t many = 0;
    for (uint32_t c = 0; c < n; c++) {
        uint32_t r = root(to, c);
        if (name.p[r] == NONE) name.p[r] = many++;
        out.p[c] = name.p[r];
    }
    *count = many;
    return out;
}
/// Its rims, each a round of corners whose edges have nothing across them; rim r is `at[from[r]]` up to `at[from[r + 1]]`.
typedef struct { Ids at, from; } Rims;
static Rims rims_of(Mem *mem, const Piece *p) {
    Rims o = {0};
    Flags done = {0};
    SIZED(mem, done, p->twin.n);
    memset(done.p, 0, done.n);
    for (uint32_t c = 0; c < p->twin.n; c++) {
        if (p->twin.p[c] != NONE || done.p[c]) continue;
        PUSH(mem, o.from, (uint32_t)o.at.n);
        for (uint32_t at = c; !AT(done, at);) {
            done.p[at] = 1;
            PUSH(mem, o.at, at);
            // Ring the point the edge ends at, to the next one with nothing across.
            at = next(at);
            while (AT(p->twin, at) != NONE) at = next(p->twin.p[at]);
        }
    }
    PUSH(mem, o.from, (uint32_t)o.at.n);
    return o;
}

/// The piece opened until it is one sheet with one rim; false when it must be split.
static bool opened(const Sheeted *sh, Piece *p) {
    const Mesh *m = sh->m;
    size_t n = p->twin.n;
    for (;;) {
        Mem own;
        mem_open(&own);
        int is = -1;
        size_t count, edge = 0;
        Ids point = points_of(&own, p, &count);
        Rims rims = rims_of(&own, p);
        size_t many = rims.from.n - 1;
        for (size_t c = 0; c < n; c++) edge += p->twin.p[c] == NONE;
        int64_t around = (int64_t)count - (int64_t)((n + edge) / 2) + (int64_t)p->faces.n;
        if (!many || around != 2 - (int64_t)many) is = 0;
        else if (many == 1) is = 1;
        if (is >= 0) { mem_close(&own); return is; }
        // The shortest way from the first rim to another, rather along the back and underneath.
        Ids from = ids_of(&own, count + 1, 0), out = {0}, by = ids_of(&own, count, NONE);
        SIZED(&own, out, n);
        for (size_t c = 0; c < n; c++) AT(from, point.p[c] + 1)++;
        for (size_t v = 0; v < count; v++) from.p[v + 1] += from.p[v];
        for (size_t c = n; c-- > 0;) out.p[--from.p[point.p[c] + 1]] = (uint32_t)c;
        // Each point's corners begin at from[v + 1] now, and the last ends at n.
        PUSH(&own, from, (uint32_t)n);
        Flags goal = {0};
        SIZED(&own, goal, count);
        memset(goal.p, 0, count);
        for (size_t i = rims.from.p[1]; i < rims.at.n; i++) AT(goal, point.p[rims.at.p[i]]) = 1;
        Floats far = {0};
        SIZED(&own, far, count);
        FILL(far, FLT_MAX);
        Waits heap = {0};
        for (size_t i = 0; i < rims.from.p[1]; i++) { uint32_t v = point.p[rims.at.p[i]]; AT(far, v) = 0.f; wait_put(&own, &heap, v, 0, 0); }
        uint32_t end = NONE;
        for (Wait w; wait_next(&heap, &w);) {
            float d = as_float(w.a >> 32);
            uint32_t v = (uint32_t)w.a;
            if (d > far.p[v]) continue;
            if (goal.p[v]) { end = v; break; }
            for (uint32_t i = from.p[v + 1]; i < from.p[v + 2]; i++) {
                uint32_t c = out.p[i];
                V3 way = unit(face_way(m, p->faces.p[c / 3]));
                float shown = 1.f + 0.35f * (way.c[2] * 0.7f - way.c[1] * 0.7f);
                // Along the edge leaving here, and along the one that arrives.
                for (int k = 0; k < 2; k++) {
                    uint32_t e = k ? prev(c) : c, to = point.p[k ? e : next(c)], f = p->faces.p[e / 3] * 3;
                    float g = d + len(sub(point_of(m, f + next(e) % 3), point_of(m, f + e % 3))) * shown + 1e-9f;
                    if (g < far.p[to]) { far.p[to] = g; by.p[to] = e; wait_put(&own, &heap, as_bits(g) << 32 | to, 0, 0); }
                }
            }
        }
        size_t cut = 0;
        if (end != NONE) for (uint32_t at = end; AT(by, at) != NONE;) {
            uint32_t e = by.p[at], t = p->twin.p[e];
            if (t != NONE) { p->twin.p[t] = NONE; p->twin.p[e] = NONE; cut++; }
            uint32_t a = point.p[e], b = point.p[next(e)];
            at = a == at ? b : a;
        }
        mem_close(&own);
        if (!cut) return false;
    }
}

/// Whether a few flat sides make up most of it.
static bool sided(const Sheeted *sh, const Piece *p) {
    Mem own;
    mem_open(&own);
    Lists sides = grow(&own, sh, p, 0.);
    Keyeds k = {0}, spare = {0};
    Floats area = {0};
    SIZED(&own, k, sides.n);
    SIZED(&own, area, sides.n);
    for (size_t i = 0; i < sides.n; i++) {
        float a = -0.f;
        for (size_t f = 0; f < sides.p[i].n; f++) a += area_of(sh->m, sides.p[i].p[f]);
        area.p[i] = a;
        k.p[i] = (Keyed){~((uint32_t)rank(a) ^ 0x80000000u), (uint32_t)i};
    }
    sort_keyed(&own, &k, &spare, 1);
    float few = -0.f, all = -0.f;
    for (size_t i = 0; i < k.n; i++) { float a = area.p[k.p[i].v]; if (i < 6) few += a; all += a; }
    mem_close(&own);
    return few > 0.6f * all;
}

typedef struct { const Piece *own; V3s mids, ways; } Halving;
/// How far every face is from the nearest of `from`, and which of them that is.
static void walk(Mem *mem, const Halving *h, const uint32_t *from, uint32_t many, Floats far, Ids of) {
    FILL(far, FLT_MAX);
    FILL(of, 0);
    Waits heap = {0};
    for (uint32_t k = 0; k < many; k++) { AT(far, from[k]) = 0.f; AT(of, from[k]) = k; wait_put(mem, &heap, from[k], k, 0); }
    for (Wait w; wait_next(&heap, &w);) {
        float d = as_float(w.a >> 32);
        uint32_t f = (uint32_t)w.a;
        if (d > far.p[f]) continue;
        for (size_t c = 0; c < 3; c++) {
            uint32_t t = h->own->twin.p[f * 3 + c], g = t / 3;
            if (t == NONE) continue;
            float e = d + len(sub(h->mids.p[f], h->mids.p[g])) * (1.f + 3.f * (1.f - dot(h->ways.p[f], h->ways.p[g]))) + 1e-9f;
            if (e < far.p[g]) { far.p[g] = e; of.p[g] = (uint32_t)w.b; wait_put(mem, &heap, as_bits(e) << 32 | g, w.b, 0); }
        }
    }
}
static uint32_t farthest(Floats far) {
    uint32_t at = 0;
    for (uint32_t i = 1; i < far.n; i++) if (rank(leastf(far.p[i], FLT_MAX / 2.f)) > rank(leastf(far.p[at], FLT_MAX / 2.f))) at = i;
    return at;
}
/// Two halves, each the faces nearer one of its two ends. `twin`: from before it was opened, for a cut is no way round.
static void halves(Mem *mem, const Sheeted *sh, Ids faces, Ids twin, Ids out[2]) {
    out[0] = out[1] = (Ids){0};
    if (!faces.n) return;
    Mem own;
    mem_open(&own);
    size_t n = faces.n;
    Piece p = piece_new(&own, faces, twin);
    Halving h = {.own = &p};
    SIZED(&own, h.mids, n);
    SIZED(&own, h.ways, n);
    for (size_t i = 0; i < n; i++) {
        V3 s = v3(0.f, 0.f, 0.f);
        for (uint32_t k = 0; k < 3; k++) s = add(s, point_of(sh->m, faces.p[i] * 3 + k));
        h.mids.p[i] = mul(s, 1.f / 3.f);
        h.ways.p[i] = unit(face_way(sh->m, faces.p[i]));
    }
    Floats far = {0};
    SIZED(&own, far, n);
    Ids of = ids_of(&own, n, 0);
    uint32_t end[2] = {0, 0};
    walk(&own, &h, &end[0], 1, far, of);
    end[0] = farthest(far);
    walk(&own, &h, &end[0], 1, far, of);
    end[1] = farthest(far);
    if (end[0] == end[1]) for (size_t i = 0; i < n; i++) of.p[i] = i > 0;
    else walk(&own, &h, end, 2, far, of);
    for (size_t i = 0; i < n; i++) PUSH(mem, out[of.p[i] == 1], faces.p[i]);
    mem_close(&own);
}

// ------------------------------------------------------------------ unrolling

typedef struct { D2 p[3]; } Own;           // a face laid flat by itself, its first corner at the origin
LIST(Own, Owns);
static inline D2 d2(double x, double y) { return (D2){{x, y}}; }
static Own alone(V3 a, V3 b, V3 c) {
    D3 e = wide(sub(b, a)), g = wide(sub(c, a));
    double l = most(sqrt(e.c[0] * e.c[0] + e.c[1] * e.c[1] + e.c[2] * e.c[2]), 1e-12);
    double x = (e.c[0] * g.c[0] + e.c[1] * g.c[1] + e.c[2] * g.c[2]) / l;
    double y = sqrt(most((g.c[0] * g.c[0] + g.c[1] * g.c[1] + g.c[2] * g.c[2]) - x * x, 0.));
    return (Own){{d2(0., 0.), d2(l, 0.), d2(x, y)}};
}
static Owns alone_all(Mem *mem, const Mesh *m, const Piece *p) {
    Owns o = {0};
    SIZED(mem, o, p->faces.n);
    for (size_t f = 0; f < o.n; f++) { uint32_t c = p->faces.p[f] * 3; o.p[f] = alone(point_of(m, c), point_of(m, c + 1), point_of(m, c + 2)); }
    return o;
}
static inline double own_area(const Own *o) { return o->p[1].c[0] * o->p[2].c[1] / 2.; }

// ---- pairs in order, as the Rust's `sort_unstable_by_key` leaves them (core of 1.100): those alike are summed in the order it has them in
typedef struct { uint64_t key; double w; } Pair;
LIST(Pair, Pairs);
static inline void pair_swap(Pair *v, size_t i, size_t j) { Pair t = v[i]; v[i] = v[j]; v[j] = t; }
static void pairs_insert(Pair *v, size_t n) {
    for (size_t i = 1; i < n; i++) {
        Pair x = v[i];
        size_t j = i;
        for (; j && x.key < v[j - 1].key; j--) v[j] = v[j - 1];
        v[j] = x;
    }
}
static void pairs_heap(Pair *v, size_t n) {
    for (size_t i = n + n / 2; i-- > 0;) {
        size_t at = 0, end = i < n ? i : n;
        if (i >= n) at = i - n; else pair_swap(v, 0, i);
        for (;;) {
            size_t k = 2 * at + 1;
            if (k >= end) break;
            if (k + 1 < end) k += v[k].key < v[k + 1].key;
            if (!(v[at].key < v[k].key)) break;
            pair_swap(v, at, k);
            at = k;
        }
    }
}
/// Those below the pivot to the front (or, `same`, those no higher), and the pivot behind them: where it is then.
static size_t pairs_part(Pair *v, size_t n, size_t pivot, bool same) {
    pair_swap(v, 0, pivot);
    uint64_t p = v[0].key;
    size_t low = 0;
    if (n > 1) {
        Pair *w = v + 1, held = w[0];
        size_t gap = 0;
        for (size_t right = 1; right < n; right++) {
            Pair x = right < n - 1 ? w[right] : held;
            w[gap] = w[low];
            w[low] = x;
            gap = right;
            low += same ? x.key <= p : x.key < p;
        }
    }
    pair_swap(v, 0, low);
    return low;
}
static size_t pairs_mid(const Pair *v, size_t a, size_t b, size_t c, size_t n) {
    if (n * 8 >= 64) {
        size_t e = n / 8;
        a = pairs_mid(v, a, a + e * 4, a + e * 7, e);
        b = pairs_mid(v, b, b + e * 4, b + e * 7, e);
        c = pairs_mid(v, c, c + e * 4, c + e * 7, e);
    }
    bool x = v[a].key < v[b].key, y = v[a].key < v[c].key;
    if (x != y) return a;
    return (v[b].key < v[c].key) != x ? c : b;
}
static void pairs_quick(Pair *v, size_t n, const uint64_t *above, unsigned limit) {
    uint64_t was = 0;
    for (;;) {
        if (n <= 32) { pairs_insert(v, n); return; }
        if (!limit) { pairs_heap(v, n); return; }
        limit--;
        size_t e = n / 8, pivot = pairs_mid(v, 0, e * 4, e * 7, n < 64 ? 0 : e);
        // As low as the one before it, it is the lowest there is: all that are the same go together.
        if (above && !(*above < v[pivot].key)) {
            size_t k = pairs_part(v, n, pivot, true) + 1;
            v += k; n -= k;
            above = NULL;
            continue;
        }
        size_t k = pairs_part(v, n, pivot, false);
        pairs_quick(v, k, above, limit);
        was = v[k].key;
        above = &was;
        v += k + 1; n -= k + 1;
    }
}
void uv_pairs_sort(void *pairs, size_t n);
void uv_pairs_sort(void *pairs, size_t n) {
    Pair *v = pairs;
    if (n < 2) return;
    if (n <= 20) { pairs_insert(v, n); return; }
    size_t run = 2;
    bool down = v[1].key < v[0].key;
    while (run < n && (v[run].key < v[run - 1].key) == down) run++;
    if (run == n) { if (down) for (size_t i = 0; i < n / 2; i++) pair_swap(v, i, n - 1 - i); return; }
    pairs_quick(v, n, NULL, 2 * (63 - (unsigned)__builtin_clzll(n | 1)));
}

typedef struct { D3 k; } Three;
LIST(Three, Threes);
typedef struct { Ids row, col; Reals val, diag; } Rows;
static void rows_times(const Rows *r, const D2 *x, D2 *out) {
    const uint32_t *col = r->col.p;
    const double *val = r->val.p;
    for (size_t i = 0; i < r->diag.n; i++) {
        double s0 = r->diag.p[i] * x[i].c[0], s1 = r->diag.p[i] * x[i].c[1];
        for (size_t e = r->row.p[i], end = r->row.p[i + 1]; e < end; e++) {
            const D2 *y = &x[col[e]];
            s0 -= val[e] * y->c[0];
            s1 -= val[e] * y->c[1];
        }
        out[i] = d2(s0, s1);
    }
}
static double cot_of(const Own *o, int k) {
    D2 a = o->p[k], b = o->p[(k + 1) % 3], c = o->p[(k + 2) % 3];
    double e0 = b.c[0] - a.c[0], e1 = b.c[1] - a.c[1], g0 = c.c[0] - a.c[0], g1 = c.c[1] - a.c[1];
    return within((e0 * g0 + e1 * g1) / most(fabs(e0 * g1 - e1 * g0), 1e-18), 0.02, 40.) / 2.;
}
/// Made as rigid as it can be: every face turned to fit and the points put between them, over and over. `point`: which point each corner
/// is, all below at.n; `side`: about how wide it all is.
static void rigid(Owns own, Ids point, D2s at, int rounds, double side) {
    if (rounds <= 0) return;
    Mem mem;
    mem_open(&mem);
    size_t faces = own.n, count = at.n;
    // Half the cotangent of each corner's angle, kept above zero so no point is pushed over its neighbours.
    Threes weight = {0};
    Pairs pairs = {0};
    SIZED(&mem, weight, faces);
    SIZED(&mem, pairs, faces * 6);
    for (size_t f = 0; f < faces; f++) {
        for (int k = 0; k < 3; k++) weight.p[f].k.c[k] = cot_of(&own.p[f], (k + 2) % 3);
        for (size_t k = 0; k < 3; k++) {
            uint64_t i = AT(point, f * 3 + k), j = AT(point, f * 3 + (k + 1) % 3);
            double w = weight.p[f].k.c[k];
            pairs.p[f * 6 + k * 2] = (Pair){i << 32 | j, w};
            pairs.p[f * 6 + k * 2 + 1] = (Pair){j << 32 | i, w};
        }
    }
    uv_pairs_sort(pairs.p, pairs.n);
    // The matrix by rows: each point's neighbours, both sides of an edge as one.
    Rows r = {0};
    SIZED(&mem, r.row, count + 1);
    SIZED(&mem, r.col, pairs.n);
    SIZED(&mem, r.val, pairs.n);
    SIZED(&mem, r.diag, count);
    FILL(r.row, 0);
    FILL(r.diag, 0.);
    size_t n = 0;
    for (size_t x = 0; x < pairs.n; x++) {
        Pair p = pairs.p[x];
        uint32_t i = (uint32_t)(p.key >> 32);
        if (x && p.key == pairs.p[x - 1].key) r.val.p[n - 1] += p.w;
        else { r.col.p[n] = (uint32_t)p.key; r.val.p[n++] = p.w; AT(r.row, (size_t)i + 1)++; }
        AT(r.diag, i) += p.w;
    }
    for (size_t i = 0; i < count; i++) r.row.p[i + 1] += r.row.p[i];
    D2s lists[6] = {{0}};
    for (int i = 0; i < 6; i++) SIZED(&mem, lists[i], count);
    D2 *b = lists[0].p, *res = lists[1].p, *z = lists[2].p, *p = lists[3].p, *ap = lists[4].p, *from = lists[5].p, *x = at.p;
    const uint32_t *pt = point.p;
    for (int round = 0; round < rounds; round++) {
        memset(b, 0, count * sizeof *b);
        for (size_t f = 0; f < faces; f++) {
            const Own *o = &own.p[f];
            const double *w = weight.p[f].k.c;
            D2 u[3] = {x[pt[f * 3]], x[pt[f * 3 + 1]], x[pt[f * 3 + 2]]};
            double c = 0., s = 0.;
            for (int k = 0; k < 3; k++) {
                int j = (k + 1) % 3;
                double x0 = o->p[k].c[0] - o->p[j].c[0], x1 = o->p[k].c[1] - o->p[j].c[1], y0 = u[k].c[0] - u[j].c[0], y1 = u[k].c[1] - u[j].c[1];
                c += w[k] * (x0 * y0 + x1 * y1);
                s += w[k] * (x0 * y1 - x1 * y0);
            }
            double l = most(sqrt(c * c + s * s), 1e-30);
            c /= l; s /= l;
            for (size_t k = 0; k < 3; k++) {
                size_t j = (k + 1) % 3;
                double x0 = o->p[k].c[0] - o->p[j].c[0], x1 = o->p[k].c[1] - o->p[j].c[1], t0 = w[k] * (c * x0 - s * x1), t1 = w[k] * (s * x0 + c * x1);
                D2 *bi = &b[pt[f * 3 + k]], *bj = &b[pt[f * 3 + j]];
                // All four are read before any is written: a face may have one point twice.
                D2 i2 = d2(bi->c[0] + t0, bi->c[1] + t1), j2 = d2(bj->c[0] - t0, bj->c[1] - t1);
                *bi = i2; *bj = j2;
            }
        }
        // Conjugate gradients from where the points are.
        rows_times(&r, x, ap);
        double rz[2] = {0., 0.};
        for (size_t i = 0; i < count; i++) {
            double under = most(r.diag.p[i], 1e-30);
            for (int k = 0; k < 2; k++) {
                res[i].c[k] = b[i].c[k] - ap[i].c[k];
                p[i].c[k] = z[i].c[k] = res[i].c[k] / under;
                rz[k] += res[i].c[k] * z[i].c[k];
            }
        }
        double first[2] = {rz[0], rz[1]};
        memcpy(from, x, count * sizeof *x);
        for (int turn = 0; turn < 80; turn++) {
            if (rz[0] <= first[0] * 1e-4 + 1e-24 && rz[1] <= first[1] * 1e-4 + 1e-24) break;
            rows_times(&r, p, ap);
            double pap[2] = {0., 0.}, to[2] = {0., 0.}, a[2], g[2];
            for (size_t i = 0; i < count; i++) { pap[0] += p[i].c[0] * ap[i].c[0]; pap[1] += p[i].c[1] * ap[i].c[1]; }
            for (int k = 0; k < 2; k++) a[k] = pap[k] > 1e-30 ? rz[k] / pap[k] : 0.;
            for (size_t i = 0; i < count; i++) {
                double under = most(r.diag.p[i], 1e-30);
                for (int k = 0; k < 2; k++) {
                    x[i].c[k] += a[k] * p[i].c[k];
                    res[i].c[k] -= a[k] * ap[i].c[k];
                    z[i].c[k] = res[i].c[k] / under;
                    to[k] += res[i].c[k] * z[i].c[k];
                }
            }
            for (int k = 0; k < 2; k++) g[k] = rz[k] > 1e-30 ? to[k] / rz[k] : 0.;
            for (size_t i = 0; i < count; i++) for (int k = 0; k < 2; k++) p[i].c[k] = z[i].c[k] + g[k] * p[i].c[k];
            rz[0] = to[0]; rz[1] = to[1];
        }
        double moved = 0.;
        for (size_t i = 0; i < count; i++) moved = most(moved, most(fabs(x[i].c[0] - from[i].c[0]), fabs(x[i].c[1] - from[i].c[1])));
        if (moved < side * 1e-3) break;
    }
    mem_close(&mem);
}

/// How much a face is pulled one way or squeezed the other: 1 is not at all.
static float pull(const Own *o, const D2 u[3]) {
    double l = most(o->p[1].c[0], 1e-15), x = o->p[2].c[0], y = most(o->p[2].c[1], 1e-15);
    double a = (u[1].c[0] - u[0].c[0]) / l, c = (u[1].c[1] - u[0].c[1]) / l;
    double b = (u[2].c[0] - u[0].c[0] - a * x) / y, d = (u[2].c[1] - u[0].c[1] - c * x) / y;
    double p = hypot(a + d, c - b), q = hypot(a - d, c + b), big = (p + q) / 2., small = fabs((p - q) / 2.);
    return (float)most(big, 1. / most(small, 1e-6));
}

/// How far c lies to the left of the line from a to b, and 0 when no more than a hair.
static inline double left_of(D2 a, D2 b, D2 c, double hair) {
    double x = b.c[0] - a.c[0], y = b.c[1] - a.c[1];
    double far = (x * (c.c[1] - a.c[1]) - y * (c.c[0] - a.c[0])) / most(hypot(x, y), 1e-30);
    return fabs(far) > hair ? far : 0.;
}
static inline int32_t cell_on(double x, int32_t last) { int64_t i = whole(x); return i < 0 ? 0 : i > last ? last : (int32_t)i; }
/// Whether any two of these lines between points cross.
static bool crosses(Edges rim, D2s at) {
    if (rim.n < 4) return false;
    double lo[2] = {DBL_MAX, DBL_MAX}, hi[2] = {-DBL_MAX, -DBL_MAX}, along = 0.;
    for (size_t i = 0; i < rim.n; i++) {
        D2 a = AT(at, rim.p[i].v[0]), b = AT(at, rim.p[i].v[1]);
        for (int k = 0; k < 2; k++) { lo[k] = least(least(lo[k], a.c[k]), b.c[k]); hi[k] = most(most(hi[k], a.c[k]), b.c[k]); }
        along += hypot(a.c[0] - b.c[0], a.c[1] - b.c[1]);
    }
    double wide_ = most(hi[0] - lo[0], hi[1] - lo[1]);
    double cell = most(most(along / (double)rim.n * 1.5, wide_ / 256.), 1e-9), hair = wide_ * 2e-5;
    // No cell is so small that there are more than these.
    int32_t last[2] = {cell_on((hi[0] - lo[0]) / cell, 257), cell_on((hi[1] - lo[1]) / cell, 257)};
    Mem own;
    mem_open(&own);
    Ids head = ids_of(&own, (size_t)(last[0] + 1) * (size_t)(last[1] + 1), NONE);
    LIST(Edge, Links);
    Links links = {0};                 // a line, and the one put in the cell before it
    bool found = false;
    for (uint32_t i = 0; i < rim.n && !found; i++) {
        Edge e = rim.p[i];
        D2 a = at.p[e.v[0]], b = at.p[e.v[1]];
        int32_t x0 = cell_on((least(a.c[0], b.c[0]) - lo[0]) / cell, last[0]), x1 = cell_on((most(a.c[0], b.c[0]) - lo[0]) / cell, last[0]);
        int32_t y0 = cell_on((least(a.c[1], b.c[1]) - lo[1]) / cell, last[1]), y1 = cell_on((most(a.c[1], b.c[1]) - lo[1]) / cell, last[1]);
        for (int32_t y = y0; y <= y1 && !found; y++) for (int32_t x = x0; x <= x1 && !found; x++) {
            uint32_t *h = &AT(head, y * (last[0] + 1) + x);
            for (uint32_t j = *h; j != NONE && !found; j = links.p[j].v[1]) {
                Edge o = rim.p[links.p[j].v[0]];
                if (o.v[0] == e.v[0] || o.v[0] == e.v[1] || o.v[1] == e.v[0] || o.v[1] == e.v[1]) continue;
                D2 c = at.p[o.v[0]], d = at.p[o.v[1]];
                found = left_of(a, b, c, hair) * left_of(a, b, d, hair) < 0. && left_of(c, d, a, hair) * left_of(c, d, b, hair) < 0.;
            }
            PUSH(&own, links, (Edge){{i, *h}});
            *h = (uint32_t)links.n - 1;
        }
    }
    mem_close(&own);
    return found;
}
/// Whether a flat piece lies over itself: its rim crosses its own rim somewhere. The two sides of a cut lie on one another, and which is
/// over which there is a matter of rounding: a crossing goes past the line by more than that.
static bool laps(Mem *mem, const Piece *p, Ids point, D2s at) {
    Edges rim = {0};
    for (uint32_t c = 0; c < p->twin.n; c++) if (p->twin.p[c] == NONE) PUSH(mem, rim, (Edge){{AT(point, c), AT(point, next(c))}});
    return crosses(rim, at);
}
static V2s corners_flat(Mem *mem, Ids point, D2s at) {
    V2s o = {0};
    SIZED(mem, o, point.n);
    for (size_t c = 0; c < point.n; c++) { D2 p = AT(at, point.p[c]); o.p[c] = v2((float)p.c[0], (float)p.c[1]); }
    return o;
}
static inline double laid_twice(const D2 u[3]) { return (u[1].c[0] - u[0].c[0]) * (u[2].c[1] - u[0].c[1]) - (u[2].c[0] - u[0].c[0]) * (u[1].c[1] - u[0].c[1]); }

/// The most a piece may be stretched over all of it, and the share of it that may be by more than half.
typedef struct { float all; double share; } Stretch;
static const Stretch STRETCH = {1.09f, 0.03};

/// Lays an opened piece flat: unfolded face by face from its middle, then made as rigid as possible. False when it folds over, laps
/// itself or stretches too far. The flat piece is `p`'s own, no copy.
static bool unroll(Mem *mem, const Sheeted *sh, Piece p, Stretch upto, Flat *out) {
    Mem own_mem, *own = &own_mem;
    mem_open(own);
    const Mesh *m = sh->m;
    size_t faces = p.faces.n, count;
    bool good = false;
    Ids point = points_of(own, &p, &count);
#define CORNER(c) point_of(m, p.faces.p[(c) / 3] * 3 + (uint32_t)((c) % 3))
    Owns flat = alone_all(own, m, &p);
    double all = -0.;
    for (size_t f = 0; f < faces; f++) all += own_area(&flat.p[f]);
    double tiny = all * 1e-7 / (double)faces;
    // ---- unfolded
    V3 middle = v3(0.f, 0.f, 0.f);
    for (size_t f = 0; f < faces; f++) middle = add(middle, CORNER(f * 3));
    middle = mul(middle, 1.f / (float)faces);
    size_t start = SIZE_MAX;
    int32_t near = 0;
    for (size_t f = 0; f < faces; f++) if (own_area(&flat.p[f]) > tiny) {
        int32_t d = rank(len(sub(CORNER(f * 3), middle)));
        if (start == SIZE_MAX || d < near) { start = f; near = d; }
    }
    if (start == SIZE_MAX) start = 0;
    D2s at = {0};
    SIZED(own, at, count);
    FILL(at, d2((double)NAN, (double)NAN));
    for (size_t k = 0; k < 3; k++) AT(at, AT(point, start * 3 + k)) = flat.p[start].p[k];
    Flags seen = {0};
    SIZED(own, seen, faces);
    memset(seen.p, 0, faces);
    seen.p[start] = 1;
    Waits heap = {0};
    wait_put(own, &heap, 0, start, 0);
    for (Wait w; wait_next(&heap, &w);) for (size_t k = 0; k < 3; k++) {
        uint32_t t = p.twin.p[w.b * 3 + k], g = t / 3;
        if (t == NONE || seen.p[g]) continue;
        seen.p[g] = 1;
        uint32_t i = t % 3, j = (i + 1) % 3, o = 3 - i - j;
        D2 pi = at.p[point.p[g * 3 + i]], pj = at.p[point.p[g * 3 + j]], *to = &at.p[point.p[g * 3 + o]];
        if (to->c[0] != to->c[0]) {
            // The face's own edge onto the one already laid.
            D2 qi = flat.p[g].p[i], qj = flat.p[g].p[j], qo = flat.p[g].p[o];
            double e0 = qj.c[0] - qi.c[0], e1 = qj.c[1] - qi.c[1], w0 = pj.c[0] - pi.c[0], w1 = pj.c[1] - pi.c[1], v0 = qo.c[0] - qi.c[0], v1 = qo.c[1] - qi.c[1];
            double l = most(e0 * e0 + e1 * e1, 1e-24), c = (e0 * w0 + e1 * w1) / l, s = (e0 * w1 - e1 * w0) / l;
            *to = d2(pi.c[0] + c * v0 - s * v1, pi.c[1] + s * v0 + c * v1);
        }
        wait_put(own, &heap, w.a + 1 + to_u64((double)(len(sub(CORNER(g * 3), CORNER(w.b * 3))) * 1e6f)), g, 0);
    }
    for (size_t i = 0; i < count; i++) if (!isfinite(at.p[i].c[0]) || !isfinite(at.p[i].c[1])) goto done;
    double side = sqrt(all);
    rigid(flat, point, at, faces <= 2 ? 0 : 24, side);
    // ---- is it any good
    // Where it lies is free while it is fitted, and a piece may drift far off: brought back, or its places would have no digits left for
    // its own shape.
    bool off = false;
    for (size_t i = 0; i < count; i++) off |= fabs(at.p[i].c[0]) > side * 64. || fabs(at.p[i].c[1]) > side * 64.;
    if (off) { D2 to = at.p[0]; for (size_t i = 0; i < count; i++) at.p[i] = d2(at.p[i].c[0] - to.c[0], at.p[i].c[1] - to.c[1]); }
    double sum = 0., bad = 0.;
    for (size_t f = 0; f < faces; f++) {
        D2 u[3] = {at.p[point.p[f * 3]], at.p[point.p[f * 3 + 1]], at.p[point.p[f * 3 + 2]]};
        double laid = laid_twice(u) / 2., area = own_area(&flat.p[f]);
        if (area <= tiny) { if (laid < -tiny) goto done; continue; }
        if (laid <= 0.) goto done;
        double s = (double)pull(&flat.p[f], u);
        sum += s * area;
        bad += s > 1.6 ? area : 0.;
    }
    float stretch = (float)(sum / most(all, 1e-30));
    if (stretch > upto.all || bad > all * upto.share || laps(own, &p, point, at)) goto done;
    *out = (Flat){p, corners_flat(mem, point, at), stretch, (float)all};
    good = true;
done:
#undef CORNER
    mem_close(own);
    return good;
}

/// The same begun from what cannot be folded: its rim on a circle and every other place in the middle of its neighbours (Tutte), then as
/// rigid as it goes with no step so long that a face would turn over. False when its rim crosses itself, or it is no single sheet.
typedef struct { double along; uint32_t from, n; } Loop;
LIST(Loop, Loops);
static double lack(Ids from, Ids near, const double *x, size_t i) {
    double s = -0.;
    for (uint32_t e = from.p[i]; e < from.p[i + 1]; e++) s += x[near.p[e]];
    return s - (double)(from.p[i + 1] - from.p[i]) * x[i];
}
static bool spread_flat(Mem *mem, const Sheeted *sh, Piece p, Flat *out) {
    Mem own_mem, *own = &own_mem;
    mem_open(own);
    size_t faces = p.faces.n, count;
    bool good = false;
    Ids point = points_of(own, &p, &count);
    Owns flat = alone_all(own, sh->m, &p);
    double all = -0.;
    for (size_t f = 0; f < faces; f++) all += own_area(&flat.p[f]);
    // ---- its rims, the longest of them outside
    Ids to = ids_of(own, count, NONE);
    Reals far = {0};
    SIZED(own, far, count);
    for (uint32_t c = 0; c < faces * 3; c++) if (p.twin.p[c] == NONE) {
        const Own *o = &flat.p[c / 3];
        uint32_t k = c % 3, j = (k + 1) % 3, v = point.p[c];
        if (to.p[v] != NONE) goto done;
        to.p[v] = point.p[next(c)];
        far.p[v] = hypot(o->p[j].c[0] - o->p[k].c[0], o->p[j].c[1] - o->p[k].c[1]);
    }
    Ids on = {0};                      // the rims' points one after another
    Reals along = {0};                 // how far round each is
    Loops rims = {0};
    for (uint32_t v = 0; v < count; v++) {
        if (to.p[v] == NONE) continue;
        Loop r = {.from = (uint32_t)on.n};
        uint32_t at = v;
        while (AT(to, at) != NONE) {
            PUSH(own, on, at);
            PUSH(own, along, r.along);
            r.along += far.p[at];
            uint32_t n = to.p[at];
            to.p[at] = NONE;
            at = n;
        }
        if (at != v) goto done;
        r.n = (uint32_t)on.n - r.from;
        PUSH(own, rims, r);
    }
    if (!rims.n) goto done;
    for (size_t i = 1; i < rims.n; i++) {            // the longest first, those alike as they were
        Loop x = rims.p[i];
        size_t j = i;
        for (; j && rims.p[j - 1].along < x.along; j--) rims.p[j] = rims.p[j - 1];
        rims.p[j] = x;
    }
    // ---- all of it in the middle of its neighbours, a hole's rim too: about a point of its own
    size_t n = count + rims.n - 1;
    Longs pairs = {0};
    for (uint32_t c = 0; c < faces * 3; c++) {
        uint64_t a = point.p[c], b = point.p[next(c)];
        PUSH(own, pairs, a << 32 | b);
        PUSH(own, pairs, b << 32 | a);
    }
    for (size_t h = 1; h < rims.n; h++) for (uint32_t i = 0; i < rims.p[h].n; i++) {
        uint64_t a = on.p[rims.p[h].from + i], b = count + h - 1;
        PUSH(own, pairs, a << 32 | b);
        PUSH(own, pairs, b << 32 | a);
    }
    sort_numbers(pairs.p, pairs.n);
    Ids from = ids_of(own, n + 1, 0), near = {0};
    for (size_t i = 0; i < pairs.n; i++) {
        if (i && pairs.p[i] == pairs.p[i - 1]) continue;
        PUSH(own, near, (uint32_t)pairs.p[i]);
        AT(from, (pairs.p[i] >> 32) + 1)++;
    }
    for (size_t i = 0; i < n; i++) from.p[i + 1] += from.p[i];
    double r = sqrt(all / 3.14159265358979323846264338327950288);
    Flags free = {0};
    Reals axis[2] = {{0}}, rest = {0}, q = {0}, aq = {0}, many = {0};
    SIZED(own, free, n);
    memset(free.p, 1, n);
    for (int k = 0; k < 2; k++) { SIZED(own, axis[k], n); FILL(axis[k], 0.); }
    SIZED(own, rest, n); SIZED(own, q, n); SIZED(own, aq, n); SIZED(own, many, n);
    for (size_t i = 0; i < n; i++) { uint32_t c = from.p[i + 1] - from.p[i]; many.p[i] = (double)(c > 1 ? c : 1); }
    for (uint32_t i = 0; i < rims.p[0].n; i++) {
        uint32_t v = on.p[rims.p[0].from + i];
        double a = along.p[rims.p[0].from + i] / rims.p[0].along * 6.28318530717958647692528676655900577;
        axis[0].p[v] = r * cos(a);
        axis[1].p[v] = r * sin(a);
        free.p[v] = 0;
    }
    for (int k = 0; k < 2; k++) {
        // Conjugate gradients.
        double *x = axis[k].p, rz = -0.;
        for (size_t i = 0; i < n; i++) { rest.p[i] = free.p[i] ? lack(from, near, x, i) : 0.; }
        for (size_t i = 0; i < n; i++) q.p[i] = rest.p[i] / many.p[i];
        for (size_t i = 0; i < n; i++) rz += rest.p[i] * q.p[i];
        double first = rz;
        for (int turn = 0; turn < 4000; turn++) {
            if (rz <= first * 1e-22 + 1e-300) break;
            double under = -0., now = -0.;
            for (size_t i = 0; i < n; i++) aq.p[i] = free.p[i] ? -lack(from, near, q.p, i) : 0.;
            for (size_t i = 0; i < n; i++) under += q.p[i] * aq.p[i];
            double a = rz / most(under, 1e-300);
            for (size_t i = 0; i < n; i++) { x[i] += a * q.p[i]; rest.p[i] -= a * aq.p[i]; }
            for (size_t i = 0; i < n; i++) now += rest.p[i] * rest.p[i] / many.p[i];
            for (size_t i = 0; i < n; i++) q.p[i] = rest.p[i] / many.p[i] + now / rz * q.p[i];
            rz = now;
        }
    }
    D2s at = {0}, next_ = {0};
    SIZED(own, at, count);
    SIZED(own, next_, count);
    for (size_t i = 0; i < count; i++) at.p[i] = d2(axis[0].p[i], axis[1].p[i]);
    // ---- as rigid as it goes
    double tiny = all * 1e-7 / (double)faces;
    Ids real = {0};
    for (uint32_t f = 0; f < faces; f++) if (own_area(&flat.p[f]) > tiny) PUSH(own, real, f);
#define THREE(of, f) {(of).p[point.p[(f) * 3]], (of).p[point.p[(f) * 3 + 1]], (of).p[point.p[(f) * 3 + 2]]}
    for (size_t i = 0; i < real.n; i++) {
        D2 u[3] = THREE(at, real.p[i]);
        if ((u[1].c[0] - u[0].c[0]) * (u[2].c[1] - u[0].c[1]) - (u[1].c[1] - u[0].c[1]) * (u[2].c[0] - u[0].c[0]) <= 0.) goto done;
    }
    for (int round = 0; round < 160; round++) {
        copy(next_.p, at.p, count * sizeof *at.p);
        rigid(flat, point, next_, 1, 0.);
        // How far along before the first of them has no area: it goes with the square of the step.
        double step = DBL_MAX;
        for (size_t i = 0; i < real.n; i++) {
            D2 u[3] = THREE(at, real.p[i]), v[3] = THREE(next_, real.p[i]), w[3];
            for (int k = 0; k < 3; k++) w[k] = d2(v[k].c[0] - u[k].c[0], v[k].c[1] - u[k].c[1]);
            double e0 = u[1].c[0] - u[0].c[0], e1 = u[1].c[1] - u[0].c[1], g0 = u[2].c[0] - u[0].c[0], g1 = u[2].c[1] - u[0].c[1];
            double d0 = w[1].c[0] - w[0].c[0], d1 = w[1].c[1] - w[0].c[1], h0 = w[2].c[0] - w[0].c[0], h1 = w[2].c[1] - w[0].c[1];
            double a = d0 * h1 - d1 * h0, l = e0 * h1 - e1 * h0 + d0 * g1 - d1 * g0, o = e0 * g1 - e1 * g0;
            double under = l * l - 4. * a * o;
            if (under < 0.) continue;
            // The nearer root ahead, told so that no digits are lost.
            double z = -0.5 * (l + copysign(sqrt(under), l)), t[2] = {a != 0. ? z / a : DBL_MAX, z != 0. ? o / z : DBL_MAX};
            for (int k = 0; k < 2; k++) if (t[k] > 0.) step = least(step, t[k]);
        }
        double k = least(step * 0.8, 1.), far_ = 0.;
        for (size_t i = 0; i < count; i++) for (int x = 0; x < 2; x++) {
            double d = (next_.p[i].c[x] - at.p[i].c[x]) * k;
            at.p[i].c[x] += d;
            far_ = most(far_, fabs(d));
        }
        if (far_ < r * 1e-3) break;
    }
#undef THREE
    if (laps(own, &p, point, at)) goto done;
    *out = (Flat){p, corners_flat(mem, point, at), 1.f, (float)all};
    good = true;
done:
    mem_close(own);
    return good;
}

bool uv_folds(Mem *mem, Tris faces, V2s flat) {
    Mem own;
    mem_open(&own);
    (void)mem;
    D2s at = {0};
    SIZED(&own, at, flat.n);
    for (size_t i = 0; i < flat.n; i++) at.p[i] = d2((double)flat.p[i].c[0], (double)flat.p[i].c[1]);
    double up = 0., down = 0.;
    for (size_t i = 0; i < faces.n; i++) {
        D2 a = AT(at, faces.p[i].v[0]), b = AT(at, faces.p[i].v[1]), c = AT(at, faces.p[i].v[2]);
        double s = (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]);
        up += most(s, 0.);
        down -= least(s, 0.);
    }
    bool over = least(up, down) > (up + down) * 0.004;
    if (!over) {
        Keyeds k = {0}, spare = {0};
        SIZED(&own, k, faces.n * 3);
        for (size_t i = 0; i < k.n; i++) {
            uint32_t a = faces.p[i / 3].v[i % 3], b = faces.p[i / 3].v[(i + 1) % 3];
            k.p[i] = (Keyed){(uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a), (uint32_t)(a > b)};
        }
        sort_keyed(&own, &k, &spare, 1);
        Longs once = {0};
        for (size_t i = 0; i < k.n; i++) {
            if ((i && k.p[i - 1].key == k.p[i].key) || (i + 1 < k.n && k.p[i + 1].key == k.p[i].key)) continue;
            uint64_t e = k.p[i].key;
            PUSH(&own, once, k.p[i].v ? e << 32 | e >> 32 : e);
        }
        sort_numbers(once.p, once.n);
        Edges rim = {0};
        for (size_t i = 0; i < once.n; i++) PUSH(&own, rim, (Edge){{(uint32_t)(once.p[i] >> 32), (uint32_t)once.p[i]}});
        over = crosses(rim, at);
    }
    mem_close(&own);
    return over;
}

bool uv_flattened(Mem *mem, V3s at, Tris faces, V2s like, V2s *out) {
    Mem own;
    mem_open(&own);
    Mesh m = mesh_of_tris(&own, at, faces);
    Flags on = {0};
    SIZED(&own, on, faces.n);
    memset(on.p, 1, faces.n);
    Sheeted sh = sheeted(&m, on);
    Piece p = piece_new(&own, each_own(&own, faces.n), twins_of(&own, &sh, on, 1));
    Flat laid;
    // Beaten hollow it is stretched more than what is cut to lie flat, and an ornament forgives it.
    bool good = faces.n && (unroll(&own, &sh, p, (Stretch){1.4f, 0.4}, &laid) || spread_flat(&own, &sh, p, &laid));
    if (good) {
        *out = (V2s){0};
        SIZED(mem, *out, like.n);
        copy(out->p, like.p, like.n * sizeof *like.p);
        Flags used = {0};
        SIZED(&own, used, like.n);
        memset(used.p, 0, like.n);
        float turned_ = -0.f;
        for (size_t f = 0; f < faces.n; f++) {
            for (size_t c = 0; c < 3; c++) { uint32_t v = faces.p[f].v[c]; AT(*out, v) = laid.at.p[f * 3 + c]; AT(used, v) = 1; }
            V2 a = like.p[faces.p[f].v[0]], b = like.p[faces.p[f].v[1]], c = like.p[faces.p[f].v[2]];
            turned_ += (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]);
        }
        D2 from = d2(0., 0.), to = d2(0., 0.);
        double many = 0.;
        for (size_t v = 0; v < like.n; v++) if (used.p[v]) {
            if (turned_ < 0.f) out->p[v].c[0] *= -1.f;
            for (int k = 0; k < 2; k++) { from.c[k] += (double)out->p[v].c[k]; to.c[k] += (double)like.p[v].c[k]; }
            many += 1.;
        }
        for (int k = 0; k < 2; k++) { from.c[k] /= many; to.c[k] /= many; }
        double c = 0., s = 0.;
#define ABOUT(p_, m_) d2((double)(p_).c[0] - (m_).c[0], (double)(p_).c[1] - (m_).c[1])
        for (size_t v = 0; v < like.n; v++) if (used.p[v]) {
            D2 a = ABOUT(out->p[v], from), b = ABOUT(like.p[v], to);
            c = c + a.c[0] * b.c[0] + a.c[1] * b.c[1];
            s = s + a.c[0] * b.c[1] - a.c[1] * b.c[0];
        }
        double l = most(sqrt(c * c + s * s), 1e-30);
        c /= l; s /= l;
        for (size_t v = 0; v < like.n; v++) if (used.p[v]) {
            D2 p2 = ABOUT(out->p[v], from);
            out->p[v] = v2((float)(c * p2.c[0] - s * p2.c[1] + to.c[0]), (float)(s * p2.c[0] + c * p2.c[1] + to.c[1]));
        }
#undef ABOUT
    }
    mem_close(&own);
    return good;
}

// ------------------------------------------------------------------ the pieces settled

/// Faces to be unrolled, and what came of it: a flat piece, or parts to be tried each by itself. `round`: how round it was let grow.
typedef struct { Ids faces; double round; bool done; Flat flat; Lists parts; } Settle;
LIST(Settle, Settles);
typedef struct { const Sheeted *sh; Ids twin; Settles of; Mem *mem; } Settling;
static void settle_one(Mem *mem, const Sheeted *sh, Ids twin, Settle *s) {
    Mem own;
    mem_open(&own);
    s->done = true;
    Piece piece = piece_new(&own, s->faces, twin), open = piece_copy(mem, &piece);
    if (opened(sh, &open) && unroll(mem, sh, open, STRETCH, &s->flat)) { mem_close(&own); return; }
    if (s->faces.n == 1) {
        // A face with no area at all: nothing to see of it, so any place does.
        s->flat = (Flat){.piece = piece_copy(mem, &piece), .stretch = 1.f, .area = 0.f};
        SIZED(mem, s->flat.at, 3);
        FILL(s->flat.at, v2(0.f, 0.f));
        mem_close(&own);
        return;
    }
    s->done = false;
    s->round /= 4.;
    // A box is cut at its edges; a bent handle, with no side to speak of, across.
    if (s->round > 1e-5 && sided(sh, &piece)) s->parts = grow(mem, sh, &piece, s->round);
    if (s->parts.n < 2) {
        s->parts.n = 0;
        Ids half[2];
        halves(mem, sh, s->faces, twin, half);
        for (int k = 0; k < 2; k++) if (half[k].n) PUSH(mem, s->parts, half[k]);
    }
    mem_close(&own);
}
static void settle_some(void *of, size_t from, size_t to) {
    Settling *w = of;
    for (size_t i = from; i < to; i++) if (!w->of.p[i].done) settle_one(w->mem, w->sh, w->twin, &w->of.p[i]);
}
/// Unrolls pieces; one that will not is cut where it turns, or where it does not turn, in halves, until each part will. All that are
/// left are tried at once, over and over, and parts take the place of what they were cut from.
static void settle(Mem *mem, const Sheeted *sh, Ids twin, Settles of, unsigned threads, Flats *out) {
    Mem own;
    mem_open(&own);
    for (bool more = of.n > 0; more;) {
        Settling w = {sh, twin, of, mem};
        share(of.n, 1, threads, settle_some, &w);
        Settles left = {0};
        more = false;
        for (size_t i = 0; i < of.n; i++) {
            Settle s = of.p[i];
            if (s.done) { PUSH(&own, left, s); continue; }
            more = true;
            for (size_t k = 0; k < s.parts.n; k++) PUSH(&own, left, (Settle){.faces = s.parts.p[k], .round = s.round});
        }
        of = left;
    }
    for (size_t i = 0; i < of.n; i++) PUSH(mem, *out, of.p[i].flat);
    mem_close(&own);
}

typedef struct { uint32_t a, b; float s; bool good; Flat flat; } Match;
LIST(Match, Matches);
typedef struct { const Sheeted *sh; Ids twin; const Flats *flats; Matches of; Mem *mem; } Matching;
static void match_some(void *of, size_t from, size_t to) {
    Matching *w = of;
    for (size_t i = from; i < to; i++) {
        Match *t = &w->of.p[i];
        Ids a = AT(*w->flats, t->a).piece.faces, b = AT(*w->flats, t->b).piece.faces, faces = {0};
        SIZED(w->mem, faces, a.n + b.n);
        for (size_t x = 0, y = 0, n = 0; n < faces.n; n++) faces.p[n] = y >= b.n || (x < a.n && a.p[x] < b.p[y]) ? a.p[x++] : b.p[y++];
        Piece p = piece_new(w->mem, faces, w->twin);
        t->good = opened(w->sh, &p) && unroll(w->mem, w->sh, p, STRETCH, &t->flat);
    }
}
/// Neighbours tried as one, the longest shared edge for its size first, as long as any will.
static void join(Mem *mem, const Sheeted *sh, Ids twin, Flats *flats, unsigned threads) {
    const Mesh *m = sh->m;
    Mem all;
    mem_open(&all);
    Longs failed = {0};                            // pairs that would not, by the lowest faces of the two, in order
    for (int round = 0; round < 8; round++) {
        Mem own;
        mem_open(&own);
        Ids of = ids_of(&own, sh->faces, NONE);
        for (size_t i = 0; i < flats->n; i++) for (size_t f = 0; f < flats->p[i].piece.faces.n; f++) AT(of, flats->p[i].piece.faces.p[f]) = (uint32_t)i;
        Floats rim = {0}, along = {0};
        Keyeds shared = {0}, spare = {0};
        SIZED(&own, rim, flats->n);
        FILL(rim, 0.f);
        for (uint32_t c = 0; c < twin.n; c++) {
            uint32_t t = twin.p[c], a = of.p[c / 3];
            if (a == NONE) continue;
            uint32_t b = t == NONE ? NONE : of.p[t / 3];
            if (a == b) continue;
            float l = len(sub(point_of(m, c), point_of(m, next(c))));
            rim.p[a] += l;
            if (a < b && b != NONE) { PUSH(&own, shared, (Keyed){(uint64_t)a << 32 | b, (uint32_t)along.n}); PUSH(&own, along, l); }
        }
        sort_keyed(&own, &shared, &spare, 1);
        Matches pairs = {0};
        Keyeds order = {0};
        for (size_t i = 0; i < shared.n;) {
            uint64_t key = shared.p[i].key;
            uint32_t a = (uint32_t)(key >> 32), b = (uint32_t)key;
            float l = 0.f;
            for (; i < shared.n && shared.p[i].key == key; i++) l += along.p[shared.p[i].v];
            float s = l / mostf(leastf(rim.p[a], rim.p[b]), 1e-12f);
            if (!(s > 0.12f)) continue;
            uint64_t who = (uint64_t)flats->p[a].piece.faces.p[0] << 32 | flats->p[b].piece.faces.p[0];
            size_t lo = 0, hi = failed.n;
            while (lo < hi) { size_t k = (lo + hi) / 2; if (failed.p[k] < who) lo = k + 1; else hi = k; }
            if (lo < failed.n && failed.p[lo] == who) continue;
            PUSH(&own, order, (Keyed){~((uint32_t)rank(s) ^ 0x80000000u), (uint32_t)pairs.n});
            PUSH(&own, pairs, (Match){.a = a, .b = b, .s = s});
        }
        sort_keyed(&own, &order, &spare, 1);
        Flags taken = {0}, gone = {0};
        SIZED(&own, taken, flats->n);
        SIZED(&own, gone, flats->n);
        FILL(taken, 0);
        FILL(gone, 0);
        Matching w = {sh, twin, flats, {0}, mem};
        for (size_t i = 0; i < order.n; i++) {
            Match p = pairs.p[order.p[i].v];
            if (taken.p[p.a] || taken.p[p.b]) continue;
            taken.p[p.a] = taken.p[p.b] = 1;
            PUSH(&own, w.of, p);
        }
        share(w.of.n, 1, threads, match_some, &w);
        for (size_t i = 0; i < w.of.n; i++) {
            Match *t = &w.of.p[i];
            if (t->good) { flats->p[t->a] = t->flat; gone.p[t->b] = 1; }
            else PUSH(&all, failed, (uint64_t)flats->p[t->a].piece.faces.p[0] << 32 | flats->p[t->b].piece.faces.p[0]);
        }
        sort_numbers(failed.p, failed.n);
        size_t n = 0;
        for (size_t i = 0; i < flats->n; i++) if (!gone.p[i]) flats->p[n++] = flats->p[i];
        flats->n = n;
        size_t tried = w.of.n;
        mem_close(&own);
        if (!tried) break;
    }
    mem_close(&all);
}

/// Turns a flat piece so that up the model is up in it; one that lies level has +Y up.
static void stand(const Mesh *m, Flat *f) {
    V2 way[2] = {{{0.f, 0.f}}, {{0.f, 0.f}}};
    const V3 want[2] = {{{0.f, 0.f, 1.f}}, {{0.f, 1.f, 0.f}}};
    for (size_t i = 0; i < f->piece.faces.n; i++) {
        uint32_t t = f->piece.faces.p[i] * 3;
        V3 a = point_of(m, t), e = sub(point_of(m, t + 1), a), g = sub(point_of(m, t + 2), a);
        V2 p = f->at.p[i * 3], q = f->at.p[i * 3 + 1], r = f->at.p[i * 3 + 2], u = v2(q.c[0] - p.c[0], q.c[1] - p.c[1]), v = v2(r.c[0] - p.c[0], r.c[1] - p.c[1]);
        // The area comes in by itself: a slope is by one side, and is multiplied by both.
        V3 n = cross(e, g);
        float twice = len(n);
        if (twice < 1e-14f) continue;
        for (int k = 0; k < 2; k++) {
            // The part of `want` in the face, as so much of each side.
            float x = dot(cross(want[k], g), n) / (twice * twice), y = dot(cross(e, want[k]), n) / (twice * twice);
            way[k].c[0] += (u.c[0] * x + v.c[0] * y) * twice;
            way[k].c[1] += (u.c[1] * x + v.c[1] * y) * twice;
        }
    }
    V2 d = hypotf(way[0].c[0], way[0].c[1]) > f->area * 0.3f ? way[0] : way[1];
    float l = hypotf(d.c[0], d.c[1]), s = 0.f, c = 1.f;
    if (l > 1e-12f) { s = d.c[0] / l; c = d.c[1] / l; }
    V2 lo = v2(FLT_MAX, FLT_MAX);
    for (size_t i = 0; i < f->at.n; i++) {
        V2 p = f->at.p[i];
        f->at.p[i] = p = v2(p.c[0] * c - p.c[1] * s, p.c[0] * s + p.c[1] * c);
        lo = v2(leastf(lo.c[0], p.c[0]), leastf(lo.c[1], p.c[1]));
    }
    for (size_t i = 0; i < f->at.n; i++) f->at.p[i] = v2(f->at.p[i].c[0] - lo.c[0], f->at.p[i].c[1] - lo.c[1]);
}

// ---- faces that say themselves where they lie

/// A strip's number is told from a plate's by being far up.
enum { STRIPS = 1 << 20 };
typedef struct { V2 at; int32_t of; } Lies;
static Lies lies(const Sheeted *sh, uint32_t f, uint32_t k) {
    if (sh->strip) {
        V3 s = sh->strip[f * 3 + k];
        if (fabsf(s.c[2]) >= 0.5f) return (Lies){v2(s.c[0], s.c[1]), s.c[2] > 0.f ? plus(STRIPS, to_i32(roundf(s.c[2]))) : (int32_t)(2u * STRIPS - (uint32_t)to_i32(roundf(s.c[2])))};
    }
    if (!sh->lay[0] || !sh->lay[1] || !sh->lay[2]) return (Lies){v2(0.f, 0.f), 0};
    uint32_t v = sh->m->corners.p[f * 3 + k];
    return (Lies){v2(sh->lay[0][v], sh->lay[1][v]), to_i32(roundf(sh->lay[2][v]))};
}
static inline int32_t size_i(int32_t x) { return x < 0 ? times(x, -1) : x; }
/// The faces of `which` at each point, in order.
typedef struct { Ids from, at; } Ring;
static Ring faces_round(Mem *mem, const Mesh *m, const int32_t *side, size_t faces, int32_t from) {
    Ring r = {.from = ids_of(mem, m->at.n + 1, 0)};
#define ROUND_IT(DO) for (uint32_t f = 0; f < faces; f++) if (side[f] && size_i(side[f]) >= from) for (uint32_t k = 0; k < 3; k++) { uint32_t v = m->corners.p[f * 3 + k]; DO; }
    ROUND_IT(AT(r.from, v + 1)++)
    for (size_t v = 0; v < m->at.n; v++) r.from.p[v + 1] += r.from.p[v];
    SIZED(mem, r.at, r.from.p[m->at.n]);
    Ids fill = {0};
    SIZED(mem, fill, m->at.n + 1);
    copy(fill.p, r.from.p, fill.n * 4);
    ROUND_IT(AT(r.at, fill.p[v]++) = f)
#undef ROUND_IT
    return r;
}
/// Points that are one place, by where they are: a number for each place in the order they come.
typedef struct { int64_t x, y; uint32_t is; bool full; } Named;
LIST(Named, Names);
static uint32_t name_of(Names names, int64_t x, int64_t y, uint32_t next_) {
    size_t i = ((uint64_t)x * 0x9e3779b97f4a7c15u ^ ((uint64_t)y * 0xc2b2ae3d27d4eb4fu) >> 7) * 0x9e3779b97f4a7c15u >> 20 & (names.n - 1);
    for (;; i = (i + 1) & (names.n - 1)) {
        Named *n = &AT(names, i);
        if (!n->full) { *n = (Named){x, y, next_, true}; return next_; }
        if (n->x == x && n->y == y) return n->is;
    }
}
/// Faces whose points know where on their panel they lie are flat as they are: a piece for each side of each panel. Marks in `taken` which
/// they were.
static void known(Mem *mem, const Sheeted *sh, Flags on, Ids twin, Flags taken, Flats *out) {
    if (!sh->strip && !(sh->lay[0] && sh->lay[1] && sh->lay[2])) return;
    Mem own;
    mem_open(&own);
    const Mesh *m = sh->m;
    size_t faces = sh->faces;
    // Which way round each lies, 0 for none.
    LIST(int32_t, Sides);
    Sides side = {0};
    Floats strip = {0};
    SIZED(&own, side, faces);
    SIZED(&own, strip, faces);
    FILL(side, 0);
    FILL(strip, 0.f);
    for (uint32_t f = 0; f < faces; f++) if (on.p[f]) {
        Lies a = lies(sh, f, 0), b = lies(sh, f, 1), c = lies(sh, f, 2);
        if (a.of < 1 || b.of != a.of || c.of != a.of) continue;
        float area = (b.at.c[0] - a.at.c[0]) * (c.at.c[1] - a.at.c[1]) - (b.at.c[1] - a.at.c[1]) * (c.at.c[0] - a.at.c[0]);
        side.p[f] = area >= 0.f ? a.of : -a.of;
        if (a.of >= STRIPS) strip.p[f] = area;
    }
    // A sheet's side lies one way: a sliver in it that is turned over by a hair goes with the rest. By what hangs together, for another
    // sheet's strips have the same numbers.
    Ring about = faces_round(&own, m, side.p, faces, STRIPS);
    Flags seen = {0};
    SIZED(&own, seen, faces);
    FILL(seen, 0);
    Ids whole_ = {0};
    for (uint32_t f0 = 0; f0 < faces; f0++) {
        if (size_i(side.p[f0]) < STRIPS || seen.p[f0]) continue;
        seen.p[f0] = 1;
        whole_.n = 0;
        PUSH(&own, whole_, f0);
        for (size_t i = 0; i < whole_.n; i++) {
            uint32_t f = whole_.p[i];
            for (uint32_t k = 0; k < 3; k++) {
                uint32_t v = m->corners.p[f * 3 + k];
                for (uint32_t x = about.from.p[v]; x < about.from.p[v + 1]; x++) {
                    uint32_t o = about.at.p[x];
                    if (size_i(side.p[o]) == size_i(side.p[f]) && !seen.p[o]) { seen.p[o] = 1; PUSH(&own, whole_, o); }
                }
            }
        }
        float sum = -0.f, size = -0.f;
        for (size_t i = 0; i < whole_.n; i++) { sum += strip.p[whole_.p[i]]; size += fabsf(strip.p[whole_.p[i]]); }
        int32_t way = sum >= 0.f ? 1 : -1;
        // What is folded over by more than that stays a piece of its own: on the rest of it, it would lie twice.
        float thin = size / (float)whole_.n * 0.05f;
        for (size_t i = 0; i < whole_.n; i++) { uint32_t f = whole_.p[i]; if (fabsf(strip.p[f]) < thin) side.p[f] = size_i(side.p[f]) * way; }
    }
    // They hang together by their points, whatever creases are between them.
    Ring at = faces_round(&own, m, side.p, faces, 0);
    Ids not = {0}, todo = {0};
    for (uint32_t f0 = 0; f0 < faces; f0++) {
        if (!side.p[f0] || taken.p[f0]) continue;
        Longs in = {0};
        taken.p[f0] = 1;
        todo.n = 0;
        PUSH(&own, todo, f0);
        while (todo.n) {
            uint32_t f = todo.p[--todo.n];
            PUSH(&own, in, f);
            for (uint32_t k = 0; k < 3; k++) {
                uint32_t v = m->corners.p[f * 3 + k];
                for (uint32_t x = at.from.p[v]; x < at.from.p[v + 1]; x++) {
                    uint32_t o = at.at.p[x];
                    if (side.p[o] == side.p[f] && !taken.p[o]) { taken.p[o] = 1; PUSH(&own, todo, o); }
                }
            }
        }
        sort_numbers(in.p, in.n);
        float flip = side.p[f0] > 0 ? 1.f : -1.f, area = -0.f;
        Flat flat = {.stretch = 1.f};
        Ids list = {0};
        SIZED(mem, list, in.n);
        SIZED(mem, flat.at, in.n * 3);
        size_t room = 64;
        while (room < in.n * 6) room *= 2;
        Names names = {0};
        SIZED(&own, names, room);
        memset(names.p, 0, room * sizeof *names.p);
        V2s pts = {0};
        Tris tris = {0};
        for (size_t i = 0; i < in.n; i++) {
            uint32_t f = list.p[i] = (uint32_t)in.p[i];
            Tri t;
            for (uint32_t k = 0; k < 3; k++) {
                V2 p = lies(sh, f, k).at;
                flat.at.p[i * 3 + k] = p = v2(p.c[0] * flip, p.c[1]);
                t.v[k] = name_of(names, whole(round((double)p.c[0] / 2e-5)), whole(round((double)p.c[1] / 2e-5)), (uint32_t)pts.n);
                if (t.v[k] == pts.n) PUSH(&own, pts, p);
            }
            if (t.v[0] != t.v[1] && t.v[1] != t.v[2] && t.v[0] != t.v[2]) PUSH(&own, tris, t);
            area += area_of(m, f);
        }
        // One that lies on itself, as a strap does whose thickness few triangles go round, is laid out like anything else.
        if (uv_folds(&own, tris, pts)) { for (size_t i = 0; i < list.n; i++) PUSH(&own, not, list.p[i]); continue; }
        flat.piece = piece_new(mem, list, twin);
        flat.area = area;
        PUSH(mem, *out, flat);
    }
    for (size_t i = 0; i < not.n; i++) taken.p[not.p[i]] = 0;
    mem_close(&own);
}

// ------------------------------------------------------------------ all of it

/// The stretch that 99 of 100 parts of the surface stay under.
static float worst_of(const Mesh *m, Flags on, V2s flat) {
    Mem own;
    mem_open(&own);
    V2s all = {0};
    Keyeds k = {0}, spare = {0};
    for (uint32_t f = 0; f < on.n; f++) {
        if (!on.p[f]) continue;
        V3 a = point_of(m, f * 3), e = sub(point_of(m, f * 3 + 1), a), g = sub(point_of(m, f * 3 + 2), a);
        float l = len(e), area = len(cross(e, g)), x = dot(e, g) / mostf(l, 1e-12f);
        if (!(area > 1e-12f)) continue;
        Own o = {{d2(0., 0.), d2((double)l, 0.), d2((double)x, (double)(area / mostf(l, 1e-12f)))}};
        D2 u[3];
        for (size_t c = 0; c < 3; c++) { V2 p = AT(flat, f * 3 + c); u[c] = d2((double)p.c[0], (double)p.c[1]); }
        float s = pull(&o, u);
        PUSH(&own, k, (Keyed){~((uint32_t)rank(s) ^ 0x80000000u), (uint32_t)all.n});
        PUSH(&own, all, v2(s, area));
    }
    sort_keyed(&own, &k, &spare, 1);
    float all_of = -0.f, worst = 1.f;
    for (size_t i = 0; i < k.n; i++) all_of += all.p[k.p[i].v].c[1];
    float left = all_of * 0.01f;
    for (size_t i = 0; i < k.n; i++) { V2 a = all.p[k.p[i].v]; left -= a.c[1]; if (left <= 0.f) { worst = a.c[0]; break; } }
    mem_close(&own);
    return worst;
}

typedef struct { const Sheeted *sh; Flats flats; Floats times; Shapes shapes; Mem *mem; } Standing;
static void stand_some(void *of, size_t from, size_t to) {
    Standing *w = of;
    for (size_t i = from; i < to; i++) { stand(w->sh->m, &w->flats.p[i]); w->shapes.p[i] = uv_shape(w->mem, w->flats.p[i].at, w->times.p[i]); }
}
/// How many times finer a piece is laid: a piece is of one material, and its faces all as fine but where some are marked so, and then two
/// fifths of it are enough for all; how much of it is ever seen is the mean
/// of its own.
static float finer(const Sheeted *sh, const Flat *f, Floats dense) {
    static const float FINER[4] = {1.f, 2.f, 0.5f, 1.5f};
    uint32_t first = f->piece.faces.p[0];
    float shown = 1.f;
    if (sh->seen) {
        float a = 0.f, b = 0.f;
        for (size_t i = 0; i < f->piece.faces.n; i++) { uint32_t t = f->piece.faces.p[i]; float w = area_of(sh->m, t); a += w * sh->seen[t]; b += w; }
        if (b > 0.f) shown = a / b;
    }
    uint32_t c = sh->close ? sh->close[first] : 0;
    float each = first < dense.n ? dense.p[first] : 1.f, low = each;
    if (first < dense.n) for (size_t i = 0; i < f->piece.faces.n; i++) { const float d = AT(dense, f->piece.faces.p[i]); each = mostf(each, d); low = leastf(low, d); }
    if (each > low) {
        float all = 0.f, much = 0.f;
        for (size_t i = 0; i < f->piece.faces.n; i++) { const uint32_t t = f->piece.faces.p[i]; const float w = area_of(sh->m, t); all += w; if (AT(dense, t) == each) much += w; }
        if (much < all * .4f) each = low;
    }
    return each * FINER[c < 3 ? c : 3] * shown;
}

Layout uv_unwrap(Mem *mem, const Mesh *m, Flags on, UvAsk ask, Floats dense, unsigned threads) {
    Mem own;
    mem_open(&own);
    Sheeted sh = sheeted(m, on);
    Ids twin = twins_of(&own, &sh, on, threads);
    Flags taken = {0};
    SIZED(&own, taken, sh.faces);
    FILL(taken, 0);
    Flats laid = {0}, flats = {0};
    known(&own, &sh, on, twin, taken, &laid);
    Ids left = {0};
    for (uint32_t f = 0; f < sh.faces; f++) if (on.p[f] && !taken.p[f]) PUSH(&own, left, f);
    Piece all = piece_new(&own, left, twin);
    Lists grown = grow(&own, &sh, &all, ROUND);
    Settles todo = {0};
    for (size_t i = 0; i < grown.n; i++) PUSH(&own, todo, (Settle){.faces = grown.p[i], .round = ROUND});
    settle(&own, &sh, twin, todo, threads, &flats);
    join(&own, &sh, twin, &flats, threads);
    for (size_t i = 0; i < laid.n; i++) PUSH(&own, flats, laid.p[i]);
    Standing w = {.sh = &sh, .mem = &own};
    PackedUp packed;
    for (int tries = 0;; tries++) {
        w.flats = flats;
        SIZED(&own, w.times, flats.n);
        SIZED(&own, w.shapes, flats.n);
        for (size_t i = 0; i < flats.n; i++) w.times.p[i] = finer(&sh, &flats.p[i], dense);
        share(flats.n, 16, threads, stand_some, &w);
        packed = uv_packed(&own, w.shapes, ask.size, ask.margin, threads);
        // One long piece in a square leaves most of it empty: shorter ones fill it.
        float longest = 0.f;
        for (size_t i = 0; i < flats.n; i++) longest = mostf(longest, uv_long(&w.shapes.p[i]));
        if (tries == 4 || packed.fill > 0.5f || longest * packed.scale < 0.8f) break;
        Flats more = {0};
        for (size_t i = 0; i < flats.n; i++) {
            Flat *f = &flats.p[i];
            if (uv_long(&w.shapes.p[i]) < longest * 0.7f || f->piece.faces.n < 2 || taken.p[f->piece.faces.p[0]]) { PUSH(&own, more, *f); continue; }
            Ids half[2];
            halves(&own, &sh, f->piece.faces, twin, half);
            Settles two = {0};
            for (int k = 0; k < 2; k++) if (half[k].n) PUSH(&own, two, (Settle){.faces = half[k], .round = ROUND});
            settle(&own, &sh, twin, two, threads, &more);
        }
        // None to be made shorter: it would be put as it was.
        bool same = more.n == flats.n;
        flats = more;
        if (same) break;
    }
    Layout out = {.piece = ids_of(mem, sh.faces, NONE)};
    SIZED(mem, out.uv, m->corners.n);
    SIZED(mem, out.flat, m->corners.n);
    FILL(out.uv, v2(0.f, 0.f));
    FILL(out.flat, v2(0.f, 0.f));
    float area = -0.f, stretch = -0.f;
    for (size_t i = 0; i < flats.n; i++) {
        const Flat *f = &flats.p[i];
        area += f->area;
        stretch += f->stretch * f->area;
        // Fewer were put than there are now when the last cut gave as many pieces as there were: they are the same.
        float by = packed.scale * finer(&sh, f, dense);
        for (size_t k = 0; k < f->piece.faces.n; k++) {
            uint32_t face = f->piece.faces.p[k];
            AT(out.piece, face) = (uint32_t)i;
            for (size_t c = 0; c < 3; c++) {
                V2 p = f->at.p[k * 3 + c];
                AT(out.flat, face * 3 + c) = p;
                AT(out.uv, face * 3 + c) = uv_place(&AT(packed.puts, i), p, by);
            }
        }
    }
    out.said = (UvSaid){.pieces = flats.n, .coverage = packed.fill, .stretch = stretch / mostf(area, 1e-20f), .density = packed.scale * (float)ask.size};
    // What says itself how it lies is as it is.
    for (size_t f = 0; f < sh.faces; f++) taken.p[f] = on.p[f] && !taken.p[f];
    out.said.worst = worst_of(m, taken, out.flat);
    mem_close(&own);
    return out;
}

bool uv_kept(Mem *mem, const Mesh *m, Flags on, uint32_t size, unsigned threads, Layout *out, Wrong *w) {
    Sheeted sh = sheeted(m, on);
    const V2 *uv = layer_of(m, "uv", OF_V2, BY_CORNER);
    if (!uv) return file_wrong(w, "it has no UVs to keep");
    for (size_t c = 0; c < m->corners.n; c++) if (on.p[c / 3]) for (int k = 0; k < 2; k++) if (!(uv[c].c[k] >= -1e-4f && uv[c].c[k] <= 1.0001f))
        return file_wrong(w, "its UVs go outside the picture (%.2f, %.2f), so they cannot be painted on: leave uv out for new ones", (double)uv[c].c[0], (double)uv[c].c[1]);
    Mem own;
    mem_open(&own);
    // Pieces are where the UVs run on over an edge.
    EdgeMap e = edges_of(&own, m, threads);
    Ids owner = each_own(&own, sh.faces), name = ids_of(&own, sh.faces, NONE);
#define SAME(a, b) (fabsf(uv[a].c[0] - uv[b].c[0]) < 1e-5f && fabsf(uv[a].c[1] - uv[b].c[1]) < 1e-5f)
    for (size_t i = 0; i < e.ends.n; i++) {
        if (edge_kind(&e, m, i) != EDGE_WHOLE) continue;
        uint32_t a = AT(e.corners, e.start.p[i]), b = AT(e.corners, e.start.p[i] + 1);
        if (SAME(a, next(b)) && SAME(next(a), b)) one(owner, a / 3, b / 3);
    }
#undef SAME
    *out = (Layout){.piece = ids_of(mem, sh.faces, NONE)};
    uint32_t many = 0;
    double laid = 0., real = 0.;
    for (uint32_t f = 0; f < sh.faces; f++) {
        if (!on.p[f]) continue;
        uint32_t r = root(owner, f);
        if (name.p[r] == NONE) name.p[r] = many++;
        out->piece.p[f] = name.p[r];
        V2 a = uv[f * 3], b = uv[f * 3 + 1], c = uv[f * 3 + 2];
        laid += fabs((double)((b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]))) / 2.;
        real += (double)area_of(m, f);
    }
    float scale = (float)sqrt(laid / most(real, 1e-30)), by = mostf(scale, 1e-9f);
    SIZED(mem, out->uv, m->corners.n);
    SIZED(mem, out->flat, m->corners.n);
    for (size_t c = 0; c < m->corners.n; c++) { out->uv.p[c] = uv[c]; out->flat.p[c] = v2(uv[c].c[0] / by, uv[c].c[1] / by); }
    out->said = (UvSaid){.pieces = many, .coverage = (float)laid, .worst = worst_of(m, on, out->flat), .density = scale * (float)size};
    mem_close(&own);
    return true;
}
