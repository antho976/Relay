// Outlines grown or made smaller: each edge moved outward, its corners made round, sharp or cut, and what crosses itself then joined
// (clipper2-rust's offset.rs and offset_orientation.rs, for closed outlines of one kind of corner).
#include "flat/in.h"

typedef struct { unsigned __int128 size; int sign; } Area;            // twice the area
LIST(Area, Areas);
LIST(Rim, Rims);
typedef struct {
    Mem *mem;
    double by, own_by, sharp, per_turn, sin_, cos_;                   // `own_by`: as the outlines are wound; `per_turn`: arc steps to one radian
    bool round, bad;
    D2s side;                                                         // the way out from each edge
    Loops *out;
} Grow;

static void put(Grow *g, double x, double y) { PUSH(g->mem, g->out->at, (Pt){near_away(x), near_away(y)}); }
static void put_off(Grow *g, Pt p, D2 way) { put(g, (double)p.x + way.c[0] * g->own_by, (double)p.y + way.c[1] * g->own_by); }

// ---- corners
static void sharp(Grow *g, Pt p, D2 a, D2 b, double cos_a) {          // a the side before, b the one after
    double q = g->own_by / (cos_a + 1.);
    double x = (double)p.x + (a.c[0] + b.c[0]) * q, y = (double)p.y + (a.c[1] + b.c[1]) * q;
    if (!(fabs(x) < 0x1p63 && fabs(y) < 0x1p63)) { g->bad = true; return; }
    put(g, x, y);
}
static void squared(Grow *g, Pt p, Pt was, D2 a, D2 b) {
    double vx = -a.c[1] + b.c[1], vy = a.c[0] + -b.c[0], h = sqrt(vx * vx + vy * vy), by = g->own_by, size = fabs(by);
    if (h < 0.001) vx = vy = 0.;
    else { h = 1. / h; vx *= h; vy *= h; }
    double qx = (double)p.x + size * vx, qy = (double)p.y + size * vy;
    double ax = qx + by * vy, ay = qy + by * -vx, bx = qx + by * -vy, by_ = qy + by * vx;
    double cx = (double)was.x + a.c[0] * by, cy = (double)was.y + a.c[1] * by, dx = (double)p.x + a.c[0] * by, dy = (double)p.y + a.c[1] * by;
    double x = qx, y = qy, dx1 = bx - ax, dy1 = by_ - ay, dx2 = dx - cx, dy2 = dy - cy, det = dy1 * dx2 - dy2 * dx1;
    if (det != 0.) {
        double t = ((ax - cx) * dy2 - (ay - cy) * dx2) / det;
        if (t <= 0.) { x = ax; y = ay; }
        else if (t >= 1.) { x = bx; y = by_; }
        else { x = ax + t * dx1; y = ay + t * dy1; }
    }
    put(g, x, y);
    put(g, qx + (qx - x), qy + (qy - y));
}
static void rounded(Grow *g, Pt p, D2 a, D2 b, double angle) {
    double steps = ceil(g->per_turn * fabs(angle));
    if (steps != steps || steps > 2147483647.) { g->bad = true; return; }
    double x = a.c[0] * g->own_by, y = a.c[1] * g->own_by;
    put(g, (double)p.x + x, (double)p.y + y);
    for (int64_t i = 1; i < (int64_t)steps; i++) {
        double t = x * g->cos_ - g->sin_ * y;
        y = x * g->sin_ + y * g->cos_;
        x = t;
        put(g, (double)p.x + x, (double)p.y + y);
    }
    put_off(g, p, b);
}
static inline double sin_of(D2 b, D2 a) { return b.c[1] * a.c[0] - a.c[1] * b.c[0]; }
static inline double cos_of(D2 b, D2 a) { return b.c[0] * a.c[0] + b.c[1] * a.c[1]; }
static void corner(Grow *g, const Pt *p, size_t n, size_t j, size_t k) {
    if (same(p[j], p[k])) return;
    D2 b = AT(g->side, j), a = AT(g->side, k);
    double s = within(sin_of(b, a), -1., 1.), c = cos_of(b, a);
    if (fabs(g->own_by) <= 1e-12) { PUSH(g->mem, g->out->at, p[j]); return; }
    bool hollow = c > -0.999 ? s * g->own_by < 0. : (double)bend(p[k], p[j], p[j + 1 == n ? 0 : j + 1]) * g->own_by < 0.;
    if (hollow) {
        put_off(g, p[j], a);
        PUSH(g->mem, g->out->at, p[j]);
        put_off(g, p[j], b);
    } else if (g->round) rounded(g, p[j], a, b, atan2(s, c));
    else if (c > 0.999 || c > g->sharp - 1.) sharp(g, p[j], a, b, c);
    else squared(g, p[j], p[k], a, b);
}
/// How much of the edges beside a hollow corner is needed for it to be made where they cross; 0 where it is not to be made so.
static double needs(const Grow *g, const Pt *p, size_t n, size_t j, size_t k, double end) {
    D2 b = AT(g->side, j), a = AT(g->side, k);
    double s = sin_of(b, a), c = cos_of(b, a);
    if (s * g->own_by >= 0. || c < 0. || fabs(g->own_by) * (1. - c) >= 2.) return 0.;
    const Pt q[3] = {p[k], p[j], p[j + 1 == n ? 0 : j + 1]};
    for (int i = 0; i < 3; i++) if (!(fabs((double)q[i].x) < end && fabs((double)q[i].y) < end)) return 0.;
    return fabs(g->own_by * s) + 1.;
}
static void corners(Grow *g, const Pt *p, size_t n, bool less) {
    if (!less || n < 3) {
        for (size_t j = 0, k = n - 1; j < n; k = j++) corner(g, p, n, j, k);
        return;
    }
    double end = 0x1p52 - 2. * fabs(g->own_by), first = needs(g, p, n, 0, n - 1, end), was = needs(g, p, n, n - 1, n - 2, end), now = first;
    for (size_t j = 0, k = n - 1; j < n; k = j++) {
        size_t next = j + 1 == n ? 0 : j + 1;
        double then = next ? needs(g, p, n, next, j, end) : first;
        if (now > 0. && was + now <= sqrt(apart2(p[k], p[j])) && now + then <= sqrt(apart2(p[j], p[next]))) sharp(g, p[j], AT(g->side, k), AT(g->side, j), cos_of(AT(g->side, j), AT(g->side, k)));
        else corner(g, p, n, j, k);
        was = now;
        now = then;
    }
}
/// A lone point grows to a circle or a square.
static void lone(Grow *g, Pt p) {
    double r = fabs(g->own_by);
    if (!g->round) {
        int64_t d = whole(ceil(r));
        Pt lo = {less64(p.x, d), less64(p.y, d)}, hi = {plus64(p.x, d), plus64(p.y, d)};
        PUSH(g->mem, g->out->at, lo);
        PUSH(g->mem, g->out->at, (Pt){hi.x, lo.y});
        PUSH(g->mem, g->out->at, hi);
        PUSH(g->mem, g->out->at, (Pt){lo.x, hi.y});
        return;
    }
    double steps = ceil(g->per_turn * (2. * M_PI));
    if (steps != steps || steps > 2147483647. || !(r > 0.)) { g->bad = true; return; }
    int64_t n = steps < 0. ? 0 : (int64_t)steps;
    if (n <= 2) {
        double need = M_PI * sqrt((r + r) / 2.);
        if (need >= 2147483648.) { g->bad = true; return; }
        n = need < 1. ? 1 : (int64_t)need;
    }
    double s = sin(2. * M_PI / (double)n), c = cos(2. * M_PI / (double)n), dx = 1., dy = 0.;
    for (int64_t i = 0; i < n; i++) {
        double x = round((double)p.x + (i ? r * dx : r)), y = round(i ? (double)p.y + r * dy : (double)p.y);
        if (!(x > -0x1p61 && x < 0x1p61 && y > -0x1p61 && y < 0x1p61)) { g->bad = true; return; }
        PUSH(g->mem, g->out->at, (Pt){(int64_t)x, (int64_t)y});
        double t = i ? dx * c - dy * s : c;
        dy = i ? dy * c + dx * s : s;
        dx = t;
    }
}

