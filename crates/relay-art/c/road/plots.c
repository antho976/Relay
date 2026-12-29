// Where a town's houses stand, its lamps, its trees and its signs: beside all that has ground laid out for them. A house stands with its whole
// front on the edge of its street, and nowhere on another street, on another house, in water or over a drop.
#include "road/road.h"

/// A line of fronts: it goes with what it faces on its left or its right, always so that the houses are to the left of the way it goes.
typedef struct { D3s p; double long_, back; int rank; bool square; } Line;
LIST(Line, Lines);
typedef struct { D2 mid, x, half; } Taken;                      // a rectangle: its middle, the way of its front, half its two sides
LIST(Taken, Takens);
typedef struct { Mem *m; const Ground *g; Takens taken; RoadSpots out; Rolls d; float half; } Plots;

static D3 on_line(const Line *l, double s) {
    for (size_t i = 0; i + 1 < l->p.n; i++) {
        const D3 a = l->p.p[i], b = l->p.p[i + 1]; const double far = hypot(b.c[0] - a.c[0], b.c[1] - a.c[1]);
        if (s <= far || i + 2 == l->p.n) return dadd(a, dmul(dsub(b, a), far > 1e-9 ? least(s / far, 1.) : 0.));
        s -= far;
    }
    return AT(l->p, 0);
}
static double line_long(D3s p) { double all = 0.; for (size_t i = 0; i + 1 < p.n; i++) all += hypot(p.p[i + 1].c[0] - p.p[i].c[0], p.p[i + 1].c[1] - p.p[i].c[1]); return all; }
static bool crossed(const Taken *a, const Taken *b) {
    const D2 way[4] = {a->x, d2(-a->x.c[1], a->x.c[0]), b->x, d2(-b->x.c[1], b->x.c[0])}; const double dx = b->mid.c[0] - a->mid.c[0], dy = b->mid.c[1] - a->mid.c[1];
    for (int i = 0; i < 4; i++) {
        double r = 0.;
        for (int k = 0; k < 2; k++) { const Taken *t = k ? b : a; r += fabs(t->x.c[0] * way[i].c[0] + t->x.c[1] * way[i].c[1]) * t->half.c[0] + fabs(-t->x.c[1] * way[i].c[0] + t->x.c[0] * way[i].c[1]) * t->half.c[1]; }
        if (fabs(dx * way[i].c[0] + dy * way[i].c[1]) >= r) return false;
    }
    return true;
}
/// Whether anything that is gone on, or what is beside it, is there.
static bool on_road(const RoadNet *net, V2 p, float by) {
    float s, x;
    for (size_t i = 0; i < net->ways.n; i++) {
        const RoadWay *w = &net->ways.p[i]; const V2 a = AT(w->p, 0); const float far = lane_edge(w) + by;
        if (hypotf(p.c[0] - a.c[0], p.c[1] - a.c[1]) > lane_long(w) + far) continue;
        lane_seen(w, p, &s, &x);
        if (fabsf(x) < far) return true;
    }
    for (size_t i = 0; i < net->knots.n; i++) if (net->knots.p[i].rim.n && lane_holds(net->knots.p[i].rim, p.c[0], p.c[1])) return true;
    return false;
}
/// Whether a house may stand on it whose doorstep is at `z`.
static bool sound(const Plots *q, const Taken *t, double z) {
    const Ground *g = q->g;
    for (size_t i = 0; i < q->taken.n; i++) if (crossed(t, &q->taken.p[i])) return false;
    const size_t nx = upper_n(many_of(ceil(t->half.c[0] * 2. / 2.)), 2), ny = upper_n(many_of(ceil(t->half.c[1] * 2. / 2.)), 2);
    for (size_t i = 0; i <= nx; i++) for (size_t j = 0; j <= ny; j++) {
        const double u = t->half.c[0] * (2. * (double)i / (double)nx - 1.) * 0.97, v = t->half.c[1] * (2. * (double)j / (double)ny - 1.) * 0.97, x = t->mid.c[0] + t->x.c[0] * u - t->x.c[1] * v, y = t->mid.c[1] + t->x.c[1] * u + t->x.c[0] * v;
        if (fabs(x) > (double)q->half - 1. || fabs(y) > (double)q->half - 1.) return false;
        const size_t cx = place((double)roundf(((float)x + q->half) / g->step)), cy = place((double)roundf(((float)y + q->half) / g->step));
        if (AT(g->wet, lower_n(cy, g->n - 1) * g->n + lower_n(cx, g->n - 1)) > 0.3f || fabs((double)terra_at(g, x, y) - z) > 1.5 || on_road(&g->roads, uv2((float)x, (float)y), -0.15f)) return false;
    }
    return true;
}

