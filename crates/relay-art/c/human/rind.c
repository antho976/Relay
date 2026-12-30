#include "human/rind.h"
#include "base/sort.h"
#include <stdlib.h>

static inline Edge edge(uint32_t a, uint32_t b) { return a < b ? (Edge){{a, b}} : (Edge){{b, a}}; }
static inline uint64_t key(Edge e) { return (uint64_t)e.v[0] << 32 | e.v[1]; }
static inline bool mid_line(const Rind *r, uint32_t v) { return fabsf(AT(r->at, v).c[0]) < 1e-7f; }
static inline bool has(Tri t, uint32_t v) { return t.v[0] == v || t.v[1] == v || t.v[2] == v; }
static V3 normal(const Rind *r, Tri t) {
    V3 a = AT(r->at, t.v[0]), b = AT(r->at, t.v[1]), c = AT(r->at, t.v[2]);
    return cross(sub(b, a), sub(c, a));
}
/// Keeps those of its triangles that are not in `gone`.
static void drop(Rind *r, Flags gone) {
    size_t k = 0;
    for (size_t i = 0; i < r->tris.n; i++) if (!AT(gone, i)) AT(r->tris, k++) = AT(r->tris, i);
    r->tris.n = k;
}
Rind rind_copy(Mem *m, const Rind *r) {
    Rind o = {0};
    SIZED(m, o.at, r->at.n);
    copy(o.at.p, r->at.p, r->at.n * sizeof *r->at.p);
    SIZED(m, o.tris, r->tris.n);
    copy(o.tris.p, r->tris.p, r->tris.n * sizeof *r->tris.p);
    return o;
}

// ---- out of the field
enum { B = 8 };
typedef struct { const FleshField *f; const RindRoom *r; size_t n[3]; float *grid; } Cutting;
static V3 to_room(const RindRoom *r, V3 q) { return add(r->at, add(mul(r->axes[0], q.c[0]), add(mul(r->axes[1], q.c[1]), mul(r->axes[2], q.c[2])))); }
static void cut_slabs(void *of, size_t from, size_t to) {
    const Cutting *c = of;
    const RindRoom *r = c->r;
    const size_t *n = c->n;
    for (size_t bz = from; bz < to; bz++) for (size_t by = 0; by < n[1] / B; by++) for (size_t bx = 0; bx < n[0] / B; bx++) {
        struct { size_t c[3], b; } some[32] = {{{0, 0, 0}, B}};
        size_t left = 1;
        while (left) {
            size_t x0 = SPOT(some, --left).c[0], y0 = SPOT(some, left).c[1], z0 = SPOT(some, left).c[2], b = SPOT(some, left).b;
            float half = ((float)b - 1.f) / 2.f * r->cell;
            V3 at = to_room(r, v3((float)(bx * B + x0) * r->cell, (float)(by * B + y0) * r->cell, (float)(bz * B + z0) * r->cell));
            float d = flesh_at(c->f, add(at, sub(to_room(r, v3(half, half, half)), r->at)));
            // No skin can be in a block whose middle is this far from it; one nearer is looked at by its halves.
            if (b > 1 && fabsf(d) <= r->cell * (float)b * 1.7f) {
                size_t h = b / 2;
                for (size_t k = 0; k < 8; k++, left++) {
                    SPOT(some, left).c[0] = x0 + (k & 1) * h;
                    SPOT(some, left).c[1] = y0 + (k >> 1 & 1) * h;
                    SPOT(some, left).c[2] = z0 + (k >> 2) * h;
                    SPOT(some, left).b = h;
                }
                continue;
            }
            for (size_t z = z0; z < z0 + b; z++) for (size_t y = y0; y < y0 + b; y++) {
                float *row = c->grid + (((bz * B + z) * n[1] + by * B + y) * n[0] + bx * B + x0);
                for (size_t x = 0; x < b; x++) row[x] = d;
            }
        }
    }
}
const char *rind_roomy(Mem *m, Box3 all, float cell) {
    const V3 d = sub(all.hi, all.lo);
    if ((double)d.c[0] / (double)cell * ((double)d.c[1] / (double)cell) * ((double)d.c[2] / (double)cell) <= 2e9) return NULL;
    return rig_words(m, "with what is added to it, it takes up %.4g x %.4g x %.4g m: r=, at= and melt= are in metres, melt=.02 is usual", (double)d.c[0], (double)d.c[1], (double)d.c[2]);
}
Rind rind_of(Mem *m, const FleshField *f, const RindRoom *r, unsigned threads) {
    Cutting c = {.f = f, .r = r};
    double all = 1.;
    for (int k = 0; k < 3; k++) { c.n[k] = (place((double)ceilf(r->size.c[k] / r->cell)) + 2 + B - 1) / B * B; all *= (double)c.n[k]; }
    if (!(all < 4e9)) give_up("a grid too large for a part of a body");
    Floats grid = {0};
    SIZED(m, grid, c.n[0] * c.n[1] * c.n[2]);
    c.grid = grid.p;
    share(c.n[2] / B, 1, threads, cut_slabs, &c);
    V3s at = {0};
    Quads quads = {0};
    grow_net(m, grid, c.n, v3(0.f, 0.f, 0.f), r->cell, &at, &quads, threads);
    grow_whole(m, &at, &quads, (V3s){0});
    Rind o = {.at = at};
    for (size_t i = 0; i < at.n; i++) AT(o.at, i) = to_room(r, AT(at, i));
    SIZED(m, o.tris, quads.n * 2);
    for (size_t i = 0; i < quads.n; i++) {
        const uint32_t *q = AT(quads, i).v;
        AT(o.tris, i * 2) = (Tri){{q[0], q[1], q[2]}};
        AT(o.tris, i * 2 + 1) = (Tri){{q[0], q[2], q[3]}};
    }
    return o;
}

// ---- its rims
LIST(uint64_t, Longs);
typedef struct { uint64_t e; Edge way; } Side;
LIST(Side, Sides);
static int by_side(const void *a, const void *b) { uint64_t x = ((const Side *)a)->e, y = ((const Side *)b)->e; return (x > y) - (x < y); }
Edges rind_rims(Mem *m, const Rind *r) {
    Sides all = {0};
    Edges out = {0};
    SIZED(m, all, r->tris.n * 3);
    for (size_t t = 0; t < r->tris.n; t++) for (size_t k = 0; k < 3; k++) {
        uint32_t a = AT(r->tris, t).v[k], b = AT(r->tris, t).v[(k + 1) % 3];
        AT(all, t * 3 + k) = (Side){key(edge(a, b)), {{a, b}}};
    }
    if (all.n) qsort(all.p, all.n, sizeof *all.p, by_side);
    for (size_t i = 0, j; i < all.n; i = j) {
        for (j = i + 1; j < all.n && AT(all, j).e == AT(all, i).e; j++) {}
        if (j == i + 1) PUSH(m, out, AT(all, i).way);
    }
    return out;
}
Ids rind_compact(Mem *m, Rind *r) {
    Ids to = {0};
    V3s at = {0};
    SIZED(m, to, r->at.n);
    FILL(to, UINT32_MAX);
    for (size_t t = 0; t < r->tris.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t *v = &AT(r->tris, t).v[k], *w = &AT(to, *v);
        if (*w == UINT32_MAX) { *w = (uint32_t)at.n; PUSH(m, at, AT(r->at, *v)); }
        *v = *w;
    }
    r->at = at;
    return to;
}

