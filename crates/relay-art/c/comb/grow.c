// Hair as it grows: a lock's middle step by step along the skin and off it, and the hairs of a lock round that.
#include <float.h>
#include <stdlib.h>
#include "comb/in.h"
#include "human/map.h"
#include "mesh/winding.h"
#include "solid/net.h"
#include "solid/solid.h"

enum { STEPS_MOST = 25 };                                       // points of one lock
/// How many are left from afar, and how much wider each is.
static const float FEWER[4][2] = {{1.f, 1.f}, {0.42f, 1.5f}, {0.15f, 2.4f}, {0.05f, 4.f}};

CombPicture comb_picture(CombSort sort, CombHow how) {
    return how == COMB_SHELLS ? COMB_OF_SLICES : sort == COMB_GRASS ? COMB_OF_BLADES : sort == COMB_FEATHER ? COMB_OF_FEATHERS : COMB_OF_HAIR;
}

/// Curls too close for a strip to follow: they are on its picture.
bool comb_tight(const CombAsk *a) { return a->curl > 0.f && (a->curl < a->lock || a->length * a->turns > 2.5f); }
typedef struct { const CombAsk *a; const CombGround *g; const CombSpot *at; const Winding *cut, *within_; size_t points; bool winds, over; float back; CombGrown *to; } Growing;
/// Whether hair may be there.
static bool may(const Growing *c, V3 p) {
    for (size_t i = 0; i < c->a->cut.n; i++) if (winding_inside(&c->cut[i], p)) return false;
    for (size_t i = 0; i < c->a->within.n; i++) if (winding_inside(&c->within_[i], p)) return true;
    return !c->a->within.n;
}
/// One lock from its root on. It leaves the skin at `lift`, lies over the way it is combed, hangs where it is free, and never goes in.
static float grown(const Growing *c, const CombSpot *s, uint32_t own, V3 *at, V3 *up) {
    const CombAsk *a = c->a;
    const CombGround *g = c->g;
    const size_t n = c->points;
    const uint32_t seed = a->seed;
    float luck = comb_luck(seed, own, 11), length = a->length * s->length * (1.f - a->uneven * luck * (0.6f + 0.4f * luck)), step = length / (float)(n - 1);
    float lift = withinf(a->lift * s->lift * (1.f - 0.55f * a->wet) * (1.f + 0.35f * comb_side(seed, own, 12) * leastf(a->uneven + a->frizz, 1.f)), 0.f, 90.f) * COMB_TURN / 360.f;
    V3 lies = comb_lies(a, g, s);
    float held = len(lies);
    // Where nothing says a way each goes its own.
    float any = comb_luck(seed, own, 13) * COMB_TURN;
    V3 x = comb_across(s->up), own_way = comb_turned(x, s->up, any), flat = held > 0.05f ? unit(add(mul(lies, 1.f / held), mul(own_way, 0.6f * a->frizz))) : own_way;
    V3 pos = s->at, was = s->up;
    const float back = c->back * (c->over ? s->length : leastf(sqrtf(s->length) * 1.1f, 1.f));
    if (back > 0.f) {
        // A strip begins a little behind its root: where hair goes away from a place to all sides its skin is covered too. Not over a parting.
        CombSpot q;
        float d;
        if (comb_nearest(g, sub(s->at, mul(flat, back)), back, &q, &d) && q.grows > 0.3f && !(g->bare.n && AT(g->bare, q.tri)) && (!a->parts.n || dot(comb_lies(a, g, &q), lies) > 0.f)) {
            pos = q.at;
            was = q.up;
            length += back;
            step = length / (float)(n - 1);
        }
    }
    if (c->over) lift *= 0.35f;
    V3 dir = unit(add(mul(comb_flat(flat, was), cosf(lift)), mul(was, sinf(lift))));
    float low = leastf(length * 0.03f, a->lock * 0.12f) * (0.25f + comb_luck(seed, own, 14));
    // As strong at every length of step.
    float follow = 1.f - powf(withinf(a->stiff, 0.f, 1.f), 6.f / (float)(n - 1)), falls = a->fall * (1.f + 0.3f * a->wet) * 3.f / (float)(n - 1);
    at[0] = pos;
    up[0] = was;
    for (size_t j = 1; j < n; j++) {
        float u = (float)j / (float)(n - 1), d;
        CombSpot q;
        if (follow > 0.f && comb_nearest(g, pos, length + a->lock, &q, &d)) {
            V3 way = comb_lies(a, g, &q), own_ = comb_flat(dir, q.up);
            // Where hair goes away from a place to all sides, or comes together there, one that goes over it meets the rest head on: it lies down over them.
            const bool against = dot(way, own_) <= 0.f;
            if (against) way = unit(own_);
            float l = len(way), stands = against ? 0.f : lift * (1.f - u) * (1.f - u), near = 1.f - comb_ease(length * 0.15f, length * 0.55f, d);
            if (l > 0.05f) dir = unit(lerp(dir, add(mul(way, cosf(stands) / l), mul(q.up, sinf(stands))), follow * near * leastf(l * 1.5f, 1.f)));
        }
        dir = unit(add(dir, v3(0.f, 0.f, -falls * (0.35f + 0.65f * u))));
        if (a->frizz > 0.f) dir = unit(add(dir, mul(v3(comb_side(seed, own, 20 + (uint32_t)j * 3), comb_side(seed, own, 21 + (uint32_t)j * 3), comb_side(seed, own, 22 + (uint32_t)j * 3)), a->frizz * 0.45f / sqrtf((float)(n - 1)))));
        if (len(dir) < 0.5f) dir = v3(0.f, 0.f, -1.f);
        V3 next = add(pos, mul(dir, step));
        // Out of the skin again where it would go in: what is left of its way goes along it.
        if (comb_nearest(g, next, length + a->lock, &q, &d)) {
            V3 off = sub(next, q.at);
            float high = dot(off, q.up), need = low * leastf(u * 3.f, 1.f);
            if (high < need && d < length * 0.5f + a->lock) {
                next = add(next, mul(q.up, need - high));
                V3 went = sub(next, pos);
                if (len(went) > 1e-9f) { dir = unit(went); next = add(pos, mul(dir, step)); }
            }
            was = unit(add(q.up, mul(was, 0.5f)));
        }
        pos = next;
        at[j] = pos;
        up[j] = was;
    }
    return length;
}
/// To and fro and round, as a whole lock does it; the skin's side of it stays free.
static void winds(const CombAsk *a, const CombSpot *s, uint32_t own, float length, V3 *at, const V3 *up, size_t n) {
    V3 line[STEPS_MOST];
    memcpy(line, at, n * sizeof *at);
    float phase = comb_luck(a->seed, own, 15) * COMB_TURN, hand = comb_luck(a->seed, own, 16) < 0.5f ? -1.f : 1.f, curl = comb_tight(a) ? 0.f : a->curl * s->curl;
    for (size_t j = 1; j < n; j++) {
        float u = (float)j / (float)(n - 1), by = comb_ease(0.f, 0.3f, u), turn = phase + hand * u * length * a->turns * COMB_TURN;
        V3 way = unit(sub(line[j + 1 < n ? j + 1 : j], line[j - 1])), side = unit(cross(way, up[j])), out = cross(side, way);
        V3 off = mul(side, a->wave * leastf(length * 0.05f, a->lock) * sinf(phase + u * COMB_TURN * (1.f + comb_luck(a->seed, own, 17))) * by);
        if (curl > 0.f) off = add(off, mul(add(mul(side, cosf(turn)), mul(out, 1.f + sinf(turn))), curl * by));
        at[j] = add(line[j], off);
    }
}
static void grow_some(void *of, size_t from, size_t to) {
    const Growing *c = of;
    for (size_t i = from; i < to; i++) {
        CombLock *l = &AT(c->to->locks, i);
        const CombSpot *s = &c->at[i];
        V3 *at = SPAN(c->to->at, l->first, c->points), *up = SPAN(c->to->up, l->first, c->points);
        l->root = *s;
        l->length = grown(c, s, l->own, at, up);
        l->curl = c->a->curl * s->curl;
        if (c->winds) winds(c->a, s, l->own, l->length, at, up, c->points);
        l->tone = withinf(s->mix + 0.25f * comb_side(c->a->seed, l->own, 18) * (s->mix > 0.02f && s->mix < 0.98f ? 1.f : 0.f), 0.f, 1.f);
        l->n = (uint32_t)c->points;
        if (!c->a->cut.n && !c->a->within.n) continue;
        // As far as it may; the last piece as far as it is out.
        size_t k = 0;
        while (k < c->points && may(c, at[k])) k++;
        if (!k) { l->n = 0; continue; }
        if (k == c->points) continue;
        V3 a = at[k - 1], b = at[k];
        for (int r = 0; r < 12; r++) { V3 mid = lerp(a, b, 0.5f); if (may(c, mid)) a = mid; else b = mid; }
        // Its points anew over what is left, for a strip shows its whole picture.
        float whole = 0.f, upto[STEPS_MOST];
        V3 line[STEPS_MOST], out[STEPS_MOST];
        memcpy(line, at, k * sizeof *at);
        memcpy(out, up, (k + 1) * sizeof *up);
        line[k] = a;
        upto[0] = 0.f;
        for (size_t j = 1; j <= k; j++) { whole += len(sub(line[j], line[j - 1])); upto[j] = whole; }
        if (whole < l->length * 0.02f) { l->n = 0; continue; }
        for (size_t j = 1, q = 1; j < c->points; j++) {
            float x = whole * (float)j / (float)(c->points - 1);
            while (q < k && upto[q] < x) q++;
            float t = upto[q] > upto[q - 1] ? withinf((x - upto[q - 1]) / (upto[q] - upto[q - 1]), 0.f, 1.f) : 1.f;
            at[j] = lerp(line[q - 1], line[q], t);
            up[j] = unit(lerp(out[q - 1], out[q], t));
        }
        l->length = whole;
    }
}
static CombGrown locks_of(Mem *m, const CombAsk *a, const CombGround *g, CombSpots at, uint32_t first, size_t points, bool winds_, float back, unsigned threads) {
    CombGrown o = {0};
    SIZED(m, o.at, at.n * points);
    SIZED(m, o.up, at.n * points);
    SIZED(m, o.locks, at.n);
    for (size_t i = 0; i < at.n; i++) AT(o.locks, i) = (CombLock){.first = (uint32_t)(i * points), .own = first + (uint32_t)i};
    size_t cap = 0;
    Winding *w = mem_grow(m, NULL, &cap, a->cut.n + a->within.n + 1, sizeof *w);
    for (size_t i = 0; i < a->cut.n; i++) w[i] = winding_of(m, &AT(a->cut, i), threads);
    for (size_t i = 0; i < a->within.n; i++) w[a->cut.n + i] = winding_of(m, &AT(a->within, i), threads);
    Growing c = {a, g, at.p, w, w + a->cut.n, points, winds_, first > 0, back, &o};
    if (at.n) share(at.n, 32, threads, grow_some, &c);
    return o;
}

