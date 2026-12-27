#include "delaunay/delaunay.h"

static const uint32_t NONE = UINT32_MAX;
static const double SAME = 2.220446049250313e-16 * 2.;

typedef struct {
    Mem *own;
    D2s at;
    Ids tris, twin;                       // a triangle's three corners; for each of its sides the side of the triangle over it
    Ids before, after, side, hash, stack; // the outline as it grows
    uint32_t start;
    D2 middle;
    size_t turns;                // how many more sides may be turned over
} Work;

static double far2(D2 a, D2 b) { double x = a.c[0] - b.c[0], y = a.c[1] - b.c[1]; return x * x + y * y; }
static D2 round_delta(D2 a, D2 b, D2 c) {
    double dx = b.c[0] - a.c[0], dy = b.c[1] - a.c[1], ex = c.c[0] - a.c[0], ey = c.c[1] - a.c[1];
    double bl = dx * dx + dy * dy, cl = ex * ex + ey * ey, d = 0.5 / (dx * ey - dy * ex);
    return (D2){{(ey * bl - dy * cl) * d, (dx * cl - ex * bl) * d}};
}
static bool in_circle(D2 a, D2 b, D2 c, D2 p) {
    double dx = a.c[0] - p.c[0], dy = a.c[1] - p.c[1], ex = b.c[0] - p.c[0], ey = b.c[1] - p.c[1], fx = c.c[0] - p.c[0], fy = c.c[1] - p.c[1];
    double ap = dx * dx + dy * dy, bp = ex * ex + ey * ey, cp = fx * fx + fy * fy;
    return dx * (ey * cp - bp * fy) - dy * (ex * cp - bp * fx) + ap * (ex * fy - ey * fx) < 0.;
}
static uint32_t next(uint32_t i) { return i % 3 == 2 ? i - 2 : i + 1; }
static uint32_t prev(uint32_t i) { return i % 3 == 0 ? i + 2 : i - 1; }

static uint32_t triangle(Work *w, uint32_t i, uint32_t j, uint32_t k, uint32_t a, uint32_t b, uint32_t c) {
    uint32_t t = (uint32_t)w->tris.n, of[3] = {i, j, k}, over[3] = {a, b, c};
    for (int s = 0; s < 3; s++) { PUSH(w->own, w->tris, of[s]); PUSH(w->own, w->twin, over[s]); }
    for (uint32_t s = 0; s < 3; s++) if (over[s] != NONE) AT(w->twin, over[s]) = t + s;
    return t;
}
/// Sides turned over until no triangle beside them has another's point in its circle. No points have it turn as many as `w->turns`
/// but such as lie by less than a number can tell, whose sides would be turned back and forth for good.
static uint32_t legal(Work *w, uint32_t a) {
    for (;;) {
        uint32_t b = AT(w->twin, a), ar = prev(a);
        if (b == NONE || !w->turns || !in_circle(AT(w->at, AT(w->tris, ar)), AT(w->at, AT(w->tris, a)), AT(w->at, AT(w->tris, next(a))), AT(w->at, AT(w->tris, prev(b))))) {
            if (!w->stack.n) return ar;
            a = AT(w->stack, w->stack.n - 1);
            w->stack.n--;
            continue;
        }
        w->turns--;
        uint32_t bl = prev(b), p1 = AT(w->tris, bl), p0 = AT(w->tris, ar);
        AT(w->tris, a) = p1;
        AT(w->tris, b) = p0;
        uint32_t hbl = AT(w->twin, bl), har = AT(w->twin, ar);
        if (hbl == NONE) {
            uint32_t e = w->start;
            for (size_t left = w->at.n; left; left--) {
                if (AT(w->side, e) == bl) { AT(w->side, e) = a; break; }
                e = AT(w->before, e);
                if (e == w->start) break;
            }
        }
        AT(w->twin, a) = hbl;
        AT(w->twin, b) = har;
        AT(w->twin, ar) = bl;
        if (hbl != NONE) AT(w->twin, hbl) = a;
        if (har != NONE) AT(w->twin, har) = b;
        AT(w->twin, bl) = ar;
        PUSH(w->own, w->stack, next(b));
    }
}
static size_t hash(const Work *w, D2 p) {
    double dx = p.c[0] - w->middle.c[0], dy = p.c[1] - w->middle.c[1], q = dx / (fabs(dx) + fabs(dy)), a = (dy > 0. ? 3. - q : 1. + q) / 4.;
    return place(floor((double)w->hash.n * a)) % w->hash.n;
}
/// The first side of the outline that sees `p`, NONE when none does; whether it is the one the search began at.
static uint32_t seen(const Work *w, D2 p, bool *back) {
    uint32_t start = 0;
    size_t key = hash(w, p), n = w->hash.n;
    for (size_t j = 0; j < n; j++) {
        start = AT(w->hash, (key + j) % n);
        if (start != NONE && AT(w->after, start) != NONE) break;
    }
    // Of numbers so large or small that sides cannot be told, the outline may be torn: then nothing sees it.
    if (start == NONE) return NONE;
    start = AT(w->before, start);
    *back = false;
    uint32_t e = start;
    for (size_t left = w->at.n; left && e != NONE && AT(w->after, e) != NONE; left--) {
        if (!(delaunay_side(p, AT(w->at, e), AT(w->at, AT(w->after, e))) <= 0.)) { *back = e == start; return e; }
        e = AT(w->after, e);
        if (e == start) return NONE;
    }
    return NONE;
}

