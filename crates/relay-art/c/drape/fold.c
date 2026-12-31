// Folds laid into cloth before it falls. It lies narrower than it was cut, so it has to go up and down; how often, nothing but whoever sews it says.
#include "drape/in.h"

#define WAVES 61                       // how much narrower, 1 to 4 times,
#define ALONG 128                      // and how far along one fold
#define FINE 1024
#define STEEP 0.7                     // a fold comes out of the seam over that share of how deep it is: over less, the rows beside the seam were drawn out
typedef struct { double x, y; } Swing;
/// One fold whose cloth is `by` times as long as the room it lies in, by even steps of the cloth: where it is along its room and how far out of it, both as shares of the room.
static void swung(double by, Swing out[ALONG + 1]) {
    double lo = 0., hi = 40., at[FINE + 1];
    for (int turn = 0; turn < 50; turn++) {
        const double m = (lo + hi) / 2.;
        double s = 0.;
        for (int i = 0; i < 64; i++) { const double c = m * cos(TAU * i / 64.); s += sqrt(1. + c * c) / 64.; }
        if (s < by) lo = m; else hi = m;
    }
    at[0] = 0.;
    for (int i = 0; i < FINE; i++) at[i + 1] = at[i] + hypot(1. / FINE, lo / TAU * (sin(TAU * (i + 1) / FINE) - sin(TAU * i / FINE)));
    for (int k = 0, i = 0; k <= ALONG; k++) {
        const double want = at[FINE] * k / ALONG;
        while (i + 1 < FINE && at[i + 1] < want) i++;
        const double x = (i + within((want - at[i]) / (at[i + 1] - at[i]), 0., 1.)) / FINE;
        out[k] = (Swing){x, lo / TAU * sin(TAU * x)};
    }
}
static int by_far(const void *a, const void *b) { return order64(*(const double *)a, *(const double *)b); }
static D3 cut_at(const DrapeCloth *c, size_t t, size_t k) { return c->cuts.n ? AT(c->cuts, t * 3 + k) : AT(c->rest, AT(c->tris, t).v[k]); }

/// How much narrower it lies than it was cut along one way of the piece, all of it together: a share, 0 where it has its width or more.
static double missing(D3s way, Reals much, double turn) {
    const double ex = cos(turn), ey = sin(turn);
    double all = 0., less = 0.;
    for (size_t t = 0; t < much.n; t++) {
        const double w = AT(much, t);
        all += w;
        if (w > 0.) less += w * most(1. - dlen(dadd(dmul(AT(way, t * 2), ex), dmul(AT(way, t * 2 + 1), ey))), 0.);
    }
    return all > 0. ? less / all : 0.;
}

