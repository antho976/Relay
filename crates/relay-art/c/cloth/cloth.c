// The cloth solver: src/cloth/solve.rs in C, where it is told why each step is done so.
#include <stdlib.h>
#include <string.h>
#include "cloth/cloth.h"

static const double NEAR = 0.0012;   // how far a point near a wall moves before it asks again
static const float FAR = 0.25f;      // past this nothing is looked for

/// What a point knows of a wall.
typedef struct { V at; double good; V q, n; float far; bool plane; } Near;
typedef struct { double deep; V way; bool is; } Hit;
typedef struct { Hit at[3]; } Hits;
LIST(Near, Nears);
LIST(Hits, AllHits);
LIST(Tie, Ties);
LIST(Bend, Bends);
LIST(Tether, Tethers);

typedef struct {
    const ClothRules *r;
    Points x, was;
    Reals w;
    Nears near, mid;
    AllHits hits;
    Ties ties;
    size_t step;
} Fall;

static bool touch(const ClothRules *r, size_t wall, V p, Near *near, double gap, double *deep, V *way) {
    V m = sub(p, near->at);
    if (dot(m, m) > near->good * near->good || near->good < 0.) {
        float far = FAR;
        if (!(near->good < 0.)) { far = near->far + (float)len(m) * 1.001f + 1e-5f; if (!(far < FAR)) far = FAR; }
        double d;
        V q, n;
        if (!r->look(r->of, wall, &p, far, &d, &q, &n)) *near = (Near){.at = p, .good = (double)FAR - gap - NEAR, .far = FAR};
        else if (d > gap + 2. * NEAR) *near = (Near){.at = p, .good = d - gap - NEAR, .far = (float)d};
        else *near = (Near){.at = p, .good = NEAR, .plane = true, .q = q, .n = n, .far = (float)fabs(d)};
    }
    if (!near->plane) return false;
    *deep = gap - dot(sub(p, near->q), near->n);
    *way = near->n;
    return *deep > 0.;
}

static void push(V *p, V before, double deep, V n, double share, double friction) {
    *p = add(*p, mul(n, deep * share));
    // What rubs holds back as much of the slide as the push is hard.
    V d = sub(*p, before), slide = sub(d, mul(n, dot(d, n)));
    double l = len(slide);
    if (l > 1e-12) *p = sub(*p, mul(slide, least(friction * deep / l, 1.) * share));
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
            int many = a->plane && b->plane && dot(a->n, b->n) < 0.8 ? 3 : 1;
            for (int s = 0; s < many; s++) {
                V m = add(mul(AT(f->x, v[0]), 1. - SHARES[s]), mul(AT(f->x, v[1]), SHARES[s])), way;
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
        V way;
        if (touch(f->r, j, AT(f->x, i), &AT(f->near, i * k + j), f->r->gap, &deep, &way)) push(&AT(f->x, i), AT(f->was, i), deep, way, 1., f->r->friction);
    }
}

/// Puts things in groups of which no two touch one point, in the order they came: `v` of each is its first field.
static void grouped(Mem *mem, void *all, size_t n, size_t size, size_t points, size_t cloth) {
    LIST(uint64_t, Masks);
    LIST(unsigned char, Bytes);
    Masks used = {0};
    Bytes copy = {0};
    Flags group = {0};
    SIZED(mem, used, cloth);
    SIZED(mem, group, n);
    size_t count[65] = {0};
    for (size_t i = 0; i < n; i++) {
        const uint32_t *v = (const uint32_t *)((unsigned char *)all + i * size);
        uint64_t taken = 0;
        for (size_t k = 0; k < points; k++) taken |= AT(used, v[k]);
        int g = ~taken ? __builtin_ctzll(~taken) : 63;
        if (g > 63) g = 63;
        for (size_t k = 0; k < points; k++) AT(used, v[k]) |= (uint64_t)1 << g;
        AT(group, i) = (uint8_t)g;
        count[g + 1]++;
    }
    if (!n) return;
    for (int g = 1; g < 65; g++) count[g] += count[g - 1];
    SIZED(mem, copy, n * size);
    memcpy(copy.p, all, n * size);
    for (size_t i = 0; i < n; i++) memcpy((unsigned char *)all + count[AT(group, i)]++ * size, &AT(copy, i * size), size);
}

