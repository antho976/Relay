// A way as a line one goes along, the corners between two of them, and all of them as bytes.
#include "road/road.h"

const RoadKind road_kinds[ROAD_KINDS] = {
    [ROAD_ASPHALT] = {"asphalt", 6.5, 0., 0.09, 45., 36., 1.0, 0.38, 9., 1.3, 0., ROAD_BEAM, 9},
    [ROAD_STREET] = {"street", 7., 2., 0.10, 9., 18., 0.25, 0., 6., 1.3, 0., ROAD_BEAM, 8},
    [ROAD_COBBLE] = {"cobble", 5., 1.3, 0.13, 6., 11., 0.2, 0., 3.4, 1.1, 0., ROAD_STONE, 7},
    [ROAD_LANE] = {"lane", 2.8, 0., 0.18, 2.2, 6., 0.2, 0., 1.0, 0.9, 0., ROAD_STONE, 5},
    [ROAD_GRAVEL] = {"gravel", 4., 0., 0.12, 14., 14., 0.7, 0.24, 5., 1.1, 0., ROAD_WOOD, 6},
    [ROAD_TRACK] = {"track", 2.6, 0., 0.17, 8., 9., 0.4, 0., 4., 0.9, 0., ROAD_WOOD, 4},
    [ROAD_PATH] = {"path", 1.4, 0., 0.30, 2.5, 4., 0.3, 0., 1.0, 0.7, 0., ROAD_WOOD, 3},
    [ROAD_RAIL] = {"rail", 3.4, 0., 0.03, 140., 70., 1.0, 0.40, 9., 1.6, 0., ROAD_TRUSS, 10},
    [ROAD_WALL] = {"wall", 0.5, 0., 9., 0.5, 0., 0., 0., 0., 0., 1.2, ROAD_NO_BRIDGE, 0},
    [ROAD_FENCE] = {"fence", 0.12, 0., 9., 0.5, 0., 0., 0., 0., 0., 1.15, ROAD_NO_BRIDGE, 0},
    [ROAD_BANK] = {"bank", 0.7, 0., 0.02, 3., 22., 0., 0., 0., 0.8, 1.6, ROAD_NO_BRIDGE, 0},
    [ROAD_SQUARE] = {"square", 28., 0., 0.03, 0., 0., 0.3, 0., 0., 0., 0., ROAD_NO_BRIDGE, 7},
};
const char *const road_bridges[ROAD_BRIDGES] = {"none", "stone", "wood", "beam", "truss"};
RoadIs road_kind(Text name) { uint32_t i = 0; while (i < ROAD_KINDS && !IS(name, road_kinds[i].name)) i++; return (RoadIs)i; }

// ---- along it
typedef struct { size_t i; float t; } Spot;
static Spot spot(const RoadWay *w, float s) { const float x = withinf(s / w->step, 0.f, (float)(w->p.n - 1)); const size_t i = lower_n(place((double)x), w->p.n - 2); return (Spot){i, x - (float)i}; }
static float between(Floats v, Spot q) { const float a = AT(v, q.i), b = AT(v, q.i + 1); return a + (b - a) * q.t; }
float lane_long(const RoadWay *w) { return w->step * (float)(w->p.n - 1); }
V2 lane_place(const RoadWay *w, float s) { const Spot q = spot(w, s); const V2 a = AT(w->p, q.i), b = AT(w->p, q.i + 1); return uv2(a.c[0] + (b.c[0] - a.c[0]) * q.t, a.c[1] + (b.c[1] - a.c[1]) * q.t); }
V2 lane_on(const RoadWay *w, float s) {
    const V2 a = lane_place(w, s - w->step), b = lane_place(w, s + w->step); const float x = b.c[0] - a.c[0], y = b.c[1] - a.c[1], l = mostf(hypotf(x, y), 1e-6f);
    return uv2(x / l, y / l);
}
float lane_high(const RoadWay *w, float s) { return between(w->z, spot(w, s)); }
float lane_bank(const RoadWay *w, float s) { return between(w->bank, spot(w, s)); }
D3 lane_at(const RoadWay *w, double s, double x, double up) {
    const float at = (float)s; const V2 o = lane_place(w, at), d = lane_on(w, at);
    return d3((double)o.c[0] - (double)d.c[1] * x, (double)o.c[1] + (double)d.c[0] * x, (double)lane_high(w, at) + (double)lane_bank(w, at) * x + up);
}
bool lane_over(const RoadWay *w, float s) { for (size_t i = 0; i < w->over.n; i++) if (s >= w->over.p[i].from && s <= w->over.p[i].to) return true; return false; }
Course lane_course(const RoadWay *w) { return (Course){.p = w->p, .z = w->z, .step = w->step, .seed = w->seed, .width = w->half * 2.f}; }
void lane_seen(const RoadWay *w, V2 p, float *s, float *x) {
    float best = 3.40282347e38f;
    *s = 0.f;
    for (size_t i = 0; i + 1 < w->p.n; i++) {
        const V2 a = w->p.p[i], b = w->p.p[i + 1]; const float ex = b.c[0] - a.c[0], ey = b.c[1] - a.c[1], qx = p.c[0] - a.c[0], qy = p.c[1] - a.c[1], t = withinf((qx * ex + qy * ey) / mostf(ex * ex + ey * ey, 1e-12f), 0.f, 1.f), d = squaref(qx - ex * t) + squaref(qy - ey * t);
        if (d < best) { best = d; *s = ((float)i + t) * w->step; }
    }
    const V2 o = lane_place(w, *s), d = lane_on(w, *s);
    const float left = d.c[0] * (p.c[1] - o.c[1]) - d.c[1] * (p.c[0] - o.c[0]);
    *x = copysignf(sqrtf(best), left);
}
float lane_edge(const RoadWay *w) { return w->half + w->walk + (float)SPOT(road_kinds, w->is).side; }
float road_kerb(const RoadWay *w) { return w->walk > 0.3f ? w->is == ROAD_STREET ? 0.12f : w->is == ROAD_COBBLE ? 0.10f : 0.f : 0.f; }

