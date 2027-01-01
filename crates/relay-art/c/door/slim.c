// Needles that thinning leaves: the edge between a needle and what lies beside it is laid the other way, where the skin stays as it is by that.
#include "door/door.h"

static bool same(const Data *d, size_t a, size_t b) {
    switch (d->kind) {
        case OF_F32: return AT(d->f32, a) == AT(d->f32, b);
        case OF_V2: return !memcmp(&AT(d->v2, a), &AT(d->v2, b), sizeof(V2));
        case OF_V3: return !memcmp(&AT(d->v3, a), &AT(d->v3, b), sizeof(V3));
        case OF_RGBA8: return !memcmp(&AT(d->rgba, a), &AT(d->rgba, b), sizeof(Rgba));
        default: return AT(d->u32, a) == AT(d->u32, b);
    }
}
static void put(Data *d, size_t to, size_t from) {
    switch (d->kind) {
        case OF_F32: AT(d->f32, to) = AT(d->f32, from); break;
        case OF_V2: AT(d->v2, to) = AT(d->v2, from); break;
        case OF_V3: AT(d->v3, to) = AT(d->v3, from); break;
        case OF_RGBA8: AT(d->rgba, to) = AT(d->rgba, from); break;
        default: AT(d->u32, to) = AT(d->u32, from); break;
    }
}
/// How many times as long as high a triangle is.
static float slim(V3 a, V3 b, V3 c) {
    const float l = mostf(len(sub(b, a)), mostf(len(sub(c, b)), len(sub(a, c)))), area = len(cross(sub(b, a), sub(c, a)));
    return area > 0.f ? l * l / area : INFINITY;
}
static V3 way(V3 a, V3 b, V3 c) { return unit(cross(sub(b, a), sub(c, a))); }
/// Whether an edge from `a` to `b` is there already.
static bool joined(const EdgeMap *e, const Ids *first, const Ids *all, uint32_t a, uint32_t b) {
    for (uint32_t i = AT(*first, a); i < AT(*first, a + 1); i++) { const uint32_t *v = AT(e->ends, AT(*all, i)).v; if (v[0] == b || v[1] == b) return true; }
    return false;
}

/// How far apart the lines of a to b and of c to d are, four points that are two triangles on one edge: as far does the skin go there if the other is its edge.
static float apart(V3 a, V3 b, V3 c, V3 d) {
    const V3 n = cross(sub(b, a), sub(d, c));
    const float l = len(n);
    return l > 0.f ? fabsf(dot(n, sub(c, a))) / l : 0.f;
}

void door_slim(Mesh *s, float off, unsigned threads) {
    enum { ROUNDS = 12 };
    static const float THIN = 8.f, BETTER = .7f, TILT = .94f;       // 20 degrees
    static const float SHARE = .004f;       // of the shorter of the two edges, where nobody said how far the skin may go
    const size_t faces = faces_of(s);
    if (s->corners.n != faces * 3) return;
    for (int round = 0; round < ROUNDS; round++) {
        Mem own;
        mem_open(&own);
        const EdgeMap e = edges_of(&own, s, threads);
        Ids first = {0}, all = {0};                 // the edges at each point
        SIZED(&own, first, s->at.n + 2);
        FILL(first, 0);
        for (size_t i = 0; i < e.ends.n; i++) for (int k = 0; k < 2; k++) AT(first, AT(e.ends, i).v[k] + 2)++;
        for (size_t i = 2; i < first.n; i++) AT(first, i) += AT(first, i - 1);
        SIZED(&own, all, e.ends.n * 2);
        for (size_t i = 0; i < e.ends.n; i++) for (int k = 0; k < 2; k++) AT(all, AT(first, AT(e.ends, i).v[k] + 1)++) = (uint32_t)i;
        Flags met = {0}, held = {0};                // turned in this round: a triangle, and a point that has a new edge
        SIZED(&own, met, faces); FILL(met, 0);
        SIZED(&own, held, s->at.n); FILL(held, 0);
        size_t n = 0;
        for (size_t i = 0; i < e.ends.n; i++) {
            uint32_t f[2];
            if (!edge_twins(&e, i, f) || f[0] == f[1] || AT(met, f[0]) || AT(met, f[1])) continue;
            // The corners of both: at a, at b, and the one across, a to b being the first's way round.
            size_t at[2][3];
            bool sound = true;
            for (int q = 0; q < 2; q++) {
                size_t k = 0;
                while (k < 3) { const uint32_t x = AT(s->corners, f[q] * 3 + k), y = AT(s->corners, f[q] * 3 + (k + 1) % 3); if ((x == AT(e.ends, i).v[0] && y == AT(e.ends, i).v[1]) || (x == AT(e.ends, i).v[1] && y == AT(e.ends, i).v[0])) break; k++; }
                if (k == 3) { sound = false; break; }
                at[q][q] = f[q] * 3 + k; at[q][1 - q] = f[q] * 3 + (k + 1) % 3; at[q][2] = f[q] * 3 + (k + 2) % 3;
            }
            if (!sound || AT(s->corners, at[0][0]) != AT(s->corners, at[1][0]) || AT(s->corners, at[0][1]) != AT(s->corners, at[1][1])) continue;
            const uint32_t a = AT(s->corners, at[0][0]), b = AT(s->corners, at[0][1]), c = AT(s->corners, at[0][2]), d = AT(s->corners, at[1][2]);
            if (c == d || AT(held, c) || AT(held, d)) continue;
            const V3 A = AT(s->at, a), B = AT(s->at, b), C = AT(s->at, c), D = AT(s->at, d);
            const float s0 = slim(A, B, C), s1 = slim(B, A, D), was = mostf(s0, s1);
            if (!(was > THIN) || !(mostf(slim(A, D, C), slim(D, B, C)) < BETTER * was)) continue;
            // A needle has no way of its own: what lies beside it has.
            const V3 is = s0 > s1 ? way(B, A, D) : way(A, B, C), n0 = way(A, D, C), n1 = way(D, B, C);
            if (!(dot(is, n0) > TILT) || !(dot(is, n1) > TILT)) continue;
            // Long triangles hardly tilt and still go deep: an edge from the foot of a board's rounding to its far side lies inside it.
            if (apart(A, B, C, D) > (off > 0.f ? off : SHARE * leastf(len(sub(B, A)), len(sub(D, C))))) continue;
            // Not across a seam of its picture, a shade or a stuff.
            for (size_t l = 0; sound && l < s->layers.n; l++) {
                const Layer *x = &AT(s->layers, l);
                if (x->by == BY_FACE) sound = same(&x->data, f[0], f[1]);
                if (x->by == BY_CORNER) sound = same(&x->data, at[0][0], at[1][0]) && same(&x->data, at[0][1], at[1][1]);
            }
            if (!sound || joined(&e, &first, &all, c, d)) continue;
            // a b c and b a d become a d c and b c d.
            for (size_t l = 0; l < s->layers.n; l++) {
                Layer *x = &AT(s->layers, l);
                if (x->by != BY_CORNER) continue;
                put(&x->data, at[0][1], at[1][2]);
                put(&x->data, at[1][0], at[0][2]);
            }
            AT(s->corners, at[0][1]) = d;
            AT(s->corners, at[1][0]) = c;
            AT(met, f[0]) = AT(met, f[1]) = 1;
            AT(held, c) = AT(held, d) = 1;
            n++;
        }
        mem_close(&own);
        if (!n) return;
    }
}
