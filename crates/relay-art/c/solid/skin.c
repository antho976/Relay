// A surface given a thickness, rounded, or cut finer. From src/solid.rs.
#include "solid/in.h"

static V3 normal_of(const Mesh *m, size_t f) { return unit(face_way(m, f)); }

/// An open sheet made `t` thick, inward from its faces (outward when below 0), its rim walled; a closed body made hollow.
Mesh solid_thickened(Mem *mem, const Mesh *from, float t, unsigned threads) {
    Mem own;
    mem_open(&own);
    Mesh m = mesh_weld(&own, from, 1e-6f, threads);
    EdgeMap e = edges_of(&own, &m, threads);
    V3s n = solid_normals(&own, &m), at = {0};
    size_t many = faces_of(&m);
    uint32_t count = (uint32_t)m.at.n;
    if (m.at.n >= UINT32_MAX / 2) give_up("a mesh too large to be given a thickness");
    // How far along the point's normal its faces' planes move by `t`: more at an edge.
    Floats far = {0};
    SIZED(&own, far, m.at.n);
    FILL(far, 1.f);
    for (size_t f = 0; f < many; f++) {
        V3 d = normal_of(&m, f);
        for (size_t c = AT(m.from, f); c < AT(m.from, f + 1); c++) { uint32_t v = AT(m.corners, c); AT(far, v) = leastf(AT(far, v), mostf(dot(d, AT(n, v)), 0.3f)); }
    }
    SIZED(&own, at, m.at.n * 2);
    for (size_t v = 0; v < m.at.n; v++) { at.p[v] = m.at.p[v]; AT(at, v + count) = sub(m.at.p[v], mul(n.p[v], t / far.p[v])); }
    const V2s *uv = v2s(&m, "uv");
    const Floats *worn = f32s(&m, "wear");
    V2s u = {0};
    Floats wear = {0}, inner = {0};
    Ids faces = {0}, corners = {0};
    PUSH(&own, faces, 0);
#define UV(c) (uv ? AT(*uv, c) : (V2){{0.f, 0.f}})
    for (size_t f = 0; f < many; f++) {
        size_t a = AT(m.from, f), b = AT(m.from, f + 1);
        for (size_t c = a; c < b; c++) { PUSH(&own, corners, AT(m.corners, c)); PUSH(&own, u, UV(c)); }
        PUSH(&own, faces, (uint32_t)corners.n);
        for (size_t c = b; c-- > a;) { PUSH(&own, corners, AT(m.corners, c) + count); PUSH(&own, u, UV(c)); }
        PUSH(&own, faces, (uint32_t)corners.n);
        PUSH(&own, wear, worn ? AT(*worn, f) : 0.f); PUSH(&own, wear, 0.f);
        PUSH(&own, inner, 0.f); PUSH(&own, inner, 1.f);
    }
    for (size_t i = 0; i < e.ends.n; i++) {
        if (edge_kind(&e, &m, i) != EDGE_OPEN) continue;
        size_t c = AT(e.corners, AT(e.start, i)), f = AT(e.corner_face, c), d = c + 1 == AT(m.from, f + 1) ? AT(m.from, f) : c + 1;
        uint32_t a = AT(m.corners, c), b = AT(m.corners, d), v[4] = {b, a, a + count, b + count};
        size_t w[4] = {d, c, c, d};
        for (int k = 0; k < 4; k++) { PUSH(&own, corners, v[k]); PUSH(&own, u, UV(w[k])); }
        PUSH(&own, faces, (uint32_t)corners.n);
        PUSH(&own, wear, 0.f);
        PUSH(&own, inner, 1.f);
    }
#undef UV
    Mesh o = mesh_of_faces(mem, at, faces, corners);
    // The Rust turns the faces over and then lays the UVs in the order they had before; so do we.
    if (t < 0.f) mesh_flip(mem, &o);
    set_v2(mem, &o, "uv", BY_CORNER, u);
    set_f32(mem, &o, "wear", BY_FACE, wear);
    set_f32(mem, &o, "inner", BY_FACE, inner);
    mem_close(&own);
    return o;
}

