#include "physics/shape.h"
#include "base/sort.h"
#include "solid/hull.h"

enum { FEW = 20, MOST_CORNERS = 500, PIECES = 40 };      // more corners than FEW are searched along the edges
#define NONE UINT32_MAX

// ---- places by what is known of them
/// Keys of some whole numbers, each with one value: the last put there, or the first (`table_first`).
typedef struct { uint64_t *keys; uint32_t *v; Ids slot; size_t n, width; } Table;
static uint64_t stirred(const uint64_t *k, size_t width) {
    uint64_t h = 0x9E3779B97F4A7C15ull;
    for (size_t i = 0; i < width; i++) { h ^= k[i]; h *= 0xBF58476D1CE4E5B9ull; h ^= h >> 29; }
    return h;
}
static Table table_for(Mem *m, size_t most, size_t width) {
    Table t = {.width = width}; size_t cap = 0, cap2 = 0, size = 16;
    while (size < most * 2) size *= 2;
    t.keys = mem_grow(m, NULL, &cap, most * width + 1, sizeof *t.keys);
    t.v = mem_grow(m, NULL, &cap2, most + 1, sizeof *t.v);
    SIZED(m, t.slot, size);
    FILL(t.slot, NONE);
    return t;
}
/// The value at a key; NULL when it is not there, or, with `put`, a new place for one.
static uint32_t *table_at(Table *t, const uint64_t *key, bool put, bool *fresh) {
    size_t mask = t->slot.n - 1;
    for (size_t i = stirred(key, t->width) & mask;; i = (i + 1) & mask) {
        uint32_t *s = &AT(t->slot, i);
        if (*s == NONE) {
            if (!put) return NULL;
            if (t->n * 2 > t->slot.n) give_up("more keys than were told");
            *s = (uint32_t)t->n++;
            memcpy(t->keys + *s * t->width, key, t->width * sizeof *key);
            *fresh = true;
            return t->v + *s;
        }
        if (!memcmp(t->keys + *s * t->width, key, t->width * sizeof *key)) { if (put) *fresh = false; return t->v + *s; }
    }
}

// ---- pieces
void convex_bounds(D3s p, D3 *lo, D3 *hi) {
    *lo = d3(MOST_D, MOST_D, MOST_D); *hi = d3(-MOST_D, -MOST_D, -MOST_D);
    for (size_t i = 0; i < p.n; i++) { *lo = dlower(*lo, p.p[i]); *hi = dupper(*hi, p.p[i]); }
}
static void bounds3(const PhTri *t, size_t n, D3 *lo, D3 *hi) {
    *lo = d3(MOST_D, MOST_D, MOST_D); *hi = d3(-MOST_D, -MOST_D, -MOST_D);
    for (size_t i = 0; i < n; i++) for (int k = 0; k < 3; k++) { *lo = dlower(*lo, t[i].p[k]); *hi = dupper(*hi, t[i].p[k]); }
}
D3 convex_on_line(D3 p, D3 a, D3 b) { D3 d = dsub(b, a); return dlerp(a, b, within(ddot(dsub(p, a), d) / most(ddot(d, d), 1e-300), 0., 1.)); }

static void measured(Convex *c) {
    D3 lo, hi;
    convex_bounds(c->p, &lo, &hi);
    c->middle = dmul(dadd(lo, hi), 0.5);
    double far = 0.;
    for (size_t i = 0; i < c->p.n; i++) far = most(far, dlen(dsub(c->p.p[i], c->middle)));
    c->reach = far + c->r;
    c->lo = d3(lo.c[0] - c->r, lo.c[1] - c->r, lo.c[2] - c->r);
    c->hi = d3(hi.c[0] + c->r, hi.c[1] + c->r, hi.c[2] + c->r);
}
Convex convex_ball(Mem *m, D3 at, double r) {
    Convex c = {.r = r};
    SIZED(m, c.p, 1); AT(c.p, 0) = at;
    measured(&c);
    return c;
}
Convex convex_capsule(Mem *m, D3 a, D3 b, double r) {
    if (dlen(dsub(a, b)) < 1e-9) return convex_ball(m, a, r);
    Convex c = {.r = r};
    SIZED(m, c.p, 2); AT(c.p, 0) = a; AT(c.p, 1) = b;
    measured(&c);
    return c;
}

