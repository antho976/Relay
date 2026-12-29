// The smooth sheet the folds of sewn cloth stand on: from its line down over all that is worn there, out by its flare, along the floor where
// it is that long; or between two rings on one limb. The first half of src/cloth/sew.rs in C.
#include "cloth/sew.h"
#include "cloth/in.h"

enum { N = SEW_ROUND };
static const double STEP = 0.005, PI = 3.14159265358979323846264338327950288;
static D3 mix(D3 a, D3 b, double t) { return dadd(a, dmul(dsub(b, a), t)); }
static size_t in_range(double x, size_t most_) { size_t n = place(x); return n > most_ ? most_ : n; }
/// How many of a rising list are no more than `x`, kept between 1 and `high`.
static size_t past(const Reals *l, double x, size_t high) {
    size_t lo = 0, hi = l->n;
    while (lo < hi) { size_t mid = lo + (hi - lo) / 2; if (AT(*l, mid) <= x) lo = mid + 1; else hi = mid; }
    return lo < 1 ? 1 : lo > high ? high : lo;
}

// ------------------------------------------------------------------ what a piece goes round

/// The middle of a limb or of the body, by metres along it.
typedef struct { D3s at, way, x; double from; } Axis;
static D3 square(D3 v, D3 w) { return dunit(dsub(v, dmul(w, ddot(v, w)))); }
/// Through `p`, its first point `from` metres along it, and on past both ends.
static Axis through(Mem *m, D3s p, double from, double to) {
    Reals far = {0};
    PUSH(m, far, 0.);
    for (size_t i = 1; i < p.n; i++) { double d = AT(far, i - 1) + dlen(dsub(AT(p, i), AT(p, i - 1))); PUSH(m, far, d); }
    double whole_ = AT(far, far.n - 1), soft = least(0.02, whole_ * 0.1);
    size_t n = place(most(ceil((to - from) / STEP), 2.));
    Axis o = {.from = from};
    for (size_t i = 0; i <= n; i++) {
        // Its bends are round.
        double s = from + (double)i * STEP;
        D3 sum = d3(0., 0., 0.);
        for (int k = -3; k <= 3; k++) {
            double at = s + (double)k * soft / 3.;
            size_t j = past(&far, at, far.n - 1);
            sum = dadd(sum, mix(AT(p, j - 1), AT(p, j), (at - AT(far, j - 1)) / most(AT(far, j) - AT(far, j - 1), 1e-9)));
        }
        PUSH(m, o.at, dmul(sum, 1. / 7.));
    }
    for (size_t i = 0; i <= n; i++) PUSH(m, o.way, dunit(dsub(AT(o.at, i < n ? i + 1 : n), AT(o.at, i ? i - 1 : 0))));
    // Its first way across is behind, turned no more than the axis itself does.
    PUSH(m, o.x, square(fabs(AT(o.way, 0).c[1]) > 0.9 ? d3(0., 0., 1.) : d3(0., 1., 0.), AT(o.way, 0)));
    for (size_t i = 1; i <= n; i++) { D3 x = square(AT(o.x, i - 1), AT(o.way, i)); PUSH(m, o.x, x); }
    return o;
}
static D3 on(const Axis *a, double s, D3 *w, D3 *x) {
    double i = within((s - a->from) / STEP, 0., (double)(a->at.n - 1) - 1e-9);
    size_t k = place(i);
    double t = i - trunc(i);
    *w = dunit(mix(AT(a->way, k), AT(a->way, k + 1), t));
    *x = dunit(mix(AT(a->x, k), AT(a->x, k + 1), t));
    return mix(AT(a->at, k), AT(a->at, k + 1), t);
}
/// The way out of it at an angle.
static D3 out_of(const Axis *a, double angle, double s) { D3 w, x; (void)on(a, s, &w, &x); return dadd(dmul(x, cos(angle)), dmul(dcross(w, x), sin(angle))); }
static D3 put(const Axis *a, double angle, double s, double r) { D3 w, x, c = on(a, s, &w, &x); return dadd(c, dmul(out_of(a, angle, s), r)); }
/// A place by it: its angle, how far along and how far off.
static D3 by_axis(const Axis *a, D3 p) {
    size_t k = 0;
    double best = 0.;
    for (size_t i = 0; i < a->at.n; i++) { double d = dlen(dsub(p, AT(a->at, i))); if (!i || order64(d, best) < 0) { best = d; k = i; } }
    double s = a->from + (double)k * STEP + ddot(dsub(p, AT(a->at, k)), AT(a->way, k));
    D3 w, x, c = on(a, s, &w, &x), d = dsub(p, c);
    d = dsub(d, dmul(w, ddot(d, w)));
    return d3(atan2(ddot(d, dcross(w, x)), ddot(d, x)), s, dlen(d));
}

