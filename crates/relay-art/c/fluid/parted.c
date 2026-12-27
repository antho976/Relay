// Air is not squeezed: what flows together or apart is taken out of it again, by a pressure found on grids of halving size. Each
// thing is here twice, without anything in the way and with: the two differ in their last bits even where nothing stands.
#include "fluid/near.h"

#define WEIGHT 0.86f
static const float none[FLOW_WIDE];
typedef struct { Flow *f; const Gate *g; } Parted;
typedef struct { FlowLevel *l, *c; const Gate *g, *cg; bool open; } Round;

static float swelling(const Flow *f, float out, size_t x, size_t y, size_t z) {
    for (size_t i = 0; i < f->swells.n; i++) {
        FlowSwell s = AT(f->swells, i);
        float a = (float)x + 0.5f - s.at.c[0], b = (float)y + 0.5f - s.at.c[1], c = (float)z + 0.5f - s.at.c[2];
        out -= s.much * withinf(1.5f - sqrtf(a * a + b * b + c * c) / s.wide, 0.f, 1.f);
    }
    return out;
}

// ---- without
static void gathers(void *of, size_t from, size_t to) {
    const Parted *g = of;
    const Flow *f = g->f;
    size_t w = f->n[0], h = f->n[1], d = f->n[2], s = w * h;
    const Cell4 *all = SPAN(f->v, 0, s * d);
    float *out = SPAN(f->level[0].b, 0, s * d);
    for (size_t z = from; z < to; z++) for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
        size_t i = x + w * (y + h * z);
        const Cell4 *v = all + i;
        const float *c = v->c;
        float along = (x + 1 == w ? c[0] : v[1].c[0]) - (x == 0 ? c[0] : v[-1].c[0]);
        float across = (y + 1 == h ? c[1] : v[w].c[1]) - (y == 0 ? c[1] : (v - w)->c[1]);
        // Nothing goes through a floor.
        float below = z == 0 ? f->open ? c[2] : -c[2] : (v - s)->c[2];
        float up = (z + 1 == d ? c[2] : v[s].c[2]) - below;
        out[i] = swelling(f, (along + across + up) * 0.5f, x, y, z);
    }
}
static void lets_go(void *of, size_t from, size_t to) {
    const Parted *g = of;
    const Flow *f = g->f;
    size_t w = f->n[0], h = f->n[1], d = f->n[2], s = w * h;
    const float *all = SPAN(f->level[0].p, 0, s * d);
    Cell4 *out = SPAN(f->v, 0, s * d);
    for (size_t z = from; z < to; z++) for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
        size_t i = x + w * (y + h * z);
        const float *p = all + i;
        float *c = out[i].c, below = z == 0 ? f->open ? 0.f : *p : *(p - s);
        c[0] -= ((x + 1 == w ? 0.f : p[1]) - (x == 0 ? 0.f : p[-1])) * 0.5f;
        c[1] -= ((y + 1 == h ? 0.f : p[w]) - (y == 0 ? 0.f : *(p - w))) * 0.5f;
        c[2] -= ((z + 1 == d ? 0.f : p[s]) - below) * 0.5f;
    }
}
/// Each cell towards the mean of its six neighbours, less what flows together there. Outside is no pressure at all, but under a
/// closed floor, where it is as in the cell.
static void smoother(void *of, size_t from, size_t to) {
    const Round *g = of;
    FlowLevel *l = g->l;
    size_t w = l->n[0], h = l->n[1], d = l->n[2], s = w * h;
    const float *p = SPAN(l->p, 0, s * d), *b = SPAN(l->b, 0, s * d);
    float *t = SPAN(l->t, 0, s * d);
    for (size_t z = from; z < to; z++) for (size_t y = 0; y < h; y++) {
        size_t i = w * (y + h * z);
        const float *row = p + i, *south = y ? row - w : none, *north = y + 1 < h ? row + w : none, *below = z ? row - s : g->open ? none : row, *above = z + 1 < d ? row + s : none, *m = b + i;
        float *restrict o = t + i;
#define ONE(x, left, right) do { float sum = (left) + (right) + south[x] + north[x] + below[x] + above[x]; o[x] = row[x] + ((sum - m[x]) / 6.f - row[x]) * WEIGHT; } while (0)
        ONE(0, 0.f, row[1]);
        for (size_t x = 1; x + 1 < w; x++) ONE(x, row[x - 1], row[x + 1]);
        ONE(w - 1, row[w - 2], 0.f);
#undef ONE
    }
}
static void swapped(FlowLevel *l) { Floats t = l->p; l->p = l->t; l->t = t; }
static void leaves(void *of, size_t from, size_t to) {
    const Round *g = of;
    FlowLevel *l = g->l;
    size_t w = l->n[0], h = l->n[1], d = l->n[2], s = w * h;
    const float *all = SPAN(l->p, 0, s * d), *b = SPAN(l->b, 0, s * d);
    float *t = SPAN(l->t, 0, s * d);
    for (size_t z = from; z < to; z++) for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
        size_t i = x + w * (y + h * z);
        const float *p = all + i;
        float below = z ? *(p - s) : g->open ? 0.f : *p;
        float sum = (x ? p[-1] : 0.f) + (x + 1 < w ? p[1] : 0.f) + (y ? *(p - w) : 0.f) + (y + 1 < h ? p[w] : 0.f) + below + (z + 1 < d ? p[s] : 0.f);
        t[i] = b[i] - (sum - 6.f * *p);
    }
}
/// What is left, asked of the next coarser grid: the eight cells in each of its own.
static void coarser(void *of, size_t from, size_t to) {
    const Round *g = of;
    size_t w = g->l->n[0], h = g->l->n[1], cw = g->c->n[0], ch = g->c->n[1], s = w * h;
    const float *r = SPAN(g->l->t, 0, s * g->l->n[2]);
    float *b = SPAN(g->c->b, 0, cw * ch * g->c->n[2]);
    for (size_t z = from; z < to; z++) for (size_t y = 0; y < ch; y++) for (size_t x = 0; x < cw; x++) {
        const float *e = r + 2 * x + w * (2 * y + h * 2 * z);
        // The sum is begun at 0 in the one and at the first in the other: a -0 shows it.
        float sum = g->g ? e[0] : 0.f + e[0];
        b[x + cw * (y + ch * z)] = (sum + e[1] + e[w] + e[w + 1] + e[s] + e[s + 1] + e[s + w] + e[s + w + 1]) * 0.5f;
    }
}
/// And its answer put back: three quarters of the coarse cell a fine one is in, a quarter of the next, each way.
static size_t beside(size_t x, size_t n) { size_t i = x / 2; return x % 2 == 0 ? i ? i - 1 : SIZE_MAX : i + 1 < n ? i + 1 : SIZE_MAX; }
static void finer(void *of, size_t from, size_t to) {
    const Round *g = of;
    FlowLevel *l = g->l, *c = g->c;
    size_t w = l->n[0], h = l->n[1], cw = c->n[0], ch = c->n[1], cd = c->n[2];
    const float *p = SPAN(c->p, 0, cw * ch * cd);
    float *o = SPAN(l->p, 0, w * h * l->n[2]);
    for (size_t z = from; z < to; z++) {
        size_t z0 = z / 2, z1 = z == 0 && !g->open ? z0 : beside(z, cd);
        for (size_t y = 0; y < h; y++) {
            size_t y0 = y / 2, y1 = beside(y, ch);
            const float *at[4] = {p + cw * (y0 + ch * z0), y1 == SIZE_MAX ? none : p + cw * (y1 + ch * z0), z1 == SIZE_MAX ? none : p + cw * (y0 + ch * z1), y1 == SIZE_MAX || z1 == SIZE_MAX ? none : p + cw * (y1 + ch * z1)};
            float *out = o + w * (y + h * z);
            for (size_t x = 0; x < w; x++) {
                size_t x0 = x / 2, x1 = beside(x, cw);
#define LINE(k) (at[k][x0] * 0.75f + (x1 == SIZE_MAX ? 0.f : at[k][x1]) * 0.25f)
                out[x] += (LINE(0) * 0.75f + LINE(1) * 0.25f) * 0.75f + (LINE(2) * 0.75f + LINE(3) * 0.25f) * 0.25f;
#undef LINE
            }
        }
    }
}