static void lines_of(Plots *q, Lines *out) {
    const RoadNet *net = &q->g->roads; Mem *m = q->m;
    for (size_t i = 0; i < net->knots.n; i++) {
        const RoadKnot *k = &net->knots.p[i];
        if (!k->rim.n || k->half < 1.f) continue;
        // Round a square, each side of it a line; the houses are outside, so it goes round to the right.
        for (size_t j = 0; j < k->rim.n; j++) {
            const V2 a = k->rim.p[(j + 1) % k->rim.n], b = k->rim.p[j]; Line l = {.back = (double)k->half, .rank = 100, .square = true};
            for (int e = 0; e < 2; e++) { const V2 p = e ? b : a; PUSH(m, l.p, d3((double)p.c[0], (double)p.c[1], (double)(k->at.c[2] + k->lean.c[0] * (p.c[0] - k->at.c[0]) + k->lean.c[1] * (p.c[1] - k->at.c[1])) + 0.12)); }
            l.long_ = line_long(l.p);
            PUSH(m, *out, l);
        }
    }
    for (size_t i = 0; i < net->ways.n; i++) {
        const RoadWay *w = &net->ways.p[i]; const float a = w->knot[0] >= 0 ? w->cut[0] * 0.6f : 0.5f, b = lane_long(w) - (w->knot[1] >= 0 ? w->cut[1] * 0.6f : 0.5f);
        if (w->plots < 1.f || road_line(w->is) || w->is == ROAD_RAIL || b - a < 3.f) continue;
        const double off = (double)lane_edge(w) + (road_kerb(w) > 0.f ? 0.02 : 1.); const size_t n = upper_n(place((double)((b - a) / 1.5f)), 1);
        for (int side = 0; side < 2; side++) {
            Line l = {.back = (double)w->plots, .rank = road_kinds[w->is].rank * 4 + (int)w->half};
            for (size_t k = 0; k <= n; k++) { const double s = (double)a + (double)(b - a) * (double)(side ? n - k : k) / (double)n; D3 p = lane_at(w, s, side ? -off : off, 0.); p.c[2] = (double)lane_high(w, (float)s) + (double)road_kerb(w) + 0.03; PUSH(m, l.p, p); }
            l.long_ = line_long(l.p);
            PUSH(m, *out, l);
        }
    }
    // Those that count most first: the square, then the widest streets.
    for (size_t i = 1; i < out->n; i++) for (size_t j = i; j && out->p[j].rank > out->p[j - 1].rank; j--) { const Line t = out->p[j]; out->p[j] = out->p[j - 1]; out->p[j - 1] = t; }
}
static void housed(Plots *q, const Line *l, const RoadFeet *of, double gap) {
    size_t last = SIZE_MAX; double s = 0.;
    while (s < l->long_ - 1.) {
        const size_t from = lower_n(many_of(NEXT(q->d) * (double)of->n), of->n - 1); bool put = false;
        for (size_t t = 0; t < of->n && !put; t++) {
            const size_t k = (from + t) % of->n; const RoadFoot *f = &of->p[k]; const double w = f->right - f->left;
            if ((k == last && of->n > 1 && t + 1 < of->n) || s + w > l->long_ + w * 0.3) continue;
            // From corner to corner of its front along a line that bends.
            const D3 a = on_line(l, s); double u = w; D3 b = a;
            for (int e = 0; e < 6; e++) { b = on_line(l, s + u); u += w - hypot(b.c[0] - a.c[0], b.c[1] - a.c[1]); if (u > w * 1.6) break; }
            const double far = hypot(b.c[0] - a.c[0], b.c[1] - a.c[1]);
            if (far < w * 0.55) continue;
            const D2 x = d2((b.c[0] - a.c[0]) / far, (b.c[1] - a.c[1]) / far), in = d2(-x.c[1], x.c[0]); const double deep = f->front + f->back, z = (a.c[2] + b.c[2]) / 2.;
            // It stands back so far that a street which bends towards it goes by its front.
            double back = 0.;
            for (int e = 1; e < 6; e++) { const D3 p = on_line(l, s + u * e / 6.); back = most(back, (p.c[0] - a.c[0]) * in.c[0] + (p.c[1] - a.c[1]) * in.c[1]); }
            const D2 mid = d2(a.c[0] + x.c[0] * w / 2., a.c[1] + x.c[1] * w / 2.); const Taken take = {d2(mid.c[0] + in.c[0] * (back + deep / 2.), mid.c[1] + in.c[1] * (back + deep / 2.)), x, d2(w / 2. - 0.02, deep / 2.)};
            if (fabs(a.c[2] - b.c[2]) > 1.1 || !sound(q, &take, z)) continue;
            const double shift = -(f->left + f->right) / 2., out = back + f->front;
            // Nowhere over the ground, but its doorstep no lower than a step under the street.
            double foot = least(least(a.c[2], b.c[2]) + 0.06, z); const double lowest = foot - 0.3;
            for (int e = 0; e < 9; e++) { const double p = take.half.c[0] * (e % 3 - 1), r = take.half.c[1] * (e / 3 - 1); foot = least(foot, (double)terra_at(q->g, take.mid.c[0] + x.c[0] * p - x.c[1] * r, take.mid.c[1] + x.c[1] * p + x.c[0] * r) + 0.02); }
            foot = most(foot, lowest);
            PUSH(q->m, q->out, (RoadSpot){ROAD_HOUSES, (uint32_t)k, d3(mid.c[0] + in.c[0] * out + x.c[0] * shift, mid.c[1] + in.c[1] * out + x.c[1] * shift, foot), atan2(x.c[1], x.c[0]) * 180. / PI64});
            PUSH(q->m, q->taken, take);
            last = k; s += u + gap; put = true;
        }
        if (!put) s += 1.2;
    }
}
/// One of them at a place, if nothing is there yet.
static void stands(Plots *q, uint32_t of, size_t many, D3 at, double yaw, double room) {
    if (!many) return;
    const Taken t = {d2(at.c[0], at.c[1]), d2(1., 0.), d2(room, room)}; const uint32_t which = (uint32_t)lower_n(many_of(NEXT(q->d) * (double)many), many - 1);
    for (size_t i = 0; i < q->taken.n; i++) if (crossed(&t, &q->taken.p[i])) return;
    for (size_t i = 0; i < q->out.n; i++) { const RoadSpot *o = &q->out.p[i]; if (o->of != ROAD_HOUSES && hypot(o->at.c[0] - at.c[0], o->at.c[1] - at.c[1]) < (of == ROAD_TREES && o->of == ROAD_TREES ? 5. : 2.)) return; }
    PUSH(q->m, q->out, (RoadSpot){of, which, at, yaw});
}
static void furnished(Plots *q, const RoadFeet of[ROAD_GOODS], double every) {
    const RoadNet *net = &q->g->roads;
    for (size_t i = 0; i < net->knots.n; i++) {
        const RoadKnot *k = &net->knots.p[i]; const size_t n = k->arms.n;
        if (k->rim.n && k->half >= 1.f) {
            // Lamps where its kerb is, trees a few steps further in.
            for (int tree = 0; tree < 2; tree++) for (size_t j = 0; j < k->rim.n; j++) {
                const V2 a = k->rim.p[j], b = k->rim.p[(j + 1) % k->rim.n]; const double x = (double)(b.c[0] - a.c[0]), y = (double)(b.c[1] - a.c[1]), l = most(hypot(x, y), 1e-6), in = tree ? 5.2 : 2.2, step = tree ? 8. : least(every, 14.), room = l - in * 2.; const size_t many = room > 0. ? many_of(round(room / step)) : 0;
                for (size_t t = 0; t <= many && room > 0.; t++) {
                    const double s = in + (many ? room * (double)t / (double)many : room / 2.), px = (double)a.c[0] + (x * s - y * in) / l, py = (double)a.c[1] + (y * s + x * in) / l; bool way = false;
                    // Not where one drives in.
                    for (size_t e = 0; e < n; e++) { const Arm m_ = lane_arm(net, k->arms.p[e]); float along, off; lane_seen(m_.w, uv2((float)px, (float)py), &along, &off); way |= fabsf(off) < m_.w->half + (tree ? 2.2f : 0.3f); }
                    if (way) continue;
                    const double z = (double)(k->at.c[2] + k->lean.c[0] * ((float)px - k->at.c[0]) + k->lean.c[1] * ((float)py - k->at.c[1])) + (tree ? -0.02 : 0.11);
                    stands(q, tree ? ROAD_TREES : ROAD_LAMPS, of[tree ? ROAD_TREES : ROAD_LAMPS].n, d3(px, py, z), tree ? NEXT(q->d) * 360. : atan2(y, x) * 180. / PI64 + 180., 0.2);
                }
            }
        } else if (n > 2) {
            // Where ways part: on the corner between the two that are farthest apart.
            size_t best = 0; double wide_ = -1.;
            for (size_t e = 0; e < n; e++) { const Arm a = lane_arm(net, k->arms.p[e]), b = lane_arm(net, k->arms.p[(e + 1) % n]); const D3 p = lane_mouth(&a, (double)lane_edge(a.w), 0.), r = lane_mouth(&b, -(double)lane_edge(b.w), 0.); const double far = hypot(r.c[0] - p.c[0], r.c[1] - p.c[1]) * (a.on.c[0] * b.on.c[0] + a.on.c[1] * b.on.c[1] < -0.8f ? 0.2 : 1.); if (far > wide_) { wide_ = far; best = e; } }
            const Arm a = lane_arm(net, k->arms.p[best]), b = lane_arm(net, k->arms.p[(best + 1) % n]); const double inner = road_kerb(a.w) > 0.f ? 0.5 : 0.9; const D3 p = lane_mouth(&a, (double)a.w->half + inner, 0.), r = lane_mouth(&b, -(double)b.w->half - inner, 0.), at = lane_corner(p, uv2(-a.on.c[0], -a.on.c[1]), r, b.on, 0.5);
            stands(q, ROAD_SIGNS, of[ROAD_SIGNS].n, d3(at.c[0], at.c[1], road_kerb(a.w) > 0.f ? at.c[2] + (double)road_kerb(a.w) : (double)terra_at(q->g, at.c[0], at.c[1])), atan2((double)a.on.c[1], (double)a.on.c[0]) * 180. / PI64, 0.2);
        }
    }
    for (size_t i = 0; i < net->ways.n; i++) {
        const RoadWay *w = &net->ways.p[i]; const double a = w->knot[0] >= 0 ? (double)w->cut[0] + 1.5 : 1., b = (double)lane_long(w) - (w->knot[1] >= 0 ? (double)w->cut[1] + 1.5 : 1.);
        if (w->plots < 1.f || !road_paved(w->is) || b - a < 6.) continue;
        const bool kerb = road_kerb(w) > 0.f; const double off = kerb ? (double)w->half + 0.45 : (double)lane_edge(w) + 0.3; const size_t many = upper_n(many_of(round((b - a) / every)), 1);
        for (size_t k = 0; k < many; k++) {
            const double s = a + (b - a) * ((double)k + 0.5) / (double)many, side = (k + i) % 2 ? -1. : 1.; const V2 on = lane_on(w, (float)s); D3 at = lane_at(w, s, off * side, 0.);
            if (lane_over(w, (float)s)) continue;
            at.c[2] = kerb ? at.c[2] + (double)road_kerb(w) : (double)terra_at(q->g, at.c[0], at.c[1]);
            // It looks over the street.
            stands(q, ROAD_LAMPS, of[ROAD_LAMPS].n, at, atan2((double)on.c[1], (double)on.c[0]) * 180. / PI64 + (side > 0. ? 0. : 180.), 0.12);
        }
        if (w->walk > 2.6f) for (double s = a + 4.; s < b - 4.; s += 11.) for (int side = -1; side < 2; side += 2) { D3 at = lane_at(w, s, ((double)w->half + 0.7) * side, 0.); at.c[2] += (double)road_kerb(w) - 0.02; if (!lane_over(w, (float)s)) stands(q, ROAD_TREES, of[ROAD_TREES].n, at, NEXT(q->d) * 360., 0.3); }
    }
}
RoadSpots road_plots(Mem *m, const Ground *g, const RoadFeet of[ROAD_GOODS], double gap, double every, uint32_t seed) {
    Plots q = {.m = m, .g = g, .d = rolls_new(seed, 0x9107), .half = g->step * (float)(g->n - 1) / 2.f}; Lines all = {0};
    if (!g->wet.n) return q.out;
    if (of[ROAD_HOUSES].n) { lines_of(&q, &all); for (size_t i = 0; i < all.n; i++) housed(&q, &all.p[i], &of[ROAD_HOUSES], gap); }
    furnished(&q, of, every);
    return q.out;
}
