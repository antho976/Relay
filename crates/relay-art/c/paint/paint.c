// src/tex/paint.rs in C: the coats of a recipe worked out pixel by pixel. Heights first, for all of the picture; then what stands over or under
// its neighbours is known, which the colours may ask for (dirt in a groove, wear on a crest), and the heights' slopes become the normal map.
#include "paint/paint.h"
#include <float.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include "base/eight.h"
#include "base/sort.h"
#include "file/png.h"
#include "paint/again.h"
#include "paint/shore.h"

/// Places worked out at once.
enum { RUN = 256 };

void paint_say(Mem *m, Words *notes, const char *how, ...) {
    va_list a;
    va_start(a, how);
    va_list b;
    va_copy(b, a);
    int n = vsnprintf(NULL, 0, how, a);
    va_end(a);
    Bytes t = {0};
    SIZED(m, t, (size_t)(n < 0 ? 0 : n) + 1);
    vsnprintf((char *)t.p, t.n, how, b);
    va_end(b);
    PUSH(m, *notes, (const char *)t.p);
}

// ---- what a colour is
/// How a linear colour is written, 0 to 1.
float paint_seen(float x) {
    x = withinf(x, 0.f, 1.f);
    return x <= 0.0031308f ? x * 12.92f : 1.055f * powf(x, 1.f / 2.4f) - 0.055f;
}
double paint_light(double x) { return x <= 0.04045 ? x / 12.92 : pow((x + 0.055) / 1.055, 2.4); }
static inline uint8_t byte(float x) { x = withinf(x, 0.f, 1.f) * 255.f + 0.5f; return x > 0.f ? (uint8_t)x : 0; }

// ---- fields of this part, and coats
Field paint_above(const What *what, uint32_t dear) { return (Field){.is = F_ABOVE, .k = dear, .what = what}; }
Field rim_field(Mem *m, double r, bool low) {
    size_t cap = 0;
    RimAsk *a = mem_grow(m, NULL, &cap, 1, sizeof *a);
    Words said = {0};
    paint_say(m, &said, "%s %.17g", low ? "crease" : "rim", r);
    *a = (RimAsk){{low ? WHAT_CREASE : WHAT_RIM, said.p[0]}, r};
    return paint_above(&a->what, 1);
}
static const RimAsk *rim_of(const Field *f, bool *low) {
    if (f->is != F_ABOVE) return NULL;
    const What *w = f->what;
    *low = w->is == WHAT_CREASE;
    return w->is == WHAT_RIM || *low ? f->what : NULL;
}
static uint32_t what_of(const Field *f) { return f->is == F_ABOVE ? ((const What *)f->what)->is : 0; }
static bool is_shore(const Field *f) { const uint32_t is = what_of(f); return is == WHAT_MARGIN || is == WHAT_RUNS; }
/// What is found before the heights knows nothing of them.
static void level_with(void *none, Field *f) { (void)none; if (f->is == F_RAISED || f->is == F_SUNK) *f = field_num(0.); }
static Field flat(Mem *m, const Field *f) {
    Field o = *f, over = {.is = F_RAISED, .a = f->a, .b = f->a * 0.25}, under = {.is = F_SUNK, .a = f->a, .b = f->a * 0.25};
    bool low = false;
    const RimAsk *rim = rim_of(f, &low);
    if (rim) { over.a = under.a = rim->r; over.b = under.b = rim->r * 0.25; return low ? under : over; }
    switch (f->is) {
        case F_AO: under.a = least(f->a, 0.05); under.b = under.a * 0.3; return field_turned(m, under);
        case F_CAVITY: return under;
        case F_EDGE: case F_PROUD: return over;
        case F_THIN: case F_BESIDE: return field_num(0.);
        default: break;
    }
    o.of = (Fields){0};
    for (size_t i = 0; i < f->of.n; i++) { Field x = flat(m, &f->of.p[i]); if (is_shore(f)) field_each(&x, level_with, NULL); PUSH(m, o.of, x); }
    return o;
}
static const Field *flat_some(Mem *m, const Field *f, size_t n) {
    if (!f) return NULL;
    Fields o = {0};
    for (size_t i = 0; i < n; i++) { Field x = flat(m, &f[i]); PUSH(m, o, x); }
    return o.p;
}
Coat paint_flat(Mem *m, const Coat *c) {
    Coat o = *c;
    if (c->color.is == PAINT_RAMP) o.color.field = flat(m, &c->color.field);
    if (c->glow.is == PAINT_RAMP) o.glow.field = flat(m, &c->glow.field);
    o.rough = flat_some(m, c->rough, 1); o.metal = flat_some(m, c->metal, 1); o.height = flat_some(m, c->height, 1);
    o.mask = flat_some(m, c->mask, 1); o.alpha = flat_some(m, c->alpha, 1); o.clear = flat_some(m, c->clear, 1); o.lean = flat_some(m, c->lean, 3);
    return o;
}

// ---- how a mesh's parts lie
void paint_ways(double a[3][3], V3 out[3]) {
    static const int P[3] = {0, 0, 1}, Q[3] = {1, 2, 2};
    double v[3][3] = {{1., 0., 0.}, {0., 1., 0.}, {0., 0., 1.}};
    for (int turn = 0; turn < 12; turn++) for (int i = 0; i < 3; i++) {
        int p = P[i], q = Q[i];
        if (fabs(a[p][q]) < 1e-15) continue;
        double t = 0.5 * atan2(2. * a[p][q], a[q][q] - a[p][p]), s = sin(t), c = cos(t);
        for (int r = 0; r < 3; r++) { double x = a[r][p], y = a[r][q]; a[r][p] = c * x - s * y; a[r][q] = s * x + c * y; }
        for (int k = 0; k < 3; k++) { double x = a[p][k], y = a[q][k]; a[p][k] = c * x - s * y; a[q][k] = s * x + c * y; }
        for (int r = 0; r < 3; r++) { double x = v[r][p], y = v[r][q]; v[r][p] = c * x - s * y; v[r][q] = s * x + c * y; }
    }
    int by[3] = {0, 1, 2};
    // Three in order, the greatest first, two alike as they were.
    for (int i = 1; i < 3; i++) for (int j = i; j > 0 && a[by[j]][by[j]] > a[by[j - 1]][by[j - 1]]; j--) { int t = by[j]; by[j] = by[j - 1]; by[j - 1] = t; }
    for (int i = 0; i < 2; i++) {
        V3 x = v3((float)v[0][by[i]], (float)v[1][by[i]], (float)v[2][by[i]]);
        float m = 0.f;
        for (int k = 0; k < 3; k++) if (fabsf(x.c[k]) > fabsf(m) + 1e-4f) m = x.c[k];
        out[i] = m < 0.f ? mul(x, -1.f) : x;
    }
    out[2] = cross(out[0], out[1]);
}
static const uint32_t *of_faces(const Mesh *m, const char *name) {
    const Layer *l = mesh_layer(m, name);
    return l && l->data.kind == OF_U32 && l->by == BY_FACE && l->data.u32.n == faces_of(m) ? l->data.u32.p : NULL;
}
Frames paint_frames(Mem *m, const Mesh *mesh) {
    static const int X[6] = {0, 1, 2, 0, 0, 1}, Y[6] = {0, 1, 2, 1, 2, 2};
    typedef struct { double w, p[3], c[6]; } Lie_;
    LIST(Lie_, Lies_);
    const uint32_t *part = of_faces(mesh, "part");
    size_t faces = faces_of(mesh), count = 1;
    if (part) for (size_t f = 0; f < faces; f++) if (part[f] >= count) count = (size_t)part[f] + 1;
    Mem own;
    mem_open(&own);
    Lies_ sums = {0};
    Frames out = {0};
    SIZED(&own, sums, count);
    FILL(sums, ((Lie_){0}));
    SIZED(m, out, count);
    for (size_t i = 0; i < count; i++) { out.p[i].ends[0] = FLT_MAX; out.p[i].ends[1] = -FLT_MAX; }
    for (size_t f = 0; f < faces; f++) {
        size_t of = part ? part[f] : 0, from = mesh->from.p[f], n = mesh->from.p[f + 1] - from;
        const uint32_t *v = SPAN(mesh->corners, from, n);
        double a = (double)len(face_way(mesh, f)) / 3.;
        float *ends = out.p[of].ends;
        for (size_t c = 0; c < n; c++) { float z = AT(mesh->at, v[c]).c[2]; ends[0] = leastf(ends[0], z); ends[1] = mostf(ends[1], z); }
        Lie_ *s = &sums.p[of];
        if (n < 3) give_up("a face of fewer than three corners");
        for (int k = 0; k < 3; k++) {
            // The middle of each edge: exact for a flat triangle.
            D3 p = dmul(dadd(wide(mesh->at.p[v[k]]), wide(mesh->at.p[v[(k + 1) % 3]])), 0.5);
            s->w += a;
            for (int i = 0; i < 3; i++) s->p[i] += a * p.c[i];
            for (int i = 0; i < 6; i++) s->c[i] += a * p.c[X[i]] * p.c[Y[i]];
        }
    }
    for (size_t i = 0; i < count; i++) {
        const Lie_ *s = &sums.p[i];
        double w = most(s->w, 1e-12), at[3], cov[3][3];
        for (int k = 0; k < 3; k++) { at[k] = s->p[k] / w; out.p[i].at.c[k] = (float)at[k]; }
        for (int k = 0; k < 6; k++) cov[X[k]][Y[k]] = cov[Y[k]][X[k]] = s->c[k] / w - at[X[k]] * at[Y[k]];
        double had[3][3];
        memcpy(had, cov, sizeof had);
        paint_ways(cov, out.p[i].axes);
        // As far spread one way across as the other: it is turned about the third. Alike all three ways, it stands.
        double e[3] = {0.};
        for (int k = 0; k < 3; k++) for (int x = 0; x < 3; x++) for (int y = 0; y < 3; y++) e[k] += had[x][y] * (double)out.p[i].axes[k].c[x] * (double)out.p[i].axes[k].c[y];
        const bool thin = e[1] - e[2] < .03 * e[1], flat_ = e[0] - e[1] < .03 * e[0];
        V3 axle = v3(0.f, 0.f, 1.f);
        if (thin != flat_) axle = out.p[i].axes[thin ? 0 : 2];
        if (axle.c[2] < 0.f) axle = mul(axle, -1.f);
        if (axle.c[2] > .985f) axle = v3(0.f, 0.f, 1.f);
        out.p[i].axle = axle;
        out.p[i].turned = thin || flat_;
        out.p[i].seed = noise_hash((int32_t)i, 11, 5, 77);
    }
    mem_close(&own);
    return out;
}

