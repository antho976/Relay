// Meshes put in order for a game: halves mirrored, triangles made even, holes closed and loose bits dropped, a file's size and pivot
// set right, faces laid on a trim sheet, collision in few convex pieces. src/model/order.rs in C.
#include <float.h>
#include "model/in.h"

static V2s uvs_of(Mem *mem, const Mesh *t) { V2s *u = v2s(t, "uv"), l = {0}; if (u) return *u; SIZED(mem, l, t->corners.n); FILL(l, uv2(0.f, 0.f)); return l; }
static Floats wear_of(Mem *mem, const Mesh *t) { Floats *w = f32s(t, "wear"); return w ? *w : zeroes(mem, faces_of(t)); }
/// Triangles with their UVs and wear, and nothing else but marks carried over from `of`.
static Mesh dressed(Mem *mem, V3s p, Tris tris, V2s uv, Floats wear, const Mesh *of, unsigned threads) {
    Mesh m = mesh_of_tris(mem, p, tris);
    set_v2(mem, &m, "uv", BY_CORNER, uv);
    set_f32(mem, &m, "wear", BY_FACE, wear);
    if (net_marked(of)) net_carry(mem, &of, 1, &m, 0.02f, threads);
    return m;
}
static Mesh joined_tris(Mem *mem, const Mesh *m, float near, unsigned threads) { Mesh w = mesh_weld(mem, m, near, threads); return mesh_triangulate(mem, &w); }
static float size_of(Box3 b) { return len(sub(b.hi, b.lo)); }

/// The wall a half was cut off by is on the plane, though a field's comes out up to some tenths of a cell beside it: then it stayed inside, and a slit where it began.
/// Of a half alone, which has nothing beyond the plane: in the whole of a thing what faces the middle so near to it is its own.
static void wall_on_plane(Mem *mem, const Mesh *t, V3s p, uint32_t axis, float side) {
    double long_ = 0.;
    float past = 0.f;
    for (size_t c = 0; c < t->corners.n; c++) { const size_t f = c / 3 * 3; long_ += (double)len(sub(AT(p, AT(t->corners, c)), AT(p, AT(t->corners, f + (c + 1) % 3)))) / (double)t->corners.n; }
    const float beside = .35f * (float)long_;
    for (size_t i = 0; i < p.n; i++) past = leastf(past, p.p[i].c[axis] * side);
    if (past < -beside) return;
    Flags wall = {0};
    SIZED(mem, wall, p.n);
    FILL(wall, 0);
    for (size_t f = 0; f < faces_of(t); f++) {
        const Tri v = tri_at(t, f);
        const V3 a = AT(p, v.v[0]), b = AT(p, v.v[1]), c = AT(p, v.v[2]), n = cross(sub(b, a), sub(c, a));
        if (!(n.c[axis] * side < -.8f * len(n)) || fabsf(a.c[axis]) > beside || fabsf(b.c[axis]) > beside || fabsf(c.c[axis]) > beside) continue;
        for (int k = 0; k < 3; k++) AT(wall, v.v[k]) = 1;
    }
    for (size_t i = 0; i < p.n; i++) if (wall.p[i]) p.p[i].c[axis] = 0.f;
}
Why order_halves(Mem *mem, const Mesh *m, uint32_t axis, bool above, unsigned threads, Mesh *out) {
    Mesh t = joined_tris(mem, m, 1e-6f, threads);
    Box3 b;
    if (!mesh_box(&t, &b)) return "nothing to mirror";
    float near = size_of(b) * 1e-5f, side = above ? 1.f : -1.f;
    V2s uv = uvs_of(mem, &t), u = {0};
    Floats wear = wear_of(mem, &t), w = {0};
    V3s p = {0};
    Tris tris = {0};
    Seen made;
    seen_open(&made, mem, 64);
    if (axis > 2) return "an axis is 0, 1 or 2";
    for (size_t i = 0; i < t.at.n; i++) { V3 q = AT(t.at, i); if (fabsf(q.c[axis]) < near) q.c[axis] = 0.f; PUSH(mem, p, q); }
    wall_on_plane(mem, &t, p, axis, side);
    for (size_t f = 0; f < faces_of(&t); f++) {
        Tri v = tri_at(&t, f);
        float d[3];
        for (int k = 0; k < 3; k++) d[k] = AT(p, v.v[k]).c[axis] * side;
        // On the plane or past it: no part of the half, nor its wall.
        if (d[0] <= 0.f && d[1] <= 0.f && d[2] <= 0.f) continue;
        struct { uint32_t v; V2 uv; } poly[6];
        size_t n = 0;
        for (size_t k = 0; k < 3; k++) {
            size_t l = (k + 1) % 3;
            if (d[k] >= 0.f) { SPOT(poly, n).v = v.v[k]; SPOT(poly, n).uv = AT(uv, f * 3 + k); n++; }
            if ((d[k] > 0.f && d[l] < 0.f) || (d[k] < 0.f && d[l] > 0.f)) {
                float s = d[k] / (d[k] - d[l]);
                uint64_t key = pair_of(v.v[k], v.v[l]);
                uint32_t *id = solid_seen(&made, key);
                if (*id == UINT32_MAX) {
                    V3 x = AT(p, key >> 32), y = AT(p, (uint32_t)key), q = lerp(x, y, x.c[axis] / (x.c[axis] - y.c[axis]));
                    q.c[axis] = 0.f;
                    *id = (uint32_t)p.n;
                    PUSH(mem, p, q);
                }
                V2 a = AT(uv, f * 3 + k), c = AT(uv, f * 3 + l);
                SPOT(poly, n).v = *id;
                SPOT(poly, n).uv = uv2(a.c[0] + (c.c[0] - a.c[0]) * s, a.c[1] + (c.c[1] - a.c[1]) * s);
                n++;
            }
        }
        for (size_t k = 1; k + 1 < n; k++) {
            PUSH(mem, tris, (Tri){{poly[0].v, SPOT(poly, k).v, SPOT(poly, k + 1).v}});
            PUSH(mem, u, poly[0].uv); PUSH(mem, u, SPOT(poly, k).uv); PUSH(mem, u, SPOT(poly, k + 1).uv);
            PUSH(mem, w, AT(wear, f));
        }
    }
    if (!tris.n) return "mirror(weld=True) keeps the side the solid is not on; say keep=\"-\", or move() it over the middle";
    uint32_t n = (uint32_t)p.n;
    for (size_t i = 0; i < n; i++) { V3 q = AT(p, i); q.c[axis] = -q.c[axis]; PUSH(mem, p, q); }
    for (size_t f = 0, many = tris.n; f < many; f++) {
        Tri v = AT(tris, f);
        V2 a = AT(u, f * 3), c = AT(u, f * 3 + 2), e = AT(u, f * 3 + 1);
        float worn = AT(w, f);
        PUSH(mem, tris, (Tri){{v.v[0] + n, v.v[2] + n, v.v[1] + n}});
        PUSH(mem, u, a); PUSH(mem, u, c); PUSH(mem, u, e);
        PUSH(mem, w, worn);
    }
    Mesh all = dressed(mem, p, tris, u, w, m, threads), one = mesh_weld(mem, &all, 1e-6f, threads);
    *out = mesh_compact(mem, &one);
    return NULL;
}

