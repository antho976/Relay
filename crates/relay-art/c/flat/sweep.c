// The sweep: a level line goes up over all edges at once, from one height where something happens to the next, and draws the rings of what
// comes out on its way (clipper2-rust's engine.rs, engine_reuse.rs and engine_sel.rs, without lines that are not closed).
#include "flat/in.h"

#define RIGHT(i) OF(c->right, i)

_Noreturn void flat_fell(Clip *c) { longjmp(c->fell, 1); }

// ---- order
static inline bool before(const Rank *a, const Rank *b) { return a->a != b->a ? a->a < b->a : a->b < b->b; }
void flat_sort(Clip *c, Ranks *of) {
    size_t n = of->n, run = 16;
    bool sorted = true;
    for (size_t i = 1; i < n && sorted; i++) sorted = !before(&of->p[i], &of->p[i - 1]);
    if (sorted) return;
    for (size_t from = 0; from < n; from += run) for (size_t i = from + 1; i < n && i < from + run; i++) {
        Rank x = of->p[i];
        size_t k = i;
        while (k > from && before(&x, &of->p[k - 1])) { of->p[k] = of->p[k - 1]; k--; }
        of->p[k] = x;
    }
    if (n <= run) return;
    SIZED(c->mem, c->rank2, n);
    Rank *from = of->p, *to = c->rank2.p;
    for (; run < n; run *= 2) {
        for (size_t lo = 0; lo < n; lo += 2 * run) {
            size_t mid = lo + run < n ? lo + run : n, hi = lo + 2 * run < n ? lo + 2 * run : n, a = lo, b = mid;
            for (size_t k = lo; k < hi; k++) to[k] = b == hi || (a < mid && !before(&from[b], &from[a])) ? from[a++] : from[b++];
        }
        Rank *t = from; from = to; to = t;
    }
    if (from != of->p) copy(of->p, from, n * sizeof *from);
}

// ---- what goes in
static void lowest(Clip *c, uint32_t v, bool cut) {
    if (V(v).is & LOW) return;
    V(v).is |= LOW;
    PUSH(c->mem, c->low, (Low){v, cut});
}
void flat_put(Clip *c, const Loops *of, bool cut) {
    for (size_t r = 0; r < of->end.n; r++) {
        size_t from = ring_from(of, r), to = AT(of->end, r);
        const Pt *p = SPAN(of->at, from, to - from);
        size_t v0 = c->corner.n;
        if (v0 + (to - from) >= NONE) give_up("an outline of more points than can be numbered");
        for (size_t i = 0; i < to - from; i++) {
            size_t n = c->corner.n;
            if (n > v0 && same(c->corner.p[n - 1].at, p[i])) continue;
            PUSH(c->mem, c->corner, (Corner){p[i], (uint32_t)n + 1, (uint32_t)n - 1, 0});
        }
        size_t n = c->corner.n - v0;
        if (n < 2) { c->corner.n = v0; continue; }
        Corner *v = c->corner.p + v0;
        size_t last = n - 1;
        if (same(v[last].at, v[0].at)) last--;
        v[last].next = (uint32_t)v0;
        v[0].prev = (uint32_t)(v0 + last);
        if (n < 3) continue;
        size_t k = last;
        while (k && v[k].at.y == v[0].at.y) k--;
        if (!k) continue;                                             // wholly level
        bool up = v[k].at.y > v[0].at.y, up0 = up;
        for (size_t i = 1; i <= last; i++) {
            int64_t was = v[i - 1].at.y, y = v[i].at.y;
            if (y > was && up) { v[i - 1].is |= TOP; up = false; }
            else if (y < was && !up) { up = true; lowest(c, (uint32_t)(v0 + i - 1), cut); }
        }
        if (up == up0) continue;
        if (up0) lowest(c, (uint32_t)(v0 + last), cut);
        else v[last].is |= TOP;
    }
}

// ---- heights still to come
static void height(Clip *c, int64_t y) {
    if (c->has_last && c->last_y == y) return;
    c->has_last = true;
    c->last_y = y;
    size_t i = c->ys.n;
    PUSH(c->mem, c->ys, y);
    int64_t *p = c->ys.p;
    for (; i && p[(i - 1) / 2] < y; i = (i - 1) / 2) p[i] = p[(i - 1) / 2];
    p[i] = y;
}
static void height_gone(Clip *c) {
    int64_t *p = c->ys.p, x = p[--c->ys.n];
    size_t n = c->ys.n, i = 0;
    for (size_t k; (k = 2 * i + 1) < n; i = k) {
        if (k + 1 < n && p[k + 1] > p[k]) k++;
        if (p[k] <= x) break;
        p[i] = p[k];
    }
    if (n) p[i] = x;
}
static bool next_height(Clip *c, int64_t *y) {
    bool low = c->low_at < c->low.n;
    if (!low && !c->ys.n) return false;
    if (low) *y = V(c->low.p[c->low_at].at).at.y;
    if (c->ys.n && (!low || c->ys.p[0] > *y)) *y = c->ys.p[0];
    while (c->ys.n && c->ys.p[0] == *y) height_gone(c);
    if (c->has_last && c->last_y == *y) c->has_last = false;
    return true;
}

