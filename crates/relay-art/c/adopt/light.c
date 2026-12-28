// The light that was painted into a model's colour. A photograph's lamps are on what a generator or a scanner makes of it: what looks up is
// bright, what lies deep is dark. The stuff itself cannot be told from its light at one place; but two places beside each other of one hue that
// look different ways are most often of one stuff, and by how much one is brighter there is the light's doing. Eight numbers say how bright
// each way is, and one how deep a place lies; they are found on such pairs and tried on others. What they do not foretell stays as it was.
#include "adopt/in.h"

enum { TERMS = 9, RAYS = 24, PLACES = 24000, FOLDS = 4 };
typedef struct { V3 p, c; float y, x[TERMS]; } Place;
LIST(Place, Places);
typedef struct { uint32_t a, b; float w; uint8_t fold; } Pair;
LIST(Pair, PairList);

static void ways(V3 n, float x[TERMS]) {
    const float a = n.c[0], b = n.c[1], c = n.c[2];
    x[0] = a; x[1] = b; x[2] = c; x[3] = a * b; x[4] = b * c; x[5] = a * c; x[6] = .5f * (a * a - b * b); x[7] = .5f * (3.f * c * c - 1.f);
}
static float grain_of(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return (float)(*s >> 8) / 16777216.f; }

typedef struct { const AdoptFile *f; const V3s *way; const Wide *tree; float reach; Floats deep; } Deep;
static void deepen(void *of, size_t from, size_t to) {
    Deep *w = of;
    for (size_t i = from; i < to; i++) {
        const V3 n = unit(AT(*w->way, i)), side = unit(cross(n, fabsf(n.c[2]) < .9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), other = cross(n, side), o = add(AT(w->f->mesh.at, i), mul(n, w->reach * 1e-3f));
        uint32_t s = (uint32_t)i * 2654435761u + 7u;
        float met = 0.f;
        for (int k = 0; k < RAYS && len(n) > .5f; k++) {
            const float u = ((float)k + grain_of(&s)) / (float)RAYS, turn = 6.2831853f * grain_of(&s), r = sqrtf(u), up = sqrtf(mostf(1.f - u, 0.f));
            Hit h;
            if (wide_ray(w->tree, o, add(add(mul(side, r * cosf(turn)), mul(other, r * sinf(turn))), mul(n, up)), w->reach, &h)) met += 1.f - h.t / w->reach;
        }
        AT(w->deep, i) = met / (float)RAYS;
    }
}
static Floats depths(Mem *m, Mem *own, const AdoptFile *f, unsigned threads) {
    V3s way = {0};
    SIZED(own, way, f->mesh.at.n);
    FILL(way, v3(0.f, 0.f, 0.f));
    for (size_t t = 0; t < faces_of(&f->mesh); t++) { const V3 w = face_way(&f->mesh, t); for (size_t k = 0; k < 3; k++) { V3 *p = &AT(way, AT(f->mesh.corners, t * 3 + k)); *p = add(*p, w); } }
    Wide tree = bvh_wide(own, &f->tree, threads);
    Deep w = {.f = f, .way = &way, .tree = &tree, .reach = len(sub(f->box.hi, f->box.lo)) * .25f};
    SIZED(m, w.deep, f->mesh.at.n);
    share(w.deep.n, 256, threads, deepen, &w);
    return w.deep;
}
static float deep_at(const AdoptFile *f, const AdoptLight *l, const AdoptSpot *s) { float o = 0.f; for (size_t k = 0; k < 3; k++) o += AT(l->deep, AT(f->mesh.corners, (size_t)s->tri * 3 + k)) * s->w[k]; return o; }

/// The least of squares: `a` x = `b`, both spoilt.
static bool solved(double a[TERMS][TERMS], double b[TERMS], float out[TERMS]) {
    for (int i = 0; i < TERMS; i++) {
        int at = i;
        for (int r = i + 1; r < TERMS; r++) if (fabs(a[r][i]) > fabs(a[at][i])) at = r;
        if (!(fabs(a[at][i]) > 1e-12)) return false;
        for (int c = 0; c < TERMS; c++) { const double x = a[i][c]; a[i][c] = a[at][c]; a[at][c] = x; }
        const double y = b[i]; b[i] = b[at]; b[at] = y;
        for (int r = 0; r < TERMS; r++) if (r != i) { const double k = a[r][i] / a[i][i]; for (int c = i; c < TERMS; c++) a[r][c] -= k * a[i][c]; b[r] -= k * b[i]; }
    }
    for (int i = 0; i < TERMS; i++) out[i] = (float)(b[i] / a[i][i]);
    return true;
}
static float told_by(const Place *a, const Place *b, const float by[TERMS]) { float o = 0.f; for (int k = 0; k < TERMS; k++) o += (a->x[k] - b->x[k]) * by[k]; return o; }
/// `but`: the pairs of that lot are left out; FOLDS for none.
static bool fitted(const Places *at, PairList *pairs, uint8_t but, float by[TERMS]) {
    for (size_t i = 0; i < pairs->n; i++) pairs->p[i].w = 1.f;
    for (int turn = 0; turn < 6; turn++) {
        double a[TERMS][TERMS] = {{0.}}, b[TERMS] = {0.}, all = 0.;
        for (size_t i = 0; i < pairs->n; i++) {
            const Pair *p = &pairs->p[i];
            if (p->fold == but) continue;
            const Place *q = &AT(*at, p->a), *r = &AT(*at, p->b);
            const double w = (double)p->w, d = (double)(q->y - r->y);
            all += w;
            for (int j = 0; j < TERMS; j++) { const double x = (double)(q->x[j] - r->x[j]); b[j] += w * x * d; for (int k = 0; k < TERMS; k++) a[j][k] += w * x * (double)(q->x[k] - r->x[k]); }
        }
        for (int j = 0; j < TERMS; j++) a[j][j] += all * 2e-3 + 1e-9;
        if (!solved(a, b, by)) return false;
        // A step in the stuff itself is no light: what is far off what was foretold has little to say.
        for (size_t i = 0; i < pairs->n; i++) { Pair *p = &pairs->p[i]; const float d = AT(*at, p->a).y - AT(*at, p->b).y - told_by(&AT(*at, p->a), &AT(*at, p->b), by), e = d / .8f; p->w = 1.f / ((1.f + e * e) * (1.f + e * e)); }
    }
    return true;
}
static int by_cell(const void *a, const void *b) { const uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b; return x < y ? -1 : x > y; }
static uint64_t cell_of(V3 p, V3 lo, float wide_) { uint64_t o = 0; for (int k = 0; k < 3; k++) o = o << 10 | (uint64_t)withinf((p.c[k] - lo.c[k]) / wide_, 0.f, 1023.f); return o; }

/// How unlike two colours are but for how bright: 0 to 2. In the dark there is no telling.
static float unlike(V3 a, V3 b) {
    const float s = a.c[0] + a.c[1] + a.c[2], t = b.c[0] + b.c[1] + b.c[2], low = leastf(s, t);
    float o = 0.f;
    for (int k = 0; k < 3; k++) o += fabsf(a.c[k] / (s + 1e-4f) - b.c[k] / (t + 1e-4f));
    return o * low / (low + .05f);
}

static void find_light(const AdoptFile *f, AdoptLight *l, unsigned threads) {
    const size_t faces = faces_of(&f->mesh);
    // A colour by itself or two are no photograph.
    if (!f->look.pictured && !f->tinted) return;
    if (faces > 3000000) return;
    Mem own;
    mem_open(&own);
    AdoptLight o = {.deep = depths(&own, &own, f, threads)};
    const float size = len(sub(f->box.hi, f->box.lo));
    double area = 0., mean = 0., many = 0.;
    for (size_t t = 0; t < faces; t++) area += (double)len(face_way(&f->mesh, t));
    // Places evenly over the skin.
    Places at = {0};
    uint32_t seed = 11;
    double left = 0.;
    for (size_t t = 0; t < faces; t++) for (left += (double)len(face_way(&f->mesh, t)) / area * (double)PLACES; left >= 1.; left -= 1.) {
        float u = grain_of(&seed), v = grain_of(&seed);
        if (u + v > 1.f) { u = 1.f - u; v = 1.f - v; }
        const AdoptSpot s = {(uint32_t)t, {1.f - u - v, u, v}, 1.f};
        const V3 c = adopt_color(f, &s, size * .004f, 0.f);
        Place p = {.c = c, .y = logf(.2126f * c.c[0] + .7152f * c.c[1] + .0722f * c.c[2] + .02f)};
        const Tri3 q = AT(f->tree.tris, t);
        p.p = add(add(mul(q.p[0], s.w[0]), mul(q.p[1], u)), mul(q.p[2], v));
        ways(adopt_out(f, &s), p.x);
        p.x[8] = deep_at(f, &o, &s);
        PUSH(&own, at, p);
    }
    // Pairs: each with some of its own cell, in no order: those that follow each other in the file are too near to look different ways.
    const uint32_t stir = 0x9e3779b1u, back = 0xe8b2f51u;
    LIST(uint64_t, Cells);
    PairList pairs = {0};
    Cells cells = {0};
    for (size_t i = 0; i < at.n; i++) PUSH(&own, cells, cell_of(at.p[i].p, f->box.lo, size * .12f) << 32 | (uint32_t)i * stir);
    if (cells.n) qsort(cells.p, cells.n, sizeof *cells.p, by_cell);
    for (size_t i = 0; i < cells.n; i++) for (size_t j = i + 1; j < cells.n && j < i + 40 && cells.p[i] >> 32 == cells.p[j] >> 32; j += 1 + (j - i) / 2) {
        const Pair p = {.a = (uint32_t)cells.p[i] * back, .b = (uint32_t)cells.p[j] * back, .w = 1.f, .fold = (uint8_t)((cell_of(AT(at, (uint32_t)cells.p[i] * back).p, f->box.lo, size * .24f) * 0x9e3779b97f4a7c15ull >> 40) % FOLDS)};
        const Place *q = &AT(at, p.a), *r = &AT(at, p.b);
        if (unlike(q->c, r->c) > .08f) continue;
        PUSH(&own, pairs, p);
    }
    double was = 0., rest = 0.;
    bool ok = pairs.n > 500;
    for (uint8_t k = 0; k < FOLDS && ok; k++) {
        float by[TERMS];
        ok = fitted(&at, &pairs, k, by);
        for (size_t i = 0; ok && i < pairs.n; i++) if (pairs.p[i].fold == k) {
            const Pair *p = &pairs.p[i];
            const float d = AT(at, p->a).y - AT(at, p->b).y, e = d - told_by(&AT(at, p->a), &AT(at, p->b), by), cap = 1.f;
            was += (double)leastf(d * d, cap); rest += (double)leastf(e * e, cap);
        }
    }
    float by[TERMS + 1] = {0.f};
    if (ok && was > 0. && fitted(&at, &pairs, FOLDS, by)) {
        o.share = (float)most(1. - rest / was, 0.);
        if (o.share < .06f || was / (double)pairs.n < 1e-4) o.share = 0.f;
        // So that the whole is as bright as it was.
        for (size_t i = 0; i < at.n; i++) { float x = 0.f; for (int k = 0; k < TERMS; k++) x += at.p[i].x[k] * by[k]; mean += (double)x; many += 1.; }
    }
    if (o.share > 0.f) {
        // The ninth is how deep a place lies; the mean is taken off by the place's own.
        memcpy(o.by, by, sizeof o.by);
        const float off = (float)(mean / many);
        for (size_t i = 0; i < o.deep.n; i++) o.deep.p[i] = o.deep.p[i] * o.by[8] - off;
        *l = o;
        l->deep = (Floats){0};
        SIZED(f->mem, l->deep, o.deep.n);
        copy(l->deep.p, o.deep.p, o.deep.n * sizeof *o.deep.p);
    }
    mem_close(&own);
}
float adopt_shade(const AdoptFile *f, const AdoptSpot *s, V3 n) {
    float x[TERMS] = {0.f}, o = deep_at(f, f->light, s);
    ways(n, x);
    for (int k = 0; k < TERMS - 1; k++) o += x[k] * f->light->by[k];
    return o;
}
float adopt_lit(const AdoptFile *f, unsigned threads) {
    pthread_mutex_lock(f->lock);
    if (!*f->found) { find_light(f, f->light, threads); *f->found = true; }
    pthread_mutex_unlock(f->lock);
    return f->light->share;
}