/// Lists of lists made from how many each has: `from` holds the counts one place on.
static void laid(Ids *from) { for (size_t i = 1; i < from->n; i++) from->p[i] += from->p[i - 1]; }
static void joined(Mem *m, Convex *c) {
    size_t n = c->p.n;
    SIZED(m, c->meets_from, n + 1); FILL(c->meets_from, 0);
    SIZED(m, c->meets, c->ring.n);
    for (size_t i = 0; i < c->ring.n; i++) AT(c->meets_from, (size_t)c->ring.p[i] + 1)++;
    laid(&c->meets_from);
    Ids at = {0};
    SIZED(m, at, n); copy(at.p, c->meets_from.p, n * sizeof *at.p);
    for (size_t i = 0; i < c->sides.n; i++) {
        const ConvexSide *s = &c->sides.p[i];
        for (uint32_t k = 0; k < s->many; k++) AT(c->meets, AT(at, AT(c->ring, s->from + k))++) = (uint16_t)i;
    }
    if (n > FEW) {
        Ids from = {0}; PhShorts all = {0}, near = {0};
        SIZED(m, from, n + 1); FILL(from, 0);
        SIZED(m, all, c->ring.n * 2);
        for (size_t i = 0; i < c->ring.n; i++) AT(from, (size_t)c->ring.p[i] + 1) += 2;
        laid(&from);
        copy(at.p, from.p, n * sizeof *at.p);
        for (size_t i = 0; i < c->sides.n; i++) {
            const ConvexSide *s = &c->sides.p[i];
            for (uint32_t k = 0; k < s->many; k++) {
                uint16_t a = AT(c->ring, s->from + k), b = AT(c->ring, s->from + (k + 1) % s->many);
                AT(all, AT(at, a)++) = b;
                AT(all, AT(at, b)++) = a;
            }
        }
        // Each corner's own in order, each once.
        bool whole_ = true; uint32_t start = 0;
        for (size_t v = 0; v < n; v++) {
            uint32_t a = start, b = AT(from, v + 1); start = b;
            for (uint32_t i = a + 1; i < b; i++) { uint16_t x = AT(all, i); uint32_t j = i; for (; j > a && AT(all, j - 1) > x; j--) AT(all, j) = AT(all, j - 1); AT(all, j) = x; }
            uint32_t had = (uint32_t)near.n;
            for (uint32_t i = a; i < b; i++) if (i == a || AT(all, i) != AT(all, i - 1)) PUSH(m, near, AT(all, i));
            AT(from, v) = had;
            if (near.n - had < 2) whole_ = false;
        }
        AT(from, n) = (uint32_t)near.n;
        // A corner on no side's ring lies on a flat side: another serves as well, and none leads from it.
        if (whole_) { c->near = near; c->near_from = from; }
    }
    measured(c);
}
Convex convex_block(Mem *m, D3 lo, D3 hi) {
    static const uint16_t RING[24] = {0, 4, 6, 2, 1, 3, 7, 5, 0, 1, 5, 4, 2, 6, 7, 3, 0, 2, 3, 1, 4, 5, 7, 6};
    Convex c = {0};
    SIZED(m, c.p, 8); SIZED(m, c.ring, 24); SIZED(m, c.sides, 6);
    memcpy(c.ring.p, RING, sizeof RING);
    for (int i = 0; i < 8; i++) c.p.p[i] = d3(i & 1 ? hi.c[0] : lo.c[0], i & 2 ? hi.c[1] : lo.c[1], i & 4 ? hi.c[2] : lo.c[2]);
    for (uint32_t i = 0; i < 6; i++) { D3 n = D0; n.c[i / 2] = i & 1 ? 1. : -1.; c.sides.p[i] = (ConvexSide){n, ddot(n, c.p.p[RING[i * 4]]), i * 4, 4}; }
    joined(m, &c);
    return c;
}

/// The way out of the plane points lie in, or nearly.
static bool flat(V3s p, D3 *out) {
    if (!p.n) return false;
    D3 a = wide(p.p[0]), b = a, c = a;
    int64_t far = INT64_MIN;
    for (size_t i = 0; i < p.n; i++) { D3 q = wide(p.p[i]); int64_t x = drank(dlen(dsub(q, a))); if (x >= far) { far = x; b = q; } }
    far = INT64_MIN;
    for (size_t i = 0; i < p.n; i++) { D3 q = wide(p.p[i]); int64_t x = drank(dlen(dcross(dsub(q, a), dsub(b, a)))); if (x >= far) { far = x; c = q; } }
    D3 n = dcross(dsub(b, a), dsub(c, a));
    if (!(dlen(n) > 1e-12)) return false;
    *out = dunit(n);
    return true;
}
static uint64_t fkey(float x) { return (uint32_t)rank(x) ^ 0x80000000u; }

/// A hull's triangles that lie in one plane made one side.
static void merged(Mem *m, Convex *c, Tris t, double size) {
    Mem own_, *own = &own_; mem_open(own);
    D3s ways = {0}; Reals areas = {0};
    SIZED(own, ways, t.n); SIZED(own, areas, t.n);
#define CORNER(i, k) AT(c->p, AT(t, i).v[k])
    for (size_t i = 0; i < t.n; i++) {
        D3 n = dcross(dsub(CORNER(i, 1), CORNER(i, 0)), dsub(CORNER(i, 2), CORNER(i, 0)));
        ways.p[i] = dunit(n); areas.p[i] = dlen(n) / 2.;
    }
    Table over = table_for(own, t.n * 3, 1); bool fresh;
#define ENDS(a, b) ((uint64_t)(a) << 32 | (b))
    for (size_t i = 0; i < t.n; i++) for (int k = 0; k < 3; k++) { uint64_t e = ENDS(t.p[i].v[k], t.p[i].v[(k + 1) % 3]); *table_at(&over, &e, true, &fresh) = (uint32_t)i; }
    // Largest first, each taking its flat neighbours.
    Keyeds order = {0}, spare = {0}; SIZED(own, order, t.n);
    for (size_t i = 0; i < t.n; i++) order.p[i] = (Keyed){~dkey(areas.p[i]), (uint32_t)i};
    sort_keyed(own, &order, &spare, 1);
    Ids of = {0}, stack = {0}, all = {0}, next = {0}; SIZED(own, of, t.n); FILL(of, NONE); SIZED(own, next, c->p.n); FILL(next, NONE);
    double off = size * 2e-5;
    for (size_t o = 0; o < order.n; o++) {
        uint32_t s = order.p[o].v;
        if (AT(of, s) != NONE) continue;
        D3 n = ways.p[s];
        double d = ddot(n, CORNER(s, 0));
        uint32_t id = (uint32_t)c->sides.n;
        stack.n = all.n = 0;
        PUSH(own, stack, s);
        AT(of, s) = id;
        while (stack.n) {
            uint32_t i = stack.p[--stack.n];
            PUSH(own, all, i);
            for (int k = 0; k < 3; k++) {
                uint64_t e = ENDS(AT(t, i).v[(k + 1) % 3], AT(t, i).v[k]);
                const uint32_t *j = table_at(&over, &e, false, NULL);
                if (!j || AT(of, *j) != NONE) continue;
                bool lies = true;
                for (int v = 0; v < 3; v++) lies = lies && fabs(ddot(n, CORNER(*j, v)) - d) < off;
                if (lies && (areas.p[*j] < size * size * 1e-9 || ddot(ways.p[*j], n) > 0.999)) { AT(of, *j) = id; PUSH(own, stack, *j); }
            }
        }
        // Round its edge, from corner to corner.
        uint32_t first = NONE;
        for (size_t a = 0; a < all.n; a++) for (int k = 0; k < 3; k++) {
            uint32_t p = AT(t, all.p[a]).v[k], q = AT(t, all.p[a]).v[(k + 1) % 3];
            uint64_t e = ENDS(q, p);
            const uint32_t *j = table_at(&over, &e, false, NULL);
            if (!j || AT(of, *j) != id) { AT(next, p) = q; if (p < first) first = p; }
        }
        uint32_t from = (uint32_t)c->ring.n;
        if (first != NONE) for (uint32_t at = first; AT(next, at) != NONE;) {
            uint32_t b = next.p[at];
            next.p[at] = NONE;
            PUSH(m, c->ring, (uint16_t)at);
            at = b;
            if (at == first) break;
        }
        for (size_t a = 0; a < all.n; a++) for (int k = 0; k < 3; k++) AT(next, AT(t, all.p[a]).v[k]) = NONE;
        if (c->ring.n - from < 3) { c->ring.n = from; for (int k = 0; k < 3; k++) PUSH(m, c->ring, (uint16_t)AT(t, s).v[k]); }
        PUSH(m, c->sides, (ConvexSide){n, d, from, (uint32_t)(c->ring.n - from)});
    }
    mem_close(own);
}

