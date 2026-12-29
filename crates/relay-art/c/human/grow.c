#include "human/grow.h"
#include <float.h>
#include "human/map.h"

// ---- one shape
float grow_far(const Form *f, V3 p) {
    if (f->is == FORM_BAR) {
        ToLine l = to_segment(p, f->a, f->b);
        return l.far - (f->ra + (f->rb - f->ra) * l.along);
    }
    V3 d = sub(p, f->a), q, s;
    for (int k = 0; k < 3; k++) q.c[k] = dot(f->turn[k], d) / f->b.c[k];
    float k0 = len(q);
    for (int k = 0; k < 3; k++) s.c[k] = q.c[k] / f->b.c[k];
    float k1 = len(s);
    return k1 < 1e-9f ? -least3(f->b) : k0 * (k0 - 1.f) / k1;
}
/// Never more than how far it is.
static float at_least(const Form *f, V3 p) {
    return f->is == FORM_BAR ? to_segment(p, f->a, f->b).far - mostf(f->ra, f->rb) : len(sub(p, f->a)) - most3(f->b);
}
Box3 grow_box(const Form *f) {
    Box3 o;
    if (f->is == FORM_BAR) {
        for (int k = 0; k < 3; k++) {
            o.lo.c[k] = leastf(f->a.c[k] - f->ra, f->b.c[k] - f->rb);
            o.hi.c[k] = mostf(f->a.c[k] + f->ra, f->b.c[k] + f->rb);
        }
        return o;
    }
    V3 h;
    for (int k = 0; k < 3; k++) {
        float s = -0.f;
        for (int j = 0; j < 3; j++) { float x = f->turn[j].c[k] * f->b.c[j]; s += x * x; }
        h.c[k] = sqrtf(s);
    }
    return (Box3){sub(f->a, h), add(f->a, h)};
}
/// A place on its middle line, 0 to 1.
static V3 along(const Form *f, float t) {
    if (f->is == FORM_BAR) return lerp(f->a, f->b, t);
    int k = 0;
    for (int i = 0; i < 3; i++) if (f->b.c[i] > f->b.c[k]) k = i;
    return add(f->a, mul(f->turn[k], (2.f * t - 1.f) * (f->b.c[k] - least3(f->b))));
}
static float size_of(const Form *f) { return f->is == FORM_BAR ? (f->ra + f->rb) / 2.f : cbrtf(f->b.c[0] * f->b.c[1] * f->b.c[2]); }
void grow_rows(D3 rot, V3 out[3]) {
    Quat q = quat_euler(rot);
    out[0] = unit(quat_turn(q, v3(1.f, 0.f, 0.f)));
    out[1] = unit(quat_turn(q, v3(0.f, 1.f, 0.f)));
    out[2] = unit(quat_turn(q, v3(0.f, 0.f, 1.f)));
}

// ---- all of them
static float melt(float a, float b, float k) {
    if (k <= 0.f) return leastf(a, b);
    float h = mostf(k - fabsf(a - b), 0.f) / k;
    return leastf(a, b) - h * h * k * 0.25f;
}
static inline float with(float d, const Lump *l, V3 p) {
    float s = grow_far(&l->form, p);
    return l->hollow ? -melt(-d, s, l->melt) : melt(d, s, l->melt);
}
static float field(Lumps l, Ids near, V3 p) {
    float d = 1e3f;
    for (size_t i = 0; i < near.n; i++) d = with(d, &AT(l, AT(near, i)), p);
    return d;
}

enum { B = 8 };
typedef struct { Mem *m; Lumps l; Floats grid; size_t n[3]; V3 lo; float cell; } Fill;
static inline V3 corner(V3 lo, float cell, size_t x, size_t y, size_t z) { return v3(lo.c[0] + (float)x * cell, lo.c[1] + (float)y * cell, lo.c[2] + (float)z * cell); }
static void fill_slabs(void *of, size_t from, size_t to) {
    const Fill *f = of;
    float cell = f->cell, reach = cell * (float)B * 0.87f, half = cell * ((float)B - 1.f) / 2.f;
    const size_t *n = f->n;
    Ids near = {0};
    SIZED(f->m, near, f->l.n);
    for (size_t bz = from; bz < to; bz++) for (size_t by = 0; by < n[1] / B; by++) for (size_t bx = 0; bx < n[0] / B; bx++) {
        V3 c = add(corner(f->lo, cell, bx * B, by * B, bz * B), v3(half, half, half));
        near.n = 0;
        bool any = false;
        for (size_t i = 0; i < f->l.n; i++) {
            const Lump *l = &AT(f->l, i);
            if (!(at_least(&l->form, c) < reach + l->melt)) continue;
            PUSH(f->m, near, (uint32_t)i);
            any |= !l->hollow;
        }
        if (!any) continue;
        for (size_t z = 0; z < B; z++) for (size_t y = 0; y < B; y++) for (size_t x = 0; x < B; x++)
            AT(f->grid, ((bz * B + z) * n[1] + by * B + y) * n[0] + bx * B + x) = field(f->l, near, corner(f->lo, cell, bx * B + x, by * B + y, bz * B + z));
    }
}