// ---- cut along a line
static V3 put_on(PlaceNumber s, V3 p) {
    V3 g;
    for (int k = 0; k < 3; k++) {
        V3 a = p, b = p;
        a.c[k] += 1e-4f;
        b.c[k] -= 1e-4f;
        g.c[k] = (number_at(s, a) - number_at(s, b)) / 2e-4f;
    }
    float l = dot(g, g);
    return l > 1e-3f ? sub(p, mul(g, number_at(s, p) / l)) : p;
}
typedef struct { Mem *m; Rind *r; PlaceNumber s; Floats d; Map3 made; } Scoring;
static uint32_t parted(Scoring *c, uint32_t a, uint32_t b) {
    Edge e = edge(a, b);
    uint32_t v = map_get(&c->made, e.v[0], e.v[1], 0);
    if (v != UINT32_MAX) return v;
    float p = AT(c->d, e.v[0]), q = AT(c->d, e.v[1]);
    v = (uint32_t)c->r->at.n;
    V3 at = put_on(c->s, lerp(AT(c->r->at, e.v[0]), AT(c->r->at, e.v[1]), p / (p - q)));
    PUSH(c->m, c->r->at, at);
    map_set(c->m, &c->made, e.v[0], e.v[1], 0, v);
    return v;
}
typedef struct { const V3 *at; float *out; PlaceNumber s; } Asking;
static void ask_all(void *of, size_t from, size_t to) { const Asking *a = of; for (size_t i = from; i < to; i++) a->out[i] = number_at(a->s, a->at[i]); }
static Floats asked(Mem *m, V3s at, PlaceNumber s, unsigned threads) {
    Floats d = {0};
    SIZED(m, d, at.n);
    share(at.n, 256, threads, ask_all, &(Asking){at.p, d.p, s});
    return d;
}
void rind_score(Mem *m, Rind *r, PlaceNumber s, float snap, Flags *over, Flags *on, unsigned threads) {
    Scoring c = {.m = m, .r = r, .s = s, .d = asked(m, r->at, s, threads)};
    for (size_t i = 0; i < r->at.n; i++) if (fabsf(AT(c.d, i)) < snap) { AT(r->at, i) = put_on(s, AT(r->at, i)); AT(c.d, i) = 0.f; }
    Tris tris = {0};
    *over = (Flags){0};
    for (size_t i = 0; i < r->tris.n; i++) {
        Tri t = AT(r->tris, i);
        float v[3];
        for (int k = 0; k < 3; k++) v[k] = AT(c.d, t.v[k]);
        if ((v[0] >= 0.f && v[1] >= 0.f && v[2] >= 0.f) || (v[0] <= 0.f && v[1] <= 0.f && v[2] <= 0.f)) {
            PUSH(m, *over, v[0] + v[1] + v[2] > 0.f);
            PUSH(m, tris, t);
            continue;
        }
        if (isnan(v[0]) || isnan(v[1]) || isnan(v[2])) {
            // The cut ends in this one: at most the edge it comes in by is parted.
            int k = 0;
            while (k < 3 && !(v[k] * v[(k + 1) % 3] < 0.f)) k++;
            if (k == 3) { PUSH(m, tris, t); PUSH(m, *over, true); continue; }
            uint32_t a = t.v[k], b = t.v[(k + 1) % 3], z = t.v[(k + 2) % 3], mid = parted(&c, a, b);
            PUSH(m, tris, (Tri){{a, mid, z}});
            PUSH(m, tris, (Tri){{mid, b, z}});
            PUSH(m, *over, true);
            PUSH(m, *over, true);
            continue;
        }
        for (int side = 0; side < 2; side++) {
            bool up = side == 0;
            uint32_t poly[6];
            size_t n = 0;
            for (int k = 0; k < 3; k++) {
                uint32_t a = t.v[k], b = t.v[(k + 1) % 3];
                float x = v[k], y = v[(k + 1) % 3];
                if (x == 0.f || (x > 0.f) == up) SPOT(poly, n++) = a;
                if (x * y < 0.f) SPOT(poly, n++) = parted(&c, a, b);
            }
            // Of a corner cut's four sides, the shorter way across.
            if (n == 4 && len(sub(AT(r->at, poly[1]), AT(r->at, poly[3]))) < len(sub(AT(r->at, poly[0]), AT(r->at, poly[2])))) {
                uint32_t first = poly[0];
                poly[0] = poly[1], poly[1] = poly[2], poly[2] = poly[3], poly[3] = first;
            }
            for (size_t k = 2; k < n; k++) { PUSH(m, tris, (Tri){{poly[0], SPOT(poly, k - 1), SPOT(poly, k)}}); PUSH(m, *over, up); }
        }
    }
    r->tris = tris;
    *on = (Flags){0};
    SIZED(m, *on, r->at.n);
    for (size_t i = 0; i < r->at.n; i++) AT(*on, i) = i >= c.d.n || AT(c.d, i) == 0.f;
}
void rind_keep(Mem *m, Rind *r, PlaceNumber s, float snap, unsigned threads) {
    Flags over, on;
    rind_score(m, r, s, snap, &over, &on, threads);
    for (size_t i = 0; i < over.n; i++) AT(over, i) = !AT(over, i);
    drop(r, over);
    rind_compact(m, r);
}

