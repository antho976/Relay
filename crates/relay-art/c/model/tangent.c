// Tangents to the byte as every engine makes them: MikkTSpace for triangles, as the Rust crate bevy_mikktspace 1.0.0 has it (its
// "legacy" welding and sorting of edges, which are those of the first C code, quirks and all: which of like corners stands for all,
// and that the edges of the last corner are left out of order, change what comes out).
//
// Altered from that crate, which is itself altered from https://github.com/mmikk/MikkTSpace. Its notice:
//   Copyright (C) 2011 by Morten S. Mikkelsen
//   This software is provided 'as-is', without any express or implied warranty. In no event will the authors be held liable for any
//   damages arising from the use of this software. Permission is granted to anyone to use this software for any purpose, including
//   commercial applications, and to alter it and redistribute it freely, subject to the following restrictions:
//   1. The origin of this software must not be misrepresented; you must not claim that you wrote the original software. If you use
//      this software in a product, an acknowledgment in the product documentation would be appreciated but is not required.
//   2. Altered source versions must be plainly marked as such, and must not be misrepresented as being the original software.
//   3. This notice may not be removed or altered from any source distribution.
#include <float.h>
#include "model/finish.h"

enum { NONE = UINT32_MAX };
static const uint32_t SEED = 39871946;
static bool some(float x) { return fabsf(x) > FLT_MIN; }
static V3 scaled(V3 a, float by) { return v3(by * a.c[0], by * a.c[1], by * a.c[2]); }
static V3 unit_or(V3 a) { return some(a.c[0]) || some(a.c[1]) || some(a.c[2]) ? scaled(a, 1.f / sqrtf(dot(a, a))) : a; }
static V3 on_plane(V3 n, V3 a) { return sub(a, scaled(n, dot(n, a))); }
static bool like(V3 a, V3 b) { return a.c[0] == b.c[0] && a.c[1] == b.c[1] && a.c[2] == b.c[2]; }
static uint32_t after(uint32_t i, uint32_t k) { return (i + k) % 3; }

/// A corner is its triangle's place times four and which of the three it is.
typedef struct { const Mesh *m; const V3s *normal; const V2s *uv; } Model;
static V3 at_of(const Model *g, uint32_t v) { return AT(g->m->at, AT(g->m->corners, (v >> 2) * 3 + (v & 3))); }
static V3 way_of(const Model *g, uint32_t v) { return AT(*g->normal, (v >> 2) * 3 + (v & 3)); }
static V2 uv_of(const Model *g, uint32_t v) { return AT(*g->uv, (v >> 2) * 3 + (v & 3)); }

typedef struct { uint32_t near[3], group[3], face; V3 s, t; bool any, keeps; } Face_;      // `any`: goes with whatever is beside it
LIST(Face_, Faces_);
typedef struct { V3 at; uint32_t place; } Point_;
LIST(Point_, Points_);
typedef struct { uint32_t a, b, f; } Side;
LIST(Side, Sides);

