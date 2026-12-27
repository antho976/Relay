// The layers of a cloth that has fallen, each on the side of the others it came to lie on, for whoever moves it a little after: `Close` and
// `Layers` of src/cloth/solve.rs in C.
#include <stdlib.h>
#include "cloth/in.h"
#include "base/sort.h"

/// A point and a triangle of the cloth near each other, and the side the point is on.
typedef struct { uint32_t v, t; float side; } Beside;
LIST(Beside, Besides);

struct ClothLayers {
    Mem *mem;
    Tris tris;
    double apart, reach, cell, most;                  // most: how far a point may move before it is looked at again
    D3s at;                                           // where each point was when it last was
    Ids round, round_at;                              // the points next to each triangle in the cloth: bending keeps those apart
    Besides pairs, next;                              // by triangle, then by point
    Ids from;
    Flags moved;
    Ids places, start, put, held, hot;
    V3s near;
};

static int by_id(const void *a, const void *b) { uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b; return (x > y) - (x < y); }

/// Told on one thread: what it gives is the same on many, and it is asked for once in a while only.
static void keep_up(ClothLayers *c, D3s at) {
    Mem *m = c->mem;
    size_t n = at.n;
    bool first = !c->at.n, any = first;
    for (size_t v = 0; v < n && !any; v++) { D3 d = dsub(AT(at, v), AT(c->at, v)); any = !(ddot(d, d) <= c->most * c->most); }
    if (!any || !n) return;
    // Those that soon will have too, so it is not done again at the next step.
    SIZED(m, c->moved, n);
    for (size_t v = 0; v < n; v++) { D3 d = first ? d3(0., 0., 0.) : dsub(AT(at, v), AT(c->at, v)); AT(c->moved, v) = first || ddot(d, d) > c->most * c->most * 0.16; }
    if (first) { SIZED(m, c->at, n); copy(c->at.p, at.p, n * sizeof *at.p); }
    D3 lo = d3(MOST, MOST, MOST), hi = d3(-MOST, -MOST, -MOST);
    for (size_t v = 0; v < n; v++) { lo = dleast(lo, AT(at, v)); hi = dmost(hi, AT(at, v)); }
    // Cells side by side, no more of them than some for each point however far apart the points are.
    double all = 1.;
    for (int k = 0; k < 3; k++) all *= hi.c[k] - lo.c[k] + c->cell;
    double cell = most(c->cell, cbrt(all / ((double)n * 24. + 4096.)));
    size_t size[3], cells = 1;
    for (int k = 0; k < 3; k++) {
        size[k] = place((hi.c[k] - lo.c[k]) / cell) + 1;
        if (__builtin_mul_overflow(cells, size[k], &cells) || cells > 1u << 30) give_up("cloth too far apart to be looked at");
    }
#define CELL(x, k) ({ size_t g_ = place(most((x) - lo.c[k], 0.) / cell); g_ < size[k] ? g_ : size[k] - 1; })
    SIZED(m, c->start, cells + 1);
    FILL(c->start, 0);
    SIZED(m, c->places, n);
    for (size_t v = 0; v < n; v++) {
        D3 p = AT(at, v);
        size_t x = CELL(p.c[0], 0), y = CELL(p.c[1], 1), z = CELL(p.c[2], 2), key = (x * size[1] + y) * size[2] + z;
        AT(c->places, v) = (uint32_t)key;
        AT(c->start, key + 1)++;
    }
    for (size_t i = 1; i <= cells; i++) AT(c->start, i) += AT(c->start, i - 1);
    SIZED(m, c->put, cells + 1);
    copy(c->put.p, c->start.p, (cells + 1) * sizeof *c->put.p);
    // In the order of their cells: those one above another lie in one run.
    SIZED(m, c->held, n);
    SIZED(m, c->near, n);
    for (size_t v = 0; v < n; v++) {
        uint32_t i = AT(c->put, AT(c->places, v))++;
        AT(c->held, i) = (uint32_t)v;
        AT(c->near, i) = narrow(dsub(AT(at, v), lo));
    }
    // How many of those before each have moved.
    SIZED(m, c->hot, n + 1);
    AT(c->hot, 0) = 0;
    for (size_t i = 0; i < n; i++) AT(c->hot, i + 1) = AT(c->hot, i) + AT(c->moved, AT(c->held, i));
    c->next.n = 0;
    Mem own;
    mem_open(&own);
    Ids found = {0};
    uint32_t begun = 0;                               // where this triangle's were
    for (size_t t = 0; t < c->tris.n; t++) {
        Tri f = AT(c->tris, t);
        D3 p[3] = {AT(at, f.v[0]), AT(at, f.v[1]), AT(at, f.v[2])};
        size_t l[3], h[3];
        for (int k = 0; k < 3; k++) {
            double a = least(least(p[0].c[k], p[1].c[k]), p[2].c[k]) - c->reach, b = most(most(p[0].c[k], p[1].c[k]), p[2].c[k]) + c->reach;
            l[k] = CELL(a, k);
            h[k] = CELL(b, k);
        }
        uint32_t from = begun, to = AT(c->from, t + 1);
        begun = to;
        bool still = !AT(c->moved, f.v[0]) && !AT(c->moved, f.v[1]) && !AT(c->moved, f.v[2]);
        for (size_t x = l[0]; x <= h[0] && still; x++) for (size_t y = l[1]; y <= h[1] && still; y++) {
            size_t row = (x * size[1] + y) * size[2];
            still = AT(c->hot, AT(c->start, row + l[2])) == AT(c->hot, AT(c->start, row + h[2] + 1));
        }
        if (still) {
            for (uint32_t i = from; i < to; i++) PUSH(m, c->next, AT(c->pairs, i));
            AT(c->from, t + 1) = (uint32_t)c->next.n;
            continue;
        }
        found.n = 0;
        // Most are neither in the ball round it nor in the slab along it.
        D3 mid = dmul(dadd(dadd(p[0], p[1]), p[2]), 1. / 3.), across = dcross(dsub(p[1], p[0]), dsub(p[2], p[0]));
        double far = 0.;
        for (int k = 0; k < 3; k++) far = most(far, dlen(dsub(p[k], mid)));
        far += c->reach;
        V3 o = narrow(dsub(mid, lo)), up = narrow(dunit(across));
        float ball = (float)(far * far) * 1.0001f, slab = (float)c->reach * 1.0001f;
        uint32_t r0 = AT(c->round_at, t), r1 = AT(c->round_at, t + 1);
        for (size_t x = l[0]; x <= h[0]; x++) for (size_t y = l[1]; y <= h[1]; y++) {
            size_t row = (x * size[1] + y) * size[2];
            for (uint32_t i = AT(c->start, row + l[2]), j = AT(c->start, row + h[2] + 1); i < j; i++) {
                V3 q = sub(AT(c->near, i), o);
                if (!(q.c[0] * q.c[0] + q.c[1] * q.c[1] + q.c[2] * q.c[2] <= ball) || !(fabsf(q.c[0] * up.c[0] + q.c[1] * up.c[1] + q.c[2] * up.c[2]) <= slab)) continue;
                uint32_t v = AT(c->held, i);
                bool next = false;
                for (uint32_t r = r0; r < r1 && !next; r++) next = AT(c->round, r) == v;
                if (!next) PUSH(&own, found, v);
            }
        }
        if (found.n > 1) qsort(found.p, found.n, sizeof *found.p, by_id);
        // What was known of those found before is kept.
        uint32_t old = from;
        for (size_t i = 0; i < found.n; i++) {
            uint32_t v = AT(found, i);
            while (old < to && AT(c->pairs, old).v < v) old++;
            if (old < to && AT(c->pairs, old).v == v) { PUSH(m, c->next, AT(c->pairs, old)); old++; }
            else PUSH(m, c->next, (Beside){v, (uint32_t)t, ddot(dsub(AT(at, v), p[0]), across) < 0. ? -1.f : 1.f});
        }
        AT(c->from, t + 1) = (uint32_t)c->next.n;
    }
#undef CELL
    mem_close(&own);
    Besides x = c->pairs;
    c->pairs = c->next;
    c->next = x;
    for (size_t v = 0; v < n; v++) if (AT(c->moved, v)) AT(c->at, v) = AT(at, v);
}