// A slab of cells finds its own points and quads; they are put one after another as if one had gone through all of them.
typedef struct { V3s at; Quads quads; size_t points, sides; } Slab;
LIST(Slab, Slabs);
typedef struct { Mem *m; const float *grid; size_t n[3]; V3 lo; float cell; uint32_t *point; Slabs slabs; V3s *at; Quads *quads; } Netting;
static void slab_points(void *of, size_t from, size_t to) {
    const Netting *w = of;
    const size_t *n = w->n, up = n[0] * n[1];
    for (size_t z = from; z < to; z++) {
        for (size_t i = 0; i < up; i++) w->point[z * up + i] = UINT32_MAX;
        V3s at = {0};
        if (z + 1 < n[2]) for (size_t y = 0; y + 1 < n[1]; y++) {
            const float *g[4];
            for (size_t c = 0; c < 4; c++) g[c] = w->grid + ((z + (c >> 1)) * n[1] + y + (c & 1)) * n[0];
            for (size_t x = 0; x + 1 < n[0]; x++) {
                int inside = 0;
                for (size_t c = 0; c < 4; c++) inside += (g[c][x] < 0.f) + (g[c][x + 1] < 0.f);
                if (!inside || inside == 8) continue;
                float v[8], k = 0.f;
                for (size_t c = 0; c < 8; c++) v[c] = g[c >> 1][x + (c & 1)];
                V3 s = {{0}};
                for (unsigned a = 0; a < 8; a++) for (unsigned axis = 0; axis < 3; axis++) {
                    unsigned b = a | 1u << axis;
                    if (b == a || (v[a] < 0.f) == (v[b] < 0.f)) continue;
                    float t = v[a] / (v[a] - v[b]);
                    s = add(s, lerp(v3((float)(a & 1), (float)(a >> 1 & 1), (float)(a >> 2 & 1)), v3((float)(b & 1), (float)(b >> 1 & 1), (float)(b >> 2 & 1)), t));
                    k += 1.f;
                }
                w->point[(z * n[1] + y) * n[0] + x] = (uint32_t)at.n;
                PUSH(w->m, at, add(corner(w->lo, w->cell, x, y, z), mul(s, w->cell / k)));
            }
        }
        AT(w->slabs, z).at = at;
    }
}
static void slab_quads(void *of, size_t from, size_t to) {
    const Netting *w = of;
    const size_t *n = w->n, up = n[0] * n[1], X = 1, Y = n[0], Z = up;
    for (size_t z = from; z < to; z++) {
        if (!z || z + 1 >= n[2]) continue;
        Quads quads = {0};
        uint32_t here = (uint32_t)AT(w->slabs, z).points, under = (uint32_t)AT(w->slabs, z - 1).points;
        for (size_t y = 1; y + 1 < n[1]; y++) {
            const float *g = w->grid + (z * n[1] + y) * n[0];
            for (size_t x = 1; x + 1 < n[0]; x++) {
                bool a = g[x] < 0.f, differs[3] = {a != (g[x + X] < 0.f), a != (g[x + Y] < 0.f), a != (g[x + Z] < 0.f)};
                if (!(differs[0] | differs[1] | differs[2])) continue;
                size_t i = (z * n[1] + y) * n[0] + x;
                size_t cells[3][4] = {{i - Y - Z, i - Z, i, i - Y}, {i - X - Z, i - X, i, i - Z}, {i - X - Y, i - Y, i, i - X}};
                for (int k = 0; k < 3; k++) {
                    if (!differs[k]) continue;
                    Quad q;
                    for (int c = 0; c < 4; c++) {
                        size_t p = cells[k][c];
                        q.v[a ? c : 3 - c] = w->point[p] + (p < z * up ? under : here);
                    }
                    PUSH(w->m, quads, q);
                }
            }
        }
        AT(w->slabs, z).quads = quads;
    }
}
static void slab_put(void *of, size_t from, size_t to) {
    const Netting *w = of;
    for (size_t z = from; z < to; z++) {
        const Slab *l = &AT(w->slabs, z);
        copy(SPAN(*w->at, l->points, l->at.n), l->at.p, l->at.n * sizeof(V3));
        copy(SPAN(*w->quads, l->sides, l->quads.n), l->quads.p, l->quads.n * sizeof(Quad));
    }
}
void grow_net(Mem *m, Floats grid, const size_t n[3], V3 lo, float cell, V3s *at, Quads *quads, unsigned threads) {
    if (!n[0] || !n[1] || !n[2] || grid.n != n[0] * n[1] * n[2]) give_up("a grid that is not as long as its sides say");
    Mem own;
    mem_open(&own);
    Ids point = {0};
    SIZED(&own, point, grid.n);
    Netting w = {.m = &own, .grid = grid.p, .n = {n[0], n[1], n[2]}, .lo = lo, .cell = cell, .point = point.p, .at = at, .quads = quads};
    SIZED(&own, w.slabs, n[2]);
    share(n[2], 2, threads, slab_points, &w);
    size_t points = 0, sides = 0;
    for (size_t z = 0; z < n[2]; z++) { AT(w.slabs, z).points = points; points += AT(w.slabs, z).at.n; }
    if (points >= UINT32_MAX) give_up("a skin of more points than a number can tell");
    share(n[2], 2, threads, slab_quads, &w);
    for (size_t z = 0; z < n[2]; z++) { AT(w.slabs, z).sides = sides; sides += AT(w.slabs, z).quads.n; }
    SIZED(m, *at, points);
    SIZED(m, *quads, sides);
    share(n[2], 2, threads, slab_put, &w);
    mem_close(&own);
}

static uint32_t root(Ids p, uint32_t x) {
    while (AT(p, x) != x) {
        uint32_t up = AT(p, AT(p, x));
        AT(p, x) = up;
        x = up;
    }
    return x;
}
size_t grow_whole(Mem *m, V3s *at, Quads *quads, V3s meant) {
    Ids up = {0}, to = {0}, box_of = {0};
    Ats size = {0};
    SIZED(m, up, at->n);
    for (size_t i = 0; i < at->n; i++) AT(up, i) = (uint32_t)i;
    for (size_t i = 0; i < quads->n; i++) for (int k = 1; k < 4; k++) {
        const Quad *q = &AT(*quads, i);
        uint32_t a = root(up, q->v[0]), b = root(up, q->v[k]);
        AT(up, a > b ? a : b) = a < b ? a : b;
    }
    SIZED(m, size, at->n);
    FILL(size, 0);
    size_t most_ = 0, dropped = 0;
    for (size_t i = 0; i < quads->n; i++) AT(size, root(up, AT(*quads, i).v[0]))++;
    for (size_t i = 0; i < size.n; i++) if (AT(size, i) > most_) most_ = AT(size, i);
    if (meant.n) {
        // Round which of them a small piece goes: they are in the box of it.
        Box3s boxes = {0};
        Ids whose = {0};
        SIZED(m, box_of, at->n);
        FILL(box_of, UINT32_MAX);
        for (size_t i = 0; i < quads->n; i++) {
            const Quad *q = &AT(*quads, i);
            uint32_t r = root(up, q->v[0]);
            if (AT(size, r) * 50 >= most_) continue;
            if (AT(box_of, r) == UINT32_MAX) {
                AT(box_of, r) = (uint32_t)boxes.n;
                PUSH(m, boxes, (Box3){v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)});
                PUSH(m, whose, r);
            }
            Box3 *b = &AT(boxes, AT(box_of, r));
            for (int c = 0; c < 4; c++) { b->lo = lower(b->lo, AT(*at, q->v[c])); b->hi = upper(b->hi, AT(*at, q->v[c])); }
        }
        for (size_t i = 0; i < boxes.n; i++) for (size_t k = 0; k < meant.n; k++) {
            V3 p = AT(meant, k), lo = AT(boxes, i).lo, hi = AT(boxes, i).hi;
            if (p.c[0] >= lo.c[0] && p.c[0] <= hi.c[0] && p.c[1] >= lo.c[1] && p.c[1] <= hi.c[1] && p.c[2] >= lo.c[2] && p.c[2] <= hi.c[2]) AT(size, AT(whose, i)) = most_;
        }
    }
    for (size_t i = 0; i < size.n; i++) dropped += AT(size, i) > 0 && AT(size, i) * 50 < most_;
    SIZED(m, to, at->n);
    FILL(to, UINT32_MAX);
    V3s out = {0};
    size_t kept = 0;
    for (size_t i = 0; i < quads->n; i++) {
        Quad q = AT(*quads, i);
        if (AT(size, root(up, q.v[0])) * 50 < most_) continue;
        for (int c = 0; c < 4; c++) {
            uint32_t *t = &AT(to, q.v[c]);
            if (*t == UINT32_MAX) { *t = (uint32_t)out.n; PUSH(m, out, AT(*at, q.v[c])); }
            q.v[c] = *t;
        }
        AT(*quads, kept++) = q;
    }
    quads->n = kept;
    *at = out;
    return dropped;
}

