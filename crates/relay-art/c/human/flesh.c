#include "human/flesh.h"
#include <float.h>

static inline float mix(float x, float y, float k) { return x + (y - x) * k; }
static inline float sq(float x) { return x * x; }
static inline float most4(const float r[4]) { return mostf(mostf(mostf(mostf(0.f, r[0]), r[1]), r[2]), r[3]); }
static const V3 HIGH = {{FLT_MAX, FLT_MAX, FLT_MAX}}, LOW = {{-FLT_MAX, -FLT_MAX, -FLT_MAX}};

static float slope_at(Floats at, Floats of, size_t i) {
    if (i == 0 || i + 1 == at.n) return 0.f;
    float s = (AT(of, i) - AT(of, i - 1)) / mostf(AT(at, i) - AT(at, i - 1), 1e-6f), u = (AT(of, i + 1) - AT(of, i)) / mostf(AT(at, i + 1) - AT(at, i), 1e-6f);
    return s * u <= 0.f ? 0.f : 2.f * s * u / (s + u);
}
/// A smooth curve through values that never swings past them, `t` lying between the `k`th and the next.
static float smooth(Floats at, Floats of, size_t k, float t) {
    float h = mostf(AT(at, k + 1) - AT(at, k), 1e-6f), x = withinf((t - AT(at, k)) / h, 0.f, 1.f), x2 = x * x, x3 = x * x * x;
    return (2.f * x3 - 3.f * x2 + 1.f) * AT(of, k) + (x3 - 2.f * x2 + x) * h * slope_at(at, of, k) + (3.f * x2 - 2.f * x3) * AT(of, k + 1) + (x3 - x2) * h * slope_at(at, of, k + 1);
}
/// How far a point is from an outline of half sizes `r`, told by its shares of them, about.
static float round_off(float p, float q, float w, const float r[3], float n) {
    float flat = fabsf(n - 2.f) < 0.01f ? p * p + q * q : powf(powf(fabsf(p), n) + powf(fabsf(q), n), 2.f / n);
    float k0 = sqrtf(flat + w * w);
    // Its steepness there: that of an egg of the same half sizes.
    float k1 = sqrtf(sq(p / r[0]) + sq(q / r[1]) + sq(w / r[2]));
    return k1 < 1e-4f ? -leastf(r[0], r[1]) : k0 * (k0 - 1.f) / k1;
}

