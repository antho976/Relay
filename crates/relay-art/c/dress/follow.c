// Bones and weights that follow cloth where it was simulated: both fitted to all its points over all its clips at once. src/rig/follow.rs in C,
// and swing.rs's `turned`.
#include "dress/in.h"
#include "dress/swing.h"

enum { MANY = 8, TRIED = 14, TELL = 9000 };       // how many bones a point hangs on, of how many tried; about how many points tell the bones where to go
static const double ALIKE = 4., HOLD = 3e-5;      // how much more it is asked to be off as its neighbours are than to be near
static const float NEXT = 0.01f;                  // how far the next one is for that, on a grown body

static void rows(const double q[4], double r[3][3]) {
    double x = q[0], y = q[1], z = q[2], w = q[3];
    double o[3][3] = {{1. - 2. * (y * y + z * z), 2. * (x * y - z * w), 2. * (x * z + y * w)}, {2. * (x * y + z * w), 1. - 2. * (x * x + z * z), 2. * (y * z - x * w)}, {2. * (x * z - y * w), 2. * (y * z + x * w), 1. - 2. * (x * x + y * y)}};
    memcpy(r, o, sizeof o);
}
Quat follow_turned(const double a[3][3], Quat from) {
    double q[4];
    for (int i = 0; i < 4; i++) q[i] = (double)from.c[i];
    for (int turn = 0; turn < 30; turn++) {
        double r[3][3], d = 0.;
        rows(q, r);
        D3 w = d3(0., 0., 0.);
        for (int k = 0; k < 3; k++) {
            D3 c = d3(r[0][k], r[1][k], r[2][k]), e = d3(a[0][k], a[1][k], a[2][k]), x = dcross(c, e);
            for (int i = 0; i < 3; i++) w.c[i] += x.c[i];
            d += c.c[0] * e.c[0] + c.c[1] * e.c[1] + c.c[2] * e.c[2];
        }
        double by[3];
        for (int i = 0; i < 3; i++) by[i] = w.c[i] / (fabs(d) + 1e-12);
        double l = sqrt(by[0] * by[0] + by[1] * by[1] + by[2] * by[2]);
        if (l < 1e-7) break;
        double s = sin(l / 2.), c = cos(l / 2.);
        double t[4] = {by[0] / l * s, by[1] / l * s, by[2] / l * s, c};
        double n[4] = {t[3] * q[0] + t[0] * q[3] + t[1] * q[2] - t[2] * q[1], t[3] * q[1] - t[0] * q[2] + t[1] * q[3] + t[2] * q[0], t[3] * q[2] + t[0] * q[1] - t[1] * q[0] + t[2] * q[3], t[3] * q[3] - t[0] * q[0] - t[1] * q[1] - t[2] * q[2]};
        double sum = -0.;
        for (int i = 0; i < 4; i++) sum += n[i] * n[i];
        sum = sqrt(sum);
        for (int i = 0; i < 4; i++) q[i] = n[i] / sum;
    }
    return (Quat){{(float)q[0], (float)q[1], (float)q[2], (float)q[3]}};
}