// ---- edges
static inline bool is_level(const Act *a) { return a->top.y == a->bot.y; }
static inline double slant(Pt a, Pt b) {
    double dy = off(b.y, a.y);
    return dy != 0. ? off(b.x, a.x) / dy : b.x > a.x ? -DBL_MAX : DBL_MAX;
}
static int64_t x_at(const Act *a, int64_t y) {
    if (y == a->top.y || a->top.x == a->bot.x) return a->top.x;
    if (y == a->bot.y) return a->bot.x;
    return plus_held(a->bot.x, near_even(a->dx * off(y, a->bot.y)));
}
static inline bool ends_there(Clip *c, uint32_t e) { return V(A(e).end).is & TOP; }
static inline uint32_t after(Clip *c, uint32_t e) { const Act *a = &A(e); return a->way > 0 ? V(a->end).next : V(a->end).prev; }
static uint32_t two_back(Clip *c, const Act *a) { return a->way > 0 ? V(V(a->end).prev).prev : V(V(a->end).next).next; }
static uint32_t new_edge(Clip *c) {
    if (c->spare.n) {
        uint32_t e = c->spare.p[--c->spare.n];
        RIGHT(e) = NONE;
        return e;
    }
    uint32_t e = (uint32_t)c->act.n;
    PUSH(c->mem, c->act, (Act){0});
    PUSH(c->mem, c->right, NONE);
    return e;
}
static bool on_front(Clip *c, uint32_t e) { uint32_t r = A(e).ring; return r != NONE && R(r).front == e; }
static uint32_t drawing_left(Clip *c, uint32_t e) {
    uint32_t p = A(e).left;
    while (p != NONE && A(p).ring == NONE) p = A(p).left;
    return p;
}

// ---- rings
uint32_t flat_ring(Clip *c) {
    uint32_t r = (uint32_t)c->ring.n;
    if (c->ring.n >= NONE) give_up("more rings than can be numbered");
    PUSH(c->mem, c->ring, (Ring){.owner = NONE, .front = NONE, .back = NONE, .pts = NONE, .asked = NONE, .node = NONE});
    return r;
}
static uint32_t put_out(Clip *c, Out o) {
    if (c->out.n >= NONE) give_up("more points than can be numbered");
    PUSH(c->mem, c->out, o);
    return (uint32_t)(c->out.n - 1);
}
uint32_t flat_point(Clip *c, Pt at, uint32_t ring) { uint32_t n = (uint32_t)c->out.n; return put_out(c, (Out){at, n, n, ring, false}); }
uint32_t flat_real(Clip *c, uint32_t r) {
    while (r != NONE && R(r).pts == NONE) r = R(r).owner;
    return r;
}
static void owned(Clip *c, uint32_t r, uint32_t by) {
    uint32_t was = R(by).owner, real = was == NONE ? NONE : flat_real(c, was);
    if (real != was) { R(by).owner = real; R(by).sweep_ring = false; }
    for (uint32_t t = by; t != NONE; t = R(t).owner) if (t == r) {
        R(by).owner = R(r).owner;
        R(by).sweep_ring = false;
        break;
    }
    R(r).owner = by;
}
static uint32_t drawn_to(Clip *c, uint32_t e, Pt at) {
    uint32_t r = A(e).ring, front = R(r).pts, back = O(front).next;
    bool to_front = R(r).front == e;
    if (to_front) { if (same(at, O(front).at)) return front; }
    else if (same(at, O(back).at)) return back;
    uint32_t n = put_out(c, (Out){at, back, front, r, false});
    O(back).prev = n;
    O(front).next = n;
    if (to_front) R(r).pts = n;
    return n;
}
static void ring_begun(Clip *c, uint32_t a, uint32_t b, Pt at, bool new) {
    uint32_t r = flat_ring(c), left = drawing_left(c, a);
    A(a).ring = r;
    A(b).ring = r;
    bool turned = !new;
    if (left != NONE) {
        if (c->tree) owned(c, r, A(left).ring);
        turned = on_front(c, left) == new;
    }
    R(r).front = turned ? b : a;
    R(r).back = turned ? a : b;
    uint32_t p = flat_point(c, at, r);
    R(r).pts = p;
}
static void unjoin(Clip *c, uint32_t e, Pt at) {
    bool right = A(e).joined == ON_RIGHT;
    A(e).joined = ALONE;
    uint32_t other = right ? RIGHT(e) : A(e).left;
    A(other).joined = ALONE;
    if (right) ring_begun(c, e, other, at, true);
    else ring_begun(c, other, e, at, true);
}
static void rings_one(Clip *c, uint32_t a, uint32_t b) {              // join_outrec_paths
    uint32_t p = A(a).ring, q = A(b).ring;
    uint32_t p_from = R(p).pts, q_from = R(q).pts, p_to = O(p_from).next, q_to = O(q_from).next;
    O(q_to).prev = p_from;
    O(p_from).next = q_to;
    O(q_from).next = p_to;
    O(p_to).prev = q_from;
    if (R(p).front == a) {
        R(p).pts = q_from;
        uint32_t e = R(p).front = R(q).front;
        if (e != NONE) A(e).ring = p;
    } else {
        uint32_t e = R(p).back = R(q).back;
        if (e != NONE) A(e).ring = p;
    }
    R(q).front = R(q).back = R(q).pts = NONE;
    owned(c, q, p);
    R(q).joined = true;
    A(a).ring = A(b).ring = NONE;
}
static void ring_ended(Clip *c, uint32_t a, uint32_t b, Pt at) {      // add_local_max_poly
    if (A(a).joined) unjoin(c, a, at);
    if (A(b).joined) unjoin(c, b, at);
    if (on_front(c, a) == on_front(c, b)) { c->broken = true; return; }
    uint32_t p = drawn_to(c, a, at), r = A(a).ring, q = A(b).ring;
    if (r != q) {
        if (r == NONE || q == NONE) flat_fell(c);
        if (r < q) rings_one(c, a, b);
        else rings_one(c, b, a);
        return;
    }
    R(r).pts = p;
    if (c->tree) {
        uint32_t left = drawing_left(c, a);
        R(r).sweep_ring = true;
        R(r).sweep_outer = R(r).front == a;
        if (left == NONE) R(r).owner = NONE;
        else owned(c, r, A(left).ring);
    }
    uint32_t f = R(r).front, k = R(r).back;
    if (f != NONE) A(f).ring = NONE;
    if (k != NONE) A(k).ring = NONE;
    R(r).front = R(r).back = NONE;
    uint32_t o = R(r).owner;
    if (o != NONE && R(o).front == NONE) R(r).owner = flat_real(c, o);
}
static void rings_changed(Clip *c, uint32_t a, uint32_t b) {
    uint32_t p = A(a).ring, q = A(b).ring;
    if (p == q) {
        if (p == NONE) return;
        uint32_t f = R(p).front;
        R(p).front = R(p).back;
        R(p).back = f;
        return;
    }
    if (p != NONE) { if (R(p).front == a) R(p).front = b; else R(p).back = b; }
    if (q != NONE) { if (R(q).front == b) R(q).front = a; else R(q).back = a; }
    A(a).ring = q;
    A(b).ring = p;
}

