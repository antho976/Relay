// From a fine net whose points know their rows to the rows themselves: all points that lie nearest the same corner of the rows are drawn into one, edge by
// edge, so that the skin stays whole whatever the rows do; then triangles are put together to faces of four, and what does not come out is mended by turning
// and closing faces.
#include "retopo/in.h"

static uint32_t third(Tri t, uint32_t a, uint32_t b) { for (int k = 0; k < 3; k++) if (t.v[k] != a && t.v[k] != b) return t.v[k]; return NONE; }
static IdLists lists_copied(Mem *mem, const IdLists *l) {
    IdLists o = {0};
    for (size_t i = 0; i < l->n; i++) { Ids one = {0}; for (size_t k = 0; k < l->p[i].n; k++) PUSH(mem, one, l->p[i].p[k]); PUSH(mem, o, one); }
    return o;
}

// ---- drawn together
static void together(RetopoWeave *w, V3s *n, float within_) {
    Ids ra = {0}, rb = {0};
    Floats many = {0};
    for (size_t i = 0; i < w->p.n; i++) PUSH(w->mem, many, 1.f);
    for (int pass = 0; pass < 12; pass++) {
        Keyeds e = {0}, spare = {0};
        Edges ends = {0};
        for (size_t i = 0; i < w->tris.n; i++) {
            const Tri t = AT(w->tris, i);
            if (t.v[0] == NONE) continue;
            for (int k = 0; k < 3; k++) {
                const uint32_t a = t.v[k], b = t.v[(k + 1) % 3];
                uint32_t none[2];
                if (a > b && retopo_beside(w, a, b, none) == 2) continue;       // seen from its other side
                const float d = len(sub(AT(w->p, a), AT(w->p, b))) / leastf(AT(w->size, a), AT(w->size, b));
                if (d < within_) { PUSH(w->mem, e, ((Keyed){risingf(d), (uint32_t)ends.n})); PUSH(w->mem, ends, ((Edge){{a, b}})); }
            }
        }
        sort_keyed(w->mem, &e, &spare, w->threads);
        bool any = false;
        for (size_t i = 0; i < e.n; i++) {
            const Edge x = AT(ends, AT(e, i).v);
            const uint32_t a = x.v[0], b = x.v[1];
            uint32_t none[2];
            if (!AT(w->of, a).n || !AT(w->of, b).n || !retopo_beside(w, a, b, none)) continue;
            if (len(sub(AT(w->p, a), AT(w->p, b))) >= within_ * leastf(AT(w->size, a), AT(w->size, b))) continue;
            const bool ab = retopo_may_go(w, a, b), ba = retopo_may_go(w, b, a), free_ = ab && ba && AT(w->line, a).n == AT(w->line, b).n;
            const bool first = ab && (!ba || (free_ ? AT(many, a) <= AT(many, b) : AT(w->line, a).n <= AT(w->line, b).n));
            if (!ab && !ba) continue;
            const uint32_t from = first ? a : b, to = first ? b : a;
            const float x_ = AT(many, from), y = AT(many, to);
            const V3 at = free_ ? lerp(AT(w->p, to), AT(w->p, from), x_ / (x_ + y)) : AT(w->p, to), way = unit(add(mul(AT(*n, from), x_), mul(AT(*n, to), y)));
            if (!retopo_draw(w, from, to, &ra, &rb)) continue;
            AT(w->p, to) = at;
            if (dot(way, way) > .5f) AT(*n, to) = way;
            AT(many, to) = x_ + y;
            any = true;
        }
        retopo_index(w);
        if (!any) break;
    }
}
/// Edges turned to the shorter way across.
static void shorter(RetopoWeave *w, const V3s *n) {
    for (int pass = 0; pass < 6; pass++) {
        bool any = false;
        for (size_t i = 0; i < w->tris.n; i++) for (int k = 0; k < 3; k++) {
            const Tri t = AT(w->tris, i);
            const uint32_t a = t.v[k], b = t.v[(k + 1) % 3], c = t.v[(k + 2) % 3];
            uint32_t st[2];
            if (retopo_lined(w, a, b) || retopo_beside(w, a, b, st) != 2) continue;
            const Tri o = AT(w->tris, st[0] == i ? st[1] : st[0]);
            const uint32_t d = third(o, a, b);
            if (d == NONE || d == c) continue;
            const float was = len(sub(AT(w->p, a), AT(w->p, b))), now = len(sub(AT(w->p, c), AT(w->p, d)));
            if (!(now < was * .93f)) continue;
            // The triangles there would be look where the skin does; or no worse than those there are.
            const V3 up = unit(add(add(AT(*n, a), AT(*n, b)), add(AT(*n, c), AT(*n, d))));
            const float x = dot(retopo_way(w, (Tri){{a, d, c}}), up), y = dot(retopo_way(w, (Tri){{d, b, c}}), up);
            const float u = dot(retopo_way(w, t), up), v = dot(retopo_way(w, o), up), small = was * was * .02f;
            if (leastf(x, y) < small && leastf(x, y) <= leastf(u, v)) continue;
            if (retopo_turn(w, a, b)) { any = true; break; }
        }
        if (!any) break;
    }
}

