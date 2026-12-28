// See find.h.
#include "photo/find.h"
#include "review/apart.h"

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
    PhotoRim r = {.seen = seen};
    const size_t w = seen.w, h = seen.h;
    const Eye *e = &cam->eye;
    Flags edge = {0};
    Floats far;
    Ids at;
    SIZED(m, r.on, w * h);
    SIZED(m, edge, w * h);
    SIZED(m, r.near, w * h);
    for (size_t i = 0; i < w * h; i++) r.on.p[i] = AT(r.seen.tri, i) != SEE_NONE;
    for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
        const size_t i = y * w + x;
        edge.p[i] = 0;
        if (!r.on.p[i] || !((x && !r.on.p[i - 1]) || (x + 1 < w && !r.on.p[i + 1]) || (y && !r.on.p[i - w]) || (y + 1 < h && !r.on.p[i + w]))) continue;
        V3 o, d;
        see_ray(cam, ((float)x + 0.5f) / (float)w, ((float)y + 0.5f) / (float)h, &o, &d);
        edge.p[i] = 1;
        PUSH(m, r.line, (uint32_t)i);
        PUSH(m, r.at, add(o, mul(d, AT(r.seen.z, i) / mostf(-dot(d, e->back), 1e-6f))));
    }
    FILL(r.near, UINT32_MAX);
    if (!r.line.n) return r;
    Ids of = {0};
    SIZED(m, of, w * h);
    for (size_t i = 0; i < r.line.n; i++) of.p[r.line.p[i]] = (uint32_t)i;
    subject_far(m, edge.p, w, h, threads, &far, &at);
    for (size_t i = 0; i < w * h; i++) r.near.p[i] = AT(of, at.p[i]);
    return r;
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
    for (int i = 0; i < N; i++) { const double x = (double)j[i] * (double)w; s->b[i] += x * (double)r; for (int k = i; k < N; k++) s->a[i][k] += x * (double)j[k]; }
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
typedef struct { Eye at, by[N]; } Eyes;
#define NUDGE 1e-3f
static Eyes eyes_of(const AimCam *a, const PhotoAsk *ask, V3 mid, float reach, float wide) {
    const AimShape s = {.mid = mid, .reach = reach};
    Eyes e = {.at = aim_eye(a, &s, wide)};
    for (int k = 0; k < N; k++) { float x[N] = {0.f}; x[k] = NUDGE; const AimCam b = lensed(moved(a, reach, x), reach, ask->hint, wide); e.by[k] = aim_eye(&b, &s, wide); }
    return e;
}
static void slopes(const Eyes *e, V3 p, size_t w, size_t h, V2 *at, V2 by[N]) {
    *at = photo_at(&e->at, p, w, h);
    for (int k = 0; k < N; k++) { const V2 q = photo_at(&e->by[k], p, w, h); for (int c = 0; c < 2; c++) by[k].c[c] = (q.c[c] - at->c[c]) / NUDGE; }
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
    for (size_t i = 0; i < w * h; i++) { const bool a_ = AT(rim.on, i), b_ = AT(goal->on, i); both += a_ && b_; any += a_ || b_; }
    o.meets = (float)both / (float)(any ? any : 1);
    if (!both || !rim.line.n || !goal->line.n) { o.sums.cost = 1e9; o.off = 1.f; mem_close(&own); return o; }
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
                const uint32_t to = AT(rim.near, goal->line.p[i]);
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
/// How alike what lies within both outlines is: fine light and dark (creases, holes, marks, never the lamps) at the same places. -1 to 1.
static float marks_meet(const BodyOf *b, const Mesh *s, const AimShape *shape, const AimCam *a, const CutOf *cut, const Rgbas *px, unsigned threads) {
    Mem own;
    mem_open(&own);
    const size_t h = 280, w = place((double)roundf((float)cut->w * 280.f / (float)cut->h)), n = w * h;
    const SeeCam cam = {aim_eye(a, shape, (float)w / (float)h), {0.f, 0.f}};
    const SeePhoto mine = see_photo(&own, b, s, &cam, (size_t[2]){w, h}, 1, (SeeLight){0.f, 50.f, 1.f, false}, threads);
    const Rgbas theirs = snap_shrink(&own, cut->w, cut->h, &AT(*px, 0), (size_t[2]){w, h}, threads);
    Flags on = {0};
    Floats of[2] = {{0}, {0}};
    SIZED(&own, on, n);
    for (size_t i = 0; i < n; i++) on.p[i] = mine.px.p[i].c[3] >= 128 && AT(cut->mask, (i / w) * cut->h / h * cut->w + (i % w) * cut->w / w);
    double k[5] = {0.};
    for (int q = 0; q < 2; q++) {
        SIZED(&own, of[q], n);
        for (size_t i = 0; i < n; i++) of[q].p[i] = on.p[i] ? subject_lab(q ? theirs.p[i] : mine.px.p[i]).c[0] : 0.f;
        const Floats few = sides_blur(&own, &of[q], &on, w, h, 1.5f, threads), many = sides_blur(&own, &of[q], &on, w, h, 9.f, threads);
        for (size_t i = 0; i < n; i++) of[q].p[i] = on.p[i] ? few.p[i] - many.p[i] : 0.f;
    }
    for (size_t i = 0; i < n; i++) if (on.p[i]) { const double x = (double)of[0].p[i], y = (double)of[1].p[i]; k[0] += x * x; k[1] += y * y; k[2] += x * y; }
    mem_close(&own);
    return k[0] > 0. && k[1] > 0. ? (float)(k[2] / sqrt(k[0] * k[1])) : 0.f;
}
typedef struct { const Mesh *s; const PhotoEdge *goal; const CutOf *cut; const PhotoAsk *ask; const AimShape *shape; const AimFounds *from; Down *out; float *inner; const BodyOf *b; const Mesh *whole; const Rgbas *px; float loose; int steps; } Many;
static void many_some(void *of, size_t from, size_t to) {
    const Many *x = of;
    for (size_t i = from; i < to; i++) {
        x->out[i] = downhill(x->s, x->goal, x->cut, x->ask, x->from->p[i].a, x->shape->mid, x->shape->reach, x->loose, x->steps, 1);
        if (x->inner) x->inner[i] = aim_inner(x->b, x->whole, x->shape, &x->out[i].a, x->cut, x->px, 1);
    }
}
LIST(Down, Downs);
static bool apart(const AimCam *a, const AimCam *b) { return fabsf(aim_wrap(a->turn - b->turn)) > 12.f || fabsf(a->tilt - b->tilt) > 12.f; }
static PhotoFound told(const Down *d, const PhotoCam *c) { return (PhotoFound){.cam = {d->a, c->mid, c->reach}, .meets = d->meets, .off = d->off}; }
static const size_t FINE = 700;
/// An outline hardly tells how far up or down a thing is seen from, and its lens makes up for the rest: a flat valley. Along that, what lies within is
/// what tells: the tilt at which its marks are where the photograph has them. `marks`: how well they are, there.
typedef struct { Down at; float marks, worth; } Slid;
enum { SLIDES = 7 };
static const float STEP = 4.f;
typedef struct { const Many *x; Slid all[2 * SLIDES + 1]; int end[2]; } Valley;
static Slid there(const Many *x, Down d) {
    Slid o = {.at = d, .marks = marks_meet(x->b, x->whole, x->shape, &d.a, x->cut, x->px, 1)};
    o.worth = o.marks - 60.f * d.off;
    return o;
}
/// Each of two valleys' two ways, from where the outline had it on until it gets worse.
static void valley_some(void *of, size_t from, size_t to) {
    for (size_t q = from; q < to; q++) {
        Valley *v = (Valley *)of + q / 2;
        const Many *x = v->x;
        const int way = q % 2 ? 1 : -1;
        const AimCam start = v->all[SLIDES].at.a;
        Slid best = v->all[SLIDES];
        int k = SLIDES;
        v->end[q % 2] = SLIDES;
        for (int i = SLIDES + way; i >= 0 && i <= 2 * SLIDES; i += way) {
            AimCam a = v->all[i - way].at.a;
            a.tilt = start.tilt + STEP * (float)(i - SLIDES);
            if (fabsf(a.tilt) > 88.f) break;
            v->all[i] = there(x, downhill(x->s, x->goal, x->cut, &(PhotoAsk){x->ask->pairs, {x->ask->hint.turn, {true, a.tilt}, x->ask->hint.lens}, 1.f}, a, x->shape->mid, x->shape->reach, 5.f, 6, 1));
            v->end[q % 2] = i;
            if (v->all[i].worth > best.worth) { best = v->all[i]; k = i; }
            else if (v->all[i].worth < best.worth - 0.02f || way * (i - k) > 1) break;
        }
    }
}
static Slid deepest(const Valley *v) {
    int k = SLIDES;
    for (int i = v->end[0]; i <= v->end[1]; i++) if (v->all[i].worth > v->all[k].worth) k = i;
    // Nothing within that it could go by.
    if (v->all[k].marks < 0.12f || v->all[k].marks < v->all[SLIDES].marks + 0.02f) return v->all[SLIDES];
    Slid best = v->all[k];
    if (k > v->end[0] && k < v->end[1]) {
        const float l = v->all[k - 1].worth, r = v->all[k + 1].worth, bend = l + r - 2.f * best.worth;
        if (bend < -1e-6f) best.at.a.tilt += STEP * withinf(0.5f * (l - r) / bend, -0.5f, 0.5f);
    }
    return best;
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
    if (by_pairs(ask, cut, shape.mid, shape.reach, &own_)) PUSH(&own, few, ((AimFound){0.f, own_}));
    else few = aim_ways(&own, &shape, cut, &NONE, ask->hint, threads);
    const PhotoEdge small = edge_at(&own, cut, 180, threads), fine = edge_at(&own, cut, FINE, threads);
    Downs a = {0}, z = {0};
    Floats in = {0};
    SIZED(&own, a, few.n);
    share(few.n, 1, threads, many_some, &(Many){.s = &light, .goal = &small, .cut = cut, .ask = ask, .shape = &shape, .from = &few, .out = a.p, .loose = 5.f, .steps = 14});
    // The best four that are not one.
    while (two.n < 4) {
        size_t k = SIZE_MAX;
        for (size_t i = 0; i < a.n; i++) {
            bool new_ = a.p[i].cost < 1e8;
            for (size_t j = 0; j < two.n; j++) new_ &= apart(&two.p[j].a, &a.p[i].a);
            if (new_ && (k == SIZE_MAX || a.p[i].cost < a.p[k].cost)) k = i;
        }
        if (k == SIZE_MAX) break;
        PUSH(&own, two, ((AimFound){0.f, a.p[k].a}));
    }
    const bool is = two.n > 0;
    if (is) {
        const PhotoEdge mid = edge_at(&own, cut, 300, threads);
        SIZED(&own, z, two.n);
        SIZED(&own, in, two.n);
        share(two.n, 1, threads, many_some, &(Many){&light, &mid, cut, ask, &shape, &two, z.p, in.p, b, s, px, 4.f, 10});
        // A camera fits by its outline first; what is within tells a front from a back.
        size_t best = 0;
#define WORTH(i) (z.p[i].off * 6.f - z.p[i].meets - 0.25f * in.p[i])
        for (size_t i = 1; i < z.n; i++) if (WORTH(i) < WORTH(best)) best = i;
        size_t other = SIZE_MAX;
        for (size_t i = 0; i < z.n; i++) if (i != best && apart(&z.p[i].a, &z.p[best].a) && (other == SIZE_MAX || z.p[i].off < z.p[other].off)) other = i;
        bool two_ = other != SIZE_MAX && !ask->hint.turn.is && ask->pairs->n < 4 && z.p[other].off < z.p[best].off * 1.35f + 0.0007f;
        PhotoAsk then = *ask;
        Down go = z.p[best];
        if (ask->pairs->n < 4 && !ask->hint.tilt.is) {
            const Many x = {&light, &mid, cut, ask, &shape, NULL, NULL, NULL, b, s, px, 5.f, 6};
            Valley v[2] = {{.x = &x}, {.x = &x}};
            for (int q = 0; q < (two_ ? 2 : 1); q++) v[q].all[SLIDES] = there(&x, q ? z.p[other] : go);
            share(two_ ? 4 : 2, 1, threads, valley_some, v);
            const Slid s_[2] = {deepest(&v[0]), deepest(&v[two_ ? 1 : 0])};
            // Two sides whose outlines are alike differ within.
            const bool swap = two_ && s_[1].marks > s_[0].marks + 0.1f;
            if (swap) { const size_t t = best; best = other; other = t; }
            two_ = two_ && fabsf(s_[1].marks - s_[0].marks) < 0.1f;
            if (fabsf(s_[swap].at.a.tilt - z.p[best].a.tilt) > 0.01f) { then.hint.tilt = (MaybeF){true, s_[swap].at.a.tilt}; then.stiff = 1.f; }
            go = s_[swap].at;
        }
        const Down d = downhill(s, &fine, cut, &then, go.a, shape.mid, shape.reach, 5.f, 14, threads);
        *out = told(&d, &at);
        if (two_) { out->is = true; out->other = z.p[other].a; out->other_off = z.p[other].off; }
        // Turned on a lathe it is the same from every side: then it is seen from the front.
        bool round_ = z.n > 2 && !ask->hint.turn.is && !ask->pairs->n;
        for (size_t i = 0; i < z.n; i++) round_ &= z.p[i].off < z.p[best].off * 1.2f + 0.0005f;
        if (round_) {
            AimCam front = out->cam.aim;
            front.turn = 0.f;
            const Down f = downhill(s, &fine, cut, &(PhotoAsk){ask->pairs, {{true, 0.f}, ask->hint.tilt, ask->hint.lens}, 0.f}, front, shape.mid, shape.reach, 5.f, 8, threads);
            if (f.off < out->off * 1.05f + 0.0002f) { *out = told(&f, &at); out->is = false; }
        }
        out->cam.aim.turn = aim_wrap(out->cam.aim.turn);
        // Going on downhill it may have come to where the other one is.
        out->is = out->is && apart(&out->cam.aim, &out->other);
#undef WORTH
    }
    mem_close(&own);
    return is;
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