// ------------------------------------------------------------------ the body

bool sew_bone(const SewBody *b, const char *name, D3 *out) { for (size_t i = 0; i < b->names.n; i++) if (named(AT(b->names, i), name)) { *out = AT(b->at, i); return true; } return false; }
D3s sew_line(Mem *m, const SewBody *b, SewPart p) {
    static const char *const OF[4][2][4] = {{{"pelvis", "spine_01", "spine_03", "spine_05"}, {"pelvis", "spine_01", "spine_03", "spine_05"}}, {{"neck_01", "head", NULL, NULL}, {"neck_01", "head", NULL, NULL}},
        {{"upperarm_r", "lowerarm_r", "hand_r", NULL}, {"upperarm_l", "lowerarm_l", "hand_l", NULL}}, {{"thigh_r", "calf_r", "foot_r", NULL}, {"thigh_l", "calf_l", "foot_l", NULL}}};
    D3s o = {0};
    D3 at;
    for (int i = 0; i < 4; i++) { const char *n = OF[p.on][!(p.side < 0.)][i]; if (n && sew_bone(b, n, &at)) PUSH(m, o, at); }
    return o;
}
/// What `p` is on: the bones it is nearest to.
SewPart sew_part(Mem *m, const SewBody *b, D3 p) {
    static const SewPart ALL[6] = {{ON_TRUNK, 0.}, {ON_NECK, 0.}, {ON_ARM, 1.}, {ON_ARM, -1.}, {ON_LEG, 1.}, {ON_LEG, -1.}};
    SewPart o = ALL[0];
    double best = 0.;
    for (int i = 0; i < 6; i++) {
        D3s l = sew_line(m, b, ALL[i]);
        double far = MOST;
        for (size_t k = 0; k + 1 < l.n; k++) {
            D3 a = AT(l, k), e = dsub(AT(l, k + 1), a);
            double t = within(ddot(dsub(p, a), e) / most(ddot(e, e), 1e-9), 0., 1.);
            far = least(far, dlen(dsub(p, dadd(a, dmul(e, t)))));
        }
        if (!i || order64(far, best) < 0) { best = far; o = ALL[i]; }
    }
    return o;
}
/// What is no farther than this from the middle of the neck.
Bvh sew_throat(Mem *m, const SewBody *b, double far) {
    D3s l = sew_line(m, b, (SewPart){ON_NECK, 0.});
    Tri3s keep = {0};
    double k = l.n > 1 ? dlen(dsub(AT(l, 1), AT(l, 0))) / 0.12 : 1.;
    for (size_t t = 0; t + 2 < b->tris.corners.n; t += 3) {
        Tri3 v;
        bool near = true;
        for (size_t c = 0; c < 3; c++) {
            v.p[c] = AT(b->tris.at, AT(b->tris.corners, t + c));
            if (l.n < 2) continue;
            D3 w = dunit(dsub(AT(l, 1), AT(l, 0))), d = dsub(wide(v.p[c]), AT(l, 0));
            near &= dlen(dsub(d, dmul(w, ddot(d, w)))) < far * within(k, 0.5, 4.);
        }
        if (near) PUSH(m, keep, v);
    }
    return bvh_new(m, keep, b->threads);
}
static bool starts(const char *s, const char *with) { return !strncmp(s, with, strlen(with)); }
/// The skin of a part and all that is worn on it. Of the trunk, without the arms past the shoulder: hands hang beside the hips.
Bvh sew_skin(Mem *m, const SewBody *b, SewPart p, bool arms) {
    static const char *const ARM[4] = {"upperarm", "lowerarm", "hand", "hand"}, *const LEG[4] = {"thigh", "calf", "foot", "ball"};
    const bool limb = p.on == ON_ARM || p.on == ON_LEG;
    Flags bones = {0}, near = {0};
    for (size_t j = 0; j < b->names.n; j++) {
        const char *n = AT(b->names, j);
        size_t long_ = strlen(n), up = AT(b->f->joints, j).parent;
        bool is = false;
        for (int i = 0; i < 4; i++) is |= starts(n, (p.on == ON_LEG ? LEG : ARM)[i]);
        if (limb) is = is && long_ > 1 && !strcmp(n + long_ - 2, p.side < 0. ? "_r" : "_l");
        is = is || (up != NO_BONE && up < j && AT(bones, up));
        PUSH(m, bones, is);
    }
    for (size_t v = 0; v < b->tris.at.n; v++) {
        float s = -0.f;
        for (int k = 0; k < HANGS; k++) if (AT(bones, AT(b->f->skin, v).c[k].bone)) s += AT(b->f->skin, v).c[k].by;
        bool is = limb ? s > 0.35f : arms || s < 0.5f;
        if (!is && !limb) {
            // The ball of the shoulder is the trunk's.
            D3 q = wide(AT(b->tris.at, v));
            D3s l = sew_line(m, b, (SewPart){ON_ARM, q.c[0]});
            is = l.n < 2 || ddot(dsub(q, AT(l, 0)), dunit(dsub(AT(l, 1), AT(l, 0)))) < 0.06;
        }
        PUSH(m, near, is);
    }
    Tri3s keep = {0};
    for (size_t t = 0; t + 2 < b->tris.corners.n; t += 3) {
        uint32_t a = AT(b->tris.corners, t), c = AT(b->tris.corners, t + 1), d = AT(b->tris.corners, t + 2);
        if (AT(near, a) && AT(near, c) && AT(near, d)) PUSH(m, keep, ((Tri3){{AT(b->tris.at, a), AT(b->tris.at, c), AT(b->tris.at, d)}}));
    }
    return bvh_new(m, keep, b->threads);
}
/// Where a line lies: on the outermost of what is worn there, eased.
D3s sew_drawn(Mem *m, SeamLooks l, bool closed, const Bvh *skin, double reach) {
    D3s p = {0};
    for (size_t i = 0; i + (closed ? 1 : 0) < l.n; i++) {
        D3 at = AT(l, i).at, d = dunit(AT(l, i).out);
        Hit h;
        if (bvh_ray(skin, thin3(dadd(at, dmul(d, reach))), thin3(dmul(d, -1.)), (float)reach, &h)) PUSH(m, p, dadd(at, dmul(d, reach - (double)h.t)));
    }
    size_t n = p.n;
    if (n < 4) return p;
    D3s was = COPY_OF(m, p);
    for (int turn = 0; turn < 4; turn++) {
        copy(was.p, p.p, n * sizeof *p.p);
        for (size_t i = 0; i < n; i++) if (closed || (i && i < n - 1)) AT(p, i) = dmul(dadd(dadd(AT(was, (i + n - 1) % n), AT(was, (i + 1) % n)), dmul(AT(was, i), 2.)), 0.25);
    }
    return p;
}

