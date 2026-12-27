// Faces of any number of sides, with holes, into triangles: polygon.rs, polygon_earclip.rs and its keyhole of manifold-rust, and
// face_op_triangulate.rs, which gives each new triangle its neighbours.
#include "solid/cut.h"

Seen2 cut_view(D3 n) {
    double x = fabs(n.c[0]), y = fabs(n.c[1]), z = fabs(n.c[2]), most_;
    Seen2 v;
    if (z > x && z > y) { v = (Seen2){{{{1., 0., 0.}}, {{0., 1., 0.}}}}; most_ = n.c[2]; }
    else if (y > x) { v = (Seen2){{{{0., 0., 1.}}, {{1., 0., 0.}}}}; most_ = n.c[1]; }
    else { v = (Seen2){{{{0., 1., 0.}}, {{0., 0., 1.}}}}; most_ = n.c[0]; }
    if (most_ < 0.) v.row[0] = dneg(v.row[0]);
    return v;
}

typedef struct { D2 at; int32_t of; } Spot2;
LIST(Spot2, Spots);
typedef struct { D2 lo, hi; } Flat;
static const Flat NO_FLAT = {{{INFINITY, INFINITY}}, {{-INFINITY, -INFINITY}}};
static void flat_add(Flat *r, D2 p) { for (int k = 0; k < 2; k++) { r->lo.c[k] = least(r->lo.c[k], p.c[k]); r->hi.c[k] = most(r->hi.c[k], p.c[k]); } }
static bool flat_has(const Flat *r, D2 p) { return p.c[0] >= r->lo.c[0] && p.c[0] <= r->hi.c[0] && p.c[1] >= r->lo.c[1] && p.c[1] <= r->hi.c[1]; }
static bool flat_meets(const Flat *a, const Flat *b) { return a->lo.c[0] <= b->hi.c[0] && a->lo.c[1] <= b->hi.c[1] && a->hi.c[0] >= b->lo.c[0] && a->hi.c[1] >= b->lo.c[1]; }
static D2 less2(D2 a, D2 b) { return (D2){{a.c[0] - b.c[0], a.c[1] - b.c[1]}}; }
static double dot2(D2 a, D2 b) { return a.c[0] * b.c[0] + a.c[1] * b.c[1]; }
static double side2(D2 a, D2 b) { return a.c[0] * b.c[1] - a.c[1] * b.c[0]; }
static D2 unit2(D2 a) { double l = sqrt(dot2(a, a)); return l == 0. || !isfinite(l) ? (D2){{0., 0.}} : (D2){{a.c[0] / l, a.c[1] / l}}; }

// ---- points in a tree of halves, by x and by y in turn
static void by_side(Spot2 *p, Spot2 *room, size_t n, int k) {
    if (n <= 12) {
        for (size_t i = 1; i < n; i++) {
            Spot2 x = p[i];
            size_t j = i;
            for (; j && p[j - 1].at.c[k] > x.at.c[k]; j--) p[j] = p[j - 1];
            p[j] = x;
        }
        return;
    }
    size_t m = n / 2, a = 0, b = m, o = 0;
    by_side(p, room, m, k);
    by_side(p + m, room, n - m, k);
    memcpy(room, p, m * sizeof *p);
    while (a < m && b < n) p[o++] = p[b].at.c[k] < room[a].at.c[k] ? p[b++] : room[a++];
    memcpy(p + o, room + a, (m - a) * sizeof *p);
}
static void halved(Spot2 *p, Spot2 *room, size_t n, int k) {
    by_side(p, room, n, k);
    if (n < 2) return;
    size_t m = n / 2;
    halved(p, room, m, 1 - k);
    halved(p + m + 1, room, n - m - 1, 1 - k);
}