/// Each point's neighbours along the quads, by number, each once: those of `v` from start[v] up to start[v + 1].
typedef struct { Ids start, of; } Beside;
static Beside beside(Mem *m, size_t n, Quads quads) {
    Beside b = {0};
    Ids many = {0}, all = {0};
    SIZED(m, many, n + 1);
    FILL(many, 0);
    for (size_t i = 0; i < quads.n; i++) for (int k = 0; k < 4; k++) AT(many, AT(quads, i).v[k] + 1) += 2;
    for (size_t i = 0; i < n; i++) AT(many, i + 1) += AT(many, i);
    SIZED(m, all, AT(many, n));
    Ids next = {0};
    SIZED(m, next, n);
    for (size_t i = 0; i < n; i++) AT(next, i) = AT(many, i);
    for (size_t i = 0; i < quads.n; i++) for (int k = 0; k < 4; k++) {
        uint32_t p = AT(quads, i).v[k], q = AT(quads, i).v[(k + 1) % 4];
        AT(all, AT(next, p)++) = q;
        AT(all, AT(next, q)++) = p;
    }
    SIZED(m, b.start, n + 1);
    for (size_t v = 0; v < n; v++) {
        AT(b.start, v) = (uint32_t)b.of.n;
        size_t from = AT(many, v), to = AT(many, v + 1);
        for (size_t i = from + 1; i < to; i++) {
            uint32_t x = AT(all, i);
            size_t j = i;
            for (; j > from && x < AT(all, j - 1); j--) AT(all, j) = AT(all, j - 1);
            AT(all, j) = x;
        }
        for (size_t i = from; i < to; i++) if (i == from || AT(all, i) != AT(all, i - 1)) PUSH(m, b.of, AT(all, i));
    }
    AT(b.start, n) = (uint32_t)b.of.n;
    return b;
}
typedef struct { Mem *m; Lumps l; Beside by; V3s at, out; float cell; } Lay;
static void even_some(void *of, size_t from, size_t to) {
    const Lay *w = of;
    for (size_t v = from; v < to; v++) {
        size_t a = AT(w->by.start, v), b = AT(w->by.start, v + 1);
        V3 p = AT(w->at, v), s = {{0}};
        if (a == b) { AT(w->out, v) = p; continue; }
        for (size_t i = a; i < b; i++) s = add(s, AT(w->at, AT(w->by.of, i)));
        AT(w->out, v) = lerp(p, mul(s, 1.f / (float)(b - a)), 0.5f);
    }
}
static void onto_some(void *of, size_t from, size_t to) {
    const Lay *w = of;
    float cell = w->cell;
    Ids near = {0};
    for (size_t v = from; v < to; v++) {
        V3 p = AT(w->at, v);
        near.n = 0;
        for (size_t i = 0; i < w->l.n; i++) if (at_least(&AT(w->l, i).form, p) < cell * 3.f + AT(w->l, i).melt) PUSH(w->m, near, (uint32_t)i);
        for (int step = 0; step < 2; step++) {
            float e = cell * 0.1f, d = field(w->l, near, p);
            V3 g;
            for (int k = 0; k < 3; k++) {
                V3 q = p, r = p;
                q.c[k] += e;
                r.c[k] -= e;
                g.c[k] = (field(w->l, near, q) - field(w->l, near, r)) / (2.f * e);
            }
            float l = dot(g, g);
            if (l > 0.05f) p = sub(p, mul(g, withinf(d / l, -cell, cell)));
        }
        AT(w->out, v) = p;
    }
}
static void turn_over(Lay *w, unsigned threads, Job job) {
    SIZED(w->m, w->out, w->at.n);
    share(w->at.n, 512, threads, job, w);
    V3s t = w->at;
    w->at = w->out;
    w->out = t;
}

static int32_t cell_no(float x) { return x >= 2147483648.f ? INT32_MAX : x >= -2147483648.f ? (int32_t)x : x < 0.f ? INT32_MIN : 0; }
/// Which shapes the skin misses: those that stand clear of all others where no point of it is by them.
static GrowLosts lost(Mem *m, Lumps l, V3s at, float cell) {
    GrowLosts out = {0};
    Map3 first = {0};
    Ids next = {0};
    bool made = false;
    for (size_t i = 0; i < l.n; i++) {
        const Lump *own = &AT(l, i);
        if (own->hollow || !(grow_thin(&own->form) < cell)) continue;
        if (!made) {
            made = true;
            SIZED(m, next, at.n);
            for (size_t v = 0; v < at.n; v++) {
                int32_t c[3];
                for (int k = 0; k < 3; k++) c[k] = cell_no(floorf(AT(at, v).c[k] / (2.f * cell)));
                AT(next, v) = map_set(m, &first, (uint32_t)c[0], (uint32_t)c[1], (uint32_t)c[2], (uint32_t)v);
            }
        }
        size_t all = 0, gone = 0;
        for (int k = 0; k < 9; k++) {
            V3 p = along(&own->form, (float)k / 8.f);
            float r = grow_thin(&own->form), d = 1e3f;
            for (size_t j = 0; j < l.n; j++) if (j != i) d = with(d, &AT(l, j), p);
            // What is in another shape or cut away is not missed.
            if (d < cell) continue;
            all++;
            int32_t c[3];
            for (int a = 0; a < 3; a++) c[a] = cell_no(floorf(p.c[a] / (2.f * cell)));
            bool by = false;
            for (int n = 0; n < 27 && !by; n++) {
                uint32_t v = map_get(&first, (uint32_t)c[0] + (uint32_t)(n / 9) - 1u, (uint32_t)c[1] + (uint32_t)(n / 3 % 3) - 1u, (uint32_t)c[2] + (uint32_t)(n % 3) - 1u);
                for (; v != UINT32_MAX && !by; v = AT(next, v)) by = len(sub(AT(at, v), p)) < r + 1.2f * cell;
            }
            gone += !by;
        }
        if (gone) PUSH(m, out, (GrowLost){i, (float)gone / (float)all});
    }
    return out;
}

