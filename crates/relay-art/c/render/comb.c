// See hair.h: strands cut into parts, how dense they lie, and the tree a part is found by.
#include <emmintrin.h>
#include "render/hair.h"
#include "render/in.h"

#define EACH(c) for (int c = 0; c < 3; c++)
/// How much of its width a strand has a share of the way along it.
static float tapered(float u) { return 1.f - .75f * hair_ease((u - .55f) / .45f); }
static float part_of(float x) { return x - truncf(x); }

/// The two ways of a triangle's picture along it, across and down: a lock is drawn on its picture from its root down.
static bool runs(const V3 *t, const V2 *uv, V3 *out) {
    V3 e = sub(t[1], t[0]), g = sub(t[2], t[0]);
    float a[2] = {uv[1].c[0] - uv[0].c[0], uv[1].c[1] - uv[0].c[1]}, b[2] = {uv[2].c[0] - uv[0].c[0], uv[2].c[1] - uv[0].c[1]}, det = a[0] * b[1] - b[0] * a[1];
    if (fabsf(det) <= 1e-20f) return false;
    float s = det == det ? copysignf(1.f, det) : det;
    for (int i = 0; i < 2; i++) { V3 o; EACH(k) o.c[k] = (e.c[k] * b[1 - i] - g.c[k] * a[1 - i]) * s; out[i] = unit(o); }
    return true;
}
static const Layer *layer_of(const Mesh *m, const char *name, uint32_t kind) { const Layer *l = mesh_layer(m, name); return l && l->data.kind == kind ? l : NULL; }
static uint32_t mat_of(const Layer *mat, size_t f) { return mat ? AT(mat->data.u32, f) : 0; }

/// A piece of a strip where it is: each corner's place and that in the picture, and its material.
typedef struct { V3 at[3]; V2 uv[3]; const Material *mat; } Strip;
LIST(Strip, StripList);
static void strips_of(Mem *m, const Sheaf *s, StripList *out) {
    const Mesh *a = s->mesh;
    const Layer *uv = layer_of(a, "uv", OF_V2), *mat = layer_of(a, "mat", OF_U32);
    if (!uv) return;
    for (size_t f = 0; f < a->corners.n / 3; f++) {
        uint32_t of = mat_of(mat, f);
        if (of >= s->mats.n || !AT(s->mats, of).hair) continue;
        Strip o = {.mat = &AT(s->mats, of)};
        EACH(k) { o.at[k] = xf_point(&s->xf, AT(a->at, AT(a->corners, f * 3 + (size_t)k))); o.uv[k] = AT(uv->data.v2, f * 3 + (size_t)k); }
        PUSH(m, *out, o);
    }
}