static bool hull_in(Mem *m, Mem *own, D3s given, Convex *out) {
    D3s points = {0};
    for (size_t i = 0; i < given.n; i++) if (dfinite(given.p[i])) PUSH(own, points, given.p[i]);
    if (!points.n) return false;
    D3 lo, hi;
    convex_bounds(points, &lo, &hi);
    double size = dlen(dsub(hi, lo));
    if (size < 1e-9) { *out = convex_ball(m, points.p[0], 1e-4); return true; }
    // Near its middle, or what is far from the world's own loses its digits.
    D3 c = dmul(dadd(lo, hi), 0.5), n;
    Keyeds order = {0}, spare = {0}; V3s all = {0}, near = {0};
    SIZED(own, all, points.n); SIZED(own, order, points.n);
    for (size_t i = 0; i < points.n; i++) { all.p[i] = thin(dsub(points.p[i], c)); order.p[i].v = (uint32_t)i; }
    // By x, then y, then z.
    for (size_t i = 0; i < order.n; i++) order.p[i].key = fkey(all.p[order.p[i].v].c[2]);
    sort_keyed(own, &order, &spare, 1);
    for (size_t i = 0; i < order.n; i++) { V3 p = all.p[order.p[i].v]; order.p[i].key = fkey(p.c[0]) << 32 | fkey(p.c[1]); }
    sort_keyed(own, &order, &spare, 1);
    for (size_t i = 0; i < order.n; i++) {
        V3 p = all.p[order.p[i].v];
        if (near.n) { V3 q = near.p[near.n - 1]; if (p.c[0] == q.c[0] && p.c[1] == q.c[1] && p.c[2] == q.c[2]) continue; }
        PUSH(own, near, p);
    }
    if (flat(near, &n)) {
        double a = MOST_D, b = -MOST_D;
        for (size_t i = 0; i < near.n; i++) { double x = ddot(wide(near.p[i]), n); a = least(a, x); b = most(b, x); }
        double thick = b - a;
        if (thick < size * 1e-3 && thick < 1e-3) {
            double h = most(0.0005, size * 1e-5); V3s two = {0};
            for (size_t i = 0; i < near.n; i++) { PUSH(own, two, thin(dmad(wide(near.p[i]), n, h))); PUSH(own, two, thin(dmad(wide(near.p[i]), n, -h))); }
            near = two;
        }
    }
    Hull h;
    if (!hull_sound(own, near, &h)) {
        // A line of points, or a sliver.
        D3 far[2] = {D0, D0}, from = D0;
        for (int k = 0; k < 2; k++) {
            int64_t best = INT64_MIN;
            for (size_t i = 0; i < near.n; i++) { D3 q = wide(near.p[i]); int64_t x = drank(dlen(dsub(q, from))); if (x >= best) { best = x; far[k] = q; } }
            from = far[0];
        }
        *out = convex_capsule(m, dadd(far[0], c), dadd(far[1], c), 0.0005);
        return true;
    }
    double apart = size * 0.004, grown = 1.;
    bool cut = h.at.n > MOST_CORNERS;
    V3s whole_ = h.at;
    while (h.at.n > MOST_CORNERS) {
        V3s keep = {0};
        for (size_t i = 0; i < h.at.n; i++) {
            bool free_ = true;
            for (size_t k = 0; k < keep.n && free_; k++) free_ = dlen(dsub(wide(keep.p[k]), wide(h.at.p[i]))) > apart;
            if (free_) PUSH(own, keep, h.at.p[i]);
        }
        Hull less;
        if (!hull_sound(own, keep, &less)) break;
        h = less;
        apart *= 1.3;
    }
    // Fewer corners are a smaller hull: grown by half of what it lost, it is neither in nor off.
    if (cut) {
        double lost = 0.;
        for (size_t i = 0; i < h.tris.n; i++) {
            D3 q[3];
            for (int k = 0; k < 3; k++) q[k] = wide(AT(h.at, h.tris.p[i].v[k]));
            D3 w = dunit(dcross(dsub(q[1], q[0]), dsub(q[2], q[0])));
            double d = ddot(w, q[0]), far = d;
            for (size_t k = 0; k < whole_.n; k++) far = most(far, ddot(w, wide(whole_.p[k])));
            lost = most(lost, (far - d) / most(fabs(d), size * 0.05));
        }
        grown = 1. + least(lost / 2., 0.05);
    }
    *out = (Convex){0};
    SIZED(m, out->p, h.at.n);
    for (size_t i = 0; i < h.at.n; i++) out->p.p[i] = dadd(dmul(wide(h.at.p[i]), grown), c);
    merged(m, out, h.tris, size);
    joined(m, out);
    return true;
}
bool convex_hull(Mem *m, D3s points, Convex *out) {
    Mem own; mem_open(&own);
    bool is = hull_in(m, &own, points, out);
    mem_close(&own);
    return is;
}