// ---- where one stuff ends and the next begins
static float off_of(const Lump *l, V3 p, float cell) { return fabsf(grow_far(&l->form, p)) + (l->hollow ? cell : 0.f); }
typedef struct { Lumps l; V3s at; Ids own; float cell; } Own;
static void own_some(void *of, size_t from, size_t to) {
    const Own *w = of;
    for (size_t v = from; v < to; v++) {
        uint32_t mat = 0;
        int32_t best = 0;
        bool any = false;
        for (size_t i = 0; i < w->l.n; i++) {
            const Lump *l = &AT(w->l, i);
            if (l->mat == UINT32_MAX) continue;
            int32_t r = rank(off_of(l, AT(w->at, v), w->cell));
            if (!any || r < best) { any = true; best = r; mat = l->mat; }
        }
        AT(w->own, v) = mat;
    }
}
static float to_mat(Lumps l, uint32_t mat, V3 p, float cell) {
    float d = FLT_MAX;
    for (size_t i = 0; i < l.n; i++) if (AT(l, i).mat == mat) d = leastf(d, off_of(&AT(l, i), p, cell));
    return d;
}
typedef struct { Mem *m; Lumps l; V3s at; Ids own; float cell; Map3 cut; Ids from, corners, mats; } Border;
static void put(Border *b, uint32_t mat, const uint32_t *v, size_t n) {
    for (size_t i = 0; i < n; i++) PUSH(b->m, b->corners, v[i]);
    PUSH(b->m, b->from, (uint32_t)b->corners.n);
    PUSH(b->m, b->mats, mat);
}
/// The point an edge is cut at, UINT32_MAX for one with the same stuff at both ends.
static uint32_t half(Border *w, uint32_t a, uint32_t b) {
    if (a > b) { uint32_t t = a; a = b; b = t; }
    uint32_t m = AT(w->own, a), n = AT(w->own, b);
    if (m == n) return UINT32_MAX;
    uint32_t is = map_get(&w->cut, a, b, 0);
    if (is != UINT32_MAX) return is;
    V3 p = AT(w->at, a), q = AT(w->at, b);
    float lo = 0.f, hi = 1.f;
    for (int i = 0; i < 12; i++) {
        float x = (lo + hi) / 2.f;
        V3 c = lerp(p, q, x);
        if (to_mat(w->l, m, c, w->cell) <= to_mat(w->l, n, c, w->cell)) lo = x; else hi = x;
    }
    is = (uint32_t)w->at.n;
    PUSH(w->m, w->at, lerp(p, q, withinf((lo + hi) / 2.f, 0.03f, 0.97f)));
    map_set(w->m, &w->cut, a, b, 0, is);
    return is;
}
static void border(Border *w, Quads quads, unsigned threads) {
    uint32_t first = UINT32_MAX;
    bool one = true;
    PUSH(w->m, w->from, 0);
    for (size_t i = 0; i < w->l.n; i++) if (AT(w->l, i).mat != UINT32_MAX) { first = AT(w->l, i).mat; break; }
    for (size_t i = 0; i < w->l.n; i++) one &= AT(w->l, i).mat == UINT32_MAX || AT(w->l, i).mat == first;
    if (one) {
        for (size_t i = 0; i < quads.n; i++) put(w, first == UINT32_MAX ? 0 : first, AT(quads, i).v, 4);
        return;
    }
    SIZED(w->m, w->own, w->at.n);
    Own o = {w->l, w->at, w->own, w->cell};
    share(w->at.n, 512, threads, own_some, &o);
    for (size_t i = 0; i < quads.n; i++) {
        const uint32_t *q = AT(quads, i).v;
        uint32_t mat = AT(w->own, q[0]);
        if (AT(w->own, q[1]) == mat && AT(w->own, q[2]) == mat && AT(w->own, q[3]) == mat) { put(w, mat, q, 4); continue; }
        // By the shorter way across.
        bool even = len(sub(AT(w->at, q[0]), AT(w->at, q[2]))) <= len(sub(AT(w->at, q[1]), AT(w->at, q[3])));
        uint32_t two[2][3] = {{q[0], q[1], even ? q[2] : q[3]}, {even ? q[0] : q[1], q[2], q[3]}};
        for (int s = 0; s < 2; s++) {
            const uint32_t *t = two[s];
            uint32_t mid[3];
            int cuts = 0;
            for (int k = 0; k < 3; k++) { mid[k] = half(w, t[k], t[(k + 1) % 3]); cuts += mid[k] != UINT32_MAX; }
            if (!cuts) put(w, AT(w->own, t[0]), t, 3);
            else if (cuts == 2) {
                // The corner whose two edges are cut, and the four sided rest.
                int k = 0;
                while (k < 2 && mid[(k + 1) % 3] != UINT32_MAX) k++;
                uint32_t a = t[k], b = t[(k + 1) % 3], c = t[(k + 2) % 3], x = mid[k], y = mid[(k + 2) % 3];
                put(w, AT(w->own, a), (uint32_t[]){a, x, y}, 3);
                put(w, AT(w->own, b), (uint32_t[]){x, b, c, y}, 4);
            } else {
                // Three stuffs meet in the middle.
                uint32_t x = mid[0], y = mid[1], z = mid[2], c = (uint32_t)w->at.n;
                V3 sum = {{0}};
                for (int k = 0; k < 3; k++) sum = add(sum, AT(w->at, t[k]));
                PUSH(w->m, w->at, mul(sum, 1.f / 3.f));
                put(w, AT(w->own, t[0]), (uint32_t[]){t[0], x, c, z}, 4);
                put(w, AT(w->own, t[1]), (uint32_t[]){t[1], y, c, x}, 4);
                put(w, AT(w->own, t[2]), (uint32_t[]){t[2], z, c, y}, 4);
            }
        }
    }
}

