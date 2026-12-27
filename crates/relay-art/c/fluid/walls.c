// What stands in the way of moving air: the triangles of things, in the cells of its box. Between two cells air goes as far as the
// face between them is open; a cell in a solid holds none. A point of smoke goes along what it meets, by the triangles themselves,
// so that not one gets through however thin it is. The C of src/fluid/walls.rs.
#include "fluid/near.h"

/// Whether a triangle may be in a box of so many cells, or a cell off it.
static bool near(const size_t n[3], const Tri3 *t) {
    for (int k = 0; k < 3; k++) {
        bool low = false, high = false;
        for (int c = 0; c < 3; c++) {
            float x = t->p[c].c[k];
            if (!isfinite(x)) return false;
            low |= x > -1.f;
            high |= x < (float)n[k] + 1.f;
        }
        if (!low || !high) return false;
    }
    return true;
}
bool walls_any(const size_t n[3], Tri3s tris) {
    for (size_t i = 0; i < tris.n; i++) if (near(n, &AT(tris, i))) return true;
    return false;
}

LIST(V2, Faces);        // how much is shut of the face from a cell to the next up, and whether the line between their middles is
typedef struct {
    Walls *w;
    size_t step[3], all;
    bool open;
    Faces face[3];
    int k;
    Ids part;
    Flags air, was;
} Made;
static size_t along_(const Made *m, size_t i, int k) { return k == 0 ? i % m->w->n[0] : k == 1 ? i / m->w->n[0] % m->w->n[1] : i / (m->w->n[0] * m->w->n[1]); }