// ---- a many-sided face, its corners taken off one by one, the best first
typedef struct { int32_t of; uint32_t turn; double cost; D2 at, way; size_t left, right; } Knot;
typedef struct { double cost; size_t knot; uint32_t turn; uint64_t nth; } Ear;
typedef struct { size_t start; Flat box; } Hole;
LIST(Knot, Knots);
LIST(Ear, Ears);
LIST(Hole, Holes);
typedef struct {
    Cut *w;
    Knots k;
    Holes hole, outer;          // `outer`: with the box each has
    Sizes simple, round, wait;
    Ears ear;
    uint64_t nth;
    Tris out;
    Flat box;
    double eps;
    Spots tree, room;
    Sizes knot;                 // of a point in `tree`
} Clip;
#define K(i) G(c->k, i)
static bool off(Clip *c, size_t v) { Cut *w = c->w; return K(K(v).right).left != v; }
static void tied(Clip *c, size_t a, size_t b) {
    Cut *w = c->w;
    K(a).right = b;
    K(b).left = a;
    K(a).way = unit2(less2(K(b).at, K(a).at));
}
/// Every knot of a loop, in order; none if there is not a loop left.
static bool gone_round(Clip *c, size_t first, bool (*each)(Clip *c, void *of, size_t v), void *of) {
    Cut *w = c->w;
    size_t v = first, begun = first, left = 4 * c->k.n + 8;
    do {
        if (!left--) cut_fell(w);
        if (off(c, v)) {
            begun = K(K(v).right).left;
            if (!off(c, begun)) {
                v = begun;
                if (K(v).right == K(v).left) return false;
                each(c, of, v);
            }
        } else {
            if (K(v).right == K(v).left) return false;
            each(c, of, v);
        }
        v = K(v).right;
    } while (v != begun);
    return true;
}
static bool one_more(Clip *c, void *of, size_t v) { (void)of; PUSH(c->w->mem, c->round, v); return true; }
static bool loop_of(Clip *c, size_t first) { c->round.n = 0; return gone_round(c, first, one_more, NULL); }
static bool is_short(Clip *c, size_t v) { Cut *w = c->w; D2 e = less2(K(K(v).right).at, K(v).at); return dot2(e, e) * 4. < c->eps * c->eps; }
/// Whether what begins at `v` lies inside the edge that ends at `tail`, told by walking on where it is too close to say.
static bool inside(Clip *c, size_t v, size_t tail, bool to_left) {
    Cut *w = c->w;
    double p2 = c->eps * c->eps;
    size_t l = K(K(v).left).right, r = K(tail).right, mid = tail, last = mid, stop = to_left ? K(v).right : K(v).left;
#define ON(x) (to_left ? K(x).left : K(x).right)
    for (size_t left = 4 * c->k.n + 8; l != r && tail != r && l != stop;) {
        if (!left--) cut_fell(w);
        D2 el = less2(K(l).at, K(mid).at), er = less2(K(r).at, K(mid).at), lr = less2(K(r).at, K(l).at);
        double l2 = dot2(el, el), r2 = dot2(er, er);
        if (l2 <= p2) { l = ON(l); continue; }
        if (r2 <= p2) { r = K(r).right; continue; }
        if (dot2(lr, lr) <= p2) {
            last = mid;
            mid = l;
            l = ON(l);
            if (l == r) break;
            r = K(r).right;
            continue;
        }
        int out = cut_turn(K(l).at, K(mid).at, K(r).at, c->eps);
        if (mid != last) out += cut_turn(K(last).at, K(mid).at, K(l).at, c->eps) + cut_turn(K(r).at, K(mid).at, K(last).at, c->eps);
        if (out) return out > 0;
        if (l2 < r2) { mid = l; l = ON(l); } else { mid = r; r = K(r).right; }
        last = mid;
    }
#undef ON
    return true;
}
static bool reflex(Clip *c, size_t v) { Cut *w = c->w; size_t l = K(v).left; return !inside(c, l, K(l).right, true); }
static double away(Clip *c, size_t v, size_t other, D2 unit_) {
    Cut *w = c->w;
    D2 at = K(v).at;
    double d = side2(unit_, less2(K(other).at, at));
    if (fabs(d) < c->eps) {
        double r = side2(unit_, less2(K(K(other).right).at, at));
        if (fabs(r) > c->eps) return r;
        double l = side2(unit_, less2(K(K(other).left).at, at));
        if (fabs(l) > c->eps) return l;
    }
    return d;
}
typedef struct { size_t v, left, right; D2 open, mid; double scale, cost; } Asked;
static void near_ear(Clip *c, Asked *a, const Spot2 *p) {
    Cut *w = c->w;
    size_t t = G(c->knot, p->of);
    if (off(c, t) || K(t).of == K(a->v).of || K(t).of == K(a->left).of || K(t).of == K(a->right).of) return;
    double cost = least(least(away(c, a->v, t, K(a->v).way), away(c, a->left, t, K(a->left).way)), side2(a->open, less2(K(t).at, K(a->right).at)));
    if (cost < -c->eps) { D2 d = less2(K(t).at, a->mid); cost = -c->eps - a->scale * dot2(d, d); }
    if (cost > a->cost) a->cost = cost;
}
static double ear_cost(Clip *c, size_t v) {
    Cut *w = c->w;
    Asked a = {.v = v, .left = K(v).left, .right = K(v).right};
    D2 l = K(a.left).at, r = K(a.right).at, open = less2(l, r);
    double d = dot2(open, open), half = sqrt(d) * 0.5;
    a.mid = (D2){{(l.c[0] + r.c[0]) * 0.5, (l.c[1] + r.c[1]) * 0.5}};
    a.scale = d > 0. ? 4. / d : 0.;
    a.open = unit2(open);
    a.cost = dot2(K(a.left).way, K(v).way) - 1. - c->eps;
    if (cut_turn(K(v).at, l, r, c->eps) == 0) return a.cost;
    Flat box = NO_FLAT;
    for (int k = 0; k < 2; k++) { double x = a.mid.c[k] - half, y = a.mid.c[k] + half; box.lo.c[k] = least(x, y); box.hi.c[k] = most(x, y); }
    flat_add(&box, K(v).at);
    for (int k = 0; k < 2; k++) { box.lo.c[k] -= c->eps; box.hi.c[k] += c->eps; }
    struct { Flat in; size_t from, n; int level; } wait[128];
    size_t top = 0;
    if (c->tree.n <= 8) {
        for (size_t i = 0; i < c->tree.n; i++) if (flat_has(&box, c->tree.p[i].at)) near_ear(c, &a, &c->tree.p[i]);
        return a.cost;
    }
    SPOT(wait, top++) = (typeof(wait[0])){{{{-INFINITY, -INFINITY}}, {{INFINITY, INFINITY}}}, 0, c->tree.n, 0};
    while (top) {
        typeof(wait[0]) x = wait[--top];
        if (x.n <= 8) {
            for (size_t i = x.from; i < x.from + x.n; i++) if (flat_has(&box, G(c->tree, i).at)) near_ear(c, &a, &c->tree.p[i]);
            continue;
        }
        size_t m = x.n / 2;
        Spot2 p = G(c->tree, x.from + m);
        Flat lo = x.in, hi = x.in;
        lo.hi.c[x.level % 2] = p.at.c[x.level % 2];
        hi.lo.c[x.level % 2] = p.at.c[x.level % 2];
        if (flat_has(&box, p.at)) near_ear(c, &a, &p);
        if (flat_meets(&lo, &box)) SPOT(wait, top++) = (typeof(wait[0])){lo, x.from, m, x.level + 1};
        if (flat_meets(&hi, &box)) SPOT(wait, top++) = (typeof(wait[0])){hi, x.from + m + 1, x.n - m - 1, x.level + 1};
    }
    return a.cost;
}