// ---- even triangles: a net whose triangles are changed one at a time
#define GONE UINT32_MAX
LIST(Ids, IdLists);
typedef struct {
    Mem *mem;
    unsigned threads;
    V3s p;
    Tris tris;
    IdLists of;                 // the triangles round each point
    IdLists sharp;              // and those a line to keep goes to
    size_t sharps;
} Work;
static bool in(Tri t, uint32_t v) { return t.v[0] == v || t.v[1] == v || t.v[2] == v; }
static bool listed(const Ids *l, uint32_t v) { for (size_t i = 0; i < l->n; i++) if (l->p[i] == v) return true; return false; }
static void dropped(Ids *l, uint32_t v) { size_t n = 0; for (size_t i = 0; i < l->n; i++) if (l->p[i] != v) l->p[n++] = l->p[i]; l->n = n; }
static bool is_sharp(const Work *w, uint32_t a, uint32_t b) { return listed(&AT(w->sharp, a), b); }
static void keep_line(Work *w, uint32_t a, uint32_t b) { if (a == b || is_sharp(w, a, b)) return; PUSH(w->mem, AT(w->sharp, a), b); PUSH(w->mem, AT(w->sharp, b), a); w->sharps++; }
static bool drop_line(Work *w, uint32_t a, uint32_t b) { if (!is_sharp(w, a, b)) return false; dropped(&AT(w->sharp, a), b); dropped(&AT(w->sharp, b), a); w->sharps--; return true; }
static void lists_to(Mem *mem, IdLists *l, size_t n) { size_t was = l->n; if (n <= was) return; SIZED(mem, *l, n); for (size_t i = was; i < n; i++) AT(*l, i) = (Ids){0}; }
static void index_of(Work *w) {
    size_t n = 0;
    for (size_t i = 0; i < w->tris.n; i++) if (AT(w->tris, i).v[0] != GONE) { Tri t = AT(w->tris, i); AT(w->tris, n) = t; n++; }
    w->tris.n = n;
    lists_to(w->mem, &w->of, w->p.n);
    lists_to(w->mem, &w->sharp, w->p.n);
    for (size_t i = 0; i < w->of.n; i++) AT(w->of, i).n = 0;
    for (size_t i = 0; i < n; i++) for (int k = 0; k < 3; k++) PUSH(w->mem, AT(w->of, AT(w->tris, i).v[k]), (uint32_t)i);
}
LIST(uint64_t, Pairs);
static Pairs edges_in(const Work *w) {
    Pairs e = {0};
    SIZED(w->mem, e, w->tris.n * 3);
    for (size_t i = 0; i < w->tris.n; i++) { Tri t = AT(w->tris, i); for (int k = 0; k < 3; k++) AT(e, i * 3 + (size_t)k) = pair_of(t.v[k], t.v[(k + 1) % 3]); }
    sort_numbers(e.p, e.n);
    size_t n = 0;
    for (size_t i = 0; i < e.n; i++) if (!i || e.p[i] != e.p[n - 1]) e.p[n++] = e.p[i];
    e.n = n;
    return e;
}
/// The triangles at an edge; how many, though no more than two are told.
static size_t beside(const Work *w, uint32_t a, uint32_t b, uint32_t out[2]) {
    size_t n = 0;
    const Ids *l = &AT(w->of, a);
    for (size_t i = 0; i < l->n; i++) if (in(AT(w->tris, l->p[i]), b)) { if (n < 2) out[n] = l->p[i]; n++; }
    return n;
}
/// The points beside one, in order, each once.
static void around(const Work *w, uint32_t v, Ids *n) {
    n->n = 0;
    const Ids *l = &AT(w->of, v);
    for (size_t i = 0; i < l->n; i++) for (int k = 0; k < 3; k++) {
        uint32_t x = AT(w->tris, l->p[i]).v[k];
        size_t at = 0;
        if (x == v) continue;
        while (at < n->n && n->p[at] < x) at++;
        if (at < n->n && n->p[at] == x) continue;
        PUSH(w->mem, *n, x);
        for (size_t j = n->n - 1; j > at; j--) n->p[j] = n->p[j - 1];
        n->p[at] = x;
    }
}
static float apart(const Work *w, uint32_t a, uint32_t b) { return len(sub(AT(w->p, a), AT(w->p, b))); }
/// How many edges to keep meet at a point.
static size_t ends_at(const Work *w, uint32_t v) {
    const Ids *s = &AT(w->sharp, v);
    size_t n = 0;
    uint32_t none[2];
    for (size_t i = 0; i < s->n; i++) n += beside(w, v, s->p[i], none) > 0;
    return n;
}
static void split(Work *w, float most_) {
    for (int pass = 0; pass < 12; pass++) {
        Pairs all = edges_in(w);
        size_t n = 0;
        for (size_t i = 0; i < all.n; i++) { uint64_t e = AT(all, i); if (apart(w, (uint32_t)(e >> 32), (uint32_t)e) > most_) all.p[n++] = e; }
        all.n = n;
        if (!n || w->tris.n > 3000000) break;
        Seen mid;
        seen_open(&mid, w->mem, n);
        lists_to(w->mem, &w->sharp, w->p.n + n);
        for (size_t i = 0; i < n; i++) {
            uint32_t a = (uint32_t)(AT(all, i) >> 32), b = (uint32_t)AT(all, i), m = (uint32_t)w->p.n;
            V3 half = lerp(AT(w->p, a), AT(w->p, b), 0.5f);
            PUSH(w->mem, w->p, half);
            *solid_seen(&mid, AT(all, i)) = m;
            if (drop_line(w, a, b)) { keep_line(w, a, m); keep_line(w, m, b); }
        }
        Tris out = {0};
        for (size_t i = 0; i < w->tris.n; i++) {
            Tri t = AT(w->tris, i);
            uint32_t m[3];
            int cut = 0, k = 0;
            for (int j = 0; j < 3; j++) { m[j] = solid_found(&mid, pair_of(t.v[j], t.v[(j + 1) % 3])); cut += m[j] != UINT32_MAX; }
#define TRI(x, y, z) PUSH(w->mem, out, (Tri){{x, y, z}})
            if (cut == 0) PUSH(w->mem, out, t);
            else if (cut == 1) { while (m[k] == UINT32_MAX) k++; uint32_t a = t.v[k], b = t.v[(k + 1) % 3], c = t.v[(k + 2) % 3]; TRI(a, m[k], c); TRI(m[k], b, c); }
            else if (cut == 2) {
                while (m[k] != UINT32_MAX) k++;
                // The whole edge is a to b; the halves are on the two that meet at c.
                uint32_t a = t.v[k], b = t.v[(k + 1) % 3], c = t.v[(k + 2) % 3], x = m[(k + 1) % 3], y = m[(k + 2) % 3];
                TRI(x, c, y);
                if (apart(w, a, x) < apart(w, b, y)) { TRI(a, b, x); TRI(a, x, y); } else { TRI(a, b, y); TRI(b, x, y); }
            } else { TRI(t.v[0], m[0], m[2]); TRI(m[0], t.v[1], m[1]); TRI(m[2], m[1], t.v[2]); TRI(m[0], m[1], m[2]); }
#undef TRI
        }
        w->tris = out;
    }
    index_of(w);
}
static V3 square3(V3 a, V3 b, V3 c) { return cross(sub(b, a), sub(c, a)); }
static V3 way_of(const Work *w, Tri t) { return square3(AT(w->p, t.v[0]), AT(w->p, t.v[1]), AT(w->p, t.v[2])); }
static bool same3(V3 a, V3 b) { return a.c[0] == b.c[0] && a.c[1] == b.c[1] && a.c[2] == b.c[2]; }
static bool far_from(const Work *w, const Ids *ring, uint32_t a, uint32_t b, V3 at, float most_) {
    for (size_t i = 0; i < ring->n; i++) if (ring->p[i] != a && ring->p[i] != b && len(sub(AT(w->p, ring->p[i]), at)) > most_) return true;
    return false;
}
static void collapse(Work *w, float least_, float most_) {
    Pairs all = edges_in(w);
    Keyeds shorts = {0}, spare = {0};
    for (size_t i = 0; i < all.n; i++) { uint64_t e = AT(all, i); float l = apart(w, (uint32_t)(e >> 32), (uint32_t)e); if (l < least_) PUSH(w->mem, shorts, (Keyed){risingf(l), (uint32_t)i}); }
    sort_keyed(w->mem, &shorts, &spare, w->threads);
    Ids ra = {0}, rb = {0}, own = {0};
    for (size_t i = 0; i < shorts.n; i++) {
        uint64_t e = AT(all, AT(shorts, i).v);
        uint32_t a = (uint32_t)(e >> 32), b = (uint32_t)e, both[2] = {0, 0};
        if (!AT(w->of, a).n || !AT(w->of, b).n || apart(w, a, b) >= least_ || beside(w, a, b, both) != 2) continue;
        bool kept = is_sharp(w, a, b);
        size_t ea = ends_at(w, a), eb = ends_at(w, b);
        // The one that goes is the freer: a corner stays, and a point on a sharp edge moves along it alone.
        bool free_a = ea == 0 || (ea == 2 && kept), free_b = eb == 0 || (eb == 2 && kept);
        uint32_t from, to;
        if (free_a && (ea <= eb || !free_b)) { from = a; to = b; } else if (free_b) { from = b; to = a; } else continue;
        // Only the two beside it may be common neighbours, or the skin would pinch.
        around(w, a, &ra); around(w, b, &rb);
        size_t common = 0;
        for (size_t x = 0, y = 0; x < ra.n && y < rb.n;) { if (ra.p[x] < rb.p[y]) x++; else if (ra.p[x] > rb.p[y]) y++; else { common++; x++; y++; } }
        if (common != 2) continue;
        size_t ef = from == a ? ea : eb, et = from == a ? eb : ea;
        V3 to_at = AT(w->p, to), at = ef == et && ef == 0 ? lerp(AT(w->p, a), AT(w->p, b), 0.5f) : to_at;
        bool stays = same3(at, to_at);
        if ((!stays || from == a) && far_from(w, &ra, a, b, at, most_)) continue;
        if ((!stays || from == b) && far_from(w, &rb, a, b, at, most_)) continue;
        // No face turns over.
        bool bad = false;
        for (int s = 0; s < 2 && !bad; s++) {
            uint32_t v = s ? to : from;
            if (same3(at, AT(w->p, v))) continue;
            const Ids *l = &AT(w->of, v);
            for (size_t j = 0; j < l->n && !bad; j++) {
                if (l->p[j] == both[0] || l->p[j] == both[1]) continue;
                Tri t = AT(w->tris, l->p[j]);
                V3 q[3];
                for (int k = 0; k < 3; k++) q[k] = t.v[k] == v ? at : AT(w->p, t.v[k]);
                bad = dot(unit(way_of(w, t)), unit(square3(q[0], q[1], q[2]))) < 0.4f;
            }
        }
        if (bad) continue;
        for (int s = 0; s < 2; s++) {
            Tri v = AT(w->tris, both[s]);
            AT(w->tris, both[s]) = (Tri){{GONE, GONE, GONE}};
            for (int k = 0; k < 3; k++) dropped(&AT(w->of, v.v[k]), both[s]);
        }
        Ids *moved = &AT(w->of, from);
        for (size_t j = 0; j < moved->n; j++) { Tri *t = &AT(w->tris, moved->p[j]); for (int k = 0; k < 3; k++) if (t->v[k] == from) t->v[k] = to; }
        for (size_t j = 0; j < AT(w->of, from).n; j++) { uint32_t t = AT(AT(w->of, from), j); PUSH(w->mem, AT(w->of, to), t); }
        AT(w->of, from).n = 0;
        AT(w->p, to) = at;
        if (ef > 0) {
            own.n = 0;
            for (size_t j = 0; j < AT(w->sharp, from).n; j++) { uint32_t o = AT(AT(w->sharp, from), j); PUSH(w->mem, own, o); }
            for (size_t j = 0; j < own.n; j++) { drop_line(w, from, AT(own, j)); if (AT(own, j) != to) keep_line(w, AT(own, j), to); }
        }
    }
    index_of(w);
}
static int off_by(size_t n, int more, int want) { int x = (int)n + more - want; return x * x; }
static int want_at(const Work *w, uint32_t v) { return !w->sharps || ends_at(w, v) == 0 ? 6 : 5; }
static uint32_t third(Tri t, uint32_t a, uint32_t b) { for (int k = 0; k < 3; k++) if (t.v[k] != a && t.v[k] != b) return t.v[k]; return UINT32_MAX; }
static void flip(Work *w) {
    Pairs all = edges_in(w);
    for (size_t i = 0; i < all.n; i++) {
        uint32_t a = (uint32_t)(AT(all, i) >> 32), b = (uint32_t)AT(all, i), st[2] = {0, 0}, none[2];
        if (is_sharp(w, a, b) || beside(w, a, b, st) != 2) continue;
        uint32_t s = st[0], t = st[1], c = third(AT(w->tris, s), a, b), d = third(AT(w->tris, t), a, b);
        if (c == UINT32_MAX || d == UINT32_MAX || c == d || beside(w, c, d, none)) continue;
        const uint32_t v4[4] = {a, b, c, d};
        int was = 0, now = 0;
        for (int k = 0; k < 4; k++) { int want = want_at(w, v4[k]); size_t n = AT(w->of, v4[k]).n; was += off_by(n, 0, want); now += off_by(n, k < 2 ? -1 : 1, want); }
        if (now >= was) continue;
        // Turned as the first is: it goes a to b or b to a.
        Tri v = AT(w->tris, s);
        int k = 0;
        while (k < 3 && v.v[k] != c) k++;
        uint32_t p = v.v[(k + 1) % 3], q = v.v[(k + 2) % 3];
        Tri one = {{c, p, d}}, two_ = {{c, d, q}};
        V3 mean = unit(add(way_of(w, v), way_of(w, AT(w->tris, t))));
        if (dot(unit(way_of(w, one)), mean) < 0.7f || dot(unit(way_of(w, two_)), mean) < 0.7f) continue;
        AT(w->tris, s) = one;
        AT(w->tris, t) = two_;
        dropped(&AT(w->of, q), s);
        dropped(&AT(w->of, p), t);
        PUSH(w->mem, AT(w->of, d), s);
        PUSH(w->mem, AT(w->of, c), t);
    }
}
typedef struct { const Work *w; const Bvh *skin, *rails; float edge; V3s to; } Smooth;
static void smooth(void *of, size_t from, size_t to) {
    Smooth *s = of;
    const Work *w = s->w;
    Ids round = {0};
    for (size_t i = from; i < to; i++) {
        uint32_t v = (uint32_t)i;
        V3 p = AT(w->p, v), out = p;
        const Ids *own = &AT(w->of, v);
        if (own->n) {
            around(w, v, &round);
            uint32_t on[2] = {0, 0};
            size_t lines = 0;
            for (size_t j = 0; j < round.n; j++) if (is_sharp(w, v, round.p[j])) { if (lines < 2) on[lines] = round.p[j]; lines++; }
            Near near;
            if (lines == 0) {
                V3 mid = v3(0.f, 0.f, 0.f), n = mid;
                for (size_t j = 0; j < round.n; j++) mid = add(mid, AT(w->p, round.p[j]));
                mid = mul(mid, 1.f / (float)round.n);
                for (size_t j = 0; j < own->n; j++) n = add(n, way_of(w, AT(w->tris, own->p[j])));
                n = unit(n);
                V3 d = sub(mid, p), q = add(p, mul(sub(d, mul(n, dot(d, n))), 0.8f));
                if (bvh_nearest(s->skin, q, s->edge * 4.f, &near)) out = near.at;
            } else if (lines == 2) {
                V3 a = AT(w->p, on[0]), b = AT(w->p, on[1]);
                // A bend in the line is a corner.
                if (!(dot(unit(sub(p, a)), unit(sub(b, p))) < 0.85f) && bvh_nearest(s->rails, lerp(p, lerp(a, b, 0.5f), 0.6f), s->edge * 4.f, &near)) out = near.at;
            }
        }
        AT(s->to, i) = out;
    }
}
typedef struct { const Mesh *plain; const Bvh *skin; V2s uv, to; } Laying;
static void lay(void *of, size_t from, size_t to) {
    Laying *l = of;
    for (size_t f = from; f < to; f++) {
        Tri3 q = tri3_at(l->plain, f);
        V3 mid = mul(add(add(q.p[0], q.p[1]), q.p[2]), 1.f / 3.f);
        Near near;
        size_t g = bvh_nearest(l->skin, mid, FLT_MAX, &near) ? near.tri : 0;
        V2 uv[3] = {AT(l->uv, g * 3), AT(l->uv, g * 3 + 1), AT(l->uv, g * 3 + 2)};
        for (size_t k = 0; k < 3; k++) AT(l->to, f * 3 + k) = solid_mix(q.p[k], &AT(l->skin->tris, g), uv);
    }
}
Why order_remesh(Mem *mem, const Mesh *m, float edge, float sharp, unsigned threads, Mesh *out) {
    Mesh t = joined_tris(mem, m, 1e-6f, threads);
    Box3 b;
    if (!mesh_box(&t, &b)) return "nothing to remesh";
    float area = -0.f;
    for (size_t f = 0; f < faces_of(&t); f++) area += len(face_way(&t, f));
    if (!(edge > 0.f)) edge = size_of(b) / 40.f;
    float count = area / (edge * edge * 0.433f);
    if (count > 1.5e6f) return solid_why(mem, "remesh(%.4f) comes to about %.1f million triangles; use a longer edge", (double)edge, (double)(count / 1e6f));
    Work w = {.mem = mem, .threads = threads};
    for (size_t i = 0; i < t.at.n; i++) PUSH(mem, w.p, AT(t.at, i));
    // Its triangles in order, each once.
    Keyeds order = {0}, spare = {0};
    for (size_t f = 0; f < faces_of(&t); f++) { Tri v = tri_at(&t, f); if (v.v[0] != v.v[1] && v.v[1] != v.v[2] && v.v[2] != v.v[0]) PUSH(mem, order, (Keyed){v.v[2], (uint32_t)f}); }
    sort_keyed(mem, &order, &spare, threads);
    for (size_t i = 0; i < order.n; i++) { Keyed *k = &AT(order, i); Tri v = tri_at(&t, k->v); k->key = two(v.v[0], v.v[1]); }
    sort_keyed(mem, &order, &spare, threads);
    for (size_t i = 0; i < order.n; i++) { Tri v = tri_at(&t, AT(order, i).v); if (!w.tris.n || memcmp(&v, &AT(w.tris, w.tris.n - 1), sizeof v)) PUSH(mem, w.tris, v); }
    index_of(&w);
    float least_ = cosf(turned_deg(sharp));
    Tri3s lines = {0};
    Pairs all = edges_in(&w);
    for (size_t i = 0; i < all.n; i++) {
        uint32_t a = (uint32_t)(AT(all, i) >> 32), c = (uint32_t)AT(all, i), f[2] = {0, 0};
        if (beside(&w, a, c, f) == 2 && !(dot(unit(way_of(&w, AT(w.tris, f[0]))), unit(way_of(&w, AT(w.tris, f[1])))) < least_)) continue;
        keep_line(&w, a, c);
        PUSH(mem, lines, (Tri3){{AT(w.p, a), AT(w.p, c), AT(w.p, c)}});
    }
    // The skin and the lines to stay on.
    Bvh skin = solid_tree(mem, &t, threads), rails = bvh_new(mem, lines, threads);
    for (int pass = 0; pass < 5; pass++) {
        split(&w, edge * 4.f / 3.f);
        collapse(&w, edge * 0.8f, edge * 4.f / 3.f);
        flip(&w);
        Smooth s = {&w, &skin, &rails, edge, {0}};
        SIZED(mem, s.to, w.p.n);
        share(w.p.n, 512, threads, smooth, &s);
        w.p = s.to;
    }
    Mesh loose = mesh_of_tris(mem, w.p, w.tris), plain = mesh_compact(mem, &loose);
    // Its UVs, where it had any, by the place each corner came from.
    V2s uv = uvs_of(mem, &t), to = {0};
    bool any = false;
    for (size_t i = 0; i < uv.n && !any; i++) any = !(AT(uv, i).c[0] == 0.f && AT(uv, i).c[1] == 0.f);
    SIZED(mem, to, w.tris.n * 3);
    FILL(to, uv2(0.f, 0.f));
    if (any) { Laying l = {&plain, &skin, uv, to}; share(w.tris.n, 512, threads, lay, &l); }
    Tris last = {0};
    for (size_t f = 0; f < faces_of(&plain); f++) PUSH(mem, last, tri_at(&plain, f));
    *out = dressed(mem, plain.at, last, to, zeroes(mem, w.tris.n), m, threads);
    return NULL;
}

