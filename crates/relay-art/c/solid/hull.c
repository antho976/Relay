// Convex hulls for collision, and a mesh as convex pieces: src/hull.rs in C.
#include "solid/cut.h"

void solid_rims(Mem *mem, const Tri *tri, size_t n, Longs *room, Edges *out) {
    // A table of the edges there are, by their ends plus one, so that 0 is a free place.
    size_t wide_ = 16;
    while (wide_ < n * 6) wide_ *= 2;
    out->n = 0;
    SIZED(mem, *room, wide_);
    uint64_t *p = room->p;
    memset(p, 0, wide_ * sizeof *p);
#define HOME(e) (size_t)(((e) * 0x9E3779B97F4A7C15u) >> 32 & (wide_ - 1))
    for (size_t i = 0; i < n * 3; i++) {
        uint64_t e = two(tri[i / 3].v[i % 3] + 1, tri[i / 3].v[(i + 1) % 3] + 1);
        size_t at = HOME(e);
        while (p[at] && p[at] != e) at = (at + 1) & (wide_ - 1);
        p[at] = e;
    }
    for (size_t i = 0; i < wide_; i++) {
        uint64_t e = p[i], back = e << 32 | e >> 32;
        if (!e) continue;
        size_t at = HOME(back);
        while (p[at] && p[at] != back) at = (at + 1) & (wide_ - 1);
        if (!p[at]) PUSH(mem, *out, (Edge){{(uint32_t)(e >> 32) - 1, (uint32_t)e - 1}});
    }
#undef HOME
    SIZED(mem, *room, out->n);
    p = room->p;
    for (size_t i = 0; i < out->n; i++) p[i] = two(out->p[i].v[0], out->p[i].v[1]);
    sort_numbers(p, out->n);
    for (size_t i = 0; i < out->n; i++) out->p[i] = (Edge){{(uint32_t)(p[i] >> 32), (uint32_t)p[i]}};
}

static int64_t rank64(double x) { int64_t b; memcpy(&b, &x, 8); return b ^ (int64_t)((uint64_t)(b >> 63) >> 1); }

