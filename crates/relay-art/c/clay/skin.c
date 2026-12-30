// The clay's skin: the distance is worked out in blocks of 8 x 8 x 8 places near it alone, and a point laid in each cell it goes through.
#include "clay/in.h"
#include <stdlib.h>

enum { SIDE = 8, MANY = SIDE * SIDE * SIDE, WIDE_ = SIDE + 3 };     // a block's side; its places; the same with one place before it and two behind
enum { OUTSIDE = -1, INSIDE = -2 };                                  // blocks the skin does not come near
typedef struct { int at[3]; float *d; uint16_t *cell; V3s p; uint32_t first; Tris tris; bool stale; } Slab;
LIST(Slab, Slabs);
typedef struct { Mem *mem; const ClayField *f; uint32_t first; float h; V3 lo; int n[3]; int32_t *slot; Slabs *rows; Slabs all; Ids gone; pthread_mutex_t lock; int marks; bool bare; ClaySkin *out; } Laid;

static size_t slot_at(const Laid *w, int i, int j, int k) { return ((size_t)k * (size_t)w->n[1] + (size_t)j) * (size_t)w->n[0] + (size_t)i; }
static int32_t held(const Laid *w, int i, int j, int k) { return i < 0 || j < 0 || k < 0 || i >= w->n[0] || j >= w->n[1] || k >= w->n[2] ? OUTSIDE : w->slot[slot_at(w, i, j, k)]; }
static V3 middle(const Laid *w, int i, int j, int k) { float s = (float)SIDE * w->h, o = 0.5f * (float)(SIDE - 1) * w->h; return v3(w->lo.c[0] + (float)i * s + o, w->lo.c[1] + (float)j * s + o, w->lo.c[2] + (float)k * s + o); }