// ---- triangles put together
typedef struct { const RetopoWeave *w; const V3s *n; } Pairing;
/// How good a face of four two triangles make: 1 a square, 0 one with a corner of nothing or of half a turn.
static float squareness(const Pairing *g, const uint32_t v[4]) {
    V3 up = v3(0.f, 0.f, 0.f), p[4];
    for (int k = 0; k < 4; k++) { p[k] = AT(g->w->p, v[k]); up = add(up, AT(*g->n, v[k])); }
    up = unit(up);
    float worst = 0.f, long_ = 0.f, short_ = FLT_MAX;
    for (int k = 0; k < 4; k++) {
        V3 a = sub(p[(k + 1) % 4], p[k]), b = sub(p[(k + 3) % 4], p[k]);
        a = sub(a, mul(up, dot(a, up)));
        b = sub(b, mul(up, dot(b, up)));
        const float l = len(a), ang = atan2f(dot(cross(a, b), up), dot(a, b)) * (180.f / PI32);
        long_ = mostf(long_, l);
        short_ = leastf(short_, l);
        worst = mostf(worst, fabsf((ang < -90.f ? ang + 360.f : ang) - 90.f));
    }
    const float even = long_ > 0.f ? short_ / long_ : 0.f;
    return (1.f - leastf(worst / 90.f, 1.f)) * (.6f + .4f * mostf(even, 0.f));
}
static bool as_four(const RetopoWeave *w, uint32_t s, uint32_t t, uint32_t v[4]) {
    const Tri a = AT(w->tris, s), b = AT(w->tris, t);
    for (int k = 0; k < 3; k++) {
        const uint32_t x = a.v[k], y = a.v[(k + 1) % 3], c = a.v[(k + 2) % 3], d = third(b, x, y);
        bool on = false;
        for (int j = 0; j < 3; j++) on |= b.v[j] == y && b.v[(j + 1) % 3] == x;
        if (!on) continue;
        if (d == NONE || d == c) return false;
        v[0] = x; v[1] = d; v[2] = y; v[3] = c;
        return true;
    }
    return false;
}
static size_t next_to(const RetopoWeave *w, uint32_t t, uint32_t out[3]) {
    const Tri v = AT(w->tris, t);
    size_t n = 0;
    for (int k = 0; k < 3; k++) {
        uint32_t st[2];
        const uint32_t a = v.v[k], b = v.v[(k + 1) % 3];
        if (retopo_lined(w, a, b) || retopo_beside(w, a, b, st) != 2) continue;
        out[n++] = st[0] == t ? st[1] : st[0];
    }
    return n;
}
static Ids paired(Mem *mem, const RetopoWeave *w, const V3s *n) {
    const Pairing g = {w, n};
    Ids mate = {0};
    SIZED(mem, mate, w->tris.n);
    FILL(mate, NONE);
    Keyeds e = {0}, spare = {0};
    Edges ends = {0};
    for (uint32_t t = 0; t < w->tris.n; t++) {
        uint32_t o[3], v[4];
        const size_t m = next_to(w, t, o);
        for (size_t k = 0; k < m; k++) {
            if (o[k] < t || !as_four(w, t, o[k], v)) continue;
            const float s = squareness(&g, v);
            if (s > .12f) { PUSH(mem, e, ((Keyed){~risingf(s) & 0xffffffffu, (uint32_t)ends.n})); PUSH(mem, ends, ((Edge){{t, o[k]}})); }
        }
    }
    sort_keyed(mem, &e, &spare, w->threads);
    for (size_t i = 0; i < e.n; i++) {
        const Edge x = AT(ends, AT(e, i).v);
        if (AT(mate, x.v[0]) != NONE || AT(mate, x.v[1]) != NONE) continue;
        AT(mate, x.v[0]) = x.v[1];
        AT(mate, x.v[1]) = x.v[0];
    }
    // One that is left over goes, pair by pair, through its neighbours to another that is.
    Ids seen = {0}, todo = {0}, came = {0}, over = {0}, deep = {0};
    SIZED(mem, seen, w->tris.n); SIZED(mem, came, w->tris.n); SIZED(mem, over, w->tris.n); SIZED(mem, deep, w->tris.n);
    FILL(seen, NONE);
    for (uint32_t t = 0; t < w->tris.n; t++) {
        if (AT(mate, t) != NONE) continue;
        todo.n = 0;
        PUSH(mem, todo, t);
        AT(seen, t) = t;
        AT(came, t) = NONE;
        AT(deep, t) = 0;
        uint32_t last = NONE, end = NONE;
        for (size_t i = 0; i < todo.n && end == NONE; i++) {
            const uint32_t x = AT(todo, i);
            uint32_t o[3], v[4];
            if (AT(deep, x) >= 7) break;
            const size_t m = next_to(w, x, o);
            for (size_t k = 0; k < m && end == NONE; k++) {
                const uint32_t y = o[k];
                if (AT(seen, y) == t || !as_four(w, x, y, v) || squareness(&g, v) < .3f) continue;
                if (AT(mate, y) == NONE) { end = y; last = x; break; }
                const uint32_t z = AT(mate, y);
                if (AT(seen, z) == t) continue;
                AT(seen, y) = AT(seen, z) = t;
                AT(came, z) = x;            // z is free once x has y
                AT(over, z) = y;
                AT(deep, z) = AT(deep, x) + 1;
                PUSH(mem, todo, z);
            }
        }
        while (end != NONE) {
            AT(mate, last) = end;
            AT(mate, end) = last;
            if (AT(came, last) == NONE) break;
            end = AT(over, last);
            last = AT(came, last);
        }
    }
    return mate;
}

