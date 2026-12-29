// From the ways as they were said to a cave's plan: a bead each half metre, its rooms, where it is cut into pieces.
#include <float.h>
#include "cave/cave.h"
#include "world/ground.h"

static const float EVERY = 0.5f;            // metres from bead to bead
static float flat(V3 a, V3 b) { return hypotf(a.c[0] - b.c[0], a.c[1] - b.c[1]); }
static V3 at_of(const RCaveSpot *s) { return small(s->at); }

/// Through the spots, round where they turn, with `wild` metres of its own wandering between two.
static D3 smooth_at(const RCaveSpots *l, size_t i, double t) {
    const size_t n = l->n; const D3 b = l->p[i].at, c = l->p[i + 1].at, a = i ? l->p[i - 1].at : dsub(dmul(b, 2.), c), d = i + 2 < n ? l->p[i + 2].at : dsub(dmul(c, 2.), b); D3 o;
    const double far = hypot(c.c[0] - b.c[0], c.c[1] - b.c[1]), before = most(hypot(b.c[0] - a.c[0], b.c[1] - a.c[1]), 1e-6), after = most(hypot(d.c[0] - c.c[0], d.c[1] - c.c[1]), 1e-6);
    // How it leaves the one and comes to the other: by the way from the spot before to the one after, as long as this stretch is.
    for (int k = 0; k < 2; k++) {
        const double go = ((c.c[k] - b.c[k]) / most(far, 1e-6) + (b.c[k] - a.c[k]) / before) * 0.5 * far, come = ((d.c[k] - c.c[k]) / after + (c.c[k] - b.c[k]) / most(far, 1e-6)) * 0.5 * far, t2 = t * t, t3 = t2 * t;
        o.c[k] = (2. * t3 - 3. * t2 + 1.) * b.c[k] + (t3 - 2. * t2 + t) * go * 0.8 + (3. * t2 - 2. * t3) * c.c[k] + (t3 - t2) * come * 0.8;
    }
    o.c[2] = b.c[2] + (c.c[2] - b.c[2]) * t;
    return o;
}
/// How high a floor is where it would be too steep to walk: cut into steps a foot high.
static float stepped(float z, float steep, bool mine) {
    const float much = grid_smoothstep(mine ? 0.36f : 0.34f, mine ? 0.44f : 0.55f, steep), high = mine ? 0.19f : 0.30f, i = floorf(z / high), f = z / high - i;
    return z + ((i + grid_smoothstep(mine ? 0.84f : 0.62f, 1.f, f)) * high - z) * much;
}
static void led(Mem *m, CavernPlan *p, const RCaveWay *w, uint32_t seed) {
    CavernWay way = {.first = p->beads.n, .from = w->from, .to = w->to}; float run = 0.f; V3 was = {0};
    for (size_t i = 0; i + 1 < w->spots.n; i++) {
        const RCaveSpot *a = &w->spots.p[i], *b = &w->spots.p[i + 1]; const float far = mostf(flat(at_of(a), at_of(b)), 0.01f), steep = fabsf((float)(b->at.c[2] - a->at.c[2])) / far, wild = p->mine ? 0.f : leastf(far * 0.10f, 1.6f);
        const size_t n = upper_n(place((double)ceilf(far * 1.06f / EVERY)), 1);
        for (size_t k = i ? 1 : 0; k <= n; k++) {
            const float t = (float)k / (float)n, off = wild * sinf((float)PI64 * t) * 1.6f * noise_smooth(v3((float)i * 7.3f + t * far * 0.16f, 0.4f, 0.9f), seed, (Wrap){0}); V3 q = small(smooth_at(&w->spots, i, (double)t)), s = small(smooth_at(&w->spots, i, least((double)t + 0.01, 1.))), r = small(smooth_at(&w->spots, i, most((double)t - 0.01, 0.)));
            const float l = mostf(flat(s, r), 1e-6f);
            q.c[0] -= (s.c[1] - r.c[1]) / l * off; q.c[1] += (s.c[0] - r.c[0]) / l * off;
            q.c[2] = stepped(q.c[2], steep, p->mine);
            if (p->beads.n > way.first) run += flat(q, was);
            was = q;
            PUSH(m, p->beads, (Bead){q, (float)(a->wide + (b->wide - a->wide) * (double)t) * 0.5f, (float)(a->high + (b->high - a->high) * (double)t), run});
        }
    }
    way.n = p->beads.n - way.first;
    PUSH(m, p->ways, way);
}
/// An end in the open goes on for some metres, so that nothing of its rock closes it.
static void opened(Mem *m, CavernPlan *p) {
    Beads all = {0};
    for (size_t i = 0; i < p->ways.n; i++) {
        CavernWay *w = &p->ways.p[i]; const Bead *b = p->beads.p + w->first; const size_t first = all.n, n = w->n;
        for (int e = 0; e < 2; e++) {
            if (e) for (size_t k = 0; k < n; k++) PUSH(m, all, b[k]);
            if (!(e ? w->to : w->from)) continue;
            const Bead *end = &b[e ? n - 1 : 0], *in = &b[e ? (n > 4 ? n - 5 : 0) : lower_n(4, n - 1)]; const float l = mostf(flat(end->at, in->at), 1e-6f); const V2 out = uv2((end->at.c[0] - in->at.c[0]) / l, (end->at.c[1] - in->at.c[1]) / l);
            PUSH(m, p->mouths, (CavernMouth){end->at, out, end->half, end->high});
            for (int k = 1; k <= 14; k++) { Bead o = *end; const float far = (float)(e ? k : 15 - k) * EVERY; o.at.c[0] += out.c[0] * far; o.at.c[1] += out.c[1] * far; o.run += e ? far : -far; o.half += far * 0.10f; o.high += far * 0.08f; PUSH(m, all, o); }
        }
        w->first = first;
        w->n = all.n - first;
    }
    p->beads = all;
}
static float to_ways(const CavernPlan *p, V2 q, float z) { float d = FLT_MAX; for (size_t i = 0; i < p->beads.n; i++) { const V3 a = p->beads.p[i].at; if (fabsf(a.c[2] - z) < 4.f) d = leastf(d, hypotf(a.c[0] - q.c[0], a.c[1] - q.c[1])); } return d; }
static void roomed(Mem *m, CavernPlan *p, const RCave *c) {
    for (size_t i = 0; i < c->ways.n; i++) for (size_t k = 0; k < c->ways.p[i].spots.n; k++) {
        const RCaveSpot *s = &c->ways.p[i].spots.p[k]; bool had = !(s->room > 0.);
        for (size_t j = 0; j < p->rooms.n; j++) had |= len(sub(p->rooms.p[j].at, at_of(s))) < 0.5f;
        if (!had) PUSH(m, p->rooms, (CavernRoom){.at = at_of(s), .r = (float)s->room * 0.5f, .high = (float)s->tall, .sky = (float)s->sky * 0.5f});
    }
    for (size_t j = 0; j < p->rooms.n; j++) {
        CavernRoom *r = &p->rooms.p[j]; Rolls d = rolls_new((uint64_t)p->seed ^ j * 977, 0xCA5E); const double a = FROM(d, 0., TAU64), wet = NEXT(d); float best = 0.f;
        r->hole = uv2(r->at.c[0] + (float)cos(a) * r->r * 0.18f, r->at.c[1] + (float)sin(a) * r->r * 0.18f);
        // The pool lies where nobody has to go.
        for (int k = 0; k < 24 && wet < c->pools; k++) {
            const float b = (float)TAU64 * (float)k / 24.f, far = r->r * 0.56f; const V2 q = uv2(r->at.c[0] + cosf(b) * far, r->at.c[1] + sinf(b) * far); const float free = to_ways(p, q, r->at.c[2]) - 0.9f;
            if (free > best) { best = free; r->pool = q; }
        }
        r->wet = best > 0.7f ? leastf(best, r->r * 0.42f) : 0.f;
    }
}
size_t cavern_seat(const CavernPlan *p, V3 at) {
    size_t best = 0; float least_ = FLT_MAX;
    for (size_t i = 0; i < p->seats.n; i++) { const CavernSeat *s = &p->seats.p[i]; const V3 d = sub(at, s->at); const float far = dot(d, d) - s->r * s->r; if (far < least_) { least_ = far; best = i; } }
    return best;
}
static void seated(Mem *m, CavernPlan *p, float long_) {
    for (size_t j = 0; j < p->rooms.n; j++) {
        const CavernRoom *r = &p->rooms.p[j];
        // One that is much larger than a piece is several, round its middle.
        const size_t n = r->r * 2.f > long_ * 1.9f ? upper_n(place((double)(r->r * 2.4f / long_)), 3) : 1;
        for (size_t k = 0; k < n; k++) { const float a = (float)TAU64 * (float)k / (float)n, far = n > 1 ? r->r * 0.55f : 0.f; PUSH(m, p->seats, (CavernSeat){v3(r->at.c[0] + cosf(a) * far, r->at.c[1] + sinf(a) * far, r->at.c[2] + r->high * 0.4f), n > 1 ? r->r * 0.6f : r->r}); }
    }
    for (size_t i = 0; i < p->ways.n; i++) {
        const CavernWay *w = &p->ways.p[i]; const Bead *b = p->beads.p + w->first; size_t from = 0;
        for (size_t k = 0; k <= w->n; k++) {
            bool in = k == w->n;
            for (size_t j = 0; j < p->rooms.n && !in; j++) in = len(sub(b[k].at, p->rooms.p[j].at)) < p->rooms.p[j].r;
            if (!in) continue;
            const float far = k > from ? b[k - 1].run - b[from].run : 0.f; const size_t n = far < long_ * 0.4f && p->seats.n ? 0 : upper_n(place((double)roundf(far / long_)), 1);
            for (size_t j = 0; j < n; j++) { const Bead *at = &b[from + (size_t)((float)(k - 1 - from) * ((float)j + 0.5f) / (float)n)]; PUSH(m, p->seats, (CavernSeat){v3(at->at.c[0], at->at.c[1], at->at.c[2] + at->high * 0.4f), at->half}); }
            from = k + 1;
        }
    }
}
CavernPlan cavern_plan(Mem *m, const RCave *c) {
    CavernPlan p = {.mine = IS(c->what, "mine"), .rough = (float)c->rough, .cell = (float)c->cell, .seed = folded(c->seed)};
    for (size_t i = 0; i < c->ways.n; i++) if (c->ways.p[i].spots.n > 1) led(m, &p, &c->ways.p[i], p.seed + (uint32_t)i * 31);
    opened(m, &p);
    roomed(m, &p, c);
    seated(m, &p, (float)c->long_);
    return p;
}
