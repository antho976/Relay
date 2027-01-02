// See craze.h. Each loose piece of the skin cracks by itself, so they are shared out; within one the cracks come one after another, as they must.
#include "craze/craze.h"
#include <stdlib.h>

enum { NOT = UINT32_MAX, EDGE = UINT32_MAX - 1 };
#define WAYS 8
static const double STEP = .4, REACH = 3.2, NECK = 1.2, BREAKS = .55;       // a step, how far a crack is felt and how wide a neck it runs through, in depths; what a crack that runs wants of the pull the first one wanted
typedef struct { float t; uint32_t site; } Next;
LIST(Next, Nexts);
typedef struct {
    Mem m;
    const V3s *at; const Tris *f; const Ids *beside; const CrazeSites *on; const Craze *how;
    Ids tris, sites;            // those that are its own
    Ids heads, after; double cell; uint32_t mask;               // its bits by where their middle lies
    Ids firsts, then; double room;                              // its sites, so too
    CrazeBits bits; size_t edges;                               // the first of its bits are where the skin ends
    CrazeMeets meets;
    Ids tips;               // the last bits of those that ended by themselves
    Ids near;                                                   // bits near by, of the last look
    Ids plate; uint32_t plates, cracks;
    Nexts heap;
    bool even, grained;
} Piece;
LIST(Piece, Pieces);

static uint64_t stir(uint64_t x) { x ^= x >> 30; x *= 0xbf58476d1ce4e5b9u; x ^= x >> 27; x *= 0x94d049bb133111ebu; return x ^ x >> 31; }
static double dice(uint64_t seed, uint64_t a, uint64_t b) { return (double)(stir(stir(seed + a * 0x9e3779b97f4a7c15u) + b) >> 11) * (1. / 9007199254740992.); }
static D3 unit3(D3 a) { const double l = dlen(a); return l > 1e-30 ? dmul(a, 1. / l) : d3(0., 0., 0.); }
static V3 narrow(D3 a) { return v3((float)a.c[0], (float)a.c[1], (float)a.c[2]); }
static uint32_t cell_of(const int64_t c[3], uint32_t mask) { return (uint32_t)stir((uint64_t)c[0] * 0x9e3779b97f4a7c15u ^ (uint64_t)c[1] * 0xc2b2ae3d27d4eb4fu ^ (uint64_t)c[2] * 0x165667b19e3779f9u) & mask; }
static void cells_of(D3 p, double cell, int64_t c[3]) { for (int k = 0; k < 3; k++) c[k] = whole(floor(p.c[k] / cell)); }
static D3 corner(const Piece *w, uint32_t t, int k) { return wide(AT(*w->at, AT(*w->f, t).v[k])); }
static D3 way_of(const Piece *w, uint32_t t) { const D3 a = corner(w, t, 0); return unit3(dcross(dsub(corner(w, t, 1), a), dsub(corner(w, t, 2), a))); }

// ---- bits by where they lie
static void bit_in(Piece *w, CrazeBit b) {
    int64_t c[3];
    cells_of(dmul(dadd(wide(b.a), wide(b.b)), .5), w->cell, c);
    uint32_t *h = &AT(w->heads, cell_of(c, w->mask));
    PUSH(&w->m, w->after, *h);
    *h = (uint32_t)w->bits.n;
    PUSH(&w->m, w->bits, b);
}
/// The last one taken out again.
static void bit_out(Piece *w) {
    const CrazeBit b = AT(w->bits, w->bits.n - 1);
    int64_t c[3];
    cells_of(dmul(dadd(wide(b.a), wide(b.b)), .5), w->cell, c);
    AT(w->heads, cell_of(c, w->mask)) = AT(w->after, w->bits.n - 1);
    w->bits.n--; w->after.n--;
}
/// The bits near p on its side of the skin, into `near`. A cell is as wide as any look reaches with half a bit more.
static void look(Piece *w, D3 p, D3 n, double reach) {
    int64_t c[3];
    const double far = reach + w->cell * .08;
    uint32_t seen[27], many = 0;
    w->near.n = 0;
    cells_of(p, w->cell, c);
    for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) for (int k = -1; k <= 1; k++) {
        const int64_t e[3] = {c[0] + i, c[1] + j, c[2] + k};
        double off = 0.;
        for (int q = 0; q < 3; q++) { const double lo = (double)e[q] * w->cell - p.c[q], hi = -lo - w->cell, x = most(most(lo, hi), 0.); off += x * x; }
        if (off > far * far) continue;
        const uint32_t h = cell_of(e, w->mask);
        bool twice = false;
        for (uint32_t q = 0; q < many; q++) twice |= SPOT(seen, q) == h;
        if (twice) continue;
        SPOT(seen, many++) = h;
        for (uint32_t b = AT(w->heads, h); b != NOT; b = AT(w->after, b)) {
            const CrazeBit *s = &AT(w->bits, b);
            const D3 d = dsub(dmul(dadd(wide(s->a), wide(s->b)), .5), p);
            if (ddot(d, d) < far * far && ddot(wide(s->n), n) > .2) PUSH(&w->m, w->near, b);
        }
    }
}

