// See weigh.h. The springs are solved by conjugate gradients from the last answer on, one thread, every sum in one order.
#include "crack/weigh.h"
#include "crack/in.h"
#include "solid/in.h"

typedef enum { SOUND, BROKEN, OPEN } JointIs;
typedef struct { uint32_t a, b; int way, again; JointIs is; double area, side[3], ra[3], rb[3], t[3], r[3], f[2][3], m[2][3], good, asked, turns, slides; } Spring;     // arms, stiffness; what it carries by its weight, and by a push of WEIGH_SHOVE along the wall
LIST(Spring, Springs);
typedef struct { double x[6]; } Six;
LIST(Six, Sixes);
typedef struct { double x[36]; } Six2;
LIST(Six2, Six2s);
/// Whole patches of the wall moved as one: `band` numbers a line of its lower half, the last on the diagonal; `patch`: which one each block is of, and from where to its middle.
typedef struct { size_t n, band; Reals low, y; Ids patch; D3s arm; } Coarse;
/// `loose`: lies on what is under it and is joined to nothing; `load`: what of such ones lies on each.
typedef struct { Mem *m; WeighBlocks *of; Springs all; Sixes x[2], r, z, p, q; Six2s inv; Flags stands; Ids holds; Flags loose; Reals load; Coarse c; } Scale_;

