// See find.h.
#include "photo/find.h"
#include "photo/within.h"
#include "review/apart.h"
#include "base/eight.h"

static float sq(float x) { return x * x; }
// ---- outlines
PhotoEdge photo_edge(Mem *m, const Flags *on, size_t w, size_t h, unsigned threads) {
    PhotoEdge e = {.w = w, .h = h};
    if (!w || !h) return e;
    Mem own;
    Flags not = {0};
    Floats in, out;
    Ids at;
    mem_open(&own);
    SIZED(&own, not, w * h);
    SIZED(m, e.on, w * h);
    SIZED(m, e.off, w * h);
    for (size_t i = 0; i < w * h; i++) { e.on.p[i] = AT(*on, i) != 0; not.p[i] = !e.on.p[i]; }
    subject_far(&own, e.on.p, w, h, threads, &out, &at);
    subject_far(&own, not.p, w, h, threads, &in, &at);
    // Half a pixel less, so that it is nothing on the line between two.
    const float far = (float)(w + h);
    for (size_t i = 0; i < w * h; i++) e.off.p[i] = e.on.p[i] ? 0.5f - leastf(in.p[i], far) : leastf(out.p[i], far) - 0.5f;
    for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
        const size_t i = y * w + x;
        if (e.on.p[i] && ((x && !e.on.p[i - 1]) || (x + 1 < w && !e.on.p[i + 1]) || (y && !e.on.p[i - w]) || (y + 1 < h && !e.on.p[i + w]))) PUSH(m, e.line, (uint32_t)i);
    }
    SIZED(m, e.way, e.line.n);
    for (size_t i = 0; i < e.line.n; i++) e.way.p[i] = photo_way(&e, (V2){{(float)(e.line.p[i] % w) + 0.5f, (float)(e.line.p[i] / w) + 0.5f}});
    mem_close(&own);
    return e;
}
float photo_off(const PhotoEdge *e, V2 at) {
    if (!e->w || !e->h) return 0.f;
    const float x = withinf(at.c[0] - 0.5f, 0.f, (float)e->w - 1.f), y = withinf(at.c[1] - 0.5f, 0.f, (float)e->h - 1.f);
    const size_t x0 = place((double)x), y0 = place((double)y), x1 = x0 + 1 < e->w ? x0 + 1 : x0, y1 = y0 + 1 < e->h ? y0 + 1 : y0;
    const float fx = x - (float)x0, fy = y - (float)y0, a = AT(e->off, y0 * e->w + x0), b = AT(e->off, y0 * e->w + x1), c = AT(e->off, y1 * e->w + x0), d = AT(e->off, y1 * e->w + x1);
    return (a * (1.f - fx) + b * fx) * (1.f - fy) + (c * (1.f - fx) + d * fx) * fy;
}
V2 photo_way(const PhotoEdge *e, V2 at) {
    const float x = at.c[0], y = at.c[1], k = 1.5f;
    const float dx = photo_off(e, (V2){{x + k, y}}) - photo_off(e, (V2){{x - k, y}}), dy = photo_off(e, (V2){{x, y + k}}) - photo_off(e, (V2){{x, y - k}}), l = sqrtf(dx * dx + dy * dy);
    return l > 1e-6f ? (V2){{dx / l, dy / l}} : (V2){{0.f, 0.f}};
}
V2 photo_at(const Eye *e, V3 p, size_t w, size_t h) { float q[2]; eye_see(e, p, q); return (V2){{q[0] * (float)w, q[1] * (float)h}}; }
PhotoRim photo_rim_of(Mem *m, SeeSeen seen, const SeeCam *cam, unsigned threads) {
    (void)threads;
    PhotoRim r = {.seen = seen};
    const size_t w = seen.w, h = seen.h;
    const Eye *e = &cam->eye;
    SIZED(m, r.on, w * h);
    const uint32_t *tri = SPAN(r.seen.tri, 0, w * h);
    for (size_t i = 0; i < w * h; i++) r.on.p[i] = tri[i] != SEE_NONE;
    if (!w) return r;
    Flags lone = {0}, all = {0};
    SIZED(m, lone, w);
    SIZED(m, all, w);
    FILL(all, 1);
    for (size_t y = 0; y < h; y++) {
        // What lies beyond the picture is not off it.
        const uint8_t *c = SPAN(r.on, y * w, w), *t = y ? c - w : all.p, *b = y + 1 < h ? c + w : all.p;
        uint8_t *o = lone.p;
        o[0] = c[0] & !(t[0] & b[0] & (w > 1 ? c[1] : 1));
        for (size_t x = 1; x + 1 < w; x++) o[x] = c[x] & ((c[x - 1] & c[x + 1] & t[x] & b[x]) ^ 1);
        if (w > 1) o[w - 1] = c[w - 1] & !(t[w - 1] & b[w - 1] & c[w - 2]);
        for (const uint8_t *q = o; (q = memchr(q, 1, (size_t)(o + w - q))); q++) {
            const size_t x = (size_t)(q - o), i = y * w + x;
            V3 at, d;
            see_ray(cam, ((float)x + 0.5f) / (float)w, ((float)y + 0.5f) / (float)h, &at, &d);
            PUSH(m, r.line, (uint32_t)i);
            PUSH(m, r.at, add(at, mul(d, AT(r.seen.z, i) / mostf(-dot(d, e->back), 1e-6f))));
        }
    }
    return r;
}
PhotoNearest photo_nearest(Mem *m, const PhotoRim *r) {
    PhotoNearest o = {.w = r->seen.w, .h = r->seen.h};
    const size_t w = o.w, h = o.h;
    SIZED(m, o.row, w * h);
    SIZED(m, o.of, w * h);
    FILL(o.row, UINT32_MAX);
    for (size_t i = 0; i < r->line.n; i++) { const uint32_t at = r->line.p[i]; AT(o.row, at) = at / (uint32_t)w; AT(o.of, at) = (uint32_t)i; }
    for (size_t y = 1; y < h; y++) { const uint32_t *was = SPAN(o.row, (y - 1) * w, w); uint32_t *is = SPAN(o.row, y * w, w); for (size_t x = 0; x < w; x++) is[x] = is[x] == UINT32_MAX ? was[x] : is[x]; }
    // From below: those above the pixel are there already, those below it are taken where they are nearer.
    for (size_t y = h; y-- > 1;) {
        const uint32_t *was = SPAN(o.row, y * w, w), at = (uint32_t)y - 1;
        uint32_t *is = SPAN(o.row, (y - 1) * w, w);
        for (size_t x = 0; x < w; x++) { const uint32_t up = is[x] == UINT32_MAX ? UINT32_MAX : at - is[x], down = was[x] == UINT32_MAX || was[x] <= at ? UINT32_MAX : was[x] - at; is[x] = down < up ? was[x] : is[x]; }
    }
    return o;
}
uint32_t photo_nearest_to(const PhotoNearest *n, uint32_t at) {
    const uint32_t x = at % (uint32_t)n->w, y = at / (uint32_t)n->w, *row = SPAN(n->row, y * n->w, n->w);
    uint32_t best = UINT32_MAX;
#define FAR(q) (row[q] == UINT32_MAX ? UINT32_MAX : (row[q] - y) * (row[q] - y) + ((uint32_t)(q) - x) * ((uint32_t)(q) - x))
    for (size_t q = 0; q < n->w; q++) { const uint32_t far = FAR(q); best = far < best ? far : best; }
    if (best == UINT32_MAX) return UINT32_MAX;
    size_t q = 0;
    while (q + 1 < n->w && FAR(q) != best) q++;
#undef FAR
    return AT(n->of, row[q] * n->w + q);
}
PhotoRim photo_rim(Mem *m, const Mesh *s, const Eye *e, size_t w, size_t h, unsigned threads) {
    const SeeCam cam = {*e, {0.f, 0.f}};
    return photo_rim_of(m, see_seen(m, s, &cam, (size_t[2]){w, h}, NULL, threads), &cam, threads);
}