static const uint16_t TWO_SIDES[6] = {0, 1, 2, 0, 2, 1};
/// Into places that are there already.
static void triangle_in(Convex *c, D3 *p, ConvexSide *s, const D3 t[3]) {
    D3 n = dunit(dcross(dsub(t[1], t[0]), dsub(t[2], t[0])));
    double d = ddot(n, t[0]);
    memcpy(p, t, 3 * sizeof *p);
    s[0] = (ConvexSide){n, d, 0, 3};
    s[1] = (ConvexSide){dmul(n, -1.), -d, 3, 3};
    *c = (Convex){.p = {p, 3, 0}, .sides = {s, 2, 0}, .ring = {(uint16_t *)(uintptr_t)TWO_SIDES, 6, 0}};
    measured(c);
}
Convex convex_triangle(Mem *m, const D3 t[3]) {
    D3s p = {0}; ConvexSides s = {0}; Convex c;
    SIZED(m, p, 3); SIZED(m, s, 2);
    triangle_in(&c, p.p, s.p, t);
    return c;
}

size_t convex_far(const Convex *c, D3 d, size_t from) {
    if (!c->near_from.n) {
        double best = -MOST_D; size_t at = 0;
        const D3 *p = c->p.p;
        for (size_t i = 0, n = c->p.n; i < n; i++) { double x = ddot(p[i], d); if (x > best) { best = x; at = i; } }
        return at;
    }
    size_t at = from < c->p.n - 1 ? from : c->p.n - 1;
    double best = ddot(AT(c->p, at), d);
    for (;;) {
        size_t was = at;
        for (uint32_t i = AT(c->near_from, was), to = AT(c->near_from, was + 1); i < to; i++) {
            size_t j = AT(c->near, i); double x = ddot(AT(c->p, j), d);
            if (x > best) { best = x; at = j; }
        }
        if (at == was) return at;
    }
}
const ConvexSide *convex_side(const Convex *c, D3 d) {
    const ConvexSide *one = NULL; int64_t best = INT64_MIN;
    if (c->sides.n > 24) {
        size_t at = convex_far(c, d, 0);
        // Those at the farthest corner, and those of the corners next to it for one that lies along `d`.
        for (uint32_t i = AT(c->meets_from, at), to = AT(c->meets_from, at + 1); i < to; i++) {
            const ConvexSide *s = &AT(c->sides, AT(c->meets, i)); int64_t x = drank(ddot(s->n, d));
            if (x >= best) { best = x; one = s; }
        }
        if (one && ddot(one->n, d) > 0.8) return one;
    }
    best = INT64_MIN;
    for (size_t i = 0; i < c->sides.n; i++) { int64_t x = drank(ddot(c->sides.p[i].n, d)); if (x >= best) { best = x; one = &c->sides.p[i]; } }
    return one;
}
Convex convex_moved(Mem *m, const Convex *c, const DPose *by) {
    D33 t = dq_mat(by->q);
    Convex o = *c;
    o.p = (D3s){0}; o.sides = (ConvexSides){0};
    SIZED(m, o.p, c->p.n); SIZED(m, o.sides, c->sides.n);
    for (size_t i = 0; i < o.p.n; i++) o.p.p[i] = dadd(d33_on(&t, c->p.p[i]), by->x);
    for (size_t i = 0; i < o.sides.n; i++) { ConvexSide s = c->sides.p[i]; s.n = d33_on(&t, s.n); s.d = ddot(s.n, AT(o.p, AT(o.ring, s.from))); o.sides.p[i] = s; }
    measured(&o);
    return o;
}

static inline D3 at_ring(const Convex *c, const ConvexSide *s, uint32_t i) { return AT(c->p, AT(c->ring, s->from + i)); }
double convex_volume(const Convex *c) {
    if (c->p.n == 1) return 4. / 3. * PI_ * (c->r * (c->r * c->r));
    if (c->p.n == 2) return PI_ * c->r * c->r * (4. / 3. * c->r + dlen(dsub(c->p.p[0], c->p.p[1])));
    double sum = -0.;
    for (size_t i = 0; i < c->sides.n; i++) {
        const ConvexSide *s = &c->sides.p[i];
        for (uint32_t k = 1; k + 1 < s->many; k++) sum += ddot(dsub(at_ring(c, s, 0), c->middle), dcross(dsub(at_ring(c, s, k), c->middle), dsub(at_ring(c, s, k + 1), c->middle)));
    }
    return sum / 6.;
}
void convex_fans(Mem *m, const Convex *c, PhTris *more) {
    for (size_t i = 0; i < c->sides.n; i++) {
        const ConvexSide *s = &c->sides.p[i];
        for (uint32_t k = 1; k + 1 < s->many; k++) PUSH(m, *more, (PhTri){{at_ring(c, s, 0), at_ring(c, s, k), at_ring(c, s, k + 1)}});
    }
}
bool convex_holds(const Convex *c, D3 p, double by) {
    if (c->p.n == 1) return dlen(dsub(p, c->p.p[0])) <= c->r - by;
    if (c->p.n == 2) return dlen(dsub(p, convex_on_line(p, c->p.p[0], c->p.p[1]))) <= c->r - by;
    for (size_t i = 0; i < c->sides.n; i++) if (!(ddot(c->sides.p[i].n, p) - c->sides.p[i].d <= c->r - by)) return false;
    return true;
}