// ---- like corners: one stands for all
static int widest(V3 d) { return d.c[1] > d.c[0] && d.c[1] > d.c[2] ? 1 : d.c[2] > d.c[0] ? 2 : 0; }
static void merge(const Model *g, Ids *corners, Points_ *p, size_t from, size_t to) {
    while (to - from >= 2) {
        V3 lo = AT(*p, from).at, hi = lo;
        for (size_t i = from; i < to; i++) { lo = lower(lo, AT(*p, i).at); hi = upper(hi, AT(*p, i).at); }
        int k = widest(sub(hi, lo));
        float mid = 0.5f * (hi.c[k] + lo.c[k]);
        if (!isfinite(mid)) return;
        if (!(lo.c[k] < mid && mid < hi.c[k])) {
            for (size_t i = from; i < to; i++) {
                uint32_t v = AT(*corners, AT(*p, i).place);
                V3 n = way_of(g, v);
                V2 t = uv_of(g, v);
                for (size_t j = from; j < i; j++) {
                    uint32_t w = AT(*corners, AT(*p, j).place);
                    V2 u = uv_of(g, w);
                    if (!like(AT(*p, i).at, AT(*p, j).at) || !like(n, way_of(g, w)) || t.c[0] != u.c[0] || t.c[1] != u.c[1]) continue;
                    AT(*corners, AT(*p, i).place) = w;
                    break;
                }
            }
            return;
        }
        size_t a = from, b = to;
        while (b - a >= 2) {
            size_t i = a, j = b;
            while (i < b && !(AT(*p, i).at.c[k] >= mid)) i++;
            if (i == b) { a = b; break; }
            while (j > i + 1 && !(AT(*p, j - 1).at.c[k] < mid)) j--;
            if (j == i + 1) { a = i; b = i + 1; break; }
            Point_ x = AT(*p, i), y = AT(*p, j - 1);
            AT(*p, i) = y; AT(*p, j - 1) = x;
            a = i + 1; b = j - 1;
        }
        size_t part = a < b && AT(*p, a).at.c[k] < mid ? a + 1 : a;
        merge(g, corners, p, from, part);       // no deeper than a number can be halved, on three axes
        from = part;
    }
}
static void weld(Mem *mem, const Model *g, Ids *corners) {
    if (!corners->n) return;
    V3 lo = at_of(g, AT(*corners, 0)), hi = lo;
    for (size_t i = 0; i < corners->n; i++) { V3 p = at_of(g, AT(*corners, i)); lo = lower(lo, p); hi = upper(hi, p); }
    V3 d = sub(hi, lo);
    int k = widest(d);
    Keyeds order = {0}, spare = {0};
    for (size_t i = 0; i < corners->n; i++) {
        float t = (at_of(g, AT(*corners, i)).c[k] - lo.c[k]) / d.c[k];
        PUSH(mem, order, (Keyed){lower_n(place((double)(2048.f * (t < 0.f ? 0.f : t > 1.f ? 1.f : t))), 2047), (uint32_t)i});
    }
    sort_keyed(mem, &order, &spare, 1);
    Points_ all = {0};
    for (size_t i = 0; i < order.n; i++) PUSH(mem, all, (Point_){at_of(g, AT(*corners, AT(order, i).v)), AT(order, i).v});
    for (size_t i = 0, j; i < order.n; i = j) { for (j = i; j < order.n && AT(order, j).key == AT(order, i).key; j++) {} merge(g, corners, &all, i, j); }
}