// ---- which outlines are holes that lie in nothing
static Area area_of(const Pt *p, size_t n) {
    unsigned __int128 all = 0;
    for (size_t i = 0, k = n - 1; i < n; k = i++) all += (unsigned __int128)((__int128)p[k].x * p[i].y) - (unsigned __int128)((__int128)p[i].x * p[k].y);
    bool below = all >> 127;
    return (Area){below ? 0 - all : all, below ? -1 : all ? 1 : 0};
}
/// The same as with bands, against every edge.
static int in_all(const Pt *p, size_t n, Pt at) {
    bool in = false;
    for (size_t i = 0, k = n - 1; i < n; k = i++) {
        Pt a = p[k], b = p[i];
        if ((a.y < at.y && b.y < at.y) || (a.y > at.y && b.y > at.y) || (a.x < at.x && b.x < at.x)) continue;
        int d = bend(a, b, at);
        if (!d && at.x >= lower64(a.x, b.x)) return 0;
        if ((a.y > at.y) != (b.y > at.y) && (b.y > at.y ? d > 0 : d < 0)) in = !in;
    }
    return in ? 1 : -1;
}
typedef struct { Bands bands; uint32_t asked; bool made; } Look;
LIST(Look, Looks);
static bool any_in(Mem *mem, const Loops *r, size_t hole, size_t outer, const Rim *rim, Look *l) {
    size_t from = ring_from(r, outer), n = AT(r->end, outer) - from, h = ring_from(r, hole), m = AT(r->end, hole) - h;
    const Pt *p = SPAN(r->at, from, n), *q = SPAN(r->at, h, m);
    bool all_on = true;
    for (size_t i = 0; i < m; i++) {
        Pt at = q[i];
        int is = -1;
        if (at.x >= rim->lo.x && at.x <= rim->hi.x && at.y >= rim->lo.y && at.y <= rim->hi.y) {
            if (n < 64) is = flat_inside(p, n, at);
            else {
                if (l->asked++ == 16) {                               // asked for the first few times, it is not worth its making
                    for (size_t k = 0; k < n; k++) { PUSH(mem, l->bands.a, p[k]); PUSH(mem, l->bands.b, p[k + 1 == n ? 0 : k + 1]); }
                    flat_banded(mem, &l->bands);
                    l->made = l->bands.a.n;
                }
                is = l->made ? flat_in_bands(&l->bands, at) : in_all(p, n, at);
            }
        }
        if (is > 0) return true;
        if (is < 0) all_on = false;
    }
    return all_on;
}
static void strays(Mem *mem, const Loops *r, const Areas *area, size_t outer, Flags *stray) {
    int sign = AT(*area, outer).sign;
    size_t n = area->n;
    Rims rim = {0};
    Looks look = {0};
    SIZED(mem, rim, n);
    SIZED(mem, look, n);
    FILL(look, (Look){0});
    for (size_t i = 0; i < n; i++) { size_t from = ring_from(r, i); rim.p[i] = rim_of(SPAN(r->at, from, AT(r->end, i) - from), AT(r->end, i) - from); }
    for (size_t k = 0; k < n; k++) {
        const Area *a = &area->p[k];
        if (!a->sign || a->sign == sign) continue;
        bool in = any_in(mem, r, k, outer, &rim.p[outer], &look.p[outer]);
        for (size_t i = 0; i < n && !in; i++) {
            const Rim *x = &rim.p[i], *y = &rim.p[k];
            if (area->p[i].sign != sign || i == outer || area->p[i].size < a->size) continue;
            if (upper64(x->lo.x, y->lo.x) > lower64(x->hi.x, y->hi.x) || upper64(x->lo.y, y->lo.y) > lower64(x->hi.y, y->hi.y)) continue;
            in = any_in(mem, r, k, i, x, &look.p[i]);
        }
        if (!in) AT(*stray, k) = 1;
    }
}

