// The skin hair grows on, and which way it lies there.
#include <float.h>
#include "comb/in.h"
#include "human/map.h"
#include "solid/net.h"
#include "solid/solid.h"

const char *const comb_sorts[COMB_SORTS] = {"hair", "fur", "wool", "bristle", "grass", "moss", "feather"};
const char *const comb_hows[COMB_HOWS] = {"strands", "strips", "shells"};

/// What a kind is where nobody says otherwise. Wide: a hair as a model shows it, some times what it is.
CombAsk comb_usual(CombSort sort) {
    static const CombAsk OF[COMB_SORTS] = {
        [COMB_HAIR] = {.how = COMB_STRIPS, .density = 90000.f, .length = 0.25f, .wide = 0.0009f, .lock = 0.03f, .lift = 38.f, .fall = 0.75f, .stiff = 0.1f, .uneven = 0.16f, .wave = 0.15f, .frizz = 0.1f, .clump = 0.4f, .turns = 12.f},
        [COMB_FUR] = {.how = COMB_STRIPS, .density = 160000.f, .length = 0.04f, .wide = 0.0007f, .lock = 0.012f, .lift = 30.f, .fall = 0.25f, .stiff = 0.35f, .uneven = 0.28f, .wave = 0.1f, .frizz = 0.14f, .clump = 0.4f, .turns = 40.f},
        [COMB_WOOL] = {.how = COMB_SHELLS, .density = 120000.f, .length = 0.03f, .wide = 0.0012f, .lock = 0.012f, .lift = 80.f, .fall = 0.1f, .stiff = 0.6f, .uneven = 0.25f, .wave = 0.4f, .curl = 0.003f, .turns = 90.f, .frizz = 0.35f, .clump = 0.5f},
        [COMB_BRISTLE] = {.how = COMB_STRANDS, .density = 250000.f, .length = 0.03f, .wide = 0.0005f, .lock = 0.005f, .lift = 90.f, .fall = 0.f, .stiff = 1.f, .uneven = 0.04f, .frizz = 0.06f, .clump = -0.3f, .turns = 40.f},
        [COMB_GRASS] = {.how = COMB_STRANDS, .density = 2500.f, .length = 0.12f, .wide = 0.005f, .lock = 0.035f, .lift = 80.f, .fall = 0.4f, .stiff = 0.75f, .uneven = 0.4f, .frizz = 0.4f, .clump = -0.55f, .turns = 10.f},
        [COMB_MOSS] = {.how = COMB_SHELLS, .density = 400000.f, .length = 0.012f, .wide = 0.0012f, .lock = 0.01f, .lift = 80.f, .fall = 0.1f, .stiff = 0.7f, .uneven = 0.45f, .frizz = 0.4f, .clump = 0.5f, .turns = 60.f},
        [COMB_FEATHER] = {.how = COMB_STRIPS, .density = 0.f, .length = 0.1f, .wide = 0.032f, .lock = 0.032f, .lift = 14.f, .fall = 0.05f, .stiff = 0.25f, .uneven = 0.12f, .frizz = 0.12f, .clump = 0.f, .turns = 10.f}};
    CombAsk a = OF[sort];
    a.sort = sort;
    a.cover = sort == COMB_FEATHER ? 2.4f : 2.8f;
    a.seed = 1;
    return a;
}