// ---- a limb
const Limb *limb_new(Mem *m, V3 a, V3 dir, V3 out, RingList rings, const float ends[2]) {
    LIST(Limb, One);
    One one = {0};
    SIZED(m, one, 1);
    Limb *l = &AT(one, 0);
    size_t n = rings.n;
    if (n < 2) give_up("a limb of one ring");
    Floats at = {0}, of[7] = {{0}};
    for (size_t i = 0; i < n; i++) {
        const Ring *r = &AT(rings, i);
        PUSH(m, at, r->at);
        for (int k = 0; k < 4; k++) PUSH(m, of[k], r->r[k]);
        for (int k = 0; k < 2; k++) PUSH(m, of[4 + k], r->off[k]);
        PUSH(m, of[6], r->square);
    }
    l->a = a;
    l->dir = unit(dir);
    l->out = unit(sub(out, mul(l->dir, dot(out, l->dir))));
    l->front = cross(l->dir, l->out);
    l->from = AT(at, 0);
    l->to = AT(at, n - 1);
    l->ends[0] = ends[0];
    l->ends[1] = ends[1];
    float most_ = 0.f;
    for (int i = 0; i <= LIMB_STEPS; i++) {
        float t = l->from + (l->to - l->from) * (float)i / (float)LIMB_STEPS;
        size_t k = 0;
        while (k + 1 < n && !(t <= AT(at, k + 1))) k++;
        if (k > n - 2) k = n - 2;
        LimbRow *w = &l->table[i];
        for (int j = 0; j < 4; j++) w->r[j] = smooth(at, of[j], k, t);
        for (int j = 0; j < 2; j++) w->off[j] = smooth(at, of[4 + j], k, t);
        w->square = smooth(at, of[6], k, t);
        most_ = mostf(most_, most4(w->r) + fabsf(w->off[0]) + fabsf(w->off[1]));
    }
    l->most = mostf(mostf(most_, ends[0]), ends[1]);
    return l;
}
static float limb_far(const Limb *l, V3 p) {
    V3 d = sub(p, l->a);
    float along = dot(d, l->dir), t = withinf(along, l->from, l->to), x = (t - l->from) / (l->to - l->from) * (float)LIMB_STEPS;
    size_t i = place((double)x);
    if (i > LIMB_STEPS - 1) i = LIMB_STEPS - 1;
    float k = x - (float)i;
    const LimbRow *a = &l->table[i], *b = &l->table[i + 1];
    float u = dot(d, l->out) - mix(a->off[0], b->off[0], k), v = dot(d, l->front) - mix(a->off[1], b->off[1], k);
    int c = u > 0.f ? 0 : 1, e = v > 0.f ? 2 : 3;
    float r[3] = {mostf(mix(a->r[c], b->r[c], k), 1e-4f), mostf(mix(a->r[e], b->r[e], k), 1e-4f), mostf(along < l->from ? l->ends[0] : l->ends[1], 1e-4f)};
    return round_off(u / r[0], v / r[1], (along - t) / r[2], r, mix(a->square, b->square, k));
}
static Box3 limb_box(const Limb *l) {
    V3 a = add(l->a, mul(l->dir, l->from)), b = add(l->a, mul(l->dir, l->to)), r = v3(l->most, l->most, l->most);
    return (Box3){sub(lower(a, b), r), add(upper(a, b), r)};
}

// ---- a grid
float mold_far(const Mold *c, V3 p) {
    V3 q = v3(fabsf(p.c[0]), p.c[1], p.c[2]);
    float off = 0.f, t[3], row[4];
    size_t i[3];
    for (int k = 0; k < 3; k++) {
        float x = (q.c[k] - c->lo.c[k]) / c->cell, y = withinf(x, 0.f, (float)(c->n[k] - 1) - 1e-3f);
        off += (x - y) * (x - y);
        i[k] = place((double)y);
        t[k] = y - (float)i[k];
    }
    size_t here = (i[2] * c->n[1] + i[1]) * c->n[0] + i[0];
    for (size_t k = 0; k < 4; k++) {
        size_t at = here + (k & 1) * c->n[0] + (k >> 1) * c->n[0] * c->n[1];
        row[k] = mix(AT(c->far, at), AT(c->far, at + 1), t[0]);
    }
    return mix(mix(row[0], row[1], t[1]), mix(row[2], row[3], t[1]), t[2]) + sqrtf(off) * c->cell;
}