static bool all_in_line(const Pt *p, size_t n) {
    size_t k = 1;
    while (k < n && same(p[k], p[0])) k++;
    for (size_t i = k + 1; i < n; i++) if (bend(p[0], p[k], p[i])) return false;
    return true;
}
static bool out_of_range(const Pts *p) {
    for (size_t i = 0; i < p->n; i++) if (p->p[i].x > FAR || p->p[i].x < -FAR || p->p[i].y > FAR || p->p[i].y < -FAR) return true;
    return false;
}
void flat_grow(Mem *mem, const Loops *of, double by, bool round, double miter, double arc, Loops *out) {
    if (!(fabs(by) < 0x1p61) || out_of_range(&of->at)) return;
    Loops in = {0}, big = {0};
    Areas area = {0};
    size_t outer = 0;
    unsigned __int128 largest = 0;
    int sign = 0;
    bool holes = false;
    for (size_t i = 0; i < of->end.n; i++) {
        size_t first = in.at.n;
        for (size_t k = ring_from(of, i); k < AT(of->end, i); k++) {
            Pt p = AT(of->at, k);
            if (in.at.n == first || !same(p, in.at.p[in.at.n - 1])) PUSH(mem, in.at, p);
        }
        while (in.at.n > first + 1 && same(in.at.p[first], in.at.p[in.at.n - 1])) in.at.n--;
        if (in.at.n == first) continue;
        Area a = area_of(in.at.p + first, in.at.n - first);
        if (a.size > largest) { largest = a.size; sign = a.sign; outer = area.n; }
        PUSH(mem, area, a);
        PUSH(mem, in.end, (uint32_t)in.at.n);
    }
    size_t n = area.n;
    if (!n) return;
    Flags stray = {0};
    SIZED(mem, stray, n);
    FILL(stray, 0);
    for (size_t i = 0; i < n; i++) holes |= area.p[i].sign && area.p[i].sign != sign;
    if (holes) strays(mem, &in, &area, outer, &stray);

    Grow g = {.mem = mem, .by = by, .round = round, .out = &big};
    g.sharp = miter <= 1. ? 2. : 2. / (miter * miter);
    g.own_by = sign ? by : fabs(by);
    if (sign < 0) g.own_by = -g.own_by;
    bool moves = fabs(by) >= 0.5;
    if (moves && round) {
        double size = fabs(g.own_by), tol = arc > 1e-12 ? least(size, arc) : size * 0.002;
        double steps = least(M_PI / acos(1. - tol / size), size * M_PI);
        g.sin_ = sin(2. * M_PI / steps);
        g.cos_ = cos(2. * M_PI / steps);
        if (g.own_by < 0.) g.sin_ = -g.sin_;
        g.per_turn = steps / (2. * M_PI);
    }
    for (size_t i = 0; i < n; i++) {
        size_t from = ring_from(&in, i), many = AT(in.end, i) - from, first = big.at.n;
        const Pt *p = SPAN(in.at, from, many);
        if (stray.p[i]) continue;
        if (!moves) for (size_t k = 0; k < many; k++) PUSH(mem, big.at, p[k]);
        else if (many == 1) {
            if (by < 1.) continue;
            lone(&g, p[0]);
        } else {
            if (by < 0. && all_in_line(p, many)) continue;
            SIZED(mem, g.side, many);
            for (size_t k = 0; k < many; k++) {
                Pt q = p[k + 1 == many ? 0 : k + 1];
                double dx = off(q.x, p[k].x), dy = off(q.y, p[k].y), h = 1. / sqrt(dx * dx + dy * dy);
                g.side.p[k] = same(p[k], q) ? (D2){{0., 0.}} : (D2){{dy * h, -dx * h}};
            }
            corners(&g, p, many, sign && by < 0. && by > -0x1p44);
        }
        if (g.bad) return;
        if (sign < 0 && (many > 1 || !moves)) for (size_t a = first, b = big.at.n; a + 1 < b; a++) { Pt t = big.at.p[a]; big.at.p[a] = big.at.p[--b]; big.at.p[b] = t; }
        if (big.at.n >= NONE) give_up("an outline of more points than can be numbered");
        PUSH(mem, big.end, (uint32_t)big.at.n);
    }
    if (!big.end.n || (moves && out_of_range(&big.at))) return;
    Clip c = {.mem = mem};
    flat_put(&c, &big, false);
    if (!flat_run(&c, out)) out->at.n = out->end.n = 0;
}
