// src/forge/fasten.rs in C: `forge.fasten(a, b)` holds one part to another. It finds the faces of the first that lie on the second, goes
// round each a little in from its edge, puts one fastener in every corner and the rest evenly between, and leaves out those that would
// hold nothing. A band too narrow for two rows gets one down its middle.
#include "forge/in.h"
#include "base/sort.h"
#include "mesh/bvh.h"

static const float GAP = 0.0025f;                   // how far apart the two may be and still be said to touch, metres
static const float LARGEST = 3.40282346638528859812e38f;

typedef struct { Tri3s tris; V3s ways; Bvh tree; } Part;
typedef struct { V3 p; float a; } Bit;              // a place and how much there is of it
LIST(Bit, Bits);
LIST(Bits, Heaps);

static V3 over_tri(const Tri3 *t) { return cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])); }

/// Triangles as points, each face cut from its first corner.
static Tris tris_of(Mem *m, const Mesh *a) {
    Tris out = {0};
    for (size_t f = 0; f < faces_of(a); f++) { size_t i = AT(a->from, f), e = AT(a->from, f + 1); for (size_t k = i + 1; k + 1 < e; k++) PUSH(m, out, (Tri){{AT(a->corners, i), AT(a->corners, k), AT(a->corners, k + 1)}}); }
    return out;
}
static Part part_of(Mem *m, const Mesh *a, unsigned threads) {
    Tris t = tris_of(m, a);
    Tri3s tris = EACH_OF(Tri3s, q, t, (Tri3){{AT(a->at, q.v[0]), AT(a->at, q.v[1]), AT(a->at, q.v[2])}});
    return (Part){tris, LINE(tris.n, i, unit(over_tri(&tris.p[i]))), bvh_new(m, tris, threads)};
}

/// How thick the first is there, if the second is right under it and not over it.
static bool seat(const Part *a, const Part *b, V3 p, V3 n, float most_, float *out) {
    // One with no back (it lies on the other) is as thick as the way to what it lies on.
    Hit back, h; bool has = bvh_ray(&a->tree, sub(p, mul(n, 2e-5f)), neg(n), most_, &back);
    // From a little over it: what comes first must be the second's outer side, at its underside or somewhere in it.
    if (bvh_ray(&b->tree, add(p, mul(n, 1e-5f)), n, 0.02f, &h) && dot(AT(b->ways, h.tri), n) > 0.f) return false;
    if (!bvh_ray(&b->tree, p, neg(n), has ? back.t + GAP : most_ * 0.4f, &h)) return false;
    *out = has ? back.t : h.t;
    return dot(AT(b->ways, h.tri), n) > 0.2f;
}
static bool sits(const Part *a, const Part *b, V3 p, V3 n, float most_) { float t; return seat(a, b, p, n, most_, &t); }

/// A smooth face of it: its triangles, and the lines round it.
typedef struct { Ids tris; Rows loops; float area; } Face;
LIST(Face, FaceList);

static uint32_t root(Ids o, uint32_t x) { while (AT(o, x) != x) { AT(o, x) = AT(o, AT(o, x)); x = AT(o, x); } return x; }
/// The triangle on the edge from `a` to `b`, the last of those that have it so; -1 when none has.
static int64_t beside(Keyeds by, uint64_t a, uint64_t b) { uint64_t key = a << 32 | b; size_t i = PARTED(by.n, y, by.p[y].key < key); return i < by.n && by.p[i].key == key ? (int64_t)by.p[i].v : -1; }

