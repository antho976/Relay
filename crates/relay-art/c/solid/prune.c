// Fewer triangles, the shape kept: every point carries the planes that were round it, each as much as its face is large, and of two neighbours one point is
// made where it lies best to all of them. So what is flat costs nothing and what is sharp stays where it was, as straight as it was. A round over all edges
// takes the cheapest, no point twice in it; prices are worked out on all threads, joining is done by one: the answer does not hang on how many there are.
#include <float.h>
#include "solid/in.h"

enum { ROWS = 2048, PRUNE_GRAIN = 2048 };
/// How far a place is from the planes, squared: x'Ax + 2b'x + c, `x` from the point's own place. A is xx, xy, xz, yy, yz, zz. In floats the planes of a wide
/// flat side would cost by chance what a small edge does.
typedef struct { double a[6], b[3], c; } Planes;
LIST(Planes, PlanesList);
/// One more, through the point itself.
static void plane_add(Planes *q, V3 way, double w) {
    const D3 n = wide(way), m = dmul(n, w);
    q->a[0] += m.c[0] * n.c[0]; q->a[1] += m.c[0] * n.c[1]; q->a[2] += m.c[0] * n.c[2];
    q->a[3] += m.c[1] * n.c[1]; q->a[4] += m.c[1] * n.c[2]; q->a[5] += m.c[2] * n.c[2];
}
static D3 planes_on(const Planes *q, D3 x) {
    return d3(q->a[0] * x.c[0] + q->a[1] * x.c[1] + q->a[2] * x.c[2], q->a[1] * x.c[0] + q->a[3] * x.c[1] + q->a[4] * x.c[2], q->a[2] * x.c[0] + q->a[4] * x.c[1] + q->a[5] * x.c[2]);
}
static double planes_off(const Planes *q, D3 x) { return ddot(x, planes_on(q, x)) + 2. * ddot(d3(q->b[0], q->b[1], q->b[2]), x) + q->c; }
/// The same planes seen from a place `d` away.
static Planes planes_from(const Planes *q, D3 d) {
    Planes o = *q;
    const D3 m = planes_on(q, d);
    o.c = most(planes_off(q, d), 0.);
    for (int k = 0; k < 3; k++) o.b[k] += m.c[k];
    return o;
}
static Planes planes_both(const Planes *q, const Planes *r) {
    Planes o;
    for (int k = 0; k < 6; k++) o.a[k] = q->a[k] + r->a[k];
    for (int k = 0; k < 3; k++) o.b[k] = q->b[k] + r->b[k];
    o.c = q->c + r->c;
    return o;
}

typedef struct { uint32_t a, b; float cost; } Joint;
LIST(Joint, Joints);
typedef struct {
    V3s at;
    Ids index;                              // three a face
    PlanesList planes;
    Ids start, faces;                       // the faces round each point, as the round began
    Joints joints;
    size_t old;                             // how many of them have their price
    Ids to;                                 // where a point went
    Flags rim, keen;                        // whether it lies on an open edge, on one that is sharp to the eye
    float least_turn, least_wide;
} Pruning;