typedef struct { uint8_t at[FLOW_WIDE]; size_t n; } Crossed;
static bool crosses(void *of, const Met *m) { Crossed *c = of; size_t i = whole_of(m->t); SPOT(c->at, i < c->n - 1 ? i : c->n - 1) = 1; return true; }
static void faces(void *of, size_t from, size_t to) {
    Made *m = of;
    int k = m->k, a = (k + 1) % 3, b = (k + 2) % 3;
    const size_t *n = m->w->n;
    // Its middle, and the middles of its quarters.
    static const float at[5][2] = {{0.5f, 0.5f}, {0.25f, 0.25f}, {0.75f, 0.25f}, {0.25f, 0.75f}, {0.75f, 0.75f}};
    for (size_t i = from; i < to; i++) for (int j = 0; j < 5; j++) {
        V3 o = {{0}}, way = {{0}};
        o.c[a] = (float)(i % n[a]) + at[j][0];
        o.c[b] = (float)(i / n[a]) + at[j][1];
        o.c[k] = 0.5f;
        way.c[k] = 1.f;
        Crossed c = {.n = n[k]};
        wide_passes(&m->w->wide, 0, o, way, (float)n[k] - 1.f, crosses, &c);
        for (size_t q = 0; q < n[k]; q++) if (SPOT(c.at, q)) {
            V2 *f = &AT(m->face[k], i % n[a] * m->step[a] + i / n[a] * m->step[b] + q * m->step[k]);
            f->c[0] += 0.2f;
            if (j == 0) f->c[1] = 1.f;
        }
    }
}
static bool airy(const Made *m, size_t i) { return AT(m->air, AT(m->part, i)); }
/// Cells whose middles no surface parts are all air or all solid: asked of one, known of all.
static void parts(Made *m, Mem *own) {
    Ids queue = {0};
    SIZED(own, m->part, m->all);
    FILL(m->part, UINT32_MAX);
    for (size_t first = 0; first < m->all; first++) {
        if (AT(m->part, first) != UINT32_MAX) continue;
        uint32_t id = (uint32_t)m->air.n;
        PUSH(own, m->air, fabsf(winding_at(&m->w->inside, near_mid(m->w, first))) < 0.5f);
        AT(m->part, first) = id;
        PUSH(own, queue, (uint32_t)first);
        while (queue.n) {
            size_t i = AT(queue, queue.n - 1);
            queue.n--;
            for (int k = 0; k < 3; k++) {
                size_t q = along_(m, i, k), up = i + m->step[k], down = i - m->step[k];
                if (q + 1 < m->w->n[k] && AT(m->face[k], i).c[1] == 0.f && AT(m->part, up) == UINT32_MAX) { AT(m->part, up) = id; PUSH(own, queue, (uint32_t)up); }
                if (q > 0 && AT(m->face[k], down).c[1] == 0.f && AT(m->part, down) == UINT32_MAX) { AT(m->part, down) = id; PUSH(own, queue, (uint32_t)down); }
            }
        }
    }
}
/// A face whose middle is shut is shut: past it is the inside of something, or its other side.
static float open_(const Made *m, int k, size_t i, size_t other) { V2 f = AT(m->face[k], i); return f.c[1] > 0.f || !airy(m, other) ? 0.f : 1.f - f.c[0]; }
static void sides(void *of, size_t from, size_t to) {
    Made *m = of;
    Gate *g = &m->w->gate[0];
    for (size_t i = from; i < to; i++) {
        bool air = airy(m, i), by = false;
        for (int k = 0; k < 3; k++) {
            size_t q = along_(m, i, k);
            AT(g->side[k * 2], i) = !air ? 0.f : q > 0 ? open_(m, k, i - m->step[k], i - m->step[k]) : k != 2 || m->open ? 1.f : 0.f;
            AT(g->side[k * 2 + 1], i) = !air ? 0.f : q + 1 < m->w->n[k] ? open_(m, k, i, i + m->step[k]) : 1.f;
            by |= AT(m->face[k], i).c[0] > 0.f || (q > 0 && AT(m->face[k], i - m->step[k]).c[0] > 0.f);
        }
        AT(g->air, i) = air;
        AT(m->w->near, i) = !air ? NEAR_SOLID : by ? 0 : NEAR_REACH;
    }
}
static uint8_t least_of(uint8_t a, uint8_t b) { return a < b ? a : b; }
static uint8_t off(const Made *m, size_t i, size_t r) { uint8_t n = AT(m->was, i); if (n == NEAR_SOLID) n = 0; return n > r ? n : (uint8_t)r; }
static void round_(void *of, size_t from, size_t to) {
    Made *m = of;
    int k = m->k;
    for (size_t i = from; i < to; i++) {
        uint8_t *c = &AT(m->w->near, i);
        if (*c == NEAR_SOLID) continue;
        size_t q = along_(m, i, k);
        for (size_t r = 1; r < NEAR_REACH; r++) {
            if (q >= r) *c = least_of(*c, off(m, i - r * m->step[k], r));
            if (q + r < m->w->n[k]) *c = least_of(*c, off(m, i + r * m->step[k], r));
        }
    }
}
static void frees(void *of, size_t from, size_t to) {
    Made *m = of;
    Walls *w = m->w;
    for (size_t i = from; i < to; i++) {
        uint8_t n = AT(w->near, i);
        float free = 0.f;
        if (n <= 2) {
            Near at;
            float most_ = (float)n + 1.5f;
            free = bvh_nearest(&w->tree, near_mid(w, i), most_, &at) ? at.d : most_;
        } else if (n != NEAR_SOLID) free = (float)n - 0.5f;
        AT(w->free, i) = free;
        bool clear = true;
        for (int k = 0; k < 3; k++) clear &= along_(m, i, k) + 1 < w->n[k];
        for (size_t c = 0; clear && c < 8; c++) {
            size_t j = i + (c & 1) + m->step[1] * (c >> 1 & 1) + m->step[2] * (c >> 2);
            for (int k = 0; k < 3; k++) clear &= (c >> k & 1) == 1 || AT(w->gate[0].side[k * 2 + 1], j) == 1.f;
        }
        AT(w->clear, i) = clear;
    }
}