// ---- the pull
typedef struct { double xx, xy, yy; } Pull;             // in a frame: x ahead, y to the left
static uint32_t site_near(const Piece *w, D3 p) {
    int64_t c[3];
    uint32_t is = NOT;
    double best = 1e300;
    cells_of(p, w->room, c);
    for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) for (int k = -1; k <= 1; k++) {
        const int64_t e[3] = {c[0] + i, c[1] + j, c[2] + k};
        for (uint32_t s = AT(w->firsts, cell_of(e, w->mask)); s != NOT; s = AT(w->then, s)) {
            const D3 d = dsub(wide(AT(w->on->at, AT(w->sites, s))), p);
            const double l = ddot(d, d);
            if (l < best) { best = l; is = s; }
        }
    }
    return is == NOT ? NOT : AT(w->sites, is);
}
/// What e to the -u is, to some hundredths, and 0 from REACH on.
static double spent(double u) { const double e = 1. / (1. + u * (1. + u * (.5 + u * (1. / 6. + u / 24.)))) - .0455; return e > 0. ? e * 1.0477 : 0.; }
/// How the layer is drawn at p: as told for that place, less what the cracks beside it have let go, each across itself. Of those that lie the same way from here only the nearest counts.
static Pull pull_at(const Piece *w, D3 p, D3 x, D3 n, uint32_t site, double deep, uint32_t crack) {
    const D3 y = dcross(n, x);
    Pull s = {1., 0., 1.};
    if (w->grained) {
        const D3 g = wide(AT(w->on->grain, site));
        const double a = ddot(g, x), b = ddot(g, y), l = a * a + b * b, hard = w->how->across;
        // A grain that runs straight into the skin, as at the end of a board, draws no way more than another.
        if (l > 1e-12) {
            const double flat = least(1., l / ddot(g, g)), all = 1. - flat + flat * most(1., hard), e = (1. - flat + flat * hard) / all, k = flat * (1. - hard) / (l * all);
            s = (Pull){e + k * a * a, k * a * b, e + k * b * b};
        }
    }
    double much[WAYS] = {0}, mx[WAYS], my[WAYS], ox[WAYS], oy[WAYS];
    for (size_t i = 0; i < w->near.n; i++) {
        const CrazeBit *b = &AT(w->bits, w->near.p[i]);
        const D3 a = wide(b->a), l = dsub(wide(b->b), a), q = dsub(p, a);
        const double ll = ddot(l, l), t = within(ddot(q, l) / most(ll, 1e-300), 0., 1.);
        const D3 o = dsub(dmul(l, t), q);
        const double u = ddot(o, x), v = ddot(o, y), d = dlen(o);
        // What it has just run through is behind it and says nothing of what is ahead.
        if (d >= REACH * deep || (b->crack == crack && d < deep)) continue;
        double lx = ddot(l, x), ly = ddot(l, y);
        const double lo = sqrt(lx * lx + ly * ly);
        if (!(lo > 0.)) continue;
        lx /= lo; ly /= lo;
        const double c = u * -ly + v * lx, share = d > 1e-9 * deep ? least(1., c * c / (d * d)) : 1., e = share * spent(d / deep);
        const int k = (u > 0.) | (v > 0.) << 1 | (fabs(u) > fabs(v)) << 2;
        if (e > SPOT(much, k)) { much[k] = e; mx[k] = -ly; my[k] = lx; ox[k] = u / most(d, 1e-300); oy[k] = v / most(d, 1e-300); }
    }
    for (int many = 0; many < 5; many++) {
        int k = -1;
        for (int i = 0; i < WAYS; i++) if (much[i] > .004 && (k < 0 || much[i] > much[k])) k = i;
        if (k < 0) break;
        const double a = 1. - sqrt(most(0., 1. - much[k])), ux = mx[k], uy = my[k], qx = ox[k], qy = oy[k];
        const double sx = s.xx * ux + s.xy * uy, sy = s.xy * ux + s.yy * uy, ss = sx * ux + sy * uy;
        s = (Pull){s.xx - 2. * a * sx * ux + a * a * ss * ux * ux, s.xy - a * (sx * uy + sy * ux) + a * a * ss * ux * uy, s.yy - 2. * a * sy * uy + a * a * ss * uy * uy};
        for (int i = 0; i < WAYS; i++) if (much[i] > 0. && ox[i] * qx + oy[i] * qy > .5) much[i] = 0.;
    }
    const double by = (double)AT(w->on->pull, site);
    return (Pull){s.xx * by, s.xy * by, s.yy * by};
}
/// The most it is drawn any way, the least, and the angle from x of the way a crack goes: across the most.
static double hardest(Pull s, double *least_, double *angle) {
    const double mid = (s.xx + s.yy) * .5, d = (s.xx - s.yy) * .5, r = sqrt(d * d + s.xy * s.xy);
    *least_ = mid - r;
    *angle = r > 1e-12 ? .5 * atan2(s.xy, d) + 1.5707963267948966 : 0.;
    return mid + r;
}