// ---- the hairs of a lock
typedef struct { const CombAsk *a; const CombGrown *g; const CombSpot *roots; const Ids *of; size_t points; V3s *at, *up; Floats *length; } Parting;
/// Each keeps its place beside the lock's middle, nearer to it or farther from it as it goes on, and has a little will of its own.
static void hairs_of(void *of, size_t from, size_t to) {
    const Parting *c = of;
    const CombAsk *a = c->a;
    const size_t n = c->points;
    for (size_t i = from; i < to; i++) {
        // One that is far from every lock goes with none.
        if (AT(*c->of, i) == UINT32_MAX) { AT(*c->length, i) = 0.f; continue; }
        const CombLock *l = &AT(c->g->locks, AT(*c->of, i));
        const V3 *line = SPAN(c->g->at, l->first, n), *out = SPAN(c->g->up, l->first, n);
        V3 *at = SPAN(*c->at, i * n, n), *up = SPAN(*c->up, i * n, n), off = sub(c->roots[i].at, line[0]);
        uint32_t own = (uint32_t)i;
        if (!l->n) { AT(*c->length, i) = 0.f; continue; }
        float luck = comb_luck(a->seed, own, 31), short_ = 1.f - a->uneven * 0.7f * luck, phase = comb_luck(a->seed, own, 32) * COMB_TURN, hand = comb_luck(a->seed, l->own, 16) < 0.5f ? -1.f : 1.f;
        V3 w0 = unit(sub(line[1], line[0])), s0 = unit(cross(w0, out[0])), will = v3(comb_side(a->seed, own, 33), comb_side(a->seed, own, 34), comb_side(a->seed, own, 35));
        if (len(s0) < 0.5f) s0 = comb_across(w0);
        V3 o0 = cross(s0, w0);
        float x = dot(off, s0), y = dot(off, o0), z = dot(off, w0), clump = withinf(a->clump + 0.45f * a->wet * (a->clump >= 0.f ? 1.f : 0.f), -1.f, 1.f);
        V3 side = s0;
        for (size_t j = 0; j < n; j++) {
            float u = (float)j / (float)(n - 1), t = u * short_ * (float)(n - 1);
            size_t k = (size_t)t < n - 1 ? (size_t)t : n - 2;
            V3 mid = lerp(line[k], line[k + 1], t - (float)k), way = unit(sub(line[k + 1], line[k]));
            side = unit(sub(side, mul(way, dot(side, way))));
            V3 o = cross(side, way);
            // Above 0 they run together to a point, below 0 they stand together at the root and go apart.
            float r = clump >= 0.f ? 1.f - clump * comb_ease(0.f, 1.f, u) : comb_mix(1.f + clump * 0.75f, 1.f - clump * 0.9f, u);
            V3 p = add(add(mid, mul(side, x * r)), add(mul(o, y * r), mul(way, z * (1.f - u))));
            float loose = a->frizz * l->length * 0.28f * u * sqrtf(u);
            p = add(p, mul(will, loose));
            if (a->frizz > 0.f && n > 4) p = add(p, mul(add(mul(side, sinf(phase + u * 9.f)), mul(o, cosf(phase * 1.7f + u * 11.f))), a->frizz * l->length * 0.02f * leastf(u * 4.f, 1.f)));
            if (l->curl > 0.f) {
                float turn = phase * 0.15f + hand * u * l->length * a->turns * COMB_TURN + comb_luck(a->seed, l->own, 15) * COMB_TURN;
                p = add(p, mul(add(mul(side, cosf(turn)), mul(o, 1.f + sinf(turn))), l->curl * comb_ease(0.f, 0.3f, u)));
            }
            at[j] = p;
            up[j] = out[k];
        }
        // Its own root, wherever the lock begins.
        if (clump >= 0.f) at[0] = c->roots[i].at;
        AT(*c->length, i) = l->length * short_;
    }
}
/// The lock nearest to each root.
static Ids nearest_locks(Mem *m, CombSpots roots, const CombGrown *g, float room) {
    Map3 heads = {0};
    Ids next = {0}, of = {0};
    float cell = mostf(room, 1e-6f);
#define CELL_(p, c) for (int i_ = 0; i_ < 3; i_++) c[i_] = (int32_t)withinf(floorf((p).c[i_] / cell), -1e9f, 1e9f)
    for (size_t i = 0; i < g->locks.n; i++) {
        int32_t c[3];
        CELL_(AT(g->locks, i).root.at, c);
        PUSH(m, next, map_set(m, &heads, (uint32_t)c[0], (uint32_t)c[1], (uint32_t)c[2], (uint32_t)i));
    }
    for (size_t i = 0; i < roots.n; i++) {
        int32_t c[3];
        V3 p = AT(roots, i).at, up = AT(roots, i).up;
        CELL_(p, c);
        float best = FLT_MAX;
        uint32_t is = UINT32_MAX;
        for (int far = 1; far <= 3 && is == UINT32_MAX; far++) for (int x = -far; x <= far; x++) for (int y = -far; y <= far; y++) for (int z = -far; z <= far; z++) {
            if (far > 1 && abs(x) < far && abs(y) < far && abs(z) < far) continue;
            for (uint32_t j = map_get(&heads, (uint32_t)(c[0] + x), (uint32_t)(c[1] + y), (uint32_t)(c[2] + z)); j != UINT32_MAX; j = AT(next, j)) {
                const CombSpot *s = &AT(g->locks, j).root;
                // Not one of the other side of something thin.
                float d = len(sub(s->at, p)) * (dot(s->up, up) < 0.2f ? 4.f : 1.f);
                if (d < best) { best = d; is = j; }
            }
        }
#undef CELL_
        PUSH(m, of, is);
    }
    return of;
}

