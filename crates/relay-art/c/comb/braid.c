// Hair gathered to a line and along it: a tail, a rope, a plait, a tassel, a broom, a bun where the line winds up. Tied where it is said to be.
#include "comb/in.h"

typedef struct { V3s at, side, out; float long_; } Way;         // even steps, with what is beside and out of it
static V3 curved(V3s p, size_t i, float t) {
    V3 a = AT(p, i ? i - 1 : 0), b = AT(p, i), c = AT(p, i + 1), d = AT(p, i + 2 < p.n ? i + 2 : p.n - 1), o;
    for (int k = 0; k < 3; k++) o.c[k] = b.c[k] + 0.5f * t * (c.c[k] - a.c[k] + t * (2.f * a.c[k] - 5.f * b.c[k] + 4.f * c.c[k] - d.c[k] + t * (3.f * (b.c[k] - c.c[k]) + d.c[k] - a.c[k])));
    return o;
}
static Way way_of_(Mem *m, V3s path, size_t steps) {
    Way w = {0};
    V3s fine = {0};
    Floats upto = {0};
    PUSH(m, fine, AT(path, 0));
    PUSH(m, upto, 0.f);
    for (size_t i = 0; i + 1 < path.n; i++) for (int j = 1; j <= 12; j++) {
        V3 p = curved(path, i, (float)j / 12.f);
        w.long_ += len(sub(p, AT(fine, fine.n - 1)));
        PUSH(m, fine, p);
        PUSH(m, upto, w.long_);
    }
    V3 side = v3(0.f, 0.f, 0.f);
    size_t q = 0;
    for (size_t j = 0; j <= steps; j++) {
        float x = w.long_ * (float)j / (float)steps;
        while (q + 2 < fine.n && AT(upto, q + 1) < x) q++;
        float d = AT(upto, q + 1) - AT(upto, q);
        PUSH(m, w.at, lerp(AT(fine, q), AT(fine, q + 1), d > 0.f ? withinf((x - AT(upto, q)) / d, 0.f, 1.f) : 0.f));
    }
    for (size_t j = 0; j <= steps; j++) {
        V3 go = unit(sub(AT(w.at, j < steps ? j + 1 : j), AT(w.at, j ? j - 1 : 0)));
        side = j ? unit(sub(side, mul(go, dot(side, go)))) : comb_across(go);
        if (len(side) < 0.5f) side = comb_across(go);
        PUSH(m, w.side, side);
        PUSH(m, w.out, cross(go, side));
    }
    return w;
}
/// The place at a share of it, `x` to the side and `y` out.
static V3 beside(const Way *w, float u, float x, float y, V3 *away) {
    float t = withinf(u, 0.f, 1.f) * (float)(w->at.n - 1);
    size_t i = place((double)t);
    i = i + 1 < w->at.n ? i : w->at.n - 2;
    t -= (float)i;
    V3 off = add(mul(lerp(AT(w->side, i), AT(w->side, i + 1), t), x), mul(lerp(AT(w->out, i), AT(w->out, i + 1), t), y));
    if (away) *away = off;
    return add(lerp(AT(w->at, i), AT(w->at, i + 1), t), off);
}
/// How wide it is there, a share of its widest: thinner where it is bound, fuller between.
static float bound(const CombAsk *a, float u, float long_, float wide_) {
    float r = 1.f;
    for (size_t i = 0; i < a->tied.n; i++) {
        float d = (u - AT(a->tied, i)) * long_ / mostf(wide_, 1e-6f);
        r *= 1.f - 0.5f * expf(-d * d * 5.f);
    }
    return r;
}
static float full_at(const CombAsk *a, float u) {
    // What keeps together ends in a point, what goes apart is widest at its end.
    if (a->clump < 0.f || a->sort == COMB_BRISTLE) return comb_mix(0.7f, 1.f, comb_ease(0.f, 0.8f, u));
    return comb_mix(0.7f, 1.f, comb_ease(0.f, 0.25f, u)) * comb_mix(1.f, 0.3f, comb_ease(0.45f, 1.f, u));
}
enum { MOST_STEPS = 24 };
/// Loose hair along the way from `from` to its end.
static uint32_t loose(Mem *m, const CombAsk *a, const Way *w, float from, float r, uint32_t many, bool strands, uint32_t own, CombMesh *k, float *longest) {
    size_t n = strands ? 5 : 7;
    float bends = w->long_ / mostf(r, 1e-6f);
    n = bends > 30.f ? n + 5 : n;
    for (uint8_t l = 0; l < a->level; l++) n = n > 4 ? (n * 2 + 2) / 3 : n;
    uint32_t made = 0;
    for (uint32_t i = 0; i < many; i++) {
        uint32_t id = own * 65536 + i;
        float share_ = ((float)i + 0.5f) / (float)many, turn = (float)i * 2.399963f, far = strands ? sqrtf(share_) : 0.45f + 0.5f * share_, end = 1.f - (1.f - from) * a->uneven * comb_luck(a->seed, id, 51), phase = comb_luck(a->seed, id, 52) * COMB_TURN;
        V3 at[MOST_STEPS], up[MOST_STEPS];
        for (size_t j = 0; j < n; j++) {
            float v = (float)j / (float)(n - 1), u = comb_mix(from, end, v), rr = r * full_at(a, v) * bound(a, u, w->long_, r) * far, wave = a->wave * r * 0.25f * sinf(phase + v * 7.f) * v, spin = a->curl > 0.f ? v * w->long_ * (1.f - from) * a->turns * COMB_TURN : 0.f, wild = a->frizz * r * 1.2f * v * v;
            float x = cosf(turn) * rr + wave + a->curl * cosf(phase + spin) * v + wild * comb_side(a->seed, id, 53), y = sinf(turn) * rr + a->curl * sinf(phase + spin) * v + wild * comb_side(a->seed, id, 54);
            V3 away;
            at[j] = beside(w, u, x, y, &away);
            up[j] = unit(away);
            if (len(up[j]) < 0.5f) up[j] = v3(0.f, 0.f, 1.f);
        }
        float tone = 0.f;
        if (strands) comb_rod(m, k, at, n, a->wide * (0.75f + 0.5f * comb_luck(a->seed, id, 55)), a->sort == COMB_BRISTLE ? 1.f : 0.25f, 3, comb_tile(COMB_OF_HAIR, COMB_STRANDS, i), tone);
        else comb_strip(m, k, at, up, n, r * (a->level ? 1.5f : 1.05f), a->level ? 0.f : 0.35f, 0.25f * comb_side(a->seed, id, 56), i % 2 == 1, comb_tile(COMB_OF_HAIR, COMB_STRIPS, i), tone);
        *longest = mostf(*longest, w->long_ * (end - from));
        made++;
    }
    return made;
}
/// A round body along the way, to a share of it: what is behind loose strips, and a rope of a plait.
typedef struct { const CombAsk *a; const Way *w; float r, from, to; uint32_t ropes, rope; float turns; } Laid;
static V3 rope_mid(const Laid *o, float u, V3 *away) {
    float r = o->r * bound(o->a, u, o->w->long_, o->r), x = 0.f, y = 0.f, turn = (u - o->from) * o->turns * COMB_TURN + (float)o->rope * COMB_TURN / (float)(o->ropes ? o->ropes : 1);
    if (o->ropes == 3) { x = sinf(turn) * 0.6f * r; y = sinf(2.f * turn) * 0.3f * r; }          // over and under, as three are laid
    else if (o->ropes) { x = cosf(turn) * 0.5f * r; y = sinf(turn) * 0.5f * r; }
    return beside(o->w, u, x, y, away);
}
static void rope(Mem *m, const Laid *o, size_t steps, uint32_t sides, float slim, CombMesh *k) {
    V3 side = v3(0.f, 0.f, 0.f);
    uint32_t last = 0;
    float was = 0.f;
    CombTile tile = comb_tile(COMB_OF_HAIR, COMB_STRANDS, 0);
    for (size_t j = 0; j <= steps; j++) {
        float u = comb_mix(o->from, o->to, (float)j / (float)steps), e = (o->to - o->from) / (float)steps * 0.5f;
        V3 mid = rope_mid(o, u, NULL), go = unit(sub(rope_mid(o, leastf(u + e, 1.f), NULL), rope_mid(o, mostf(u - e, 0.f), NULL)));
        side = j ? unit(sub(side, mul(go, dot(side, go)))) : comb_across(go);
        if (len(side) < 0.5f) side = comb_across(go);
        V3 out = cross(go, side);
        float taper = o->ropes ? comb_mix(1.f, 0.72f, u) : full_at(o->a, (float)j / (float)steps), r = o->r * slim * taper * bound(o->a, u, o->w->long_, o->r) * (j == steps ? 0.35f : 1.f);
        uint32_t ring = (uint32_t)k->at.n;
        for (uint32_t s = 0; s <= sides; s++) {
            float a = (float)s / (float)sides * COMB_TURN;
            V3 n = add(mul(side, cosf(a)), mul(out, sinf(a)));
            comb_point(m, k, add(mid, mul(n, r)), n, 0.02f + 0.2f * u);
        }
        if (j) for (uint32_t s = 0; s < sides; s++) {
            float x0 = (float)s / (float)sides, x1 = (float)(s + 1) / (float)sides;
            V2 a = comb_on(tile, x0, was), b = comb_on(tile, x1, was), c = comb_on(tile, x1, u), d = comb_on(tile, x0, u);
            const uint32_t one[3] = {last + s, last + s + 1, ring + s + 1}, two[3] = {last + s, ring + s + 1, ring + s};
            comb_tri(m, k, one, (const V2[3]){a, b, c}, 0.f);
            comb_tri(m, k, two, (const V2[3]){a, c, d}, 0.f);
        }
        last = ring;
        was = u;
    }
}
/// Hair of the skin to where the line begins: along the skin, a little higher the nearer it comes.
static uint32_t gathered(Mem *m, const CombAsk *a, const CombGround *g, CombSpots roots, V3 to, V3 go, float r, bool strands, CombMesh *k, float *longest) {
    enum { N = 7 };
    uint32_t made = 0;
    for (uint32_t i = 0; i < roots.n; i++) {
        const CombSpot *s = &AT(roots, i);
        V3 at[N], up[N], way = sub(s->at, to);
        float far = len(way);
        if ((a->reach > 0.f && far > a->reach) || far < r * 0.5f) continue;
        // It comes in at the side it comes from.
        V3 in = add(to, mul(unit(sub(way, mul(go, dot(way, go)))), r * 0.55f));
        in = add(in, mul(go, r * 0.3f));
        for (size_t j = 0; j < N; j++) {
            float u = (float)j / (float)(N - 1), d;
            V3 p = lerp(s->at, in, u);
            CombSpot q;
            up[j] = s->up;
            if (comb_nearest(g, p, far + r, &q, &d)) {
                float high = dot(sub(p, q.at), q.up), need = leastf(a->lock * 0.15f, r * 0.3f) * (0.3f + 0.7f * comb_luck(a->seed, i, 61)) + r * 0.3f * u * u;
                if (j && high < need) p = add(p, mul(q.up, need - high));
                up[j] = q.up;
            }
            at[j] = p;
        }
        if (strands) comb_rod(m, k, at, N, a->wide, 0.8f, 3, comb_tile(COMB_OF_HAIR, COMB_STRANDS, i), s->mix);
        else comb_strip(m, k, at, up, N, a->lock * 1.3f, a->level ? 0.f : 0.2f, 0.2f * comb_side(a->seed, i, 62), i % 2 == 1, comb_tile(COMB_OF_HAIR, COMB_STRIPS, i), s->mix);
        *longest = mostf(*longest, far);
        made++;
    }
    return made;
}
void comb_tails(Mem *m, const CombAsk *a, const CombGround *g, uint32_t tris, unsigned threads, CombMesh *k, CombCost *cost) {
    (void)threads;
    double area = comb_area(m, g, NULL, NULL);
    const bool strands = a->how == COMB_STRANDS;
    size_t lines = a->into.n;
    for (size_t t = 0; t < lines; t++) {
        V3s path = AT(a->into, t);
        if (path.n < 2) continue;
        float rough_ = 0.f;
        for (size_t i = 0; i + 1 < path.n; i++) rough_ += len(sub(AT(path, i + 1), AT(path, i)));
        if (!(rough_ > 0.f)) continue;
        float r = a->thick > 0.f ? a->thick * 0.5f : leastf(rough_ * 0.07f, a->lock * 1.5f), pitch = r * (a->plait == 3 ? 6.5f : 5.f), turns = rough_ / pitch;
        const float coarse = a->level ? 1.f / (float)(1 + a->level) : 1.f, ends = a->tied.n ? AT(a->tied, a->tied.n - 1) : 0.88f, stop = a->plait ? withinf(ends, 0.2f, 1.f) : 0.f;
        size_t steps = (size_t)withinf(a->plait ? turns * stop * 10.f * coarse : 12.f * coarse, 6.f, 400.f);
        Way w = way_of_(m, path, steps * 2 > 48 ? steps * 2 : 48);
        uint32_t own = (uint32_t)t + 1;
        // Each its share of the triangles: a third for what is gathered, the rest for what hangs.
        float room = (float)tris / (float)lines;
        if (a->plait) {
            uint32_t sides = a->level ? 5 : 8;
            for (uint32_t i = 0; i < a->plait; i++) {
                Laid o = {a, &w, r, 0.f, stop, a->plait, i, w.long_ / pitch};
                rope(m, &o, steps, sides, a->plait == 2 ? 0.55f : a->plait == 3 ? 0.46f : 0.8f / sqrtf((float)a->plait), k);
            }
        } else if (!strands) {
            Laid o = {a, &w, r, 0.f, 0.9f, 0, 0, 0.f};
            rope(m, &o, steps, a->level ? 5 : 8, 0.62f, k);
        }
        if (stop < 0.995f) {
            float each = strands ? 27.f : a->level ? 12.f : 28.f, many = strands ? a->n ? (float)a->n / (float)lines : 3.14159f * r * r * mostf(a->density, 1.f) : a->plait ? 7.f : 22.f;
            float most_ = room * 0.7f / each;
            if (many > most_) { many = most_; cost->fewer = cost->fewer || !a->level; }
            uint32_t made = loose(m, a, &w, a->plait ? stop - 0.01f : 0.f, a->plait ? r * 0.75f : r, (uint32_t)mostf(many, 3.f), strands, own, k, &cost->longest);
            cost->locks += made;
            if (strands) cost->hairs += made;
        }
        if (area > 0.) {
            float want = strands ? (float)area * a->density * 0.25f : (float)area * a->cover / mostf(a->lock * a->lock * 2.6f, 1e-9f), most_ = room * 0.45f / (strands ? 33.f : a->level ? 12.f : 24.f);
            CombSpots roots = comb_sown(m, g, NULL, place((double)mostf(leastf(want, most_), 6.f)), a->seed + own, false);
            // Each goes to the nearest line.
            CombSpots mine = {0};
            for (size_t i = 0; i < roots.n; i++) {
                float d = len(sub(AT(roots, i).at, AT(path, 0)));
                bool is = true;
                for (size_t q = 0; q < lines && is; q++) if (AT(a->into, q).n) is = !(len(sub(AT(roots, i).at, AT(AT(a->into, q), 0))) < d);
                if (is) PUSH(m, mine, AT(roots, i));
            }
            cost->locks += gathered(m, a, g, mine, AT(path, 0), unit(sub(AT(w.at, 1), AT(w.at, 0))), r, strands, k, &cost->longest);
        }
    }
    if (!strands) cost->hairs = (uint32_t)within(area * (double)a->density, (double)cost->locks, 4e9);
    cost->wide = a->wide;
}