// ---- what is beside what
static uint32_t key_of(const Side *s, bool face) { return face ? s->f : s->a; }
/// The sort the first code had, which leaves like ones in an order of its own.
static void quick(Mem *mem, Sides *s, size_t from, size_t to, bool face) {
    typedef struct { size_t from, to; uint32_t seed; } Left;
    LIST(Left, Lefts);
    Lefts left = {0};
    PUSH(mem, left, (Left){from, to, SEED});
    while (left.n) {
        Left l = AT(left, left.n - 1);
        left.n--;
        size_t n = l.to - l.from;
        if (n < 2) continue;
        if (n == 2) { Side a = AT(*s, l.from), b = AT(*s, l.from + 1); if (key_of(&b, face) < key_of(&a, face)) { AT(*s, l.from) = b; AT(*s, l.from + 1) = a; } continue; }
        uint32_t t = l.seed & 31, seed = l.seed + (l.seed << t | l.seed >> ((32 - t) & 31)) + 3, pivot = key_of(&AT(*s, l.from + seed % (uint32_t)n), face);
        size_t a = l.from, b = l.to;            // up to `b`, which is not in it
        while (a < b) {
            while (key_of(&AT(*s, a), face) < pivot) a++;
            while (key_of(&AT(*s, b - 1), face) > pivot) b--;
            if (a >= b) break;
            Side x = AT(*s, a), y = AT(*s, b - 1);
            AT(*s, a) = y; AT(*s, b - 1) = x;
            a++; b--;
        }
        PUSH(mem, left, (Left){a, l.to, seed});
        PUSH(mem, left, (Left){l.from, b, seed});
    }
}
static Sides sides_of(Mem *mem, const Ids *corners, size_t faces) {
    Sides all = {0}, out = {0};
    Keyeds order = {0}, spare = {0};
    for (uint32_t f = 0; f < faces; f++) for (uint32_t i = 0; i < 3; i++) { uint32_t a = AT(*corners, f * 3 + i), b = AT(*corners, f * 3 + after(i, 1)); PUSH(mem, all, (Side){a < b ? a : b, a < b ? b : a, f}); }
    SIZED(mem, out, all.n);
    copy(out.p, all.p, all.n * sizeof *all.p);
    quick(mem, &out, 0, out.n, false);
    size_t last = out.n;
    while (last > 0 && AT(out, last - 1).a == AT(out, out.n - 1).a) last--;
    for (size_t i = 0; i < all.n; i++) PUSH(mem, order, (Keyed){two(AT(all, i).a, AT(all, i).b), (uint32_t)i});
    sort_keyed(mem, &order, &spare, 1);
    for (size_t i = 0; i < last; i++) AT(out, i) = AT(all, AT(order, i).v);
    // Of the last corner's edges only those that lie together are put in order, and not the last of these.
    for (size_t i = last, j; i < out.n; i = j) { for (j = i; j < out.n && AT(out, j).b == AT(out, i).b; j++) {} if (j < out.n) quick(mem, &out, i, j, true); }
    return out;
}
/// Which side of a triangle this is, its ends as they are met there.
static uint32_t side_of(const Ids *corners, const Side *s, uint32_t ends[2]) {
    for (uint32_t i = 0; i < 3; i++) {
        uint32_t a = AT(*corners, s->f * 3 + i), b = AT(*corners, s->f * 3 + after(i, 1));
        if ((a < b ? a : b) == s->a && (a < b ? b : a) == s->b) { ends[0] = a; ends[1] = b; return i; }
    }
    give_up("an edge that is not its triangle's");
}
static void neighbours(Mem *mem, Faces_ *faces, const Ids *corners) {
    Sides all = sides_of(mem, corners, faces->n);
    for (size_t i = 0; i < all.n; i++) {
        const Side *a = &AT(all, i);
        uint32_t x[2], y[2], n = side_of(corners, a, x);
        if (AT(*faces, a->f).near[n] != NONE) continue;
        for (size_t j = i + 1; j < all.n && AT(all, j).a == a->a && AT(all, j).b == a->b; j++) {
            const Side *b = &AT(all, j);
            uint32_t k = side_of(corners, b, y);
            if (x[0] != y[1] || x[1] != y[0] || AT(*faces, b->f).near[k] != NONE) continue;
            AT(*faces, a->f).near[n] = b->f;
            AT(*faces, b->f).near[k] = a->f;
            break;
        }
    }
}

// ---- groups: the triangles round a corner that go together
static uint32_t corner_in(const Ids *corners, uint32_t f, uint32_t v) { for (uint32_t i = 0; i < 3; i++) if (AT(*corners, f * 3 + i) == v) return i; give_up("a corner that is not its triangle's"); }
/// The triangles of group `g`, begun at a triangle's corner, in the order they are met.
static void gather(Mem *mem, Faces_ *faces, const Ids *corners, uint32_t f, uint32_t i, uint32_t g, Ids *members, Ids *left) {
    uint32_t v = AT(*corners, f * 3 + i);
    bool keeps = AT(*faces, f).keeps;
    members->n = left->n = 0;
    PUSH(mem, *left, f);
    while (left->n) {
        uint32_t t = AT(*left, left->n - 1);
        left->n--;
        Face_ *b = &AT(*faces, t);
        uint32_t k = corner_in(corners, t, v);
        if (b->group[k] != NONE) continue;
        // The first to take one that goes with anything says which way round it is.
        if (b->any && b->group[0] == NONE && b->group[1] == NONE && b->group[2] == NONE) b->keeps = keeps;
        if (b->keeps != keeps) continue;
        PUSH(mem, *members, t);
        b->group[k] = g;
        if (b->near[k] != NONE) PUSH(mem, *left, b->near[k]);
        if (b->near[after(k, 2)] != NONE) PUSH(mem, *left, b->near[after(k, 2)]);
    }
}
/// The way of these triangles together at a corner, each by its angle there.
static V3 together(const Model *g, const Faces_ *faces, const Ids *corners, const Ids *of, uint32_t v) {
    V3 sum = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < of->n; i++) {
        uint32_t f = AT(*of, i);
        const Face_ *a = &AT(*faces, f);
        if (a->any) continue;
        uint32_t k = corner_in(corners, f, v), own = AT(*corners, f * 3 + k);
        V3 n = way_of(g, own), p = at_of(g, own);
        V3 to = unit_or(on_plane(n, sub(at_of(g, AT(*corners, f * 3 + after(k, 1))), p))), back = unit_or(on_plane(n, sub(at_of(g, AT(*corners, f * 3 + after(k, 2))), p)));
        float c = dot(to, back), angle = (float)acos((double)(c < -1.f ? -1.f : c > 1.f ? 1.f : c));      // as the Rust: by an f64, which is rounded twice
        sum = add(sum, scaled(unit_or(on_plane(n, a->s)), angle));
    }
    return unit_or(sum);
}