// ---- with: a side that is shut has no say
/// What of each cell's six neighbours it has a say in, by how open the side to each is: a row of cells at a time.
static void sums(const float *p, const Gate *g, size_t y, size_t z, float *restrict out) {
    size_t w = g->n[0], h = g->n[1], d = g->n[2], s = w * h, i = w * (y + h * z);
    const float *row = p + i, *south = y ? row - w : none, *north = y + 1 < h ? row + w : none, *below = z ? row - s : none, *above = z + 1 < d ? row + s : none;
    float own[FLOW_WIDE + 2];
    own[0] = own[w + 1] = 0.f;
    memcpy(own + 1, row, w * sizeof *row);
    const float *left = own, *right = own + 2;
    if (AT(g->plain, y + h * z)) {
        for (size_t x = 0; x < w; x++) out[x] = left[x] + right[x] + south[x] + north[x] + below[x] + above[x];
        return;
    }
    const float *a = SPAN(g->side[0], i, w), *b = SPAN(g->side[1], i, w), *c = SPAN(g->side[2], i, w), *e = SPAN(g->side[3], i, w), *u = SPAN(g->side[4], i, w), *v = SPAN(g->side[5], i, w);
    for (size_t x = 0; x < w; x++) out[x] = left[x] * a[x] + right[x] * b[x] + south[x] * c[x] + north[x] * e[x] + below[x] * u[x] + above[x] * v[x];
}
static void smoother_by(void *of, size_t from, size_t to) {
    const Round *g = of;
    FlowLevel *l = g->l;
    size_t w = l->n[0], h = l->n[1], all = w * h * l->n[2];
    const float *p = SPAN(l->p, 0, all), *b = SPAN(l->b, 0, all), *over = SPAN(g->g->over, 0, all);
    float *t = SPAN(l->t, 0, all), sum[FLOW_WIDE];
    for (size_t z = from; z < to; z++) for (size_t y = 0; y < h; y++) {
        size_t i = w * (y + h * z);
        sums(p, g->g, y, z, sum);
        const float *row = p + i, *m = b + i, *v = over + i;
        float *restrict o = t + i;
        for (size_t x = 0; x < w; x++) o[x] = row[x] + ((sum[x] - m[x]) * v[x] - row[x]) * WEIGHT;
    }
}
static void leaves_by(void *of, size_t from, size_t to) {
    const Round *g = of;
    FlowLevel *l = g->l;
    size_t w = l->n[0], h = l->n[1], all = w * h * l->n[2];
    const float *p = SPAN(l->p, 0, all), *b = SPAN(l->b, 0, all), *over = SPAN(g->g->over, 0, all);
    float *t = SPAN(l->t, 0, all), sum[FLOW_WIDE];
    for (size_t z = from; z < to; z++) for (size_t y = 0; y < h; y++) {
        size_t i = w * (y + h * z);
        sums(p, g->g, y, z, sum);
        for (size_t x = 0; x < w; x++) t[i + x] = over[i + x] > 0.f ? b[i + x] - (sum[x] - p[i + x] / over[i + x]) : 0.f;
    }
}
/// As without; but past what is shut, its own once more, and past the box's side none.
typedef struct { const Gate *g; const float *p; bool up[3], ends[3]; } Ask;
static size_t goes(const Ask *q, size_t i, int k) {
    if (i == SIZE_MAX) return i;
    if (q->ends[k]) return AT(q->g->side[k * 2 + q->up[k]], i) <= 0.f ? i : SIZE_MAX;
    return near_next(q->g, i, k, q->up[k]);
}
static float line(const Ask *q, size_t i) { size_t j = goes(q, i, 0); return (i == SIZE_MAX ? 0.f : q->p[i]) * 0.75f + (j == SIZE_MAX ? 0.f : q->p[j]) * 0.25f; }
static float face(const Ask *q, size_t i) { return line(q, i) * 0.75f + line(q, goes(q, i, 1)) * 0.25f; }
static void finer_by(void *of, size_t from, size_t to) {
    const Round *g = of;
    FlowLevel *l = g->l, *c = g->c;
    size_t w = l->n[0], h = l->n[1];
    float *o = SPAN(l->p, 0, w * h * l->n[2]);
    const float *over = SPAN(g->g->over, 0, w * h * l->n[2]);
    Ask a = {.g = g->cg, .p = SPAN(c->p, 0, c->n[0] * c->n[1] * c->n[2])};
    for (size_t z = from; z < to; z++) for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
        size_t i = x + w * (y + h * z), q[3] = {x, y, z}, home = x / 2 + c->n[0] * (y / 2 + c->n[1] * (z / 2));
        if (over[i] == 0.f) continue;
        for (int k = 0; k < 3; k++) { a.up[k] = q[k] % 2 == 1; a.ends[k] = a.up[k] ? q[k] / 2 + 1 == c->n[k] : q[k] < 2; }
        o[i] += face(&a, home) * 0.75f + face(&a, goes(&a, home, 2)) * 0.25f;
    }
}