/// Where the point made of two lies best, from the first's place; `way`: from there to the second.
static V3 prune_best(const Planes *q, D3 way, float *cost) {
    const double *a = q->a, *b = q->b;
    const D3 half = dmul(way, .5);
    const double c0 = a[3] * a[5] - a[4] * a[4], c1 = a[2] * a[4] - a[1] * a[5], c2 = a[1] * a[4] - a[2] * a[3], d = a[0] * c0 + a[1] * c1 + a[2] * c2, t = a[0] + a[3] + a[5], e = a[1] * a[2] - a[0] * a[4];
    if (d > t * t * t * 1e-13) {
        const D3 x = dmul(d3(c0 * b[0] + c1 * b[1] + c2 * b[2], c1 * b[0] + (a[0] * a[5] - a[2] * a[2]) * b[1] + e * b[2], c2 * b[0] + e * b[1] + (a[0] * a[3] - a[1] * a[1]) * b[2]), -1. / d), off = dsub(x, half);
        if (ddot(off, off) < ddot(way, way)) { *cost = (float)most(planes_off(q, x), 0.); return v3((float)x.c[0], (float)x.c[1], (float)x.c[2]); }
    }
    const D3 at[3] = {half, d3(0., 0., 0.), way};
    int k = 0;
    double least_ = planes_off(q, half);
    for (int i = 1; i < 3; i++) { const double x = planes_off(q, at[i]); if (x < least_) { least_ = x; k = i; } }
    *cost = (float)most(least_, 0.);
    return v3((float)at[k].c[0], (float)at[k].c[1], (float)at[k].c[2]);
}
static V3 prune_joined(const Pruning *w, uint32_t a, uint32_t b, Planes *q, float *cost) {
    const D3 d = wide(sub(AT(w->at, b), AT(w->at, a)));
    const Planes far = planes_from(&AT(w->planes, b), dmul(d, -1.));
    *q = planes_both(&AT(w->planes, a), &far);
    return prune_best(q, d, cost);
}
static void prune_costs(void *of, size_t from, size_t to) {
    Pruning *w = of;
    for (size_t i = w->old + from; i < w->old + to; i++) { Joint *j = &AT(w->joints, i); Planes q; (void)prune_joined(w, j->a, j->b, &q, &j->cost); }
}

static void prune_round(Mem *own, Pruning *w) {
    const size_t n = w->at.n;
    SIZED(own, w->start, n + 1);
    FILL(w->start, 0);
    for (size_t c = 0; c < w->index.n; c++) AT(w->start, w->index.p[c])++;
    uint32_t sum = 0;
    for (size_t i = 0; i <= n; i++) { sum += w->start.p[i]; w->start.p[i] = sum; }
    SIZED(own, w->faces, w->index.n);
    for (size_t c = w->index.n; c-- > 0;) AT(w->faces, --w->start.p[w->index.p[c]]) = (uint32_t)(c / 3);
}
static Tri prune_face(const Pruning *w, uint32_t f) {
    const uint32_t *t = SPAN(w->index, (size_t)f * 3, 3);
    return (Tri){{AT(w->to, t[0]), AT(w->to, t[1]), AT(w->to, t[2])}};
}
static bool prune_gone(Tri t) { return t.v[0] == t.v[1] || t.v[1] == t.v[2] || t.v[2] == t.v[0]; }
static bool prune_at(Tri t, uint32_t v) { return t.v[0] == v || t.v[1] == v || t.v[2] == v; }

