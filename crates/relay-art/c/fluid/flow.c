// A box of cells with how fast the air goes and how hot it is in each: the C of src/fluid/flow.rs, but for the pressure, which is in
// parted.c. Each step reads one state and writes another, a layer of cells at a time, so any number of threads gives the same bytes.
#include "fluid/near.h"

Flow *flow_new(Mem *mem, const size_t of[3], bool open, unsigned threads) {
    Flow *f = mem_grow(mem, NULL, &(size_t){0}, 1, sizeof *f);
    *f = (Flow){.mem = mem, .threads = threads, .open = open};
    size_t all = 1, m[3];
    for (int k = 0; k < 3; k++) {
        m[k] = f->n[k] = of[k] < 4 ? 4 : of[k];
        if (f->n[k] > FLOW_WIDE) give_up("a box of air that is too many cells wide");
        all *= f->n[k];
    }
    SIZED(mem, f->v, all);
    SIZED(mem, f->other, all);
    SIZED(mem, f->third, all);
    SIZED(mem, f->from, all);
    for (;;) {
        FlowLevel *l = &SPOT(f->level, f->levels++);
        size_t c = m[0] * m[1] * m[2];
        for (int k = 0; k < 3; k++) l->n[k] = m[k];
        SIZED(mem, l->p, c);
        SIZED(mem, l->b, c);
        SIZED(mem, l->t, c);
        bool last = false;
        for (int k = 0; k < 3; k++) last |= m[k] % 2 != 0 || m[k] <= 4;
        if (last) return f;
        for (int k = 0; k < 3; k++) m[k] /= 2;
    }
}

typedef struct { Flow *f; const FlowPush *push; } Pushed;

/// How fast and about what the air goes round.
static void whirls(void *of, size_t from, size_t to) {
    const Pushed *g = of;
    const Flow *f = g->f;
    size_t w = f->n[0], h = f->n[1], d = f->n[2], s = w * h;
    const Cell4 *v = SPAN(f->v, 0, s * d);
    Cell4 *out = SPAN(f->third, 0, s * d);
    for (size_t z = from; z < to; z++) {
        size_t z0 = s * (z ? z - 1 : 0), z1 = s * (z + 1 < d ? z + 1 : d - 1), zz = s * z;
        for (size_t y = 0; y < h; y++) {
            size_t y0 = w * (y ? y - 1 : 0), y1 = w * (y + 1 < h ? y + 1 : h - 1), yy = w * y;
            for (size_t x = 0; x < w; x++) {
                size_t x0 = x ? x - 1 : 0, x1 = x + 1 < w ? x + 1 : w - 1;
                const float *a = v[x1 + yy + zz].c, *b = v[x0 + yy + zz].c, *c = v[x + y1 + zz].c, *e = v[x + y0 + zz].c, *p = v[x + yy + z1].c, *q = v[x + yy + z0].c;
                float r0 = ((c[2] - e[2]) - (p[1] - q[1])) * 0.5f, r1 = ((p[0] - q[0]) - (a[2] - b[2])) * 0.5f, r2 = ((a[1] - b[1]) - (c[0] - e[0])) * 0.5f;
                out[x + yy + zz] = (Cell4){{r0, r1, r2, sqrtf(r0 * r0 + r1 * r1 + r2 * r2)}};
            }
        }
    }
}
/// Hot air rises, whirls are kept, and all of it slows and cools.
static void pushed(void *of, size_t from, size_t to) {
    const Pushed *g = of;
    const Flow *f = g->f;
    size_t w = f->n[0], h = f->n[1], d = f->n[2], s = w * h;
    const Cell4 *curl = SPAN(f->third, 0, s * d);
    Cell4 *out = SPAN(f->v, 0, s * d);
    float keep = 1.f - g->push->drag, cool = 1.f - g->push->cool, much = g->push->curl, rise = g->push->rise;
    V3 wind = g->push->wind;
    for (size_t z = from; z < to; z++) {
        size_t z0 = s * (z ? z - 1 : 0), z1 = s * (z + 1 < d ? z + 1 : d - 1), zz = s * z;
        for (size_t y = 0; y < h; y++) {
            size_t y0 = w * (y ? y - 1 : 0), y1 = w * (y + 1 < h ? y + 1 : h - 1), yy = w * y;
            for (size_t x = 0; x < w; x++) {
                size_t x0 = x ? x - 1 : 0, x1 = x + 1 < w ? x + 1 : w - 1;
                float *c = out[x + yy + zz].c;
                float g0 = curl[x1 + yy + zz].c[3] - curl[x0 + yy + zz].c[3], g1 = curl[x + y1 + zz].c[3] - curl[x + y0 + zz].c[3], g2 = curl[x + yy + z1].c[3] - curl[x + yy + z0].c[3];
                float l = sqrtf(g0 * g0 + g1 * g1 + g2 * g2), k = l > 1e-6f ? much / l : 0.f;
                const float *r = curl[x + yy + zz].c;
                float push[3] = {(g1 * r[2] - g2 * r[1]) * k, (g2 * r[0] - g0 * r[2]) * k, (g0 * r[1] - g1 * r[0]) * k + rise * c[3]};
                for (int i = 0; i < 3; i++) c[i] = (c[i] + push[i] - wind.c[i]) * keep + wind.c[i];
                c[3] *= cool;
            }
        }
    }
}