// ---- sewn to another
LIST(Ids, Loops);
static int by_id(const void *a, const void *b) { uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b; return (x > y) - (x < y); }
/// Its rims near a plane, each in order.
static Loops loops(Mem *m, const Rind *r, PlaceNumber s, float near) {
    Edges rims = rind_rims(m, r);
    Ids next = {0}, from = {0};
    Flags ends = {0};
    SIZED(m, next, r->at.n);
    FILL(next, UINT32_MAX);
    SIZED(m, ends, r->at.n);
    FILL(ends, 0);
    // The middle of a half skin is open too, and is not of the rim.
    size_t n = 0;
    for (size_t i = 0; i < rims.n; i++) {
        Edge e = AT(rims, i);
        if ((mid_line(r, e.v[0]) && mid_line(r, e.v[1])) || !(fabsf(number_at(s, AT(r->at, e.v[0]))) < near) || !(fabsf(number_at(s, AT(r->at, e.v[1]))) < near)) continue;
        AT(rims, n++) = e;
        AT(next, e.v[0]) = e.v[1];
        AT(ends, e.v[1]) = 1;
    }
    rims.n = n;
    // Open ones start where nothing leads to; closed ones anywhere, the same each time.
    for (size_t i = 0; i < n; i++) if (!AT(ends, AT(rims, i).v[0])) PUSH(m, from, AT(rims, i).v[0]);
    size_t open = from.n;
    if (open) qsort(from.p, open, sizeof *from.p, by_id);
    for (size_t i = 0; i < n; i++) PUSH(m, from, AT(rims, i).v[0]);
    if (n) qsort(from.p + open, n, sizeof *from.p, by_id);
    Loops all = {0};
    for (size_t i = 0; i < from.n; i++) {
        uint32_t a = AT(from, i);
        if (AT(next, a) == UINT32_MAX) continue;
        Ids out = {0};
        PUSH(m, out, a);
        for (uint32_t v; (v = AT(next, AT(out, out.n - 1))) != UINT32_MAX;) {
            AT(next, AT(out, out.n - 1)) = UINT32_MAX;
            PUSH(m, out, v);
            if (v == a) break;
        }
        if (out.n > 2) PUSH(m, all, out);
    }
    return all;
}
static bool shut(Ids l) { return AT(l, 0) == AT(l, l.n - 1); }
static float apart(const Rind *r, uint32_t a, const Rind *o, uint32_t b) { return len(sub(AT(r->at, a), AT(o->at, b))); }
static float long_of(const Rind *r, Ids l) { float s = -0.f; for (size_t i = 1; i < l.n; i++) s += apart(r, AT(l, i - 1), r, AT(l, i)); return s; }
static Ids taken(Loops *l, size_t i) { Ids x = AT(*l, i); AT(*l, i) = AT(*l, l->n - 1); l->n--; return x; }
/// Closes all its rims near a plane but the longest: what a fold of flesh leaves open where the plane cuts it. On half a body the one that
/// is kept goes from the middle to the middle, and none that closes on itself does, however long.
void rind_cap_loose(Mem *m, Rind *r, PlaceNumber s, float near) {
    Loops all = loops(m, r, s, near);
    if (!all.n) return;
    size_t best = 0;
    for (size_t i = 1; i < all.n; i++) {
        bool a = !shut(AT(all, best)), b = !shut(AT(all, i));
        if (a < b || (a == b && rank(long_of(r, AT(all, best))) <= rank(long_of(r, AT(all, i))))) best = i;
    }
    taken(&all, best);
    for (size_t i = 0; i < all.n; i++) {
        Ids l = AT(all, i);
        size_t from = shut(l);
        V3 mid = {{0}};
        for (size_t k = from; k < l.n; k++) mid = add(mid, AT(r->at, AT(l, k)));
        mid = mul(mid, 1.f / (float)(l.n - from));
        if (!from) mid.c[0] = 0.f;
        uint32_t c = (uint32_t)r->at.n;
        PUSH(m, r->at, mid);
        for (size_t k = 1; k < l.n; k++) PUSH(m, r->tris, (Tri){{AT(l, k), AT(l, k - 1), c}});
    }
}
/// How far one rim is from another, about.
static float rims_apart(const Rind *r, Ids a, const Rind *o, Ids b) {
    size_t step = a.n / 24 > 1 ? a.n / 24 : 1;
    float s = -0.f;
    for (size_t i = 0; i < a.n; i += step) {
        float d = 3.40282347e+38f;
        for (size_t k = 0; k < b.n; k++) d = leastf(d, apart(r, AT(a, i), o, AT(b, k)));
        s += d;
    }
    return s;
}
const char *rind_sew(Mem *m, Rind *r, const Rind *o, PlaceNumber s, float near) {
    static const char *const no_match = "two parts of the body meet in rims that do not match";
    Loops mine = loops(m, r, s, near), theirs = loops(m, o, s, near);
    if (!mine.n || !theirs.n) return "two parts of the body do not meet";
    Rind plain;
    if (mine.n != theirs.n || (mine.n == 1 && shut(AT(mine, 0)) != shut(AT(theirs, 0)))) {
        // A fold that only grazes the plane has a rim in one of the two and none in the other: each is closed by itself, and
        // the long ones, which go round the whole limb, are sewn.
        plain = rind_copy(m, o);
        rind_cap_loose(m, r, s, near);
        rind_cap_loose(m, &plain, s, near);
        o = &plain;
        mine = loops(m, r, s, near), theirs = loops(m, o, s, near);
        if (mine.n != 1 || theirs.n != 1) return no_match;
    }
    uint32_t base = (uint32_t)r->at.n;
    for (size_t i = 0; i < o->at.n; i++) PUSH(m, r->at, AT(o->at, i));
    for (size_t i = 0; i < o->tris.n; i++) { const uint32_t *t = AT(o->tris, i).v; PUSH(m, r->tris, (Tri){{t[0] + base, t[1] + base, t[2] + base}}); }
    for (size_t l = 0; l < mine.n; l++) {
        // The one that lies along it, whose points are nearest.
        Ids a = AT(mine, l);
        if (!theirs.n) break;
        size_t best = 0;
        for (size_t i = 1; i < theirs.n; i++) if (rank(rims_apart(r, a, o, AT(theirs, i))) < rank(rims_apart(r, a, o, AT(theirs, best)))) best = i;
        Ids was = taken(&theirs, best), b = {0};
        // The other's runs the other way.
        for (size_t i = was.n; i-- > 0;) PUSH(m, b, AT(was, i));
        if (shut(a) != shut(b)) return no_match;
        if (shut(a)) {
            V3 first = AT(r->at, AT(a, 0));
            size_t n = b.n - 1, k = 0;
            for (size_t i = 1; i < n; i++) if (rank(len(sub(AT(o->at, AT(b, i)), first))) < rank(len(sub(AT(o->at, AT(b, k)), first)))) k = i;
            Ids turned = {0};
            for (size_t i = 0; i <= n; i++) PUSH(m, turned, AT(b, (i + k) % n));
            b = turned;
        }
        for (size_t i = 0; i < b.n; i++) AT(b, i) += base;
        for (size_t i = 0, j = 0; i + 1 < a.n || j + 1 < b.n;) {
            bool step = j + 1 == b.n || (i + 1 < a.n && apart(r, AT(a, i + 1), r, AT(b, j)) <= apart(r, AT(a, i), r, AT(b, j + 1)));
            if (step) { PUSH(m, r->tris, (Tri){{AT(a, i + 1), AT(a, i), AT(b, j)}}); i++; }
            else { PUSH(m, r->tris, (Tri){{AT(a, i), AT(b, j), AT(b, j + 1)}}); j++; }
        }
    }
    return 0;
}
LIST(double, Doubles);
typedef struct { const Rind *r; PlaceNumber size; Doubles out; } Counting;
static double count_of(const Rind *r, PlaceNumber size, size_t i) {
    const uint32_t *t = AT(r->tris, i).v;
    V3 a = AT(r->at, t[0]), b = AT(r->at, t[1]), c = AT(r->at, t[2]);
    float h = number_at(size, mul(add(a, add(b, c)), 1.f / 3.f));
    return (double)(len(cross(sub(b, a), sub(c, a))) * 0.5f / (0.433f * h * h));
}
static void count_some(void *of, size_t from, size_t to) { Counting *w = of; for (size_t i = from; i < to; i++) AT(w->out, i) = count_of(w->r, w->size, i); }
float rind_count(const Rind *r, PlaceNumber size) {
    double s = 0.;
    for (size_t i = 0; i < r->tris.n; i++) s += count_of(r, size, i);
    return (float)s;
}
float rind_count_on(Mem *m, const Rind *r, PlaceNumber size, unsigned threads) {
    Counting w = {.r = r, .size = size};
    SIZED(m, w.out, r->tris.n);
    share(r->tris.n, 256, threads, count_some, &w);
    double s = 0.;
    for (size_t i = 0; i < w.out.n; i++) s += AT(w.out, i);
    return (float)s;
}

// ---- made even
typedef struct { float l; Edge e; bool is; } Short;
LIST(Short, Shorts);
static float edge_long(const Rind *r, Edge e) { return apart(r, e.v[0], r, e.v[1]); }
static uint32_t middle_of(const Map3 *made, Tri t, size_t k) { Edge e = edge(t.v[k], t.v[(k + 1) % 3]); return map_get(made, e.v[0], e.v[1], 0); }
/// The edges round the triangles, three to each, that are too long, or too short: worked out by all threads, then put close.
typedef struct { const Rind *r; Floats want; Flags stay; bool longer; Shorts all; } Edging;
static void edges_some(void *of, size_t from, size_t to) {
    const Edging *w = of;
    for (size_t i = from; i < to; i++) for (size_t k = 0; k < 3; k++) {
        Edge e = edge(AT(w->r->tris, i).v[k], AT(w->r->tris, i).v[(k + 1) % 3]);
        float least_ = leastf(AT(w->want, e.v[0]), AT(w->want, e.v[1])), l = edge_long(w->r, e);
        bool is;
        if (w->longer) is = !(AT(w->stay, e.v[0]) && AT(w->stay, e.v[1])) && l > 1.4f * least_;
        else { l /= least_; is = l < 0.72f; }
        AT(w->all, i * 3 + k) = (Short){l, e, is};
    }
}
static Shorts uneven_edges(Mem *m, const Rind *r, Floats want, Flags stay, bool longer, unsigned threads) {
    Edging w = {.r = r, .want = want, .stay = stay, .longer = longer};
    SIZED(m, w.all, r->tris.n * 3);
    share(r->tris.n, 512, threads, edges_some, &w);
    size_t n = 0;
    for (size_t i = 0; i < w.all.n; i++) if (AT(w.all, i).is) AT(w.all, n++) = AT(w.all, i);
    w.all.n = n;
    return w.all;
}
static void split(Mem *m, Rind *r, Floats *want, Flags stay, unsigned threads) {
    Shorts wide = uneven_edges(m, r, *want, stay, true, threads);
    Keyeds sorted = {0}, spare = {0};
    SIZED(m, sorted, wide.n);
    for (size_t i = 0; i < wide.n; i++) AT(sorted, i) = (Keyed){key(AT(wide, i).e), 0};
    sort_keyed(m, &sorted, &spare, threads);
    Map3 made = {0};
    map_room(m, &made, sorted.n);
    for (size_t i = 0; i < sorted.n; i++) {
        uint64_t e = AT(sorted, i).key;
        if (i && e == AT(sorted, i - 1).key) continue;
        uint32_t a = (uint32_t)(e >> 32), b = (uint32_t)e;
        V3 mid = lerp(AT(r->at, a), AT(r->at, b), 0.5f);
        map_set(m, &made, a, b, 0, (uint32_t)r->at.n);
        PUSH(m, r->at, mid);
        float w = (AT(*want, a) + AT(*want, b)) / 2.f;
        PUSH(m, *want, w);
    }
    Tris tris = {0};
    for (size_t i = 0; i < r->tris.n; i++) {
        Tri t = AT(r->tris, i);
        uint32_t x[3];
        size_t n = 0, one = 3, none = 3;
        for (size_t k = 0; k < 3; k++) {
            x[k] = middle_of(&made, t, k);
            if (x[k] != UINT32_MAX) { n++; if (one == 3) one = k; } else if (none == 3) none = k;
        }
        if (n == 0) PUSH(m, tris, t);
        else if (n == 1) {
            uint32_t a = t.v[one], b = t.v[(one + 1) % 3], c = t.v[(one + 2) % 3];
            PUSH(m, tris, (Tri){{a, x[one], c}});
            PUSH(m, tris, (Tri){{x[one], b, c}});
        } else if (n == 2) {
            // The corner between the two, then the four sided rest.
            uint32_t a = t.v[none], b = t.v[(none + 1) % 3], c = t.v[(none + 2) % 3], p = x[(none + 1) % 3], q = x[(none + 2) % 3];
            PUSH(m, tris, (Tri){{p, c, q}});
            bool near = apart(r, a, r, p) < apart(r, b, r, q);
            PUSH(m, tris, near ? (Tri){{a, b, p}} : (Tri){{a, b, q}});
            PUSH(m, tris, near ? (Tri){{a, p, q}} : (Tri){{b, p, q}});
        } else {
            PUSH(m, tris, (Tri){{t.v[0], x[0], x[2]}});
            PUSH(m, tris, (Tri){{x[0], t.v[1], x[1]}});
            PUSH(m, tris, (Tri){{x[2], x[1], t.v[2]}});
            PUSH(m, tris, (Tri){{x[0], x[1], x[2]}});
        }
    }
    r->tris = tris;
}
/// The triangles at each point: of[from[v]] up to of[from[v + 1]].
typedef struct { Ids from, of; } Fans;
static Fans fans(Mem *m, const Rind *r) {
    Fans f = {0};
    Ids next = {0};
    SIZED(m, f.from, r->at.n + 1);
    FILL(f.from, 0);
    for (size_t i = 0; i < r->tris.n; i++) for (int k = 0; k < 3; k++) AT(f.from, AT(r->tris, i).v[k] + 1)++;
    for (size_t i = 0; i < r->at.n; i++) AT(f.from, i + 1) += AT(f.from, i);
    SIZED(m, next, f.from.n);
    copy(next.p, f.from.p, next.n * sizeof *next.p);
    SIZED(m, f.of, r->tris.n * 3);
    for (size_t i = 0; i < r->tris.n; i++) for (int k = 0; k < 3; k++) AT(f.of, AT(next, AT(r->tris, i).v[k])++) = (uint32_t)i;
    return f;
}

