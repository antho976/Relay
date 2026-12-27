// The weights of a garment's points by those of the sheet it was made from: `sewn_on` of src/rig/dress.rs in C. Each point stands half its
// thickness off the one it came from, or a hem's more, and is known by it: where two layers lie on each other the nearest would often be the
// other one's. What was put in between is found along the sheet from a neighbour's, and only what has none goes by what is nearest.
#include "dress/in.h"
#include "human/grow.h"

#define CELL 0.004f
typedef struct { int32_t c[3]; } Cell;
static int32_t int_of(float x) { return x >= 2147483648.f ? INT32_MAX : x >= -2147483648.f ? (int32_t)x : x < 0.f ? INT32_MIN : 0; }
static Cell cell_of(V3 p) { Cell c; for (int k = 0; k < 3; k++) c.c[k] = int_of(floorf(p.c[k] / CELL)); return c; }
static size_t cell_hash(Cell c, size_t mask) { uint64_t h = (uint32_t)c.c[0] * 0x9E3779B97F4A7C15u; h = (h ^ (uint32_t)c.c[1]) * 0xC2B2AE3D27D4EB4Fu; h = (h ^ (uint32_t)c.c[2]) * 0x165667B19E3779F9u; return (size_t)(h >> 24) & mask; }
typedef struct {
    Mem *m; const Mesh *mesh; V3s from; Hangs skin; float t; int r;
    Ids head, next; V3s up; size_t mask;                     // the sheet's points by the cell they are in, each cell's in order
    Ids of; Flags trim; const IdsList *near, *along, *on; Tris tris; int k;
    Ids to; SharesList got;
} Sewing;
static void find_some(void *of, size_t a, size_t b) {
    Sewing *s = of;
    for (size_t v = a; v < b; v++) {
        V3 p = AT(s->mesh->at, v);
        Cell c = cell_of(p);
        float best = 3e-5f;
        uint32_t found = NO_POINT;
        for (int x = -s->r; x <= s->r; x++) for (int y = -s->r; y <= s->r; y++) for (int z = -s->r; z <= s->r; z++) {
            int64_t q[3] = {(int64_t)c.c[0] + x, (int64_t)c.c[1] + y, (int64_t)c.c[2] + z};
            if (q[0] != (int32_t)q[0] || q[1] != (int32_t)q[1] || q[2] != (int32_t)q[2]) continue;
            Cell e = {{(int32_t)q[0], (int32_t)q[1], (int32_t)q[2]}};
            for (uint32_t i = AT(s->head, cell_hash(e, s->mask)); i != NO_POINT; i = AT(s->next, i)) {
                Cell is = cell_of(AT(s->from, i));
                if (is.c[0] != e.c[0] || is.c[1] != e.c[1] || is.c[2] != e.c[2]) continue;
                V3 w = sub(p, s->from.p[i]);
                float d = len(w), off = FLT_MAX;
                // Straight off it: where one front lies over the other, a point of that one is as far off by chance.
                if (d > s->t * 0.3f && fabsf(dot(w, AT(s->up, i))) < d * 0.9f) continue;
                static const float AWAY[3] = {0.f, 0.5f, 0.9f};
                for (int k = 0; k < 3; k++) off = leastf(off, fabsf(d - s->t * AWAY[k]));
                if (off < best) { best = off; found = i; }
            }
        }
        AT(s->of, v) = found;
    }
}
static Shares own_of(Mem *m, const Hang *h) { Shares o = {0}; for (int k = 0; k < HANGS; k++) if (h->c[k].by > 0.f) PUSH(m, o, h->c[k]); return o; }
/// The first of these places on the sheet that is nearest to a point; NO_POINT for none.
static uint32_t nearest_of(const Sewing *s, const Ids *some, bool through, V3 p, float *far) {
    uint32_t at = NO_POINT;
    for (size_t i = 0; i < some->n; i++) {
        uint32_t n = through ? AT(s->of, some->p[i]) : some->p[i];
        if (n == NO_POINT) continue;
        float d = len(sub(p, AT(s->from, n)));
        if (at == NO_POINT || rank(d) < rank(*far)) { at = n; *far = d; }
    }
    return at;
}
/// Of points with a neighbour that has its place on the sheet: from there along the sheet to where it is nearest to this one.
static void next_some(void *of, size_t a, size_t b) {
    Sewing *s = of;
    for (size_t v = a; v < b; v++) {
        AT(s->to, v) = NO_POINT;
        if (AT(s->of, v) != NO_POINT || (s->k > 7 && !AT(s->trim, v))) continue;
        V3 p = AT(s->mesh->at, v);
        float far = 0.f, d = 0.f;
        uint32_t at = nearest_of(s, &AT(*s->near, v), true, p, &far);
        if (at == NO_POINT) continue;
        for (;;) {
            uint32_t to = nearest_of(s, &AT(*s->along, at), false, p, &d);
            if (to == NO_POINT || !(d < far)) break;
            at = to; far = d;
        }
        const Ids *on = &AT(*s->on, at);
        if (!on->n) continue;
        Tri t = {{0}};
        V3 q = {{0}};
        for (size_t i = 0; i < on->n; i++) {
            Tri u = AT(s->tris, on->p[i]);
            Tri3 c = tri_at(s->from, u);
            V3 x = nearest_on(p, &c);
            float e = len(sub(p, x));
            if (!i || rank(e) < rank(d)) { t = u; q = x; d = e; }
        }
        Tri3 c = tri_at(s->from, t);
        V3 part = corner_parts(&c, q);
        float all = mostf(sum3(part), 1e-12f);
        Shares w = {0};
        for (int k = 0; k < 3; k++) { const Hang *h = &AT(s->skin, t.v[k]); for (int i = 0; i < HANGS; i++) if (h->c[i].by > 0.f) share_more(s->m, &w, h->c[i].bone, h->c[i].by * part.c[k] / all); }
        AT(s->to, v) = at;
        AT(s->got, v) = w;
    }
}
SharesList dress_sewn_on(Mem *m, const Mesh *mesh, const Mesh *sheet, const Hangs *skin, float t, unsigned threads) {
    Sewing s = {.m = m, .mesh = mesh, .from = sheet->at, .skin = *skin, .t = t};
    size_t n = mesh->at.n, slots = 16;
    while (slots < s.from.n * 2) slots *= 2;
    s.mask = slots - 1;
    SIZED(m, s.head, slots);
    FILL(s.head, NO_POINT);
    SIZED(m, s.next, s.from.n);
    for (size_t i = s.from.n; i-- > 0;) { uint32_t *h = &AT(s.head, cell_hash(cell_of(s.from.p[i]), s.mask)); s.next.p[i] = *h; *h = (uint32_t)i; }
    s.up = rig_smooth_normals(m, sheet);
    s.r = (int)withinf(ceilf((t * 0.9f + 1e-4f) / CELL), 0.f, 1000.f);
    SIZED(m, s.of, n);
    share(n, 256, threads, find_some, &s);
    IdsList near = dress_round(m, dress_tris(m, mesh), n);
    // A pocket, a placket or a button is no part of the sheet: a point of it known by a point of the sheet is so by chance. The one furthest
    // from the sheet's edges is put by what is nearest, and the rest are found from it, so that a strip along one edge of an open front
    // stays on that one where the other edge lies over it.
    s.tris = dress_tris(m, sheet);
    ZEROES(m, s.trim, n);
    Flags seen = {0};
    ZEROES(m, seen, n);
    V3s edges = {0};
    bool has_edges = false;
    Bvh all = tree_of(m, s.from, s.tris, threads);
    Ids piece = {0};
    for (size_t v = 0; v < n; v++) {
        if (seen.p[v]) continue;
        seen.p[v] = 1;
        piece.n = 0;
        PUSH(m, piece, (uint32_t)v);
        for (size_t i = 0; i < piece.n; i++) { const Ids *l = &AT(near, piece.p[i]); for (size_t k = 0; k < l->n; k++) if (!AT(seen, l->p[k])) { seen.p[l->p[k]] = 1; PUSH(m, piece, l->p[k]); } }
        size_t known = 0;
        for (size_t i = 0; i < piece.n; i++) known += AT(s.of, piece.p[i]) != NO_POINT;
        if (piece.n < 3 || known * 3 >= piece.n) continue;
        for (size_t i = 0; i < piece.n; i++) { AT(s.of, piece.p[i]) = NO_POINT; AT(s.trim, piece.p[i]) = 1; }
        if (!has_edges) { has_edges = true; Ids rim = dress_rim(m, s.tris); for (size_t i = 0; i < rim.n; i += 3) PUSH(m, edges, AT(s.from, rim.p[i])); }
        uint32_t first = NO_POINT;
        float deep = 0.f;
        for (size_t i = 0; i < piece.n; i += (piece.n + 199) / 200) {
            float d = FLT_MAX;
            V3 p = AT(mesh->at, piece.p[i]);
            for (size_t e = 0; e < edges.n; e++) { V3 w = sub(p, edges.p[e]); d = leastf(d, w.c[0] * w.c[0] + w.c[1] * w.c[1] + w.c[2] * w.c[2]); }
            if (first == NO_POINT || rank(d) >= rank(deep)) { first = piece.p[i]; deep = d; }
        }
        Near hit;
        if (!bvh_nearest(&all, AT(mesh->at, first), FLT_MAX, &hit)) continue;
        Tri c = AT(s.tris, hit.tri);
        uint32_t at = c.v[0];
        for (int k = 1; k < 3; k++) if (rank(len(sub(hit.at, AT(s.from, c.v[k])))) < rank(len(sub(hit.at, AT(s.from, at))))) at = c.v[k];
        s.of.p[first] = at;
    }
    SharesList out = {0};
    Flags has = {0};
    ZEROES(m, out, n);
    ZEROES(m, has, n);
    for (size_t v = 0; v < n; v++) if (s.of.p[v] != NO_POINT) { out.p[v] = own_of(m, &AT(s.skin, s.of.p[v])); has.p[v] = 1; }
    IdsList along = dress_round(m, s.tris, s.from.n), on = {0};
    ZEROES(m, on, s.from.n);
    for (size_t i = 0; i < s.tris.n; i++) for (int k = 0; k < 3; k++) PUSH(m, AT(on, s.tris.p[i].v[k]), (uint32_t)i);
    s.near = &near; s.along = &along; s.on = &on;
    SIZED(m, s.to, n);
    ZEROES(m, s.got, n);
    for (s.k = 0; s.k < 400; s.k++) {
        share(n, 256, threads, next_some, &s);
        bool any = false;
        for (size_t v = 0; v < n; v++) if (s.to.p[v] != NO_POINT) { any = true; s.of.p[v] = s.to.p[v]; out.p[v] = s.got.p[v]; has.p[v] = 1; }
        if (!any) break;
    }
    Ids left = {0};
    V3s at = {0};
    for (size_t v = 0; v < n; v++) if (!has.p[v]) { PUSH(m, left, (uint32_t)v); PUSH(m, at, mesh->at.p[v]); }
    if (left.n) {
        size_t last = 0;
        for (size_t i = 0; i < s.skin.n; i++) for (int k = 0; k < HANGS; k++) if (s.skin.p[i].c[k].bone > last) last = s.skin.p[i].c[k].bone;
        Ats to = {0};
        for (size_t j = 0; j <= last; j++) PUSH(m, to, j);
        Figure from = {.mesh = *sheet, .skin = *skin};
        SharesList got = grow_copied(m, at, &from, to, (Flags){0}, threads);
        for (size_t i = 0; i < left.n; i++) out.p[left.p[i]] = AT(got, i);
    }
    return out;
}