/// Cut off outside of the frames of a close look.
HOT void kept8(const SolidClose *c, const Clay8 *p, F8 *d) {
    F8 out = ALL8(1e9f);
    for (size_t i = 0; i < c->n; i++) {
        F8 far = ALL8(-1e9f);
        for (int s = 0; s < 4; s++) { const V3 n = c->p[i].n[s]; const F8 off = c->p[i].d[s] - (p->c[0] * n.c[0] + p->c[1] * n.c[1] + p->c[2] * n.c[2]); far = PICK(off > far, off, far); }
        out = PICK(far < out, far, out);
    }
    *d = PICK(*d > out, *d, out);
}
/// Works out a block; false when the skin does not come near it, and then which side of it that is.
static bool worked(const Laid *w, Mem *own, ClayTolds told[2], int i, int j, int k, bool sure, Slab *out, int32_t *side) {
    V3 mid = middle(w, i, j, k);
    float h = w->h, half = (float)(SIDE - 1) * 0.5f * 1.7321f * h;
    // What strokes raise is in the distance already; between two places that are asked it changes by less than all of it, as they are wide.
    const float lift = w->f->look ? leastf(w->f->raised, 1.5f * h) : w->f->raised;
    *side = OUTSIDE;
    if (w->f->close && !sure) {
        const Clay8 at = {{ALL8(mid.c[0]), ALL8(mid.c[1]), ALL8(mid.c[2])}};
        F8 far = ALL8(-1e9f);
        kept8(w->f->close, &at, &far);
        if (far[0] > half + 3.f * h) return false;
    }
    clay_felt(w->f, own, mid, half + h * 2.f, w->first, w->bare, told);
    if (!told->n && !sure) return false;
    Clay8 p;
    F8 d;
    if (!sure) {
        for (int c = 0; c < 3; c++) for (int e = 0; e < LANES; e++) p.c[c][e] = mid.c[c] + (e >> c & 1 ? 2.f : -2.f) * h;
        clay_eight(w->f, told->p, told->n, &p, &d, NULL, 0);
        if (w->f->close) kept8(w->f->close, &p, &d);
        float least_ = fabsf(d[0]);
        bool both = false;
        for (int e = 1; e < LANES; e++) { least_ = leastf(least_, fabsf(d[e])); both |= (d[e] < 0.f) != (d[0] < 0.f); }
        if (!both && least_ > 6.5f * h + lift) { *side = d[0] < 0.f ? INSIDE : OUTSIDE; return false; }
    }
    ClayNear nears[4];
    for (size_t t = 0, n = 0; w->f->look && t < told->n && n < 4; t++) {
        const ClayPiece *q = &w->f->pieces.p[told->p[t].piece];
        if (q->is != PIECE_BODY) continue;
        clay_nears(w->f, q, v3(w->lo.c[0] + (float)(i * SIDE) * h, w->lo.c[1] + (float)(j * SIDE) * h, w->lo.c[2] + (float)(k * SIDE) * h), (float)(SIDE - 1) * h, &nears[n]);
        told->p[t].near = &nears[n++];
    }
    Floats all = {0};
    SIZED(w->mem, all, MANY);
    float least_ = 1e9f;
    bool low = false, high = false;
    int skip = 0;
    // Rows in four lots of 4 x 4: where many strokes lie, each lot feels fewer of them.
    for (int o = 0; o < SIDE * SIDE; o++) {
        int row = (o >> 2 & 3) + (o >> 5 << 2), in = (o & 3) + (o >> 4 & 1) * 4, c = row * SIDE + in;
        float at[2] = {(float)in, (float)row};
        if (!(o & 15)) {
            if (told->n > 10) clay_fewer(w->f, own, told, v3(mid.c[0], mid.c[1] + (in < 4 ? -2.f : 2.f) * h, mid.c[2] + (row < 4 ? -2.f : 2.f) * h), h * 6.1f, &told[1]);
        }
        const ClayTolds *here = told->n > 10 ? &told[1] : told;
        if (skip) { skip--; continue; }
        if (w->f->look && !sure && !(o & 15)) {
            // For a look alone a lot of 4 x 4 rows that the skin is not near is not worked out: two places of each eight tell which side it is on.
            float near = 1e9f;
            bool low_ = false, high_ = false;
            for (int e = 0; e < 32; e += LANES) {
                for (int q = 0; q < LANES; q++) { const int g = e + q; p.c[0][q] = w->lo.c[0] + ((float)(i * SIDE) + (float)(g & 7) + 0.f) * h; p.c[1][q] = w->lo.c[1] + ((float)(j * SIDE + in) + (g >> 3 & 1 ? 2.5f : 0.5f)) * h; p.c[2][q] = w->lo.c[2] + ((float)(k * SIDE + row) + (g >> 4 & 1 ? 2.5f : 0.5f)) * h; }
                clay_eight(w->f, here->p, here->n, &p, &d, NULL, 0);
                if (w->f->close) kept8(w->f->close, &p, &d);
                for (int q = 0; q < LANES; q++) { near = leastf(near, fabsf(d[q])); if (d[q] < 0.f) low_ = true; else high_ = true; }
            }
            if (low_ != high_ && near > 2.6f * h + lift) {
                for (int y = 0; y < 4; y++) for (int z = 0; z < 4; z++) for (int x = 0; x < SIDE; x++) all.p[((row + z) * SIDE + in + y) * SIDE + x] = low_ ? -near : near;
                least_ = leastf(least_, near);
                if (low_) low = true; else high = true;
                skip = 15;
                continue;
            }
        }
        for (int e = 0; e < LANES; e++) p.c[0][e] = w->lo.c[0] + (float)(i * SIDE + e) * h;
        p.c[1] = ALL8(w->lo.c[1] + ((float)(j * SIDE) + at[0]) * h);
        p.c[2] = ALL8(w->lo.c[2] + ((float)(k * SIDE) + at[1]) * h);
        clay_eight(w->f, here->p, here->n, &p, &d, NULL, 0);
        if (w->f->close) kept8(w->f->close, &p, &d);
        memcpy(all.p + c * LANES, &d, sizeof d);
        for (int e = 0; e < LANES; e++) { least_ = leastf(least_, fabsf(d[e])); if (d[e] < 0.f) low = true; else high = true; }
    }
    *side = low ? INSIDE : OUTSIDE;
    if (!sure && low != high && least_ > 3.f * h) return false;
    *out = (Slab){.at = {i, j, k}, .d = all.p, .stale = true};
    return true;
}
static void rows(void *of, size_t from, size_t to) {
    Laid *w = of;
    Mem own;
    mem_open(&own);
    ClayTolds told[2] = {{0}};
    for (size_t r = from; r < to; r++) for (int i = 0; i < w->n[0]; i++) {
        int j = (int)(r % (size_t)w->n[1]), k = (int)(r / (size_t)w->n[1]);
        Slab b;
        int32_t side;
        if (worked(w, &own, told, i, j, k, false, &b, &side)) PUSH(w->mem, w->rows[r], b);
        else w->slot[slot_at(w, i, j, k)] = side;
    }
    mem_close(&own);
}
/// Blocks beside one the skin goes out of, that were taken for empty.
static bool grown(Laid *w) {
    Mem own;
    mem_open(&own);
    ClayTolds told[2] = {{0}};
    size_t was = w->all.n;
    for (size_t b = 0; b < w->all.n; b++) {
        const Slab s = w->all.p[b];
        // Its six faces first, then its twelve edges and eight corners: a cell there has places of blocks that only touch along those. A corner a fine
        // stroke lifts out of the skin, in one of them alone, is else in no cell, and leaves a hole.
        for (int meets = 1; meets <= 3; meets++) for (int way = 0; way < 27; way++) {
            const int by[3] = {way % 3 - 1, way / 3 % 3 - 1, way / 9 - 1};
            if (abs(by[0]) + abs(by[1]) + abs(by[2]) != meets) continue;
            const int at[3] = {s.at[0] + by[0], s.at[1] + by[1], s.at[2] + by[2]};
            const int32_t to = held(w, at[0], at[1], at[2]);
            if (to >= 0 || at[0] < 0 || at[1] < 0 || at[2] < 0 || at[0] >= w->n[0] || at[1] >= w->n[1] || at[2] >= w->n[2]) continue;
            int lo[3], hi[3];
            for (int c = 0; c < 3; c++) { lo[c] = by[c] > 0 ? SIDE - 1 : 0; hi[c] = by[c] < 0 ? 0 : SIDE - 1; }
            bool open = false;
            for (int k = lo[2]; k <= hi[2] && !open; k++) for (int j = lo[1]; j <= hi[1] && !open; j++) for (int i = lo[0]; i <= hi[0] && !open; i++) {
                const float d = s.d[(k * SIDE + j) * SIDE + i];
                open = (d < 0.f) != (to == INSIDE) || (meets == 1 && fabsf(d) < w->h * 0.9f);
            }
            if (!open) continue;
            Slab more;
            int32_t side;
            worked(w, &own, told, at[0], at[1], at[2], true, &more, &side);
            w->slot[slot_at(w, at[0], at[1], at[2])] = (int32_t)w->all.n;
            PUSH(w->mem, w->all, more);
        }
    }
    mem_close(&own);
    return w->all.n > was;
}
/// A block's places with those round it, [k][j][i], the first of them one before it.
static void gathered(const Laid *w, const Slab *s, float to[WIDE_][WIDE_][WIDE_]) {
    const float *d[3][3][3];
    float side[3][3][3];
    for (int k = 0; k < 3; k++) for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) {
        int32_t o = held(w, s->at[0] + i - 1, s->at[1] + j - 1, s->at[2] + k - 1);
        d[k][j][i] = o >= 0 ? w->all.p[o].d : NULL;
        side[k][j][i] = o == INSIDE ? -3.f * w->h : 3.f * w->h;
    }
    for (int k = 0; k < WIDE_; k++) for (int j = 0; j < WIDE_; j++) for (int i = 0; i < WIDE_; i++) {
        int a = (i + SIDE - 1) / SIDE, b = (j + SIDE - 1) / SIDE, c = (k + SIDE - 1) / SIDE;
        const float *from = d[c][b][a];
        to[k][j][i] = from ? from[(size_t)((k + SIDE - 1) % SIDE) * SIDE * SIDE + (size_t)((j + SIDE - 1) % SIDE) * SIDE + (size_t)((i + SIDE - 1) % SIDE)] : side[c][b][a];
    }
}
#define EACH_CELL(i, j, k) for (int k = 1; k <= SIDE; k++) for (int j = 1; j <= SIDE; j++) for (int i = 1; i <= SIDE; i++)
static unsigned signs(float d[WIDE_][WIDE_][WIDE_], int i, int j, int k) { unsigned in = 0; for (unsigned c = 0; c < 8; c++) in |= (unsigned)(d[k + (int)(c >> 2)][j + (int)(c >> 1 & 1)][i + (int)(c & 1)] < 0.f) << c; return in; }