bool grow_skin(Mem *m, Lumps lumps, float cell, uint32_t soft, unsigned threads, Grown *out, const char **why) {
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    V3s mids = {0};
    for (size_t i = 0; i < lumps.n; i++) {
        const Lump *l = &AT(lumps, i);
        if (l->hollow) continue;
        Box3 b = grow_box(&l->form);
        for (int k = 0; k < 3; k++) { lo.c[k] = leastf(lo.c[k], b.lo.c[k] - l->melt * 0.3f); hi.c[k] = mostf(hi.c[k], b.hi.c[k] + l->melt * 0.3f); }
        PUSH(m, mids, along(&l->form, 0.5f));
    }
    if (!mids.n) { *why = "nothing to grow a skin on: add cap() or egg() first"; return false; }
    Fill f = {.m = m, .l = lumps, .cell = cell};
    double all = 1.;
    for (int k = 0; k < 3; k++) {
        f.lo.c[k] = lo.c[k] - cell * 2.f;
        f.n[k] = (place((double)ceilf((hi.c[k] - f.lo.c[k]) / cell)) + 3 + B - 1) / B * B;
        all *= (double)f.n[k];
    }
    if (all > 80000000.) { *why = rig_words(m, "a cell of %s m makes %zux%zux%zu cells; use a larger one", rig_num(m, cell), f.n[0], f.n[1], f.n[2]); return false; }
    SIZED(m, f.grid, f.n[0] * f.n[1] * f.n[2]);
    FILL(f.grid, 1e3f);
    share(f.n[2] / B, 1, threads, fill_slabs, &f);
    V3s at = {0};
    Quads quads = {0};
    grow_net(m, f.grid, f.n, f.lo, cell, &at, &quads, threads);
    if (!quads.n) { *why = "the skin has no surface: the hollows take it all away, or the cell is larger than the shapes"; return false; }
    // A small piece is meant when a shape has its middle in it and in no other.
    out->dropped = grow_whole(m, &at, &quads, mids);
    // Evened out along the surface, then put back on it.
    Lay w = {.m = m, .l = lumps, .by = beside(m, at.n, quads), .at = at, .cell = cell};
    for (int i = 0; i < 2; i++) { turn_over(&w, threads, even_some); turn_over(&w, threads, onto_some); }
    for (uint32_t i = 0; i < soft; i++) turn_over(&w, threads, even_some);
    out->lost = lost(m, lumps, w.at, cell);
    Border b = {.m = m, .l = lumps, .at = w.at, .cell = cell};
    border(&b, quads, threads);
    out->mesh = mesh_of_faces(m, b.at, b.from, b.corners);
    Data d = {.kind = OF_U32, .u32 = b.mats};
    if (!mesh_set(m, &out->mesh, "mat", BY_FACE, &d)) give_up("a stuff for each face");
    return true;
}

// ---- what holds each point
static void most_of(Mem *m, Shares *w, uint16_t bone, float x) {
    for (size_t i = 0; i < w->n; i++) if (AT(*w, i).bone == bone) { AT(*w, i).by = mostf(AT(*w, i).by, x); return; }
    PUSH(m, *w, (Share){bone, x});
}
static void more_of(Mem *m, Shares *w, uint16_t bone, float x) {
    for (size_t i = 0; i < w->n; i++) if (w->p[i].bone == bone) { w->p[i].by += x; return; }
    PUSH(m, *w, (Share){bone, x});
}
typedef struct { Mem *m; Lumps l; V3s at; SharesList out; } Held;
static void held_some(void *of, size_t from, size_t to) {
    const Held *h = of;
    for (size_t v = from; v < to; v++) {
        V3 p = AT(h->at, v);
        float near = FLT_MAX;
        Shares w = {0};
        for (size_t i = 0; i < h->l.n; i++) if (!AT(h->l, i).hollow) near = leastf(near, grow_far(&AT(h->l, i).form, p));
        for (size_t i = 0; i < h->l.n; i++) {
            const Lump *l = &AT(h->l, i);
            if (l->hollow) continue;
            float x = expf(-(grow_far(&l->form, p) - near) / mostf(size_of(&l->form) * 0.3f, 1e-4f));
            if (x > 0.01f) most_of(h->m, &w, l->bone, x);
        }
        AT(h->out, v) = w;
    }
}
SharesList grow_held(Mem *m, Lumps lumps, V3s points, unsigned threads) {
    Held h = {m, lumps, points, {0}};
    SIZED(m, h.out, points.n);
    share(points.n, 256, threads, held_some, &h);
    return h.out;
}

