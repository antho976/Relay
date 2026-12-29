// src/tex/rim.rs in C.
#include "paint/rim.h"
#include <float.h>
#include "base/sort.h"

/// A length of an edge: from where, how far, how sharp it is (`keen`), which way it stands out, and how far to its sides it is still on
/// it: half a step of a round made of several, or each step would be an edge and a rod would be striped.
typedef struct { V3 a, e, n; float by, sharp, half; } Rim;
LIST(Rim, RimList);
typedef struct { int32_t at[3]; uint32_t last, from, n; } Cell;       // `last`: one more than the last length put in it
LIST(Cell, Cells);
typedef struct { RimList segs; Cells cells; Ids spots, in; } Lot;
struct Rims { float cell, reach; Lot of[2]; };

/// How sharp an edge is that is a part of such a round: 1 for a corner, a half at a millimetre. And back again.
static float keen(float r) { return 1.f / (1.f + r * 1e3f); }
static float round_of(float sharp) { return (1.f / sharp - 1.f) * 1e-3f; }

static inline size_t cell_spot(const Lot *l, const int32_t at[3]) {
    uint64_t h = ((uint64_t)(uint32_t)at[0] * 0x9e3779b97f4a7c15u ^ (uint64_t)(uint32_t)at[1]) * 0xd6e8feb86659fd93u;
    h = ((h ^ h >> 32) ^ (uint64_t)(uint32_t)at[2]) * 0x9e3779b97f4a7c15u;
    size_t mask = l->spots.n - 1;
    for (size_t i = (size_t)(h ^ h >> 32) & mask;; i = (i + 1) & mask) {
        uint32_t c = l->spots.p[i];
        if (c == UINT32_MAX || memcmp(l->cells.p[c].at, at, 12) == 0) return i;
    }
}
static void spots_sized(Mem *m, Lot *l, size_t n) {
    SIZED(m, l->spots, n);
    FILL(l->spots, UINT32_MAX);
    for (uint32_t c = 0; c < l->cells.n; c++) l->spots.p[cell_spot(l, l->cells.p[c].at)] = c;
}
static void lay(Mem *m, Lot *l, float cell, float reach) {
    Mem own;
    mem_open(&own);
    Edges pairs = {0};               // a cell, and a length that comes by it
    spots_sized(m, l, 64);
    // Steps: an edge past that is as if it were none, or a point far out in space would take all memory there is. A step takes 600 bytes, and the most
    // seen of the recipes is 670,000 (a robot's): four million are 2.5 GB, where 2^26 were 40.
    size_t left = (size_t)1 << 22;
    for (uint32_t i = 0; i < l->segs.n; i++) {
        const Rim *s = &l->segs.p[i];
        size_t n = place((double)mostf(ceilf(len(s->e) / cell * 2.f), 1.f));
        if (n > left) continue;
        left -= n;
        // As far again as half a step: between two of them it is no farther off.
        float r = reach + cell * 0.25f;
        for (size_t k = 0; k <= n; k++) {
            V3 p = add(s->a, mul(s->e, (float)k / (float)n));
            int32_t lo[3], hi[3];
            for (int j = 0; j < 3; j++) { lo[j] = to_i32(floorf((p.c[j] - r) / cell)); hi[j] = to_i32(floorf((p.c[j] + r) / cell)); }
            for (int64_t a = lo[0]; a <= hi[0]; a++) for (int64_t b = lo[1]; b <= hi[1]; b++) for (int64_t c = lo[2]; c <= hi[2]; c++) {
                int32_t at[3] = {(int32_t)a, (int32_t)b, (int32_t)c};
                uint32_t *of = &l->spots.p[cell_spot(l, at)];
                if (*of == UINT32_MAX) {
                    if ((l->cells.n + 1) * 2 > l->spots.n) { spots_sized(m, l, l->spots.n * 2); of = &l->spots.p[cell_spot(l, at)]; }
                    *of = (uint32_t)l->cells.n;
                    PUSH(m, l->cells, (Cell){{at[0], at[1], at[2]}, 0, 0, 0});
                }
                Cell *in = &l->cells.p[*of];
                if (in->last == i + 1) continue;
                in->last = i + 1;
                in->n++;
                PUSH(&own, pairs, (Edge){{*of, i}});
            }
        }
    }
    uint32_t all = 0;
    for (size_t c = 0; c < l->cells.n; c++) { l->cells.p[c].from = all; all += l->cells.p[c].n; l->cells.p[c].n = 0; }
    SIZED(m, l->in, all);
    for (size_t i = 0; i < pairs.n; i++) { Cell *c = &l->cells.p[pairs.p[i].v[0]]; l->in.p[c->from + c->n++] = pairs.p[i].v[1]; }
    mem_close(&own);
}