static FaceList faces(Mem *m, const Mesh *a, V3s ways, unsigned threads) {
    Tris tris = tris_of(m, a); Keyeds all = {0}, spare = {0}, by = {0};
    for (size_t i = 0; i < tris.n; i++) for (int k = 0; k < 3; k++) PUSH(m, all, (Keyed){(uint64_t)tris.p[i].v[k] << 32 | tris.p[i].v[(k + 1) % 3], (uint32_t)i});
    sort_keyed(m, &all, &spare, threads);
    for (size_t i = 0; i < all.n; i++) if (i + 1 == all.n || all.p[i + 1].key != all.p[i].key) PUSH(m, by, all.p[i]);
    Ids of = MANY_OF(Ids, tris.n, i, (uint32_t)i);
    for (size_t e = 0; e < by.n; e++) {
        uint32_t i = by.p[e].v; int64_t j = beside(by, by.p[e].key & UINT32_MAX, by.p[e].key >> 32);
        if (j < 0 || !(dot(ways.p[i], AT(ways, j)) > 0.965f)) continue;
        uint32_t x = root(of, i), y = root(of, (uint32_t)j);
        AT(of, x > y ? x : y) = x < y ? x : y;
    }
    // By the least of their triangles, and that is where each begins.
    FaceList out = {0}; Ids which = MANY_OF(Ids, tris.n, i, UINT32_MAX);
    for (uint32_t i = 0; i < tris.n; i++) { uint32_t r = root(of, i); if (r == i) { AT(which, i) = (uint32_t)out.n; PUSH(m, out, (Face){0}); } }
    for (uint32_t i = 0; i < tris.n; i++) { Face *f = &AT(out, AT(which, root(of, i))); PUSH(m, f->tris, i); }
    for (size_t q = 0; q < out.n; q++) {
        Face *f = &out.p[q]; Keyeds next = {0};
        float area = -0.f;
        for (size_t e = 0; e < f->tris.n; e++) {
            uint32_t i = f->tris.p[e]; const uint32_t *t = tris.p[i].v;
            for (int k = 0; k < 3; k++) { int64_t j = beside(by, t[(k + 1) % 3], t[k]); if (j < 0 || root(of, (uint32_t)j) != root(of, i)) PUSH(m, next, (Keyed){t[k], t[(k + 1) % 3]}); }
            Tri3 c = {{AT(a->at, t[0]), AT(a->at, t[1]), AT(a->at, t[2])}};
            area += len(over_tri(&c)) / 2.f;
        }
        f->area = area;
        // Out of each corner the last found goes first.
        sort_keyed(m, &next, &spare, threads);
        Flags used = MANY_OF(Flags, next.n, i, (uint8_t)0);
        for (size_t first = 0; first < next.n; first++) {
            while (!used.p[first]) {
                uint64_t on = next.p[first].key, begun = on; V3s line = {0};
                for (;;) {
                    size_t lo = PARTED(next.n, y, next.p[y].key < on), hi = PARTED(next.n, y, next.p[y].key <= on);
                    while (hi > lo && used.p[hi - 1]) hi--;
                    if (hi == lo) break;
                    used.p[hi - 1] = 1;
                    PUSH(m, line, AT(a->at, on));
                    on = next.p[hi - 1].v;
                    if (on == begun) break;
                }
                if (line.n > 2) PUSH(m, f->loops, line);
            }
        }
    }
    return out;
}

/// Which side of a triangle is its longest: of two alike the later.
static int longest(const Tri3 *t) {
    int is = 0; float l[3];
    for (int k = 0; k < 3; k++) l[k] = len(sub(t->p[(k + 1) % 3], t->p[k]));
    for (int k = 1; k < 3; k++) if (rank(l[k]) >= rank(l[is])) is = k;
    return is;
}

/// A triangle halved until no side of it is longer than `fine`: the middle of each piece, and its area.
static void bits(Mem *m, Tri3s *todo, Tri3 one, float fine, Bits *out) {
    todo->n = 0;
    PUSH(m, *todo, one);
    while (todo->n) {
        Tri3 t = todo->p[--todo->n]; int k = longest(&t);
        V3 p = t.p[k], q = t.p[(k + 1) % 3], c = t.p[(k + 2) % 3];
        if (len(sub(q, p)) <= fine) { PUSH(m, *out, (Bit){mul(add(add(p, q), c), 1.f / 3.f), len(cross(sub(q, p), sub(c, p))) / 2.f}); continue; }
        V3 mid = lerp(p, q, 0.5f);
        PUSH(m, *todo, (Tri3){{p, mid, c}});
        PUSH(m, *todo, (Tri3){{mid, q, c}});
    }
}

typedef struct { int32_t c[3]; uint32_t i; } Cell;
LIST(Cell, Cells);
static int cell_order(const Cell *a, const int32_t c[3]) { for (int k = 0; k < 3; k++) if (a->c[k] != c[k]) return a->c[k] < c[k] ? -1 : 1; return 0; }

/// Places gathered with those next to them: a lath over three others lies on them in three.
static Heaps gathered(Mem *m, Bits l, float by) {
    Cells cells = MANY_OF(Cells, l.n, i, ({ V3 p = l.p[i].p; (Cell){{intf(floorf(X(p) / by)), intf(floorf(Y(p) / by)), intf(floorf(Z(p) / by))}, (uint32_t)i}; })), own = AGAIN(cells);
    SORTED(cells, a, b, cell_order(b, a->c) < 0);
    Flags used = MANY_OF(Flags, l.n, i, (uint8_t)0); Heaps out = {0}; Ids todo = {0};
    for (uint32_t first = 0; first < l.n; first++) {
        if (used.p[first]) continue;
        used.p[first] = 1;
        Bits one = {0};
        todo.n = 0;
        PUSH(m, todo, first);
        while (todo.n) {
            uint32_t i = todo.p[--todo.n]; const int32_t *k = own.p[i].c;
            PUSH(m, one, l.p[i]);
            for (int32_t x = -1; x <= 1; x++) for (int32_t y = -1; y <= 1; y++) for (int32_t z = -1; z <= 1; z++) {
                int32_t key[3] = {(int32_t)((uint32_t)k[0] + (uint32_t)x), (int32_t)((uint32_t)k[1] + (uint32_t)y), (int32_t)((uint32_t)k[2] + (uint32_t)z)};
                for (size_t c = PARTED(cells.n, e, cell_order(&cells.p[e], key) < 0); c < cells.n && !cell_order(&cells.p[c], key); c++) {
                    uint32_t j = cells.p[c].i;
                    if (!used.p[j] && len(sub(l.p[j].p, l.p[i].p)) <= by) { used.p[j] = 1; PUSH(m, todo, j); }
                }
            }
        }
        PUSH(m, out, one);
    }
    return out;
}