// ------------------------------------------------------------------ how dense it lies
/// So much shade, thrown by what goes a way, at a place: shared out among the cells round it.
static void put(HairGrid *g, V3 q, float shade, V3 way) {
    size_t b[3];
    float f[3][2];
    EACH(k) {
        float x = withinf((q.c[k] - g->lo.c[k]) / g->cell - .5f, 0.f, (float)(g->n[k] - 2));
        b[k] = place((double)x);
        f[k][1] = x - (float)b[k];
        f[k][0] = 1.f - f[k][1];
    }
    // The eight are in the box: b goes no farther than two before its end.
    HairCell *at = SPAN(g->at, (b[2] * g->n[1] + b[1]) * g->n[0] + b[0], (g->n[1] + 1) * g->n[0] + 2);
    __m128 of = _mm_setr_ps(1.f, way.c[0], way.c[1], way.c[2]);
    for (int o = 0; o < 8; o++) {
        size_t i[3] = {o & 1, o >> 1 & 1, o >> 2};
        float *c = &at[(i[2] * g->n[1] + i[1]) * g->n[0] + i[0]].shade;
        _mm_storeu_ps(c, _mm_loadu_ps(c) + of * _mm_set1_ps(f[0][i[0]] * f[1][i[1]] * f[2][i[2]] * shade));
    }
}
typedef struct { HairGrid *g; float room; } Means;
static void means(void *of, size_t from, size_t to) {
    Means *a = of;
    for (size_t i = from; i < to; i++) {
        HairCell *c = &AT(a->g->at, i);
        if (!(c->shade > 0.f)) continue;
        float k = 1.f / c->shade;
        c->shade = c->shade / a->room;
        EACH(j) c->way[j] = c->way[j] * k;
    }
}
/// Half of what is met turns it round, so much more is needed to hold it.
static inline float gets_by(float met) { return 1.f / (1.f + .73f * met); }
/// Of each cell, how much light gets out along the axes, the mean of the six ways. Along x and y a sheet of z at a time.
static void opened_flat(void *of, size_t from, size_t to) {
    HairGrid *g = of;
    size_t step[2] = {1, g->n[0]}, sheet = g->n[0] * g->n[1];
    for (size_t z = from; z < to; z++) {
        const HairCell *in = SPAN(g->at, z * sheet, sheet);
        float *out = SPAN(g->open, z * sheet, sheet);
        for (int k = 0; k < 2; k++) for (size_t i = 0; i < g->n[1 - k]; i++) for (int back = 0; back < 2; back++) {
            float met = 0.f;
            for (size_t j = 0; j < g->n[k]; j++) {
                size_t c = i * step[1 - k] + (back ? g->n[k] - 1 - j : j) * step[k];
                float own = in[c].shade * g->cell * .785f;
                out[c] += gets_by(met + own * .5f) / 6.f;
                met += own;
            }
        }
    }
}
/// Along z a row of x at a time, the rows shared out.
static void opened_deep(void *of, size_t from, size_t to) {
    HairGrid *g = of;
    size_t sheet = g->n[0] * g->n[1];
    float met[256];
    for (int back = 0; back < 2; back++) for (size_t at = from; at < to; at += 256) {
        size_t many = to - at < 256 ? to - at : 256;
        for (size_t i = 0; i < many; i++) met[i] = 0.f;
        for (size_t j = 0; j < g->n[2]; j++) {
            size_t z = back ? g->n[2] - 1 - j : j;
            const HairCell *in = SPAN(g->at, z * sheet + at, many);
            float *out = SPAN(g->open, z * sheet + at, many);
            for (size_t i = 0; i < many; i++) { float own = in[i].shade * g->cell * .785f; out[i] += gets_by(met[i] + own * .5f) / 6.f; met[i] += own; }
        }
    }
}
/// Tells each cell with nothing in it, in the place of a way, how many cells off the nearest is that has something: no way leads to one
/// in fewer steps, so a ray need not look at those between.
static void past_nothing(Mem *own, HairGrid *g) {
    Flags far = {0};
    size_t all = g->at.n;
    SIZED(own, far, all);
    for (size_t i = 0; i < all; i++) far.p[i] = g->at.p[i].shade > 0.f ? 0 : 255;
    int64_t row = (int64_t)g->n[0], sheet = row * (int64_t)g->n[1], by[13];
    int off[13][3], n = 0;
    for (int z = -1; z <= 0; z++) for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) if (z < 0 || y < 0 || (!y && x < 0)) {
        SPOT(off, n)[0] = x; off[n][1] = y; off[n][2] = z;
        by[n] = z * sheet + y * row + x;
        n++;
    }
    // Once from each end: every shortest way is made of steps to a cell's neighbours, those gone through before it first.
    for (int sign = 1; sign >= -1; sign -= 2) for (size_t k = 0; k < all; k++) {
        size_t i = sign > 0 ? k : all - 1 - k, p[3] = {i % g->n[0], i / g->n[0] % g->n[1], i / (g->n[0] * g->n[1])};
        if (far.p[i] <= 1) continue;
        bool inner = true;
        EACH(c) inner = inner && p[c] > 0 && p[c] + 1 < g->n[c];
        uint8_t least_ = 255;
        for (int o = 0; o < n; o++) {
            bool in = true;
            if (!inner) EACH(c) { int64_t q = (int64_t)p[c] + sign * off[o][c]; in = in && q >= 0 && q < (int64_t)g->n[c]; }
            if (!in) continue;
            uint8_t f = AT(far, (int64_t)i + sign * by[o]);
            if (f < least_) least_ = f;
        }
        if (least_ < 255) least_++;
        if (least_ < far.p[i]) far.p[i] = least_;
    }
    for (size_t i = 0; i < all; i++) if (far.p[i]) g->at.p[i].way[0] = (float)far.p[i];
}
static void grow_box(V3 *lo, V3 *hi, V3 p) { *lo = lower(*lo, p); *hi = upper(*hi, p); }
#define COATED 0.62f
static HairGrid grid_of(Mem *m, const Linear *light, const Tress *tresses, size_t n, const StripList *strips, unsigned threads) {
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX), size;
    for (size_t i = 0; i < n; i++) for (size_t k = 0; k < tresses[i].at.n; k++) grow_box(&lo, &hi, tresses[i].at.p[k]);
    for (size_t i = 0; i < strips->n; i++) EACH(k) grow_box(&lo, &hi, strips->p[i].at[k]);
    EACH(k) size.c[k] = mostf(hi.c[k] - lo.c[k], 1e-5f);
    // Fine enough for a lock to shade the next, and no more than some millions of cells. What strips say is no finer than they are, but those of a coat
    // (they have its colour in their points) lie as close and as short as its hairs do.
    const bool fine = n || (strips->n && strips->p[0].mat->dyed);
    float long_ = mostf(mostf(size.c[0], size.c[1]), size.c[2]), parts = fine ? 400.f : 200.f, room = fine ? 2.5e6f : 6e5f;
    HairGrid g = {.cell = mostf(long_ / parts, cbrtf(size.c[0] * size.c[1] * size.c[2] / room))};
    // Room at its edges, as each part is shared out among the cells round it.
    size_t all = 1;
    EACH(k) {
        g.lo.c[k] = lo.c[k] - g.cell;
        g.n[k] = place((double)ceilf(size.c[k] / g.cell)) + 3;
        if (g.n[k] > (size_t)1 << 32 || all > ((size_t)1 << 32) / g.n[k]) give_up("hair with no end to it");
        all *= g.n[k];
    }
    SIZED(m, g.at, all);
    FILL(g.at, ((HairCell){0}));
    for (size_t i = 0; i < n; i++) {
        const Tress *t = &tresses[i];
        for (size_t s = 0; s < t->wide.n; s++) {
            const V3 *p = SPAN(t->at, s * t->points, t->points);
            for (size_t k = 0; k + 1 < t->points; k++) {
                V3 d = sub(p[k + 1], p[k]);
                float l = len(d);
                if (l <= 0.f) continue;
                float many = mostf(ceilf(l / (.6f * g.cell)), 1.f), shade = 2.f * AT(t->wide, s) * tapered(((float)k + .5f) / (float)(t->points - 1)) * l / many;
                V3 way = mul(d, 1.f / l);
                for (size_t j = 0; j < place((double)many); j++) put(&g, add(p[k], mul(d, ((float)j + .5f) / many)), shade, way);
            }
        }
    }
    for (size_t i = 0; i < strips->n; i++) {
        const Strip *t = &strips->p[i];
        V3 e = sub(t->at[1], t->at[0]), f = sub(t->at[2], t->at[0]), ways[2];
        float area = len(cross(e, f)) / 2.f;
        if (!runs(t->at, t->uv, ways)) continue;
        float many = withinf(ceilf(area / (.4f * g.cell * g.cell)), 1.f, 64.f);
        for (uint32_t k = 0; k < (uint32_t)place((double)many); k++) {
            // Evenly over it, by the two shares that fill a plane best.
            float u = part_of(.5f + .7548777f * (float)k), v = part_of(.5f + .5698403f * (float)k);
            if (u + v > 1.f) { u = 1.f - u; v = 1.f - v; }
            V2 w;
            for (int j = 0; j < 2; j++) w.c[j] = t->uv[0].c[j] * (1.f - u - v) + t->uv[1].c[j] * u + t->uv[2].c[j] * v;
            // Which way a painted lock runs there is asked of its picture.
            put(&g, add(t->at[0], add(mul(e, u), mul(f, v))), area / many * t->mat->strips.dense * material_there(t->mat, light, w, 1.f), material_runs(t->mat, w, ways[0], ways[1]));
        }
    }
    share(all, 65536, threads, means, &(Means){&g, g.cell * g.cell * g.cell});
    SIZED(m, g.open, all);
    FILL(g.open, 0.f);
    share(g.n[2], 1, threads, opened_flat, &g);
    share(g.n[0] * g.n[1], 1024, threads, opened_deep, &g);
    // Under a coat of strips lies the body, and light that goes in there does not get out behind it: what comes back goes among its hairs again. Skin
    // sends it back to strands by itself, but strips hide it.
    if (fine && !n) for (size_t i = 0; i < all; i++) AT(g.open, i) *= COATED;
    Mem own;
    mem_open(&own);
    past_nothing(&own, &g);
    mem_close(&own);
    return g;
}