static uint32_t nearest(D2s at, D2 to) {
    double least_ = INFINITY;
    uint32_t k = NONE;
    for (size_t i = 0; i < at.n; i++) { double d = far2(to, AT(at, i)); if (d > 0. && d < least_) { k = (uint32_t)i; least_ = d; } }
    return k;
}
static bool seed(D2s at, uint32_t s[3]) {
    D2 lo = {{INFINITY, INFINITY}}, hi = {{-INFINITY, -INFINITY}};
    for (size_t i = 0; i < at.n; i++) for (int k = 0; k < 2; k++) {
        double x = AT(at, i).c[k];
        if (x < lo.c[k]) lo.c[k] = x;
        if (x > hi.c[k]) hi.c[k] = x;
    }
    if ((s[0] = nearest(at, (D2){{(lo.c[0] + hi.c[0]) / 2., (lo.c[1] + hi.c[1]) / 2.}})) == NONE) return false;
    if ((s[1] = nearest(at, AT(at, s[0]))) == NONE) return false;
    double least_ = INFINITY;
    for (size_t i = 0; i < at.n; i++) if (i != s[0] && i != s[1]) {
        D2 d = round_delta(AT(at, s[0]), AT(at, s[1]), AT(at, i));
        double r = d.c[0] * d.c[0] + d.c[1] * d.c[1];
        if (r < least_) { s[2] = (uint32_t)i; least_ = r; }
    }
    if (least_ == INFINITY) return false;
    if (delaunay_side(AT(at, s[0]), AT(at, s[1]), AT(at, s[2])) > 0.) { uint32_t t = s[1]; s[1] = s[2]; s[2] = t; }
    return true;
}

Tris delaunay_of(Mem *mem, D2s at) {
    Tris out = {0};
    uint32_t s[3];
    if (at.n >= UINT32_MAX / 8) give_up("more points than a number can tell");
    // Past this what sides are told by is no number any more.
    for (size_t i = 0; i < at.n; i++) for (int k = 0; k < 2; k++) if (!(fabs(AT(at, i).c[k]) < 1e75)) return out;
    if (!seed(at, s)) return out;
    Mem own;
    mem_open(&own);
    Work w = {.own = &own, .at = at, .start = s[0], .turns = at.n * at.n + 1000};
    size_t n = at.n;
    D2 d = round_delta(AT(at, s[0]), AT(at, s[1]), AT(at, s[2]));
    w.middle = (D2){{AT(at, s[0]).c[0] + d.c[0], AT(at, s[0]).c[1] + d.c[1]}};
    triangle(&w, s[0], s[1], s[2], NONE, NONE, NONE);
    Fars far = {0};
    SIZED(&own, far, n);
    for (size_t i = 0; i < n; i++) AT(far, i) = (Far){i, far2(w.middle, AT(at, i))};
    delaunay_sort(far);
    SIZED(&own, w.before, n);
    SIZED(&own, w.after, n);
    SIZED(&own, w.side, n);
    SIZED(&own, w.hash, place(sqrt((double)n)));
    FILL(w.before, 0);
    FILL(w.after, 0);
    FILL(w.side, 0);
    FILL(w.hash, NONE);
    for (uint32_t k = 0; k < 3; k++) {
        AT(w.after, s[k]) = s[(k + 1) % 3];
        AT(w.before, s[(k + 1) % 3]) = s[k];
        AT(w.side, s[k]) = k;
        AT(w.hash, hash(&w, AT(at, s[k]))) = s[k];
    }
    D2 kept = {{0., 0.}};
    for (size_t j = 0; j < n; j++) {
        uint32_t i = (uint32_t)AT(far, j).i;
        D2 p = AT(at, i);
        if (j && fabs(p.c[0] - kept.c[0]) <= SAME && fabs(p.c[1] - kept.c[1]) <= SAME) continue;
        kept = p;
        if (i == s[0] || i == s[1] || i == s[2]) continue;
        bool back;
        uint32_t e = seen(&w, p, &back);
        if (e == NONE) continue;
        uint32_t t = triangle(&w, e, i, AT(w.after, e), NONE, NONE, AT(w.side, e)), l = legal(&w, t + 2);
        AT(w.side, i) = l;
        AT(w.side, e) = t;
        uint32_t f = AT(w.after, e);
        for (;;) {
            uint32_t q = AT(w.after, f);
            if (q == NONE || delaunay_side(p, AT(at, f), AT(at, q)) <= 0.) break;
            t = triangle(&w, f, i, q, AT(w.side, i), NONE, AT(w.side, f));
            l = legal(&w, t + 2);
            AT(w.side, i) = l;
            AT(w.after, f) = NONE;
            f = q;
        }
        if (back) for (;;) {
            uint32_t q = AT(w.before, e);
            if (q == NONE || delaunay_side(p, AT(at, q), AT(at, e)) <= 0.) break;
            t = triangle(&w, q, i, e, NONE, AT(w.side, e), AT(w.side, q));
            legal(&w, t + 2);
            AT(w.side, q) = t;
            AT(w.after, e) = NONE;
            e = q;
        }
        AT(w.before, i) = e;
        AT(w.after, i) = f;
        AT(w.before, f) = i;
        AT(w.after, e) = i;
        w.start = e;
        AT(w.hash, hash(&w, p)) = i;
        AT(w.hash, hash(&w, AT(at, e))) = e;
    }
    for (size_t i = 0; i < w.tris.n; i += 3) PUSH(mem, out, ((Tri){{AT(w.tris, i), AT(w.tris, i + 1), AT(w.tris, i + 2)}}));
    mem_close(&own);
    return out;
}