// ---- mending
/// Closes a rim: flat over its own plane, or, where that is no use, from a point in its middle.
static void fill(Mem *mem, const uint32_t *rim, size_t n, V3s *p, Tris *tris) {
    if (n < 3) return;
    if (n == 3) { PUSH(mem, *tris, (Tri){{rim[0], rim[1], rim[2]}}); return; }
    V3 mid = v3(0.f, 0.f, 0.f), up = mid;
    for (size_t i = 0; i < n; i++) mid = add(mid, AT(*p, rim[i]));
    mid = mul(mid, 1.f / (float)n);
    for (size_t i = 0; i < n; i++) up = add(up, cross(sub(AT(*p, rim[i]), mid), sub(AT(*p, rim[(i + 1) % n]), mid)));
    up = unit(up);
    float size = 0.f;
    for (size_t i = 0; i < n; i++) size = mostf(size, len(sub(AT(*p, rim[i]), mid)));
    bool even = len(up) > 0.5f;
    for (size_t i = 0; i < n && even; i++) even = fabsf(dot(sub(AT(*p, rim[i]), mid), up)) < size * 0.25f;
    if (even) {
        Xf xf = place_standing(mid, up, 0.f, 1.f);
        D2s flat = {0};
        for (size_t i = 0; i < n; i++) {
            V3 d = sub(AT(*p, rim[i]), mid);
            D2 q;
            for (int c = 0; c < 2; c++) q.c[c] = (double)d.c[0] * xf.m[0][c] + (double)d.c[1] * xf.m[1][c] + (double)d.c[2] * xf.m[2][c];
            PUSH(mem, flat, q);
        }
        Tris t = mesh_polygon(mem, flat, (Ids){0});
        if (t.n == n - 2) {
            for (size_t i = 0; i < t.n; i++) {
                Tri v = AT(t, i);
                D2 a = AT(flat, v.v[0]), b = AT(flat, v.v[1]), c = AT(flat, v.v[2]);
                bool ccw = (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (c.c[0] - a.c[0]) * (b.c[1] - a.c[1]) > 0.;
                PUSH(mem, *tris, (Tri){{rim[v.v[0]], rim[v.v[ccw ? 1 : 2]], rim[v.v[ccw ? 2 : 1]]}});
            }
            return;
        }
    }
    PUSH(mem, *p, mid);
    for (size_t i = 0; i < n; i++) PUSH(mem, *tris, (Tri){{rim[i], rim[(i + 1) % n], (uint32_t)p->n - 1}});
}
static float reach_of(const V3s *p, const Tris *tris, const Ids *all) {
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t i = 0; i < all->n; i++) for (int k = 0; k < 3; k++) { V3 v = AT(*p, AT(*tris, AT(*all, i)).v[k]); lo = lower(lo, v); hi = upper(hi, v); }
    return len(sub(hi, lo));
}
static Why mended(Mem *mem, const Mesh *m, double weld, double loose, bool close, unsigned threads, Mesh *out) {
    Box3 b;
    if (!mesh_box(m, &b)) return "nothing to mend";
    Mesh t = joined_tris(mem, m, weld > 0. ? (float)weld : mostf(size_of(b) * 2e-5f, 1e-6f), threads);
    V2s uv0 = uvs_of(mem, &t), uv = {0}, u = {0};
    Floats wear0 = wear_of(mem, &t), wear = {0}, w = {0};
    // Faces with no area, and the same face twice, go.
    Words seen;
    words_open(&seen, mem, 3, faces_of(&t));
    Tris tris = {0}, tr = {0};
    for (size_t f = 0; f < faces_of(&t); f++) {
        Tri v = tri_at(&t, f);
        uint32_t k[3] = {v.v[0], v.v[1], v.v[2]};
        for (int i = 0; i < 3; i++) for (int j = 0; j < 2; j++) if (k[j] > k[j + 1]) { uint32_t x = k[j]; k[j] = k[j + 1]; k[j + 1] = x; }
        bool is = k[0] != k[1] && k[1] != k[2];
        for (int i = 0; i < 9 && is; i++) is = isfinite(AT(t.at, v.v[i / 3]).c[i % 3]);
        if (!is) continue;
        size_t was = seen.n;
        words_place(&seen, k);
        if (seen.n == was) continue;
        PUSH(mem, tris, v);
        for (size_t i = 0; i < 3; i++) PUSH(mem, uv, AT(uv0, f * 3 + i));
        PUSH(mem, wear, AT(wear0, f));
    }
    if (!tris.n) return "nothing to mend: no face of it has an area";
    // The faces at each edge, in their order.
    Seen at;
    seen_open(&at, mem, tris.n * 2);
    Ids edge = {0}, start = {0}, face = {0}, next = {0};
    uint32_t edges = 0;
    for (size_t f = 0; f < tris.n; f++) for (int k = 0; k < 3; k++) { uint32_t *e = solid_seen(&at, pair_of(AT(tris, f).v[k], AT(tris, f).v[(k + 1) % 3])); if (*e == UINT32_MAX) *e = edges++; PUSH(mem, edge, *e); }
    start = zeroes_u32(mem, (size_t)edges + 1);
    for (size_t c = 0; c < edge.n; c++) AT(start, AT(edge, c) + 1)++;
    for (size_t e = 0; e < edges; e++) AT(start, e + 1) += AT(start, e);
    SIZED(mem, face, edge.n);
    next = zeroes_u32(mem, edges);
    for (size_t c = 0; c < edge.n; c++) { uint32_t e = AT(edge, c); AT(face, AT(start, e) + AT(next, e)) = (uint32_t)c; AT(next, e)++; }
    // Each piece turned one way all over, then outward.
    Ids piece = {0}, todo = {0};
    SIZED(mem, piece, tris.n);
    FILL(piece, UINT32_MAX);
    Flags turned_ = flags(mem, tris.n), keep = flags(mem, tris.n);
    IdLists pieces = {0};
#define UP(c) (AT(tris, (c) / 3).v[(c) % 3] < AT(tris, (c) / 3).v[((c) + 1) % 3])
    for (uint32_t f = 0; f < tris.n; f++) {
        if (AT(piece, f) != UINT32_MAX) continue;
        uint32_t id = (uint32_t)pieces.n;
        Ids all = {0};
        AT(piece, f) = id;
        todo.n = 0;
        PUSH(mem, todo, f);
        while (todo.n) {
            uint32_t g = AT(todo, todo.n - 1);
            todo.n--;
            PUSH(mem, all, g);
            for (uint32_t k = 0; k < 3; k++) {
                uint32_t e = AT(edge, (size_t)g * 3 + k), s = AT(start, e);
                if (AT(start, e + 1) - s != 2) continue;          // three and more at an edge tell nothing
                for (uint32_t j = s; j < s + 2; j++) {
                    uint32_t c = AT(face, j), h = c / 3;
                    if (AT(piece, h) != UINT32_MAX) continue;
                    AT(piece, h) = id;
                    AT(turned_, h) = AT(turned_, g) ^ (UP(c) == UP(g * 3 + k));
                    PUSH(mem, todo, h);
                }
            }
        }
        PUSH(mem, pieces, all);
    }
#undef UP
    float largest = 0.f;
    for (size_t i = 0; i < pieces.n; i++) largest = mostf(largest, reach_of(&t.at, &tris, &AT(pieces, i)));
    for (size_t i = 0; i < pieces.n; i++) {
        const Ids *all = &AT(pieces, i);
        if (reach_of(&t.at, &tris, all) < largest * (float)loose) continue;
        double volume = -0.;
        for (size_t j = 0; j < all->n; j++) {
            Tri v = AT(tris, AT(*all, j));
            V3 q[3];
            for (int k = 0; k < 3; k++) q[k] = sub(AT(t.at, v.v[k]), b.lo);
            double x = (double)dot(q[0], cross(q[1], q[2]));
            volume += AT(turned_, AT(*all, j)) ? -x : x;
        }
        for (size_t j = 0; j < all->n; j++) { AT(keep, AT(*all, j)) = 1; if (volume < 0.) AT(turned_, AT(*all, j)) ^= 1; }
    }
    for (size_t f = 0; f < tris.n; f++) {
        if (!AT(keep, f)) continue;
        Tri v = AT(tris, f);
        size_t s = AT(turned_, f) ? 2 : 1;
        PUSH(mem, tr, (Tri){{v.v[0], v.v[s], v.v[3 - s]}});
        PUSH(mem, u, AT(uv, f * 3)); PUSH(mem, u, AT(uv, f * 3 + s)); PUSH(mem, u, AT(uv, f * 3 + 3 - s));
        PUSH(mem, w, AT(wear, f));
    }
    V3s p = {0};
    for (size_t i = 0; i < t.at.n; i++) PUSH(mem, p, AT(t.at, i));
    if (close) {
        // Rims of holes, each strung together and closed over.
        Seen have;
        seen_open(&have, mem, tr.n * 3);
        for (size_t f = 0; f < tr.n; f++) for (int k = 0; k < 3; k++) *solid_seen(&have, two(AT(tr, f).v[k], AT(tr, f).v[(k + 1) % 3])) = (uint32_t)f;
        Pairs open = {0};
        for (size_t f = 0; f < tr.n; f++) for (int k = 0; k < 3; k++) {
            uint32_t a = AT(tr, f).v[k], c = AT(tr, f).v[(k + 1) % 3];
            if (solid_found(&have, two(a, c)) == f && solid_found(&have, two(c, a)) == UINT32_MAX) PUSH(mem, open, two(c, a));
        }
        sort_numbers(open.p, open.n);
        // Where each point's own begin, and how many of them are left: the last is taken first.
        Seen first;
        seen_open(&first, mem, open.n);
        Ids left = zeroes_u32(mem, open.n), rim = {0};
        for (size_t i = 0; i < open.n; i++) { uint32_t *s = solid_seen(&first, AT(open, i) >> 32); if (*s == UINT32_MAX) *s = (uint32_t)i; AT(left, *s)++; }
        for (size_t i = 0; i < open.n; i++) {
            uint32_t a = (uint32_t)(AT(open, i) >> 32), v = a;
            rim.n = 0;
            for (;;) {
                uint32_t s = solid_found(&first, v);
                if (s == UINT32_MAX || !AT(left, s)) break;
                AT(left, s)--;
                uint32_t to = (uint32_t)AT(open, s + AT(left, s));
                // Where a rim touches itself the loop is done.
                for (size_t k = 0; k < rim.n; k++) if (AT(rim, k) == v) { fill(mem, rim.p + k, rim.n - k, &p, &tr); rim.n = k; break; }
                PUSH(mem, rim, v);
                v = to;
            }
            if (v == a) fill(mem, rim.p, rim.n, &p, &tr);
        }
        while (u.n < tr.n * 3) PUSH(mem, u, uv2(0.f, 0.f));
        while (w.n < tr.n) PUSH(mem, w, 0.f);
    }
    Mesh all = dressed(mem, p, tr, u, w, m, threads);
    *out = mesh_compact(mem, &all);
    return NULL;
}
Why order_mend(Mem *mem, const Mesh *m, const Mend *s, unsigned threads, Mesh *out) { return mended(mem, m, s->weld, s->loose, s->close, threads, out); }