// ---- knots
Arm lane_arm(const RoadNet *n, uint32_t arm) {
    const RoadWay *w = &AT(n->ways, arm / 2); const bool end = arm % 2; const float s = end ? lane_long(w) - w->cut[1] : w->cut[0]; const V2 on = lane_on(w, s);
    return (Arm){w, arm / 2, end, s, lane_place(w, s), end ? uv2(-on.c[0], -on.c[1]) : on};
}
D3 lane_mouth(const Arm *a, double x, double up) { return lane_at(a->w, (double)a->cut, a->end ? -x : x, up); }
D3 lane_corner(D3 a, V2 out, D3 b, V2 in, double t) {
    // Where the two edges would meet if they went on; two that go one way on are joined by an easy bend.
    const double ox = (double)out.c[0], oy = (double)out.c[1], ix = -(double)in.c[0], iy = -(double)in.c[1], x = b.c[0] - a.c[0], y = b.c[1] - a.c[1], turn = ox * iy - oy * ix, far = hypot(x, y); D3 o;
    double u = fabs(turn) > 0.05 ? (x * iy - y * ix) / turn : -1., v = fabs(turn) > 0.05 ? (x * oy - y * ox) / turn : -1.;
    if (u > 0. && v > 0. && u < far * 3. && v < far * 3.) {
        const D2 p = d2(a.c[0] + ox * u, a.c[1] + oy * u); const double k = 1. - t;
        o = d3(a.c[0] * k * k + p.c[0] * 2. * k * t + b.c[0] * t * t, a.c[1] * k * k + p.c[1] * 2. * k * t + b.c[1] * t * t, 0.);
    } else {
        const double q = t * t, c = q * t, h = far * 0.8, f0 = 2. * c - 3. * q + 1., f1 = c - 2. * q + t, f2 = -2. * c + 3. * q, f3 = c - q;
        o = d3(a.c[0] * f0 + ox * h * f1 + b.c[0] * f2 - ix * h * f3, a.c[1] * f0 + oy * h * f1 + b.c[1] * f2 - iy * h * f3, 0.);
    }
    o.c[2] = a.c[2] + (b.c[2] - a.c[2]) * t;
    return o;
}
V2s lane_rim(Mem *m, const RoadNet *n, size_t knot, bool outer) {
    const RoadKnot *k = &AT(n->knots, knot); V2s o = {0};
    if (k->rim.n) return k->rim;
    for (size_t i = 0; i < k->arms.n; i++) {
        const Arm a = lane_arm(n, k->arms.p[i]), b = lane_arm(n, k->arms.p[(i + 1) % k->arms.n]);
        const double wa = (double)(outer ? lane_edge(a.w) : a.w->half), wb = (double)(outer ? lane_edge(b.w) : b.w->half);
        const D3 r = lane_mouth(&a, -wa, 0.), l = lane_mouth(&a, wa, 0.), next = lane_mouth(&b, -wb, 0.);
        PUSH(m, o, uv2((float)r.c[0], (float)r.c[1]));
        for (int j = 0; j < 6; j++) { const D3 q = lane_corner(l, uv2(-a.on.c[0], -a.on.c[1]), next, b.on, (double)j / 6.); PUSH(m, o, uv2((float)q.c[0], (float)q.c[1])); }
    }
    return o;
}
bool lane_holds(V2s rim, float x, float y) {
    bool in = false;
    for (size_t i = 0, j = rim.n - 1; i < rim.n; j = i++) {
        const V2 a = rim.p[i], b = rim.p[j];
        if ((a.c[1] > y) != (b.c[1] > y) && x < (b.c[0] - a.c[0]) * (y - a.c[1]) / (b.c[1] - a.c[1]) + a.c[0]) in = !in;
    }
    return in;
}