typedef struct { Mem *m; Ids start, near, each; size_t step, steps; SharesList w, out; } Soft;
static void soft_some(void *of, size_t from, size_t to) {
    const Soft *s = of;
    for (size_t v = from; v < to; v++) {
        Shares own = AT(s->w, v), *o = &AT(s->out, v);
        size_t a = AT(s->start, v), b = AT(s->start, v + 1);
        bool still = a == b || s->step >= (s->each.n ? AT(s->each, v) : s->steps);
        o->n = 0;
        for (size_t i = 0; i < own.n; i++) PUSH(s->m, *o, (Share){own.p[i].bone, still ? own.p[i].by : own.p[i].by * 0.5f});
        if (still) continue;
        float k = 0.5f / (float)(b - a);
        for (size_t i = a; i < b; i++) {
            Shares q = AT(s->w, AT(s->near, i));
            for (size_t j = 0; j < q.n; j++) more_of(s->m, o, q.p[j].bone, q.p[j].by * k);
        }
    }
}
SharesList grow_soften(Mem *m, const Mesh *mesh, SharesList w, size_t steps, Ids each, unsigned threads) {
    size_t n = mesh->at.n;
    if (w.n != n || (each.n && each.n != n)) give_up("weights for another mesh");
    EdgeMap e = edges_of(m, mesh, threads);
    Soft s = {.m = m, .each = each, .steps = steps};
    SIZED(m, s.start, n + 1);
    FILL(s.start, 0);
    for (size_t i = 0; i < e.ends.n; i++) for (int k = 0; k < 2; k++) AT(s.start, AT(e.ends, i).v[k] + 1)++;
    for (size_t i = 0; i < n; i++) AT(s.start, i + 1) += AT(s.start, i);
    SIZED(m, s.near, AT(s.start, n));
    Ids next = {0};
    SIZED(m, next, n);
    for (size_t i = 0; i < n; i++) AT(next, i) = AT(s.start, i);
    for (size_t i = 0; i < e.ends.n; i++) {
        uint32_t a = AT(e.ends, i).v[0], b = AT(e.ends, i).v[1];
        AT(s.near, AT(next, a)++) = b;
        AT(s.near, AT(next, b)++) = a;
    }
    SIZED(m, s.w, n);
    SIZED(m, s.out, n);
    for (size_t v = 0; v < n; v++) {
        Shares x = AT(w, v), o = {0};
        float sum = -0.f;
        for (size_t i = 0; i < x.n; i++) sum += AT(x, i).by;
        sum = mostf(sum, 1e-9f);
        for (size_t i = 0; i < x.n; i++) PUSH(m, o, (Share){AT(x, i).bone, AT(x, i).by / sum});
        AT(s.w, v) = o;
        AT(s.out, v) = (Shares){0};
    }
    for (size_t i = 0; i < each.n; i++) if (AT(each, i) > steps || !i) steps = AT(each, i);
    for (s.step = 0; s.step < steps; s.step++) {
        share(n, 256, threads, soft_some, &s);
        SharesList t = s.w;
        s.w = s.out;
        s.out = t;
    }
    return s.w;
}

typedef struct { uint16_t bone; float d; V3 at; } ByBone;
LIST(ByBone, ByBones);
typedef struct { Mem *m; const Mesh *mesh; const Bvh *tree; V3s normal; GrowBones bones; SharesList out; } Auto;
static bool sooner(const ByBone *a, const ByBone *b) { return rank(a->d) != rank(b->d) ? rank(a->d) < rank(b->d) : a->bone < b->bone; }
static void auto_some(void *of, size_t from, size_t to) {
    const Auto *w = of;
    ByBones all = {0};
    for (size_t v = from; v < to; v++) {
        V3 p = AT(w->mesh->at, v);
        all.n = 0;
        for (size_t i = 0; i < w->bones.n; i++) {
            const GrowBone *b = &AT(w->bones, i);
            ByBone x = {b->bone, FLT_MAX, p};
            for (size_t k = 0; k < b->lines.n; k++) {
                GrowLine l = AT(b->lines, k);
                ToLine t = to_segment(p, l.a, l.b);
                if (!k || rank(t.far) < rank(x.d)) { x.d = t.far; x.at = lerp(l.a, l.b, t.along); }
            }
            PUSH(w->m, all, x);
            for (size_t j = all.n - 1; j && sooner(&AT(all, j), &AT(all, j - 1)); j--) { ByBone t = AT(all, j); AT(all, j) = AT(all, j - 1); AT(all, j - 1) = t; }
        }
        size_t n = all.n < 8 ? all.n : 8;
        // Seen from inside the skin: nothing of it between the point and the bone.
        V3 eye = sub(p, mul(AT(w->normal, v), 1e-3f));
        bool seen[8], any = false;
        float first = FLT_MAX;
        for (size_t i = 0; i < n; i++) {
            V3 d = sub(AT(all, i).at, eye);
            float l = len(d);
            Hit h;
            seen[i] = l < 2e-3f || !bvh_ray(w->tree, eye, mul(d, 1.f / l), l * 0.98f, &h);
            any |= seen[i];
        }
        for (size_t i = 0; i < n; i++) if (seen[i] || !any) first = leastf(first, AT(all, i).d);
        first = mostf(first, 1e-4f);
        Shares out = {0};
        for (size_t i = 0; i < n; i++) {
            if (!seen[i] && any) continue;
            float x = expf(-(AT(all, i).d / first - 1.f) * 3.5f);
            if (x > 0.005f) PUSH(w->m, out, (Share){AT(all, i).bone, x});
        }
        AT(w->out, v) = out;
    }
}
/// Along a flat thing, a flag, a page, a spring board: a straight row of three bones or more that lies in it from one end to the other. What is at
/// one height along the row then bends as one, both its faces and its edges; by how near each bone is, the edges would hang on all of them and
/// the two faces on different ones. `from`: where each bone begins along `way`, and where the last one ends.
typedef struct { Ids bones; Floats from; V3 at, way; } Row;
static bool row_in(Mem *m, const Mesh *mesh, GrowBones bones, Row *out) {
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t v = 0; v < mesh->at.n; v++) { lo = lower(lo, mesh->at.p[v]); hi = upper(hi, mesh->at.p[v]); }
    // Flat across its largest face, whatever way it is turned.
    const V3 size = sub(hi, lo); const float long_ = mostf(mostf(size.c[0], size.c[1]), size.c[2]); V3 out_ = v3(0.f, 0.f, 0.f); float in = FLT_MAX, over = -FLT_MAX;
    for (size_t f = 0; f < faces_of(mesh); f++) {
        const uint32_t *v = &AT(mesh->corners, AT(mesh->from, f)); const V3 n = cross(sub(AT(mesh->at, v[1]), AT(mesh->at, v[0])), sub(AT(mesh->at, v[2]), AT(mesh->at, v[0])));
        if (dot(n, n) > dot(out_, out_)) out_ = n;
    }
    if (!(long_ > 0.f) || !(dot(out_, out_) > 0.f)) return false;
    out_ = unit(out_);
    for (size_t v = 0; v < mesh->at.n; v++) { const float t = dot(mesh->at.p[v], out_); in = leastf(in, t); over = mostf(over, t); }
    if (over - in > 0.06f * long_) return false;
    #define INSIDE(p) ({ V3 q_ = (p); bool in_ = true; for (int k_ = 0; k_ < 3; k_++) in_ &= q_.c[k_] > lo.c[k_] - 0.03f * long_ && q_.c[k_] < hi.c[k_] + 0.03f * long_; const float t_ = dot(q_, out_); in_ && t_ > in - 0.03f * long_ && t_ < over + 0.03f * long_; })
    for (size_t i = 0; i < bones.n; i++) {
        Row r = {0}; size_t is = i; float end = 0.f;
        while (is < bones.n && bones.p[is].lines.n == 1) {
            const GrowLine l = bones.p[is].lines.p[0]; const V3 by = sub(l.b, l.a); const float n = len(by);
            if (!INSIDE(l.a) || !(n > 1e-5f)) break;
            // The last of a row has no next one to say its way.
            if (!r.bones.n) { r.at = l.a; r.way = mul(by, 1.f / n); }
            const float t = dot(sub(l.a, r.at), r.way);
            if (len(sub(l.a, add(r.at, mul(r.way, t)))) > 0.02f * long_ || (r.bones.n && t < r.from.p[r.from.n - 1])) break;
            PUSH(m, r.bones, bones.p[is].bone); PUSH(m, r.from, t);
            end = mostf(t, dot(sub(l.b, r.at), r.way));
            size_t next = bones.n;
            for (size_t k = 0; k < bones.n && next == bones.n; k++) if (k != is && bones.p[k].lines.n && len(sub(bones.p[k].lines.p[0].a, l.b)) < 1e-5f) next = k;
            is = next;
        }
        if (r.bones.n < 3) continue;
        float a = FLT_MAX, b = -FLT_MAX;
        for (size_t v = 0; v < mesh->at.n; v++) { const float t = dot(sub(mesh->at.p[v], r.at), r.way); a = leastf(a, t); b = mostf(b, t); }
        if (end - r.from.p[0] < 0.7f * (b - a) || r.from.p[0] - a > 0.1f * (b - a)) continue;
        PUSH(m, r.from, end);
        *out = r;
        return true;
    }
    #undef INSIDE
    return false;
}
static SharesList by_row(Mem *m, const Mesh *mesh, const Row *r) {
    SharesList o = {0}; const size_t n = r->bones.n;
    SIZED(m, o, mesh->at.n);
    for (size_t v = 0; v < mesh->at.n; v++) {
        const float t = dot(sub(mesh->at.p[v], r->at), r->way); size_t i = 0;
        // Whole on a bone in its middle, and from there on more and more on the next.
        #define MIDDLE_OF(k) ((AT(r->from, k) + AT(r->from, (k) + 1)) / 2.f)
        while (i + 1 < n && t > MIDDLE_OF(i + 1)) i++;
        const float a = MIDDLE_OF(i), by = i + 1 < n ? withinf((t - a) / mostf(MIDDLE_OF(i + 1) - a, 1e-6f), 0.f, 1.f) : 0.f; Shares s = {0};
        #undef MIDDLE_OF
        if (by < 1.f) PUSH(m, s, (Share){(uint16_t)AT(r->bones, i), 1.f - by});
        if (by > 0.f) PUSH(m, s, (Share){(uint16_t)AT(r->bones, i + 1), by});
        AT(o, v) = s;
    }
    return o;
}
SharesList grow_auto(Mem *m, const Mesh *mesh, GrowBones bones, unsigned threads) {
    Row row;
    if (row_in(m, mesh, bones, &row)) return by_row(m, mesh, &row);
    Mesh t = mesh_triangulate(m, mesh);
    Bvh tree = bvh_new(m, mesh_tri3s(m, t.at, t.corners), threads);
    Auto w = {m, mesh, &tree, rig_smooth_normals(m, mesh), bones, {0}};
    SIZED(m, w.out, mesh->at.n);
    share(mesh->at.n, 64, threads, auto_some, &w);
    return grow_soften(m, mesh, w.out, 4, (Ids){0}, threads);
}