// ---- over the skin
typedef struct { D3 p, way; uint32_t tri; } Foot;
/// `long_` on along the skin, its way turned with it over each edge; false: there the layer ends, and it stands on the edge.
static bool gone(const Piece *w, Foot *o, double long_) {
    int from = -1;
    for (int edges = 0; edges < 4096; edges++) {
        const D3 n = way_of(w, o->tri);
        double best = long_;
        int over = -1;
        bool off_ = !(dlen(n) > .5);                            // one of no area has no ways out either
        for (int k = 0; k < 3; k++) if (k != from) {
            const D3 a = corner(w, o->tri, k), e = dsub(corner(w, o->tri, (k + 1) % 3), a), in = dcross(n, e);
            const double to = ddot(o->way, in), off = ddot(dsub(o->p, a), in);
            off_ |= off < -.01 * ddot(e, e) - 1e-6 * dlen(e) * (dlen(a) + dlen(e));
            if (to < 0. && most(off, 0.) <= best * -to) { best = most(off, 0.) / -to; over = k; }
        }
        // A place that does not lie on its triangle has no edge ahead of it: from there it would run out into the air, for ever.
        if (off_) return false;
        o->p = dadd(o->p, dmul(o->way, best));
        if (over < 0) return true;
        long_ -= best;
        const uint32_t to = AT(*w->beside, (size_t)o->tri * 3 + (size_t)over);
        if (to == NOT) return false;
        const uint32_t a = AT(*w->f, o->tri).v[over];
        const D3 e = unit3(dsub(corner(w, o->tri, (over + 1) % 3), corner(w, o->tri, over))), m = way_of(w, to / 3);
        const double along = ddot(o->way, e), out = -ddot(o->way, dcross(n, e));
        // Past the edge: as far along it as before, and into the next triangle as far as out of this.
        o->way = unit3(dadd(dmul(e, along), dmul(dcross(e, m), out)));
        if (AT(*w->f, to / 3).v[to % 3] == a) return false;     // the two look opposite ways
        o->tri = to / 3; from = (int)(to % 3);
        if (!(dlen(o->way) > .5)) return false;
    }
    return false;
}
/// Where on the way from p to q the first of the bits near by is met, 0 to 1; 2: nowhere. Not with the newest of its own.
static double met(const Piece *w, D3 p, D3 q, D3 x, D3 n, double deep, uint32_t crack, size_t newest, uint32_t *which) {
    const D3 y = dcross(n, x), g = dsub(q, p);
    const double gx = ddot(g, x), gy = ddot(g, y);
    double first = 2.;
    for (size_t i = 0; i < w->near.n; i++) {
        const uint32_t k = w->near.p[i];
        const CrazeBit *b = &AT(w->bits, k);
        if (b->crack == EDGE || (b->crack == crack && k >= newest)) continue;
        const D3 a = dsub(wide(b->a), p), l = dsub(wide(b->b), wide(b->a));
        if (fabs(ddot(a, n)) > .7 * deep) continue;
        const double ax = ddot(a, x), ay = ddot(a, y), lx = ddot(l, x), ly = ddot(l, y), by = gx * ly - gy * lx;
        if (fabs(by) < 1e-30) continue;
        const double t = (ax * ly - ay * lx) / by, s = (ax * gy - ay * gx) / by;
        if (t > 1e-9 && t <= 1. && s >= -1e-6 && s <= 1. + 1e-6 && t < first) { first = t; *which = k; }
    }
    return first;
}
/// One end of a crack, let run. What it says: whether it met something.
static bool run(Piece *w, Foot o, uint32_t crack, int end, double t, size_t first, double *long_) {
    double bend = 0., turned = 0.;
    size_t mine[3] = {w->bits.n, w->bits.n, w->bits.n};
    bool met_ = false, through = false;
    uint32_t site = NOT;
    for (uint32_t k = 0; k < 400000; k++) {
        const D3 n = way_of(w, o.tri), x = unit3(dsub(o.way, dmul(n, ddot(o.way, n))));
        if (site == NOT || !w->even || w->grained) { const uint32_t is = site_near(w, o.p); if (is != NOT) site = is; if (site == NOT) break; }
        const double deep = (double)AT(w->on->deep, site);
        look(w, o.p, n, REACH * deep);
        const Pull s = pull_at(w, o.p, x, n, site, deep, crack);
        double low, to;
        const double high = hardest(s, &low, &to), by = high > 0. ? (high - low) / high : 0.;
        // Where the pull is spent it stops, unless an older one is close ahead: so narrow a neck between two cracks does not hold.
        if (!(t * s.yy > BREAKS) && !through) {
            uint32_t ahead;
            if (!k || !(AT(w->on->pull, site) > 0.f) || !(met(w, o.p, dadd(o.p, dmul(x, NECK * deep)), x, n, deep, crack, mine[0], &ahead) <= 1.)) break;
            through = true;
        }
        // It turns to where it opens most, as fast as that is more than the way it goes, and a little by what it runs through.
        bend = .72 * bend + w->how->rough * (dice(w->how->seed, (uint64_t)crack * 2 + (uint64_t)end, k) - .5);
        // What it ran through turned it by chance; it does not go round for that.
        const double turn = through ? 0. : within(1.1 * by * sin(2. * to), -.55, .55) + within(bend - .12 * turned, -.5, .5), c = cos(turn), e = sin(turn);
        turned = .97 * turned + turn;
        const D3 y = dcross(n, x);
        Foot q = {o.p, dadd(dmul(x, c), dmul(y, e)), o.tri};
        const bool on = gone(w, &q, STEP * deep);
        uint32_t other = NOT;
        const double hit = met(w, o.p, q.p, x, n, deep, crack, k < 3 ? first : mine[0], &other);
        if (hit <= 1.) q.p = dadd(o.p, dmul(dsub(q.p, o.p), hit));
        const double step = dlen(dsub(q.p, o.p));
        mine[0] = mine[1]; mine[1] = mine[2]; mine[2] = w->bits.n;
        if (step > 1e-7 * deep) { bit_in(w, (CrazeBit){narrow(o.p), narrow(q.p), narrow(n), (float)t, (float)s.yy, crack, {NOT, NOT}}); *long_ += step / deep; }
        if (hit <= 1.) { PUSH(&w->m, w->meets, (CrazeMeet){narrow(q.p), (float)t, AT(w->bits, other).born, (uint32_t)(w->bits.n - 1), other}); met_ = true; break; }
        if (!on || !(step > 1e-3 * deep)) { met_ = true; break; }
        o = q;
    }
    return met_;
}
/// One that ended by itself closes towards its end, all the way from there and past where it began: bits `from` to `to` lead to that end, `other` to `last` away from where they began.
static void closing(Piece *w, size_t from, size_t to, size_t other, size_t last) {
    double far = .5 * STEP;
    for (size_t i = to; i > from && far < 3.; i--, far += STEP) AT(w->bits, i - 1).open *= (float)(far / 3.);
    for (size_t i = other; i < last && far < 3.; i++, far += STEP) AT(w->bits, i).open *= (float)(far / 3.);
}