static void gate_rest(void *of, size_t from, size_t to) {
    Gate *g = of;
    size_t w = g->n[0];
    for (size_t r = from; r < to; r++) {
        bool plain = true;
        for (size_t i = r * w; i < (r + 1) * w; i++) {
            float all = 0.f;
            for (int s = 0; s < 6; s++) { all += AT(g->side[s], i); plain &= AT(g->side[s], i) == 1.f; }
            AT(g->over, i) = all > 1e-3f ? 1.f / all : 0.f;
        }
        AT(g->plain, r) = plain;
    }
}
static void gate_sized(Mem *mem, Gate *g) {
    size_t all = g->n[0] * g->n[1] * g->n[2];
    for (int s = 0; s < 6; s++) SIZED(mem, g->side[s], all);
    SIZED(mem, g->over, all);
    SIZED(mem, g->air, all);
    SIZED(mem, g->plain, g->n[1] * g->n[2]);
}
/// Cells of two a side: a face is as open as the four in it are.
typedef struct { const Gate *from; Gate *to; } Halved;
static void halved(void *of, size_t from, size_t to) {
    const Halved *h = of;
    const Gate *f = h->from;
    Gate *g = h->to;
    size_t w = f->n[0], slab = w * f->n[1];
    for (size_t i = from; i < to; i++) {
        size_t base = i % g->n[0] * 2 + w * (i / g->n[0] % g->n[1] * 2) + slab * (i / (g->n[0] * g->n[1]) * 2);
        float sum[6] = {0};
        bool air = false;
        for (size_t c = 0; c < 8; c++) {
            size_t j = base + (c & 1) + w * (c >> 1 & 1) + slab * (c >> 2);
            for (int k = 0; k < 3; k++) { int s = k * 2 + (int)(c >> k & 1); sum[s] += AT(f->side[s], j); }
            air |= AT(f->air, j);
        }
        for (int s = 0; s < 6; s++) AT(g->side[s], i) = sum[s] * 0.25f;
        AT(g->air, i) = air;
    }
}

const Walls *walls_new(Mem *mem, const size_t n[3], bool open, Tri3s tris, unsigned threads) {
    Mem own;
    mem_open(&own);
    Tri3s some = {0};
    for (size_t i = 0; i < tris.n; i++) if (near(n, &AT(tris, i))) PUSH(&own, some, AT(tris, i));
    if (!some.n) { mem_close(&own); return NULL; }
    Walls *w = mem_grow(mem, NULL, &(size_t){0}, 1, sizeof *w);
    *w = (Walls){0};
    for (int k = 0; k < 3; k++) {
        if (!n[k] || n[k] > FLOW_WIDE) give_up("walls in a box that is no box of cells");
        w->n[k] = w->gate[0].n[k] = n[k];
    }
    w->tree = bvh_new(mem, some, threads);
    w->wide = bvh_wide(mem, &w->tree, threads);
    w->inside = winding_new(mem, tris, threads);
    Made m = {.w = w, .step = {1, n[0], n[0] * n[1]}, .all = n[0] * n[1] * n[2], .open = open};
    for (int k = 0; k < 3; k++) {
        SIZED(&own, m.face[k], m.all);
        m.k = k;
        share(n[(k + 1) % 3] * n[(k + 2) % 3], 64, threads, faces, &m);
    }
    parts(&m, &own);
    SIZED(mem, w->near, m.all);
    SIZED(mem, w->free, m.all);
    SIZED(mem, w->clear, m.all);
    gate_sized(mem, &w->gate[0]);
    share(m.all, 4096, threads, sides, &m);
    // All round it, one way after another.
    SIZED(&own, m.was, m.all);
    for (int k = 0; k < 3; k++) {
        copy(m.was.p, w->near.p, m.all);
        m.k = k;
        share(m.all, 4096, threads, round_, &m);
    }
    share(n[1] * n[2], n[1], threads, gate_rest, &w->gate[0]);
    for (w->gates = 1;; w->gates++) {
        const Gate *g = &SPOT(w->gate, w->gates - 1);
        bool more = true;
        for (int k = 0; k < 3; k++) more &= g->n[k] % 2 == 0 && g->n[k] > 4;
        if (!more) break;
        Gate *to = &SPOT(w->gate, w->gates);
        for (int k = 0; k < 3; k++) to->n[k] = g->n[k] / 2;
        gate_sized(mem, to);
        Halved h = {g, to};
        share(to->over.n, 4096, threads, halved, &h);
        share(to->plain.n, 64, threads, gate_rest, to);
    }
    share(m.all, 1024, threads, frees, &m);
    mem_close(&own);
    return w;
}