// ---- the line's order
static void taken_out(Clip *c, uint32_t e) {
    uint32_t left = A(e).left, right = RIGHT(e);
    if (left == NONE && right == NONE && c->first != e) return;
    if (left != NONE) RIGHT(left) = right;
    else c->first = right;
    if (right != NONE) A(right).left = left;
    A(e).left = NONE;
    RIGHT(e) = NONE;
    PUSH(c->mem, c->spare, e);
}
static void swapped(Clip *c, uint32_t a, uint32_t b) {                // a is just left of b
    uint32_t right = RIGHT(b), left = A(a).left;
    if (right != NONE) A(right).left = a;
    if (left != NONE) RIGHT(left) = b;
    A(b).left = left;
    RIGHT(b) = a;
    A(a).left = b;
    RIGHT(a) = right;
    if (left == NONE) c->first = b;
}
/// Whether `n`, new, goes to the right of `r`, which is there.
static bool goes_right(Clip *c, uint32_t there, uint32_t new) {
    const Act *r = &A(there), *n = &A(new);
    if (n->x != r->x) return n->x > r->x;
    Pt r_end = V(r->end).at, n_end = V(n->end).at;
    int k = bend(r_end, n->bot, n_end);
    if (k) return k < 0;
    if (!(V(r->end).is & TOP) && r_end.y > n_end.y) return bend(n->bot, r_end, V(after(c, there)).at) <= 0;
    if (!(V(n->end).is & TOP) && n_end.y > r_end.y) return bend(n->bot, n_end, V(after(c, new)).at) >= 0;
    if (r->bot.y != n->bot.y || V(OF(c->low, r->low).at).at.y != n->bot.y) return n->is_left;
    if (r->is_left != n->is_left) return n->is_left;
    Pt r_was = V(two_back(c, r)).at;
    if (in_line(r_was, r->bot, r_end)) return true;
    return (bend(r_was, n->bot, V(two_back(c, n)).at) > 0) == n->is_left;
}
static void put_left(Clip *c, uint32_t e, uint32_t finger) {
    uint32_t first = c->first;
    if (first == NONE) { A(e).left = NONE; RIGHT(e) = NONE; c->first = e; return; }
    if (!goes_right(c, first, e)) {
        A(e).left = NONE;
        RIGHT(e) = first;
        A(first).left = e;
        c->first = e;
        return;
    }
    int64_t x = A(e).x;
    uint32_t at = first;
    if (finger != NONE && A(finger).x < x && (A(finger).left == NONE || A(A(finger).left).x < x)) at = finger;
    for (uint32_t n; (n = RIGHT(at)) != NONE && goes_right(c, n, e);) at = n;
    if (A(at).joined == ON_RIGHT) {
        at = RIGHT(at);
        if (at == NONE) return;
    }
    uint32_t n = RIGHT(at);
    RIGHT(e) = n;
    if (n != NONE) A(n).left = e;
    A(e).left = at;
    RIGHT(at) = e;
}

// ---- two edges that lie on each other from here on draw one ring between them
static void join_sides(Clip *c, uint32_t e, bool to_left, Pt at, bool by_place) {
    uint32_t o = to_left ? A(e).left : RIGHT(e);
    if (o == NONE) return;
    const Act *p = &A(e), *q = &A(o);
    if (p->ring == NONE || q->ring == NONE || is_level(p) || is_level(q)) return;
    if ((at.y < plus64(p->top.y, 2) || at.y < plus64(q->top.y, 2)) && (p->bot.y > at.y || q->bot.y > at.y)) return;
    if (by_place) { if (far_from_line(at, q->bot, q->top) > (to_left ? 0.25 : 0.35)) return; }
    else if (p->x != q->x) return;
    if (!in_line(p->top, at, q->top)) return;
    if (same(at, p->bot) && !in_line(q->bot, at, q->top)) return;
    uint32_t l = to_left ? o : e, r = to_left ? e : o, mine = p->ring, its = q->ring;
    if (mine != its && on_front(c, l)) drawn_to(c, e, at);
    if (mine == its) ring_ended(c, l, r, at);
    else if (mine < its) rings_one(c, e, o);
    else rings_one(c, o, e);
    A(l).joined = ON_RIGHT;
    A(r).joined = ON_LEFT;
}