static float held(float x, float lo, float hi, float usual) { return isfinite(x) ? withinf(x, lo, hi) : usual; }
static V3 held3(V3 p) { return v3(held(p.c[0], -1e5f, 1e5f, 0.f), held(p.c[1], -1e5f, 1e5f, 0.f), held(p.c[2], -1e5f, 1e5f, 0.f)); }
static CombLines held_lines(Mem *m, const CombLines *l) {
    CombLines o = {0};
    for (size_t i = 0; i < l->n; i++) { V3s one = {0}; for (size_t k = 0; k < AT(*l, i).n; k++) PUSH(m, one, held3(AT(AT(*l, i), k))); PUSH(m, o, one); }
    return o;
}
CombAsk comb_counted(Mem *m, const CombAsk *asked) {
    CombAsk a = *asked;
    const CombAsk usual = comb_usual(a.sort);
#define HELD(x, lo, hi) a.x = held(a.x, lo, hi, usual.x)
    HELD(density, 0.f, 1e10f); HELD(length, 1e-6f, 1e4f); HELD(wide, 1e-7f, 1e3f); HELD(lock, 1e-6f, 1e3f); HELD(cover, 0.01f, 20.f);
    HELD(lift, 0.f, 90.f); HELD(fall, 0.f, 10.f); HELD(stiff, 0.f, 1.f); HELD(uneven, 0.f, 1.f); HELD(frizz, 0.f, 2.f); HELD(clump, -1.f, 1.f); HELD(wet, 0.f, 1.f);
    HELD(wave, 0.f, 10.f); HELD(curl, 0.f, 1e3f); HELD(turns, 0.f, 1e6f); HELD(reach, 0.f, 1e6f); HELD(thick, 0.f, 1e3f);
#undef HELD
    a.lines = held_lines(m, &asked->lines);
    a.parts = held_lines(m, &asked->parts);
    a.into = held_lines(m, &asked->into);
    a.swirls = (CombSwirls){0};
    for (size_t i = 0; i < asked->swirls.n; i++) { CombSwirl w = asked->swirls.p[i]; PUSH(m, a.swirls, (CombSwirl){held3(w.at), held(w.turn, -1e4f, 1e4f, 0.f), held(w.reach, 1e-6f, 1e6f, 1.f)}); }
    return a;
}