// ---- pictures of numbers
typedef struct { const float *src, *w; float *a, *b; size_t side, r; bool wrap; } Blur;
enum { STRIP = 64, ROWS = 16 };
/// Up to STRIP lines side by side, each blurred down: `n` places of each, `row` numbers from one to the next. `a` is the mean, `b` how much there was.
HOT void paint_blur_body(const float *src, const float *w, float *a, float *b, size_t n, size_t row, size_t wide_, size_t r0, bool wrap) {
    double sum[STRIP] = {0.}, all[STRIP] = {0.};
    const int64_t side = (int64_t)n, r = (int64_t)r0;
    const double by = (double)(2 * r + 1);
#define SPOT_(i) ({ int64_t p_ = (i); if (wrap) { p_ %= side; if (p_ < 0) p_ += side; } p_; })
#define ALONG(p, sign) if (p >= 0 && p < side) { const float *s_ = src + (size_t)p * row, *w_ = w + (size_t)p * row; for (size_t x = 0; x < wide_; x++) { sum[x] = sum[x] sign (double)(s_[x] * w_[x]); all[x] = all[x] sign (double)w_[x]; } }
    for (int64_t i = -r; i <= r; i++) { const int64_t p = SPOT_(i); ALONG(p, +) }
    for (int64_t y = 0; y < side; y++) {
        float *a_ = a + (size_t)y * row, *b_ = b + (size_t)y * row;
        for (size_t x = 0; x < wide_; x++) { a_[x] = all[x] > 1e-6 ? (float)(sum[x] / all[x]) : 0.f; b_[x] = (float)(all[x] / by); }
        const int64_t p = SPOT_(y + r + 1), q = SPOT_(y - r);
        ALONG(p, +)
        ALONG(q, -)
    }
#undef ALONG
#undef SPOT_
}
TWICE(paint_blur, (const float *src, const float *w, float *a, float *b, size_t n, size_t row, size_t wide_, size_t r0, bool wrap), (src, w, a, b, n, row, wide_, r0, wrap))
/// Down the picture, a strip at a time.
static void blur_down(void *of, size_t from, size_t to) {
    const Blur *b = of;
    for (size_t k = from; k < to; k++) { const size_t x = k * STRIP; paint_blur(b->src + x, b->w + x, b->a + x, b->b + x, b->side, b->side, b->side - x < STRIP ? b->side - x : STRIP, b->r, b->wrap); }
}
/// `many` lines of `n` numbers laid down as columns ROWS apart, or up again.
static void turn_in(const float *from, size_t n, size_t many, float *to) { for (size_t x0 = 0; x0 < n; x0 += 16) for (size_t y = 0; y < many; y++) for (size_t x = x0; x < x0 + 16 && x < n; x++) to[x * ROWS + y] = from[y * n + x]; }
static void turn_out(const float *from, size_t n, size_t many, float *to) { for (size_t x0 = 0; x0 < n; x0 += 16) for (size_t y = 0; y < many; y++) for (size_t x = x0; x < x0 + 16 && x < n; x++) to[y * n + x] = from[x * ROWS + y]; }
/// Along its rows, some of them at a time, which stand as columns while they are blurred.
static void blur_along(void *of, size_t from, size_t to) {
    const Blur *b = of;
    const size_t n = b->side;
    Mem own;
    mem_open(&own);
    Floats room = {0};
    SIZED(&own, room, n * ROWS * 4);
    float *s = room.p, *w = s + n * ROWS, *a = w + n * ROWS, *o = a + n * ROWS;
    for (size_t k = from; k < to; k++) {
        const size_t y = k * ROWS, many = n - y < ROWS ? n - y : ROWS;
        turn_in(b->src + y * n, n, many, s);
        turn_in(b->w + y * n, n, many, w);
        paint_blur(s, w, a, o, n, ROWS, many, b->r, b->wrap);
        turn_out(a, n, many, b->a + y * n);
        turn_out(o, n, many, b->b + y * n);
    }
    mem_close(&own);
}
typedef struct { const uint32_t *faces; float *to; const float *h; } Filling;
static void weigh(void *of, size_t from, size_t to) { Filling *w = of; for (size_t i = from; i < to; i++) w->to[i] = w->faces[i] != NONE ? 1.f : 0.f; }
/// The mean of a picture over squares `r` pixels either way, of the places that have one, twice over: along its rows, then
/// down its columns.
static Floats blurred(Mem *mem, Floats h, const PaintAsk *ask, float wide_, float px, unsigned threads) {
    size_t side = ask->side, all = side * side, r = place((double)(wide_ / px / 2.f)), most_ = side / 4 > 1 ? side / 4 : 1;
    r = r < 1 ? 1 : r > most_ ? most_ : r;
    Mem own;
    mem_open(&own);
    Floats w = {0}, a = {0}, b = {0}, c = {0};
    SIZED(&own, w, all); SIZED(&own, b, all); SIZED(&own, c, all); SIZED(mem, a, all);
    share(all, 1 << 16, threads, weigh, &(Filling){ask->faces.p, w.p, NULL});
    Blur q = {.side = side, .r = r, .wrap = ask->tiled};
    const float *src = h.p, *by = w.p;
    float *to[2] = {b.p, a.p}, *has[2] = {c.p, w.p};
    for (int pass = 0; pass < 4; pass++) {
        q.src = src; q.w = by; q.a = to[pass % 2]; q.b = has[pass % 2];
        if (pass % 2) share((side + STRIP - 1) / STRIP, 1, threads, blur_down, &q); else share((side + ROWS - 1) / ROWS, 1, threads, blur_along, &q);
        src = q.a; by = q.b;
    }
    mem_close(&own);
    return a;
}
static void over_mean(void *of, size_t from, size_t to) { Filling *w = of; for (size_t i = from; i < to; i++) w->to[i] = w->h[i] - w->to[i]; }
/// How far each place stands over what is round it.
static Over over_of(Mem *mem, Floats h, const PaintAsk *ask, double wide_, float px, unsigned threads) {
    Mem own;
    mem_open(&own);
    Floats b = blurred(&own, h, ask, (float)wide_, px, threads);
    share(b.n, 1 << 16, threads, over_mean, &(Filling){NULL, b.p, h.p});
    Over o = {wide_, relief_new(mem, b, threads)};
    mem_close(&own);
    return o;
}

// ---- a row of a picture, in runs of one material and piece
typedef struct {
    const PaintAsk *ask;
    const Stuffs *stuffs;
    Floats metres;
    Found *found;
    Flags kinds, only;                   // which material each pixel is of, and which of them are painted: all where there are none
    unsigned threads;
} Ctx;
typedef void (*Each)(void *of, Batch *b, const CoatRefs *coats, size_t from);
/// What one thread keeps from row to row.
typedef struct { Batch b; Mem mem; CoatRefs coats; } Hand;
static void hand_open(Hand *h) { *h = (Hand){0}; batch_open(&h->b); mem_open(&h->mem); }
static void hand_close(Hand *h) { batch_close(&h->b); mem_close(&h->mem); }
static bool stopped(const PaintAsk *a) { return a->stop && atomic_load_explicit(a->stop, memory_order_relaxed); }
static void walk(const Ctx *w, Hand *hand, size_t y, Each each, void *of) {
    const PaintAsk *a = w->ask;
    const Found *found = w->found;
    size_t side = a->side, from = 0;
    if (stopped(a)) return;
    Batch *b = &hand->b;
    Mem *m = &b->mem;
    const uint32_t *faces = SPAN(a->faces, y * side, side), *pieces = a->model->layout->piece.p;
    const Under *hits = a->hits.n ? SPAN(a->hits, y * side, side) : NULL;
    uint32_t last_piece = NONE, last_mat = NONE;
    batch_clear(b);
    for (size_t x = 0; x <= side; x++) {
        uint32_t face = x < side ? faces[x] : NONE, piece = NONE, mat = NONE;
        Spot s = {0};
        if (face != NONE && w->only.n) { uint8_t k = AT(w->kinds, y * side + x); if (k >= w->only.n || !w->only.p[k]) face = NONE; }
        float px = (float)x + 0.5f, py = (float)y + 0.5f;
        if (face != NONE) {
            V3 out;
            s = bake_spot(a->model, face, side, px, py, false, a->high ? &out : NULL);
            if (a->high) s = bake_moved(a->high, s, out, hits ? &hits[x] : &(Under){.face = NONE});
            piece = pieces[face];
            mat = s.mat;
        }
        bool same = piece == last_piece && mat == last_mat;
        if (b->p.n && (!same || b->p.n == RUN)) { each(of, b, &hand->coats, from); batch_clear(b); }
        if (face != NONE && !b->p.n) {
            from = x;
            b->px = w->metres.p[face];
            b->mat = mat;
            b->turned = piece < found->turns.n;
            if (b->turned) memcpy(b->turn, found->turns.p[piece].c, sizeof b->turn);
            if (!same) {
                hand->coats.n = 0;
                if (mat < a->layers.n && a->layers.p[mat].is) for (size_t i = 0; i < a->layers.p[mat].coats.n; i++) PUSH(&hand->mem, hand->coats, a->layers.p[mat].coats.p[i]);
                for (size_t i = 0; i < a->over.n; i++) PUSH(&hand->mem, hand->coats, a->over.p[i]);
            }
        }
        last_piece = piece;
        last_mat = mat;
        if (face == NONE) continue;
        PUSH(m, b->p, s.p);
        PUSH(m, b->n, s.n);
        PUSH(m, b->flat, s.flat);
        PUSH(m, b->uv, (V2){{px / (float)side, py / (float)side}});
        PUSH(m, b->part, s.part);
        if (found->marked) {
            // What no ray found is the light surface, which has no marks of the detailed one.
            Round r = {0};
            if (!a->high) r = bake_points(a->model, face, side, px, py);
            else if (hits && hits[x].face != NONE) r = bake_high_points(a->high, hits[x].face, s.p);
            PUSH(m, b->of, r);
            if (found->scene.sharp.n) PUSH(m, b->face, a->high ? hits ? hits[x].face : NONE : face);
        }
        PUSH(m, b->at, (uint32_t)(y * side + x));
    }
}

// ---- what is asked of the parts above, and of this one
static const char near_edges = 0;
static void up_run(void *of, const void *what, Batch *b, const Scene *s, Floats out) {
    const Ctx *w = of;
    const What *is = what;
    if (is->is == WHAT_RIM || is->is == WHAT_CREASE) {
        const Rims *rims = w->found->rims;
        if (!rims) { FILL(out, 0.f); return; }
        bool fresh;
        RimNear *near = batch_kept(b, &near_edges, sizeof *near, &fresh);
        if (fresh) rim_nears(rims, b->p.p, b->n.p, b->p.n, near);
        for (size_t i = 0; i < out.n; i++) out.p[i] = rim_much(((const RimAsk *)what)->r, is->is == WHAT_CREASE, &near[i]);
        return;
    }
    if (is->is == WHAT_MARGIN || is->is == WHAT_RUNS) {
        const Shoreds *all = &w->found->shores;
        const Shored *it = NULL;
        for (size_t i = 0; i < all->n && !it; i++) if (all->p[i].what == what || (all->p[i].what->is == is->is && !strcmp(all->p[i].said, is->said))) it = &all->p[i];
        // On a shape that is still being made there is no picture to find a line on: all of it lies outside.
        if (!it) { FILL(out, is->is == WHAT_MARGIN ? -(float)((const MarginAsk *)what)->reach : 0.f); return; }
        for (size_t i = 0; i < out.n; i++) out.p[i] = (float)AT(it->v, AT(b->at, i)) * it->by;
        return;
    }
    if (w->stuffs && w->stuffs->above.run) w->stuffs->above.run(w->found->above, what, b, s, out);
    else FILL(out, 0.f);
}
static size_t up_line(void *of, const void *line) {
    const Laids *l = &((const Ctx *)of)->found->p.lines;
    for (size_t i = 0; i < l->n; i++) if (l->p[i].way == line || way_same(l->p[i].way, line)) return i;
    return SIZE_MAX;
}
static void up_off(void *of, size_t line, const Batch *b, Offs out) { way_at(&AT(((const Ctx *)of)->found->p.lines, line), b, out); }
#define UP(call) const Ctx *w = of; return w->stuffs && w->stuffs->above.call && w->stuffs->above.call
static bool up_boards(void *of, const Batch *b, double wide_, Boards out) { UP(boards)(w->found->above, b, wide_, out); }
static bool up_ends(void *of, const Batch *b, Floats out) { UP(ends)(w->found->above, b, out); }
static bool up_course(void *of, const Batch *b, float length, float high, V2s out) { UP(course)(w->found->above, b, length, high, out); }

