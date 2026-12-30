// The cloth solver. The Rust it was before, src/cloth/solve.rs, tells why each thing is done so.
#include <stdlib.h>
#include <string.h>
#include "cloth/cloth.h"

static const double NEAR = 0.0012;   // how far a point near a wall moves before it asks again
static const double MOST_OF_ALL = 1.7976931348623157e308;
static const float FAR = 0.25f;
static const double LEANS = 0.5, HOLDS = 4.;      // past this nothing is looked for

/// What a point knows of a wall.
typedef struct { D3 at; double good; D3 q, n; float far; bool plane; } Near;
typedef struct { double deep; D3 way; bool is; } Hit;
typedef struct { Hit at[3]; } Hits;
LIST(Near, Nears);
LIST(Hits, AllHits);
LIST(Tie, Ties);
LIST(Tether, Tethers);

typedef struct {
    const ClothRules *r;
    D3s x, was;
    Reals w;
    Nears near, mid;
    AllHits hits;
    Ties ties;
    size_t step;
} Fall;

static bool touch(const ClothRules *r, size_t wall, D3 p, Near *near, double gap, double *deep, D3 *way) {
    D3 m = dsub(p, near->at);
    // By a plane it may go up and down: only along the wall does it come to where the wall is another.
    const double up = near->plane ? ddot(m, near->n) : 0.;
    if (ddot(m, m) - up * up > near->good * near->good || fabs(up) > 4. * NEAR || near->good < 0.) {
        float far = FAR;
        if (!(near->good < 0.)) { far = near->far + (float)dlen(m) * 1.001f + 1e-5f; if (!(far < FAR)) far = FAR; }
        double d;
        D3 q, n;
        if (!r->look(r->of, wall, &p, far, &d, &q, &n)) *near = (Near){.at = p, .good = (double)FAR - gap - NEAR, .far = FAR};
        else if (d > gap + 2. * NEAR) *near = (Near){.at = p, .good = d - gap - NEAR, .far = (float)d};
        else *near = (Near){.at = p, .good = NEAR, .plane = true, .q = q, .n = n, .far = (float)fabs(d)};
    }
    if (!near->plane) return false;
    *deep = gap - ddot(dsub(p, near->q), near->n);
    *way = near->n;
    return *deep > 0.;
}

static void push(D3 *p, D3 before, double deep, D3 n, double share, double friction) {
    *p = dadd(*p, dmul(n, deep * share));
    // What rubs holds back as much of the slide as the push is hard.
    D3 d = dsub(*p, before), slide = dsub(d, dmul(n, ddot(d, n)));
    double l = dlen(slide);
    if (l > 1e-12) *p = dsub(*p, dmul(slide, least(friction * deep / l, 1.) * share));
}

enum { MANY_TIES = 4096, MANY_POINTS = 2048 };
static const double SHARES[3] = {0.5, 0.25, 0.75};

/// Halfway along each tie, half of them a step; and at its quarters where it goes over a sharp edge.
static void ties_on_walls(void *of, size_t from, size_t to) {
    Fall *f = of;
    size_t k = f->r->walls;
    for (size_t i = from; i < to; i++) {
        Hits *out = &AT(f->hits, i);
        for (int s = 0; s < 3; s++) out->at[s].is = false;
        if (i % 2 != f->step % 2) continue;
        const uint32_t *v = AT(f->ties, i).v;
        for (size_t j = 0; j < k; j++) {
            const Near *a = &AT(f->near, v[0] * k + j), *b = &AT(f->near, v[1] * k + j);
            const D3 p = AT(f->x, v[0]), q = AT(f->x, v[1]);
            const double same = a->plane && b->plane ? ddot(a->n, b->n) : -1.;
            // With both ends a gap off a wall that hardly turns between them the middle is off it too; and so it is with both further off than half of it is long.
            if (same > 0.93) continue;
            if (!a->plane && !b->plane && a->good >= 0. && b->good >= 0.) {
                const double l = dlen(dsub(p, q)) * 0.5 + f->r->least;
                if ((double)a->far - dlen(dsub(p, a->at)) > l || (double)b->far - dlen(dsub(q, b->at)) > l) continue;
            }
            const int many = same > -1. && same < 0.8 ? 3 : 1;
            for (int s = 0; s < many; s++) {
                D3 m = dadd(dmul(p, 1. - SHARES[s]), dmul(q, SHARES[s])), way;
                double deep;
                if (touch(f->r, j, m, &AT(f->mid, (i * k + j) * 3 + (size_t)s), f->r->least, &deep, &way) && (!out->at[s].is || deep > out->at[s].deep)) out->at[s] = (Hit){deep, way, true};
            }
        }
    }
}
static void points_on_walls(void *of, size_t from, size_t to) {
    Fall *f = of;
    size_t k = f->r->walls;
    for (size_t i = from; i < to; i++) if (AT(f->w, i) > 0.) for (size_t j = 0; j < k; j++) {
        double deep;
        D3 way;
        if (touch(f->r, j, AT(f->x, i), &AT(f->near, i * k + j), f->r->gap, &deep, &way)) push(&AT(f->x, i), AT(f->was, i), deep, way, 1., f->r->friction);
    }
}