/// One round over the grids: smoothed, what is left asked of the next coarser, and its answer put back.
static void cycle(Flow *f, size_t at, const Gate *gates) {
    Round g = {.l = &SPOT(f->level, at), .g = gates ? gates + at : NULL, .open = f->open};
    size_t d = g.l->n[2];
    bool last = at + 1 >= f->levels;
    Job soft = gates ? smoother_by : smoother;
    unsigned threads = g.l->p.n < 4096 ? 1 : f->threads;       // so few cells are done before another thread has woken
    for (int i = 0; i < (last ? gates ? 32 : 24 : 3); i++) { share(d, 1, threads, soft, &g); swapped(g.l); }
    if (last) return;
    g.c = g.l + 1;
    g.cg = gates ? gates + at + 1 : NULL;
    share(d, 1, threads, gates ? leaves_by : leaves, &g);
    FILL(g.c->p, 0.f);
    share(g.c->n[2], 1, threads, coarser, &g);
    cycle(f, at + 1, gates);
    share(d, 1, threads, gates ? finer_by : finer, &g);
    for (int i = 0; i < 3; i++) { share(d, 1, threads, soft, &g); swapped(g.l); }
}

void flow_parted(Flow *f, size_t rounds) {
    Parted g = {.f = f};
    share(f->n[2], 1, f->threads, gathers, &g);
    // From nothing each time: what one round leaves undone must not be done twice.
    FILL(f->level[0].p, 0.f);
    for (size_t i = 0; i < rounds; i++) cycle(f, 0, NULL);
    share(f->n[2], 1, f->threads, lets_go, &g);
}