// ---- downhill
enum { N = 7 };
/// The numbers of a camera, each a step that moves the picture about as much as the others do.
static AimCam moved(const AimCam *a, float reach, const float x[N]) {
    return (AimCam){a->turn + x[0] * 20.f, withinf(a->tilt + x[1] * 20.f, -89.f, 89.f), withinf(a->roll + x[2] * 20.f, -40.f, 40.f), withinf(a->deep + x[3] * 0.2f, 0.01f, 0.8f), a->size * expf(withinf(x[4], -1.f, 1.f)), {a->at[0] + x[5] * reach, a->at[1] + x[6] * reach}};
}
/// A lens that is told says how far off it is by how large it is.
static AimCam lensed(AimCam a, float reach, AimHint hint, float wide) { if (hint.lens.is) a.deep = withinf(36.f * a.size * reach / (hint.lens.x * mostf(wide, 1.f)), 0.01f, 0.8f); return a; }
typedef struct { double a[N][N], b[N], cost, weight; } Sums;
static void sum_in(Sums *s, const float j[N], float r, float w) {
    // Every number of it, though the half would do: whole rows go at once.
    for (int i = 0; i < N; i++) { const double x = (double)j[i] * (double)w; s->b[i] += x * (double)r; for (int k = 0; k < N; k++) s->a[i][k] += x * (double)j[k]; }
}
/// The step downhill, held back by `damp`. False: there is none.
static bool step_of(const Sums *s, double damp, float out[N]) {
    double a[N][N + 1];
    for (int i = 0; i < N; i++) { for (int k = 0; k < N; k++) a[i][k] = k >= i ? s->a[i][k] : s->a[k][i]; a[i][i] = a[i][i] * (1. + damp) + 1e-9; a[i][N] = -s->b[i]; }
    for (int i = 0; i < N; i++) {
        int best = i;
        for (int k = i + 1; k < N; k++) if (fabs(a[k][i]) > fabs(a[best][i])) best = k;
        if (!(fabs(a[best][i]) > 1e-15)) return false;
        for (int c = 0; c <= N; c++) { const double t = a[i][c]; a[i][c] = a[best][c]; a[best][c] = t; }
        for (int k = 0; k < N; k++) if (k != i) { const double by = a[k][i] / a[i][i]; for (int c = i; c <= N; c++) a[k][c] -= by * a[i][c]; }
    }
    for (int i = 0; i < N; i++) { out[i] = withinf((float)(a[i][N] / a[i][i]), -0.6f, 0.6f); if (!isfinite(out[i])) return false; }
    return true;
}
/// `all`: the camera and each moved a little, number by number, for eight at once.
typedef struct { Eye at, by[N]; struct { F8 at[3], right[3], up[3], back[3], half[2], off[2]; } all; } Eyes;
#define NUDGE 1e-3f
static Eyes eyes_of(const AimCam *a, const PhotoAsk *ask, V3 mid, float reach, float wide) {
    const AimShape s = {.mid = mid, .reach = reach};
    Eyes e = {.at = aim_eye(a, &s, wide)};
    for (int k = 0; k < N; k++) { float x[N] = {0.f}; x[k] = NUDGE; const AimCam b = lensed(moved(a, reach, x), reach, ask->hint, wide); e.by[k] = aim_eye(&b, &s, wide); }
    for (int k = 0; k < LANES; k++) {
        const Eye *o = k ? &e.by[k <= N ? k - 1 : N - 1] : &e.at;
        for (int c = 0; c < 3; c++) { e.all.at[c][k] = o->at.c[c]; e.all.right[c][k] = o->right.c[c]; e.all.up[c][k] = o->up.c[c]; e.all.back[c][k] = o->back.c[c]; }
        for (int c = 0; c < 2; c++) { e.all.half[c][k] = o->half[c]; e.all.off[c][k] = o->off[c]; }
    }
    return e;
}
static void slopes(const Eyes *e, V3 p, size_t w, size_t h, V2 *at, V2 by[N]) {
    // As eye_see has it, of eight cameras at once: none of them is flat.
    const F8 q[3] = {p.c[0] - e->all.at[0], p.c[1] - e->all.at[1], p.c[2] - e->all.at[2]};
#define DOT(v) (q[0] * (v)[0] + q[1] * (v)[1] + q[2] * (v)[2])
    const F8 z = MOST8(-DOT(e->all.back), 1e-9f + (F8){0}), x = ((DOT(e->all.right) / z - e->all.off[0]) / e->all.half[0] + 1.f) / 2.f * (float)w, y = (1.f - (DOT(e->all.up) / z - e->all.off[1]) / e->all.half[1]) / 2.f * (float)h;
#undef DOT
    const F8 dx = (x - x[0]) / NUDGE, dy = (y - y[0]) / NUDGE;
    *at = (V2){{x[0], y[0]}};
    for (int k = 0; k < N; k++) by[k] = (V2){{dx[k + 1], dy[k + 1]}};
}
static void along(const V2 by[N], V2 n, float out[N]) { for (int k = 0; k < N; k++) out[k] = by[k].c[0] * n.c[0] + by[k].c[1] * n.c[1]; }
/// Straight, from no odd place and by a common lens, all else equal: what an outline hardly tells is not made up. In shares of the picture's height.
static void wishes(Sums *s, const AimCam *a, const PhotoAsk *ask, float hard) {
    const float w = sq(hard), stiff = ask->stiff > 0.f ? ask->stiff : 20.f;
#define WISH(k, off, slope) do { float j_[N] = {0.f}; const float o_ = (off); j_[k] = (slope); sum_in(s, j_, o_, w); s->cost += (double)(w * sq(o_)); } while (0)
    WISH(2, a->roll / 20.f, 1.f);
    if (!ask->hint.lens.is) WISH(3, 0.5f * logf(a->deep / 0.18f), 0.5f * 0.2f / a->deep);
    if (ask->hint.turn.is) WISH(0, aim_wrap(a->turn - ask->hint.turn.x) / stiff, 20.f / stiff);
    if (ask->hint.tilt.is) WISH(1, (a->tilt - ask->hint.tilt.x) / stiff, 20.f / stiff);
#undef WISH
}
static void paired(Sums *s, const Eyes *e, const PhotoPairs *pairs, const CutOf *cut, size_t w, size_t h, float weight, float loose) {
    for (size_t i = 0; i < pairs->n; i++) {
        V2 at, by[N];
        const float k = (float)h / (float)cut->h, seen[2] = {pairs->p[i].seen.c[0] * k, pairs->p[i].seen.c[1] * k};
        slopes(e, pairs->p[i].at, w, h, &at, by);
        const float dx = at.c[0] - seen[0], dy = at.c[1] - seen[1], d2 = dx * dx + dy * dy, o = 1.f / (1.f + d2 / sq(loose)), much = weight / (float)pairs->n;
        if (!isfinite(d2)) { s->cost += (double)much * (double)sq(loose); continue; }
        float j[N];
        along(by, (V2){{1.f, 0.f}}, j);
        sum_in(s, j, dx, much * o * o);
        along(by, (V2){{0.f, 1.f}}, j);
        sum_in(s, j, dy, much * o * o);
        s->cost += (double)(much * d2 * o);
    }
}
/// One look from a camera: how far the outlines are apart, and which way is down. `loose`: from how many pixels on something is taken for another thing.
typedef struct { Sums sums; float off, meets; } Looked;
static Looked look(const Mesh *s, const PhotoEdge *goal, const CutOf *cut, const PhotoAsk *ask, const AimCam *a, V3 mid, float reach, float loose, unsigned threads) {
    Mem own;
    mem_open(&own);
    const size_t w = goal->w, h = goal->h;
    const Eyes e = eyes_of(a, ask, mid, reach, (float)w / (float)h);
    const PhotoRim rim = photo_rim(&own, s, &e.at, w, h, threads);
    Looked o = {0};
    size_t both = 0, any = 0;
    double off = 0.;
    const uint8_t *mine = SPAN(rim.on, 0, w * h), *theirs = SPAN(goal->on, 0, w * h);
    for (size_t y = 0; y < h; y++) {
        uint32_t two = 0, one = 0;
        for (size_t i = y * w, end = i + w; i < end; i++) { two += (mine[i] != 0) & (theirs[i] != 0); one += (mine[i] | theirs[i]) != 0; }
        both += two;
        any += one;
    }
    o.meets = (float)both / (float)(any ? any : 1);
    if (!both || !rim.line.n || !goal->line.n) { o.sums.cost = 1e9; o.off = 1.f; mem_close(&own); return o; }
    const PhotoNearest near = photo_nearest(&own, &rim);
    // Each point of the model's outline from the picture's, and each of the picture's from the model's nearest. At most so many of each, evenly.
    enum { MOST = 1200 };
    for (int side = 0; side < 2; side++) {
        const size_t n = side ? goal->line.n : rim.line.n, by_ = 1 + (n - 1) / MOST, many = (n + by_ - 1) / by_;
        const float much = 0.5f / (float)many;
        for (size_t i = 0; i < n; i += by_) {
            V2 at, way, by[N];
            V3 p;
            float r, j[N];
            if (side) {
                const uint32_t to = photo_nearest_to(&near, goal->line.p[i]);
                if (to == UINT32_MAX) continue;
                p = rim.at.p[to];
                way = goal->way.p[i];
            } else p = rim.at.p[i];
            slopes(&e, p, w, h, &at, by);
            if (side) {
                const float dx = at.c[0] - ((float)(goal->line.p[i] % w) + 0.5f), dy = at.c[1] - ((float)(goal->line.p[i] / w) + 0.5f);
                r = way.c[0] * dx + way.c[1] * dy;
                off += (double)(much * leastf(sqrtf(dx * dx + dy * dy), (float)h * 0.2f));
            } else { r = photo_off(goal, at) + 0.5f; way = photo_way(goal, at); off += (double)(much * leastf(fabsf(r), (float)h * 0.2f)); }
            const float k = 1.f / (1.f + sq(r / loose));
            along(by, way, j);
            sum_in(&o.sums, j, r, much * k * k);
            o.sums.cost += (double)(much * r * r * k);
        }
    }
    o.off = (float)off / (float)h;
    if (ask->pairs->n) paired(&o.sums, &e, ask->pairs, cut, w, h, 1.5f, loose * 2.f);
    wishes(&o.sums, a, ask, 0.0012f * (float)h);
    mem_close(&own);
    return o;
}
typedef struct { AimCam a; float off, meets; double cost; } Down;
static Down downhill(const Mesh *s, const PhotoEdge *goal, const CutOf *cut, const PhotoAsk *ask, AimCam from, V3 mid, float reach, float loose, int steps, unsigned threads) {
    const float wide = (float)goal->w / (float)goal->h;
    from = lensed(from, reach, ask->hint, wide);
    Looked l = look(s, goal, cut, ask, &from, mid, reach, loose, threads);
    Down d = {from, l.off, l.meets, l.sums.cost};
    double damp = 0.02;
    for (int i = 0, bad = 0; i < steps && bad < 4; i++) {
        float x[N];
        if (!step_of(&l.sums, damp, x)) break;
        const AimCam to = lensed(moved(&d.a, reach, x), reach, ask->hint, wide);
        const Looked n = look(s, goal, cut, ask, &to, mid, reach, loose, threads);
        if (n.sums.cost < d.cost) {
            const bool done = n.sums.cost > d.cost * 0.999;
            d = (Down){to, n.off, n.meets, n.sums.cost};
            l = n;
            damp = most(damp * 0.3, 1e-4);
            bad = 0;
            if (done) break;
        } else { damp *= 8.; bad++; }
    }
    return d;
}

