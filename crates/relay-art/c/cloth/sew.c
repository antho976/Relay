// Rows of cloth folded across the sheet of sheet.c: how much longer the cloth is than the row says how deep its folds are, as it does in the
// hand. A row's folds are worked out in the plane, where they are known not to cross, and tiers over each other are lifted by what is under
// them, so cloth sewn like this never goes through itself. The second half of src/cloth/sew.rs in C.
#include "cloth/sew.h"
#include "cloth/in.h"

enum { N = SEW_ROUND, MOST_POINTS = 160000, CLOSER = 4, PER = 16 };       // CLOSER: how often rows are put between those where a fold goes through the next one; PER: points of a fold
#define PLACED(call) do { Why why_ = (call); if (why_) return why_; } while (0)
static const double PI = 3.14159265358979323846264338327950288;
const char *const cloth_FOLDS[8][2] = {
    {"gathered", "small folds at the seam that run into fewer, deeper ones"}, {"knife", "pressed pleats that all lie one way"}, {"box", "pressed pleats raised in pairs"},
    {"inverted", "pressed pleats that meet at the front of the cloth"}, {"accordion", "a narrow zigzag, open to the hem"}, {"flounce", "flat at the seam and full at the hem, as cut from a ring"},
    {"draped", "a few soft folds"}, {"flat", "none"}};
const char *const cloth_HEMS[3] = {"straight", "points", "scallops"};

/// A number from 0 to 1 for a seed and a place in it.
static double roll(uint64_t seed, uint64_t i) {
    uint64_t z = seed * 0x9e3779b97f4a7c15u + i * 0xbf58476d1ce4e5b9u + 0x94d049bb133111ebu;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9u;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebu;
    return (double)((z ^ (z >> 31)) >> 11) / 9007199254740992.;
}

typedef struct { const ClothRide *r; RideWith out; } Riding;
static void riding_in(void *of, size_t from, size_t to) {
    const Riding *o = of;
    for (size_t p = from; p < to; p++) {
        RideSpot s = AT(o->r->on, p);
        RideGrid g = AT(o->r->grids, s.grid);
        uint32_t nu = g.n[0], nv = g.n[1], cols = g.closed ? nu : nu + 1;
        // Smooth from each to the next.
        int64_t at[2];
        float by[2][3];
        for (int k = 0; k < 2; k++) {
            float i = withinf(roundf(s.at[k]), 0.f, (float)g.n[k]), t = s.at[k] - i, a = 0.5f - t, b = 0.5f + t;
            at[k] = i == i ? (int64_t)i : 0;
            by[k][0] = 0.5f * (a * a);
            by[k][1] = 0.75f - t * t;
            by[k][2] = 0.5f * (b * b);
        }
        RideShares w = {0};
        for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) {
            int64_t y = at[1] - 1 + j, x = at[0] - 1 + i, u = (int64_t)nu;
            y = y < 0 ? 0 : y > (int64_t)nv ? (int64_t)nv : y;
            x = g.closed ? (u ? (x % u + u) % u : 0) : x < 0 ? 0 : x > u ? u : x;
            uint32_t v = g.from + (uint32_t)y * cols + (uint32_t)x;
            size_t k = 0;
            while (k < w.n && SPOT(w.c, k).v != v) k++;
            if (k == w.n) { SPOT(w.c, k).v = v; SPOT(w.c, k).by = by[0][i] * by[1][j]; w.n++; } else SPOT(w.c, k).by += by[0][i] * by[1][j];
        }
        AT(o->out, p) = w;
    }
}
RideWith cloth_ride_with(Mem *m, const ClothRide *r, unsigned threads) {
    Riding o = {.r = r};
    SIZED(m, o.out, r->on.n);
    share(r->on.n, 512, threads, riding_in, &o);
    return o.out;
}

// ------------------------------------------------------------------ the folds

LIST(Reals, RealRows);
/// Rows of folded cloth: where each of its points is along the row, a share of it, how far out of the sheet, and where on the flat cloth.
/// `faces`: the middle of each pleat's own face, along the cloth.
typedef struct { RealRows s, h, w; Reals faces; } Folded;
/// How a row's folds are asked for; `small`: how much of its folds are the small ones by a seam.
typedef struct { double v, long_, cloth, small; } Row;
LIST(Row, Rows);