ClothLayers *cloth_layers(Mem *m, D3s at, Tris tris, double apart, double step, unsigned threads) {
    (void)threads;
    ClothLayers *c = ONE(m, ClothLayers);
    c->mem = m; c->tris = tris; c->apart = apart;
    // A pair is found at `reach`; it and the triangle may each have moved twice `most` since.
    c->reach = apart + step * 0.8; c->cell = (step * 3.4 + apart) / 2.; c->most = step * 0.2;
    size_t n = at.n;
    Ids from = {0}, near = {0}, put, some = {0};
    ZEROED(m, from, n + 1);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) AT(from, AT(tris, t).v[k] + 1) += 2;
    for (size_t v = 0; v < n; v++) AT(from, v + 1) += AT(from, v);
    put = COPY_OF(m, from);
    SIZED(m, near, AT(from, n));
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) {
        Tri f = AT(tris, t);
        uint32_t *p = &AT(put, f.v[k]);
        AT(near, (*p)++) = f.v[(k + 1) % 3];
        AT(near, (*p)++) = f.v[(k + 2) % 3];
    }
    PUSH(m, c->round_at, 0);
    for (size_t t = 0; t < tris.n; t++) {
        some.n = 0;
        for (int k = 0; k < 3; k++) { uint32_t v = AT(tris, t).v[k]; for (uint32_t i = AT(from, v); i < AT(from, v + 1); i++) PUSH(m, some, AT(near, i)); }
        if (some.n > 1) qsort(some.p, some.n, sizeof *some.p, by_id);
        for (size_t i = 0; i < some.n; i++) if (!i || AT(some, i) != AT(some, i - 1)) PUSH(m, c->round, AT(some, i));
        PUSH(m, c->round_at, (uint32_t)c->round.n);
    }
    ZEROED(m, c->from, tris.n + 1);
    keep_up(c, at);
    return c;
}