// ---- by the pairs alone
static bool by_pairs(const PhotoAsk *ask, const CutOf *cut, V3 mid, float reach, AimCam *out) {
    const PhotoPairs *p = ask->pairs;
    const float wide = (float)cut->w / (float)cut->h, h = (float)cut->h;
    const AimShape s = {.mid = mid, .reach = reach};
    double best = 1e30;
    if (p->n < 4) return false;
    for (int t = 0; t < 24; t++) for (int i = 0; i < 5; i++) {
        AimCam a = {(float)t * 15.f, -40.f + (float)i * 25.f, 0.f, 0.18f, 0.2f / reach, {0.f, 0.f}};
        // As large and where the places lie on the whole.
        const Eye e = aim_eye(&a, &s, wide);
        float on[2] = {0.f, 0.f}, to[2] = {0.f, 0.f}, own = 0.f, theirs = 0.f;
        for (int turn = 0; turn < 2; turn++) for (size_t k = 0; k < p->n; k++) {
            const V2 q = photo_at(&e, p->p[k].at, cut->w, cut->h);
            for (int c = 0; c < 2; c++) if (!turn) { on[c] += q.c[c] / (float)p->n; to[c] += p->p[k].seen.c[c] / (float)p->n; } else { own += sq(q.c[c] - on[c]); theirs += sq(p->p[k].seen.c[c] - to[c]); }
        }
        if (!(own > 0.f && theirs > 0.f && isfinite(own))) continue;
        const float size = a.size * sqrtf(theirs / own), wh[2] = {(float)cut->w, h};
        a.at[0] = (on[0] - wh[0] / 2.f) / h / a.size - (to[0] - wh[0] / 2.f) / h / size;
        a.at[1] = -(on[1] - h / 2.f) / h / a.size + (to[1] - h / 2.f) / h / size;
        a.size = size;
        a = lensed(a, reach, ask->hint, wide);
        double damp = 0.05, was = 1e30;
        Sums l = {0};
        AimCam at = a;
        for (int n = 0, bad = 0; n < 60 && bad < 6; n++) {
            Sums now = {0};
            const Eyes es = eyes_of(&a, ask, mid, reach, wide);
            paired(&now, &es, p, cut, cut->w, cut->h, 1.f, h * 0.1f);
            wishes(&now, &a, ask, 0.0012f * h);
            float x[N];
            if (now.cost < was) { const bool done = now.cost > was * 0.9999; was = now.cost; l = now; at = a; damp = most(damp * 0.3, 1e-6); bad = 0; if (done) break; }
            else { damp *= 6.; bad++; }
            if (!step_of(&l, damp, x)) break;
            a = lensed(moved(&at, reach, x), reach, ask->hint, wide);
        }
        if (was < best) { best = was; *out = at; }
    }
    return best < 1e29;
}

