#include "stuff/plank.h"
#include "paint/paint.h"
#include "stuff/table.h"

/// The nearest place of a bent middle: how far along, itself, and the way it runs there.
typedef struct { float far; V3 at, way; } BendNear;
static V3 run_at(const PlankBend *b, size_t i) {
    size_t end = b->at.n - 1;
    return unit(sub(AT(b->at, i + 1 < end ? i + 1 : end), AT(b->at, i ? i - 1 : 0)));
}
static BendNear bend_near(const PlankBend *b, V3 p) {
    size_t last = b->at.n - 2, at = 0;
    float best = __FLT_MAX__, along = 0.f;
    BendNear out = {0.f, {{0.f, 0.f, 0.f}}, {{0.f, 0.f, 0.f}}};
    for (size_t i = 0; i <= last; i++) {
        V3 a = AT(b->at, i), d = sub(AT(b->at, i + 1), a);
        float t = dot(sub(p, a), d) / at_least(dot(d, d), 1e-12f);
        // It goes on past both its ends.
        t = i == 0 ? at_most(t, 1.f) : i == last ? at_least(t, 0.f) : withinf(t, 0.f, 1.f);
        V3 q = add(a, mul(d, t)), e = sub(p, q);
        if (dot(e, e) < best) {
            best = dot(e, e);
            out.far = AT(b->far, i) + t * (AT(b->far, i + 1) - AT(b->far, i));
            out.at = q;
            at = i;
            along = t;
        }
    }
    float t = withinf(along, 0.f, 1.f);
    out.way = unit(add(mul(run_at(b, at), 1.f - t), mul(run_at(b, at + 1), t)));
    return out;
}

/// The board over a width at `y` (from one edge): which, where in it, and how far the next is.
typedef struct { int32_t k; float y, off; } Lying;
static float line_of(int32_t k, int32_t n, float one, uint32_t seed) { return ((float)k + (k > 0 && k < n ? 0.34f * (noise_unit(noise_hash(k, 5, 1, seed)) - 0.5f) : 0.f)) * one; }
static Lying over(float y, float wide_, float w, uint32_t seed) {
    float many = wide_ > 2.1f * w ? at_least(roundf(wide_ / w), 1.f) : 1.f, one = wide_ / many;
    // No two are quite as wide.
    int32_t n = to_i32(many), k = to_i32(floorf(y / one));
    k = k < 0 ? 0 : k > n - 1 ? n - 1 : k;
    if (y < line_of(k, n, one, seed) && k > 0) k--;
    else if (y >= line_of(k + 1, n, one, seed) && k + 1 < n) k++;
    float a = line_of(k, n, one, seed), b = line_of(k + 1, n, one, seed);
    return (Lying){k, y - (a + b) / 2.f, leastf(k > 0 ? fabsf(y - a) : __FLT_MAX__, k + 1 < n ? fabsf(b - y) : __FLT_MAX__)};
}

