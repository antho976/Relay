// What a recipe says of a surface: src/tex/field.rs in C (patterns are in pattern.c), where it is told why each is done so.
#include <float.h>
#include <stdlib.h>
#include <string.h>
#include "tex/field.h"
#include "base/eight.h"

// ------------------------------------------------------------------ to write them down

Field field_num(double x) { return (Field){.is = F_NUM, .a = x}; }
Field field_of(PatternKind kind, double size, uint32_t seed) {
    Field f = {.is = F_NOISE, .noise = pattern_new(kind, size)};
    f.noise.seed = seed;
    return f;
}
Field field_mark(const char *name) { return (Field){.is = F_MARK, .name = name}; }
static Field over(Mem *m, FieldIs is, Field of, double a, double b) {
    Field f = {.is = is, .a = a, .b = b};
    PUSH(m, f.of, of);
    return f;
}
Field field_op(Mem *m, How how, Field a, Field b) {
    Field f = {.is = F_OP, .k = how};
    PUSH(m, f.of, a);
    PUSH(m, f.of, b);
    return f;
}
Field field_times(Mem *m, Field a, double k) { return field_op(m, MUL, a, field_num(k)); }
Field field_step(Mem *m, Field of, double a, double b) { return over(m, F_STEP, of, a, b); }
Field field_curve(Mem *m, Field of, D2s points) {
    Field f = over(m, F_CURVE, of, 0., 0.);
    for (size_t i = 0; i < points.n; i++) PUSH(m, f.curve, points.p[i]);
    return f;
}
Field field_pow(Mem *m, Field of, double by) { return over(m, F_POW, of, by, 0.); }
Field field_max(Mem *m, Field a, Field b) { return field_op(m, MAX, a, b); }
Field field_at_most(Mem *m, Field a, double x) { return field_op(m, MIN, a, field_num(x)); }
Field field_turned(Mem *m, Field a) { return field_op(m, SUB, field_num(1.), a); }

void field_each(Field *f, void (*see)(void *of, Field *f), void *of) {
    see(of, f);
    for (size_t i = 0; i < f->of.n; i++) field_each(&f->of.p[i], see, of);
}
void field_used(Mem *m, Field *f, const Field *by) {
    if (f->is == F_MARK && !strcmp(f->name, "use")) { *f = field_max(m, field_mark("use"), *by); return; }
    for (size_t i = 0; i < f->of.n; i++) field_used(m, &f->of.p[i], by);
}
static void told_metal(void *of, Field *f) { if (f->is == F_BESIDE) f->mats = *(const Numbers *)of; }
void field_beside(Field *f, Numbers metal) { field_each(f, told_metal, &metal); }

static bool same3(D3 a, D3 b) { return a.c[0] == b.c[0] && a.c[1] == b.c[1] && a.c[2] == b.c[2]; }
static bool same_loop(D2s a, D2s b) {
    if (a.n != b.n) return false;
    for (size_t i = 0; i < a.n; i++) if (a.p[i].c[0] != b.p[i].c[0] || a.p[i].c[1] != b.p[i].c[1]) return false;
    return true;
}
static bool same_stamp(const Stamp *a, const Stamp *b) {
    if (a == b) return true;
    if (!same3(a->at, b->at) || !same3(a->up, b->up) || a->has != b->has || (a->has && !same3(a->dir, b->dir)) || a->size.c[0] != b->size.c[0] || a->size.c[1] != b->size.c[1]
        || a->ring != b->ring || a->soft != b->soft || a->deep != b->deep || a->rayed != b->rayed || (a->rayed && !same3(a->out, b->out)) || a->loops.n != b->loops.n) return false;
    for (size_t i = 0; i < a->loops.n; i++) if (!same_loop(a->loops.p[i], b->loops.p[i])) return false;
    return true;
}
bool field_same(const Field *a, const Field *b) {
    if (a->is != b->is || a->k != b->k || a->a != b->a || a->b != b->b || !same3(a->p, b->p) || !same3(a->q, b->q) || a->line != b->line || a->what != b->what) return false;
    if (a->mats.n != b->mats.n || a->points.n != b->points.n || a->of.n != b->of.n || !same_loop(a->curve, b->curve)) return false;
    if (a->is == F_NOISE && !pattern_same(&a->noise, &b->noise)) return false;
    if (a->is == F_STITCH && (a->stitch.length != b->stitch.length || a->stitch.gap != b->stitch.gap || a->stitch.wide != b->stitch.wide || a->stitch.off != b->stitch.off)) return false;
    if (a->is == F_STAMP && !same_stamp(a->stamp, b->stamp)) return false;
    if (a->is == F_MARK && strcmp(a->name, b->name)) return false;
    for (size_t i = 0; i < a->mats.n; i++) if (a->mats.p[i] != b->mats.p[i]) return false;
    for (size_t i = 0; i < a->points.n; i++) if (!same3(a->points.p[i], b->points.p[i])) return false;
    for (size_t i = 0; i < a->of.n; i++) if (!field_same(&a->of.p[i], &b->of.p[i])) return false;
    return true;
}

