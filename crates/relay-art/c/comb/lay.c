// What a hair is as triangles: a rod, a folded blade, a strip with a picture; and a pile as slices one over the other.
#include <float.h>
#include "comb/in.h"
#include "human/map.h"

static inline float sways(float u) { return 0.02f + 0.4f * u * u; }       // above 0 everywhere: nothing bumps into hair
static V3 way_at(const V3 *at, size_t j, size_t n) { return unit(sub(at[j + 1 < n ? j + 1 : j], at[j ? j - 1 : 0])); }

void comb_rod(Mem *m, CombMesh *k, const V3 *at, size_t n, float wide_, float blunt, uint32_t sides, CombTile tile, float own) {
    V3 side = v3(0.f, 0.f, 0.f);
    uint32_t last = 0;
    for (size_t j = 0; j + 1 < n; j++) {
        float u = (float)j / (float)(n - 1);
        V3 way = way_at(at, j, n), mid = at[j];
        side = unit(j ? sub(side, mul(way, dot(side, way))) : comb_across(way));
        if (len(side) < 0.5f) side = comb_across(way);
        // A blunt one is as wide as it is nearly to its end.
        if (blunt > 0.5f && j + 2 == n) { u = 0.96f; mid = lerp(at[j], at[n - 1], 0.94f); }
        float r = wide_ * 0.5f * (blunt > 0.5f ? 1.f : comb_mix(1.f, blunt, u * u));
        V3 o = cross(way, side);
        uint32_t ring = (uint32_t)k->at.n;
        for (uint32_t s = 0; s < sides; s++) {
            float a = (float)s / (float)sides * COMB_TURN;
            V3 out = add(mul(side, cosf(a)), mul(o, sinf(a)));
            comb_point(m, k, add(mid, mul(out, r)), out, sways(u));
        }
        if (j) for (uint32_t s = 0; s < sides; s++) {
            uint32_t t = (s + 1) % sides;
            float x0 = (float)s / (float)sides, x1 = (float)(s + 1) / (float)sides, v0 = (float)(j - 1) / (float)(n - 1);
            V2 a = comb_on(tile, x0, v0), b = comb_on(tile, x1, v0), c = comb_on(tile, x1, u), d = comb_on(tile, x0, u);
            const uint32_t one[3] = {last + s, last + t, ring + t}, two[3] = {last + s, ring + t, ring + s};
            comb_tri(m, k, one, (const V2[3]){a, b, c}, own);
            comb_tri(m, k, two, (const V2[3]){a, c, d}, own);
        }
        last = ring;
        if (j + 2 < n) continue;
        uint32_t tip = comb_point(m, k, at[n - 1], unit(add(way, mul(side, 0.2f))), sways(1.f));
        for (uint32_t s = 0; s < sides; s++) {
            const uint32_t one[3] = {ring + s, ring + (s + 1) % sides, tip};
            comb_tri(m, k, one, (const V2[3]){comb_on(tile, (float)s / (float)sides, u), comb_on(tile, (float)(s + 1) / (float)sides, u), comb_on(tile, 0.5f, 1.f)}, own);
        }
    }
}
/// Three points across, the middle one off by `fold` of its half width; one with a shape of its own ends in a point.
void comb_blade(Mem *m, CombMesh *k, const V3 *at, const V3 *up, size_t n, float wide_, float fold, bool shaped, CombTile tile, float own) {
    uint32_t last[3] = {0, 0, 0};
    float was = 0.f;
    for (size_t j = 0; j < n; j++) {
        float u = (float)j / (float)(n - 1), r = wide_ * 0.5f * (shaped ? (0.55f + 1.3f * u * (1.f - u)) * (1.f - u * u * u) : 1.f);
        V3 way = way_at(at, j, n), side = unit(cross(way, up[j]));
        if (len(side) < 0.5f) side = comb_across(way);
        V3 out = cross(side, way), lit = unit(add(out, mul(up[j], 0.8f)));
        uint32_t now[3];
        const bool end = shaped && j + 1 == n;
        for (int i = 0; i < 3; i++) {
            float x = (float)(i - 1);
            if (end && i) { now[i] = now[0]; continue; }
            V3 p = end ? at[j] : add(at[j], add(mul(side, x * r), mul(out, i == 1 ? 0.f : fold * r)));
            now[i] = comb_point(m, k, p, unit(add(lit, mul(side, x * 0.3f))), sways(u));
        }
        if (j) for (int i = 0; i < 2; i++) {
            float x0 = (float)i * 0.5f, x1 = x0 + 0.5f;
            V2 a = comb_on(tile, x0, was), b = comb_on(tile, x1, was), c = comb_on(tile, x1, u), d = comb_on(tile, x0, u);
            const uint32_t one[3] = {last[i], last[i + 1], now[i + 1]}, two[3] = {last[i], now[i + 1], now[i]};
            comb_tri(m, k, one, (const V2[3]){a, b, end ? comb_on(tile, 0.5f, 1.f) : c}, own);
            if (!end) comb_tri(m, k, two, (const V2[3]){a, c, d}, own);
        }
        memcpy(last, now, sizeof last);
        was = u;
    }
}
/// A lock of many hairs on a picture. bulge: how far its middle stands out of its sides, 0 flat, with two points across in place of three.
void comb_strip(Mem *m, CombMesh *k, const V3 *at, const V3 *up, size_t n, float wide_, float bulge, float roll, bool flip, CombTile tile, float own) {
    const int across = bulge > 0.f ? 2 : 1;
    uint32_t last[3] = {0, 0, 0};
    for (size_t j = 0; j < n; j++) {
        float u = (float)j / (float)(n - 1), r = wide_ * 0.5f * (0.8f + 0.2f * comb_ease(0.f, 0.35f, u));
        V3 way = way_at(at, j, n), side = unit(cross(way, up[j]));
        if (len(side) < 0.5f) side = comb_across(way);
        side = comb_turned(side, way, roll * comb_ease(0.f, 0.4f, u));
        V3 out = cross(side, way), lit = unit(add(out, up[j]));
        uint32_t now[3] = {0, 0, 0};
        for (int i = 0; i <= across; i++) {
            float x = across == 2 ? (float)(i - 1) : (float)(i * 2 - 1);
            V3 p = add(at[j], add(mul(side, x * r), mul(out, across == 2 && i == 1 ? bulge * r : 0.f)));
            now[i] = comb_point(m, k, p, unit(add(lit, mul(side, x * 0.45f))), sways(u));
        }
        if (j) for (int i = 0; i < across; i++) {
            float x0 = (float)i / (float)across, x1 = (float)(i + 1) / (float)across, v0 = (float)(j - 1) / (float)(n - 1);
            if (flip) { x0 = 1.f - x0; x1 = 1.f - x1; }
            V2 a = comb_on(tile, x0, v0), b = comb_on(tile, x1, v0), c = comb_on(tile, x1, u), d = comb_on(tile, x0, u);
            const uint32_t one[3] = {last[i], last[i + 1], now[i + 1]}, two[3] = {last[i], now[i + 1], now[i]};
            comb_tri(m, k, one, (const V2[3]){a, b, c}, own);
            comb_tri(m, k, two, (const V2[3]){a, c, d}, own);
        }
        memcpy(last, now, sizeof last);
    }
}