typedef struct { const Mesh *m; Ids face; Keyeds *by; int which; } Siding;
static inline int32_t key_of(float x) { double r = round((double)x * 1e6); return r >= 2147483647. ? INT32_MAX : r <= -2147483648. ? INT32_MIN : r != r ? 0 : (int32_t)r; }
static inline uint32_t after(const Mesh *m, uint32_t f, uint32_t c) { return c + 1 == m->from.p[f + 1] ? m->from.p[f] : c + 1; }
/// The two ends of a side, the lower first.
static void side_key(const Siding *w, uint32_t c, int32_t k[6]) {
    int32_t p[2][3];
    uint32_t v[2] = {w->m->corners.p[c], w->m->corners.p[after(w->m, w->face.p[c], c)]};
    for (int e = 0; e < 2; e++) for (int j = 0; j < 3; j++) p[e][j] = key_of(AT(w->m->at, v[e]).c[j]);
    int first = 0;
    for (int j = 2; j >= 0; j--) if (p[0][j] != p[1][j]) first = p[0][j] > p[1][j];
    memcpy(k, p[first], 12);
    memcpy(k + 3, p[!first], 12);
}
static void side_keys(void *of, size_t from, size_t to) {
    Siding *w = of;
    for (size_t i = from; i < to; i++) {
        int32_t k[6];
        side_key(w, w->by->p[i].v, k);
        w->by->p[i].key = (uint64_t)((uint32_t)k[w->which * 2] ^ 0x80000000u) << 32 | ((uint32_t)k[w->which * 2 + 1] ^ 0x80000000u);
    }
}