// ---- faces mended
static void leaves(Ids *l, uint32_t f) { size_t n = 0; for (size_t i = 0; i < l->n; i++) if (l->p[i] != f) l->p[n++] = l->p[i]; l->n = n; }
static void take(RetopoRows *r, uint32_t f) { RetopoFace *q = &AT(r->faces, f); for (int k = 0; k < 4; k++) if (q->v[k] != NONE) leaves(&AT(r->of, q->v[k]), f); *q = (RetopoFace){{NONE, NONE, NONE, NONE}}; }
static void put(RetopoRows *r, uint32_t f, RetopoFace q) { AT(r->faces, f) = q; for (int k = 0; k < 4; k++) if (q.v[k] != NONE) PUSH(r->mem, AT(r->of, q.v[k]), f); }
static int corner_of(RetopoFace f, uint32_t v) { for (int k = 0; k < 4; k++) if (f.v[k] == v) return k; return -1; }
static bool has_edge(RetopoFace f, uint32_t a, uint32_t b) { const int n = retopo_sides(f); for (int k = 0; k < n; k++) if ((f.v[k] == a && f.v[(k + 1) % n] == b) || (f.v[k] == b && f.v[(k + 1) % n] == a)) return true; return false; }
static size_t faces_at(const RetopoRows *r, uint32_t a, uint32_t b, uint32_t out[2]) {
    const Ids *l = &AT(r->of, a);
    size_t n = 0;
    for (size_t i = 0; i < l->n; i++) if (has_edge(AT(r->faces, l->p[i]), a, b)) { if (n < 2) out[n] = l->p[i]; n++; }
    return n;
}
static void beside_point(const RetopoRows *r, uint32_t v, Ids *out) {
    out->n = 0;
    const Ids *l = &AT(r->of, v);
    for (size_t i = 0; i < l->n; i++) {
        const RetopoFace f = AT(r->faces, l->p[i]);
        const int n = retopo_sides(f), k = corner_of(f, v);
        for (int s = 0; s < 2; s++) {
            const uint32_t x = f.v[(k + (s ? 1 : n - 1)) % n];
            bool is = false;
            for (size_t j = 0; j < out->n; j++) is |= out->p[j] == x;
            if (!is) PUSH(r->mem, *out, x);
        }
    }
}
static bool lined(const RetopoRows *r, uint32_t a, uint32_t b) { const Ids *l = &AT(r->line, a); for (size_t i = 0; i < l->n; i++) if (l->p[i] == b) return true; return false; }
static bool on_rim(const RetopoRows *r, uint32_t v) { const Ids *l = &AT(r->line, v); uint32_t st[2]; for (size_t i = 0; i < l->n; i++) if (faces_at(r, v, l->p[i], st) == 1) return true; return false; }
bool retopo_rim(const RetopoRows *r, uint32_t a, uint32_t b) { uint32_t st[2]; return faces_at(r, a, b, st) == 1; }
/// How far from four rows a point is, a face of three counting for two thirds; `less` faces fewer.
static float rows_off(const RetopoRows *r, uint32_t v, float less) {
    if (AT(r->held, v)) return 0.f;
    const Ids *l = &AT(r->of, v);
    float n = -less;
    for (size_t i = 0; i < l->n; i++) n += retopo_sides(AT(r->faces, l->p[i])) == 4 ? 1.f : .667f;
    const float x = n - (on_rim(r, v) ? 2.f : 4.f);
    return x * x;
}
static void drop_point(RetopoRows *r, uint32_t v) { AT(r->of, v).n = 0; AT(r->line, v).n = 0; }
/// A point within the skin that two faces share alone: they are one.
static bool unfolded(RetopoRows *r) {
    bool any = false;
    for (uint32_t v = 0; v < r->p.n; v++) {
        const Ids *l = &AT(r->of, v);
        if (l->n != 2 || AT(r->line, v).n || AT(r->held, v)) continue;
        const uint32_t f = l->p[0], g = l->p[1];
        const RetopoFace a = AT(r->faces, f), b = AT(r->faces, g);
        const int n = retopo_sides(a), m = retopo_sides(b), i = corner_of(a, v), j = corner_of(b, v);
        const uint32_t x = a.v[(i + 1) % n], y = a.v[(i + n - 1) % n];
        if (b.v[(j + 1) % m] != y || b.v[(j + m - 1) % m] != x) continue;
        if (n == 3 && m == 3) continue;
        // Round without `v`: from x on along a to y, then along b back to x.
        RetopoFace one = {{NONE, NONE, NONE, NONE}};
        int at = 0;
        for (int k = 1; k < n; k++) one.v[at++] = a.v[(i + k) % n];
        for (int k = 2; k < m - 1; k++) one.v[at++] = b.v[(j + k) % m];
        if (at < 3 || (at == 4 && one.v[1] == one.v[3])) continue;
        uint32_t st[2];
        if (at == 3 && faces_at(r, x, y, st) >= 2 && !has_edge(a, x, y) && !has_edge(b, x, y)) continue;
        take(r, f);
        take(r, g);
        drop_point(r, v);
        put(r, f, one);
        any = true;
    }
    return any;
}
/// Whether a face of four can be closed by drawing its corner `k` into the one across from it.
static bool may_close(const RetopoRows *r, uint32_t f, int k, Ids *ra, Ids *rb) {
    const RetopoFace q = AT(r->faces, f);
    if (q.v[0] == NONE || q.v[3] == NONE) return false;
    const uint32_t from = q.v[k], to = q.v[(k + 2) % 4], b = q.v[(k + 1) % 4], d = q.v[(k + 3) % 4];
    if (AT(r->held, from) || AT(r->line, from).n) return false;
    for (int s = 0; s < 2; s++) { const uint32_t x = s ? d : b; const size_t n = AT(r->of, x).n; if (n <= (AT(r->line, x).n ? 2u : 3u)) return false; }
    if (AT(r->of, from).n + AT(r->of, to).n - 2 < 3) return false;
    beside_point(r, from, ra);
    beside_point(r, to, rb);
    for (size_t i = 0; i < ra->n; i++) {
        if (ra->p[i] == to) return false;
        // Nor may an edge come to be from one place of a middle to another across the skin.
        if ((AT(r->middle, to) & AT(r->middle, ra->p[i])) && ra->p[i] != b && ra->p[i] != d) return false;
        for (size_t j = 0; j < rb->n; j++) if (ra->p[i] == rb->p[j] && ra->p[i] != b && ra->p[i] != d) return false;
    }
    // A face that has both would fold.
    const Ids *l = &AT(r->of, from);
    for (size_t i = 0; i < l->n; i++) if (l->p[i] != f && corner_of(AT(r->faces, l->p[i]), to) >= 0) return false;
    return true;
}
static void close_face(RetopoRows *r, uint32_t f, int k) {
    const RetopoFace q = AT(r->faces, f);
    const uint32_t from = q.v[k], to = q.v[(k + 2) % 4];
    take(r, f);
    if (!AT(r->line, to).n && !AT(r->held, to)) {
        AT(r->p, to) = lerp(AT(r->p, to), AT(r->p, from), .5f);
        const V3 n = unit(add(AT(r->n, to), AT(r->n, from)));
        if (dot(n, n) > .5f) AT(r->n, to) = n;
    }
    const Ids l = AT(r->of, from);
    for (size_t i = 0; i < l.n; i++) { RetopoFace *x = &AT(r->faces, l.p[i]); x->v[corner_of(*x, from)] = to; PUSH(r->mem, AT(r->of, to), l.p[i]); }
    drop_point(r, from);
}
/// What closing it would do to how even the rows are: below 0 is better.
static float closing(const RetopoRows *r, uint32_t f, int k) {
    const RetopoFace q = AT(r->faces, f);
    const uint32_t a = q.v[k], c = q.v[(k + 2) % 4], b = q.v[(k + 1) % 4], d = q.v[(k + 3) % 4];
    float faces = 0.f;
    for (int s = 0; s < 2; s++) { const Ids *l = &AT(r->of, s ? c : a); for (size_t i = 0; i < l->n; i++) faces += retopo_sides(AT(r->faces, l->p[i])) == 4 ? 1.f : .667f; }
    const float x = AT(r->held, c) ? 0.f : faces - 2.f - (on_rim(r, c) ? 2.f : 4.f);
    return x * x + rows_off(r, b, 1.f) + rows_off(r, d, 1.f) - rows_off(r, a, 0.f) - rows_off(r, c, 0.f) - rows_off(r, b, 0.f) - rows_off(r, d, 0.f);
}
/// The edge two faces of four share laid another way across the six points round them, where that evens the rows out.
static bool turned_edges(RetopoRows *r) {
    bool any = false;
    const Pairing g = {&(RetopoWeave){.p = r->p}, &r->n};
    for (uint32_t f = 0; f < r->faces.n; f++) for (int k = 0; k < 4; k++) {
        const RetopoFace q = AT(r->faces, f);
        if (q.v[0] == NONE || q.v[3] == NONE) break;
        const uint32_t a = q.v[k], b = q.v[(k + 1) % 4];
        uint32_t st[2];
        if (lined(r, a, b) || faces_at(r, a, b, st) != 2) continue;
        const uint32_t h = st[0] == f ? st[1] : st[0];
        const RetopoFace o = AT(r->faces, h);
        if (h == f || o.v[3] == NONE) continue;
        const int j = corner_of(o, b);
        if (o.v[(j + 1) % 4] != a) continue;
        // Round both: b, two of f's, a, two of the other's.
        const uint32_t six[6] = {b, q.v[(k + 2) % 4], q.v[(k + 3) % 4], a, o.v[(j + 2) % 4], o.v[(j + 3) % 4]};
        bool twice = false;
        for (int x = 0; x < 6; x++) for (int y = 0; y < x; y++) twice |= six[x] == six[y];
        if (twice) continue;
        const float was = rows_off(r, a, 0.f) + rows_off(r, b, 0.f);
        float best = -.4f;
        int to = 0;
        for (int s = 1; s < 3; s++) {
            const uint32_t x = six[s], y = six[s + 3];
            uint32_t none[2];
            if (faces_at(r, x, y, none) || AT(r->of, a).n <= 3 || AT(r->of, b).n <= 3) continue;
            const float now = rows_off(r, a, 1.f) + rows_off(r, b, 1.f) + rows_off(r, x, -1.f) + rows_off(r, y, -1.f) - was - rows_off(r, x, 0.f) - rows_off(r, y, 0.f);
            const uint32_t u[4] = {six[s], six[s + 1], six[s + 2], six[(s + 3) % 6]}, v[4] = {six[(s + 3) % 6], six[(s + 4) % 6], six[(s + 5) % 6], six[s]};
            if (now >= best || squareness(&g, u) < .15f || squareness(&g, v) < .15f) continue;
            best = now;
            to = s;
        }
        if (!to) continue;
        take(r, f);
        take(r, h);
        put(r, f, (RetopoFace){{six[to], six[to + 1], six[to + 2], six[(to + 3) % 6]}});
        put(r, h, (RetopoFace){{six[(to + 3) % 6], six[(to + 4) % 6], six[(to + 5) % 6], six[to]}});
        any = true;
        break;
    }
    return any;
}
static float across(const RetopoRows *r, uint32_t f, int k) { const RetopoFace q = AT(r->faces, f); return len(sub(AT(r->p, q.v[k]), AT(r->p, q.v[(k + 2) % 4]))) / mostf(AT(r->size, q.v[k]), 1e-12f); }
static void mended(RetopoRows *r) {
    Ids ra = {0}, rb = {0};
    for (int pass = 0; pass < 6; pass++) {
        bool any = unfolded(r);
        for (uint32_t f = 0; f < r->faces.n; f++) for (int k = 0; k < 4; k++) {
            if (AT(r->faces, f).v[0] == NONE || AT(r->faces, f).v[3] == NONE) break;
            if (closing(r, f, k) > -1.5f || across(r, f, k) > 1.5f || !may_close(r, f, k, &ra, &rb)) continue;
            close_face(r, f, k);
            any = true;
            break;
        }
        any |= turned_edges(r);
        if (!any) break;
    }
    (void)unfolded(r);
}
void retopo_unbridged(RetopoRows *r) {
    (void)unfolded(r);
    for (uint32_t f = 0; f < r->faces.n; f++) for (int k = 0; k < 4; k++) {
        const RetopoFace q = AT(r->faces, f);
        if (q.v[0] == NONE) break;
        const int n = retopo_sides(q);
        if (k >= n) break;
        const uint32_t a = q.v[k], b = q.v[(k + 1) % n];
        uint32_t st[2];
        if (!(AT(r->middle, a) & AT(r->middle, b)) || faces_at(r, a, b, st) != 2) continue;
        const uint32_t h = st[0] == f ? st[1] : st[0], m = (uint32_t)r->p.n;
        // The point is pushed off a little, along with the faces' own middle; each face is cut from it.
        const RetopoFace o = AT(r->faces, h);
        V3 c = v3(0.f, 0.f, 0.f);
        const int j = corner_of(o, b), l = retopo_sides(o);
        // Round the point, from b on through f's own to a, and on through the other's back to b. Two faces that have more than the edge in common stay.
        uint32_t ring[6];
        size_t many = 0;
        for (int x = 1; x <= n; x++) { SPOT(ring, many) = q.v[(k + x) % n]; many++; }
        for (int x = 2; x < l; x++) { SPOT(ring, many) = o.v[(j + x) % l]; many++; }
        bool twice = false;
        for (size_t x = 0; x < many; x++) for (size_t y = 0; y < x; y++) twice |= SPOT(ring, x) == SPOT(ring, y);
        if (twice) continue;
        for (int x = 0; x < n; x++) c = add(c, mul(AT(r->p, q.v[x]), .5f / (float)n));
        for (int x = 0; x < l; x++) c = add(c, mul(AT(r->p, o.v[x]), .5f / (float)l));
        const float size = AT(r->size, a);
        const V3 way = unit(add(AT(r->n, a), AT(r->n, b)));
        PUSH(r->mem, r->p, c); PUSH(r->mem, r->n, way); PUSH(r->mem, r->up, way); PUSH(r->mem, r->size, size); PUSH(r->mem, r->held, 0); PUSH(r->mem, r->middle, 0);
        PUSH(r->mem, r->of, ((Ids){0})); PUSH(r->mem, r->line, ((Ids){0}));
        take(r, f);
        take(r, h);
        size_t at = 0;
        for (size_t x = 0; x < many; x += 2) {
            const bool last = x + 1 == many;
            const RetopoFace one = last ? (RetopoFace){{ring[x], ring[0], m, NONE}} : (RetopoFace){{ring[x], ring[x + 1], SPOT(ring, (x + 2) % many), m}};
            uint32_t to = at == 0 ? f : at == 1 ? h : (uint32_t)r->faces.n;
            if (at > 1) PUSH(r->mem, r->faces, ((RetopoFace){{NONE, NONE, NONE, NONE}}));
            put(r, to, one);
            at++;
        }
        break;
    }
}
bool retopo_close(RetopoRows *r, uint32_t f) {
    Ids ra = {0}, rb = {0};
    int best = -1;
    float is = 1e30f;
    for (int k = 0; k < 4; k++) if (may_close(r, f, k, &ra, &rb)) { const float x = across(r, f, k); if (x < is) { is = x; best = k; } }
    if (best < 0) return false;
    close_face(r, f, best);
    return true;
}
/// Whether a corner of it is seen from its back, looked at as the skin is.
static bool folds(const RetopoRows *r, uint32_t f) {
    const RetopoFace q = AT(r->faces, f);
    if (q.v[0] == NONE) return false;
    const int n = retopo_sides(q);
    V3 up = v3(0.f, 0.f, 0.f);
    for (int k = 0; k < n; k++) up = add(up, AT(r->up, q.v[k]));
    for (int k = 0; k < n; k++) {
        const V3 p = AT(r->p, q.v[k]), a = sub(AT(r->p, q.v[(k + 1) % n]), p), b = sub(AT(r->p, q.v[(k + n - 1) % n]), p);
        if (dot(cross(a, b), up) < 0.f) return true;
    }
    return false;
}
size_t retopo_folds(const RetopoRows *r) { size_t n = 0; for (uint32_t f = 0; f < r->faces.n; f++) n += folds(r, f); return n; }
void retopo_fewer(RetopoRows *r, size_t most_) {
    Ids ra = {0}, rb = {0};
    for (int pass = 0; pass < 40; pass++) {
        size_t now = retopo_count(r);
        if (now <= most_) return;
        Keyeds e = {0}, spare = {0};
        for (uint32_t f = 0; f < r->faces.n; f++) {
            if (AT(r->faces, f).v[0] == NONE || AT(r->faces, f).v[3] == NONE) continue;
            const bool folded = folds(r, f);
            for (int k = 0; k < 4; k++) if (may_close(r, f, k, &ra, &rb)) PUSH(r->mem, e, ((Keyed){risingf(closing(r, f, k) + across(r, f, k) - (folded ? 20.f : 0.f)), f * 4 + (uint32_t)k}));
        }
        if (!e.n) return;
        sort_keyed(r->mem, &e, &spare, r->threads);
        // Not two side by side at once: what one does changes what the other costs.
        Flags near = flags(r->mem, r->p.n);
        for (size_t i = 0; i < e.n && now > most_; i++) {
            const uint32_t f = AT(e, i).v / 4;
            const RetopoFace q = AT(r->faces, f);
            if (q.v[0] == NONE) continue;
            bool by = false;
            for (int k = 0; k < 4; k++) by |= AT(near, q.v[k]);
            if (by || !may_close(r, f, (int)(AT(e, i).v % 4), &ra, &rb)) continue;
            for (int k = 0; k < 4; k++) { const Ids *l = &AT(r->of, q.v[k]); for (size_t j = 0; j < l->n; j++) for (int c = 0; c < 4; c++) { const uint32_t x = AT(r->faces, l->p[j]).v[c]; if (x != NONE) AT(near, x) = 1; } }
            close_face(r, f, (int)(AT(e, i).v % 4));
            now -= 2;
        }
        (void)unfolded(r);
        if (retopo_count(r) > now + 0 && !e.n) return;
    }
}