// ------------------------------------------------------------------ what is kept and looked up

float small_at(const Small *s, float u, float v) {
    float n = (float)s->side, x = fwithin(u * n - 0.5f, 0.f, n - 1.f), y = fwithin(v * n - 0.5f, 0.f, n - 1.f);
    size_t i = place((double)x), j = place((double)y), last = s->side - 1, i1 = i + 1 < last ? i + 1 : last, j1 = j + 1 < last ? j + 1 : last;
    float fx = x - (float)i, fy = y - (float)j;
    float a = AT(s->v, j * s->side + i), b = AT(s->v, j * s->side + i1), c = AT(s->v, j1 * s->side + i), d = AT(s->v, j1 * s->side + i1);
    return (a * (1.f - fx) + b * fx) * (1.f - fy) + (c * (1.f - fx) + d * fx) * fy;
}

/// `small_at` of each of some places, eight at a time.
HOT void small_row_body(const Small *s, V2s at, Floats out) {
    const size_t side = s->side;
    const float *v = SPAN(s->v, 0, side * side), n = (float)side;
    const V2 *p = SPAN(at, 0, at.n);
    float *o = SPAN(out, 0, at.n);
    const uint32_t row = (uint32_t)side, last = row - 1;
    size_t from = 0;
    for (; from + LANES <= at.n; from += LANES) {
        F8 u, w;
        for (int l = 0; l < LANES; l++) { u[l] = p[from + (size_t)l].c[0]; w[l] = p[from + (size_t)l].c[1]; }
        const F8 x = WITHIN8(u * n - 0.5f, 0.f, n - 1.f), y = WITHIN8(w * n - 0.5f, 0.f, n - 1.f);
        // What is no number is looked for at 0, and comes to none.
        const U8 i = (U8)__builtin_convertvector((F8)((U8)x & (U8)(x == x)), I8), j = (U8)__builtin_convertvector((F8)((U8)y & (U8)(y == y)), I8);
        const U8 i1 = i + ((U8)(i < last) & 1), a = j * row, b = (j + ((U8)(j < last) & 1)) * row;
        const F8 fx = x - __builtin_convertvector((I8)i, F8), fy = y - __builtin_convertvector((I8)j, F8);
        const U8 at4[4] = {a + i, a + i1, b + i, b + i1};
        F8 g[4];
        for (int k = 0; k < 4; k++) g[k] = (F8){v[at4[k][0]], v[at4[k][1]], v[at4[k][2]], v[at4[k][3]], v[at4[k][4]], v[at4[k][5]], v[at4[k][6]], v[at4[k][7]]};
        const F8 all = (g[0] * (1.f - fx) + g[1] * fx) * (1.f - fy) + (g[2] * (1.f - fx) + g[3] * fx) * fy;
        memcpy(o + from, &all, sizeof all);
    }
    for (; from < at.n; from++) o[from] = small_at(s, p[from].c[0], p[from].c[1]);
}
TWICE(small_row, (const Small *s, V2s at, Floats out), (s, at, out))

/// One row's batches: each by its first pixel, with its numbers.
typedef struct { uint32_t first; Floats v; } Lot;
LIST(Lot, Lots);
typedef struct { pthread_mutex_t lock; Lots lots; } Row;
LIST(Row, WorkedRows);
struct Worked { Mem *mem; size_t side; WorkedRows rows; };