// The ears in a heap exactly as Rust's BinaryHeap keeps one: the least cost on top, of two alike the one that came first.
static bool under(Ear a, Ear b) { return a.cost < b.cost ? false : a.cost > b.cost ? true : a.nth > b.nth; }      // a < b
static void risen(Ear *p, size_t start, size_t at) {
    Ear x = p[at];
    while (at > start) {
        size_t up = (at - 1) / 2;
        if (!under(p[up], x)) break;
        p[at] = p[up];
        at = up;
    }
    p[at] = x;
}
static Ear best(Ears *e) {
    Ear last = e->p[--e->n];
    if (!e->n) return last;
    Ear top = e->p[0];
    size_t n = e->n, at = 0, child = 1;
    e->p[0] = last;
    while (child + 1 < n) {
        if (!under(e->p[child + 1], e->p[child])) child++;
        e->p[at] = e->p[child];
        at = child;
        child = 2 * at + 1;
    }
    if (child == n - 1) { e->p[at] = e->p[child]; at = child; }
    e->p[at] = last;
    risen(e->p, 0, at);
    return top;
}
static void weighed(Clip *c, size_t v) {
    Cut *w = c->w;
    K(v).turn++;
    if (is_short(c, v)) K(v).cost = -INFINITY;
    else if (cut_turn(K(K(v).left).at, K(v).at, K(K(v).right).at, 2. * c->eps) >= 0) { double cost = ear_cost(c, v); K(v).cost = cost; }
    else { K(v).cost = 1.; return; }
    PUSH(w->mem, c->ear, (Ear){K(v).cost, v, K(v).turn, c->nth++});
    risen(c->ear.p, 0, c->ear.n - 1);
}
static void ear_off(Clip *c, size_t v) {
    Cut *w = c->w;
    size_t l = K(v).left, r = K(v).right;
    tied(c, l, r);
    int32_t a = K(l).of, b = K(v).of, d = K(r).of;
    if (a != b && b != d && d != a) PUSH(w->mem, c->out, (Tri){{(uint32_t)a, (uint32_t)b, (uint32_t)d}});
}
/// Takes off what is too short or folds back, and looks again on both sides of it: the Rust's recursion, on a list.
static void straightened(Clip *c, size_t first) {
    Cut *w = c->w;
    c->wait.n = 0;
    PUSH(w->mem, c->wait, first);
    while (c->wait.n) {
        size_t v = c->wait.p[--c->wait.n];
        if (off(c, v) || K(v).left == K(v).right) continue;
        D2 l = K(K(v).left).at, p = K(v).at, r = K(K(v).right).at;
        if (!is_short(c, v) && !(cut_turn(l, p, r, c->eps) == 0 && dot2(less2(l, p), less2(r, p)) > 0.)) continue;
        ear_off(c, v);
        size_t a = K(v).left, b = K(v).right;
        PUSH(w->mem, c->wait, b);
        PUSH(w->mem, c->wait, a);
    }
}
static void begun(Clip *c, size_t first) {
    Cut *w = c->w;
    if (!loop_of(c, first)) return;
    D2 o = K(first).at;
    Flat box = NO_FLAT;
    size_t start = first;
    double far = -INFINITY, area = 0., rest = 0.;
    for (size_t i = 0; i < c->round.n; i++) {
        size_t v = c->round.p[i];
        D2 p = K(v).at;
        flat_add(&box, p);
        double a = side2(less2(p, o), less2(K(K(v).right).at, o)), t = area + a;
        rest += (area - t) + a;
        area = t;
        if (p.c[0] > far && reflex(c, v)) { far = p.c[0]; start = v; }
    }
    area += rest;
    double least_ = c->eps * most(box.hi.c[0] - box.lo.c[0], box.hi.c[1] - box.lo.c[1]);
    if (isfinite(far) && area < -least_) { PUSH(w->mem, c->hole, (Hole){start, box}); return; }
    PUSH(w->mem, c->simple, start);
    if (area > least_) PUSH(w->mem, c->outer, (Hole){start, box});
}