typedef struct { double v; D3 at, o; } Sunk;
static void sink(Sunk *s, D3 a, D3 b, D3 c) {
    double k = ddot(dsub(a, s->o), dcross(dsub(b, s->o), dsub(c, s->o))) / 6.;
    s->v += k;
    s->at = dmad(s->at, dadd(dadd(dadd(a, b), c), s->o), k / 4.);
}
static D3 at_height(D3 a, D3 b, double z) { return dlerp(a, b, within((z - a.c[2]) / (b.c[2] - a.c[2]), 0., 1.)); }
double convex_under(const Convex *c, const D33 *m, D3 x, double z, D3 *at) {
    D3 mid = dadd(d33_on(m, c->middle), x);
    *at = mid;
    if (mid.c[2] - c->reach >= z) return 0.;
    if (c->p.n < 3) {
        // A ball's cap; a capsule as the balls along it.
        double all = convex_volume(c), sum = 0.; D3 s = D0;
        for (int k = 0; k < 8; k++) {
            D3 q = dadd(d33_on(m, dlerp(AT(c->p, 0), AT(c->p, c->p.n - 1), c->p.n == 1 ? 0. : (k + 0.5) / 8.)), x);
            double h = within((z - q.c[2] + c->r) / (2. * c->r), 0., 1.), v = h * h * (3. - 2. * h) * all / 8.;
            sum += v;
            s = dmad(s, d3(q.c[0], q.c[1], least(q.c[2], z) - (1. - h) * c->r * 0.4), v);
        }
        if (!(sum > 0.)) return 0.;
        *at = dmul(s, 1. / sum);
        return sum;
    }
    // Tetrahedra to a point on the water, so its own cut face counts for nothing.
    Sunk k = {0., D0, d3(mid.c[0], mid.c[1], z)};
    for (size_t i = 0; i < c->sides.n; i++) {
        const ConvexSide *s = &c->sides.p[i];
        for (uint32_t f = 1; f + 1 < s->many; f++) {
            D3 t[3] = {at_ring(c, s, 0), at_ring(c, s, f), at_ring(c, s, f + 1)};
            int low = 0, first = 3, high = 3;
            for (int j = 0; j < 3; j++) t[j] = dadd(d33_on(m, t[j]), x);
            for (int j = 0; j < 3; j++) if (t[j].c[2] <= z) { low++; if (first == 3) first = j; } else if (high == 3) high = j;
            if (low == 3) sink(&k, t[0], t[1], t[2]);
            else if (low == 1) { D3 a = t[first], b = t[(first + 1) % 3], e = t[(first + 2) % 3]; sink(&k, a, at_height(a, b, z), at_height(a, e, z)); }
            else if (low == 2) {
                D3 a = t[high], b = t[(high + 1) % 3], e = t[(high + 2) % 3], ab = at_height(a, b, z), ae = at_height(a, e, z);
                sink(&k, ab, b, e);
                sink(&k, ab, e, ae);
            }
        }
    }
    if (!(k.v > 1e-15)) return 0.;
    *at = dmul(k.at, 1. / k.v);
    return k.v;
}

// --------------------------------------------------------------------- a model as convex pieces
/// Rough hull volume from the points farthest in a fixed set of ways: what a cut is judged by.
static double rough(const PhTris *t) {
    if (!t->n) return 0.;
    D3 far[26]; double x[26]; int n = 0;
    for (int i = 0; i < 27; i++) {
        if (i == 13) continue;
        D3 d = dunit(d3((double)(i % 3) - 1., (double)(i / 3 % 3) - 1., (double)(i / 9) - 1.));
        x[n] = -MOST_D; far[n] = D0;
        for (size_t k = 0; k < t->n; k++) for (int c = 0; c < 3; c++) { double y = ddot(t->p[k].p[c], d); if (y > x[n]) { x[n] = y; far[n] = t->p[k].p[c]; } }
        n++;
    }
    Mem own; mem_open(&own);
    V3s p = {0}; Hull h; double sum = -0.;
    SIZED(&own, p, 26);
    for (int i = 0; i < 26; i++) p.p[i] = thin(dsub(far[i], far[0]));
    bool is = hull_plain(&own, p, &h);
    if (is) for (size_t i = 0; i < h.tris.n; i++) {
        const uint32_t *v = h.tris.p[i].v;
        sum += ddot(wide(AT(h.at, v[0])), dcross(wide(AT(h.at, v[1])), wide(AT(h.at, v[2]))));
    }
    mem_close(&own);
    return is ? sum / 6. : 0.;
}
static void cut(Mem *m, const PhTris *t, int k, double x, PhTris out[2]) {
    for (size_t i = 0; i < t->n; i++) {
        const D3 *q = t->p[i].p;
        double a = MOST_D, b = -MOST_D;
        for (int j = 0; j < 3; j++) { a = least(a, q[j].c[k]); b = most(b, q[j].c[k]); }
        if (b <= x) { PUSH(m, out[0], t->p[i]); continue; }
        if (a >= x) { PUSH(m, out[1], t->p[i]); continue; }
        for (int side = 0; side < 2; side++) {
            double keep = side ? 1. : -1.; D3 poly[6]; size_t n = 0;
            for (int j = 0; j < 3; j++) {
                D3 p = q[j], r = q[(j + 1) % 3];
                double dp = (p.c[k] - x) * keep, dr = (r.c[k] - x) * keep;
                if (dp >= 0.) SPOT(poly, n++) = p;
                if (dp * dr < 0.) { D3 c = dlerp(p, r, dp / (dp - dr)); c.c[k] = x; SPOT(poly, n++) = c; }
            }
            for (size_t j = 1; j + 1 < n; j++) PUSH(m, out[side], (PhTri){{poly[0], poly[j], poly[j + 1]}});
        }
    }
}
/// Where a cut may do some good: through the corners most of it has, and evenly between. 11 at most.
static size_t places(const PhTris *t, int k, double out[11]) {
    double lo = MOST_D, hi = -MOST_D;
    for (size_t i = 0; i < t->n; i++) for (int c = 0; c < 3; c++) { lo = least(lo, t->p[i].p[c].c[k]); hi = most(hi, t->p[i].p[c].c[k]); }
    double long_ = hi - lo;
    if (long_ < 1e-6) return 0;
    uint32_t many[401] = {0}; double first[401] = {0.};
    for (size_t i = 0; i < t->n; i++) for (int c = 0; c < 3; c++) {
        double x = t->p[i].p[c].c[k]; size_t b = (size_t)whole(round((x - lo) / long_ * 400.));
        if (!SPOT(many, b)) first[b] = x;
        many[b]++;
    }
    // Those with the most first, of as many the lowest: six of them.
    size_t n = 0; bool taken[401] = {0};
    while (n < 6) {
        size_t best = 401;
        for (size_t b = 0; b < 401; b++) {
            if (!many[b] || taken[b] || !(first[b] > lo + long_ * 0.02 && first[b] < hi - long_ * 0.02)) continue;
            if (best == 401 || many[b] > many[best] || (many[b] == many[best] && drank(first[b]) < drank(first[best]))) best = b;
        }
        if (best == 401) break;
        taken[best] = true;
        out[n++] = first[best];
    }
    for (int i = 1; i < 6; i++) out[n++] = lo + long_ * i / 6.;
    return n;
}