typedef struct { Mem *m; V3s points; const Figure *from; Ats to; Tris tris, part; Flags own; const Bvh *all, *some; SharesList out; } Copy;
static void copy_some(void *of, size_t from, size_t to) {
    const Copy *c = of;
    for (size_t i = from; i < to; i++) {
        V3 p = AT(c->points, i);
        Shares w = {0};
        Near n, s;
        if (bvh_nearest(c->all, p, 1e6f, &n)) {
            Tri v = AT(c->tris, n.tri);
            V3 q = n.at;
            if (c->some && !AT(c->own, n.tri) && bvh_nearest(c->some, p, 1e6f, &s)) { q = s.at; v = AT(c->part, s.tri); }
            V3 at[3];
            for (int k = 0; k < 3; k++) at[k] = AT(c->from->mesh.at, v.v[k]);
            float whole_ = mostf(len(cross(sub(at[1], at[0]), sub(at[2], at[0]))), 1e-12f);
            for (int k = 0; k < 3; k++) {
                float by = len(cross(sub(at[(k + 1) % 3], q), sub(at[(k + 2) % 3], q))) / whole_;
                const Hang *h = &AT(c->from->skin, v.v[k]);
                for (int j = 0; j < HANGS; j++) {
                    if (!(h->c[j].by > 0.f)) continue;
                    size_t bone = AT(c->to, h->c[j].bone);
                    if (bone != NO_BONE) more_of(c->m, &w, (uint16_t)bone, h->c[j].by * by);
                }
            }
        }
        AT(c->out, i) = w;
    }
}
SharesList grow_copied(Mem *m, V3s points, const Figure *from, Ats to, Flags on, unsigned threads) {
    Copy c = {.m = m, .points = points, .from = from, .to = to};
    size_t n = faces_of(&from->mesh);
    Ids corners = {0};
    bool all = true;
    for (size_t t = 0; t < n; t++) {
        Tri v;
        bool own = true;
        for (size_t k = 0; k < 3; k++) {
            v.v[k] = AT(from->mesh.corners, t * 3 + k);
            own = own && (!on.n || AT(on, AT(from->skin, v.v[k]).c[0].bone));
        }
        PUSH(m, c.tris, v);
        PUSH(m, c.own, own);
        all &= own;
    }
    Bvh tree = bvh_new(m, mesh_tri3s(m, from->mesh.at, from->mesh.corners), threads), some;
    c.all = &tree;
    if (!all) {
        for (size_t t = 0; t < n; t++) if (AT(c.own, t)) { PUSH(m, c.part, AT(c.tris, t)); for (int k = 0; k < 3; k++) PUSH(m, corners, AT(c.tris, t).v[k]); }
        if (c.part.n) { some = bvh_new(m, mesh_tri3s(m, from->mesh.at, corners), threads); c.some = &some; }
    }
    SIZED(m, c.out, points.n);
    share(points.n, 128, threads, copy_some, &c);
    return c.out;
}