// ---- one sheet through each cell: where the skin would touch itself, the place inside that lies least deep is taken out
static void tidying(void *of, size_t from, size_t to) {
    Laid *w = of;
    Mem own;
    mem_open(&own);
    Ids gone = {0};
    float d[WIDE_][WIDE_][WIDE_];
    for (size_t b = from; b < to; b++) {
        Slab *s = &w->all.p[b];
        if (!s->stale) continue;
        gathered(w, s, d);
        EACH_CELL(i, j, k) {
            unsigned in = signs(d, i, j, k);
            if (!in || in == 255) continue;
            unsigned bad = 0;                   // corners of which the least deep goes
            static const unsigned SQUARE[3][2] = {{1, 2}, {1, 4}, {2, 4}};
            for (int q = 0; q < 3; q++) for (unsigned o = 0; o < 8; o++) {
                unsigned u = SQUARE[q][0], v = SQUARE[q][1];
                if (o & (u | v)) continue;
                bool a = in >> o & 1, x = in >> (o | u) & 1, y = in >> (o | v) & 1, z = in >> (o | u | v) & 1;
                if (a == z && x == y && a != x) bad = a ? 1u << o | 1u << (o | u | v) : 1u << (o | u) | 1u << (o | v);
            }
            for (unsigned a = 0; a < 4 && !bad; a++) {
                unsigned pair = 1u << a | 1u << (7 - a);
                if (in == pair) bad = pair;
                else if (in == (~pair & 255u)) bad = 1u << (a ^ 1) | 1u << (a ^ 2) | 1u << (a ^ 4);
            }
            if (!bad) continue;
            int least_ = -1;
            float deep = -1e9f;
            for (int c = 0; c < 8; c++) if (bad >> c & 1) { float x = d[k + (c >> 2)][j + (c >> 1 & 1)][i + (c & 1)]; if (x < 0.f && x > deep) { deep = x; least_ = c; } }
            if (least_ < 0) continue;
            int at[3] = {s->at[0] * SIDE + i - 1 + (least_ & 1), s->at[1] * SIDE + j - 1 + (least_ >> 1 & 1), s->at[2] * SIDE + k - 1 + (least_ >> 2)};
            for (int c = 0; c < 3; c++) PUSH(&own, gone, (uint32_t)at[c]);
        }
        s->stale = false;
    }
    pthread_mutex_lock(&w->lock);
    for (size_t i = 0; i < gone.n; i++) PUSH(w->mem, w->gone, gone.p[i]);
    pthread_mutex_unlock(&w->lock);
    mem_close(&own);
}
static void tidied(Laid *w) {
    for (int t = 0; t < 40; t++) {
        w->gone.n = 0;
        share(w->all.n, 32, w->f->threads, tidying, w);
        if (!w->gone.n) return;
        for (size_t g = 0; g + 2 < w->gone.n; g += 3) {
            int at[3] = {(int)w->gone.p[g], (int)w->gone.p[g + 1], (int)w->gone.p[g + 2]};
            int32_t o = held(w, at[0] / SIDE, at[1] / SIDE, at[2] / SIDE);
            if (o >= 0) w->all.p[o].d[(at[2] % SIDE * SIDE + at[1] % SIDE) * SIDE + at[0] % SIDE] = w->h * 0.02f;
            for (int c = 0; c < 8; c++) {
                int32_t by = held(w, (at[0] - (c & 1) + SIDE) / SIDE - 1, (at[1] - (c >> 1 & 1) + SIDE) / SIDE - 1, (at[2] - (c >> 2) + SIDE) / SIDE - 1);
                if (by >= 0) w->all.p[by].stale = true;
            }
        }
    }
}