typedef struct { size_t k; double t; } Part;
LIST(Part, Parts);
typedef struct { const Rows *rows; size_t n, m; double last; uint64_t seed; bool closed; Reals share_, deep, lean, ends; Parts at; Folded *out; Reals bad; } Waving;
static double round_of(const Waving *o, const double *of, size_t k, double t) {
    int64_t n = (int64_t)o->n, i = (int64_t)k;
    double x = t - 0.5;
    if (x < 0.) i--;
    int64_t j = i + 1;
    if (o->closed) { i = (i % n + n) % n; j = (j % n + n) % n; } else { i = i < 0 ? 0 : i > n - 1 ? n - 1 : i; j = j < 0 ? 0 : j > n - 1 ? n - 1 : j; }
    return of[i] + (of[j] - of[i]) * sew_smooth(rem_of(x, 1.));
}
static const double T = 1.95;
static double bent_to(double x, double k) { return T * tanh(x * k / T); }
static double across(const Waving *o, const double *turn, double k) {
    double s = -0., a = cos(bent_to(turn[0], k));
    for (size_t j = 0; j < o->m; j++) { double b = cos(bent_to(turn[j + 1], k)); s += (a + b) / 2. * (AT(o->share_, j + 1) - AT(o->share_, j)); a = b; }
    return s;
}
static void waves_in(void *of, size_t from, size_t to) {
    const Waving *o = of;
    const size_t m = o->m, n = o->n;
    Mem own;
    mem_open(&own);
    for (size_t j = from; j < to; j++) {
        const Row r = AT(*o->rows, j);
        double *s = SPAN(AT(o->out->s, j), 0, m + 1), *h = SPAN(AT(o->out->h, j), 0, m + 1), *w = SPAN(AT(o->out->w, j), 0, m + 1);
        for (size_t i = 0; i <= m; i++) { w[i] = AT(o->share_, i) * r.cloth; s[i] = AT(o->share_, i); h[i] = 0.; }
        const double ratio = r.long_ / r.cloth;
        if (ratio >= 0.9995) continue;
        const double x = within(r.v / o->last, 0., 1.);
        Reals turn = {0}, low = {0}, foot = {0};
        for (size_t i = 0; i <= m; i++) {
            Part p = AT(o->at, i);
            double phase = TAU * p.t, own_ = round_of(o, o->deep.p, p.k, p.t) * (1. - (1. - AT(o->ends, p.k)) * sew_smooth(x * 1.4));
            // Three small ones for each large one at the seam, their depths each its own.
            double kind = 0.75 + 0.5 * roll(o->seed ^ 0x19, (uint64_t)(p.k * 3) + (uint64_t)place(p.t * 3.));
            PUSH(&own, turn, own_ * (1. - r.small) * sin(phase) + r.small * kind * sin(3. * phase) + 0.35 * r.small * (1. - r.small) * sin(2. * phase + 1.));
        }
        double lo = 0., hi = 40., most_ = across(o, turn.p, hi);
        if (most_ > ratio) { AT(o->bad, j * 2) = 1. / ratio; AT(o->bad, j * 2 + 1) = 1. / most_; continue; }
        for (int i = 0; i < 22; i++) { double k = (lo + hi) / 2.; if (across(o, turn.p, k) > ratio) lo = k; else hi = k; }
        const double k = (lo + hi) / 2.;
        s[0] = h[0] = 0.;
        for (size_t i = 0; i < m; i++) {
            double a = bent_to(AT(turn, i), k), b = bent_to(AT(turn, i + 1), k), d = AT(o->share_, i + 1) - AT(o->share_, i);
            s[i + 1] = s[i] + (cos(a) + cos(b)) / 2. * d;
            h[i + 1] = h[i] + (sin(a) + sin(b)) / 2. * d;
        }
        // Each fold ends where it began, on the sheet.
        for (size_t f = 0, i = 0; f <= n; f++) { while (i <= m && AT(o->at, i).k < f) i++; PUSH(&own, foot, h[i <= m ? i : m]); }
        for (size_t i = 0; i < n; i++) PUSH(&own, low, 0.);
        for (size_t i = 0; i <= m; i++) { Part p = AT(o->at, i); h[i] = h[i] - AT(foot, p.k) - (AT(foot, p.k + 1) - AT(foot, p.k)) * p.t; AT(low, p.k) = least(AT(low, p.k), h[i]); }
        for (size_t i = 0; i <= m; i++) { Part p = AT(o->at, i); h[i] -= least(round_of(o, low.p, p.k, p.t), AT(low, p.k)); }
        // A fold hangs over to one side.
        const double whole_ = s[m];
        for (size_t i = 0; i <= m; i++) { Part p = AT(o->at, i); s[i] = s[i] / whole_ + h[i] * round_of(o, o->lean.p, p.k, p.t) * (1. - r.small) * sew_smooth(x * 2.) * r.cloth / r.long_; }
        for (size_t i = 0; i <= m; i++) h[i] = h[i] * r.cloth;
    }
    mem_close(&own);
}
/// Soft folds: the way the cloth is turned goes to and fro along it, so far that it is as long as it is. `n` of them round it.
static Why waves(Mem *m_, const Rows *rows, size_t n, double uneven, uint64_t seed, bool closed, const Reals *stops, unsigned threads, Folded *out) {
    Waving o = {.rows = rows, .n = n, .m = n * PER, .last = 1e-9, .seed = seed, .closed = closed, .out = out};
    // Each fold as wide as it came out, and as deep; and how far down it is a fold at all: some of them end in the cloth.
    Reals wide_ = {0}, from = {0};
    double all = -0.;
    for (uint64_t i = 0; i < n; i++) {
        double w = 1. + uneven * 0.9 * (roll(seed, i) - 0.5);
        PUSH(m_, wide_, w);
        all += w;
        PUSH(m_, o.deep, 1. + uneven * 0.7 * (roll(seed ^ 0x51, i) - 0.5));
        PUSH(m_, o.lean, uneven * 1.1 * (roll(seed ^ 0xa3, i) - 0.5));
        PUSH(m_, o.ends, roll(seed ^ 0x77, i) < uneven * 0.3 ? 0.25 : 1.);
    }
    PUSH(m_, from, 0.);
    for (size_t i = 0; i < n; i++) { double f = AT(from, i) + AT(wide_, i) / all; PUSH(m_, from, f); }
    for (size_t j = 0; j <= o.m; j++) PUSH(m_, o.share_, (double)j / (double)o.m);
    // A corner of its hem is a point of the cloth.
    for (size_t i = 0; i < stops->n; i++) { size_t k = place(round(AT(*stops, i) * (double)o.m)); if (k > 0 && k < o.m) AT(o.share_, k) = AT(*stops, i); }
    for (size_t j = 0; j <= o.m; j++) {
        double x = AT(o.share_, j);
        size_t k = 0, size = from.n;
        while (k < size) { size_t mid = k + (size - k) / 2; if (AT(from, mid) <= x) k = mid + 1; else size = mid; }
        k = k < 1 ? 1 : k > n ? n : k;
        PUSH(m_, o.at, ((Part){k - 1, within((x - AT(from, k - 1)) / (AT(from, k) - AT(from, k - 1)), 0., 1.)}));
    }
    ZEROED(m_, o.bad, rows->n * 2);
    for (size_t j = 0; j < rows->n; j++) {
        Reals r[3] = {{0}, {0}, {0}};
        for (int k = 0; k < 3; k++) SIZED(m_, r[k], o.m + 1);
        PUSH(m_, out->s, r[0]);
        PUSH(m_, out->h, r[1]);
        PUSH(m_, out->w, r[2]);
        o.last = most(o.last, AT(*rows, j).v);
    }
    share(rows->n, 1, threads, waves_in, &o);
    for (size_t j = 0; j < rows->n; j++) if (AT(o.bad, j * 2) != 0.) return cloth_why(m_, "%.1f times its line's length is more cloth than folds like these take: full=%.1f at most, or pleats", AT(o.bad, j * 2), AT(o.bad, j * 2 + 1));
    return NULL;
}

