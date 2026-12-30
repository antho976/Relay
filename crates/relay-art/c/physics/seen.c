// How much of each of many pieces one sees of a heap: looked at from far away, from above and all round, each place of the picture has the number of what is
// nearest there. See heap.h.
#include "physics/work.h"
#include "physics/heap.h"

enum { VIEWS = 14 };
typedef struct { Tri3s of; Ids from; PhTris still; Floats out[VIEWS]; Box3 box; Ids whose; } Views;
typedef struct { size_t side; float x, y, by; D3 a, b, d; float *deep; uint32_t *is; } Film;
static void drawn(const Film *f, const V3 p[3], uint32_t number) {
    float s[3][3];
    for (int k = 0; k < 3; k++) { const D3 q = wide(p[k]); s[k][0] = ((float)ddot(q, f->a) - f->x) * f->by; s[k][1] = ((float)ddot(q, f->b) - f->y) * f->by; s[k][2] = (float)ddot(q, f->d); }
    const float x0 = leastf(leastf(s[0][0], s[1][0]), s[2][0]), x1 = mostf(mostf(s[0][0], s[1][0]), s[2][0]), y0 = leastf(leastf(s[0][1], s[1][1]), s[2][1]), y1 = mostf(mostf(s[0][1], s[1][1]), s[2][1]), side = (float)f->side;
    if (!(x1 > 0.f && y1 > 0.f && x0 < side && y0 < side)) return;
    const float whole_ = (s[1][0] - s[0][0]) * (s[2][1] - s[0][1]) - (s[1][1] - s[0][1]) * (s[2][0] - s[0][0]);
    if (!(fabsf(whole_) > 1e-9f)) return;
    const size_t i0 = place((double)x0 - 0.5), i1 = place((double)leastf(x1 + 0.5f, side)), j0 = place((double)y0 - 0.5), j1 = place((double)leastf(y1 + 0.5f, side));
    for (size_t j = j0; j < j1; j++) for (size_t i = i0; i < i1; i++) {
        const float x = (float)i + .5f, y = (float)j + .5f;
        const float u = ((s[1][0] - x) * (s[2][1] - y) - (s[1][1] - y) * (s[2][0] - x)) / whole_, v = ((s[2][0] - x) * (s[0][1] - y) - (s[2][1] - y) * (s[0][0] - x)) / whole_, w = 1.f - u - v;
        if (u < 0.f || v < 0.f || w < 0.f) continue;
        const float d = u * s[0][2] + v * s[1][2] + w * s[2][2];
        if (d > f->deep[j * f->side + i]) { f->deep[j * f->side + i] = d; f->is[j * f->side + i] = number; }
    }
}
static void views_some(void *of, size_t a, size_t b) {
    Views *w = of;
    for (size_t v = a; v < b; v++) {
        Mem m; mem_open(&m);
        // One from straight above, five from high up, eight from as low as one stands.
        const double tilt = in_radians(v == 0 ? 89. : v < 6 ? 52. : 17.), turn = (v == 0 ? 0. : v < 6 ? (double)(v - 1) / 5. : ((double)(v - 6) + 0.5) / 8.) * TAU_;
        Film f = {.side = 1400, .d = d3(cos(turn) * cos(tilt), sin(turn) * cos(tilt), sin(tilt)), .a = d3(-sin(turn), cos(turn), 0.)};
        f.b = dcross(f.d, f.a);
        double lo[2] = {MOST_D, MOST_D}, hi[2] = {-MOST_D, -MOST_D};
        for (int k = 0; k < 8; k++) { const D3 p = d3((double)(k & 1 ? w->box.hi : w->box.lo).c[0], (double)(k & 2 ? w->box.hi : w->box.lo).c[1], (double)(k & 4 ? w->box.hi : w->box.lo).c[2]); const double x[2] = {ddot(p, f.a), ddot(p, f.b)}; for (int e = 0; e < 2; e++) { lo[e] = least(lo[e], x[e]); hi[e] = most(hi[e], x[e]); } }
        f.x = (float)lo[0]; f.y = (float)lo[1]; f.by = (float)((double)f.side / most(most(hi[0] - lo[0], hi[1] - lo[1]), 1e-6));
        Floats deep = {0}; Ids is = {0}; const size_t n = f.side * f.side, many = w->from.n - 1;
        SIZED(&m, deep, n); FILL(deep, -INFINITY); SIZED(&m, is, n); FILL(is, UINT32_MAX);
        f.deep = deep.p; f.is = is.p;
        for (size_t i = 0; i < w->still.n; i++) { const V3 p[3] = {thin(w->still.p[i].p[0]), thin(w->still.p[i].p[1]), thin(w->still.p[i].p[2])}; drawn(&f, p, UINT32_MAX); }
        for (size_t i = 0; i < many; i++) for (size_t t = w->from.p[i]; t < w->from.p[i + 1]; t++) drawn(&f, w->of.p[t].p, (uint32_t)i);
        for (size_t i = 0; i < n; i++) if (is.p[i] != UINT32_MAX) w->out[v].p[is.p[i]] += 1.f / (f.by * f.by);
        mem_close(&m);
    }
}
Floats heap_seen(Mem *m, Tri3s of, Ids from, PhTris still, unsigned threads) {
    Views w = {.of = of, .from = from, .still = still}; Floats o = {0}; const size_t n = from.n ? from.n - 1 : 0;
    SIZED(m, o, n);
    if (!n) return o;
    w.box = (Box3){v3(INFINITY, INFINITY, INFINITY), v3(-INFINITY, -INFINITY, -INFINITY)};
    for (size_t i = 0; i < of.n; i++) for (int k = 0; k < 3; k++) { w.box.lo = lower(w.box.lo, of.p[i].p[k]); w.box.hi = upper(w.box.hi, of.p[i].p[k]); }
    for (int v = 0; v < VIEWS; v++) { SIZED(m, w.out[v], n); FILL(w.out[v], 0.f); }
    share(VIEWS, 1, threads, views_some, &w);
    for (size_t i = 0; i < n; i++) {
        // Of half its skin: more than that one never sees at once.
        double skin = 0.; float best = 0.f;
        for (size_t t = from.p[i]; t < from.p[i + 1]; t++) skin += 0.5 * (double)len(cross(sub(of.p[t].p[1], of.p[t].p[0]), sub(of.p[t].p[2], of.p[t].p[0])));
        for (int v = 0; v < VIEWS; v++) best = mostf(best, w.out[v].p[i]);
        o.p[i] = skin > 0. ? leastf(best / (float)(skin * 0.35), 1.f) : 0.f;
    }
    return o;
}
typedef struct { const Bvh *tree, *ground; Tri3s of; V3s ways; Flags out; const Ids *open; } Shown;
static void shown_some(void *of, size_t a, size_t b) {
    const Shown *w = of;
    for (size_t t = a; t < b; t++) {
        const V3 *p = w->of.p[t].p; const V3 c = cross(sub(p[1], p[0]), sub(p[2], p[0])); const float l = len(c); bool is = false;
        if (!(l > 1e-12f)) continue;
        const V3 n = mul(c, 1.f / l); const float off = leastf(5e-4f, 0.02f * sqrtf(l));
        // Its middle first, then near its corners. A closed thing hides its own inside; an open one is looked at from both sides.
        const bool both = !w->open || AT(*w->open, t);
        static const float AT_[4][3] = {{.334f, .333f, .333f}, {.88f, .06f, .06f}, {.06f, .88f, .06f}, {.06f, .06f, .88f}};
        for (int k = 0; k < 4 && !is; k++) {
            const V3 at = add(add(mul(p[0], AT_[k][0]), mul(p[1], AT_[k][1])), mul(p[2], AT_[k][2]));
            // What lies on the ground or against a wall is not looked at from within that.
            if (w->ground && bvh_meets(w->ground, sub(at, mul(n, off)), n, 2.f * off)) continue;
            for (size_t d = 0; d < w->ways.n && !is; d++) { const V3 to = w->ways.p[d]; const float up = dot(n, to); is = (both ? fabsf(up) : up) > 0.03f && !bvh_meets(w->tree, add(at, mul(n, up > 0.f ? off : -off)), to, 1e6f); }
        }
        w->out.p[t] = is;
    }
}
Flags heap_shown(Mem *mem, Tri3s of, const Ids *open, PhTris still, unsigned threads) {
    Mem own_, *m = &own_; mem_open(m);
    Flags o = {0}; Tri3s all = {0}; V3s ways = {0};
    SIZED(mem, o, of.n); FILL(o, 0);
    for (size_t i = 0; i < of.n; i++) PUSH(m, all, of.p[i]);
    Tri3s about = {0};
    for (size_t i = 0; i < still.n; i++) { const Tri3 t = {{thin(still.p[i].p[0]), thin(still.p[i].p[1]), thin(still.p[i].p[2])}}; PUSH(m, all, t); PUSH(m, about, t); }
    // From straight above, all round at three heights, and a little from below, for what hangs over an edge.
    static const double TILT[5] = {89., 58., 32., 10., -15.}; static const int MANY[5] = {1, 5, 8, 11, 5};
    for (int r = 0; r < 5; r++) for (int i = 0; i < MANY[r]; i++) { const double a = (i + 0.5 * (r & 1)) / MANY[r] * TAU_, b = in_radians(TILT[r]); PUSH(m, ways, thin(d3(cos(b) * cos(a), cos(b) * sin(a), sin(b)))); }
    if (of.n) {
        const Bvh tree = bvh_new(m, all, threads), ground = about.n ? bvh_new(m, about, threads) : (Bvh){0};
        share(of.n, 256, threads, shown_some, &(Shown){&tree, about.n ? &ground : NULL, of, ways, o, open});
    }
    mem_close(m);
    return o;
}