/// A point's triangles as a chain of their corners (three times the triangle and which of it): two points become one by joining chains.
typedef struct { Ids first, next; } Chains;
static void ring(Mem *m, const Rind *r, const Chains *c, uint32_t v, Ids *out) {
    out->n = 0;
    for (uint32_t x = AT(c->first, v); x != UINT32_MAX; x = AT(c->next, x)) for (int k = 0; k < 3; k++) {
        uint32_t w = AT(r->tris, x / 3).v[k];
        if (w == v) continue;
        size_t i = 0;
        while (i < out->n && AT(*out, i) != w) i++;
        if (i == out->n) PUSH(m, *out, w);
    }
}
static bool among(Ids l, uint32_t v) { for (size_t i = 0; i < l.n; i++) if (AT(l, i) == v) return true; return false; }
/// Closes edges much shorter than wanted, the shortest first. Says whether it did many.
static bool close_up(Mem *m, Rind *r, Floats want, Flags stay, unsigned threads) {
    Chains c = {0};
    SIZED(m, c.first, r->at.n);
    FILL(c.first, UINT32_MAX);
    SIZED(m, c.next, r->tris.n * 3);
    for (size_t i = r->tris.n * 3; i-- > 0;) { uint32_t *f = &AT(c.first, AT(r->tris, i / 3).v[i % 3]); AT(c.next, i) = *f; *f = (uint32_t)i; }
#define FAR(a, b) (apart(r, a, r, b) / leastf(AT(want, a), AT(want, b)))
    Shorts all = uneven_edges(m, r, want, stay, false, threads);
    // By their length, and those as long by their ends: sorted by the ends first, which the second sorting keeps.
    Keyeds by = {0}, spare = {0};
    SIZED(m, by, all.n);
    for (size_t i = 0; i < all.n; i++) AT(by, i) = (Keyed){key(AT(all, i).e), (uint32_t)i};
    sort_keyed(m, &by, &spare, threads);
    for (size_t i = 0; i < by.n; i++) AT(by, i).key = (uint32_t)rank(AT(all, AT(by, i).v).l) ^ 0x80000000u;
    sort_keyed(m, &by, &spare, threads);
    Flags dead = {0};
    SIZED(m, dead, r->tris.n);
    FILL(dead, 0);
    Ids ra = {0}, rb = {0};
    size_t done = 0;
    for (size_t i = 0; i < by.n; i++) {
        const Short *is = &AT(all, AT(by, i).v), *was_ = i ? &AT(all, AT(by, i - 1).v) : NULL;
        uint32_t a = is->e.v[0], b = is->e.v[1];
        if (was_ && key(is->e) == key(was_->e) && is->l == was_->l) continue;
        if (AT(c.first, a) == UINT32_MAX || AT(c.first, b) == UINT32_MAX || FAR(a, b) >= 0.72f) continue;
        bool sa = mid_line(r, a), sb = mid_line(r, b);
        size_t both = 0;
        for (uint32_t x = AT(c.first, a); x != UINT32_MAX; x = AT(c.next, x)) both += has(AT(r->tris, x / 3), b);
        if (both != (sa && sb ? 1 : 2)) continue;
        ring(m, r, &c, a, &ra);
        ring(m, r, &c, b, &rb);
        // Closing it may not pinch the skin: the two share only the points across the edge.
        size_t shared = 0;
        for (size_t k = 0; k < ra.n; k++) shared += among(rb, AT(ra, k));
        if (shared != both) continue;
        bool ha = AT(stay, a), hb = AT(stay, b);
        if ((ha && hb) || ((ha || hb) && sa != sb && (ha ? sb : sa))) continue;
        V3 to = ha || hb ? AT(r->at, ha ? a : b) : sa == sb ? lerp(AT(r->at, a), AT(r->at, b), 0.5f) : AT(r->at, sa ? a : b);
        float most_ = leastf(AT(want, a), AT(want, b));
        bool ok = true;
        for (size_t k = 0; ok && k < ra.n + rb.n; k++) {
            uint32_t v = k < ra.n ? AT(ra, k) : AT(rb, k - ra.n);
            ok = v == a || v == b || !(len(sub(AT(r->at, v), to)) > 1.36f * leastf(most_, AT(want, v)));
        }
        // Nor may the skin go through from the middle over it to the middle under it, or it has its mirror's in its own place there: the thin
        // end of a tail became a ribbon.
        if (sa != sb) for (size_t k = 0, n = sa ? rb.n : ra.n; ok && k < n; k++) { uint32_t v = sa ? AT(rb, k) : AT(ra, k); ok = v == (sa ? a : b) || !mid_line(r, v) || among(sa ? ra : rb, v); }
        for (int side = 0; ok && side < 2; side++) for (uint32_t x = AT(c.first, side ? b : a); ok && x != UINT32_MAX; x = AT(c.next, x)) {
            Tri v = AT(r->tris, x / 3);
            if (has(v, a) && has(v, b)) continue;
            V3 was = normal(r, v), p[3];
            for (int k = 0; k < 3; k++) p[k] = v.v[k] == a || v.v[k] == b ? to : AT(r->at, v.v[k]);
            ok = dot(unit(was), unit(cross(sub(p[1], p[0]), sub(p[2], p[0])))) > 0.5f || len(was) < 1e-12f;
        }
        if (!ok) continue;
        AT(r->at, a) = to;
        AT(stay, a) = ha || hb;
        for (uint32_t x = AT(c.first, a); x != UINT32_MAX; x = AT(c.next, x)) if (has(AT(r->tris, x / 3), b)) AT(dead, x / 3) = 1;
        uint32_t *end = &AT(c.first, a);
        while (*end != UINT32_MAX) end = &AT(c.next, *end);
        *end = AT(c.first, b);
        AT(c.first, b) = UINT32_MAX;
        // What is dead goes out of the chains of all it touched: the two that are one now, and those across the edge.
        for (size_t k = 0; k <= ra.n; k++) {
            uint32_t v = k < ra.n ? AT(ra, k) : a;
            if (v == b || (k < ra.n && !among(rb, v))) continue;
            for (uint32_t *x = &AT(c.first, v); *x != UINT32_MAX;) if (AT(dead, *x / 3)) *x = AT(c.next, *x); else x = &AT(c.next, *x);
        }
        for (uint32_t x = AT(c.first, a); x != UINT32_MAX; x = AT(c.next, x)) AT(r->tris, x / 3).v[x % 3] = a;
        done++;
    }
#undef FAR
    drop(r, dead);
    return done * 40 > r->at.n;
}