/// Pressed folds. Each is a line of creases, the cloth between two of them straight: as wide a part shows as they lie apart, and what is over
/// goes back under it. Down to where they are sewn they are shut; below, each opens as far as the sheet widens, which for a strip of a known
/// length is one angle. `high`: how high the shut layers stand.
typedef enum { KNIFE, BOXED, ACCORDION } PleatKind;
typedef struct { size_t n; PleatKind kind; double gap, high, soft; } Pleats;
typedef struct { D2 q; double l; } Creased;
LIST(Creased, CreasedLine);
static double flat_by(double x, double h) { return sqrt(most(x * x - h * h, 0.)); }
/// The strips of one pleat for a row it is shut in, that is so far from the next: what shows and what goes back; of a box also what is behind.
static void strips(const Pleats *p, double apart_, double cloth, double o[3]) {
    o[2] = 0.;
    if (p->kind == ACCORDION) { o[0] = o[1] = cloth / 2.; return; }
    if (p->kind == BOXED) { double d = least((cloth - apart_) / 4., apart_ * (1. - p->gap) * 0.498); o[0] = apart_ * (1. - p->gap); o[1] = d; o[2] = apart_ * p->gap + 2. * d; return; }
    // As flat as its layers let it be.
    double l = least(p->high, cloth * 0.24), h = cloth / 2.;
    #define F(r) ({ double r_ = (r), c_ = cloth - r_; sqrt(most(c_ * c_ - p->high * p->high, 0.)) - sqrt(most(r_ * r_ - p->high * p->high, 0.)); })
    if (!(F(l) < apart_)) for (int i = 0; i < 40; i++) { double mid = (l + h) / 2.; if (F(mid) > apart_) l = mid; else h = mid; }
    #undef F
    o[0] = cloth - l;
    o[1] = l;
}
static D2 toward(D2 a, D2 q, double t) { return d2(a.c[0] + (q.c[0] - a.c[0]) * t, a.c[1] + (q.c[1] - a.c[1]) * t); }
static void pleats(Mem *m, const Rows *rows, double sewn, const Pleats *p, double uneven, uint64_t seed, Folded *out) {
    const size_t n = p->n;
    Row at_sewn = AT(*rows, 0);
    for (size_t j = rows->n; j-- > 0;) if (AT(*rows, j).v <= sewn + 1e-9) { at_sewn = AT(*rows, j); break; }
    const double whole_ = at_sewn.cloth / (double)n, last = AT(*rows, rows->n - 1).v;
    double kept[3];
    strips(p, at_sewn.long_ / (double)n, whole_, kept);
    // As many points on a strip in every row.
    const double width[4] = {kept[0], kept[1], kept[2], kept[1]};
    const size_t kinds = p->kind == BOXED ? 4 : 2;
    size_t many[4] = {0};
    for (size_t i = 0; i < kinds; i++) many[i] = place(within(ceil(width[i] / 0.008), 1., 7.));
    for (size_t i = 0; i < n; i++) PUSH(m, out->faces, (double)i * whole_ + kept[0] / 2.);
    for (size_t j = 0; j < rows->n; j++) {
        const Row r = AT(*rows, j);
        const bool open = r.v > sewn + 1e-9;
        double of[3] = {kept[0], kept[1], kept[2]};
        if (!open) strips(p, r.long_ / (double)n, whole_, of);
        const double f = of[0], b = of[1], back = of[2];
        // No two open quite alike.
        const double loose = open ? least((r.v - sewn) / most(last - sewn, 1e-6), 1.) * uneven : 0.;
        Reals apart_ = {0}, s = {0}, h = {0}, w = {0};
        double sum = -0.;
        for (size_t i = 0; i < n; i++) { double a = 1. + loose * 0.5 * (roll(seed, i) - 0.5); PUSH(m, apart_, a); sum += a; }
        const double by = r.long_ / sum;
        for (size_t i = 0; i < n; i++) AT(apart_, i) *= by;
        if (p->kind == BOXED) {
            double mean = r.long_ / (double)n, low = MOST;
            for (size_t i = 0; i < n; i++) low = least(low, AT(apart_, i));
            double k = within((mean - back * 1.005) / most(mean - low, 1e-9), 0., 1.);
            for (size_t i = 0; i < n; i++) AT(apart_, i) = mean + (AT(apart_, i) - mean) * k;
        }
        double from[2] = {0., 0.};
        CreasedLine creases = {0};
        Reals next = {0};
        for (size_t i = 0; i < n; i++) {
            const double a = AT(apart_, i);
            // The creases of this one, along the row and out, and how far along the cloth.
            Creased c[5];
            size_t k = 0;
            if (p->kind != BOXED) {
                const double least_ = least(p->high, b * 0.98);
                double l, u;
                const bool shut = p->kind == KNIFE && a <= flat_by(f, b) - flat_by(b, b);
                if (shut) { l = least_; u = b; for (int t = 0; t < 40; t++) { double mid = (l + u) / 2.; if (flat_by(f, mid) - flat_by(b, mid) < a) l = mid; else u = mid; } }
                else { l = 0.; u = least(b, f); for (int t = 0; t < 40; t++) { double mid = (l + u) / 2.; if (flat_by(f, mid) + flat_by(b, mid) > a) l = mid; else u = mid; } }
                const double hi = (l + u) / 2., x = flat_by(f, hi);
                c[k++] = (Creased){d2(0., hi), 0.};
                c[k++] = (Creased){d2(x, 0.), f};
                c[k++] = (Creased){d2(shut ? x - flat_by(b, hi) : x + flat_by(b, hi), hi), f + b};
            } else {
                const double over = (f + back - a) / 2., hi = most(sqrt(most(b * b - over * over, 0.)), least(p->high, b * 0.98));
                c[k++] = (Creased){d2(0., hi), 0.};
                c[k++] = (Creased){d2(f, hi), f};
                c[k++] = (Creased){d2(f - over, 0.), f + b};
                c[k++] = (Creased){d2(f - over + back, 0.), f + b + back};
                c[k++] = (Creased){d2(a, hi), f + 2. * b + back};
            }
            const double wide_ = a / (c[k - 1].q.c[0] - c[0].q.c[0]);
            for (size_t e = 0; e + 1 < k; e++) PUSH(m, creases, ((Creased){d2(from[0] + c[e].q.c[0] * wide_, c[e].q.c[1]), from[1] + c[e].l}));
            PUSH(m, next, c[k - 1].q.c[1]);
            from[0] = from[0] + a;
            from[1] = from[1] + c[k - 1].l;
        }
        // Two that open unlike meet at one height.
        const size_t count = creases.n, each = count / n;
        for (size_t i = 0; i < n; i++) AT(creases, (i + 1) * each % count).q.c[1] = AT(next, i);
        for (size_t i = 0; i < count; i++) {
            const Creased a = AT(creases, i);
            Creased before = AT(creases, i ? i - 1 : count - 1), after = AT(creases, i + 1 < count ? i + 1 : 0);
            if (!i) before = (Creased){d2(before.q.c[0] + -1. * r.long_, before.q.c[1]), before.l + -1. * from[1]};
            if (i + 1 == count) after = (Creased){d2(after.q.c[0] + 1. * r.long_, after.q.c[1]), after.l + 1. * from[1]};
            const double l = a.l - before.l, u = after.l - a.l, cut = least(p->soft, least(l, u) * 0.35);
            const D2 x = toward(a.q, before.q, cut / l), y = toward(a.q, after.q, cut / u);
            #define PUT(where, cloth_) do { D2 at_ = (where); PUSH(m, s, at_.c[0]); PUSH(m, h, at_.c[1]); PUSH(m, w, cloth_); } while (0)
            PUT(x, a.l - cut);
            PUT(d2((x.c[0] + y.c[0]) / 4. + a.q.c[0] / 2., (x.c[1] + y.c[1]) / 4. + a.q.c[1] / 2.), a.l);
            PUT(y, a.l + cut);
            // A wide strip is a little round: out where it shows. Round a hip straight ones would cut into each other.
            const size_t strip = i % kinds, own = many[strip];
            for (size_t e = 1; e <= own; e++) {
                double t = (double)e / (double)(own + 1);
                t = cut / u + (1. - 2. * cut / u) * t;
                D2 q = toward(a.q, after.q, t);
                double bow = strip == 0 && open ? u * 0.05 * sin(PI * t) : 0.;
                PUT(d2(q.c[0], q.c[1] + bow), a.l + u * t);
            }
            #undef PUT
        }
        // The first crease again, where the last one ends.
        const double s0 = AT(s, 0) + r.long_, h0 = AT(h, 0), w0 = AT(w, 0) + from[1];
        PUSH(m, s, s0);
        PUSH(m, h, h0);
        PUSH(m, w, w0);
        for (size_t i = 0; i < s.n; i++) AT(s, i) = AT(s, i) / r.long_;
        PUSH(m, out->s, s);
        PUSH(m, out->h, h);
        PUSH(m, out->w, w);
    }
}