// ---- the whole
static Flags fewer(Mem *m, const CutOf *c, size_t high, size_t *w, size_t *h, unsigned threads) {
    *h = high < c->h ? high : c->h;
    *w = place((double)roundf((float)c->w * (float)*h / (float)c->h));
    if (*w < 4) *w = 4;
    if (*h < 4) *h = 4;
    Rgbas px = {0};
    Flags on = {0};
    SIZED(m, px, c->mask.n);
    for (size_t i = 0; i < px.n; i++) { const uint8_t x = c->mask.p[i] ? 255 : 0; px.p[i] = (Rgba){{x, x, x, 255}}; }
    const Rgbas few = snap_shrink(m, c->w, c->h, &AT(px, 0), (size_t[2]){*w, *h}, threads);
    SIZED(m, on, few.n);
    for (size_t i = 0; i < on.n; i++) on.p[i] = few.p[i].c[0] >= 128;
    return on;
}
static PhotoEdge edge_at(Mem *m, const CutOf *c, size_t high, unsigned threads) { size_t w, h; const Flags on = fewer(m, c, high, &w, &h, threads); return photo_edge(m, &on, w, h, threads); }
/// The light model of the first look as a mesh.
static Mesh light_mesh(Mem *m, const AimShape *s) {
    Mesh o = {.at = s->at};
    SIZED(m, o.corners, s->tris.n * 3);
    for (size_t i = 0; i < o.corners.n; i++) o.corners.p[i] = s->tris.p[i / 3].v[i % 3];
    return o;
}
/// What every camera of one photograph is judged with. `light`: the model for its outline alone; `large`: how large the subject is, in shares of the picture's height;
/// `least`: how far off the outline of the best is: what the model itself has wrong. Where that is next to nothing, a camera from which it is much is none.
typedef struct { const BodyOf *b; const Mesh *whole, *light; const CutOf *cut; const AimPlate *plate; const PhotoAsk *ask; const AimShape *shape; const PhotoWithin *within; float large, least; } Case;
/// `alike`: the lines within; `worth`: all that speaks for this camera, in one number. Two of which one is right are most often .2 and more apart.
typedef struct { Down at; float alike, worth; } Seen;
LIST(Seen, Seens);
/// What photographs seldom are, in the same measure: from far above or from below, by a lens that hardly anybody has. Little, so that what is seen overrules it.
static float odd_(const AimCam *a, const PhotoAsk *ask, float lens) {
    float o = 0.f;
    if (!ask->hint.tilt.is) o += 0.003f * mostf(fabsf(a->tilt) - 20.f, 0.f) + 0.004f * mostf(-a->tilt - 6.f, 0.f);
    if (!ask->hint.lens.is) o += 0.03f * mostf(mostf(log2f(lens / 200.f), log2f(35.f / lens)), 0.f);
    return o;
}
static float large_of(const CutOf *cut) {
    size_t b[4];
    subject_bounds(cut, b);
    return b[3] > b[1] && b[2] > b[0] ? withinf((float)(b[3] - b[1] > b[2] - b[0] ? b[3] - b[1] : b[2] - b[0]) / (float)cut->h, 0.02f, 10.f) : 1.f;
}
static Seen seen_from(const Case *c, Down d) {
    const float wide = (float)c->cut->w / (float)c->cut->h;
    const Eye eye = aim_eye(&d.a, c->shape, wide);
    Seen o = {.at = d, .worth = -9.f};
    if (d.cost > 1e8) return o;
    o.alike = photo_alike(c->within, c->b, c->whole, &eye, 1);
    o.worth = c->within->tells * o.alike + 0.15f * aim_inner(c->b, c->whole, c->shape, &d.a, c->plate, 1) - 9.f * d.off / c->large - 0.06f * mostf(log2f(mostf(d.off, 1e-6f) / mostf(c->least, 5e-4f)), 0.f) - odd_(&d.a, c->ask, aim_lens(&d.a, c->shape, wide));
    return o;
}
/// Several cameras at once: each downhill from where it is, and looked at if `in` is asked for.
typedef struct { const Case *c; const PhotoEdge *goal; float loose; int steps; const AimFounds *from; Down *out; Seen *in; } Many;
static void many_some(void *of, size_t from, size_t to) {
    const Many *x = of;
    for (size_t i = from; i < to; i++) {
        const Down d = x->steps ? downhill(x->c->light, x->goal, x->c->cut, x->c->ask, x->from->p[i].a, x->c->shape->mid, x->c->shape->reach, x->loose, x->steps, 1) : x->out[i];
        if (x->steps) x->out[i] = d;
        if (x->in) x->in[i] = seen_from(x->c, d);
    }
}
LIST(Down, Downs);
static bool apart(const AimCam *a, const AimCam *b) { return fabsf(aim_wrap(a->turn - b->turn)) > 12.f || fabsf(a->tilt - b->tilt) > 12.f; }
static V3 way_to(const AimCam *a) { const float t = a->turn / 57.29578f, i = a->tilt / 57.29578f; return v3(sinf(t) * cosf(i), cosf(t) * cosf(i), sinf(i)); }
/// Another side of the thing, not the same one a little aslant.
static bool side(const AimCam *a, const AimCam *b) { return dot(way_to(a), way_to(b)) < 0.82f; }
static PhotoFound told(const Down *d, const PhotoCam *c) { return (PhotoFound){.cam = {d->a, c->mid, c->reach}, .meets = d->meets, .off = d->off}; }
static const size_t FINE = 700;
/// Those that are not one, the best by their outline first, at most so many.
static void distinct(Mem *m, const Downs *all, size_t most_, AimFounds *out) {
    while (out->n < most_) {
        size_t k = SIZE_MAX;
        for (size_t i = 0; i < all->n; i++) {
            bool new_ = all->p[i].cost < 1e8;
            for (size_t j = 0; j < out->n; j++) new_ = new_ && apart(&out->p[j].a, &all->p[i].a);
            if (new_ && (k == SIZE_MAX || all->p[i].cost < all->p[k].cost)) k = i;
        }
        if (k == SIZE_MAX) return;
        PUSH(m, *out, ((AimFound){(float)k, all->p[k].a}));
    }
}
/// An outline hardly tells how far up or down a thing is seen from, or how far round, and its lens makes up for the rest: flat valleys. Along those, what lies
/// within is what tells.
enum { SLIDES = 6 };
typedef struct { const Case *c; const PhotoEdge *goal; Seen all[2 * SLIDES + 1]; int end[2]; bool turns; } Valley;
/// Each of two valleys' two ways, from where the outline had it on until it gets worse.
static void valley_some(void *of, size_t from, size_t to) {
    for (size_t q = from; q < to; q++) {
        Valley *v = (Valley *)of + q / 2;
        const Case *c = v->c;
        const int way = q % 2 ? 1 : -1;
        const float step = v->turns ? 5.f : 4.f;
        const AimCam start = v->all[SLIDES].at.a;
        float best = v->all[SLIDES].worth;
        int k = SLIDES;
        v->end[q % 2] = SLIDES;
        for (int i = SLIDES + way; i >= 0 && i <= 2 * SLIDES; i += way) {
            AimCam a = v->all[i - way].at.a;
            if (v->turns) a.turn = start.turn + step * (float)(i - SLIDES); else a.tilt = start.tilt + step * (float)(i - SLIDES);
            if (fabsf(a.tilt) > 88.f) break;
            const PhotoAsk ask = {c->ask->pairs, {{v->turns || c->ask->hint.turn.is, a.turn}, {true, a.tilt}, c->ask->hint.lens}, 1.f};
            v->all[i] = seen_from(c, downhill(c->light, v->goal, c->cut, &ask, a, c->shape->mid, c->shape->reach, 5.f, 4, 1));
            v->end[q % 2] = i;
            if (v->all[i].worth > best) { best = v->all[i].worth; k = i; }
            else if (v->all[i].worth < best - 0.03f || way * (i - k) > 1) break;
        }
    }
}
static Seen deepest(const Valley *v) {
    int k = SLIDES;
    for (int i = v->end[0]; i <= v->end[1]; i++) if (v->all[i].worth > v->all[k].worth) k = i;
    // Nothing within that it could go by.
    if (v->all[k].alike < 0.15f || v->all[k].worth < v->all[SLIDES].worth + 0.01f) k = SLIDES;
    Seen best = v->all[k];
    if (k > v->end[0] && k < v->end[1]) {
        const float l = v->all[k - 1].worth, r = v->all[k + 1].worth, bend = l + r - 2.f * best.worth, by = bend < -1e-6f ? withinf(0.5f * (l - r) / bend, -0.5f, 0.5f) : 0.f;
        if (v->turns) best.at.a.turn += 5.f * by; else best.at.a.tilt += 4.f * by;
    }
    return best;
}
/// From behind the outline is the mirrored one: a thing whose left is like its right has, from the other side of itself, the same. Both ways up, as the first look
/// often has only the wrong one of the two.
static void twins(Mem *m, const AimFounds *of, size_t many, MaybeF tilt, AimFounds *out) {
    for (size_t i = 0; i < of->n && i < many; i++) for (int k = 0; k < 2; k++) {
        AimCam a = of->p[i].a;
        a.turn = aim_wrap(180.f - a.turn);
        a.roll = -a.roll;
        if (k) a.tilt = -a.tilt;
        if (!tilt.is || fabsf(a.tilt - tilt.x) < 25.f) PUSH(m, *out, ((AimFound){0.f, a}));
    }
}
/// The model is the same from both, as far as one sees: a crate, a jug.
static bool same(Mem *m, const Case *c, const AimCam *a, const AimCam *b, unsigned threads) {
    const size_t h = 300, w = place((double)mostf(roundf((float)c->cut->w * 300.f / (float)c->cut->h), 8.f));
    const Eye eye[2] = {aim_eye(a, c->shape, (float)w / (float)h), aim_eye(b, c->shape, (float)w / (float)h)};
    SeePhoto p[2];
    for (int k = 0; k < 2; k++) p[k] = see_photo(m, c->b, c->whole, &(SeeCam){eye[k], {0.f, 0.f}}, (size_t[2]){w, h}, 1, (SeeLight){0.f, 50.f, 1.f, false, false}, threads);
    CutOf cut = {.w = w, .h = h};
    SIZED(m, cut.mask, w * h);
    double off = 0., n = 0.;
    for (size_t i = 0; i < w * h; i++) {
        cut.mask.p[i] = AT(p[0].px, i).c[3] >= 128;
        if (cut.mask.p[i] && AT(p[1].px, i).c[3] >= 128) { off += (double)len(sub(subject_lab(p[0].px.p[i]), subject_lab(p[1].px.p[i]))); n += 1.; }
    }
    if (!(n > 0. && off / n < 0.05)) return false;
    const PhotoWithin in = photo_within(m, &cut, &p[0].px, threads);
    return photo_alike(&in, c->b, c->whole, &eye[1], threads) > 0.8f;
}
bool photo_find(const BodyOf *b, const Mesh *s, const CutOf *cut, const Rgbas *px, const PhotoAsk *ask, unsigned threads, PhotoFound *out) {
    Mem own;
    mem_open(&own);
    const AimShape shape = aim_shape(&own, b, s);
    const Mesh light = light_mesh(&own, &shape);
    const PhotoCam at = {.mid = shape.mid, .reach = shape.reach};
    static const AimPins NONE = {0};
    AimFounds few = {0}, two = {0};
    AimCam own_ = {0};
    // With places enough of its own no way of looking is guessed at.
    const bool pinned = by_pairs(ask, cut, shape.mid, shape.reach, &own_);
    if (pinned) PUSH(&own, few, ((AimFound){0.f, own_}));
    else few = aim_ways(&own, &shape, cut, &NONE, ask->hint, threads);
    const PhotoEdge small = edge_at(&own, cut, 180, threads), fine = edge_at(&own, cut, FINE, threads);
    const PhotoWithin within = photo_within(&own, cut, px, threads);
    const AimPlate plate = aim_plate(&own, cut, px, threads);
    Case c = {b, s, &light, cut, &plate, ask, &shape, &within, large_of(cut), 1.f};
    Downs a = {0}, z = {0};
    Seens in = {0};
    SIZED(&own, a, few.n);
    share(few.n, 1, threads, many_some, &(Many){&c, &small, 5.f, 14, &few, a.p, NULL});
    if (!pinned && !ask->hint.turn.is) {
        AimFounds best = {0}, more = {0};
        Downs t = {0};
        distinct(&own, &a, 4, &best);
        twins(&own, &best, 4, ask->hint.tilt, &more);
        SIZED(&own, t, more.n);
        share(more.n, 1, threads, many_some, &(Many){&c, &small, 5.f, 10, &more, t.p, NULL});
        for (size_t i = 0; i < t.n; i++) PUSH(&own, a, t.p[i]);
    }
    distinct(&own, &a, 9, &two);
    const bool is = two.n > 0;
    if (is) {
        const PhotoEdge mid = edge_at(&own, cut, 300, threads);
        const PhotoAsk *then = ask;
        Seen go;
        bool two_ = false;
        Seen other = {0};
        // All looked at within, the best four closer; one of them from another side, if there is one, so that what was not chosen is known too.
        SIZED(&own, z, two.n);
        SIZED(&own, in, two.n);
        for (size_t i = 0; i < two.n; i++) { z.p[i] = a.p[place((double)two.p[i].c)]; c.least = leastf(c.least, z.p[i].off); }
        share(two.n, 1, threads, many_some, &(Many){&c, &small, 5.f, 0, &two, z.p, in.p});
        for (size_t i = 1; i < in.n; i++) { const Seen x = in.p[i]; size_t j = i; for (; j && x.worth > in.p[j - 1].worth; j--) in.p[j] = in.p[j - 1]; in.p[j] = x; }
        AimFounds four = {0};
        bool another = false;
        for (size_t i = 0; i < in.n && four.n < 4; i++) {
            const bool is_ = i && side(&in.p[i].at.a, &in.p[0].at.a);
            if (four.n == 3 && !another && !is_) continue;
            another |= is_;
            PUSH(&own, four, ((AimFound){0.f, in.p[i].at.a}));
        }
        z.n = in.n = four.n;
        share(four.n, 1, threads, many_some, &(Many){&c, &mid, 4.f, 10, &four, z.p, in.p});
        size_t best = 0;
        for (size_t i = 1; i < in.n; i++) if (in.p[i].worth > in.p[best].worth) best = i;
        go = in.p[best];
        for (size_t i = 0; i < in.n; i++) if (i != best && in.p[i].worth > -8.f && side(&in.p[i].at.a, &go.at.a) && (!two_ || in.p[i].worth > other.worth)) { other = in.p[i]; two_ = true; }
        PhotoAsk held = *ask;
        two_ = two_ && ask->pairs->n < 4 && !ask->hint.turn.is && other.worth > go.worth - 0.2f;
        if (ask->pairs->n < 4) for (int turns = 0; turns < 2; turns++) {
            if (!turns && ask->hint.tilt.is) continue;
            Valley v[2] = {{.c = &c, .goal = &mid, .turns = turns}, {.c = &c, .goal = &mid, .turns = turns}};
            v[0].all[SLIDES] = go;
            v[1].all[SLIDES] = other;
            share(two_ ? 4 : 2, 1, threads, valley_some, v);
            const Seen s_ = deepest(&v[0]);
            const float was = turns ? go.at.a.turn : go.at.a.tilt, now = turns ? s_.at.a.turn : s_.at.a.tilt;
            if (fabsf(was - now) > 0.01f) { *(turns ? &held.hint.turn : &held.hint.tilt) = (MaybeF){true, now}; held.stiff = 1.f; then = &held; }
            go = s_;
            if (two_) other = deepest(&v[1]);
        }
        if (two_ && other.worth > go.worth) { const Seen t = go; go = other; other = t; then = ask; }
        two_ = two_ && side(&other.at.a, &go.at.a);
        Down d = downhill(s, &fine, cut, then, go.at.a, shape.mid, shape.reach, 5.f, 14, threads);
        // A model that is right to the hair is held by its outline alone, closer than lines tell.
        if (then == &held && d.off < 0.005f * c.large) {
            const Down f = downhill(s, &fine, cut, ask, d.a, shape.mid, shape.reach, 5.f, 14, threads);
            if (f.off < 0.0015f * c.large && f.off < d.off && !apart(&f.a, &d.a)) d = f;
        }
        *out = told(&d, &at);
        out->alike = go.alike;
        out->clear = two_ ? go.worth - other.worth : 1.f;
        if (two_) { out->is = true; out->other = (PhotoCam){other.at.a, shape.mid, shape.reach}; out->other.aim.turn = aim_wrap(other.at.a.turn); }
        // Turned on a lathe it is the same from every side: then it is seen from the front.
        bool round_ = z.n > 2 && !ask->hint.turn.is && !ask->pairs->n;
        for (size_t i = 0; i < z.n; i++) round_ = round_ && z.p[i].off < d.off * 1.35f + 0.0007f && fabsf(in.p[i].alike - in.p[best].alike) < 0.12f;
        if (round_) {
            AimCam front = out->cam.aim;
            front.turn = 0.f;
            const Down f = downhill(s, &fine, cut, &(PhotoAsk){ask->pairs, {{true, 0.f}, ask->hint.tilt, ask->hint.lens}, 0.f}, front, shape.mid, shape.reach, 5.f, 8, threads);
            if (f.off < out->off * 1.05f + 0.0002f) { *out = told(&f, &at); out->alike = go.alike; out->clear = 1.f; }
        }
        out->cam.aim.turn = aim_wrap(out->cam.aim.turn);
        out->weak = go.worth < PHOTO_FITS;
        // Close, but one cannot tell the two apart on the model either: then the one nearer the front is as good, and what is said of it holds for both.
        if (out->is && out->clear < PHOTO_CLEAR && same(&own, &c, &out->cam.aim, &out->other.aim, threads)) {
            out->same = true;
            if (fabsf(out->other.aim.turn) < fabsf(out->cam.aim.turn) - 1.f) {
                const Down f = downhill(s, &fine, cut, ask, out->other.aim, shape.mid, shape.reach, 5.f, 14, threads);
                const PhotoFound was = *out;
                *out = told(&f, &at);
                out->alike = other.alike; out->clear = was.clear; out->is = out->same = true; out->weak = was.weak; out->other = was.cam;
                out->cam.aim.turn = aim_wrap(out->cam.aim.turn);
            }
        }
    }
    if (is) out->open = !ask->hint.turn.is && ask->pairs->n < 4 && (out->weak || (out->is && !out->same && out->clear < PHOTO_CLEAR));
    mem_close(&own);
    return is;
}
bool photo_behind(const BodyOf *b, const Mesh *s, const CutOf *cut, const Rgbas *px, const PhotoCam *cam, unsigned threads) {
    static const PhotoPairs NONE = {0};
    Mem own;
    mem_open(&own);
    AimShape shape = aim_shape(&own, b, s);
    // The camera stands by the shape it was found with, not by this one.
    shape.mid = cam->mid;
    shape.reach = cam->reach;
    const Mesh light = light_mesh(&own, &shape);
    const PhotoEdge small = edge_at(&own, cut, 180, threads);
    const PhotoWithin within = photo_within(&own, cut, px, threads);
    const AimPlate plate = aim_plate(&own, cut, px, threads);
    const PhotoAsk ask = {&NONE, {{0}, {0}, {0}}, 0.f};
    const Case c = {b, s, &light, cut, &plate, &ask, &shape, &within, large_of(cut), 1.f};
    AimFounds all = {0}, more = {0};
    Downs z = {0};
    Seens in = {0};
    PUSH(&own, all, ((AimFound){0.f, cam->aim}));
    twins(&own, &all, 1, (MaybeF){0}, &more);
    for (size_t i = 0; i < more.n; i++) PUSH(&own, all, more.p[i]);
    SIZED(&own, z, all.n);
    SIZED(&own, in, all.n);
    share(all.n, 1, threads, many_some, &(Many){&c, &small, 5.f, 10, &all, z.p, in.p});
    bool is = false;
    for (size_t i = 1; i < in.n; i++) is |= in.p[i].worth > in.p[0].worth + 2.f * PHOTO_CLEAR && side(&in.p[i].at.a, &in.p[0].at.a);
    mem_close(&own);
    return is;
}
// ---- photographs of one set
/// Near, by a wide lens and level, or from far, by a long one and from above: a thing has nearly the same outline from both. So the outline is followed at every tilt
/// by every lens, and what lies within is looked at each time; that its photographs share a lens tells the rest.
typedef struct { const Case *c; const PhotoEdge *goal; AimCam from; Seen *all; } Ways;
float photo_ladder(size_t i) { return 35.f * powf(2.f, (float)i / 2.f); }
static void ways_some(void *of, size_t from, size_t to) {
    const Ways *x = of;
    for (size_t i = from; i < to; i++) {
        const float lens = photo_ladder(i / PHOTO_TILTS), tilt = x->from.tilt + PHOTO_PACE * ((float)(i % PHOTO_TILTS) - (float)(PHOTO_TILTS / 2));
        if (fabsf(tilt) > 80.f || (x->c->ask->hint.tilt.is && fabsf(tilt - x->c->ask->hint.tilt.x) > 8.f)) { x->all[i] = (Seen){.worth = -9.f}; continue; }
        AimCam a = x->from;
        a.tilt = tilt;
        const PhotoAsk ask = {x->c->ask->pairs, {{true, a.turn}, {true, tilt}, {true, lens}}, 1.f};
        Down d = downhill(x->c->light, x->goal, x->c->cut, &(PhotoAsk){ask.pairs, ask.hint, 3.f}, a, x->c->shape->mid, x->c->shape->reach, 5.f, 6, 1);
        x->all[i] = seen_from(x->c, d);
    }
}
void photo_ways(const BodyOf *b, const Mesh *s, const CutOf *cut, const Rgbas *px, const PhotoAsk *ask, const PhotoCam *from, unsigned threads, PhotoWays *out) {
    Mem own;
    mem_open(&own);
    AimShape shape = aim_shape(&own, b, s);
    shape.mid = from->mid;
    shape.reach = from->reach;
    const Mesh light = light_mesh(&own, &shape);
    const PhotoEdge mid = edge_at(&own, cut, 300, threads);
    const PhotoWithin within = photo_within(&own, cut, px, threads);
    const AimPlate plate = aim_plate(&own, cut, px, threads);
    const Case c = {b, s, &light, cut, &plate, ask, &shape, &within, large_of(cut), 1.f};
    Seens all = {0};
    SIZED(&own, all, PHOTO_LENSES * PHOTO_TILTS);
    share(all.n, 1, threads, ways_some, &(Ways){&c, &mid, from->aim, all.p});
    out->hair = 0.002f * c.large;
    for (size_t i = 0; i < all.n; i++) {
        SPOT(out->cam, i) = all.p[i].at.a;
        SPOT(out->worth, i) = all.p[i].worth;
        SPOT(out->off, i) = all.p[i].at.off;
        SPOT(out->alike, i) = all.p[i].alike;
    }
    mem_close(&own);
}
PhotoFound photo_near(const Mesh *s, const CutOf *cut, const PhotoAsk *ask, const PhotoCam *from, unsigned threads) {
    Mem own;
    mem_open(&own);
    const PhotoEdge fine = edge_at(&own, cut, FINE, threads);
    const Down d = downhill(s, &fine, cut, ask, from->aim, from->mid, from->reach, 5.f, 8, threads);
    mem_close(&own);
    return told(&d, from);
}
PhotoFound photo_fits(const Mesh *s, const CutOf *cut, const PhotoCam *cam, unsigned threads) {
    static const PhotoPairs NONE = {0};
    Mem own;
    mem_open(&own);
    const PhotoEdge fine = edge_at(&own, cut, FINE, threads);
    const Looked l = look(s, &fine, cut, &(PhotoAsk){&NONE, {{0}, {0}, {0}}, 0.f}, &cam->aim, cam->mid, cam->reach, 5.f, threads);
    mem_close(&own);
    return (PhotoFound){.cam = *cam, .meets = l.meets, .off = l.off};
}