Worked *worked_new(Mem *m, size_t side) {
    size_t cap = 0;
    Worked *w = mem_grow(m, NULL, &cap, 1, sizeof *w);
    w->mem = m;
    w->side = side;
    SIZED(m, w->rows, side);
    for (size_t i = 0; i < side; i++) if (pthread_mutex_init(&AT(w->rows, i).lock, NULL)) give_up("no lock to be had");
    return w;
}
void worked_done(Worked *w) { for (size_t i = 0; i < w->rows.n; i++) pthread_mutex_destroy(&AT(w->rows, i).lock); }
static Row *row_of(Worked *w, uint32_t first) { size_t r = first / (w->side ? w->side : 1); return r < w->rows.n ? &AT(w->rows, r) : NULL; }
/// The lock is held by who asks.
static const Lot *lot_of(const Row *r, uint32_t first, size_t n) {
    for (size_t i = 0; i < r->lots.n; i++) if (r->lots.p[i].first == first && r->lots.p[i].v.n == n) return &r->lots.p[i];
    return NULL;
}
bool worked_get(Worked *w, uint32_t first, Floats out) {
    Row *r = row_of(w, first);
    if (!r) return false;
    pthread_mutex_lock(&r->lock);
    const Lot *l = lot_of(r, first, out.n);
    if (l && out.n) memcpy(out.p, l->v.p, out.n * sizeof(float));
    pthread_mutex_unlock(&r->lock);
    return l != NULL;
}
void worked_put(Worked *w, uint32_t first, Floats v) {
    Row *r = row_of(w, first);
    if (!r) return;
    pthread_mutex_lock(&r->lock);
    if (!lot_of(r, first, v.n)) {
        Lot l = {.first = first};
        SIZED(w->mem, l.v, v.n);
        if (v.n) memcpy(l.v.p, v.p, v.n * sizeof(float));
        PUSH(w->mem, r->lots, l);
    }
    pthread_mutex_unlock(&r->lock);
}
size_t worked_bytes(Worked *w) {
    size_t all = w->rows.n * 48;
    for (size_t i = 0; i < w->rows.n; i++) {
        Row *r = &AT(w->rows, i);
        pthread_mutex_lock(&r->lock);
        for (size_t k = 0; k < r->lots.n; k++) all += r->lots.p[k].v.n * 4 + 24;
        pthread_mutex_unlock(&r->lock);
    }
    return all;
}

typedef struct { Floats over, most; Shorts out; float by; } Reliefs;
enum { RELIEF = 1 << 16 };
static void relief_most(void *of, size_t from, size_t to) {
    Reliefs *r = of;
    const float *x = SPAN(r->over, from, to - from);
    float most = 0.f;
    for (size_t i = 0; i < to - from; i++) most = fmost(most, fabsf(x[i]));
    AT(r->most, from / RELIEF) = most;
}
static void relief_steps(void *of, size_t from, size_t to) {
    Reliefs *r = of;
    const float *x = SPAN(r->over, from, to - from);
    int16_t *o = SPAN(r->out, from, to - from);
    for (size_t i = 0; i < to - from; i++) o[i] = r->by > 0.f ? (int16_t)to_i32(fwithin(roundf(x[i] / r->by), -32768.f, 32767.f)) : 0;
}
Relief relief_new(Mem *m, Floats over, unsigned threads) {
    Reliefs r = {.over = over};
    SIZED(m, r.most, over.n / RELIEF + 1);
    FILL(r.most, 0.f);
    SIZED(m, r.out, over.n);
    share(over.n, RELIEF, threads, relief_most, &r);
    float most = 0.f;
    for (size_t i = 0; i < r.most.n; i++) most = fmost(most, AT(r.most, i));
    r.by = most / 32767.f;
    share(over.n, RELIEF, threads, relief_steps, &r);
    return (Relief){r.by, r.out};
}

// ------------------------------------------------------------------ what would stop it