// ---- one piece of the skin, from whole to cracked
static bool sooner(Next a, Next b) { return a.t < b.t || (a.t == b.t && a.site < b.site); }
static void heap_in(Piece *w, Next x) {
    PUSH(&w->m, w->heap, x);
    size_t i = w->heap.n - 1;
    while (i && sooner(x, AT(w->heap, (i - 1) / 2))) { AT(w->heap, i) = AT(w->heap, (i - 1) / 2); i = (i - 1) / 2; }
    AT(w->heap, i) = x;
}
static Next heap_out(Piece *w) {
    const Next top = AT(w->heap, 0), x = AT(w->heap, w->heap.n - 1);
    const size_t n = --w->heap.n;
    size_t i = 0;
    while (n) {
        size_t k = i * 2 + 1;
        if (k >= n) break;
        if (k + 1 < n && sooner(AT(w->heap, k + 1), AT(w->heap, k))) k++;
        if (!sooner(AT(w->heap, k), x)) break;
        AT(w->heap, i) = AT(w->heap, k); i = k;
    }
    if (n) AT(w->heap, i) = x;
    return top;
}
static D3 any_way(D3 n) { const D3 a = fabs(n.c[0]) < .7 ? d3(1., 0., 0.) : d3(0., 1., 0.); return unit3(dsub(a, dmul(n, ddot(a, n)))); }
static uint32_t top_of(Ids *up, uint32_t i) { while (AT(*up, i) != i) { AT(*up, i) = AT(*up, AT(*up, i)); i = AT(*up, i); } return i; }
static void as_one(Ids *up, uint32_t a, uint32_t b) { a = top_of(up, a); b = top_of(up, b); if (a < b) AT(*up, b) = a; else AT(*up, a) = b; }
/// Whether a crack runs between two places; only those in `near` are asked.
static bool parted(const Piece *w, D3 p, D3 q, D3 n, double deep) {
    const D3 g = dsub(q, p), x = unit3(dsub(g, dmul(n, ddot(g, n))));
    uint32_t which;
    return met(w, p, q, x, n, deep, NOT, 0, &which) <= 1.;
}