// ---- size and pivot
Why order_fit(Mem *mem, Mesh *m, const Fit *s) {
    static const struct { const char *up; D3 turn; } UPS[5] = {{"y", {{90., 0., 0.}}}, {"-y", {{-90., 0., 0.}}}, {"x", {{0., -90., 0.}}}, {"-x", {{0., 90., 0.}}}, {"-z", {{180., 0., 0.}}}};
    D3 turn = d3(0., 0., 0.), e, c, at;
    for (int i = 0; i < 5; i++) if (!strcmp(s->up, UPS[i].up)) turn = UPS[i].turn;
    Xf by = xf_at(d3(0., 0., 0.), turn);
    mesh_move(mem, m, &by);
    Box3 b;
    if (!mesh_box(m, &b)) return "nothing to fit";
    double long_ = 1e-9;
    for (int k = 0; k < 3; k++) { e.c[k] = (double)(b.hi.c[k] - b.lo.c[k]); c.c[k] = (double)(b.hi.c[k] + b.lo.c[k]) / 2.; long_ = most(long_, e.c[k]); }
    double size = s->height.has ? s->height.x / most(e.c[2], 1e-9) : s->size.has ? s->size.x / long_ : 1.;
    if (!strcmp(s->pivot, "centre")) at = c;
    else if (!strcmp(s->pivot, "corner")) at = wide(b.lo);
    else if (!strcmp(s->pivot, "keep")) at = d3(0., 0., 0.);
    else at = d3(c.c[0], c.c[1], (double)b.lo.c[2]);
    Xf large = xf_scale(d3(size, size, size)), move = xf_move(d3(-at.c[0], -at.c[1], -at.c[2]));
    by = xf_after(&large, &move);
    mesh_move(mem, m, &by);
    return NULL;
}