enum { DEEP = 256, LAYERS = 64 };
static const char *pattern_wrong(const Pattern *p, const Batch *b, const Scene *s) {
    size_t n = b->p.n;
    if ((unsigned)p->kind >= P_KINDS || (unsigned)p->laid > LIE_ROUND || (p->laid >= LIE_WAY && !pattern_led(p->kind))) return "a pattern of no kind there is";
    if (p->fine) return NULL;
    if (p->octaves > LAYERS && p->kind != P_WEAVE && p->kind != P_WARP) return "a pattern of more layers than 64";
    bool flat = p->laid == LIE_PIECE, part = false, face = p->laid >= LIE_COMBED;
    switch (p->kind) {
        case P_WOOD: case P_FIBRES: case P_RINGS: case P_KNOTS: case P_BOARD: part = true; break;
        case P_END: part = face = true; break;
        case P_STROKES: face = true; break;
        case P_SCRATCHES: case P_LEAVES: case P_LEAF: case P_WEAVE: case P_WARP: case P_KNIT: case P_BRICKS: case P_BRICK: case P_HEADS: flat = true; break;
        default: break;
    }
    part |= p->laid >= LIE_COMBED;
    if (flat && b->flat.n != n) return "a pattern on flat pieces, and no places on them";
    if (part && b->part.n != n) return "a pattern of each part, and no parts";
    if (face && b->n.n != n) return "a pattern by which way it faces, and nothing that says so";
    if (s->tiled && !(s->tile > 0.f)) return "a tile of no size";
    return NULL;
}
static const char *wrong_at(const Field *f, const Batch *b, const Scene *s, int deep) {
    size_t n = b->p.n;
    if (deep > DEEP) return "fields more than 256 deep in each other";
    switch (f->is) {
        case F_THERE: if (f->k > 4) return "a number of a place that is none of five"; break;
        case F_NUM: case F_PIXEL: case F_NEAR: case F_TOWARD: case F_BALL: case F_ROOM: case F_LINE: case F_STITCH: break;
        case F_NOISE: { const char *why = pattern_wrong(&f->noise, b, s); if (why) return why; break; }
        case F_AO: case F_EDGE: case F_CAVITY: case F_THIN: case F_PROUD: case F_BESIDE:
            for (size_t i = 0; i < s->probes.n; i++) { const Small *p = &s->probes.p[i].small; if (!p->side || p->side > 1u << 16 || p->v.n != p->side * p->side) return "a small picture that is not as large as it says"; }
            if (b->uv.n != n) return "a probe, and no places in the picture";
            break;
        case F_RAISED: case F_SUNK:
            if (b->at.n != n) return "heights over what is round, and no pixels";
            for (size_t i = 0; i < s->relief.n; i++) if (s->relief.p[i].wide == f->a) for (size_t k = 0; k < n; k++) if (b->at.p[k] >= s->relief.p[i].r.v.n) return "a pixel past the heights";
            break;
        case F_AXIS: if (f->k > 2) return "an axis that is none of three"; break;
        case F_FLAT: if (f->k > 1 || b->flat.n != n) return "no flat place there"; break;
        case F_FACING: if (b->n.n != n) return "nothing says which way it faces"; break;
        case F_STAMP: if (!f->stamp) return "a stamp of nothing"; if (b->n.n != n) return "nothing says which way it faces"; break;
        case F_PART: case F_TALL: if (b->part.n != n) return "nothing says of which part it is"; break;
        case F_MARK:
            if (!f->name) return "a mark of no name";
            if (b->of.n > n) return "more marked places than places";
            for (size_t i = 0; i < s->marks.n; i++) if (!strcmp(s->marks.p[i].name, f->name)) for (size_t k = 0; k < b->of.n; k++) for (int c = 0; c < 3; c++) if (b->of.p[k].v[c] >= s->marks.p[i].v.n) return "a point past the marks";
            break;
        case F_OP: if (f->k > MAX) return "no such sum"; break;
        case F_CURVE: if (!f->curve.n) return "a curve of no points"; // fall through
        case F_STEP: case F_WAVE: case F_POW: if (f->of.n != 1) return "a field of no other"; break;
        case F_ABOVE: if (!s->above.run) return "a field nobody here knows"; break;
        default: return "a field of no kind there is";
    }
    if (f->is == F_LINE && f->k > LINE_ALONG) return "nothing a line says";
    for (size_t i = 0; i < f->of.n; i++) { const char *why = wrong_at(&f->of.p[i], b, s, deep + 1); if (why) return why; }
    return NULL;
}
const char *field_wrong(const Field *f, const Batch *b, const Scene *s) { return wrong_at(f, b, s, 0); }

// ------------------------------------------------------------------ to work them out

/// How much work it is, roughly: noise by its layers, and what is only looked up next to nothing.
static uint32_t dear(const Field *f, const Scene *s) {
    uint32_t sum = 0;
    switch (f->is) {
        case F_NUM: return 0;
        case F_MARK: for (size_t i = 0; i < s->marks.n; i++) if (!strcmp(s->marks.p[i].name, f->name)) return 1; return 0;
        case F_NOISE:
            if (f->noise.kind == P_SMOOTH) return 2;
            if (f->noise.kind == P_FBM || f->noise.kind == P_RIDGE) return f->noise.octaves ? f->noise.octaves + 1 : 8;
            return 12;
        case F_OP: case F_STEP: case F_CURVE: case F_WAVE: case F_POW:
            for (size_t i = 0; i < f->of.n; i++) sum += dear(&f->of.p[i], s);
            return sum;
        case F_ABOVE: return f->k;
        default: return 1;
    }
}