typedef struct { const Rind *r; Keyeds on; } Siding;
static void sides_some(void *of, size_t from, size_t to) {
    const Siding *w = of;
    for (size_t i = from; i < to; i++) { const uint32_t *t = AT(w->r->tris, i).v; for (size_t k = 0; k < 3; k++) AT(w->on, i * 3 + k) = (Keyed){key(edge(t[k], t[(k + 1) % 3])), (uint32_t)i}; }
}
/// All its edges, each once for every triangle that has it: by their ends, then by the triangle.
static Keyeds sides_of(Mem *m, const Rind *r, unsigned threads) {
    Siding w = {.r = r};
    Keyeds spare = {0};
    SIZED(m, w.on, r->tris.n * 3);
    share(r->tris.n, 1024, threads, sides_some, &w);
    sort_keyed(m, &w.on, &spare, threads);
    return w.on;
}
static float corner_at(const Rind *r, uint32_t o, uint32_t a, uint32_t b) {
    V3 p = AT(r->at, o);
    return acosf(withinf(dot(unit(sub(AT(r->at, a), p)), unit(sub(AT(r->at, b), p))), -1.f, 1.f));
}
static uint32_t third(Tri t, uint32_t a, uint32_t b) { for (int k = 0; k < 3; k++) if (t.v[k] != a && t.v[k] != b) return t.v[k]; return UINT32_MAX; }
/// Turns edges so that points have six neighbours, or, at the `last`, so that corners are wide.
static void turn(Mem *m, Rind *r, bool last, Flags stay, unsigned threads) {
    Keyeds on = sides_of(m, r, threads);
    LIST(int32_t, Counts);
    Counts many = {0};
    Flags rim = {0}, hot = {0};
    SIZED(m, many, r->at.n);
    FILL(many, 0);
    SIZED(m, rim, r->at.n);
    FILL(rim, 0);
    SIZED(m, hot, r->tris.n);
    FILL(hot, 0);
    Map3 known = {0};                                               // 1 for an edge there is, 0 for one there was
    map_room(m, &known, r->tris.n * 2);
    for (size_t i = 0, j; i < on.n; i = j) {
        uint64_t e = AT(on, i).key;
        for (j = i + 1; j < on.n && AT(on, j).key == e; j++) {}
        uint32_t a = (uint32_t)(e >> 32), b = (uint32_t)e;
        AT(many, a)++;
        AT(many, b)++;
        map_set(m, &known, a, b, 0, 1);
        if (j != i + 2) AT(rim, a) = AT(rim, b) = 1;
    }
    for (size_t i = 0, j; i < on.n; i = j) {
        uint64_t e = AT(on, i).key;
        for (j = i + 1; j < on.n && AT(on, j).key == e; j++) {}
        if (j != i + 2) continue;
        uint32_t a = (uint32_t)(e >> 32), b = (uint32_t)e, t = AT(on, i).v, u = AT(on, i + 1).v;
        if (AT(hot, t) || AT(hot, u) || (AT(stay, a) && AT(stay, b))) continue;
        Tri *one = &AT(r->tris, t), *two = &AT(r->tris, u);
        uint32_t c = third(*one, a, b), d = third(*two, a, b);
        if (c == UINT32_MAX || d == UINT32_MAX || c == d) continue;
        Edge across = edge(c, d);
        if (mid_line(r, c) && mid_line(r, d)) continue;
        if (map_get(&known, across.v[0], across.v[1], 0) == 1) continue;
        // (x, y) as the first triangle has it.
        bool as = false;
        for (int k = 0; k < 3; k++) as |= one->v[k] == a && one->v[(k + 1) % 3] == b;
        uint32_t x = as ? a : b, y = as ? b : a;
        bool better;
        if (last) better = corner_at(r, c, a, b) + corner_at(r, d, a, b) > 3.14159265358979323846f + 0.02f;
        else {
            uint32_t v[4] = {a, b, c, d};
            int32_t then = 0, now = 0;
            for (int k = 0; k < 4; k++) {
                int32_t n = AT(many, v[k]) - (AT(rim, v[k]) ? 4 : 6), w = n + (k < 2 ? -1 : 1);
                now += n * n;
                then += w * w;
            }
            better = then < now;
        }
        if (!better) continue;
        Tri p = {{c, x, d}}, q = {{d, y, c}};
        V3 no = normal(r, *one), nu = normal(r, *two), up = unit(add(no, nu)), np = normal(r, p), nq = normal(r, q);
        if (dot(unit(np), up) < 0.8f || dot(unit(nq), up) < 0.8f || dot(unit(no), unit(nu)) < 0.8f) continue;
        *one = p;
        *two = q;
        AT(hot, t) = AT(hot, u) = 1;
        map_set(m, &known, a, b, 0, 0);
        map_set(m, &known, across.v[0], across.v[1], 0, 1);
        AT(many, a)--, AT(many, b)--, AT(many, c)++, AT(many, d)++;
    }
}