// ---- a point at a time
typedef struct { D3 n; double d; } Plain;           // `d` without end: gone
LIST(Plain, Plains);
typedef struct { Mem *mem; D3s at; Tris v; Plains f; Ids sees; Tris seen_; Longs room; Edges rim; size_t gone; double eps; } Slow;
static void face_in(Slow *s, uint32_t a, uint32_t b, uint32_t c) {
    D3 p = AT(s->at, a), n = dcross(dsub(AT(s->at, b), p), dsub(AT(s->at, c), p));
    double l = most(sqrt(ddot(n, n)), 1e-300);
    n = d3(n.c[0] / l, n.c[1] / l, n.c[2] / l);
    PUSH(s->mem, s->v, (Tri){{a, b, c}});
    PUSH(s->mem, s->f, (Plain){n, ddot(n, p)});
}
static void point_in(Slow *s, uint32_t i) {
    D3 p = AT(s->at, i);
    Mem *mem = s->mem;
    s->sees.n = s->seen_.n = 0;
    const size_t n = s->f.n;
    const Plain *f = s->f.p;
    const double x = p.c[0], y = p.c[1], z = p.c[2], eps = s->eps;
    for (size_t from = 0; from < n; from += 8) {
        const Plain *g = f + from;
        size_t many = n - from < 8 ? n - from : 8;
        int any = 0;
        if (many == 8) for (int k = 0; k < 8; k++) any |= g[k].n.c[0] * x + g[k].n.c[1] * y + g[k].n.c[2] * z - g[k].d > eps;
        else any = 1;
        if (any) for (size_t k = 0; k < many; k++) if (ddot(g[k].n, p) - g[k].d > eps) PUSH(mem, s->sees, (uint32_t)(from + k));
    }
    if (!s->sees.n) return;
    for (size_t k = 0; k < s->sees.n; k++) {
        PUSH(mem, s->seen_, AT(s->v, s->sees.p[k]));
        s->f.p[s->sees.p[k]].d = INFINITY;
    }
    s->gone += s->sees.n;
    solid_rims(mem, s->seen_.p, s->seen_.n, &s->room, &s->rim);
    for (size_t k = 0; k < s->rim.n; k++) face_in(s, s->rim.p[k].v[0], s->rim.p[k].v[1], i);
    if (s->f.n > 64 && s->gone * 4 > s->f.n) {
        size_t o = 0;
        for (size_t k = 0; k < s->f.n; k++) if (s->f.p[k].d < INFINITY) { s->f.p[o] = s->f.p[k]; s->v.p[o++] = s->v.p[k]; }
        s->f.n = s->v.n = o;
        s->gone = 0;
    }
}
static bool plain_in(Mem *mem, Mem *own, V3s points, Hull *out) {
    size_t n = points.n;
    if (n < 4 || n > UINT32_MAX / 4) return false;
    Slow s = {.mem = own};
    SIZED(own, s.at, n);
    double lo[3] = {1.7976931348623157e308, 1.7976931348623157e308, 1.7976931348623157e308}, hi[3] = {-1.7976931348623157e308, -1.7976931348623157e308, -1.7976931348623157e308}, size = 0.;
    for (size_t i = 0; i < n; i++) {
        s.at.p[i] = wide(points.p[i]);
        for (int k = 0; k < 3; k++) { lo[k] = least(lo[k], s.at.p[i].c[k]); hi[k] = most(hi[k], s.at.p[i].c[k]); }
    }
    for (int k = 0; k < 3; k++) size = most(size, hi[k] - lo[k]);
    if (size <= 0. || !isfinite(size)) return false;
    double eps = size * 1e-9;
    s.eps = eps;
    // The extremes in 26 directions; a point inside their hull is inside the answer.
    const D3 *p = s.at.p;
    uint64_t ext[26];
    size_t ways = 0;
    for (int i = 0; i < 27; i++) {
        if (i == 13) continue;
        D3 d = d3((double)(i % 3) - 1., (double)(i / 3 % 3) - 1., (double)(i / 9) - 1.);
        size_t best = 0;
        int64_t top = INT64_MIN;
        for (size_t k = 0; k < n; k++) { int64_t x = rank64(ddot(p[k], d)); if (x >= top) { top = x; best = k; } }
        ext[ways++] = best;
    }
    sort_numbers(ext, 26);
    // A first tetrahedron: farthest pair, farthest from their line, farthest from that plane.
    size_t i0 = (size_t)ext[0], i1 = 0, i2 = 0, i3 = 0;
    int64_t top = INT64_MIN;
    for (size_t k = 0; k < n; k++) { D3 e = dsub(p[k], p[i0]); int64_t x = rank64(ddot(e, e)); if (x >= top) { top = x; i1 = k; } }
    D3 line = dsub(p[i1], p[i0]);
    top = INT64_MIN;
    for (size_t k = 0; k < n; k++) { D3 e = dcross(line, dsub(p[k], p[i0])); int64_t x = rank64(ddot(e, e)); if (x >= top) { top = x; i2 = k; } }
    D3 up = dcross(line, dsub(p[i2], p[i0]));
    if (sqrt(ddot(up, up)) <= eps * size) return false;
    top = INT64_MIN;
    for (size_t k = 0; k < n; k++) { int64_t x = rank64(fabs(ddot(up, dsub(p[k], p[i0])))); if (x >= top) { top = x; i3 = k; } }
    double h = ddot(up, dsub(p[i3], p[i0])) / sqrt(ddot(up, up));
    if (fabs(h) <= eps * 10.) return false;
    uint32_t a = (uint32_t)i0, b = (uint32_t)i1, c = (uint32_t)i2, d = (uint32_t)i3;
    if (h > 0.) {                               // d is above abc, which faces away from it
        face_in(&s, a, c, b); face_in(&s, a, b, d); face_in(&s, b, c, d); face_in(&s, c, a, d);
    } else {
        face_in(&s, a, b, c); face_in(&s, a, d, b); face_in(&s, b, d, c); face_in(&s, c, d, a);
    }
    for (int k = 0; k < 26; k++) if ((!k || ext[k] != ext[k - 1]) && ext[k] != a && ext[k] != b && ext[k] != c && ext[k] != d) point_in(&s, (uint32_t)ext[k]);
    // The rest looked at beside what the extremes make, before any of it is in.
    Plains cull = {0};
    Ids order = {0};
    for (size_t k = 0; k < s.f.n; k++) if (s.f.p[k].d < INFINITY) PUSH(own, cull, s.f.p[k]);
    for (size_t i = 0; i < n; i++) for (size_t k = 0; k < cull.n; k++) if (ddot(cull.p[k].n, p[i]) - cull.p[k].d > eps) { PUSH(own, order, (uint32_t)i); break; }
    for (size_t k = 0; k < order.n; k++) point_in(&s, order.p[k]);
    // The corners the faces use, in the order they came in.
    Ids used = {0};
    SIZED(own, used, n);
    FILL(used, UINT32_MAX);
    for (size_t k = 0; k < s.f.n; k++) if (s.f.p[k].d < INFINITY) for (int j = 0; j < 3; j++) AT(used, s.v.p[k].v[j]) = 0;
    *out = (Hull){0};
    for (size_t i = 0; i < n; i++) if (!used.p[i]) { used.p[i] = (uint32_t)out->at.n; PUSH(mem, out->at, points.p[i]); }
    for (size_t k = 0; k < s.f.n; k++) if (s.f.p[k].d < INFINITY) { Tri t = s.v.p[k]; PUSH(mem, out->tris, (Tri){{AT(used, t.v[0]), AT(used, t.v[1]), AT(used, t.v[2])}}); }
    return true;
}
bool hull_plain(Mem *mem, V3s points, Hull *out) {
    Mem own;
    mem_open(&own);
    bool ok = plain_in(mem, &own, points, out);
    mem_close(&own);
    return ok;
}

