// The ways a normal map is read by, to the byte as every engine makes them: MikkTSpace for a mesh of triangles, with no limit to how far
// two may turn from one another. Written anew after the Rust crate bevy_mikktspace 1.0.0, and with the same two faults of the original
// that all engines share: the last edges are not quite sorted, and places are welded by a bucket at a time.
//
// This is an altered version of https://github.com/mmikk/MikkTSpace, whose notice is:
//
// Copyright (C) 2011 by Morten S. Mikkelsen
//
// This software is provided 'as-is', without any express or implied warranty. In no event will the authors be held liable for any damages
// arising from the use of this software.
//
// Permission is granted to anyone to use this software for any purpose, including commercial applications, and to alter it and
// redistribute it freely, subject to the following restrictions:
//
// 1. The origin of this software must not be misrepresented; you must not claim that you wrote the original software. If you use this
//    software in a product, an acknowledgment in the product documentation would be appreciated but is not required.
// 2. Altered source versions must be plainly marked as such, and must not be misrepresented as being the original software.
// 3. This notice may not be removed or altered from any source distribution.
#include "paint/bake.h"
#include <float.h>
#include "base/sort.h"

typedef struct { V3 p, n; V2 uv; } At;
LIST(At, Ats);
typedef struct { V3 s, t; float long_s, long_t; } Raw;
LIST(Raw, Raws);
/// A triangle: who lies across each edge, which group each corner is of, and its first own ways.
typedef struct { uint32_t near[3], group[3], face; bool any, right; Raw own; } Info;
LIST(Info, Infos);

static inline bool some(float x) { return fabsf(x) > FLT_MIN; }
static inline V3 one_long(V3 a) { return some(a.c[0]) || some(a.c[1]) || some(a.c[2]) ? mul(a, 1.f / len(a)) : a; }
static inline V3 along(V3 n, V3 v) { return sub(v, mul(n, dot(n, v))); }
static inline bool same3(V3 a, V3 b) { return a.c[0] == b.c[0] && a.c[1] == b.c[1] && a.c[2] == b.c[2]; }

// ---- corners alike in all are one
typedef struct { V3 p; uint32_t is; } Temp;
LIST(Temp, Temps);
static int longest(V3 d) { return d.c[1] > d.c[0] && d.c[1] > d.c[2] ? 1 : d.c[2] > d.c[0] ? 2 : 0; }
static void weld_some(const At *at, uint32_t *vert, Temp *b, size_t n) {
    while (n >= 2) {
        V3 lo = b[0].p, hi = b[0].p;
        for (size_t i = 0; i < n; i++) { lo = lower(lo, b[i].p); hi = upper(hi, b[i].p); }
        int c = longest(sub(hi, lo));
        float sep = 0.5f * (hi.c[c] + lo.c[c]);
        if (!isfinite(sep)) return;
        if (!(lo.c[c] < sep && sep < hi.c[c])) {
            for (size_t l = 1; l < n; l++) {
                const At *a = &at[vert[b[l].is]];
                for (size_t k = 0; k < l; k++) {
                    const At *o = &at[vert[b[k].is]];
                    if (same3(b[l].p, b[k].p) && same3(a->n, o->n) && a->uv.c[0] == o->uv.c[0] && a->uv.c[1] == o->uv.c[1]) { vert[b[l].is] = vert[b[k].is]; break; }
                }
            }
            return;
        }
        // Parted by changing places two by two.
        size_t from = 0, to = n;
        while (to - from >= 2) {
            size_t x = from, y = to;
            while (x < to && !(b[x].p.c[c] >= sep)) x++;
            if (x == to) { from = to; break; }
            while (y > x + 1 && !(b[y - 1].p.c[c] < sep)) y--;
            if (y == x + 1) { from = x; to = x + 1; break; }
            Temp t = b[x]; b[x] = b[y - 1]; b[y - 1] = t;
            from = x + 1;
            to = y - 1;
        }
        size_t part = to > from && b[from].p.c[c] < sep ? from + 1 : from;
        weld_some(at, vert, b, part);
        b += part;
        n -= part;
    }
}
static void weld(Mem *mem, const At *at, Ids vert) {
    if (!vert.n) return;
    enum { BUCKETS = 2048 };
    V3 lo = at[vert.p[0]].p, hi = lo;
    for (size_t i = 0; i < vert.n; i++) { V3 p = at[vert.p[i]].p; lo = lower(lo, p); hi = upper(hi, p); }
    V3 d = sub(hi, lo);
    int c = longest(d);
    Ids in = {0};
    Temps all = {0};
    SIZED(mem, in, vert.n);
    SIZED(mem, all, vert.n);
    size_t start[BUCKETS + 1] = {0};
    for (size_t i = 0; i < vert.n; i++) {
        size_t k = place((double)(2048.f * withinf((at[vert.p[i]].p.c[c] - lo.c[c]) / d.c[c], 0.f, 1.f)));
        in.p[i] = (uint32_t)(k < BUCKETS ? k : BUCKETS - 1);
        start[in.p[i] + 1]++;
    }
    for (size_t k = 0; k < BUCKETS; k++) start[k + 1] += start[k];
    size_t fill[BUCKETS];
    memcpy(fill, start, sizeof fill);
    for (size_t i = 0; i < vert.n; i++) all.p[fill[in.p[i]]++] = (Temp){at[vert.p[i]].p, (uint32_t)i};
    for (size_t k = 0; k < BUCKETS; k++) weld_some(at, vert.p, all.p + start[k], start[k + 1] - start[k]);
}