static double volume(Points x, Tris tris) {
    double s = 0.;
    for (size_t t = 0; t < tris.n; t++) { Tri f = AT(tris, t); s += dot(AT(x, f.v[0]), cross(AT(x, f.v[1]), AT(x, f.v[2]))); }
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

ClothFell cloth_fall(const ClothBody *b, const ClothRules *r) {
    ClothFell out = {0};
    if (!sound(b, r)) { out.what = NOT_CLOTH; return out; }
    Mem mem;
    mem_open(&mem);
    size_t n = b->n, k = r->walls;
    double dt = 1. / r->rate;
    grouped(&mem, b->ties, b->n_ties, sizeof(Tie), 2, n);
    grouped(&mem, b->bends, b->n_bends, sizeof(Bend), 4, n);
    Tris tris = GIVEN(Tris, b->tris, b->n_tris);
    Ties ties = GIVEN(Ties, b->ties, b->n_ties);
    Bends bends = GIVEN(Bends, b->bends, b->n_bends);
    Edges seams = GIVEN(Edges, b->seams, b->n_seams);
    Tethers tethers = GIVEN(Tethers, b->tethers, b->n_tethers);
    Points x = GIVEN(Points, b->at, n), pull = GIVEN(Points, b->pull, b->n_pull), v = {0}, was = {0}, marked = {0}, g = {0};
    Reals w = {0}, tie_a = {0}, bend_a = {0}, bend_w = {0}, speeds = {0};
    SIZED(&mem, w, n);
    for (size_t i = 0; i < n; i++) AT(w, i) = b->held[i] ? 0. : 1. / b->mass[i];
    SIZED(&mem, v, n);
    SIZED(&mem, was, n);
    SIZED(&mem, marked, n);
    SIZED(&mem, speeds, n);
    memcpy(marked.p, x.p, n * sizeof(V));
    SIZED(&mem, tie_a, ties.n);
    for (size_t i = 0; i < ties.n; i++) AT(tie_a, i) = 1. / (AT(ties, i).k * dt * dt);
    SIZED(&mem, bend_a, bends.n);
    SIZED(&mem, bend_w, bends.n);
    for (size_t i = 0; i < bends.n; i++) {
        Bend e = AT(bends, i);
        AT(bend_a, i) = 1. / (e.k * dt * dt);
        double s = 0.;
        for (int j = 0; j < 4; j++) s += e.w[j] * e.w[j] * AT(w, e.v[j]);
        AT(bend_w, i) = s;
    }
    Fall f = {.r = r, .x = x, .was = was, .w = w, .ties = ties};
    SIZED(&mem, f.near, n * k);
    SIZED(&mem, f.mid, ties.n * k * 3);
    FILL(f.near, ((Near){.good = -1., .far = FAR}));
    FILL(f.mid, ((Near){.good = -1., .far = FAR}));
    if (k) SIZED(&mem, f.hits, ties.n);
    Apart *own = r->apart > 0. ? apart_new(&mem, n, tris, seams, r->apart, b->step, r->threads) : NULL;
    double fastest = 0.45 * least(r->gap, r->apart > 0. ? r->apart : r->gap) / dt;
    size_t per = place(ceil(r->rate / 30.)), steps = place(ceil((r->time - r->from) * r->rate));
    size_t still = r->from > 0. ? place(0.02 * r->rate) : 0;
    double air_from = b->blown ? volume(x, tris) : 0.;
    int calm = 0;
    for (size_t step = 0; step < steps; step++) {
        if (!r->go_on(r->of)) { out.what = STOPPED; break; }
        double t = r->from + (double)step * dt;
        double late = within(r->from > 0. ? (t - r->from) / 0.6 : (t / r->time - 0.5) / 0.4, 0., 1.);
        double slow = exp(-(r->air + 7. * late) * dt);
        // ---- on its way
        if ((r->wind.c[0] != 0. || r->wind.c[1] != 0. || r->wind.c[2] != 0.) && step % 4 == 0) {
            double gust = least(t, 1.) * (1. + 0.35 * sin(t * 2.3) + 0.2 * sin(t * 5.1 + 1.));
            for (size_t i = 0; i < tris.n; i++) {
                Tri q = AT(tris, i);
                V area2 = cross(sub(AT(x, q.v[1]), AT(x, q.v[0])), sub(AT(x, q.v[2]), AT(x, q.v[0])));
                double l = len(area2);
                if (l < 1e-14) continue;
                V up = mul(area2, 1. / l);
                V blow = sub(mul(r->wind, gust), mul(add(add(AT(v, q.v[0]), AT(v, q.v[1])), AT(v, q.v[2])), 1. / 3.));
                double at = dot(blow, up);
                V by = mul(up, 0.6 * 1.2 * at * fabs(at) * l * 0.5 / 3. * dt * 4.);
                for (int j = 0; j < 3; j++) AT(v, q.v[j]) = add(AT(v, q.v[j]), mul(by, AT(w, q.v[j])));
            }
        }
        for (size_t i = 0; i < n; i++) {
            AT(was, i) = AT(x, i);
            if (AT(w, i) == 0.) continue;
            if (i < pull.n) AT(v, i) = add(AT(v, i), mul(AT(pull, i), r->gravity * dt)); else AT(v, i).c[2] -= r->gravity * dt;
            V m = mul(AT(v, i), slow);
            double l = len(m);
            if (l > fastest) m = mul(m, fastest / l);
            AT(x, i) = add(AT(x, i), mul(m, dt));
        }
        // ---- lengths and bends
        for (size_t i = 0; i < ties.n; i++) {
            const Tie *q = &AT(ties, i);
            V *a = &AT(x, q->v[0]), *c = &AT(x, q->v[1]);
            double wa = AT(w, q->v[0]), wc = AT(w, q->v[1]), s = wa + wc;
            V d = sub(*a, *c);
            double l = len(d);
            if (s == 0. || l < 1e-12) continue;
            V by = mul(d, (q->rest - l) / ((s + AT(tie_a, i)) * l));
            *a = add(*a, mul(by, wa));
            *c = sub(*c, mul(by, wc));
        }
        for (size_t i = 0; i < bends.n; i++) {
            const Bend *e = &AT(bends, i);
            double s = AT(bend_w, i);
            if (s == 0.) continue;
            V c = vec(0., 0., 0.);
            for (int j = 0; j < 4; j++) c = add(c, mul(AT(x, e->v[j]), e->w[j]));
            V by = mul(c, -1. / (s + AT(bend_a, i)));
            for (int j = 0; j < 4; j++) AT(x, e->v[j]) = add(AT(x, e->v[j]), mul(by, e->w[j] * AT(w, e->v[j])));
        }
        for (size_t i = 0; i < tethers.n; i++) {
            Tether q = AT(tethers, i);
            V d = sub(AT(x, q.p), AT(x, q.held));
            double l = len(d);
            if (l > q.far) AT(x, q.p) = add(AT(x, q.held), mul(d, q.far / l));
        }
        // ---- seams drawn together over the first half second
        for (size_t i = 0; i < seams.n; i++) {
            Edge s = AT(seams, i);
            double sum = AT(w, s.v[0]) + AT(w, s.v[1]);
            V d = sub(AT(x, s.v[0]), AT(x, s.v[1]));
            double l = len(d);
            if (sum == 0. || l < 1e-9) continue;
            double by = least(l, 1.5 * dt) / l / sum;
            AT(x, s.v[0]) = sub(AT(x, s.v[0]), mul(d, by * AT(w, s.v[0])));
            AT(x, s.v[1]) = add(AT(x, s.v[1]), mul(d, by * AT(w, s.v[1])));
        }
        // ---- air
        if (b->blown) {
            double c = volume(x, tris) - (air_from + (b->air - air_from) * least(t / 0.4, 1.)), s = 0.;
            SIZED(&mem, g, n);
            FILL(g, vec(0., 0., 0.));
            for (size_t i = 0; i < tris.n; i++) {
                Tri q = AT(tris, i);
                for (int j = 0; j < 3; j++) AT(g, q.v[j]) = add(AT(g, q.v[j]), mul(cross(AT(x, q.v[(j + 1) % 3]), AT(x, q.v[(j + 2) % 3])), 1. / 6.));
            }
            for (size_t i = 0; i < n; i++) s += dot(AT(g, i), AT(g, i)) * AT(w, i);
            double by = most(-0.1 * c / most(s, 1e-30), 0.);
            for (size_t i = 0; i < n; i++) AT(x, i) = add(AT(x, i), mul(AT(g, i), by * AT(w, i)));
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
            if (deep > 0. && AT(w, i) > 0.) push(&AT(x, i), AT(was, i), deep, vec(0., 0., 1.), 1., r->friction);
        }
        // ---- and no further than until it touches itself
        if (own) apart_stop(own, was, x);
        // ---- how fast that was
        for (size_t i = 0; i < n; i++) AT(v, i) = step < still ? vec(0., 0., 0.) : mul(sub(AT(x, i), AT(was, i)), 1. / dt);
        // Small shivers die out: ends of a thread come to move alike.
        if (step % 3 == 0) for (size_t i = 0; i < ties.n; i++) {
            const uint32_t *q = AT(ties, i).v;
            double wa = AT(w, q[0]), wc = AT(w, q[1]), s = wa + wc;
            if (!(s > 0.)) continue;
            V *a = &AT(v, q[0]), *c = &AT(v, q[1]), d = mul(sub(*a, *c), (0.04 + 0.1 * late) / s);
            *a = sub(*a, mul(d, wa));
            *c = add(*c, mul(d, wc));
        }
        // ---- thirty times a second: is it whole, is it still
        if ((step + 1) % per) continue;
        double over = (double)per * dt, sum = 0.;
        bool whole = true;
        for (size_t i = 0; i < n; i++) { double s = len(sub(AT(x, i), AT(marked, i))) / over; AT(speeds, i) = s; whole &= isfinite(s) != 0; }
        memcpy(marked.p, x.p, n * sizeof(V));
        if (r->every && (step + 1) % (per * r->every) == 0) r->mark(r->of, x.p, n);
        if (!whole) { out.what = BURST; out.t = t; break; }
        double by = -1.;
        uint32_t torn = 0;
        for (size_t i = 0; i < ties.n; i++) {
            const Tie *q = &AT(ties, i);
            if (b->held[q->v[0]] && b->held[q->v[1]]) continue;
            double s = len(sub(AT(x, q->v[0]), AT(x, q->v[1]))) / most(q->rest, b->step * 0.4);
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
    mem_close(&mem);
    return out;
}