static double volume(D3s x, Tris tris) {
    double s = 0.;
    for (size_t t = 0; t < tris.n; t++) { Tri f = AT(tris, t); s += ddot(AT(x, f.v[0]), dcross(AT(x, f.v[1]), AT(x, f.v[2]))); }
    return s / 6.;
}

static int by_size(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }

/// Whether it is a cloth at all: every place in every list is one there is, and every number a number.
static bool sound(const ClothBody *b, const ClothRules *r) {
    if (!b->n || b->n > UINT32_MAX / 8 || b->n_tris > UINT32_MAX / 8 || b->n_ties > UINT32_MAX / 8 || r->walls > 4096) return false;
    if ((r->walls && !r->look) || !(r->rate > 0.) || !(r->rate < 1e6) || !(r->time < 1e4) || !(r->from >= 0.) || !isfinite(r->gap) || !isfinite(r->apart)) return false;
    size_t n = b->n;
    for (size_t i = 0; i < n; i++) for (int k = 0; k < 3; k++) if (!isfinite(b->at[i].c[k])) return false;
    for (size_t i = 0; i < b->n_tris; i++) for (int k = 0; k < 3; k++) if (b->tris[i].v[k] >= n) return false;
    for (size_t i = 0; i < b->n_ties; i++) if (b->ties[i].v[0] >= n || b->ties[i].v[1] >= n) return false;
    for (size_t i = 0; i < b->n_bends; i++) for (int k = 0; k < 4; k++) if (b->bends[i].v[k] >= n) return false;
    for (size_t i = 0; i < b->n_seams; i++) if (b->seams[i].v[0] >= n || b->seams[i].v[1] >= n) return false;
    for (size_t i = 0; i < b->n_tethers; i++) if (b->tethers[i].p >= n || b->tethers[i].held >= n) return false;
    return true;
}

// What was handed in, as a list that knows its length: never grown, so never taken for the call's own memory.
#define GIVEN(T, ptr, count) ((T){.p = (void *)(ptr), .n = (count), .cap = (count)})

