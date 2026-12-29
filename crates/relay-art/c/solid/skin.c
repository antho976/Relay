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

/// Every triangle split in four until none has an edge longer than `edge`.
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
static Mesh in_four(Mem *mem, const Mesh *t, unsigned threads) {
    Mem own;
    mem_open(&own);
    EdgeMap e = edges_of(&own, t, threads);
    uint32_t h = (uint32_t)t->at.n;
    size_t n = faces_of(t);
    V3s at = {0};
    Tris tris = {0};
    V2s u = {0};
    Ids of = {0};
    SIZED(&own, at, h + e.ends.n);
    copy(at.p, t->at.p, h * sizeof *at.p);
    for (size_t i = 0; i < e.ends.n; i++) { Edge v = AT(e.ends, i); AT(at, h + i) = lerp(AT(t->at, v.v[0]), AT(t->at, v.v[1]), 0.5f); }
    const V2s *uv = v2s(t, "uv");
    if (!uv) give_up("a plain mesh without its picture");
    for (size_t f = 0; f < n; f++) {
        Tri v = tri_at(t, f), m;
        V2 c[3], d[3];
        for (size_t k = 0; k < 3; k++) { m.v[k] = h + AT(e.corner_edge, f * 3 + k); c[k] = AT(*uv, f * 3 + k); }
        for (int k = 0; k < 3; k++) d[k] = half(c[k], c[(k + 1) % 3]);
        Tri a[4] = {{{v.v[0], m.v[0], m.v[2]}}, {{m.v[0], v.v[1], m.v[1]}}, {{m.v[2], m.v[1], v.v[2]}}, m};
        V2 b[4][3] = {{c[0], d[0], d[2]}, {d[0], c[1], d[1]}, {d[2], d[1], c[2]}, {d[0], d[1], d[2]}};
        for (int q = 0; q < 4; q++) {
            PUSH(&own, tris, a[q]);
            for (int k = 0; k < 3; k++) PUSH(&own, u, b[q][k]);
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
/// Edges longer than `edge` alone are split, each into as many pieces as it takes and the same for both its faces, so that what is long and thin gets short
/// pieces and what is small stays. What is cut across a wide face can be too long still: again, then.
static Mesh in_some(Mem *mem, const Mesh *t, float edge, unsigned threads) {
    enum { MOST = 32 };
    Mem own;
    mem_open(&own);
    EdgeMap e = edges_of(&own, t, threads);
    V3s at = {0};
    Ids first = {0}, pieces = {0}, of = {0};
    Tris tris = {0};
    V2s u = {0};
    for (size_t i = 0; i < t->at.n; i++) PUSH(&own, at, t->at.p[i]);
    for (size_t i = 0; i < e.ends.n; i++) {
        const Edge v = AT(e.ends, i);
        const V3 a = AT(t->at, v.v[0]), b = AT(t->at, v.v[1]);
        const float l = len(sub(a, b));
        uint32_t n = !(l > edge) ? 1 : l > edge * (float)MOST ? MOST : (uint32_t)ceilf(l / edge);
        // Far out two places can lie next to each other with none between them: such an edge stays as long as it is.
        for (uint32_t k = 1, was = n; k <= was && n > 1; k++) {
            const V3 x = lerp(a, b, (float)(k - 1) / (float)was), y = lerp(a, b, (float)k / (float)was);
            if (!memcmp(&x, &y, sizeof x)) n = 1;
        }
        PUSH(&own, pieces, n);
        PUSH(&own, first, (uint32_t)at.n);
        for (uint32_t k = 1; k < n; k++) PUSH(&own, at, lerp(a, b, (float)k / (float)n));
    }
    const V2s *uv = v2s(t, "uv");
    if (!uv) give_up("a plain mesh without its picture");
    for (size_t f = 0; f < faces_of(t); f++) {
        // The places round it, each with the sides it lies on: a bit for each.
        struct { uint32_t p; V2 u; unsigned on; } r[3 * MOST];
        size_t n = 0;
        for (size_t k = 0; k < 3; k++) {
            const size_t c = f * 3 + k, i = AT(e.corner_edge, c);
            const uint32_t many = AT(pieces, i), from = AT(t->corners, c);
            const bool along = AT(e.ends, i).v[0] == from;
            const V2 a = AT(*uv, c), b = AT(*uv, f * 3 + (k + 1) % 3);
            for (uint32_t j = 0; j < many; j++, n++) {
                const float s = (float)j / (float)many;
                r[n].p = !j ? from : AT(first, i) + (along ? j : many - j) - 1;
                r[n].u = (V2){{a.c[0] + (b.c[0] - a.c[0]) * s, a.c[1] + (b.c[1] - a.c[1]) * s}};
                r[n].on = 1u << k | (j ? 0u : 1u << (k + 2) % 3);
            }
        }
        while (n > 2) {
            // The corner whose cutting off leaves the shortest line, never one along a side: that would be a face of no width.
            size_t best = n > 3 ? n : 0;
            float least_ = 0.f;
            for (size_t i = 0; n > 3 && i < n; i++) {
                const size_t b = (i + n - 1) % n, a = (i + 1) % n;
                if (r[b].on & r[a].on) continue;
                const float l = len(sub(AT(at, r[b].p), AT(at, r[a].p)));
                if (best == n || l < least_) { best = i; least_ = l; }
            }
            if (best == n) give_up("a split face with nothing to cut off");
            const size_t b = (best + n - 1) % n, a = (best + 1) % n;
            PUSH(&own, tris, ((Tri){{r[b].p, r[best].p, r[a].p}}));
            PUSH(&own, u, r[b].u); PUSH(&own, u, r[best].u); PUSH(&own, u, r[a].u);
            PUSH(&own, of, (uint32_t)f);
            for (size_t i = best; i + 1 < n; i++) r[i] = r[i + 1];
            n--;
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
    enum { MANY = 500000 };
    Mem rooms[2];                               // what it was, and what it becomes
    int now = 0;
    mem_open(&rooms[0]);
    Mesh t = solid_plain(&rooms[0], m, threads);
    Why bad = NULL;
    // In four each time while that is not too many; a tall thin face of a turned thing would be thousands, and has only its long edges split.
    size_t whole = faces_of(&t);
    float l = longest(&t);
    while (whole <= MANY && !(l <= edge)) { whole *= 4; l /= 2.f; }
    const bool some = !(l <= edge);
    while (!(longest(&t) <= edge)) {
        const size_t had = faces_of(&t);
        if (had > MANY || (some && had == whole)) { bad = solid_why(mem, "dense(%s) makes over two million triangles; use a longer edge", solid_real32(mem, edge)); break; }
        mem_open(&rooms[1 - now]);
        t = some ? in_some(&rooms[1 - now], &t, edge, threads) : in_four(&rooms[1 - now], &t, threads);
        mem_close(&rooms[now]);
        now = 1 - now;
        whole = had;                            // what no splitting changes any more never gets there
    }
    if (!bad) *out = mesh_copy(mem, &t);
    mem_close(&rooms[now]);
    return bad;
}