Rims *rim_new(Mem *m, const Mesh *mesh, double reach_, unsigned threads) {
    float reach = (float)reach_;
    size_t got = 0;
    Rims *all = mem_grow(m, NULL, &got, 1, sizeof *all);
    *all = (Rims){.cell = reach, .reach = reach};
    Mem own;
    mem_open(&own);
    // Each side of each face, by where its ends are: one point may be there several times, once for each seam. The last numbers first:
    // each sorting keeps what is alike in the order it was in.
    Keyeds by = {0}, spare = {0};
    Siding w = {.m = mesh, .by = &by};
    SIZED(&own, by, mesh->corners.n);
    SIZED(&own, w.face, mesh->corners.n);
    for (uint32_t f = 0; f < faces_of(mesh); f++) for (uint32_t c = mesh->from.p[f]; c < mesh->from.p[f + 1]; c++) { AT(w.face, c) = f; by.p[c] = (Keyed){0, c}; }
    for (w.which = 2; w.which >= 0; w.which--) { share(by.n, 4096, threads, side_keys, &w); sort_keyed(&own, &by, &spare, threads); }
    int32_t key[6] = {0}, next[6] = {0};
    for (size_t i = 0, j; i < by.n; i = j) {
        if (!i) side_key(&w, by.p[0].v, key);
        for (j = i + 1; j < by.n; j++) { side_key(&w, by.p[j].v, next); if (memcmp(key, next, sizeof key)) break; }
        memcpy(key, next, sizeof key);
        if (j - i != 2) continue;
        uint32_t c = by.p[i].v, f = w.face.p[c], g = w.face.p[by.p[i + 1].v];
        V3 n = unit(face_way(mesh, f)), o = unit(face_way(mesh, g));
        float turn = acosf(withinf(dot(n, o), -1.f, 1.f));
        if (turn < 0.12f) continue;
        V3 a = mesh->at.p[mesh->corners.p[c]], b = mesh->at.p[mesh->corners.p[after(mesh, f, c)]], e = sub(b, a);
        float l = len(e);
        if (l < 1e-7f) continue;
        // How far a face goes from the edge, and whether that is below the other's plane.
        float wide_[2] = {0.f, 0.f}, below = 0.f;
        for (int k = 0; k < 2; k++) for (uint32_t x = mesh->from.p[k ? g : f]; x < mesh->from.p[(k ? g : f) + 1]; x++) {
            V3 d = sub(mesh->at.p[mesh->corners.p[x]], a);
            wide_[k] = mostf(wide_[k], len(cross(d, e)) / l);
            if (k) { float z = dot(n, d); if (fabsf(z) > fabsf(below)) below = z; }
        }
        // The round it is a part of. The last step of one has a side beside it, and that is no part of the round.
        float thin = leastf(wide_[0], wide_[1]), broad = mostf(wide_[0], wide_[1]), r = thin / turn;
        if (turn <= 0.95f && r > reach * 2.2f) continue;
        V3 s = add(n, o);
        float k = len(s);
        Rim seg = {a, e, k > 1e-6f ? mul(s, 1.f / k) : n, 1.f / (l * l), turn > 0.95f ? 1.f : keen(r), turn < 0.6f && broad < thin * 3.f ? thin * 0.5f : 0.f};
        PUSH(m, all->of[below < 0.f ? 0 : 1].segs, seg);
    }
    lay(m, &all->of[0], all->cell, all->reach);
    lay(m, &all->of[1], all->cell, all->reach);
    mem_close(&own);
    return all;
}
size_t rim_count(const Rims *r, bool low) { return r->of[low].segs.n; }

RimNear rim_near(const Rims *r, V3 p, V3 n) {
    RimNear out;
    int32_t at[3];
    for (int k = 0; k < 3; k++) at[k] = to_i32(floorf(p.c[k] / r->cell));
    for (int k = 0; k < 2; k++) {
        const Lot *l = &r->of[k];
        float best = FLT_MAX, sharp = 0.f;
        uint32_t c = l->spots.p[cell_spot(l, at)];
        if (c != UINT32_MAX) for (uint32_t i = l->cells.p[c].from, to = i + l->cells.p[c].n; i < to; i++) {
            const Rim *s = &l->segs.p[l->in.p[i]];
            // The edge of another thing that lies near, or of the far side, is not this one's.
            if (dot(s->n, n) < 0.25f) continue;
            V3 w = sub(p, s->a);
            float d = mostf(len(sub(w, mul(s->e, withinf(dot(w, s->e) * s->by, 0.f, 1.f)))) - s->half, 0.f);
            // Of two as near as each other the sharper; a dull one farther off does not hide it.
            if (d < r->reach && (1.f - d / r->reach) * s->sharp > (1.f - leastf(best / r->reach, 1.f)) * sharp) { best = d; sharp = s->sharp; }
        }
        out.of[k].off = best;
        out.of[k].sharp = sharp;
    }
    return out;
}
float rim_much(double reach, bool low, const RimNear *near) {
    float r = (float)reach, d = near->of[low].off, sharp = near->of[low].sharp;
    return sharp > 0.f ? mostf(1.f - d / r, 0.f) * withinf((2.2f - round_of(sharp) / r) / 0.8f, 0.f, 1.f) : 0.f;
}
