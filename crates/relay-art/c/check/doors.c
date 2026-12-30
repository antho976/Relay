// A way through that one could walk, a door or an arch, and a hull that shuts it.
#include "check/spoilt.h"

#define F(...) jot_fmt(m, __VA_ARGS__)
enum { WIDE_MOST = 400, HIGH_ = 9 };
void check_doors(CheckSpoilt *w) {
    Mem *m = w->m, own;
    const ProbeForm *s = w->s;
    const V3 lo = s->lo, size = sub(s->hi, s->lo);
    // A body is half a metre wide and one metre sixty high, for a step over a sill.
    const float step = .1f, sill = .12f, body = .5f, tall = 1.6f;
    if (!w->f->hulls.n || size.c[2] < tall + sill || size.c[2] > 60.f || w->f->bones) return;
    mem_open(&own);
    Tri3s tris = {0};
    for (size_t i = 0; i < w->f->hulls.n; i++) {
        const Mesh *h = &w->f->hulls.p[i];
        for (size_t t = 0; t + 2 < h->corners.n; t += 3) PUSH(&own, tris, ((Tri3){{AT(h->at, AT(h->corners, t)), AT(h->at, AT(h->corners, t + 1)), AT(h->at, AT(h->corners, t + 2))}}));
    }
    const Bvh hulls = bvh_new(&own, tris, w->threads);
    for (int axis = 0; axis < 2; axis++) {
        // Through it along x, or along y; from side to side the other way.
        const int side = 1 - axis;
        const size_t cells = place((double)leastf(floorf(size.c[side] / step), (float)WIDE_MOST));
        if (size.c[side] < 2.f * body || cells < 3) continue;
        const float each = size.c[side] / (float)cells;
        const V3 way = axis ? v3(0.f, 1.f, 0.f) : v3(1.f, 0.f, 0.f);
        size_t best = 0, from = 0, run = 0, shut = 0, shut_best = 0;
        for (size_t i = 0; i <= cells; i++) {
            bool open = i < cells;
            size_t met = 0;
            for (int k = 0; k < HIGH_ && open; k++) {
                V3 p = lo;
                p.c[axis] -= .01f * s->big;
                p.c[side] += ((float)i + .5f) * each;
                p.c[2] += sill + (tall - sill) * ((float)k + .5f) / (float)HIGH_;
                open = !bvh_meets(&s->tree, p, way, size.c[axis] * 1.1f + .1f * s->big);
                met += open && bvh_meets(&hulls, p, way, size.c[axis] * 1.1f + .1f * s->big);
            }
            if (open) { run++; shut += met; continue; }
            if (run > best) { best = run; from = i - run; shut_best = shut; }
            run = shut = 0;
        }
        // Between two sides, or it is beside the thing; and with something over it.
        if ((float)best * each < body || !from || from + best >= cells) continue;
        V3 mid = mul(add(s->lo, s->hi), .5f);
        mid.c[side] = lo.c[side] + ((float)from + (float)best / 2.f) * each;
        mid.c[2] = lo.c[2] + tall;
        Hit h;
        V3 p = mid;
        p.c[axis] = lo.c[axis] + size.c[axis] / 2.f;
        if (!bvh_ray(&s->tree, p, v3(0.f, 0.f, 1.f), size.c[2], &h)) continue;
        const double part = (double)shut_best / (double)(best * HIGH_);
        if (part < .3) continue;
        mid.c[2] = lo.c[2] + (tall + h.t) / 2.f;
        ProbeSpots l = {0};
        PUSH(m, l, ((ProbeSpot){mid, (float)best * each, 1, PROBE_NONE, NULL}));
        check_told(w, "collision", F("what a game bumps into shuts the way through it, %s wide and %s high, at %s: %.0f %% of that opening is solid", probe_mm(m, (double)((float)best * each)), probe_mm(m, (double)(tall + h.t)), probe_at(m, mid), part * 100.), "hulls of the parts beside and over it, each by itself: one round all of it fills what is open", l, "m wide");
        break;
    }
    mem_close(&own);
}