/// Air by a wall goes along it: against it only as fast as what flows off to its sides lets it.
static void against(void *of, size_t from, size_t to) {
    const Parted *p = of;
    const Gate *g = p->g;
    size_t w = p->f->n[0];
    for (size_t r = from; r < to; r++) if (!AT(g->plain, r)) for (size_t i = r * w; i < (r + 1) * w; i++) {
        float *c = AT(p->f->v, i).c;
        for (int k = 0; k < 3; k++) c[k] *= 0.5f * (AT(g->side[k * 2], i) + AT(g->side[k * 2 + 1], i));
        c[3] *= AT(g->air, i) ? 1.f : 0.f;
    }
}
static void gathers_by(void *of, size_t from, size_t to) {
    const Parted *p = of;
    const Flow *f = p->f;
    const Gate *g = p->g;
    size_t w = f->n[0], h = f->n[1], d = f->n[2], s = w * h;
    const Cell4 *all = SPAN(f->v, 0, s * d);
    float *out = SPAN(f->level[0].b, 0, s * d);
    for (size_t z = from; z < to; z++) for (size_t y = 0; y < h; y++) {
        bool plain = AT(g->plain, y + h * z);
        for (size_t x = 0; x < w; x++) {
            size_t i = x + w * (y + h * z);
            const Cell4 *v = all + i;
            const float *c = v->c;
            // Past the box's side it goes as it does here.
            float near[6] = {x == 0 ? c[0] : v[-1].c[0], x + 1 == w ? c[0] : v[1].c[0], y == 0 ? c[1] : (v - w)->c[1], y + 1 == h ? c[1] : v[w].c[1], z == 0 ? c[2] : (v - s)->c[2], z + 1 == d ? c[2] : v[s].c[2]}, sum;
            if (plain) sum = near[1] - near[0] + near[3] - near[2] + near[5] - near[4];
            else {
                float t[3];
                for (int k = 0; k < 3; k++) t[k] = (c[k] + near[k * 2 + 1]) * AT(g->side[k * 2 + 1], i) - (c[k] + near[k * 2]) * AT(g->side[k * 2], i);
                sum = t[0] + t[1] + t[2];
            }
            out[i] = 0.5f * sum;
            if (AT(g->air, i)) out[i] = swelling(f, out[i], x, y, z);
        }
    }
}
static void lets_go_by(void *of, size_t from, size_t to) {
    const Parted *q = of;
    const Flow *f = q->f;
    const Gate *g = q->g;
    size_t w = f->n[0], h = f->n[1], d = f->n[2], s = w * h;
    const float *all = SPAN(f->level[0].p, 0, s * d);
    Cell4 *out = SPAN(f->v, 0, s * d);
    for (size_t z = from; z < to; z++) for (size_t y = 0; y < h; y++) {
        bool plain = AT(g->plain, y + h * z);
        for (size_t x = 0; x < w; x++) {
            size_t i = x + w * (y + h * z);
            const float *p = all + i;
            float near[6] = {x ? p[-1] : 0.f, x + 1 == w ? 0.f : p[1], y ? *(p - w) : 0.f, y + 1 == h ? 0.f : p[w], z ? *(p - s) : 0.f, z + 1 == d ? 0.f : p[s]}, *c = out[i].c;
            if (plain) for (int k = 0; k < 3; k++) c[k] -= (near[k * 2 + 1] - near[k * 2]) * 0.5f;
            else for (int k = 0; k < 3; k++) c[k] -= ((near[k * 2 + 1] - *p) * AT(g->side[k * 2 + 1], i) + (*p - near[k * 2]) * AT(g->side[k * 2], i)) * 0.5f;
        }
    }
}
/// How much of what a thing pushes away in a step the air's cells are told of: they are coarse beside a hand.
#define SHOVES 0.5f