enum { MANY = 4000 };               // past this many points the hull above, which looks at every face for every point, takes seconds
static bool closed(Mem *own, const Hull *h) {
    Longs e = {0};
    size_t n = h->tris.n * 3;
    SIZED(own, e, n);
    for (size_t i = 0; i < n; i++) e.p[i] = two(h->tris.p[i / 3].v[i % 3], h->tris.p[i / 3].v[(i + 1) % 3]);
    sort_numbers(e.p, n);
    for (size_t i = 1; i < n; i++) if (e.p[i] == e.p[i - 1]) return false;
    Edges rim = {0};
    solid_rims(own, h->tris.p, h->tris.n, &e, &rim);
    return !rim.n && h->at.n + h->tris.n == n / 2 + 2;
}
typedef struct { D3s at; Solid3 out; } Quick;
static void quick(Cut *w, void *of) { Quick *q = of; q->out = cut_hull(w, q->at); }
bool hull_sound(Mem *mem, V3s points, Hull *out) {
    Mem own;
    mem_open(&own);
    bool ok = false, done = false;
    if (points.n <= MANY) {
        ok = hull_plain(mem, points, out);
        done = !ok || closed(&own, out);
    }
    if (!done) {
        atomic_uint ids;
        atomic_init(&ids, 1);
        Cut w;
        w.mem = &own;
        w.ids = &ids;
        Quick q = {.out = cut_none(CUT_FELL)};
        SIZED(&own, q.at, points.n);
        for (size_t i = 0; i < points.n; i++) q.at.p[i] = wide(points.p[i]);
        ok = cut_try(&w, quick, &q) && q.out.half.n && fabs(cut_volume(&q.out)) > 0.;
        *out = (Hull){0};
        if (ok) {
            for (size_t i = 0; i < q.out.at.n; i++) PUSH(mem, out->at, v3((float)q.out.at.p[i].c[0], (float)q.out.at.p[i].c[1], (float)q.out.at.p[i].c[2]));
            for (size_t f = 0; f < tris_of(&q.out); f++) PUSH(mem, out->tris, (Tri){{(uint32_t)AT(q.out.half, f * 3).from, (uint32_t)AT(q.out.half, f * 3 + 1).from, (uint32_t)AT(q.out.half, f * 3 + 2).from}});
        }
    }
    mem_close(&own);
    return ok;
}

static Box3 around(V3s at) {
    Box3 b = {{{3.40282347e+38f, 3.40282347e+38f, 3.40282347e+38f}}, {{-3.40282347e+38f, -3.40282347e+38f, -3.40282347e+38f}}};
    for (size_t i = 0; i < at.n; i++) for (int k = 0; k < 3; k++) { b.lo.c[k] = leastf(b.lo.c[k], at.p[i].c[k]); b.hi.c[k] = mostf(b.hi.c[k], at.p[i].c[k]); }
    return b;
}
/// The points none of which is as near as `d` to one before it, each axis measured by `by`.
static V3s apart(Mem *own, V3s at, const float by[3], float d) {
    V3s keep = {0};
    for (size_t i = 0; i < at.n; i++) {
        size_t j = 0;
        for (; j < keep.n; j++) {
            float s = -0.f;
            for (int k = 0; k < 3; k++) { float x = (at.p[i].c[k] - keep.p[j].c[k]) / by[k]; s += x * x; }
            if (!(sqrtf(s) > d)) break;
        }
        if (j == keep.n) PUSH(own, keep, at.p[i]);
    }
    return keep;
}
static double room_in(const V3 *p, const Tri *tri, size_t n) {
    double s = -0.;
    for (size_t t = 0; t < n; t++) s += ddot(wide(p[tri[t].v[0]]), dcross(wide(p[tri[t].v[1]]), wide(p[tri[t].v[2]])));
    return s / 6.;
}
static Hull thinned(Mem *mem, Mem *own, const Hull *full, float share_) {
    static const float ONE[3] = {1.f, 1.f, 1.f};
    Box3 b = around(full->at);
    float d = 0.f, ext[3];
    for (int k = 0; k < 3; k++) { d = mostf(d, b.hi.c[k] - b.lo.c[k]); ext[k] = mostf(b.hi.c[k] - b.lo.c[k], 1e-9f); }
    Hull h = {0}, x;
    const double all = room_in(full->at.p, full->tris.p, full->tris.n);
    const bool ok = hull_sound(mem, apart(own, full->at, ONE, d * share_), &h);
    double left = ok ? room_in(h.at.p, h.tris.p, h.tris.n) : 0.;
    if (ok && left >= all * .85) return h;
    // Flat once thinned, or all but flat, as a plate with a round edge is: each axis measured against its own extent, so the thin one keeps both faces.
    if (hull_sound(mem, apart(own, full->at, ext, share_), &x) && (!ok || room_in(x.at.p, x.tris.p, x.tris.n) > left * 1.05)) return x;
    return ok ? h : *full;
}
/// kit.py's collision hull, thinned further only when something round and dense still has more corners than an engine takes (255).
bool hull_game(Mem *mem, V3s points, Hull *out) {
    Hull full;
    if (!hull_sound(mem, points, &full)) return false;
    Mem own;
    mem_open(&own);
    for (float s = 0.045f;; s *= 1.25f) {
        *out = thinned(mem, &own, &full, s);
        if (out->at.n <= 255 || s > 0.3f) break;
    }
    mem_close(&own);
    return true;
}

// ---- a mesh as convex pieces
enum { MOST_BOXES = 48 };           // the most boxes the concave parts of one model become, all together
static const float SNAP = 0.002f;   // grid lines closer than this are one
typedef struct { Tri3s tris; Box3 box; Wide tree; } Hollow;
LIST(Hollow, Hollows);