// ---- where a field crosses a half, and what runs down from there
typedef struct { const Ctx *w; const Field *f; Flags wears; Floats v; V3s p, n; } Shoring;
typedef struct { Shoring *s; size_t y; } ShoreRow;
static void shore_run(void *of, Batch *b, const CoatRefs *coats, size_t from) {
    (void)coats;
    const ShoreRow *r = of;
    Shoring *s = r->s;
    if (b->mat < s->wears.n && !s->wears.p[b->mat]) return;
    const size_t n = b->p.n, at = r->y * s->w->ask->side + from;
    Floats v = {SPAN(s->v, at, n), n, n};
    copy(SPAN(s->p, at, n), b->p.p, n * sizeof(V3));
    copy(SPAN(s->n, at, n), b->n.p, n * sizeof(V3));
    if (s->f) field_run(s->f, b, &s->w->found->scene, v); else FILL(v, 0.f);
}
static void shore_rows(void *of, size_t from, size_t to) {
    Hand hand;
    hand_open(&hand);
    for (size_t y = from; y < to; y++) walk(((Shoring *)of)->w, &hand, y, shore_run, &(ShoreRow){of, y});
    hand_close(&hand);
}
static bool is_that(const void *of, const Field *f) { const What *a = of; return what_of(f) == a->is && !strcmp(((const What *)f->what)->said, a->said); }
/// Those a field asks for, what they are asked of first.
static void shore_find(const Ctx *w, const Field *f) {
    for (size_t i = 0; i < f->of.n; i++) shore_find(w, &f->of.p[i]);
    const PaintAsk *ask = w->ask;
    Found *found = w->found;
    if (!is_shore(f) || stopped(ask)) return;
    const What *what = f->what;
    for (size_t i = 0; i < found->shores.n; i++) if (found->shores.p[i].what->is == what->is && !strcmp(found->shores.p[i].said, what->said)) return;
    const size_t all = ask->side * ask->side;
    Mem own;
    mem_open(&own);
    // Only what wears it: a coat ends where its stuff does.
    Shoring s = {.w = w, .f = f->of.n ? &f->of.p[0] : NULL};
    SIZED(&own, s.wears, ask->layers.n);
    FILL(s.wears, 0);
    for (size_t i = 0; i < ask->layers.n; i++) for (size_t k = 0; ask->layers.p[i].is && k < ask->layers.p[i].coats.n; k++) s.wears.p[i] |= again_coat(ask->layers.p[i].coats.p[k], is_that, what);
    for (size_t k = 0; k < ask->over.n; k++) if (again_coat(ask->over.p[k], is_that, what)) FILL(s.wears, 1);
    SIZED(&own, s.v, all); SIZED(&own, s.p, all); SIZED(&own, s.n, all);
    FILL(s.v, NAN); FILL(s.p, v3(0.f, 0.f, 0.f)); FILL(s.n, v3(0.f, 0.f, 0.f));
    share(ask->side, 4, w->threads, shore_rows, &s);
    const ShorePic pic = {.v = s.v, .p = s.p, .n = s.n, .faces = ask->faces.p, .pieces = ask->model->layout->piece.p, .side = ask->side, .tiled = ask->tiled, .tile = ask->tile, .px = found->p.px, .threads = w->threads};
    const Shores line = s.f ? shore_line(&own, &pic) : (Shores){0};
    Shored one = {.by = 1.f / 32767.f};
    size_t cap = 0;
    What *kept = mem_grow(&found->mem, NULL, &cap, 1, sizeof *kept);
    Bytes said = {0};
    bytes_put(&found->mem, &said, what->said, strlen(what->said) + 1);
    *kept = (What){what->is, (const char *)said.p};
    one.what = kept; one.said = kept->said;
    if (what->is == WHAT_MARGIN) {
        const float reach = (float)((const MarginAsk *)f->what)->reach;
        one.v = shore_margin(&found->mem, &pic, &line, reach);
        one.by = reach / 32767.f;
    } else {
        const RunSegs runs = shore_runs(&own, &pic, f->what, &line, ask->tiled ? NULL : paint_tree(&found->p));
        one.v = shore_wet(&found->mem, &pic, &runs);
    }
    PUSH(&found->mem, found->shores, one);
    mem_close(&own);
}

// ---- heights
typedef struct { const Ctx *w; Floats height; bool level; } Heights;
typedef struct { Heights *h; size_t y; } HeightRow;
static void height_run(void *of, Batch *b, const CoatRefs *coats, size_t from) {
    HeightRow *r = of;
    const Scene *s = &r->h->w->found->scene;
    size_t n = b->p.n;
    float *row = SPAN(r->h->height, r->y * r->h->w->ask->side + from, n), mask[RUN], high[RUN];
    Floats m = {mask, n, RUN}, h = {high, n, RUN};
    for (size_t k = 0; k < coats->n; k++) {
        const Coat *l = coats->p[k];
        // What stands out is known only once all heights are: such a coat has none.
        bool relief = l->mask && again_any(l->mask, again_relief, NULL);
        float fill = (float)l->fill;
        if (!l->height) {
            if (l->fill > 0. && !relief && coat_cover(l, b, s, m)) for (size_t i = 0; i < n; i++) row[i] *= 1.f - mask[i] * fill;
            continue;
        }
        if (relief || again_any(l->height, again_relief, NULL) || !coat_cover(l, b, s, m)) continue;
        field_run(l->height, b, s, h);
        for (size_t i = 0; i < n; i++) row[i] = row[i] * (1.f - mask[i] * fill) + high[i] * mask[i];
    }
}
/// Water, wax and thick varnish lie level over what they cover, in the hollows first.
static void level_run(void *of, Batch *b, const CoatRefs *coats, size_t from) {
    HeightRow *r = of;
    const Scene *s = &r->h->w->found->scene;
    size_t n = b->p.n;
    float *row = SPAN(r->h->height, r->y * r->h->w->ask->side + from, n), mask[RUN];
    for (size_t k = 0; k < coats->n; k++) {
        const Coat *l = coats->p[k];
        if (!(l->level > 0.)) continue;
        const Over *o = NULL;
        for (size_t i = 0; i < s->relief.n && !o; i++) if (s->relief.p[i].wide == l->level) o = &s->relief.p[i];
        if (!o || !coat_cover(l, b, s, (Floats){mask, n, RUN})) continue;
        for (size_t i = 0; i < n; i++) row[i] -= mask[i] * ((float)AT(o->r.v, b->at.p[i]) * o->r.by);
    }
}
static void height_rows(void *of, size_t from, size_t to) {
    Heights *h = of;
    Hand hand;
    hand_open(&hand);
    for (size_t y = from; y < to; y++) walk(h->w, &hand, y, h->level ? level_run : height_run, &(HeightRow){h, y});
    hand_close(&hand);
}

// ---- colours, and the ways the surface faces
typedef struct {
    const Ctx *w;
    Floats height;                       // empty: nothing stands out
    const Over *fine;                    // what the painted height itself hides from the sky; NULL for nothing
    bool again, glows, clear, grain, sees;   // sees: some of it is glass, and how clear is painted
    size_t many;
    Flags color, normal, orm, glow, there, kinds, sees_;
    FineMarks marks;
    Sums sums;                           // `many` + 1 a row
} Colours;
LIST(FineOf, FineOfs);
typedef struct { uint8_t tile; float much[RUN]; } Lying;
LIST(Lying, Lyings);
typedef struct { Colours *c; size_t y; Mem *mem; Lyings lies; FineOfs ofs; } ColourRow;

