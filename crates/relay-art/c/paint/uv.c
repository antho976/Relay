// src/tex/uv.rs in C. Pieces grow by joining neighbours whose faces still roll out flat together, then neighbours are tried together for
// real, and stay so if they unroll without folding over. Edges the shading breaks at are always cut: a normal map cannot cross one.
#include "paint/uv.h"
#include <stdlib.h>
#include <float.h>
#include "base/sort.h"
#include "tex/vec.h"

LIST(uint64_t, Longs);
/// Faces that unroll together, in order. `twin`: the corner across the edge that leaves each corner, both counted within the piece
/// (three a face), or NONE where it is cut.
typedef struct { Ids faces, twin; } Piece;
/// A piece unrolled: its corners in metres, and how much it was stretched.
/// `of`: the two it was joined from, as they are in the list of those, from 1 on; 0 for none.
typedef struct { Piece piece; V2s at; float stretch, area; uint32_t of[2]; } Flat;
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
    Ids crease;                                    // by corner: the one across, where the surface goes on and only its shading breaks
    double hair;                                   // no more than this over itself is not over itself: a third of a pixel, where 2048 of them go across it all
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
        {layer_of(m, "mark:lay.u", OF_F32, BY_POINT), layer_of(m, "mark:lay.v", OF_F32, BY_POINT), layer_of(m, "mark:lay.n", OF_F32, BY_POINT)}, {0}, 0.};
}
/// Which corner lies across each corner's edge, wherever the surface goes on over it. `crease`: and where it goes on but for its shading.
static Ids twins_of(Mem *mem, const Sheeted *s, Flags on, unsigned threads, Ids *crease) {
    Ids twin = ids_of(mem, s->m->corners.n, NONE);
    Mem own;
    mem_open(&own);
    EdgeMap e = edges_of(&own, s->m, threads);
    for (size_t i = 0; i < e.ends.n; i++) {
        if (edge_kind(&e, s->m, i) != EDGE_WHOLE) continue;
        uint32_t a = AT(e.corners, e.start.p[i]), b = AT(e.corners, e.start.p[i] + 1), f = a / 3, g = b / 3;
        if (!on.p[f] || !on.p[g] || (s->mat && s->mat[f] != s->mat[g]) || (s->part && s->part[f] != s->part[g]) || (s->close && s->close[f] != s->close[g])) continue;
        if (s->normal && (dot(s->normal[a], s->normal[next(b)]) < 0.999f || dot(s->normal[next(a)], s->normal[b]) < 0.999f)) {
            if (crease) { crease->p[a] = b; crease->p[b] = a; }
            continue;
        }
        twin.p[a] = b;
        twin.p[b] = a;
    }
    mem_close(&own);
    return twin;
}

Ids uv_twins(Mem *m, const Mesh *mesh, Flags on, unsigned threads) { Sheeted s = sheeted(mesh, on); return twins_of(m, &s, on, threads, NULL); }

/// What creases cut out that is no larger than a few pixels (`pixel`: metres; `few`: so many) or no wider than two, is not worth a piece: the ground of a crack, a chip.
/// The room round it would be many times itself, and what it leaves is a slit. The surface is taken to go on over those creases.
static void crumbs(const Sheeted *sh, Flags on, Ids twin, double pixel, double few) {
    Mem own;
    mem_open(&own);
    const size_t faces = sh->faces;
    Ids owner = each_own(&own, faces);
    for (uint32_t c = 0; c < twin.n; c++) if (twin.p[c] != NONE && c < twin.p[c]) one(owner, c / 3, twin.p[c] / 3);
    Reals area = {0}, rim = {0};
    SIZED(&own, area, faces);
    SIZED(&own, rim, faces);
    FILL(area, 0.);
    FILL(rim, 0.);
    for (uint32_t f = 0; f < faces; f++) {
        if (!on.p[f]) continue;
        const uint32_t r = root(owner, f);
        area.p[r] += (double)area_of(sh->m, f);
        for (uint32_t c = f * 3; c < f * 3 + 3; c++) if (twin.p[c] == NONE) rim.p[r] += (double)len(sub(point_of(sh->m, c), point_of(sh->m, next(c))));
    }
    for (uint32_t c = 0; c < twin.n; c++) {
        const uint32_t t = sh->crease.p[c];
        if (t == NONE || c > t) continue;
        for (int k = 0; k < 2; k++) {
            const uint32_t r = root(owner, (k ? t : c) / 3);
            if (area.p[r] < few * pixel * pixel || area.p[r] < rim.p[r] * pixel) { twin.p[c] = t; twin.p[t] = c; }
        }
    }
    mem_close(&own);
}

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