// ---- points of the skin
static float box_long(const Net *n) { Box3 b = net_box(n); return len(sub(b.hi, b.lo)); }
static void treed(Mem *m, CombGround *g, unsigned threads) {
    Tri3s tris = {0};
    SIZED(m, tris, g->tris.n);
    for (size_t i = 0; i < tris.n; i++) for (int k = 0; k < 3; k++) AT(tris, i).p[k] = AT(g->at, AT(g->tris, i).v[k]);
    g->tree = bvh_new(m, tris, threads);
}
Why comb_ground(Mem *m, const Mesh *on, const CombAsk *a, bool by_place, unsigned threads, CombGround *out) {
    Mesh cut = mesh_triangulate(m, on), bare = mesh_weld(m, &cut, 1e-6f, threads);
    if (!faces_of(&bare)) return "comb() has no surface to grow on: `on` has no faces";
    CombGround g = {0};
    if (a->how == COMB_SHELLS) {
        // Every slice is this mesh again: no finer than the triangles it may have.
        size_t most_ = a->tris / 24 > 64 ? a->tris / 24 : 64;
        if (faces_of(&bare) > most_) {
            Mesh less = {0};
            Why why = solid_fewer(m, &bare, most_, 0.f, &less);
            if (why) return why;
            bare = less;
        }
    }
    Net net = net_bare(m, &bare);
    g.size = box_long(&net);
    if (!(g.size > 0.f) || !isfinite(g.size)) return "comb() has no surface to grow on: `on` has no size";
    float area = net_area(&net, threads);
    g.cell = a->how == COMB_SHELLS ? mostf(sqrtf(area * 2.4f / mostf((float)a->tris / 70.f, 64.f)), g.size / 60.f) : g.size / 110.f;
    if (by_place) net_split(m, &net, g.cell, threads);
    Around round_ = net_round(m, &net);
    g.up = net_normals(m, &net, &round_, threads);
    g.at = net.p;
    g.tris = net.tris;
    Floats *all[] = {&g.grows, &g.length, &g.lift, &g.curl};
    for (int k = 0; k < 4; k++) { SIZED(m, *all[k], g.at.n); FILL(*all[k], 1.f); }
    SIZED(m, g.mix, g.at.n);
    FILL(g.mix, 0.f);
    SIZED(m, g.flow, g.at.n);
    FILL(g.flow, v3(0.f, 0.f, 0.f));
    if (a->on != COMB_ALL) {
        // By face, not by point: up to the very edge of a flat top, and nothing round it.
        const V3 side = unit(a->side);
        for (size_t i = 0; i < g.tris.n; i++) {
            Tri t = AT(g.tris, i);
            V3 p = AT(g.at, t.v[0]), n = unit(cross(sub(AT(g.at, t.v[1]), p), sub(AT(g.at, t.v[2]), p)));
            PUSH(m, g.bare, a->on == COMB_FACING ? dot(n, side) < 0.6f : fabsf(n.c[2]) >= 0.5f);
        }
    }
    treed(m, &g, threads);
    *out = g;
    return NULL;
}
static bool of_other(const CombGround *g, uint32_t v) { return AT(g->mix, v) >= 0.5f; }
CombEdges comb_borders(Mem *m, const CombGround *g) {
    CombEdges o = {0};
    Map3 had = {0};
    for (size_t i = 0; i < g->tris.n; i++) for (int k = 0; k < 3; k++) {
        uint32_t a = AT(g->tris, i).v[k], b = AT(g->tris, i).v[(k + 1) % 3];
        if (of_other(g, a) == of_other(g, b)) continue;
        if (a > b) { uint32_t x = a; a = b; b = x; }
        if (map_get(&had, a, b, 0) != UINT32_MAX) continue;
        map_set(m, &had, a, b, 0, (uint32_t)o.n);
        PUSH(m, o, (CombEdge){a, b, 0.5f});
    }
    return o;
}
void comb_bordered(Mem *m, CombGround *g, CombEdges at, unsigned threads) {
    if (!at.n) return;
    Map3 cut = {0};
    for (size_t i = 0; i < at.n; i++) {
        const CombEdge *e = &AT(at, i);
        map_set(m, &cut, e->a, e->b, 0, (uint32_t)g->at.n);
        PUSH(m, g->at, lerp(AT(g->at, e->a), AT(g->at, e->b), e->t));
        PUSH(m, g->up, unit(lerp(AT(g->up, e->a), AT(g->up, e->b), e->t)));
        PUSH(m, g->flow, v3(0.f, 0.f, 0.f));
        Floats *const all[] = {&g->grows, &g->length, &g->lift, &g->curl};
        for (int k = 0; k < 4; k++) { float v = comb_mix(AT(*all[k], e->a), AT(*all[k], e->b), e->t); PUSH(m, *all[k], v); }
        PUSH(m, g->mix, 0.5f);
    }
    Tris tris = {0};
    Flags bare = {0};
    for (size_t i = 0; i < g->tris.n; i++) {
        const Tri t = AT(g->tris, i);
        const uint8_t none = g->bare.n ? AT(g->bare, i) : 0;
        int one = -1;
        // The corner that is by itself on its side of the border.
        for (int k = 0; k < 3; k++) if (of_other(g, t.v[k]) != of_other(g, t.v[(k + 1) % 3]) && of_other(g, t.v[k]) != of_other(g, t.v[(k + 2) % 3])) one = k;
        if (one < 0) { PUSH(m, tris, t); PUSH(m, bare, none); continue; }
        const uint32_t a = t.v[one], b = t.v[(one + 1) % 3], c = t.v[(one + 2) % 3];
        const uint32_t p = map_get(&cut, a < b ? a : b, a < b ? b : a, 0), q = map_get(&cut, a < c ? a : c, a < c ? c : a, 0);
        const Tri now[3] = {{{a, p, q}}, {{p, b, c}}, {{p, c, q}}};
        for (int k = 0; k < 3; k++) { PUSH(m, tris, now[k]); PUSH(m, bare, none); }
    }
    g->tris = tris;
    if (g->bare.n) g->bare = bare;
    treed(m, g, threads);
}
CombSpot comb_spot(const CombGround *g, uint32_t tri, const float share_[3]) {
    CombSpot s = {.tri = tri};
    Tri t = AT(g->tris, tri);
    V3 a = AT(g->at, t.v[0]), raw = unit(cross(sub(AT(g->at, t.v[1]), a), sub(AT(g->at, t.v[2]), a)));
    for (int k = 0; k < 3; k++) {
        uint32_t v = t.v[k];
        float w = share_[k];
        V3 up = AT(g->up, v);
        s.at = add(s.at, mul(AT(g->at, v), w));
        // Round where the skin is round; flat right up to an edge.
        s.up = add(s.up, mul(dot(raw, up) > 0.8f ? up : raw, w));
        s.flow = add(s.flow, mul(AT(g->flow, v), w));
        s.grows += AT(g->grows, v) * w;
        s.length += AT(g->length, v) * w;
        s.lift += AT(g->lift, v) * w;
        s.curl += AT(g->curl, v) * w;
        s.mix += AT(g->mix, v) * w;
    }
    s.up = unit(s.up);
    if (len(s.up) < 0.5f) s.up = len(raw) > 0.5f ? raw : v3(0.f, 0.f, 1.f);
    s.flow = comb_flat(s.flow, s.up);
    return s;
}
bool comb_nearest(const CombGround *g, V3 p, float far, CombSpot *out, float *d) {
    Near n;
    if (!bvh_nearest(&g->tree, p, far, &n)) return false;
    const Tri3 *t = &AT(g->tree.tris, n.tri);
    // A place's share of each corner, by the areas across from them.
    V3 raw = cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0]));
    float all = dot(raw, raw), w[3] = {1.f, 0.f, 0.f};
    if (all > 0.f) {
        for (int k = 1; k < 3; k++) w[k] = withinf(dot(cross(sub(t->p[(k + 1) % 3], n.at), sub(t->p[(k + 2) % 3], n.at)), raw) / all, 0.f, 1.f);
        w[0] = mostf(1.f - w[1] - w[2], 0.f);
    }
    *out = comb_spot(g, n.tri, w);
    out->at = n.at;
    *d = n.d;
    return true;
}