void field_part(const Batch *b, const Scene *s, Floats out) {
    for (size_t i = 0; i < b->p.n; i++) {
        uint32_t part = AT(b->part, i);
        AT(out, i) = noise_unit(noise_hash((int32_t)part, 3, 7, part < s->frames.n ? AT(s->frames, part).seed : 0));
    }
}

/// How far outside flat loops a place is, under 0 inside; a loop in a loop is a hole.
static float outside(V2 p, Loops loops, float w, float h) {
    float d = FLT_MAX;
    bool within = false;
    for (size_t l = 0; l < loops.n; l++) {
        D2s loop = AT(loops, l);
        const D2 *q = SPAN(loop, 0, loop.n);
        float b[2];
        if (loop.n) { b[0] = (float)q[0].c[0] * w; b[1] = (float)q[0].c[1] * h; }
        for (size_t i = 0; i < loop.n; i++) {
            const D2 *r = &q[i + 1 < loop.n ? i + 1 : 0];
            float a[2] = {b[0], b[1]};
            b[0] = (float)r->c[0] * w; b[1] = (float)r->c[1] * h;
            float e[2] = {b[0] - a[0], b[1] - a[1]}, v[2] = {p.c[0] - a[0], p.c[1] - a[1]};
            float t = fwithin((v[0] * e[0] + v[1] * e[1]) / at_least(e[0] * e[0] + e[1] * e[1], 1e-12f), 0.f, 1.f);
            d = fleast(d, hypotf(v[0] - e[0] * t, v[1] - e[1] * t));
            if ((a[1] > p.c[1]) != (b[1] > p.c[1]) && p.c[0] < (b[0] - a[0]) * (p.c[1] - a[1]) / (b[1] - a[1]) + a[0]) within = !within;
        }
    }
    return within ? -d : d;
}

void field_known(Mem *m, Scene *s, const Field *f) {
    if (f->is == F_STAMP) for (size_t i = 0; i < s->stamps.n; i++) if (field_same(&s->stamps.p[i].f, f)) { PUSH(m, s->known, (StampAt){f->stamp, (uint32_t)i}); break; }
    for (size_t i = 0; i < f->of.n; i++) field_known(m, s, &f->of.p[i]);
}
static int by_place(const void *a_, const void *b_) { const StampAt *a = a_, *b = b_; return a->of != b->of ? ((uintptr_t)a->of < (uintptr_t)b->of ? -1 : 1) : a->is < b->is ? -1 : a->is > b->is; }
void field_knows(Scene *s) { if (s->known.n) qsort(s->known.p, s->known.n, sizeof *s->known.p, by_place); }
/// The first of the scene's that says the same.
static const Put *stamp_of(const Field *f, const Scene *s) {
    size_t lo = 0, hi = s->known.n;
    while (lo < hi) { const size_t mid = (lo + hi) / 2; if ((uintptr_t)s->known.p[mid].of < (uintptr_t)f->stamp) lo = mid + 1; else hi = mid; }
    if (lo < s->known.n && s->known.p[lo].of == f->stamp) {
        const Put *is = &AT(s->stamps, s->known.p[lo].is);
        if (is->f.k == f->k && is->f.a == f->a && is->f.b == f->b) return is;
    }
    for (size_t i = 0; i < s->stamps.n; i++) if (field_same(&s->stamps.p[i].f, f)) return &s->stamps.p[i];
    return NULL;
}
/// Whether a stamp comes nowhere near any place of a batch.
static bool stamp_far(const Put *t, Batch *b) {
    static const char middle = 0;
    // The box round the batch, once for all stamps.
    bool fresh;
    V3 *of = batch_kept(b, &middle, sizeof(V3) * 2, &fresh);
    if (fresh) {
        V3 lo = b->p.p[0], hi = lo;
        for (size_t i = 1; i < b->p.n; i++) for (int k = 0; k < 3; k++) { lo.c[k] = fleast(lo.c[k], b->p.p[i].c[k]); hi.c[k] = fmost(hi.c[k], b->p.p[i].c[k]); }
        of[0] = lo; of[1] = hi;
    }
    const float w = (float)t->f.stamp->size.c[0] / 2.f, h = (float)t->f.stamp->size.c[1] / 2.f, deep = (float)t->f.stamp->deep;
    const float reach = v_len((V3){{w * 1.3f, h * 1.3f, deep}}) * 1.02f;
    float off = 0.f, large = 0.f;
    for (int k = 0; k < 3; k++) {
        const float d = fmost(fmost(of[0].c[k] - t->at.c[k], t->at.c[k] - of[1].c[k]), 0.f);
        off += d * d;
        large = fmost(large, fabsf(t->at.c[k]));
        // Its ways are one long and square to each other, or this says nothing.
        if (!(fabsf(v_len(t->ways[k]) - 1.f) < 1e-3f) || !(fabsf(v_dot(t->ways[k], t->ways[(k + 1) % 3])) < 1e-3f)) return false;
    }
    return w > 0.f && h > 0.f && deep >= 0.f && sqrtf(off) > reach + large * 1e-5f;
}