/// What the grid makes of things too thin for it or too near each other, put right before they are made even. Where two lips or two folds come
/// within a cell of each other, the skins of both are joined along an edge: four faces have it. There each gets an edge of its own, so that what
/// is flesh stays with its flesh and the air goes between.
static void unglue(Mem *m, Rind *r, const FleshField *f, unsigned threads) {
    enum { MOST = 8 };
    // Where a thing is hardly a cell across, as at the end of a tail, an edge goes from the middle over it to the middle under it: it is led
    // round its side.
    Keyeds all = sides_of(m, r, threads);
    Flags cut = {0};
    SIZED(m, cut, r->tris.n);
    FILL(cut, 0);
    for (size_t i = 0; i + 1 < all.n; i++) {
        const uint64_t e = AT(all, i).key;
        const uint32_t a = (uint32_t)(e >> 32), b = (uint32_t)e;
        if ((i && AT(all, i - 1).key == e) || AT(all, i + 1).key != e || (i + 2 < all.n && AT(all, i + 2).key == e) || !mid_line(r, a) || !mid_line(r, b) || AT(cut, AT(all, i).v) || AT(cut, AT(all, i + 1).v)) continue;
        const V3 p = AT(r->at, a), q = AT(r->at, b);
        const float l = len(sub(p, q));
        const V3 in = lerp(p, q, 0.5f), side = flesh_onto(f, v3(0.4f * l, in.c[1], in.c[2]), 0.05f * l, 0.5f * l, 4);
        // Through the thick of it, that is, and its side right beside it: between two lips it goes through air, or along a skin.
        if (!(flesh_at(f, in) < -0.3f * l) || !(side.c[0] > 0.2f * l) || !(hypotf(side.c[1] - in.c[1], side.c[2] - in.c[2]) < 0.25f * l)) continue;
        const uint32_t mid = (uint32_t)r->at.n;
        PUSH(m, r->at, side);
        for (size_t k = 0; k < 2; k++) {
            const uint32_t t = AT(all, i + k).v, c = third(AT(r->tris, t), a, b);
            Tri one = AT(r->tris, t), two = one;
            if (c == UINT32_MAX) continue;
            for (int w = 0; w < 3; w++) { if (one.v[w] == b) one.v[w] = mid; if (two.v[w] == a) two.v[w] = mid; }
            AT(r->tris, t) = one;
            PUSH(m, r->tris, two);
            AT(cut, t) = 1;
        }
    }
    for (int round = 0, some = 1; some && round < 6; round++) {
        Keyeds on = sides_of(m, r, threads);
        Flags hot = {0};
        SIZED(m, hot, r->tris.n);
        FILL(hot, 0);
        some = 0;
        for (size_t i = 0, j; i < on.n; i = j) {
            const uint64_t e = AT(on, i).key;
            for (j = i + 1; j < on.n && AT(on, j).key == e; j++) {}
            const size_t n = j - i;
            if (n < 4 || n > MOST || n % 2) continue;
            const uint32_t a = (uint32_t)(e >> 32), b = (uint32_t)e;
            const V3 p = AT(r->at, a), way = unit(sub(AT(r->at, b), p));
            struct { float turn; uint32_t face; bool along; } by[MOST];
            V3 x = {{0}}, y = {{0}};
            bool ok = true;
            for (size_t k = 0; k < n; k++) {
                const uint32_t f = AT(on, i + k).v, c = third(AT(r->tris, f), a, b);
                ok = ok && !AT(hot, f) && c != UINT32_MAX;
                if (!ok) break;
                V3 d = sub(AT(r->at, c), p);
                d = sub(d, mul(way, dot(d, way)));
                if (!k) x = unit(d), y = cross(way, x);
                const Tri t = AT(r->tris, f);
                bool along = false;
                for (int q = 0; q < 3; q++) along |= t.v[q] == a && t.v[(q + 1) % 3] == b;
                const float turn = atan2f(dot(d, y), dot(d, x));
                size_t at = k;
                while (at > 0 && SPOT(by, at - 1).turn > turn) { SPOT(by, at) = SPOT(by, at - 1); at--; }
                SPOT(by, at).turn = turn, SPOT(by, at).face = f, SPOT(by, at).along = along;
            }
            for (size_t k = 0; ok && k < n; k++) ok = SPOT(by, k).along != SPOT(by, (k + 1) % n).along;
            if (!ok) continue;
            // Flesh is between a face that goes back along the edge and the next one round it.
            for (size_t k = 0; k < n; k++) if (!SPOT(by, k).along) {
                const uint32_t mid = (uint32_t)r->at.n;
                PUSH(m, r->at, lerp(AT(r->at, a), AT(r->at, b), 0.5f));
                for (size_t q = 0; q < 2; q++) {
                    const uint32_t f = SPOT(by, (k + q) % n).face, c = third(AT(r->tris, f), a, b), from = q ? a : b, to = q ? b : a;
                    AT(r->tris, f) = (Tri){{from, mid, c}};
                    PUSH(m, r->tris, (Tri){{mid, to, c}});
                    AT(hot, f) = 1;
                }
            }
            some = 1;
        }
    }
    // A place where two sheets still meet in a point is one of each.
    Fans of_each = fans(m, r);
    const size_t many = r->at.n;
    for (uint32_t v = 0; v < many; v++) {
        const uint32_t from = AT(of_each.from, v), n = AT(of_each.from, v + 1) - from;
        uint8_t of[64] = {0};
        if (n < 2 || n > 64) continue;
        uint8_t sheets = 0;
        for (uint32_t i = 0; i < n; i++) if (!SPOT(of, i)) {
            SPOT(of, i) = ++sheets;
            for (bool more = true; more;) {
                more = false;
                for (uint32_t k = 0; k < n; k++) for (uint32_t q = 0; SPOT(of, k) == sheets && q < n; q++) if (!SPOT(of, q)) {
                    const Tri s = AT(r->tris, AT(of_each.of, from + k)), t = AT(r->tris, AT(of_each.of, from + q));
                    int same = 0;
                    for (int w = 0; w < 3; w++) same += has(t, s.v[w]);
                    if (same > 1) SPOT(of, q) = sheets, more = true;
                }
            }
        }
        for (uint8_t s = 2; s <= sheets; s++) {
            const uint32_t own = (uint32_t)r->at.n;
            PUSH(m, r->at, AT(r->at, v));
            for (uint32_t i = 0; i < n; i++) if (SPOT(of, i) == s) { uint32_t *t = AT(r->tris, AT(of_each.of, from + i)).v; for (int k = 0; k < 3; k++) if (t[k] == v) t[k] = own; }
        }
    }
}

typedef struct { V3 c; float h; } Mid;
LIST(Mid, Mids);
typedef struct { const Rind *r; const FleshField *f; PlaceNumber size; Flags stay; bool quick, rough; Floats want; Fans fans; Mids mids; V3s out; } Relax;
static void mids_of(void *of, size_t from, size_t to) {
    Relax *x = of;
    for (size_t i = from; i < to; i++) {
        const uint32_t *t = AT(x->r->tris, i).v;
        V3 c = mul(add(add(add(v3(0.f, 0.f, 0.f), AT(x->r->at, t[0])), AT(x->r->at, t[1])), AT(x->r->at, t[2])), 1.f / 3.f);
        AT(x->mids, i) = (Mid){c, x->quick ? (AT(x->want, t[0]) + AT(x->want, t[1]) + AT(x->want, t[2])) / 3.f : number_at(x->size, c)};
    }
}
static V3 relaxed(const Relax *x, uint32_t v) {
    const Rind *r = x->r;
    V3 p = AT(r->at, v), sum = {{0}}, up = {{0}};
    uint32_t from = AT(x->fans.from, v), to = AT(x->fans.from, v + 1);
    if (from == to || AT(x->stay, v)) return p;
    bool mid = mid_line(r, v);
    float all = 0.f;
    for (uint32_t i = from; i < to; i++) {
        uint32_t k = AT(x->fans.of, i);
        Tri t = AT(r->tris, k);
        V3 n = normal(r, t);
        up = add(up, n);
        if (mid) {
            // Only its neighbours in the middle count, or it would be drawn in.
            for (int j = 0; j < 3; j++) if (t.v[j] != v && mid_line(r, t.v[j])) { sum = add(sum, AT(r->at, t.v[j])); all += 1.f; }
        } else {
            // The larger a triangle is for its place, the more it draws.
            Mid c = AT(x->mids, k);
            float w = len(n) / (c.h * c.h) + 1e-6f;
            sum = add(sum, mul(c.c, w));
            all += w;
        }
    }
    if (all <= 0.f) return p;
    up = unit(up);
    V3 d = mul(sub(mul(sum, 1.f / all), p), mid ? 0.4f : 0.7f);
    d = sub(d, mul(up, dot(d, up)));
    float h = x->quick ? AT(x->want, v) : number_at(x->size, p);
    V3 q = flesh_onto(x->f, add(p, d), h * 0.08f, h * 0.5f, x->rough ? 1 : 3);
    if (mid) q.c[0] = 0.f;
    return q;
}
static void relax_some(void *of, size_t from, size_t to) { Relax *x = of; for (size_t v = from; v < to; v++) AT(x->out, v) = relaxed(x, (uint32_t)v); }

static Flags held_of(Mem *m, const Rind *r, const Map3 *held) {
    Flags k = {0};
    SIZED(m, k, r->at.n);
    for (size_t i = 0; i < r->at.n; i++) AT(k, i) = held && held->n && map_get3(held, AT(r->at, i)) != UINT32_MAX;
    return k;
}
void rind_even(Mem *to, Rind *r, const FleshField *f, PlaceNumber size, size_t rounds, const Map3 *held, bool quick, unsigned threads) {
    // Each round leaves several times the skin behind; what it was before belongs to who gave it.
    Mem own, *m = &own;
    mem_open(m);
    Rind o = {0};
    SIZED(m, o.at, r->at.n);
    for (size_t i = 0; i < r->at.n; i++) AT(o.at, i) = AT(r->at, i);
    SIZED(m, o.tris, r->tris.n);
    for (size_t i = 0; i < r->tris.n; i++) AT(o.tris, i) = AT(r->tris, i);
    *r = o;
    unglue(m, r, f, threads);
    for (size_t i = 0; i < rounds; i++) {
        Floats want = asked(m, r->at, size, threads);
        // While it is much too fine there is nothing to split.
        if (i > 1) split(m, r, &want, held_of(m, r, held), threads);
        Flags stay = held_of(m, r, held);
        for (int k = 0; k < (i < 2 ? 6 : 2); k++) {
            Mem step;
            mem_open(&step);
            const bool more = close_up(&step, r, want, stay, threads);
            mem_close(&step);
            if (!more) break;
        }
        Mem step;
        mem_open(&step);
        turn(&step, r, i + 2 >= rounds, stay, threads);
        mem_close(&step);
        // Each point slid toward the middle of its triangles, along the skin; `quick`: by the sizes its points already have, and set on the
        // skin roughly where there is another round.
        Relax x = {.r = r, .f = f, .size = size, .stay = stay, .quick = quick, .rough = quick && i + 2 < rounds, .want = want, .fans = fans(m, r)};
        SIZED(m, x.mids, r->tris.n);
        share(r->tris.n, 256, threads, mids_of, &x);
        SIZED(m, x.out, r->at.n);
        share(r->at.n, 64, threads, relax_some, &x);
        r->at = x.out;
        if (i < 3) rind_compact(m, r);
        MEM_SIFT(m, MEM_ROOT(*r));
    }
    size_t left = 0;
    for (size_t i = 0; i < r->tris.n; i++) { Tri t = AT(r->tris, i); if (!(mid_line(r, t.v[0]) && mid_line(r, t.v[1]) && mid_line(r, t.v[2]))) AT(r->tris, left++) = t; }
    r->tris.n = left;
    rind_compact(m, r);
    MEM_KEEP(to, m, MEM_ROOT(*r));
}