typedef struct { const PhTris *t; double own; int k[33]; double x[33], gain[33]; } Tried;
static void try_cuts(void *of, size_t from, size_t to) {
    Tried *s = of;
    for (size_t i = from; i < to; i++) {
        Mem own; mem_open(&own);
        PhTris two[2] = {0};
        cut(&own, s->t, s->k[i], s->x[i], two);
        double a = rough(&two[0]), b = rough(&two[1]);
        s->gain[i] = s->own - a - b;
        mem_close(&own);
    }
}
typedef struct { PhTris t; double v; bool done, can; double gain; PhTris half[2]; } Left;
LIST(Left, Lefts);
/// The best cut of a piece: how much hull it does away with, and its halves.
static void best_cut(Mem *m, Left *l, unsigned threads) {
    Tried s = {.t = &l->t, .own = l->v}; size_t n = 0;
    for (int k = 0; k < 3; k++) { double at[11]; size_t many = places(&l->t, k, at); for (size_t i = 0; i < many; i++) { s.k[n] = k; s.x[n++] = at[i]; } }
    l->can = false;
    if (!n) return;
    share(n, 1, l->t.n < 64 ? 1 : threads, try_cuts, &s);
    size_t best = 0;
    for (size_t i = 1; i < n; i++) if (drank(s.gain[i]) > drank(s.gain[best])) best = i;
    if (!(s.gain[best] > 0.)) return;
    l->can = true; l->gain = s.gain[best]; l->half[0] = l->half[1] = (PhTris){0};
    cut(m, &l->t, s.k[best], s.x[best], l->half);
}

typedef struct { double long_; D3 lo, hi; PhTris t; } Big;
LIST(Big, Bigs);
static void more_of(Mem *m, PhTris *to, const PhTris *more) { size_t n = to->n; SIZED(m, *to, n + more->n); copy(to->p + n, more->p, more->n * sizeof *more->p); }
typedef struct { Mem *m; const Lefts *of; Convexes out; Flags is; } Hulls;
static void make_hulls(void *of, size_t from, size_t to) {
    Hulls *s = of;
    for (size_t i = from; i < to; i++) {
        const PhTris *t = &AT(*s->of, i).t;
        s->is.p[i] = convex_hull(s->m, (D3s){(D3 *)t->p, t->n * 3, 0}, &s->out.p[i]);
    }
}
Convexes convex_pieces(Mem *mem, PhTris all, Ids from, size_t most_, unsigned threads) {
    Convexes out = {0};
    most_ = most_ < 1 ? 1 : most_ > PIECES ? PIECES : most_;
    D3 lo, hi;
    bounds3(all.p, all.n, &lo, &hi);
    double size = dlen(dsub(hi, lo));
    if (!isfinite(size) || size <= 0.) return out;
    Mem own_, *m = &own_; mem_open(m);
    Bigs own = {0}, big = {0}; Keyeds order = {0}, spare = {0};
    for (size_t i = 0; i + 1 < from.n; i++) {
        size_t a = AT(from, i), n = AT(from, i + 1) - a;
        if (!n) continue;
        Big b = {0};
        SIZED(m, b.t, n); copy(b.t.p, SPAN(all, a, n), n * sizeof *b.t.p);
        bounds3(b.t.p, n, &b.lo, &b.hi);
        b.long_ = dlen(dsub(b.hi, b.lo));
        PUSH(m, order, (Keyed){~dkey(b.long_), (uint32_t)own.n});
        PUSH(m, own, b);
    }
    sort_keyed(m, &order, &spare, 1);
    // A rivet, a knob, a carved leaf: in the hull of the smallest larger lump it touches.
    bool many = own.n > most_;
    for (size_t o = 0; o < order.n; o++) {
        const Big *l = &AT(own, order.p[o].v); size_t host = SIZE_MAX;
        if (l->long_ < size * (many ? 0.25 : 0.06)) for (size_t i = 0; i < big.n; i++) {
            const Big *b = &big.p[i]; bool near = l->long_ < b->long_ * 0.35;
            for (int k = 0; k < 3; k++) near = near && l->lo.c[k] < b->hi.c[k] + size * 0.004 && l->hi.c[k] > b->lo.c[k] - size * 0.004;
            if (near && (host == SIZE_MAX || drank(b->long_) < drank(big.p[host].long_))) host = i;
        }
        if (host != SIZE_MAX) more_of(m, &big.p[host].t, &l->t); else PUSH(m, big, *l);
    }
    // Still too many: the least of them each go with the nearest.
    while (big.n > most_) {
        Big l = big.p[--big.n];
        D3 c = dmul(dadd(l.lo, l.hi), 0.5); size_t near = 0; int64_t best = INT64_MAX;
        for (size_t i = 0; i < big.n; i++) { int64_t d = drank(dlen(dsub(c, dmul(dadd(big.p[i].lo, big.p[i].hi), 0.5)))); if (!i || d < best) { best = d; near = i; } }
        Big *b = &AT(big, near);
        more_of(m, &b->t, &l.t);
        bounds3(b->t.p, b->t.n, &b->lo, &b->hi);
    }
    Lefts left = {0}; double sum = -0.;
    for (size_t i = 0; i < big.n; i++) { Left l = {.t = big.p[i].t}; l.v = rough(&l.t); sum += l.v; PUSH(m, left, l); }
    // A closed lump that fills its hull is done; the rest are cut, the most hollow first.
    for (size_t i = 0; i < left.n; i++) {
        Left *l = &left.p[i]; double inside = -0.;
        for (size_t k = 0; k < l->t.n; k++) inside += ddot(l->t.p[k].p[0], dcross(l->t.p[k].p[1], l->t.p[k].p[2]));
        inside /= 6.;
        l->done = l->v <= 1e-12 || (inside >= 0.955 * l->v && inside <= 1.1 * l->v);
        if (!l->done) best_cut(m, l, threads);
    }
    while (left.n < most_) {
        size_t i = SIZE_MAX;
        for (size_t k = 0; k < left.n; k++) if (left.p[k].can && (i == SIZE_MAX || drank(left.p[k].gain) > drank(left.p[i].gain))) i = k;
        if (i == SIZE_MAX) break;
        left.p[i].can = false;
        Left was = left.p[i];
        if (was.gain < sum * 0.004 || was.gain < was.v * 0.02) continue;
        for (int n = 0; n < 2; n++) {
            Left l = {.t = was.half[n]};
            l.v = rough(&l.t);
            best_cut(m, &l, threads);
            if (n) PUSH(m, left, l); else left.p[i] = l;
        }
    }
    Hulls h = {.m = mem, .of = &left};
    SIZED(m, h.out, left.n); SIZED(m, h.is, left.n);
    share(left.n, 1, threads, make_hulls, &h);
    Convexes some = {0};
    for (size_t i = 0; i < left.n; i++) if (h.is.p[i]) PUSH(m, some, h.out.p[i]);
    // One wholly in another meets nothing.
    Reals v = {0}; SIZED(m, v, some.n);
    for (size_t i = 0; i < some.n; i++) v.p[i] = convex_volume(&some.p[i]);
    for (size_t i = 0; i < some.n; i++) {
        bool gone = false;
        for (size_t j = 0; j < some.n && !gone; j++) {
            if (j == i || !(v.p[j] > v.p[i] || (v.p[j] == v.p[i] && j > i)) || some.p[j].p.n <= 2) continue;
            gone = true;
            for (size_t k = 0; k < some.p[i].p.n && gone; k++) gone = convex_holds(&some.p[j], some.p[i].p.p[k], 0.);
        }
        if (!gone) PUSH(mem, out, some.p[i]);
    }
    mem_close(m);
    return out;
}

