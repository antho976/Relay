// One part beside the same one before: which it is, whether it went, was turned or stretched, where its surface is another, and what colour it has now.
// Two versions seldom have the same triangles, so all is measured on the surface: from places on the one to the nearest place of the other.
#include "since/in.h"
#include "review/cut.h"

static uint32_t bits(float x) { uint32_t b; x += 0.f; memcpy(&b, &x, 4); return b; }
static uint64_t mixed(uint64_t h, uint32_t x) { h = (h ^ x) * 0x9e3779b97f4a7c15u; return h ^ h >> 29; }
static uint64_t of_point(V3 p) { return mixed(mixed(mixed(77, bits(p.c[0])), bits(p.c[1])), bits(p.c[2])); }
/// An edge's faces met so far: a table by what its two ends are.
typedef struct { uint64_t key; V3 way; bool one; } Edge2;
/// How much a surface bends: over all its edges their length times the angle there. A sphere has the same of a hundred triangles as of ten thousand, a carved one more.
static double bends(Mem *m, const Tri3s *t) {
    size_t many = 16;
    while (many < t->n * 4) many *= 2;
    Edge2 *all = mem_grow(m, NULL, &(size_t){0}, many, sizeof *all);
    double sum = 0.;
    for (size_t i = 0; i < many; i++) all[i] = (Edge2){0};
    for (size_t i = 0; i < t->n; i++) {
        const Tri3 *q = &t->p[i];
        const V3 way = unit(cross(sub(q->p[1], q->p[0]), sub(q->p[2], q->p[0])));
        if (!(dot(way, way) > 0.5f)) continue;
        for (int k = 0; k < 3; k++) {
            const V3 a = q->p[k], b = q->p[(k + 1) % 3];
            const uint64_t x = of_point(a), y = of_point(b), key = (x < y ? x * 31 + y : y * 31 + x) | 1;
            size_t at = (size_t)(key * 0x9e3779b97f4a7c15u >> 20) & (many - 1);
            while (all[at].key && all[at].key != key) at = (at + 1) & (many - 1);
            Edge2 *e = &all[at];
            if (e->one) { sum += (double)(len(sub(b, a)) * acosf(withinf(dot(e->way, way), -1.f, 1.f))); e->one = false; continue; }
            e->key = key; e->way = way; e->one = true;
        }
    }
    return sum;
}
typedef struct { const BodyOf *b; SincePart *p; } Parting;
static void part_some(void *of, size_t from, size_t to) {
    const Parting *w = of;
    for (size_t i = from; i < to; i++) {
        SincePart *p = &w->p[i];
        double all = 0., mid[3] = {0.};
        p->form = 1;
        for (size_t k = 0; k < p->tris.n; k++) {
            const Tri3 *q = &p->tris.p[k];
            const double a = (double)len(cross(sub(q->p[1], q->p[0]), sub(q->p[2], q->p[0]))) / 2.;
            for (int c = 0; c < 3; c++) { mid[c] += a * ((double)q->p[0].c[c] + (double)q->p[1].c[c] + (double)q->p[2].c[c]) / 3.; for (int j = 0; j < 3; j++) p->form = mixed(p->form, bits(q->p[c].c[j])); }
            all += a;
        }
        p->box = measure_box(w->b->mesh, &p->is->tris);
        for (int c = 0; c < 3; c++) p->mid.c[c] = all > 0. ? (float)(mid[c] / all) : (p->box.lo.c[c] + p->box.hi.c[c]) / 2.f;
        p->area = (float)all;
        Mem own;
        mem_open(&own);
        p->bend = all > 0. ? (float)(bends(&own, &p->tris) / sqrt(all)) : 0.f;
        mem_close(&own);
    }
}
SinceParts since_parts(Mem *m, const BodyOf *b, unsigned threads) {
    SinceParts o = {0};
    for (size_t i = 0; i < b->parts.n; i++) {
        const BodyPiece *p = &b->parts.p[i];
        if (!p->tris.n) continue;
        PUSH(m, o, ((SincePart){.is = p, .tris = measure_tris(m, b->mesh, &p->tris)}));
    }
    share(o.n, 1, threads, part_some, &(Parting){b, o.p});
    return o;
}
static float longest(const Box3 *b) { return mostf(mostf(b->hi.c[0] - b->lo.c[0], b->hi.c[1] - b->lo.c[1]), b->hi.c[2] - b->lo.c[2]); }
/// Whether two names are of one word, but for the side and the number: `leg_r#2`, `leg`.
static bool akin(const char *a, const char *b) {
    size_t n[2];
    const char *const of[2] = {a, b};
    for (int k = 0; k < 2; k++) { n[k] = strcspn(of[k], "#"); if (n[k] > 2 && of[k][n[k] - 2] == '_' && (of[k][n[k] - 1] == 'l' || of[k][n[k] - 1] == 'r')) n[k] -= 2; }
    return n[0] == n[1] && !memcmp(a, b, n[0]);
}
/// Names count parts (`leg#2`), and one more before them moves the numbers: so first those that are alike in form, whatever they are called.
SincePairs since_paired(Mem *m, const SinceParts *a, const SinceParts *b) {
    SincePairs o = {0};
    Ids to = {0};
    Flags had = {0};
    SIZED(m, to, a->n);
    SIZED(m, had, b->n);
    FILL(to, UINT32_MAX);
    FILL(had, 0);
    for (int turn = 0; turn < 3; turn++) for (size_t i = 0; i < a->n; i++) {
        const SincePart *p = &a->p[i];
        for (size_t k = 0; k < b->n && to.p[i] == UINT32_MAX; k++) {
            const SincePart *q = &b->p[k];
            if (had.p[k]) continue;
            const bool named = turn != 1 && !strcmp(p->is->name, q->is->name), form = turn < 2 && p->form == q->form && p->tris.n == q->tris.n;
            if (turn == 0 ? !(named && form) : turn == 1 ? !form : !named) continue;
            to.p[i] = (uint32_t)k;
            had.p[k] = 1;
        }
    }
    // What is left has another name and another form: the same if it is about where the other was and about as large, sooner of the same stuff or made by the same word.
    for (size_t i = 0; i < a->n; i++) {
        const SincePart *p = &a->p[i];
        float best = 0.35f;
        size_t at = b->n;
        if (to.p[i] != UINT32_MAX) continue;
        for (size_t k = 0; k < b->n; k++) {
            const SincePart *q = &b->p[k];
            if (had.p[k]) continue;
            const float size = mostf(mostf(longest(&p->box), longest(&q->box)), 1e-6f), by = (len(sub(p->mid, q->mid)) + len(sub(sub(p->box.hi, p->box.lo), sub(q->box.hi, q->box.lo)))) / size + (strcmp(p->is->mat, q->is->mat) ? 0.12f : 0.f) + (akin(p->is->name, q->is->name) ? 0.f : 0.08f);
            if (by < best) { best = by; at = k; }
        }
        if (at < b->n) { to.p[i] = (uint32_t)at; had.p[at] = 1; }
    }
    for (size_t i = 0; i < a->n; i++) if (to.p[i] != UINT32_MAX) PUSH(m, o, ((SincePair){(uint32_t)i, to.p[i]}));
    return o;
}