// ---- a hole joined to what is round it by a bridge
typedef struct { size_t start, edge, to, ring, k; int top; double above; } Bridge;
static bool to_the_right(Clip *c, void *of, size_t e) {
    Cut *w = c->w;
    Bridge *b = of;
    D2 s = K(b->start).at, p = K(e).at, r = K(K(e).right).at;
    double x = NAN, eps = c->eps;
    if (fabs(p.c[1] - s.c[1]) <= eps) x = r.c[1] <= s.c[1] + eps || b->top == 1 ? NAN : p.c[0];
    else if (p.c[1] < s.c[1] - eps) {
        if (r.c[1] > s.c[1] + eps) x = p.c[0] + (s.c[1] - p.c[1]) * (r.c[0] - p.c[0]) / (r.c[1] - p.c[1]);
        else x = r.c[1] < s.c[1] - eps || b->top == -1 ? NAN : r.c[0];
    }
    if (!isfinite(x) || !inside(c, b->start, e, true)) return true;
    if (b->to == SIZE_MAX || cut_turn((D2){{x, s.c[1]}}, K(b->to).at, K(K(b->to).right).at, eps) == 1 || (K(b->to).at.c[1] < p.c[1] ? inside(c, e, b->to, false) : !inside(c, b->to, e, false))) {
        b->to = e;
        b->ring = b->k;
    }
    return true;
}
static bool closer(Clip *c, void *of, size_t v) {
    Cut *w = c->w;
    Bridge *b = of;
    D2 s = K(b->start).at, p = K(v).at, q = K(b->to).at;
    double in = b->above * cut_turn(s, p, q, c->eps);
    if (p.c[0] > s.c[0] - c->eps && p.c[1] * b->above > s.c[1] * b->above - c->eps && (in > 0. || (in == 0. && p.c[0] < q.c[0] && p.c[1] * b->above < q.c[1] * b->above))
        && inside(c, v, b->edge, true) && reflex(c, v)) {
        b->to = v;
        b->ring = b->k;
    }
    return true;
}
static void closest(Clip *c, Bridge *b) {
    Cut *w = c->w;
    D2 s = K(b->start).at;
    size_t right = K(b->edge).right;
    if (K(b->edge).at.c[0] < s.c[0]) b->to = right;
    else if (K(right).at.c[0] < s.c[0] || K(right).at.c[1] - s.c[1] > s.c[1] - K(b->edge).at.c[1]) b->to = b->edge;
    else b->to = right;
    if (fabs(K(b->to).at.c[1] - s.c[1]) <= c->eps) return;
    b->above = K(b->to).at.c[1] > s.c[1] ? 1. : -1.;
    double eps = fabs(c->eps), slack = 2. * eps + 1e-9 * (1. + fabs(s.c[0]) + fabs(s.c[1]));
    for (b->k = 0; b->k < c->outer.n; b->k++) {
        Flat r = c->outer.p[b->k].box;
        if (r.hi.c[0] < s.c[0] - slack || (b->above > 0. && r.hi.c[1] < s.c[1] - slack) || (b->above < 0. && r.lo.c[1] > s.c[1] + slack)) continue;
        D2 to = less2(K(b->to).at, s);
        double l = sqrt(dot2(to, to)), top = -INFINITY, far = l;
        for (int i = 0; i < 4; i++) {
            D2 v = less2((D2){{i & 1 ? r.hi.c[0] : r.lo.c[0], i & 2 ? r.hi.c[1] : r.lo.c[1]}}, s);
            top = most(top, b->above * side2(v, to));
            far = most(far, sqrt(dot2(v, v)));
        }
        if (l >= 1e-60 && far <= 1e60 && eps <= 1e60 && top < -(far * eps + 1e-9 * far * l)) continue;
        Bridge was = *b;
        if (!gone_round(c, c->outer.p[b->k].start, closer, b)) *b = was;
    }
}
static void bridged(Clip *c, Hole h) {
    Cut *w = c->w;
    size_t start = h.start;
    D2 s = K(start).at;
    Bridge b = {.start = start, .to = SIZE_MAX, .ring = SIZE_MAX, .top = s.c[1] >= h.box.hi.c[1] - c->eps ? 1 : s.c[1] <= h.box.lo.c[1] + c->eps ? -1 : 0};
    double slack = 2. * fabs(c->eps) + 1e-9 * (1. + fabs(s.c[1]));
    for (b.k = 0; b.k < c->outer.n; b.k++) {
        Flat r = c->outer.p[b.k].box;
        if (r.lo.c[1] > s.c[1] + slack || r.hi.c[1] < s.c[1] - slack) continue;
        Bridge was = b;
        if (!gone_round(c, c->outer.p[b.k].start, to_the_right, &b)) b = was;
    }
    if (b.to == SIZE_MAX) { PUSH(w->mem, c->simple, start); return; }
    b.edge = b.to;
    closest(c, &b);
    size_t new_ = c->k.n, new_to = new_ + 1;
    Knot x = K(start), y = K(b.to);
    PUSH(w->mem, c->k, x);
    PUSH(w->mem, c->k, y);
    K(K(start).right).left = new_;
    K(K(b.to).left).right = new_to;
    tied(c, start, b.to);
    tied(c, new_to, new_);
    straightened(c, start);
    straightened(c, new_);
    straightened(c, b.to);
    straightened(c, new_to);
    Flat *r = &G(c->outer, b.ring).box;
    flat_add(r, h.box.lo);
    flat_add(r, h.box.hi);
}