// ---- what is near each other on the cloth laid near each other in memory: a third of the time went on waiting for it
typedef struct { uint64_t by; uint32_t i; } Sorted;
LIST(Sorted, SortedList);
static int by_place(const void *a, const void *b) { const Sorted *x = a, *y = b; return x->by != y->by ? (x->by > y->by) - (x->by < y->by) : (x->i > y->i) - (x->i < y->i); }
static uint64_t spread(uint64_t x) {
    x &= 0x1fffff;
    x = (x | x << 32) & 0x1f00000000ffff; x = (x | x << 16) & 0x1f0000ff0000ff; x = (x | x << 8) & 0x100f00f00f00f00f;
    x = (x | x << 4) & 0x10c30c30c30c30c3;
    return (x | x << 2) & 0x1249249249249249;
}
/// `own` in the order of `keys`: things of `size` bytes, whose first `points` numbers are points and are told by their new ones.
static void *resorted(Mem *m, const void *own, size_t n, size_t size, size_t points, Ids to) {
    LIST(unsigned char, Bytes);
    Bytes o = {0};
    if (!n) return NULL;
    Mem scratch;
    mem_open(&scratch);
    SortedList keys = {0};
    SIZED(&scratch, keys, n);
    for (size_t i = 0; i < n; i++) {
        const uint32_t *v = (const uint32_t *)((const unsigned char *)own + i * size);
        uint32_t least_ = UINT32_MAX;
        for (size_t k = 0; k < points; k++) if (AT(to, v[k]) < least_) least_ = AT(to, v[k]);
        AT(keys, i) = (Sorted){least_, (uint32_t)i};
    }
    qsort(keys.p, n, sizeof *keys.p, by_place);
    SIZED(m, o, n * size);
    for (size_t i = 0; i < n; i++) {
        unsigned char *at = &AT(o, i * size);
        memcpy(at, (const unsigned char *)own + AT(keys, i).i * size, size);
        for (size_t k = 0; k < points; k++) ((uint32_t *)at)[k] = AT(to, ((uint32_t *)at)[k]);
    }
    mem_close(&scratch);
    return o.p;
}
/// The cloth with its points in the order they lie in space; `was`: which one each was.
static ClothBody sorted(Mem *m, const ClothBody *b, Ids *was) {
    Ids to = {0};
    SortedList keys = {0};
    D3 lo = b->at[0];
    for (size_t i = 0; i < b->n; i++) for (int k = 0; k < 3; k++) lo.c[k] = least(lo.c[k], b->at[i].c[k]);
    SIZED(m, keys, b->n);
    SIZED(m, to, b->n);
    SIZED(m, *was, b->n);
    const double cell = b->step > 1e-4 ? b->step : 1e-4;
    for (size_t i = 0; i < b->n; i++) {
        uint64_t by = 0;
        for (int k = 0; k < 3; k++) by |= spread((uint64_t)within((b->at[i].c[k] - lo.c[k]) / cell, 0., 2097151.)) << k;
        AT(keys, i) = (Sorted){by, (uint32_t)i};
    }
    qsort(keys.p, b->n, sizeof *keys.p, by_place);
    ClothBody o = *b;
    D3s at = {0}, pull = {0};
    Reals mass = {0};
    Flags held = {0};
    SIZED(m, at, b->n);
    SIZED(m, mass, b->n);
    SIZED(m, held, b->n);
    if (b->n_pull) SIZED(m, pull, b->n);
    for (size_t i = 0; i < b->n; i++) {
        const uint32_t v = AT(keys, i).i;
        AT(*was, i) = v;
        AT(to, v) = (uint32_t)i;
        AT(at, i) = b->at[v]; AT(mass, i) = b->mass[v]; AT(held, i) = b->held[v];
        if (b->n_pull) AT(pull, i) = v < b->n_pull ? b->pull[v] : d3(0., 0., -1.);
    }
    o.at = at.p; o.mass = mass.p; o.held = held.p; o.pull = pull.p; o.n_pull = pull.n;
    o.tris = resorted(m, b->tris, b->n_tris, sizeof(Tri), 3, to);
    o.ties = resorted(m, b->ties, b->n_ties, sizeof(Tie), 2, to);
    o.bends = resorted(m, b->bends, b->n_bends, sizeof(Bend), 4, to);
    o.seams = resorted(m, b->seams, b->n_seams, sizeof(Edge), 2, to);
    o.tethers = resorted(m, b->tethers, b->n_tethers, sizeof(Tether), 2, to);
    return o;
}