/// What the air holds at a place near a surface: no cell past the surface has its say, but the one on this side of it with what goes
/// against the surface turned back, so that at the surface nothing does.
Cell4 walls_look(const Walls *w, const AirLook *l, V3 p) {
    size_t i[3], step[3] = {1, l->n[0], l->n[0] * l->n[1]};
    float f[3];
    for (int k = 0; k < 3; k++) {
        float q = withinf(p.c[k] - 0.5f, 0.f, (float)l->n[k] - 1.001f);
        i[k] = whole_of(q);
        f[k] = q - (float)i[k];
    }
    size_t first = i[0] + step[1] * i[1] + step[2] * i[2];
    if (AT(w->clear, first)) return f4_to(air_at(l, f4_at(p)));
    // From the nearest of the eight that is air to each of them, a way after another.
    float much[8], most_ = 0.f;
    size_t home = 0;
    for (size_t c = 0; c < 8; c++) {
        much[c] = ((c & 1 ? f[0] : 1.f - f[0]) * (c & 2 ? f[1] : 1.f - f[1])) * (c & 4 ? f[2] : 1.f - f[2]);
        if (much[c] + 1e-6f > most_ && !near_solid(w, first + (c & 1) + step[1] * (c >> 1 & 1) + step[2] * (c >> 2))) { home = c; most_ = much[c] + 1e-6f; }
    }
    if (most_ == 0.f) return (Cell4){{0.f, 0.f, 0.f, 0.f}};
    const Floats *side = w->gate[0].side;
    F4 out = _mm_setzero_ps();
    size_t all = l->n[2] * step[2];
    for (size_t c = 0; c < 8; c++) {
        size_t at = first + (home & 1) + step[1] * (home >> 1 & 1) + step[2] * (home >> 2);
        Cell4 turned = {{1.f, 1.f, 1.f, 1.f}};
        for (int k = 0; k < 3; k++) if ((c >> k & 1) != (home >> k & 1)) {
            bool up = c >> k & 1;
            if (AT(side[k * 2 + up], at) > 0.f) at = up ? at + step[k] : at - step[k]; else turned.c[k] = -1.f;
        }
        if (at >= all) out_of_list(__FILE__, __LINE__, at, all);
        out = out + f4_of(&l->v[at]) * f4_of(&turned) * f4_all(much[c]);
    }
    return f4_to(out);
}

static bool any(void *of, const Met *m) { (void)of; (void)m; return true; }
static bool no(void *of, const Met *m) { (void)of; (void)m; return false; }
V3 walls_until(const Walls *w, V3 a, V3 b) {
    V3 to = sub(b, a);
    float far = len(to);
    if (far < 1e-6f) return a;
    V3 d = mul(to, 1.f / far);
    Met m;
    if (!wide_first(&w->wide, 0, a, d, far + NEAR_OFF, any, NULL, &m)) return b;
    return add(a, mul(d, leastf(mostf(m.t - NEAR_OFF, 0.f), far)));
}
V3 walls_along(const Walls *w, V3 a, V3 b) {
    for (int go = 0; go < 3; go++) {
        V3 to = sub(b, a);
        float far = len(to);
        if (far < 1e-5f) return a;
        V3 d = mul(to, 1.f / far);
        Met m;
        if (!wide_first(&w->wide, 0, a, d, far + NEAR_OFF, any, NULL, &m)) return b;
        Tri3 t = AT(w->tree.tris, m.tri);
        V3 n = unit(cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0])));
        if (dot(n, d) > 0.f) n = mul(n, -1.f);
        // So near that it is as far off as is kept, along the surface's own way.
        float back = leastf(NEAR_OFF / -leastf(dot(n, d), -0.05f), m.t);
        V3 hit = add(a, mul(d, m.t - back)), left = sub(b, hit);
        a = hit;
        b = add(hit, sub(left, mul(n, leastf(dot(left, n), 0.f))));
    }
    return a;
}
/// Whether a place is in a solid: as the middle of its cell is, unless a surface goes between the two.
static bool within_(const Walls *w, V3 p) {
    size_t c = near_cell(w, p);
    if (!near_beside(w, c)) return false;
    V3 mid = near_mid(w, c), to = sub(p, mid);
    float far = len(to);
    if (far < 1e-6f || wide_passes(&w->wide, 0, mid, mul(to, 1.f / far), far, no, NULL)) return near_solid(w, c);
    return fabsf(winding_at(&w->inside, p)) > 0.5f;
}
V3 walls_out(const Walls *w, V3 p) {
    Near m;
    if (!within_(w, p) || !bvh_nearest(&w->tree, p, 1e3f, &m) || !(m.d > 1e-6f)) return p;
    return add(m.at, mul(sub(m.at, p), NEAR_OFF / m.d));
}
bool walls_free(const Walls *w, V3 p, float least_, V3 *out) {
    while (p.c[2] < (float)w->n[2] - 2.f) {
        Near m;
        if (!bvh_nearest(&w->tree, p, least_, &m) && !within_(w, p)) { *out = p; return true; }
        float was = p.c[2];
        p.c[2] += 0.1f;
        if (p.c[2] == was) return false;         // so far under it that a tenth of a cell is nothing
    }
    return false;
}