// ---- the air carries its own speed and heat along: looked up where each cell's air came from, there and back again, and what
//      that loses is put back (MacCormack), within what was there
typedef struct { const Flow *f; AirLook look, again; F4 drift; } Carried;

static Cell4 past(Cell4 v, V3 by) { return (Cell4){{v.c[0] - by.c[0], v.c[1] - by.c[1], v.c[2] - by.c[2], v.c[3]}}; }

/// Half a step by its own speed, then the whole by the speed there.
static void there(void *of, size_t from, size_t to) {
    const Carried *g = of;
    const Flow *f = g->f;
    const Walls *s = f->walls;
    size_t w = f->n[0], slab = w * f->n[1];
    const Cell4 *v = SPAN(f->v, 0, slab * f->n[2]);
    Cell4 *out = SPAN(f->other, 0, slab * f->n[2]), *came = SPAN(f->from, 0, slab * f->n[2]);
    F4 half = f4_all(0.5f);
    for (size_t z = from; z < to; z++) for (size_t i = 0; i < slab; i++) {
        size_t k = z * slab + i;
        V3 mid = v3((float)(i % w) + 0.5f, (float)(i / w) + 0.5f, (float)z + 0.5f);
        Cell4 on;
        // Near what stands there it comes from no further than that, and from this side of it.
        if (s && (on = past(v[k], f->drift), near_meets(s, k, 0.f, on.c))) {
            bool solid = near_solid(s, k);
            V3 at = mid;
            if (!solid) {
                V3 b = walls_until(s, mid, v3(mid.c[0] - on.c[0] * 0.5f, mid.c[1] - on.c[1] * 0.5f, mid.c[2] - on.c[2] * 0.5f));
                Cell4 m = past(walls_look(s, &g->look, b), f->drift);
                at = walls_until(s, mid, v3(mid.c[0] - m.c[0] * 1.f, mid.c[1] - m.c[1] * 1.f, mid.c[2] - m.c[2] * 1.f));
            }
            out[k] = solid ? (Cell4){{0.f, 0.f, 0.f, 0.f}} : walls_look(s, &g->look, at);
            came[k] = (Cell4){{at.c[0], at.c[1], at.c[2], 0.f}};
            continue;
        }
        F4 p = f4_at(mid), at = p - air_at(&g->look, p - (f4_of(&v[k]) - g->drift) * half) + g->drift;
        out[k] = f4_to(air_at(&g->look, at));
        came[k] = f4_to(at);
    }
}
static void back(void *of, size_t from, size_t to) {
    const Carried *g = of;
    const Flow *f = g->f;
    const Walls *s = f->walls;
    size_t w = f->n[0], slab = w * f->n[1];
    const Cell4 *v = SPAN(f->v, 0, slab * f->n[2]), *was = SPAN(f->other, 0, slab * f->n[2]), *came = SPAN(f->from, 0, slab * f->n[2]);
    Cell4 *out = SPAN(f->third, 0, slab * f->n[2]);
    F4 half = f4_all(0.5f);
    float top[3] = {(float)f->n[0], (float)f->n[1], (float)f->n[2]};
    for (size_t z = from; z < to; z++) for (size_t i = 0; i < slab; i++) {
        size_t k = z * slab + i;
        Cell4 on, c;
        if (s && (on = past(v[k], f->drift), near_meets(s, k, 0.f, on.c))) c = was[k];
        else {
            F4 p = f4_at(v3((float)(i % w) + 0.5f, (float)(i / w) + 0.5f, (float)z + 0.5f)), own = f4_of(&v[k]), lo, hi;
            F4 b = air_at(&g->again, p + air_at(&g->look, p + (own - g->drift) * half) - g->drift);
            air_range(&g->look, f4_of(&came[k]), &lo, &hi);
            c = f4_to(_mm_min_ps(_mm_max_ps(f4_of(&was[k]) + (own - b) * half, lo), hi));
        }
        // Air drawn in from outside is cold.
        for (int a = 0; a < 3; a++) if (came[k].c[a] < 0.f || came[k].c[a] > top[a]) c.c[3] = 0.f;
        out[k] = c;
    }
}