// ---- which way it lies
CombBeside comb_beside(V3s line, V3 p) {
    CombBeside b = {.d = FLT_MAX, .way = v3(0.f, 0.f, 0.f)};
    float all = 0.f, before = 0.f;
    for (size_t i = 0; i + 1 < line.n; i++) all += len(sub(AT(line, i + 1), AT(line, i)));
    for (size_t i = 0; i + 1 < line.n; i++) {
        V3 s = AT(line, i), way = sub(AT(line, i + 1), s);
        float l2 = dot(way, way), t = l2 > 0.f ? withinf(dot(sub(p, s), way) / l2, 0.f, 1.f) : 0.f, long_ = sqrtf(l2);
        V3 at = add(s, mul(way, t));
        float d = len(sub(p, at));
        if (d < b.d && long_ > 0.f) b = (CombBeside){d, all > 0.f ? (before + t * long_) / all : 0.f, at, mul(way, 1.f / long_)};
        before += long_;
    }
    return b;
}
typedef struct { const CombAsk *a; CombGround *g; V3s to; } Combing;
/// Lines first, each the more the nearer it is; where none reaches, the way, or its own weight.
static void told(void *of, size_t from, size_t to) {
    const Combing *c = of;
    const CombAsk *a = c->a;
    const bool hangs = a->sort <= COMB_WOOL || a->sort == COMB_FEATHER;
    const float e = c->g->size * 0.015f;
    for (size_t i = from; i < to; i++) {
        V3 p = AT(c->g->at, i), up = AT(c->g->up, i), sum = v3(0.f, 0.f, 0.f), flow = sum;
        if (a->has_way) flow = comb_flat(unit(a->way), up);
        else if (hangs) flow = comb_flat(v3(0.f, 0.f, -1.f), up);
        if (len(flow) > 0.25f) flow = unit(flow);
        float near = FLT_MAX;
        for (size_t l = 0; l < a->lines.n; l++) {
            CombBeside b = comb_beside(AT(a->lines, l), p);
            float w = b.d * b.d + e * e;
            sum = add(sum, mul(b.way, c->g->size * c->g->size * c->g->size / (w * sqrtf(w))));
            near = leastf(near, b.d);
        }
        if (a->lines.n) {
            V3 drawn = comb_flat(unit(sum), up);
            if (len(drawn) > 0.1f) flow = lerp(flow, unit(drawn), a->reach > 0.f ? 1.f - comb_ease(a->reach * 0.5f, a->reach, near) : 1.f);
        }
        AT(c->g->flow, i) = flow;
    }
}
void comb_combed(Mem *m, const CombAsk *a, CombGround *g, unsigned threads) {
    Combing c = {a, g, {0}};
    share(g->at.n, 256, threads, told, &c);
    // Evened out with its neighbours': a lock lies as those beside it do.
    V3s sum = {0};
    SIZED(m, sum, g->at.n);
    for (int pass = 0; pass < 6; pass++) {
        for (size_t i = 0; i < sum.n; i++) AT(sum, i) = mul(AT(g->flow, i), 2.f);
        for (size_t t = 0; t < g->tris.n; t++) for (int k = 0; k < 3; k++) {
            uint32_t p = AT(g->tris, t).v[k], q = AT(g->tris, t).v[(k + 1) % 3];
            AT(sum, p) = add(AT(sum, p), AT(g->flow, q));
            AT(sum, q) = add(AT(sum, q), AT(g->flow, p));
        }
        for (size_t i = 0; i < sum.n; i++) {
            V3 was = AT(g->flow, i), now = comb_flat(AT(sum, i), AT(g->up, i));
            float l = len(now);
            // As long as the longer of the two would have it: evening out turns hair, it does not raise it.
            AT(g->flow, i) = l > 1e-6f ? mul(now, mostf(len(was), leastf(l, 0.3f)) / l) : was;
        }
    }
}
V3 comb_lies(const CombAsk *a, const CombGround *g, const CombSpot *s) {
    V3 flow = s->flow;
    for (size_t i = 0; i < a->parts.n; i++) {
        CombBeside b = comb_beside(AT(a->parts, i), s->at);
        float reach = a->reach > 0.f ? a->reach : g->size * 0.25f;
        V3 away = comb_flat(sub(s->at, b.at), s->up);
        away = sub(away, mul(b.way, dot(away, b.way)));
        if (b.d < reach && len(away) > 1e-7f) flow = lerp(flow, unit(away), 1.f - comb_ease(reach * 0.15f, reach, b.d));
    }
    for (size_t i = 0; i < a->swirls.n; i++) {
        const CombSwirl *w = &AT(a->swirls, i);
        V3 away = comb_flat(sub(s->at, w->at), s->up);
        float d = len(sub(s->at, w->at));
        if (d < w->reach && len(away) > 1e-7f) flow = lerp(flow, comb_turned(unit(away), s->up, w->turn * COMB_TURN / 360.f), 1.f - comb_ease(w->reach * 0.35f, w->reach, d));
    }
    flow = comb_flat(flow, s->up);
    float l = len(flow);
    return l > 1.f ? mul(flow, 1.f / l) : flow;
}