// ------------------------------------------------------------------ the sheet

static D3 on_row(const SewSheet *s, const D3s *of, size_t j, int64_t i) {
    int64_t n = (int64_t)s->n;
    i = s->closed ? (i % n + n) % n : i < 0 ? 0 : i > n - 1 ? n - 1 : i;
    return AT(*of, j * s->n + (size_t)i);
}
LIST(D3s, RowsOf);
static SewSheet sheet_new(Mem *m, const Reals *v, const RowsOf *rows, bool closed, const Axis *axis) {
    SewSheet s = {.closed = closed, .n = closed ? N : N + 1, .v = *v};
    for (size_t r = 0; r < rows->n; r++) {
        D3s p = AT(*rows, r);
        size_t n = p.n, last = closed ? n : n - 1;
        Reals far = {0};
        PUSH(m, far, 0.);
        for (size_t i = 0; i < last; i++) { double d = AT(far, i) + dlen(dsub(AT(p, (i + 1) % n), AT(p, i))); PUSH(m, far, d); }
        double whole_ = AT(far, last);
        for (size_t i = 0; i < s.n; i++) {
            double d = whole_ * (double)i / (double)N;
            size_t k = past(&far, d, last);
            PUSH(m, s.at, mix(AT(p, k - 1), AT(p, k % n), (d - AT(far, k - 1)) / most(AT(far, k) - AT(far, k - 1), 1e-12)));
        }
        PUSH(m, s.long_, whole_);
    }
    size_t many = rows->n;
    int64_t wrong_ = 0, n = (int64_t)s.n;
    for (size_t j = 0; j < many; j++) for (int64_t i = 0; i < n; i++) {
        D3 a = dsub(on_row(&s, &s.at, j, i + 1), on_row(&s, &s.at, j, i - 1)), b = dsub(on_row(&s, &s.at, j + 1 < many ? j + 1 : many - 1, i), on_row(&s, &s.at, j ? j - 1 : 0, i));
        D3 o = dunit(dcross(a, b)), at = on_row(&s, &s.at, j, i), w, x;
        bool in = ddot(o, dsub(at, on(axis, by_axis(axis, at).c[1], &w, &x))) < 0.;
        wrong_ += in ? 1 : -1;
        PUSH(m, s.out, in ? dmul(o, -1.) : o);
    }
    s.turned = wrong_ > 0;
    // Folds beside each other stand the same way.
    D3s was = COPY_OF(m, s.out);
    for (int turn = 0; turn < 3; turn++) {
        copy(was.p, s.out.p, was.n * sizeof *was.p);
        for (size_t j = 0; j < many; j++) for (int64_t i = 0; i < n; i++) {
            D3 u = dadd(dadd(on_row(&s, &was, j, i - 1), on_row(&s, &was, j, i + 1)), dadd(on_row(&s, &was, j ? j - 1 : 0, i), on_row(&s, &was, j + 1 < many ? j + 1 : many - 1, i)));
            AT(s.out, j * s.n + (size_t)i) = dunit(dadd(dmul(on_row(&s, &was, j, i), 2.), u));
        }
    }
    return s;
}
static size_t row_of(const SewSheet *s, double v, double *t) {
    size_t k = past(&s->v, v, s->v.n - 1);
    *t = within((v - AT(s->v, k - 1)) / (AT(s->v, k) - AT(s->v, k - 1)), 0., 1.);
    return k - 1;
}
double sew_long(const SewSheet *s, double v) { double t; size_t k = row_of(s, v, &t); return AT(s->long_, k) + (AT(s->long_, k + 1) - AT(s->long_, k)) * t; }
static D3 along_row(const SewSheet *s, const D3s *of, size_t j, int64_t i, const double w[4]) {
    int64_t n = (int64_t)s->n;
    D3 sum = d3(0., 0., 0.);
    for (int k = 0; k < 4; k++) {
        int64_t at = i - 1 + k;
        D3 p = s->closed || (at >= 0 && at < n) ? on_row(s, of, j, at) : at < 0 ? dsub(dmul(on_row(s, of, j, 0), 2.), on_row(s, of, j, 1)) : dsub(dmul(on_row(s, of, j, n - 1), 2.), on_row(s, of, j, n - 2));
        sum = dadd(sum, dmul(p, w[k] / 2.));
    }
    return sum;
}
/// A place on it by its share of the way round, and the way out there.
D3 sew_at(const SewSheet *s, double u, double v, D3 *out) {
    double t, x = (s->closed ? rem_of(u, 1.) : within(u, 0., 1.)) * (double)N;
    size_t k = row_of(s, v, &t);
    int64_t i = (int64_t)in_range(x, N - 1);
    double f = x - (double)i, f3 = f * f * f;
    const double w[4] = {-f3 + 2. * f * f - f, 3. * f3 - 5. * f * f + 2., -3. * f3 + 4. * f * f + f, f3 - f * f};
    *out = dunit(mix(along_row(s, &s->out, k, i, w), along_row(s, &s->out, k + 1, i, w), t));
    return mix(along_row(s, &s->at, k, i, w), along_row(s, &s->at, k + 1, i, w), t);
}