// ------------------------------------------------------------------ the tree
/// A branch: its halves, or the parts from at[0] on, at[1] of them.
typedef struct Two Two;
struct Two { V3 lo, hi; Two *kids; uint32_t at[2]; };
typedef struct { Two *of; uint32_t first, n; } Work;
LIST(Work, Works);
typedef struct { Mem *m; HairParts parts; Works works, next; } Splits;
enum { BINS = 16 };
/// Three numbers and one that says nothing, side by side: every part is looked at some twenty times over.
typedef struct { __m128 lo, hi; } Bin;
#define NOTHING ((Bin){_mm_set1_ps(FLT_MAX), _mm_set1_ps(-FLT_MAX)})
static inline __m128 three(const V3 *p) { return _mm_setr_ps(p->c[0], p->c[1], p->c[2], 0.f); }
static inline V3 of_three(__m128 a) { float o[4]; _mm_storeu_ps(o, a); return v3(o[0], o[1], o[2]); }
static inline void takes(Bin *b, __m128 lo, __m128 hi) { b->lo = _mm_min_ps(b->lo, lo); b->hi = _mm_max_ps(b->hi, hi); }
static float area_of(V3 lo, V3 hi) { V3 d = sub(hi, lo); return d.c[0] < 0.f ? 0.f : d.c[0] * d.c[1] + d.c[1] * d.c[2] + d.c[2] * d.c[0]; }
static inline float area_in(const Bin *b) { return area_of(of_three(b->lo), of_three(b->hi)); }
static inline float mid_of(const HairPart *p, int k) { return (p->a.c[k] + p->b.c[k]) * .5f; }
static inline size_t bin_of(float x, float lo, float wide) { size_t i = place((double)((x - lo) / wide * (float)BINS)); return i < BINS - 1 ? i : BINS - 1; }
static inline float fours(uint32_t n) { return (float)((n + 3) / 4); }