static Face_ face_of(const Model *g, uint32_t f) {
    Face_ out = {{NONE, NONE, NONE}, {NONE, NONE, NONE}, f, {{0.f}}, {{0.f}}, true, false};
    V3 p[3];
    V2 t[3];
    for (uint32_t i = 0; i < 3; i++) { p[i] = at_of(g, f << 2 | i); t[i] = uv_of(g, f << 2 | i); }
    float x1 = t[1].c[0] - t[0].c[0], y1 = t[1].c[1] - t[0].c[1], x2 = t[2].c[0] - t[0].c[0], y2 = t[2].c[1] - t[0].c[1], area = x1 * y2 - y1 * x2;
    V3 a = sub(p[1], p[0]), b = sub(p[2], p[0]), s = sub(scaled(a, y2), scaled(b, y1)), u = add(scaled(a, -x2), scaled(b, x1));
    out.keeps = area > 0.f;
    if (!some(area)) return out;
    float sign = out.keeps ? 1.f : -1.f, much = fabsf(area);
    out.s = scaled(unit_or(s), sign);
    out.t = scaled(unit_or(u), sign);
    out.any = !(some(sqrtf(dot(s, s)) / much) && some(sqrtf(dot(u, u)) / much));
    return out;
}

Tangents finish_tangents(Mem *mem, const Mesh *m, V2s uv) {
    size_t faces = faces_of(m);
    Tangents out = {0};
    SIZED(mem, out, m->corners.n);
    FILL(out, ((Tangent){{1.f, 0.f, 0.f, 1.f}}));
    if (uv.n != m->corners.n || m->corners.n != faces * 3 || faces > 1u << 30) return out;
    for (size_t i = 0; i < m->at.n; i++) for (int k = 0; k < 3; k++) if (!isfinite(AT(m->at, i).c[k])) return out;
    Mem own;
    mem_open(&own);
    const V3s *set = v3s(m, "normal");
    V3s flat = {0};
    if (!set || set->n != m->corners.n) { for (size_t f = 0; f < faces; f++) { V3 n = unit(face_way(m, f)); for (int k = 0; k < 3; k++) PUSH(&own, flat, n); } set = &flat; }
    Model g = {m, set, &uv};
    // Those that are no triangle, two of whose corners lie in one place, come last.
    Faces_ good = {0};
    Ids bad = {0}, corners = {0};
    for (uint32_t f = 0; f < faces; f++) {
        V3 a = at_of(&g, f << 2), b = at_of(&g, f << 2 | 1), c = at_of(&g, f << 2 | 2);
        if (like(a, b) || like(b, c) || like(c, a)) PUSH(&own, bad, f); else PUSH(&own, good, face_of(&g, f));
    }
    for (size_t i = 0; i < good.n; i++) for (uint32_t k = 0; k < 3; k++) PUSH(&own, corners, AT(good, i).face << 2 | k);
    for (size_t i = 0; i < bad.n; i++) for (uint32_t k = 0; k < 3; k++) PUSH(&own, corners, AT(bad, i) << 2 | k);
    weld(&own, &g, &corners);
    neighbours(&own, &good, &corners);

    Ids members = {0}, left = {0}, some_ = {0}, held = {0}, ends = {0};
    V3s ss = {0}, ts = {0}, made = {0};
    uint32_t groups = 0;
    // All groups first, then their ways: a later group may still turn round one that goes with anything.
    typedef struct { uint32_t v, from, to; bool keeps; } Group;
    LIST(Group, Groups);
    Groups all = {0};
    Ids whole_ = {0};
    for (uint32_t f = 0; f < good.n; f++) for (uint32_t i = 0; i < 3; i++) {
        if (AT(good, f).any || AT(good, f).group[i] != NONE) continue;
        gather(&own, &good, &corners, f, i, groups, &members, &left);
        uint32_t from = (uint32_t)whole_.n;
        for (size_t j = 0; j < members.n; j++) PUSH(&own, whole_, AT(members, j));
        PUSH(&own, all, (Group){AT(corners, f * 3 + i), from, (uint32_t)whole_.n, AT(good, f).keeps});
        groups++;
    }
    Flags is = flags(&own, m->corners.n);
    U64s order = {0};
    for (uint32_t gr = 0; gr < all.n; gr++) {
        const Group *of = &AT(all, gr);
        V3 n = way_of(&g, of->v);
        members.n = ss.n = ts.n = made.n = held.n = ends.n = 0;
        order.n = 0;
        for (uint32_t j = of->from; j < of->to; j++) PUSH(&own, order, AT(whole_, j));
        // In order: what goes together is told by its triangles, and added up from the first of them.
        sort_numbers(order.p, order.n);
        for (size_t j = 0; j < order.n; j++) PUSH(&own, members, (uint32_t)AT(order, j));
        for (size_t j = 0; j < members.n; j++) { const Face_ *a = &AT(good, AT(members, j)); PUSH(&own, ss, unit_or(on_plane(n, a->s))); PUSH(&own, ts, unit_or(on_plane(n, a->t))); }
        for (size_t i = 0; i < members.n; i++) {
            const Face_ *a = &AT(good, AT(members, i));
            some_.n = 0;
            for (size_t j = 0; j < members.n; j++) if (a->any || AT(good, AT(members, j)).any || i == j || (dot(AT(ss, i), AT(ss, j)) > -1.f && dot(AT(ts, i), AT(ts, j)) > -1.f)) PUSH(&own, some_, AT(members, j));
            size_t l = 0;
            for (size_t from = 0; l < ends.n; from = AT(ends, l), l++) if (AT(ends, l) - from == some_.n && !memcmp(&AT(held, from), some_.p, some_.n * sizeof *some_.p)) break;
            if (l == ends.n) {
                PUSH(&own, made, together(&g, &good, &corners, &some_, of->v));
                for (size_t j = 0; j < some_.n; j++) PUSH(&own, held, AT(some_, j));
                PUSH(&own, ends, (uint32_t)held.n);
            }
            uint32_t k = 0;
            while (k < 2 && a->group[k] != gr) k++;
            V3 s = AT(made, l);
            AT(out, a->face * 3 + k) = (Tangent){{s.c[0], s.c[1], s.c[2], of->keeps ? 1.f : -1.f}};
            AT(is, a->face * 3 + k) = 1;
        }
    }
    // One that is no triangle takes what the first good one has at the same corner.
    if (bad.n) {
        Ids first = zeroes_u32(&own, faces * 4);
        for (size_t c = good.n * 3; c > 0; c--) AT(first, AT(corners, c - 1)) = (uint32_t)c;
        for (size_t c = good.n * 3; c < corners.n; c++) {
            uint32_t from = AT(first, AT(corners, c));
            if (!from) continue;
            size_t src = AT(good, (from - 1) / 3).face * (size_t)3 + (from - 1) % 3, to = AT(bad, c / 3 - good.n) * (size_t)3 + c % 3;
            if (AT(is, src)) AT(out, to) = AT(out, src);
        }
    }
    mem_close(&own);
    return out;
}