// ---- slices
/// Where it is on the tiles' grid, how much grows there and how much of the second colour it has; and its share of each corner of its triangle.
typedef struct { float c[4], w[3]; } Corner;
enum { CORNERS = 14, GROWS = 2, TONE = 3, LEAST = 35 };          // LEAST: in hundredths, less than which grows as nothing
/// What of a flat piece lies past a line across `axis`, on the side of `sign`.
static size_t clipped(const Corner *in, size_t n, int axis, float line, float sign, Corner *out) {
    size_t to = 0;
    for (size_t i = 0; i < n; i++) {
        const Corner *a = &in[i], *b = &in[(i + 1) % n];
        float da = (a->c[axis] - line) * sign, db = (b->c[axis] - line) * sign;
        if (da >= 0.f && to < CORNERS) out[to++] = *a;
        if ((da < 0.f) == (db < 0.f) || to >= CORNERS) continue;
        float t = da / (da - db);
        Corner c;
        for (int q = 0; q < 4; q++) c.c[q] = q == axis ? line : comb_mix(a->c[q], b->c[q], t);
        for (int q = 0; q < 3; q++) c.w[q] = comb_mix(a->w[q], b->w[q], t);
        out[to++] = c;
    }
    return to;
}
typedef struct { V3 at, up, lean; float high; } Base;
typedef struct { uint32_t of[3]; V2 on[3]; float own; } Piece;
LIST(Base, Bases);
LIST(Piece, Pieces);
/// The skin cut along a grid of tiles, then once for each slice, farther out and farther along the way it is combed each time. None shows its edge
/// where the pile ends: there it is as short as it is said to be.
Why comb_shells(Mem *m, const CombAsk *a, const CombGround *g, uint32_t slices, float tile, CombMesh *k) {
    if (!(tile > 0.f)) return "comb() has no size for its hairs";
    Bases base = {0};
    Pieces pieces = {0};
    Map3 seen = {0};
    const float grain = mostf(g->size * 2e-6f, tile * 1e-4f);
    for (uint32_t t = 0; t < g->tris.n; t++) {
        if (g->bare.n && AT(g->bare, t)) continue;
        const Tri3 *of = &AT(g->tree.tris, t);
        V3 raw = cross(sub(of->p[1], of->p[0]), sub(of->p[2], of->p[0]));
        if (!(len(raw) > 0.f)) continue;
        int z = fabsf(raw.c[2]) >= fabsf(raw.c[0]) && fabsf(raw.c[2]) >= fabsf(raw.c[1]) ? 2 : fabsf(raw.c[1]) >= fabsf(raw.c[0]) ? 1 : 0, x = z == 0 ? 1 : 0, y = z == 2 ? 1 : 2;
        Corner c[3];
        float lo[4] = {FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX}, hi[4] = {-FLT_MAX, -FLT_MAX, -FLT_MAX, -FLT_MAX};
        for (int i = 0; i < 3; i++) {
            const uint32_t v = AT(g->tris, t).v[i];
            c[i] = (Corner){{of->p[i].c[x] / tile, of->p[i].c[y] / tile, AT(g->grows, v), AT(g->mix, v)}, {i == 0, i == 1, i == 2}};
            for (int q = 0; q < 4; q++) { lo[q] = leastf(lo[q], c[i].c[q]); hi[q] = mostf(hi[q], c[i].c[q]); }
        }
        if (hi[0] - lo[0] > 4000.f || hi[1] - lo[1] > 4000.f) return "comb() as shells has too many hairs for so large a surface; say `density` lower";
        // Where one colour ends and the other begins it is cut, and where hair ends: a pile has its pattern to the hair, not to the triangle.
        const int sides = hi[TONE] - lo[TONE] > 0.35f ? 2 : 1;
        for (float i = floorf(lo[0]); i < hi[0]; i += 1.f) for (float j = floorf(lo[1]); j < hi[1]; j += 1.f) for (int side = 0; side < sides; side++) {
            Corner p[CORNERS], q[CORNERS];
            size_t n = clipped(c, 3, 0, i, 1.f, p);
            n = clipped(p, n, 0, i + 1.f, -1.f, q);
            n = clipped(q, n, 1, j, 1.f, p);
            n = clipped(p, n, 1, j + 1.f, -1.f, q);
            if (lo[GROWS] < (float)LEAST / 100.f) { n = clipped(q, n, GROWS, (float)LEAST / 100.f, 1.f, p); memcpy(q, p, n * sizeof *q); }
            if (sides > 1) { n = clipped(q, n, TONE, 0.5f, side ? 1.f : -1.f, p); memcpy(q, p, n * sizeof *q); }
            if (n < 3) continue;
            uint32_t id[CORNERS];
            float grows = 0.f, tone = 0.f;
            for (size_t v = 0; v < n; v++) {
                CombSpot s = comb_spot(g, t, q[v].w);
                float high = a->length * s.length * withinf(s.grows * 1.5f, 0.f, 1.f), lift = withinf(a->lift * s.lift * (1.f - 0.5f * a->wet), 4.f, 90.f) * COMB_TURN / 360.f;
                V3 lies = comb_lies(a, g, &s);
                Base b = {s.at, s.up, add(mul(lies, cosf(lift)), v3(0.f, 0.f, -0.35f * a->fall)), high * mostf(sinf(lift), 0.2f)};
                b.lean = mul(b.lean, high);
                grows = mostf(grows, high);
                tone += s.mix / (float)n;
                uint32_t key[3];
                for (int w = 0; w < 3; w++) key[w] = (uint32_t)(int32_t)withinf(roundf(s.at.c[w] / grain), -2e9f, 2e9f);
                id[v] = map_get(&seen, key[0], key[1], key[2]);
                if (id[v] == UINT32_MAX || dot(AT(base, id[v]).up, b.up) < 0.98f) {
                    id[v] = (uint32_t)base.n;
                    PUSH(m, base, b);
                    map_set(m, &seen, key[0], key[1], key[2], id[v]);
                }
            }
            if (grows < a->length * 0.03f) continue;
            if (sides > 1) tone = side ? hi[TONE] : lo[TONE];
            for (size_t v = 1; v + 1 < n; v++) {
                Piece one = {{id[0], id[v], id[v + 1]}, {{{q[0].c[0] - i, q[0].c[1] - j}}, {{q[v].c[0] - i, q[v].c[1] - j}}, {{q[v + 1].c[0] - i, q[v + 1].c[1] - j}}}, withinf(tone, 0.f, 1.f)};
                if (one.of[0] != one.of[1] && one.of[1] != one.of[2] && one.of[2] != one.of[0]) PUSH(m, pieces, one);
            }
        }
        if (pieces.n * slices > 6000000) return "comb() as shells comes to over 6 million triangles; say `density` lower or `tris`";
    }
    for (uint32_t s = 0; s < slices; s++) {
        float u = (float)s / (float)(slices - 1), h = 0.015f + 0.965f * u;
        // Of two or three the upper one is where hair is still close: its tips alone would leave the dark of the roots.
        CombTile at = comb_tile(COMB_OF_SLICES, COMB_SHELLS, (uint32_t)((slices > 3 ? u : u * 0.35f) * (float)(COMB_SLICES - 1) + 0.5f));
        uint32_t first = (uint32_t)k->at.n;
        for (size_t i = 0; i < base.n; i++) {
            const Base *b = &AT(base, i);
            comb_point(m, k, add(b->at, add(mul(b->up, b->high * h), mul(b->lean, h * sqrtf(h)))), unit(add(b->up, mul(b->lean, 0.35f * u / mostf(b->high, 1e-9f)))), sways(u * 0.7f));
        }
        for (size_t i = 0; i < pieces.n; i++) {
            const Piece *p = &AT(pieces, i);
            const uint32_t v[3] = {first + p->of[0], first + p->of[1], first + p->of[2]};
            comb_tri(m, k, v, (const V2[3]){comb_on(at, p->on[0].c[0], p->on[0].c[1]), comb_on(at, p->on[1].c[0], p->on[1].c[1]), comb_on(at, p->on[2].c[0], p->on[2].c[1])}, p->own);
        }
    }
    return NULL;
}