static void loop_clipped(Clip *c, size_t start) {
    Cut *w = c->w;
    if (!loop_of(c, start) || !c->round.n) return;
    size_t n = c->round.n;
    c->ear.n = 0;
    SIZED(w->mem, c->tree, n);
    SIZED(w->mem, c->room, n);
    SIZED(w->mem, c->knot, n);
    for (size_t i = 0; i < n; i++) { c->knot.p[i] = c->round.p[i]; c->tree.p[i] = (Spot2){K(c->round.p[i]).at, (int32_t)i}; }
    if (n > 8) halved(c->tree.p, c->room.p, n, 0);
    for (size_t i = 0; i < n; i++) weighed(c, c->knot.p[i]);
    size_t last = c->knot.p[n - 1];
    for (size_t left = n - 2; n > 2 && left; left--) {
        size_t v = last;
        while (c->ear.n) { Ear e = best(&c->ear); if (e.turn == K(e.knot).turn) { v = e.knot; break; } }
        ear_off(c, v);
        size_t l = K(v).left, r = K(v).right;
        weighed(c, l);
        weighed(c, r);
        last = r;
    }
}
typedef struct { Spots p; Sizes ends; } Loops;           // `ends`: where each ends
static void clipped(Clip *c, const Loops *of, double eps) {
    Cut *w = c->w;
    Mem *mem = w->mem;
    c->k.n = c->hole.n = c->outer.n = c->simple.n = c->out.n = 0;
    c->nth = 0;
    c->box = NO_FLAT;
    c->eps = eps;
    Sizes first = {0};
    size_t from = 0;
    for (size_t l = 0; l < of->ends.n; l++) {
        size_t to = of->ends.p[l], a = c->k.n;
        if (from == to) continue;
        for (size_t i = from; i < to; i++) {
            size_t v = c->k.n;
            PUSH(mem, c->k, (Knot){.of = of->p.p[i].of, .at = of->p.p[i].at, .left = SIZE_MAX, .right = SIZE_MAX});
            flat_add(&c->box, of->p.p[i].at);
            if (i > from) tied(c, v - 1, v);
        }
        tied(c, c->k.n - 1, a);
        PUSH(mem, first, a);
        from = to;
    }
    if (c->eps < 0.) c->eps = most(most(fabs(c->box.lo.c[0]), fabs(c->box.hi.c[0])), most(fabs(c->box.lo.c[1]), fabs(c->box.hi.c[1]))) * 1e-12;
    for (size_t i = 0, n = c->k.n; i < n; i++) straightened(c, i);
    for (size_t i = 0; i < first.n; i++) begun(c, first.p[i]);
    // The hole farthest to the right first.
    for (size_t i = 1; i < c->hole.n; i++) {
        Hole x = c->hole.p[i];
        size_t j = i;
        for (; j && K(c->hole.p[j - 1].start).at.c[0] < K(x.start).at.c[0]; j--) c->hole.p[j] = c->hole.p[j - 1];
        c->hole.p[j] = x;
    }
    for (size_t i = 0; i < c->hole.n; i++) bridged(c, c->hole.p[i]);
    for (size_t i = 0; i < c->simple.n; i++) loop_clipped(c, c->simple.p[i]);
}