/// What fills it pushes out: evenly, or as what flows does, by how deep under its level a place is. The level goes to where there is as much below it
/// as there is of the filling; over the top of a full one it stands higher still, and all of it is under pressure.
static void filled(const ClothBody *b, Tris tris, D3s x, D3s v, Reals w, double dt, double grown, double *level) {
    double lo = MOST_OF_ALL, hi = -MOST_OF_ALL, wide_[2][2] = {{MOST_OF_ALL, -MOST_OF_ALL}, {MOST_OF_ALL, -MOST_OF_ALL}}, below = 0., across = 0.;
    const bool flows = b->sink > 0. && b->filled > 0.;
    if (flows) for (size_t i = 0; i < x.n; i++) {
        const double *c = AT(x, i).c;
        lo = least(lo, c[2]); hi = most(hi, c[2]);
        for (int k = 0; k < 2; k++) { SPOT(wide_, k)[0] = least(SPOT(wide_, k)[0], c[k]); SPOT(wide_, k)[1] = most(SPOT(wide_, k)[1], c[k]); }
    }
    if (flows && !(*level > -MOST_OF_ALL)) *level = hi;
    for (size_t i = 0; i < tris.n; i++) {
        const Tri q = AT(tris, i);
        const D3 two = dcross(dsub(AT(x, q.v[1]), AT(x, q.v[0])), dsub(AT(x, q.v[2]), AT(x, q.v[0])));
        double by = b->press;
        if (flows) {
            // Its depth, over the part of it that is under.
            double d[3], sum = 0., out = 0.;
            int over = 0, one = 0;
            for (int k = 0; k < 3; k++) { SPOT(d, k) = *level - AT(x, SPOT(q.v, k)).c[2]; sum += SPOT(d, k); over += SPOT(d, k) <= 0.; }
            if (over < 3) {
                if (over == 1 || over == 2) {
                    for (int k = 0; k < 3; k++) if ((SPOT(d, k) <= 0.) == (over == 1)) one = k;
                    const double a = fabs(SPOT(d, one)), c = fabs(SPOT(d, (one + 1) % 3)), e = fabs(SPOT(d, (one + 2) % 3)), part = a * a / most((a + c) * (a + e), 1e-30);
                    // How deep the corner that is alone on its side goes on the whole.
                    out = a / 3. * part;
                    if (over == 1) { out += sum / 3.; across -= two.c[2] * 0.5 * (1. - part); } else across -= two.c[2] * 0.5 * part;
                } else { out = sum / 3.; across -= two.c[2] * 0.5; }
                below -= two.c[2] * 0.5 * out;
                by += b->sink * out;
            }
        }
        if (by == 0.) continue;
        // Grain leans on what is beside it with half of what it does on what is under it: it stands in a heap, and does not run as water would.
        const D3 on = flows ? d3(two.c[0] * LEANS, two.c[1] * LEANS, two.c[2]) : two;
        for (int k = 0; k < 3; k++) { const uint32_t p = SPOT(q.v, k); AT(v, p) = dadd(AT(v, p), dmul(on, by * grown * AT(w, p) * dt / 6.)); }
    }
    if (flows) {
        const double all = (SPOT(wide_, 0)[1] - SPOT(wide_, 0)[0]) * (SPOT(wide_, 1)[1] - SPOT(wide_, 1)[0]), high = most(hi - lo, 1e-6);
        // It holds together: what would move it less than that leaves it where it is.
        for (size_t i = 0; i < x.n; i++) if (AT(w, i) > 0. && AT(x, i).c[2] < *level) { const double l = dlen(AT(v, i)); if (l > 0.) AT(v, i) = dmul(AT(v, i), most(1. - HOLDS * dt / l, 0.)); }
        *level = within(*level + within((b->filled - below) / most(across, all * 0.25 + 1e-12), -high, high) * least(dt / 0.04, 1.), lo, hi + 2. * high);
    }
}