// ---- what no strip lies over
typedef struct { V3 at; float wide; uint32_t next; } Over;
LIST(Over, Overs);
typedef struct { Map3 heads; Overs of; float cell; } Covers;
static void cell_of(const Covers *c, V3 p, int32_t k[3]) { for (int i = 0; i < 3; i++) k[i] = (int32_t)withinf(floorf(p.c[i] / c->cell), -1e9f, 1e9f); }
static void covers(Mem *m, Covers *c, V3 at, float wide_) {
    int32_t k[3];
    cell_of(c, at, k);
    uint32_t was = map_set(m, &c->heads, (uint32_t)k[0], (uint32_t)k[1], (uint32_t)k[2], (uint32_t)c->of.n);
    PUSH(m, c->of, (Over){at, wide_, was});
}
static bool covered(const Covers *c, V3 p, V3 up) {
    int32_t k[3];
    cell_of(c, p, k);
    for (int q = 0; q < 27; q++) for (uint32_t j = map_get(&c->heads, (uint32_t)(k[0] + q % 3 - 1), (uint32_t)(k[1] + q / 3 % 3 - 1), (uint32_t)(k[2] + q / 9 - 1)); j != UINT32_MAX; j = AT(c->of, j).next) {
        V3 off = sub(AT(c->of, j).at, p);
        float high = dot(off, up);
        if (len(sub(off, mul(up, high))) < AT(c->of, j).wide && high > -c->cell) return true;
    }
    return false;
}
static float strip_wide(const CombAsk *a, const CombLock *l, float wide_) {
    float w = wide_ * (0.75f + 0.5f * comb_luck(a->seed, l->own, 42)) * leastf(sqrtf(l->length / a->length) * 1.1f, 1.f);
    return a->level ? leastf(w, l->length * 0.9f) : w;
}
/// Places of the skin that show between the strips, no more than `most_`, none under another's strip.
static CombSpots bald(Mem *m, const CombAsk *a, const CombGround *g, const CombGrown *l, size_t points, float wide_, size_t most_) {
    CombSpots out = {0};
    Covers c = {.cell = mostf(wide_ * 0.5f, a->length * 0.3f)};
    for (size_t i = 0; i < l->locks.n; i++) {
        const CombLock *k = &AT(l->locks, i);
        const float half = strip_wide(a, k, wide_) * (a->sort == COMB_FEATHER ? 0.36f : 0.4f);
        if (!(half > 0.f)) continue;
        // Its last part is thin and lets the skin through.
        for (size_t j = 0; j + 1 < points && k->n; j++) {
            V3 p = AT(l->at, k->first + j), q = AT(l->at, k->first + j + 1);
            int steps = 1 + (int)leastf(len(sub(q, p)) / (half * 0.7f), 63.f);
            for (int s = 0; s < steps; s++) if ((float)j + (float)s / (float)steps < 0.72f * (float)(points - 1)) covers(m, &c, lerp(p, q, (float)s / (float)steps), half);
        }
    }
    CombSpots look = comb_sown(m, g, NULL, l->locks.n * 12, a->seed + 9, true);
    for (size_t i = 0; i < look.n && out.n < most_; i++) {
        const CombSpot *s = &AT(look, i);
        if (covered(&c, s->at, s->up)) continue;
        PUSH(m, out, *s);
        covers(m, &c, s->at, wide_ * 0.5f);
    }
    return out;
}