/// The nearest first, of two as near the one found first.
typedef struct { uint32_t near, i; } Next;
LIST(Next, Nexts);
static bool sooner(Next a, Next b) { return a.near != b.near ? a.near < b.near : a.i < b.i; }
static void heap_put(Mem *m, Nexts *h, Next x) { PUSH(m, *h, x); size_t i = h->n - 1; while (i && sooner(x, h->p[(i - 1) / 2])) { h->p[i] = h->p[(i - 1) / 2]; i = (i - 1) / 2; } h->p[i] = x; }
static Next heap_take(Nexts *h) {
    Next top = AT(*h, 0), x = h->p[--h->n]; size_t i = 0;
    for (;;) { size_t c = 2 * i + 1; if (c >= h->n) break; if (c + 1 < h->n && sooner(h->p[c + 1], h->p[c])) c++; if (!sooner(h->p[c], x)) break; h->p[i] = h->p[c]; i = c; }
    if (h->n) h->p[i] = x;
    return top;
}
static bool nearer(const Bvh *to, const Tri3 *t, float *best, uint32_t *out) {
    V3 mid = mul(add(add(t->p[0], t->p[1]), t->p[2]), 1.f / 3.f); float reach = 0.f; Near q;
    for (int k = 0; k < 3; k++) reach = mostf(reach, len(sub(t->p[k], mid)));
    if (!bvh_nearest(to, mid, *best + reach, &q)) return false;
    *best = leastf(*best, q.d);
    float l = mostf(q.d - reach, 0.f);
    memcpy(out, &l, 4);
    return q.d - reach < *best - 3e-4f;
}

/// How far apart two parts are where they are nearest, or no more than GAP: 0.3 mm near. By their faces, not their corners: a post
/// through a wall and two laths across each other have no corner near the other.
static float apart(Mem *m, const Part *a, const Part *b) {
    Box3 la = bvh_box(&a->tree), lb = bvh_box(&b->tree); float sum = -0.f;
    for (int k = 0; k < 3; k++) sum += sq(mostf(la.hi.c[k], lb.hi.c[k]) - leastf(la.lo.c[k], lb.lo.c[k]));
    // Halved where they come nearest, until what is left of a face is too small to come nearer than what was found.
    const Part *of = a->tris.n <= b->tris.n ? a : b, *to = of == a ? b : a;
    float best = sqrtf(sum) + 1.f; Tri3s todo = AGAIN(of->tris); Nexts next = {0}; uint32_t l;
    for (size_t i = 0; i < of->tris.n; i++) if (nearer(&to->tree, &todo.p[i], &best, &l)) heap_put(m, &next, (Next){l, (uint32_t)i});
    for (int q = 0; q < 200000 && next.n; q++) {
        Next x = heap_take(&next); float at; memcpy(&at, &x.near, 4);
        if (best <= GAP || at >= best - 3e-4f) break;
        Tri3 t = AT(todo, x.i); int k = longest(&t); V3 p = t.p[k], r = t.p[(k + 1) % 3], c = t.p[(k + 2) % 3], mid = lerp(p, r, 0.5f);
        FOR(Tri3, h, (Tri3){{p, mid, c}}, (Tri3){{mid, r, c}}) if (nearer(&to->tree, &h, &best, &l)) { heap_put(m, &next, (Next){l, (uint32_t)todo.n}); PUSH(m, todo, h); }
    }
    return best;
}

/// Nearest place of a lot of triangles, and the way out there.
static bool on(const Bvh *t, V3s ways, V3 p, float far, Out *out) { Near q; if (!bvh_nearest(t, p, far, &q)) return false; *out = (Out){q.at, AT(ways, q.tri)}; return true; }
static V3 side_of(V3 n) { return unit(cross(n, fabsf(Z(n)) < 0.9f ? AXIS_Z : AXIS_X)); }
static float round_of(V3s l) { float s = -0.f; for (size_t i = 0; i < l.n; i++) s += len(sub(l.p[(i + 1) % l.n], l.p[i])); return s; }