// ---- the points
/// Where planes through these places meet, drawn to their middle and kept in the cell.
typedef struct { V3 p, n; } Cross;
static V3 corner(const Cross *met, size_t n, V3 mid) {
    float pull = 0.05f * (float)n, a[6] = {pull, pull, pull, 0.f, 0.f, 0.f}, b[3] = {0.f, 0.f, 0.f};
    for (size_t i = 0; i < n; i++) {
        const float *m = met[i].n.c;
        float e = dot(met[i].n, sub(met[i].p, mid));
        a[0] += m[0] * m[0]; a[1] += m[1] * m[1]; a[2] += m[2] * m[2];
        a[3] += m[0] * m[1]; a[4] += m[0] * m[2]; a[5] += m[1] * m[2];
        for (int k = 0; k < 3; k++) b[k] += m[k] * e;
    }
    V3 c0 = v3(a[1] * a[2] - a[5] * a[5], a[4] * a[5] - a[3] * a[2], a[3] * a[5] - a[4] * a[1]);
    V3 c1 = v3(c0.c[1], a[0] * a[2] - a[4] * a[4], a[3] * a[4] - a[0] * a[5]), c2 = v3(c0.c[2], c1.c[2], a[0] * a[1] - a[3] * a[3]), r = v3(b[0], b[1], b[2]);
    float det = a[0] * c0.c[0] + a[3] * c0.c[1] + a[4] * c0.c[2];
    if (!(fabsf(det) > 1e-9f)) return mid;
    V3 x = add(mid, mul(v3(dot(c0, r), dot(c1, r), dot(c2, r)), 1.f / det));
    for (int k = 0; k < 3; k++) x.c[k] = withinf(x.c[k], 1e-3f, 0.999f);
    return x;
}
/// At an edge the places round it say too little of its two sides: there each is asked itself where it is and which way it faces.
static void asked(const Laid *w, Mem *own, const ClayTolds *of, ClayTolds *told, V3 corner_, Cross *met, size_t n) {
    float step = w->h * 0.04f;
    clay_fewer(w->f, own, of, add(corner_, mul(v3(0.5f, 0.5f, 0.5f), w->h)), w->h, told);
    for (size_t i = 0; i < n; i++) {
        Clay8 p;
        F8 d;
        for (int c = 0; c < 3; c++) { p.c[c] = ALL8(corner_.c[c] + met[i].p.c[c] * w->h); p.c[c][1 + 2 * c] += step; p.c[c][2 + 2 * c] -= step; }
        clay_eight(w->f, told->p, told->n, &p, &d, NULL, 0);
        V3 g = v3(d[1] - d[2], d[3] - d[4], d[5] - d[6]);
        float l = len(g) / (2.f * step);
        if (!(l > 0.2f)) continue;
        met[i].n = unit(g);
        met[i].p = sub(met[i].p, mul(met[i].n, withinf(d[0] / (l * w->h), -0.5f, 0.5f)));
    }
}
static void pointing(void *of, size_t from, size_t to) {
    Laid *w = of;
    Mem own;
    mem_open(&own);
    ClayTolds told = {0}, here = {0};
    float d[WIDE_][WIDE_][WIDE_];
    for (size_t b = from; b < to; b++) {
        Slab *s = &w->all.p[b];
        size_t cap = 0;
        gathered(w, s, d);
        for (int c = 0; c < MANY && !s->cell; c++) { int i = c % SIDE + 1, j = c / SIDE % SIDE + 1, k = c / SIDE / SIDE + 1; unsigned in = signs(d, i, j, k); if (in && in != 255) s->cell = mem_grow(w->mem, NULL, &cap, MANY, sizeof *s->cell); }
        if (!s->cell) continue;
        bool felt = false;
        memset(s->cell, 255, MANY * sizeof *s->cell);
        EACH_CELL(i, j, k) {
            unsigned in = signs(d, i, j, k);
            if (!in || in == 255) continue;
            Cross met[12];
            size_t n = 0;
            V3 mid = v3(0.f, 0.f, 0.f);
            for (int c = 0; c < 8; c++) for (int q = 0; q < 3; q++) {
                int o = c | 1 << q;
                if (o == c || (in >> c & 1) == (in >> o & 1)) continue;
                int u[3] = {i + (c & 1), j + (c >> 1 & 1), k + (c >> 2)}, v[3] = {u[0], u[1], u[2]};
                v[q]++;
                float x = d[u[2]][u[1]][u[0]], y = d[v[2]][v[1]][v[0]], t = x / (x - y);
                V3 p = v3((float)(c & 1), (float)(c >> 1 & 1), (float)(c >> 2));
                p.c[q] += t;
                V3 gu = v3(d[u[2]][u[1]][u[0] + 1] - d[u[2]][u[1]][u[0] - 1], d[u[2]][u[1] + 1][u[0]] - d[u[2]][u[1] - 1][u[0]], d[u[2] + 1][u[1]][u[0]] - d[u[2] - 1][u[1]][u[0]]);
                V3 gv = v3(d[v[2]][v[1]][v[0] + 1] - d[v[2]][v[1]][v[0] - 1], d[v[2]][v[1] + 1][v[0]] - d[v[2]][v[1] - 1][v[0]], d[v[2] + 1][v[1]][v[0]] - d[v[2] - 1][v[1]][v[0]]);
                met[n++] = (Cross){p, unit(lerp(gu, gv, t))};
                mid = add(mid, p);
            }
            float alike = 1.f;
            for (size_t e = 1; e < n; e++) alike = leastf(alike, dot(met[e].n, met[0].n));
            if (alike < 0.94f) {
                if (!felt) clay_felt(w->f, &own, middle(w, s->at[0], s->at[1], s->at[2]), w->h * (float)SIDE * 0.95f, w->first, w->bare, &told);
                felt = true;
                asked(w, &own, &told, &here, v3(w->lo.c[0] + (float)(s->at[0] * SIDE + i - 1) * w->h, w->lo.c[1] + (float)(s->at[1] * SIDE + j - 1) * w->h, w->lo.c[2] + (float)(s->at[2] * SIDE + k - 1) * w->h), met, n);
            }
            V3 p = corner(met, n, mul(mid, 1.f / (float)n));
            s->cell[((k - 1) * SIDE + j - 1) * SIDE + i - 1] = (uint16_t)s->p.n;
            PUSH(w->mem, s->p, v3(w->lo.c[0] + ((float)(s->at[0] * SIDE + i - 1) + p.c[0]) * w->h, w->lo.c[1] + ((float)(s->at[1] * SIDE + j - 1) + p.c[1]) * w->h, w->lo.c[2] + ((float)(s->at[2] * SIDE + k - 1) + p.c[2]) * w->h));
        }
    }
    mem_close(&own);
}
/// A cell's point, by where the cell is from block `s` on: -1 to 7 each way.
static uint32_t point_of(const Laid *w, const Slab *s, int i, int j, int k) {
    if (i < 0 || j < 0 || k < 0) { int32_t o = held(w, s->at[0] - (i < 0), s->at[1] - (j < 0), s->at[2] - (k < 0)); if (o < 0) return UINT32_MAX; s = &w->all.p[o]; }
    if (!s->cell) return UINT32_MAX;
    uint16_t c = s->cell[(((k + SIDE) % SIDE) * SIDE + (j + SIDE) % SIDE) * SIDE + (i + SIDE) % SIDE];
    return c == UINT16_MAX ? UINT32_MAX : s->first + c;
}
static void facing(void *of, size_t from, size_t to) {
    Laid *w = of;
    float d[WIDE_][WIDE_][WIDE_];
    Mem own;
    mem_open(&own);
    ClayTolds told = {0};
    for (size_t b = from; b < to; b++) {
        Slab *s = &w->all.p[b];
        copy(w->out->p.p + s->first, s->p.p, s->p.n * sizeof *s->p.p);
        if (w->marks && s->p.n) {
            clay_felt(w->f, &own, middle(w, s->at[0], s->at[1], s->at[2]), w->h * (float)SIDE * 0.87f, w->first, w->bare, &told);
            for (size_t p = 0; p < s->p.n; p += LANES) {
                Clay8 at;
                F8 far, marks[CLAY_MARKS];
                for (size_t e = 0; e < LANES; e++) { V3 q = s->p.p[p + e < s->p.n ? p + e : s->p.n - 1]; for (int c = 0; c < 3; c++) at.c[c][e] = q.c[c]; }
                clay_eight(w->f, told.p, told.n, &at, &far, marks, w->marks);
                for (int m = 0; m < w->marks; m++) for (size_t e = 0; e < LANES && p + e < s->p.n; e++) AT(w->out->marks[m], s->first + p + e) = withinf(marks[m][e], 0.f, 1.f);
            }
        }
    }
    mem_close(&own);
    for (size_t b = from; b < to; b++) {
        Slab *s = &w->all.p[b];
        gathered(w, s, d);
        EACH_CELL(i, j, k) for (int q = 0; q < 3; q++) {
            bool a = d[k][j][i] < 0.f;
            if (a == (d[k + (q == 2)][j + (q == 1)][i + (q == 0)] < 0.f)) continue;
            static const int ROUND[3][4][3] = {{{0, -1, -1}, {0, 0, -1}, {0, 0, 0}, {0, -1, 0}}, {{-1, 0, -1}, {-1, 0, 0}, {0, 0, 0}, {0, 0, -1}}, {{-1, -1, 0}, {0, -1, 0}, {0, 0, 0}, {-1, 0, 0}}};
            uint32_t v[4];
            V3 p[4];
            bool all = true;
            for (int e = 0; e < 4; e++) { const int *o = ROUND[q][a || !(e & 1) ? e : 4 - e]; v[e] = point_of(w, s, i - 1 + o[0], j - 1 + o[1], k - 1 + o[2]); all &= v[e] != UINT32_MAX; }
            if (!all) continue;
            // Points of blocks others are copying: read where they were made.
            for (int e = 0; e < 4; e++) { const int *o = ROUND[q][a || !(e & 1) ? e : 4 - e]; int at[3] = {i - 1 + o[0], j - 1 + o[1], k - 1 + o[2]}; const Slab *t = s; if (at[0] < 0 || at[1] < 0 || at[2] < 0) t = &w->all.p[held(w, s->at[0] - (at[0] < 0), s->at[1] - (at[1] < 0), s->at[2] - (at[2] < 0))]; p[e] = AT(t->p, v[e] - t->first); }
            bool short_ = len(sub(p[0], p[2])) <= len(sub(p[1], p[3])) * 1.002f;      // of two alike always the same: along an edge the last bit would tell, now so, now so
            PUSH(w->mem, s->tris, short_ ? (Tri){{v[0], v[1], v[2]}} : (Tri){{v[0], v[1], v[3]}});
            PUSH(w->mem, s->tris, short_ ? (Tri){{v[0], v[2], v[3]}} : (Tri){{v[1], v[2], v[3]}});
        }
    }
}
Why clay_skin(Mem *mem, const ClayField *of, uint32_t first, Box3 all, float h, int marks, bool bare, ClaySkin *out) {
    Mem own;
    mem_open(&own);
    ClayField f = *of;
    f.mem = &own;
    f.bins = (ClayBins){0};
    if (bare) { f.raised = 0.f; f.close = NULL; }
    f.lift = f.soft ? f.raised : 0.f;
    clay_binned(&f, all, h * (float)SIDE * 1.2f);
    Laid w = {.mem = &own, .f = &f, .first = first, .h = h, .marks = marks, .bare = bare, .out = out};
    double blocks = 1.;
    for (int k = 0; k < 3; k++) {
        w.lo.c[k] = all.lo.c[k] - h * (3.137f + 0.074f * (float)k);
        w.n[k] = (int)leastf(ceilf((all.hi.c[k] - w.lo.c[k] + 4.f * h) / (h * (float)SIDE)), 1e6f) + 1;
        blocks *= w.n[k];
    }
    if (blocks > 3e7) { mem_close(&own); return "clay with more points than there is room for: a larger fine= is needed"; }
    size_t cap = 0, cap2 = 0, lines = (size_t)w.n[1] * (size_t)w.n[2];
    w.slot = mem_grow(&own, NULL, &cap, place(blocks), sizeof *w.slot);
    w.rows = mem_grow(&own, NULL, &cap2, lines, sizeof *w.rows);
    if (pthread_mutex_init(&w.lock, NULL)) give_up("no lock to be had");
    share(lines, 4, f.threads, rows, &w);
    for (size_t r = 0; r < lines; r++) for (size_t i = 0; i < w.rows[r].n; i++) { const Slab *s = &w.rows[r].p[i]; w.slot[slot_at(&w, s->at[0], s->at[1], s->at[2])] = (int32_t)w.all.n; PUSH(&own, w.all, *s); }
    for (int t = 0; t < 64 && grown(&w); t++) {}
    // A place taken out at a block's edge can open the skin into a block that was all inside, and so was not there: it is laid too, or there is a hole.
    for (int t = 0; t < 64; t++) { tidied(&w); if (!grown(&w)) break; }
    share(w.all.n, 16, f.threads, pointing, &w);
    size_t points = 0, faces = 0;
    for (size_t b = 0; b < w.all.n; b++) { w.all.p[b].first = (uint32_t)points; points += w.all.p[b].p.n; }
    Why bad = points >= UINT32_MAX / 8 ? "clay with more points than there is room for: a larger fine= is needed" : NULL;
    if (!bad) {
        *out = (ClaySkin){0};
        SIZED(mem, out->p, points);
        for (int m = 0; m < marks; m++) SIZED(mem, out->marks[m], points);
        share(w.all.n, 16, f.threads, facing, &w);
        for (size_t b = 0; b < w.all.n; b++) faces += w.all.p[b].tris.n;
        SIZED(mem, out->tris, faces);
        faces = 0;
        for (size_t b = 0; b < w.all.n; b++) { copy(out->tris.p + faces, w.all.p[b].tris.p, w.all.p[b].tris.n * sizeof *out->tris.p); faces += w.all.p[b].tris.n; }
    }
    pthread_mutex_destroy(&w.lock);
    mem_close(&own);
    return bad;
}