// ---- trim sheets
static uint32_t root(Ids *p, uint32_t x) { while (AT(*p, x) != x) { uint32_t up = AT(*p, AT(*p, x)); AT(*p, x) = up; x = up; } return x; }
/// One pair of ways for a whole side, by its first face, so that it is not torn where it bends a little.
static void ways(V3 n, V3 axis, V3 other, V3 out[2]) {
    V3 flat = sub(axis, mul(n, dot(axis, n)));
    out[0] = len(flat) > 0.1f ? unit(flat) : unit(sub(other, mul(n, dot(other, n))));
    out[1] = cross(n, out[0]);
}
Why order_trim(Mem *mem, const Mesh *m, const Trim *s, unsigned threads, Mesh *out) {
    Mesh t = joined_tris(mem, m, 1e-6f, threads);
    size_t faces = faces_of(&t);
    EdgeMap e = edges_of(mem, &t, threads);
    V3s n = {0};
    Ids own = {0};
    for (size_t f = 0; f < faces; f++) { PUSH(mem, n, unit(face_way(&t, f))); PUSH(mem, own, (uint32_t)f); }
    for (size_t i = 0; i < e.ends.n; i++) {
        if (AT(e.start, i + 1) - AT(e.start, i) != 2) continue;
        uint32_t a = AT(e.corner_face, AT(e.corners, AT(e.start, i))), b = AT(e.corner_face, AT(e.corners, AT(e.start, i) + 1));
        if (dot(AT(n, a), AT(n, b)) > 0.985f) { a = root(&own, a); b = root(&own, b); AT(own, a > b ? a : b) = a < b ? a : b; }
    }
    for (uint32_t f = 0; f < faces; f++) { uint32_t r = root(&own, f); AT(own, f) = r; }
    V3 axis = v3(0.f, 0.f, 0.f), other = axis;
    if (s->along > 2) return "an axis is 0, 1 or 2";
    axis.c[s->along] = 1.f; other.c[(s->along + 1) % 3] = 1.f;
    V2s span = {0}, uv = {0};
    SIZED(mem, span, faces);
    FILL(span, uv2(FLT_MAX, -FLT_MAX));
    V3 w[2];
    for (size_t f = 0; f < faces; f++) {
        ways(AT(n, AT(own, f)), axis, other, w);
        V2 *to = &AT(span, AT(own, f));
        for (size_t k = 0; k < 3; k++) { float y = dot(corner_at(&t, f * 3 + k), w[1]); to->c[0] = leastf(to->c[0], y); to->c[1] = mostf(to->c[1], y); }
    }
    float a = (float)s->band[0], b = (float)s->band[1];
    for (size_t f = 0; f < faces; f++) {
        ways(AT(n, AT(own, f)), axis, other, w);
        V2 to = AT(span, AT(own, f));
        float k = (b - a) / mostf(to.c[1] - to.c[0], 1e-6f);
        for (size_t c = 0; c < 3; c++) { V3 p = corner_at(&t, f * 3 + c); PUSH(mem, uv, uv2(dot(p, w[0]) * fabsf(k), a + (dot(p, w[1]) - to.c[0]) * k)); }
    }
    set_v2(mem, &t, "uv", BY_CORNER, uv);
    *out = t;
    return NULL;
}