// ---- who lies beside whom
typedef struct { uint32_t a, b, f; } Line;       // an edge, its lower corner first, and its triangle
LIST(Line, Lines);
enum { SEED = 39871946 };
static inline uint32_t line_key(const Line *l, bool face) { return face ? l->f : l->a; }
/// The original's sort, that leaves those alike in an order of its own. Of parts that hold none as high as `top` only their being parts
/// is asked for: they are not sorted.
static void quick(Line *v, size_t n, bool face, uint32_t top, uint32_t seed) {
    while (n) {
        if (n <= 2) { if (n == 2 && line_key(&v[1], face) < line_key(&v[0], face)) { Line t = v[0]; v[0] = v[1]; v[1] = t; } return; }
        uint32_t t = seed & 31;
        t = seed << t | seed >> (-t & 31);
        seed += t + 3;
        uint32_t pivot = line_key(&v[seed % (uint32_t)n], face);
        size_t a = 0, b = n - 1;
        while (a <= b) {
            while (a < n && line_key(&v[a], face) < pivot) a++;
            while (b && line_key(&v[b], face) > pivot) b--;
            if (a <= b) {
                Line x = v[a]; v[a] = v[b]; v[b] = x;
                a++;
                if (b) b--;
            }
        }
        if (face || pivot >= top) quick(v, b + 1, face, top, seed);
        v += a;
        n -= a;
    }
}
static Lines lines_of(Mem *mem, const uint32_t *vert, size_t tris) {
    Lines v = {0}, out = {0};
    SIZED(mem, v, tris * 3);
    SIZED(mem, out, tris * 3);
    if (!tris) return out;
    uint32_t top = 0;
    size_t many = 0;
    Keyeds good = {0}, spare = {0};
    for (size_t c = 0; c < v.n; c++) {
        uint32_t a = vert[c], b = vert[c - c % 3 + (c + 1) % 3];
        v.p[c] = (Line){a < b ? a : b, a < b ? b : a, (uint32_t)(c / 3)};
        if (v.p[c].a > top) top = v.p[c].a;
    }
    SIZED(mem, good, v.n);
    for (size_t c = 0; c < v.n; c++) if (v.p[c].a < top) good.p[many++] = (Keyed){(uint64_t)v.p[c].a << 32 | v.p[c].b, v.p[c].f};
    good.n = many;
    sort_keyed(mem, &good, &spare, 1);
    for (size_t i = 0; i < many; i++) out.p[i] = (Line){(uint32_t)(good.p[i].key >> 32), (uint32_t)good.p[i].key, good.p[i].v};
    // Those of the highest corner are as the sort leaves them, then each run alike in both corners by triangle, but for the last run.
    quick(v.p, v.n, false, top, SEED);
    for (size_t i = many; i < v.n; i++) out.p[i] = v.p[i];
    for (size_t i = many; i < v.n;) {
        size_t to = i + 1;
        while (to < v.n && out.p[to].b == out.p[i].b) to++;
        if (to < v.n) quick(out.p + i, to - i, true, 0, SEED);
        i = to;
    }
    return out;
}
/// Which edge of a triangle lies between two corners, and which of them it begins at.
static int edge_in(const uint32_t *v, uint32_t a, uint32_t b, uint32_t *from) {
    for (int k = 0; k < 3; k++) {
        uint32_t x = v[k], y = v[(k + 1) % 3];
        if ((x < y ? x : y) == a && (x < y ? y : x) == b) { *from = x; return k; }
    }
    give_up("an edge that is not its triangle's");
}
static void neighbours(Mem *mem, Infos t, const uint32_t *vert) {
    Lines e = lines_of(mem, vert, t.n);
    for (size_t i = 0; i < e.n; i++) {
        Line a = e.p[i];
        uint32_t from_a, from_b;
        int k = edge_in(&vert[a.f * 3], a.a, a.b, &from_a);
        if (t.p[a.f].near[k] != NONE) continue;
        for (size_t j = i + 1; j < e.n && e.p[j].a == a.a && e.p[j].b == a.b; j++) {
            uint32_t g = e.p[j].f;
            int l = edge_in(&vert[g * 3], a.a, a.b, &from_b);
            // The other way round: it begins where this one ends.
            if (t.p[g].near[l] != NONE || (from_a == a.a ? a.b : a.a) != from_b) continue;
            t.p[a.f].near[k] = g;
            t.p[g].near[l] = a.f;
            break;
        }
    }
}