// ---- as bytes
void road_pack(Mem *m, Bytes *to, const RoadNet *n) {
    const uint64_t ways = n->ways.n, knots = n->knots.n;
    SHELF_ONE(m, to, ways); SHELF_ONE(m, to, knots);
    for (size_t i = 0; i < n->ways.n; i++) {
        const RoadWay *w = &n->ways.p[i]; const float f[8] = {w->step, w->half, w->walk, w->plots, w->high, w->cut[0], w->cut[1], 0.f}; const uint32_t u[6] = {w->is, w->bridge, w->seed, w->of, (uint32_t)w->knot[0], (uint32_t)w->knot[1]};
        SHELF_LIST(m, to, w->p); SHELF_LIST(m, to, w->z); SHELF_LIST(m, to, w->bank); SHELF_LIST(m, to, w->over); SHELF_ONE(m, to, f); SHELF_ONE(m, to, u);
    }
    for (size_t i = 0; i < n->knots.n; i++) {
        const RoadKnot *k = &n->knots.p[i]; const float f[6] = {k->at.c[0], k->at.c[1], k->at.c[2], k->lean.c[0], k->lean.c[1], k->half};
        SHELF_ONE(m, to, f); SHELF_ONE(m, to, k->is); SHELF_LIST(m, to, k->arms); SHELF_LIST(m, to, k->rim);
    }
}
bool road_unpack(Mem *m, ShelfRead *r, RoadNet *out) {
    uint64_t ways, knots;
    *out = (RoadNet){0};
    if (!SHELF_THAT(r, ways) || !SHELF_THAT(r, knots) || ways > 1u << 20 || knots > 1u << 20 || !(ways + knots)) return false;      // a land with none says nothing of them
    for (uint64_t i = 0; i < ways; i++) {
        RoadWay w = {0}; float f[8]; uint32_t u[6];
        if (!SHELF_NEXT(m, r, w.p) || !SHELF_NEXT(m, r, w.z) || !SHELF_NEXT(m, r, w.bank) || !SHELF_NEXT(m, r, w.over) || !SHELF_THAT(r, f) || !SHELF_THAT(r, u)) return false;
        if (w.p.n < 2 || w.z.n != w.p.n || w.bank.n != w.p.n || !(f[0] > 0.f) || u[0] >= ROAD_KINDS || u[1] >= ROAD_BRIDGES) return false;
        w.step = f[0]; w.half = f[1]; w.walk = f[2]; w.plots = f[3]; w.high = f[4]; w.cut[0] = f[5]; w.cut[1] = f[6];
        w.is = u[0]; w.bridge = u[1]; w.seed = u[2]; w.of = u[3];
        for (int k = 0; k < 2; k++) { w.knot[k] = (int32_t)u[4 + k]; if (w.knot[k] < -1 || (w.knot[k] >= 0 && (uint64_t)w.knot[k] >= knots)) return false; }
        PUSH(m, out->ways, w);
    }
    for (uint64_t i = 0; i < knots; i++) {
        RoadKnot k = {0}; float f[6];
        if (!SHELF_THAT(r, f) || !SHELF_THAT(r, k.is) || !SHELF_NEXT(m, r, k.arms) || !SHELF_NEXT(m, r, k.rim) || k.is >= ROAD_KINDS || (k.rim.n && k.rim.n < 3)) return false;
        for (size_t j = 0; j < k.arms.n; j++) if (k.arms.p[j] / 2 >= ways) return false;
        k.at = v3(f[0], f[1], f[2]); k.lean = uv2(f[3], f[4]); k.half = f[5];
        PUSH(m, out->knots, k);
    }
    return true;
}