// ---- two edges cross
static void crossed(Clip *c, uint32_t e1, uint32_t e2, Pt at) {
    if (A(e1).joined) unjoin(c, e1, at);
    if (A(e2).joined) unjoin(c, e2, at);
    Act *a = &A(e1), *b = &A(e2);
    bool alike = a->cut == b->cut, on1 = a->ring != NONE, on2 = b->ring != NONE;
    if (alike) {
        int32_t was = a->own;
        a->own = was + b->way == 0 ? -was : was + b->way;
        b->own = b->own - a->way == 0 ? -b->own : b->own - a->way;
    } else {
        a->other += b->way;
        b->other -= a->way;
    }
    bool near1 = a->own == 0 || a->own == 1, near2 = b->own == 0 || b->own == 1;
    if ((!on1 && !near1) || (!on2 && !near2)) return;
    if (on1 && on2) {
        if (!near1 || !near2 || !alike) ring_ended(c, e1, e2, at);
        else if (on_front(c, e1) || a->ring == b->ring) {
            ring_ended(c, e1, e2, at);
            ring_begun(c, e1, e2, at, false);
        } else {
            drawn_to(c, e1, at);
            drawn_to(c, e2, at);
            rings_changed(c, e1, e2);
        }
    } else if (on1) {
        drawn_to(c, e1, at);
        rings_changed(c, e1, e2);
    } else if (on2) {
        drawn_to(c, e2, at);
        rings_changed(c, e1, e2);
    } else if (!alike) ring_begun(c, e1, e2, at, false);
    else if (a->own == 1 && b->own == 1) {
        bool in = c->minus && a->cut;
        if (in ? a->other > 0 && b->other > 0 : a->other <= 0 && b->other <= 0) ring_begun(c, e1, e2, at, false);
    }
}

// ---- an edge goes over into the next of its bound
static void trimmed(Clip *c, uint32_t e) {
    bool was = false;
    for (;;) {
        Pt p = V(after(c, e)).at;
        Act *a = &A(e);
        if (p.y != a->top.y) break;
        if (c->keeps && (p.x < a->top.x) != (a->bot.x < a->top.x)) break;
        a->end = after(c, e);
        a->top = p;
        was = true;
        if (ends_there(c, e)) break;
    }
    if (was) A(e).dx = slant(A(e).bot, A(e).top);
}
static void onward(Clip *c, uint32_t e) {
    uint32_t v = after(c, e);
    Act *a = &A(e);
    a->bot = a->top;
    a->end = v;
    a->top = V(v).at;
    a->x = a->bot.x;
    a->dx = slant(a->bot, a->top);
    Pt bot = a->bot, top = a->top;
    if (a->joined) unjoin(c, e, bot);
    if (top.y == bot.y) { trimmed(c, e); return; }
    height(c, top.y);
    for (uint32_t o; (o = A(e).left) != NONE;) {
        if (!same(A(o).bot, bot) || is_level(&A(o)) || bend(A(o).top, bot, top) <= 0) break;
        crossed(c, o, e, bot);
        swapped(c, o, e);
    }
    for (uint32_t o; (o = RIGHT(e)) != NONE;) {
        if (!same(A(o).bot, bot) || is_level(&A(o)) || bend(A(o).top, bot, top) >= 0) break;
        crossed(c, e, o, bot);
        swapped(c, e, o);
    }
    join_sides(c, e, true, bot, false);
    join_sides(c, e, false, bot, true);
}

// ---- bounds that begin at this height
static void counted(Clip *c, uint32_t e) {
    Act *a = &A(e);
    uint32_t o = a->left;
    while (o != NONE && A(o).cut != a->cut) o = A(o).left;
    if (o != NONE) {
        const Act *b = &A(o);
        int32_t n = b->own, d = b->way;
        a->own = (n > 0) != (d > 0) && (n == 1 || n == -1) ? a->way : d != a->way ? n : n + a->way;
        a->other = b->other;
        o = RIGHT(o);
    } else {
        a->own = a->way;
        o = c->first;
    }
    for (; o != e && o != NONE; o = RIGHT(o)) if (A(o).cut != a->cut) a->other += A(o).way;
}
static uint32_t bound(Clip *c, uint32_t low, int32_t way) {
    uint32_t e = new_edge(c);
    Low l = OF(c->low, low);
    Pt at = V(l.at).at;
    uint32_t end = way > 0 ? V(l.at).next : V(l.at).prev;
    Pt top = V(end).at;
    A(e) = (Act){.x = at.x, .dx = slant(at, top), .bot = at, .top = top, .at_top = NONE, .left = NONE, .ring = NONE, .end = end, .low = low, .way = way, .cut = l.cut};
    return e;
}
static void begun(Clip *c, int64_t y) {
    uint32_t finger = NONE;
    while (c->low_at < c->low.n && V(c->low.p[c->low_at].at).at.y == y) {
        uint32_t low = (uint32_t)c->low_at++, l = bound(c, low, -1), r = bound(c, low, 1);
        const Act *a = &A(l), *b = &A(r);
        if (is_level(a) ? a->dx == -DBL_MAX : is_level(b) ? b->dx == DBL_MAX : a->dx < b->dx) { uint32_t t = l; l = r; r = t; }
        A(l).is_left = true;
        put_left(c, l, finger);
        finger = l;
        counted(c, l);
        int32_t own = A(l).own, other = A(l).other;
        bool gives = own == 1 && (c->minus && A(l).cut ? other > 0 : other <= 0);
        A(r).own = own;
        A(r).other = other;
        uint32_t n = RIGHT(l);
        RIGHT(r) = n;
        if (n != NONE) A(n).left = r;
        A(r).left = l;
        RIGHT(l) = r;
        Pt bot = A(l).bot;
        if (gives) {
            ring_begun(c, l, r, bot, true);
            if (!is_level(&A(l))) join_sides(c, l, true, bot, false);
        }
        for (uint32_t o; (o = RIGHT(r)) != NONE && goes_right(c, o, r);) {
            crossed(c, r, o, bot);
            swapped(c, r, o);
        }
        if (is_level(&A(r))) PUSH(c->mem, c->level, r);
        else {
            join_sides(c, r, false, bot, false);
            height(c, A(r).top.y);
        }
        if (is_level(&A(l))) PUSH(c->mem, c->level, l);
        else height(c, A(l).top.y);
    }
}