// ---- triangles round a corner that go together
static int corner_in(const uint32_t *v, uint32_t of) {
    for (int k = 0; k < 3; k++) if (v[k] == of) return k;
    give_up("a corner that is not its triangle's");
}
typedef struct { uint32_t corner, from; bool right; } Group;       // its triangles begin at `from`
LIST(Group, Groups);
static Groups groups_of(Mem *mem, Infos t, const uint32_t *vert, Ids *in) {
    Groups out = {0};
    Ids todo = {0};
    for (uint32_t c = 0; c < t.n * 3; c++) {
        Info *a = &t.p[c / 3];
        if (a->any || a->group[c % 3] != NONE) continue;
        uint32_t id = (uint32_t)out.n;
        Group g = {vert[c], (uint32_t)in->n, a->right};
        PUSH(mem, out, g);
        PUSH(mem, *in, c / 3);
        a->group[c % 3] = id;
        for (int k = 0; k < 4; k += 2) { uint32_t o = a->near[(c % 3 + (uint32_t)k) % 3]; if (o != NONE) PUSH(mem, todo, o); }
        while (todo.n) {
            uint32_t f = todo.p[--todo.n];
            Info *b = &t.p[f];
            int i = corner_in(&vert[f * 3], g.corner);
            if (b->group[i] != NONE) continue;
            // The first to take one that goes with anything says which way round it is.
            if (b->any && b->group[0] == NONE && b->group[1] == NONE && b->group[2] == NONE) b->right = g.right;
            if (b->right != g.right) continue;
            PUSH(mem, *in, f);
            b->group[i] = id;
            for (int k = 0; k < 4; k += 2) { uint32_t o = b->near[(i + k) % 3]; if (o != NONE) PUSH(mem, todo, o); }
        }
    }
    return out;
}
static Raw ways_at(const At *at, const Info *t, const uint32_t *vert, const uint32_t *in, size_t n, uint32_t corner) {
    Raw r = {0};
    float all = 0.f;
    for (size_t x = 0; x < n; x++) {
        const Info *a = &t[in[x]];
        if (a->any) continue;
        const uint32_t *v = &vert[in[x] * 3];
        int i = corner_in(v, corner);
        V3 up = at[v[i]].n, p = at[v[i]].p, e = one_long(along(up, sub(at[v[(i + 1) % 3]].p, p))), g = one_long(along(up, sub(at[v[(i + 2) % 3]].p, p)));
        // Each counts by its angle there.
        float angle = acosf(withinf(dot(e, g), -1.f, 1.f));
        r.s = add(r.s, mul(one_long(along(up, a->own.s)), angle));
        r.t = add(r.t, mul(one_long(along(up, a->own.t)), angle));
        r.long_s += angle * a->own.long_s;
        r.long_t += angle * a->own.long_t;
        all += angle;
    }
    r.s = one_long(r.s);
    r.t = one_long(r.t);
    if (all > 0.f) { r.long_s /= all; r.long_t /= all; }
    return r;
}