/// One branch looked at: false when it is a leaf. `cut`: how many of its parts, now first, are its first half's.
static bool split(HairPart *p, uint32_t first, uint32_t n, Two *o, uint32_t *cut) {
    Bin all = NOTHING, mids = NOTHING;
    for (uint32_t i = 0; i < n; i++) {
        __m128 a = three(&p[i].a), b = three(&p[i].b), r = _mm_set1_ps(p[i].r), mid = (a + b) * _mm_set1_ps(.5f);
        takes(&all, _mm_min_ps(a, b) - r, _mm_max_ps(a, b) + r);
        takes(&mids, mid, mid);
    }
    *o = (Two){.lo = of_three(all.lo), .hi = of_three(all.hi)};
    if (n <= 4) { o->at[0] = first; o->at[1] = n; return false; }
    V3 lo = of_three(mids.lo), wide = sub(of_three(mids.hi), lo);
    Bin bins[3][BINS];
    uint32_t in[3][BINS] = {0};
    EACH(k) for (int i = 0; i < BINS; i++) bins[k][i] = NOTHING;
    for (uint32_t i = 0; i < n; i++) {
        // As bin_of has it, on all three axes; what comes of one with no width is not looked at, but has to be a place: none of a number that is none.
        __m128 a = three(&p[i].a), b = three(&p[i].b), r = _mm_set1_ps(p[i].r), x = ((a + b) * _mm_set1_ps(.5f) - mids.lo) / _mm_setr_ps(wide.c[0], wide.c[1], wide.c[2], 1.f) * _mm_set1_ps((float)BINS);
        int32_t to[4];
        _mm_storeu_si128((__m128i *)(void *)to, _mm_cvttps_epi32(_mm_min_ps(_mm_max_ps(x, _mm_setzero_ps()), _mm_set1_ps((float)(BINS - 1)))));
        __m128 low = _mm_min_ps(a, b) - r, high = _mm_max_ps(a, b) + r;
        EACH(k) { int32_t q = to[k] & (BINS - 1); takes(&bins[k][q], low, high); in[k][q]++; }
    }
    float best = FLT_MAX, at = 0.f;
    int axis = 0;
    EACH(k) {
        if (wide.c[k] <= 1e-9f) continue;
        float right[BINS] = {0};
        uint32_t many[BINS] = {0}, sum = 0;
        Bin acc = NOTHING;
        for (int i = BINS - 1; i > 0; i--) { takes(&acc, bins[k][i].lo, bins[k][i].hi); sum += in[k][i]; right[i] = area_in(&acc); many[i] = sum; }
        acc = NOTHING;
        sum = 0;
        for (int i = 0; i < BINS - 1; i++) {
            takes(&acc, bins[k][i].lo, bins[k][i].hi);
            sum += in[k][i];
            if (!sum || !many[i + 1]) continue;
            float cost = area_in(&acc) * fours(sum) + right[i + 1] * fours(many[i + 1]);
            if (cost < best) { best = cost; axis = k; at = lo.c[k] + wide.c[k] * (float)(i + 1) / (float)BINS; }
        }
    }
    uint32_t i = 0;
    if (best < FLT_MAX) {
        float wide_ = wide.c[axis];
        size_t to = place((double)roundf((at - lo.c[axis]) / wide_ * (float)BINS));
        for (uint32_t j = 0; j < n; j++) if (bin_of(mid_of(&p[j], axis), lo.c[axis], wide_) < to) { HairPart t = p[i]; p[i] = p[j]; p[j] = t; i++; }
    }
    *cut = i == 0 || i == n ? n / 2 : i;
    return true;
}
static void grow(Mem *m, Room *room, HairPart *p, uint32_t first, uint32_t n, Two *o) {
    uint32_t cut;
    if (!split(p, first, n, o, &cut)) return;
    o->kids = file_room(m, room, 2 * sizeof *o->kids);
    grow(m, room, p, first, cut, &o->kids[0]);
    grow(m, room, p + cut, first + cut, n - cut, &o->kids[1]);
}
/// Large branches once each, their halves put down for the next round; the others to their ends.
static void branches(void *of, size_t from, size_t to) {
    Splits *s = of;
    Room room = {0};
    for (size_t i = from; i < to; i++) {
        Work w = AT(s->works, i);
        HairPart *p = SPAN(s->parts, w.first, w.n);
        uint32_t cut;
        AT(s->next, i * 2) = AT(s->next, i * 2 + 1) = (Work){0};
        if (w.n <= 4096) { grow(s->m, &room, p, w.first, w.n, w.of); continue; }
        if (!split(p, w.first, w.n, w.of, &cut)) continue;
        w.of->kids = file_room(s->m, &room, 2 * sizeof *w.of->kids);
        AT(s->next, i * 2) = (Work){&w.of->kids[0], w.first, cut};
        AT(s->next, i * 2 + 1) = (Work){&w.of->kids[1], w.first + cut, w.n - cut};
    }
}
#define NO_NODE ({ HairNode n_; for (int c_ = 0; c_ < 3; c_++) for (int l_ = 0; l_ < 4; l_++) { n_.lo[c_][l_] = FLT_MAX; n_.hi[c_][l_] = -FLT_MAX; } for (int l_ = 0; l_ < 4; l_++) n_.to[l_] = HAIR_NONE; n_; })
static uint32_t flat(Mem *m, const Two *t, const HairParts *parts, Hair *h) {
    if (!t->kids) {
        HairPack p = {.id = {HAIR_NONE, HAIR_NONE, HAIR_NONE, HAIR_NONE}};
        for (uint32_t l = 0; l < t->at[1] && l < 4; l++) {
            const HairPart *x = &AT(*parts, t->at[0] + l);
            EACH(c) { p.a[c][l] = x->a.c[c]; p.b[c][l] = x->b.c[c]; }
            p.r[l] = x->r; p.id[l] = x->id; p.span[l] = x->span; p.ways[0][l] = x->ways[0]; p.ways[1][l] = x->ways[1];
        }
        PUSH(m, h->packs, p);
        return HAIR_LEAF | (uint32_t)(h->packs.n - 1);
    }
    // The larger half opened until there are four; of two as large the later.
    const Two *four[5] = {&t->kids[0], &t->kids[1]};
    int n = 2;
    while (n < 4) {
        int at = -1;
        float most_ = 0.f;
        for (int i = 0; i < n; i++) if (four[i]->kids) { float a = area_of(four[i]->lo, four[i]->hi); if (at < 0 || rank(a) >= rank(most_)) { at = i; most_ = a; } }
        if (at < 0) break;
        const Two *k = four[at]->kids;
        for (int i = at; i + 1 < n; i++) four[i] = four[i + 1];
        four[n - 1] = &k[0];
        four[n++] = &k[1];
    }
    size_t own = h->nodes.n;
    PUSH(m, h->nodes, NO_NODE);
    for (int l = 0; l < n; l++) {
        uint32_t to = flat(m, four[l], parts, h);
        HairNode *o = &AT(h->nodes, own);
        EACH(c) { o->lo[c][l] = four[l]->lo.c[c]; o->hi[c][l] = four[l]->hi.c[c]; }
        o->to[l] = to;
    }
    return (uint32_t)own;
}
static void tree(Mem *m, HairParts parts, unsigned threads, Hair *h) {
    if (!parts.n) { PUSH(m, h->nodes, NO_NODE); return; }
    if (parts.n >= HAIR_LEAF) give_up("more hair than has numbers");
    Mem own;
    mem_open(&own);
    Two root = {0};
    Splits s = {.m = &own, .parts = parts};
    PUSH(&own, s.works, ((Work){&root, 0, (uint32_t)parts.n}));
    while (s.works.n) {
        SIZED(&own, s.next, s.works.n * 2);
        share(s.works.n, 1, threads, branches, &s);
        s.works.n = 0;
        for (size_t i = 0; i < s.next.n; i++) if (s.next.p[i].of) PUSH(&own, s.works, s.next.p[i]);
    }
    uint32_t at = flat(m, &root, &parts, h);
    if (at & HAIR_LEAF) {
        HairNode n = NO_NODE;
        EACH(c) { n.lo[c][0] = root.lo.c[c]; n.hi[c][0] = root.hi.c[c]; }
        n.to[0] = at;
        PUSH(m, h->nodes, n);
    }
    mem_close(&own);
}