// ---- faces of a body
/// The loops a face's edges make, from the lowest point on: at a point with more than one way on, the one that was first.
typedef struct { Keyeds e, spare; Ids next; } Sorter;
static void looped(Cut *w, const Halves *h, size_t from, size_t to, Sorter *s, Sizes *order, Sizes *ends) {
    Mem *mem = w->mem;
    size_t n = to - from;
    order->n = ends->n = 0;
    SIZED(mem, s->e, n);
    for (size_t i = 0; i < n; i++) s->e.p[i] = (Keyed){(uint32_t)h->p[from + i].from ^ 0x80000000u, (uint32_t)i};
    sort_keyed(mem, &s->e, &s->spare, 1);
    // `next`: of the edges from one point (they stand side by side) how many are used, kept at the first of them.
    SIZED(mem, s->next, n);
    memset(s->next.p, 0, n * sizeof *s->next.p);
#define FROM(i) (s->e.p[i].key)
    size_t low = 0, begun_ = 0, here = 0;
    for (size_t used = 0; ; ) {
        if (here == begun_) {
            if (order->n) PUSH(mem, *ends, order->n);
            if (used >= n) break;
            for (; low < n; low++) {
                size_t g = low;
                while (g && FROM(g - 1) == FROM(low)) g--;
                if (low == g + s->next.p[g]) break;
            }
            if (low >= n) break;
            begun_ = here = s->e.p[low].v;
        }
        PUSH(mem, *order, from + here);
        uint64_t key = (uint32_t)h->p[from + here].to ^ 0x80000000u;
        size_t a = 0, b = n;
        while (a < b) { size_t m = (a + b) / 2; if (FROM(m) < key) a = m + 1; else b = m; }
        if (a == n || FROM(a) != key || a + s->next.p[a] >= n || FROM(a + s->next.p[a]) != key) cut_fell(w);
        here = s->e.p[a + s->next.p[a]++].v;
        used++;
    }
#undef FROM
}