// ---- collision and sparser versions
size_t order_chain(size_t tris, double out[4]) {
    // A triangle under about eight pixels is lost: this many are on a screen 1080 high at full view.
    const double full = 1080. * 1080. * 0.5 / 8.;
    size_t n = 0;
    double screen = 1.;
    for (int k = 1; k <= 4; k++) {
        screen *= 0.5;
        double most_ = full * screen * screen, last = n ? out[n - 1] : 1., share_ = most(least(most_ / (double)tris, last * 0.5), last * 0.2);
        if (share_ * (double)tris < 60.) break;
        out[n++] = share_;
    }
    return n;
}
double order_screen(size_t k) { return round(ldexp(1., -(int)lower_n(k, 2000)) * 1e3) / 1e3; }

Mesh finish_cube(Mem *mem, V3s at) {
    static const uint32_t SIDES[24] = {0, 2, 3, 1, 4, 5, 7, 6, 0, 1, 5, 4, 2, 6, 7, 3, 0, 4, 6, 2, 1, 3, 7, 5};
    Ids from = {0}, corners = {0};
    for (uint32_t i = 0; i <= 6; i++) PUSH(mem, from, i * 4);
    for (int i = 0; i < 24; i++) PUSH(mem, corners, SIDES[i]);
    Mesh m = mesh_of_faces(mem, at, from, corners);
    return mesh_triangulate(mem, &m);
}
bool order_round(Mem *mem, const Mesh *m, const char *how, Mesh *out) {
    Box3 b;
    if (!mesh_box(m, &b)) return false;
    V3 c, h;
    for (int k = 0; k < 3; k++) { c.c[k] = (b.lo.c[k] + b.hi.c[k]) / 2.f; h.c[k] = mostf((b.hi.c[k] - b.lo.c[k]) / 2.f, 1e-4f); }
    if (!strcmp(how, "box")) {
        V3s at = {0};
        for (int i = 0; i < 8; i++) { V3 p; for (int k = 0; k < 3; k++) p.c[k] = i >> k & 1 ? mostf(b.hi.c[k], c.c[k] + 1e-4f) : leastf(b.lo.c[k], c.c[k] - 1e-4f); PUSH(mem, at, p); }
        *out = finish_cube(mem, at);
        return true;
    }
    int a = 0;
    for (int k = 1; k < 3; k++) if (rank(h.c[k]) >= rank(h.c[a])) a = k;
    int e = (a + 1) % 3, d = (a + 2) % 3;
    // As thick as it is: every point's distance from the axis.
    bool ball = !strcmp(how, "ball");
    float r = 0.f;
    for (size_t i = 0; i < m->at.n; i++) { V3 p = AT(m->at, i); r = mostf(r, ball ? len(sub(p, c)) : hypotf(p.c[e] - c.c[e], p.c[d] - c.c[d])); }
    if (!ball) r = leastf(r, mostf(h.c[e], h.c[d]) * 1.1f);
    r = mostf(r, 1e-4f);
    float half = ball ? 0.f : mostf(h.c[a] - r, 0.f);
    V3s at = {0};
    for (int i = 0; i < 12; i++) for (int j = 0; j < 4; j++) for (int s = 0; s < 2; s++) {
        V2 x = way_f(6.28318530717958647693f * (float)i / 12.f), y = way_f(1.57079632679489661923f * (float)j / 3.f);
        V3 p = c;
        p.c[a] += (s ? 1.f : -1.f) * (half + r * y.c[1]);
        p.c[e] += r * y.c[0] * x.c[0];
        p.c[d] += r * y.c[0] * x.c[1];
        PUSH(mem, at, p);
    }
    Hull hull;
    if (!hull_game(mem, at, &hull)) return false;
    *out = mesh_of_tris(mem, hull.at, hull.tris);
    return true;
}