static void block(Mem *mem, V3 a, V3 z, Mesh *out) {
    static const uint32_t FACE[24] = {0, 2, 3, 1, 4, 5, 7, 6, 0, 1, 5, 4, 2, 6, 7, 3, 0, 4, 6, 2, 1, 3, 7, 5};
    Mem own;
    mem_open(&own);
    V3s at = {0};
    Ids from = {0}, corners = {0};
    for (int i = 0; i < 8; i++) PUSH(&own, at, v3(i & 1 ? z.c[0] : a.c[0], i & 2 ? z.c[1] : a.c[1], i & 4 ? z.c[2] : a.c[2]));
    for (uint32_t i = 0; i <= 24; i += 4) PUSH(&own, from, i);
    for (int i = 0; i < 24; i++) PUSH(&own, corners, FACE[i]);
    Mesh m = mesh_of_faces(&own, at, from, corners);
    *out = mesh_triangulate(mem, &m);
    mem_close(&own);
}

typedef struct { const Hollows *of; const Floats *lines; const size_t *n; float far; uint8_t *full; } Filling;
static bool odd(void *of, const Met *m) { (void)m; bool *o = of; *o = !*o; return true; }
static void cells(void *of, size_t from, size_t to) {
    Filling *x = of;
    for (size_t c = from; c < to; c++) {
        size_t at[3] = {c % x->n[0], c / x->n[0] % x->n[1], c / (x->n[0] * x->n[1])};
        V3 q;
        for (int k = 0; k < 3; k++) q.c[k] = (AT(x->lines[k], at[k]) + AT(x->lines[k], at[k] + 1)) / 2.f;
        x->full[c] = 0;
        // Inside a part: an odd number of crossings on the way out, a little off the axes so as not to run along an edge.
        for (size_t p = 0; p < x->of->n && !x->full[c]; p++) {
            const Hollow *h = &x->of->p[p];
            bool in = true, o = false;
            for (int k = 0; k < 3; k++) in &= h->box.lo.c[k] <= q.c[k] && q.c[k] <= h->box.hi.c[k];
            if (!in) continue;
            wide_passes(&h->tree, 0, q, v3(1.f, 0.0131f, 0.0071f), x->far, odd, &o);
            x->full[c] = o;
        }
    }
}
/// The cells between the lines whose middles are inside, joined into boxes: as far along x, then y, then z, as every cell is full.
static void boxed(Mem *own, Filling *x, unsigned threads, Box3s *out) {
    size_t n[3];
    out->n = 0;
    for (int k = 0; k < 3; k++) { n[k] = x->lines[k].n ? x->lines[k].n - 1 : 0; if (!n[k]) return; }
    Flags full = flags(own, n[0] * n[1] * n[2]);
    x->n = n;
    x->full = full.p;
    share(full.n, 64, threads, cells, x);
#define FULL(i, j, l) AT(full, ((l) * n[1] + (j)) * n[0] + (i))
    for (size_t l = 0; l < n[2]; l++) for (size_t j = 0; j < n[1]; j++) for (size_t i = 0; i < n[0]; i++) {
        if (!FULL(i, j, l)) continue;
        size_t to[3] = {i + 1, j + 1, l + 1};
        while (to[0] < n[0] && FULL(to[0], j, l)) to[0]++;
        for (; to[1] < n[1]; to[1]++) { size_t a = i; while (a < to[0] && FULL(a, to[1], l)) a++; if (a < to[0]) break; }
        for (; to[2] < n[2]; to[2]++) {
            bool all = true;
            for (size_t b = j; b < to[1] && all; b++) for (size_t a = i; a < to[0] && all; a++) all = FULL(a, b, to[2]);
            if (!all) break;
        }
        for (size_t c = l; c < to[2]; c++) for (size_t b = j; b < to[1]; b++) for (size_t a = i; a < to[0]; a++) FULL(a, b, c) = 0;
        PUSH(own, *out, (Box3){v3(AT(x->lines[0], i), AT(x->lines[1], j), AT(x->lines[2], l)), v3(AT(x->lines[0], to[0]), AT(x->lines[1], to[1]), AT(x->lines[2], to[2]))});
    }
#undef FULL
}
static uint32_t up_to(float x) { return (uint32_t)rank(x) ^ 0x80000000u; }
/// Upward, and of those that lie close together the first.
static void lines_of(Floats *l) {
    Mem own;
    mem_open(&own);
    Longs n = {0};
    SIZED(&own, n, l->n);
    for (size_t i = 0; i < l->n; i++) n.p[i] = two(up_to(l->p[i]), (uint32_t)i);
    sort_numbers(n.p, n.n);
    Floats o = {0};
    for (size_t i = 0; i < n.n; i++) { float x = AT(*l, (uint32_t)n.p[i]); if (!o.n || !(x - o.p[o.n - 1] < SNAP)) PUSH(&own, o, x); }
    copy(l->p, o.p, o.n * sizeof *o.p);
    l->n = o.n;
    mem_close(&own);
}
/// The planes faces lie flat in across an axis, those with most area first; `wide_`: those of a hundredth of the largest and up.
static Floats planes_of(Mem *own, const Hollows *of, int k, Floats *wide_) {
    Keyeds e = {0}, spare = {0};
    Floats at = {0}, area = {0}, one = {0}, sum = {0}, end = {0}, most_ = {0}, out = {0};
    for (size_t p = 0; p < of->n; p++) for (size_t t = 0; t < of->p[p].tris.n; t++) {
        const V3 *q = of->p[p].tris.p[t].p;
        if (!(fabsf(q[1].c[k] - q[0].c[k]) < SNAP && fabsf(q[2].c[k] - q[0].c[k]) < SNAP)) continue;
        D3 a = wide(q[0]), n = dcross(dsub(wide(q[1]), a), dsub(wide(q[2]), a));
        PUSH(own, e, (Keyed){up_to(q[0].c[k]), (uint32_t)at.n});
        PUSH(own, at, q[0].c[k]);
        PUSH(own, area, (float)(sqrt(ddot(n, n)) / 2.));
    }
    sort_keyed(own, &e, &spare, 1);
    for (size_t i = 0; i < e.n; i++) {
        float x = at.p[e.p[i].v], a = area.p[e.p[i].v];
        const size_t last = one.n - 1;
        // Of those that lie close together it is where the largest face is: a bevel's first step lies beside the wall it belongs to.
        if (one.n && x - end.p[last] < SNAP) { sum.p[last] += a; if (a > most_.p[last]) { most_.p[last] = a; one.p[last] = x; } }
        else { PUSH(own, one, x); PUSH(own, sum, a); PUSH(own, end, x); PUSH(own, most_, a); }
    }
    e.n = 0;
    for (size_t i = 0; i < one.n; i++) PUSH(own, e, (Keyed){(uint32_t)~up_to(sum.p[i]), (uint32_t)i});
    sort_keyed(own, &e, &spare, 1);
    for (size_t i = 0; i < e.n; i++) {
        PUSH(own, out, one.p[e.p[i].v]);
        if (sum.p[e.p[i].v] >= sum.p[e.p[0].v] * .01f) PUSH(own, *wide_, one.p[e.p[i].v]);
    }
    return out;
}
/// The parts with every corner of a bevel put onto the wide face it runs along: a line through each by itself would be one more box a few
/// millimetres thick. A part keeps to faces of its own, and the two faces of a thin wall are both wide and stay apart.
static Hollows unbevelled(Mem *own, const Hollows *of) {
    Hollows o = {0};
    for (size_t p = 0; p < of->n; p++) {
        Hollow h = of->p[p];
        const Hollows alone = {.p = &h, .n = 1};
        const V3 e = sub(h.box.hi, h.box.lo);
        const float edge = leastf(.025f * mostf(mostf(e.c[0], e.c[1]), e.c[2]), .03f);        // so wide a bevel nobody feels who walks into it
        Floats broad[3] = {{0}, {0}, {0}};
        for (int k = 0; k < 3; k++) planes_of(own, &alone, k, &broad[k]);
        Tri3s tris = {0};
        for (size_t t = 0; t < h.tris.n; t++) {
            Tri3 x = h.tris.p[t];
            for (int j = 0; j < 3; j++) for (int k = 0; k < 3; k++) {
                const float was = x.p[j].c[k];
                float d = edge;
                for (size_t i = 0; i < broad[k].n && i < 64; i++) if (fabsf(was - broad[k].p[i]) <= d) { d = fabsf(was - broad[k].p[i]); x.p[j].c[k] = broad[k].p[i]; }
            }
            PUSH(own, tris, x);
        }
        h.tris = tris;
        PUSH(own, o, h);
    }
    return o;
}
/// Boxes that fill what the closed parts hold: on lines through their corners where there are few enough, else on the planes their
/// flat faces lie in, as many as the boxes allow.
static void grid_boxes(Mem *own, Hollows *of, unsigned threads, Box3s *out) {
    Floats corners[3], planes[3], lines[3];
    Box3 all = of->p[0].box;
    float far = -0.f;
    for (size_t p = 1; p < of->n; p++) { all.lo = lower(all.lo, of->p[p].box.lo); all.hi = upper(all.hi, of->p[p].box.hi); }
    const Hollows plain = unbevelled(own, of);
    for (int k = 0; k < 3; k++) {
        far += all.hi.c[k] - all.lo.c[k];
        corners[k] = lines[k] = (Floats){0};
        for (size_t p = 0; p < plain.n; p++) for (size_t t = 0; t < plain.p[p].tris.n; t++) for (int j = 0; j < 3; j++) PUSH(own, corners[k], plain.p[p].tris.p[t].p[j].c[k]);
        lines_of(&corners[k]);
        planes[k] = planes_of(own, &plain, k, &(Floats){0});
    }
    Filling x = {.of = of, .far = far * 2.f + 1.f, .lines = lines};
    static const size_t TRY[5] = {65, 33, 17, 9, 5};
    for (int i = 0; i < 5; i++) {
        for (int k = 0; k < 3; k++) {
            lines[k].n = 0;
            if (corners[k].n <= TRY[i]) { for (size_t j = 0; j < corners[k].n; j++) PUSH(own, lines[k], corners[k].p[j]); continue; }
            for (size_t j = 0; j < planes[k].n && j < TRY[i] - 2; j++) PUSH(own, lines[k], planes[k].p[j]);
            PUSH(own, lines[k], all.lo.c[k]);
            PUSH(own, lines[k], all.hi.c[k]);
            lines_of(&lines[k]);
        }
        boxed(own, &x, threads, out);
        if (out->n <= MOST_BOXES) return;
    }
}