void flow_step(Flow *f, const FlowPush *push) {
    Pushed g = {f, push};
    share(f->n[2], 1, f->threads, whirls, &g);
    share(f->n[2], 1, f->threads, pushed, &g);
    // A hand goes through the air and takes some along.
    for (size_t i = 0; i < f->dragged.n; i++) {
        FlowDrag d = AT(f->dragged, i);
        float *c = AT(f->v, d.cell).c;
        for (int k = 0; k < 3; k++) c[k] += (d.by.c[k] - c[k]) * d.much;
    }
    if (f->walls) flow_parted_by(f, f->walls); else flow_parted(f, 1);
    Carried c = {f, air_look(f->v, f->n), air_look(f->other, f->n), f4_at(f->drift)};
    share(f->n[2], 1, f->threads, there, &c);
    share(f->n[2], 1, f->threads, back, &c);
    Cell4s t = f->v;
    f->v = f->third;
    f->third = t;
}

const Stir *stir_new(Mem *mem, uint32_t seed) {
    enum { N = STIR_SIDE };
    Stir *s = mem_grow(mem, NULL, &(size_t){0}, 1, sizeof *s);
    Mem own;
    mem_open(&own);
    Cell4s a = {0}, b = {0};
    SIZED(&own, a, STIR_ALL);
    SIZED(&own, b, STIR_ALL);
#define ID(x, y, z) ((x) % N + N * ((y) % N + N * ((z) % N)))
    for (uint32_t i = 0; i < STIR_ALL; i++) for (uint32_t k = 0; k < 3; k++) AT(a, i).c[k] = strewn_at(i, k + 1, seed) - 0.5f;
    // Made soft, so that its whirls are some four cells across.
    for (int go = 0; go < 6; go++) {
        size_t x = go < 2, y = go == 2 || go == 3, z = go > 3;
        for (size_t i = 0; i < STIR_ALL; i++) {
            size_t px = i % N, py = i / N % N, pz = i / N / N;
            const float *l = AT(a, ID(px + N - x, py + N - y, pz + N - z)).c, *m = AT(a, i).c, *r = AT(a, ID(px + x, py + y, pz + z)).c;
            for (int k = 0; k < 4; k++) AT(b, i).c[k] = l[k] * 0.25f + m[k] * 0.5f + r[k] * 0.25f;
        }
        Cell4s t = a;
        a = b;
        b = t;
    }
    float all = 0.f;
#define ON(axis, k) (AT(a, ID(x + (axis == 0), y + (axis == 1), z + (axis == 2))).c[k] - AT(a, ID(x + N - (axis == 0), y + N - (axis == 1), z + N - (axis == 2))).c[k])
    for (size_t i = 0; i < STIR_ALL; i++) {
        size_t x = i % N, y = i / N % N, z = i / N / N;
        Cell4 c = {{ON(1, 2) - ON(2, 1), ON(2, 0) - ON(0, 2), ON(0, 1) - ON(1, 0), 0.f}};
        all += c.c[0] * c.c[0] + c.c[1] * c.c[1] + c.c[2] * c.c[2];
        SPOT(s->v, i) = c;
    }
#undef ON
#undef ID
    all = mostf(sqrtf(all / (float)STIR_ALL), 1e-9f);
    for (size_t i = 0; i < STIR_ALL; i++) for (int k = 0; k < 4; k++) s->v[i].c[k] /= all;
    mem_close(&own);
    return s;
}