// ------------------------------------------------------------------ how far out of a body the outermost thing is, by angle and along it

typedef struct { Reals r; size_t rows; double from; } Hull;
typedef struct { const Axis *axis; const Bvh *skin; Hull *h; double reach; } Hulls;
static void hull_in(void *of, size_t from, size_t to) {
    const Hulls *o = of;
    Mem own;
    mem_open(&own);
    for (size_t k = from; k < to; k++) {
        double s = o->h->from + (double)k * STEP, *r = SPAN(o->h->r, k * N, N);
        D3 w, x, c = on(o->axis, s, &w, &x);
        D2s pts = {0};
        for (int i = 0; i < N; i++) {
            double a = (double)i / (double)N * TAU;
            D3 e = out_of(o->axis, a, s);
            Hit h;
            r[i] = bvh_ray(o->skin, thin3(dadd(c, dmul(e, o->reach))), thin3(dmul(e, -1.)), (float)o->reach, &h) ? o->reach - (double)h.t : 0.;
            if (r[i] > 0.) PUSH(&own, pts, d2(cos(a) * r[i], sin(a) * r[i]));
        }
        // Cloth goes straight over a hollow: the hull of it, as seen along the axis.
        if (pts.n < 3) continue;
        D2s h = cloth_hull(&own, pts);
        for (int i = 0; i < N; i++) {
            double a = (double)i / (double)N * TAU, sn = sin(a), cs = cos(a);
            // The hull's edge that way.
            for (size_t e = 0; e < h.n; e++) {
                D2 p = AT(h, e), q = AT(h, (e + 1) % h.n);
                double ex = q.c[0] - p.c[0], ey = q.c[1] - p.c[1], den = cs * (q.c[1] - p.c[1]) - sn * (q.c[0] - p.c[0]);
                if (fabs(den) < 1e-12) continue;
                double t = (p.c[0] * ey - p.c[1] * ex) / den, u = (p.c[0] * sn - p.c[1] * cs) / den;
                if (u >= -1e-9 && u <= 1. + 1e-9 && t > 0.) r[i] = most(r[i], t);
            }
        }
    }
    mem_close(&own);
}
static Hull hull_new(Mem *m, const Axis *axis, const Bvh *skin, double from, double to, double reach, unsigned threads) {
    size_t n = place(most(ceil((to - from) / STEP), 1.)) + 1;
    Hull h = {.rows = n, .from = from};
    ZEROED(m, h.r, n * N);
    Hulls o = {axis, skin, &h, reach};
    share(n, 4, threads, hull_in, &o);
    // What is a step on the body is a slope to cloth, and it goes over each button at some way off.
    Reals was = COPY_OF(m, h.r);
    for (int turn = 0; turn < 3; turn++) {
        copy(was.p, h.r.p, was.n * sizeof *was.p);
        for (size_t k = 0; k < n; k++) for (size_t i = 0; i < N; i++) {
            #define G(k, i) AT(was, (k) * N + (i) % N)
            size_t up = k ? k - 1 : 0, down = k + 1 < n ? k + 1 : n - 1;
            AT(h.r, k * N + i) = most(G(k, i), (G(k, i) * 2. + G(up, i) + G(down, i) + G(k, i + 1) + G(k, i + N - 1)) / 6.);
            #undef G
        }
    }
    return h;
}
/// How far it is round it at the most, between two places along it.
static double widest(const Hull *h, double from, double to) {
    size_t a = place(within(round((from - h->from) / STEP), 0., (double)(h->rows - 1))), b = place(within(round((to - h->from) / STEP), 0., (double)(h->rows - 1)));
    double o = 0.;
    for (size_t k = a; k <= b; k++) { double s = -0.; for (size_t i = 0; i < N; i++) s += AT(h->r, k * N + i); o = most(o, s * TAU / (double)N); }
    return o;
}
static double hull_at(const Hull *h, double a, double s) {
    double x = rem_of(a, TAU) / TAU * (double)N, y = within((s - h->from) / STEP, 0., (double)(h->rows - 1));
    size_t i = place(x), k = in_range(y, h->rows > 2 ? h->rows - 2 : 0);
    double u = x - (double)i, t = y - (double)k;
    #define G(k, i) AT(h->r, ((k) < h->rows ? (k) : h->rows - 1) * N + (i) % N)
    return (G(k, i) * (1. - u) + G(k, i + 1) * u) * (1. - t) + (G(k + 1, i) * (1. - u) + G(k + 1, i + 1) * u) * t;
    #undef G
}