// ---- how cloth turned
static void ups(Mem *m, V3s x, Tris tris, V3s *n) {
    SIZED(m, *n, x.n);
    FILL(*n, v3(0.f, 0.f, 0.f));
    for (size_t t = 0; t < tris.n; t++) {
        Tri3 c = tri_at(x, tris.p[t]);
        V3 d = side_out(&c);
        for (int k = 0; k < 3; k++) { V3 *o = &AT(*n, tris.p[t].v[k]); *o = add(*o, d); }
    }
    for (size_t i = 0; i < n->n; i++) n->p[i] = unit(n->p[i]);
}
FollowTurns follow_turns(Mem *m, V3s rest, Tris tris) {
    FollowTurns o = {0};
    IdsList r = dress_round(m, tris, rest.n);
    SIZED(m, o.near, r.n);
    for (size_t v = 0; v < r.n; v++) {
        Ids n = {0};
        for (size_t i = 0; i < r.p[v].n; i++) if (r.p[v].p[i] != v) PUSH(m, n, r.p[v].p[i]);
        for (size_t i = 0; i < r.p[v].n; i++) {
            Ids of = AT(r, r.p[v].p[i]);
            for (size_t j = 0; j < of.n; j++) if (of.p[j] != v) PUSH(m, n, of.p[j]);
        }
        id_set(&n);
        o.near.p[v] = n;
    }
    ups(m, rest, tris, &o.up);
    return o;
}
static inline void put(double a[3][3], V3 p, V3 q, float w) { for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) a[r][c] += (double)(q.c[r] * p.c[c] * w); }
static inline V3 flat_on(V3 e, V3 up) { return unit(sub(e, mul(up, dot(e, up)))); }
typedef struct { const FollowTurns *t; V3s rest, x, up; Xfs out; } TurnsAt;
static void turns_at(void *of, size_t from, size_t to) {
    TurnsAt *o = of;
    for (size_t v = from; v < to; v++) {
        Ids near = AT(o->t->near, v);
        V3 x = AT(o->x, v), rest = AT(o->rest, v);
        if (!near.n) { Trs t = trs_at(sub(x, rest)); AT(o->out, v) = trs_xf(&t); continue; }
        double a[3][3] = {{0}};
        float sum = 0.f;
        for (size_t i = 0; i < near.n; i++) {
            V3 p = sub(AT(o->rest, near.p[i]), rest), q = sub(AT(o->x, near.p[i]), x);
            put(a, p, q, 1.f / mostf(dot(p, p), 1e-5f));
            sum += 1.f;
        }
        V3 was = AT(o->t->up, v), up = AT(o->up, v);
        put(a, was, up, sum * 0.5f);
        // From a turn that is near enough: its way out first, then one side of it about that.
        Quat q = quat_between(was, up);
        uint32_t first = near.p[0];
        Quat r = follow_turned((const double(*)[3])a, quat_mul(quat_between(flat_on(quat_turn(q, sub(AT(o->rest, first), rest)), up), flat_on(sub(AT(o->x, first), x), up)), q));
        Trs t = {sub(x, quat_turn(r, rest)), r, {{1.f, 1.f, 1.f}}};
        AT(o->out, v) = trs_xf(&t);
    }
}
void follow_turns_at(Mem *m, const FollowTurns *t, V3s rest, Tris tris, V3s x, unsigned threads, Xfs *out) {
    Mem own;
    mem_open(&own);
    SIZED(m, *out, x.n);
    TurnsAt o = {t, rest, x, {0}, *out};
    ups(&own, x, tris, &o.up);
    share(x.n, 256, threads, turns_at, &o);
    mem_close(&own);
}
V3 follow_goes(V3 p, const GoesBys *by, const Xf *turns) {
    float sum = -0.f;
    for (size_t i = 0; i < by->n; i++) sum += by->p[i].by;
    sum = mostf(sum, 1e-9f);
    V3 s = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < by->n; i++) s = add(s, mul(xf_point(&turns[by->p[i].v], p), by->p[i].by / sum));
    return s;
}

// ---- the fit
void follow_tell(Mem *m, FollowFit *f) {
    size_t is = 0;
    for (size_t i = 0; i < f->share.n; i++) is += f->share.p[i] > 0.f;
    size_t step = is / TELL ? is / TELL : 1;
    if (!f->on.n) { ZEROES(m, f->on, f->above.n); ZEROES(m, f->told, f->above.n); }
    for (size_t b = 0; b < f->on.n; b++) f->on.p[b].n = f->told.p[b].n = 0;
    for (size_t i = 0; i < f->w.n; i += step) for (size_t k = 0; k < f->w.p[i].n; k++) {
        Share x = f->w.p[i].p[k];
        if (x.bone >= f->body && x.by > 1e-4f) { PUSH(m, AT(f->on, x.bone - f->body), x); PUSH(m, AT(f->told, x.bone - f->body), (uint32_t)i); }
    }
}
static inline V3 by_bone(const FollowFit *f, Xfs by, Pose own, uint16_t b, V3 p) { return b < f->body ? xf_point(&AT(by, b), p) : trs_point(&AT(own, b - f->body), p); }
static V3 one(const FollowFit *f, size_t v, Xfs by, Pose own) {
    V3 s = v3(0.f, 0.f, 0.f), p = AT(f->rest, v);
    const Shares *w = &AT(f->w, v);
    for (size_t i = 0; i < w->n; i++) s = add(s, mul(by_bone(f, by, own, w->p[i].bone, p), w->p[i].by));
    return s;
}
typedef struct { const FollowFit *f; Xfs by; Pose own; V3s out; } FitAt;
static void fit_at(void *of, size_t from, size_t to) { FitAt *o = of; for (size_t v = from; v < to; v++) AT(o->out, v) = one(o->f, v, o->by, o->own); }
void follow_at(const FollowFit *f, Xfs by, Pose own, unsigned threads, V3s out) { FitAt o = {f, by, own, out}; share(f->rest.n, 1024, threads, fit_at, &o); }