static void stamped(const Field *f, Batch *b, const Scene *s, Floats out) {
    const Put *put = stamp_of(f, s);
    if (!put || stamp_far(put, b)) { row_fill(out, 0.f); return; }
    const Stamp *t = f->stamp;
    const V3 at = put->at, ax = put->ways[0], ay = put->ways[1], az = put->ways[2], *p = SPAN(b->p, 0, b->p.n), *face = SPAN(b->n, 0, b->p.n);
    const float deep = (float)t->deep, w = (float)t->size.c[0] / 2.f, h = (float)t->size.c[1] / 2.f, soft = fmost((float)t->soft, b->px), ring = (float)t->ring;
    for (size_t i = 0; i < b->p.n; i++) {
        V3 d = v_sub(p[i], at);
        float x = v_dot(d, ax) / w, y = v_dot(d, ay) / h;
        if (fabsf(v_dot(d, az)) > deep || v_dot(face[i], az) < 0.1f || fabsf(x) > 1.3f || fabsf(y) > 1.3f) { AT(out, i) = 0.f; continue; }
        float by = t->loops.n ? outside((V2){{x * w, y * h}}, t->loops, w, h) : (hypotf(x, y) - 1.f) * fleast(w, h);
        if (t->ring > 0.) by = fabsf(by + ring / 2.f) - ring / 2.f;
        AT(out, i) = smoothstep(0.5f - by / soft);
    }
}

static void near_points(const Field *f, Batch *b, Floats out) {
    const V3 *p = SPAN(b->p, 0, b->p.n);
    float *o = SPAN(out, 0, b->p.n);
    float by = 1.f / (float)(f->a * f->a), far = 0.f;
    // Of a batch near no point at all nothing is asked.
    V3 mid = {{0.f, 0.f, 0.f}};
    for (size_t i = 0; i < b->p.n; i++) for (int k = 0; k < 3; k++) mid.c[k] += p[i].c[k];
    mid = v_mul(mid, 1.f / (float)(b->p.n ? b->p.n : 1));
    for (size_t i = 0; i < b->p.n; i++) far = fmost(far, v_len(v_sub(p[i], mid)));
    far += (float)f->a;
    row_fill(out, 0.f);
    for (size_t k = 0; k < f->points.n; k++) {
        V3 q = narrow(AT(f->points, k));
        if (!(v_len(v_sub(q, mid)) < far)) continue;
        for (size_t i = 0; i < b->p.n; i++) { V3 d = v_sub(p[i], q); o[i] = at_least(o[i], at_least(1.f - v_dot(d, d) * by, 0.f)); }
    }
    for (size_t i = 0; i < b->p.n; i++) o[i] *= o[i];
}