// ---- level edges
static void on_level(Clip *c, uint32_t op) { PUSH(c->mem, c->seg, (Level){op, NONE, true}); }
static bool heading(Clip *c, uint32_t e, uint32_t end, int64_t *lo, int64_t *hi) {
    const Act *a = &A(e);
    if (a->bot.x == a->top.x) {
        *lo = *hi = a->x;
        for (uint32_t o = RIGHT(e); o != NONE; o = RIGHT(o)) if (A(o).end == end) return true;
        return false;
    }
    bool right = a->x < a->top.x;
    *lo = right ? a->x : a->top.x;
    *hi = right ? a->top.x : a->x;
    return right;
}
static void levelled(Clip *c, uint32_t h) {
    int64_t y = A(h).bot.y, lo, hi;
    uint32_t end = A(h).end;
    for (uint32_t v; V(v = A(h).way > 0 ? V(end).next : V(end).prev).at.y == V(end).at.y;) end = v;
    if (!(V(end).is & TOP)) end = NONE;
    bool right = heading(c, h, end, &lo, &hi);
    if (A(h).ring != NONE) { uint32_t p = drawn_to(c, h, (Pt){A(h).x, y}); on_level(c, p); }
    for (;;) {
        for (uint32_t e; (e = right ? RIGHT(h) : A(h).left) != NONE;) {
            if (A(e).end == end) {
                if (A(h).ring != NONE && A(e).joined) unjoin(c, e, A(e).top);
                if (A(h).ring != NONE) {
                    while (A(h).end != end) {
                        drawn_to(c, h, A(h).top);
                        onward(c, h);
                    }
                    if (right) ring_ended(c, h, e, A(h).top);
                    else ring_ended(c, e, h, A(h).top);
                }
                taken_out(c, e);
                taken_out(c, h);
                return;
            }
            int64_t x = A(e).x;
            if (A(h).end != end) {
                if (right ? x > hi : x < lo) break;
                if (x == A(h).top.x && !is_level(&A(e))) {
                    Pt n = V(after(c, h)).at;
                    int64_t there = x_at(&A(e), n.y);
                    if (right ? there >= n.x : there <= n.x) break;
                }
            }
            Pt at = {x, y};
            if (right) { crossed(c, h, e, at); swapped(c, h, e); }
            else { crossed(c, e, h, at); swapped(c, e, h); }
            join_sides(c, e, right, at, false);
            A(h).x = A(e).x;
            uint32_t r = A(h).ring;
            if (r != NONE && R(r).pts != NONE) on_level(c, R(r).front == h ? R(r).pts : O(R(r).pts).next);
        }
        if (V(after(c, h)).at.y != A(h).top.y) break;
        if (A(h).ring != NONE) drawn_to(c, h, A(h).top);
        onward(c, h);
        right = heading(c, h, end, &lo, &hi);
    }
    if (A(h).ring != NONE) { uint32_t p = drawn_to(c, h, A(h).top); on_level(c, p); }
    onward(c, h);
}
static void all_level(Clip *c) { while (c->level.n) levelled(c, c->level.p[--c->level.n]); }

/// Level stretches of rings at one height that lie on each other: where rings are to be joined, or one split.
static void stretches(Clip *c) {
    size_t good = 0;
    for (size_t i = 0; i < c->seg.n; i++) {
        uint32_t op = c->seg.p[i].l, r = flat_real(c, O(op).ring), p = op, n = op;
        c->seg.p[i].r = NONE;
        if (r == NONE) continue;
        int64_t y = O(op).at.y;
        if (R(r).front != NONE) {
            uint32_t a = R(r).pts, z = O(a).next;
            while (p != z && O(O(p).prev).at.y == y) p = O(p).prev;
            while (n != a && O(O(n).next).at.y == y) n = O(n).next;
        } else {
            while (O(p).prev != n && O(O(p).prev).at.y == y) p = O(p).prev;
            while (O(n).next != p && O(O(n).next).at.y == y) n = O(n).next;
        }
        if (O(p).at.x == O(n).at.x) continue;
        bool ltr = O(p).at.x < O(n).at.x;
        uint32_t l = ltr ? p : n;
        if (O(l).horz) { c->seg.p[i] = (Level){l, NONE, ltr}; continue; }
        c->seg.p[i] = (Level){l, ltr ? n : p, ltr};
        O(l).horz = true;
        good++;
    }
    if (good < 2) return;
    c->rank.n = 0;
    for (size_t i = 0; i < c->seg.n; i++) if (c->seg.p[i].r != NONE) PUSH(c->mem, c->rank, (Rank){O(c->seg.p[i].l).at.x, 0, (uint32_t)i});
    flat_sort(c, &c->rank);
    c->seg2.n = 0;
    for (size_t i = 0; i < c->rank.n; i++) PUSH(c->mem, c->seg2, AT(c->seg, c->rank.p[i].v));
    for (size_t i = 0; i < c->seg2.n; i++) for (size_t j = i + 1; j < c->seg2.n; j++) {
        Level *a = &c->seg2.p[i], *b = &c->seg2.p[j];
        int64_t from = O(b->l).at.x;
        if (from >= O(a->r).at.x || a->ltr == b->ltr || O(b->r).at.x <= O(a->l).at.x) continue;
        int64_t y = O(a->l).at.y;
        uint32_t p = a->l, q = b->l, k;
        if (a->ltr) {
            while (k = O(p).next, O(k).at.y == y && O(k).at.x <= from) p = k;
            while (k = O(q).prev, O(k).at.y == y && O(k).at.x <= O(p).at.x) q = k;
        } else {
            while (k = O(p).prev, O(k).at.y == y && O(k).at.x <= from) p = k;
            while (k = O(q).next, O(k).at.y == y && O(k).at.x <= O(p).at.x) q = k;
        }
        a->l = p;
        b->l = q;
        uint32_t s = a->ltr ? p : q, t = a->ltr ? q : p;              // twins: one after s, one before t
        Out o = O(s);
        uint32_t s2 = put_out(c, (Out){o.at, o.next, s, o.ring, false});
        O(o.next).prev = s2;
        O(s).next = s2;
        o = O(t);
        uint32_t t2 = put_out(c, (Out){o.at, t, o.prev, o.ring, false});
        O(o.prev).next = t2;
        O(t).prev = t2;
        PUSH(c->mem, c->join, (Edge){{s2, t2}});
    }
}
static void all_of(Clip *c, uint32_t r) {
    uint32_t p = R(r).pts;
    if (p == NONE) return;
    uint32_t k = p;
    do { O(k).ring = r; k = O(k).next; } while (k != p);
}
static void stretches_joined(Clip *c) {
    for (size_t i = 0; i < c->join.n; i++) {
        uint32_t p = c->join.p[i].v[0], q = c->join.p[i].v[1], a = flat_real(c, O(p).ring), b = flat_real(c, O(q).ring);
        if (a == NONE || b == NONE) continue;
        uint32_t p2 = O(p).next, q2 = O(q).prev;
        O(p).next = q;
        O(q).prev = p;
        O(p2).prev = q2;
        O(q2).next = p2;
        if (a != b) {
            if (!R(b).sweep_ring || R(a).sweep_outer != R(b).sweep_outer) R(a).sweep_ring = false;
            R(b).sweep_ring = false;
            R(b).pts = NONE;
            if (!c->tree) { R(b).owner = a; continue; }
            owned(c, b, a);
            if (!R(b).has_splits) continue;
            Ids of = R(b).splits;
            R(b).splits = (Ids){0};
            R(b).has_splits = false;
            R(a).has_splits = true;
            for (size_t k = 0; k < of.n; k++) if (of.p[k] != a) PUSH(c->mem, R(a).splits, of.p[k]);
            continue;
        }
        R(a).sweep_ring = false;
        b = flat_ring(c);
        R(b).pts = p2;
        all_of(c, b);
        if (O(R(a).pts).ring == b) { R(a).pts = p; O(p).ring = a; }
        if (!c->tree) { R(b).owner = a; continue; }
        if (flat_in_ring(c, R(a).pts, R(b).pts)) {
            uint32_t t = R(a).pts;
            R(a).pts = R(b).pts;
            R(b).pts = t;
            all_of(c, a);
            all_of(c, b);
            R(b).owner = a;
        } else R(b).owner = flat_in_ring(c, R(b).pts, R(a).pts) ? a : R(a).owner;
        R(a).has_splits = true;
        PUSH(c->mem, R(a).splits, b);
    }
}