static V2 slope(const Colours *c, size_t i, uint32_t f) {
    const PaintAsk *a = c->w->ask;
    if (!c->height.n) return (V2){{0.f, 0.f}};
    const uint32_t *piece = a->model->layout->piece.p;
    const float *h = c->height.p;
    size_t side = a->side, x = i % side, y = i / side;
    uint32_t own = piece[f];
    float m = c->w->metres.p[f], at[4];
    bool is[4];
    // Left, right, down, up: rows go down, green goes up.
    for (int k = 0; k < 4; k++) {
        size_t u = x, v = y;
        bool in = true;
        if (k == 0) { in = x > 0; u = in ? x - 1 : side - 1; } else if (k == 1) { in = x + 1 < side; u = in ? x + 1 : 0; }
        else if (k == 2) { in = y + 1 < side; v = in ? y + 1 : 0; } else { in = y > 0; v = in ? y - 1 : side - 1; }
        size_t j = v * side + u;
        is[k] = (in || a->tiled) && (a->faces.p[j] == NONE ? NONE : piece[a->faces.p[j]]) == own;
        at[k] = is[k] ? h[j] : 0.f;
    }
    V2 o;
    for (int k = 0; k < 2; k++) {
        int p = k * 2, q = p + 1;
        o.c[k] = is[p] && is[q] ? (at[q] - at[p]) / (2.f * m) : is[p] ? (h[i] - at[p]) / m : is[q] ? (at[q] - h[i]) / m : 0.f;
    }
    return o;
}
static void colour_run(void *of, Batch *b, const CoatRefs *coats, size_t from) {
    ColourRow *r = of;
    Colours *c = r->c;
    const PaintAsk *ask = c->w->ask;
    const Scene *s = &c->w->found->scene;
    const Scans *scans = c->w->stuffs ? &c->w->stuffs->scans : NULL;
    size_t n = b->p.n, side = ask->side, row = r->y * side + from;
    float mask[RUN], num[RUN], rough[RUN], metal[RUN], on[RUN], sees[RUN];
    V3 col[RUN], lit[RUN], new[RUN], lean[RUN];
    Floats m = {mask, n, RUN}, v = {num, n, RUN};
    V3s to = {new, n, RUN};
    bool leans = false, looks = c->grain && r->y % 2 == 1;
    for (size_t i = 0; i < n; i++) { col[i] = v3(0.21f, 0.21f, 0.21f); lit[i] = v3(0.f, 0.f, 0.f); rough[i] = 0.6f; metal[i] = 0.f; on[i] = sees[i] = 1.f; }
    // How much of each tile is still to be seen: a coat hides what was under it.
    r->lies.n = 0;
    if (looks) { PUSH(r->mem, r->lies, (Lying){0}); for (size_t i = 0; i < n; i++) r->lies.p[0].much[i] = 1.f; }
    for (size_t k = 0; k < coats->n; k++) {
        const Coat *l = coats->p[k];
        bool tile = l->grain || l->grain_scale != 0.;
        if (l->color.is == PAINT_NONE && !l->rough && !l->metal && l->glow.is == PAINT_NONE && !l->alpha && !l->clear && !l->lean && !(tile && looks)) continue;
        if (!coat_cover(l, b, s, m)) continue;
        if (tile && looks) {
            Lying *own = NULL;
            for (size_t j = 0; j < r->lies.n; j++) {
                Lying *o = &r->lies.p[j];
                for (size_t i = 0; i < n; i++) o->much[i] *= 1.f - mask[i];
                if (o->tile == l->grain) own = o;
            }
            if (own) for (size_t i = 0; i < n; i++) own->much[i] += mask[i];
            else { PUSH(r->mem, r->lies, (Lying){.tile = l->grain}); memcpy(r->lies.p[r->lies.n - 1].much, mask, n * sizeof *mask); }
        }
        if (l->color.is != PAINT_NONE) {
            coat_colour(&l->color, b, s, scans, to);
            if (l->wet > 0.) for (size_t i = 0; i < n; i++) col[i] = coat_wet(col[i], new[i], mask[i], (float)l->wet);
            else for (size_t i = 0; i < n; i++) for (int j = 0; j < 3; j++) { float o = col[i].c[j], x = l->multiply ? o * new[i].c[j] : new[i].c[j]; col[i].c[j] = o + (x - o) * mask[i]; }
        }
        for (int j = 0; j < 3; j++) {
            const Field *f = j == 0 ? l->rough : j == 1 ? l->metal : l->alpha;
            float *o = j == 0 ? rough : j == 1 ? metal : on;
            if (!f || (j == 2 && !c->clear)) continue;
            field_run(f, b, s, v);
            for (size_t i = 0; i < n; i++) o[i] += (num[i] - o[i]) * mask[i];
        }
        if (l->clear) { field_run(l->clear, b, s, v); for (size_t i = 0; i < n; i++) sees[i] += (num[i] - sees[i]) * mask[i]; }
        // A coat over a pile holds its hairs down.
        if (!c->again && leans && !l->lean && tile) for (size_t i = 0; i < n; i++) lean[i] = mul(lean[i], 1.f - mask[i]);
        if (l->lean && !c->again) {
            if (!leans) { leans = true; for (size_t i = 0; i < n; i++) lean[i] = v3(0.f, 0.f, 0.f); }
            for (int j = 0; j < 3; j++) {
                field_run(&l->lean[j], b, s, v);
                for (size_t i = 0; i < n; i++) {
                    V3 axis = v3(j == 0, j == 1, j == 2);
                    if (!ask->tiled && b->part.p[i] < s->frames.n) axis = s->frames.p[b->part.p[i]].axes[j];
                    lean[i] = add(lean[i], mul(axis, num[i] * mask[i]));
                }
            }
        }
        if (l->glow.is != PAINT_NONE) {
            coat_colour(&l->glow, b, s, scans, to);
            for (size_t i = 0; i < n; i++) for (int j = 0; j < 3; j++) lit[i].c[j] += (new[i].c[j] - lit[i].c[j]) * mask[i];
        }
    }
    if (looks && c->w->stuffs && c->w->stuffs->mark) {
        FineMark *marks = SPAN(c->marks, r->y / 2 * (side / 2), side / 2);
        SIZED(r->mem, r->ofs, r->lies.n);
        for (size_t i = 0; i < n; i++) if ((from + i) % 2 == 1) {
            for (size_t j = 0; j < r->lies.n; j++) r->ofs.p[j] = (FineOf){r->lies.p[j].tile, r->lies.p[j].much[i]};
            marks[(from + i) / 2] = c->w->stuffs->mark(r->ofs.p, r->ofs.n);
        }
    }
    if (ask->shaded) field_run(&ask->shade, b, s, v);
    else FILL(v, 1.f);
    Sum *sum = &AT(c->sums, r->y * (c->many + 1) + (b->mat < c->many ? b->mat : c->many));
    uint8_t *color = SPAN(c->color, row * 3, n * 3), *orm = SPAN(c->orm, row * 3, n * 3), *glow = c->glows ? SPAN(c->glow, row * 3, n * 3) : NULL, *clear = c->sees ? SPAN(c->sees_, row * 3, n * 3) : NULL, kind = b->mat < NOTHING ? (uint8_t)b->mat : NOTHING;
    // Teeth and mouth are painted shut in behind lips that will part.
    const char *name = b->mat < ask->names.n ? ask->names.p[b->mat] : "";
    float least_ = !strcmp(name, "Teeth") || !strcmp(name, "Mouth") ? 0.6f : 0.f;
    for (size_t i = 0; i < n; i++) {
        size_t at = b->at.p[i];
        float q[3];
        for (int k = 0; k < 3; k++) { q[k] = paint_seen(col[i].c[k]); color[i * 3 + (size_t)k] = byte(q[k]); }
        float bright = 0.2126f * q[0] + 0.7152f * q[1] + 0.0722f * q[2];
        double much = (double)bright * 4294967296.;
        sum->all++;
        sum->bright += much > 0. ? (uint64_t)much : 0;
        sum->dark += bright < 0.04f;
        sum->light += bright > 0.97f;
        orm[i * 3 + 1] = byte(withinf(rough[i], 0.03f, 1.f));
        orm[i * 3 + 2] = byte(metal[i]);
        if (glow) for (int k = 0; k < 3; k++) glow[i * 3 + (size_t)k] = byte(paint_seen(lit[i].c[k]));
        if (clear) for (int k = 0; k < 3; k++) clear[i * 3 + (size_t)k] = byte(sees[i]);
        // How it stands and what shades it is there from the last painting.
        if (c->again) continue;
        AT(c->kinds, row + i) = kind;
        float small = c->fine ? 1.f - withinf(-((float)AT(c->fine->r.v, at) * c->fine->r.by) / (float)c->fine->wide * 2.5f, 0.f, 0.7f) : 1.f;
        orm[i * 3] = byte(mostf(num[i] * small, least_));
        if (c->clear) AT(c->there, row + i) = byte(on[i]);
        V2 base = ask->hits.n ? AT(ask->hits, at).n : (V2){{0.f, 0.f}}, sl = slope(c, at, ask->faces.p[at]);
        float up = sqrtf(mostf(1.f - base.c[0] * base.c[0] - base.c[1] * base.c[1], 0.0025f));
        V3 w = unit(v3(base.c[0] / up - sl.c[0], base.c[1] / up - sl.c[1], 1.f));
        if (leans && (lean[i].c[0] != 0.f || lean[i].c[1] != 0.f || lean[i].c[2] != 0.f)) {
            V3 fr[3];
            bake_frame(ask->model, ask->faces.p[at], side, (float)(at % side) + 0.5f, (float)(at / side) + 0.5f, fr);
            w = unit(v3(w.c[0] + dot(lean[i], fr[0]) * w.c[2], w.c[1] + dot(lean[i], fr[1]) * w.c[2], w.c[2]));
        }
        if (ask->deep) {
            uint8_t *o = SPAN(c->normal, (row + i) * 6, 6);
            for (int k = 0; k < 3; k++) { uint32_t x = to_u32(withinf(w.c[k] * 0.5f + 0.5f, 0.f, 1.f) * 65535.f + 0.5f); *o++ = (uint8_t)(x >> 8); *o++ = (uint8_t)x; }
        } else {
            uint8_t *o = SPAN(c->normal, (row + i) * 3, 3);
            for (int k = 0; k < 3; k++) o[k] = byte(w.c[k] * 0.5f + 0.5f);
        }
    }
}
static void colour_rows(void *of, size_t from, size_t to) {
    Colours *c = of;
    Hand hand;
    hand_open(&hand);
    ColourRow r = {.c = c, .mem = &hand.mem};
    for (r.y = from; r.y < to; r.y++) walk(c->w, &hand, r.y, colour_run, &r);
    hand_close(&hand);
}

// ---- where two stuffs meet
typedef struct { uint8_t *color, *orm; const uint8_t *kinds; const PaintAsk *ask; Ids count; Raws raw, mixed; } Soften;
static inline uint32_t piece_of(const PaintAsk *a, size_t i) { uint32_t f = a->faces.p[i]; return f == NONE ? NONE : a->model->layout->piece.p[f]; }
static bool meets(const Soften *w, size_t i) {
    size_t side = w->ask->side, by[4] = {i - 1, i + 1, i - side, i + side};
    if (w->kinds[i] == NOTHING) return false;
    for (int k = 0; k < 4; k++) if (w->kinds[by[k]] != NOTHING && w->kinds[by[k]] != w->kinds[i] && piece_of(w->ask, by[k]) == piece_of(w->ask, i)) return true;
    return false;
}
static void soften_count(void *of, size_t from, size_t to) {
    Soften *w = of;
    size_t side = w->ask->side;
    for (size_t y = from; y < to; y++) { uint32_t n = 0; if (y && y + 1 < side) for (size_t x = 1; x + 1 < side; x++) n += meets(w, y * side + x); AT(w->count, y + 1) = n; }
}
static void soften_mix(void *of, size_t from, size_t to) {
    Soften *w = of;
    size_t side = w->ask->side;
    for (size_t y = from; y < to; y++) {
        uint32_t k = w->count.p[y];
        if (!y || y + 1 >= side || k == w->count.p[y + 1]) continue;
        for (size_t x = 1; x + 1 < side; x++) {
            size_t i = y * side + x;
            if (!meets(w, i)) continue;
            Raw was = {.at = (uint32_t)i}, now = was;
            memcpy(was.color, w->color + i * 3, 3);
            memcpy(was.orm, w->orm + i * 3, 3);
            float sums[6] = {0.f}, all = 0.f;
            for (size_t dy = 0; dy < 3; dy++) for (size_t dx = 0; dx < 3; dx++) {
                size_t j = i + dy * side + dx - side - 1;
                if (w->kinds[j] == NOTHING || piece_of(w->ask, j) != piece_of(w->ask, i)) continue;
                float g = (dx == 1 ? 2.f : 1.f) * (dy == 1 ? 2.f : 1.f);
                all += g;
                for (size_t c = 0; c < 3; c++) { sums[c] += g * (float)w->color[j * 3 + c]; sums[c + 3] += g * (float)w->orm[j * 3 + c]; }
            }
            for (int c = 0; c < 3; c++) { now.color[c] = (uint8_t)(sums[c] / all + 0.5f); now.orm[c] = (uint8_t)(sums[c + 3] / all + 0.5f); }
            AT(w->raw, k) = was;
            AT(w->mixed, k++) = now;
        }
    }
}
/// A pixel is of one stuff alone, so what is printed on a side, or stands on it in the detailed shape only, would end in steps. Where two
/// stuffs meet on one piece, each pixel takes its share of those round it. Gives back what those pixels were.
static Raws soften(Mem *m, uint8_t *color, uint8_t *orm, Flags kinds, const PaintAsk *ask, unsigned threads) {
    size_t side = ask->side;
    if (side < 3 || kinds.n != side * side) return (Raws){0};
    Mem own;
    mem_open(&own);
    Soften w = {.color = color, .orm = orm, .kinds = kinds.p, .ask = ask};
    SIZED(&own, w.count, side + 1);
    w.count.p[0] = 0;
    share(side, 16, threads, soften_count, &w);
    for (size_t y = 0; y < side; y++) w.count.p[y + 1] += w.count.p[y];
    SIZED(m, w.raw, w.count.p[side]);
    SIZED(&own, w.mixed, w.count.p[side]);
    share(side, 16, threads, soften_mix, &w);
    for (size_t i = 0; i < w.mixed.n; i++) { const Raw *r = &w.mixed.p[i]; memcpy(color + (size_t)r->at * 3, r->color, 3); memcpy(orm + (size_t)r->at * 3, r->orm, 3); }
    mem_close(&own);
    return w.raw;
}