static int32_t whole32(float x) { return x >= 2147483648.f ? INT32_MAX : x >= -2147483648.f ? (int32_t)x : x < 0.f ? INT32_MIN : 0; }
static uint32_t root(Ids *up, uint32_t i) { while (AT(*up, i) != i) { up->p[i] = AT(*up, up->p[i]); i = up->p[i]; } return i; }
PhLumps convex_lumps(Mem *mem, Tris tris, const Ids *part, V3s p) {
    Mem own_, *m = &own_; mem_open(m);
    // Points at one place are one, whatever the mesh calls them.
    Table at = table_for(m, tris.n * 3, 2); Tris id = {0}; Ids up = {0};
    SIZED(m, id, tris.n);
    for (size_t i = 0; i < tris.n; i++) for (int k = 0; k < 3; k++) {
        V3 q = AT(p, tris.p[i].v[k]); uint32_t w[4]; uint64_t key[2]; bool fresh;
        for (int c = 0; c < 3; c++) w[c] = (uint32_t)whole32(roundf(q.c[c] * 1e5f));
        w[3] = part ? AT(*part, i) : 0;
        key[0] = (uint64_t)w[0] << 32 | w[1]; key[1] = (uint64_t)w[2] << 32 | w[3];
        uint32_t *n = table_at(&at, key, true, &fresh);
        if (fresh) *n = (uint32_t)at.n - 1;
        id.p[i].v[k] = *n;
    }
    SIZED(m, up, at.n);
    for (uint32_t i = 0; i < up.n; i++) up.p[i] = i;
    for (size_t i = 0; i < id.n; i++) for (int k = 1; k < 3; k++) {
        uint32_t a = root(&up, id.p[i].v[0]), b = root(&up, id.p[i].v[k]);
        if (a != b) up.p[a > b ? a : b] = a < b ? a : b;
    }
    Ids which = {0}, of = {0}; uint32_t many = 0; PhLumps o = {0};
    SIZED(m, which, up.n); FILL(which, NONE); SIZED(m, of, id.n);
    for (size_t i = 0; i < id.n; i++) { uint32_t *w = &AT(which, root(&up, id.p[i].v[0])); if (*w == NONE) *w = many++; of.p[i] = *w; }
    SIZED(mem, o.from, many + 1); FILL(o.from, 0); SIZED(mem, o.tri, id.n);
    for (size_t i = 0; i < of.n; i++) o.from.p[of.p[i] + 1]++;
    laid(&o.from);
    Ids next = {0}; SIZED(m, next, many); copy(next.p, o.from.p, many * sizeof *next.p);
    for (size_t i = 0; i < of.n; i++) o.tri.p[next.p[of.p[i]]++] = (uint32_t)i;
    mem_close(m);
    return o;
}