// ---- where edges cross between two heights
bool flat_meet(Pt a, Pt b, Pt p, Pt q, Pt *at) {
    if (b.y > a.y || (b.y == a.y && b.x < a.x)) { Pt t = a; a = b; b = t; }
    if (q.y > p.y || (q.y == p.y && q.x < p.x)) { Pt t = p; p = q; q = t; }
    double dx1 = off(b.x, a.x), dy1 = off(b.y, a.y), dx2 = off(q.x, p.x), dy2 = off(q.y, p.y);
    double det = dy1 * dx2 - dy2 * dx1;
    if (det == 0.) return false;
    double t = (off(a.x, p.x) * dy2 - off(a.y, p.y) * dx2) / det;
    if (t <= 0.) { *at = a; return true; }
    if (t >= 1.) { *at = b; return true; }
    Pt m = {near_even((double)a.x + t * dx1), near_even((double)a.y + t * dy1)};
    *at = m;
    double len1 = sqrt(dx1 * dx1 + dy1 * dy1), len2 = sqrt(dx2 * dx2 + dy2 * dy2);
    if (!(len1 >= 8. && len2 >= 8.)) return true;
    const Pt end[4] = {a, b, p, q};
    uint64_t best = 3;
    for (int i = 0; i < 4; i++) {
        uint64_t ex = size64(less64(end[i].x, m.x)), ey = size64(less64(end[i].y, m.y));
        if (ex > 1 || ey > 1 || ex + ey >= best) continue;
        Pt o = i < 2 ? p : a;
        double dx = i < 2 ? dx2 : dx1, dy = i < 2 ? dy2 : dy1, len = i < 2 ? len2 : len1;
        if (!(fabs(dx * off(end[i].y, o.y) - dy * off(end[i].x, o.x)) <= 0.5 * len)) continue;
        best = ex + ey;
        *at = end[i];
    }
    return true;
}
static void meeting(Clip *c, uint32_t l, uint32_t r, int64_t y) {
    const Act *a = &A(l), *b = &A(r);
    Pt at = {a->x, y};
    flat_meet(a->bot, a->top, b->bot, b->top, &at);
    if (at.y > c->bot_y || at.y < y) {
        double s = fabs(a->dx), t = fabs(b->dx);
        if (s > 100. || t > 100.) {
            const Act *e = s > t ? a : b;
            Pt u = {x_at(e, c->bot_y), c->bot_y}, v = {x_at(e, y), y};
            if (same(u, v)) at = u;
            else {
                double dx = off(v.x, u.x), dy = off(v.y, u.y), q = off(at.x, u.x) * dx + off(at.y, u.y) * dy;
                q = within(q / (sqr(dx) + sqr(dy)), 0., 1.);
                at = (Pt){plus_held(u.x, near_even(q * dx)), plus_held(u.y, near_even(q * dy))};
            }
            at.y = held64(at.y, y, c->bot_y);
        } else {
            at.y = at.y < y ? y : c->bot_y;
            at.x = x_at(s < t ? a : b, at.y);
        }
    }
    PUSH(c->mem, c->cross, (Cross){at, l, r});
}
static void unruly(Clip *c, uint32_t e, size_t i, int64_t most) {     // add_to_sel_window
    int64_t x = A(e).x;
    size_t lo = i;
    uint32_t first = e;
    for (;;) {
        const Window *w = c->window.n ? &c->window.p[c->window.n - 1] : NULL;
        size_t base = w ? w->hi : 0;
        while (lo > base) {
            uint32_t p = A(first).left;
            if (A(p).x <= x) break;
            first = p;
            lo--;
        }
        if (!w || lo > base || w->most <= x) break;
        lo = w->lo;
        first = w->first;
        c->window.n--;
    }
    PUSH(c->mem, c->window, (Window){lo, i + 1, most, first});
}
static void moved_up(Clip *c, int64_t y) {
    c->window.n = 0;
    c->tops = NONE;
    uint32_t tail = NONE;
    int64_t far = INT64_MIN;
    size_t i = 0;
    for (uint32_t e = c->first; e != NONE; e = RIGHT(e), i++) {
        Act *a = &A(e);
        bool ends = y == a->top.y;
        int64_t x = ends ? a->top.x : plus64(a->bot.x, near_even(a->dx * off(y, a->bot.y)));
        a->x = x;
        if (ends) {
            a->at_top = NONE;
            if (tail != NONE) A(tail).at_top = e;
            else c->tops = e;
            tail = e;
        }
        if (x < far) unruly(c, e, i, far);
        else far = x;
    }
}
static void merged(Clip *c, size_t lo, size_t mid, size_t hi, int64_t y) {
    uint32_t *o = SPAN(c->order, 0, hi);
    if (A(o[mid - 1]).x <= A(o[mid]).x) return;
    for (; lo < mid && mid < hi; lo++) {
        uint32_t r = o[mid];
        if (A(r).x >= A(o[lo]).x) continue;
        for (size_t i = mid; i > lo; i--) {
            meeting(c, o[i - 1], r, y);
            o[i] = o[i - 1];
        }
        o[lo] = r;
        mid++;
    }
}
static bool beside(Clip *c, const Cross *x) { return RIGHT(x->a) == x->b || A(x->a).left == x->b; }
/// Of many crossings at one height, which is the next of two that are beside each other: as a look at each from `i` on finds it, by bits, which only the two new
/// neighbours of a pair that has crossed change. Arcs laid over each other have some ten thousand there, and looked at one by one that took minutes.
static size_t pair_spot(const Nexts *w, uint32_t a, uint32_t b, uint64_t *key) {
    *key = a < b ? (uint64_t)a << 32 | b : (uint64_t)b << 32 | a;
    size_t k = (size_t)((*key * 0x9E3779B97F4A7C15u) >> 20) & w->mask;
    while (AT(w->key, k) != UINT64_MAX && w->key.p[k] != *key) k = (k + 1) & w->mask;
    return k;
}
static void next_mark(Nexts *w, size_t i, bool is) {
    uint64_t *b = &AT(w->bits, i / 64), *s = &AT(w->some, i / 4096);
    if (is) { *b |= (uint64_t)1 << i % 64; *s |= (uint64_t)1 << i / 64 % 64; return; }
    *b &= ~((uint64_t)1 << i % 64);
    if (!*b) *s &= ~((uint64_t)1 << i / 64 % 64);
}
static void pair_mark(Nexts *w, uint32_t a, uint32_t b, bool is) {
    if (a == NONE || b == NONE) return;
    uint64_t key;
    const size_t k = pair_spot(w, a, b, &key);
    if (w->key.p[k] == key && AT(w->at, k) != NONE) next_mark(w, w->at.p[k], is);
}
static void nexts_of(Clip *c, const Crosses *all, Nexts *w) {
    w->n = all->n;
    for (w->mask = 255; w->mask < all->n * 2; w->mask = w->mask * 2 + 1) {}
    SIZED(c->mem, w->bits, all->n / 64 + 1);
    SIZED(c->mem, w->some, all->n / 4096 + 1);
    SIZED(c->mem, w->key, w->mask + 1);
    SIZED(c->mem, w->at, w->mask + 1);
    FILL(w->bits, 0);
    FILL(w->some, 0);
    FILL(w->key, UINT64_MAX);
    for (size_t i = 0; i < all->n; i++) {
        uint64_t key;
        const size_t k = pair_spot(w, all->p[i].a, all->p[i].b, &key);
        w->key.p[k] = key;
        AT(w->at, k) = (uint32_t)i;
        if (beside(c, &all->p[i])) next_mark(w, i, true);
    }
}
/// The first of all that are left, `n` when there is none: those before are done, and have no bit.
static size_t next_is(const Nexts *w) {
    for (size_t k = 0; k < w->some.n; k++) if (w->some.p[k]) { const size_t b = k * 64 + (size_t)__builtin_ctzll(w->some.p[k]); return b * 64 + (size_t)__builtin_ctzll(AT(w->bits, b)); }
    return w->n;
}
/// Every crossing up to height y, done. True: none was, and each edge knows its x there.
static bool crossings(Clip *c, int64_t y) {
    if (c->first == NONE || RIGHT(c->first) == NONE) return false;
    moved_up(c, y);
    if (!c->window.n) return true;
    SIZED(c->mem, c->order, c->window.p[c->window.n - 1].hi);
    for (size_t k = 0; k < c->window.n; k++) {
        Window w = c->window.p[k];
        uint32_t e = w.first;
        for (size_t i = w.lo; i < w.hi; i++) { AT(c->order, i) = e; e = RIGHT(e); }
    }
    for (size_t half = 1; c->window.n; half *= 2) {
        size_t block = half * 2, kept = 0;
        for (size_t k = 0; k < c->window.n; k++) {
            Window w = c->window.p[k];
            size_t mid = w.lo / block * block + half;
            if (mid <= w.lo) mid += block;
            for (; mid < w.hi; mid += block) merged(c, w.lo > mid - half ? w.lo : mid - half, mid, w.hi < mid + half ? w.hi : mid + half, y);
            if (w.lo / block != (w.hi - 1) / block) c->window.p[kept++] = w;
        }
        c->window.n = kept;
    }
    size_t n = c->cross.n;
    if (!n) return false;
    Crosses *all = &c->cross;
    if (n > 1) {
        c->rank.n = c->cross2.n = 0;
        for (size_t i = 0; i < n; i++) PUSH(c->mem, c->rank, (Rank){~c->cross.p[i].at.y, c->cross.p[i].at.x, (uint32_t)i});
        flat_sort(c, &c->rank);
        for (size_t i = 0; i < n; i++) PUSH(c->mem, c->cross2, AT(c->cross, c->rank.p[i].v));
        all = &c->cross2;
    }
    Nexts *w = &c->nexts;
    bool many = n > 200;
    if (many) nexts_of(c, all, w);
    for (size_t i = 0; i < n; i++) {
        size_t j = i;
        if (many) j = next_is(w); else while (j < n && !beside(c, &all->p[j])) j++;
        if (j < n && j > i) {
            Cross t = all->p[i]; all->p[i] = all->p[j]; all->p[j] = t;
            uint64_t key;
            if (many) { AT(w->at, pair_spot(w, t.a, t.b, &key)) = (uint32_t)j; next_mark(w, j, false); next_mark(w, i, true); }
        }
        Cross x = all->p[i];
        // Two that are not beside each other cross only where none are: then the order is no order any more, and each is looked at again.
        if (many && (many = RIGHT(x.a) == x.b)) {
            uint64_t key;
            const uint32_t l = A(x.a).left, r = RIGHT(x.b);
            next_mark(w, i, false);
            AT(w->at, pair_spot(w, x.a, x.b, &key)) = NONE;
            pair_mark(w, l, x.a, false); pair_mark(w, x.b, r, false);
            pair_mark(w, l, x.b, true); pair_mark(w, x.a, r, true);
        }
        crossed(c, x.a, x.b, x.at);
        swapped(c, x.a, x.b);
        A(x.a).x = x.at.x;
        A(x.b).x = x.at.x;
        join_sides(c, x.b, true, x.at, true);
        join_sides(c, x.a, false, x.at, true);
    }
    c->cross.n = 0;
    return false;
}