/// A weld: a bead laid in ripples, each over the one before it.
static void bead(Loft *k, V3s line, V3s up, float r) {
    Mem *m = k->m; size_t n = line.n; Floats far = {0}; float all = 0.f;
    PUSH(m, far, 0.f);
    for (size_t i = 1; i < n; i++) { all += len(sub(line.p[i], line.p[i - 1])); PUSH(m, far, all); }
    float pitch = r * 0.62f; size_t many = few(spot(ceilf(all / pitch * 3.f)), 6, 9000);
    Rows rings = ROWS(many + 1, i, ({
        float x = all * (float)i / (float)many; size_t j = few(PARTED(n, y, far.p[y] <= x), 1, n - 1);
        float u = withinf((x - far.p[j - 1]) / mostf(far.p[j] - far.p[j - 1], 1e-9f), 0.f, 1.f);
        V3 p = lerp(line.p[j - 1], line.p[j], u), o = unit(lerp(up.p[j - 1], up.p[j], u)), w = unit(sub(line.p[j], line.p[j - 1])), s = cross(o, w);
        // Swells and ends in a scallop.
        float ph = x / pitch - truncf(x / pitch), q = r * (0.93f + 0.12f * (1.f - ph) + 0.05f * sinf(floorf(x / pitch) * 2.4f)) * withinf((leastf(x, all - x) + r * 0.3f) / (r * 1.3f), 0.2f, 1.f);
        // Each ripple bends back at its sides.
        LINE(12, e, ({ float t = (float)e / 12.f * FTAU, b = sinf(t), a = cosf(t); add(sub(p, mul(w, a * a * q * 0.45f)), add(mul(s, a * q * 1.25f), mul(o, b * q * 0.62f))); })); }));
    loft_rings(k, rings, true, false, SMOOTH);
    loft_cap(k, rings.p[0], unit(sub(line.p[0], line.p[1])), SMOOTH);
    loft_cap(k, rings.p[many], unit(sub(line.p[n - 1], line.p[n - 2])), SMOOTH);
}

/// How far over the second a place is, and which way is out of it there.
static bool over(const Part *b, V3 p, float size, float *d, V3 *n) {
    Near q;
    if (!bvh_nearest(&b->tree, p, size * 0.25f, &q)) return false;
    *n = AT(b->ways, q.tri);
    V3 e = sub(p, q.at); float l = len(e);
    *d = dot(e, *n) < 0.f ? -l : l;
    return true;
}
static bool outside(const Tri3 *t, const Box3 *box) {
    for (int k = 0; k < 3; k++) {
        bool low = true, high = true;
        for (int i = 0; i < 3; i++) { low &= t->p[i].c[k] < box->lo.c[k] - 0.002f; high &= t->p[i].c[k] > box->hi.c[k] + 0.002f; }
        if (low || high) return true;
    }
    return false;
}
typedef struct { Tri3 t; uint32_t i; } Left;
LIST(Left, Lefts);
typedef struct { int64_t c[3]; } Knot;
typedef struct { V3 p[2]; Knot k[2]; uint32_t i; } Bond;
LIST(Bond, Bonds);
typedef struct { Knot k; uint32_t i; } Tail;
LIST(Tail, Tails);
static Knot knot(V3 p) { return (Knot){{whole((double)roundf(X(p) / 2e-5f)), whole((double)roundf(Y(p) / 2e-5f)), whole((double)roundf(Z(p) / 2e-5f))}}; }
static int knots(const Knot *a, const Knot *b) { for (int k = 0; k < 3; k++) if (a->c[k] != b->c[k]) return a->c[k] < b->c[k] ? -1 : 1; return 0; }
/// The first of the ends at a knot, and how many are there.
static size_t tails_at(Tails t, const Knot *k, size_t *n) { size_t a = PARTED(t.n, y, knots(&t.p[y].k, k) < 0), b = PARTED(t.n, y, knots(&t.p[y].k, k) <= 0); *n = b - a; return a; }

