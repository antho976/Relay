// What stands along a line and is not gone on: a wall laid without mortar, a fence of posts and rails, and the wall that holds a bank. They follow
// the ground as it lies, and leave off where a road or a stream goes through.
#include "road/road.h"

/// Whether a road, a square or what is beside them is there.
static bool taken(const RoadNet *net, V2 p, float by) {
    float s, x;
    for (size_t i = 0; i < net->ways.n; i++) {
        const RoadWay *w = &net->ways.p[i]; const V2 a = AT(w->p, 0), b = LAST(w->p); const float all = lane_long(w), far = lane_edge(w) + by;
        if (road_line(w->is) || hypotf(p.c[0] - a.c[0], p.c[1] - a.c[1]) > all + far || hypotf(p.c[0] - b.c[0], p.c[1] - b.c[1]) > all + far) continue;
        lane_seen(w, p, &s, &x);
        if (fabsf(x) < far) return true;
    }
    for (size_t i = 0; i < net->knots.n; i++) if (net->knots.p[i].rim.n && lane_holds(net->knots.p[i].rim, p.c[0], p.c[1])) return true;
    return false;
}
/// Whether it would stand in water.
static bool in_water(const Ground *g, V2 p) {
    const float half = g->step * (float)(g->n - 1) / 2.f; const size_t x = lower_n(place((double)((p.c[0] + half) / g->step + 0.5f)), g->n - 1), y = lower_n(place((double)((p.c[1] + half) / g->step + 0.5f)), g->n - 1);
    return g->wet.n && AT(g->wet, y * g->n + x) > 0.6f;
}
/// What is left of it.
static D2s left_of(Mem *m, const Site *q, const RoadWay *w, float by) {
    D2s o = {0}; const float all = lane_long(w); const size_t n = upper_n(place((double)(all / 0.3f)), 2); bool in = false;
    for (size_t i = 0; i <= n; i++) {
        const float s = all * (float)i / (float)n; const V2 p = lane_place(w, s); const bool free_ = !taken(q->net, p, by) && (w->is == ROAD_BANK || !in_water(q->g, p));
        if (free_ && !in) PUSH(m, o, d2((double)s, (double)s));
        if (free_) LAST(o).c[1] = (double)s;
        in = free_;
    }
    size_t k = 0;
    for (size_t i = 0; i < o.n; i++) if (o.p[i].c[1] - o.p[i].c[0] > 0.8) o.p[k++] = o.p[i];
    o.n = k;
    return o;
}
/// As `spar_along`, but z over the ground under it.
typedef struct { const RoadWay *w; const Ground *g; double s, lean; } Over_;
static double ground_at(const Over_ *o, double s) {
    double sum = 0.;
    for (int i = -1; i < 2; i++) for (int k = -1; k < 2; k++) { const D3 p = lane_at(o->w, s + 0.7 * i, 0.35 * k, 0.); sum += (double)terra_at(o->g, p.c[0], p.c[1]); }
    return sum / 9.;
}
static D3 over_at(const void *of, D3 p) { const Over_ *o = of; const D3 q = lane_at(o->w, o->s + p.c[0], p.c[1] * (1. - o->lean * p.c[2]), 0.); return d3(q.c[0], q.c[1], ground_at(o, o->s + p.c[0]) + p.c[2]); }