// ---- where it went
static V3 by_rows(const float r[3][3], V3 p) { V3 o; for (int k = 0; k < 3; k++) o.c[k] = r[k][0] * p.c[0] + r[k][1] * p.c[1] + r[k][2] * p.c[2]; return o; }
static V3 by_columns(const float r[3][3], V3 p) { V3 o; for (int k = 0; k < 3; k++) o.c[k] = r[0][k] * p.c[0] + r[1][k] * p.c[1] + r[2][k] * p.c[2]; return o; }
V3 since_moved(const SinceMove *x, V3 p) { return add(x->to, mul(by_rows(x->turn, sub(p, x->from)), x->size)); }
V3 since_unmoved(const SinceMove *x, V3 p) { return add(x->from, mul(by_columns(x->turn, sub(p, x->to)), 1.f / x->size)); }
static const SinceMove STAYS = {{{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}}, 1.f, {{0.f}}, {{0.f}}, 0.f, {{0.f, 0.f, 1.f}}};
/// The move that takes one set of places to the other as well as one can (Horn): the turn is the longest way of a table of four by four.
static SinceMove fitted(const V3 *p, const V3 *q, size_t n, bool sizes) {
    SinceMove o = STAYS;
    double a[3] = {0.}, b[3] = {0.}, s[3][3] = {{0.}}, pp = 0., qq = 0.;
    if (!n) return o;
    for (size_t i = 0; i < n; i++) for (int k = 0; k < 3; k++) { a[k] += (double)p[i].c[k] / (double)n; b[k] += (double)q[i].c[k] / (double)n; }
    for (size_t i = 0; i < n; i++) for (int j = 0; j < 3; j++) {
        const double x = (double)p[i].c[j] - a[j];
        pp += x * x;
        qq += ((double)q[i].c[j] - b[j]) * ((double)q[i].c[j] - b[j]);
        for (int k = 0; k < 3; k++) s[j][k] += x * ((double)q[i].c[k] - b[k]);
    }
    double t[4][4] = {{s[0][0] + s[1][1] + s[2][2], s[1][2] - s[2][1], s[2][0] - s[0][2], s[0][1] - s[1][0]}, {0., s[0][0] - s[1][1] - s[2][2], s[0][1] + s[1][0], s[2][0] + s[0][2]},
        {0., 0., s[1][1] - s[0][0] - s[2][2], s[1][2] + s[2][1]}, {0., 0., 0., s[2][2] - s[0][0] - s[1][1]}};
    double v[4][4] = {{1., 0., 0., 0.}, {0., 1., 0., 0.}, {0., 0., 1., 0.}, {0., 0., 0., 1.}};
    for (int j = 0; j < 4; j++) for (int k = 0; k < j; k++) t[j][k] = t[k][j];
    for (int round_ = 0; round_ < 24; round_++) for (int i = 0; i < 3; i++) for (int j = i + 1; j < 4; j++) {
        if (fabs(t[i][j]) < 1e-300) continue;
        const double th = (t[j][j] - t[i][i]) / (2. * t[i][j]), ta = (th < 0. ? -1. : 1.) / (fabs(th) + sqrt(th * th + 1.)), c = 1. / sqrt(ta * ta + 1.), d = ta * c;
        for (int k = 0; k < 4; k++) { const double x = t[k][i], y = t[k][j]; t[k][i] = c * x - d * y; t[k][j] = d * x + c * y; }
        for (int k = 0; k < 4; k++) { const double x = t[i][k], y = t[j][k]; t[i][k] = c * x - d * y; t[j][k] = d * x + c * y; }
        for (int k = 0; k < 4; k++) { const double x = v[k][i], y = v[k][j]; v[k][i] = c * x - d * y; v[k][j] = d * x + c * y; }
    }
    int top = 0;
    for (int k = 1; k < 4; k++) if (t[k][k] > t[top][top]) top = k;
    const double sign = v[0][top] < 0. ? -1. : 1., w = v[0][top] * sign, x = v[1][top] * sign, y = v[2][top] * sign, z = v[3][top] * sign;
    for (int k = 0; k < 3; k++) { o.from.c[k] = (float)a[k]; o.to.c[k] = (float)b[k]; }
    // What lies in a line or in one point has no turn of its own to be found.
    const double sure = t[top][top];
    double next_ = -1e300;
    for (int k = 0; k < 4; k++) if (k != top) next_ = most(next_, t[k][k]);
    if (!isfinite(sure) || !(sure - next_ > 1e-6 * most(sqrt(pp * qq), 1e-300))) return o;
    const double r[3][3] = {{1. - 2. * (y * y + z * z), 2. * (x * y - w * z), 2. * (x * z + w * y)}, {2. * (x * y + w * z), 1. - 2. * (x * x + z * z), 2. * (y * z - w * x)}, {2. * (x * z - w * y), 2. * (y * z + w * x), 1. - 2. * (x * x + y * y)}};
    for (int j = 0; j < 3; j++) for (int k = 0; k < 3; k++) o.turn[j][k] = (float)r[j][k];
    const double half = sqrt(x * x + y * y + z * z);
    o.degrees = (float)(2. * atan2(half, w) * 57.29577951308232);
    if (half > 1e-9) o.axis = v3((float)(x / half), (float)(y / half), (float)(z / half));
    if (sizes && pp > 0. && qq > 0.) o.size = (float)sqrt(qq / pp);
    return o;
}