// ------------------------------------------------------------------ made

/// How cloth of this kind folds by itself: how wide a fold it takes.
static double natural(const RClothFall *f) { return 2.6 * cbrt(f->fabric.bend / (f->fabric.weight * 9.81)); }
/// From a layer to the next.
static double clear_of(const RClothFall *f) { return f->gap * 2. + 0.0015; }
static const char *too_many(Mem *m, size_t n, double wide_, size_t points) {
    return cloth_why(m, "%zu folds of %.1f cm are %zu points, more than one cloth is made of (%d): wide=%.3f or wider, or fewer tiers", n, wide_ * 100., points, MOST_POINTS, wide_ * sqrt((double)points / (double)MOST_POINTS) * 1.05);
}
/// How many points the sheet a cloth moves by has, round it and down.
static void few(const SewSheet *s, size_t n[2]) {
    double wide_ = 0.;
    for (size_t i = 0; i < s->long_.n; i++) wide_ = most(wide_, AT(s->long_, i));
    n[0] = place(within(round(wide_ / 0.03), 8., 96.));
    n[1] = place(within(round((AT(s->v, s->v.n - 1) - AT(s->v, 0)) / 0.03), 2., 60.));
}
/// A place on a sheet in the steps of the few points it moves by.
static RideSpot on_grid(const SewSheet *s, const size_t n[2], size_t grid, double u, double v) {
    return (RideSpot){(uint32_t)grid, {(float)((s->closed ? rem_of(u, 1.) : within(u, 0., 1.)) * (double)n[0]), (float)within((v - AT(s->v, 0)) / (AT(s->v, s->v.n - 1) - AT(s->v, 0)), 0., 1.) * (float)n[1]}};
}
static void coarse(Mem *m, const SewSheet *s, ClothRide *r, bool over) {
    size_t n[2];
    few(s, n);
    const size_t cols = s->closed ? n[0] : n[0] + 1;
    const uint32_t base = (uint32_t)r->at.n;
    const double from = AT(s->v, 0), to = AT(s->v, s->v.n - 1);
    PUSH(m, r->grids, ((RideGrid){base, {(uint32_t)n[0], (uint32_t)n[1]}, s->closed}));
    const size_t seam = place(round((0. - from) / (to - from) * (double)n[1]));
    for (size_t j = 0; j <= n[1]; j++) for (size_t i = 0; i < cols; i++) {
        D3 out;
        if (j == seam || (over && j < seam)) PUSH(m, r->held, (uint32_t)r->at.n);
        PUSH(m, r->at, thin3(sew_at(s, (double)i / (double)n[0], from + (to - from) * (double)j / (double)n[1], &out)));
    }
    #define ID(i, j) (base + (uint32_t)((j) * cols + (s->closed ? (i) % cols : (i))))
    for (size_t j = 0; j < n[1]; j++) for (size_t i = 0; i < n[0]; i++) {
        const Tri two[2] = {{{ID(i, j), ID(i + 1, j), ID(i, j + 1)}}, {{ID(i + 1, j), ID(i + 1, j + 1), ID(i, j + 1)}}};
        for (int k = 0; k < 2; k++) PUSH(m, r->tris, s->turned ? ((Tri){{two[k].v[0], two[k].v[2], two[k].v[1]}}) : two[k]);
    }
    #undef ID
}

typedef struct { D3 *at; const D3 *ways; size_t n, cols, rows; bool closed; const Bvh *skin; double gap; Reals need; } Over;
static size_t beside(const Over *o, int64_t j, int64_t i) {
    int64_t rows = (int64_t)o->rows, cols = (int64_t)o->cols;
    j = j < 0 ? 0 : j > rows - 1 ? rows - 1 : j;
    i = o->closed ? (i % cols + cols) % cols : i < 0 ? 0 : i > cols - 1 ? cols - 1 : i;
    return (size_t)(j * cols + i);
}
static void over_in(void *of, size_t from, size_t to) {
    static const double OUT_ = 0.03;
    const Over *o = of;
    for (size_t v = from; v < to; v++) {
        int64_t j = (int64_t)(v / o->cols), i = (int64_t)(v % o->cols);
        const size_t near[5] = {v, beside(o, j - 1, i), beside(o, j + 1, i), beside(o, j, i - 1), beside(o, j, i + 1)};
        double need = 0.;
        for (int k = 0; k < 5; k++) {
            D3 q = dmul(dadd(o->at[v], o->at[near[k]]), 0.5);
            Hit h;
            if (bvh_ray(o->skin, thin3(dadd(q, dmul(o->ways[v], OUT_))), thin3(dmul(o->ways[v], -1.)), (float)(OUT_ + o->gap), &h)) need = most(need, o->gap - ((double)h.t - OUT_));
        }
        AT(o->need, v) = need;
    }
}
/// A flat strip brought out over what stands up under it, the edge of a waistband, which is finer than what it was shaped on: to the highest
/// near by, evened out.
static void over_all(Mem *m, Over o, unsigned threads) {
    o.rows = o.n / o.cols;
    SIZED(m, o.need, o.n);
    share(o.n, 256, threads, over_in, &o);
    bool any = false;
    for (size_t v = 0; v < o.n; v++) any |= !(AT(o.need, v) < 1e-4);
    if (!any) return;
    Reals high = {0}, even = {0};
    for (int turn = 0; turn < 2; turn++) for (size_t v = 0; v < o.n; v++) {
        int64_t j = (int64_t)(v / o.cols), i = (int64_t)(v % o.cols);
        double s = 0.;
        for (int a = -2; a <= 2; a++) for (int b = -2; b <= 2; b++) { double x = AT(*(turn ? &high : &o.need), beside(&o, j + a, i + b)); s = turn ? s + x : most(s, x); }
        if (turn) PUSH(m, even, s); else PUSH(m, high, s);
    }
    for (size_t v = 0; v < o.n; v++) o.at[v] = dadd(o.at[v], dmul(o.ways[v], AT(even, v) / 25.));
}