FlowDrags walls_dragged(Mem *mem, const Walls *w, Tri3s was, Tri3s now, float steps) {
    const float fast = 4.f;                      // no faster than what the air may do in a step
    FlowDrags out = {0};
    Mem own;
    mem_open(&own);
    Cell4s all = {0};
    SIZED(&own, all, w->near.n);
    for (size_t i = 0; i < was.n && i < now.n; i++) {
        Tri3 a = AT(was, i), b = AT(now, i), by;
        if (!near(w->n, &b)) continue;
        float longest = 0.f;
        for (int k = 0; k < 3; k++) {
            V3 v = mul(sub(b.p[k], a.p[k]), 1.f / mostf(steps, 1.f));
            float l = len(v);
            by.p[k] = l > fast ? mul(v, fast / l) : v;
            longest = mostf(longest, len(sub(b.p[k], b.p[(k + 1) % 3])));
        }
        size_t n = whole_of(ceilf(longest / 0.7f));
        n = n < 1 ? 1 : n > 96 ? 96 : n;
        float much = mostf(len(cross(sub(b.p[1], b.p[0]), sub(b.p[2], b.p[0]))), 1e-9f) / (float)(n * n);
        for (size_t x = 0; x < n; x++) for (size_t y = 0; y < n - x; y++) {
            float u = ((float)x + 0.33f) / (float)n, v = ((float)y + 0.33f) / (float)n;
            V3 p, go;
            bool in = true;
            for (int k = 0; k < 3; k++) {
                p.c[k] = b.p[0].c[k] * (1.f - u - v) + b.p[1].c[k] * u + b.p[2].c[k] * v;
                go.c[k] = by.p[0].c[k] * (1.f - u - v) + by.p[1].c[k] * u + by.p[2].c[k] * v;
                in &= p.c[k] >= 0.f && p.c[k] < (float)w->n[k];
            }
            if (!in) continue;
            float *c = AT(all, near_cell(w, p)).c;
            for (int k = 0; k < 3; k++) c[k] += go.c[k] * much;
            c[3] += much;
        }
    }
    size_t step[3] = {1, w->n[0], w->n[0] * w->n[1]};
#define OWN(i, v) (AT(all, i).c[3] > 0.f && (*(v) = v3(AT(all, i).c[0] / AT(all, i).c[3], AT(all, i).c[1] / AT(all, i).c[3], AT(all, i).c[2] / AT(all, i).c[3]), true))
    for (size_t i = 0; i < all.n; i++) {
        if (near_solid(w, i)) continue;
        // What it touches it drags; what is beside that, less.
        V3 v = {{0}}, one;
        float much = 0.6f;
        if (!OWN(i, &v)) {
            size_t q[3] = {i % w->n[0], i / w->n[0] % w->n[1], i / step[2]};
            float n = 0.f;
            for (int k = 0; k < 3; k++) {
                if (q[k] > 0 && OWN(i - step[k], &one)) { v = n > 0.f ? add(v, one) : one; n += 1.f; }
                if (q[k] + 1 < w->n[k] && OWN(i + step[k], &one)) { v = n > 0.f ? add(v, one) : one; n += 1.f; }
            }
            if (!(n > 0.f)) continue;
            v = mul(v, 1.f / n);
            much = 0.3f;
        }
        if (len(v) > 1e-3f) PUSH(mem, out, ((FlowDrag){(uint32_t)i, v, much}));
    }
#undef OWN
    mem_close(&own);
    return out;
}

size_t walls_bytes(const Walls *w) {
    size_t all = 0;
    for (size_t i = 0; i < w->gates; i++) all += w->gate[i].over.n * 30;
    return all + w->near.n * 6 + wide_bytes(&w->wide) * 2 + winding_bytes(&w->inside);
}