// ---- one hollow thing as convex pieces that follow it: a ring stays open, a floor keeps its hatch
/// A room cut out of the box round it: what of the skin lies in it, and its corners that are inside, make the hull of what it holds.
typedef struct { Box3 box; V3s at; Tri3s skin; double hull, held; } Lump;
LIST(Lump, Lumps);
static const float WIDE = .8f;        // so large a thing has room for a body in it, or on it
enum { CARVE_SIDE = 48, CARVE_MOST = 32 };
typedef struct { size_t n[3]; V3 lo, step; Flags in; } Grain;        // a thing as grains: which of them are inside
static V3 grain_mid(const Grain *g, size_t c) {
    const size_t at[3] = {c % g->n[0], c / g->n[0] % g->n[1], c / (g->n[0] * g->n[1])};
    V3 q;
    for (int k = 0; k < 3; k++) q.c[k] = g->lo.c[k] + ((float)at[k] + .5f) * g->step.c[k];
    return q;
}
static bool within_solid(const Hollow *h, V3 q, float far) { bool o = false; wide_passes(&h->tree, 0, q, v3(1.f, 0.0131f, 0.0071f), far, odd, &o); return o; }
typedef struct { const Hollow *of; Grain *g; float far; } Graining;
static void grained_some(void *of, size_t from, size_t to) { Graining *x = of; for (size_t c = from; c < to; c++) AT(x->g->in, c) = within_solid(x->of, grain_mid(x->g, c), x->far); }
static Grain grains_of(Mem *mem, const Hollow *h, unsigned threads) {
    Grain g = {.lo = h->box.lo};
    const V3 e = sub(h->box.hi, h->box.lo);
    const float each = mostf(mostf(e.c[0], e.c[1]), e.c[2]) / (float)CARVE_SIDE;
    for (int k = 0; k < 3; k++) { size_t n = place((double)(e.c[k] / each) + .99); g.n[k] = n < 3 ? 3 : n > CARVE_SIDE ? CARVE_SIDE : n; g.step.c[k] = e.c[k] / (float)g.n[k]; }
    g.in = flags(mem, g.n[0] * g.n[1] * g.n[2]);
    Graining x = {h, &g, (e.c[0] + e.c[1] + e.c[2]) * 2.f + 1.f};
    share(g.in.n, 64, threads, grained_some, &x);
    return g;
}
/// One side of a triangle, cut at a plane across an axis.
static void sheared(Mem *mem, Tri3s *out, const Tri3 *t, int k, float x, bool over) {
    V3 p[4];
    size_t n = 0;
    for (int i = 0; i < 3; i++) {
        const V3 a = t->p[i], b = t->p[(i + 1) % 3];
        const bool in = over ? a.c[k] >= x : a.c[k] <= x, next = over ? b.c[k] >= x : b.c[k] <= x;
        if (in && n < 4) p[n++] = a;
        if (in != next && n < 4) { V3 c = lerp(a, b, (x - a.c[k]) / (b.c[k] - a.c[k])); c.c[k] = x; p[n++] = c; }
    }
    for (size_t i = 2; i < n; i++) PUSH(mem, *out, ((Tri3){{p[0], SPOT(p, i - 1), SPOT(p, i)}}));
}
/// What a room holds, and how much its hull does.
static void room_told(Mem *mem, Lump *r, const Hollow *h, const Grain *g, float far) {
    r->at = (V3s){0};
    r->hull = 0.;
    size_t held = 0;
    for (size_t c = 0; c < g->in.n; c++) if (g->in.p[c]) {
        const V3 q = grain_mid(g, c);
        bool in = true;
        for (int k = 0; k < 3; k++) in &= q.c[k] >= r->box.lo.c[k] && q.c[k] < r->box.hi.c[k];
        held += in;
    }
    r->held = (double)held * (double)g->step.c[0] * (double)g->step.c[1] * (double)g->step.c[2];
    for (size_t i = 0; i < r->skin.n; i++) for (int k = 0; k < 3; k++) PUSH(mem, r->at, r->skin.p[i].p[k]);
    for (int i = 0; i < 8; i++) {
        V3 q, in;
        for (int k = 0; k < 3; k++) { q.c[k] = i >> k & 1 ? r->box.hi.c[k] : r->box.lo.c[k]; in.c[k] = q.c[k] + (i >> k & 1 ? -1.f : 1.f) * g->step.c[k] * .01f; }
        if (within_solid(h, in, far)) PUSH(mem, r->at, q);
    }
    Mem own;
    mem_open(&own);
    Hull hull;
    if (r->at.n > 3 && hull_sound(&own, r->at, &hull)) r->hull = room_in(hull.at.p, hull.tris.p, hull.tris.n);
    mem_close(&own);
}
static Lump halved(Mem *mem, const Lump *r, const Hollow *h, const Grain *g, float far, int k, float x, bool over) {
    Lump o = {.box = r->box};
    if (over) o.box.lo.c[k] = x; else o.box.hi.c[k] = x;
    for (size_t i = 0; i < r->skin.n; i++) sheared(mem, &o.skin, &r->skin.p[i], k, x, over);
    room_told(mem, &o, h, g, far);
    return o;
}
enum { CUTS = 7 };
typedef struct { const Lump *r; const Hollow *h; const Grain *g; float far; double sum[3 * CUTS]; float x[3 * CUTS]; } Halving;
static void halving(void *of, size_t from, size_t to) {
    Halving *w = of;
    for (size_t i = from; i < to; i++) {
        const int k = (int)(i / CUTS);
        const float lo = w->r->box.lo.c[k], e = w->r->box.hi.c[k] - lo, x = lo + e * (float)(i % CUTS + 1) / (float)(CUTS + 1);
        SPOT(w->x, i) = x;
        SPOT(w->sum, i) = INFINITY;
        // No piece thinner than a grain or two: nothing one would feel.
        if (e < w->g->step.c[k] * 3.f) continue;
        Mem own;
        mem_open(&own);
        const Lump a = halved(&own, w->r, w->h, w->g, w->far, k, x, false), b = halved(&own, w->r, w->h, w->g, w->far, k, x, true);
        SPOT(w->sum, i) = a.hull + b.hull;
        mem_close(&own);
    }
}
static void carved(Mem *mem, Mem *own, const Hollow *h, size_t most_, unsigned threads, Meshes *out) {
    const Grain g = grains_of(own, h, threads);
    const V3 e = sub(h->box.hi, h->box.lo);
    const float far = (e.c[0] + e.c[1] + e.c[2]) * 2.f + 1.f;
    Lump all = {.box = h->box, .skin = h->tris};
    room_told(own, &all, h, &g, far);
    Lumps rooms = {0};
    PUSH(own, rooms, all);
    while (rooms.n < most_) {
        size_t i = 0;
        for (size_t j = 1; j < rooms.n; j++) if (rooms.p[j].hull - rooms.p[j].held > rooms.p[i].hull - rooms.p[i].held) i = j;
        const Lump r = rooms.p[i];
        if (r.hull - r.held < least(all.hull * .008, all.held * .006)) break;
        Halving w = {.r = &r, .h = h, .g = &g, .far = far};
        share(3 * CUTS, 1, threads, halving, &w);
        size_t best = 0;
        for (size_t j = 1; j < 3 * CUTS; j++) if (w.sum[j] < w.sum[best]) best = j;
        // A ring's first cut saves nothing by itself: the longest way is halved.
        if (!(w.sum[best] < r.hull * .985)) {
            int k = 0;
            const V3 s = sub(r.box.hi, r.box.lo);
            for (int q = 1; q < 3; q++) if (s.c[q] > s.c[k]) k = q;
            best = (size_t)k * CUTS + CUTS / 2;
            if (!(w.sum[best] < INFINITY)) break;
        }
        const int k = (int)(best / CUTS);
        rooms.p[i] = halved(own, &r, h, &g, far, k, SPOT(w.x, best), false);
        const Lump b = halved(own, &r, h, &g, far, k, SPOT(w.x, best), true);
        PUSH(own, rooms, b);
    }
    for (size_t i = 0; i < rooms.n; i++) { Hull x; if (rooms.p[i].hull > all.hull * 1e-6 && ((hull_sound(own, rooms.p[i].at, &x) && x.at.n <= 255) || hull_game(own, rooms.p[i].at, &x))) PUSH(mem, *out, mesh_of_tris(mem, x.at, x.tris)); }
}
static bool in_hull(const Hull *h, V3 q) {
    for (size_t t = 0; t < h->tris.n; t++) {
        const V3 a = AT(h->at, h->tris.p[t].v[0]);
        if (dot(cross(sub(AT(h->at, h->tris.p[t].v[1]), a), sub(AT(h->at, h->tris.p[t].v[2]), a)), sub(q, a)) > 0.f) return false;
    }
    return true;
}
/// Whether boxes, or the one hull, are wrong for a thing large enough for a body: solid where there is room for one, or not there where it is.
static bool ill_boxed(Mem *own, const Hollow *h, const Hollows *all, const Box3s *boxes, const Hull *hull, unsigned threads) {
    static const float OFF = .2f;
    const V3 e = sub(h->box.hi, h->box.lo);
    if (mostf(mostf(e.c[0], e.c[1]), e.c[2]) < WIDE) return false;
    const Grain g = grains_of(own, h, threads);
    const Bvh tree = bvh_new(own, h->tris, threads);
    size_t held = 0, bare = 0, full = 0;
    for (size_t c = 0; c < g.in.n; c++) {
        const V3 q = grain_mid(&g, c);
        bool in = hull && in_hull(hull, q);
        for (size_t i = 0; boxes && i < boxes->n && !in; i++) { in = true; for (int k = 0; k < 3; k++) in &= q.c[k] >= boxes->p[i].lo.c[k] && q.c[k] <= boxes->p[i].hi.c[k]; }
        held += g.in.p[c];
        bare += g.in.p[c] && !in;
        Near n;
        if (g.in.p[c] || !in || bvh_nearest(&tree, q, OFF, &n)) continue;
        bool other = false;
        for (size_t p = 0; all && p < all->n && !other; p++) if (&all->p[p] != h) {
            bool there = true;
            for (int k = 0; k < 3; k++) there &= all->p[p].box.lo.c[k] <= q.c[k] && q.c[k] <= all->p[p].box.hi.c[k];
            other = there && within_solid(&all->p[p], q, (e.c[0] + e.c[1] + e.c[2]) * 2.f + 1.f);
        }
        full += !other;
    }
    return full > 1 || (double)bare > (double)held * .08;
}