// ---- a body as few convex pieces: cut in two where that saves most, until they lie close
typedef struct { Body body; double over; } Piece;                // `over`: how much more its hull holds than it does
LIST(Piece, Pieces);
static double hull_of(Shop *s, Body b) { Body h = shop_hull(s, b); double v = shop_volume(s, h); shop_drop(s, h); return v; }
static Piece piece_of(Shop *s, Body b) { double h = hull_of(s, b); return (Piece){b, h - shop_volume(s, b)}; }
typedef struct { uint32_t k; double x; } Try;
LIST(Try, Tries);
typedef struct { Shop *shop; Body b; const Tries *all; Reals sum; } Trying;
static D3 axis_of(uint32_t k) { return d3(k == 0, k == 1, k == 2); }
static void tried(void *of, size_t from, size_t to) {
    Trying *t = of;
    for (size_t i = from; i < to; i++) {
        Body half[2];
        shop_split(t->shop, t->b, axis_of(AT(*t->all, i).k), AT(*t->all, i).x, half);
        bool none = shop_empty(t->shop, half[0]) || shop_empty(t->shop, half[1]);
        if (none) AT(t->sum, i) = NAN; else { double a = hull_of(t->shop, half[0]); AT(t->sum, i) = a + hull_of(t->shop, half[1]); }
        shop_drop(t->shop, half[0]); shop_drop(t->shop, half[1]);
    }
}
/// Where to cut: at its corners, and evenly.
static Tries tries_of(Mem *mem, Shop *shop, Body b) {
    D3 lo, hi;
    Tries out = {0};
    shop_box(shop, b, &lo, &hi);
    V3s own = shop_points(shop, mem, b);
    for (uint32_t k = 0; k < 3; k++) {
        double l = lo.c[k], h = hi.c[k];
        Keyeds order = {0}, spare = {0};
        Reals at = {0};
        for (size_t i = 0; i < own.n; i++) { double x = (double)AT(own, i).c[k]; if (x > l + (h - l) * 0.04 && x < h - (h - l) * 0.04) PUSH(mem, order, (Keyed){rising(x), (uint32_t)i}); }
        sort_keyed(mem, &order, &spare, 1);
        for (size_t i = 0; i < order.n; i++) { double x = (double)AT(own, AT(order, i).v).c[k]; if (!at.n || !(fabs(x - AT(at, at.n - 1)) < (h - l) * 0.05)) PUSH(mem, at, x); }
        for (size_t i = 0, step = upper_n(at.n / 9, 1); i < at.n; i += step) PUSH(mem, out, (Try){k, AT(at, i)});
        for (int i = 1; i < 6; i++) PUSH(mem, out, (Try){k, l + (h - l) * (double)i / 6.});
    }
    return out;
}
/// The body to cut, made whole where it is open: a trunk whose boughs were left out is where they were.
static bool to_cut(Mem *mem, Shop *shop, const Mesh *m, unsigned threads, Body *out) {
    Mesh light, whole_, thin;
    const Mesh *of = m;
    if (faces_of(m) > 1500 && !solid_fewer(mem, m, 1500, 0.f, &light)) of = &light;
    if (!shop_body(shop, of, false, "it", out)) return true;
    return !mended(mem, m, 0., 0., true, threads, &whole_) && !solid_fewer(mem, &whole_, 1500, 0.f, &thin) && !shop_body(shop, &thin, false, "it", out);
}
static Meshes cut_up(Mem *mem, Mem *own, Shop *shop, const Mesh *m, size_t most_, unsigned threads) {
    Meshes out = {0};
    Body body;
    if (!to_cut(own, shop, m, threads, &body)) return out;
    double all = hull_of(shop, body);
    Bodies apart_ = shop_apart(shop, own, body);
    Pieces parts = {0}, first = {0};
    Keyeds order = {0}, spare = {0};
    // Copies of small parts add nothing a body would feel.
    for (size_t i = 0; i < apart_.n; i++) { Piece p = piece_of(shop, AT(apart_, i)); double h = hull_of(shop, p.body); if (!(h > all * 1e-4)) continue; PUSH(own, order, (Keyed){~rising(h), (uint32_t)first.n}); PUSH(own, first, p); }
    sort_keyed(own, &order, &spare, 1);
    for (size_t i = 0; i < order.n && i < most_; i++) PUSH(own, parts, AT(first, AT(order, i).v));
    while (parts.n && parts.n < most_) {
        size_t i = 0;
        for (size_t j = 1; j < parts.n; j++) if (rising(AT(parts, j).over) >= rising(AT(parts, i).over)) i = j;
        if (AT(parts, i).over < all * 0.012) break;
        Body b = AT(parts, i).body, half[2];
        Tries tries = tries_of(own, shop, b);
        Trying t = {.shop = shop, .b = b, .all = &tries};
        SIZED(own, t.sum, tries.n);
        share(tries.n, 1, threads, tried, &t);
        size_t best = SIZE_MAX;
        for (size_t j = 0; j < tries.n; j++) {
            if (isnan(AT(t.sum, j))) continue;
            if (best == SIZE_MAX) { best = j; continue; }
            uint64_t a = rising(AT(t.sum, j)), c = rising(AT(t.sum, best));
            const Try *x = &AT(tries, j), *y = &AT(tries, best);
            if (a < c || (a == c && (x->k < y->k || (x->k == y->k && rising(x->x) < rising(y->x))))) best = j;
        }
        if (best == SIZE_MAX) break;
        shop_split(shop, b, axis_of(AT(tries, best).k), AT(tries, best).x, half);
        for (size_t j = i; j + 1 < parts.n; j++) { Piece p = AT(parts, j + 1); AT(parts, j) = p; }
        parts.n--;
        for (int j = 0; j < 2; j++) PUSH(own, parts, piece_of(shop, half[j]));
    }
    for (size_t i = 0; i < parts.n; i++) { Hull h; if (hull_game(own, shop_points(shop, own, AT(parts, i).body), &h)) PUSH(mem, out, mesh_of_tris(mem, h.at, h.tris)); }
    return out;
}
Meshes order_convex(Mem *mem, const Mesh *m, size_t most_, unsigned threads) {
    Mem own;
    mem_open(&own);
    Shop *shop = shop_open(&own, threads);
    Meshes out = cut_up(mem, &own, shop, m, most_, threads);
    shop_close(shop);
    mem_close(&own);
    if (out.n) return out;
    size_t n;
    Mesh *all = hull_pieces(mem, m, threads, &n);
    for (size_t i = 0; i < n; i++) PUSH(mem, out, all[i]);
    return out;
}