// ------------------------------------------------------------------ all of it
LIST(HairParts, PartLists);
typedef struct { Mem *m; const Tress *t; uint32_t first; PartLists *to; } Cuts;
static uint32_t way_at(const V3 *s, size_t i, size_t n) { return scene_packed(unit(sub(s[i + 1 < n - 1 ? i + 1 : n - 1], s[(i > 1 ? i : 1) - 1]))); }
/// Whether all points between two lie on the line from one to the other, as nearly as its width shows, and that is no longer than makes a
/// slim box.
static bool straight(const V3 *s, size_t from, size_t to, float w) {
    V3 d = sub(s[to], s[from]);
    float l = len(d);
    if (l > .012f) return false;
    V3 e = l > 0.f ? mul(d, 1.f / l) : v3(0.f, 0.f, 0.f);
    for (size_t j = from + 1; j < to; j++) { V3 q = sub(s[j], s[from]); if (len(sub(q, mul(e, dot(q, e)))) > .35f * w) return false; }
    return true;
}
static void cuts(void *of, size_t from, size_t to) {
    Cuts *g = of;
    const Tress *t = g->t;
    size_t n = t->points;
    for (size_t c = from; c < to; c++) {
        HairParts out = {0};
        for (size_t k = c * 256; k < (c + 1) * 256 && k < t->wide.n; k++) {
            const V3 *s = SPAN(t->at, k * n, n);
            float w = AT(t->wide, k);
            for (size_t a = 0, b; a + 1 < n; a = b) {
                b = a + 1;
                while (b < n - 1 && straight(s, a, b + 1, w)) b++;
                float u = (float)(a + b) / 2.f / (float)(n - 1);
                HairPart p = {s[a], s[b], w * tapered(u), (g->first + (uint32_t)k) << HAIR_ALONG | (uint32_t)((float)a / (float)(n - 1) * 4095.f), {way_at(s, a, n), way_at(s, b, n)}, (float)(b - a) / (float)(n - 1)};
                bool sound = p.a.c[0] != p.b.c[0] || p.a.c[1] != p.b.c[1] || p.a.c[2] != p.b.c[2];
                EACH(j) sound = sound && isfinite(p.a.c[j]) && isfinite(p.b.c[j]);
                if (sound) PUSH(g->m, out, p);
            }
        }
        AT(*g->to, c) = out;
    }
}
static bool alike(const Strips *a, const Strips *b) { return a->dense == b->dense && a->shine == b->shine && a->wet == b->wet && a->thin == b->thin; }
/// `bare`: they are wanted, and no tree.
static bool combed(Mem *m, const SceneTables *tables, const Tress *tresses, size_t n, const Sheaf *sheaves, size_t many, bool exact, unsigned threads, Hair *h, HairParts *bare) {
    *h = (Hair){.exact = exact};
    size_t all = 0;
    for (size_t i = 0; i < n; i++) {
        const Tress *t = &tresses[i];
        if (t->points < 2 || t->wide.n > SIZE_MAX / t->points || t->at.n != t->wide.n * t->points || t->which.n != t->wide.n || t->lock.n != t->wide.n) give_up("strands that are not as long as they say");
        all += t->wide.n;
    }
    if (all >= (size_t)1 << (32 - HAIR_ALONG)) give_up("more strands than have numbers");
    for (size_t i = 0; i < many; i++) for (size_t k = 0; k < sheaves[i].mats.n; k++) {
        const Material *a = &sheaves[i].mats.p[k];
        bool there = !a->hair;
        for (size_t j = 0; j < h->named.n && !there; j++) there = alike(&h->named.p[j], &a->strips) && a->strips.kind == h->named.p[j].kind;
        if (!there) PUSH(m, h->named, a->strips);
    }
    if (!all && !h->named.n) return false;
    Mem own;
    mem_open(&own);
    HairParts parts = {0};
    Mem *of = bare ? m : &own;
    SIZED(m, h->own, all);
    uint32_t first = 0;
    for (size_t i = 0; i < n; i++) {
        const Tress *t = &tresses[i];
        for (size_t k = 0; k < t->wide.n; k++) {
            uint32_t which = AT(t->which, k);
            HairTint tint = hair_tint(&t->look, t->seed, which, AT(t->lock, k));
            if (which < t->tones.n) tint.own = (MaybeV3){true, AT(t->tones, which)};
            if (which < t->tips.n) tint.tip = (MaybeV3){true, AT(t->tips, which)};
            AT(h->own, first + k) = (HairOwn){(uint32_t)i, tint};
        }
        PartLists made = {0};
        SIZED(&own, made, (t->wide.n + 255) / 256);
        share(made.n, 1, threads, cuts, &(Cuts){&own, t, first, &made});
        for (size_t k = 0; k < made.n; k++) { size_t at = parts.n; SIZED(of, parts, at + made.p[k].n); copy(parts.p + at, made.p[k].p, made.p[k].n * sizeof *parts.p); }
        first += (uint32_t)t->wide.n;
        PUSH(m, h->kinds, hair_kind(m, &t->look, t->thin, threads));
    }
    StripList strips = {0};
    for (size_t i = 0; i < many; i++) strips_of(&own, &sheaves[i], &strips);
    for (size_t i = 0; i < h->named.n; i++) { HairLook l = HAIR_PLAIN; l.shine = h->named.p[i].shine; l.wet = h->named.p[i].wet; PUSH(m, h->kinds, hair_kind(m, &l, h->named.p[i].thin, threads)); }
    h->grid = grid_of(m, &tables->linear, tresses, n, &strips, threads);
    if (bare) *bare = parts; else tree(m, parts, threads, h);
    h->under = hair_under(&AT(h->kinds, 0), h->kinds.p[0].look.color);
    mem_close(&own);
    return true;
}
bool hair_new(Mem *m, const SceneTables *tables, const Tress *tresses, size_t n, const Sheaf *sheaves, size_t many, bool exact, unsigned threads, Hair *h) { return combed(m, tables, tresses, n, sheaves, many, exact, threads, h, NULL); }
bool hair_combs(Mem *m, const SceneTables *tables, const Tress *tresses, size_t n, const Sheaf *sheaves, size_t many, unsigned threads, Hair *h, HairParts *parts) { *parts = (HairParts){0}; return combed(m, tables, tresses, n, sheaves, many, false, threads, h, parts); }
void hair_grown(Mem *m, Hair *h, HairParts parts, bool exact, unsigned threads) { h->exact = exact; tree(m, parts, threads, h); }
void hair_named(const Strips *named, size_t many, size_t kinds, Material *mats, size_t n) {
    for (size_t i = 0; i < n; i++) if (mats[i].hair) {
        mats[i].strips.kind = HAIR_NONE;
        for (size_t k = 0; k < many; k++) if (alike(&named[k], &mats[i].strips) && named[k].kind == HAIR_NONE) { mats[i].strips.kind = (uint32_t)(kinds - many + k); break; }
    }
}
void hair_name(const Hair *h, Material *mats, size_t n) { hair_named(h->named.p, h->named.n, h->kinds.n, mats, n); }
/// Hair that bends by steps shines in patches: here it is smooth from one piece of a strip to the next.
bool hair_combed(Mem *m, const Mesh *a, const Material *mats, size_t n, Mesh *out) {
    const Layer *uv = layer_of(a, "uv", OF_V2), *mat = layer_of(a, "mat", OF_U32), *normal = layer_of(a, "normal", OF_V3);
    bool any = false;
    for (size_t i = 0; i < n; i++) any = any || mats[i].hair;
    if (!uv || !any) return false;
    Mem own;
    mem_open(&own);
    V3s down = {0};
    SIZED(&own, down, a->at.n);
    FILL(down, v3(0.f, 0.f, 0.f));
    Data ways = {.kind = OF_V3};
    ways.v3 = (V3s){0};
    size_t all = a->corners.n / 3;
    #define ON(f) (mat_of(mat, f) < n && mats[mat_of(mat, f)].hair)
    for (size_t f = 0; f < all; f++) if (ON(f)) {
        V3 t[3], d[2];
        EACH(k) t[k] = AT(a->at, AT(a->corners, f * 3 + (size_t)k));
        if (!runs(t, SPAN(uv->data.v2, f * 3, 3), d)) continue;
        d[1] = mul(d[1], mostf(len(cross(sub(t[1], t[0]), sub(t[2], t[0]))), 1e-12f));
        EACH(k) { V3 *o = &AT(down, a->corners.p[f * 3 + (size_t)k]); *o = add(*o, d[1]); }
    }
    SIZED(m, ways.v3, all * 3);
    for (size_t f = 0; f < all; f++) {
        V3 t[3], *o = SPAN(ways.v3, f * 3, 3);
        EACH(k) t[k] = AT(a->at, AT(a->corners, f * 3 + (size_t)k));
        if (ON(f)) EACH(k) o[k] = unit(AT(down, a->corners.p[f * 3 + (size_t)k]));
        else if (normal) EACH(k) o[k] = AT(normal->data.v3, f * 3 + (size_t)k);
        else o[0] = o[1] = o[2] = unit(cross(sub(t[1], t[0]), sub(t[2], t[0])));
    }
    #undef ON
    *out = mesh_copy(m, a);
    if (!mesh_set(m, out, "normal", BY_CORNER, &ways)) give_up("ways for each corner that are not");
    mem_close(&own);
    return true;
}