// ------------------------------------------------------------------------- triangles that stay
typedef struct { Mem *m; PhGround *g; const D3 *c; Keyeds order, spare; } Split;
static size_t split(Split *s, size_t from, size_t to) {
    PhGround *g = s->g;
    D3 lo = d3(MOST_D, MOST_D, MOST_D), hi = d3(-MOST_D, -MOST_D, -MOST_D);
    for (size_t i = from; i < to; i++) { const Convex *t = &AT(g->tris, AT(g->order, i)); lo = dlower(lo, t->lo); hi = dupper(hi, t->hi); }
    size_t at = g->nodes.n;
    PUSH(s->m, g->nodes, (PhNode){lo, hi, (uint32_t)from, (uint32_t)(to - from)});
    if (to - from <= 4) return at;
    int k = 0;
    for (int i = 1; i < 3; i++) if (drank(hi.c[i] - lo.c[i]) >= drank(hi.c[k] - lo.c[k])) k = i;
    // By the triangles' middles along it, and by their numbers where those are alike.
    s->order.n = 0;
    for (size_t i = from; i < to; i++) PUSH(s->m, s->order, (Keyed){g->order.p[i], g->order.p[i]});
    sort_keyed(s->m, &s->order, &s->spare, 1);
    for (size_t i = 0; i < s->order.n; i++) s->order.p[i].key = dkey(s->c[s->order.p[i].v].c[k]);
    sort_keyed(s->m, &s->order, &s->spare, 1);
    for (size_t i = 0; i < s->order.n; i++) g->order.p[from + i] = s->order.p[i].v;
    size_t mid = (from + to) / 2;
    split(s, from, mid);
    size_t right = split(s, mid, to);
    // The left half follows its parent; where the right one is, is kept in its place.
    AT(g->nodes, at).from = (uint32_t)right;
    AT(g->nodes, at).count = 0;
    return at;
}
PhGround terrain_new(Mem *mem, PhTris all) {
    PhGround g = {0};
    Mem own_, *m = &own_; mem_open(m);
    PhTris t = {0};
    for (size_t i = 0; i < all.n; i++) {
        const D3 *q = all.p[i].p;
        if (dfinite(q[0]) && dfinite(q[1]) && dfinite(q[2]) && dlen(dcross(dsub(q[1], q[0]), dsub(q[2], q[0]))) > 1e-14) PUSH(m, t, all.p[i]);
    }
    if (!t.n) { mem_close(m); return g; }
    if (t.n >= NONE / 4) give_up("more ground than can be counted");
    Table edges = table_for(m, t.n * 3, 6); bool fresh;
#define KEY(at, p) for (int c_ = 0; c_ < 3; c_++) (at)[c_] = (uint64_t)whole(round((p).c[c_] * 1e5))
    for (size_t i = 0; i < t.n; i++) for (int k = 0; k < 3; k++) { uint64_t key[6]; KEY(key, t.p[i].p[k]); KEY(key + 3, t.p[i].p[(k + 1) % 3]); *table_at(&edges, key, true, &fresh) = (uint32_t)i; }
    D3s p = {0}, c = {0}; ConvexSides sides = {0};
    SIZED(mem, p, t.n * 3); SIZED(mem, sides, t.n * 2); SIZED(mem, g.tris, t.n); SIZED(mem, g.over, t.n); SIZED(mem, g.order, t.n); SIZED(m, c, t.n);
    for (size_t i = 0; i < t.n; i++) {
        triangle_in(&g.tris.p[i], p.p + i * 3, sides.p + i * 2, t.p[i].p);
        c.p[i] = dmul(dadd(dadd(t.p[i].p[0], t.p[i].p[1]), t.p[i].p[2]), 1. / 3.);
        g.order.p[i] = (uint32_t)i;
    }
    for (size_t i = 0; i < t.n; i++) {
        PhOver o = {0};
        for (int k = 0; k < 3; k++) {
            D3 a = t.p[i].p[k], b = t.p[i].p[(k + 1) % 3], n = sides.p[i * 2].n; uint64_t key[6];
            KEY(key, b); KEY(key + 3, a);
            const uint32_t *j = table_at(&edges, key, false, NULL);
            // An open edge may be met from anywhere round it.
            if (!j) { o.is[k] = true; o.way[k] = dunit(dcross(dsub(b, a), n)); continue; }
            D3 other = AT(sides, (size_t)*j * 2).n;
            // The other triangle lies under this one's plane: the edge sticks out.
            if (ddot(dcross(n, other), dsub(b, a)) > 1e-3 * dlen(dsub(b, a))) { o.is[k] = true; o.way[k] = other; }
        }
        g.over.p[i] = o;
    }
    Split s = {.m = m, .g = &g, .c = c.p};
    PhNodes nodes = {0};
    split(&s, 0, t.n);
    SIZED(mem, nodes, g.nodes.n); copy(nodes.p, g.nodes.p, nodes.n * sizeof *nodes.p);
    g.nodes = nodes;
    g.lo = nodes.p[0].lo; g.hi = nodes.p[0].hi;
    mem_close(m);
    return g;
}
void terrain_near(Mem *m, const PhGround *g, D3 lo, D3 hi, PhLongs *out) {
    if (!g->nodes.n) return;
    uint32_t stack[128]; size_t n = 1;
    stack[0] = 0;
    while (n) {
        uint32_t i = stack[--n]; const PhNode *b = &AT(g->nodes, i);
        bool off = false;
        for (int k = 0; k < 3; k++) off = off || b->lo.c[k] > hi.c[k] || b->hi.c[k] < lo.c[k];
        if (off) continue;
        if (!b->count) { SPOT(stack, n) = b->from; n++; SPOT(stack, n) = i + 1; n++; continue; }
        for (uint32_t j = b->from; j < b->from + b->count; j++) {
            uint32_t t = AT(g->order, j); const Convex *c = &AT(g->tris, t); bool in = true;
            for (int k = 0; k < 3; k++) in = in && c->lo.c[k] <= hi.c[k] && c->hi.c[k] >= lo.c[k];
            if (in) PUSH(m, *out, t);
        }
    }
}
static D3 square_to(D3 v, D3 along) { return dunit(dsub(v, dmul(along, ddot(v, along)))); }
bool terrain_meets(const PhGround *g, size_t t, D3 at, D3 n) {
    const Convex *c = &AT(g->tris, t); const PhOver *over = &AT(g->over, t);
    D3 own = AT(c->sides, 0).n;
    double d = ddot(n, own);
    if (d > 0.9995) return true;
    if (d < -0.05) return false;
    double size = c->reach * 1e-3 + 1e-6;
    // The edge it is at, or both of a corner's.
    for (int k = 0; k < 3; k++) {
        D3 a = AT(c->p, k), b = AT(c->p, (k + 1) % 3);
        if (!(dlen(dsub(at, convex_on_line(at, a, b))) < size) || !over->is[k]) continue;
        // Between the two ways out, seen along the edge.
        D3 along = dunit(dsub(b, a)), v = square_to(n, along), from = square_to(own, along), to = square_to(over->way[k], along);
        if (ddot(dcross(from, v), along) >= -0.02 && ddot(dcross(v, to), along) >= -0.02) return true;
    }
    return false;
}
bool terrain_under(Mem *m, const PhGround *g, D3 p, double *z) {
    PhLongs near = {0}; bool is = false;
    terrain_near(m, g, d3(p.c[0], p.c[1], g->lo.c[2] - 1.), p, &near);
#define SIDE(a, b) ((b.c[0] - a.c[0]) * (p.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (p.c[0] - a.c[0]))
    for (size_t i = 0; i < near.n; i++) {
        const D3 *t = AT(g->tris, near.p[i]).p.p; D3 a = t[0], b = t[1], c = t[2];
        double u = SIDE(b, c), v = SIDE(c, a), w = SIDE(a, b), s = u + v + w;
        if (fabs(s) < 1e-14 || !((u >= 0. && v >= 0. && w >= 0.) || (u <= 0. && v <= 0. && w <= 0.))) continue;
        double at = (u * a.c[2] + v * b.c[2] + w * c.c[2]) / s;
        if (at <= p.c[2] && (!is || at > *z)) { is = true; *z = at; }
    }
    return is;
}