// ---- finer
typedef struct { uint32_t of; Edge c[3]; } NewFace;
LIST(NewFace, NewFaces);
static inline Edge one(size_t t, int i) { uint32_t c = (uint32_t)(t * 3 + (size_t)(i % 3)); return (Edge){{c, c}}; }
static inline Edge mid(size_t t, int i) { return (Edge){{(uint32_t)(t * 3 + (size_t)(i % 3)), (uint32_t)(t * 3 + (size_t)((i + 1) % 3))}}; }
static Data mixed(Mem *m, const Layer *l, Edges pairs) {
    const Data *d = &l->data;
    Data o = {.kind = d->kind};
    bool normal = !strcmp(l->name, "normal");
    for (size_t i = 0; i < pairs.n; i++) {
        size_t a = AT(pairs, i).v[0], b = AT(pairs, i).v[1];
        switch (d->kind) {
        case OF_F32: PUSH(m, o.f32, (AT(d->f32, a) + AT(d->f32, b)) / 2.f); break;
        case OF_V2: { V2 x = AT(d->v2, a), y = AT(d->v2, b); PUSH(m, o.v2, (V2){{(x.c[0] + y.c[0]) / 2.f, (x.c[1] + y.c[1]) / 2.f}}); break; }
        case OF_V3: { V3 x = AT(d->v3, a), y = AT(d->v3, b); PUSH(m, o.v3, a == b ? x : normal ? unit(add(x, y)) : mul(add(x, y), 0.5f)); break; }
        case OF_RGBA8: {
            Rgba x = AT(d->rgba, a), y = AT(d->rgba, b), z;
            for (int k = 0; k < 4; k++) z.c[k] = (uint8_t)((x.c[k] + y.c[k]) / 2);
            PUSH(m, o.rgba, z);
            break;
        }
        default: PUSH(m, o.u32, AT(d->u32, a));
        }
    }
    return o;
}
Mesh grow_finer(Mem *m, const Mesh *mesh, float top, float long_, Edges *between) {
    Mesh now = mesh_triangulate(m, mesh);
    size_t most_ = faces_of(&now) * 4 + 60000;          // the most that cutting them finer makes
    between->n = 0;
    for (int round = 0; round < 6; round++) {
        Map3 new = {0};
        NewFaces faces = {0};
        size_t was = between->n, points = now.at.n;
        for (size_t t = 0; t < faces_of(&now); t++) {
            uint32_t v[3];
            bool cut[3];
            int cuts = 0, i = 0;
            for (size_t k = 0; k < 3; k++) v[k] = AT(now.corners, t * 3 + k);
            for (int k = 0; k < 3; k++) {
                uint32_t p = v[k], q = v[(k + 1) % 3];
                float a = AT(now.at, p).c[2], b = AT(now.at, q).c[2];
                cut[k] = fabsf(a - b) > long_ && leastf(a, b) < top;
                cuts += cut[k];
                if (!cut[k]) continue;
                if (p > q) { uint32_t x = p; p = q; q = x; }
                if (map_get(&new, p, q, 0) != UINT32_MAX) continue;
                map_set(m, &new, p, q, 0, (uint32_t)(points + new.n));
                PUSH(m, *between, (Edge){{p, q}});
            }
            uint32_t f = (uint32_t)t;
            if (!cuts) PUSH(m, faces, (NewFace){f, {one(t, 0), one(t, 1), one(t, 2)}});
            else if (cuts == 1) {
                while (!cut[i]) i++;
                PUSH(m, faces, (NewFace){f, {one(t, i), mid(t, i), one(t, i + 2)}});
                PUSH(m, faces, (NewFace){f, {mid(t, i), one(t, i + 1), one(t, i + 2)}});
            } else if (cuts == 2) {
                // `i` is its side that is not cut.
                while (cut[i]) i++;
                PUSH(m, faces, (NewFace){f, {mid(t, i + 2), mid(t, i + 1), one(t, i + 2)}});
                PUSH(m, faces, (NewFace){f, {one(t, i), one(t, i + 1), mid(t, i + 1)}});
                PUSH(m, faces, (NewFace){f, {one(t, i), mid(t, i + 1), mid(t, i + 2)}});
            } else {
                for (int k = 0; k < 3; k++) PUSH(m, faces, (NewFace){f, {one(t, k), mid(t, k), mid(t, k + 2)}});
                PUSH(m, faces, (NewFace){f, {mid(t, 0), mid(t, 1), mid(t, 2)}});
            }
        }
        if (between->n == was) break;
        if (faces.n > most_) { between->n = was; break; }
        V3s at = {0};
        Tris tris = {0};
        SIZED(m, at, points);
        copy(at.p, now.at.p, points * sizeof *at.p);
        for (size_t i = was; i < between->n; i++) PUSH(m, at, mul(add(AT(now.at, AT(*between, i).v[0]), AT(now.at, AT(*between, i).v[1])), 0.5f));
        Edges by_point = {0}, by_face = {0}, by_corner = {0};
        for (size_t v = 0; v < points; v++) PUSH(m, by_point, (Edge){{(uint32_t)v, (uint32_t)v}});
        for (size_t i = was; i < between->n; i++) PUSH(m, by_point, AT(*between, i));
        for (size_t i = 0; i < faces.n; i++) {
            const NewFace *f = &AT(faces, i);
            Tri t;
            PUSH(m, by_face, (Edge){{f->of, f->of}});
            for (int k = 0; k < 3; k++) {
                uint32_t a = AT(now.corners, f->c[k].v[0]), b = AT(now.corners, f->c[k].v[1]);
                t.v[k] = a == b ? a : map_get(&new, a < b ? a : b, a < b ? b : a, 0);
                PUSH(m, by_corner, f->c[k]);
            }
            PUSH(m, tris, t);
        }
        Mesh out = mesh_of_tris(m, at, tris);
        for (size_t i = 0; i < now.layers.n; i++) {
            const Layer *l = &AT(now.layers, i);
            Data d = mixed(m, l, l->by == BY_POINT ? by_point : l->by == BY_FACE ? by_face : by_corner);
            if (!mesh_set(m, &out, l->name, l->by, &d)) give_up("a layer of another length");
        }
        now = out;
    }
    return now;
}