// ---- a path
static V3 node_at(PathNodes nodes, int64_t i) {
    // One more at each end, as far on as the last two are apart.
    int64_t n = (int64_t)nodes.n;
    if (i < 0) return sub(mul(AT(nodes, 0).at, 2.f), AT(nodes, 1).at);
    return i >= n ? sub(mul(AT(nodes, n - 1).at, 2.f), AT(nodes, n - 2).at) : AT(nodes, i).at;
}
static V3 lean(V3 p, V3 q, V3 r, float u, float v) {
    V3 o;
    for (int k = 0; k < 3; k++) o.c[k] = ((q.c[k] - p.c[k]) / u * v + (r.c[k] - q.c[k]) / v * u) / (u + v);
    return o;
}
static Path *laid(Mem *m, PathNodes nodes, V3s over, const float ends[2]) {
    LIST(Path, One);
    One one = {0};
    SIZED(m, one, 1);
    Path *o = &AT(one, 0);
    *o = (Path){0};
    size_t n = nodes.n;
    if (n < 2) give_up("a path of one place");
    Floats far = {0}, of[5] = {{0}};
    for (size_t i = 0; i < n; i++) {
        const PathNode *a = &AT(nodes, i);
        PUSH(m, far, i ? AT(far, i - 1) + mostf(len(sub(a->at, AT(nodes, i - 1).at)), 1e-5f) : 0.f);
        for (int k = 0; k < 4; k++) PUSH(m, of[k], a->r[k]);
        PUSH(m, of[4], a->square);
    }
    for (size_t i = 0; i + 1 < n; i++) {
        int64_t w = (int64_t)i;
        V3 a = node_at(nodes, w - 1), b = node_at(nodes, w), c = node_at(nodes, w + 1), d = node_at(nodes, w + 2);
        float h = AT(far, i + 1) - AT(far, i);
        // Its slopes by how far apart its neighbours are, so that uneven steps make no loops.
        float h0 = mostf(len(sub(b, a)), 1e-5f), h2 = mostf(len(sub(d, c)), 1e-5f);
        V3 m0 = lean(a, b, c, h0, h), m1 = lean(b, c, d, h, h2);
        for (int s = 0; s < (i + 2 == n ? PATH_KNOTS + 1 : PATH_KNOTS); s++) {
            float x = (float)s / (float)PATH_KNOTS, x2 = x * x, x3 = x * x * x, t = AT(far, i) + x * h;
            PathKnot k = {0};
            for (int e = 0; e < 3; e++) k.at.c[e] = (2.f * x3 - 3.f * x2 + 1.f) * b.c[e] + (x3 - 2.f * x2 + x) * h * m0.c[e] + (3.f * x2 - 2.f * x3) * c.c[e] + (x3 - x2) * h * m1.c[e];
            for (int e = 0; e < 4; e++) k.r[e] = smooth(far, of[e], i, t);
            k.square = smooth(far, of[4], i, t);
            PUSH(m, o->knots, k);
        }
    }
    size_t last = o->knots.n - 1;
    float most_ = 0.f;
    for (size_t i = 0; i <= last; i++) {
        V3 along = unit(sub(AT(o->knots, i < last ? i + 1 : last).at, AT(o->knots, i ? i - 1 : 0).at));
        size_t k = i / PATH_KNOTS < n - 2 ? i / PATH_KNOTS : n - 2;
        V3 up = lerp(AT(over, k), AT(over, k + 1), (float)(i - k * PATH_KNOTS) / (float)PATH_KNOTS);
        up = unit(sub(up, mul(along, dot(up, along))));
        PathKnot *a = &AT(o->knots, i);
        a->along = along;
        a->over = up;
        a->out = cross(along, up);
        most_ = mostf(most_, most4(a->r));
    }
    o->ends[0] = ends[0];
    o->ends[1] = ends[1];
    o->most = mostf(mostf(most_, ends[0]), ends[1]);
    return o;
}
const Path *path_laid(Mem *m, PathNodes nodes, V3s over, const float ends[2]) { return laid(m, nodes, over, ends); }
const Path *path_new(Mem *m, PathNodes nodes, V3 over, const float ends[2]) {
    V3s all = {0};
    for (size_t i = 0; i < nodes.n; i++) PUSH(m, all, over);
    Path *p = laid(m, nodes, all, ends);
    for (size_t i = 0; i < p->knots.n; i++) if (AT(p->knots, i).out.c[0] < 0.f) AT(p->knots, i).out = mul(AT(p->knots, i).out, -1.f);
    return p;
}
/// The place along it nearest to a point: which knot, and how far to the next.
static size_t path_nearest(const Path *p, V3 at, float *t) {
    size_t best = 0, n = p->knots.n;
    float least_ = FLT_MAX;
    *t = 0.f;
    const PathKnot *k = SPAN(p->knots, 0, n);
    for (size_t i = 0; i + 1 < n; i++) {
        V3 d = sub(k[i + 1].at, k[i].at), e = sub(at, k[i].at);
        float u = withinf(dot(e, d) / mostf(dot(d, d), 1e-12f), 0.f, 1.f);
        V3 o = sub(e, mul(d, u));
        float far = dot(o, o);
        if (far < least_) { best = i; *t = u; least_ = far; }
    }
    return best;
}
float path_along(const Path *p, V3 at) {
    float t;
    size_t i = path_nearest(p, at, &t);
    return ((float)i + t) / (float)(p->knots.n - 1);
}
static float path_far(const Path *p, V3 at) {
    float t;
    size_t i = path_nearest(p, at, &t);
    const PathKnot *a = &AT(p->knots, i), *b = &AT(p->knots, i + 1);
    V3 d = sub(at, lerp(a->at, b->at, t));
    float u = dot(d, lerp(a->out, b->out, t)), v = dot(d, lerp(a->over, b->over, t));
    int c = u > 0.f ? 0 : 1, e = v > 0.f ? 2 : 3;
    bool first = i == 0 && t <= 0.f, last = i + 2 == p->knots.n && t >= 1.f;
    float r[3] = {mostf(mix(a->r[c], b->r[c], t), 1e-4f), mostf(mix(a->r[e], b->r[e], t), 1e-4f), mostf(first ? p->ends[0] : p->ends[1], 1e-4f)};
    float w = first || last ? dot(d, lerp(a->along, b->along, t)) / r[2] : 0.f;
    return round_off(u / r[0], v / r[1], w, r, mix(a->square, b->square, t));
}
static Box3 path_box(const Path *p) {
    Box3 b = {HIGH, LOW};
    for (size_t i = 0; i < p->knots.n; i++) {
        const PathKnot *k = &AT(p->knots, i);
        float r = mostf(most4(k->r), leastf(p->ends[0], p->most));
        b.lo = lower(b.lo, sub(k->at, v3(r, r, r)));
        b.hi = upper(b.hi, add(k->at, v3(r, r, r)));
    }
    return b;
}