static inline void crossed(const double a[3], const double b[3], double o[3]) { o[0] = a[1] * b[2] - a[2] * b[1]; o[1] = a[2] * b[0] - a[0] * b[2]; o[2] = a[0] * b[1] - a[1] * b[0]; }
/// What a joint carries when its two blocks lie so: the force and the turn it has.
static inline void carried(const Spring *s, const Six *a, const Six *b, double f[3], double m[3]) {
    double u[3], v[3];
    crossed(a->x + 3, s->ra, u); crossed(b->x + 3, s->rb, v);
    for (int k = 0; k < 3; k++) { f[k] = s->t[k] * (b->x[k] + v[k] - a->x[k] - u[k]); m[k] = s->r[k] * (b->x[3 + k] - a->x[3 + k]); }
}
static void pulled(const Scale_ *w, const Sixes *x, Sixes *out) {
    if (out->n) memset(out->p, 0, out->n * sizeof *out->p);
    for (size_t i = 0; i < w->all.n; i++) {
        const Spring *s = &w->all.p[i]; double f[3], m[3], u[3], v[3];
        if (s->is == OPEN) continue;
        carried(s, &x->p[s->a], &x->p[s->b], f, m); crossed(s->ra, f, u); crossed(s->rb, f, v);
        double *a = out->p[s->a].x, *b = out->p[s->b].x;
        for (int k = 0; k < 3; k++) { a[k] -= f[k]; b[k] += f[k]; a[3 + k] -= u[k] + m[k]; b[3 + k] += v[k] + m[k]; }
    }
    for (size_t i = 0; i < out->n; i++) if (w->of->p[i].held || w->of->p[i].gone || w->loose.p[i]) out->p[i] = (Six){{0.}};
}
static void stiffness(Spring *s) {
    const double k = 1. / s->side[s->way], turn = s->turns; const int p = (s->way + 1) % 3, q = (s->way + 2) % 3;
    for (int c = 0; c < 3; c++) s->t[c] = k * s->area * (c == s->way ? 1. : 0.4 * s->slides);
    s->r[s->way] = 0.4 * s->slides * k * s->area * (s->side[p] * s->side[p] + s->side[q] * s->side[q]) / 12.;
    s->r[p] = k * s->area * s->side[q] * s->side[q] / 12. * turn; s->r[q] = k * s->area * s->side[p] * s->side[p] / 12. * turn;
}
/// The own stiffness of each block, turned round: what the search goes by.
static void insides(Scale_ *w) {
    if (w->inv.n) memset(w->inv.p, 0, w->inv.n * sizeof *w->inv.p);
    for (size_t i = 0; i < w->all.n; i++) {
        const Spring *s = &w->all.p[i];
        if (s->is == OPEN) continue;
        for (int side = 0; side < 2; side++) {
            double *k = w->inv.p[side ? s->b : s->a].x; const double *r = side ? s->rb : s->ra;
            for (int c = 0; c < 6; c++) {
                double by[3], turn[3] = {0., 0., 0.}, f[3], t[3];
                for (int e = 0; e < 3; e++) by[e] = c == e;
                if (c > 2) { turn[c - 3] = 1.; crossed(turn, r, by); }
                for (int e = 0; e < 3; e++) f[e] = s->t[e] * by[e];
                crossed(r, f, t);
                for (int e = 0; e < 3; e++) { k[e * 6 + c] += f[e]; k[(e + 3) * 6 + c] += t[e] + (c == e + 3 ? s->r[e] : 0.); }
            }
        }
    }
    for (size_t i = 0; i < w->inv.n; i++) {
        double *k = w->inv.p[i].x, a[6][12] = {{0.}};
        for (int e = 0; e < 6; e++) { for (int c = 0; c < 6; c++) a[e][c] = k[e * 6 + c]; a[e][6 + e] = 1.; }
        for (int c = 0; c < 6; c++) {
            const double d = a[c][c];
            // In balance about every way as long as it has a joint; one that has none is not asked.
            if (!(d > 1e-300)) { memset(k, 0, 36 * sizeof *k); goto next; }
            for (int e = 0; e < 12; e++) a[c][e] /= d;
            for (int e = 0; e < 6; e++) if (e != c && a[e][c] != 0.) { const double t = a[e][c]; for (int g = c; g < 12; g++) a[e][g] -= t * a[c][g]; }
        }
        for (int e = 0; e < 6; e++) for (int c = 0; c < 6; c++) k[e * 6 + c] = a[e][6 + c];
next:;
    }
}
static void patches(Scale_ *w) {
    Coarse *c = &w->c; double lo[2] = {INFINITY, INFINITY}, hi[2] = {-INFINITY, -INFINITY}, size[2] = {0., 0.}; size_t n[2]; D3s sum = {0}; Reals many = {0};
    for (size_t i = 0; i < w->of->n; i++) for (int k = 0; k < 2; k++) { const WeighBlock *b = &w->of->p[i]; const double mid = (b->lo[k] + b->hi[k]) / 2.; lo[k] = least(lo[k], mid); hi[k] = most(hi[k], mid); size[k] = most(size[k], b->hi[k] - b->lo[k]); }
    // Never smaller than a block is long: so none is joined to one two patches off.
    for (int k = 0; k < 2; k++) { size[k] = most(most(size[k] * 1.5, (hi[k] - lo[k]) / 30.), 1e-6); n[k] = place(within((hi[k] - lo[k]) / size[k], 0., 64.)) + 1; }
    const int run = n[0] < n[1] ? 0 : 1;
    c->n = n[0] * n[1] * 6; c->band = (n[run] + 2) * 6;
    SIZED(w->m, c->low, c->n * c->band); SIZED(w->m, c->y, c->n); SIZED(w->m, c->patch, w->of->n); SIZED(w->m, c->arm, w->of->n); SIZED(w->m, sum, c->n / 6); SIZED(w->m, many, c->n / 6); FILL(sum, d3(0., 0., 0.)); FILL(many, 0.);
    for (size_t i = 0; i < w->of->n; i++) {
        const WeighBlock *b = &w->of->p[i]; size_t at[2]; D3 mid;
        for (int k = 0; k < 3; k++) mid.c[k] = (b->lo[k] + b->hi[k]) / 2.;
        for (int k = 0; k < 2; k++) at[k] = least_u(place((mid.c[k] - lo[k]) / size[k]), n[k] - 1);
        const uint32_t g = (uint32_t)(at[1 - run] * n[run] + at[run]);
        c->patch.p[i] = g; c->arm.p[i] = mid; AT(sum, g) = dadd(AT(sum, g), mid); AT(many, g) += 1.;
    }
    for (size_t i = 0; i < w->of->n; i++) { const uint32_t g = c->patch.p[i]; c->arm.p[i] = dsub(c->arm.p[i], dmul(sum.p[g], 1. / many.p[g])); }
}
static inline double *low_at(Coarse *c, size_t row, size_t col) { return &c->low.p[row * c->band + c->band - 1 - (row - col)]; }
/// The joints between patches, and between them and what is held; then its root (Cholesky).
static void between(Scale_ *w) {
    Coarse *c = &w->c; const size_t band = c->band;
    FILL(c->low, 0.);
    for (size_t i = 0; i < w->all.n; i++) {
        const Spring *s = &w->all.p[i]; const uint32_t of[2] = {s->a, s->b}, g[2] = {c->patch.p[s->a], c->patch.p[s->b]}; const bool fast[2] = {w->of->p[s->a].held, w->of->p[s->b].held}; double arm[2][3];
        if (s->is == OPEN || (fast[0] && fast[1]) || (g[0] == g[1] && !fast[0] && !fast[1])) continue;
        for (int k = 0; k < 2; k++) for (int e = 0; e < 3; e++) arm[k][e] = c->arm.p[of[k]].c[e] + (k ? s->rb : s->ra)[e];
        for (int x = 0; x < 2; x++) for (int e = 0; e < 6 && !fast[x]; e++) {
            double by[3], turn[3] = {0., 0., 0.}, f[3], m[3], t[3]; const size_t col = (size_t)g[x] * 6 + (size_t)e;
            for (int k = 0; k < 3; k++) by[k] = e == k;
            if (e > 2) { turn[e - 3] = 1.; crossed(turn, arm[x], by); }
            for (int k = 0; k < 3; k++) { f[k] = s->t[k] * by[k]; m[k] = s->r[k] * turn[k]; }
            for (int y = 0; y < 2; y++) {
                if (fast[y]) continue;
                crossed(arm[y], f, t);
                for (int k = 0; k < 6; k++) { const size_t row = (size_t)g[y] * 6 + (size_t)k; if (row >= col && row - col < band) *low_at(c, row, col) += (x == y ? 1. : -1.) * (k < 3 ? f[k] : t[k - 3] + m[k - 3]); }
            }
        }
    }
    for (size_t i = 0; i < c->n; i++) {
        double *a = c->low.p + i * band; const size_t from = i + 1 > band ? i + 1 - band : 0;
        for (size_t j = from; j <= i; j++) {
            const double *b = c->low.p + j * band; const size_t f = j + 1 > band ? j + 1 - band : 0, k0 = most_u(from, f); double x = a[band - 1 - (i - j)]; const double was = x;
            const double *p = a + (band - 1 - (i - k0)), *q = b + (band - 1 - (j - k0));
            for (size_t k = 0; k < j - k0; k++) x -= p[k] * q[k];
            // A patch with nothing in it, or all of it held, stays where it is.
            if (j == i) a[band - 1] = x > was * 1e-12 && was > 0. ? 1. / sqrt(x) : 0.; else a[band - 1 - (i - j)] = x * b[band - 1];
        }
    }
}
/// What moving whole patches does about it, added to z.
static void moved(Scale_ *w, const Sixes *r, Sixes *z) {
    Coarse *c = &w->c; double *y = c->y.p; const size_t band = c->band; double u[3];
    if (c->n) memset(y, 0, c->n * sizeof *y);
    for (size_t i = 0; i < r->n; i++) { const double *x = r->p[i].x; double *o = y + (size_t)c->patch.p[i] * 6; crossed(c->arm.p[i].c, x, u); for (int k = 0; k < 3; k++) { o[k] += x[k]; o[3 + k] += x[3 + k] + u[k]; } }
    for (size_t i = 0; i < c->n; i++) { const size_t many = least_u(i, band - 1); const double *a = c->low.p + i * band + band - 1 - many, *b = y + i - many; double x = y[i]; for (size_t k = 0; k < many; k++) x -= a[k] * b[k]; y[i] = x * a[many]; }
    for (size_t i = c->n; i-- > 0;) { const size_t many = least_u(i, band - 1); const double *a = c->low.p + i * band + band - 1 - many; double *b = y + i - many; const double x = y[i] * a[many]; y[i] = x; for (size_t k = 0; k < many; k++) b[k] -= a[k] * x; }
    for (size_t i = 0; i < z->n; i++) {
        const double *o = y + (size_t)c->patch.p[i] * 6;
        if (w->of->p[i].held || w->of->p[i].gone || w->loose.p[i]) continue;
        crossed(o + 3, c->arm.p[i].c, u);
        for (int k = 0; k < 3; k++) { z->p[i].x[k] += o[k] + u[k]; z->p[i].x[3 + k] += o[3 + k]; }
    }
}
static double weight(const WeighBlock *b) { return (b->hi[0] - b->lo[0]) * (b->hi[1] - b->lo[1]) * (b->hi[2] - b->lo[2]) * WEIGH_HEAVY; }
static double ways(const Sixes *a, const Sixes *b) { double s = 0.; for (size_t i = 0; i < a->n; i++) for (int k = 0; k < 6; k++) s += a->p[i].x[k] * b->p[i].x[k]; return s; }
static void nearer(Scale_ *w, const Sixes *r, Sixes *z) {
    for (size_t i = 0; i < r->n; i++) { const double *k = w->inv.p[i].x, *x = r->p[i].x; for (int e = 0; e < 6; e++) z->p[i].x[e] = k[e * 6] * x[0] + k[e * 6 + 1] * x[1] + k[e * 6 + 2] * x[2] + k[e * 6 + 3] * x[3] + k[e * 6 + 4] * x[4] + k[e * 6 + 5] * x[5]; }
    moved(w, r, z);
}
/// How all lies under its own weight, or pushed along the wall. False: it would not come out.
static bool settled(Scale_ *w, int push, double near) {
    double all = 0.; const size_t n = w->of->n; Sixes *x = &w->x[push];
    pulled(w, x, &w->q);
    for (size_t i = 0; i < n; i++) {
        const WeighBlock *b = &w->of->p[i]; Six r = {{0.}};
        if (!b->held && !b->gone && !w->loose.p[i]) { const double g = (weight(b) + w->load.p[i]) * (push ? WEIGH_SHOVE : 1.); all += g * g; for (int k = 0; k < 6; k++) r.x[k] = -w->q.p[i].x[k]; r.x[push ? 0 : 1] -= g; } else x->p[i] = r;
        w->r.p[i] = r;
    }
    nearer(w, &w->r, &w->z); copy(w->p.p, w->z.p, n * sizeof *w->p.p);
    double rz = ways(&w->r, &w->z);
    for (int go = 0; go < 6000; go++) {
        if (ways(&w->r, &w->r) <= all * near) return true;
        pulled(w, &w->p, &w->q);
        const double pq = ways(&w->p, &w->q);
        if (!(pq > 0.)) return false;
        const double a = rz / pq;
        for (size_t i = 0; i < n; i++) for (int k = 0; k < 6; k++) { x->p[i].x[k] += a * w->p.p[i].x[k]; w->r.p[i].x[k] -= a * w->q.p[i].x[k]; }
        nearer(w, &w->r, &w->z);
        const double next = ways(&w->r, &w->z), b = next / rz; rz = next;
        for (size_t i = 0; i < n; i++) for (int k = 0; k < 6; k++) w->p.p[i].x[k] = w->z.p[i].x[k] + b * w->p.p[i].x[k];
    }
    return false;
}
/// How much more than it bears a joint is asked for: over 1 it goes.
static double asked(const Spring *s, double push, double by[2]) {
    double f[3], m[3]; for (int k = 0; k < 3; k++) { f[k] = s->f[0][k] + push * s->f[1][k]; m[k] = s->m[0][k] + push * s->m[1][k]; }
    const int p = (s->way + 1) % 3, q = (s->way + 2) % 3; const double n = f[s->way], shear = hypot(f[p], f[q]), press = most(-n, 0.), crush = press / (s->area * WEIGH_CRUSH);
    // Its turn about p opens it along q.
    const double over_q = fabs(m[p]), over_p = fabs(m[q]);
    double dry = INFINITY;
    if (press > 0.) {
        const double turns = most(over_q / (press * 0.45 * s->side[q]), over_p / (press * 0.45 * s->side[p])), slides = shear / (press * WEIGH_RUB);
        if (by) { by[0] = most(by[0], turns); by[1] = most(by[1], slides); }
        dry = most(turns, slides);
    }
    if (s->is == SOUND) {
        const double pull = (n + 6. * over_q / s->side[q] + 6. * over_p / s->side[p]) / s->area, bears = (s->way == 1 ? WEIGH_PULL_LYING : WEIGH_PULL_UPRIGHT) * s->good;
        dry = least(dry, most(pull / bears, shear / (WEIGH_SHEAR * s->good * s->area + press * WEIGH_RUB)));
    }
    return least(most(dry, crush), 1e6);      // told as a number: all that is asked for too much goes, however much
}
static double asked_most(const Spring *s) { return most(asked(s, 0., NULL), most(asked(s, 1., NULL), asked(s, -1., NULL))); }
/// One that is asked for too much. Mortar breaks. A broken face that is pressed on gives a little, and leaves the rest to the others beside it; when that has been no
/// help for long it goes, as does one that nothing presses on.
static void gives(Spring *s, bool pushed) {
    double by[2] = {0., 0.}; const double n = s->f[0][s->way], side = pushed ? fabs(s->f[1][s->way]) : 0.;
    if (n + side >= 0.) { s->is = OPEN; return; }
    if (s->is == SOUND) { s->is = BROKEN; s->turns = s->slides = 0.5; stiffness(s); return; }
    (void)asked(s, 0., by); if (pushed) { (void)asked(s, 1., by); (void)asked(s, -1., by); }
    if (by[0] > 1.) s->turns *= within(0.85 / by[0], 0.1, 0.6);
    if (by[1] > 1.) s->slides *= within(0.85 / by[1], 0.1, 0.6);
    if (by[0] <= 1. && by[1] <= 1.) s->is = OPEN; else if (s->turns < 1e-3 || s->slides < 1e-3) s->is = OPEN; else stiffness(s);
}
/// Which of the loose ones do not lie on others from end to end: they are gone. Then what each bears of those that do.
static size_t lying(Scale_ *w) {
    size_t fell = 0, now = 1; Sixes *span = &w->q;
    while (now) {
        now = 0;
        for (size_t i = 0; i < w->of->n; i++) { const WeighBlock *b = &w->of->p[i]; span->p[i] = (Six){{b->hi[0], b->lo[0], b->hi[2], b->lo[2], 0., 0.}}; }
        for (size_t k = 0; k < w->all.n; k++) {
            const Spring *s = &w->all.p[k]; const WeighBlock *a = &w->of->p[s->a], *b = &w->of->p[s->b]; double *x = span->p[s->b].x;
            if (s->way != 1 || !w->loose.p[s->b] || a->gone || b->gone) continue;
            x[0] = least(x[0], most(a->lo[0], b->lo[0])); x[1] = most(x[1], least(a->hi[0], b->hi[0])); x[2] = least(x[2], most(a->lo[2], b->lo[2])); x[3] = most(x[3], least(a->hi[2], b->hi[2])); x[4] += s->area;
        }
        for (size_t i = 0; i < w->of->n; i++) {
            WeighBlock *b = &w->of->p[i]; const double *x = span->p[i].x, u = b->hi[0] - b->lo[0], v = b->hi[2] - b->lo[2];
            if (!w->loose.p[i] || b->gone || (x[0] < b->lo[0] + 0.25 * u && x[1] > b->hi[0] - 0.25 * u && x[2] < b->lo[2] + 0.25 * v && x[3] > b->hi[2] - 0.25 * v)) continue;
            b->gone = true; now++;
        }
        fell += now;
    }
    // From the top down.
    FILL(w->load, 0.);
    for (size_t i = 0; i < w->of->n; i++) if (w->loose.p[i] && !w->of->p[i].gone) w->load.p[i] = weight(&w->of->p[i]);
    for (size_t k = w->all.n; k-- > 0;) {
        // The joints lie by the height of their upper block.
        const Spring *s = &w->all.p[k];
        if (s->way == 1 && w->loose.p[s->b] && !w->of->p[s->a].gone && !w->of->p[s->b].gone) w->load.p[s->a] += w->load.p[s->b] * s->area / span->p[s->b].x[4];
    }
    return fell;
}
/// What is joined to nothing that is held is gone.
static size_t dropped_once(Scale_ *w, bool *again) {
    size_t fell; bool more = true;
    for (size_t i = 0; i < w->of->n; i++) w->stands.p[i] = w->of->p[i].held && !w->of->p[i].gone && !w->loose.p[i];
    while (more) {
        // Forth and back: a few rounds for any wall.
        more = false;
        for (size_t k = 0; k < w->all.n * 2; k++) {
            const Spring *s = &w->all.p[k < w->all.n ? k : w->all.n * 2 - 1 - k];
            if (s->is == OPEN || w->stands.p[s->a] == w->stands.p[s->b]) continue;
            w->stands.p[s->a] = w->stands.p[s->b] = 1; more = true;
        }
    }
    // One that hangs by one side only, with nothing under it, is knocked off by whatever broke the wall.
    FILL(w->holds, 0);
    for (size_t k = 0; k < w->all.n; k++) { const Spring *s = &w->all.p[k]; if (s->is != OPEN) { w->holds.p[s->a]++; w->holds.p[s->b] += s->way == 1 ? 9 : 1; } }
    size_t loose = 0;
    for (size_t i = 0; i < w->of->n; i++) { const WeighBlock *b = &w->of->p[i]; if (!b->gone && !w->loose.p[i] && (!w->stands.p[i] || (!b->held && w->holds.p[i] < 2))) { w->loose.p[i] = 1; loose++; } }
    // But what lies on the ones under it from end to end goes on lying there, as long as they are there.
    fell = lying(w);
    for (size_t k = 0; k < w->all.n; k++) { Spring *s = &w->all.p[k]; const uint32_t e[2] = {s->a, s->b}; for (int c = 0; c < 2; c++) if (w->of->p[e[c]].gone || w->loose.p[e[c]]) { s->is = OPEN; s->again = 99; } }
    *again = fell || loose;
    return fell;
}
static size_t dropped(Scale_ *w) { size_t fell = 0; bool again = true; while (again) fell += dropped_once(w, &again); return fell; }
size_t masonry_weighed(WeighBlocks *of, const WeighJoints *joints, uint64_t seed) {
    Mem own; mem_open(&own); Scale_ w = {.m = &own, .of = of}; size_t fell = 0; const size_t n = of->n;
    for (size_t i = 0; i < joints->n; i++) {
        const WeighJoint *j = &joints->p[i]; const WeighBlock *a = &AT(*of, j->a), *b = &AT(*of, j->b); Spring s = {.a = j->a, .b = j->b, .way = j->way, .area = 1.}; bool is = !a->gone && !b->gone;
        for (int k = 0; k < 3; k++) {
            const double lo = k == j->way ? a->hi[k] : most(a->lo[k], b->lo[k]), hi = k == j->way ? b->lo[k] : least(a->hi[k], b->hi[k]), mid = (lo + hi) / 2.;
            if (k != j->way) { s.side[k] = hi - lo; s.area *= most(hi - lo, 0.); is = is && hi - lo > 0.004; }
            else s.side[k] = (b->hi[k] - b->lo[k] + a->hi[k] - a->lo[k]) / 2.;
            s.ra[k] = mid - (a->lo[k] + a->hi[k]) / 2.; s.rb[k] = mid - (b->lo[k] + b->hi[k]) / 2.;
        }
        if (!is || !(s.side[j->way] > 1e-4) || !(s.area < 1e6)) continue;
        s.good = (0.6 + 0.8 * hash_unit(seed, i)) * least(a->weak, b->weak);
        s.turns = s.slides = 1.; stiffness(&s); PUSH(&own, w.all, s);
    }
    for (int k = 0; k < 2; k++) { SIZED(&own, w.x[k], n); FILL(w.x[k], ((Six){{0.}})); } SIZED(&own, w.r, n); SIZED(&own, w.z, n); SIZED(&own, w.p, n); SIZED(&own, w.q, n); SIZED(&own, w.inv, n); SIZED(&own, w.stands, n); SIZED(&own, w.holds, n); SIZED(&own, w.loose, n); SIZED(&own, w.load, n); FILL(w.loose, 0); FILL(w.load, 0.);
    // By the height of the upper one, for what lies on what.
    { Keyeds k = {0}, spare = {0}; Springs in = {0}; SIZED(&own, in, w.all.n); for (size_t i = 0; i < w.all.n; i++) PUSH(&own, k, ((Keyed){place(within(of->p[w.all.p[i].b].lo[1] + 1e6, 0., 2e6) * 1e6), (uint32_t)i})); sort_keyed(&own, &k, &spare, 1); for (size_t i = 0; i < k.n; i++) in.p[i] = w.all.p[k.p[i].v]; w.all = in; }
    if (n) patches(&w);
    bool fine = false;
    for (int go = 0;; go++) {
        const size_t now = dropped(&w); double worst = 0.; size_t broke = 0;
        fell += now;
        // With that gone what is left may lie on a joint again that was pulled open.
        if (now && go) for (size_t i = 0; i < w.all.n; i++) { Spring *s = &w.all.p[i]; if (s->is == OPEN && s->again < 3 && !of->p[s->a].gone && !of->p[s->b].gone) { s->again++; s->is = BROKEN; s->turns = s->slides = 0.5; stiffness(s); } }
        insides(&w); between(&w);
        // The push is asked about only where the weight alone is borne.
        bool pushed = false, came = settled(&w, 0, fine ? 1e-8 : 1e-6);
        for (int push = 0; push < 2 && worst <= 1.; push++) {
            if (push) { came = settled(&w, 1, fine ? 1e-8 : 1e-6) && came; pushed = true; }
            for (size_t i = 0; i < w.all.n; i++) { Spring *s = &w.all.p[i]; if (s->is == OPEN) continue; carried(s, &w.x[push].p[s->a], &w.x[push].p[s->b], s->f[push], s->m[push]); s->asked = push ? asked_most(s) : asked(s, 0., NULL); worst = most(worst, s->asked); }
        }
        // The worst ones first: with them gone the others may be asked for less.
        const double limit = go > 20 ? 1. : least(most(1., worst * 0.55), go > 8 ? 1.25 : 2.);
        for (size_t i = 0; i < w.all.n; i++) { Spring *s = &w.all.p[i]; if (s->is != OPEN && s->asked > limit * (1. - 1e-12) && worst > 1.) { if (go < 400) gives(s, pushed); else s->is = OPEN; broke++; } }
        if (!came && !broke) for (size_t i = 0; i < w.all.n; i++) if (w.all.p[i].is == BROKEN) { w.all.p[i].is = OPEN; broke++; }
        if (!broke && fine) break;
        // Roughly until nothing more goes, then as it truly is.
        fine = !broke;
    }
    mem_close(&own);
    return fell;
}