// ---- what lies folded back on its neighbours
static float right(const Rind *r, V3s up, Tri t) {
    V3 a = {{0}};
    for (int k = 0; k < 3; k++) a = add(a, AT(up, t.v[k]));
    return dot(unit(normal(r, t)), unit(a));
}
typedef struct { uint32_t t[2]; } TwoOf;
LIST(TwoOf, TwosOf);
#define NONE UINT32_MAX
#define MANY (UINT32_MAX - 1)
/// A thin triangle whose point slid past its long side is put right by the other way across the two. Says whether any was.
static bool turn_over(Mem *m, Rind *r, V3s up, EdgeStays fixed) {
    Ids bad = {0};
    for (size_t i = 0; i < r->tris.n; i++) if (right(r, up, AT(r->tris, i)) < 0.25f) PUSH(m, bad, (uint32_t)i);
    if (!bad.n) return false;
    // Where two sheets touch, as between two toes, an edge has four faces: no two of them are turned, for they may be of different sheets.
    Map3 by = {0};
    TwosOf two = {0};
    Flags hot = {0};
    SIZED(m, hot, r->tris.n);
    FILL(hot, 0);
    for (size_t i = 0; i < r->tris.n * 3; i++) {
        const uint32_t *t = AT(r->tris, i / 3).v;
        Edge e = edge(t[i % 3], t[(i + 1) % 3]);
        uint32_t at = map_get(&by, e.v[0], e.v[1], 0);
        if (at == NONE) { map_set(m, &by, e.v[0], e.v[1], 0, (uint32_t)two.n); PUSH(m, two, (TwoOf){{(uint32_t)(i / 3), NONE}}); continue; }
        uint32_t *x = &AT(two, at).t[1];
        *x = *x == NONE ? (uint32_t)(i / 3) : MANY;
    }
    bool did = false;
    for (size_t i = 0; i < bad.n; i++) {
        uint32_t t = AT(bad, i);
        if (AT(hot, t)) continue;
        Tri v = AT(r->tris, t);
        float l[3];
        int side[3] = {0, 1, 2};
        for (int k = 0; k < 3; k++) l[k] = apart(r, v.v[k], r, v.v[(k + 1) % 3]);
        for (int a = 1; a < 3; a++) for (int b = a; b > 0 && rank(l[side[b]]) > rank(l[side[b - 1]]); b--) { int s = side[b]; side[b] = side[b - 1]; side[b - 1] = s; }
        for (int j = 0; j < 3; j++) {
            int k = side[j];
            uint32_t x = v.v[k], y = v.v[(k + 1) % 3], c = v.v[(k + 2) % 3];
            Edge e = edge(x, y);
            TwoOf p = AT(two, map_get(&by, e.v[0], e.v[1], 0));
            if (p.t[1] == NONE || p.t[1] == MANY) continue;
            uint32_t u = p.t[0] == t ? p.t[1] : p.t[0], d = third(AT(r->tris, u), x, y);
            if (d == UINT32_MAX || AT(hot, u) || c == d) continue;
            Edge across = edge(c, d);
            if (map_get(&by, across.v[0], across.v[1], 0) != NONE || fixed.is(fixed.of, AT(r->at, x), AT(r->at, y))) continue;
            Tri a = {{c, x, d}}, b = {{d, y, c}};
            bool ma = mid_line(r, c) && mid_line(r, d);
            if (ma && (mid_line(r, x) || mid_line(r, y))) continue;
            float now = leastf(right(r, up, v), right(r, up, AT(r->tris, u))), then = leastf(right(r, up, a), right(r, up, b));
            if (!(then > now + 0.05f)) continue;
            AT(r->tris, t) = a;
            AT(r->tris, u) = b;
            AT(hot, t) = AT(hot, u) = 1;
            map_set(m, &by, across.v[0], across.v[1], 0, (uint32_t)two.n);
            PUSH(m, two, (TwoOf){{t, u}});
            did = true;
            break;
        }
    }
    return did;
}