typedef struct { double v, high, out; } Lifted;
LIST(Lifted, Lifts);
typedef struct { D3s l; bool closed; SewPart part; RSewing s; D3s to; bool puff; } Line;
LIST(Line, Lines);
static int by_real(const void *a, const void *b) { return order64(*(const double *)a, *(const double *)b); }
static D3 middle_line(const SeamLooks *l) { D3 s = d3(0., 0., 0.); for (size_t i = 0; i < l->n; i++) s = dadd(s, AT(*l, i).at); return dmul(s, 1. / (double)l->n); }
static bool is_throat(const RSewing *s, SewPart p) { return recipe_is(s->folds, "flat") && s->h < 0.06 && p.on == ON_NECK; }
/// How much of a hem cut in points is cut away: none at a tip, one of which is in front, or between two of the tier above.
static double short_of(const RSewing *s, size_t k, double x) {
    double y = (x - 0.5) * (double)s->points + (double)k * 0.5;
    y = fabs(y - round(y)) * 2.;
    return recipe_is(s->hem, "points") ? y : recipe_is(s->hem, "scallops") ? 1. - sqrt(most(1. - y * y, 0.)) : 0.;
}
static double out_at(const SewSheet *s, double v) { return s->closed ? sew_long(s, v) / TAU : v * 0.2; }
static double near_on(const Reals *v, int64_t i) { int64_t n = (int64_t)v->n; return AT(*v, i < 0 ? 0 : i > n - 1 ? n - 1 : i); }
/// How far a tier is lifted by those under it, every 4 mm down: over what starts under it at a slant, and from there straight down; without a
/// crease where it goes over a seam: the highest near by, evened out.
static Reals lifted(Mem *m, const SewSheet *sheet, const Lifts *over, double to) {
    static const double FINE = 0.004;
    enum { R = 9 };
    Reals raw = {0}, high = {0}, even = {0};
    size_t n = place((to + 0.08) / FINE) + 9;
    for (size_t i = 0; i < n; i++) {
        double v = (double)i * FINE, r = out_at(sheet, v), o = 0.;
        for (size_t k = 0; k < over->n; k++) { Lifted l = AT(*over, k); o = most(o, l.high - most(l.v - v, 0.) * 0.5 - (v > l.v ? most(r - l.out, (v - l.v) * 0.02) : 0.)); }
        PUSH(m, raw, o);
    }
    for (int64_t i = 0; i < (int64_t)n; i++) { double o = 0.; for (int64_t k = -R; k <= R; k++) o = most(o, near_on(&raw, i + k)); PUSH(m, high, o); }
    for (int64_t i = 0; i < (int64_t)n; i++) { double o = -0.; for (int64_t k = -R; k <= R; k++) o += near_on(&high, i + k) * (double)(R + 1 - (k < 0 ? -k : k)); PUSH(m, even, o / (double)((R + 1) * (R + 1))); }
    return even;
}
static double up_at(const Reals *even, bool any, double v) {
    if (!any) return 0.;
    double x = least(most(v, 0.) / 0.004, (double)even->n - 1.001);
    size_t i = place(x);
    return AT(*even, i) + (AT(*even, i + 1) - AT(*even, i)) * (x - (double)i);
}

/// The lines a piece is sewn on: along a garment's edge, away from that; or on a body.
static Why lines_of(Mem *m, const ClothSewing *o, const SewBody *body, const RSewing *s, Lines *all) {
    if (s->edge) {
        if (!o->edge) return "frill() is for a garment, cloth.wear(..)";
        const ClothPattern *p = o->edge;
        if (!s->along.n) return "a frill is sewn along an edge: say which";
        Text name = AT(s->along, 0);
        for (size_t i = 0; i < p->lines.n; i++) {
            ClothLine l = AT(p->lines, i);
            if (!recipe_is(name, l.name) || l.v.n <= 3) continue;
            Flags is = {0};
            Line one = {.closed = l.closed, .s = *s};
            ZEROED(m, is, p->at.n);
            for (size_t k = 0; k < l.v.n; k++) { AT(is, AT(l.v, k)) = 1; PUSH(m, one.l, AT(p->at, AT(l.v, k))); }
            one.part = sew_part(m, body, middle_of(one.l));
            // Away from the garment.
            D3 away = d3(0., 0., 0.), down = d3(0., 0., -1.);
            for (size_t t = 0; t < p->tris.n; t++) {
                const uint32_t *v = AT(p->tris, t).v;
                if (AT(is, v[0]) + AT(is, v[1]) + AT(is, v[2]) != 2) continue;
                int off = !AT(is, v[0]) ? 0 : !AT(is, v[1]) ? 1 : 2, a = off == 0, b = off == 2 ? 1 : 2;
                away = dadd(away, dsub(dmul(dadd(AT(p->at, v[a]), AT(p->at, v[b])), 0.5), AT(p->at, v[off])));
            }
            D3s axis = sew_line(m, body, one.part);
            if ((one.part.on == ON_ARM || one.part.on == ON_LEG) && axis.n > 1) down = dsub(AT(axis, axis.n - 1), AT(axis, 0));
            one.s.up = ddot(away, down) < 0.;
            PUSH(m, *all, one);
        }
        return all->n ? NULL : cloth_why(m, "this garment has no edge named %s; it has %s", rig_quoted(m, cloth_why(m, "%.*s", (int)name.n, name.p)), cloth_line_names(m, p));
    }
    for (size_t i = 0; i < o->along.n; i++) {
        SeamLine l = AT(o->along, i);
        if (!l.l.n) return "a line it is sewn on has no places";
        D3 middle = middle_line(&l.l);
        Line one = {.closed = l.closed, .s = *s, .part = sew_part(m, body, middle)};
        double reach = one.part.on == ON_TRUNK ? 1. : 0.3;
        // A strip round a neck lies on the neck, though the shoulders come as high.
        Bvh skin = is_throat(s, one.part) ? sew_throat(m, body, 0.105) : sew_skin(m, body, one.part, false);
        one.l = sew_drawn(m, l.l, l.closed, &skin, reach);
        if (one.l.n < 4) {
            const char *names = "";
            for (size_t k = 0; k < s->along.n; k++) { Text t = AT(s->along, k); names = cloth_why(m, "%s%s%.*s", names, k ? ", " : "", (int)t.n, t.p); }
            return cloth_why(m, "the line it is sewn on finds nothing to lie on: %s should be on the body", names);
        }
        if (s->to.is) {
            // On the same limb.
            const SeamLine *end = NULL;
            double best = 0.;
            for (size_t k = 0; k < o->to.n; k++) {
                const SeamLine *e = &AT(o->to, k);
                if (!e->closed) continue;
                double d = dlen(dsub(middle_line(&e->l), middle));
                if (!end || order64(d, best) < 0) { end = e; best = d; }
            }
            if (!end) return cloth_why(m, "to=%s is no ring round a limb", rig_quoted(m, cloth_why(m, "%.*s", (int)s->to.v.n, s->to.v.p)));
            one.puff = true;
            one.to = sew_drawn(m, end->l, true, &skin, reach);
            if (!one.to.n) return "the ring its other end is held by finds nothing to lie on";
        }
        PUSH(m, *all, one);
    }
    return NULL;
}
/// Under a skirt there are two legs, and round it one line.
static void once(Mem *m, Lines *all) {
    typedef struct { D3 c; double r; } Ring;
    LIST(Ring, Rings);
    Rings rings = {0};
    size_t n = 0;
    for (size_t i = 0; i < all->n; i++) {
        Line l = AT(*all, i);
        Ring one = {middle_of(l.l), -0.};
        for (size_t k = 0; k < l.l.n; k++) one.r += dlen(dsub(AT(l.l, k), one.c));
        one.r = one.r / (double)l.l.n;
        bool again = false;
        for (size_t k = 0; k < i && l.closed; k++) { Ring o = AT(rings, k); again |= dlen(dsub(o.c, one.c)) < least(one.r, o.r) * 0.5 && fabs(one.r - o.r) < one.r * 0.2; }
        PUSH(m, rings, one);
        if (!again) AT(*all, n++) = l;
    }
    all->n = n;
}