/// The triangles of a face over its edges, each edge told the one that runs the other way: across a triangle, or `side` of the face's
/// own. As the Rust pairs them: of those that fit, the last not yet paired.
typedef struct { uint64_t key; uint32_t before; int32_t e; } Open;          // `e`: of the new ones, or -2 - which of the face's own
LIST(Open, Opens);
typedef struct { Opens all; Ids head; size_t wide; } Pairing;
/// The last edge open that fits `back`, taken out; or this one stays open.
static bool fits(Cut *w, Pairing *o, uint64_t back, uint64_t key, int32_t e, int32_t *other) {
    uint32_t *p = &G(o->head, stirred(back) & (o->wide - 1));
    while (*p != UINT32_MAX && G(o->all, *p).key != back) p = &o->all.p[*p].before;
    if (*p != UINT32_MAX) {
        *other = o->all.p[*p].e;
        *p = o->all.p[*p].before;
        return true;
    }
    uint32_t *home = &G(o->head, stirred(key) & (o->wide - 1));
    PUSH(w->mem, o->all, (Open){key, *home, e});
    *home = (uint32_t)o->all.n - 1;
    return false;
}
static void face_pairs(Cut *w, Pairing *o, const Tri *tri, size_t n, const Loops *of, Halves *out, Ints *side, size_t first_out, const Halves *h) {
    size_t from = 0;
    for (o->wide = 4; o->wide < (of->p.n + n * 3) * 2;) o->wide *= 2;
    SIZED(w->mem, o->head, o->wide);
    FILL(o->head, UINT32_MAX);
    o->all.n = 0;
    int32_t e, base = (int32_t)first_out - (int32_t)of->p.n;
    for (size_t l = 0; l < of->ends.n; from = of->ends.p[l++]) for (size_t i = from; i < of->ends.p[l]; i++) {
        uint64_t a = (uint32_t)of->p.p[i].of, b = (uint32_t)of->p.p[i + 1 < of->ends.p[l] ? i + 1 : from].of;
        if (!fits(w, o, a << 32 | b, b << 32 | a, -2 - (int32_t)i, &e)) continue;
        // Two sides of the face itself, there and back: the Rust tells each a place counted from before the triangles.
        G(*side, a) = base - (e + 2);
        G(*side, of->p.p[-(e + 2)].of) = base + (int32_t)i;
    }
    for (size_t t = 0; t < n * 3; t++) {
        uint64_t a = tri[t / 3].v[t % 3], b = tri[t / 3].v[(t + 1) % 3];
        int32_t me = (int32_t)(first_out + t);
        G(*out, me) = (Half){G(*h, a).from, G(*h, b).from, -1};
        if (!fits(w, o, b << 32 | a, a << 32 | b, me, &e)) continue;
        if (e < -1) G(*side, of->p.p[-(e + 2)].of) = me;
        else { out->p[me].pair = e; G(*out, e).pair = me; }
    }
}
static void few_pairs(Cut *w, const Tri *tri, size_t n, Halves *out, Ints *side, size_t first_out, const Halves *h) {
    for (size_t e = 0; e < n * 3; e++) G(*out, first_out + e) = (Half){G(*h, tri[e / 3].v[e % 3]).from, G(*h, tri[e / 3].v[(e + 1) % 3]).from, -1};
    for (size_t e = 0; e < n * 3; e++) {
        uint32_t a = tri[e / 3].v[e % 3], b = tri[e / 3].v[(e + 1) % 3];
        size_t o = 0;
        while (o < n * 3 && !(tri[o / 3].v[o % 3] == b && tri[o / 3].v[(o + 1) % 3] == a)) o++;
        if (o < n * 3) out->p[first_out + e].pair = (int32_t)(first_out + o);
        else G(*side, a) = (int32_t)(first_out + e);
    }
}