void field_run(const Field *f, Batch *b, const Scene *s, Floats out) {
    size_t n = b->p.n;
    if (out.n != n) out_of_list(__FILE__, __LINE__, n, out.n);
    if (!n) return;
    float *o = out.p;
    switch (f->is) {
        case F_NUM: row_fill(out, (float)f->a); break;
        case F_PIXEL: row_fill(out, (float)f->a * b->px); break;
        case F_NOISE: batch_pattern(b, s, &f->noise, out); break;
        case F_AO: case F_EDGE: case F_CAVITY: case F_THIN: case F_PROUD: case F_BESIDE: {
            const Small *p = NULL;
            for (size_t i = 0; i < s->probes.n && !p; i++) if (field_same(&AT(s->probes, i).f, f)) p = &AT(s->probes, i).small;
            if (!p) { row_fill(out, f->is == F_AO ? 1.f : 0.f); break; }
            small_row(p, (V2s){SPAN(b->uv, 0, n), n, n}, out);
            break;
        }
        case F_RAISED: case F_SUNK: {
            const Relief *r = NULL;
            for (size_t i = 0; i < s->relief.n && !r; i++) if (AT(s->relief, i).wide == f->a) r = &AT(s->relief, i).r;
            if (!r) { row_fill(out, 0.f); break; }
            float up = f->is == F_RAISED ? 1.f : -1.f, by = (float)f->b;
            for (size_t i = 0; i < n; i++) o[i] = fwithin(up * ((float)AT(r->v, AT(b->at, i)) * r->by) / by, 0.f, 1.f);
            break;
        }
        case F_AXIS: { const V3 *p = b->p.p; uint32_t k = f->k > 2 ? 2 : f->k; for (size_t i = 0; i < n; i++) o[i] = p[i].c[k]; break; }
        case F_FLAT: { const V2 *p = SPAN(b->flat, 0, n); uint32_t k = f->k > 1 ? 1 : f->k; for (size_t i = 0; i < n; i++) o[i] = p[i].c[k]; break; }
        case F_FACING: {
            const V3 *p = SPAN(b->n, 0, n);
            V3 d = narrow(f->p);
            float l = v_len(d);
            d = l > 1e-30f ? v_mul(d, 1.f / l) : v3(0.f, 0.f, 0.f);
            for (size_t i = 0; i < n; i++) o[i] = v_dot(p[i], d);
            break;
        }
        case F_TOWARD: {
            V3 p = narrow(f->p), e = v_sub(narrow(f->q), p);
            row_toward(b->p, p, e, at_least(v_dot(e, e), 1e-12f), out);
            break;
        }
        case F_BALL: row_ball(b->p, narrow(f->p), narrow(f->q), out); break;
        case F_ROOM: {
            V3 p = narrow(f->p), q = narrow(f->q);
            for (size_t i = 0; i < n; i++) {
                V3 d, e;
                for (int k = 0; k < 3; k++) { d.c[k] = fabsf(b->p.p[i].c[k] - (p.c[k] + q.c[k]) / 2.f) - fabsf(q.c[k] - p.c[k]) / 2.f; e.c[k] = at_least(d.c[k], 0.f); }
                o[i] = v_len(e) + at_most(fmost(fmost(d.c[0], d.c[1]), d.c[2]), 0.f);
            }
            break;
        }
        case F_LINE: {
            Offs l;
            if (!batch_line(b, s, f->line, &l)) { row_fill(out, 1.f); break; }
            for (size_t i = 0; i < n; i++) { Off x = AT(l, i); o[i] = f->k == LINE_OFF ? x.off : f->k == LINE_SIDE ? x.off * x.side : x.along; }
            break;
        }
        case F_STITCH: {
            Offs l;
            if (!batch_line(b, s, f->line, &l)) { row_fill(out, 0.f); break; }
            float length = (float)f->stitch.length, gap = (float)f->stitch.gap, off = (float)f->stitch.off, thick = fmost((float)f->stitch.wide / 2.f, b->px * 0.8f);
            for (size_t i = 0; i < n; i++) {
                Off q = AT(l, i);
                float y = q.off * q.side - off;
                if (fabsf(y) >= thick) { o[i] = 0.f; continue; }
                // A bar with round ends.
                float u = frest(q.along, length + gap) - length / 2.f, x = at_least(fabsf(u) - (length / 2.f - thick), 0.f);
                o[i] = sqrtf(at_least(1.f - (x * x + y * y) / (thick * thick), 0.f));
            }
            break;
        }
        case F_NEAR: near_points(f, b, out); break;
        case F_STAMP: stamped(f, b, s, out); break;
        case F_PART: field_part(b, s, out); break;
        case F_TALL:
            for (size_t i = 0; i < n; i++) {
                uint32_t part = AT(b->part, i);
                if (part >= s->frames.n) { o[i] = 0.5f; continue; }
                const float *e = AT(s->frames, part).ends;
                o[i] = fwithin((b->p.p[i].c[2] - e[0]) / at_least(e[1] - e[0], 1e-6f), 0.f, 1.f);
            }
            break;
        case F_MARK: {
            row_fill(out, 0.f);
            const Mark *m = NULL, *sharp = NULL;
            for (size_t i = 0; i < s->sharp.n && !sharp; i++) if (!strcmp(AT(s->sharp, i).name, f->name)) sharp = &AT(s->sharp, i);
            if (sharp && b->face.n == n) { for (size_t i = 0; i < n; i++) o[i] = AT(b->face, i) < sharp->v.n ? AT(sharp->v, AT(b->face, i)) : 0.f; break; }
            for (size_t i = 0; i < s->marks.n && !m; i++) if (!strcmp(AT(s->marks, i).name, f->name)) m = &AT(s->marks, i);
            if (m) for (size_t i = 0; i < n && i < b->of.n; i++) {
                Round r = AT(b->of, i);
                o[i] = fwithin(AT(m->v, r.v[0]) * r.w[0] + AT(m->v, r.v[1]) * r.w[1] + AT(m->v, r.v[2]) * r.w[2], 0.f, 1.f);
            }
            break;
        }
        case F_OP: {
            // Of two multiplied the cheaper goes first: where it is nothing the other is not worked out, and the product is the same.
            size_t many = f->of.n, had = batch_rows(b);
            if (!many) { row_fill(out, 0.f); break; }
            bool swap = f->k == MUL && many == 2 && dear(&AT(f->of, 1), s) * 2 < dear(&AT(f->of, 0), s);
            field_run(&AT(f->of, swap ? 1 : 0), b, s, out);
            Floats two = batch_row(b, 1);
            for (size_t k = 1; k < many; k++) {
                const Field *g = &AT(f->of, swap ? 1 - k : k);
                // Nothing times anything is nothing: a mark the shape does not have costs no noise.
                if (f->k == MUL) { size_t i = 0; while (i < n && o[i] == 0.f) i++; if (i == n) break; }
                field_run(g, b, s, two);
                row_join((How)f->k, out, two);
            }
            batch_give(b, had);
            break;
        }
        case F_STEP: {
            field_run(&AT(f->of, 0), b, s, out);
            float a = (float)f->a, l = (float)(f->b - f->a);
            const float soft = 1.5f * b->px;
            if (f->k == 1 && fabsf(l) < soft) { const float to = l < 0.f ? -soft : soft; a += (l - to) * .5f; l = to; }
            row_step(out, a, 1.f / l);
            break;
        }
        case F_CURVE: {
            field_run(&AT(f->of, 0), b, s, out);
            const D2 *p = SPAN(f->curve, 0, f->curve.n);
            size_t last = f->curve.n;
            if (!last) out_of_list(__FILE__, __LINE__, 0, 0);
            for (size_t i = 0; i < n; i++) {
                float x = o[i];
                size_t k = 0;
                while (k < last && !((float)p[k].c[0] >= x)) k++;
                if (k == 0 || k == last) { o[i] = (float)p[k ? last - 1 : 0].c[1]; continue; }
                float ax = (float)p[k - 1].c[0], ay = (float)p[k - 1].c[1], bx = (float)p[k].c[0], by = (float)p[k].c[1];
                o[i] = ay + (by - ay) * (x - ax) / at_least(bx - ax, 1e-9f);
            }
            break;
        }
        case F_WAVE: {
            field_run(&AT(f->of, 0), b, s, out);
            const float by = 6.28318530717958647692f / (float)f->a;
            for (size_t i = 0; i < n; i++) o[i] = 0.5f + 0.5f * sinf(o[i] * by);
            break;
        }
        case F_POW: {
            field_run(&AT(f->of, 0), b, s, out);
            const float by = (float)f->a;
            for (size_t i = 0; i < n; i++) o[i] = powf(at_least(o[i], 0.f), by);
            break;
        }
        case F_ABOVE: if (!s->above.run) give_up("a field that is a part's above, and none was handed in"); s->above.run(s->above.of, f->what, b, s, out); break;
        case F_THERE: {
            const Xf x = xf_at(f->p, f->q);
            V3 to[3];
            for (int k = 0; k < 3; k++) to[k] = v3((float)x.m[0][k], (float)x.m[1][k], (float)x.m[2][k]);
            const V3 at = narrow(f->p), *p = SPAN(b->p, 0, n);
            for (size_t i = 0; i < n; i++) {
                const V3 d = v_sub(p[i], at);
                if (f->k < 3) o[i] = v_dot(d, SPOT(to, f->k));
                else { const float e = v_dot(d, to[0]), h = v_dot(d, to[1]); o[i] = f->k == 3 ? sqrtf(e * e + h * h) : atan2f(h, e) * 57.29577951308232f; }
            }
            break;
        }
        case F_KINDS: break;
    }
}