/// One Catmull-Clark step; edges sharper than `sharp` degrees, and rims, stay lines.
Mesh solid_rounded(Mem *mem, const Mesh *m, double sharp, unsigned threads) {
    Mem own;
    mem_open(&own);
    EdgeMap e = edges_of(&own, m, threads);
    size_t n = m->at.n, many = faces_of(m), edges = e.ends.n;
    if (n + edges + many >= UINT32_MAX || m->corners.n >= UINT32_MAX / 8) give_up("a mesh too large to be rounded");
    V3s at = {0};                                                   // the points, the edges' middles, the faces' middles
    SIZED(&own, at, n + edges + many);
    for (size_t f = 0; f < many; f++) {
        V3 s = v3(0.f, 0.f, 0.f);
        size_t a = AT(m->from, f), b = AT(m->from, f + 1);
        for (size_t c = a; c < b; c++) s = add(s, corner_at(m, c));
        AT(at, n + edges + f) = mul(s, 1.f / (float)(b - a));
    }
    float least_ = cosf((float)turned_deg64(sharp));
    Flags hard = flags(&own, edges);
    for (size_t i = 0; i < edges; i++) {
        uint32_t two_[2];
        bool pair = edge_twins(&e, i, two_);
        Edge v = AT(e.ends, i);
        AT(hard, i) = edge_kind(&e, m, i) != EDGE_WHOLE || (pair && sharp < 180. && dot(normal_of(m, two_[0]), normal_of(m, two_[1])) < least_);
        V3 l = lerp(AT(m->at, v.v[0]), AT(m->at, v.v[1]), 0.5f);
        AT(at, n + i) = pair && !AT(hard, i) ? lerp(l, lerp(AT(at, n + edges + two_[0]), AT(at, n + edges + two_[1]), 0.5f), 0.5f) : l;
    }
    typedef struct { V3 faces, ends, spokes; float count, many; uint32_t hard; } Round;
    LIST(Round, Rounds);
    Rounds round = {0};
    SIZED(&own, round, n);
    if (n) memset(round.p, 0, n * sizeof *round.p);
    for (size_t f = 0; f < many; f++) for (size_t c = AT(m->from, f); c < AT(m->from, f + 1); c++) {
        Round *r = &AT(round, AT(m->corners, c));
        r->faces = add(r->faces, AT(at, n + edges + f));
        r->count += 1.f;
    }
    for (size_t i = 0; i < edges; i++) {
        Edge v = AT(e.ends, i);
        for (int k = 0; k < 2; k++) {
            Round *r = &AT(round, v.v[k]);
            r->spokes = add(r->spokes, lerp(AT(m->at, v.v[0]), AT(m->at, v.v[1]), 0.5f));
            r->many += 1.f;
            if (AT(hard, i)) { r->ends = add(r->ends, AT(m->at, v.v[1 - k])); r->hard++; }
        }
    }
    for (size_t v = 0; v < n; v++) {
        const Round *r = &AT(round, v);
        V3 p = m->at.p[v];
        float k = r->count;
        if (r->hard < 2 && k > 0.f) at.p[v] = mul(add(add(mul(r->faces, 1.f / k), mul(mul(r->spokes, 1.f / mostf(r->many, 1.f)), 2.f)), mul(p, k - 3.f)), 1.f / k);
        else at.p[v] = r->hard == 2 ? add(mul(p, 0.75f), mul(r->ends, 0.125f)) : p;
    }
    const V2s *uv = v2s(m, "uv");
    V2s u = {0};
    Ids from = {0}, corners = {0}, of = {0};
    PUSH(&own, from, 0);
    for (size_t f = 0; f < many; f++) {
        size_t a = AT(m->from, f), k = AT(m->from, f + 1) - a;
        V2 c = {{0.f, 0.f}};
        for (size_t i = 0; i < k; i++) { V2 x = uv ? AT(*uv, a + i) : (V2){{0.f, 0.f}}; c = (V2){{c.c[0] + x.c[0] / (float)k, c.c[1] + x.c[1] / (float)k}}; }
        for (size_t i = 0; i < k; i++) {
            size_t here = a + i, before = a + (i + k - 1) % k, after = a + (i + 1) % k;
            uint32_t q[4] = {AT(m->corners, here), (uint32_t)n + AT(e.corner_edge, here), (uint32_t)(n + edges + f), (uint32_t)n + AT(e.corner_edge, before)};
            V2 x = uv ? AT(*uv, here) : c, y = uv ? AT(*uv, after) : c, z = uv ? AT(*uv, before) : c;
            V2 w[4] = {x, {{(x.c[0] + y.c[0]) / 2.f, (x.c[1] + y.c[1]) / 2.f}}, c, {{(z.c[0] + x.c[0]) / 2.f, (z.c[1] + x.c[1]) / 2.f}}};
            for (int j = 0; j < 4; j++) { PUSH(&own, corners, q[j]); PUSH(&own, u, w[j]); }
            PUSH(&own, from, (uint32_t)corners.n);
            PUSH(&own, of, (uint32_t)f);
        }
    }
    Mesh o = mesh_of_faces(mem, at, from, corners);
    set_v2(mem, &o, "uv", BY_CORNER, u);
    static const char *const KEEP[] = {"wear", "inner"};
    for (int k = 0; k < 2; k++) {
        const Layer *l = mesh_layer(m, KEEP[k]);
        if (!l) continue;
        Data d = data_pick(&own, &l->data, of);
        if (!mesh_set(mem, &o, KEEP[k], BY_FACE, &d)) give_up("a layer that does not fit its mesh");
    }
    mem_close(&own);
    return o;
}

