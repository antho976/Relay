// The edge of mail: a row of rings hung in the last one, for what is woven of rings is never cut along a line. src/rig/rings.rs in C.
#include <ctype.h>
#include "over/in.h"

/// From the middle of a ring to that of its wire, half the wire, how far the next one is, and how much each leans over it: as the fine tile of
/// mail has them (tex::grain).
#define BIG 0.00385f
#define WIRE 0.0008f
#define PITCH 0.0072f
#define LEAN_COS 0x1.cac764p-1f                              // of 0.46
#define LEAN_SIN 0x1.c69a56p-2f
enum { MANY_RINGS = 4000, ROUND = 9 };                       // more hems than a body has

static bool has_word(Text t, const char *low) {
    size_t n = strlen(low);
    for (size_t i = 0; i + n <= t.n; i++) {
        size_t k = 0;
        while (k < n && tolower((unsigned char)t.p[i + k]) == low[k]) k++;
        if (k == n) return true;
    }
    return false;
}
bool over_mail(const RGarment *c, size_t plates) { return c->rings.is ? c->rings.v : plates <= 8 && (has_word(c->mat, "mail") || has_word(c->mat, "chain")); }

typedef struct { V3 down, away; } Hemway;
LIST(Hemway, Hemways);
bool over_rings(Mem *m, const Mesh *mesh, float out, Mesh *rings) {
    Tris tris = dress_tris(m, mesh);
    size_t points = mesh->at.n;
    // The turned side of a hem looks away from the sheet, and its third point is on the sheet's own edge.
    Book third = book_of(m, tris.n * 3);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) *book_at(&third, way_key(tris.p[t].v[k], tris.p[t].v[(k + 1) % 3])) = (uint32_t)t;
    Edges edges = dress_hems(m, tris);
    Ids next = {0};
    SIZED(m, next, points);
    FILL(next, NO_POINT);
    Hemways ways = {0};
    ZEROES(m, ways, points);
    for (size_t e = 0; e < edges.n; e++) {
        uint32_t a = edges.p[e].v[0], b = edges.p[e].v[1], c = NO_POINT;
        if (AT(next, a) == NO_POINT) next.p[a] = b;
        Tri t = AT(tris, book_has(&third, way_key(a, b)));
        Tri3 at = tri_at(mesh->at, t);
        V3 down = unit(side_out(&at));
        for (int k = 2; k >= 0; k--) if (t.v[k] != a && t.v[k] != b) c = t.v[k];
        if (c == NO_POINT) return false;
        V3 p = AT(mesh->at, a), away = unit(cross(down, unit(sub(AT(mesh->at, b), p))));
        if (dot(away, sub(AT(mesh->at, c), p)) < 0.f) away = mul(away, -1.f);
        for (int k = 0; k < 2; k++) { Hemway *w = &AT(ways, edges.p[e].v[k]); w->down = add(w->down, down); w->away = add(w->away, away); }
    }
    Flags seen = {0};
    ZEROES(m, seen, points);
    V3s pos = {0};
    Tris faces = {0};
    Ids l = {0};
    Floats far = {0};
    for (size_t e = 0; e < edges.n; e++) {
        uint32_t first = edges.p[e].v[0];
        if (AT(seen, first)) continue;
        l.n = far.n = 0;
        PUSH(m, l, first);
        seen.p[first] = 1;
        uint32_t n_;
        while ((n_ = AT(next, l.p[l.n - 1])) != NO_POINT && !AT(seen, n_)) { seen.p[n_] = 1; PUSH(m, l, n_); }
        if (n_ == first && l.n > 2) PUSH(m, l, first);
        float s_ = 0.f;
        PUSH(m, far, 0.f);
        for (size_t i = 1; i < l.n; i++) { s_ += len(sub(AT(mesh->at, l.p[i]), AT(mesh->at, l.p[i - 1]))); PUSH(m, far, s_); }
        float long_ = far.p[far.n - 1];
        size_t n = place((double)roundf(long_ / PITCH));
        if (n < 3) continue;
        if (pos.n / 27 + n > MANY_RINGS) return false;
        for (size_t i = 0, k = 1; i < n; i++) {
            float x = long_ * ((float)i + 0.5f) / (float)n;
            while (k + 1 < l.n && far.p[k] <= x) k++;
            float s = (x - far.p[k - 1]) / mostf(far.p[k] - far.p[k - 1], 1e-9f);
            uint32_t a = AT(l, k - 1), b = AT(l, k);
            V3 down = unit(lerp(unit(ways.p[a].down), unit(ways.p[b].down), s)), away = unit(lerp(unit(ways.p[a].away), unit(ways.p[b].away), s)), side = unit(cross(down, away));
            // On the sheet's outer face, its upper half over the last row and its lower half free.
            V3 at = add(lerp(mesh->at.p[a], mesh->at.p[b], s), add(mul(away, out * 0.9f + WIRE * 0.6f), mul(down, BIG * 0.35f)));
            V3 u = add(mul(side, LEAN_COS), mul(away, LEAN_SIN)), w = cross(u, down);
            uint32_t from = (uint32_t)pos.n;
            for (int q = 0; q < ROUND; q++) {
                float a_ = (float)q / (float)ROUND * (float)TAU;
                V3 o = add(mul(u, cosf(a_)), mul(down, sinf(a_)));
                for (int r = 0; r < 3; r++) { float b_ = (float)r / 3.f * (float)TAU; PUSH(m, pos, add(at, add(mul(o, BIG + WIRE * 1.2f * cosf(b_)), mul(w, WIRE * 1.2f * sinf(b_))))); }
            }
            #define V(q, e) (from + (uint32_t)((q) % ROUND) * 3 + (uint32_t)((e) % 3))
            for (int q = 0; q < ROUND; q++) for (int r = 0; r < 3; r++) {
                PUSH(m, faces, (Tri){{V(q, r), V(q + 1, r), V(q + 1, r + 1)}});
                PUSH(m, faces, (Tri){{V(q, r), V(q + 1, r + 1), V(q, r + 1)}});
            }
        }
    }
    if (!faces.n) return false;
    // Wound to look out of the wire.
    Tri3 one = tri_at(pos, faces.p[0]);
    V3 wire = v3(0.f, 0.f, 0.f), mid = wire;
    for (int i = 0; i < 6; i++) wire = add(wire, pos.p[i]);
    for (int k = 0; k < 3; k++) mid = add(mid, one.p[k]);
    Mesh was = mesh_of_tris(m, pos, faces);
    if (dot(unit(face_way(&was, 0)), sub(mul(mid, 1.f / 3.f), mul(wire, 1.f / 6.f))) < 0.f) { for (size_t t = 0; t < faces.n; t++) { uint32_t x = faces.p[t].v[1]; faces.p[t].v[1] = faces.p[t].v[2]; faces.p[t].v[2] = x; } was = mesh_of_tris(m, pos, faces); }
    Data soft = {.kind = OF_F32}, edge = {.kind = OF_F32};
    soft.f32 = edge.f32 = (Floats){0};
    SIZED(m, soft.f32, faces.n);
    FILL(soft.f32, 3.f);
    SIZED(m, edge.f32, pos.n);
    FILL(edge.f32, 1.f);
    mesh_set(m, &was, "soft", BY_FACE, &soft);
    mesh_set(m, &was, "mark:edge", BY_POINT, &edge);
    *rings = was;
    return true;
}
void over_lit(Mem *m, Mesh *mesh) {
    V3s n = rig_smooth_normals(m, mesh);
    Data d = {.kind = OF_V3};
    d.v3 = (V3s){0};
    SIZED(m, d.v3, mesh->corners.n);
    for (size_t c = 0; c < d.v3.n; c++) d.v3.p[c] = AT(n, mesh->corners.p[c]);
    mesh_set(m, mesh, "normal", BY_CORNER, &d);
}