// ---- edges that end at this height
static uint32_t peaked(Clip *c, uint32_t e) {
    uint32_t left = A(e).left, n = RIGHT(e), pair = n, end = A(e).end;
    while (pair != NONE && A(pair).end != end) pair = RIGHT(pair);
    if (pair == NONE) return n;
    if (A(e).joined) unjoin(c, e, A(e).top);
    if (A(pair).joined) unjoin(c, pair, A(pair).top);
    while (n != pair && n != NONE) {
        crossed(c, e, n, A(e).top);
        swapped(c, e, n);
        n = RIGHT(e);
    }
    if (A(e).ring != NONE) ring_ended(c, e, pair, A(e).top);
    taken_out(c, e);
    taken_out(c, pair);
    return left != NONE ? RIGHT(left) : c->first;
}
static void passed(Clip *c, uint32_t e) {
    if (A(e).ring != NONE) drawn_to(c, e, A(e).top);
    onward(c, e);
    if (is_level(&A(e))) PUSH(c->mem, c->level, e);
}
static void topped(Clip *c, int64_t y, bool sorted) {
    if (sorted) {
        for (uint32_t e = c->tops, n; e != NONE; e = n) {
            n = A(e).at_top;
            if (A(e).left == NONE && RIGHT(e) == NONE && c->first != e) continue;
            if (ends_there(c, e)) peaked(c, e);
            else passed(c, e);
        }
        return;
    }
    for (uint32_t e = c->first; e != NONE;) {
        Act *a = &A(e);
        if (a->top.y != y) { a->x = x_at(a, y); e = RIGHT(e); continue; }
        a->x = a->top.x;
        if (ends_there(c, e)) { e = peaked(c, e); continue; }
        passed(c, e);
        e = RIGHT(e);
    }
}