// ---- one piece
static Box3 shape_box(const FleshShape *s) {
    Box3 b = {HIGH, LOW};
    switch (s->is) {
    case SHAPE_FORM: return grow_box(&s->form);
    case SHAPE_LIMB: return limb_box(s->limb);
    case SHAPE_PATH: return path_box(s->path);
    case SHAPE_MOLD: case SHAPE_STAND: {
        V3 lo = s->is == SHAPE_MOLD ? s->mold->lo : s->stand->lo, hi;
        for (int k = 0; k < 3; k++) hi.c[k] = lo.c[k] + (float)((s->is == SHAPE_MOLD ? s->mold->n[k] : s->stand->n[k]) - 1) * (s->is == SHAPE_MOLD ? s->mold->cell : s->stand->block);
        return (Box3){v3(-hi.c[0], lo.c[1], lo.c[2]), hi};
    }
    case SHAPE_ROLL:
        for (size_t i = 0; i < s->roll->cuts.n; i++) {
            const RollCut *c = &AT(s->roll->cuts, i);
            float r = mostf(c->ra, c->rb);
            b.lo = lower(lower(b.lo, sub(c->a, v3(r, r, r))), sub(c->b, v3(c->rb, c->rb, c->rb)));
            b.hi = upper(upper(b.hi, add(c->a, v3(r, r, r))), add(c->b, v3(c->rb, c->rb, c->rb)));
        }
        return b;
    case SHAPE_STRAND:
        for (size_t i = 0; i < s->strand->knots.n; i++) {
            const StrandKnot *k = &AT(s->strand->knots, i);
            float r = k->wide * 1.2f;
            b.lo = lower(b.lo, sub(k->at, v3(r, r, r)));
            b.hi = upper(b.hi, add(k->at, v3(r, r, r)));
        }
        return b;
    }
    return b;
}
Flesh flesh_new(FleshShape shape, FleshWhat what, BodyPart part) {
    Box3 b = shape_box(&shape);
    float m = what.is == FLESH_JOIN || what.is == FLESH_TAKE ? what.by : what.is == FLESH_HANG && shape.is == SHAPE_ROLL ? mostf(shape.roll->above, shape.roll->under) : 0.f;
    return (Flesh){shape, what, part, sub(b.lo, v3(m, m, m)), add(b.hi, v3(m, m, m))};
}
float flesh_far(const Flesh *f, V3 p) {
    switch (f->shape.is) {
    case SHAPE_FORM: return grow_far(&f->shape.form, p);
    case SHAPE_LIMB: return limb_far(f->shape.limb, p);
    case SHAPE_MOLD: return mold_far(f->shape.mold, p);
    case SHAPE_STAND: return flesh_stand_far(f->shape.stand, p);
    case SHAPE_ROLL: return roll_on(f->shape.roll, p).far;
    case SHAPE_PATH: return path_far(f->shape.path, p);
    case SHAPE_STRAND: return 1.f;
    }
    return 1.f;
}
Flesh flesh_across(Mem *m, const Flesh *f) {
    Flesh o = *f;
    FleshShape *s = &o.shape;
    switch (s->is) {
    case SHAPE_FORM:
        s->form.a = over_x(s->form.a);
        if (s->form.is == FORM_BAR) s->form.b = over_x(s->form.b);
        else for (int k = 0; k < 3; k++) s->form.turn[k] = over_x(s->form.turn[k]);
        break;
    case SHAPE_LIMB: {
        LIST(Limb, One);
        One one = {0};
        PUSH(m, one, *s->limb);
        Limb *l = &AT(one, 0);
        l->a = over_x(l->a);
        l->dir = over_x(l->dir);
        l->out = over_x(l->out);
        l->front = over_x(l->front);
        s->limb = l;
        break;
    }
    case SHAPE_MOLD: case SHAPE_STAND: break;
    case SHAPE_ROLL: {
        RollCuts cuts = {0};
        for (size_t i = 0; i < s->roll->cuts.n; i++) { RollCut c = AT(s->roll->cuts, i); c.a = over_x(c.a); c.b = over_x(c.b); PUSH(m, cuts, c); }
        s->roll = roll_new(m, cuts, s->roll->closed, s->roll->above, s->roll->under);
        break;
    }
    case SHAPE_PATH: {
        LIST(Path, One);
        One one = {0};
        PUSH(m, one, *s->path);
        Path *p = &AT(one, 0);
        p->knots = (PathKnotList){0};
        for (size_t i = 0; i < s->path->knots.n; i++) {
            PathKnot k = AT(s->path->knots, i);
            k.at = over_x(k.at); k.along = over_x(k.along); k.out = over_x(k.out); k.over = over_x(k.over);
            PUSH(m, p->knots, k);
        }
        s->path = p;
        break;
    }
    case SHAPE_STRAND: {
        LIST(FleshStrand, One);
        One one = {0};
        PUSH(m, one, (FleshStrand){{0}, s->strand->soft});
        FleshStrand *p = &AT(one, 0);
        for (size_t i = 0; i < s->strand->knots.n; i++) {
            StrandKnot k = AT(s->strand->knots, i);
            k.at = over_x(k.at); k.side = over_x(k.side); k.out = over_x(k.out);
            PUSH(m, p->knots, k);
        }
        s->strand = p;
        break;
    }
    }
    if (o.what.is == FLESH_PRESS) o.what.flipped = !o.what.flipped;
    o.lo = v3(-f->hi.c[0], f->lo.c[1], f->lo.c[2]);
    o.hi = v3(-f->lo.c[0], f->hi.c[1], f->hi.c[2]);
    return o;
}