/// Where the first comes out of the second or stands on it, all the way round, and a bead laid along that.
static Why weld(Mem *m, const RFasten *f, const Part *a, const Part *b, float size, Loft *out) {
    const float OVER = 2e-4f;
    float r = f->r > 0. ? (float)f->r : withinf(size * 0.016f, 0.0012f, 0.008f), fine = mostf(size / 60.f, r); Box3 box = bvh_box(&b->tree);
    Lefts todo = {0}; Bonds lines = {0}; size_t looked = 0;
    for (size_t i = 0; i < a->tris.n; i++) if (!outside(&a->tris.p[i], &box)) PUSH(m, todo, (Left){a->tris.p[i], (uint32_t)i});
    while (todo.n) {
        Left x = todo.p[--todo.n]; const Tri3 *t = &x.t; Near q;
        if (++looked > 400000) return "fasten(): a weld round so fine a part is too much to follow: fewer triangles in it";
        int k = longest(t); V3 p = t->p[k], e = t->p[(k + 1) % 3]; float l = len(sub(e, p));
        // Nothing of the second is as near as it is long.
        if (!bvh_nearest(&b->tree, mul(add(add(t->p[0], t->p[1]), t->p[2]), 1.f / 3.f), l, &q)) continue;
        if (l > fine) {
            V3 mid = lerp(p, e, 0.5f), c = t->p[(k + 2) % 3];
            FOR(Tri3, h, (Tri3){{p, mid, c}}, (Tri3){{mid, e, c}}) if (!outside(&h, &box)) PUSH(m, todo, (Left){h, x.i});
            continue;
        }
        float d[3]; V3 n, cut[3]; bool all = true; int many = 0;
        for (int i = 0; i < 3 && all; i++) { all = over(b, t->p[i], size, &d[i], &n); if (all) d[i] -= OVER; }
        if (!all) continue;
        for (int i = 0; i < 3; i++) { int j = (i + 1) % 3; if ((d[i] < 0.f) != (d[j] < 0.f)) cut[many++] = lerp(t->p[i], t->p[j], d[i] / (d[i] - d[j])); }
        // Only where it goes on out of it, and not where the second itself ends.
        if (many == 2 && over(b, mul(add(cut[0], cut[1]), 0.5f), size, &d[0], &n) && fabsf(dot(n, AT(a->ways, x.i))) < 0.85f) {
            Bond y = {{cut[0], cut[1]}, {knot(cut[0]), knot(cut[1])}, x.i};
            if (knots(&y.k[0], &y.k[1])) PUSH(m, lines, y);
        }
    }
    // Joined end to end.
    SORTED(lines, x, y, ({ int c = knots(&y->k[0], &x->k[0]); c < 0 || (!c && knots(&y->k[1], &x->k[1]) < 0); }));
    Tails ends = {0};
    for (uint32_t i = 0; i < lines.n; i++) for (int k = 0; k < 2; k++) PUSH(m, ends, (Tail){lines.p[i].k[k], i});
    SORTED(ends, x, y, knots(&y->k, &x->k) < 0);
    Flags used = MANY_OF(Flags, lines.n, i, (uint8_t)0); Ids order = {0}; size_t n;
    // Loose ends first, then the closed ones.
    for (uint32_t i = 0; i < lines.n; i++) { bool loose = false; for (int k = 0; k < 2; k++) { tails_at(ends, &lines.p[i].k[k], &n); loose |= n == 1; } if (loose) PUSH(m, order, i); }
    for (uint32_t i = 0; i < lines.n; i++) PUSH(m, order, i);
    for (size_t o = 0; o < order.n; o++) {
        Bond x = lines.p[order.p[o]];
        if (used.p[order.p[o]]) continue;
        used.p[order.p[o]] = 1;
        tails_at(ends, &x.k[1], &n);
        int first = n == 1;
        V3s line = V3S(x.p[first], x.p[!first]); Ids of = KEPT(Ids, x.i, x.i); Knot start = x.k[first], last = x.k[!first];
        for (;;) {
            size_t at = tails_at(ends, &last, &n), i = 0;
            while (i < n && used.p[ends.p[at + i].i]) i++;
            if (i == n) break;
            uint32_t w = ends.p[at + i].i; const Bond *e = &lines.p[w]; int far = !knots(&e->k[0], &last);
            used.p[w] = 1;
            PUSH(m, line, e->p[far]); PUSH(m, of, e->i);
            last = e->k[far];
        }
        float all = -0.f;
        for (size_t i = 1; i < line.n; i++) all += len(sub(line.p[i], line.p[i - 1]));
        if (all < r * 3.f) continue;
        // Between the two, looking half way out of each.
        V3s up = LINE(line.n, i, ({ V3 w; float d; unit(add(over(b, line.p[i], size, &d, &w) ? w : AXIS_Z, AT(a->ways, of.p[i]))); }));
        V3s l = V3S(line.p[0]), u = V3S(up.p[0]);
        for (size_t i = 0; i < line.n; i++) if (len(sub(line.p[i], LAST(l))) > r * 0.5f) { PUSH(m, l, line.p[i]); PUSH(m, u, up.p[i]); }
        if (!knots(&start, &last)) { PUSH(m, l, line.p[0]); PUSH(m, u, up.p[0]); }
        if (l.n > 2) bead(out, l, u, r);
    }
    return loft_none(out) ? "fasten(): the first part comes out of the second nowhere, so there is no line to weld along: put it a little into it" : NULL;
}

typedef struct { Face f; float thick; Bits some; } Held;    // `some`: where it lies on it only here and there, those places
LIST(Held, Helds);
typedef struct { V3 p, in; } Rim;                           // on its edge, and the way inward there
LIST(Rim, Rims);
/// Everything that is asked again and again while fasteners are put on.
typedef struct { const Part *a, *b; const char *kind; float size, r, inset, every; V3s put; Loft *out; } Work;

/// A slot and a square head stand each its own way.
static V3 facing(const Work *w, V3 x, V3 n) {
    float k = !strcmp(w->kind, "slot") || !strcmp(w->kind, "square") ? (float)(((uint32_t)w->put.n * 2654435769u) >> 20) / 4096.f * FTAU : 0.f, s = sinf(k), c = cosf(k);
    return add(mul(x, c), mul(cross(n, x), s));
}
static void head(Mem *m, Work *w, V3 p, V3 n, V3 x) { fit_head(w->out, p, n, facing(w, x, n), w->r, (Text){w->kind, strlen(w->kind)}); PUSH(m, w->put, p); }
/// It must hold: the second right under it, all round its shank.
static bool holds(const Work *w, V3 p, V3 n, V3 x, V3 y) {
    FOR(V2, q, v2(0.f, 0.f), v2(0.6f, 0.f), v2(-0.6f, 0.f), v2(0.f, 0.6f), v2(0.f, -0.6f)) if (!sits(w->a, w->b, add(p, add(mul(x, X(q) * w->r), mul(y, Y(q) * w->r))), n, w->size * 0.5f)) return false;
    return true;
}
static bool crowded(const Work *w, V3 p, float near) { for (size_t i = 0; i < w->put.n; i++) if (len(sub(w->put.p[i], p)) < near) return true; return false; }

