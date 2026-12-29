// How one gets on in a cave, asked of its rock along its ways.
#include <float.h>
#include "cave/cave.h"

typedef struct { float floor, high, wide; } Here;
static float free_to(const CavernNear *n, V3 at, V3 way, float most_) { for (float d = 0.05f; d < most_;) { const float s = -cavern_deep(n, add(at, mul(way, d))); if (s < 0.01f) return d; d += withinf(s * 0.7f, 0.02f, 0.4f); } return most_; }
CavernTold cavern_told(Mem *m, const CavernPlan *p) {
    CavernTold o = {.high = FLT_MAX, .wide = FLT_MAX}; float lo = FLT_MAX, hi = -FLT_MAX;
    for (size_t w = 0; w < p->ways.n; w++) {
        const CavernWay *way = &p->ways.p[w]; const Bead *b = p->beads.p + way->first; const size_t from = way->from ? 14 : 0, to = way->n - (way->to ? 14 : 0); Floats floors = {0}, runs = {0};
        for (size_t i = from; i < to; i += 2) {
            Mem own; mem_open(&own);
            const V3 at = b[i].at, on = b[i + 1 < to ? i + 1 : i].at, off = b[i > from ? i - 1 : i].at, go = unit(v3(on.c[0] - off.c[0], on.c[1] - off.c[1], 0.f)), side = v3(-go.c[1], go.c[0], 0.f), mid = v3(at.c[0], at.c[1], at.c[2] + 0.9f), pad = v3(6.f, 6.f, 6.f);
            const CavernNear n = cavern_near(&own, p, sub(at, pad), add(at, pad)); const float floor_ = cavern_floor(&n, mid, 2.f), roof = cavern_roof(&n, mid, 12.f);
            // Where another way or a room goes off, it is wide enough whichever way one looks.
            const V3 breast = v3(at.c[0], at.c[1], at.c[2] + 1.f); const float wide_ = free_to(&n, breast, side, 6.f) + free_to(&n, breast, mul(side, -1.f), 6.f);
            mem_close(&own);
            if (floor_ == -FLT_MAX) continue;
            const float high = (roof == FLT_MAX ? mid.c[2] + 12.f : roof) - floor_;
            if (high < o.high) { o.high = high; o.low = at; }
            if (wide_ < o.wide) { o.wide = wide_; o.narrow = at; }
            PUSH(m, floors, floor_); PUSH(m, runs, b[i].run);
            lo = leastf(lo, floor_); hi = mostf(hi, floor_);
            // Over two metres, so that a step is a step and no wall.
            for (size_t k = floors.n; k-- > 0;) if (LAST(runs) - runs.p[k] >= 2.f) { const float steep = atanf(fabsf(floor_ - floors.p[k]) / (LAST(runs) - runs.p[k])) * 57.29578f; if (steep > o.steep) { o.steep = steep; o.steepest = at; } break; }
        }
        if (to > from + 1) o.length += b[to - 1].run - b[from].run;
        for (int e = 0; e < 2; e++) {
            if (e ? way->to : way->from) continue;
            const Bead *end = &b[e ? to - 1 : from]; bool on = false;
            for (size_t k = 0; k < p->ways.n && !on; k++) if (k != w) for (size_t i = 0; i < p->ways.p[k].n && !on; i++) { const Bead *x = &p->beads.p[p->ways.p[k].first + i]; on = len(sub(x->at, end->at)) < x->half + 0.8f; }
            // A room of its own is a place to be, not a dead end; one says so all the same, for there is but one way out.
            if (!on) PUSH(m, o.ends, end->at);
        }
    }
    if (o.high == FLT_MAX) o.high = o.wide = 0.f;
    o.drop = hi > lo ? hi - lo : 0.f;
    return o;
}