/// From places on one surface, taken where the change would have them, to the other's.
typedef struct { const Bvh *to; const V3 *at; size_t n; float *d; V3 *on; uint32_t *tri; } Reach;
static void reach_some(void *of, size_t from, size_t to) {
    const Reach *r = of;
    for (size_t i = from; i < to; i++) {
        Near n;
        const bool is = bvh_nearest(r->to, r->at[i], FLT_MAX, &n);
        r->d[i] = is ? n.d : FLT_MAX;
        r->on[i] = is ? n.at : r->at[i];
        r->tri[i] = is ? n.tri : 0;
    }
}
typedef struct { Floats d; V3s on; Ids tri; } Nearby;
static Nearby reached(Mem *m, const Bvh *to, const V3s *at, unsigned threads) {
    Nearby o = {0};
    SIZED(m, o.d, at->n);
    SIZED(m, o.on, at->n);
    SIZED(m, o.tri, at->n);
    share(at->n, 64, threads, reach_some, &(Reach){to, at->p, at->n, o.d.p, o.on.p, o.tri.p});
    return o;
}
/// The ways a part may have changed as a whole: not at all, gone and turned, or stretched from its old box to its new one.
typedef struct { SinceMove move; bool sized; Box3 a, b; } Whole;
static V3 onward(const Whole *w, V3 p) {
    if (!w->sized) return since_moved(&w->move, p);
    for (int k = 0; k < 3; k++) { const float s = w->a.hi.c[k] - w->a.lo.c[k]; p.c[k] = w->b.lo.c[k] + (s > 1e-9f ? (p.c[k] - w->a.lo.c[k]) / s * (w->b.hi.c[k] - w->b.lo.c[k]) : (w->b.hi.c[k] - w->b.lo.c[k]) / 2.f); }
    return p;
}
static V3 backward(const Whole *w, V3 p) {
    if (!w->sized) return since_unmoved(&w->move, p);
    for (int k = 0; k < 3; k++) { const float s = w->b.hi.c[k] - w->b.lo.c[k]; p.c[k] = w->a.lo.c[k] + (s > 1e-9f ? (p.c[k] - w->b.lo.c[k]) / s * (w->a.hi.c[k] - w->a.lo.c[k]) : (w->a.hi.c[k] - w->a.lo.c[k]) / 2.f); }
    return p;
}
typedef struct { const Bvh *a, *b; const BodySpots *of_a, *of_b, *corners[2]; unsigned threads; } Sides;
typedef struct { float most, share, out; int torn; V3 at; } Apart;
/// How far the two surfaces are apart both ways once `w` is taken out.
static Apart apart(Mem *m, const Sides *s, const Whole *w, float least_) {
    Apart o = {0};
    size_t off = 0, all = 0;
    for (int way = 0; way < 2; way++) {
        const BodySpots *of = way ? s->of_b : s->of_a, *more = s->corners[way];
        V3s at = {0};
        for (size_t i = 0; i < of->n + more->n; i++) { const V3 p = (i < of->n ? &of->p[i] : &more->p[i - of->n])->at; PUSH(m, at, way ? backward(w, p) : onward(w, p)); }
        const Nearby r = reached(m, way ? s->a : s->b, &at, s->threads);
        for (size_t i = 0; i < at.n; i++) {
            const float d = r.d.p[i];
            if (i < of->n) { all++; off += d > least_; }
            if (!(d > o.most) || d == FLT_MAX) continue;
            const BodySpot *p = i < of->n ? &of->p[i] : &more->p[i - of->n];
            // Told on the body as it is now. Straight out of the surface or into it, it moved there; else there is nothing opposite: a hole, a piece gone, or new.
            const float straight = dot(sub(at.p[i], r.on.p[i]), p->way) / mostf(d, 1e-12f);
            o.most = d;
            o.at = way ? p->at : r.on.p[i];
            o.out = (way ? straight : -straight) > 0.f ? 1.f : -1.f;
            o.torn = fabsf(straight) > 0.8f ? 0 : way ? 1 : -1;
        }
    }
    o.share = all ? (float)off / (float)all : 0.f;
    return o;
}
/// No more than so many of a part's corners: what is small and sharp lies there, and no even spread of places finds it.
static BodySpots corners(Mem *m, const SincePart *p, size_t most_) {
    BodySpots o = {0};
    const size_t n = p->tris.n * 3, step = n / most_ + 1;
    for (size_t i = 0; i < n; i += step) { const Tri3 *t = &p->tris.p[i / 3]; PUSH(m, o, ((BodySpot){t->p[i % 3], unit(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0]))), (uint32_t)(i / 3)})); }
    return o;
}
/// The three ways a surface lies along, the longest first: of a table of three by three.
static void ways_of(const BodySpots *l, V3 mid, V3 out[3]) {
    double t[3][3] = {{0.}}, v[3][3] = {{1., 0., 0.}, {0., 1., 0.}, {0., 0., 1.}};
    for (size_t i = 0; i < l->n; i++) { const V3 d = sub(l->p[i].at, mid); for (int j = 0; j < 3; j++) for (int k = 0; k < 3; k++) t[j][k] += (double)d.c[j] * (double)d.c[k]; }
    for (int round_ = 0; round_ < 24; round_++) for (int i = 0; i < 2; i++) for (int j = i + 1; j < 3; j++) {
        if (fabs(t[i][j]) < 1e-300) continue;
        const double th = (t[j][j] - t[i][i]) / (2. * t[i][j]), ta = (th < 0. ? -1. : 1.) / (fabs(th) + sqrt(th * th + 1.)), c = 1. / sqrt(ta * ta + 1.), d = ta * c;
        for (int k = 0; k < 3; k++) { const double x = t[k][i], y = t[k][j]; t[k][i] = c * x - d * y; t[k][j] = d * x + c * y; }
        for (int k = 0; k < 3; k++) { const double x = t[i][k], y = t[j][k]; t[i][k] = c * x - d * y; t[j][k] = d * x + c * y; }
        for (int k = 0; k < 3; k++) { const double x = v[k][i], y = v[k][j]; v[k][i] = c * x - d * y; v[k][j] = d * x + c * y; }
    }
    int by[3] = {0, 1, 2};
    for (int i = 0; i < 2; i++) for (int j = i + 1; j < 3; j++) if (t[by[j]][by[j]] > t[by[i]][by[i]]) { const int x = by[i]; by[i] = by[j]; by[j] = x; }
    for (int i = 0; i < 2; i++) out[i] = v3((float)v[0][by[i]], (float)v[1][by[i]], (float)v[2][by[i]]);
    out[2] = cross(out[0], out[1]);
}
/// The long ways of one on those of the other; `which` of the four that do not mirror it.
static SinceMove laid(const BodySpots *a, const BodySpots *b, V3 ma, V3 mb, int which) {
    V3 x[3], y[3], p[4], q[4];
    ways_of(a, ma, x);
    ways_of(b, mb, y);
    const float s0 = which & 1 ? -1.f : 1.f, s1 = which & 2 ? -1.f : 1.f, sign[3] = {s0, s1, s0 * s1};
    p[3] = ma;
    q[3] = mb;
    for (int i = 0; i < 3; i++) { p[i] = add(ma, x[i]); q[i] = add(mb, mul(y[i], sign[i])); }
    // Of middles and ways: three points and where they meet say the turn.
    SinceMove o = fitted(p, q, 4, false);
    return o;
}
/// How far places are from the other surface on average, once moved.
static float off_by(Mem *m, const Sides *s, const V3s *from, const SinceMove *by, Nearby *out) {
    V3s at = {0};
    double sum = 0.;
    for (size_t i = 0; i < from->n; i++) PUSH(m, at, since_moved(by, from->p[i]));
    const Nearby r = reached(m, s->b, &at, s->threads);
    for (size_t i = 0; i < at.n; i++) sum += (double)r.d.p[i] / (double)at.n;
    if (out) *out = r;
    return isfinite(sum) ? (float)sum : FLT_MAX;
}
static SinceMove found(Mem *m, const SincePart *a, const SincePart *b, const Sides *s) {
    V3s p = {0}, q = {0};
    const size_t n = a->tris.n * 3;
    // The same triangles elsewhere: each corner knows where it went.
    if (a->tris.n == b->tris.n) {
        for (size_t i = 0, step = n / 4000 + 1; i < n; i += step) { PUSH(m, p, a->tris.p[i / 3].p[i % 3]); PUSH(m, q, b->tris.p[i / 3].p[i % 3]); }
        const SinceMove o = fitted(p.p, q.p, p.n, true);
        float far = 0.f;
        for (size_t i = 0; i < p.n; i++) far = mostf(far, len(sub(since_moved(&o, p.p[i]), q.p[i])));
        if (far < 1e-3f * mostf(longest(&b->box), 1e-9f)) return o;
    }
    // Else step by step: each place goes with the nearest one of the other surface, begun from where they are, from both middles on each other, and from
    // their long ways on each other, which lie on one another four ways. The first three of those that begin nearest go on.
    enum { STARTS = 6, STEPS = 14 };
    V3s from = {0};
    SinceMove start[STARTS] = {STAYS, STAYS, STAYS, STAYS, STAYS, STAYS};
    float begun[STARTS];
    for (size_t i = 0, step = s->of_a->n / 400 + 1; i < s->of_a->n; i += step) PUSH(m, from, s->of_a->p[i].at);
    for (int k = 0; k < 3; k++) { start[1].from.c[k] = (a->box.lo.c[k] + a->box.hi.c[k]) / 2.f; start[1].to.c[k] = (b->box.lo.c[k] + b->box.hi.c[k]) / 2.f; }
    for (int i = 0; i < 4; i++) start[i + 2] = laid(s->of_a, s->of_b, a->mid, b->mid, i);
    for (int i = 0; i < STARTS; i++) begun[i] = off_by(m, s, &from, &start[i], NULL);
    // What is as near as that is as near: of a thing that is the same turned round, the way that turns it least is taken.
    const float same = 0.004f * len(sub(b->box.hi, b->box.lo));
    SinceMove best = STAYS;
    float best_is = FLT_MAX;
    for (int go = 0; go < 3; go++) {
        int top = -1;
        for (int i = 0; i < STARTS; i++) if (begun[i] < FLT_MAX && (top < 0 || begun[i] < begun[top] - same || (begun[i] < begun[top] + same && start[i].degrees < start[top].degrees - 1.f))) top = i;
        if (top < 0) break;
        SinceMove o = start[top], mine = o;
        float least_ = FLT_MAX;
        begun[top] = FLT_MAX;
        for (int step = 0; step < STEPS; step++) {
            Nearby r;
            const float is = off_by(m, s, &from, &o, &r);
            const bool nearer = is < 0.98f * least_;
            if (is < least_) { least_ = is; mine = o; }
            if (!nearer && step > 3) break;
            V3s x = {0}, y = {0};
            // What is far off is what changed, not what moved.
            for (size_t i = 0; i < from.n; i++) if (r.d.p[i] <= 2.5f * is + 1e-9f) { PUSH(m, x, from.p[i]); PUSH(m, y, r.on.p[i]); }
            if (x.n < 6) break;
            o = fitted(x.p, y.p, x.n, false);
        }
        if (least_ < best_is - same || (least_ < best_is + same && mine.degrees < best.degrees - 1.f)) { best_is = least_; best = mine; }
    }
    return best;
}
SinceForm since_form(const SincePart *a, const SincePart *b, float least_, size_t spots, unsigned threads) {
    SinceForm o = {.move = STAYS};
    if (a->form == b->form && a->tris.n == b->tris.n) { o.same = true; return o; }
    Mem own;
    mem_open(&own);
    const Bvh ta = bvh_new(&own, a->tris, threads), tb = bvh_new(&own, b->tris, threads);
    const BodySpots sa = review_sprinkle(&own, a->tris.p, a->tris.n, spots), sb = review_sprinkle(&own, b->tris.p, b->tris.n, spots);
    const BodySpots ca = corners(&own, a, spots), cb = corners(&own, b, spots);
    const Sides s = {&ta, &tb, &sa, &sb, {&ca, &cb}, threads};
    const Whole none = {.move = STAYS}, stretched = {.move = STAYS, .sized = true, .a = a->box, .b = b->box};
    Apart is = apart(&own, &s, &none, least_);
    if (is.most <= least_) o.same = true;
    else {
        const Whole moved = {.move = found(&own, a, b, &s)};
        const Apart x = apart(&own, &s, &moved, least_), y = apart(&own, &s, &stretched, least_);
        const float enough = mostf(least_, 0.2f * is.most);
        // Both explain it: the one that leaves less.
        if (y.most <= enough && y.most < 0.5f * x.most) { o.sized = true; is = y; }
        else if (x.most <= enough || (x.most < 0.6f * is.most && x.share < 0.6f * is.share && x.most <= y.most)) { o.moved = true; o.move = moved.move; is = x; }
        else if (y.most <= enough || (y.most < 0.5f * is.most && y.share < 0.5f * is.share)) { o.sized = true; is = y; }
        if (is.most > least_) { o.most = is.most; o.share = is.share; o.out = is.out; o.torn = is.torn; o.at = is.at; }
    }
    mem_close(&own);
    return o;
}