void flow_parted_by(Flow *f, const Walls *walls) {
    bool fits = walls->gates == f->levels;
    for (size_t i = 0; fits && i < f->levels; i++) for (int k = 0; k < 3; k++) fits &= walls->gate[i].n[k] == f->level[i].n[k];
    if (!fits) give_up("walls made for another box of air");
    const Gate *g = &walls->gate[0];
    Parted p = {f, g};
    share(f->n[1] * f->n[2], f->n[1], f->threads, against, &p);
    share(f->n[2], 1, f->threads, gathers_by, &p);
    // What comes at the air through a side that is shut parts it, and leaves room behind.
    for (size_t j = 0; j < f->dragged.n; j++) {
        FlowDrag d = AT(f->dragged, j);
        size_t i = d.cell;
        if (!AT(g->air, i)) continue;
        float t[3];
        for (int k = 0; k < 3; k++) t[k] = d.by.c[k] * (AT(g->side[k * 2], i) - AT(g->side[k * 2 + 1], i));
        AT(f->level[0].b, i) += (t[0] + t[1] + t[2]) * SHOVES;
    }
    FILL(f->level[0].p, 0.f);
    // One round is as good as three: what is left is what cells that hold speeds in their middles always leave.
    cycle(f, 0, walls->gate);
    share(f->n[2], 1, f->threads, lets_go_by, &p);
}