/// Bits are cut where others end on them, so that each side of each is of one plate, from end to end.
typedef struct { uint32_t on, by; double t; } Cut;
LIST(Cut, Cuts);
static int by_cut(const void *a, const void *b) { const Cut *x = a, *y = b; return x->on != y->on ? (x->on < y->on ? -1 : 1) : x->t != y->t ? (x->t < y->t ? -1 : 1) : x->by < y->by ? -1 : x->by > y->by; }
static void split(Piece *w) {
    Cuts cuts = {0};
    for (size_t i = 0; i < w->meets.n; i++) {
        const CrazeMeet *e = &AT(w->meets, i);
        const CrazeBit *b = &AT(w->bits, e->on);
        const D3 l = dsub(wide(b->b), wide(b->a));
        // Not at its very end: a piece of no length has no sides.
        PUSH(&w->m, cuts, ((Cut){e->on, (uint32_t)i, within(ddot(dsub(wide(e->at), wide(b->a)), l) / most(ddot(l, l), 1e-300), .02, .98)}));
    }
    if (cuts.n) qsort(cuts.p, cuts.n, sizeof *cuts.p, by_cut);
    const CrazeBits old = w->bits;
    Ids last = {0};                                             // the last of what each bit is now
    SIZED(&w->m, last, old.n);
    w->bits = (CrazeBits){0}; w->after.n = 0;
    FILL(w->heads, NOT);
    for (size_t i = 0, k = 0; i < old.n; i++) {
        CrazeBit b = AT(old, i);
        const D3 from = wide(b.a), l = dsub(wide(b.b), from);
        const V3 end = b.b;
        double t = -1.;
        for (; k < cuts.n && AT(cuts, k).on == i; k++) {
            CrazeMeet *e = &AT(w->meets, AT(cuts, k).by);
            if (AT(cuts, k).t > t + .01) { t = AT(cuts, k).t; b.b = narrow(dadd(from, dmul(l, t))); bit_in(w, b); b.a = b.b; }
            e->at = b.a; e->on = (uint32_t)(w->bits.n - 1);
        }
        b.b = end;
        bit_in(w, b);
        AT(last, i) = (uint32_t)(w->bits.n - 1);
    }
    for (size_t i = 0; i < w->meets.n; i++) { CrazeMeet *e = &AT(w->meets, i); e->bit = AT(last, e->bit); }
    for (size_t i = 0; i < w->meets.n; i++) { const CrazeMeet *e = &AT(w->meets, i); AT(w->bits, e->bit).b = e->at; }
    for (size_t i = 0; i < w->tips.n; i++) AT(w->tips, i) = AT(last, AT(w->tips, i));
}
/// What is one plate: along each side of each crack to where another ends on it and on along that one, round the end of one that met nothing, and between places with no crack between them.
static void plates_of(Piece *w) {
    split(w);
    const size_t n = w->sites.n, bits = w->bits.n;
    Ids up = {0}, all = {0}, lies = {0}, shut = {0};
    LIST(Next, Found);
    Found found = {0};
    SIZED(&w->m, up, n + bits * 2); SIZED(&w->m, lies, n); SIZED(&w->m, shut, bits);
    FILL(lies, NOT);
    for (size_t i = 0; i < up.n; i++) up.p[i] = (uint32_t)i;
#define HALF(bit, side) ((uint32_t)(n + (size_t)(bit) * 2 + (size_t)(side)))
    for (size_t i = 0; i < w->meets.n; i++) {
        const CrazeMeet *e = &AT(w->meets, i);
        const CrazeBit *o = &AT(w->bits, e->on), *c = &AT(w->bits, e->bit);
        const D3 d = dsub(wide(o->b), wide(o->a)), l = dsub(wide(c->b), wide(c->a));
        const int right = ddot(wide(o->n), dcross(d, l)) > 0.;      // it comes from the right of the older one: from there it goes to its left
        AT(shut, e->on) |= 1u << right;
        as_one(&up, HALF(e->bit, !right), HALF(e->on, right)); as_one(&up, HALF(e->bit, right), HALF(e->on + 1, right));
    }
    for (size_t i = 0; i < w->tips.n; i++) as_one(&up, HALF(AT(w->tips, i), 0), HALF(AT(w->tips, i), 1));
    for (size_t b = w->edges, first = b; b < bits; b++) {
        const CrazeBit *x = &AT(w->bits, b);
        if (x->crack != AT(w->bits, first).crack) first = b;
        if (b == first) continue;
        if (!memcmp(&AT(w->bits, b - 1).b, &x->a, sizeof x->a)) { for (unsigned side = 0; side < 2; side++) if (!(AT(shut, b - 1) >> side & 1)) as_one(&up, HALF(b - 1, side), HALF(b, side)); }
        else if (!memcmp(&AT(w->bits, first).a, &x->a, sizeof x->a)) for (unsigned side = 0; side < 2; side++) as_one(&up, HALF(first, side), HALF(b, 1 - side));
    }
    // A place on a crack, as where it began, is of neither side.
    for (size_t i = 0; i < n; i++) {
        const uint32_t s = AT(w->sites, i);
        const D3 p = wide(AT(w->on->at, s));
        const double deep = (double)AT(w->on->deep, s);
        look(w, p, way_of(w, AT(w->on->tri, s)), deep);
        for (size_t k = 0; k < w->near.n; k++) {
            const CrazeBit *b = &AT(w->bits, AT(w->near, k));
            const D3 a = wide(b->a), l = dsub(wide(b->b), a), q = dsub(p, a);
            if (b->crack != EDGE && dlen(dsub(q, dmul(l, within(ddot(q, l) / most(ddot(l, l), 1e-300), 0., 1.)))) < .01 * deep) { AT(lies, i) = HALF(AT(w->near, k), 0); break; }
        }
    }
    for (size_t i = 0; i < n; i++) {
        const uint32_t s = AT(w->sites, i);
        if (!(AT(w->on->pull, s) > 0.f) || AT(lies, i) != NOT) continue;
        const D3 p = wide(AT(w->on->at, s)), nn = way_of(w, AT(w->on->tri, s));
        const double deep = (double)AT(w->on->deep, s), far = 1.05 * deep;
        look(w, p, nn, far);
        int64_t c[3];
        cells_of(p, w->room, c);
        for (int a = -1; a <= 1; a++) for (int b = -1; b <= 1; b++) for (int e = -1; e <= 1; e++) {
            const int64_t at[3] = {c[0] + a, c[1] + b, c[2] + e};
            for (uint32_t k = AT(w->firsts, cell_of(at, w->mask)); k != NOT; k = AT(w->then, k)) {
                const uint32_t o = AT(w->sites, k);
                if (k <= i || !(AT(w->on->pull, o) > 0.f) || AT(lies, k) != NOT) continue;
                const D3 q = wide(AT(w->on->at, o)), d = dsub(q, p);
                if (ddot(d, d) > far * far || ddot(nn, way_of(w, AT(w->on->tri, o))) < .5 || top_of(&up, k) == top_of(&up, (uint32_t)i)) continue;
                if (!parted(w, p, q, nn, deep)) as_one(&up, (uint32_t)i, k);
            }
        }
    }
    // Each side of each bit is of the plate of the nearest place that is seen from it.
    for (size_t b = w->edges; b < bits; b++) for (int side = 0; side < 2; side++) {
        const CrazeBit s = AT(w->bits, b);
        const D3 nn = wide(s.n), l = dsub(wide(s.b), wide(s.a)), y = unit3(dcross(nn, l));
        const D3 mid = dmul(dadd(wide(s.a), wide(s.b)), .5);
        const uint32_t by = site_near(w, mid);
        const double deep = by == NOT ? w->room : (double)AT(w->on->deep, by);
        const D3 p = dadd(mid, dmul(y, (side ? -1. : 1.) * least(.03 * deep, .1 * dlen(l))));
        look(w, p, nn, 1.3 * deep);
        found.n = 0;
        int64_t c[3];
        cells_of(p, w->room, c);
        for (int a = -1; a <= 1; a++) for (int q = -1; q <= 1; q++) for (int e = -1; e <= 1; e++) {
            const int64_t at[3] = {c[0] + a, c[1] + q, c[2] + e};
            for (uint32_t k = AT(w->firsts, cell_of(at, w->mask)); k != NOT; k = AT(w->then, k)) {
                const uint32_t o = AT(w->sites, k);
                const D3 d = dsub(wide(AT(w->on->at, o)), p);
                if (AT(w->on->pull, o) > 0.f && AT(lies, k) == NOT && ddot(d, d) < 1.69 * deep * deep && ddot(nn, way_of(w, AT(w->on->tri, o))) > .5) PUSH(&w->m, found, ((Next){(float)ddot(d, d), k}));
            }
        }
        while (found.n) {
            size_t k = 0;
            for (size_t i = 1; i < found.n; i++) if (sooner(AT(found, i), AT(found, k))) k = i;
            const uint32_t o = AT(found, k).site;
            if (!parted(w, p, wide(AT(w->on->at, AT(w->sites, o))), nn, deep)) { as_one(&up, HALF(b, side), o); break; }
            AT(found, k) = AT(found, found.n - 1); found.n--;
        }
    }
    SIZED(&w->m, w->plate, n); SIZED(&w->m, all, up.n);
    FILL(all, NOT);
#define PLATE(i) ({ const uint32_t t = top_of(&up, (i)); if (AT(all, t) == NOT) AT(all, t) = w->plates++; AT(all, t); })
    for (size_t i = 0; i < n; i++) AT(w->plate, i) = AT(w->on->pull, AT(w->sites, i)) > 0.f ? PLATE(AT(lies, i) == NOT ? (uint32_t)i : AT(lies, i)) : NOT;
    for (size_t b = w->edges; b < bits; b++) for (int side = 0; side < 2; side++) AT(w->bits, b).side[side] = PLATE(HALF(b, side));
#undef PLATE
#undef HALF
}