typedef struct { const uint32_t *p; size_t n; } Fan;
static Fan fan(const Fans *f, uint32_t v) { uint32_t a = AT(f->from, v), n = AT(f->from, v + 1) - a; return (Fan){SPAN(f->of, a, n), n}; }
/// The other two of a triangle, in its order.
static bool rest_of(Tri t, uint32_t v, uint32_t out[2]) { for (int k = 0; k < 3; k++) if (t.v[k] == v) { out[0] = t.v[(k + 1) % 3]; out[1] = t.v[(k + 2) % 3]; return true; } return false; }
/// The triangles of two points' fans that would lie on each other, back to back, were `b` put into `a`: they go with it.
static void flat(Mem *m, const Rind *r, Fan fa, Fan fb, uint32_t a, uint32_t b, Ids *out) {
    out->n = 0;
    for (size_t i = 0; i < fa.n; i++) {
        Tri t = AT(r->tris, fa.p[i]);
        uint32_t p[2], q[2];
        if (has(t, b) || !rest_of(t, a, p)) continue;
        for (size_t k = 0; k < fb.n; k++) {
            Tri u = AT(r->tris, fb.p[k]);
            if (has(u, a) || !rest_of(u, b, q) || p[0] != q[1] || p[1] != q[0]) continue;
            PUSH(m, *out, fa.p[i]);
            PUSH(m, *out, fb.p[k]);
            break;
        }
    }
}
static Tri put_in(Tri t, uint32_t b, uint32_t a) { for (int k = 0; k < 3; k++) if (t.v[k] == b) t.v[k] = a; return t; }
/// Whether triangles go round a point once, and close.
static bool circles(uint32_t v, Tris f) {
    if (!f.n) return false;
    uint32_t first = UINT32_MAX, p[2], q[2];
    for (size_t i = 0; i < f.n; i++) {
        if (!rest_of(AT(f, i), v, p)) return false;
        for (size_t k = 0; k < i; k++) if (rest_of(AT(f, k), v, q) && q[0] == p[0]) return false;
        if (p[0] < first) first = p[0];
    }
    uint32_t at = first;
    size_t n = 0;
    while (n < f.n) {
        size_t i = 0;
        while (i < f.n && !(rest_of(AT(f, i), v, p) && p[0] == at)) i++;
        if (i == f.n) break;
        at = p[1];
        n++;
        if (at == first) break;
    }
    return at == first && n == f.n;
}
static void round_of(Mem *m, const Rind *r, Fan f, uint32_t v, Ids *out) {
    out->n = 0;
    for (size_t i = 0; i < f.n; i++) for (int k = 0; k < 3; k++) { uint32_t w = AT(r->tris, f.p[i]).v[k]; if (w != v && !among(*out, w)) PUSH(m, *out, w); }
}
typedef struct { Mem *m; Rind *r; V3s up; EdgeStays fixed; Fans f; Ids flat, ra, rb; Tris fan; } Shedding;
/// Whether `b` can go into `a`, which stays where it is: one in the middle, or on a line that stays, only into another such.
static bool goes_in(Shedding *s, uint32_t a, uint32_t b) {
    const Rind *r = s->r;
    V3 pa = AT(r->at, a), pb = AT(r->at, b);
    if ((mid_line(r, b) && !mid_line(r, a)) || (s->fixed.is(s->fixed.of, pb, pb) && !s->fixed.is(s->fixed.of, pa, pb))) return false;
    Fan fa = fan(&s->f, a), fb = fan(&s->f, b);
    flat(s->m, r, fa, fb, a, b, &s->flat);
    if (!s->flat.n) {
        size_t shared = 0, same = 0;
        for (size_t i = 0; i < fb.n; i++) shared += has(AT(r->tris, fb.p[i]), a);
        round_of(s->m, r, fa, a, &s->ra);
        round_of(s->m, r, fb, b, &s->rb);
        for (size_t i = 0; i < s->ra.n; i++) same += among(s->rb, AT(s->ra, i));
        if (same != shared) return false;
    } else {
        s->fan.n = 0;
        for (size_t i = 0; i < fa.n + fb.n; i++) {
            uint32_t t = i < fa.n ? fa.p[i] : fb.p[i - fa.n];
            if (!has(AT(r->tris, t), i < fa.n ? b : a) && !among(s->flat, t)) PUSH(s->m, s->fan, put_in(AT(r->tris, t), b, a));
        }
        if (!circles(a, s->fan)) return false;
    }
    float worst = 1.f;
    for (size_t i = 0; i < fb.n; i++) worst = leastf(worst, right(r, s->up, AT(r->tris, fb.p[i])));
    for (size_t i = 0; i < fb.n; i++) {
        if (has(AT(r->tris, fb.p[i]), a) || among(s->flat, fb.p[i])) continue;
        Tri n = put_in(AT(r->tris, fb.p[i]), b, a);
        if (!(right(r, s->up, n) > mostf(worst, 0.1f)) || (mid_line(r, n.v[0]) && mid_line(r, n.v[1]) && mid_line(r, n.v[2]))) return false;
    }
    return true;
}
/// What no other way across puts right loses its shortest side. Says whether any did.
static bool shed(Mem *m, Rind *r, V3s up, EdgeStays fixed) {
    Ids bad = {0};
    for (size_t i = 0; i < r->tris.n; i++) if (right(r, up, AT(r->tris, i)) < 0.1f) PUSH(m, bad, (uint32_t)i);
    if (!bad.n) return false;
    Shedding s = {.m = m, .r = r, .up = up, .fixed = fixed, .f = fans(m, r)};
    Flags hot = {0}, gone = {0};
    SIZED(m, hot, r->at.n);
    FILL(hot, 0);
    SIZED(m, gone, r->tris.n);
    FILL(gone, 0);
    bool any = false;
    for (size_t i = 0; i < bad.n; i++) {
        Tri v = AT(r->tris, AT(bad, i));
        if (AT(hot, v.v[0]) || AT(hot, v.v[1]) || AT(hot, v.v[2])) continue;
        Edge way[6];
        float l[6];
        for (int k = 0; k < 3; k++) {
            way[k * 2] = (Edge){{v.v[k], v.v[(k + 1) % 3]}};
            way[k * 2 + 1] = (Edge){{v.v[(k + 1) % 3], v.v[k]}};
            l[k * 2] = edge_long(r, way[k * 2]);
            l[k * 2 + 1] = edge_long(r, way[k * 2 + 1]);
        }
        for (int a = 1; a < 6; a++) for (int b = a; b > 0 && rank(l[b]) < rank(l[b - 1]); b--) { float x = l[b]; l[b] = l[b - 1]; l[b - 1] = x; Edge e = way[b]; way[b] = way[b - 1]; way[b - 1] = e; }
        int k = 0;
        while (k < 6 && !goes_in(&s, way[k].v[0], way[k].v[1])) k++;
        if (k == 6) continue;
        uint32_t a = way[k].v[0], b = way[k].v[1];
        Fan fa = fan(&s.f, a), fb = fan(&s.f, b);
        for (size_t j = 0; j < fa.n + fb.n; j++) for (int c = 0; c < 3; c++) AT(hot, AT(r->tris, j < fa.n ? fa.p[j] : fb.p[j - fa.n]).v[c]) = 1;
        flat(m, r, fa, fb, a, b, &s.flat);
        for (size_t j = 0; j < s.flat.n; j++) AT(gone, AT(s.flat, j)) = any = 1;
        for (size_t j = 0; j < fb.n; j++) {
            Tri *t = &AT(r->tris, fb.p[j]);
            if (has(*t, a)) AT(gone, fb.p[j]) = any = 1; else *t = put_in(*t, b, a);
        }
    }
    if (any) drop(r, gone);
    return any;
}
typedef struct { const FleshField *f; const V3 *at; V3 *out; float e; } Facing;
static void face_some(void *of, size_t from, size_t to) { const Facing *x = of; for (size_t i = from; i < to; i++) x->out[i] = unit(flesh_slope(x->f, x->at[i], x->e)); }
/// Turns over what lies folded back on its neighbours. `fixed`: edges that stay. Those wholly in the middle go: their mirror lies on them.
void rind_unfold(Rind *r, const FleshField *f, float e, EdgeStays fixed, unsigned threads) {
    Mem own, *m = &own;
    mem_open(m);
    V3s up = {0};
    SIZED(m, up, r->at.n);
    share(up.n, 64, threads, face_some, &(Facing){f, r->at.p, up.p, e});
    size_t k = 0;
    for (size_t i = 0; i < r->tris.n; i++) { Tri t = AT(r->tris, i); if (!(mid_line(r, t.v[0]) && mid_line(r, t.v[1]) && mid_line(r, t.v[2]))) AT(r->tris, k++) = t; }
    r->tris.n = k;
    for (int i = 0; i < 6 && turn_over(m, r, up, fixed); i++) {}
    for (int i = 0; i < 4 && shed(m, r, up, fixed); i++) {}
    mem_close(m);
}

// ---- its other half
Ids rind_mirror(Mem *m, Rind *r) {
    size_t n = r->at.n, tris = r->tris.n;
    Ids to = {0}, twin = {0};
    SIZED(m, to, n);
    for (size_t v = 0; v < n; v++) {
        if (mid_line(r, (uint32_t)v)) { AT(to, v) = (uint32_t)v; continue; }
        AT(to, v) = (uint32_t)r->at.n;
        V3 p = over_x(AT(r->at, v));
        PUSH(m, r->at, p);
    }
    for (size_t i = 0; i < tris; i++) { Tri t = AT(r->tris, i); PUSH(m, r->tris, (Tri){{AT(to, t.v[0]), AT(to, t.v[2]), AT(to, t.v[1])}}); }
    SIZED(m, twin, r->at.n);
    for (size_t v = 0; v < n; v++) { AT(twin, v) = AT(to, v); AT(twin, AT(to, v)) = (uint32_t)v; }
    return twin;
}
Ids rind_mirror_apart(Mem *m, Rind *r) {
    size_t n = r->at.n, tris = r->tris.n;
    for (size_t v = 0; v < n; v++) { V3 p = over_x(AT(r->at, v)); PUSH(m, r->at, p); }
    uint32_t k = (uint32_t)n;
    for (size_t i = 0; i < tris; i++) { Tri t = AT(r->tris, i); PUSH(m, r->tris, (Tri){{t.v[0] + k, t.v[2] + k, t.v[1] + k}}); }
    Ids twin = {0};
    SIZED(m, twin, n * 2);
    for (uint32_t v = 0; v < 2 * k; v++) AT(twin, v) = v < k ? v + k : v - k;
    return twin;
}
static uint32_t root(Ids p, uint32_t x) { while (AT(p, x) != x) { uint32_t up = AT(p, AT(p, x)); AT(p, x) = up; x = up; } return x; }
void rind_largest(Mem *m, Rind *r, V3 near) {
    if (!r->at.n) return;
    Ids up = {0};
    SIZED(m, up, r->at.n);
    for (size_t i = 0; i < up.n; i++) AT(up, i) = (uint32_t)i;
    for (size_t i = 0; i < r->tris.n; i++) for (int k = 1; k < 3; k++) {
        uint32_t a = root(up, AT(r->tris, i).v[0]), b = root(up, AT(r->tris, i).v[k]);
        AT(up, a > b ? a : b) = a < b ? a : b;
    }
    size_t v = 0;
    float d = len(sub(AT(r->at, 0), near));
    for (size_t i = 1; i < r->at.n; i++) { float x = len(sub(AT(r->at, i), near)); if (rank(x) < rank(d)) { d = x; v = i; } }
    uint32_t own = root(up, (uint32_t)v);
    Flags gone = {0};
    SIZED(m, gone, r->tris.n);
    for (size_t i = 0; i < r->tris.n; i++) AT(gone, i) = root(up, AT(r->tris, i).v[0]) != own;
    drop(r, gone);
    rind_compact(m, r);
}