// ---- between the pieces
typedef struct { uint32_t *at; const uint32_t *had, *faces; size_t side; int more; } Spread;
static void spread_first(void *of, size_t from, size_t to) { Spread *w = of; for (size_t i = from; i < to; i++) w->at[i] = w->faces[i] == NONE ? NONE : (uint32_t)i; }
static void spread_rows(void *of, size_t from, size_t to) {
    static const int DX[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, DY[8] = {0, 0, -1, 1, -1, -1, 1, 1};
    Spread *w = of;
    int64_t side = (int64_t)w->side;
    for (int64_t y = (int64_t)from; y < (int64_t)to; y++) for (int64_t x = 0; x < side; x++) {
        uint32_t *p = &w->at[y * side + x];
        // Straight, and across every other time: as round as steps get.
        for (int k = 0; k < w->more && *p == NONE; k++) { int64_t i = x + DX[k], j = y + DY[k]; if (i >= 0 && j >= 0 && i < side && j < side) *p = w->had[j * side + i]; }
    }
}
Ids paint_spread(Mem *m, Ids faces, size_t side, size_t margin, unsigned threads) {
    if (faces.n != side * side) give_up("a picture that is not as large as it says");
    Mem own;
    mem_open(&own);
    Ids at = {0}, had = {0};
    SIZED(m, at, faces.n);
    SIZED(&own, had, faces.n);
    Spread w = {.at = at.p, .had = had.p, .faces = faces.p, .side = side};
    share(faces.n, 1 << 16, threads, spread_first, &w);
    for (size_t step = 0; step + 1 < margin; step++) {
        copy(had.p, at.p, at.n * sizeof *at.p);
        w.more = step % 2 == 1 ? 8 : 4;
        share(side, 32, threads, spread_rows, &w);
    }
    mem_close(&own);
    return at;
}
typedef struct { uint8_t *px; const uint32_t *from; size_t each; uint8_t rest[6]; } Fill;
static void fill_some(void *of, size_t from, size_t to) {
    Fill *w = of;
    // What is taken from is painted, and stays as it is: `from` of it is itself.
    for (size_t i = from; i < to; i++) if (w->from[i] != i) memcpy(w->px + i * w->each, w->from[i] == NONE ? w->rest : w->px + (size_t)w->from[i] * w->each, w->each);
}
/// Between the pieces the nearest one's colour, so that smaller copies do not bleed; beyond that `rest`, or the mean of what is painted.
static void fill(Flags img, Ids from, size_t each, const uint8_t *rest, unsigned threads) {
    if (img.n != from.n * each) give_up("a picture that is not as large as it says");
    Fill w = {.px = img.p, .from = from.p, .each = each};
    if (rest) memcpy(w.rest, rest, each);
    else {
        uint64_t n = 0, s[6] = {0};
        for (size_t i = 0; i < from.n; i++) if (from.p[i] == i) { n++; for (size_t k = 0; k < each; k++) s[k] += img.p[i * each + k]; }
        for (size_t k = 0; k < each; k++) w.rest[k] = (uint8_t)(s[k] / (n ? n : 1));
    }
    share(from.n, 1 << 15, threads, fill_some, &w);
}

// ---- files
Bytes paint_png(Mem *m, const uint8_t *px, size_t wide_, size_t high, uint8_t kind, bool deep) {
    // It is packed into room for all its pixels, a few times what comes out; of that no more is kept than there is.
    Mem own;
    mem_open(&own);
    Bytes all = {0}, out = {0};
    Wrong w;
    PngAsk ask = {.wide = (uint32_t)wide_, .high = (uint32_t)high, .kind = kind, .bits = deep ? 16 : 8, .how = PNG_QUICK};
    if (!png_write(&own, &ask, px, wide_ * high * png_channels(kind) * (deep ? 2 : 1), &all, &w)) give_up(w.why);
    SIZED(m, out, all.n);
    copy(out.p, all.p, all.n);
    mem_close(&own);
    return out;
}
V3s paint_fine(Mem *m, Bytes file) {
    V3s out = {0};
    Png p;
    Wrong w;
    if (!png_read(m, file.p, file.n, false, &p, &w)) return out;
    if (p.bits == 16 && p.kind == PNG_RGB) {
        SIZED(m, out, (size_t)p.wide * p.high);
        const uint8_t *b = SPAN(p.px, 0, out.n * 6);
        for (size_t i = 0; i < out.n; i++) for (int k = 0; k < 3; k++) out.p[i].c[k] = (float)(b[i * 6 + 2 * k] << 8 | b[i * 6 + 2 * k + 1]) / 257.f;
        return out;
    }
    if (!png_rgba(m, file.p, file.n, &p, &w)) return out;
    SIZED(m, out, (size_t)p.wide * p.high);
    const uint8_t *b = SPAN(p.px, 0, out.n * 4);
    for (size_t i = 0; i < out.n; i++) out.p[i] = v3(b[i * 4], b[i * 4 + 1], b[i * 4 + 2]);
    return out;
}
Bytes paint_green_down(Mem *m, Bytes file) {
    Mem own;
    mem_open(&own);
    Png p;
    Wrong w;
    Bytes out = file;
    if (png_read(&own, file.p, file.n, false, &p, &w) && p.bits == 16 && p.kind == PNG_RGB) {
        for (size_t i = 0; i + 6 <= p.px.n; i += 6) { p.px.p[i + 2] = (uint8_t)~p.px.p[i + 2]; p.px.p[i + 3] = (uint8_t)~p.px.p[i + 3]; }
        out = paint_png(m, p.px.p, p.wide, p.high, PNG_RGB, true);
    } else if (png_read(&own, file.p, file.n, true, &p, &w)) {
        unsigned n = png_channels(p.kind);
        Bytes flat_ = {0};
        SIZED(&own, flat_, (size_t)p.wide * p.high * 3);
        for (size_t i = 0; i < (size_t)p.wide * p.high; i++) for (unsigned k = 0; k < 3; k++) { uint8_t x = AT(p.px, i * n + (n < 3 ? 0 : k)); flat_.p[i * 3 + k] = k == 1 ? (uint8_t)(255 - x) : x; }
        out = paint_png(m, flat_.p, p.wide, p.high, PNG_RGB, false);
    }
    mem_close(&own);
    return out;
}
/// A picture of numbers for looking at, no larger than 1024.
static Bytes gray(Mem *m, const float *v, size_t n, const uint32_t *on, float lo, float hi) {
    size_t step = (n + 1023) / 1024, wide_ = n / step;
    float by = 1.f / mostf(hi - lo, 1e-9f);
    Mem own;
    mem_open(&own);
    Bytes g = {0};
    SIZED(&own, g, wide_ * wide_);
    for (size_t i = 0; i < g.n; i++) { size_t at = i / wide_ * step * n + i % wide_ * step; g.p[i] = !on || on[at] != NONE ? byte((v[at] - lo) * by) : 0; }
    Bytes out = paint_png(m, g.p, wide_, wide_, PNG_GREY, false);
    mem_close(&own);
    return out;
}
typedef struct { Mem *m; const uint8_t *px[5]; uint8_t kind[5]; bool deep[5]; Bytes out[5]; size_t side; } Writing;
static void write_some(void *of, size_t from, size_t to) {
    Writing *w = of;
    for (size_t i = from; i < to; i++) if (w->px[i]) w->out[i] = paint_png(w->m, w->px[i], w->side, w->side, w->kind[i], w->deep[i]);
}
static const Bytes *file_of(Pics files, PicIs is) { for (size_t i = 0; i < files.n; i++) if (files.p[i].is == is) return &files.p[i].png; return NULL; }
/// One of ours as its pixels: `n` channels of it, from channel `first` on. False: it is none of ours, and lay on the disk so.
static bool unpacked(Mem *m, const Bytes *file, size_t side, unsigned first, unsigned n, Flags *to) {
    Mem own;
    mem_open(&own);
    Png p;
    Wrong w;
    if (!file || !png_read(&own, file->p, file->n, true, &p, &w) || p.wide != side || p.high != side || png_channels(p.kind) < first + n) { mem_close(&own); return false; }
    unsigned each = png_channels(p.kind);
    Flags out = {0};
    SIZED(m, out, side * side * n);
    for (size_t i = 0; i < side * side; i++) for (unsigned k = 0; k < n; k++) out.p[i * n + k] = p.px.p[i * each + first + k];
    mem_close(&own);
    *to = out;
    return true;
}

// ---- what the coats name that has to be found on the model
const Bvh *paint_tree(const Painting *p) {
    Painting *own = (Painting *)p;
    if (!own->tree) {
        size_t cap = 0;
        Bvh *t = mem_grow(own->m, NULL, &cap, 1, sizeof *t);
        *t = bvh_new(own->m, mesh_tri3s(own->m, own->body->at, own->body->corners), own->threads);
        own->tree = t;
    }
    return own->tree;
}
const Laid *paint_line(const Painting *p, const PaintWay *way) {
    for (size_t i = 0; i < p->lines.n; i++) if (p->lines.p[i].way == way || way_same(p->lines.p[i].way, way)) return &p->lines.p[i];
    return NULL;
}
static bool same_field(const Field *a, const Field *b) {
    if (a->is != b->is) return false;
    if (a->is == F_ABOVE) return ((const What *)a->what)->is == ((const What *)b->what)->is && !strcmp(((const What *)a->what)->said, ((const What *)b->what)->said);
    if (a->is != F_LINE && a->is != F_STITCH) return field_same(a, b);
    Field c = *b;
    c.line = a->line;
    return field_same(a, &c) && way_same(a->line, b->line);
}
static PaintWay *way_copy(Mem *m, const PaintWay *of) {
    size_t cap = 0;
    PaintWay *w = mem_grow(m, NULL, &cap, 1, sizeof *w);
    *w = (PaintWay){0};
    for (size_t i = 0; i < of->of.n; i++) { Strand s = {0}; SIZED(m, s, of->of.p[i].n); copy(s.p, of->of.p[i].p, s.n * sizeof *s.p); PUSH(m, w->of, s); }
    return w;
}
static Field stamp_copy(Mem *m, const Field *f) {
    Field o = *f;
    size_t cap = 0;
    Stamp *s = mem_grow(m, NULL, &cap, 1, sizeof *s);
    *s = *f->stamp;
    s->loops = (Loops){0};
    for (size_t i = 0; i < f->stamp->loops.n; i++) { D2s l = {0}; SIZED(m, l, f->stamp->loops.p[i].n); copy(l.p, f->stamp->loops.p[i].p, l.n * sizeof *l.p); PUSH(m, s->loops, l); }
    o.stamp = s;
    return o;
}
/// The line a field is laid along; NULL for none.
static const PaintWay *along(const Stuffs *st, const Field *f) {
    if (f->is == F_LINE || f->is == F_STITCH) return f->line;
    return f->is == F_ABOVE && ((const What *)f->what)->is >= WHAT_ABOVE && st && st->along ? st->along(st->of, f->what) : NULL;
}
typedef struct { const Stuffs *st; const PaintWay *way; } Lines;
static bool wears(const void *of, const Field *f) { const Lines *l = of; const PaintWay *w = along(l->st, f); return w && way_same(w, l->way); }
static bool by_piece(const void *of, const Field *f) { (void)of; return f->is == F_NOISE && f->noise.laid == LIE_PIECE; }
typedef struct { Mem *m; const Stuffs *st; FieldRefs *named; Words *marks; bool points; double rim; } Naming;
static bool name_one(const void *of, const Field *f) {
    Naming *w = (Naming *)of;
    bool low = false;
    const RimAsk *rim = rim_of(f, &low);
    if (rim) w->rim = most(w->rim, rim->r);
    if (f->is == F_MARK) {
        for (size_t i = 0; i < w->marks->n; i++) if (!strcmp(w->marks->p[i], f->name)) return false;
        PUSH(w->m, *w->marks, f->name);
    } else if (f->is == F_ABOVE && what_of(f) >= WHAT_ABOVE) {
        Words more = {0};
        if (w->st && w->st->marks) w->points |= w->st->marks(w->st->of, w->m, f->what, &more);
        for (size_t k = 0; k < more.n; k++) { Field mark = {.is = F_MARK, .name = more.p[k]}; name_one(of, &mark); }
    }
    if (!w->named || !(f->is == F_ABOVE || f->is == F_LINE || f->is == F_STITCH || f->is == F_STAMP || f->is == F_RAISED || f->is == F_SUNK || f->is == F_NOISE)) return false;
    for (size_t i = 0; i < w->named->n; i++) if (same_field(w->named->p[i], f)) return false;
    PUSH(w->m, *w->named, f);
    return false;
}

typedef struct { const Field *f; } Same;
static bool is_same(const void *of, const Field *f) { return field_same(((const Same *)of)->f, f); }
/// Whether a stamp as it stands falls on any of the skin that asks for it: a triangle that faces it, some of it within the stamp's box.
static bool falls_on(const Mesh *body, const uint32_t *slot, const Flags *uses, const Put *put) {
    const Stamp *t = put->f.stamp;
    const float room[3] = {(float)t->size.c[0] / 2.f, (float)t->size.c[1] / 2.f, mostf((float)t->deep, 1e-5f)};
    for (size_t x = 0; x < body->corners.n / 3; x++) {
        if (uses && !(slot[x] < uses->n && uses->p[slot[x]])) continue;
        V3 p[16], q[16];
        size_t n = 3;
        for (size_t k = 0; k < 3; k++) { const V3 d = sub(AT(body->at, AT(body->corners, x * 3 + k)), put->at); for (int c = 0; c < 3; c++) p[k].c[c] = dot(d, put->ways[c]) / room[c]; }
        // Cut to the box, side by side.
        for (int side = 0; side < 6 && n; side++) {
            const int c = side / 2;
            const float s = side & 1 ? 1.f : -1.f;
            size_t to = 0;
            for (size_t k = 0; k < n; k++) {
                const V3 a = p[k], b = p[(k + 1) % n];
                const float u = 1.f - s * a.c[c], v = 1.f - s * b.c[c];
                if (u >= 0.f) q[to++] = a;
                if ((u >= 0.f) != (v >= 0.f)) q[to++] = add(a, mul(sub(b, a), u / (u - v)));
            }
            n = to;
            copy(p, q, n * sizeof *p);
        }
        if (!n) continue;
        const V3 a = AT(body->at, body->corners.p[x * 3]), face = cross(sub(AT(body->at, body->corners.p[x * 3 + 1]), a), sub(AT(body->at, body->corners.p[x * 3 + 2]), a));
        if (dot(face, put->ways[2]) >= 0.1f * len(face) && len(face) > 0.f) return true;
    }
    return false;
}
/// A stamp that says which way it goes in, and by that falls on nothing: `dir` was said as the way the skin looks, and is turned round. One that falls on
/// nothing even so is told.
static void stamped_on(Mem *own, Mem *m, const Painting *p, Put *put, Words *notes) {
    const PaintAsk *ask = p->ask;
    const Stamp *t = put->f.stamp;
    const uint32_t *slot = of_faces(p->body, "mat");
    const Same same = {&put->f};
    Flags uses = {0};
    bool all = !slot || p->bare;
    if (ask->tiled) return;
    for (size_t k = 0; k < ask->over.n && !all; k++) all = again_coat(ask->over.p[k], is_same, &same);
    for (size_t s = 0; s < ask->layers.n; s++) {
        uint8_t any = 0;
        for (size_t k = 0; k < ask->layers.p[s].coats.n && ask->layers.p[s].is && !any; k++) any = again_coat(ask->layers.p[s].coats.p[k], is_same, &same);
        PUSH(own, uses, any);
    }
    const Flags *of = all ? NULL : &uses;
    // It lies on the skin nearest to where it was put, however far that is.
    const float off = len(sub(put->at, v3((float)t->at.c[0], (float)t->at.c[1], (float)t->at.c[2]))), wide = 2.f * (float)most(t->size.c[0], t->size.c[1]);
    if (falls_on(p->body, slot, of, put)) {
        if (off > wide) paint_say(m, notes, "a stamp at (%.3g, %.3g, %.3g) is %.2g m off the skin, and lies on the nearest of it, at (%.3g, %.3g, %.3g)", t->at.c[0], t->at.c[1], t->at.c[2], (double)off, (double)put->at.c[0], (double)put->at.c[1], (double)put->at.c[2]);
        return;
    }
    Put other = *put;
    other.ways[0] = mul(put->ways[0], -1.f);
    other.ways[2] = mul(put->ways[2], -1.f);
    if (t->has && falls_on(p->body, slot, of, &other)) { *put = other; return; }
    paint_say(m, notes, "a stamp at (%.3g, %.3g, %.3g) falls on nothing of its material: %s", t->at.c[0], t->at.c[1], t->at.c[2], t->has ? "leave out dir=, the way it goes in, or put at= on the skin" : "put at= on the skin that has it");
}

/// Whether a mark is on the shape, or is one the ready materials ask everything for, had or not.
static bool marked_there(const Scene *s, const char *name) {
    static const char *const ASKED[] = {"broken", "edge", "low", "run", "use", "beaten", "held", "ground", "bend", "sweat", "struck", "taut", "pull", "rock", "soil", "flow", "high", "wind", "wet", "grown", "round", "crust", "plate"};
    for (size_t i = 0; i < sizeof ASKED / sizeof *ASKED; i++) if (!strcmp(name, ASKED[i])) return true;
    for (size_t i = 0; i < s->marks.n; i++) if (!strcmp(s->marks.p[i].name, name)) return true;
    for (size_t i = 0; i < s->sharp.n; i++) if (!strcmp(s->sharp.p[i].name, name)) return true;
    return strchr(name, '.') != NULL;
}
LIST(Bvh, Bvhs);
/// Puts on the surface the lines and stamps that some fields name.
static void lay(Mem *own, Mem *m, Found *found, const Stuffs *st, Words *notes, unsigned threads) {
    Painting *p = &found->p;
    const PaintAsk *ask = p->ask;
    const Mesh *body = p->body;
    const uint32_t *slot = of_faces(body, "mat");
    size_t faces = faces_of(body);
    LIST(Flags, FlagsList);
    FlagsList sets = {0};                    // a tree for each set of materials that has lines of its own
    Bvhs trees = {0};
    for (size_t i = 0; i < p->named.n; i++) {
        const Field *f = p->named.p[i];
        const PaintWay *way = along(st, f);
        if (way && !paint_line(p, way)) {
            // Which faces wear it: those whose material's coats ask for it; all, where none is left out.
            Lines l = {st, way};
            const uint32_t *by = slot;
            for (size_t k = 0; k < ask->over.n && by; k++) if (again_coat(ask->over.p[k], wears, &l)) by = NULL;
            size_t set = SIZE_MAX, on = 0;
            if (by) {
                Flags uses = {0}, some = {0};
                for (size_t s = 0; s < ask->layers.n; s++) {
                    uint8_t any = 0;
                    for (size_t k = 0; k < ask->layers.p[s].coats.n && ask->layers.p[s].is && !any; k++) any = again_coat(ask->layers.p[s].coats.p[k], wears, &l);
                    PUSH(own, uses, any);
                }
                SIZED(own, some, faces);
                for (size_t x = 0; x < faces; x++) on += some.p[x] = by[x] < uses.n && uses.p[by[x]];
                if (on && on < faces) {
                    for (set = 0; set < sets.n; set++) if (!memcmp(sets.p[set].p, some.p, faces)) break;
                    if (set == sets.n) {
                        const Bvh *all = paint_tree(p);
                        Tri3s t = {0};
                        for (size_t x = 0; x < faces; x++) if (some.p[x]) PUSH(own, t, AT(all->tris, x));
                        PUSH(own, sets, some);
                        PUSH(own, trees, bvh_new(own, t, threads));
                    }
                }
            }
            Laid laid = way_laid(p->m, way_copy(p->m, way), paint_tree(p), set == SIZE_MAX ? NULL : &trees.p[set]);
            PUSH(p->m, p->lines, laid);
        }
        if (f->is == F_STAMP) {
            Put put = {.f = {0}};
            D3 at = f->stamp->at;
            V3 on, n;
            if (f->stamp->rayed) { if (!way_leaves(paint_tree(p), at, f->stamp->out, &on, &n)) continue; at = wide(on); }
            if (way_stands(paint_tree(p), at, f->stamp->up, f->stamp->has ? &f->stamp->dir : NULL, &put.at, put.ways)) { put.f = stamp_copy(p->m, f); stamped_on(own, m, p, &put, notes); PUSH(p->m, found->scene.stamps, put); }
        }
    }
}
static const char *KIND_NAMES[P_KINDS] = {"smooth", "fbm", "ridge", "cells", "cracks", "spots", "fibres", "wood", "scratches", "strokes", "weave", "warp", "knit", "bricks", "brick", "heads",
    "leaves", "leaf", "grit", "crystals", "facets", "rings", "knots", "end", "joint", "board", "veins", "plates", "fractures", "pits"};
static void too_fine(Mem *own, Mem *m, const Painting *p, Words *notes) {
    float px = p->px;
    size_t side = p->ask->side;
    Words fine = {0};
    // A coat's own clouds are a part of its size, and are not told by themselves.
    double plates = 0., flakes = 0.;
    for (size_t k = 0; k < p->named.n; k++) if (p->named.p[k]->is == F_NOISE && p->named.p[k]->noise.kind == P_PLATES) plates = most(plates, p->named.p[k]->noise.size);
    // Stamps first: they are few, and each was put there. One smaller than two pixels is a grey spot, or nothing at all.
    for (size_t k = 0; k < 2 * p->named.n; k++) {
        const Field *f = p->named.p[k % p->named.n];
        const bool stamp = k < p->named.n;
        double finest = stamp ? f->is == F_STAMP ? least(f->stamp->size.c[0], f->stamp->size.c[1]) : 1e9 : f->is == F_NOISE && f->noise.kind != P_SCRATCHES ? pattern_finest(&f->noise) : 1e9;
        if (!(finest < 2. * (double)px)) continue;
        if (!stamp && f->noise.kind != P_PLATES && f->noise.size < plates) continue;
        if (!stamp && f->noise.kind == P_PLATES) {
            flakes = most(flakes, finest);
            continue;
        }
        paint_say(own, &fine, "%s %.1f mm", stamp ? "a stamp" : KIND_NAMES[f->noise.kind < P_KINDS ? f->noise.kind : 0], finest * 1e3);
        for (size_t i = 0; i + 1 < fine.n; i++) if (!strcmp(fine.p[i], fine.p[fine.n - 1])) { fine.n--; break; }
    }
    if (flakes > 0.) paint_say(own, &fine, "a coat's flakes (plates) %.1f mm", flakes * 1e3);
    if (!fine.n) return;
    char more[32] = "dense={...}", rest[40] = "";
    if (side < 4096) snprintf(more, sizeof more, "size=%zu", side * 2);
    if (fine.n > 3) snprintf(rest, sizeof rest, " and %zu more", fine.n - 3);
    paint_say(m, notes, "finer than two pixels (%.2f mm each) and so not to be seen: %s%s%s%s%s%s; larger, or %s", (double)(px * 1e3f), fine.p[0], fine.n > 1 ? ", " : "", fine.n > 1 ? fine.p[1] : "",
        fine.n > 2 ? ", " : "", fine.n > 2 ? fine.p[2] : "", rest, more);
}
/// All of it, once for as many paintings as have the same lying on the same model.
static Found *find(Mem *own, const PaintAsk *ask, const Stuffs *st, Floats metres, float px, CoatRefs coats, Words *notes, Mem *m, unsigned threads) {
    Found *found = again_found();
    Painting *p = &found->p;
    Scene *s = &found->scene;
    const Mesh *mesh = ask->model->mesh;
    p->m = &found->mem;
    p->ask = ask;
    p->body = ask->high ? bake_high_mesh(ask->high) : mesh;
    p->coats = coats;
    p->px = px;
    p->threads = threads;
    SIZED(p->m, p->metres, metres.n);
    copy(p->metres.p, metres.p, metres.n * sizeof *metres.p);
    s->frames = p->frames = paint_frames(p->m, p->body);
    p->scene = s;
    Words marks = {0};
    Naming w = {.m = own, .st = st, .named = &p->named, .marks = &marks};
    for (size_t i = 0; i < coats.n; i++) again_coat(coats.p[i], name_one, &w);
    double reach = ask->tiled ? 0. : w.rim;
    w.named = NULL;
    if (ask->shaded) again_any(&ask->shade, name_one, &w);
    // What the shape was marked with, off the mesh the pictures are made from.
    for (size_t i = 0; i < marks.n; i++) {
        char name[256];
        if (snprintf(name, sizeof name, "mark:%s", marks.p[i]) >= (int)sizeof name) continue;
        // By point, and by face too where the mark ends at an edge.
        for (int by_face = 0; by_face < 2; by_face++) {
            if (by_face) memcpy(name, "face", 4);
            const Layer *l = mesh_layer(p->body, name);
            if (!l || l->by != (by_face ? BY_FACE : BY_POINT) || l->data.kind != OF_F32) continue;
            Bytes word = {0};
            bytes_put(p->m, &word, marks.p[i], strlen(marks.p[i]) + 1);
            Mark mark = {.name = (const char *)word.p};
            SIZED(p->m, mark.v, l->data.f32.n);
            copy(mark.v.p, l->data.f32.p, mark.v.n * sizeof *mark.v.p);
            if (by_face) PUSH(p->m, s->sharp, mark); else PUSH(p->m, s->marks, mark);
        }
    }
    for (size_t i = 0; i < marks.n && !ask->tiled; i++) if (!marked_there(s, marks.p[i])) paint_say(m, notes, "tex.mark(\"%s\"): nothing of this has that mark, so what it paints is not there: mark= it on a shape of this one, or paint that by a material of its own", marks.p[i]);
    found->marked = s->marks.n || w.points;
    lay(own, m, found, st, notes, threads);
    for (size_t i = 0; i < p->lines.n; i++) if (p->lines.p[i].lost > 0.4f) { paint_say(m, notes, "a line has little of its material under it, and is mostly not there: put it on the material it runs over"); break; }
    for (size_t i = 0; i < p->lines.n; i++) {
        const Laid *l = &p->lines.p[i];
        if (l->blind) paint_say(m, notes, "a line drawn on a photograph: %u of the %u places looked at show nothing of the model there, the first at pixel (%.0f, %.0f), and are left out: draw it nearer the middle of what it runs over, or match again if the model stands beside the photo", l->blind, l->looks, l->off.c[0], l->off.c[1]);
        if (l->leaps) paint_say(m, notes, "a line drawn on a photograph goes from one thing to another behind it at pixel (%.0f, %.0f)%s: it is broken there, as what lies between is not seen from there; a line for each, or another photo", l->leap.c[0], l->leap.c[1], l->leaps > 1 ? " and more" : "");
    }
    // Said in the memory of what is found: it is told in the painting's own.
    Words more = {0};
    if (st && st->find) found->above = st->find(st->of, p, &more);
    for (size_t i = 0; i < more.n; i++) paint_say(m, notes, "%s", more.p[i]);
    // One after another that say the same say it once.
    size_t kept = 0;
    for (size_t i = 0; i < notes->n; i++) if (!kept || strcmp(notes->p[kept - 1], notes->p[i])) notes->p[kept++] = notes->p[i];
    notes->n = kept;
    bool laid = false;
    for (size_t i = 0; i < coats.n && !laid; i++) laid = again_coat(coats.p[i], by_piece, NULL);
    if (laid && !ask->tiled) found->turns = paint_turns(p->m, mesh, ask->model->layout, paint_frames(own, mesh), st, found->above);
    too_fine(own, m, p, notes);
    // Those of the shape the pictures are of: a sculpted one has creases of its own, and they are not where hands rub.
    if (reach > 0.) found->rims = rim_new(p->m, mesh, reach, threads);
    return found;
}

/// The Rust's `total_cmp`, for the middle one.
static float middle_of(Mem *own, Floats of, Ids piece) {
    LIST(uint64_t, Ranks);
    Ranks r = {0};
    for (size_t i = 0; i < of.n; i++) if (piece.p[i] != NONE) PUSH(own, r, (uint64_t)((uint32_t)rank(of.p[i]) ^ 0x80000000u) << 32 | i);
    if (!r.n) return 0.001f;
    sort_numbers(r.p, r.n);
    return of.p[(uint32_t)r.p[r.n / 2]];
}
static void wide_of(Mem *m, Reals *w, double x) { for (size_t i = 0; i < w->n; i++) if (w->p[i] == x) return; PUSH(m, *w, x); }

/// What a part above makes when it is first asked is made before the pixels are shared out: among them one thread would, and the others wait.
static bool readied(const void *of, const Field *f) {
    const Ctx *w = of;
    if (f->is == F_ABOVE && ((const What *)f->what)->is >= WHAT_ABOVE) w->stuffs->above.ready(w->found->above, f->what, w->threads);
    return false;
}

Done paint_all(Mem *m, const PaintAsk *ask, Probes probes, const Stuffs *stuffs, unsigned threads) {
    size_t side = ask->side, all = side * side, many = ask->layers.n;
    const Mesh *mesh = ask->model->mesh;
    const Layout *layout = ask->model->layout;
    if (!side || side > 32768 || ask->faces.n != all || (ask->hits.n && ask->hits.n != all)) give_up("a painting whose pictures are not as large as it says");
    Done out = {.probes = probes};
    // The heights go once the colours are there, and the pictures once they are files.
    Mem own, high, pix;
    mem_open(&own);
    mem_open(&high);
    mem_open(&pix);
    Ctx w = {.ask = ask, .stuffs = stuffs, .threads = threads};
    SIZED(&own, w.metres, faces_of(mesh));
    for (size_t f = 0; f < w.metres.n; f++) {
        const V2 *u = SPAN(layout->uv, f * 3, 3);
        float flat_ = fabsf((u[1].c[0] - u[0].c[0]) * (u[2].c[1] - u[0].c[1]) - (u[1].c[1] - u[0].c[1]) * (u[2].c[0] - u[0].c[0])) / 2.f;
        w.metres.p[f] = flat_ > 1e-14f ? sqrtf(len(face_way(mesh, f)) / flat_) / (float)side : 0.001f;
    }
    float px = middle_of(&own, w.metres, layout->piece);

    // Everything the coats name that has to be found on the model once: nothing when it is there from the last painting.
    Flags some = {0};
    Found *found = NULL;
    bool again = ask->last && again_which(&own, ask->last, ask, &some, &found), there_ = found != NULL;
    CoatRefs every = {0};
    for (size_t i = 0; i < many; i++) for (size_t k = 0; ask->layers.p[i].is && k < ask->layers.p[i].coats.n; k++) PUSH(&own, every, ask->layers.p[i].coats.p[k]);
    for (size_t i = 0; i < ask->over.n; i++) PUSH(&own, every, ask->over.p[i]);
    if (!found) found = find(&own, ask, stuffs, w.metres, px, every, &out.notes, m, threads);
    if (again) {
        // What is on the disk of one says nothing of what was found: it is found again, but no more is painted for it.
        out.notes = (Words){0};
        for (size_t i = 0; i < ask->last->notes.n; i++) paint_say(m, &out.notes, "%s", ask->last->notes.p[i]);
    }
    found->p.ask = ask;
    found->p.body = ask->high ? bake_high_mesh(ask->high) : mesh;     // the last painting's may be gone
    Scene *s = &found->scene;
    s->probes = probes;
    s->worked = ask->worked;
    s->tiled = ask->tiled;
    s->tile = ask->tile;
    s->above = (Above){&w, up_run, up_line, up_off, up_boards, up_ends, up_course, NULL};
    s->known = (StampAts){0};
    if (s->stamps.n > 8) {
        for (size_t i = 0; i < every.n; i++) EACH_FIELD(every.p[i], f) field_known(&own, s, f);
        if (ask->shaded) field_known(&own, s, &ask->shade);
        field_knows(s);
    }
    w.found = found;

    if (!there_) for (size_t i = 0; i < every.n; i++) EACH_FIELD(every.p[i], f) shore_find(&w, f);

    // How high it all stands, though only some of it is painted: what lies in the hollows goes by what is round it.
    bool tall = false, levels = false, glows = false, clear = false, sees = false, grained = false;
    for (size_t i = 0; i < every.n; i++) {
        const Coat *l = every.p[i];
        tall |= l->height != NULL; levels |= l->level > 0.; glows |= l->glow.is != PAINT_NONE; clear |= l->alpha != NULL; sees |= l->clear != NULL; grained |= l->grain > 0;
    }
    tall = tall && !there_ && (!again || again_stands(ask, some));
    if (stuffs && stuffs->above.ready) {
        for (size_t i = 0; i < many; i++) if (tall || !again || AT(some, i))
            for (size_t k = 0; ask->layers.p[i].is && k < ask->layers.p[i].coats.n; k++) again_coat(ask->layers.p[i].coats.p[k], readied, &w);
        for (size_t i = 0; i < ask->over.n; i++) again_coat(ask->over.p[i], readied, &w);
        if (ask->shaded) again_any(&ask->shade, readied, &w);
    }
    Heights h = {.w = &w};
    Over under = {0};
    const Over *fine = NULL;
    if (tall) {
        SIZED(&high, h.height, all);
        FILL(h.height, 0.f);
        share(side, 4, threads, height_rows, &h);
        Reals list = {0};
        wide_of(&own, &list, most(6. * (double)px, 0.002));
        for (size_t i = 0; i < every.n; i++) if (every.p[i]->level > 0.) wide_of(&own, &list, every.p[i]->level);
        for (size_t i = 0; i < found->p.named.n; i++) if (again_relief(NULL, found->p.named.p[i])) wide_of(&own, &list, found->p.named.p[i]->a);
        for (size_t i = 0; i < list.n && !stopped(ask); i++) PUSH(&found->mem, s->relief, over_of(&found->mem, h.height, ask, list.p[i], px, threads));
        if (levels && !again && !stopped(ask)) {
            h.level = true;
            share(side, 4, threads, height_rows, &h);
            // And no shade is left in the hollows it filled.
            under = over_of(&own, h.height, ask, s->relief.p[0].wide, px, threads);
            fine = &under;
        }
    }
    if (!fine && s->relief.n) fine = &s->relief.p[0];
    found->p.named = (FieldRefs){0};
    found->p.coats = (CoatRefs){0};

    Colours c = {.w = &w, .height = h.height, .fine = fine, .again = again, .glows = glows, .clear = clear, .sees = sees, .many = many, .grain = ask->grained && !again && grained && stuffs && stuffs->mark && stuffs->fine};
    if (again) {
        w.only = some;
        w.kinds = ask->last->kinds;
        c.kinds = ask->last->kinds;
        bool good = unpacked(&pix, file_of(ask->last->files, PIC_COLOR), side, 0, 3, &c.color) && unpacked(&pix, file_of(ask->last->files, PIC_ORM), side, 0, 3, &c.orm);
        if (glows) good = good && unpacked(&pix, file_of(ask->last->files, PIC_GLOW), side, 0, 3, &c.glow);
        // It has no such picture where all of it was as clear as its material.
        const Bytes *sees_was = file_of(ask->last->files, PIC_CLEAR);
        if (sees && sees_was) good = good && unpacked(&pix, sees_was, side, 0, 3, &c.sees_);
        else if (sees) { SIZED(&pix, c.sees_, all * 3); FILL(c.sees_, 255); }
        if (clear && good) {
            Png p;
            Wrong wrong;
            const Bytes *f = file_of(ask->last->files, PIC_COLOR);
            if (png_read(&own, f->p, f->n, false, &p, &wrong) && p.kind == PNG_RGBA) good = unpacked(&pix, f, side, 3, 1, &c.there);
            else { SIZED(&pix, c.there, all); FILL(c.there, 255); }
        }
        // A painting that lay on the disk with a picture spoilt is as if there were none: all of it is painted.
        if (!good) {
            PaintAsk whole = *ask;
            whole.last = NULL;
            again_drop(found);
            mem_close(&own); mem_close(&high); mem_close(&pix);
            return paint_all(m, &whole, probes, stuffs, threads);
        }
        // Where two stuffs meet, as each was before they were made to share their pixels.
        for (size_t i = 0; i < ask->last->raw.n; i++) { const Raw *r = &ask->last->raw.p[i]; memcpy(SPAN(c.color, (size_t)r->at * 3, 3), r->color, 3); memcpy(SPAN(c.orm, (size_t)r->at * 3, 3), r->orm, 3); }
    } else {
        SIZED(&pix, c.color, all * 3); SIZED(&pix, c.orm, all * 3); SIZED(&pix, c.normal, all * (ask->deep ? 6 : 3)); SIZED(&own, c.kinds, all);
        FILL(c.color, 0); FILL(c.orm, 0); FILL(c.normal, 128); FILL(c.kinds, NOTHING);
        if (glows) { SIZED(&pix, c.glow, all * 3); FILL(c.glow, 0); }
        if (sees) { SIZED(&pix, c.sees_, all * 3); FILL(c.sees_, 255); }
        if (clear) { SIZED(&pix, c.there, all); FILL(c.there, 255); }
        if (c.grain) { SIZED(&pix, c.marks, (side / 2) * (side / 2)); FILL(c.marks, ((FineMark){0})); }
    }
    SIZED(&own, c.sums, side * (many + 1));
    FILL(c.sums, ((Sum){0}));
    share(side, 4, threads, colour_rows, &c);
    Sums each = {0};
    SIZED(&own, each, many + 1);
    FILL(each, ((Sum){0}));
    for (size_t i = 0; i < c.sums.n; i++) sum_with(&each.p[i % (many + 1)], &c.sums.p[i]);
    // What was not painted again is as bright as it was.
    if (again) for (size_t k = 0; k < each.n && k < ask->last->sums.n; k++) if (k >= some.n || !some.p[k]) each.p[k] = ask->last->sums.p[k];
    Sum sum = {0};
    for (size_t i = 0; i < each.n; i++) sum_with(&sum, &each.p[i]);
    if (stopped(ask)) { again_drop(found); mem_close(&own); mem_close(&high); mem_close(&pix); return (Done){.stopped = true}; }
    Bytes stands = {0};
    if (tall && !again) {
        float lo = 0.f, hi = 0.f;
        for (size_t i = 0; i < all; i++) { lo = leastf(lo, h.height.p[i]); hi = mostf(hi, h.height.p[i]); }
        stands = gray(m, h.height.p, side, ask->faces.p, lo, hi);
    }
    mem_close(&high);

    Bytes tiles = {0};
    bool tiled = false;
    if (c.grain) {
        FineAsk f = {.marks = c.marks, .ask = ask, .frames = paint_frames(&own, mesh), .found = found->above, .metres = w.metres, .threads = threads};
        for (size_t i = 0; i < many; i++) {
            float large = 1.f;
            for (size_t k = 0; ask->layers.p[i].is && k < ask->layers.p[i].coats.n; k++) { const Coat *l = ask->layers.p[i].coats.p[k]; if (l->grain || l->grain_scale != 0.) { large = (float)l->grain_scale; break; } }
            PUSH(&own, f.large, large);
        }
        tiled = stuffs->fine(stuffs->of, m, &f, &tiles);
    }
    if (!ask->tiled) {
        static const char SO[] = "reads as camouflage: ";
        if (again) { size_t to = 0; for (size_t i = 0; i < out.notes.n; i++) if (!strstr(out.notes.p[i], SO)) out.notes.p[to++] = out.notes.p[i]; out.notes.n = to; }
        for (size_t i = 0; i < many && i < NOTHING && i < ask->names.n; i++) {
            const size_t wide = paint_camouflaged(c.color.p, c.kinds.p, (uint8_t)i, side, threads);
            if (wide) paint_say(m, &out.notes, "%s %shard-edged patches, all about %.1f mm wide and nothing larger. Widen the .step() of its masks, add two larger scales (10 and 40 times), and let tex.cavity, tex.edge or tex.ao say where it lies", ask->names.p[i], SO, (double)((float)wide * px) * 1e3);
        }
    }
    Raws raw = {0};
    if (ask->high && !ask->tiled) raw = soften(&own, c.color.p, c.orm.p, c.kinds, ask, threads);

    Ids from = {0};
    if (!ask->tiled) {
        static const uint8_t UP8[3] = {128, 128, 255}, UP16[6] = {128, 0, 128, 0, 255, 255}, DARK[3] = {0, 0, 0};
        from = again ? ask->last->from : paint_spread(&own, ask->faces, side, ask->margin, threads);
        fill(c.color, from, 3, NULL, threads);
        if (!again) fill(c.normal, from, ask->deep ? 6 : 3, ask->deep ? UP16 : UP8, threads);
        fill(c.orm, from, 3, NULL, threads);
        if (glows) fill(c.glow, from, 3, DARK, threads);
        if (sees) fill(c.sees_, from, 3, (const uint8_t[3]){255, 255, 255}, threads);
    }
    // A set none of whose own coats cuts a hole is as solid as ever.
    bool holes = false;
    for (size_t i = 0; i < c.there.n && !holes; i++) holes = c.there.p[i] < 255;
    if (holes) {
        if (!ask->tiled) fill(c.there, from, 1, (const uint8_t[1]){0}, threads);
        Flags four = {0};
        SIZED(&pix, four, all * 4);
        for (size_t i = 0; i < all; i++) { memcpy(four.p + i * 4, c.color.p + i * 3, 3); four.p[i * 4 + 3] = c.there.p[i]; }
        c.color = four;
    }
    // Of a set of which no part is less clear, no picture; one that had it keeps it.
    bool milky = again && file_of(ask->last->files, PIC_CLEAR);
    for (size_t i = 0; sees && !milky && i < c.sees_.n; i++) milky = c.sees_.p[i] != 255;
    static const PicIs IS[5] = {PIC_COLOR, PIC_NORMAL, PIC_ORM, PIC_GLOW, PIC_CLEAR};
    Writing files = {.m = m, .side = side, .px = {c.color.p, again ? NULL : c.normal.p, c.orm.p, glows ? c.glow.p : NULL, sees && milky ? c.sees_.p : NULL}, .kind = {holes ? PNG_RGBA : PNG_RGB, PNG_RGB, PNG_RGB, PNG_RGB, PNG_RGB}, .deep = {false, ask->deep, false, false, false}};
    share(5, 1, threads, write_some, &files);
    const bool wrote[5] = {files.px[0] != NULL, files.px[1] != NULL, files.px[2] != NULL, files.px[3] != NULL, files.px[4] != NULL};
    mem_close(&pix);
    if (again) {
        // One that came out as it was is the one there was.
        for (size_t i = 0; i < ask->last->files.n; i++) {
            Pic f = {ask->last->files.p[i].is, {0}};
            for (int k = 0; k < 5; k++) if (IS[k] == f.is && wrote[k]) f.png = files.out[k];
            if (!f.png.n) bytes_put(m, &f.png, ask->last->files.p[i].png.p, ask->last->files.p[i].png.n);
            PUSH(m, out.files, f);
        }
        if (wrote[4] && !file_of(ask->last->files, PIC_CLEAR)) PUSH(m, out.files, (Pic){PIC_CLEAR, files.out[4]});
    } else {
        for (int k = 0; k < 5; k++) if (wrote[k]) PUSH(m, out.files, (Pic){IS[k], files.out[k]});
        if (tall) PUSH(m, out.files, (Pic){PIC_HEIGHT, stands});
        for (size_t i = 0; i < probes.n; i++) if (probes.p[i].f.is == F_EDGE) { PUSH(m, out.files, (Pic){PIC_EDGE, gray(m, probes.p[i].small.v.p, probes.p[i].small.side, NULL, 0.f, 1.f)}); break; }
        if (tiled) PUSH(m, out.files, (Pic){PIC_GRAIN, tiles});
    }
    double n = (double)(sum.all ? sum.all : 1);
    out.mean = (float)((double)sum.bright / 4294967296. / n);
    out.dark = (float)((double)sum.dark / n);
    out.light = (float)((double)sum.light / n);
    s->probes = (Probes){0};
    s->worked = (Kepts){0};
    s->known = (StampAts){0};
    s->above = (Above){0};
    found->p.ask = NULL;
    if (again || (!ask->tiled && many < NOTHING)) out.painted = again_new(ask, found, c.kinds, raw, from, each, out.files, out.notes);
    else again_drop(found);
    mem_close(&own);
    return out;
}

// ---- a mesh that is being shaped
typedef struct { const Mesh *body; const Scene *scene; const Field *const *fields; size_t many; V3s n; float px; Floats *out; } Numbering;
static void number_some(void *of, size_t from, size_t to) {
    const Numbering *w = of;
    Batch b;
    batch_open(&b);
    for (size_t k = from; k < to; k++) {
        batch_clear(&b);
        b.px = w->px;
        size_t first = k * RUN, n = w->n.n - first < RUN ? w->n.n - first : RUN;
        for (size_t v = first; v < first + n; v++) {
            V3 p = AT(w->body->at, v), f = w->n.p[v];
            // Laid flat by the side it faces.
            int a = 0;
            for (int j = 1; j < 3; j++) if (rank(fabsf(f.c[j])) >= rank(fabsf(f.c[a]))) a = j;
            PUSH(&b.mem, b.p, p);
            PUSH(&b.mem, b.n, f);
            PUSH(&b.mem, b.flat, a == 0 ? (V2){{p.c[1], p.c[2]}} : a == 1 ? (V2){{p.c[0], p.c[2]}} : (V2){{p.c[0], p.c[1]}});
            PUSH(&b.mem, b.uv, (V2){{0.f, 0.f}});
            PUSH(&b.mem, b.part, 0);
            PUSH(&b.mem, b.at, (uint32_t)v);
            PUSH(&b.mem, b.of, (Round){{(uint32_t)v, (uint32_t)v, (uint32_t)v}, {1.f, 0.f, 0.f}});
        }
        for (size_t i = 0; i < w->many; i++) field_run(w->fields[i], &b, w->scene, (Floats){SPAN(w->out[i], first, n), n, n});
    }
    batch_close(&b);
}
void paint_numbers(Mem *m, const Mesh *body, Marks marks, V3s n, const Field *const *fields, size_t many, float cell, const Stuffs *stuffs, unsigned threads, Floats *out) {
    if (body->at.n != n.n) give_up("a mesh with fewer ways than points");
    Mem own;
    mem_open(&own);
    PaintAsk ask = {0};
    Found *found = again_found();
    Painting *p = &found->p;
    p->m = &found->mem;
    p->ask = &ask;
    p->body = body;
    p->px = cell;
    p->threads = threads;
    p->bare = true;
    found->scene.frames = p->frames = paint_frames(p->m, body);
    found->scene.marks = marks;
    p->scene = &found->scene;
    Words names = {0}, notes = {0};
    Naming w = {.m = &own, .st = stuffs, .named = &p->named, .marks = &names};
    for (size_t i = 0; i < many; i++) again_any(fields[i], name_one, &w);
    lay(&own, &own, found, stuffs, &notes, threads);
    if (stuffs && stuffs->find) found->above = stuffs->find(stuffs->of, p, &notes);
    Ctx c = {.ask = &ask, .stuffs = stuffs, .found = found, .threads = threads};
    Scene *s = &found->scene;
    s->marks = marks;
    s->above = (Above){&c, up_run, up_line, up_off, up_boards, up_ends, up_course, NULL};
    for (size_t i = 0; i < many; i++) { out[i] = (Floats){0}; SIZED(m, out[i], n.n); FILL(out[i], 0.f); }
    Numbering job = {body, s, fields, many, n, cell * 0.6f, out};
    share((n.n + RUN - 1) / RUN, 1, threads, number_some, &job);
    s->marks = (Marks){0};
    s->above = (Above){0};
    p->ask = NULL;
    again_drop(found);
    mem_close(&own);
}