typedef struct { D3 q; size_t i; } Turned;
static int by_turn(const void *a, const void *b) { const Turned *x = a, *y = b; int o = order64(x->q.c[0], y->q.c[0]); return o ? o : (x->i > y->i) - (x->i < y->i); }
/// A line as angle, way along and way off its axis, as many places as a row has.
static D3s laid(Mem *m, const Axis *axis, D3s p, bool closed) {
    D3s q = {0}, o = {0};
    for (size_t i = 0; i < p.n; i++) PUSH(m, q, by_axis(axis, AT(p, i)));
    if (!closed) {
        Reals far = {0};
        PUSH(m, far, 0.);
        for (size_t i = 1; i < q.n; i++) {
            double d = AT(far, i - 1) + dlen(dsub(AT(p, i), AT(p, i - 1)));
            AT(q, i).c[0] += round((AT(q, i - 1).c[0] - AT(q, i).c[0]) / TAU) * TAU;
            PUSH(m, far, d);
        }
        for (int i = 0; i <= N; i++) {
            double d = AT(far, far.n - 1) * (double)i / (double)N;
            size_t k = past(&far, d, far.n - 1);
            PUSH(m, o, mix(AT(q, k - 1), AT(q, k), (d - AT(far, k - 1)) / most(AT(far, k) - AT(far, k - 1), 1e-12)));
        }
        return o;
    }
    LIST(Turned, Turns);
    Turns all = {0};
    for (size_t i = 0; i < q.n; i++) { D3 a = AT(q, i); a.c[0] = rem_of(a.c[0], TAU); PUSH(m, all, ((Turned){a, i})); }
    qsort(all.p, all.n, sizeof *all.p, by_turn);
    q.n = 0;
    for (size_t i = 0; i < all.n; i++) if (!q.n || !(fabs(AT(all, i).q.c[0] - AT(q, q.n - 1).c[0]) < 1e-6)) PUSH(m, q, AT(all, i).q);
    size_t n = q.n;
    for (int i = 0; i < N; i++) {
        double a = (double)i / (double)N * TAU;
        size_t k = 0;
        while (k < n && AT(q, k).c[0] <= a) k++;
        D3 l = AT(q, (k + n - 1) % n), h = AT(q, k % n);
        double wide_ = most(rem_of(h.c[0] - l.c[0], TAU), 1e-9), t = rem_of(a - l.c[0], TAU) / wide_;
        PUSH(m, o, d3(a, l.c[1] + (h.c[1] - l.c[1]) * t, l.c[2] + (h.c[2] - l.c[2]) * t));
    }
    return o;
}