/// The points round one, each once, where they are now. False: too many to look at.
enum { CROWD = 96 };
typedef struct { uint32_t p[CROWD]; size_t n; } Crowd;
static bool crowd_has(const Crowd *c, uint32_t v) { for (size_t i = 0; i < c->n; i++) if (SPOT(c->p, i) == v) return true; return false; }
static bool crowd_of(const Pruning *w, uint32_t a, Crowd *o) {
    o->n = 0;
    for (uint32_t k = AT(w->start, a); k < AT(w->start, a + 1); k++) {
        const Tri t = prune_face(w, AT(w->faces, k));
        if (prune_gone(t)) continue;
        for (int i = 0; i < 3; i++) if (t.v[i] != a && !crowd_has(o, t.v[i])) { if (o->n == CROWD) return false; SPOT(o->p, o->n++) = t.v[i]; }
    }
    return true;
}
/// Whether the faces round `a` stay faces, turned about as they were, when it goes to `p`; those it shares with `b` go.
static bool prune_fits(const Pruning *w, uint32_t a, uint32_t b, V3 p) {
    const V3 o = AT(w->at, a);
    for (uint32_t k = AT(w->start, a); k < AT(w->start, a + 1); k++) {
        const Tri t = prune_face(w, AT(w->faces, k));
        if (prune_gone(t) || prune_at(t, b)) continue;
        const int i = t.v[0] == a ? 0 : t.v[1] == a ? 1 : 2;
        const V3 x = AT(w->at, t.v[(i + 1) % 3]), y = AT(w->at, t.v[(i + 2) % 3]), e = sub(y, x), u = sub(x, p), v = sub(y, p), was = cross(sub(x, o), sub(y, o)), is = cross(u, v);
        const float l = dot(was, was), m = dot(is, is), far = mostf(dot(e, e), mostf(dot(u, u), dot(v, v)));
        if (l > 0.f && dot(was, is) < w->least_turn * sqrtf(l * m)) return false;
        // A splinter that is not one yet, or gets a good deal thinner.
        if (m < far * far * w->least_wide * w->least_wide && m < l * .64f) return false;
    }
    return true;
}
/// Makes one of two neighbours; how many faces went with it, 0 when it cannot be.
static size_t prune_join(Pruning *w, uint32_t a, uint32_t b) {
    Crowd of[2];
    if (!crowd_of(w, a, &of[0]) || !crowd_of(w, b, &of[1])) return 0;
    size_t both = 0, faces = 0;
    for (size_t i = 0; i < of[0].n; i++) both += crowd_has(&of[1], SPOT(of[0].p, i));
    for (uint32_t k = AT(w->start, a); k < AT(w->start, a + 1); k++) { const Tri t = prune_face(w, AT(w->faces, k)); faces += !prune_gone(t) && prune_at(t, b); }
    // A neighbour of both that is on no face of theirs: a neck would be tied off. Two of an open rim, across a sheet: so would that.
    if (!faces || both != faces || (faces > 1 && AT(w->rim, a) && AT(w->rim, b))) return 0;
    Planes q;
    float cost;
    const V3 x = prune_joined(w, a, b, &q, &cost), p = add(AT(w->at, a), x);
    if (!prune_fits(w, a, b, p) || !prune_fits(w, b, a, p)) return 0;
    q = planes_from(&q, wide(x));
    // What is marked on a point goes on with the one that lies nearer.
    const V3 back = sub(p, AT(w->at, b));
    const uint32_t stays = dot(x, x) <= dot(back, back) ? a : b, goes = stays == a ? b : a;
    AT(w->at, stays) = p;
    AT(w->planes, stays) = q;
    AT(w->to, goes) = stays;
    AT(w->rim, stays) |= AT(w->rim, goes);
    AT(w->keen, stays) |= AT(w->keen, goes);
    return faces;
}
static uint32_t row_of(float cost) { const uint32_t r = bits(cost) >> 20; return r < ROWS ? r : ROWS - 1; }