// ---- where it grows
double comb_area(Mem *m, const CombGround *g, const Floats *by, Reals *sums) {
    if (!by) by = &g->grows;
    double sum = 0.;
    for (size_t i = 0; i < g->tris.n; i++) {
        Tri t = AT(g->tris, i);
        V3 a = AT(g->at, t.v[0]);
        float grows = 0.f;
        for (int k = 0; k < 3; k++) grows += g->bare.n && AT(g->bare, i) ? 0.f : mostf(AT(*by, t.v[k]), 0.f);
        sum += (double)(len(cross(sub(AT(g->at, t.v[1]), a), sub(AT(g->at, t.v[2]), a))) * grows / 6.f);
        if (sums) PUSH(m, *sums, sum);
    }
    return isfinite(sum) ? sum : 0.;
}
static uint32_t picked(const Reals *sums, double x) {
    size_t lo = 0, hi = sums->n - 1;
    while (lo < hi) { size_t mid = (lo + hi) / 2; if (AT(*sums, mid) > x) hi = mid; else lo = mid + 1; }
    return (uint32_t)lo;
}
CombSpots comb_sown(Mem *m, const CombGround *g, const Floats *by, size_t n, uint32_t seed, bool loose) {
    if (!by) by = &g->grows;
    CombSpots out = {0};
    Reals sums = {0};
    double all = comb_area(m, g, by, &sums), plain = comb_area(m, g, NULL, NULL);
    if (!(all > 0.) || !n) return out;
    // Even in the large and uneven in the small: each keeps its distance, less of it as room runs out.
    // Where more is asked for they stand closer, by up to a quarter of the usual, and farther where less is.
    const float usual = plain > 0. ? (float)(all / plain) : 1.f;
    float room = loose ? 0.f : sqrtf((float)(plain / (double)n) * 0.72f), cell = mostf(room * 2.f, 1e-6f);
    Map3 heads = {0};
    Ids next = {0};
    uint32_t missed = 0;
    for (uint32_t k = 0; out.n < n && (size_t)k < n * 40 + 1000; k++) {
        float u = comb_luck(seed, k, 1), v = comb_luck(seed, k, 2);
        if (u + v > 1.f) { u = 1.f - u; v = 1.f - v; }
        double x = ((double)comb_luck(seed, k, 3) + (double)comb_luck(seed, k, 4) * 0x1p-24) * all;
        float w[3] = {1.f - u - v, u, v};
        CombSpot s = comb_spot(g, picked(&sums, x), w);
        // Within a triangle as much as its corners say, not its mean.
        Tri t = AT(g->tris, s.tri);
        float peak = 0.f;
        float asks = 0.f;
        for (int c = 0; c < 3; c++) { float b = mostf(AT(*by, t.v[c]), 0.f); peak = mostf(peak, b); asks += b * w[c]; }
        if ((g->bare.n && AT(g->bare, s.tri)) || !(s.grows > 0.02f) || comb_luck(seed, k, 5) * peak > asks) { missed++; if (missed > 4096 && out.n == 0) break; continue; }
        if (loose) { PUSH(m, out, s); continue; }
        int32_t c[3];
        for (int i = 0; i < 3; i++) c[i] = (int32_t)withinf(floorf(s.at.c[i] / cell), -1e9f, 1e9f);
        const float apart = room * withinf(sqrtf(usual * mostf(s.grows, 0.05f) / mostf(asks, 1e-6f)), 0.25f, 2.f);
        bool near = false;
        for (int q = 0; q < 27 && !near; q++) {
            uint32_t j = map_get(&heads, (uint32_t)(c[0] + q % 3 - 1), (uint32_t)(c[1] + q / 3 % 3 - 1), (uint32_t)(c[2] + q / 9 - 1));
            for (; j != UINT32_MAX && !near; j = AT(next, j)) near = len(sub(AT(out, j).at, s.at)) < apart;
        }
        if (near) {
            if (++missed > 40) { room *= 0.9f; missed = 0; }
            continue;
        }
        missed = 0;
        PUSH(m, out, s);
        PUSH(m, next, map_set(m, &heads, (uint32_t)c[0], (uint32_t)c[1], (uint32_t)c[2], (uint32_t)out.n - 1));
    }
    return out;
}