static void swept(Clip *c) {
    int64_t y;
    c->first = NONE;
    c->rank.n = 0;
    for (size_t i = 0; i < c->low.n; i++) { Pt p = V(c->low.p[i].at).at; PUSH(c->mem, c->rank, (Rank){~p.y, p.x, (uint32_t)i}); }
    flat_sort(c, &c->rank);
    Lows low = {0};
    for (size_t i = 0; i < c->low.n; i++) PUSH(c->mem, low, AT(c->low, c->rank.p[i].v));
    c->low = low;
    if (!next_height(c, &y)) return;
    while (!c->broken) {
        begun(c, y);
        all_level(c);
        if (c->seg.n) { stretches(c); c->seg.n = 0; }
        c->bot_y = y;
        if (!next_height(c, &y)) break;
        topped(c, y, crossings(c, y));
        all_level(c);
    }
    if (!c->broken) stretches_joined(c);
}
bool flat_run(Clip *c, Loops *out) {
    if (setjmp(c->fell)) return false;
    swept(c);
    if (c->broken) return false;
    if (c->tree) PUSH(c->mem, c->node, (Node){.up = NONE, .first = NONE, .last = NONE, .next = NONE});
    for (uint32_t r = 0; r < c->ring.n; r++) {
        if (R(r).pts == NONE) continue;
        if (c->tree) { if (flat_rim(c, r)) flat_placed(c, r); continue; }
        flat_tidy(c, r);
        if (R(r).pts == NONE || !flat_drawn(c, R(r).pts, &out->at)) continue;
        PUSH(c->mem, out->end, (uint32_t)out->at.n);
    }
    return true;
}