static V3 prune_way(const Pruning *w, size_t f) { const uint32_t *t = SPAN(w->index, f * 3, 3); const V3 a = AT(w->at, t[0]); return cross(sub(AT(w->at, t[1]), a), sub(AT(w->at, t[2]), a)); }
static float prune_much(const PruneWith *with, uint32_t v) { return with->much.n ? AT(with->much, v) : 1.f; }
static bool prune_planes(Mem *mem, Pruning *w, const PruneWith *with, unsigned threads) {
    static const double EVEN = 1e-4;        // how far a point goes along the skin counts a little: what is flat comes to even faces, no splinters
    static const float SOFT = .03f, KEEN = .18f;            // an edge of twenty degrees; of fifty
    const size_t n = w->at.n;
    SIZED(mem, w->planes, n);
    memset(w->planes.p, 0, n * sizeof *w->planes.p);
    for (size_t f = 0; f < w->index.n / 3; f++) {
        const V3 o = prune_way(w, f);
        const float l = len(o);
        if (!(l > 0.f)) continue;
        for (size_t k = 0; k < 3; k++) {
            const uint32_t v = w->index.p[f * 3 + k];
            Planes *q = &AT(w->planes, v);
            const double much = (double)(l * .5f * prune_much(with, v));
            plane_add(q, mul(o, 1.f / l), much);
            q->a[0] += much * EVEN; q->a[3] += much * EVEN; q->a[5] += much * EVEN;
        }
    }
    // The planes of a blade's two sides hardly hold its edge: it goes in by a finger before either has moved. So one more stands on every edge, the more the
    // sharper it is, and on the rim of what is open or of another stuff.
    Mem own;
    mem_open(&own);
    Keyeds e = {0}, spare_ = {0};
    SIZED(&own, e, w->index.n);
    for (size_t c = 0; c < e.n; c++) { const uint32_t a = w->index.p[c], b = AT(w->index, c / 3 * 3 + (c + 1) % 3); e.p[c] = (Keyed){two(a < b ? a : b, a > b ? a : b), (uint32_t)c}; }
    sort_keyed(&own, &e, &spare_, threads);
    V3s pull = {0};
    SIZED(&own, pull, n);
    memset(pull.p, 0, n * sizeof *pull.p);
    for (size_t i = 0, j; i < e.n; i = j) {
        const uint32_t a = (uint32_t)(e.p[i].key >> 32), b = (uint32_t)e.p[i].key;
        for (j = i + 1; j < e.n && e.p[j].key == e.p[i].key;) j++;
        if (j - i > 2 && !with->crowded) { mem_close(&own); return false; }
        const size_t f = e.p[i].v / 3, g = e.p[j - 1].v / 3;
        const bool rim = j - i != 2 || (with->stuff.n && AT(with->stuff, f) != AT(with->stuff, g));
        if (j - i != 2) AT(w->rim, a) = AT(w->rim, b) = 1;
        const V3 l = sub(AT(w->at, b), AT(w->at, a)), x = unit(prune_way(w, f)), y = unit(prune_way(w, g)), both = add(x, y);
        const float sharp = rim ? 1.f : .5f - .5f * dot(x, y);
        if (sharp < SOFT) continue;
        if (sharp > KEEN) AT(w->keen, a) = AT(w->keen, b) = 1;
        const V3 up = rim || dot(both, both) < 1e-6f ? cross(l, x) : both;
        const float much = dot(l, l) * sharp * leastf(prune_much(with, a), prune_much(with, b));
        plane_add(&AT(w->planes, a), unit(up), (double)much);
        plane_add(&AT(w->planes, b), unit(up), (double)much);
        const V3 along = mul(unit(l), sqrtf(much));
        AT(pull, a) = add(AT(pull, a), along);
        AT(pull, b) = sub(AT(pull, b), along);
    }
    // Where they do not go on straight is a corner or a tip, which stays too.
    for (size_t i = 0; i < n; i++) { const float l = dot(pull.p[i], pull.p[i]); if (l > 0.f) plane_add(&w->planes.p[i], unit(pull.p[i]), (double)l); }
    mem_close(&own);
    return true;
}