// ---- what it looks like
typedef struct { const BodyOf *b; const V2s *uv; const Rgbas *color; const Ids *slot; const Linear *line; } Skin;
static const Data *layer(const Mesh *s, const char *name, uint32_t kind) { const Layer *l = mesh_layer(s, name); return l && l->data.kind == kind && l->by == (kind == OF_U32 ? (uint32_t)BY_FACE : (uint32_t)BY_CORNER) ? &l->data : NULL; }
static Skin skin_of(const BodyOf *b, const Linear *line) {
    const Data *uv = layer(b->mesh, "uv", OF_V2), *c = layer(b->mesh, "color", OF_RGBA8), *s = layer(b->mesh, "mat", OF_U32);
    return (Skin){b, uv ? &uv->v2 : NULL, c ? &c->rgba : NULL, s ? &s->u32 : NULL, line};
}
static uint8_t byte(float x) { return (uint8_t)place((double)(withinf(x, 0.f, 1.f) * 255.f + 0.5f)); }
static SinceSpot read_at(const Skin *k, uint32_t t, V3 p) {
    SinceSpot o = {.at = p};
    const Tri3 q = review_tri(k->b->mesh, t);
    const V3 c = see_weights(p, q.p[0], q.p[1], q.p[2]);
    const size_t slot = k->slot && t < k->slot->n ? k->slot->p[t] : 0;
    if (slot >= k->b->looks.n) return o;
    const Material *a = &k->b->looks.p[slot];
    V2 uv = {{0.f, 0.f}};
    if (k->uv) for (size_t j = 0; j < 3; j++) for (int x = 0; x < 2; x++) uv.c[x] += AT(*k->uv, (size_t)t * 3 + j).c[x] * c.c[j];
    V3 tint = v3(1.f, 0.f, 0.f);
    if (k->color) { tint = v3(0.f, 0.f, 0.f); for (size_t j = 0; j < 3; j++) for (int x = 0; x < 3; x++) tint.c[x] += (float)AT(*k->color, (size_t)t * 3 + j).c[x] * c.c[j] / 255.f; }
    // As the picture of it has it (review/see.c).
    if (a->tint && ((k->b->painted && !a->dyed) || !k->color)) tint = v3(1.f, 1.f, 1.f);
    else if (!(a->tint || a->wear.is || a->dirt.is)) tint = v3(0.f, 0.f, 0.f);
    Read r;
    material_read(a, k->line, uv, tint, a->ior, 0.f, FLT_MAX, &r);
    Rgba px = {{0, 0, 0, 255}};
    for (int j = 0; j < 3; j++) px.c[j] = byte(material_to_srgb(withinf(r.surface.color.c[j] + r.emit.c[j], 0.f, 1.f)));
    o.px = px;
    o.rough = sqrtf(r.surface.alpha);
    o.metal = r.surface.metal;
    o.lean = r.bumped ? 57.29578f * acosf(withinf(r.bump.c[2], -1.f, 1.f)) : 0.f;
    o.is = isfinite(o.rough) && isfinite(o.lean);
    return o;
}
SinceLook since_skin(const BodyOf *x, const SincePart *a, const BodyOf *y, const SincePart *b, const SinceForm *f, size_t spots, float side, unsigned threads) {
    SinceLook o = {0};
    Mem own;
    Linear line;
    material_linear(&line);
    mem_open(&own);
    const Skin was = skin_of(x, &line), now = skin_of(y, &line);
    const BodySpots at = review_sprinkle(&own, b->tris.p, b->tris.n, spots);
    const Whole w = {.move = f->move, .sized = f->sized, .a = a->box, .b = b->box};
    V3s back = {0};
    for (size_t i = 0; i < at.n; i++) PUSH(&own, back, backward(&w, at.p[i].at));
    // Where not one corner is elsewhere the same place of the same triangle, however many lie on each other there.
    const bool alike = a->form == b->form && a->tris.n == b->tris.n;
    Nearby r = {0};
    if (!alike) { const Bvh tree = bvh_new(&own, a->tris, threads); r = reached(&own, &tree, &back, threads); }
    SinceSpots s[2] = {{0}, {0}};
    Floats d = {0};
    double all = 0., lab[2][3] = {{0.}}, more[2][3] = {{0.}}, wide_[2] = {0.}, sum = 0.;
    for (size_t i = 0; i < at.n; i++) {
        const SinceSpot p = read_at(&was, AT(a->is->tris, alike ? at.p[i].tri : r.tri.p[i]), alike ? at.p[i].at : r.on.p[i]), q = read_at(&now, AT(b->is->tris, at.p[i].tri), at.p[i].at);
        if (!p.is || !q.is) continue;
        PUSH(&own, s[0], p);
        PUSH(&own, s[1], q);
        all += 1.;
    }
    for (int k = 0; k < 2; k++) {
        Rgbas px = {0};
        V3s is = {0};
        for (size_t i = 0; i < s[k].n; i++) PUSH(&own, px, s[k].p[i].px);
        SIZED(&own, is, px.n);
        subject_labs(px.p, px.n, threads, is.p);
        for (size_t i = 0; i < is.n; i++) AT(s[k], i).lab = is.p[i];
    }
    for (size_t i = 0; i < s[0].n; i++) {
        const SinceSpot p = s[0].p[i], q = s[1].p[i];
        PUSH(&own, d, len(sub(p.lab, q.lab)));
        for (int k = 0; k < 2; k++) { const SinceSpot *e = k ? &q : &p; for (int c = 0; c < 3; c++) lab[k][c] += (double)e->lab.c[c]; more[k][0] += (double)e->rough; more[k][1] += (double)e->metal; more[k][2] += (double)e->lean; }
    }
    if (all > 0.) {
        o.is = true;
        for (int k = 0; k < 2; k++) {
            for (int c = 0; c < 3; c++) o.lab[k].c[c] = (float)(lab[k][c] / all);
            o.rough[k] = (float)(more[k][0] / all);
            o.metal[k] = (float)(more[k][1] / all);
            o.lean[k] = (float)(more[k][2] / all);
            for (size_t i = 0; i < s[k].n; i++) wide_[k] += (double)len(sub(s[k].p[i].lab, o.lab[k])) / all;
            o.even[k] = (float)wide_[k];
        }
        size_t off = 0, top = 0;
        for (size_t i = 0; i < d.n; i++) { sum += (double)d.p[i] / all; off += d.p[i] > 0.05f; }
        o.apart = (float)sum;
        o.share = (float)((double)off / all);
        // The middle of where most of it lies together.
        float best = -1.f;
        const float round_ = mostf(0.08f * side, 1e-9f);
        for (size_t i = 0; i < d.n; i += d.n / 700 + 1) {
            float near = 0.f;
            for (size_t k = 0; k < d.n; k++) near += len(sub(s[1].p[k].at, s[1].p[i].at)) < round_ ? d.p[k] : 0.f;
            if (near > best) { best = near; top = i; }
        }
        double n = 0.;
        V3 there[2] = {{{0.f}}, {{0.f}}};
        for (size_t k = 0; k < d.n; k++) if (len(sub(s[1].p[k].at, s[1].p[top].at)) < round_ && d.p[k] > 0.05f) { there[0] = add(there[0], s[0].p[k].lab); there[1] = add(there[1], s[1].p[k].lab); n += 1.; }
        o.at = s[1].p[top].at;
        o.was = n > 0. ? mul(there[0], (float)(1. / n)) : s[0].p[top].lab;
        o.now = n > 0. ? mul(there[1], (float)(1. / n)) : s[1].p[top].lab;
    }
    mem_close(&own);
    return o;
}