void plank_axes(const Plank *w, V3 p, V3 out[3]) {
    if (!w->bends) { memcpy(out, w->axes, sizeof w->axes); return; }
    V3 t = bend_near(&w->bend, p).way;
    out[0] = t;
    out[1] = w->bend.round;
    out[2] = unit(cross(t, w->bend.round));
}
/// Which of its ways a face looks along.
static int side_of(const Plank *w, V3 n) {
    float m[3];
    for (int k = 0; k < 3; k++) m[k] = fabsf(dot(w->axes[k], n));
    return m[0] > m[1] && m[0] > m[2] ? 0 : m[1] > m[2] ? 1 : 2;
}
int plank_along(const Plank *w, V3 n) { return !w->cut && side_of(w, n) == 0; }
float plank_end(const Plank *w, V3 p, V3 n) {
    if (!w->cut) return 0.f;
    V3 ways[3];
    plank_axes(w, p, ways);
    float t = withinf((fabsf(dot(n, ways[0])) - 0.6f) / 0.25f, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}
Board plank_at(const Plank *w, V3 p, V3 n, double wide_) {
    if (w->bends) {
        const PlankBend *b = &w->bend;
        BendNear q = bend_near(b, p);
        V3 d = sub(p, q.at);
        uint32_t own = noise_hash(0, 7, 4, w->seed);
        return (Board){v3(q.far + noise_unit(own) * 7.f, dot(d, b->round), dot(d, unit(cross(q.way, b->round)))), own, __FLT_MAX__};
    }
    V3 d = sub(p, w->mid);
    float q[3];
    for (int k = 0; k < 3; k++) q[k] = dot(d, w->axes[k]);
    // Along, across, out: and how far it goes across.
    int l = 0, a = 1, o = 2;
    if (!w->cut) switch (side_of(w, n)) { case 0: l = 1; a = 2; o = 0; break; case 1: a = 2; o = 1; break; default: break; }
    // What is hollow or joined shows the face of its boards, so they are looked at from their own surface.
    float out = w->cut ? q[o] : q[o] - w->size[o] / 2.f * copysignf(1.f, q[o]);
    uint32_t own = w->seed ^ (w->cut ? 0 : noise_hash(o, q[o] > 0.f, 3, 1));
    float y = q[a] + w->size[a] / 2.f, all = w->size[a];
    const Floats *cuts = &w->grooves[a - 1];
    Lying in = {0, q[a], __FLT_MAX__};
    if (cuts->n && wide_ < PLANK_WHOLE) {
        size_t k = 0;
        for (size_t i = 0; i < cuts->n; i++) k += cuts->p[i] <= y;
        float lo = k ? AT(*cuts, k - 1) : 0.f, hi = k < cuts->n ? cuts->p[k] : all;
        in = (Lying){(int32_t)k, y - (lo + hi) / 2.f, __FLT_MAX__};
    } else if (w->flat) in = over(y, all, (float)wide_, own);
    uint32_t seed = noise_hash(in.k, 7, 4, own);
    // No two begin at the same place of their log.
    return (Board){v3(q[l] + noise_unit(seed) * 7.f, in.y, out), seed, in.off};
}
const Plank *plank_get(const Planks *p, uint32_t face) {
    uint32_t k = face < p->of.n ? p->of.p[face] : UINT32_MAX;
    return k < p->all.n ? &p->all.p[k] : NULL;
}

// ---- what each is

/// Of each face of a piece: how large, where, and the way it looks.
typedef struct { double area; V3 at, way; } PlankSide;
LIST(PlankSide, PlankSides);
typedef struct { float lo, hi; } Span;

static Span span(const Mesh *m, Ids faces, V3 a) {
    Span s = {__FLT_MAX__, -__FLT_MAX__};
    for (size_t i = 0; i < faces.n; i++) for (size_t c = AT(m->from, faces.p[i]); c < AT(m->from, faces.p[i] + 1); c++) {
        float x = dot(AT(m->at, AT(m->corners, c)), a);
        s = (Span){leastf(s.lo, x), mostf(s.hi, x)};
    }
    return s;
}
/// How much of it looks along one of three ways.
static double flat(PlankSides each, const V3 axes[3]) {
    double some = -0., all = -0.;
    for (size_t i = 0; i < each.n; i++) {
        bool on = false;
        for (int k = 0; k < 3; k++) on |= fabsf(dot(axes[k], each.p[i].way)) > 0.95f;
        if (on) some += each.p[i].area;
        all += each.p[i].area;
    }
    return some / most(all, 1e-12);
}

/// Grooves cut across a way: places where walls that look either way along it stand close together all round the thing.
#define BIN 0.003f
typedef struct { Reals wall[2]; double round; } Walls;
static double beside(Reals w, size_t i) {
    double sum = -0.;
    for (size_t k = i < 2 ? 0 : i - 2; k < i + 3 && k < w.n; k++) sum += w.p[k];
    return sum;
}
/// As much wall as a groove of a millimetre all round has, and no more than one of three centimetres.
static double deep(const Walls *w, size_t i) {
    double x = beside(w->wall[0], i), y = beside(w->wall[1], i), lo = least(x, y), hi = most(x, y);
    return lo > 0.0010 * w->round && hi < 0.03 * w->round && hi < 4. * lo ? lo : 0.;
}
static Floats grooves(Mem *m, Mem *own, PlankSides each, V3 a, float from, const float size[3], int k) {
    size_t n = place((double)ceilf(size[k] / BIN));
    n = n < 1 ? 1 : n > 4000 ? 4000 : n;
    Walls w = {.round = (double)(2.f * (size[0] + size[3 - k]))};
    for (int s = 0; s < 2; s++) { SIZED(own, w.wall[s], n); FILL(w.wall[s], 0.); }
    for (size_t i = 0; i < each.n; i++) {
        float d = dot(each.p[i].way, a);
        size_t at = place((double)((dot(each.p[i].at, a) - from) / BIN));
        if (fabsf(d) > 0.55f) AT(w.wall[d > 0.f], at < n - 1 ? at : n - 1) += each.p[i].area;
    }
    size_t edge = place((double)(mostf(0.012f, 0.05f * size[k]) / BIN));
    Floats out = {0};
    for (size_t i = edge; i + edge < n;) {
        size_t to = i + 7 < n - edge ? i + 7 : n - edge, best = i;
        for (size_t j = i + 1; j < to; j++) if (deep(&w, j) > deep(&w, best)) best = j;
        if (deep(&w, best) > 0.) { PUSH(m, out, ((float)best + 0.5f) * BIN); i = best + 8; } else i = to;
    }
    return out;
}

// ---- the middle of a long thing, when it bends: over 30 degrees from one end to the other. Found by walking its skin from its
//      farthest end, so that it may turn back on itself.

typedef struct { uint32_t to, next; float long_; } Step;
LIST(Step, Steps);
typedef struct { V3s at; Ids first, last; Steps steps; } Net;
typedef struct { float d; uint32_t v; } Todo;
LIST(Todo, Todos);

static void step(Mem *m, Net *n, uint32_t a, uint32_t b, float d) {
    uint32_t i = (uint32_t)n->steps.n;
    PUSH(m, n->steps, (Step){b, UINT32_MAX, d});
    if (AT(n->first, a) == UINT32_MAX) AT(n->first, a) = i; else AT(n->steps, AT(n->last, a)).next = i;
    AT(n->last, a) = i;
}
static void todo(Mem *m, Todos *h, Todo x) {
    PUSH(m, *h, x);
    size_t i = h->n - 1;
    for (; i && h->p[(i - 1) / 2].d > x.d; i = (i - 1) / 2) h->p[i] = h->p[(i - 1) / 2];
    h->p[i] = x;
}
static Todo done(Todos *h) {
    Todo out = AT(*h, 0), x = h->p[--h->n];
    size_t i = 0;
    for (size_t k; (k = i * 2 + 1) < h->n; i = k) {
        if (k + 1 < h->n && h->p[k + 1].d < h->p[k].d) k++;
        if (!(h->p[k].d < x.d)) break;
        h->p[i] = h->p[k];
    }
    if (h->n) h->p[i] = x;
    return out;
}
static Floats walk(Mem *m, const Net *n, size_t from) {
    Floats far = {0};
    Todos h = {0};
    SIZED(m, far, n->at.n);
    FILL(far, __FLT_MAX__);
    AT(far, from) = 0.f;
    todo(m, &h, (Todo){0.f, (uint32_t)from});
    while (h.n) {
        Todo t = done(&h);
        if (t.d > AT(far, t.v)) continue;
        for (uint32_t i = AT(n->first, t.v); i != UINT32_MAX; i = AT(n->steps, i).next) {
            const Step *s = &AT(n->steps, i);
            if (t.d + s->long_ < AT(far, s->to)) { AT(far, s->to) = t.d + s->long_; todo(m, &h, (Todo){t.d + s->long_, s->to}); }
        }
    }
    return far;
}
static size_t farthest(Floats far) {
    size_t best = 0;
    bool any = false;
    for (size_t i = 0; i < far.n; i++) if (far.p[i] < __FLT_MAX__ && (!any || rank(far.p[i]) >= rank(far.p[best]))) { best = i; any = true; }
    return best;
}

enum { PARTS = 14 };
static bool bent(Mem *m, Mem *own, const Mesh *mesh, Ids faces, PlankBend *out) {
    Table same = table_new(own, faces.n);
    Net net = {0};
    Ids tris = {0};
    for (size_t i = 0; i < faces.n; i++) for (size_t c = AT(mesh->from, faces.p[i]); c < AT(mesh->from, faces.p[i] + 1); c++) {
        V3 p = AT(mesh->at, AT(mesh->corners, c));
        uint32_t v = *table_place(&same, p, (uint32_t)net.at.n);
        if (v == net.at.n) PUSH(own, net.at, p);
        PUSH(own, tris, v);
    }
    SIZED(own, net.first, net.at.n);
    SIZED(own, net.last, net.at.n);
    FILL(net.first, UINT32_MAX);
    FILL(net.last, UINT32_MAX);
    size_t at = 0;
    for (size_t i = 0; i < faces.n; i++) {
        size_t many = AT(mesh->from, faces.p[i] + 1) - AT(mesh->from, faces.p[i]);
        for (size_t k = 0; k < many; k++) {
            uint32_t a = AT(tris, at + k), b = AT(tris, at + (k + 1) % many);
            float d = len(sub(AT(net.at, a), AT(net.at, b)));
            step(own, &net, a, b, d);
            step(own, &net, b, a, d);
        }
        at += many;
    }
    if (!net.at.n) return false;
    Floats far = walk(own, &net, 0);
    far = walk(own, &net, farthest(far));
    float long_ = AT(far, farthest(far));
    if (long_ <= 0.f) return false;
    V3 sums[PARTS] = {0};
    float shares[PARTS] = {0};
    at = 0;
    for (size_t i = 0; i < faces.n; i++) {
        size_t many = AT(mesh->from, faces.p[i] + 1) - AT(mesh->from, faces.p[i]);
        // By its corners, as a long face goes through several parts.
        float w = len(face_way(mesh, faces.p[i])) * (1.f / (float)many);
        for (size_t k = 0; k < many; k++) {
            uint32_t v = AT(tris, at + k);
            size_t s = place((double)(AT(far, v) / long_ * (float)PARTS));
            if (s > PARTS - 1) s = PARTS - 1;
            sums[s] = add(sums[s], mul(AT(net.at, v), w));
            shares[s] += w;
        }
        at += many;
    }
    PlankBend b = {0};
    for (int s = 0; s < PARTS; s++) if (shares[s] > 0.f) PUSH(m, b.at, mul(sums[s], 1.f / shares[s]));
    size_t n = b.at.n;
    if (n < 5) return false;
    for (int r = 0; r < 2; r++) {
        V3 had[PARTS];
        copy(had, b.at.p, n * sizeof(V3));
        for (size_t i = 1; i < n - 1; i++) b.at.p[i] = add(mul(had[i], 0.5f), mul(add(had[i - 1], had[i + 1]), 0.25f));
    }
    V3 u = unit(sub(b.at.p[2], b.at.p[0])), v = unit(sub(b.at.p[n - 1], b.at.p[n - 3])), round_ = cross(u, v);
    if (dot(u, v) > 0.866f || dot(round_, round_) < 0.02f) return false;
    PUSH(m, b.far, 0.f);
    for (size_t i = 1; i < n; i++) PUSH(m, b.far, AT(b.far, i - 1) + len(sub(b.at.p[i], b.at.p[i - 1])));
    b.round = unit(round_);
    // A ball or a lump has no way that it goes: its middle is short beside how far its skin is from it.
    float off = -0.f;
    for (size_t i = 0; i < net.at.n; i++) off += len(sub(net.at.p[i], bend_near(&b, net.at.p[i]).at));
    off /= (float)net.at.n;
    *out = b;
    return AT(b.far, n - 1) > 6.f * off;
}

static Plank one(Mem *m, const Mesh *mesh, Ids faces, uint32_t number) {
    Mem own;
    mem_open(&own);
    PlankSides each = {0};
    double w = 0., c[3] = {0., 0., 0.}, s[6] = {0., 0., 0., 0., 0., 0.};
    for (size_t i = 0; i < faces.n; i++) {
        size_t from = AT(mesh->from, faces.p[i]), to = AT(mesh->from, faces.p[i] + 1), many = to - from;
        V3 raw = face_way(mesh, faces.p[i]), mid = v3(0.f, 0.f, 0.f);
        for (size_t k = from; k < to; k++) mid = add(mid, AT(mesh->at, AT(mesh->corners, k)));
        double area = (double)len(raw), a = area / (double)(many ? many : 1);
        PUSH(&own, each, (PlankSide){area, mul(mid, 1.f / (float)(many ? many : 1)), unit(raw)});
        for (size_t k = 0; k < many; k++) {
            V3 p = AT(mesh->at, AT(mesh->corners, from + k)), q = AT(mesh->at, AT(mesh->corners, from + (k + 1) % many));
            double r[3];
            for (int j = 0; j < 3; j++) r[j] = ((double)p.c[j] + (double)q.c[j]) / 2.;
            w += a;
            for (int j = 0; j < 3; j++) c[j] += a * r[j];
            static const int x[6] = {0, 1, 2, 0, 0, 1}, y[6] = {0, 1, 2, 1, 2, 2};
            for (int j = 0; j < 6; j++) s[j] += a * r[x[j]] * r[y[j]];
        }
    }
    w = most(w, 1e-12);
    double at[3] = {c[0] / w, c[1] / w, c[2] / w};
#define COV(k, x, y) (s[k] / w - at[x] * at[y])
    double cov[3][3] = {{COV(0, 0, 0), COV(3, 0, 1), COV(4, 0, 2)}, {COV(3, 0, 1), COV(1, 1, 1), COV(5, 1, 2)}, {COV(4, 0, 2), COV(5, 1, 2), COV(2, 2, 2)}};
#undef COV
    Plank out = {.seed = noise_hash((int32_t)number, 11, 5, 77)};
    static const V3 square[3] = {{{1.f, 0.f, 0.f}}, {{0.f, 1.f, 0.f}}, {{0.f, 0.f, 1.f}}};
    paint_ways(cov, out.axes);
    // Flat sides say which way it lies better than its weight does.
    double much = flat(each, out.axes), b = flat(each, square);
    if (b > much + 0.02) { memcpy(out.axes, square, sizeof square); much = b; }
    bool is_square = true;
    for (int k = 0; k < 9; k++) is_square &= out.axes[k / 3].c[k % 3] == square[k / 3].c[k % 3];
    if (is_square) {
        // The longest first; of two as long, the one that was before the other.
        float by[3];
        for (int k = 0; k < 3; k++) { Span r = span(mesh, faces, square[k]); by[k] = r.hi - r.lo; }
        int order[3] = {0, 1, 2};
        for (int i = 1; i < 3; i++) for (int k = i; k && rank(by[order[k]]) > rank(by[order[k - 1]]); k--) { int had = order[k]; order[k] = order[k - 1]; order[k - 1] = had; }
        out.axes[0] = square[order[0]];
        out.axes[1] = square[order[1]];
        out.axes[2] = unit(cross(out.axes[0], out.axes[1]));
    }
    Span spans[3];
    for (int k = 0; k < 3; k++) {
        spans[k] = span(mesh, faces, out.axes[k]);
        out.size[k] = at_least(spans[k].hi - spans[k].lo, 1e-6f);
        out.mid = add(out.mid, mul(out.axes[k], (spans[k].lo + spans[k].hi) / 2.f));
    }
    const float *size = out.size;
    // A round bar has about half its side within that of some way; a chest's half-round lid is as wide as two of its heights.
    out.flat = much > (size[1] < 1.5f * size[2] ? 0.62 : 0.35);
    out.cut = !out.flat || size[2] <= 0.12f || (size[1] <= 0.36f && size[0] >= 2.2f * size[1]);
    for (int k = 1; k < 3; k++) if (out.flat && size[k] > 0.10f && (k == 1 || !out.cut)) out.grooves[k - 1] = grooves(m, &own, each, out.axes[k], spans[k].lo, size, k);
    out.bends = !(much > 0.75) && bent(m, &own, mesh, faces, &out.bend);
    out.cut |= out.bends;
    mem_close(&own);
    return out;
}

static uint32_t top(Ids up, uint32_t v) {
    while (AT(up, v) != v) { AT(up, v) = AT(up, AT(up, v)); v = AT(up, v); }
    return v;
}
static void join(Ids up, uint32_t a, uint32_t b) {
    a = top(up, a);
    b = top(up, b);
    AT(up, a > b ? a : b) = a < b ? a : b;
}
Planks planks_of(Mem *m, const Mesh *mesh, Flags is) {
    size_t n = faces_of(mesh), many = 0;
    Planks out = {0};
    for (size_t f = 0; f < n; f++) many += AT(is, f) != 0;
    if (!many) return out;
    Mem own;
    mem_open(&own);
    Ids up = {0}, number = {0}, count = {0}, faces = {0};
    // Points at one place are one point, whatever seams run there.
    SIZED(&own, up, mesh->at.n);
    for (size_t i = 0; i < up.n; i++) up.p[i] = (uint32_t)i;
    Table same = table_new(&own, many);
    for (size_t f = 0; f < n; f++) if (is.p[f]) for (size_t c = AT(mesh->from, f); c < AT(mesh->from, f + 1); c++) {
        uint32_t v = AT(mesh->corners, c);
        join(up, *table_place(&same, AT(mesh->at, v), v), v);
        join(up, AT(mesh->corners, AT(mesh->from, f)), v);
    }
    SIZED(&own, number, mesh->at.n);
    FILL(number, UINT32_MAX);
    SIZED(m, out.of, n);
    FILL(out.of, UINT32_MAX);
    for (size_t f = 0; f < n; f++) if (is.p[f]) {
        uint32_t t = top(up, AT(mesh->corners, AT(mesh->from, f)));
        if (AT(number, t) == UINT32_MAX) { AT(number, t) = (uint32_t)count.n; PUSH(&own, count, 0); }
        out.of.p[f] = AT(number, t);
        AT(count, out.of.p[f])++;
    }
    // Each one's faces beside each other, in their order.
    Ids from = {0};
    SIZED(&own, faces, many);
    uint32_t sum = 0;
    for (size_t i = 0; i < count.n; i++) { PUSH(&own, from, sum); sum += count.p[i]; count.p[i] = 0; }
    for (size_t f = 0; f < n; f++) if (is.p[f]) { uint32_t k = out.of.p[f]; AT(faces, AT(from, k) + AT(count, k)) = (uint32_t)f; count.p[k]++; }
    for (size_t i = 0; i < count.n; i++) { Ids of = {.p = faces.p + from.p[i], .n = count.p[i]}; Plank w = one(m, mesh, of, (uint32_t)i); PUSH(m, out.all, w); }
    mem_close(&own);
    return out;
}
