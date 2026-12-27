// Triangles put together corner by corner, and those of no width put right: `Skin`, `Dice` and `turned` of src/model/mod.rs.
#include "model/in.h"

uint32_t skin_point(Mem *mem, Skin *k, V3 p) { PUSH(mem, k->p, p); return (uint32_t)k->p.n - 1; }
static void wind_to(Mem *mem, Skin *k, size_t n) { while (k->wind.n < n) PUSH(mem, k->wind, 0.f); k->wind.n = n; }
uint32_t skin_blown(Mem *mem, Skin *k, V3 p, float wind) { wind_to(mem, k, k->p.n); PUSH(mem, k->wind, wind); return skin_point(mem, k, p); }
void skin_tri(Mem *mem, Skin *k, const uint32_t v[3], const V2 uv[3]) {
    PUSH(mem, k->tris, (Tri){{v[0], v[1], v[2]}});
    for (int c = 0; c < 3; c++) PUSH(mem, k->uv, uv[c]);
    PUSH(mem, k->wear, 0.f);
    PUSH(mem, k->softs, k->hard ? -1.f : k->soft ? 1.f : 0.f);
}
void skin_quad(Mem *mem, Skin *k, const uint32_t v[4], const V2 uv[4]) {
    skin_tri(mem, k, (uint32_t[]){v[0], v[1], v[2]}, (V2[]){uv[0], uv[1], uv[2]});
    skin_tri(mem, k, (uint32_t[]){v[0], v[2], v[3]}, (V2[]){uv[0], uv[2], uv[3]});
}
void skin_rings(Mem *mem, Skin *k, const V3s *rings, size_t many, Floats us, Floats vs, bool closed) {
    uint32_t first = (uint32_t)k->p.n, next = 0;
    size_t n = 0;
    for (size_t i = 0; i < many; i++) { n = upper_n(n, rings[i].n); for (size_t j = 0; j < rings[i].n; j++) skin_point(mem, k, AT(rings[i], j)); }
    uint32_t a = first;
    for (size_t i = 0; i < (closed ? many : many ? many - 1 : 0); i++, a = next) {
        size_t na = rings[i].n, nb = rings[(i + 1) % many].n;
        next = a + (uint32_t)na;
        uint32_t b = i + 1 == many ? first : next;
        if ((na > 1 && na < n) || (nb > 1 && nb < n) || (na < 1 && nb > 1) || (nb < 1 && na > 1)) give_up("rings of different lengths");
        float ua = AT(us, i), ub = AT(us, lower_n(i + 1, us.n - 1));
        for (size_t j_ = 0; j_ < n; j_++) {
            uint32_t j = (uint32_t)j_, l = (uint32_t)((j_ + 1) % n);
            float va = AT(vs, j_), vb = AT(vs, j_ + 1);
            if (na > 1 && nb > 1) skin_quad(mem, k, (uint32_t[]){a + j, b + j, b + l, a + l}, (V2[]){uv2(ua, va), uv2(ub, va), uv2(ub, vb), uv2(ua, vb)});
            else if (na > 1) skin_tri(mem, k, (uint32_t[]){a + j, b, a + l}, (V2[]){uv2(ua, va), uv2(ub, (va + vb) / 2.f), uv2(ua, vb)});
            else if (nb > 1) skin_tri(mem, k, (uint32_t[]){a, b + j, b + l}, (V2[]){uv2(ua, (va + vb) / 2.f), uv2(ub, va), uv2(ub, vb)});
        }
    }
}
void skin_cap(Mem *mem, Skin *k, V3s ring, D2s flat, bool end) {
    if (ring.n < 3) return;
    if (flat.n > ring.n) give_up("an end with more corners than its ring");
    uint32_t first = (uint32_t)k->p.n;
    for (size_t i = 0; i < ring.n; i++) skin_point(mem, k, AT(ring, i));
    D3s at = {0};
    for (size_t i = 0; i < flat.n; i++) PUSH(mem, at, d3(AT(flat, i).c[0], AT(flat, i).c[1], 0.));
    Turns none = {0};
    Tris t = skin_turned(mem, mesh_polygon(mem, flat, (Ids){0}), at, &none);
    for (size_t i = 0; i < t.n; i++) {
        Tri v = AT(t, i);
        D2 a = AT(flat, v.v[0]), b = AT(flat, v.v[1]), c = AT(flat, v.v[2]);
        bool ccw = (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (c.c[0] - a.c[0]) * (b.c[1] - a.c[1]) > 0.;
        if (ccw == end) v = (Tri){{v.v[0], v.v[2], v.v[1]}};
        V2 uv[3];
        uint32_t id[3];
        for (int j = 0; j < 3; j++) { D2 q = AT(flat, v.v[j]); uv[j] = uv2((float)q.c[0], (float)q.c[1]); id[j] = first + v.v[j]; }
        skin_tri(mem, k, id, uv);
    }
}
void skin_copy(Mem *mem, Skin *k, const Skin *of, V3 (*at)(void *to, V3 p), void *to) {
    uint32_t first = (uint32_t)k->p.n;
    if (of->wind.n) {
        wind_to(mem, k, k->p.n);
        for (size_t i = 0; i < of->wind.n; i++) PUSH(mem, k->wind, AT(of->wind, i));
        wind_to(mem, k, k->p.n + of->p.n);
    }
    for (size_t i = 0; i < of->p.n; i++) { V3 p = AT(of->p, i); PUSH(mem, k->p, at ? at(to, p) : p); }
    for (size_t i = 0; i < of->tris.n; i++) { Tri t = AT(of->tris, i); PUSH(mem, k->tris, (Tri){{t.v[0] + first, t.v[1] + first, t.v[2] + first}}); }
    for (size_t i = 0; i < of->uv.n; i++) PUSH(mem, k->uv, AT(of->uv, i));
    for (size_t i = 0; i < of->wear.n; i++) PUSH(mem, k->wear, AT(of->wear, i));
    for (size_t i = 0; i < of->softs.n; i++) PUSH(mem, k->softs, AT(of->softs, i));
}
Mesh skin_mesh(Mem *mem, Skin *k) {
    Mesh m = mesh_of_tris(mem, k->p, k->tris);
    set_v2(mem, &m, "uv", BY_CORNER, k->uv);
    set_f32(mem, &m, "wear", BY_FACE, k->wear);
    bool any = false;
    for (size_t i = 0; i < k->softs.n; i++) any |= AT(k->softs, i) != 0.f;
    if (any) set_f32(mem, &m, "soft", BY_FACE, k->softs);
    if (k->wind.n) { wind_to(mem, k, m.at.n); set_f32(mem, &m, WIND_LAYER, BY_POINT, k->wind); }
    return mesh_weld(mem, &m, 1e-7f, 1);
}

// ---- triangles of no width
static D3 square_of(const D3s *at, const uint32_t v[3]) { D3 a = AT(*at, v[0]); return dcross(dsub(AT(*at, v[1]), a), dsub(AT(*at, v[2]), a)); }
static double side_of(const D3s *at, const Tri *t, int k) { return dlen(dsub(AT(*at, t->v[(k + 1) % 3]), AT(*at, t->v[k]))); }
static bool thin(const D3s *at, const Tri *t) {
    double l = 0.;
    for (int k = 0; k < 3; k++) l = most(l, side_of(at, t, k));
    return dlen(square_of(at, t->v)) < l * l * 1e-4;
}
Tris skin_turned(Mem *mem, Tris t, D3s at, Turns *done) {
    for (int pass = 0; pass < 4; pass++) {
        Ids bad = {0};
        for (size_t i = 0; i < t.n; i++) if (thin(&at, &AT(t, i))) PUSH(mem, bad, (uint32_t)i);
        if (!bad.n) break;
        Seen by;
        seen_open(&by, mem, t.n * 3);
        for (size_t i = 0; i < t.n; i++) for (int k = 0; k < 3; k++) *solid_seen(&by, two(AT(t, i).v[k], AT(t, i).v[(k + 1) % 3])) = (uint32_t)i;
        Flags used = flags(mem, t.n);
        size_t before = done->n;
        for (size_t q = 0; q < bad.n; q++) {
            uint32_t i = AT(bad, q);
            // Its longest side, a to b, with c between them.
            Tri was = AT(t, i);
            int k = 0;
            for (int j = 1; j < 3; j++) if (rising(side_of(&at, &was, j)) >= rising(side_of(&at, &was, k))) k = j;
            uint32_t a = was.v[k], b = was.v[(k + 1) % 3], c = was.v[(k + 2) % 3], j = solid_found(&by, two(b, a)), d = 0;
            if (j == UINT32_MAX || j == i || AT(used, i) || AT(used, j) || thin(&at, &AT(t, j))) continue;
            Tri next = AT(t, j);
            int e = 0;
            while (e < 3 && (next.v[e] == a || next.v[e] == b)) e++;
            if (e == 3) continue;
            d = next.v[e];
            Tri x = {{a, d, c}}, y = {{d, b, c}};
            D3 old = square_of(&at, next.v);
            if (ddot(square_of(&at, x.v), old) <= 0. || ddot(square_of(&at, y.v), old) <= 0.) continue;
            AT(used, i) = AT(used, j) = 1;
            AT(t, i) = x;
            AT(t, j) = y;
            PUSH(mem, *done, (Turn){{i, j}, {x, y}});
        }
        if (done->n == before) break;
    }
    return t;
}
Mesh skin_unslivered(Mem *mem, const Mesh *of) {
    Mesh w = mesh_weld(mem, of, 1e-7f, 1), m = mesh_triangulate(mem, &w);
    Tris old = {0}, t = {0};
    D3s at = {0};
    for (size_t f = 0; f < faces_of(&m); f++) { Tri v = tri_at(&m, f); PUSH(mem, old, v); PUSH(mem, t, v); }
    for (size_t i = 0; i < m.at.n; i++) PUSH(mem, at, wide(AT(m.at, i)));
    Turns done = {0};
    t = skin_turned(mem, t, at, &done);
    if (!done.n) return m;
    V2s *uv = v2s(&m, "uv");
    if (uv) for (size_t d = 0; d < done.n; d++) {
        // What each of its four points had in the two it was.
        Turn u = AT(done, d);
        V2 now[2][3];
        for (int s = 0; s < 2; s++) for (int c = 0; c < 3; c++) {
            now[s][c] = uv2(0.f, 0.f);
            bool found = false;
            for (int o = 1; o >= 0 && !found; o--) for (int k = 0; k < 3 && !found; k++) if (AT(old, u.of[o]).v[k] == u.to[s].v[c]) { now[s][c] = AT(*uv, (size_t)u.of[o] * 3 + (size_t)k); found = true; }
        }
        for (int s = 0; s < 2; s++) { for (size_t c = 0; c < 3; c++) AT(*uv, (size_t)u.of[s] * 3 + c) = now[s][c]; AT(old, u.of[s]) = u.to[s]; }
    }
    for (size_t f = 0; f < t.n; f++) for (size_t k = 0; k < 3; k++) AT(m.corners, f * 3 + k) = AT(t, f).v[k];
    return m;
}

// ---- numbers from a seed
Rolls rolls_new(uint64_t seed, uint64_t k) { return (Rolls){seed * 0xD6E8FEB86659FD93u ^ k * 0x9E3779B97F4A7C15u ^ 0x5851F42Du}; }
double rolls_next(Rolls *r) { r->at += 0x9E3779B97F4A7C15u; return (double)(stirred(r->at) >> 11) / 9007199254740992.; }
double rolls_from(Rolls *r, double a, double b) { return a + (b - a) * rolls_next(r); }
double rolls_about(Rolls *r, double a, double by) { return a * (1. + by * (2. * rolls_next(r) - 1.)); }
size_t rolls_below(Rolls *r, size_t n) { return lower_n(place(rolls_next(r) * (double)n), n ? n - 1 : 0); }
size_t rolls_pick(Rolls *r, Reals sums) {
    double x = rolls_next(r) * (sums.n ? AT(sums, sums.n - 1) : 0.);
    size_t lo = 0, hi = sums.n;
    while (lo < hi) { size_t mid = lo + (hi - lo) / 2; if (AT(sums, mid) < x) lo = mid + 1; else hi = mid; }
    return lower_n(lo, sums.n ? sums.n - 1 : 0);
}