static void walled(Site *q, const RoadWay *w, const D2s *runs) {
    const double thick = (double)w->half * 1.25, high = (double)w->high, cope = 0.24, body = high - cope; const uint8_t lv = q->w.level; Rolls *d = &q->d; const Over_ on = {w, q->g, 0., 0.24 / most(high, 0.4)}; const Map at = MAP(over_at, on);
    const Cut face = {.bevel = 0., .rough = 0.035, .grain = 0}, top = {.bevel = lv ? 0. : 0.022, .rough = 0.02, .grain = 2, .knock = 0.12};
    for (size_t i = 0; i < runs->n; i++) {
        const double a = runs->p[i].c[0], b = runs->p[i].c[1];
        if (lv > 1) { const double step = lv > 2 ? 4. : 2.; for (double x = a; x < b; x += step) spar_block(q, R_STONE, d3(x, -thick, -0.2), d3(least(x + step, b), thick, high), &face, at); continue; }
        // Courses of no one height, the low ones of the largest stones, each lying over a joint of the one below; two faces of them, and both seen.
        const size_t n = upper_n(many_of(round((body + 0.15) / 0.205)), 2); double z = -0.15;
        for (size_t c = 0; c < n; c++) {
            const double t = (double)c / (double)n, h = (body + 0.15) / (double)n * (1.18 - 0.36 * t); double x = a + (c % 2 ? 0.18 : 0.);
            if (c % 2) spar_block(q, R_STONE, d3(a, -thick, z), d3(a + 0.18, thick, z + h), &face, at);
            while (x < b - 0.04) {
                double l = FROM(*d, 0.24, 0.58) * (1.15 - 0.4 * t), up = FROM(*d, -0.02, 0.02); const double out0 = FROM(*d, -0.03, 0.035), out1 = FROM(*d, -0.03, 0.035); const bool through = NEXT(*d) < 0.12;
                if (b - x - l < 0.18) l = b - x;
                if (through || l > 0.5) spar_block(q, R_STONE, d3(x + 0.004, -thick - out0, z), d3(x + l - 0.004, thick + out1, z + h + up), &face, at);
                else { const double split = l * FROM(*d, 0.35, 0.65); spar_block(q, R_STONE, d3(x + 0.004, -thick - out0, z), d3(x + l - 0.004, 0.01, z + h + up), &face, at); spar_block(q, R_STONE, d3(x + 0.004, -0.01, z + 0.005), d3(x + split, thick + out1, z + h + up * 0.5), &face, at); spar_block(q, R_STONE, d3(x + split + 0.006, -0.01, z), d3(x + l - 0.004, thick + out0, z + h - up * 0.5), &face, at); }
                x += l;
            }
            z += h;
        }
        // Flat stones set on edge along its top.
        for (double x = a; x < b - 0.05;) {
            const double l = FROM(*d, 0.09, 0.19) * (lv ? 2. : 1.), up = FROM(*d, -0.05, 0.05), s = FROM(*d, -0.03, 0.03);
            spar_block(q, R_STONE, d3(x + 0.004, -thick * 0.80 + s, body - 0.03), d3(least(x + l, b) - 0.004, thick * 0.80 + s, high + up), &top, at);
            x += l;
        }
    }
}
/// A bar between two places over the ground.
typedef struct { D3 at, x, y, z; } Free;
static D3 free_at(const void *of, D3 p) { const Free *b = of; return dadd(b->at, dadd(dmul(b->x, p.c[0]), dadd(dmul(b->y, p.c[1]), dmul(b->z, p.c[2])))); }
static void between_(Site *q, D3 a, D3 b, double wide_, double high, const Cut *c) {
    const D3 way = dsub(b, a), x = dway(way), y = dway(dcross(fabs(x.c[2]) > 0.99 ? d3(1., 0., 0.) : d3(0., 0., 1.), x)); const Free k = {a, x, y, dcross(x, y)};
    spar_block(q, R_WOOD, d3(0., -wide_ / 2., -high / 2.), d3(dlen(way), wide_ / 2., high / 2.), c, MAP(free_at, k));
}
static void fenced(Site *q, const RoadWay *w, const D2s *runs) {
    const uint8_t lv = q->w.level; const Cut post = {.bevel = lv ? 0. : 0.010, .rough = 0.006, .grain = 2, .knock = 0.06}, rail = {.bevel = lv ? 0. : 0.005, .rough = 0.005, .grain = 0, .knock = 0.04}; const Over_ on = {w, q->g, 0., 0.}; const double high = (double)w->high; Rolls *d = &q->d;
    for (size_t i = 0; i < runs->n; i++) {
        const double a = runs->p[i].c[0], b = runs->p[i].c[1]; const size_t n = upper_n(many_of(round((b - a) / 2.4)), 1); D3 was = {{0., 0., 0.}};
        for (size_t k = 0; k <= n; k++) {
            const double s = a + (b - a) * (double)k / (double)n, tilt = FROM(*d, -0.035, 0.035), side = FROM(*d, -0.035, 0.035), up = FROM(*d, -0.03, 0.05), t = FROM(*d, 0.055, 0.07); const D3 at = over_at(&on, d3(s, 0., 0.)); const V2 go = lane_on(w, (float)s);
            const D3 x = d3((double)go.c[0], (double)go.c[1], tilt), y = d3(-(double)go.c[1], (double)go.c[0], side); const Free f = {at, x, y, d3(-(double)go.c[0] * tilt, -(double)go.c[1] * tilt, 1.)};
            spar_block(q, R_WOOD, d3(-t, -t, -0.45), d3(t, t, high + up), &post, MAP(free_at, f));
            if (k) for (int r = 0; r < 3; r++) {
                const double z = high * (0.90 - 0.31 * r), z0 = z + FROM(*d, -0.02, 0.02), z1 = z + FROM(*d, -0.02, 0.02), off = 0.078; const D3 left = d3(-(double)go.c[1] * off, (double)go.c[0] * off, 0.);
                between_(q, dadd(dadd(was, left), d3(0., 0., z0)), dadd(dadd(at, left), d3(0., 0., z1)), 0.032, 0.115, &rail);
            }
            was = at;
        }
    }
}
/// It holds what is to its left; to its right it goes down.
static void banked(Site *q, const RoadWay *w, const D2s *runs) {
    Mem *m = q->w.m; const Along on = {w, 0., false}; const double t = (double)w->half, high = (double)w->high; const uint8_t lv = q->w.level; const Cut cut = {.bevel = lv ? 0. : 0.02, .rough = 0.008, .grain = 0, .knock = 0.06}; const Map at = MAP(spar_along, on); Rolls *d = &q->d;
    for (size_t i = 0; i < runs->n; i++) {
        const double a = runs->p[i].c[0], b = runs->p[i].c[1], step = lv > 1 ? 6. : 2.; const size_t n = upper_n(many_of(ceil((b - a) / step)), 1);
        for (size_t k = 0; k < n; k++) {
            const double x0 = a + (b - a) * (double)k / (double)n, x1 = a + (b - a) * (double)(k + 1) / (double)n; double low = -high - 0.5;
            // As deep as the ground before it goes.
            for (int j = 0; j < 3; j++) { const D3 p = spar_along(&on, d3(x0 + (x1 - x0) * j / 2., -t - 0.4, 0.)); low = least(low, (double)terra_at(q->g, p.c[0], p.c[1]) - p.c[2] - 0.4); }
            const double y0 = x0 + (k ? 5e-4 : 0.), y1 = x1 - (k + 1 < n ? 5e-4 : 0.); const D2s side = D2S(d2(y0, low), d2(y1, low), d2(y1, -0.16), d2(y0, -0.16));
            spar_slab(q, R_MASONRY, &side, 1, -t, t * 0.6, at);
        }
        for (double x = a; x < b - 0.05;) {
            double l = FROM(*d, 0.8, 1.3) * (lv > 1 ? 3. : 1.); const double out = FROM(*d, -0.012, 0.012);
            if (b - x - l < 0.5) l = b - x;
            spar_block(q, R_STONE, d3(x + 0.005, -t - 0.07 + out, -0.17), d3(x + l - 0.005, t * 0.85, 0.03), &cut, at);
            x += l;
        }
    }
}
void road_fence(Site *q, const RoadWay *w) {
    if (q->want != R_STONE && q->want != R_WOOD && q->want != R_MASONRY) return;
    const D2s runs = left_of(q->w.m, q, w, w->is == ROAD_FENCE ? 0.15f : 0.45f);
    switch (w->is) { case ROAD_WALL: walled(q, w, &runs); return; case ROAD_FENCE: fenced(q, w, &runs); return; case ROAD_BANK: banked(q, w, &runs); return; default: return; }
}