/// A crease that ends within the piece is a slit, and its two sides lie on one another: closed from its end on. The piece stays one sheet with one rim.
static void zipped(const Sheeted *sh, Piece *p) {
    if (!sh->crease.n) return;
    Mem own;
    mem_open(&own);
    size_t count;
    Ids point = points_of(&own, p, &count), to = each_own(&own, count), slit = {0};
    const Piece over = piece_new(&own, p->faces, sh->crease);
    for (uint32_t c = 0; c < p->twin.n; c++) if (p->twin.p[c] == NONE && over.twin.p[c] != NONE && c < over.twin.p[c] && p->twin.p[over.twin.p[c]] == NONE) PUSH(&own, slit, c);
    for (bool more = slit.n > 0; more;) {
        more = false;
        size_t n = 0;
        for (size_t i = 0; i < slit.n; i++) {
            const uint32_t c = slit.p[i], t = over.twin.p[c];
            const bool here = root(to, point.p[c]) == root(to, point.p[next(t)]), there = root(to, point.p[next(c)]) == root(to, point.p[t]);
            if (here == there) { slit.p[n++] = c; continue; }
            p->twin.p[c] = t;
            p->twin.p[t] = c;
            one(to, point.p[c], point.p[next(t)]);
            one(to, point.p[next(c)], point.p[t]);
            more = true;
        }
        slit.n = n;
    }
    mem_close(&own);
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

// ------------------------------------------------------------------ seams drawn straight

/// What it costs to have a seam along the edge that leaves each corner, by its length: little where the surface turns sharply or lies in a hollow and along
/// the back and underneath, much across what is open and even. In whole numbers, for a cut is found by adding and taking away.
static Ids seams_cost(Mem *mem, const Sheeted *sh, Ids twin) {
    const Mesh *m = sh->m;
    Ids cost = ids_of(mem, twin.n, 0);
    Mem own;
    mem_open(&own);
    V3s way = {0};
    SIZED(&own, way, sh->faces);
    double all = 0.;
    size_t many = 0;
    for (uint32_t f = 0; f < sh->faces; f++) way.p[f] = unit(face_way(m, f));
    for (uint32_t c = 0; c < twin.n; c++) if (twin.p[c] != NONE && c < twin.p[c]) { all += (double)len(sub(point_of(m, c), point_of(m, next(c)))); many++; }
    const float by = (float)(256. * (double)(many ? many : 1) / most(all, 1e-30));
    for (uint32_t c = 0; c < twin.n; c++) {
        const uint32_t t = twin.p[c];
        if (t == NONE || c > t) continue;
        const V3 a = way.p[c / 3], b = AT(way, t / 3), e = sub(point_of(m, next(c)), point_of(m, c));
        const float l = len(e), turn = 1.f - dot(a, b);                     // 0 flat, .3 at 45 degrees, 1 at a right angle
        const bool in = dot(cross(a, b), e) < 0.f;
        const float sharp = 1.f / (1.f + (in ? 9.f : 5.f) * turn), shown = 1.f + .12f * ((a.c[2] + b.c[2]) * .7f - (a.c[1] + b.c[1]) * .7f);
        const float is = l * by * sharp * shown;
        // Points that are no numbers cost nothing.
        cost.p[c] = cost.p[t] = is > 0.f ? (uint32_t)leastf(is, 1e6f) + 1 : 1;
    }
    mem_close(&own);
    return cost;
}

/// The seam between two pieces moved, within a band along it, to where it costs least: the least cut between what lies deeper in the one and in the other
/// (Dinic: a face has three ways out, and what still goes over an edge is told at its corner). `ring`, `level`: of every face, NONE between calls.
typedef struct { Ids twin, cost, label, ring, level, left, faces, line, at; Mem *m; } Straight;
enum { BAND = 14 };
static bool straight_way(Straight *w, uint32_t sink) {
    // Levels from the source, which are the faces of level 0 now.
    for (size_t i = 0; i < w->line.n; i++) {
        const uint32_t f = w->line.p[i];
        for (uint32_t c = f * 3; c < f * 3 + 3; c++) {
            if (!w->left.p[c]) continue;
            const uint32_t g = w->twin.p[c] / 3;
            if (w->ring.p[g] == NONE || w->level.p[g] != NONE) continue;
            w->level.p[g] = w->level.p[f] + 1;
            PUSH(w->m, w->line, g);
        }
    }
    for (size_t i = 0; i < w->line.n; i++) if (w->ring.p[w->line.p[i]] == sink) return true;
    return false;
}
enum { SOURCE = NONE - 1, SINK = NONE - 2 };
static void straight_flow(Straight *w);
static void straight_pair(Straight *w, uint32_t a, uint32_t b, const uint32_t *seeds, size_t many) {
    w->faces.n = 0;
    // The band: rings of faces off the seam, on both sides; how deep each side is.
    for (size_t i = 0; i < many; i++) {
        const uint32_t c = seeds[i], t = w->twin.p[c], f = c / 3, g = t / 3;
        if (!((w->label.p[f] == a && w->label.p[g] == b) || (w->label.p[f] == b && w->label.p[g] == a))) continue;
        if (w->ring.p[f] == NONE) { w->ring.p[f] = 0; PUSH(w->m, w->faces, f); }
        if (w->ring.p[g] == NONE) { w->ring.p[g] = 0; PUSH(w->m, w->faces, g); }
    }
    uint32_t deep[2] = {0, 0};
    for (size_t i = 0; i < w->faces.n; i++) {
        const uint32_t f = w->faces.p[i], r = w->ring.p[f], l = w->label.p[f];
        deep[l == b] = r;
        if (r > BAND) continue;
        for (uint32_t c = f * 3; c < f * 3 + 3; c++) {
            const uint32_t t = w->twin.p[c];
            if (t == NONE || w->ring.p[t / 3] != NONE || w->label.p[t / 3] != l) continue;
            w->ring.p[t / 3] = r + 1;
            PUSH(w->m, w->faces, t / 3);
        }
    }
    if (!w->faces.n) return;
    // What may go over: the outer half of each. The rest holds.
    uint32_t keep[2];
    for (int k = 0; k < 2; k++) keep[k] = deep[k] > BAND ? BAND : deep[k] / 2;
    bool any = false;
    for (size_t i = 0; i < w->faces.n; i++) {
        const uint32_t f = w->faces.p[i];
        const bool is = w->label.p[f] == b;
        if (w->ring.p[f] > keep[is] || !keep[is]) w->ring.p[f] = is ? SINK : SOURCE; else any = true;
    }
    if (any) straight_flow(w);
    if (any) for (size_t i = 0; i < w->faces.n; i++) { const uint32_t f = w->faces.p[i]; w->label.p[f] = w->level.p[f] != NONE ? a : b; }
    for (size_t i = 0; i < w->faces.n; i++) w->ring.p[w->faces.p[i]] = w->level.p[w->faces.p[i]] = NONE;
}
/// The least cut between the faces `ring` calls SOURCE and those it calls SINK, of all in `faces`: `level` is NONE behind it.
static void straight_flow(Straight *w) {
    for (size_t i = 0; i < w->faces.n; i++) for (uint32_t c = w->faces.p[i] * 3; c < w->faces.p[i] * 3 + 3; c++) {
        const uint32_t t = w->twin.p[c];
        w->left.p[c] = t != NONE && w->ring.p[t / 3] != NONE ? w->cost.p[c] : 0;
    }
    for (;;) {
        for (size_t i = 0; i < w->faces.n; i++) w->level.p[w->faces.p[i]] = NONE;
        w->line.n = 0;
        for (size_t i = 0; i < w->faces.n; i++) if (w->ring.p[w->faces.p[i]] == SOURCE) { w->level.p[w->faces.p[i]] = 0; PUSH(w->m, w->line, w->faces.p[i]); }
        const size_t from = w->line.n;
        if (!straight_way(w, SINK)) break;
        for (size_t i = 0; i < w->faces.n; i++) w->at.p[w->faces.p[i]] = 0;
        // Along the levels to the sink, as much as goes, until no way is left.
        for (size_t i = 0; i < from; i++) {
            const uint32_t s = w->line.p[i];
            Ids *path = &w->line;
            const size_t base = path->n;
            for (uint32_t f = s;;) {
                if (w->ring.p[f] == SINK) {
                    uint32_t least_ = NONE;
                    for (size_t k = base; k < path->n; k++) least_ = w->left.p[path->p[k]] < least_ ? w->left.p[path->p[k]] : least_;
                    size_t to = path->n;
                    for (size_t k = path->n; k-- > base;) { const uint32_t c = path->p[k]; w->left.p[c] -= least_; w->left.p[w->twin.p[c]] += least_; if (!w->left.p[c]) to = k; }
                    f = path->p[to] / 3;
                    path->n = to;
                    continue;
                }
                uint32_t *k = &w->at.p[f];
                for (; *k < 3; ++*k) { const uint32_t c = f * 3 + *k; if (w->left.p[c] && w->ring.p[w->twin.p[c] / 3] != NONE && w->level.p[w->twin.p[c] / 3] == w->level.p[f] + 1) break; }
                if (*k < 3) { const uint32_t c = f * 3 + *k; PUSH(w->m, *path, c); f = w->twin.p[c] / 3; continue; }
                if (path->n == base) break;
                f = path->p[--path->n] / 3;
                w->at.p[f]++;
            }
        }
    }
}
/// Every seam between pieces (`label`, of each face; NONE: of none) drawn straight, pair after pair, so many times over.
static void straighten(Ids twin, Ids cost, Ids label, Ids faces, int rounds) {
    Mem own;
    mem_open(&own);
    Straight w = {.twin = twin, .cost = cost, .label = label, .ring = ids_of(&own, label.n, NONE), .level = ids_of(&own, label.n, NONE), .left = ids_of(&own, twin.n, 0), .at = ids_of(&own, label.n, 0), .m = &own};
    Keyeds seams = {0}, spare = {0};
    Ids seeds = {0};
    for (int round = 0; round < rounds; round++) {
        seams.n = 0;
        for (size_t i = 0; i < faces.n; i++) for (uint32_t c = faces.p[i] * 3; c < faces.p[i] * 3 + 3; c++) {
            const uint32_t t = twin.p[c];
            if (t == NONE || c > t) continue;
            const uint32_t a = label.p[c / 3], b = label.p[t / 3];
            if (a == b || a == NONE || b == NONE) continue;
            PUSH(&own, seams, (Keyed){(uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a), c});
        }
        sort_keyed(&own, &seams, &spare, 1);
        SIZED(&own, seeds, seams.n);
        for (size_t i = 0; i < seams.n; i++) seeds.p[i] = seams.p[i].v;
        for (size_t i = 0, to; i < seams.n; i = to) {
            for (to = i; to < seams.n && seams.p[to].key == seams.p[i].key;) to++;
            straight_pair(&w, (uint32_t)(seams.p[i].key >> 32), (uint32_t)seams.p[i].key, seeds.p + i, to - i);
        }
    }
    mem_close(&own);
}
/// The faces of each piece in order; one that hangs together no more is as many as it has parts.
static Lists labelled(Mem *mem, Ids twin, Ids label, Ids faces) {
    Mem own;
    mem_open(&own);
    Ids owner = {0}, name = {0}, many = {0};
    SIZED(&own, owner, label.n);
    for (size_t i = 0; i < faces.n; i++) owner.p[faces.p[i]] = faces.p[i];
    for (size_t i = 0; i < faces.n; i++) for (uint32_t c = faces.p[i] * 3; c < faces.p[i] * 3 + 3; c++)
        if (twin.p[c] != NONE && c < twin.p[c] && label.p[c / 3] == label.p[twin.p[c] / 3]) one(owner, c / 3, twin.p[c] / 3);
    name = ids_of(&own, label.n, NONE);
    many = ids_of(&own, label.n, 0);
    Lists out = {0};
    for (size_t i = 0; i < faces.n; i++) many.p[root(owner, faces.p[i])]++;
    for (size_t i = 0; i < faces.n; i++) {
        const uint32_t r = root(owner, faces.p[i]);
        if (name.p[r] == NONE) { name.p[r] = (uint32_t)out.n; Ids l = {0}; SIZED(mem, l, many.p[r]); l.n = 0; PUSH(mem, out, l); }
        Ids *l = &AT(out, name.p[r]);
        l->p[l->n++] = faces.p[i];
    }
    mem_close(&own);
    return out;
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
/// Where a sheet begins that has one rim (`rim`, its points in their order round it): the rim as long as it is and turned as the curvature within it
/// says (Sawhney and Crane's boundary first flattening, with nothing stretched along the rim), all else in the middle of its neighbours. Unfolded face by
/// face a part of a curved sheet may come to lie the wrong way up, and no fitting turns it over again. False when no such rim closes.
static void solved(const Rows *r, const uint8_t *held, const D2 *b, D2 *x, int most_, Mem *own);
static bool begun(const Rows *r, Owns own, Ids point, Ids rim, D2s at) {
    Mem mem;
    mem_open(&mem);
    const size_t count = at.n, n = rim.n;
    Flags held = {0};
    D2s b = {0}, x = {0};
    Reals angle = {0}, long_ = {0}, turn = {0};
    SIZED(&mem, held, count); SIZED(&mem, b, count); SIZED(&mem, x, count); SIZED(&mem, angle, count); SIZED(&mem, long_, n); SIZED(&mem, turn, n);
    FILL(held, 0); FILL(angle, 0.); FILL(x, d2(0., 0.));
    for (size_t i = 0; i < n; i++) { if (AT(held, rim.p[i])) { mem_close(&mem); return false; } held.p[rim.p[i]] = 1; }
    for (size_t f = 0; f < own.n; f++) for (int k = 0; k < 3; k++) {
        const D2 p = own.p[f].p[k], q = own.p[f].p[(k + 1) % 3], s = own.p[f].p[(k + 2) % 3];
        const double e0 = q.c[0] - p.c[0], e1 = q.c[1] - p.c[1], g0 = s.c[0] - p.c[0], g1 = s.c[1] - p.c[1];
        AT(angle, point.p[f * 3 + (size_t)k]) += atan2(fabs(e0 * g1 - e1 * g0), e0 * g0 + e1 * g1);
    }
    const double pi = 3.14159265358979323846264338327950288;
    for (size_t i = 0; i < count; i++) b.p[i] = d2(angle.p[i] - 2. * pi, 0.);
    solved(r, held.p, b.p, x.p, 400, &mem);
    // The rim's turns, and how long each step of it is: the edge from one of its points to the next is a face's own.
    double all = 0.;
    for (size_t i = 0; i < n; i++) {
        const uint32_t v = rim.p[i];
        double pull_ = 0.;
        for (uint32_t e = r->row.p[v]; e < r->row.p[v + 1]; e++) pull_ -= r->val.p[e] * x.p[r->col.p[e]].c[0];
        turn.p[i] = pi - angle.p[v] + pull_;
    }
    Keyeds k = {0}, spare = {0};
    for (size_t f = 0; f < own.n; f++) for (uint32_t c = 0; c < 3; c++) {
        const uint64_t i = point.p[f * 3 + c], j = point.p[f * 3 + (c + 1) % 3];
        if (held.p[i] && held.p[j]) PUSH(&mem, k, (Keyed){i << 32 | j, (uint32_t)(f * 3 + c)});
    }
    sort_keyed(&mem, &k, &spare, 1);
    bool good = true;
    for (size_t i = 0; i < n && good; i++) {
        const uint64_t want = (uint64_t)rim.p[i] << 32 | rim.p[(i + 1) % n];
        size_t lo = 0, hi = k.n;
        while (lo < hi) { const size_t m = (lo + hi) / 2; if (k.p[m].key < want) lo = m + 1; else hi = m; }
        good = lo < k.n && k.p[lo].key == want;
        if (!good) break;
        const Own *o = &own.p[k.p[lo].v / 3];
        const D2 p = o->p[k.p[lo].v % 3], q = o->p[(k.p[lo].v + 1) % 3];
        long_.p[i] = most(hypot(q.c[0] - p.c[0], q.c[1] - p.c[1]), 1e-9);
        all += long_.p[i];
    }
    // Laid out one after another, and what it is short of closing shared out by length.
    double way = 0., gap[2] = {0., 0.}, t00 = 0., t01 = 0., t11 = 0.;
    for (size_t i = 0; i < n && good; i++) {
        way += turn.p[i];
        const double c = cos(way), s = sin(way), l = long_.p[i];
        gap[0] += l * c; gap[1] += l * s;
        t00 += l * c * c; t01 += l * c * s; t11 += l * s * s;
        turn.p[i] = way;
    }
    const double under = t00 * t11 - t01 * t01;
    if (good && under > 1e-12 * all * all) {
        const double u0 = (t11 * gap[0] - t01 * gap[1]) / under, u1 = (t00 * gap[1] - t01 * gap[0]) / under;
        D2 now = d2(0., 0.);
        for (size_t i = 0; i < n; i++) {
            const double c = cos(turn.p[i]), s = sin(turn.p[i]), l = long_.p[i] * most(1. - (c * u0 + s * u1), .05);
            at.p[rim.p[i]] = now;
            now = d2(now.c[0] + l * c, now.c[1] + l * s);
        }
        for (size_t i = 0; i < count; i++) { b.p[i] = d2(0., 0.); if (!held.p[i]) at.p[i] = d2(0., 0.); }
        solved(r, held.p, b.p, at.p, 400, &mem);
        for (size_t i = 0; i < count && good; i++) good = isfinite(at.p[i].c[0]) && isfinite(at.p[i].c[1]);
    } else good = false;
    mem_close(&mem);
    return good;
}
/// Conjugate gradients for the places that are not held, from where they are.
static void solved(const Rows *r, const uint8_t *held, const D2 *b, D2 *x, int most_, Mem *own) {
    const size_t count = r->diag.n;
    D2s l[4] = {{0}};
    for (int i = 0; i < 4; i++) SIZED(own, l[i], count);
    D2 *res = l[0].p, *z = l[1].p, *p = l[2].p, *ap = l[3].p;
    rows_times(r, x, ap);
    Reals inv = {0};
    SIZED(own, inv, count);
    for (size_t i = 0; i < count; i++) inv.p[i] = held[i] ? 0. : 1. / most(r->diag.p[i], 1e-30);
    double rz[2] = {0., 0.};
    for (size_t i = 0; i < count; i++) for (int k = 0; k < 2; k++) {
        res[i].c[k] = held[i] ? 0. : b[i].c[k] - ap[i].c[k];
        p[i].c[k] = z[i].c[k] = res[i].c[k] * inv.p[i];
        rz[k] += res[i].c[k] * z[i].c[k];
    }
    const double first[2] = {rz[0], rz[1]};
    for (int turn = 0; turn < most_; turn++) {
        if (rz[0] <= first[0] * 1e-6 + 1e-24 && rz[1] <= first[1] * 1e-6 + 1e-24) break;
        rows_times(r, p, ap);
        double pap[2] = {0., 0.}, to[2] = {0., 0.}, a[2], g[2];
        for (size_t i = 0; i < count; i++) for (int k = 0; k < 2; k++) if (!held[i]) pap[k] += p[i].c[k] * ap[i].c[k];
        for (int k = 0; k < 2; k++) a[k] = pap[k] > 1e-30 ? rz[k] / pap[k] : 0.;
        for (size_t i = 0; i < count; i++) if (!held[i]) for (int k = 0; k < 2; k++) {
            x[i].c[k] += a[k] * p[i].c[k];
            res[i].c[k] -= a[k] * ap[i].c[k];
            z[i].c[k] = res[i].c[k] * inv.p[i];
            to[k] += res[i].c[k] * z[i].c[k];
        }
        for (int k = 0; k < 2; k++) g[k] = rz[k] > 1e-30 ? to[k] / rz[k] : 0.;
        for (size_t i = 0; i < count; i++) for (int k = 0; k < 2; k++) p[i].c[k] = held[i] ? 0. : z[i].c[k] + g[k] * p[i].c[k];
        rz[0] = to[0]; rz[1] = to[1];
    }
}
/// What a sheet is fitted with: its faces by themselves, its matrix by rows, and lists to work in.
typedef struct { Owns own; Ids point; Threes weight; Rows r; D2 *b, *res, *z, *p, *ap, *from; double *inv; } Fit;
/// Points drawn to a place, each as hard as `by` times its neighbours hold it.
typedef struct { Reals by; D2s to; } Pins;
static Fit fitted(Mem *mem, Owns own, Ids point, size_t count) {
    Fit o = {.own = own, .point = point};
    size_t faces = own.n;
    // Half the cotangent of each corner's angle, kept above zero so no point is pushed over its neighbours.
    Pairs pairs = {0};
    SIZED(mem, o.weight, faces);
    SIZED(mem, pairs, faces * 6);
    for (size_t f = 0; f < faces; f++) {
        for (int k = 0; k < 3; k++) o.weight.p[f].k.c[k] = cot_of(&own.p[f], (k + 2) % 3);
        for (size_t k = 0; k < 3; k++) {
            uint64_t i = AT(point, f * 3 + k), j = AT(point, f * 3 + (k + 1) % 3);
            double w = o.weight.p[f].k.c[k];
            pairs.p[f * 6 + k * 2] = (Pair){i << 32 | j, w};
            pairs.p[f * 6 + k * 2 + 1] = (Pair){j << 32 | i, w};
        }
    }
    uv_pairs_sort(pairs.p, pairs.n);
    // The matrix by rows: each point's neighbours, both sides of an edge as one.
    Rows *r = &o.r;
    SIZED(mem, r->row, count + 1);
    SIZED(mem, r->col, pairs.n);
    SIZED(mem, r->val, pairs.n);
    SIZED(mem, r->diag, count);
    FILL(r->row, 0);
    FILL(r->diag, 0.);
    size_t n = 0;
    for (size_t x = 0; x < pairs.n; x++) {
        Pair p = pairs.p[x];
        uint32_t i = (uint32_t)(p.key >> 32);
        if (x && p.key == pairs.p[x - 1].key) r->val.p[n - 1] += p.w;
        else { r->col.p[n] = (uint32_t)p.key; r->val.p[n++] = p.w; AT(r->row, (size_t)i + 1)++; }
        AT(r->diag, i) += p.w;
    }
    for (size_t i = 0; i < count; i++) r->row.p[i + 1] += r->row.p[i];
    D2 **to[6] = {&o.b, &o.res, &o.z, &o.p, &o.ap, &o.from};
    for (int i = 0; i < 6; i++) { D2s l = {0}; SIZED(mem, l, count); *to[i] = l.p; }
    Reals inv = {0};
    SIZED(mem, inv, count);
    for (size_t i = 0; i < count; i++) inv.p[i] = 1. / most(r->diag.p[i], 1e-30);
    o.inv = inv.p;
    return o;
}
/// Made as rigid as it can be: every face turned to fit and the points put between them, over and over. `side`: about how wide it all is;
/// `near_`: how much of what is wrong each round may leave to the next.
static void rigid(const Fit *o, D2s at, int rounds, double near_, double side, const Pins *pins) {
    const size_t faces = o->own.n, count = at.n;
    D2 *b = o->b, *res = o->res, *z = o->z, *p = o->p, *ap = o->ap, *from = o->from, *x = at.p;
    const uint32_t *pt = o->point.p;
    const double *diag = o->r.diag.p, *inv = o->inv, *by = pins ? pins->by.p : NULL;
    for (int round = 0; round < rounds; round++) {
        memset(b, 0, count * sizeof *b);
        for (size_t f = 0; f < faces; f++) {
            const Own *own = &o->own.p[f];
            const double *w = o->weight.p[f].k.c;
            D2 u[3] = {x[pt[f * 3]], x[pt[f * 3 + 1]], x[pt[f * 3 + 2]]};
            double c = 0., s = 0.;
            for (int k = 0; k < 3; k++) {
                int j = (k + 1) % 3;
                double x0 = own->p[k].c[0] - own->p[j].c[0], x1 = own->p[k].c[1] - own->p[j].c[1], y0 = u[k].c[0] - u[j].c[0], y1 = u[k].c[1] - u[j].c[1];
                c += w[k] * (x0 * y0 + x1 * y1);
                s += w[k] * (x0 * y1 - x1 * y0);
            }
            double l = most(sqrt(c * c + s * s), 1e-30);
            c /= l; s /= l;
            for (size_t k = 0; k < 3; k++) {
                size_t j = (k + 1) % 3;
                double x0 = own->p[k].c[0] - own->p[j].c[0], x1 = own->p[k].c[1] - own->p[j].c[1], t0 = w[k] * (c * x0 - s * x1), t1 = w[k] * (s * x0 + c * x1);
                D2 *bi = &b[pt[f * 3 + k]], *bj = &b[pt[f * 3 + j]];
                // All four are read before any is written: a face may have one point twice.
                D2 i2 = d2(bi->c[0] + t0, bi->c[1] + t1), j2 = d2(bj->c[0] - t0, bj->c[1] - t1);
                *bi = i2; *bj = j2;
            }
        }
        // Conjugate gradients from where the points are.
        rows_times(&o->r, x, ap);
        if (by) for (size_t i = 0; i < count; i++) if (by[i] > 0.) for (int k = 0; k < 2; k++) { b[i].c[k] += by[i] * diag[i] * pins->to.p[i].c[k]; ap[i].c[k] += by[i] * diag[i] * x[i].c[k]; }
        double rz[2] = {0., 0.};
        for (size_t i = 0; i < count; i++) {
            double under = most(diag[i], 1e-30);
            for (int k = 0; k < 2; k++) {
                res[i].c[k] = b[i].c[k] - ap[i].c[k];
                p[i].c[k] = z[i].c[k] = res[i].c[k] / under;
                rz[k] += res[i].c[k] * z[i].c[k];
            }
        }
        double first[2] = {rz[0], rz[1]};
        memcpy(from, x, count * sizeof *x);
        for (int turn = 0; turn < 80; turn++) {
            if (rz[0] <= first[0] * near_ + 1e-24 && rz[1] <= first[1] * near_ + 1e-24) break;
            rows_times(&o->r, p, ap);
            if (by) for (size_t i = 0; i < count; i++) if (by[i] > 0.) for (int k = 0; k < 2; k++) ap[i].c[k] += by[i] * diag[i] * p[i].c[k];
            double pap[2] = {0., 0.}, to[2] = {0., 0.}, a[2], g[2];
            for (size_t i = 0; i < count; i++) { pap[0] += p[i].c[0] * ap[i].c[0]; pap[1] += p[i].c[1] * ap[i].c[1]; }
            for (int k = 0; k < 2; k++) a[k] = pap[k] > 1e-30 ? rz[k] / pap[k] : 0.;
            // With what one may leave to the next round, by numbers found beforehand: to the last bit it is not the same.
            if (near_ > 1e-3) { for (size_t i = 0; i < count; i++) for (int k = 0; k < 2; k++) {
                x[i].c[k] += a[k] * p[i].c[k];
                res[i].c[k] -= a[k] * ap[i].c[k];
                z[i].c[k] = res[i].c[k] * inv[i];
                to[k] += res[i].c[k] * z[i].c[k];
            } } else for (size_t i = 0; i < count; i++) {
                double under = most(diag[i], 1e-30);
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
/// Whether any two of these lines between points cross, by more than `hair_`, and by the least there is where that is below 0: a line that
/// goes over another just at its end does not count else. `who`: every two that do, up to 64 of them; else the first is enough.
static bool crosses(Mem *mem, Edges rim, D2s at, double hair_, Edges *who) {
    if (rim.n < 4) return false;
    double lo[2] = {DBL_MAX, DBL_MAX}, hi[2] = {-DBL_MAX, -DBL_MAX}, along = 0.;
    for (size_t i = 0; i < rim.n; i++) {
        D2 a = AT(at, rim.p[i].v[0]), b = AT(at, rim.p[i].v[1]);
        for (int k = 0; k < 2; k++) { lo[k] = least(least(lo[k], a.c[k]), b.c[k]); hi[k] = most(most(hi[k], a.c[k]), b.c[k]); }
        along += hypot(a.c[0] - b.c[0], a.c[1] - b.c[1]);
    }
    double wide_ = most(hi[0] - lo[0], hi[1] - lo[1]);
    double cell = most(most(along / (double)rim.n * 1.5, wide_ / 256.), 1e-9), hair = hair_ < 0. ? 0. : most(wide_ * 2e-5, hair_);
    // No cell is so small that there are more than these.
    int32_t last[2] = {cell_on((hi[0] - lo[0]) / cell, 257), cell_on((hi[1] - lo[1]) / cell, 257)};
    Mem own;
    mem_open(&own);
    Ids head = ids_of(&own, (size_t)(last[0] + 1) * (size_t)(last[1] + 1), NONE);
    LIST(Edge, Links);
    Links links = {0};                 // a line, and the one put in the cell before it
    bool found = false, any = false;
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
                any |= found;
                if (found && who) { PUSH(mem, *who, (Edge){{i, links.p[j].v[0]}}); found = who->n >= 64; }
            }
            PUSH(&own, links, (Edge){{i, *h}});
            *h = (uint32_t)links.n - 1;
        }
    }
    mem_close(&own);
    return any;
}
/// Whether a flat piece lies over itself: its rim crosses its own rim somewhere. The two sides of a cut lie on one another, and which is
/// over which there is a matter of rounding: a crossing goes past the line by more than that. `where`: two faces at each place, in the memory before it.
static bool laps(Mem *mem, const Piece *p, Ids point, D2s at, double hair, Mem *where_mem, Edges *where) {
    Edges rim = {0};
    Ids of = {0};
    Edges who = {0};
    for (uint32_t c = 0; c < p->twin.n; c++) if (p->twin.p[c] == NONE) { PUSH(mem, rim, (Edge){{AT(point, c), AT(point, next(c))}}); PUSH(mem, of, c / 3); }
    if (!crosses(mem, rim, at, hair, where ? &who : NULL)) return false;
    for (size_t i = 0; i < who.n; i++) PUSH(where_mem, *where, (Edge){{AT(of, who.p[i].v[0]), AT(of, who.p[i].v[1])}});
    return true;
}
static V2s corners_flat(Mem *mem, Ids point, D2s at) {
    V2s o = {0};
    SIZED(mem, o, point.n);
    for (size_t c = 0; c < point.n; c++) { D2 p = AT(at, point.p[c]); o.p[c] = v2((float)p.c[0], (float)p.c[1]); }
    return o;
}
static inline double laid_twice(const D2 u[3]) { return (u[1].c[0] - u[0].c[0]) * (u[2].c[1] - u[0].c[1]) - (u[2].c[0] - u[0].c[0]) * (u[1].c[1] - u[0].c[1]); }

/// How many times the rim goes round a place.
static int round_it(const Ids rim, const D2s at, D2 q) {
    int n = 0;
    for (size_t i = 0; i < rim.n; i++) {
        const D2 a = at.p[rim.p[i]], b = at.p[rim.p[i + 1 < rim.n ? i + 1 : 0]];
        if ((a.c[1] <= q.c[1]) == (b.c[1] <= q.c[1])) continue;
        const double s = (b.c[0] - a.c[0]) * (q.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (q.c[0] - a.c[0]);
        if (b.c[1] > a.c[1] ? s > 0. : s < 0.) n += b.c[1] > a.c[1] ? 1 : -1;
    }
    return n;
}
/// Where a piece lies a little over itself, as the two sides of a slit do, both sides are drawn out of each other, each by half, and the rest fitted
/// to that. ENTANGLED: too far over itself to be drawn out. `look`: only looked at. `deep`: how far
/// over itself it lay; no more than `hair` is let be.
typedef enum { APART, DRAWN, ENTANGLED } Push;
static Push pushed(Mem *mem, const Fit *fit, Ids rim, D2s at, double side, double hair, bool look, double *deep) {
    *deep = 0.;
    Edges lines = {0};
    for (size_t i = 0; i < rim.n; i++) PUSH(mem, lines, (Edge){{rim.p[i], rim.p[i + 1 < rim.n ? i + 1 : 0]}});
    if (!crosses(NULL, lines, at, -1., NULL)) return APART;
    const double gap = side * 2e-3;
    Pins pins = {0};
    SIZED(mem, pins.by, at.n); SIZED(mem, pins.to, at.n);
    FILL(pins.by, 0.); FILL(pins.to, d2(0., 0.));
#define DRAW(v, dx, dy) do { const uint32_t v_ = (v); pins.by.p[v_] += 1.; pins.to.p[v_].c[0] += dx; pins.to.p[v_].c[1] += dy; } while (0)
    size_t many = 0;
    for (size_t i = 0; i < rim.n; i++) {
        const uint32_t v = rim.p[i], u = rim.p[i ? i - 1 : rim.n - 1], w = rim.p[i + 1 < rim.n ? i + 1 : 0];
        const D2 p = at.p[v], a = at.p[u], b = at.p[w];
        // Out of the piece here: right of the way round.
        double x = b.c[1] - a.c[1], y = a.c[0] - b.c[0], l = hypot(x, y);
        if (l < 1e-12 * side) continue;
        x /= l; y /= l;
        if (round_it(rim, at, d2(p.c[0] + x * gap * .1, p.c[1] + y * gap * .1)) < 1) continue;
        // Inside another part of it: out over the nearest of its rim that looks this way.
        double near = DBL_MAX, to[2] = {0., 0.}, n[2] = {0., 0.};
        size_t at_ = 0;
        for (size_t j = 0; j < lines.n; j++) {
            const Edge e = lines.p[j];
            if (e.v[0] == v || e.v[1] == v) continue;
            const D2 c = at.p[e.v[0]], d = at.p[e.v[1]];
            const double ex = d.c[0] - c.c[0], ey = d.c[1] - c.c[1], el = hypot(ex, ey);
            if (el < 1e-12 * side || (ey * x - ex * y) > .5 * el) continue;
            const double k = within(((p.c[0] - c.c[0]) * ex + (p.c[1] - c.c[1]) * ey) / (el * el), 0., 1.), qx = c.c[0] + ex * k, qy = c.c[1] + ey * k;
            const double far = hypot(p.c[0] - qx, p.c[1] - qy);
            if (far < near) { near = far; to[0] = qx; to[1] = qy; n[0] = ey / el; n[1] = -ex / el; at_ = j; }
        }
        if (near > side * .06) { if (near < DBL_MAX) { *deep = near; return ENTANGLED; } continue; }
        *deep = most(*deep, near);
        const double hx = (to[0] - p.c[0] + n[0] * gap) / 2., hy = (to[1] - p.c[1] + n[1] * gap) / 2.;
        DRAW(v, p.c[0] + hx, p.c[1] + hy);
        for (int k = 0; k < 2; k++) { const uint32_t o = lines.p[at_].v[k]; DRAW(o, at.p[o].c[0] - hx, at.p[o].c[1] - hy); }
        many++;
    }
#undef DRAW
    if (!many || *deep < hair) return APART;
    if (look) return DRAWN;
    for (size_t i = 0; i < at.n; i++) if (pins.by.p[i] > 0.) { for (int k = 0; k < 2; k++) pins.to.p[i].c[k] /= pins.by.p[i]; pins.by.p[i] = 2.; }
    rigid(fit, at, 2, 1e-2, side, &pins);
    return DRAWN;
}

/// The most a piece may be stretched over all of it, and the share of it that may be by more than half.
typedef struct { float all; double share; } Stretch;
static const Stretch STRETCH = {1.06f, 0.015}, SMALL = {1.09f, 0.03};

/// One no wider than some sixty pixels loses more to the room round its halves: no larger than this.
static double small_(const Sheeted *sh) { return 4096. * 9. * sh->hair * sh->hair; }

/// A piece unfolded face by face from its middle: where each of its `count` points comes to lie.
static D2s unfolded(Mem *own, const Mesh *m, const Piece *of, Owns flat, Ids point, size_t count, double tiny) {
    const Piece p = *of;
    const size_t faces = p.faces.n;
#define CORNER(c) point_of(m, p.faces.p[(c) / 3] * 3 + (uint32_t)((c) % 3))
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
#undef CORNER
    return at;
}
/// Lays an opened piece flat: unfolded face by face from its middle, then made as rigid as possible. False when it folds over, laps
/// itself or stretches too far. The flat piece is `p`'s own, no copy.
static bool unroll(Mem *mem, const Sheeted *sh, Piece p, Stretch upto, bool anew, Flat *out, Edges *where) {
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
    D2s at = unfolded(own, m, &p, flat, point, count, tiny);
    for (size_t i = 0; i < count; i++) if (!isfinite(at.p[i].c[0]) || !isfinite(at.p[i].c[1])) goto done;
    double side = sqrt(all);
    double deep = 0.;
    if (faces > 2) {
        const Fit fit = fitted(own, flat, point, count);
        Ids rim = {0};
        if (anew) { const Rims r = rims_of(own, &p); if (r.from.n == 2) for (size_t i = 0; i < r.at.n; i++) PUSH(own, rim, point.p[r.at.p[i]]); }
        if (rim.n > 2) {
            D2s to = {0};
            SIZED(own, to, count);
            if (begun(&fit.r, flat, point, rim, to)) copy(at.p, to.p, count * sizeof *at.p);
        }
        // What will never do is told after a few rounds: the start is near to where it ends.
        const bool new_ = rim.n > 2;
        rigid(&fit, at, new_ ? 4 : 24, new_ ? 1e-2 : 1e-4, side, NULL);
        double over = 0.;
        if (new_) for (size_t f = 0; f < faces; f++) { const D2 u[3] = {at.p[point.p[f * 3]], at.p[point.p[f * 3 + 1]], at.p[point.p[f * 3 + 2]]}; if (laid_twice(u) < 0.) over += own_area(&flat.p[f]); }
        if (new_ && over < all * 3e-3 && pushed(own, &fit, rim, at, side, sh->hair * .1, true, &deep) != ENTANGLED) {
            rigid(&fit, at, 8, 1e-2, side, NULL);
            for (int tries = 0; tries < 8 && pushed(own, &fit, rim, at, side, sh->hair * .1, false, &deep) == DRAWN; tries++) {}
            if (deep > 0.) pushed(own, &fit, rim, at, side, sh->hair * .1, true, &deep);
        }
    }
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
    if (anew && all < small_(sh)) upto = SMALL;
    if (stretch > upto.all || bad > all * upto.share || (laps(own, &p, point, at, deep > sh->hair ? -1. : sh->hair, mem, where) || deep > sh->hair)) goto done;
    *out = (Flat){p, corners_flat(mem, point, at), stretch, (float)all, {0, 0}};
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
    const Fit fit = fitted(own, flat, point, count);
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
        rigid(&fit, next_, 1, 1e-4, 0., NULL);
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
    if (laps(own, &p, point, at, sh->hair, NULL, NULL)) goto done;
    *out = (Flat){p, corners_flat(mem, point, at), 1.f, (float)all, {0, 0}};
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
        over = crosses(NULL, rim, at, 0., NULL);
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
    Piece p = piece_new(&own, each_own(&own, faces.n), twins_of(&own, &sh, on, 1, NULL));
    Flat laid;
    // Beaten hollow it is stretched more than what is cut to lie flat, and an ornament forgives it.
    bool good = faces.n && (unroll(&own, &sh, p, (Stretch){1.4f, 0.4}, false, &laid, NULL) || spread_flat(&own, &sh, p, &laid));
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

bool uv_laid(Mem *mem, V3s at, Tris faces, V2s *out) {
    Mem own;
    mem_open(&own);
    const Mesh m = mesh_of_tris(&own, at, faces);
    Flags on = {0};
    SIZED(&own, on, faces.n);
    memset(on.p, 1, faces.n);
    const Sheeted sh = sheeted(&m, on);
    const Piece p = piece_new(&own, each_own(&own, faces.n), twins_of(&own, &sh, on, 1, NULL));
    size_t count;
    const Ids point = points_of(&own, &p, &count);
    const Owns flat = alone_all(&own, &m, &p);
    double all = 0., over = 0., wrong = 0.;
    for (size_t f = 0; f < faces.n; f++) all += own_area(&flat.p[f]);
    bool good = all > 0.;
    if (good) {
        D2s x = {0};
        const Fit fit = fitted(&own, flat, point, count);
        const Rims r = rims_of(&own, &p);
        Ids rim = {0};
        if (r.from.n == 2) for (size_t i = 0; i < r.at.n; i++) PUSH(&own, rim, point.p[r.at.p[i]]);
        SIZED(&own, x, count);
        if (rim.n < 3 || !begun(&fit.r, flat, point, rim, x)) x = unfolded(&own, &m, &p, flat, point, count, all * 1e-7 / (double)faces.n);
        for (size_t i = 0; i < count && good; i++) good = isfinite(x.p[i].c[0]) && isfinite(x.p[i].c[1]);
        if (good) rigid(&fit, x, 60, 1e-3, sqrt(all) * .05, NULL);
        for (size_t f = 0; f < faces.n && good; f++) {
            const D2 u[3] = {x.p[point.p[f * 3]], x.p[point.p[f * 3 + 1]], x.p[point.p[f * 3 + 2]]};
            const double own_ = own_area(&flat.p[f]);
            if (laid_twice(u) < 0.) over += own_;
            if ((double)pull(&flat.p[f], u) > 1.6) wrong += own_;
        }
        good = good && over < all * .01 && wrong < all * .1;
        if (good) {
            *out = (V2s){0};
            SIZED(mem, *out, at.n);
            FILL(*out, v2(0.f, 0.f));
            for (size_t c = 0; c < faces.n * 3; c++) { const D2 q = x.p[point.p[c]]; AT(*out, faces.p[c / 3].v[c % 3]) = v2((float)(q.c[0] - x.p[0].c[0]), (float)(q.c[1] - x.p[0].c[1])); }
        }
    }
    mem_close(&own);
    return good;
}

// ------------------------------------------------------------------ the pieces settled

/// Faces to be unrolled, and what came of it: a flat piece, or parts to be tried each by itself. `round`: how round it was let grow.
typedef struct { Ids faces; double round; bool done; Flat flat; Lists parts; } Settle;
LIST(Settle, Settles);
typedef struct { const Sheeted *sh; Ids twin, cost; Settles of; Mem *mem; } Settling;
/// The seams between the parts of a piece drawn straight.
static void parts_straight(Mem *mem, Ids cost, const Piece *p, Lists *parts) {
    Mem own;
    mem_open(&own);
    const size_t n = p->faces.n;
    Ids label = ids_of(&own, n, NONE), all = each_own(&own, n), here = {0}, table = ids_of(&own, p->faces.p[n - 1] - p->faces.p[0] + 1, NONE);
    for (uint32_t i = 0; i < n; i++) AT(table, p->faces.p[i] - p->faces.p[0]) = i;
    for (uint32_t k = 0; k < parts->n; k++) for (size_t i = 0; i < parts->p[k].n; i++) AT(label, AT(table, parts->p[k].p[i] - p->faces.p[0])) = k;
    SIZED(&own, here, n * 3);
    for (size_t c = 0; c < n * 3; c++) here.p[c] = AT(cost, (size_t)p->faces.p[c / 3] * 3 + c % 3);
    straighten(p->twin, here, label, all, 2);
    *parts = labelled(mem, p->twin, label, all);
    for (size_t k = 0; k < parts->n; k++) for (size_t i = 0; i < parts->p[k].n; i++) parts->p[k].p[i] = p->faces.p[parts->p[k].p[i]];
    mem_close(&own);
}
/// What of a piece lies over one another cut from each other where that costs least, one after another; each place keeps an eighth of the part round it.
static void apart(Mem *mem, Ids cost, const Piece *p, Edges where, Lists *parts) {
    const size_t n = p->faces.n;
    Mem own;
    mem_open(&own);
    Ids here = {0}, label = ids_of(&own, n, 0), all = each_own(&own, n);
    SIZED(&own, here, n * 3);
    for (size_t c = 0; c < n * 3; c++) here.p[c] = AT(cost, (size_t)p->faces.p[c / 3] * 3 + c % 3);
    Straight w = {.twin = p->twin, .cost = here, .ring = ids_of(&own, n, NONE), .level = ids_of(&own, n, NONE), .left = ids_of(&own, n * 3, 0), .at = ids_of(&own, n, 0), .m = &own};
    const uint32_t name[2] = {SOURCE, SINK};
    uint32_t many = 1;
    for (size_t at = 0; at < where.n && many < 12; at++) {
        const uint32_t *two = where.p[at].v, of = AT(label, two[0]);
        if (two[0] == two[1] || AT(label, two[1]) != of) continue;
        w.faces.n = 0;
        for (uint32_t i = 0; i < n; i++) if (label.p[i] == of) { PUSH(&own, w.faces, i); w.ring.p[i] = 0; w.level.p[i] = NONE; }
        const size_t each = w.faces.n / 8;
        if (each) {
            Ids line[2] = {{0}, {0}};
            for (int k = 0; k < 2; k++) { w.ring.p[two[k]] = name[k]; PUSH(&own, line[k], two[k]); }
            for (size_t i = 0; i < each; i++) for (int k = 0; k < 2; k++) if (i < line[k].n && line[k].n < each) for (uint32_t c = line[k].p[i] * 3; c < line[k].p[i] * 3 + 3; c++) {
                const uint32_t t = p->twin.p[c];
                if (t != NONE && !w.ring.p[t / 3]) { w.ring.p[t / 3] = name[k]; PUSH(&own, line[k], t / 3); }
            }
            straight_flow(&w);
            for (size_t i = 0; i < w.faces.n; i++) if (w.level.p[w.faces.p[i]] == NONE) label.p[w.faces.p[i]] = many;
            many++;
        }
        for (size_t i = 0; i < w.faces.n; i++) w.ring.p[w.faces.p[i]] = NONE;
    }
    if (many > 1) *parts = labelled(mem, p->twin, label, all);
    for (size_t k = 0; k < parts->n; k++) for (size_t i = 0; i < parts->p[k].n; i++) parts->p[k].p[i] = p->faces.p[parts->p[k].p[i]];
    mem_close(&own);
}
static void settle_one(Mem *mem, const Sheeted *sh, Ids twin, Ids cost, Settle *s) {
    Mem own;
    mem_open(&own);
    s->done = true;
    Piece piece = piece_new(&own, s->faces, twin), open = piece_copy(mem, &piece);
    Edges where = {0};
    const bool sheet = opened(sh, &open);
    if (sheet) zipped(sh, &open);
    if (sheet && unroll(mem, sh, open, STRETCH, true, &s->flat, &where)) { mem_close(&own); return; }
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
    if (where.n) apart(mem, cost, &piece, where, &s->parts);
    if (s->parts.n < 2 && s->round > 1e-5 && sided(sh, &piece)) s->parts = grow(mem, sh, &piece, s->round);
    if (s->parts.n < 2) {
        s->parts.n = 0;
        Ids half[2];
        halves(mem, sh, s->faces, twin, half);
        for (int k = 0; k < 2; k++) if (half[k].n) PUSH(mem, s->parts, half[k]);
    }
    parts_straight(mem, cost, &piece, &s->parts);
    mem_close(&own);
}
static void settle_some(void *of, size_t from, size_t to) {
    Settling *w = of;
    for (size_t i = from; i < to; i++) if (!w->of.p[i].done) settle_one(w->mem, w->sh, w->twin, w->cost, &w->of.p[i]);
}
/// Unrolls pieces; one that will not is cut where it turns, or where it does not turn, in halves, until each part will. All that are
/// left are tried at once, over and over, and parts take the place of what they were cut from.
static void settle(Mem *mem, const Sheeted *sh, Ids twin, Ids cost, Settles of, unsigned threads, Flats *out) {
    Mem own;
    mem_open(&own);
    for (bool more = of.n > 0; more;) {
        Settling w = {sh, twin, cost, of, mem};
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

/// `crumb`: one of the two is small and no strip.
typedef struct { uint32_t a, b; float s; bool crumb, good; Flat flat; } Match;
LIST(Match, Matches);
typedef struct { const Sheeted *sh; Ids twin; const Flats *flats; Matches of; Mem *mem; } Matching;
static bool banded(Mem *mem, const Sheeted *sh, Flat *f);
/// The least box round a flat piece, as it will lie.
static float room_of(Mem *mem, const Sheeted *sh, const Flat *f) { Flat lies_ = *f; banded(mem, sh, &lies_); const Shape s = uv_shape(mem, lies_.at, 1.f); return s.size.c[0] * s.size.c[1]; }
static const float WASTE = 1.4f;
static void match_some(void *of, size_t from, size_t to) {
    Matching *w = of;
    for (size_t i = from; i < to; i++) {
        Match *t = &w->of.p[i];
        const Flat *one_ = &AT(*w->flats, t->a), *two = &AT(*w->flats, t->b), *less = one_->area < two->area ? one_ : two, *more = less == one_ ? two : one_;
        const Ids a = one_->piece.faces, b = two->piece.faces;
        Ids faces = {0};
        // A small one may be stretched to be part of a large one, and that no more than it is.
        Stretch upto = STRETCH;
        if (t->crumb) upto = (Stretch){leastf(SMALL.all, mostf(STRETCH.all, (more->stretch * more->area + 1.15f * less->area) / mostf(more->area + less->area, 1e-30f))), SMALL.share};
        SIZED(w->mem, faces, a.n + b.n);
        for (size_t x = 0, y = 0, n = 0; n < faces.n; n++) faces.p[n] = y >= b.n || (x < a.n && a.p[x] < b.p[y]) ? a.p[x++] : b.p[y++];
        Piece p = piece_new(w->mem, faces, w->twin);
        t->good = opened(w->sh, &p);
        if (t->good) zipped(w->sh, &p);
        t->good = t->good && unroll(w->mem, w->sh, p, upto, true, &t->flat, NULL);
        // Two strips that meet at their ends askew would leave more empty beside them than they fill.
        if (t->good) t->good = room_of(w->mem, w->sh, &t->flat) < WASTE * (room_of(w->mem, w->sh, one_) + room_of(w->mem, w->sh, two));
    }
}
/// Neighbours tried as one, the longest shared edge for its size first, as long as any will. `were`: what they were joined from.
static void join(Mem *mem, const Sheeted *sh, Ids twin, Flats *flats, Flats *were, unsigned threads) {
    const Mesh *m = sh->m;
    Mem all;
    mem_open(&all);
    Longs failed = {0};                            // pairs that would not, by the lowest faces of the two, in order
    for (int round = 0, tried = 1; tried; round++) {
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
            // Two lengths of one band meet in an edge that is short beside their rims, and as wide as they are.
            const uint32_t thin = rim.p[a] < rim.p[b] ? a : b;
            const bool crumb = (double)flats->p[thin].area < small_(sh) && rim.p[thin] * rim.p[thin] < 60.f * flats->p[thin].area;
            if (!(s > (crumb ? .05f : .12f)) && !(l * rim.p[thin] > 1.6f * flats->p[thin].area)) continue;
            // Later on it is only crumbs, one after another, that a large piece takes in.
            if (round >= 12 && !crumb) continue;
            uint64_t who = (uint64_t)flats->p[a].piece.faces.p[0] << 32 | flats->p[b].piece.faces.p[0];
            size_t lo = 0, hi = failed.n;
            while (lo < hi) { size_t k = (lo + hi) / 2; if (failed.p[k] < who) lo = k + 1; else hi = k; }
            if (lo < failed.n && failed.p[lo] == who) continue;
            PUSH(&own, order, (Keyed){~((uint32_t)rank(s) ^ 0x80000000u), (uint32_t)pairs.n});
            PUSH(&own, pairs, (Match){.a = a, .b = b, .s = s, .crumb = crumb});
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
            if (t->good) {
                PUSH(mem, *were, flats->p[t->a]);
                PUSH(mem, *were, flats->p[t->b]);
                t->flat.of[0] = (uint32_t)were->n - 1;
                t->flat.of[1] = (uint32_t)were->n;
                flats->p[t->a] = t->flat;
                gone.p[t->b] = 1;
            }
            else PUSH(&all, failed, (uint64_t)flats->p[t->a].piece.faces.p[0] << 32 | flats->p[t->b].piece.faces.p[0]);
        }
        sort_numbers(failed.p, failed.n);
        size_t n = 0;
        for (size_t i = 0; i < flats->n; i++) if (!gone.p[i]) flats->p[n++] = flats->p[i];
        flats->n = n;
        tried = w.of.n > 0;
        mem_close(&own);
    }
    mem_close(&all);
}

/// A narrow band that lies round a middle, as a flat ring or a slice of a cone does, laid out as a straight strip: how far round is how far along, at the
/// radius halfway across. Its two rims are drawn out or pressed by half its width against that radius, nothing by more: it stays an arc where that is over BEND.
static const double BEND = .03;
static bool banded(Mem *mem, const Sheeted *sh, Flat *f) {
    const Piece *p = &f->piece;
    const size_t n = f->at.n;
    if (p->faces.n < 6) return false;
    // The circle that lies nearest to its corners.
    double mid[2] = {0., 0.}, a[3][4] = {{0.}};
    for (size_t i = 0; i < n; i++) for (int k = 0; k < 2; k++) mid[k] += (double)f->at.p[i].c[k] / (double)n;
    double wide_ = 0.;
    for (size_t i = 0; i < n; i++) wide_ = most(wide_, hypot((double)f->at.p[i].c[0] - mid[0], (double)f->at.p[i].c[1] - mid[1]));
    if (!(wide_ > 1e-9) || (double)f->area > wide_ * wide_ * .5) return false;
    for (size_t i = 0; i < n; i++) {
        const double x = ((double)f->at.p[i].c[0] - mid[0]) / wide_, y = ((double)f->at.p[i].c[1] - mid[1]) / wide_, row[4] = {x, y, 1., x * x + y * y};
        for (int j = 0; j < 3; j++) for (int k = 0; k < 4; k++) a[j][k] += row[j] * row[k];
    }
    for (int j = 0; j < 3; j++) {
        int top = j;
        for (int k = j + 1; k < 3; k++) if (fabs(a[k][j]) > fabs(a[top][j])) top = k;
        for (int k = 0; k < 4; k++) { const double was = a[j][k]; a[j][k] = a[top][k]; a[top][k] = was; }
        if (fabs(a[j][j]) < 1e-9 * (double)n) return false;
        for (int i = 0; i < 3; i++) if (i != j) { const double by = a[i][j] / a[j][j]; for (int k = j; k < 4; k++) a[i][k] -= by * a[j][k]; }
    }
    const double cx = a[0][3] / a[0][0] / 2., cy = a[1][3] / a[1][1] / 2., x0 = mid[0] + cx * wide_, y0 = mid[1] + cy * wide_;
    double low = DBL_MAX, high = 0.;
    for (size_t i = 0; i < n; i++) { const double r = hypot((double)f->at.p[i].c[0] - x0, (double)f->at.p[i].c[1] - y0); low = least(low, r); high = most(high, r); }
    const double r = (low + high) / 2.;
    // One that hardly bends lies as well as it is.
    if (high - low > r * 2. * BEND || r > wide_ * 40.) return false;
    Mem own;
    mem_open(&own);
    // Round from face to face, so that one that goes nearly all the way round is not torn where the angle begins anew.
    Flags seen = {0};
    SIZED(&own, seen, p->faces.n);
    FILL(seen, 0);
    Ids line = {0};
    PUSH(&own, line, 0u);
    seen.p[0] = 1;
    double round_ = atan2((double)f->at.p[0].c[1] - y0, (double)f->at.p[0].c[0] - x0);
    V2s to = {0};
    SIZED(mem, to, n);
    Reals turn = {0};
    SIZED(&own, turn, n);
    turn.p[0] = 0.;
    for (size_t i = 0; i < line.n; i++) {
        const uint32_t g = line.p[i];
        const uint32_t first = seen.p[g] - 1u;
        for (uint32_t k = 0; k < 3; k++) {
            const uint32_t c = g * 3 + k;
            double w = atan2((double)f->at.p[c].c[1] - y0, (double)f->at.p[c].c[0] - x0) - round_ - turn.p[g * 3 + first];
            w -= 6.283185307179586 * round(w / 6.283185307179586);
            turn.p[c] = turn.p[g * 3 + first] + w;
            to.p[c] = v2((float)(hypot((double)f->at.p[c].c[0] - x0, (double)f->at.p[c].c[1] - y0) - r), (float)(turn.p[c] * r));
        }
        for (uint32_t c = g * 3; c < g * 3 + 3; c++) {
            const uint32_t t = p->twin.p[c];
            if (t == NONE || seen.p[t / 3]) continue;
            // The corner across lies where the next one of this face does.
            turn.p[t] = turn.p[next(c)];
            seen.p[t / 3] = (uint8_t)(t % 3 + 1);
            PUSH(&own, line, t / 3);
        }
    }
    bool good = line.n == p->faces.n;
    double sum = 0., all = 0.;
    for (size_t i = 0; good && i < p->faces.n; i++) {
        const uint32_t c = p->faces.p[i] * 3;
        const Own o = alone(point_of(sh->m, c), point_of(sh->m, c + 1), point_of(sh->m, c + 2));
        const double area = own_area(&o);
        D2 u[3];
        for (size_t k = 0; k < 3; k++) { const V2 q = to.p[i * 3 + k]; u[k] = d2((double)q.c[0], (double)q.c[1]); }
        if (area <= (double)f->area * 1e-7 / (double)p->faces.n) continue;
        if (laid_twice(u) <= 0.) good = false;
        sum += (double)pull(&o, u) * area;
        all += area;
    }
    const float stretch = (float)(sum / most(all, 1e-30));
    good = good && stretch < STRETCH.all;
    if (good) { f->at = to; f->stretch = stretch; }
    mem_close(&own);
    return good;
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

/// How long the seams are that run where the surface goes on, and at which points they are.
static double open_seams(const Sheeted *sh, Ids twin, const Flats *flats, Flags at) {
    double all = 0.;
    for (size_t i = 0; i < flats->n; i++) {
        const Piece *p = &flats->p[i].piece;
        for (size_t c = 0; c < p->twin.n; c++) {
            const uint32_t k = p->faces.p[c / 3] * 3 + (uint32_t)(c % 3);
            if (p->twin.p[c] != NONE || AT(twin, k) == NONE) continue;
            all += (double)len(sub(point_of(sh->m, k), point_of(sh->m, next(k)))) / 2.;
            if (at.n) AT(at, sh->m->corners.p[k]) = AT(at, sh->m->corners.p[next(k)]) = 1;
        }
    }
    return all;
}
/// Those of a flat piece's faces, by their numbers in it, as they lay in it.
static Flat flat_part(Mem *mem, const Sheeted *sh, const Flat *f, Ids in) {
    Mem own;
    mem_open(&own);
    const Piece *p = &f->piece;
    Flat o = {.stretch = f->stretch, .area = -0.f};
    Ids table = ids_of(&own, p->faces.n, NONE);
    SIZED(mem, o.piece.faces, in.n);
    SIZED(mem, o.piece.twin, in.n * 3);
    SIZED(mem, o.at, in.n * 3);
    for (size_t j = 0; j < in.n; j++) table.p[in.p[j]] = (uint32_t)j;
    for (size_t j = 0; j < in.n; j++) {
        const uint32_t g = in.p[j];
        o.piece.faces.p[j] = p->faces.p[g];
        o.area += area_of(sh->m, p->faces.p[g]);
        for (size_t c = 0; c < 3; c++) {
            const uint32_t t = p->twin.p[g * 3 + c];
            o.piece.twin.p[j * 3 + c] = t == NONE || table.p[t / 3] == NONE ? NONE : table.p[t / 3] * 3 + t % 3;
            o.at.p[j * 3 + c] = f->at.p[g * 3 + c];
        }
    }
    mem_close(&own);
    return o;
}
/// A flat piece cut across its longer side, somewhere between two parts of that (0 to 1), where that costs least, and a narrow one rather where a seam beside it ends (`seam`,
/// by point): its parts lie as they lay.
static const float NARROW = .1f;
static void shorter(Mem *mem, const Sheeted *sh, Ids cost, Flags seam, const Flat *f, V2 turn, const float at[2], Flats *out) {
    Mem own;
    mem_open(&own);
    const Piece *p = &f->piece;
    const size_t n = p->faces.n;
    Ids here = {0};
    SIZED(&own, here, n * 3);
    float lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX};
#define ALONG(p_, k_) ((k_) ? (p_).c[0] * turn.c[1] + (p_).c[1] * turn.c[0] : (p_).c[0] * turn.c[0] - (p_).c[1] * turn.c[1])
    for (size_t c = 0; c < n * 3; c++) for (int k = 0; k < 2; k++) { const float x = ALONG(f->at.p[c], k); lo[k] = leastf(lo[k], x); hi[k] = mostf(hi[k], x); }
    const int k = hi[1] - lo[1] > hi[0] - lo[0];
    const float wide_ = hi[k] - lo[k];
    // On a broad piece the cut would go askew to get there.
    const bool narrow_ = hi[!k] - lo[!k] < wide_ * NARROW;
    for (size_t c = 0; c < n * 3; c++) {
        const uint32_t g = p->faces.p[c / 3] * 3 + (uint32_t)(c % 3), a = sh->m->corners.p[g], b = sh->m->corners.p[next(g)];
        here.p[c] = narrow_ && seam.n && (AT(seam, a) || AT(seam, b)) ? cost.p[g] / 2 + 1 : AT(cost, g);
    }
    Straight w = {.twin = p->twin, .cost = here, .ring = ids_of(&own, n, 0), .level = ids_of(&own, n, NONE), .left = ids_of(&own, n * 3, 0), .at = ids_of(&own, n, 0), .faces = each_own(&own, n), .m = &own};
    size_t ends[2] = {0, 0};
    for (size_t i = 0; i < n; i++) {
        const float x = (ALONG(f->at.p[i * 3], k) + ALONG(f->at.p[i * 3 + 1], k) + ALONG(f->at.p[i * 3 + 2], k)) / 3.f - lo[k];
        if (x < wide_ * at[0]) { w.ring.p[i] = SOURCE; ends[0]++; } else if (x > wide_ * at[1]) { w.ring.p[i] = SINK; ends[1]++; }
    }
    Lists parts = {0};
    if (ends[0] && ends[1]) {
        straight_flow(&w);
        for (size_t i = 0; i < n; i++) w.level.p[i] = w.level.p[i] != NONE;
        parts = labelled(&own, p->twin, w.level, w.faces);
    }
    // Faces that go across all of it are no place for a cut: it would run along each of them. Then it is cut beside a face, where the longest that is left
    // is shortest.
    if (parts.n < 2 || parts.n > 4) {
        float least_ = wide_ * .85f;
        parts.n = 0;
        for (int t = 1; t < 12; t++) {
            for (size_t i = 0; i < n; i++) w.level.p[i] = (ALONG(f->at.p[i * 3], k) + ALONG(f->at.p[i * 3 + 1], k) + ALONG(f->at.p[i * 3 + 2], k)) / 3.f - lo[k] > wide_ * (float)t / 12.f;
            const Lists by = labelled(&own, p->twin, w.level, w.faces);
            if (by.n < 2 || by.n > 4) continue;
            float longest = 0.f;
            for (size_t j = 0; j < by.n; j++) {
                float from = FLT_MAX, to = -FLT_MAX;
                for (size_t i = 0; i < by.p[j].n * 3; i++) { const float x = ALONG(f->at.p[by.p[j].p[i / 3] * 3 + i % 3], k); from = leastf(from, x); to = mostf(to, x); }
                longest = mostf(longest, to - from);
            }
            if (longest < least_) { least_ = longest; parts = by; }
        }
    }
#undef ALONG
    if (!parts.n) PUSH(mem, *out, *f);
    else for (size_t i = 0; i < parts.n; i++) PUSH(mem, *out, flat_part(mem, sh, f, parts.p[i]));
    mem_close(&own);
}

typedef struct { const Sheeted *sh; Flats flats; Floats times, dense; Shapes shapes; Mem *mem; unsigned threads; } Standing;
static void stand_some(void *of, size_t from, size_t to) {
    Standing *w = of;
    for (size_t i = from; i < to; i++) { stand(w->sh->m, &w->flats.p[i]); w->shapes.p[i] = uv_shape(w->mem, w->flats.p[i].at, w->times.p[i]); }
}
/// How many times finer a piece is laid: a piece is of one material, and its faces all as fine but where some are marked so, and then all are laid
/// as two fifths of it want at the least; how much of it is ever seen is the mean
/// of its own.
static int by_dense(const void *a, const void *b) { const V2 *x = a, *y = b; return (x->c[0] < y->c[0]) - (x->c[0] > y->c[0]); }
static float asked_of(const Mesh *m, const Flat *f, Floats dense) {
    const uint32_t first = f->piece.faces.p[0];
    // What two fifths of it or more are to have at the least: a few hidden faces do not blur it, nor do a few fine ones take the room of all.
    float each = first < dense.n ? dense.p[first] : 1.f;
    bool alike = true;
    for (size_t i = 0; first < dense.n && i < f->piece.faces.n; i++) alike = alike && !(AT(dense, f->piece.faces.p[i]) < each || AT(dense, f->piece.faces.p[i]) > each);
    if (!alike) {
        Mem own;
        mem_open(&own);
        V2s l = {0};
        float all = 0.f, much = 0.f;
        SIZED(&own, l, f->piece.faces.n);
        for (size_t i = 0; i < l.n; i++) { const uint32_t t = f->piece.faces.p[i]; l.p[i] = v2(AT(dense, t), area_of(m, t)); all += l.p[i].c[1]; }
        qsort(l.p, l.n, sizeof *l.p, by_dense);
        for (size_t i = 0; i < l.n; i++) { much += l.p[i].c[1]; each = l.p[i].c[0]; if (much >= all * .4f) break; }
        mem_close(&own);
    }
    return each;
}
/// Where less than two fifths of a piece want it more than twice as fine as it will be, a bare wrist on a furred arm, they get a piece of their own: a few that are
/// whole, for of shades strewn all over it nothing would be left but scraps.
static void own_dense(Mem *mem, const Sheeted *sh, const Flat *f, Floats dense, int deep, Flats *out) {
    enum { MOST_PARTS = 8, ROUNDS = 3 };
    Mem own;
    mem_open(&own);
    const size_t n = f->piece.faces.n;
    const float each = asked_of(sh->m, f, dense);
    Ids label = ids_of(&own, n, 0);
    double much = 0.;
    for (size_t i = 0; i < n; i++) { const uint32_t t = f->piece.faces.p[i]; if (t < dense.n && dense.p[t] > 2.f * each) { label.p[i] = 1; much += (double)area_of(sh->m, t); } }
    Lists parts = {0};
    if (much > .01 * (double)f->area && deep < ROUNDS) {
        parts = labelled(&own, f->piece.twin, label, each_own(&own, n));
        // A scrap goes with what is round it.
        for (size_t i = 0; i < parts.n; i++) {
            double a = 0.;
            for (size_t j = 0; j < parts.p[i].n; j++) a += (double)area_of(sh->m, f->piece.faces.p[parts.p[i].p[j]]);
            if (a < .01 * (double)f->area) for (size_t j = 0; j < parts.p[i].n; j++) label.p[parts.p[i].p[j]] ^= 1;
        }
        parts = labelled(&own, f->piece.twin, label, each_own(&own, n));
    }
    if (parts.n < 2 || parts.n > MOST_PARTS) PUSH(mem, *out, *f);
    else for (size_t i = 0; i < parts.n; i++) {
        const Flat o = flat_part(mem, sh, f, parts.p[i]);
        if (label.p[parts.p[i].p[0]]) own_dense(mem, sh, &o, dense, deep + 1, out); else PUSH(mem, *out, o);
    }
    mem_close(&own);
}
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
    return asked_of(sh->m, f, dense) * FINER[c < 3 ? c : 3] * shown;
}

/// These stood up, each a copy, and how they are put side by side; `beat` as uv_packed has it.
static void put_shapes(Standing *w, Flats flats) {
    w->flats = (Flats){0}; w->times = (Floats){0}; w->shapes = (Shapes){0};
    SIZED(w->mem, w->flats, flats.n);
    SIZED(w->mem, w->times, flats.n);
    SIZED(w->mem, w->shapes, flats.n);
    for (size_t i = 0; i < flats.n; i++) {
        Flat *f = &w->flats.p[i];
        *f = flats.p[i];
        f->at = (V2s){0};
        SIZED(w->mem, f->at, flats.p[i].at.n);
        copy(f->at.p, flats.p[i].at.p, f->at.n * sizeof *f->at.p);
        w->times.p[i] = finer(w->sh, f, w->dense);
    }
    share(flats.n, 16, w->threads, stand_some, w);
}
static PackedUp put(Standing *w, Flats flats, UvAsk ask, float beat) {
    put_shapes(w, flats);
    return uv_packed(w->mem, w->shapes, ask.size, ask.margin, beat, w->threads);
}

// ------------------------------------------------------------------ long and round

/// A tube unrolls into one straight strip, however it winds and however many sides it has: a cord, a horn, a limb of a bow. How far along it a place is and how
/// far round are found by themselves, each as even as it can be, so that a bend is drawn out on its one side and pressed on the other and nothing leans.
/// `far`: of every point the least way to it from `from`, along edges. `by`: the point before it.
/// `old`: points that an edge lies on twice already: a cut goes there if it may.
typedef struct { const Rows *r; V3s at; const Reals *round; double wide; Flags old; } Ways;
static void reach(Mem *mem, const Ways *w, Ids from, Floats far, Ids by) {
    FILL(far, FLT_MAX);
    FILL(by, NONE);
    Waits heap = {0};
    for (size_t i = 0; i < from.n; i++) { AT(far, from.p[i]) = 0.f; wait_put(mem, &heap, from.p[i], 0, 0); }
    for (Wait x; wait_next(&heap, &x);) {
        const float d = as_float(x.a >> 32);
        const uint32_t v = (uint32_t)x.a;
        if (d > far.p[v]) continue;
        for (size_t e = w->r->row.p[v]; e < AT(w->r->row, (size_t)v + 1); e++) {
            const uint32_t u = w->r->col.p[e];
            float g = len(sub(AT(w->at, u), w->at.p[v]));
            // Along one line: what goes round costs many times its way.
            if (w->round) { double t = AT(*w->round, u) - w->round->p[v]; t -= round(t); g += (float)(fabs(t) * w->wide * 40.); }
            if (w->old.n && w->old.p[v] && AT(w->old, u)) g *= .1f;
            g += d + 1e-9f;
            if (g < far.p[u]) { far.p[u] = g; by.p[u] = v; wait_put(mem, &heap, as_bits(g) << 32 | u, 0, 0); }
        }
    }
}
static uint32_t farthest_of(Floats far) { uint32_t at = 0; for (uint32_t i = 1; i < far.n; i++) if (far.p[i] < FLT_MAX && !(far.p[at] >= far.p[i] && far.p[at] < FLT_MAX)) at = i; return at; }
/// `twin` cut along the way that led to `end`.
static Ids cut_along(Mem *mem, Ids twin, Ids point, Ids by, uint32_t end, size_t count) {
    Ids o = {0}, place_ = ids_of(mem, count, NONE);
    SIZED(mem, o, twin.n);
    copy(o.p, twin.p, twin.n * sizeof *o.p);
    uint32_t n = 0;
    for (uint32_t v = end; v != NONE && n <= count; v = AT(by, v)) AT(place_, v) = n++;
    for (uint32_t c = 0; c < o.n; c++) {
        const uint32_t a = place_.p[point.p[c]], b = place_.p[point.p[next(c)]];
        if (o.p[c] != NONE && a != NONE && b != NONE && (a + 1 == b || b + 1 == a)) { o.p[o.p[c]] = NONE; o.p[c] = NONE; }
    }
    return o;
}
enum { ENOUGH = 1500 };
/// The angle of every corner about the line through the middle of it all, in whole turns, going on over the `cut` sheet; `turn` is which side of the cut a point is on, and the angle grows by one over it.
static void guessed(V3s at, Owns flat, Ids point, const Piece *cut, Ids open, Floats far, double long_, double round_, Ids turn, Reals angle) {
    Mem own;
    mem_open(&own);
    const size_t faces = flat.n, n = faces * 3, parts = (size_t)within(ceil(long_ / round_ * 4.), 4., 65536.);
    const double part = long_ / (double)parts;
    D3s mid = {0}, side = {0}, up = {0};
    Reals much = {0};
    SIZED(&own, mid, parts); SIZED(&own, side, parts); SIZED(&own, up, parts); SIZED(&own, much, parts);
    FILL(mid, ((D3){{0., 0., 0.}})); FILL(much, 0.);
#define PART(c_) ((size_t)within((double)far.p[point.p[c_]] / part, 0., (double)parts - 1.))
    for (size_t c = 0; c < n; c++) {
        // An edge that is longer than a part goes through all of them.
        const V3 a = at.p[point.p[c]], e = at.p[point.p[next((uint32_t)c)]];
        const size_t i = PART(c), j = PART(next((uint32_t)c)), lo = i < j ? i : j, hi = i < j ? j : i;
        const double w = own_area(&flat.p[c / 3]) / (double)(hi - lo + 1);
        for (size_t k = lo; k <= hi; k++) {
            const double t = hi > lo ? (double)(i < j ? k - lo : hi - k) / (double)(hi - lo) : .5;
            AT(much, k) += w;
            for (int l = 0; l < 3; l++) mid.p[k].c[l] += w * ((double)a.c[l] * (1. - t) + (double)e.c[l] * t);
        }
    }
    for (size_t k = 0; k < parts; k++) if (much.p[k] > 0.) for (int l = 0; l < 3; l++) mid.p[k].c[l] /= much.p[k]; else if (k) mid.p[k] = mid.p[k - 1];
    D3 u = {{1., 0., 0.}};
    for (size_t k = 0; k < parts; k++) {
        const D3 a = mid.p[k > 1 ? k - 2 : 0], b = mid.p[k + 2 < parts ? k + 2 : parts - 1];
        D3 t = {{b.c[0] - a.c[0], b.c[1] - a.c[1], b.c[2] - a.c[2]}};
        double l = sqrt(t.c[0] * t.c[0] + t.c[1] * t.c[1] + t.c[2] * t.c[2]);
        if (l < 1e-30) { t = (D3){{0., 0., 1.}}; l = 1.; }
        for (int j = 0; j < 3; j++) t.c[j] /= l;
        // Carried along, turned no more than the line turns.
        for (int tries = 0; tries < 3; tries++) {
            const double d = u.c[0] * t.c[0] + u.c[1] * t.c[1] + u.c[2] * t.c[2];
            D3 v = {{u.c[0] - d * t.c[0], u.c[1] - d * t.c[1], u.c[2] - d * t.c[2]}};
            l = sqrt(v.c[0] * v.c[0] + v.c[1] * v.c[1] + v.c[2] * v.c[2]);
            if (l > .1) { for (int j = 0; j < 3; j++) u.c[j] = v.c[j] / l; break; }
            u = tries ? (D3){{0., 1., 0.}} : (D3){{0., 0., 1.}};
        }
        side.p[k] = u;
        up.p[k] = (D3){{t.c[1] * u.c[2] - t.c[2] * u.c[1], t.c[2] * u.c[0] - t.c[0] * u.c[2], t.c[0] * u.c[1] - t.c[1] * u.c[0]}};
    }
    for (size_t c = 0; c < n; c++) {
        const size_t k = PART(c);
        double x = 0., y = 0.;
        for (int j = 0; j < 3; j++) { const double d = (double)at.p[point.p[c]].c[j] - mid.p[k].c[j]; x += d * side.p[k].c[j]; y += d * up.p[k].c[j]; }
        angle.p[c] = atan2(y, x) / 6.283185307179586;
    }
#undef PART
    // On from face to face: no step of more than half a turn.
    Flags seen = {0};
    SIZED(&own, seen, faces);
    FILL(seen, 0);
    Ids line = {0};
    for (size_t f = 0; f < n; f += 3) for (size_t k = f + 1; k < f + 3; k++) angle.p[k] += round(angle.p[f] - angle.p[k]);
    for (size_t first = 0; first < faces; first++) {
        if (seen.p[first]) continue;
        seen.p[first] = 1;
        PUSH(&own, line, (uint32_t)first);
        for (size_t i = line.n - 1; i < line.n; i++) {
            const uint32_t f = line.p[i] * 3;
            for (uint32_t c = f; c < f + 3; c++) {
                const uint32_t t = cut->twin.p[c];
                if (t == NONE || seen.p[t / 3]) continue;
                seen.p[t / 3] = 1;
                const double by = round(angle.p[next(c)] - angle.p[t]);
                for (uint32_t k = t / 3 * 3; k < t / 3 * 3 + 3; k++) angle.p[k] += by;
                PUSH(&own, line, t / 3);
            }
        }
    }
    // Which way round it grows.
    double on = 0.;
    Reals one_ = {0}, two = {0};
    SIZED(&own, one_, at.n); SIZED(&own, two, at.n);
    FILL(one_, NAN); FILL(two, NAN);
    for (size_t c = 0; c < n; c++) { if (turn.p[open.p[c]]) two.p[point.p[c]] = angle.p[c]; else one_.p[point.p[c]] = angle.p[c]; }
    for (size_t i = 0; i < at.n; i++) if (isfinite(one_.p[i]) && isfinite(two.p[i])) on += two.p[i] - one_.p[i];
    if (on < 0.) for (size_t c = 0; c < n; c++) angle.p[c] = -angle.p[c];
    mem_close(&own);
}
typedef enum { TUBE_NOT, TUBE_LAID, TUBE_TORN, TUBE_RING } Tube;
/// `half`: for one that is torn or a closed ring, which of two halves each face is in.
static Tube tubed(Mem *mem, const Sheeted *sh, const Piece *p, double least_, Flags slit, Flat *out, Flags half) {
    Mem own_mem, *own = &own_mem;
    mem_open(own);
    Tube is = TUBE_NOT;
    const Mesh *m = sh->m;
    const size_t faces = p->faces.n, n = faces * 3;
    size_t count, edge = 0;
    const Ids point = points_of(own, p, &count);
    const Rims rims = rims_of(own, p);
    const size_t many = rims.from.n - 1;
    for (size_t c = 0; c < n; c++) edge += p->twin.p[c] == NONE;
    const int64_t around = (int64_t)count - (int64_t)((n + edge) / 2) + (int64_t)faces;
    const bool ring_ = !many && !around;
    if (!ring_ && (many > 2 || around != 2 - (int64_t)many)) goto done;
    const Owns flat = alone_all(own, m, p);
    V3s at = {0};
    SIZED(own, at, count);
    for (size_t c = 0; c < n; c++) at.p[point.p[c]] = point_of(m, p->faces.p[c / 3] * 3 + (uint32_t)(c % 3));
    double area = 0.;
    for (size_t f = 0; f < faces; f++) area += own_area(&flat.p[f]);
    const Fit fit = fitted(own, flat, point, count);
    Ways ways = {.r = &fit.r, .at = at};
    Floats far = {0};
    Ids by = ids_of(own, count, NONE), from = {0};
    SIZED(own, far, count);
    // ---- its two ends: open ones, or the points farthest from each other
    Ids end[2] = {{0}, {0}};
    for (size_t k = 0; k < many; k++) for (size_t i = rims.from.p[k]; i < rims.from.p[k + 1]; i++) PUSH(own, end[k], point.p[rims.at.p[i]]);
    if (!many) {
        PUSH(own, from, 0);
        reach(own, &ways, from, far, by);
        PUSH(own, end[0], farthest_of(far));
    }
    reach(own, &ways, end[0], far, by);
    if (ring_) {
        // Closed upon itself: the half round its one side, and the other.
        const float most_ = far.p[farthest_of(far)];
        if ((double)most_ * (double)most_ * 2. > area * 2.) {
            for (size_t f = 0; f < faces; f++) AT(half, f) = far.p[point.p[f * 3]] + far.p[point.p[f * 3 + 1]] + far.p[point.p[f * 3 + 2]] < most_ * 1.5f;
            is = TUBE_RING;
        }
        goto done;
    }
    if (many < 2) PUSH(own, end[1], farthest_of(far));
    uint32_t last = end[1].p[0];
    for (size_t i = 0; i < end[1].n; i++) if (far.p[end[1].p[i]] < far.p[last]) last = end[1].p[i];
    const double long_ = (double)far.p[last], round_ = area / most(long_, 1e-30);
    if (!(long_ > least_ * round_) || long_ >= FLT_MAX) goto done;
    for (size_t k = 0; k < many; k++) {
        double l = 0.;
        for (size_t i = rims.from.p[k]; i < rims.from.p[k + 1]; i++) { const uint32_t c = rims.at.p[i]; l += (double)len(sub(at.p[point.p[c]], at.p[point.p[next(c)]])); }
        // A sheet's rim goes all the way round it.
        if (l > 3. * round_) goto done;
    }
    const bool tip[2] = {many < 1, many < 2};
    // ---- a first cut from end to end, and how far round each place is: once round is 1, over the cut it begins anew
    Piece cut = {.faces = p->faces, .twin = cut_along(own, p->twin, point, by, last, count)};
    size_t open_;
    const Ids open = points_of(own, &cut, &open_);
    const Rims one_ = rims_of(own, &cut);
    if (one_.from.n != 2 || (int64_t)open_ - (int64_t)((n + one_.at.n) / 2) + (int64_t)faces != 1) goto done;
    Ids twice = ids_of(own, count, 0), whose = ids_of(own, open_, NONE), turn = ids_of(own, open_, 0);
    for (size_t c = 0; c < n; c++) if (AT(whose, open.p[c]) == NONE) { whose.p[open.p[c]] = point.p[c]; AT(twice, point.p[c])++; }
    size_t start = 0, runs = 0;
    while (start < one_.at.n && twice.p[point.p[one_.at.p[start]]] > 1) start++;
    bool in = false;
    for (size_t i = 0; i < one_.at.n; i++) {
        const uint32_t c = one_.at.p[(start + i) % one_.at.n];
        const bool now = twice.p[point.p[c]] > 1;
        runs += now && !in;
        in = now;
        if (now && runs == 2) turn.p[open.p[c]] = 1;
    }
    if (runs != 2) goto done;
    // Round a tip there is no telling: each of its faces has one of its own.
    Ids loose = {0};
    SIZED(own, loose, n);
    size_t all = count;
    for (size_t c = 0; c < n; c++) loose.p[c] = (tip[0] && point.p[c] == end[0].p[0]) || (tip[1] && point.p[c] == end[1].p[0]) ? (uint32_t)all++ : point.p[c];
    const Fit round_fit = fitted(own, flat, loose, all);
    D2s x = {0}, b = {0};
    Flags held = {0};
    Reals angle = {0};
    SIZED(own, angle, n);
    SIZED(own, x, all); SIZED(own, b, all); SIZED(own, held, all);
    FILL(x, d2(0., 0.)); FILL(b, d2(0., 0.)); FILL(held, 0);
    for (size_t c = 0; c < n; c++) {
        const uint32_t i = (uint32_t)c, j = next(i);
        const double w = round_fit.weight.p[c / 3].k.c[c % 3], d = (double)turn.p[open.p[i]] - (double)turn.p[open.p[j]];
        b.p[loose.p[i]].c[0] -= w * d;
        b.p[loose.p[j]].c[0] += w * d;
    }
    // Where the solving begins: the angle about its middle line, from which only what is near has to settle.
    guessed(at, flat, point, &cut, open, far, (double)far.p[last], round_, turn, angle);
    for (size_t c = 0; c < n; c++) x.p[loose.p[c]].c[0] = angle.p[c] - (double)turn.p[open.p[c]];
    held.p[loose.p[0]] = 1;
    solved(&round_fit.r, held.p, b.p, x.p, ENOUGH, own);
    Reals about = {0};
    SIZED(own, about, count);
    for (size_t i = 0; i < count; i++) about.p[i] = x.p[i].c[0];
    for (size_t c = 0; c < n; c++) angle.p[c] = x.p[loose.p[c]].c[0] + (double)turn.p[open.p[c]];
    // ---- cut again along one line, and round anew from there
    ways.round = &about;
    ways.wide = round_;
    SIZED(own, ways.old, count);
    FILL(ways.old, 0);
    for (size_t c = 0; c < n; c++) if (AT(slit, p->faces.p[c / 3] * 3 + (uint32_t)(c % 3))) ways.old.p[point.p[c]] = ways.old.p[point.p[next((uint32_t)c)]] = 1;
    if (tip[0]) about.p[end[0].p[0]] = about.p[AT(fit.r.col, fit.r.row.p[end[0].p[0]])];
    reach(own, &ways, end[0], far, by);
    for (size_t i = 0; i < end[1].n; i++) if (far.p[end[1].p[i]] < far.p[last]) last = end[1].p[i];
    cut.twin = cut_along(mem, p->twin, point, by, last, count);
    Flags seen = {0};
    SIZED(own, seen, faces);
    FILL(seen, 0);
    Ids line = {0};
    PUSH(own, line, 0);
    seen.p[0] = 1;
    for (size_t i = 0; i < line.n; i++) for (uint32_t c = line.p[i] * 3; c < line.p[i] * 3 + 3; c++) {
        const uint32_t t = cut.twin.p[c];
        if (t == NONE || seen.p[t / 3]) continue;
        // A tip's own number says nothing: the other end of the edge does.
        const bool of_tip = loose.p[c] >= count;
        const double by_ = round(of_tip ? angle.p[next(c)] - angle.p[t] : angle.p[c] - angle.p[next(t)]);
        for (uint32_t k = t / 3 * 3; k < t / 3 * 3 + 3; k++) angle.p[k] += by_;
        seen.p[t / 3] = 1;
        PUSH(own, line, t / 3);
    }
    if (line.n != faces) goto done;
    // ---- how far along: square to the way round, and so that a metre of the way is a metre
    reach(own, &(Ways){.r = &fit.r, .at = at}, end[0], far, by);
    x.n = b.n = held.n = count;
    FILL(b, d2(0., 0.)); FILL(held, 0);
    for (size_t i = 0; i < count; i++) x.p[i] = d2((double)far.p[i], 0.);
    D2s ways_ = {0};
    SIZED(own, ways_, faces);
    double with = 0.;
    for (size_t f = 0; f < faces; f++) {
        // How the two change over it: about it (a tip takes no part in that), and away from the first end.
        double g[2][2] = {{0., 0.}, {0., 0.}};
        bool of_tip = false;
        for (size_t k = 0; k < 3; k++) {
            const D2 a = SPOT(flat.p[f].p, (k + 1) % 3), c = SPOT(flat.p[f].p, (k + 2) % 3);
            const double v[2] = {angle.p[f * 3 + k], (double)far.p[point.p[f * 3 + k]]};
            for (int j = 0; j < 2; j++) { g[j][0] -= v[j] * (c.c[1] - a.c[1]); g[j][1] += v[j] * (c.c[0] - a.c[0]); }
            of_tip |= loose.p[f * 3 + k] >= count;
        }
        D2 w = of_tip ? d2(g[1][0], g[1][1]) : d2(-g[0][1], g[0][0]);
        const double l = hypot(w.c[0], w.c[1]);
        ways_.p[f] = l > 1e-300 ? d2(w.c[0] / l, w.c[1] / l) : d2(0., 0.);
        if (!of_tip) with += ways_.p[f].c[0] * g[1][0] + ways_.p[f].c[1] * g[1][1];
    }
    for (size_t f = 0; f < faces; f++) {
        const D2 *q = flat.p[f].p;
        const bool of_tip = loose.p[f * 3] >= count || loose.p[f * 3 + 1] >= count || loose.p[f * 3 + 2] >= count;
        const double turn_ = with < 0. && !of_tip ? -1. : 1.;
        for (uint32_t k = 0; k < 3; k++) {
            const uint32_t i = (uint32_t)f * 3 + k, j = next(i);
            const double d = ((q[j % 3].c[0] - q[k].c[0]) * ways_.p[f].c[0] + (q[j % 3].c[1] - q[k].c[1]) * ways_.p[f].c[1]) * turn_ * fit.weight.p[f].k.c[k];
            b.p[point.p[i]].c[0] -= d;
            b.p[point.p[j]].c[0] += d;
        }
    }
    held.p[0] = 1;
    solved(&fit.r, held.p, b.p, x.p, ENOUGH, own);
    double lo = DBL_MAX, hi = -DBL_MAX;
    for (size_t i = 0; i < count; i++) { if (!isfinite(x.p[i].c[0]) || !isfinite(about.p[i])) goto done; lo = least(lo, x.p[i].c[0]); hi = most(hi, x.p[i].c[0]); }
    // ---- how wide it is along its way: as much as its skin is there
    enum { MOST_PARTS = 4096 };
    const size_t parts = (size_t)within(ceil((hi - lo) / round_ * 2.), 4., MOST_PARTS);
    const double part = (hi - lo) / (double)parts;
    Reals wide = {0};
    SIZED(own, wide, parts);
    FILL(wide, 0.);
    if (!(part > 0.)) goto done;
#define ALONG(i_) ((x.p[AT(point, i_)].c[0] - lo) / part)
    for (size_t f = 0; f < faces; f++) {
        const double a = ALONG(f * 3), e = ALONG(f * 3 + 1), g = ALONG(f * 3 + 2), l0 = least(a, least(e, g)), h0 = most(most(a, most(e, g)), l0 + 1e-6);
        for (size_t k = (size_t)within(l0, 0., (double)parts - 1.); k < parts && (double)k < h0; k++) wide.p[k] += own_area(&flat.p[f]) * (least(h0, (double)k + 1.) - most(l0, (double)k)) / (h0 - l0) / part;
    }
    if (!tip[0]) wide.p[0] = most(wide.p[0], wide.p[1]);
    if (!tip[1]) wide.p[parts - 1] = most(wide.p[parts - 1], wide.p[parts - 2]);
    double mid = 0., sum = 0., bad = 0., back = 0.;
    for (size_t f = 0; f < faces; f++) mid += own_area(&flat.p[f]) * (angle.p[f * 3] + angle.p[f * 3 + 1] + angle.p[f * 3 + 2]) / 3. / most(area, 1e-30);
    *out = (Flat){.piece = {.faces = {0}, .twin = cut.twin}, .area = (float)area};
    SIZED(mem, out->piece.faces, faces);
    copy(out->piece.faces.p, p->faces.p, faces * sizeof *p->faces.p);
    SIZED(mem, out->at, n);
    for (size_t c = 0; c < n; c++) {
        const double y = ALONG(c), k = y - .5, w0 = floor(within(k, 0., (double)parts - 2.));
        const size_t i = (size_t)w0;
        double t = loose.p[c] >= count ? (angle.p[next((uint32_t)c)] + angle.p[prev((uint32_t)c)]) / 2. : angle.p[c];
        const double w = most(wide.p[i] + (wide.p[i + 1] - wide.p[i]) * within(k - w0, -.5, 1.5), round_ * 1e-3);
        out->at.p[c] = v2((float)((t - mid) * w), (float)(y * part));
    }
#undef ALONG
    for (size_t f = 0; f < faces; f++) { D2 u[3]; for (size_t k = 0; k < 3; k++) u[k] = d2((double)out->at.p[f * 3 + k].c[0], (double)out->at.p[f * 3 + k].c[1]); back += laid_twice(u); }
    if (back < 0.) for (size_t c = 0; c < n; c++) out->at.p[c].c[0] = -out->at.p[c].c[0];
    is = TUBE_LAID;
    const double tiny = area * 1e-7 / (double)faces;
    for (size_t f = 0; f < faces; f++) {
        D2 u[3];
        for (size_t k = 0; k < 3; k++) u[k] = d2((double)out->at.p[f * 3 + k].c[0], (double)out->at.p[f * 3 + k].c[1]);
        const double a = own_area(&flat.p[f]);
        if (a <= tiny) continue;
        if (laid_twice(u) <= 0.) { is = TUBE_TORN; continue; }
        const double s = (double)pull(&flat.p[f], u);
        sum += s * a;
        bad += s > 2. ? a : 0.;
    }
    out->stretch = (float)(sum / most(area, 1e-30));
    if (bad > area * .05) is = TUBE_TORN;
    // A thick one lies better in parts that are true to it; of a thin one each would have more room beside it than it fills.
    else if (is == TUBE_LAID && (double)out->stretch > 1.3) is = TUBE_TORN;
    if (is == TUBE_TORN) for (size_t f = 0; f < faces; f++) AT(half, f) = x.p[point.p[f * 3]].c[0] + x.p[point.p[f * 3 + 1]].c[0] + x.p[point.p[f * 3 + 2]].c[0] < (lo + hi) * 1.5;
done:
    mem_close(own);
    return is;
}
/// Edges that lie on one another but for the last digits, as where a tube's 0 and its 360 degrees were each worked out: the surface goes on there, as over a crease (`slits`: of each corner).
static uint64_t cell_key(const int64_t c[3]) { uint64_t h = 1469598103934665603u; for (int k = 0; k < 3; k++) { h ^= (uint64_t)c[k]; h *= 0x9e3779b97f4a7c15u; h ^= h >> 29; } return h; }
static Flags slits_of(Mem *mem, const Sheeted *sh, Flags on, Ids twin, unsigned threads) {
    const Mesh *m = sh->m;
    Flags slit = {0};
    SIZED(mem, slit, twin.n);
    FILL(slit, 0);
    Mem own;
    mem_open(&own);
    Box3 box;
    const EdgeMap e = edges_of(&own, m, threads);
    Keyeds k = {0}, spare = {0};
    if (!mesh_box(m, &box)) { mem_close(&own); return slit; }
    const double hair = (double)len(sub(box.hi, box.lo)) * 1e-6, by = 1. / most(hair * 8., 1e-30);
#define MID(c_) D3 p_; for (int j = 0; j < 3; j++) p_.c[j] = ((double)point_of(m, c_).c[j] + (double)point_of(m, next(c_)).c[j]) * .5 * by
    for (size_t i = 0; i < e.ends.n; i++) {
        if (e.start.p[i + 1] - e.start.p[i] != 1) continue;
        const uint32_t c = AT(e.corners, e.start.p[i]);
        if (!on.p[c / 3]) continue;
        MID(c);
        PUSH(&own, k, (Keyed){cell_key((int64_t[3]){whole(floor(p_.c[0])), whole(floor(p_.c[1])), whole(floor(p_.c[2]))}), c});
    }
    sort_keyed(&own, &k, &spare, 1);
    for (size_t i = 0; i < k.n; i++) {
        const uint32_t c = k.p[i].v, f = c / 3;
        const V3 a = point_of(m, c), b = point_of(m, next(c));
        if (sh->crease.p[c] != NONE || (double)len(sub(a, b)) < hair * 8.) continue;
        MID(c);
        uint32_t found = NONE;
        int many = 0;
        for (int o = 0; o < 8; o++) {
            int64_t at[3];
            for (int j = 0; j < 3; j++) { const double l = floor(p_.c[j]); at[j] = whole(l) + (o >> j & 1 ? (p_.c[j] - l < .5 ? -1 : 1) : 0); }
            const uint64_t key = cell_key(at);
            size_t lo = 0, hi = k.n;
            while (lo < hi) { const size_t h = (lo + hi) / 2; if (k.p[h].key < key) lo = h + 1; else hi = h; }
            for (; lo < k.n && k.p[lo].key == key && many < 2; lo++) {
                const uint32_t t = k.p[lo].v, g = t / 3;
                if (t == c || t == found || (double)len(sub(point_of(m, t), b)) > hair || (double)len(sub(point_of(m, next(t)), a)) > hair) continue;
                if ((sh->mat && sh->mat[f] != sh->mat[g]) || (sh->part && sh->part[f] != sh->part[g]) || (sh->close && sh->close[f] != sh->close[g])) continue;
                found = t;
                many++;
            }
        }
        if (many != 1 || sh->crease.p[found] != NONE) continue;
        sh->crease.p[c] = found;
        sh->crease.p[found] = c;
        slit.p[c] = slit.p[found] = 1;
    }
#undef MID
    mem_close(&own);
    return slit;
}
/// What of it is a tube, laid out: those faces are `taken`, and go on over their creases in `twin`. `pixel`: metres; `room`: pixels beside a piece. A tube of few sides has creases all along it,
/// and each would be a strip of its own with room beside it: a side turned by less than SIDES from the next, or no wider than that room, is none.
static void tubes(Mem *mem, const Sheeted *sh, Flags on, Ids twin, Flags taken, double pixel, double room, unsigned threads, Flats *out) {
    static const float SIDES = .2588f;              // the cosine of 75 degrees: five sides turn by 72
    Mem own;
    mem_open(&own);
    const size_t faces = sh->faces;
    const Flags slit = slits_of(&own, sh, on, twin, threads);
    Ids owner = each_own(&own, faces), sewn = {0}, label = ids_of(&own, faces, NONE), all = {0}, cost = {0};
    for (uint32_t c = 0; c < twin.n; c++) if (twin.p[c] != NONE && c < twin.p[c]) one(owner, c / 3, twin.p[c] / 3);
    Reals area = {0}, rim = {0};
    SIZED(&own, area, faces); SIZED(&own, rim, faces); SIZED(&own, sewn, twin.n);
    FILL(area, 0.); FILL(rim, 0.);
    for (uint32_t f = 0; f < faces; f++) {
        if (!on.p[f] || taken.p[f]) continue;
        PUSH(&own, all, f);
        label.p[f] = 0;
        const uint32_t r = root(owner, f);
        area.p[r] += (double)area_of(sh->m, f);
        for (uint32_t c = f * 3; c < f * 3 + 3; c++) if (twin.p[c] == NONE) rim.p[r] += (double)len(sub(point_of(sh->m, c), point_of(sh->m, next(c))));
    }
    copy(sewn.p, twin.p, twin.n * sizeof *twin.p);
    for (uint32_t c = 0; c < twin.n; c++) {
        const uint32_t t = sh->crease.p[c];
        if (t == NONE || c > t || label.p[c / 3] == NONE || label.p[t / 3] == NONE) continue;
        const uint32_t a = root(owner, c / 3), b = root(owner, t / 3);
        const double narrow = 2. * room * pixel;
        if (dot(unit(face_way(sh->m, c / 3)), unit(face_way(sh->m, t / 3))) > SIDES || area.p[a] * 2. < rim.p[a] * narrow || area.p[b] * 2. < rim.p[b] * narrow) { sewn.p[c] = t; sewn.p[t] = c; }
    }
    Lists todo = labelled(&own, sewn, label, all);
    const size_t whole_ = todo.n;             // after them come parts of those that would not lie whole
    for (size_t i = 0; i < todo.n; i++) {
        const Ids these = todo.p[i];
        if (these.n < 6) continue;
        const Piece p = piece_new(&own, these, sewn);
        Flat f;
        Flags half = {0};
        SIZED(&own, half, these.n);
        FILL(half, 0);
        // What no hard edge would cut lies as well as it did.
        bool creased = false;
        for (size_t k = 0; k < these.n * 3 && !creased; k++) { const uint32_t c = these.p[k / 3] * 3 + (uint32_t)(k % 3); creased = twin.p[c] != sewn.p[c]; }
        if (!creased) continue;
        const Tube is = tubed(mem, sh, &p, i >= whole_ ? .35 : 1., slit, &f, half);
        if (is == TUBE_LAID) {
            PUSH(mem, *out, f);
            for (size_t k = 0; k < these.n; k++) taken.p[these.p[k]] = 1;
            for (size_t k = 0; k < these.n * 3; k++) { const uint32_t c = these.p[k / 3] * 3 + (uint32_t)(k % 3); twin.p[c] = sewn.p[c]; }
        } else if (is != TUBE_NOT) {
            Lists parts = {0};
            Ids two[2] = {{0}, {0}};
            for (size_t k = 0; k < these.n; k++) PUSH(&own, two[half.p[k] != 0], these.p[k]);
            if (!two[0].n || !two[1].n) continue;
            PUSH(&own, parts, two[0]);
            PUSH(&own, parts, two[1]);
            if (!cost.n) cost = seams_cost(&own, sh, sewn);
            parts_straight(&own, cost, &p, &parts);
            if (parts.n > 1) for (size_t k = 0; k < parts.n; k++) PUSH(&own, todo, parts.p[k]);
        }
    }
    mem_close(&own);
}

/// Where the longest are cut across, one way after another; PARTED: where they were joined. Those from FEW_WAYS on are for few pieces, which are soon put.
enum { PARTED = 1, FEW_WAYS, WAYS = 5, FEW = 120 };
static const float ACROSS[WAYS][2] = {{.35f, .65f}, {0.f, 0.f}, {.46f, .54f}, {.29f, .38f}, {.62f, .71f}};
Layout uv_unwrap(Mem *mem, const Mesh *m, Flags on, UvAsk ask, Floats dense, unsigned threads) {
    Mem own;
    mem_open(&own);
    Sheeted sh = sheeted(m, on);
    sh.crease = ids_of(&own, m->corners.n, NONE);
    Ids twin = twins_of(&own, &sh, on, threads, &sh.crease);
    Flags taken = {0};
    SIZED(&own, taken, sh.faces);
    FILL(taken, 0);
    Flats laid = {0}, flats = {0};
    known(&own, &sh, on, twin, taken, &laid);
    Ids left = {0};
    for (uint32_t f = 0; f < sh.faces; f++) if (on.p[f] && !taken.p[f]) PUSH(&own, left, f);
    double whole_area = 0.;
    for (uint32_t f = 0; f < sh.faces; f++) if (on.p[f]) whole_area += (double)area_of(m, f);
    // How wide a pixel will be, about: two thirds of the picture are on the model.
    const double across = sqrt(whole_area / .65);
    sh.hair = across / 2048. / 3.;
    const double pixels = ask.fine ? ask.fine : ask.size, room = (double)ask.margin * pixels / (double)ask.size;
    crumbs(&sh, on, twin, across / pixels, most(64., 4. * room * room));
    Flats strips = {0};
    if (ask.tubes) {
        tubes(&own, &sh, on, twin, taken, across / pixels, room, threads, &strips);
        size_t n = 0;
        for (size_t i = 0; i < left.n; i++) if (!taken.p[left.p[i]]) left.p[n++] = left.p[i];
        left.n = n;
    }
    Piece all = piece_new(&own, left, twin);
    Lists grown = grow(&own, &sh, &all, ROUND);
    const Ids cost = seams_cost(&own, &sh, twin);
    Ids label = ids_of(&own, sh.faces, NONE);
    for (uint32_t i = 0; i < grown.n; i++) for (size_t f = 0; f < grown.p[i].n; f++) label.p[grown.p[i].p[f]] = i;
    straighten(twin, cost, label, left, 2);
    grown = labelled(&own, twin, label, left);
    Settles todo = {0};
    for (size_t i = 0; i < grown.n; i++) PUSH(&own, todo, (Settle){.faces = grown.p[i], .round = ROUND});
    settle(&own, &sh, twin, cost, todo, threads, &flats);
    Flats were = {0};
    join(&own, &sh, twin, &flats, &were, threads);
    for (size_t i = 0; i < flats.n; i++) banded(&own, &sh, &flats.p[i]);
    Flats asked = {0};
    for (size_t i = 0; i < flats.n; i++) own_dense(&own, &sh, &flats.p[i], dense, 0, &asked);
    flats = asked;
    for (size_t i = 0; i < strips.n; i++) {
        // One longer than the picture is as many as it takes, cut across where that is shortest.
        Flats parts = {0};
        PUSH(&own, parts, strips.p[i]);
        for (size_t k = 0; k < parts.n && parts.n < 4096; k++) {
            float lo = FLT_MAX, hi = -FLT_MAX;
            const Flat f = parts.p[k];
            for (size_t c = 0; c < f.at.n; c++) { lo = leastf(lo, f.at.p[c].c[1]); hi = mostf(hi, f.at.p[c].c[1]); }
            const float many = ceilf((hi - lo) / (float)(across * .9));
            if (!(many > 1.f) || f.piece.faces.n < 2) continue;
            Flats two = {0};
            shorter(&own, &sh, cost, (Flags){0}, &f, v2(1.f, 0.f), (float[2]){.9f / many, 1.1f / many}, &two);
            if (two.n < 2) continue;
            parts.p[k] = two.p[0];
            for (size_t j = 1; j < two.n; j++) PUSH(&own, parts, two.p[j]);
            k--;
        }
        for (size_t k = 0; k < parts.n; k++) own_dense(&own, &sh, &parts.p[k], dense, 0, &flats);
        for (size_t k = 0; k < strips.p[i].piece.faces.n; k++) taken.p[strips.p[i].piece.faces.p[k]] = 0;
    }
    for (size_t i = 0; i < laid.n; i++) PUSH(&own, flats, laid.p[i]);
    Standing w = {.sh = &sh, .mem = &own, .dense = dense, .threads = threads};
    PackedUp packed = put(&w, flats, ask, 0.f);
    Flats best = w.flats;
    Flags seam = {0};
    SIZED(&own, seam, m->at.n);
    double seams = open_seams(&sh, twin, &flats, (Flags){0});
    // Long pieces leave much of a square empty: shorter ones fill it. The longest are cut across where that costs least, or parted again where they were
    // joined. It has to be worth it: one part in a hundred more pixels a metre, and three more for each new seam as long as the side of a square as large as
    // the whole surface.
    for (int way = 0; way < (best.n > FEW ? FEW_WAYS : WAYS); way++) {
        Shapes shapes = w.shapes;
        flats = best;
        if (way) { put_shapes(&w, flats); shapes = w.shapes; }
        for (int tries = 0, in_vain = 0; tries < 8 && in_vain < 2 && packed.fill < .8f; tries++) {
            // A narrow strip finds its place in a square that is no shorter than it: only one that will be longer is cut.
            #define HOLDS_BACK(s) (leastf((s)->size.c[0], (s)->size.c[1]) > uv_long(s) * NARROW || uv_long(s) * packed.scale > .9f)
            float longest = 0.f;
            for (size_t i = 0; i < flats.n; i++) if (HOLDS_BACK(&shapes.p[i])) longest = mostf(longest, uv_long(&shapes.p[i]));
            if (longest * packed.scale < .4f) break;
            Flats more = {0};
            FILL(seam, 0);
            open_seams(&sh, twin, &flats, seam);
            for (size_t i = 0; i < flats.n; i++) {
                const Flat *f = &flats.p[i];
                if (uv_long(&shapes.p[i]) < longest * .85f || !HOLDS_BACK(&shapes.p[i]) || f->piece.faces.n < 2 || taken.p[f->piece.faces.p[0]]) PUSH(&own, more, *f);
                else if (way != PARTED) shorter(&own, &sh, cost, seam, f, shapes.p[i].turn, ACROSS[way], &more);
                else if (!f->of[0]) PUSH(&own, more, *f);
                else for (int k = 0; k < 2; k++) { Flat was = AT(were, f->of[k] - 1); banded(&own, &sh, &was); PUSH(&own, more, was); }
            }
            #undef HOLDS_BACK
            // None to be made shorter: it would be put as it was.
            if (more.n == flats.n) break;
            flats = more;
            const double now_ = open_seams(&sh, twin, &flats, (Flags){0});
            const PackedUp now = put(&w, flats, ask, packed.scale * (1.01f + .03f * (float)(most(now_ - seams, 0.) / sqrt(whole_area))));
            shapes = w.shapes;
            if (now.scale > 0.f) { packed = now; best = w.flats; seams = now_; in_vain = 0; } else in_vain++;
        }
    }
    flats = best;
    Layout out = {.piece = ids_of(mem, sh.faces, NONE)};
    SIZED(mem, out.uv, m->corners.n);
    SIZED(mem, out.flat, m->corners.n);
    FILL(out.uv, v2(0.f, 0.f));
    FILL(out.flat, v2(0.f, 0.f));
    float area = -0.f, stretch = -0.f, blunt = 0.f, most_ = 0.f;
    for (size_t i = 0; i < flats.n; i++) {
        const Flat *f = &flats.p[i];
        const float each = asked_of(m, f, dense);
        for (size_t k = 0; k < f->piece.faces.n; k++) {
            const uint32_t t = f->piece.faces.p[k];
            if (t >= dense.n || !(dense.p[t] > 2.f * each)) continue;
            const float a = area_of(m, t);
            blunt += a;
            if (a > most_) { most_ = a; out.said.blunt_at = t; }
        }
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
    out.said = (UvSaid){.tubes = strips.n, .blunt = blunt / mostf(area, 1e-20f), .blunt_at = out.said.blunt_at, .pieces = flats.n, .coverage = packed.fill, .stretch = stretch / mostf(area, 1e-20f), .density = packed.scale * (float)ask.size};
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
        return file_wrong(w, "its UVs go outside the picture (%.2f, %.2f), so they cannot be painted on: leave texture(uv=) out for new ones, or a.add(.., uv=\"wrap\") for a part's own", (double)uv[c].c[0], (double)uv[c].c[1]);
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