/// The sides as they are now.
void cloth_layers_anew(ClothLayers *c, D3s x) {
    c->at.n = 0;
    c->pairs.n = 0;
    FILL(c->from, 0);
    keep_up(c, x);
}

size_t cloth_layers_part(ClothLayers *c, D3s x, Flags held) {
    keep_up(c, x);
    size_t n = 0;
    for (size_t i = 0; i < c->pairs.n; i++) {
        Beside *p = &AT(c->pairs, i);
        Tri f = AT(c->tris, p->t);
        D3 a = AT(x, f.v[0]), q = AT(x, f.v[1]), r = AT(x, f.v[2]), at = AT(x, p->v);
        double g[3];
        cloth_weights(at, a, q, r, g);
        D3 d = dsub(at, dadd(dadd(dmul(a, g[0]), dmul(q, g[1])), dmul(r, g[2]))), up = dcross(dsub(q, a), dsub(r, a));
        double l = dlen(d);
        float side = ddot(d, up) < 0. ? -1.f : 1.f;
        if (!(g[0] > 0. && g[1] > 0. && g[2] > 0.)) p->side = side;
        bool through = side != p->side;
        if (!through && l >= c->apart) continue;
        D3 way = through || !(l > 1e-9) ? dmul(dunit(up), (double)p->side) : dmul(d, 1. / l);
        double deep = through ? c->apart + l : l > 1e-9 ? c->apart - l : c->apart;
        double w[4], sum = -0.;
        w[3] = AT(held, p->v) ? 0. : 1.;
        for (int k = 0; k < 3; k++) { w[k] = AT(held, f.v[k]) ? 0. : 1.; sum += g[k] * g[k] * w[k]; }
        double s = w[3] + sum;
        // A triangle drawn out to a line has no shares.
        if (s == 0. || !isfinite(s * l)) continue;
        n++;
        // One corner that may move and is hardly under the point would be thrown across the room.
        double k = deep * 0.5 / most(s, 0.2);
        AT(x, p->v) = dadd(AT(x, p->v), dmul(way, k * w[3]));
        for (int j = 0; j < 3; j++) AT(x, f.v[j]) = dsub(AT(x, f.v[j]), dmul(way, k * g[j] * w[j]));
    }
    return n;
}