bool prune_to(Mem *mem, V3s at, Ids *index, Ids *face, Flags *keen, const PruneWith *with, size_t aim, unsigned threads) {
    Mem own;
    mem_open(&own);
    Pruning w = {.at = at, .least_turn = .35f, .least_wide = .035f};
    const size_t n = at.n;
    if (index->n % 3 || (with->much.n && with->much.n != n) || (with->stuff.n && with->stuff.n != index->n / 3) || index->n >= UINT32_MAX) give_up("a mesh to be thinned whose lists do not fit");
    SIZED(&own, w.index, index->n);
    for (size_t c = 0; c < index->n; c++) { if (index->p[c] >= n) give_up("a mesh to be thinned with a corner at a point that is not there"); w.index.p[c] = index->p[c]; }
    size_t left = w.index.n / 3;
    Ids order = {0}, rows = {0}, of = {0};
    SIZED(&own, w.to, n);
    for (size_t i = 0; i < n; i++) w.to.p[i] = (uint32_t)i;
    SIZED(&own, of, left);
    for (size_t f = 0; f < left; f++) of.p[f] = (uint32_t)f;
    SIZED(&own, rows, ROWS + 1);
    Flags held = flags(&own, n);
    w.rim = flags(&own, n);
    w.keen = flags(&own, n);
    if (left > aim && !prune_planes(&own, &w, with, threads)) { mem_close(&own); return false; }
    bool all = true;
    for (bool loose = false; left > aim;) {
        prune_round(&own, &w);
        // Each edge once: by the face it runs upward on, or that of the rim where there is no such. One whose ends both stayed as they were has its price.
        size_t old = 0;
        for (size_t i = 0; i < w.joints.n; i++) { const Joint j = w.joints.p[i]; if (!(AT(held, j.a) | AT(held, j.b))) w.joints.p[old++] = j; }
        w.joints.n = old;
        for (size_t f = 0; f < left; f++) for (size_t k = 0; k < 3; k++) {
            const uint32_t a = w.index.p[f * 3 + k], b = w.index.p[f * 3 + (k + 1) % 3];
            bool is = a < b;
            if (!all && !(AT(held, a) | AT(held, b))) continue;
            if (!is && AT(w.rim, a) && AT(w.rim, b)) {
                is = true;
                for (uint32_t i = AT(w.start, a); is && i < AT(w.start, a + 1); i++) { const uint32_t *t = SPAN(w.index, (size_t)AT(w.faces, i) * 3, 3); is = !((t[0] == b && t[1] == a) || (t[1] == b && t[2] == a) || (t[2] == b && t[0] == a)); }
            }
            if (is) PUSH(&own, w.joints, (Joint){a, b, 0.f});
        }
        all = false;
        w.old = old;
        share(w.joints.n - old, PRUNE_GRAIN, threads, prune_costs, &w);
        FILL(rows, 0);
        for (size_t i = 0; i < w.joints.n; i++) AT(rows, row_of(w.joints.p[i].cost) + 1)++;
        for (size_t i = 1; i <= ROWS; i++) AT(rows, i) += AT(rows, i - 1);
        SIZED(&own, order, w.joints.n);
        for (size_t i = 0; i < w.joints.n; i++) AT(order, AT(rows, row_of(w.joints.p[i].cost))++) = (uint32_t)i;
        FILL(held, 0);
        // A third of what is to go, no dearer than what would go first: much of what is dear now is cheap when its neighbours are gone. Far from the end that hardly tells.
        const size_t much = left - aim, had = left;
        const bool far = left / 8 > aim;
        const size_t want = much < aim / 50 ? much : far ? much / 2 : (much + 2) / 3;
        size_t gone = 0, mark = want / 2;
        #define DEAR (mark < order.n ? AT(w.joints, AT(order, mark)).cost * (far ? 4.f : 1.5f) : FLT_MAX)
        float dear = DEAR;
        for (size_t i = 0; i < order.n && gone < want; i++) {
            const Joint j = AT(w.joints, order.p[i]);
            if (j.cost > dear && gone > want / 6) break;
            if (AT(held, j.a) | AT(held, j.b)) continue;
            const size_t less = prune_join(&w, j.a, j.b);
            if (!less) { mark++; dear = DEAR; continue; }       // one that cannot go counts for none
            AT(held, j.a) = AT(held, j.b) = 1;
            gone += less;
        }
        #undef DEAR
        size_t k = 0;
        for (size_t f = 0; f < left; f++) {
            const Tri t = prune_face(&w, (uint32_t)f);
            if (prune_gone(t)) continue;
            for (size_t c = 0; c < 3; c++) w.index.p[k * 3 + c] = t.v[c];
            of.p[k++] = of.p[f];
        }
        w.index.n = k * 3;
        left = k;
        if (left < had) continue;
        if (loose) break;
        loose = true;
        w.least_turn = .1f;
        w.least_wide = 0.f;
    }
    of.n = left;
    *index = (Ids){0};
    *face = (Ids){0};
    SIZED(mem, *index, w.index.n);
    copy(index->p, w.index.p, w.index.n * sizeof *index->p);
    SIZED(mem, *face, left);
    copy(face->p, of.p, left * sizeof *face->p);
    *keen = flags(mem, n);
    copy(keen->p, w.keen.p, n * sizeof *keen->p);
    mem_close(&own);
    return true;
}