/// From afar, or with fewer triangles than it asks for, the strips cannot hide the skin: a coat of the hair's own colour under them does, close to it, of `most_` triangles.
static Why undercoat(Mem *m, const CombAsk *a, const CombGround *g, size_t most_, unsigned threads, CombMesh *k) {
    Mesh all = mesh_of_tris(m, g->at, g->tris);
    Growing c = {.a = a, .g = g};
    size_t cap = 0, left = 0;
    Winding *w = mem_grow(m, NULL, &cap, a->cut.n + a->within.n + 1, sizeof *w);
    for (size_t i = 0; i < a->cut.n; i++) w[i] = winding_of(m, &AT(a->cut, i), threads);
    for (size_t i = 0; i < a->within.n; i++) w[a->cut.n + i] = winding_of(m, &AT(a->within, i), threads);
    c.cut = w;
    c.within_ = w + a->cut.n;
    Flags keep = {0};
    SIZED(m, keep, g->tris.n);
    for (size_t i = 0; i < g->tris.n; i++) {
        Tri t = AT(g->tris, i);
        V3 mid = mul(add(add(AT(g->at, t.v[0]), AT(g->at, t.v[1])), AT(g->at, t.v[2])), 1.f / 3.f);
        AT(keep, i) = !(g->bare.n && AT(g->bare, i)) && AT(g->grows, t.v[0]) + AT(g->grows, t.v[1]) + AT(g->grows, t.v[2]) > 1.f && may(&c, mid);
        left += AT(keep, i);
    }
    if (!left) return NULL;
    Mesh coat = mesh_keep(m, &all, keep), less = {0};
    if (left > most_) {
        Why why = solid_fewer(m, &coat, most_, 0.f, &less);
        if (why) return why;
        coat = less;
    }
    Mesh flat = mesh_triangulate(m, &coat);
    Net net = net_bare(m, &flat);
    // One hair's picture, away from its ends: that one has no gaps.
    const CombTile tile = comb_tile(comb_picture(a->sort, COMB_STRIPS), COMB_STRANDS, 0);
    const uint32_t first = (uint32_t)k->at.n;
    const float high = a->level ? (float)a->level : 0.3f, along = a->level ? 0.45f : 0.12f;    // near it is seen deep between the locks: as dark as their roots
    Floats tone = {0};
    SIZED(m, tone, net.p.n);
    for (size_t i = 0; i < net.p.n; i++) {
        CombSpot s = {.at = AT(net.p, i), .up = v3(0.f, 0.f, 1.f), .length = 1.f};
        float d;
        comb_nearest(g, s.at, g->size, &s, &d);
        AT(tone, i) = withinf(s.mix, 0.f, 1.f);
        comb_point(m, k, add(AT(net.p, i), mul(s.up, high * (a->length * s.length * 0.04f + g->size * 0.001f))), s.up, 0.02f);
    }
    for (size_t i = 0; i < net.tris.n; i++) {
        Tri t = AT(net.tris, i);
        const uint32_t v[3] = {first + t.v[0], first + t.v[1], first + t.v[2]};
        V2 uv[3];
        for (uint32_t j = 0; j < 3; j++) uv[j] = comb_on(tile, 0.47f + 0.06f * comb_luck(a->seed, t.v[j], 51), along * (0.9f + 0.2f * comb_luck(a->seed, t.v[j], 52)));
        comb_tri(m, k, v, uv, (AT(tone, t.v[0]) + AT(tone, t.v[1]) + AT(tone, t.v[2])) / 3.f);
    }
    return NULL;
}
// ---- all of it
static size_t points_for(const CombAsk *a, CombHow how, uint8_t level) {
    float straight = a->stiff * (1.f - leastf(a->fall, 1.f)) * (a->frizz > 0.15f ? 0.5f : 1.f);
    size_t n = how == COMB_STRANDS ? (straight > 0.93f ? 3 : a->sort == COMB_GRASS || straight > 0.7f ? 5 : 7) : straight > 0.8f ? 4 : 6;
    if (a->length > a->lock * 14.f) n += 3;
    if (a->curl > 0.f && (how == COMB_STRANDS || !comb_tight(a))) {
        size_t round_ = 1 + place((double)(a->length * a->turns * 7.f));
        n = n > round_ ? n : round_;
    }
    // A strip bends in so many pieces at most: more strips hide more than finer ones.
    const size_t most_ = how == COMB_STRIPS ? 10 : STEPS_MOST;
    n = n > most_ ? most_ : n;
    for (uint8_t l = 0; l < level; l++) n = n > 3 ? (n * 2 + 2) / 3 : n;
    return n > 2 ? n : 3;
}
Why comb_grown(Mem *m, const CombAsk *asked, const CombGround *g, unsigned threads, Mesh *out, CombCost *cost) {
    CombAsk a = *asked;
    CombMesh k = {0};
    const uint8_t level = a.level > 3 ? 3 : a.level;
    const float share_ = FEWER[level][0], wider = FEWER[level][1];
    // From afar a hair by itself is less than a pixel: a strip with many of them stays seen.
    if (a.how == COMB_STRANDS && level >= 2 && a.sort != COMB_FEATHER && comb_picture(a.sort, COMB_STRIPS) == comb_picture(a.sort, COMB_STRANDS)) a.how = COMB_STRIPS;
    *cost = (CombCost){.how = a.how};
    double area = comb_area(m, g, NULL, NULL);
    cost->area = (float)area;
    if (!(area > 0.) && !a.into.n) return "comb() found nowhere to grow: `by` is 0 all over the surface";
    a.wide = mostf(a.wide, 1e-6f);
    a.lock = mostf(a.lock, 1e-5f);
    float tris = mostf((float)a.tris * share_, 24.f);
    if (a.into.n) { comb_tails(m, &a, g, (uint32_t)tris, threads, &k, cost); }
    else if (a.how == COMB_SHELLS) {
        uint32_t slices = COMB_SLICES >> level;
        slices = slices < 2 ? 2 : slices;
        // As many hairs on a tile as its picture has: 20 each way.
        float want = a.n ? (float)a.n / (float)area : a.density, tile = 20.f / sqrtf(mostf(want, 1e-3f)) * wider;
        // Cut at each tile's edge a triangle becomes some more: tiles as large as that allows.
        float room = tris / (float)slices, had = (float)g->tris.n;
        float least_ = sqrtf((float)area * 5.f / mostf(room - had * 1.6f, room * 0.3f));
        cost->fewer = tile < least_ * 0.98f && level == 0;
        tile = mostf(tile, least_);
        Why why = NULL;
        // What cutting makes of it is known once it is cut: with larger tiles again, then with fewer slices, till it is what it may be.
        for (int k_ = 0; k_ < 5; k_++) {
            k = (CombMesh){0};
            why = comb_shells(m, &a, g, slices, tile, &k);
            if (why) return why;
            float over = (float)k.tris.n / tris;
            if (over < 1.1f || k_ == 4) break;
            if (k_ < 2) { tile *= withinf(sqrtf(over) * 1.1f, 1.1f, 2.5f); cost->fewer = cost->fewer || !level; }
            else if (slices > 5) slices = slices * 2 / 3;
            else break;
        }
        cost->slices = slices;
        cost->hairs = (uint32_t)withinf((float)(area / (double)(tile * tile)) * 400.f, 0.f, 4e9f);
        cost->wide = tile / 20.f;
        cost->longest = a.length;
    } else {
        const bool feather = a.sort == COMB_FEATHER, blade = a.sort == COMB_GRASS, strands = a.how == COMB_STRANDS;
        size_t points = points_for(&a, a.how, level);
        uint32_t sides = level ? 3 : a.length > a.wide * 60.f ? 3 : 5;
        // What one of them takes.
        float each = strands ? feather ? (float)(points - 1) * 4.f : blade ? (float)(points - 1) * 4.f - 2.f : (float)sides * (2.f * (float)(points - 1) - 1.f) : (float)(points - 1) * (level ? 2.f : 4.f);
        float lock = a.lock * wider, want;
        // Shorter strips are narrower too: where hair is short it takes more of them to hide the skin.
        Floats asks = {0};
        SIZED(m, asks, g->at.n);
        for (size_t i = 0; i < asks.n; i++) { float l = mostf(AT(g->length, i), 0.06f); AT(asks, i) = withinf(AT(g->grows, i), 0.f, 1.f) / (l * leastf(sqrtf(l) * 1.1f, 1.f)); }
        // Nor does any strip lie over a parting: beside it they stand closer.
        for (size_t q = 0; q < a.parts.n; q++) for (size_t i = 0; i < asks.n; i++) if (comb_beside(AT(a.parts, q), AT(g->at, i)).d < mostf(lock, g->cell * 1.5f)) AT(asks, i) *= 2.5f;
        const double strip_area = comb_area(m, g, &asks, NULL);
        if (strands && !feather) want = a.n ? (float)a.n * share_ : (float)area * a.density * share_;
        else {
            if (feather) lock = a.wide * wider;
            // A strip hides about six tenths of what it lies on, and stands up from the rest.
            want = a.n && (feather || a.how == COMB_STRIPS) ? (float)a.n * share_ : (float)strip_area * a.cover / mostf(lock * a.length * (feather ? 0.75f : 0.62f), 1e-12f);
            // From afar as much skin stays hidden: `lock` is wider there, and each has fewer triangles.
        }
        float many = leastf(want, tris / each);
        many = mostf(floorf(many), 1.f);
        if (want > many * 1.02f && !level) cost->fewer = true;
        if (strands && !feather) {
            float wide = a.wide * wider * (cost->fewer ? withinf(sqrtf(want / many), 1.f, 2.5f) : 1.f);
            CombSpots seeds = comb_sown(m, g, NULL, place(within(area / (double)(a.lock * a.lock * 1.1f), 1., (double)many)), a.seed, false);
            if (!seeds.n) return "comb() found nowhere to grow: `by` is 0 all over the surface";
            CombAsk still = a;
            still.curl = 0.f;              // each hair of a lock winds by itself
            CombGrown locks = locks_of(m, &still, g, seeds, 0, points, a.wave > 0.f && points > 4, 0.f, threads);
            for (size_t i = 0; i < locks.locks.n; i++) AT(locks.locks, i).curl = a.curl * AT(locks.locks, i).root.curl;
            CombSpots roots = comb_sown(m, g, NULL, place((double)many), a.seed + 77, many > 60000.f);
            Ids of = nearest_locks(m, roots, &locks, a.lock * 1.3f);
            V3s at = {0}, up = {0};
            Floats length = {0};
            SIZED(m, at, roots.n * points);
            SIZED(m, up, roots.n * points);
            SIZED(m, length, roots.n);
            Parting p = {&a, &locks, roots.p, &of, points, &at, &up, &length};
            share(roots.n, 64, threads, hairs_of, &p);
            CombPicture is = comb_picture(a.sort, COMB_STRANDS);
            for (size_t i = 0; i < roots.n; i++) {
                if (!(AT(length, i) > 0.f)) continue;
                const CombLock *l = &AT(locks.locks, AT(of, i));
                const V3 *line = SPAN(at, i * points, points), *out_ = SPAN(up, i * points, points);
                float w = wide * (0.75f + 0.5f * comb_luck(a.seed, (uint32_t)i, 41)), own = withinf(l->tone, 0.f, 1.f);
                if (blade) comb_blade(m, &k, line, out_, points, w, 0.35f, true, comb_tile(is, COMB_STRANDS, (uint32_t)i), own);
                else comb_rod(m, &k, line, points, w, a.sort == COMB_BRISTLE ? 1.f : 0.25f, sides, comb_tile(is, COMB_STRANDS, (uint32_t)i), own);
                cost->hairs++;
                cost->longest = mostf(cost->longest, AT(length, i));
            }
            cost->locks = (uint32_t)locks.locks.n;
            cost->wide = wide;
        } else {
            if (level || (cost->fewer && !feather && !blade && !a.parts.n)) {
                Why why = undercoat(m, &a, g, (size_t)(tris * (level ? 0.15f + 0.1f * (float)level : 0.12f)), threads, &k);
                if (why) return why;
                tris = mostf(tris - (float)k.tris.n, tris * 0.4f);
                many = mostf(floorf(leastf(want, tris / each)), 1.f);
            }
            // Fewer than it wants are wider, so that no skin shows.
            // A quarter of them is for what the rest leave bare.
            const size_t most_ = (size_t)leastf(want * 1.3f, tris / each) + 1;
            many = mostf(floorf(leastf(many, tris / each * 0.76f)), 1.f);
            float grows = want > many * 1.02f ? level ? leastf(want / many, 2.f) : sqrtf(want / many) : 1.f, wide = lock * (feather ? leastf(grows, 1.6f) : grows);
            CombSpots seeds = comb_sown(m, g, &asks, place((double)many), a.seed, false);
            if (!seeds.n) return "comb() found nowhere to grow: `by` is 0 all over the surface";
            const bool winding = !feather && (a.wave > 0.f || a.curl > 0.f) && !(comb_tight(&a) && a.wave <= 0.f);
            CombGrown locks = locks_of(m, &a, g, seeds, 0, points, winding, wide * 0.45f, threads);
            CombPicture is = comb_picture(a.sort, a.how);
            // Then what is still bare, where hair parts or goes round: a third as many more at most, each laid over such a place.
            CombSpots bare = bald(m, &a, g, &locks, points, wide, most_ > seeds.n ? most_ - seeds.n : 0);
            CombGrown more = locks_of(m, &a, g, bare, (uint32_t)seeds.n, points, winding, a.length * 0.4f, threads);
            for (size_t i = 0; i < more.locks.n; i++) { CombLock l = AT(more.locks, i); l.first += (uint32_t)locks.at.n; PUSH(m, locks.locks, l); }
            for (size_t i = 0; i < more.at.n; i++) PUSH(m, locks.at, AT(more.at, i));
            for (size_t i = 0; i < more.up.n; i++) PUSH(m, locks.up, AT(more.up, i));
            for (size_t i = 0; i < locks.locks.n; i++) {
                const CombLock *l = &AT(locks.locks, i);
                if (!l->n) continue;
                const V3 *line = SPAN(locks.at, l->first, points), *up = SPAN(locks.up, l->first, points);
                uint32_t own = l->own;
                float w = strip_wide(&a, l, wide), roll = comb_side(a.seed, own, 43) * (feather ? 0.12f : 0.35f);
                CombTile tile = comb_tile(is, a.how, own * 7 + (uint32_t)(comb_luck(a.seed, own, 44) * 7.f));
                if (feather) comb_blade(m, &k, line, up, points, w, level ? 0.f : 0.18f, false, tile, l->tone);
                else comb_strip(m, &k, line, up, points, w, level ? 0.f : blade ? 0.1f : 0.28f, blade ? roll * 4.f : roll, comb_luck(a.seed, own, 45) < 0.5f, tile, l->tone);
                cost->locks++;
                cost->longest = mostf(cost->longest, l->length);
            }
            cost->wide = wide;
            // As many hairs as such a piece would have if each stood by itself.
            cost->hairs = feather ? cost->locks : (uint32_t)within(area * (double)a.density, (double)cost->locks, 4e9);
        }
    }
    if (!k.tris.n) return "comb() has no hair left: `cut` and `within` leave none of it";
    Mesh o = mesh_of_tris(m, k.at, k.tris);
    Data d = {.kind = OF_V2, .v2 = k.uv};
    mesh_set(m, &o, "uv", BY_CORNER, &d);
    d = (Data){.kind = OF_V3, .v3 = k.up};
    mesh_set(m, &o, "normal", BY_POINT, &d);
    d = (Data){.kind = OF_F32, .f32 = k.own};
    mesh_set(m, &o, "phase", BY_FACE, &d);
    d = (Data){.kind = OF_F32, .f32 = k.sway};
    mesh_set(m, &o, "mark:wind", BY_POINT, &d);
    *out = o;
    return NULL;
}