static void crack_one(Piece *w) {
    const CrazeSites *on = w->on;
    double big = 0., area = 0.;
    for (size_t i = 0; i < w->sites.n; i++) big = most(big, (double)AT(on->deep, AT(w->sites, i)));
    if (!(big > 0.)) return;
    w->even = true;
    for (size_t i = 1; i < w->sites.n && w->even; i++) { const uint32_t a = AT(w->sites, 0), b = AT(w->sites, i); w->even = AT(on->deep, a) == AT(on->deep, b) && AT(on->pull, a) == AT(on->pull, b); }
    w->cell = big * (REACH + STEP) * 1.1; w->room = big * 1.35;
    for (size_t i = 0; i < w->tris.n; i++) { const uint32_t t = AT(w->tris, i); const D3 a = corner(w, t, 0); area += .5 * dlen(dcross(dsub(corner(w, t, 1), a), dsub(corner(w, t, 2), a))); }
    uint32_t cells = 64;
    while (cells < 1u << 26 && (double)cells < 4. * area / (w->room * w->room)) cells *= 2;
    w->mask = cells - 1;
    SIZED(&w->m, w->heads, cells); SIZED(&w->m, w->firsts, cells); SIZED(&w->m, w->then, w->sites.n);
    FILL(w->heads, NOT); FILL(w->firsts, NOT);
    for (size_t i = w->sites.n; i--;) { int64_t c[3]; cells_of(wide(AT(on->at, AT(w->sites, i))), w->room, c); uint32_t *h = &AT(w->firsts, cell_of(c, w->mask)); AT(w->then, i) = *h; *h = (uint32_t)i; }
    // Where the skin ends nothing holds the layer: as a crack does, that takes the pull across it away.
    for (size_t i = 0; i < w->tris.n; i++) for (int k = 0; k < 3; k++) {
        const uint32_t t = AT(w->tris, i);
        if (AT(*w->beside, (size_t)t * 3 + (size_t)k) != NOT) continue;
        const D3 a = corner(w, t, k), e = dsub(corner(w, t, (k + 1) % 3), a);
        const double parts = ceil(dlen(e) / (STEP * big));
        if (!(parts >= 1. && parts < 1e7)) continue;
        const V3 n = narrow(way_of(w, t));
        for (double q = 0.; q < parts; q++) bit_in(w, (CrazeBit){narrow(dadd(a, dmul(e, q / parts))), narrow(dadd(a, dmul(e, (q + 1.) / parts))), n, 0.f, 0.f, EDGE, {NOT, NOT}});
    }
    w->edges = w->bits.n;
    for (size_t i = 0; i < w->sites.n; i++) {
        const uint32_t s = AT(w->sites, i);
        if (!(AT(on->pull, s) > 0.f)) continue;
        heap_in(w, (Next){0.f, s});
    }
    double now = 0.;
    while (w->heap.n) {
        const Next x = heap_out(w);
        const uint32_t tri = AT(on->tri, x.site);
        const D3 p = wide(AT(on->at, x.site)), n = way_of(w, tri), e = any_way(n);
        const double deep = (double)AT(on->deep, x.site);
        if (!(dlen(n) > .5)) continue;
        look(w, p, n, REACH * deep);
        double low, to;
        const double high = hardest(pull_at(w, p, e, n, x.site, deep, NOT), &low, &to);
        if (!(high > 1e-6)) continue;
        // Since it was asked last a crack may have come near: then it waits for its new turn.
        double t = most((double)AT(on->bear, x.site), 1.1 * BREAKS) / high;      // at the weakest place too it only runs when there is enough to part what lies round it
        if (!(t <= w->how->far)) continue;
        if (t > (double)x.t * 1.00001 + 1e-7) { heap_in(w, (Next){(float)t, x.site}); continue; }
        t = now = most(now, t);                                     // one that came by may have turned the pull so that it is ready before its turn: not before what has been
        if (high - low < .02 * high) to = 3.141592653589793 * dice(w->how->seed, x.site, 77);
        const size_t was = w->bits.n, met_ = w->meets.n;
        const D3 way = dadd(dmul(e, cos(to)), dmul(dcross(n, e), sin(to)));
        double long_ = 0.;
        const bool a = run(w, (Foot){p, way, tri}, w->cracks, 0, t, was, &long_);
        const size_t half = w->bits.n;
        const bool b = run(w, (Foot){p, dmul(way, -1.), tri}, w->cracks, 1, t, was, &long_);
        if (long_ < (a && b ? .5 : 1.2)) { while (w->bits.n > was) bit_out(w); w->meets.n = met_; continue; }
        w->cracks++;
        if (!a) { closing(w, was, half, half, w->bits.n); if (half > was) PUSH(&w->m, w->tips, (uint32_t)(half - 1)); }
        if (!b) { closing(w, half, w->bits.n, was, half); if (w->bits.n > half) PUSH(&w->m, w->tips, (uint32_t)(w->bits.n - 1)); }
    }
    plates_of(w);
}
static void crack_some(void *of, size_t from, size_t to) { Pieces *l = of; for (size_t i = from; i < to; i++) crack_one(&AT(*l, i)); }