Why drape_folded(Mem *m, const DrapeCloth *c, double folds, double side, DrapeFolds *out) {
    const size_t n = c->at.n;
    *out = (DrapeFolds){0};
    if (!c->rest.n && !c->cuts.n) return "folds= lays the cloth in folds where it lies narrower than it was cut: give rest, the flat piece in metres";
    D3 lo = d3(MOST, MOST, MOST), hi = d3(-MOST, -MOST, -MOST);
    for (size_t t = 0; t < c->tris.n; t++) for (size_t k = 0; k < 3; k++) { lo = dleast(lo, cut_at(c, t, k)); hi = dmost(hi, cut_at(c, t, k)); }
    if (hi.c[2] - lo.c[2] > 1e-4 * dlen(dsub(hi, lo))) return "folds= wants rest flat: two numbers a point, or a corner";
    // How the piece was drawn in to lie as it does: folds stand across the way it was drawn in most.
    D3s way = {0};                              // by triangle: what one metre along x and along y of the piece became
    SIZED(m, way, c->tris.n * 2);
    Reals sized = {0};
    SIZED(m, sized, c->tris.n);
    for (size_t t = 0; t < c->tris.n; t++) {
        const Tri v = AT(c->tris, t);
        const D3 a = dsub(cut_at(c, t, 1), cut_at(c, t, 0)), b = dsub(cut_at(c, t, 2), cut_at(c, t, 0)), p = dsub(AT(c->at, v.v[1]), AT(c->at, v.v[0])), q = dsub(AT(c->at, v.v[2]), AT(c->at, v.v[0]));
        const double area = a.c[0] * b.c[1] - a.c[1] * b.c[0];
        D3 x = d3(0., 0., 0.), y = x;
        if (fabs(area) > 1e-16) {
            x = dmul(dsub(dmul(p, b.c[1]), dmul(q, a.c[1])), 1. / area);
            y = dmul(dsub(dmul(q, a.c[0]), dmul(p, b.c[0])), 1. / area);
            AT(sized, t) = fabs(area);
        }
        AT(way, t * 2) = x;
        AT(way, t * 2 + 1) = y;
    }
    double turn = 0., best = -1.;
    for (int k = 0; k < 90; k++) { const double by = missing(way, sized, (TAU / 2.) * k / 90.); if (by > best + 1e-9) { best = by; turn = (TAU / 2.) * k / 90.; } }
    for (double step = (TAU / 2.) / 180.; step > 1e-5; step *= 0.5) for (int k = -1; k < 2; k += 2) { const double by = missing(way, sized, turn + k * step); if (by > best + 1e-9) { best = by; turn += k * step; break; } }
    const double ex = cos(turn), ey = sin(turn);
    if (best < 0.08) return "folds= lays the cloth in folds where it lies narrower than it was cut, and it has its whole width nearly everywhere: cut it 1.5 to 3 times as wide, or lay it closer";
    // Where the piece is sewn to itself a whole number of folds goes round.
    Reals from = {0}, to = {0}, leaps = {0};
    SIZED(m, from, n); FILL(from, MOST);
    SIZED(m, to, n); FILL(to, -MOST);
    double first = MOST, last = -MOST;
    #define ALONG_CUT(p) ((p).c[0] * ex + (p).c[1] * ey)
    for (size_t t = 0; t < c->tris.n; t++) for (size_t k = 0; k < 3; k++) {
        const uint32_t v = AT(c->tris, t).v[k];
        const double w = ALONG_CUT(cut_at(c, t, k));
        AT(from, v) = least(AT(from, v), w); AT(to, v) = most(AT(to, v), w);
        first = least(first, w); last = most(last, w);
    }
    for (size_t i = 0; i < n; i++) if (AT(to, i) - AT(from, i) > 1e-3 * (last - first)) PUSH(m, leaps, AT(to, i) - AT(from, i));
    double each = folds / (last - first);
    if (leaps.n) {
        qsort(leaps.p, leaps.n, sizeof *leaps.p, by_far);
        const double leap = AT(leaps, leaps.n / 2);
        each = most(round(each * leap), 1.) / leap;
        for (size_t i = 0; i < leaps.n; i++) if (fabs(AT(leaps, i) * each - round(AT(leaps, i) * each)) > 0.1) return "folds= lays one piece at a time, and here pieces meet that are cut differently: lay the folds yourself and keep them with crease=1";
    }
    out->wide = 1. / each;
    // By point: how it was drawn in there, and how far it is from where it is pinned.
    Reals in = {0}, much = {0}, off = {0};
    D3s along = {0};
    ZEROED(m, in, n);
    ZEROED(m, much, n);
    ZEROED(m, along, n);
    SIZED(m, off, n);
    for (size_t i = 0; i < n; i++) AT(off, i) = AT(c->pin, i) ? 0. : MOST;
    for (size_t t = 0; t < c->tris.n; t++) {
        const Tri v = AT(c->tris, t);
        const D3 e = dadd(dmul(AT(way, t * 2), ex), dmul(AT(way, t * 2 + 1), ey)), a = dsub(cut_at(c, t, 1), cut_at(c, t, 0)), b = dsub(cut_at(c, t, 2), cut_at(c, t, 0));
        const double w = fabs(a.c[0] * b.c[1] - a.c[1] * b.c[0]);
        for (int k = 0; k < 3; k++) { AT(in, v.v[k]) += w * dlen(e); AT(much, v.v[k]) += w; AT(along, v.v[k]) = dadd(AT(along, v.v[k]), dmul(e, w)); }
    }
    const SideList s = cloth_sides_of(m, c->tris);
    for (int turns = 0; turns < 200; turns++) {
        bool less = false;
        for (size_t e = 0; e < s.ends.n; e++) {
            const Edge v = AT(s.ends, e);
            const double l = dlen(dsub(AT(c->at, v.v[0]), AT(c->at, v.v[1])));
            for (int k = 0; k < 2; k++) if (AT(off, v.v[k]) + l < AT(off, v.v[1 - k]) && AT(off, v.v[k]) < out->wide * 3.) { AT(off, v.v[1 - k]) = AT(off, v.v[k]) + l; less = true; }
        }
        if (!less) break;
    }
    LIST(Swing, Swings);
    Swings table = {0};
    SIZED(m, table, (size_t)WAVES * (ALONG + 1));
    for (size_t i = 0; i < WAVES; i++) swung(1. + (double)i * 3. / (WAVES - 1), &AT(table, i * (ALONG + 1)));
    const D3s ways = drape_ways(m, c->at, c->tris);
    SIZED(m, out->at, n);
    ZEROED(m, out->out, n);
    for (size_t i = 0; i < n; i++) {
        AT(out->at, i) = AT(c->at, i);
        if (!(AT(much, i) > 0.) || AT(c->pin, i)) continue;
        const double q = AT(in, i) / AT(much, i), room = q * out->wide, by = within((1. / most(q, 0.01) - 1.) * (WAVES - 1) / 3., 0., WAVES - 1.0001), w = AT(from, i) * each, x = (w - floor(w)) * ALONG;
        const size_t r = place(floor(by)), k = place(least(floor(x), ALONG - 1.));
        const double br = by - (double)r, bk = x - (double)k;
        #define OF(field) ((AT(table, r * (ALONG + 1) + k).field * (1. - bk) + AT(table, r * (ALONG + 1) + k + 1).field * bk) * (1. - br) + (AT(table, (r + 1) * (ALONG + 1) + k).field * (1. - bk) + AT(table, (r + 1) * (ALONG + 1) + k + 1).field * bk) * br)
        // From the seam it goes out no steeper than cloth can.
        const double full = (AT(table, r * (ALONG + 1) + ALONG / 4).y * (1. - br) + AT(table, (r + 1) * (ALONG + 1) + ALONG / 4).y * br) * room, soft = eased(AT(off, i) / most(most(room * 0.5, full * (1. + fabs(side)) * STEEP), 1e-9)), deep = full * soft;
        AT(out->at, i) = dadd(AT(c->at, i), dadd(dmul(dunit(AT(along, i)), (OF(x) - x / ALONG) * room * soft), dmul(AT(ways, i), OF(y) * room * soft + deep * side)));
        AT(out->out, i) = dmul(AT(ways, i), deep);
        #undef OF
    }
    #undef ALONG_CUT
    return NULL;
}