typedef struct { Mem *m, *to; const RClothFall *f; const SewBody *body; ClothPattern *out; ClothRide *ride; } Making;
static Why one_line(const Making *mk, const Line *line_, size_t which) {
    Mem *m = mk->m, *to = mk->to;
    const RClothFall *f = mk->f;
    ClothPattern *out = mk->out;
    ClothRide *ride = mk->ride;
    RSewing s = line_->s;
    const bool closed = line_->closed, flat = recipe_is(s.folds, "flat"), boxed = recipe_is(s.folds, "box"), knife = recipe_is(s.folds, "knife"), accordion = recipe_is(s.folds, "accordion"), flounce = recipe_is(s.folds, "flounce"), draped = recipe_is(s.folds, "draped"), ends = line_->puff;
    const SewPart part = line_->part;
    D3 head;
    const double size = sew_bone(mk->body, "head", &head) ? within(head.c[2] / 1.545, 0.2, 4.) : 1., gap = f->gap + 0.0005;
    uint64_t seed0 = f->seed + (uint64_t)which * 977;
    bool pressed = knife || boxed || accordion || recipe_is(s.folds, "inverted");
    Bvh skin = is_throat(&s, part) ? sew_throat(m, mk->body, 0.105) : sew_skin(m, mk->body, part, part.on == ON_NECK && s.h < 0.5 * size);
    SewSheet sheet;
    if (ends) {
        Bvh other = sew_skin(m, mk->body, (SewPart){ON_TRUNK, 0.}, false);
        double long_;
        PLACED(sew_puffed(m, &s, line_->l, line_->to, part, mk->body, &skin, &other, gap, &sheet, &long_));
        s.h = long_;
        s.tiers = 1;
        s.head = 0.;
        pressed = false;
    } else PLACED(sew_sheet(m, &s, line_->l, closed, part, mk->body, &skin, gap, f->floor.is ? &f->floor.v : NULL, &sheet));
    double own = s.wide;
    if (!(own > 0.)) {
        if (knife || boxed || recipe_is(s.folds, "inverted")) own = within(s.h * 0.35, 0.012, 0.04);
        else if (accordion) own = within(s.h * 0.2, 0.006, 0.014);
        else if (draped) own = natural(f) * 2.2;
        else own = least(natural(f) * (1. + s.h * 0.9), s.h * 0.75 + 0.008);
        own = own * sqrt(size);
    }
    // How long a tier is and how far down its line each starts.
    const double tier = s.h / ((double)s.tiers + s.lap * (s.tiers > 1 ? 1. : 0.)), long_ = s.tiers > 1 ? tier * (1. + s.lap) : s.h;
    // From the inside out: each is lifted by what of the others is under it.
    Lifts lift = {0};
    const size_t base = out->at.n;
    size_t grid[2];
    few(&sheet, grid);
    // Of the tier that is being laid: rows it has besides its own, and how often it was laid again for them.
    Reals besides = {0};
    size_t again = 0;
    for (size_t left = s.tiers; left > 0;) {
        const size_t k = left - 1, was[7] = {out->at.n, out->tris.n, out->faces.n, out->lines.n, out->held.n, lift.n, ride->on.n};
        const double from = tier * (double)k, line = sew_long(&sheet, from);
        const uint64_t seed = seed0 + (uint64_t)k * 131;
        // ---- its rows: close together by the seam and where pleats are let go, and as far apart as folds change below
        Reals v = {0};
        if (k == 0 && s.head <= 0. && s.band > 0.) PUSH(m, v, -least(s.band * 0.4, 0.01));
        if (k == 0 && s.head > 0.) { size_t n = place(most(ceil(s.head / 0.004), 3.)); for (size_t i = n; i > 0; i--) PUSH(m, v, -s.head * (double)i / (double)n); }
        const double least_ = least(long_ / 7., 0.004), sewn = pressed ? least(s.sewn, long_ * 0.9) : 0.;
        double d = 0.;
        if (sewn > 0.) {
            size_t n = place(ceil(sewn / 0.012));
            for (size_t i = 0; i < n; i++) PUSH(m, v, sewn * (double)i / (double)n);
            d = sewn;
            if (s.band > 0. && k == 0 && n > 1) PUSH(m, v, 0.0045);
        }
        for (double step = least_; d < long_ - step * 0.6; step = least(least(step * 1.3, 0.014), long_ / 6.)) { PUSH(m, v, d); d += step; }
        PUSH(m, v, long_);
        if (ends) {
            // Held at both.
            Reals half = {0};
            for (size_t i = 0; i < v.n; i++) if (AT(v, i) < long_ * 0.5 - least_) PUSH(m, half, AT(v, i));
            v = COPY_OF(m, half);
            PUSH(m, v, long_ * 0.5);
            for (size_t i = half.n; i-- > 0;) PUSH(m, v, long_ - AT(half, i));
        }
        APPEND(m, v, besides);
        qsort(v.p, v.n, sizeof *v.p, by_real);
        // ---- how much cloth there is, and in how many folds
        double widest = 0., cloth = line * s.full;
        for (size_t i = 0; i < v.n; i++) widest = most(widest, sew_long(&sheet, from + AT(v, i)));
        size_t n, points;
        Rows row = {0};
        Folded folded = {0};
        if (pressed) {
            // What goes back under a box from both its sides meets behind it and no more.
            const double behind = boxed ? within(1. - (s.full - 1.) / 2. - 0.03, 0., 0.5) : 0.;
            n = place(round(line / (own / (1. - behind))));
            n = n > 3 ? n : 3;
            // Enough to go round where it is widest, with some left in the folds.
            cloth = most(cloth, widest * sew_spare(&s));
            for (size_t i = 0; i < v.n; i++) PUSH(m, row, ((Row){AT(v, i), sew_long(&sheet, from + AT(v, i)), cloth, 0.}));
            points = n > MOST_POINTS ? SIZE_MAX : n * 18 * v.n * s.tiers;
            if (points > MOST_POINTS) return too_many(m, n, own, points);
            pleats(m, &row, sewn, &(Pleats){n, knife ? KNIFE : accordion ? ACCORDION : BOXED, behind, within(f->gap * 2.4, 0.0028, 0.012), 0.0028}, s.uneven, seed, &folded);
        } else {
            cloth = flat ? line : most(cloth, line * 1.01);
            // Cloth cut straight does not go round what is wider than it: a flared one is cut wider at its foot.
            #define WIDE(at) ({ double d_ = (at), l_ = sew_long(&sheet, from + d_); flounce ? most(l_ * (1. + (s.full - 1.) * pow(within(d_ / long_, 0., 1.), 0.9)), l_) : flat ? l_ : most(cloth, l_ * (ends ? 1.02 : sew_spare(&s))); })
            n = place(round((flounce ? WIDE(long_) : cloth) / own));
            n = n > (closed ? 3 : 2) ? n : closed ? 3 : 2;
            points = n > MOST_POINTS ? SIZE_MAX : n * PER * v.n * s.tiers;
            if (points > MOST_POINTS) return too_many(m, n, own, points);
            const double near = draped ? own * 0.5 : own * 1.1;
            for (size_t i = 0; i < v.n; i++) {
                double at = AT(v, i), small = 0.;
                if (draped || recipe_is(s.folds, "gathered")) { double x = (ends ? least(at, long_ - at) : fabs(at)) / near; small = exp(-(x * x)) * 0.92; }
                PUSH(m, row, ((Row){most(at, 0.), sew_long(&sheet, from + at), WIDE(at), small}));
            }
            #undef WIDE
            Reals stops = {0};
            if (!recipe_is(s.hem, "straight")) for (uint32_t i = 0; i <= s.points * 2; i++) PUSH(m, stops, rem_of(0.5 + ((double)i - (double)k) * 0.5 / (double)s.points, 1.));
            PLACED(waves(m, &row, n, s.uneven, seed, closed, &stops, mk->body->threads, &folded));
        }
        // Sewn flat at its seam: a fold there lies pressed, as far as its layers have room.
        for (size_t j = 0; j < v.n; j++) {
            Reals h = AT(folded.h, j);
            double high = 0., x = 1.;
            for (size_t i = 0; i < h.n; i++) high = most(high, AT(h, i));
            const double room = least(pressed ? 3. * most(f->least, 0.0004) * 2. + 0.0006 : f->least * 2. + 0.0012, high);
            for (int e = 0; e < (ends ? 2 : 1); e++) {
                // Under the tier above it, where nobody sees, they come up slowly: that one hangs over them without a step.
                double at = e ? long_ - AT(v, j) : AT(v, j);
                x = (e ? x : 1.) * (k > 0 ? sew_smooth(at / most(long_ - tier, 0.02)) : s.band > 0. ? sew_smooth((at - 0.0045) / 0.0115) : sew_smooth(at / 0.01));
            }
            const double by = high > 0. ? room / high + (1. - room / high) * x : 1.;
            for (size_t i = 0; i < h.n; i++) AT(h, i) *= by;
        }
        // ---- onto the sheet
        const size_t w = AT(folded.s, 0).n, cols = closed ? w - 1 : w;
        const uint32_t first = (uint32_t)out->at.n;
        for (size_t i = 0; i < lift.n; i++) AT(lift, i).out = out_at(&sheet, AT(lift, i).v);
        const bool over = lift.n > 0;
        const Reals even = lifted(m, &sheet, &lift, from + long_);
        const double clear = clear_of(f);
        D3s ways = {0};
        for (size_t j = 0; j < v.n; j++) {
            const Reals fs = AT(folded.s, j), fh = AT(folded.h, j), fw = AT(folded.w, j);
            const double at = AT(v, j);
            double high = 0.;
            for (size_t i = 0; i < fh.n; i++) high = most(high, AT(fh, i));
            PUSH(m, lift, ((Lifted){from + at, high + clear + up_at(&even, over, from + at), 0.}));
            for (size_t i = 0; i < cols; i++) {
                const double part_ = AT(fw, i) / AT(fw, w - 1), u = AT(fs, i);
                // A hem cut in points takes its rows with it, but not what is sewn down.
                const double cut = 1. - s.deep / long_ * short_of(&s, k, part_) * sew_smooth((at - sewn) / (long_ - sewn));
                const double x = (from + (at > 0. ? at * cut : at)) * (at > 0. || from > 0. ? sew_longer(&s, u, closed) : 1.);
                D3 o, p = sew_at(&sheet, u, x, &o);
                PUSH(to, out->at, dadd(p, dmul(o, AT(fh, i) + up_at(&even, over, x))));
                PUSH(m, ways, o);
                PUSH(to, ride->on, on_grid(&sheet, grid, ride->grids.n, u, x));
            }
        }
        if (flat) over_all(m, (Over){.at = SPAN(out->at, first, ways.n), .ways = ways.p, .n = ways.n, .cols = cols, .closed = closed, .skin = &skin, .gap = gap}, mk->body->threads);
        // ---- its triangles, and where they are on the flat cloth: each tier below the one above it
        const double side = (double)which * (most(cloth, widest) + 0.05);
        #define DOWN(j) ((long_ + 0.03) * (double)(s.tiers - 1 - k) + long_ - AT(v, j))
        for (size_t j = 0; j + 1 < v.n; j++) for (size_t i = 0; i + 1 < w; i++) {
            const size_t q[4][2] = {{j, i}, {j, i + 1}, {j + 1, i + 1}, {j + 1, i}};
            uint32_t id[4];
            D2 fl[4];
            D3 p[4];
            for (int c = 0; c < 4; c++) {
                const Reals fw = AT(folded.w, q[c][0]);
                id[c] = first + (uint32_t)(q[c][0] * cols + q[c][1] % cols);
                p[c] = AT(out->at, id[c]);
                fl[c] = d2(AT(fw, q[c][1]) + side, DOWN(q[c][0]) + s.deep * short_of(&s, k, AT(fw, q[c][1]) / AT(fw, w - 1)) * sew_smooth((AT(v, q[c][0]) - sewn) / (long_ - sewn)));
            }
            static const int SPLIT[2][2][3] = {{{0, 1, 3}, {1, 2, 3}}, {{0, 1, 2}, {0, 2, 3}}};
            const bool way = dlen(dsub(p[0], p[2])) <= dlen(dsub(p[1], p[3]));
            for (int t = 0; t < 2; t++) {
                const int *c = SPLIT[way][t];
                PUSH(to, out->tris, ((Tri){{id[c[0]], id[c[1]], id[c[2]]}}));
                PUSH(to, out->flat, ((Flat3){{fl[c[0]], fl[c[1]], fl[c[2]]}}));
            }
        }
        // Where each pleat's own face is at the hem.
        for (size_t i = 0; i < folded.faces.n; i++) PUSH(to, out->faces, d2(AT(folded.faces, i) + side, DOWN(v.n - 1)));
        #undef DOWN
        size_t seam = 0;
        while (seam < v.n && !(AT(v, seam) >= 0.)) seam++;
        seam = seam < v.n ? seam : 0;
        #define LINE(j) ({ Ids l_ = {0}; for (size_t c_ = 0; c_ < cols; c_++) PUSH(to, l_, first + (uint32_t)((j) * cols + c_)); l_; })
        add_line(to, out, "top", LINE(0), closed);
        add_line(to, out, "hem", LINE(v.n - 1), closed);
        if (s.head > 0. && k == 0) add_line(to, out, "seam", LINE(seam), closed);
        if (k == 0) for (size_t c = 0; c < cols; c++) PUSH(to, out->held, first + (uint32_t)(seam * cols + c));
        #undef LINE
        // No row's folds cross, but between two rows cloth is straight, and where folds run far to the side from one to the next, as past the end
        // of a shoulder, one goes through its neighbour on the way: there the rows lie closer.
        if (!pressed && again <= CLOSER) {
            V3s x = {0};
            Tris mine = {0};
            for (size_t i = first; i < out->at.n; i++) PUSH(m, x, thin3(AT(out->at, i)));
            for (size_t t = was[1]; t < out->tris.n; t++) { Tri a = AT(out->tris, t); PUSH(m, mine, ((Tri){{a.v[0] - first, a.v[1] - first, a.v[2] - first}})); }
            const Flags through = cloth_crossed(m, x, mine, mk->body->threads);
            Reals more = {0};
            const size_t each = 2 * (w - 1);
            for (size_t j = 0; j + 1 < v.n; j++) { bool any = false; for (size_t t = j * each; t < (j + 1) * each; t++) any |= AT(through, t); if (any) PUSH(m, more, (AT(v, j) + AT(v, j + 1)) / 2.); }
            if (more.n) {
                // Where that does not help a row crosses itself, and it is laid as it was.
                if (again < CLOSER) APPEND(m, besides, more); else besides.n = 0;
                again++;
                out->at.n = was[0];
                out->tris.n = out->flat.n = was[1];
                out->faces.n = was[2];
                out->lines.n = was[3];
                out->held.n = was[4];
                lift.n = was[5];
                ride->on.n = was[6];
                continue;
            }
        }
        besides.n = 0;
        again = 0;
        left--;
    }
    // ---- the band over its seam
    if (s.band > 0.) {
        double high = 0.;
        for (size_t i = 0; i < lift.n; i++) if (AT(lift, i).v <= 0.0045) high = most(high, AT(lift, i).high - clear_of(f));
        const uint32_t first = (uint32_t)out->at.n;
        const double v[5] = {-s.band, -s.band * 0.75, -s.band * 0.5, -s.band * 0.25, 0.004}, line = sew_long(&sheet, 0.), down = (long_ + 0.03) * (double)s.tiers + 0.03;
        const uint32_t cols = closed ? N : N + 1;
        for (int j = 0; j < 5; j++) for (uint32_t i = 0; i < cols; i++) {
            const double u = (double)i / (double)N;
            D3 o, p = sew_at(&sheet, u, v[j], &o);
            PUSH(to, out->at, dadd(p, dmul(o, 0.0005 + (high + f->least * 2.) * sew_smooth((v[j] + s.band) / (s.band * 0.75)))));
            PUSH(to, ride->on, on_grid(&sheet, grid, ride->grids.n, u, v[j]));
        }
        static const uint32_t TWO[2][3][2] = {{{0, 0}, {0, 1}, {1, 1}}, {{0, 0}, {1, 1}, {1, 0}}};
        for (uint32_t j = 0; j < 4; j++) for (uint32_t i = 0; i < N; i++) for (int t = 0; t < 2; t++) {
            Tri a;
            Flat3 b;
            for (int c = 0; c < 3; c++) { uint32_t y = j + TWO[t][c][0], x = i + TWO[t][c][1]; a.v[c] = first + y * cols + x % cols; b.p[c] = d2((double)x / (double)N * line + (double)which * (line * s.full + 0.05), down - v[y]); }
            PUSH(to, out->tris, a);
            PUSH(to, out->flat, b);
        }
        for (uint32_t e = 0; e < 2; e++) { Ids l = {0}; for (uint32_t i = 0; i < cols; i++) PUSH(to, l, first + e * 4 * cols + i); add_line(to, out, "band", l, closed); }
    }
    if (sheet.turned) for (size_t t = 0; t < out->tris.n; t++) {
        Tri *a = &AT(out->tris, t);
        if (a->v[0] < base) continue;
        Flat3 *b = &AT(out->flat, t);
        uint32_t x = a->v[1]; a->v[1] = a->v[2]; a->v[2] = x;
        D2 y = b->p[1]; b->p[1] = b->p[2]; b->p[2] = y;
    }
    coarse(to, &sheet, ride, s.head <= 0.);
    ride->arm |= part.on == ON_ARM;
    ride->round |= closed;
    return NULL;
}
static Why sewn_all(Mem *m, Mem *to, const ClothSewing *o, ClothFallen *out, ClothRide *ride) {
    const RClothFall *f = o->f;
    if (f->cut.is != CUT_SEWN) return "this is no cloth sewn in folds";
    if (!f->on.n) return "say who wears it: on=f, a Figure";
    if (!o->body) return "it finds its place by the body's bones: on= is a Figure";
    SewBody body = {.f = o->body, .names = moved_plains(m, o->body), .tris = mesh_triangulate(m, &o->body->mesh), .threads = o->threads};
    Pose g = rig_stands(m, o->body);
    for (size_t i = 0; i < g.n; i++) PUSH(m, body.at, wide(AT(g, i).t));
    const RSewing *s = f->cut.sewn;
    if (!(s->h > 0.) || !s->tiers || (!s->points && !recipe_is(s->hem, "straight"))) return "cloth sewn in folds is so long, in a tier or more, and has a point or more to a hem cut in them";
    // No recipe can say these: they are kept from asking for more memory than there is.
    const double sizes[] = {s->h, s->head, s->band, s->full, s->wide, s->sewn, s->flare, s->stand / 10., s->bulge, s->deep, s->lap, s->train, s->slant, s->out, s->uneven};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; i++) if (!(fabs(sizes[i]) <= 20.)) return "a length of cloth sewn in folds is no more than some metres";
    if (s->tiers > 1000 || s->points > 100000) return "cloth sewn in folds has no more than some tiers and points";
    for (int k = 0; k < 2; k++) { const SeamLines *l = k ? &o->to : &o->along; for (size_t i = 0; i < l->n; i++) for (size_t v = 0; v < AT(*l, i).l.n; v++) for (int c = 0; c < 3; c++) if (!(fabs(AT(AT(*l, i).l, v).at.c[c]) <= 1000.)) return "a line cloth is sewn on is near the body"; }
    Lines all = {0};
    PLACED(lines_of(m, o, &body, s, &all));
    once(m, &all);
    ClothPattern *p = &out->pattern;
    Making mk = {m, to, f, &body, p, ride};
    for (size_t i = 0; i < all.n; i++) PLACED(one_line(&mk, &AT(all, i), i));
    id_set(&p->held);
    if (ride->arm) for (size_t i = 0; i < p->at.n; i++) PUSH(to, p->arms, (uint32_t)i);
    for (size_t t = 0; t < p->flat.n; t++) for (int k = 0; k < 3; k++) for (int c = 0; c < 2; c++) { double *x = &AT(p->flat, t).p[k].c[c]; *x = (double)(float)*x; }
    double step = 0.;
    for (size_t t = 0; t < p->tris.n; t++) { Tri v = AT(p->tris, t); step = most(step, dlen(dsub(AT(p->at, v.v[0]), AT(p->at, v.v[1])))); }
    p->ride = ride;
    out->said = (ClothSaid){.points = p->at.n, .settled = true, .crossings = cloth_crossings(m, p->at, p->tris, step, o->threads).n};
    return NULL;
}
Why cloth_sewn(Mem *mem, const ClothSewing *o, ClothFallen *out) {
    Mem own;
    mem_open(&own);
    *out = (ClothFallen){0};
    Why why = sewn_all(&own, mem, o, out, ONE(mem, ClothRide));
    if (why) { why = cloth_why(mem, "%s", why); *out = (ClothFallen){0}; }
    mem_close(&own);
    return why;
}