/// Across another: one in the middle of each place where they meet, two from corner to corner where there is room.
static void across(Mem *m, Work *w, const Bvh *tree, V3s ways, Bits some, float by) {
    EACH(Bits, l, gathered(m, some, by)) {
        float all = -0.f, xx = 0.f, xy = 0.f, yy = 0.f; V3 mid = NO_AXIS; Out c;
        for (size_t i = 0; i < l.n; i++) { all += l.p[i].a; mid = add(mid, mul(l.p[i].p, l.p[i].a)); }
        if (!on(tree, ways, mul(mid, 1.f / all), w->size, &c)) continue;
        V3 x = side_of(c.n), y = cross(c.n, x);
        for (size_t i = 0; i < l.n; i++) { V3 d = sub(l.p[i].p, c.p); float u = dot(d, x), v = dot(d, y), a = l.p[i].a; xx += u * u * a; xy += u * v * a; yy += v * v * a; }
        float turn = fabsf(xx - yy) + fabsf(xy) < 0.02f * (xx + yy) ? 0.f : 0.5f * atan2f(2.f * xy, xx - yy), s = sinf(turn), k = cosf(turn);
        V3 x1 = add(mul(x, k), mul(y, s)), y1 = sub(mul(y, k), mul(x, s));
        // Half as long and half as wide as a rectangle that lies so.
        float h = -0.f, wide = -0.f;
        for (size_t i = 0; i < l.n; i++) { V3 d = sub(l.p[i].p, c.p); h += sq(dot(d, x1)) * l.p[i].a; wide += sq(dot(d, y1)) * l.p[i].a; }
        h = sqrtf(3.f * h / all); wide = sqrtf(3.f * wide / all);
        size_t many = h < w->r * 5.f ? 1 : most_of(spot(ceilf(2.f * h / w->every)), 2);
        for (size_t i = 0; i < many; i++) {
            float u = many == 1 ? 0.f : h * (1.1f * (float)i / (float)(many - 1) - 0.55f), v = many > 1 && wide > w->r * 3.f ? wide * (i % 2 ? 0.45f : -0.45f) : 0.f; Out p;
            if (!on(tree, ways, add(c.p, add(mul(x1, u), mul(y1, v))), 0.02f, &p)) continue;
            if (crowded(w, p.p, w->r * 2.6f) || !holds(w, p.p, p.n, x1, y1)) continue;
            head(m, w, p.p, p.n, x1);
        }
    }
}

static float to_edge(Tri3s sides, V3 p) { float d = LARGEST; for (size_t i = 0; i < sides.n; i++) d = leastf(d, len(sub(p, nearest_on(p, &sides.p[i])))); return d; }
/// In from the edge, no farther than the middle of a narrow one.
static V3 inner(const Work *w, Rims pts, Tri3s sides, size_t reach, size_t i) {
    size_t n = pts.n;
    V3 way = add(pts.p[(i + n - reach) % n].in, pts.p[(i + reach) % n].in), best = pts.p[i].p; float had = 0.f;
    way = len(way) < 0.3f ? pts.p[i].in : mul(unit(way), 1.f / mostf(len(way) / 2.f, 0.5f));
    for (int k = 1; k <= 10; k++) {
        V3 q = add(pts.p[i].p, mul(way, w->inset * (float)k / 10.f)); float d = to_edge(sides, q);
        if (d < had * 0.999f) break;
        best = q; had = d;
    }
    return best;
}

typedef struct { uint32_t at; bool first; } Want;
LIST(Want, Wants);
static bool earlier(V3 b, V3 a) { return rank(Y(b)) != rank(Y(a)) ? rank(Y(b)) < rank(Y(a)) : rank(Z(b)) < rank(Z(a)); }

