// What stops a body in a hollow thing: an engine collides with convex pieces only, and one round a cave would fill it. So its skin is made coarse and
// each triangle of that is a slab that goes back into the rock; what stands in it, posts and stones, is a hull each.
#include "base/sort.h"
#include "solid/hull.h"
#include "solid/in.h"
#include "solid/layers.h"

static const float BACK = 0.30f;                                // how thick a slab is
static const float GIVE = 0.07f, LAP = 0.28f;
LIST(Mesh, Slabs);
static uint32_t root(Ids *up, uint32_t v) { while (AT(*up, v) != v) { up->p[v] = up->p[AT(*up, up->p[v])]; v = up->p[v]; } return v; }

/// The slabs of some of its triangles. All points within `cell` metres are one at their middle, so that a crack or a pebble is none; of what is left
/// `a_metre` on a square metre, unless that would lie farther off than `astray`.
static void slabbed(Mem *mem, Mem *own, const Mesh *m, const Ids *of, const Flags *rim, float cell, double a_metre, float astray, Slabs *out) {
    Keyeds in = {0}, spare = {0}; Ids to = {0}, all = {0}; V3s at = {0}; Floats wears = {0}, weights = {0}; Flags held = {0}, level = {0}; double area = 0.; enum { ABSOLUTE = 4 };
    if (!of->n) return;
    SIZED(own, to, m->at.n); FILL(to, UINT32_MAX);
    for (size_t c = 0; c < of->n; c++) if (AT(to, of->p[c]) == UINT32_MAX) {
        const V3 p = AT(m->at, of->p[c]); uint64_t key = 0;
        for (int k = 0; k < 3; k++) key = key << 21 | ((uint64_t)(int64_t)withinf(floorf(p.c[k] / cell), -1e6f, 1e6f) & 0x1FFFFF);
        to.p[of->p[c]] = 0;
        PUSH(own, in, (Keyed){key, of->p[c]});
    }
    sort_keyed(own, &in, &spare, 1);
    for (size_t i = 0, j; i < in.n; i = j) {
        // Where the piece beside it goes on they meet: what is on the rim, which both have, says where, and is not moved after.
        V3 sum = {{0.f, 0.f, 0.f}}, edge = sum; float n = 0.f;
        for (j = i; j < in.n && in.p[j].key == in.p[i].key; j++) { const V3 p = AT(m->at, in.p[j].v); sum = add(sum, p); if (AT(*rim, in.p[j].v)) { edge = add(edge, p); n += 1.f; } to.p[in.p[j].v] = (uint32_t)at.n; }
        PUSH(own, at, n > 0.f ? mul(edge, 1.f / n) : mul(sum, 1.f / (float)(j - i))); PUSH(own, held, n > 0.f); PUSH(own, level, n > 0.f);
    }
    // Each triangle once, whichever corner it began with.
    in.n = 0;
    Tris had = {0};
    for (size_t c = 0; c + 2 < of->n; c += 3) {
        uint32_t v[3] = {to.p[of->p[c]], to.p[of->p[c + 1]], to.p[of->p[c + 2]]};
        if (v[0] == v[1] || v[1] == v[2] || v[0] == v[2]) continue;
        while (v[0] > v[1] || v[0] > v[2]) { const uint32_t t = v[0]; v[0] = v[1]; v[1] = v[2]; v[2] = t; }
        PUSH(own, in, (Keyed){(uint64_t)v[0] << 42 ^ (uint64_t)v[1] << 21 ^ v[2], (uint32_t)had.n}); PUSH(own, had, (Tri){{v[0], v[1], v[2]}});
    }
    sort_keyed(own, &in, &spare, 1);
    for (size_t i = 0; i < in.n; i++) if (!i || in.p[i].key != in.p[i - 1].key) { const uint32_t *v = had.p[in.p[i].v].v; for (int k = 0; k < 3; k++) PUSH(own, all, v[k]); area += (double)len(cross(sub(AT(at, v[1]), AT(at, v[0])), sub(AT(at, v[2]), AT(at, v[0])))) * 0.5; }
    if (!all.n) return;
    SIZED(own, wears, at.n); FILL(wears, 0.f); PUSH(own, weights, 0.f);
    // First its walls and its roof, which need only be about there; then all of it, no farther off than a foot notices.
    for (size_t c = 0; c < all.n; c += 3) if (unit(cross(sub(AT(at, all.p[c + 1]), AT(at, all.p[c])), sub(AT(at, all.p[c + 2]), AT(at, all.p[c])))).c[2] > 0.6f) for (int k = 0; k < 3; k++) level.p[all.p[c + (size_t)k]] = 1;
    const size_t aim = (place(area * a_metre) + 8) * 3;
    const Ids less = thin_checked(own, all, at, wears, weights, level, aim, astray * 1.6f, ABSOLUTE), few = thin_checked(own, less, at, wears, weights, held, aim, astray, ABSOLUTE);
    // Two that lie side by side in nearly one plane are one slab.
    const size_t n = few.n / 3; V3s ways = {0}; Ids with = {0}; Keyeds sides = {0};
    for (size_t t = 0; t < n; t++) {
        const uint32_t *v = few.p + t * 3;
        PUSH(own, ways, cross(sub(AT(at, v[1]), AT(at, v[0])), sub(AT(at, v[2]), AT(at, v[0])))); PUSH(own, with, UINT32_MAX);
        for (uint32_t k = 0; k < 3; k++) { const uint32_t p = v[k], q = v[(k + 1) % 3]; PUSH(own, sides, (Keyed){(uint64_t)(p < q ? p : q) << 32 | (p < q ? q : p), (uint32_t)t * 3 + k}); }
    }
    sort_keyed(own, &sides, &spare, 1);
    for (size_t i = 0; i + 1 < sides.n; i++) {
        const uint32_t x = sides.p[i].v, y = sides.p[i + 1].v, t = x / 3, u = y / 3;
        if (sides.p[i].key != sides.p[i + 1].key || t == u || with.p[t] != UINT32_MAX || with.p[u] != UINT32_MAX || dot(unit(ways.p[t]), unit(ways.p[u])) < 0.965f) continue;
        // Only where the four of them go round with no corner turned in.
        const uint32_t *v = few.p + t * 3, *w = few.p + u * 3; const V3 q[4] = {at.p[v[(x + 2) % 3]], at.p[v[x % 3]], at.p[w[(y + 2) % 3]], at.p[v[(x + 1) % 3]]}, up = add(ways.p[t], ways.p[u]); bool round_ = true;
        for (int k = 0; k < 4; k++) round_ &= dot(cross(sub(q[(k + 1) % 4], q[k]), sub(q[(k + 2) % 4], q[(k + 1) % 4])), up) > 0.f;
        if (round_) { with.p[t] = u; with.p[u] = t; }
    }
    Flags foot = {0};
    SIZED(own, foot, at.n); FILL(foot, 0);
    for (size_t t = 0; t < n; t++) if (ways.p[t].c[2] >= len(ways.p[t]) * 0.3f) for (size_t k = 0; k < 3; k++) AT(foot, few.p[t * 3 + k]) = 1;
    for (size_t t = 0; t < n; t++) {
        const uint32_t u = with.p[t]; const V3 way = u == UINT32_MAX ? ways.p[t] : add(ways.p[t], ways.p[u]); const float l = len(way); V3s all_ = {0}; Hull h;
        // A coarse wall cuts across the bends of a fine one, and a way that is just wide enough would be none: walls and roofs stand back a little, but not
        // where they stand on a floor, that no gap is there.
        const V3 give = way.c[2] < l * 0.3f ? mul(way, -GIVE / mostf(l, 1e-9f)) : v3(0.f, 0.f, 0.f);
        #define PUT(v_) PUSH(own, all_, AT(foot, v_) ? AT(at, v_) : add(AT(at, v_), give))
        if (l < 4e-3f || (u != UINT32_MAX && u < t)) continue;
        for (int k = 0; k < 3; k++) PUT(few.p[t * 3 + (size_t)k]);
        if (u != UINT32_MAX) for (int k = 0; k < 3; k++) { const uint32_t v = few.p[u * 3 + (uint32_t)k]; if (v != few.p[t * 3] && v != few.p[t * 3 + 1] && v != few.p[t * 3 + 2]) PUT(v); }
        #undef PUT
        // A floor at the piece's rim goes on a little under the next one's: made coarse apart, they need not meet to a hand's breadth where three come together.
        bool last = false; V3 mid = v3(0.f, 0.f, 0.f);
        for (int k = 0; k < 6; k++) if (k < 3 || u != UINT32_MAX) last |= AT(held, few.p[(k < 3 ? t : u) * 3 + (size_t)(k % 3)]);
        for (size_t k = 0; k < all_.n; k++) mid = add(mid, mul(all_.p[k], 1.f / (float)all_.n));
        if (last && way.c[2] >= l * 0.6f) for (size_t k = 0; k < all_.n; k++) all_.p[k] = add(all_.p[k], mul(unit(sub(all_.p[k], mid)), LAP));
        for (size_t k = 0, had_ = all_.n; k < had_; k++) { const V3 p = all_.p[k]; PUSH(own, all_, add(p, mul(way, -BACK / l))); }
        if (hull_plain(own, all_, &h)) PUSH(mem, *out, mesh_of_tris(mem, h.at, h.tris));
    }
}
Mesh *slab_pieces(Mem *mem, const Mesh *m, size_t *many) {
    Mem own; mem_open(&own);
    Slabs out = {0}; Ids front = {0}, up = {0}; const Floats *skin = f32s(m, SLAB_SKIN);
    for (size_t v = 0; v < m->at.n; v++) PUSH(&own, up, (uint32_t)v);
    for (size_t f = 0; f * 3 + 2 < m->corners.n; f++) {
        const uint32_t *v = m->corners.p + f * 3; const float is = skin ? AT(*skin, f) : 0.f;
        if (is > 0.5f) { for (int k = 0; k < 3; k++) PUSH(&own, front, v[k]);
        } else if (is > -0.5f) for (int k = 1; k < 3; k++) { const uint32_t a = root(&up, v[0]), b = root(&up, v[k]); if (a != b) up.p[a > b ? a : b] = a > b ? b : a; }
    }
    Keyeds sides = {0}, more = {0}; Flags rim = {0};
    SIZED(&own, rim, m->at.n); FILL(rim, 0);
    for (size_t f = 0; skin && f < skin->n; f++) if (fabsf(skin->p[f]) > 0.5f) for (size_t k = 0; k < 3; k++) { const uint32_t p = AT(m->corners, f * 3 + k), q = AT(m->corners, f * 3 + (k + 1) % 3); PUSH(&own, sides, (Keyed){(uint64_t)(p < q ? p : q) << 32 | (p < q ? q : p), 0}); }
    sort_keyed(&own, &sides, &more, 1);
    for (size_t i = 0, j; i < sides.n; i = j) { for (j = i; j < sides.n && sides.p[j].key == sides.p[i].key;) j++; if (j - i == 1) { AT(rim, sides.p[i].key >> 32) = 1; AT(rim, (uint32_t)sides.p[i].key) = 1; } }
    slabbed(mem, &own, m, &front, &rim, 0.6f, 0.55, 0.13f, &out);
    // The rest by what hangs together.
    Keyeds part = {0}, spare = {0};
    for (size_t f = 0; f * 3 + 2 < m->corners.n; f++) if (!skin || fabsf(AT(*skin, f)) < 0.5f) for (int k = 0; k < 3; k++) { const uint32_t v = m->corners.p[f * 3 + (size_t)k]; PUSH(&own, part, (Keyed){root(&up, v), v}); }
    sort_keyed(&own, &part, &spare, 1);
    for (size_t from = 0, to; from < part.n; from = to) {
        V3s at = {0}; Hull h;
        for (to = from; to < part.n && part.p[to].key == part.p[from].key; to++) PUSH(&own, at, AT(m->at, part.p[to].v));
        V3 lo = at.p[0], hi = at.p[0];
        for (size_t i = 1; i < at.n; i++) { lo = lower(lo, at.p[i]); hi = upper(hi, at.p[i]); }
        const V3 e = sub(hi, lo); const float thin = leastf(leastf(e.c[0], e.c[1]), e.c[2]), wide = mostf(mostf(e.c[0], e.c[1]), e.c[2]);
        // A nail, a board on the wall, a rail one steps over: nothing a body bumps into.
        if (thin < 0.125f || wide < 0.30f) continue;
        if (hull_game(&own, at, &h)) PUSH(mem, out, mesh_of_tris(mem, h.at, h.tris));
    }
    mem_close(&own);
    *many = out.n;
    return out.p;
}