/// How much longer it is at a share of the way round: behind, where that starts, and at its one side.
double sew_longer(const RSewing *s, double u, bool closed) {
    double back = closed ? pow(0.5 + 0.5 * cos(u * TAU), 1.5) : 0., side = closed ? 0.5 + 0.5 * sin(u * TAU) : u;
    return 1. + (s->train * back + fabs(s->slant) * (s->slant < 0. ? 1. - side : side)) / s->h;
}
/// How much more cloth there is than goes round, at least, anywhere below its seam.
double sew_spare(const RSewing *s) {
    if (recipe_is(s->folds, "gathered")) return 1.75;
    if (recipe_is(s->folds, "draped") || recipe_is(s->folds, "accordion")) return 1.25;
    return recipe_is(s->folds, "knife") || recipe_is(s->folds, "box") || recipe_is(s->folds, "inverted") ? 1.1 : 1.;
}

typedef struct { const RSewing *s; const Hull *hull; const D3s *top; D2s *cols; double gap, dv, flare, floor_; size_t rows; } Run;
/// Down a column: which way it goes by itself, and along the body where that would take it in.
static void run_down(const Run *o, D3 at, size_t n, double dir, D2 *out) {
    const double a = at.c[0], dv = o->dv;
    D2 p = d2(at.c[1], most(at.c[2], hull_at(o->hull, a, at.c[1])) + o->gap);
    out[0] = p;
    for (size_t k = 0; k < n; k++) {
        double v = ((double)k + 0.5) * dv;
        // A band lies flat.
        double lean = dir < 0. && o->s->head <= 0. ? 0. : atan(o->flare) + o->s->stand * (PI / 180.) * (dir > 0. ? exp(-v / (o->s->h * 0.45)) : 1.);
        D2 q = d2(p.c[0] + dv * cos(lean) * dir, p.c[1] + dv * sin(lean));
        if (q.c[0] > o->floor_) { double x = most(o->floor_, p.c[0]), d = x - p.c[0]; q = d2(x, p.c[1] + sqrt(most(dv * dv - d * d, 0.))); }
        else if (q.c[1] < hull_at(o->hull, a, q.c[0]) + o->gap) {
            double l = 0., h = 1.;
            #define TO(x) ({ double at_ = p.c[0] + dv * (x) * dir; d2(at_, most(hull_at(o->hull, a, at_) + o->gap, p.c[1])); })
            for (int i = 0; i < 18; i++) { double mid = (l + h) / 2.; D2 t = TO(mid); if (hypot(t.c[0] - p.c[0], t.c[1] - p.c[1]) < dv) l = mid; else h = mid; }
            q = TO(l);
            #undef TO
        }
        p = q;
        out[k + 1] = p;
    }
}
static void run_in(void *of, size_t from, size_t to) { const Run *o = of; for (size_t i = from; i < to; i++) run_down(o, AT(*o->top, i), o->rows, 1., SPAN(*o->cols, i * (o->rows + 1), o->rows + 1)); }
/// The sheet for one line.
Why sew_sheet(Mem *m, const RSewing *s, D3s line, bool closed, SewPart part, const SewBody *b, const Bvh *skin, double gap, const double *floor_, SewSheet *out) {
    const bool limb = part.on == ON_ARM || part.on == ON_LEG;
    const double reach = limb ? 0.3 : 1., head = most(s->head, s->band);
    double longest = 1., low = MOST, high = -MOST;
    for (int i = 0; i <= N; i++) longest = most(longest, sew_longer(s, (double)i / (double)N, closed));
    const double long_ = s->h * longest;
    D3 middle = d3(0., 0., 0.);
    for (size_t i = 0; i < line.n; i++) { low = least(low, AT(line, i).c[2]); high = most(high, AT(line, i).c[2]); middle = dadd(middle, AT(line, i)); }
    middle = dmul(middle, 1. / (double)line.n);
    Axis axis;
    if (limb) {
        D3s p = sew_line(m, b, part);
        if (p.n < 2) return "this limb has too few bones to go along";
        if (s->up) TURNED(p);
        double whole_ = -0.;
        for (size_t i = 1; i < p.n; i++) whole_ += dlen(dsub(AT(p, i), AT(p, i - 1)));
        axis = through(m, p, -0.2, whole_ + long_ + 0.2);
    } else {
        // Straight down the middle of what it goes round.
        D3 c = middle;
        if (!closed) { D3s t = sew_line(m, b, (SewPart){ON_TRUNK, 0.}); if (t.n) c = AT(t, 0); }
        c = d3(c.c[0], c.c[1], middle.c[2]);
        double off = high - low;
        D3 to = d3(0., 0., s->up ? 1. : -1.), round_ = d3(0., 0., 0.);
        // A ring that stands upright, round a beast's level back: along that.
        for (size_t i = 0; closed && i < line.n; i++) round_ = dadd(round_, dcross(dsub(AT(line, i), middle), dsub(AT(line, (i + 1) % line.n), middle)));
        if (dlen(round_) > 0. && fabs(round_.c[2]) < 0.3 * dlen(round_)) { to = dmul(dunit(round_), s->up ? 1. : -1.); off = 0.1; }
        D3s p = {0};
        PUSH(m, p, c);
        PUSH(m, p, dadd(c, dmul(to, long_ + off + 1.)));
        axis = through(m, p, -off - head - 0.1, long_ + off + 0.1);
    }
    D3s top = laid(m, &axis, line, closed);
    double lo = MOST, hi = -MOST;
    for (size_t i = 0; i < top.n; i++) { lo = least(lo, AT(top, i).c[1]); hi = most(hi, AT(top, i).c[1]); }
    Hull hull = hull_new(m, &axis, skin, lo - head - 0.02, hi + long_ + 0.02, reach, b->threads);
    gap = gap + s->out;
    const size_t rows = place(within(ceil(long_ / 0.006), 6., 260.)), many = top.n;
    const double dv = long_ / (double)rows;
    double flare = s->flare;
    // No wider at its foot than leaves cloth for folds there.
    if (s->free && closed && !recipe_is(s->folds, "flat") && !recipe_is(s->folds, "flounce")) {
        double seam = -0.;
        for (size_t i = 0; i < line.n; i++) seam += dlen(dsub(AT(line, (i + 1) % line.n), AT(line, i)));
        double most_ = most(seam * s->full, widest(&hull, hi, hi + long_) * sew_spare(s)) / sew_spare(s);
        flare = most(least(flare, (most_ - seam) / TAU / s->h), 0.02);
    }
    // Where the floor is, in metres along the axis.
    D3 w, x;
    double ground = MOST;
    if (floor_ && !limb && !s->up) ground = -(*floor_ + gap) + on(&axis, 0., &w, &x).c[2];
    D2s cols = {0};
    SIZED(m, cols, many * (rows + 1));
    Run o = {s, &hull, &top, &cols, gap, dv, flare, ground, rows};
    share(many, 8, b->threads, run_in, &o);
    // Beside each other they are as far out, or nearly: a step from one to the next would be a crease.
    D2s was = COPY_OF(m, cols);
    for (int turn = 0; turn < 16; turn++) {
        copy(was.p, cols.p, was.n * sizeof *was.p);
        for (size_t i = 0; i < many; i++) if (closed || (i && i < many - 1)) for (size_t k = 0; k <= rows; k++)
            AT(cols, i * (rows + 1) + k).c[1] = most(AT(was, i * (rows + 1) + k).c[1], (AT(was, (i + many - 1) % many * (rows + 1) + k).c[1] + AT(was, (i + 1) % many * (rows + 1) + k).c[1]) / 2.);
    }
    Reals v = {0};
    RowsOf all = {0};
    if (head > 0.) {
        size_t n = place(most(ceil(head / dv), 2.));
        D2s up = {0};
        SIZED(m, up, many * (n + 1));
        for (size_t i = 0; i < many; i++) run_down(&o, AT(top, i), n, -1., SPAN(up, i * (n + 1), n + 1));
        for (size_t k = n; k > 0; k--) {
            D3s row = {0};
            for (size_t i = 0; i < many; i++) { D2 c = AT(up, i * (n + 1) + k); PUSH(m, row, put(&axis, AT(top, i).c[0], c.c[0], c.c[1])); }
            PUSH(m, v, -(double)k * dv);
            PUSH(m, all, row);
        }
    }
    for (size_t k = 0; k <= rows; k++) {
        D3s row = {0};
        for (size_t i = 0; i < many; i++) { D2 c = AT(cols, i * (rows + 1) + k); PUSH(m, row, put(&axis, AT(top, i).c[0], c.c[0], c.c[1])); }
        PUSH(m, v, (double)k * dv);
        PUSH(m, all, row);
    }
    *out = sheet_new(m, &v, &all, closed, &axis);
    return NULL;
}