/// Along one line round a face.
static void round_one(Mem *m, Work *w, const Bvh *tree, V3s ways, Tri3s sides, V3s l, bool one, bool line) {
    size_t n = l.n; float round = round_of(l);
    // A hole for a staple, or a chip: nothing goes round that.
    if (!line && round < w->every * 1.2f && !one) return;
    // Cut fine, each with the way inward, and which of them are corners.
    Rims pts = {0}; float step = mostf(round / 600.f, 0.0012f);
    for (size_t i = 0; i < n; i++) {
        V3 p = l.p[i], q = l.p[(i + 1) % n]; size_t many = spot(mostf(ceilf(len(sub(q, p)) / step), 1.f)); Out up;
        if (!on(tree, ways, lerp(p, q, 0.5f), 0.05f, &up)) continue;
        V3 in = unit(cross(up.n, unit(sub(q, p))));
        for (size_t k = 0; k < many; k++) PUSH(m, pts, (Rim){lerp(p, q, (float)k / (float)many), in});
    }
    size_t all = pts.n;
    if (all < 3) return;
    // How sharp it turns within a little way of each place.
    size_t reach = few(spot(w->inset * 0.6f / step), 1, all / 6 + 1);
    Floats bent = FLOATS(all, i, acosf(withinf(dot(pts.p[(i + all - reach) % all].in, pts.p[(i + reach) % all].in), -1.f, 1.f)));
    Ids corners = {0};
    for (size_t i = 0; i < all; i++) {
        bool is = bent.p[i] > 0.6f;
        for (size_t k = 0; is && k <= 2 * reach; k++) { size_t j = (i + all + k - reach) % all; is = bent.p[j] < bent.p[i] - 1e-4f || (bent.p[j] <= bent.p[i] + 1e-4f && (j >= i || (i + all - j) % all > reach)); }
        if (is) PUSH(m, corners, (uint32_t)i);
    }
    // A plateau has one, in its middle.
    for (size_t i = 0; i < corners.n; i++) { size_t c = corners.p[i], k = 0; while (k < reach && fabsf(bent.p[(c + k + 1) % all] - bent.p[c]) < 1e-3f) k++; corners.p[i] = (uint32_t)((c + k / 2) % all); }
    SORTED(corners, x, y, *y < *x);
    size_t left = 0;
    for (size_t i = 0; i < corners.n; i++) if (!i || corners.p[i] != corners.p[left - 1]) corners.p[left++] = corners.p[i];
    corners.n = left;
    if (line) {
        Outs run = {0}; LIST(Outs, Runs); Runs runs = {0};
        for (size_t i = 0; i <= all; i++) {
            Out p;
            if (on(tree, ways, inner(w, pts, sides, reach, i % all), 0.02f, &p) && sits(w->a, w->b, p.p, p.n, w->size * 0.5f)) PUSH(m, run, p);
            else { if (run.n > 3) PUSH(m, runs, run); run = (Outs){0}; }
        }
        if (run.n > 3) PUSH(m, runs, run);
        EACH(Outs, q, runs) join_stitches(w->out, LINE(q.n, i, q.p[i].p), LINE(q.n, i, q.p[i].n), w->every, w->r);
        return;
    }
    // Evenly from corner to corner; one with none is begun where it is nearest the front.
    if (!corners.n) { uint32_t c = 0; for (uint32_t i = 1; i < all; i++) if (earlier(pts.p[i].p, pts.p[c].p)) c = i; PUSH(m, corners, c); }
    Ids want = AGAIN(corners);
    for (size_t k = 0; k < corners.n; k++) {
        size_t c = corners.p[k], to = corners.p[(k + 1) % corners.n], run = to > c ? to - c : to + all - c, many = spot(mostf(roundf(((float)run * round / (float)all) / w->every), 1.f));
        for (size_t j = 1; j < many; j++) PUSH(m, want, (uint32_t)((c + run * j / many) % all));
    }
    for (size_t k = 0; k < want.n; k++) {
        size_t i = want.p[k]; Out p;
        if (!on(tree, ways, inner(w, pts, sides, reach, i), 0.02f, &p)) continue;
        if (crowded(w, p.p, mostf(w->every * 0.45f, w->r * 2.6f))) continue;
        V3 x = unit(cross(p.n, pts.p[i].in));
        if (holds(w, p.p, p.n, x, pts.p[i].in)) head(m, w, p.p, p.n, x);
    }
}