typedef struct { Raw r; bool is, right; } Told;
LIST(Told, Tolds);
static void put(Told *to, Raw r, bool right) {
    if (to->is) {
        Raw a = to->r;
        if (same3(a.s, r.s) && same3(a.t, r.t) && a.long_s == r.long_s && a.long_t == r.long_t) r = a;
        else r = (Raw){one_long(add(a.s, r.s)), one_long(add(a.t, r.t)), 0.5f * (a.long_s + r.long_s), 0.5f * (a.long_t + r.long_t)};
    }
    *to = (Told){r, true, right};
}

V4s bake_tangents(Mem *mem, const Mesh *m, V2s uv) {
    size_t faces = faces_of(m);
    if (m->corners.n != faces * 3 || uv.n != faces * 3) give_up("tangents of what is no mesh of triangles with UVs");
    Mem own;
    mem_open(&own);
    Ats at = {0};
    SIZED(&own, at, faces * 3);
    const Layer *normal = mesh_layer(m, "normal");
    if (normal && (normal->data.kind != OF_V3 || normal->data.v3.n != at.n)) normal = NULL;
    for (size_t f = 0; f < faces; f++) {
        V3 n = normal ? v3(0.f, 0.f, 0.f) : unit(face_way(m, f));
        for (size_t c = f * 3; c < f * 3 + 3; c++) at.p[c] = (At){AT(m->at, m->corners.p[c]), normal ? normal->data.v3.p[c] : n, uv.p[c]};
    }
    // ---- those with an area first, those without after them
    Infos t = {0};
    Ids vert = {0}, flat = {0};
    for (uint32_t f = 0; f < faces; f++) {
        const At *v = &at.p[f * 3];
        if (same3(v[0].p, v[1].p) || same3(v[1].p, v[2].p) || same3(v[2].p, v[0].p)) { PUSH(&own, flat, f); continue; }
        Info i = {.near = {NONE, NONE, NONE}, .group = {NONE, NONE, NONE}, .face = f, .any = true};
        float a0 = v[1].uv.c[0] - v[0].uv.c[0], a1 = v[1].uv.c[1] - v[0].uv.c[1], b0 = v[2].uv.c[0] - v[0].uv.c[0], b1 = v[2].uv.c[1] - v[0].uv.c[1];
        V3 e = sub(v[1].p, v[0].p), g = sub(v[2].p, v[0].p);
        float twice = a0 * b1 - a1 * b0, area = fabsf(twice);
        V3 s = sub(mul(e, b1), mul(g, a1)), u = add(mul(e, -b0), mul(g, a0));
        i.right = twice > 0.f;
        if (some(area)) {
            float sign = i.right ? 1.f : -1.f;
            i.own = (Raw){mul(one_long(s), sign), mul(one_long(u), sign), len(s) / area, len(u) / area};
            i.any = !(some(i.own.long_s) && some(i.own.long_t));
        }
        PUSH(&own, t, i);
        for (uint32_t k = 0; k < 3; k++) PUSH(&own, vert, f * 3 + k);
    }
    for (size_t i = 0; i < flat.n; i++) for (uint32_t k = 0; k < 3; k++) PUSH(&own, vert, flat.p[i] * 3 + k);
    weld(&own, at.p, vert);
    neighbours(&own, t, vert.p);
    Ids in = {0};
    Groups groups = groups_of(&own, t, vert.p, &in);
    Tolds told = {0};
    SIZED(&own, told, faces * 3);
    memset(told.p, 0, told.n * sizeof *told.p);
    // ---- each group in as many as go together: with no limit, all but what faces straight away from one another
    typedef struct { V3 s, t; } Two;
    LIST(Two, Twos);
    Twos ways = {0};
    Raws raws = {0};
    Ids sets = {0}, ends = {0};             // the triangles of each set one after another, and where each ends
    for (uint32_t x = 0; x < groups.n; x++) {
        Group g = groups.p[x];
        size_t n = (x + 1 < groups.n ? groups.p[x + 1].from : in.n) - g.from;
        uint32_t *f = SPAN(in, g.from, n);
        V3 up = at.p[g.corner].n;
        for (size_t i = 1; i < n; i++) { uint32_t v = f[i]; size_t j = i; if (n > 64) break; for (; j && f[j - 1] > v; j--) f[j] = f[j - 1]; f[j] = v; }
        if (n > 64) {
            Keyeds k = {0}, spare = {0};
            SIZED(&own, k, n);
            for (size_t i = 0; i < n; i++) k.p[i] = (Keyed){f[i], f[i]};
            sort_keyed(&own, &k, &spare, 1);
            for (size_t i = 0; i < n; i++) f[i] = k.p[i].v;
        }
        SIZED(&own, ways, n);
        for (size_t i = 0; i < n; i++) { const Raw *r = &t.p[f[i]].own; ways.p[i] = (Two){one_long(along(up, r->s)), one_long(along(up, r->t))}; }
        raws.n = sets.n = ends.n = 0;
        for (size_t i = 0; i < n; i++) {
            const Info *a = &t.p[f[i]];
            size_t from = sets.n, set = SIZE_MAX;
            for (size_t j = 0; j < n; j++)
                if (a->any || t.p[f[j]].any || i == j || (dot(ways.p[i].s, ways.p[j].s) > -1.f && dot(ways.p[i].t, ways.p[j].t) > -1.f)) PUSH(&own, sets, f[j]);
            for (size_t k = 0, begin = 0; k < ends.n; begin = ends.p[k++])
                if (ends.p[k] - begin == sets.n - from && !memcmp(&sets.p[begin], &sets.p[from], (sets.n - from) * 4)) { set = k; break; }
            if (set == SIZE_MAX) {
                set = ends.n;
                PUSH(&own, raws, ways_at(at.p, t.p, vert.p, &sets.p[from], sets.n - from, g.corner));
                PUSH(&own, ends, (uint32_t)sets.n);
            } else sets.n = from;
            uint32_t c = a->group[0] == x ? 0 : a->group[1] == x ? 1 : 2;
            put(&AT(told, a->face * 3 + c), raws.p[set], g.right);
        }
    }
    // ---- what has no area takes after the first of those with one that has the same corner
    if (flat.n) {
        Ids first = {0};
        SIZED(&own, first, faces * 3);
        FILL(first, NONE);
        for (uint32_t c = 0; c < t.n * 3; c++) if (first.p[vert.p[c]] == NONE) first.p[vert.p[c]] = t.p[c / 3].face * 3 + c % 3;
        for (size_t i = 0; i < flat.n * 3; i++) {
            uint32_t from = first.p[vert.p[t.n * 3 + i]];
            if (from != NONE) told.p[flat.p[i / 3] * 3 + i % 3] = told.p[from];
        }
    }
    V4s out = {0};
    SIZED(mem, out, faces * 3);
    for (size_t c = 0; c < out.n; c++) {
        const Told *a = &told.p[c];
        out.p[c] = a->is ? (V4){{a->r.s.c[0], a->r.s.c[1], a->r.s.c[2], a->right ? 1.f : -1.f}} : (V4){{1.f, 0.f, 0.f, 1.f}};
    }
    mem_close(&own);
    return out;
}