void follow_bones(const FollowFit *f, FollowPose *p, size_t times, V3s now) {
    FILL(now, v3(0.f, 0.f, 0.f));
    for (size_t b = 0; b < f->told.n; b++) for (size_t k = 0; k < f->told.p[b].n; k++) {
        uint32_t i = f->told.p[b].p[k];
        if (is_zero(AT(now, i))) now.p[i] = one(f, i, p->by, p->own);
    }
    Mem own;
    mem_open(&own);
    V3s goal = {0};
    for (size_t turn = 0; turn < times; turn++) for (size_t b = 0; b < f->on.n; b++) {
        const Ids *at = &f->told.p[b];
        const Shares *on = &f->on.p[b];
        size_t above = AT(f->above, b);
        Trs up = above == NO_BONE ? trs_of(&AT(p->by, f->holder)) : AT(p->own, above);
        if (!at->n) { AT(p->own, b) = up; continue; }
        Trs was = AT(p->own, b);
        float sum = -0.f;
        for (size_t i = 0; i < on->n; i++) sum += on->p[i].by * on->p[i].by;
        // Held a little to what it hangs from, for one with hardly any points on it.
        float hold = sum * 0.003f + 1e-3f;
        V3 mid = AT(f->middle, b), p0 = mul(mid, hold), q0 = mul(trs_point(&up, mid), hold);
        SIZED(&own, goal, at->n);
        for (size_t j = 0; j < at->n; j++) { uint32_t i = at->p[j]; goal.p[j] = add(sub(AT(p->to, i), AT(now, i)), mul(trs_point(&was, AT(f->rest, i)), on->p[j].by)); }
        for (size_t j = 0; j < at->n; j++) { float k = on->p[j].by; p0 = add(p0, mul(AT(f->rest, at->p[j]), k * k)); q0 = add(q0, mul(goal.p[j], k)); }
        p0 = mul(p0, 1.f / (sum + hold));
        q0 = mul(q0, 1.f / (sum + hold));
        double a[3][3] = {{0}};
        for (size_t j = 0; j < at->n; j++) {
            float k = on->p[j].by;
            V3 x = mul(sub(AT(f->rest, at->p[j]), p0), k), y = sub(goal.p[j], mul(q0, k));
            for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) a[r][c] += (double)(y.c[r] * x.c[c]);
        }
        for (int j = 0; j < 3; j++) {
            V3 e = v3(j == 0, j == 1, j == 2);
            e = mul(e, 0.06f * sqrtf(hold));
            V3 y = quat_turn(up.r, e);
            for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) a[r][c] += (double)(y.c[r] * e.c[c]);
        }
        Quat r = follow_turned((const double(*)[3])a, was.r);
        Trs new_ = {sub(q0, quat_turn(r, p0)), r, {{1.f, 1.f, 1.f}}};
        for (size_t j = 0; j < at->n; j++) { uint32_t i = at->p[j]; V3 q = AT(f->rest, i); AT(now, i) = add(AT(now, i), mul(sub(trs_point(&new_, q), trs_point(&was, q)), on->p[j].by)); }
        p->own.p[b] = new_;
    }
    mem_close(&own);
}