RetopoRows retopo_rows(Mem *mem, const RetopoForm *f, const RetopoWeave *net, const RetopoField *field) {
    RetopoRows r = {.mem = mem, .threads = net->threads};
    // The lines as they are, before anything moves on them.
    Tri3s rails = {0};
    for (uint32_t i = 0; i < net->p.n; i++) for (size_t k = 0; k < AT(net->line, i).n; k++) { const uint32_t j = AT(net->line, i).p[k]; if (j > i) PUSH(mem, rails, ((Tri3){{AT(net->p, i), AT(net->p, j), AT(net->p, j)}})); }
    r.rails = bvh_new(mem, rails, net->threads);
    RetopoWeave w = *net;
    w.mem = mem;
    w.of = (IdLists){0};
    w.line = lists_copied(mem, &net->line);
    w.p = (V3s){0};
    w.size = (Floats){0};
    w.tris = (Tris){0};
    for (size_t i = 0; i < net->tris.n; i++) if (AT(net->tris, i).v[0] != NONE) PUSH(mem, w.tris, AT(net->tris, i));
    V3s n = {0};
    for (size_t i = 0; i < net->p.n; i++) { PUSH(mem, w.p, AT(net->held, i) ? AT(net->p, i) : AT(field->o, i)); PUSH(mem, n, AT(field->n, i)); PUSH(mem, w.size, AT(field->size, i)); }
    retopo_index(&w);
    together(&w, &n, .5f);
    shorter(&w, &n);
    together(&w, &n, .55f);
    shorter(&w, &n);
    retopo_index(&w);
    const Ids mate = paired(mem, &w, &n);
    r.p = w.p;
    r.n = n;
    for (size_t i = 0; i < n.n; i++) PUSH(mem, r.up, AT(n, i));
    r.size = w.size;
    r.line = w.line;
    r.held = (Flags){0};
    for (size_t i = 0; i < net->held.n; i++) {
        uint8_t on = 0;
        for (int k = 0; k < 3; k++) if (AT(net->line, i).n && retopo_on_middle(f, AT(net->p, i), k)) on |= (uint8_t)(1 << k);
        PUSH(mem, r.held, AT(net->held, i));
        PUSH(mem, r.middle, on);
    }
    retopo_snap(&r, f);
    for (size_t i = 0; i < r.p.n; i++) PUSH(mem, r.of, ((Ids){0}));
    for (uint32_t t = 0; t < w.tris.n; t++) {
        const uint32_t m = AT(mate, t);
        const Tri v = AT(w.tris, t);
        RetopoFace q = {{v.v[0], v.v[1], v.v[2], NONE}};
        if (m != NONE) { if (m < t) continue; if (!as_four(&w, t, m, q.v)) give_up("two triangles that were side by side are not"); }
        PUSH(mem, r.faces, q);
        for (int k = 0; k < 4; k++) if (q.v[k] != NONE) PUSH(mem, AT(r.of, q.v[k]), (uint32_t)r.faces.n - 1);
    }
    mended(&r);
    return r;
}