typedef struct { const Axis *axis; const Hull *hull; const Bvh *other; D3s a, b; D3s cols; double gap, bulge; size_t rows; } Puff;
static D3 puff_at(const Puff *o, size_t i, double x) {
    const D3 a = AT(o->a, i), b = AT(o->b, i);
    const double s = a.c[1] + (b.c[1] - a.c[1]) * x, up = pow(most(sin(PI * x), 0.), 0.62);
    const double r = most(a.c[2] + (b.c[2] - a.c[2]) * x, hull_at(o->hull, a.c[0], s)) + o->gap;
    // Against the body beside it, it is pressed flat.
    D3 w, across, c = on(o->axis, s, &w, &across), e = out_of(o->axis, a.c[0], s), sag = dunit(d3(0., 0., -1.));
    Hit h;
    double free_ = bvh_ray(o->other, thin3(dadd(c, dmul(e, r))), thin3(e), (float)o->bulge + 0.02f, &h) ? within((double)h.t - 0.012, 0., o->bulge) : o->bulge;
    D3 low = dsub(sag, dmul(w, ddot(sag, w)));
    return dadd(put(o->axis, a.c[0], s, r + free_ * up), dmul(low, o->bulge * 0.22 * up * (free_ / most(o->bulge, 1e-9))));
}
static void puff_in(void *of, size_t from, size_t to) {
    const Puff *o = of;
    Mem own;
    mem_open(&own);
    for (size_t i = from; i < to; i++) {
        // Evenly along it.
        D3s fine = {0};
        Reals far = {0};
        size_t n = o->rows * 4;
        for (size_t k = 0; k <= n; k++) PUSH(&own, fine, puff_at(o, i, (double)k / (double)n));
        PUSH(&own, far, 0.);
        for (size_t k = 1; k <= n; k++) { double d = AT(far, k - 1) + dlen(dsub(AT(fine, k), AT(fine, k - 1))); PUSH(&own, far, d); }
        for (size_t k = 0; k <= o->rows; k++) {
            double d = AT(far, n) * (double)k / (double)o->rows;
            size_t j = past(&far, d, n);
            AT(o->cols, i * (o->rows + 1) + k) = mix(AT(fine, j - 1), AT(fine, j), (d - AT(far, j - 1)) / most(AT(far, j) - AT(far, j - 1), 1e-12));
        }
    }
    mem_close(&own);
}
static double mean(const D3s *q, int k) { double s = -0.; for (size_t i = 0; i < q->n; i++) s += AT(*q, i).c[k]; return s / (double)q->n; }
/// The sheet between two rings on one limb, standing off it between them.
Why sew_puffed(Mem *m, const RSewing *s, D3s a_, D3s b_, SewPart part, const SewBody *body, const Bvh *skin, const Bvh *other, double gap, SewSheet *out, double *long_) {
    D3s p = sew_line(m, body, part);
    if (p.n < 2 || (part.on != ON_ARM && part.on != ON_LEG)) return "a puff goes along an arm or a leg: from one place on it to another";
    double whole_ = -0., lo = MOST, hi = -MOST;
    for (size_t i = 1; i < p.n; i++) whole_ += dlen(dsub(AT(p, i), AT(p, i - 1)));
    Axis axis = through(m, p, -0.2, whole_ + 0.2);
    D3s a = laid(m, &axis, a_, true), b = laid(m, &axis, b_, true);
    if (mean(&a, 1) > mean(&b, 1)) { D3s x = a; a = b; b = x; }
    double apart_ = mean(&b, 1) - mean(&a, 1);
    if (apart_ < 0.015) return "its two ends are at the same place: to= is farther along the limb than where it starts";
    for (size_t i = 0; i < a.n; i++) { lo = least(lo, least(AT(a, i).c[1], AT(b, i).c[1])); hi = most(hi, most(AT(a, i).c[1], AT(b, i).c[1])); }
    Hull hull = hull_new(m, &axis, skin, lo - 0.02, hi + 0.02, 0.3, body->threads);
    gap = gap + s->out;
    // It can stand no farther off than there is cloth to go round it.
    double round_ = TAU * (most(mean(&a, 2), mean(&b, 2)) + gap), bulge = most(least(s->bulge > 0. ? s->bulge : least(apart_ * 0.42, 0.07), (round_ * s->full * 0.93 - round_) / TAU), 0.);
    size_t rows = place(within(ceil((apart_ + bulge * 2.) / 0.005), 12., 200.));
    Puff o = {.axis = &axis, .hull = &hull, .other = other, .a = a, .b = b, .gap = gap, .bulge = bulge, .rows = rows};
    SIZED(m, o.cols, N * (rows + 1));
    share(N, 4, body->threads, puff_in, &o);
    double all_ = -0.;
    for (size_t i = 0; i < N; i++) { double d = -0.; for (size_t k = 0; k < rows; k++) d += dlen(dsub(AT(o.cols, i * (rows + 1) + k + 1), AT(o.cols, i * (rows + 1) + k))); all_ += d; }
    *long_ = all_ / (double)N;
    Reals v = {0};
    RowsOf all = {0};
    for (size_t k = 0; k <= rows; k++) {
        D3s row = {0};
        for (size_t i = 0; i < N; i++) PUSH(m, row, AT(o.cols, i * (rows + 1) + k));
        PUSH(m, v, *long_ * (double)k / (double)rows);
        PUSH(m, all, row);
    }
    *out = sheet_new(m, &v, &all, true, &axis);
    return NULL;
}