Why fasten_make(Mem *m, const RFasten *f, const Mesh *one, const Mesh *two, unsigned threads, Mesh *made) {
    Mesh ta = mesh_triangulate(m, one), tb = mesh_triangulate(m, two), ma = mesh_weld(m, &ta, 1e-6f, threads), mb = mesh_weld(m, &tb, 1e-6f, threads);
    Part a = part_of(m, &ma, threads), b = part_of(m, &mb, threads); Loft out = loft_new(m);
    if (!a.tris.n || !b.tris.n) return "fasten(): one of the two is empty";
    Box3 box = {0};
    (void)mesh_box(&ma, &box);
    float size = len(sub(box.hi, box.lo)), near = apart(m, &a, &b);
    if (near > GAP) return solid_why(m, "fasten(): the first part does not lie on the second: they are %.1f mm apart where they are nearest", (double)(near * 1000.f));
    if (IS(f->kind, "weld")) { Why why = weld(m, f, &a, &b, size, &out); if (!why) *made = loft_mesh(&out, threads); return why; }
    // ---- the faces of the first that lie on the second
    bool line = IS(f->kind, "stitches");
    Helds held = {0}; float all = -0.f, most_ = 0.f;
    for (size_t i = 0; i < a.tris.n; i++) all += len(over_tri(&a.tris.p[i])) / 2.f;
    float fine = mostf(size / 40.f, sqrtf(all / 6000.f)); Bits l = {0}; Tri3s todo = {0};
    EACH(Face, q, faces(m, &ma, a.ways, threads)) {
        float sum = 0.f, half = -0.f, far = 0.f, t; LIST(V2, Thick); Thick thick = {0}; Bits lies = {0};
        for (size_t e = 0; e < q.tris.n; e++) {
            uint32_t i = q.tris.p[e];
            l.n = 0;
            bits(m, &todo, a.tris.p[i], fine, &l);
            for (size_t k = 0; k < l.n; k++) if (seat(&a, &b, l.p[k].p, a.ways.p[i], size * 0.5f, &t)) { sum += l.p[k].a; PUSH(m, thick, v2(t, l.p[k].a)); PUSH(m, lies, l.p[k]); }
        }
        if (sum < q.area * (line ? 0.12f : 0.01f)) continue;
        if (line || sum > q.area * 0.5f) lies = (Bits){0};
        SORTED(thick, x, y, rank(X(*y)) < rank(X(*x)));
        for (size_t i = 0; i < thick.n; i++) half += Y(thick.p[i]);
        half = half / 2.f; t = 0.002f;
        for (size_t i = 0; i < thick.n; i++) { far += Y(thick.p[i]); if (far >= half) { t = X(thick.p[i]); break; } }
        PUSH(m, held, (Held){q, t, lies});
        most_ = mostf(most_, q.area);
    }
    size_t kept = 0;
    for (size_t i = 0; i < held.n; i++) if (held.p[i].f.area > most_ * 0.04f) held.p[kept++] = held.p[i];
    held.n = kept;
    if (!held.n) return "fasten(): no face of the first part lies on the second with its other side free: the first is what is laid on (a band, a hinge, a plate), the second what it is held to";
    // ---- how large, how far in, how far apart
    float thin = LARGEST, wide = 0.f, whole = -0.f;
    for (size_t i = 0; i < held.n; i++) {
        const Face *q = &held.p[i].f; float round = -0.f;
        thin = leastf(thin, held.p[i].thick);
        for (size_t k = 0; k < q->loops.n; k++) { float r = round_of(q->loops.p[k]); round += r; whole += r; }
        wide = mostf(wide, 2.f * q->area / mostf(round, 1e-6f));
    }
    int is = WHICH(f->kind, "nails", "screws", "bolts", "roses", "studs");
    static const char *const HEADS[] = {"dome", "beaten", "slot", "hex", "rose", "flat"};
    Work w = {.a = &a, .b = &b, .kind = HEADS[is + 1], .size = size, .out = &out};
    float r = w.r = f->r > 0. ? (float)f->r : line ? 0.0005f : leastf(withinf(thin * 1.5f, 0.0016f, is == 0 || is == 1 ? 0.0055f : 0.012f), wide * 0.22f);
    w.inset = f->inset > 0. ? (float)f->inset : line ? withinf(wide * 0.12f, 0.0018f, 0.006f) : mostf(r * 2.6f, wide * 0.16f);
    float every = w.every = f->every > 0. ? (float)f->every : line ? 0.0042f : mostf(r * 15.f, wide * 0.7f);
    if (f->at.n) {
        for (size_t i = 0; i < f->at.n; i++) {
            D3 p = f->at.p[i]; Out q;
            if (!on(&a.tree, a.ways, v3((float)p.c[0], (float)p.c[1], (float)p.c[2]), mostf(size, 0.1f), &q)) return "fasten() `at`: a place of it is far from the first part";
            head(m, &w, q.p, q.n, side_of(q.n));
        }
        *made = loft_mesh(&out, threads);
        return NULL;
    }
    if (whole / every > 4000.f) return solid_why(m, "fasten(): one every %s m is %zu of them; at most 4000: a larger every=", solid_real32(m, every), spot(whole / every));
    EACH(Held, h, held) {
        Tri3s own = EACH_OF(Tri3s, i, h.f.tris, a.tris.p[i]), sides = {0}; V3s ways = EACH_OF(V3s, i, h.f.tris, a.ways.p[i]); Bvh tree = bvh_new(m, own, threads);
        if (h.some.n) { across(m, &w, &tree, ways, h.some, fine * 1.7f); continue; }
        EACH(V3s, q, h.f.loops) for (size_t i = 0; i < q.n; i++) { V3 e = q.p[(i + 1) % q.n]; PUSH(m, sides, (Tri3){{q.p[i], e, e}}); }
        EACH(V3s, q, h.f.loops) round_one(m, &w, &tree, ways, sides, q, h.f.loops.n <= 1, line);
    }
    if (loft_none(&out)) return solid_why(m, "fasten(): there is no room for %.*s of r=%.4f m on what lies on the second part: a smaller r= or inset=", (int)f->kind.n, f->kind.p, (double)r);
    *made = loft_mesh(&out, threads);
    return NULL;
}