typedef struct { uint16_t bone; double by; } Much;
LIST(Much, Muches);
typedef struct { float d; uint16_t bone; } Close;
LIST(Close, Closes);
static int most_first(const void *a, const void *b) { const Much *x = a, *y = b; int c = order64(y->by, x->by); return c ? c : (x->bone > y->bone) - (x->bone < y->bone); }
static int close_first(const void *a, const void *b) { const Close *x = a, *y = b; int32_t p = rank(x->d), q = rank(y->d); return p != q ? (p > q) - (p < q) : (x->bone > y->bone) - (x->bone < y->bone); }
static int down_first(const void *a, const void *b) { return order64(*(const double *)b, *(const double *)a); }
/// The shares `w`, none below nothing and 1 together, for which `w'Mw + hold |w - own|^2` is least: by steps down it, each back onto what shares may be.
static void shares(const double *m, const double *own, size_t n, double hold, double *w) {
    double steep = 0.;
    for (size_t i = 0; i < n; i++) { double s = -0.; for (size_t j = 0; j < n; j++) s += fabs(m[i * n + j]); steep = most(steep, s); }
    steep += hold;
    copy(w, own, n * sizeof *w);
    if (steep <= 0.) return;
    double y[TRIED], next[TRIED], s[TRIED], t = 1.;
    copy(y, own, n * sizeof *y);
    for (int turn = 0; turn < 120; turn++) {
        for (size_t i = 0; i < n; i++) { double sum = -0.; for (size_t j = 0; j < n; j++) sum += m[i * n + j] * y[j]; next[i] = y[i] - (sum + hold * (y[i] - own[i])) / steep; }
        copy(s, next, n * sizeof *s);
        qsort(s, n, sizeof *s, down_first);
        double sum = 0., by = 0.;
        for (size_t i = 0; i < n; i++) { sum += s[i]; double x = (sum - 1.) / (double)(i + 1); if (s[i] - x > 0.) by = x; }
        for (size_t i = 0; i < n; i++) next[i] = most(next[i] - by, 0.);
        double u = (1. + sqrt(1. + 4. * t * t)) / 2., top = 0.;
        for (size_t i = 0; i < n; i++) top = most(top, fabs(next[i] - w[i]));
        for (size_t i = 0; i < n; i++) y[i] = next[i] + (t - 1.) / u * (next[i] - w[i]);
        copy(w, next, n * sizeof *w);
        t = u;
        if (top < 1e-5) break;
    }
}
typedef struct { Mem *m; const FollowFit *f; FollowPoses poses; const V3s *off; SharesList out; } Weigh;
static void best(const Weigh *o, size_t v, Floats next, float sum, double alike, Much *from, size_t n, double hold) {
    if (!n) return;
    const FollowFit *f = o->f;
    Ids near = AT(*f->near, v);
    double m[TRIED * TRIED] = {0}, own[TRIED] = {0}, got[TRIED] = {0};
    V3 rest = AT(f->rest, v), each[TRIED], less[TRIED];
    for (size_t p = 0; p < o->poses.n; p++) {
        const FollowPose *q = &o->poses.p[p];
        V3 mean = v3(0.f, 0.f, 0.f), to = AT(q->to, v);
        for (size_t i = 0; i < near.n; i++) mean = add(mean, mul(AT(o->off[p], near.p[i]), next.p[i] / sum));
        for (size_t i = 0; i < n; i++) { each[i] = sub(by_bone(f, q->by, q->own, from[i].bone, rest), to); less[i] = sub(each[i], mean); }
        for (size_t i = 0; i < n; i++) for (size_t j = 0; j <= i; j++) m[i * n + j] += (double)dot(each[i], each[j]) + alike * (double)dot(less[i], less[j]);
    }
    for (size_t i = 0; i < n; i++) for (size_t j = 0; j < i; j++) m[j * n + i] = m[i * n + j];
    double s = -0.;
    for (size_t i = 0; i < n; i++) s += from[i].by;
    s = most(s, 1e-9);
    for (size_t i = 0; i < n; i++) own[i] = from[i].by / s;
    shares(m, own, n, hold * (double)o->poses.n, got);
    for (size_t i = 0; i < n; i++) from[i].by = got[i];
}
static void weigh(void *of, size_t a, size_t b) {
    Weigh *o = of;
    const FollowFit *f = o->f;
    Mem own;
    mem_open(&own);
    Floats next = {0};
    Muches from = {0};
    Closes by = {0};
    for (size_t v = a; v < b; v++) {
        Shares *out = &AT(o->out, v);
        out->n = 0;
        const Shares *bare = &AT(f->own, v);
        float k = AT(f->share, v);
        if (k <= 0.f) { for (size_t i = 0; i < bare->n; i++) PUSH(o->m, *out, bare->p[i]); continue; }
        // The nearer the next one is the more alike they go: a millimetre of hem is not to be drawn out to ten.
        Ids near = AT(*f->near, v);
        V3 rest = AT(f->rest, v);
        float sum = -0.f;
        SIZED(&own, next, near.n);
        for (size_t i = 0; i < near.n; i++) sum += next.p[i] = 1.f / mostf(len(sub(AT(f->rest, near.p[i]), rest)), NEXT * 0.05f);
        sum = mostf(sum, 1e-9f);
        double alike = ALIKE * (double)withinf(sum * NEXT / (float)(near.n ? near.n : 1), 1.f, 20.f);
        from.n = 0;
        for (size_t i = 0; i <= near.n; i++) {
            const Shares *w = &AT(f->w, i < near.n ? near.p[i] : v);
            for (size_t j = 0; j < w->n; j++) {
                size_t at = 0;
                while (at < from.n && from.p[at].bone != w->p[j].bone) at++;
                if (at < from.n) from.p[at].by += (double)w->p[j].by; else PUSH(&own, from, (Much){w->p[j].bone, (double)w->p[j].by});
            }
        }
        if (from.n) qsort(from.p, from.n, sizeof *from.p, most_first);
        if (from.n > TRIED) from.n = TRIED;
        if (from.n < TRIED) {
            SIZED(&own, by, f->middle.n);
            for (size_t i = 0; i < by.n; i++) by.p[i] = (Close){len(sub(f->middle.p[i], rest)), (uint16_t)(f->body + i)};
            if (by.n) qsort(by.p, by.n, sizeof *by.p, close_first);
            for (size_t i = 0; i < by.n && from.n < TRIED; i++) {
                size_t at = 0;
                while (at < from.n && from.p[at].bone != by.p[i].bone) at++;
                if (at == from.n) PUSH(&own, from, (Much){by.p[i].bone, 0.});
            }
        }
        best(o, v, next, sum, alike, from.p, from.n, HOLD);
        if (from.n) qsort(from.p, from.n, sizeof *from.p, most_first);
        size_t n = from.n < MANY ? from.n : MANY;
        best(o, v, next, sum, alike, from.p, n, HOLD * 0.3);
        for (size_t i = 0; i < n; i++) if (from.p[i].by > 1e-3) PUSH(o->m, *out, (Share){from.p[i].bone, (float)from.p[i].by * k});
        if (k < 1.f) for (size_t i = 0; i < bare->n; i++) share_more(o->m, out, bare->p[i].bone, bare->p[i].by * (1.f - k));
        float s = shares_sum(out);
        for (size_t i = 0; i < out->n; i++) out->p[i].by /= s;
    }
    mem_close(&own);
}
typedef struct { const FollowFit *f; FollowPoses poses; size_t times; V3s *off; } Posing;
static void posing(void *of, size_t a, size_t b) {
    Posing *o = of;
    Mem own;
    mem_open(&own);
    V3s now = {0};
    SIZED(&own, now, o->f->rest.n);
    for (size_t p = a; p < b; p++) follow_bones(o->f, &o->poses.p[p], o->times, now);
    mem_close(&own);
}
static void offs(void *of, size_t a, size_t b) {
    Posing *o = of;
    for (size_t p = a; p < b; p++) {
        const FollowPose *q = &o->poses.p[p];
        follow_at(o->f, q->by, q->own, 1, o->off[p]);
        for (size_t v = 0; v < o->off[p].n; v++) o->off[p].p[v] = sub(o->off[p].p[v], AT(q->to, v));
    }
}
void follow_fit(Mem *m, FollowFit *f, FollowPoses poses, size_t passes) {
    Mem own;
    mem_open(&own);
    FrameAts off = {0};
    ZEROES(&own, off, poses.n);
    for (size_t p = 0; p < poses.n; p++) SIZED(&own, off.p[p], f->rest.n);
    SharesList spare = {0};
    ZEROES(m, spare, f->rest.n);
    for (size_t pass = 0; pass < passes; pass++) {
        Posing o = {f, poses, pass ? 4 : 10, off.p};
        share(poses.n, 1, f->threads, posing, &o);
        share(poses.n, 1, f->threads, offs, &o);
        Weigh w = {m, f, poses, off.p, spare};
        share(f->rest.n, 64, f->threads, weigh, &w);
        SharesList was = f->w;
        f->w = spare;
        if (pass) spare = was; else { spare = (SharesList){0}; ZEROES(m, spare, f->rest.n); }      // the first are the caller's own
        follow_tell(m, f);
    }
    mem_close(&own);
}