// ---- a model that was moved since its cameras were found
/// Sums of what a move of the model does to places on the pictures: `at` in the photograph where `is` lies now, along `way`.
typedef struct { double a[3][3], b[3]; } Slide;
static void slide_in(Slide *s, const Eye *e, V3 p, V2 way, float px, float r, float w) {
    // A metre at that depth in pixels, up being down on a picture.
    const float per = px / mostf(-dot(sub(p, e->at), e->back), 1e-4f);
    const V3 j = mul(sub(mul(e->right, way.c[0]), mul(e->up, way.c[1])), per);
    for (int i = 0; i < 3; i++) { s->b[i] -= (double)(w * j.c[i] * r); for (int k = 0; k < 3; k++) s->a[i][k] += (double)(w * j.c[i] * j.c[k]); }
}
static V3 slide_by(const Slide *s) {
    // What no picture shows, the way from a single camera, is held by a little.
    const double more = 1e-3 * (s->a[0][0] + s->a[1][1] + s->a[2][2]) + 1e-12;
    double a[3][3], det = 0.;
    V3 o;
    for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) a[i][k] = s->a[i][k] + (i == k ? more : 0.);
    #define MINOR(m_, i, k) (m_[((i) + 1) % 3][((k) + 1) % 3] * m_[((i) + 2) % 3][((k) + 2) % 3] - m_[((i) + 1) % 3][((k) + 2) % 3] * m_[((i) + 2) % 3][((k) + 1) % 3])
    for (int k = 0; k < 3; k++) det += a[0][k] * MINOR(a, 0, k);
    for (int k = 0; k < 3; k++) { double sum = 0.; for (int i = 0; i < 3; i++) sum += s->b[i] * MINOR(a, i, k); o.c[k] = det > 0. ? (float)(sum / det) : 0.f; }
    #undef MINOR
    return o;
}
V3 photo_slid(const Mesh *s, const CutOf *const *cuts, const PhotoCam *cams, size_t n, unsigned threads) {
    enum { ROUGH = 4, ROUNDS = 14 };
    V3 by = v3(0.f, 0.f, 0.f);
    Mem own;
    mem_open(&own);
    struct { PhotoEdge *p; size_t n, cap; } edges = {0};
    for (size_t i = 0; i < n; i++) PUSH(&own, edges, edge_at(&own, cuts[i], FINE, threads));
    for (int k = 0; k < ROUNDS; k++) {
        Slide sum = {0};
        for (size_t i = 0; i < n; i++) {
            const PhotoEdge *g = &edges.p[i];
            const AimShape shape = {.mid = sub(cams[i].mid, by), .reach = cams[i].reach};
            const Eye e = aim_eye(&cams[i].aim, &shape, (float)g->w / (float)g->h);
            const float px = (float)g->h / (2.f * e.half[1]);
            if (k < ROUGH) {
                // By the middles of the two outlines, which finds one that is out of the picture too.
                float lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX}, on[4] = {FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX};
                V3 mid = v3(0.f, 0.f, 0.f);
                for (size_t v = 0; v < s->at.n; v++) {
                    mid = add(mid, mul(s->at.p[v], 1.f / (float)s->at.n));
                    if (-dot(sub(s->at.p[v], e.at), e.back) < 1e-4f) continue;
                    const V2 q = photo_at(&e, s->at.p[v], g->w, g->h);
                    for (int c = 0; c < 2; c++) { lo[c] = leastf(lo[c], q.c[c]); hi[c] = mostf(hi[c], q.c[c]); }
                }
                for (size_t q = 0; q < g->line.n; q++) { const float x = (float)(g->line.p[q] % g->w) + 0.5f, y = (float)(g->line.p[q] / g->w) + 0.5f; on[0] = leastf(on[0], x); on[1] = leastf(on[1], y); on[2] = mostf(on[2], x); on[3] = mostf(on[3], y); }
                if (!g->line.n || lo[0] > hi[0]) continue;
                for (int c = 0; c < 2; c++) slide_in(&sum, &e, mid, (V2){{c ? 0.f : 1.f, c ? 1.f : 0.f}}, px, 0.5f * (lo[c] + hi[c] - on[c] - on[c + 2]), 1.f);
                continue;
            }
            // Then edge to edge; where the model is made otherwise it is far off, and counts the less the nearer the rest is.
            Mem one;
            mem_open(&one);
            const PhotoRim r = photo_rim(&one, s, &e, g->w, g->h, threads);
            const float near = (float)g->h * mostf(0.03f * powf(0.75f, (float)(k - ROUGH)), 0.004f);
            for (size_t q = 0; q < r.at.n; q++) {
                const V2 p = photo_at(&e, r.at.p[q], g->w, g->h);
                const float off = photo_off(g, p), w = 1.f / (1.f + (off / near) * (off / near));
                slide_in(&sum, &e, r.at.p[q], photo_way(g, p), px, off, w * w / (float)r.at.n);
            }
            mem_close(&one);
        }
        by = add(by, slide_by(&sum));
    }
    mem_close(&own);
    return by;
}