/// Each triangle beginning with its lowest point, and pairs told anew by it.
static void begun_low(Cut *w, Solid3 *s) {
    size_t n = tris_of(s);
    for (size_t f = 0; f < n; f++) {
        Half *h = &s->half.p[f * 3], x[3] = {h[0], h[1], h[2]};
        if (x[0].from < 0) continue;
        int low = 0;
        for (int i = 1; i < 3; i++) if (x[i].from < x[low].from) low = i;
        for (int i = 0; i < 3; i++) h[i] = x[(low + i) % 3];
    }
    for (size_t e = 0; e < n * 3; e++) {
        Half h = s->half.p[e];
        if (h.from < 0) { e = e / 3 * 3 + 2; continue; }
        if (h.pair < 0) continue;
        int32_t f = h.pair / 3, at = -1;
        for (int32_t j = 0; j < 3; j++) if (h.from == G(s->half, f * 3 + j).to) at = j;
        s->half.p[e].pair = f * 3 + at;
    }
}
void cut_faces(Cut *w, Solid3 *s, const Ints *ends, const Whences *whence) {
    Mem *mem = w->mem;
    Halves face = s->half, out = {0};
    size_t n = ends->n - 1;
    Ints side = {0};
    D3s flat = {0};
    Whences of = {0};
    SIZED(mem, side, face.n);
    FILL(side, -1);
    Sorter sorter = {0};
    Sizes order = {0};
    Loops loops = {0};
    Clip c = {.w = w};
    Pairing pairing = {0};
    // The triangles first, all in one list, since how many a face gives is not known before.
    for (size_t f = 0; f < n; f++) {
        size_t a = (size_t)ends->p[f], b = (size_t)ends->p[f + 1], sides = b - a, many = 0;
        if (!sides) continue;
        if (sides < 3 || b > face.n) cut_fell(w);
        const Tri *tri = NULL;
        Tri few[2];
        size_t at = out.n;
        D3 up = G(s->flat, f);
        if (sides == 3) {
            uint32_t e = (uint32_t)a;
            few[0] = face.p[a].to == face.p[a + 2].from ? (Tri){{e, e + 2, e + 1}} : (Tri){{e, e + 1, e + 2}};
            tri = few;
            many = 1;
        } else {
            Seen2 view = cut_view(up);
            looped(w, &face, a, b, &sorter, &order, &loops.ends);
            if (sides == 4) {
                if (loops.ends.p[0] < 4) cut_fell(w);
                uint32_t q[4];
                D3 p[4];
                D2 v[4];
                for (int i = 0; i < 4; i++) { q[i] = (uint32_t)order.p[i]; p[i] = G(s->at, face.p[q[i]].from); v[i] = seen(&view, p[i]); }
#define LEFT(x, y, z) (cut_turn(v[x], v[y], v[z], s->eps) >= 0)
                D3 d0 = dsub(p[0], p[2]), d1 = dsub(p[1], p[3]);
                bool other = !(LEFT(0, 1, 2) && LEFT(0, 2, 3)) || (LEFT(1, 2, 3) && LEFT(0, 1, 3) && dsize2(d0) > dsize2(d1));
#undef LEFT
                few[0] = other ? (Tri){{q[1], q[2], q[3]}} : (Tri){{q[0], q[1], q[2]}};
                few[1] = other ? (Tri){{q[0], q[1], q[3]}} : (Tri){{q[0], q[2], q[3]}};
                tri = few;
                many = 2;
            } else {
                SIZED(mem, loops.p, order.n);
                for (size_t i = 0; i < order.n; i++) loops.p.p[i] = (Spot2){seen(&view, G(s->at, face.p[order.p[i]].from)), (int32_t)order.p[i]};
                clipped(&c, &loops, s->eps);
                tri = c.out.p;
                many = c.out.n;
            }
        }
        if (at + many * 3 > INT32_MAX) cut_fell(w);
        for (size_t t = 0; t < many; t++) {
            PUSH(mem, flat, up);
            PUSH(mem, of, G(*whence, a));
            for (int i = 0; i < 3; i++) PUSH(mem, out, (Half){-1, -1, -1});
        }
        if (sides <= 4) few_pairs(w, tri, many, &out, &side, at, &face);
        else face_pairs(w, &pairing, tri, many, &loops, &out, &side, at, &face);
    }
    for (size_t e = 0; e < face.n; e++) if (side.p[e] >= 0 && face.p[e].pair >= 0) G(out, side.p[e]).pair = G(side, face.p[e].pair);
    s->half = out;
    s->flat = flat;
    s->whence = of;
    begun_low(w, s);
}