/// How long the longest edge is.
static float longest(const Mesh *t) {
    float most_ = 0.f;
    for (size_t f = 0; f < faces_of(t); f++) {
        Tri3 p = tri3_at(t, f);
        float l = 0.f;
        for (int k = 0; k < 3; k++) l = mostf(l, len(sub(p.p[k], p.p[(k + 1) % 3])));
        most_ = mostf(most_, l);
    }
    return most_;
}
static V2 half(V2 a, V2 b) { return (V2){{(a.c[0] + b.c[0]) / 2.f, (a.c[1] + b.c[1]) / 2.f}}; }
/// Edges longer than `edge` split in the middle, and their triangles with them: in four, three or two, so nothing opens. Short ones stay, or a thin
/// bevel would be split as often as the board it goes round; and of a long thin triangle only the longest goes at first, or its width
/// is split fine long before its length is.
static Mesh split(Mem *mem, const Mesh *t, float edge, unsigned threads) {
    Mem own;
    mem_open(&own);
    EdgeMap e = edges_of(&own, t, threads);
    size_t n = faces_of(t);
    V3s at = {0};
    Tris tris = {0};
    V2s u = {0};
    Ids of = {0}, mid = {0};
    for (size_t i = 0; i < t->at.n; i++) PUSH(&own, at, t->at.p[i]);
    SIZED(&own, mid, e.ends.n);
    FILL(mid, 0);
    for (size_t f = 0; f < n; f++) {
        const Tri3 p = tri3_at(t, f);
        float l[3];
        for (size_t k = 0; k < 3; k++) l[k] = len(sub(p.p[k], p.p[(k + 1) % 3]));
        const size_t most_ = l[0] >= l[1] && l[0] >= l[2] ? 0 : l[1] >= l[2] ? 1 : 2;
        const bool thin = l[most_] > 1.5f * leastf(l[0], leastf(l[1], l[2]));
        for (size_t k = 0; k < 3; k++) if (!(l[k] <= edge) && (!thin || k == most_)) AT(mid, AT(e.corner_edge, f * 3 + k)) = 1;
    }
    for (size_t i = 0; i < e.ends.n; i++) {
        const Edge v = AT(e.ends, i);
        const bool cut = mid.p[i];
        mid.p[i] = cut ? (uint32_t)at.n : UINT32_MAX;
        if (cut) PUSH(&own, at, lerp(AT(t->at, v.v[0]), AT(t->at, v.v[1]), 0.5f));
    }
    const V2s *uv = v2s(t, "uv");
    if (!uv) give_up("a plain mesh without its picture");
    for (size_t f = 0; f < n; f++) {
        const Tri v = tri_at(t, f);
        uint32_t m[3], q[4][3];                 // corners 0 to 2, and 3 to 5: the middle of the edge from corner 0, 1, 2
        V2 c[6];
        size_t cut = 0, many = 0;
        for (size_t k = 0; k < 3; k++) { m[k] = AT(mid, AT(e.corner_edge, f * 3 + k)); c[k] = AT(*uv, f * 3 + k); cut += m[k] != UINT32_MAX; }
        for (size_t k = 0; k < 3; k++) c[3 + k] = half(c[k], c[(k + 1) % 3]);
        const uint32_t is[6] = {v.v[0], v.v[1], v.v[2], m[0], m[1], m[2]};
#define TO(A, B, C) do { q[many][0] = (uint32_t)(A); q[many][1] = (uint32_t)(B); q[many++][2] = (uint32_t)(C); } while (0)
        if (cut == 3) { TO(0, 3, 5); TO(3, 1, 4); TO(5, 4, 2); TO(3, 4, 5); }
        else if (cut == 2) {
            // Corner `x` lies between the two; of the four sided rest the shorter way across is taken.
            const size_t x = m[0] == UINT32_MAX ? 2 : m[1] == UINT32_MAX ? 0 : 1, y = (x + 1) % 3, z = (x + 2) % 3;
            TO(x, 3 + x, 3 + z);
            if (len(sub(AT(at, is[3 + x]), AT(at, is[z]))) <= len(sub(AT(at, is[3 + z]), AT(at, is[y])))) { TO(3 + x, y, z); TO(3 + x, z, 3 + z); }
            else { TO(3 + x, y, 3 + z); TO(y, z, 3 + z); }
        } else if (cut == 1) {
            const size_t x = m[0] != UINT32_MAX ? 0 : m[1] != UINT32_MAX ? 1 : 2, y = (x + 1) % 3, z = (x + 2) % 3;
            TO(x, 3 + x, z); TO(3 + x, y, z);
        } else TO(0, 1, 2);
#undef TO
        for (size_t k = 0; k < many; k++) {
            PUSH(&own, tris, ((Tri){{is[q[k][0]], is[q[k][1]], is[q[k][2]]}}));
            for (int j = 0; j < 3; j++) PUSH(&own, u, c[q[k][j]]);
            PUSH(&own, of, (uint32_t)f);
        }
    }
    Mesh o = mesh_of_tris(mem, at, tris);
    set_v2(mem, &o, "uv", BY_CORNER, u);
    static const char *const KEEP[] = {"wear", "inner"};
    for (int k = 0; k < 2; k++) {
        const Layer *l = mesh_layer(t, KEEP[k]);
        if (!l) give_up("a plain mesh without what it wears");
        Data d = data_pick(&own, &l->data, of);
        if (!mesh_set(mem, &o, KEEP[k], BY_FACE, &d)) give_up("a layer that does not fit its mesh");
    }
    mem_close(&own);
    return o;
}
Why solid_densed(Mem *mem, const Mesh *m, float edge, unsigned threads, Mesh *out) {
    Mem rooms[2];                               // what it was, and what it becomes
    int now = 0;
    mem_open(&rooms[0]);
    Mesh t = solid_plain(&rooms[0], m, threads);
    Why bad = NULL;
    while (!(longest(&t) <= edge)) {
        if (faces_of(&t) > 500000) { bad = solid_why(mem, "dense(%s) makes over two million triangles: a longer edge, or .remesh(%s), which makes even ones: thin ones that meet in a point, as in the middle of a lathe or a cylinder, are split over and over", solid_real32(mem, edge), solid_real32(mem, edge)); break; }
        mem_open(&rooms[1 - now]);
        t = split(&rooms[1 - now], &t, edge, threads);
        mem_close(&rooms[now]);
        now = 1 - now;
    }
    if (!bad) *out = mesh_copy(mem, &t);
    mem_close(&rooms[now]);
    return bad;
}