// ---- all of them
/// Melts two distances into one over `k` metres.
static inline float melt(float a, float b, float k) {
    float h = mostf(k - fabsf(a - b), 0.f) / mostf(k, 1e-6f);
    return leastf(a, b) - h * h * k * 0.25f;
}
static float melts(const Flesh *p) {
    bool is = (p->what.is == FLESH_JOIN || p->what.is == FLESH_TAKE) && (p->shape.is == SHAPE_FORM || p->shape.is == SHAPE_LIMB || p->shape.is == SHAPE_PATH);
    return is ? p->what.by : 0.f;
}
LIST(FleshIds, FleshIdLists);
typedef struct { Mem *m; FleshField *f; Box3s felt; FleshIdLists lists; } Finding;
static void feel(void *of, size_t from, size_t to) {
    const Finding *w = of;
    const Fleshes all = w->f->pieces;
    for (size_t i = from; i < to; i++) {
        const Flesh *p = &AT(all, i);
        float own = melts(p), more = 0.f;
        // One is felt as far off as the widest melt of those that come after it by its side: cut off nearer, the skin has a step there.
        if (own > 0.f) for (size_t j = i + 1; j < all.n; j++) {
            const Flesh *q = &AT(all, j);
            float k = melts(q) - own;
            if (!(k > 0.f)) continue;
            bool by = true;
            for (int x = 0; x < 3; x++) by = by && p->lo.c[x] < q->hi.c[x] && p->hi.c[x] > q->lo.c[x];
            if (by) more = mostf(more, k);
        }
        AT(w->felt, i) = own <= 0.f ? (Box3){p->lo, p->hi} : (Box3){sub(p->lo, v3(more, more, more)), add(p->hi, v3(more, more, more))};
    }
}
static void find_near(void *of, size_t from, size_t to) {
    const Finding *w = of;
    const FleshField *f = w->f;
    float block = f->block;
    FleshIds some = {0};
    for (size_t i = from; i < to; i++) {
        size_t c[3] = {i % f->n[0], i / f->n[0] % f->n[1], i / f->n[0] / f->n[1]};
        V3 a, b;
        for (int k = 0; k < 3; k++) { a.c[k] = f->lo.c[k] + ((float)c[k] - 0.6f) * block; b.c[k] = a.c[k] + block * 2.2f; }
        some.n = 0;
        for (size_t j = 0; j < w->felt.n; j++) {
            const Box3 *p = &AT(w->felt, j);
            bool in = true;
            for (int k = 0; k < 3; k++) in = in && p->lo.c[k] < b.c[k] && p->hi.c[k] > a.c[k];
            if (!in) continue;
            const Flesh *q = &AT(f->pieces, j);
            // One that goes round the body is in few of the blocks its box has.
            if (q->shape.is == SHAPE_ROLL && !(roll_about(q->shape.roll, mul(add(a, b), 0.5f)) < 1.1f * 1.8f * block + mostf(q->shape.roll->above, 2.f * block))) continue;
            PUSH(w->m, some, (uint16_t)j);
        }
        FleshIds own = {0};
        SIZED(w->m, own, some.n);
        copy(own.p, some.p, some.n * sizeof *some.p);
        AT(w->lists, i) = own;
    }
}
FleshField flesh_field(Mem *m, Fleshes pieces, unsigned threads) {
    FleshField f = {.pieces = pieces};
    if (pieces.n > UINT16_MAX) give_up("more pieces than a body has");
    V3 lo = HIGH, hi = LOW;
    for (size_t i = 0; i < pieces.n; i++) if (flesh_solid(&AT(pieces, i))) { lo = lower(lo, AT(pieces, i).lo); hi = upper(hi, AT(pieces, i).hi); }
    float block = 0.05f * mostf((hi.c[2] - lo.c[2]) / 1.8f, 0.05f);
    f.block = block;
    f.lo = sub(lo, v3(block, block, block));
    double all = 1.;
    for (int k = 0; k < 3; k++) { f.n[k] = place((double)ceilf((hi.c[k] + block - f.lo.c[k]) / block)); all *= (double)f.n[k]; }
    if (all > 5e7) give_up("a body in too many blocks");
    size_t n = f.n[0] * f.n[1] * f.n[2];
    Finding w = {.m = m, .f = &f};
    SIZED(m, w.felt, pieces.n);
    share(pieces.n, 16, threads, feel, &w);
    SIZED(m, w.lists, n);
    share(n, 64, threads, find_near, &w);
    size_t sum = 0;
    SIZED(m, f.start, n + 1);
    for (size_t i = 0; i < n; i++) { AT(f.start, i) = sum; sum += AT(w.lists, i).n; }
    AT(f.start, n) = sum;
    SIZED(m, f.near, sum);
    for (size_t i = 0; i < n; i++) if (AT(w.lists, i).n) copy(&AT(f.near, AT(f.start, i)), AT(w.lists, i).p, AT(w.lists, i).n * sizeof(uint16_t));
    return f;
}
Box3 flesh_bounds(const FleshField *f) {
    Box3 b = {f->lo, f->lo};
    for (int k = 0; k < 3; k++) b.hi.c[k] = f->lo.c[k] + (float)f->n[k] * f->block;
    return b;
}
Box3 flesh_round(const FleshField *f, uint32_t parts) {
    Box3 b = {HIGH, LOW};
    for (size_t i = 0; i < f->pieces.n; i++) {
        const Flesh *p = &AT(f->pieces, i);
        if (!(parts & PART_BIT(p->part.is)) || !flesh_solid(p)) continue;
        b.lo = lower(b.lo, p->lo);
        b.hi = upper(b.hi, p->hi);
    }
    return b;
}
typedef struct { const uint16_t *p; size_t n; } Close;
static Close close_to(const FleshField *f, V3 p) {
    size_t c[3];
    for (int k = 0; k < 3; k++) {
        float x = floorf((p.c[k] - f->lo.c[k]) / f->block);
        // Where it is no number the Rust takes the first block.
        if (x < 0.f || x >= (float)f->n[k]) return (Close){0};
        c[k] = place((double)x);
    }
    size_t i = (c[2] * f->n[1] + c[1]) * f->n[0] + c[0], from = AT(f->start, i), n = AT(f->start, i + 1) - from;
    return (Close){n ? SPAN(f->near, from, n) : 0, n};
}
/// How far a place is from some pieces. `slits`: with those too narrow to be seen filled.
static float of_some(const FleshField *f, V3 p, Close c, bool slits) {
    float d = 1.f;
    for (size_t n = 0; n < c.n; n++) {
        const Flesh *q = &AT(f->pieces, c.p[n]);
        switch (q->what.is) {
        case FLESH_JOIN: d = melt(d, flesh_far(q, p), q->what.by); break;
        case FLESH_TAKE: d = -melt(-d, flesh_far(q, p), q->what.by); break;
        case FLESH_MARK: break;
        case FLESH_HANG: {
            if (q->shape.is != SHAPE_ROLL) break;
            const Roll *r = q->shape.roll;
            // Between two walls that face each other nothing is seen, and a slit narrower than the skin's triangles has them go through
            // each other: there it is flesh. A crease that opens stays a line.
            float wide_ = (q->part.is == PART_HEAD ? 0.5f : 1.f) * f->block;
            OnRoll on;
            if (!roll_within(r, p, d + mostf(mostf(r->above, r->under), 0.62f * wide_), &on)) break;
            float k = roll_melt(r, on.up), gap = d + on.far;
            if (slits && gap < wide_ * 1.2f && d > -0.15f * wide_ && on.far > -0.15f * wide_) {
                // Felt over some way: a jump in what it says would be a step in the skin.
                float e = 0.26f * wide_, facing = withinf((d - of_some(f, add(p, mul(on.out, e)), (Close){c.p, n}, false)) / e, 0.f, 1.f);
                k = mostf(k, 0.62f * wide_ * facing * (1.f - mostf(gap, 0.f) / (1.2f * wide_)));
            }
            d = melt(d, on.far, k);
            break;
        }
        case FLESH_PRESS:
            if (p.c[0] > q->lo.c[0] && p.c[0] < q->hi.c[0] && p.c[1] > q->lo.c[1] && p.c[1] < q->hi.c[1] && p.c[2] > q->lo.c[2] && p.c[2] < q->hi.c[2])
                d = d - q->what.press(q->what.of, q->what.flipped ? over_x(p) : p);
            break;
        case FLESH_RAISE: {
            float h = q->what.by, s = -0.f;
            if (q->shape.is == SHAPE_STRAND) { d -= h * strand_at(q->shape.strand, p); break; }
            const Form *e = &q->shape.form;
            if (q->shape.is != SHAPE_FORM || e->is != FORM_EGG) break;
            V3 v = sub(p, e->a);
            for (int k = 0; k < 3; k++) s += sq(dot(e->turn[k], v) / e->b.c[k]);
            if (!(s >= 1.f)) d = d - h * (1.f - s) * (1.f - s);
            break;
        }
        }
    }
    return d;
}
float flesh_at(const FleshField *f, V3 p) { return of_some(f, p, close_to(f, p), true); }
V3 flesh_slope(const FleshField *f, V3 p, float e) {
    V3 g;
    for (int k = 0; k < 3; k++) {
        V3 q = p, r = p;
        q.c[k] += e;
        r.c[k] -= e;
        g.c[k] = (flesh_at(f, q) - flesh_at(f, r)) / (2.f * e);
    }
    return g;
}
V3 flesh_onto(const FleshField *f, V3 p, float e, float most_, size_t steps) {
    for (size_t i = 0; i < steps; i++) {
        float d = flesh_at(f, p);
        if (fabsf(d) < e * 0.01f) break;
        V3 g = flesh_slope(f, p, e);
        float l = dot(g, g);
        if (l < 1e-3f) break;
        V3 step = mul(g, d / l);
        float far = len(step);
        p = sub(p, far > most_ ? mul(step, most_ / far) : step);
    }
    return p;
}
float flesh_crease(const FleshField *f, V3 p) {
    float d = 1.f, near = 1.f;
    Close c = close_to(f, p);
    for (size_t n = 0; n < c.n; n++) {
        const Flesh *q = &AT(f->pieces, c.p[n]);
        float far, m;
        if (q->what.is == FLESH_HANG && q->shape.is == SHAPE_ROLL) {
            const Roll *r = q->shape.roll;
            OnRoll on = roll_on(r, p);
            near = leastf(near, on.up < 0.55f ? fabsf(d - on.far) + on.up * r->above * 0.5f : fabsf(d - on.far) + r->above);
            far = on.far;
            m = roll_melt(r, on.up);
        } else if (q->what.is == FLESH_JOIN) {
            far = flesh_far(q, p);
            m = q->what.by;
        } else continue;
        // A later one over the crease hides it.
        if (far < d - m) near = 1.f;
        d = melt(d, far, m);
    }
    return near;
}
V3 flesh_from_where(const FleshField *f, V3 p) {
    float d = 1.f, best = 0.f;
    V3 out = p;
    Close c = close_to(f, p);
    for (size_t n = 0; n < c.n; n++) {
        const Flesh *q = &AT(f->pieces, c.p[n]);
        if (q->what.is == FLESH_HANG && q->shape.is == SHAPE_ROLL) {
            OnRoll on = roll_on(q->shape.roll, p);
            // Nothing at the crease, where it goes with the skin beside it, all of it at the tip.
            float k = withinf((d - on.far) / mostf(1.1f * on.r, 1e-6f), 0.f, 1.f);
            if (k > best) { best = k; out = add(p, mul(on.lift, (1.f - on.up) * k)); }
            d = leastf(d, on.far);
        } else if (flesh_solid(q)) d = leastf(d, flesh_far(q, p));
    }
    return out;
}
float flesh_from_part(const FleshField *f, V3 p, uint32_t parts) {
    float d = 1.f;
    Close c = close_to(f, p);
    for (size_t n = 0; n < c.n; n++) {
        const Flesh *q = &AT(f->pieces, c.p[n]);
        if (flesh_solid(q) && parts & PART_BIT(q->part.is)) d = leastf(d, flesh_far(q, p));
    }
    return d;
}
float flesh_from_own(const FleshField *f, V3 p, uint16_t bone) {
    float d = 1.f;
    Close c = close_to(f, p);
    for (size_t n = 0; n < c.n; n++) {
        const Flesh *q = &AT(f->pieces, c.p[n]);
        if (flesh_solid(q) && q->part.is == PART_OWN && q->part.n == bone) d = leastf(d, flesh_far(q, p));
    }
    return d;
}