ClothFell cloth_fall(const ClothBody *given, const ClothRules *r) {
    ClothFell out = {0};
    if (!sound(given, r)) { out.what = NOT_CLOTH; return out; }
    Mem mem;
    mem_open(&mem);
    Ids own_ = {0};
    const ClothBody near_ = sorted(&mem, given, &own_), *b = &near_;
    size_t n = b->n, k = r->walls;
    // What it touches is asked a thousand times a second, and of one that only settles half as often; its threads want more, and are eight times cheaper.
    const size_t turns = (size_t)within(floor(r->rate / (r->from > 0. ? 500. : 1000.) + 0.5), 1., 8.);
    const double rate = r->rate / (double)turns, dt = 1. / rate;
    Tris tris = GIVEN(Tris, b->tris, b->n_tris);
    Ties ties = GIVEN(Ties, b->ties, b->n_ties);
    Edges seams = GIVEN(Edges, b->seams, b->n_seams);
    Tethers tethers = GIVEN(Tethers, b->tethers, b->n_tethers);
    D3s x = GIVEN(D3s, b->at, n), pull = GIVEN(D3s, b->pull, b->n_pull), v = {0}, was = {0}, marked = {0}, g = {0};
    Reals w = {0}, speeds = {0};
    SIZED(&mem, w, n);
    for (size_t i = 0; i < n; i++) AT(w, i) = b->held[i] ? 0. : 1. / b->mass[i];
    SIZED(&mem, v, n);
    SIZED(&mem, was, n);
    SIZED(&mem, marked, n);
    SIZED(&mem, speeds, n);
    memcpy(marked.p, x.p, n * sizeof(D3));
    ClothPull *held = cloth_pull_new(&mem, b, w, pull, r->gravity, dt / (double)turns, turns);
    Fall f = {.r = r, .x = x, .was = was, .w = w, .ties = ties};
    SIZED(&mem, f.near, n * k);
    SIZED(&mem, f.mid, ties.n * k * 3);
    FILL(f.near, ((Near){.good = -1., .far = FAR}));
    FILL(f.mid, ((Near){.good = -1., .far = FAR}));
    if (k) SIZED(&mem, f.hits, ties.n);
    Apart *own = r->apart > 0. ? apart_new(&mem, n, tris, seams, r->apart, b->step, r->threads) : NULL;
    double fastest = 0.45 * least(r->gap, r->apart > 0. ? r->apart : r->gap) / dt;
    size_t per = place(ceil(rate / 30.)), steps = place(ceil((r->time - r->from) * rate));
    size_t still = r->from > 0. ? place(0.02 * rate) : 0;
    double air_from = b->blown ? volume(x, tris) : 0.;
    const size_t rubbed = turns >= 3 ? 1 : 3 / turns;
    int calm = 0;
    double level = -MOST_OF_ALL;
    for (size_t step = 0; step < steps; step++) {
        if (!r->go_on(r->of)) { out.what = STOPPED; break; }
        double t = r->from + (double)step * dt;
        double late = within(r->from > 0. ? (t - r->from) / 0.4 : (t / r->time - 0.5) / 0.4, 0., 1.);
        double slow = exp(-(r->air + 7. * late) * dt / (double)turns);
        // ---- on its way
        if ((r->wind.c[0] != 0. || r->wind.c[1] != 0. || r->wind.c[2] != 0.) && step % 4 == 0) {
            double gust = least(t, 1.) * (1. + 0.35 * sin(t * 2.3) + 0.2 * sin(t * 5.1 + 1.));
            for (size_t i = 0; i < tris.n; i++) {
                Tri q = AT(tris, i);
                D3 area2 = dcross(dsub(AT(x, q.v[1]), AT(x, q.v[0])), dsub(AT(x, q.v[2]), AT(x, q.v[0])));
                double l = dlen(area2);
                if (l < 1e-14) continue;
                D3 up = dmul(area2, 1. / l);
                D3 blow = dsub(dmul(r->wind, gust), dmul(dadd(dadd(AT(v, q.v[0]), AT(v, q.v[1])), AT(v, q.v[2])), 1. / 3.));
                double at = ddot(blow, up);
                D3 by = dmul(up, 0.6 * 1.2 * at * fabs(at) * l * 0.5 / 3. * dt * 4.);
                for (int j = 0; j < 3; j++) AT(v, q.v[j]) = dadd(AT(v, q.v[j]), dmul(by, AT(w, q.v[j])));
            }
        }
        if (b->press != 0. || b->sink > 0.) filled(b, tris, x, v, w, dt, r->from > 0. ? 1. : least(t / 0.3, 1.), &level);
        // ---- lengths and bends
        memcpy(was.p, x.p, n * sizeof(D3));
        cloth_pulled(held, x, v, slow, fastest);
        for (size_t i = 0; i < tethers.n; i++) {
            Tether q = AT(tethers, i);
            D3 d = dsub(AT(x, q.p), AT(x, q.held));
            double l = dlen(d);
            if (l > q.far) AT(x, q.p) = dadd(AT(x, q.held), dmul(d, q.far / l));
        }
        // ---- seams drawn together over the first half second
        for (size_t i = 0; i < seams.n; i++) {
            Edge s = AT(seams, i);
            double sum = AT(w, s.v[0]) + AT(w, s.v[1]);
            D3 d = dsub(AT(x, s.v[0]), AT(x, s.v[1]));
            double l = dlen(d);
            if (sum == 0. || l < 1e-9) continue;
            double by = least(l, 1.5 * dt) / l / sum;
            AT(x, s.v[0]) = dsub(AT(x, s.v[0]), dmul(d, by * AT(w, s.v[0])));
            AT(x, s.v[1]) = dadd(AT(x, s.v[1]), dmul(d, by * AT(w, s.v[1])));
        }
        // ---- air
        if (b->blown) {
            double c = volume(x, tris) - (air_from + (b->air - air_from) * least(t / 0.4, 1.)), s = 0.;
            SIZED(&mem, g, n);
            FILL(g, d3(0., 0., 0.));
            for (size_t i = 0; i < tris.n; i++) {
                Tri q = AT(tris, i);
                for (int j = 0; j < 3; j++) AT(g, q.v[j]) = dadd(AT(g, q.v[j]), dmul(dcross(AT(x, q.v[(j + 1) % 3]), AT(x, q.v[(j + 2) % 3])), 1. / 6.));
            }
            for (size_t i = 0; i < n; i++) s += ddot(AT(g, i), AT(g, i)) * AT(w, i);
            double by = most(-0.1 * c / most(s, 1e-30), 0.);
            for (size_t i = 0; i < n; i++) AT(x, i) = dadd(AT(x, i), dmul(AT(g, i), by * AT(w, i)));
        }
        // ---- the cloth on itself
        if (own) {
            if (!apart_start(own, was)) { out.what = BURST; out.t = t; break; }
            apart_push(own, was, x, w, 0.3);
        }
        // ---- on what it lies on, last, so nothing pushes it back in
        if (k) {
            f.step = step;
            share(ties.n, MANY_TIES, r->threads, ties_on_walls, &f);
            for (size_t i = 0; i < ties.n; i++) for (int s = 0; s < 3; s++) {
                const Hit *h = &AT(f.hits, i).at[s];
                if (!h->is) continue;
                for (int e = 0; e < 2; e++) {
                    uint32_t p = AT(ties, i).v[e];
                    double part = e ? SHARES[s] : 1. - SHARES[s];
                    if (AT(w, p) > 0.) push(&AT(x, p), AT(was, p), h->deep, h->way, 0.35 * part / (part * part + (1. - part) * (1. - part)), r->friction);
                }
            }
            share(n, MANY_POINTS, r->threads, points_on_walls, &f);
        }
        if (r->floored) for (size_t i = 0; i < n; i++) {
            double deep = r->floor + r->gap - AT(x, i).c[2];
            if (deep > 0. && AT(w, i) > 0.) push(&AT(x, i), AT(was, i), deep, d3(0., 0., 1.), 1., r->friction);
        }
        // ---- and no further than until it touches itself
        if (own) apart_stop(own, was, x);
        // ---- how fast that was
        for (size_t i = 0; i < n; i++) AT(v, i) = step < still ? d3(0., 0., 0.) : dmul(dsub(AT(x, i), AT(was, i)), 1. / dt);
        // Small shivers die out: ends of a thread come to move alike.
        if (step % rubbed == 0) for (size_t i = 0; i < ties.n; i++) {
            const uint32_t *q = AT(ties, i).v;
            double wa = AT(w, q[0]), wc = AT(w, q[1]), s = wa + wc;
            if (!(s > 0.)) continue;
            D3 *a = &AT(v, q[0]), *c = &AT(v, q[1]), d = dmul(dsub(*a, *c), (0.04 + 0.1 * late) / s);
            *a = dsub(*a, dmul(d, wa));
            *c = dadd(*c, dmul(d, wc));
        }
        // ---- thirty times a second: is it whole, is it still
        if ((step + 1) % per) continue;
        double over = (double)per * dt, sum = 0.;
        bool whole = true;
        for (size_t i = 0; i < n; i++) { double s = dlen(dsub(AT(x, i), AT(marked, i))) / over; AT(speeds, i) = s; whole &= isfinite(s) != 0; }
        memcpy(marked.p, x.p, n * sizeof(D3));
        if (r->every && (step + 1) % (per * r->every) == 0) {
            for (size_t i = 0; i < n; i++) given->at[AT(own_, i)] = AT(x, i);
            r->mark(r->of, given->at, n);
        }
        if (!whole) { out.what = BURST; out.t = t; break; }
        double by = -1.;
        uint32_t torn = 0;
        for (size_t i = 0; i < ties.n; i++) {
            const Tie *q = &AT(ties, i);
            if (b->held[q->v[0]] && b->held[q->v[1]]) continue;
            double s = dlen(dsub(AT(x, q->v[0]), AT(x, q->v[1]))) / most(q->rest, b->step * 0.4);
            if (s >= by) { by = s; torn = q->v[0]; }
        }
        if (by > 4. && !seams.n) { out.what = TORN; out.t = t; out.by = by; out.where = AT(x, torn); break; }
        qsort(speeds.p, n, sizeof(double), by_size);
        for (size_t i = 0; i < n; i++) sum += AT(speeds, i);
        out.seconds = t + dt; out.steps = step + 1;
        out.speed[0] = sum / (double)n; out.speed[1] = AT(speeds, (n - 1) * 99 / 100);
        calm = out.speed[0] < 0.004 * r->easy && out.speed[1] < 0.015 * r->easy ? calm + 1 : 0;
        if (calm >= (r->easy > 1. ? 3 : 6) && t > 0.7) break;
    }
    for (size_t i = 0; i < n; i++) given->at[AT(own_, i)] = AT(x, i);
    mem_close(&mem);
    return out;
}