// ---- who is beside whom, and the pieces
typedef struct { uint32_t a, b, at; } Side;
LIST(Side, Sides);
static int by_side(const void *a, const void *b) { const Side *x = a, *y = b; return x->a != y->a ? (x->a < y->a ? -1 : 1) : x->b != y->b ? (x->b < y->b ? -1 : 1) : x->at < y->at ? -1 : x->at > y->at; }
typedef struct { size_t n; uint32_t at; } Order;
LIST(Order, Orders);
static int by_size(const void *a, const void *b) { const Order *x = a, *y = b; return x->n != y->n ? (x->n > y->n ? -1 : 1) : x->at < y->at ? -1 : x->at > y->at; }

Crazed craze_all(Mem *m, const V3s *at, const Tris *f, const CrazeSites *on, const Craze *how, unsigned threads) {
    Crazed o = {0};
    Mem own;
    mem_open(&own);
    Ids beside = {0}, up = {0}, of = {0};
    Sides sides = {0};
    SIZED(&own, beside, f->n * 3); SIZED(&own, up, f->n); SIZED(&own, sides, f->n * 3); SIZED(&own, of, f->n);
    FILL(beside, NOT); FILL(of, NOT);
    for (size_t i = 0; i < f->n; i++) { up.p[i] = (uint32_t)i; for (size_t k = 0; k < 3; k++) { const uint32_t a = f->p[i].v[k], b = f->p[i].v[(k + 1) % 3]; sides.p[i * 3 + k] = (Side){a < b ? a : b, a < b ? b : a, (uint32_t)(i * 3 + k)}; } }
    if (sides.n) qsort(sides.p, sides.n, sizeof *sides.p, by_side);
    const Piece plain = {.at = at, .f = f, .beside = &beside, .on = on, .how = how, .grained = on->grain.n > 0};
    for (size_t i = 0, k; i < sides.n; i = k) {
        for (k = i + 1; k < sides.n && sides.p[k].a == sides.p[i].a && sides.p[k].b == sides.p[i].b; k++) { }
        if (k != i + 2 || sides.p[i].a == sides.p[i].b) continue;
        const uint32_t a = sides.p[i].at, b = sides.p[i + 1].at;
        if (a / 3 == b / 3 || !(ddot(way_of(&plain, a / 3), way_of(&plain, b / 3)) > how->sharp)) continue;
        AT(beside, a) = b; AT(beside, b) = a;
        as_one(&up, a / 3, b / 3);
    }
    Pieces all = {0};
    for (size_t i = 0; i < f->n; i++) {
        const uint32_t t = top_of(&up, (uint32_t)i);
        if (AT(of, t) == NOT) { AT(of, t) = (uint32_t)all.n; PUSH(&own, all, plain); }
        AT(of, i) = AT(of, t);
    }
    for (size_t i = 0; i < all.n; i++) mem_open(&all.p[i].m);
    for (size_t i = 0; i < f->n; i++) { Piece *w = &AT(all, AT(of, i)); PUSH(&w->m, w->tris, (uint32_t)i); }
    for (size_t i = 0; i < on->at.n; i++) { Piece *w = &AT(all, AT(of, AT(on->tri, i))); PUSH(&w->m, w->sites, (uint32_t)i); }
    // The largest first, so that none of them is left for the end.
    Orders order = {0};
    Pieces turn = {0};
    SIZED(&own, order, all.n); SIZED(&own, turn, all.n);
    for (size_t i = 0; i < all.n; i++) order.p[i] = (Order){all.p[i].sites.n, (uint32_t)i};
    if (order.n) qsort(order.p, order.n, sizeof *order.p, by_size);
    for (size_t i = 0; i < all.n; i++) turn.p[i] = all.p[order.p[i].at];
    share(turn.n, 1, threads, crack_some, &turn);
    for (size_t i = 0; i < all.n; i++) all.p[order.p[i].at] = turn.p[i];
    SIZED(m, o.plate, on->at.n);
    FILL(o.plate, NOT);
    for (size_t i = 0; i < all.n; i++) {
        Piece *w = &all.p[i];
        for (size_t k = 0; k < w->plate.n; k++) if (w->plate.p[k] != NOT) AT(o.plate, AT(w->sites, k)) = w->plate.p[k] + o.plates;
        for (size_t k = w->edges; k < w->bits.n; k++) {
            CrazeBit b = w->bits.p[k];
            b.crack += o.cracks;
            for (int s = 0; s < 2; s++) if (b.side[s] != NOT) b.side[s] += o.plates;
            PUSH(m, o.bits, b);
        }
        const uint32_t first = (uint32_t)(o.bits.n - (w->bits.n - w->edges)), less = (uint32_t)w->edges;
        for (size_t k = 0; k < w->meets.n; k++) { CrazeMeet e = w->meets.p[k]; e.bit += first - less; e.on += first - less; PUSH(m, o.meets, e); }
        o.plates += w->plates; o.cracks += w->cracks;
        mem_close(&w->m);
    }
    mem_close(&own);
    return o;
}