Mesh *hull_pieces(Mem *mem, const Mesh *m, unsigned threads, size_t *many) {
    Mem own;
    mem_open(&own);
    LIST(Mesh, Made);
    Made out = {0};
    Tris tris = {0};
    Keyeds part = {0}, spare = {0};
    const Ids *of = u32s(m, "part");
    for (size_t c = 0; c + 2 < m->corners.n; c += 3) PUSH(&own, tris, (Tri){{m->corners.p[c], m->corners.p[c + 1], m->corners.p[c + 2]}});
    for (size_t t = 0; t < tris.n && (!of || t < of->n); t++) PUSH(&own, part, (Keyed){of ? of->p[t] : 0, (uint32_t)t});
    sort_keyed(&own, &part, &spare, 1);
    Box3 whole_ = around(m->at);
    float size = 0.f;
    for (int k = 0; k < 3; k++) size = mostf(size, whole_.hi.c[k] - whole_.lo.c[k]);
    Hollows hollow = {0}, open = {0};
    for (size_t from = 0, to; from < part.n; from = to) {
        Tris t = {0};
        V3s at = {0};
        for (to = from; to < part.n && part.p[to].key == part.p[from].key; to++) {
            PUSH(&own, t, (Tri){{(uint32_t)at.n, (uint32_t)at.n + 1, (uint32_t)at.n + 2}});
            for (int k = 0; k < 3; k++) PUSH(&own, at, AT(m->at, tris.p[part.p[to].v].v[k]));
        }
        Box3 b = around(at);
        // A seal, a knob, a screw: nothing a body would bump into.
        int thin = 0;
        float widest = 0.f;
        for (int k = 0; k < 3; k++) { float e = b.hi.c[k] - b.lo.c[k]; thin += e < 0.01f; widest = mostf(widest, e); }
        if (thin >= 2 || widest < size * 0.03f) continue;
        double solid = room_in(at.p, t.p, t.n);
        Hull h;
        Mesh made;
        if (!hull_game(&own, at, &h)) {                 // flat: a slab, so it still stops what falls on it
            block(mem, v3(b.lo.c[0] - SNAP, b.lo.c[1] - SNAP, b.lo.c[2] - SNAP), v3(b.hi.c[0] + SNAP, b.hi.c[1] + SNAP, b.hi.c[2] + SNAP), &made);
            PUSH(mem, out, made);
        } else if (solid <= 0. || solid >= 0.97 * room_in(h.at.p, h.tris.p, h.tris.n)) {
            // Nearly convex, or not closed enough to tell what is inside: its hull.
            Hollow x = {.box = b};
            // What a hatch for a body leaves out, at the least: a way as wide as its shoulders through where it is thinnest.
            const double hatch = .125 * (double)leastf(leastf(b.hi.c[0] - b.lo.c[0], b.hi.c[1] - b.lo.c[1]), b.hi.c[2] - b.lo.c[2]);
            Hull all;
            if (solid > 0. && widest >= WIDE && hull_sound(&own, at, &all) && room_in(all.at.p, all.tris.p, all.tris.n) - solid > hatch) {
                for (size_t i = 0; i < at.n; i += 3) PUSH(&own, x.tris, (Tri3){{at.p[i], at.p[i + 1], at.p[i + 2]}});
                Bvh tree = bvh_new(&own, x.tris, threads);
                x.tree = bvh_wide(&own, &tree, threads);
            }
            // A hatch is little of a wide floor, and all of what one wants of it.
            if (x.tris.n && ill_boxed(&own, &x, NULL, NULL, &h, threads)) { PUSH(&own, open, x); continue; }
            made = mesh_of_tris(mem, h.at, h.tris);
            PUSH(mem, out, made);
        } else {
            Hollow x = {.box = b};
            for (size_t i = 0; i < at.n; i += 3) PUSH(&own, x.tris, (Tri3){{at.p[i], at.p[i + 1], at.p[i + 2]}});
            Bvh tree = bvh_new(&own, x.tris, threads);
            x.tree = bvh_wide(&own, &tree, threads);
            PUSH(&own, hollow, x);
        }
    }
    for (size_t i = 0; i < open.n; i++) { Meshes made = {0}; carved(mem, &own, &open.p[i], CARVE_MOST / open.n > 6 ? CARVE_MOST / open.n : 6, threads, &made); for (size_t k = 0; k < made.n; k++) PUSH(mem, out, made.p[k]); }
    if (hollow.n) {
        Box3s boxes = {0};
        grid_boxes(&own, &hollow, threads, &boxes);
        // What the boxes are wrong for goes by itself, and they are for the rest.
        Hollows well = {0}, ill = {0};
        for (size_t i = 0; i < hollow.n; i++) { if (ill_boxed(&own, &hollow.p[i], &hollow, &boxes, NULL, threads)) PUSH(&own, ill, hollow.p[i]); else PUSH(&own, well, hollow.p[i]); }
        if (ill.n) {
            Meshes made = {0};
            for (size_t i = 0; i < ill.n; i++) carved(mem, &own, &ill.p[i], CARVE_MOST / ill.n > 6 ? CARVE_MOST / ill.n : 6, threads, &made);
            for (size_t i = 0; i < made.n; i++) PUSH(mem, out, made.p[i]);
            boxes.n = 0;
            if (well.n) grid_boxes(&own, &well, threads, &boxes);
        }
        for (size_t i = 0; i < boxes.n; i++) { Mesh made; block(mem, boxes.p[i].lo, boxes.p[i].hi, &made); PUSH(mem, out, made); }
    }
    mem_close(&own);
    *many = out.n;
    return out.p;
}