// ---- shapes
typedef struct { double by; const double *way; size_t was; } Own;
static int long_first(const void *a, const void *b) { const Own *x = a, *y = b; int c = order64(y->by, x->by); return c ? c : (x->was > y->was) - (x->was < y->was); }
LIST(Own, Owns);
/// A symmetric matrix's own ways and how long it is along each, the longest first.
static Owns eigen(Mem *m, double *a, size_t n) {
    Reals v = {0};
    ZEROES(m, v, n * n);
    for (size_t i = 0; i < n; i++) v.p[i * n + i] = 1.;
    double all = -0.;
    for (size_t i = 0; i < n * n; i++) all += a[i] * a[i];
    all = most(all, 1e-300);
    for (int turn = 0; turn < 30; turn++) {
        double off = 0.;
        for (size_t p = 0; p < n; p++) for (size_t q = p + 1; q < n; q++) {
            double x = a[p * n + q];
            off += x * x;
            if (x * x < all * 1e-24) continue;
            double by = (a[q * n + q] - a[p * n + p]) / (2. * x), t = (by < 0. ? -1. : 1.) / (fabs(by) + sqrt(by * by + 1.)), c = 1. / sqrt(t * t + 1.), s = t * c;
            // The matrix is as its other half: rows are changed as they lie in memory, columns after them.
            for (size_t k = 0; k < n; k++) { double x_ = a[p * n + k], y = a[q * n + k]; a[p * n + k] = c * x_ - s * y; a[q * n + k] = s * x_ + c * y; }
            for (size_t k = 0; k < n; k++) { double x_ = a[k * n + p], y = a[k * n + q]; a[k * n + p] = c * x_ - s * y; a[k * n + q] = s * x_ + c * y; }
            for (size_t k = 0; k < n; k++) { double x_ = v.p[p * n + k], y = v.p[q * n + k]; v.p[p * n + k] = c * x_ - s * y; v.p[q * n + k] = s * x_ + c * y; }
        }
        if (off < all * 1e-16) break;
    }
    Owns o = {0};
    SIZED(m, o, n);
    for (size_t i = 0; i < n; i++) o.p[i] = (Own){a[i * n + i], v.p + i * n, i};
    if (n) qsort(o.p, n, sizeof *o.p, long_first);
    return o;
}
typedef struct { FrameAts moves; double *m; Floats k; V3s out; } Shaping;
static void halves(void *of, size_t from, size_t to) {
    Shaping *o = of;
    size_t n = o->moves.n;
    for (size_t a = from; a < to; a++) for (size_t b = 0; b <= a; b++) {
        V3s x = o->moves.p[a], y = o->moves.p[b];
        size_t many = x.n < y.n ? x.n : y.n;
        double sum = -0.;
        for (size_t i = 0; i < many; i++) { double s = -0.; for (int c = 0; c < 3; c++) s += (double)x.p[i].c[c] * (double)y.p[i].c[c]; sum += s; }
        o->m[a * n + b] = o->m[b * n + a] = sum;
    }
}
static void shaped(void *of, size_t from, size_t to) {
    Shaping *o = of;
    for (size_t v = from; v < to; v++) {
        V3 s = v3(0.f, 0.f, 0.f);
        for (size_t i = 0; i < o->moves.n; i++) s = add(s, mul(AT(o->moves.p[i], v), o->k.p[i]));
        AT(o->out, v) = s;
    }
}
void follow_shapes(Mem *mem, FrameAts moves, float left, size_t most_, unsigned threads, FrameAts *all, FloatsList *much) {
    size_t n = moves.n, points = n ? moves.p[0].n : 0;
    Mem own;
    mem_open(&own);
    Reals m = {0};
    ZEROES(&own, m, n * n);
    Shaping o = {.moves = moves, .m = m.p};
    share(n, 4, threads, halves, &o);
    Owns by = eigen(&own, m.p, n);
    double over = -0.;
    for (size_t i = 0; i < by.n; i++) over += most(by.p[i].by, 0.);
    double near = (double)left * (double)left * (double)(n * points);
    *all = (FrameAts){0};
    *much = (FloatsList){0};
    ZEROES(mem, *much, n);
    SIZED(&own, o.k, n);
    for (size_t i = 0; i < by.n && i < most_; i++) {
        double l = by.p[i].by, top = 0.;
        if (over <= near || l <= 1e-12) break;
        over -= l;
        for (size_t k = 0; k < n; k++) top = most(top, fabs(by.p[i].way[k]));
        for (size_t k = 0; k < n; k++) o.k.p[k] = (float)(by.p[i].way[k] * top);
        o.out = (V3s){0};
        SIZED(mem, o.out, points);
        share(points, 1024, threads, shaped, &o);
        PUSH(mem, *all, o.out);
        for (size_t k = 0; k < n; k++) PUSH(mem, much->p[k], (float)(by.p[i].way[k] / top));
    }
    mem_close(&own);
}
