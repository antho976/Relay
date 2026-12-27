// Edges of a closed body taken away, turned and split: edge_op.rs of manifold-rust with its orbits and its passes over all edges.
#include "solid/cut.h"

typedef struct { size_t e[3]; } Three;
static Three three(size_t e) { Three t; t.e[0] = e; t.e[1] = (size_t)next_of((int32_t)e); t.e[2] = (size_t)next_of((int32_t)t.e[1]); return t; }
static double size2(D2 a, D2 b) { double x = b.c[0] - a.c[0], y = b.c[1] - a.c[1]; return x * x + y * y; }
static bool first_longest(D2 a, D2 b, D2 c) { double l = size2(a, b); return l > size2(b, c) && l > size2(c, a); }
static const Half GONE = {-1, -1, -1};
static const D3 NOWHERE = {{NAN, NAN, NAN}};
static void paired(Cut *w, Solid3 *s, size_t a, size_t b) { G(s->half, a).pair = (int32_t)b; G(s->half, b).pair = (int32_t)a; }

static void point_named(Cut *w, Solid3 *s, int32_t v, size_t from, size_t to) {
    size_t left = s->half.n;
    for (size_t h = from; h != to;) {
        if (!left--) cut_fell(w);
        G(s->half, h).to = v;
        size_t next = (size_t)next_of((int32_t)h);
        G(s->half, next).from = v;
        h = (size_t)s->half.p[next].pair;
    }
}
static void three_gone(Cut *w, Solid3 *s, Three t) {
    if (G(s->half, t.e[1]).pair == -1) return;
    size_t a = (size_t)s->half.p[t.e[1]].pair, b = (size_t)G(s->half, t.e[2]).pair;
    paired(w, s, a, b);
    for (int i = 0; i < 3; i++) G(s->half, t.e[i]) = GONE;
}
/// Two faces folded onto one another are taken away.
static void unfolded(Cut *w, Solid3 *s, size_t e) {
    Three a = three(e);
    int32_t pair = G(s->half, e).pair;
    if (pair < 0) return;
    Three b = three((size_t)pair);
    Half a1 = G(s->half, a.e[1]), a2 = G(s->half, a.e[2]), b1 = G(s->half, b.e[1]), b2 = G(s->half, b.e[2]);
    if (a1.pair == -1 || a1.to != b1.to) return;
    if (a1.pair == (int32_t)b.e[2]) {
        if (a2.pair == (int32_t)b.e[1]) {
            for (int i = 0; i < 3; i++) { int32_t v = s->half.p[a.e[i]].from; if (v >= 0) G(s->at, v) = NOWHERE; }
        } else if (a1.from >= 0) G(s->at, a1.from) = NOWHERE;
    } else if (a2.pair == (int32_t)b.e[1]) {
        if (b1.from >= 0) G(s->at, b1.from) = NOWHERE;
    } else return;
    paired(w, s, (size_t)a1.pair, (size_t)b2.pair);
    paired(w, s, (size_t)a2.pair, (size_t)b1.pair);
    for (int i = 0; i < 3; i++) { s->half.p[a.e[i]] = GONE; s->half.p[b.e[i]] = GONE; }
}
/// Where taking an edge away would leave two edges between the same points, the body is parted there.
static void looped(Cut *w, Solid3 *s, size_t h, size_t end) {
    int32_t a = (int32_t)s->at.n;
    D3 p = G(s->at, G(s->half, h).from), q = G(s->at, s->half.p[h].to);
    PUSH(w->mem, s->at, p);
    PUSH(w->mem, s->at, q);
    size_t old = (size_t)s->half.p[h].pair, new_ = (size_t)G(s->half, end).pair;
    point_named(w, s, a, old, new_);
    point_named(w, s, a + 1, end, h);
    s->half.p[h].pair = (int32_t)new_;
    G(s->half, new_).pair = (int32_t)h;
    s->half.p[end].pair = (int32_t)old;
    G(s->half, old).pair = (int32_t)end;
    unfolded(w, s, end);
}

static bool taken(Cut *w, Solid3 *s, size_t edge, Sizes *near, double tol, int32_t first_new) {
    if (tol < 0.) tol = s->eps;
    Half gone = G(s->half, edge);
    if (gone.pair < 0) return false;
    size_t twin = (size_t)gone.pair;
    Three a = three(edge), b = three(twin);
    D3 new_ = G(s->at, gone.to), old = G(s->at, gone.from), d = dsub(new_, old);
    bool short_ = ddot(d, d) < (gone.to < first_new ? tol * tol : s->eps * s->eps);
    int32_t begin = G(s->half, b.e[1]).pair;
    if (begin < 0) return false;
    size_t start = (size_t)begin, h = start;
    if (!short_) {
        Whence was = G(s->whence, twin / 3);
        D3 last = G(s->at, s->half.p[b.e[1]].to);
        while (h != b.e[0]) {
            h = (size_t)next_of((int32_t)h);
            D3 next = G(s->at, G(s->half, h).to);
            size_t f = h / 3;
            Whence here = G(s->whence, f);
            Seen2 view = cut_view(G(s->flat, f));
            if (!same_face(here, was)) {
                Whence before = was;
                was = G(s->whence, edge / 3);
                if (!same_face(here, was)) return false;
                // Between two meshes, or where it folds: only along a straight line.
                if ((here.mesh != before.mesh || here.face != before.face || ddot(G(s->flat, twin / 3), s->flat.p[f]) < -0.5)
                    && cut_turn(seen(&view, last), seen(&view, old), seen(&view, new_), tol)) return false;
            }
            if (cut_turn(seen(&view, next), seen(&view, last), seen(&view, new_), s->eps) < 0) return false;
            last = next;
            int32_t pair = s->half.p[h].pair;
            if (pair < 0) break;
            h = (size_t)pair;
        }
    }
    for (size_t c = (size_t)G(s->half, a.e[1]).pair; c != b.e[2];) {
        c = (size_t)next_of((int32_t)c);
        PUSH(w->mem, *near, c);
        int32_t pair = G(s->half, c).pair;
        if (pair < 0) break;
        c = (size_t)pair;
    }
    s->at.p[gone.from] = NOWHERE;
    three_gone(w, s, b);
    for (h = start; h != a.e[2];) {
        h = (size_t)next_of((int32_t)h);
        Half e = G(s->half, h);
        if (e.pair < 0) break;
        size_t next = (size_t)e.pair;
        for (size_t k = 0; k < near->n; k++) if (e.to == G(s->half, near->p[k]).to) {
            looped(w, s, near->p[k], h);
            start = next;
            near->n = k;
            break;
        }
        h = next;
    }
    point_named(w, s, gone.to, start, a.e[2]);
    three_gone(w, s, a);
    unfolded(w, s, start);
    return true;
}

// ---- passes: which edges first, then one after the other
static void short_taken(Cut *w, Solid3 *s, int32_t first_new) {
    Sizes near = {0}, which = {0};
    for (bool more = true; more;) {
        double tol = first_new == 0 ? s->eps : s->tol;
        which.n = 0;
        for (size_t i = 0; i < s->half.n; i++) {
            Half h = s->half.p[i];
            if (h.pair < 0 || (h.from < first_new && h.to < first_new) || h.from < 0 || h.to < 0) continue;
            D3 d = dsub(G(s->at, h.to), G(s->at, h.from));
            if (ddot(d, d) < (h.to < first_new ? tol * tol : s->eps * s->eps)) PUSH(w->mem, which, i);
        }
        more = false;
        for (size_t k = 0; k < which.n; k++) {
            near.n = 0;
            more |= taken(w, s, which.p[k], &near, tol, first_new);
        }
    }
}
void cut_short(Cut *w, Solid3 *s, int32_t first_new) { short_taken(w, s, first_new); }
/// Whether round the point an edge begins at there are no more than two faces' worth of plane.
static bool on_a_line(const Solid3 *s, size_t i, int32_t first_new) {
    const Half *h = s->half.p;
    size_t n = s->half.n, m = s->whence.n;
    if (h[i].pair < 0 || h[i].from < first_new || h[i].from < 0 || i / 3 >= m) return false;
    Whence a = s->whence.p[i / 3];
    size_t c = (size_t)next_of(h[i].pair);
    if (c >= n || c / 3 >= m) return false;
    Whence b = s->whence.p[c / 3];
    bool two_ = !same_face(a, b);
    for (size_t k = 0; c != i;) {
        if (++k > n || h[c].pair < 0) return false;
        c = (size_t)next_of(h[c].pair);
        if (c >= n || c / 3 >= m) return false;
        Whence x = s->whence.p[c / 3];
        if (same_face(x, a) || same_face(x, b)) continue;
        if (two_) return false;
        b = x;
        two_ = true;
    }
    return true;
}
static void straight_taken(Cut *w, Solid3 *s, int32_t first_new) {
    Sizes near = {0}, which = {0};
    for (;;) {
        which.n = 0;
        for (size_t i = 0; i < s->half.n; i++) if (on_a_line(s, i, first_new)) PUSH(w->mem, which, i);
        size_t done = 0;
        for (size_t k = 0; k < which.n; k++) {
            near.n = 0;
            done += taken(w, s, which.p[k], &near, -1., 0);
        }
        if (!done) return;
    }
}

typedef struct { int32_t tag; Ints seen; Ints next; Sizes near; } Turning;
static void swung(Cut *w, Solid3 *s, Three a, Three b) {
    int32_t v0 = G(s->half, a.e[2]).from, v1 = G(s->half, b.e[2]).from;
    G(s->half, a.e[0]).from = v1;
    s->half.p[a.e[2]].to = v1;
    G(s->half, b.e[0]).from = v0;
    s->half.p[b.e[2]].to = v0;
    size_t b2 = (size_t)s->half.p[b.e[2]].pair, a2 = (size_t)s->half.p[a.e[2]].pair;
    paired(w, s, a.e[0], b2);
    paired(w, s, b.e[0], a2);
    paired(w, s, a.e[2], b.e[2]);
    size_t f = a.e[0] / 3, g = b.e[0] / 3;
    if (f < s->flat.n && g < s->flat.n) s->flat.p[f] = s->flat.p[g];
    if (f < s->whence.n && g < s->whence.n) s->whence.p[f] = s->whence.p[g];
    int32_t end = G(s->half, b.e[1]).to;
    for (int32_t h = s->half.p[b.e[0]].pair; h != (int32_t)a.e[1];) {
        h = next_of(h);
        if (G(s->half, h).to == end) {
            looped(w, s, a.e[2], (size_t)h);
            unfolded(w, s, a.e[2]);
            return;
        }
        h = s->half.p[h].pair;
    }
}
static void turn(Cut *w, Solid3 *s, int32_t edge, Turning *t) {
    if (edge < 0) return;
    size_t e = (size_t)edge;
    if (G(s->half, e).pair < 0) return;
    size_t p = (size_t)s->half.p[e].pair;
    if (e < t->seen.n && p < t->seen.n && t->seen.p[e] == t->tag && t->seen.p[p] == t->tag) return;
    Three a = three(e), b = three(p);
    if (e / 3 >= s->flat.n || p / 3 >= s->flat.n) return;
    Seen2 view = cut_view(s->flat.p[e / 3]);
    D2 v[4] = {{{0., 0.}}, {{0., 0.}}, {{0., 0.}}, {{0., 0.}}};
    for (int i = 0; i < 3; i++) { size_t at = (size_t)G(s->half, a.e[i]).from; if (at < s->at.n) v[i] = seen(&view, s->at.p[at]); }
    if (cut_turn(v[0], v[1], v[2], s->tol) > 0 || !first_longest(v[0], v[1], v[2])) return;
    view = cut_view(s->flat.p[p / 3]);
    for (int i = 0; i < 4; i++) { size_t at = (size_t)G(s->half, i < 3 ? a.e[i] : b.e[2]).from; if (at < s->at.n) v[i] = seen(&view, s->at.p[at]); }
    if (cut_turn(v[1], v[0], v[3], s->tol) <= 0) {
        if (!first_longest(v[1], v[0], v[3])) return;
        swung(w, s, a, b);
        if (size2(v[2], v[3]) < s->tol * s->tol) {
            t->tag++;
            taken(w, s, a.e[2], &t->near, -1., 0);
            t->near.n = 0;
            return;
        }
        if (e < t->seen.n) t->seen.p[e] = t->tag;
        if (p < t->seen.n) t->seen.p[p] = t->tag;
        PUSH(w->mem, t->next, (int32_t)b.e[1]);
        PUSH(w->mem, t->next, (int32_t)b.e[0]);
        PUSH(w->mem, t->next, (int32_t)a.e[1]);
        PUSH(w->mem, t->next, (int32_t)a.e[0]);
    } else if (cut_turn(v[0], v[3], v[2], s->tol) > 0 && cut_turn(v[1], v[2], v[3], s->tol) > 0) {
        swung(w, s, a, b);
        if (e < t->seen.n) t->seen.p[e] = t->tag;
        if (p < t->seen.n) t->seen.p[p] = t->tag;
        int32_t x = G(s->half, b.e[0]).pair, y = G(s->half, a.e[1]).pair;
        PUSH(w->mem, t->next, x);
        PUSH(w->mem, t->next, y);
    }
}
static bool thin_there(Cut *w, const Solid3 *s, size_t i, int32_t first_new) {
    Half h = s->half.p[i];
    if (h.pair < 0) return false;
    size_t p = (size_t)h.pair;
    if (h.from < first_new && h.to < first_new && G(s->half, next_of((int32_t)i)).to < first_new && G(s->half, next_of((int32_t)p)).to < first_new) return false;
    D2 v[3] = {{{0., 0.}}, {{0., 0.}}, {{0., 0.}}};
    for (int side = 0; side < 2; side++) {
        size_t e = side ? p : i;
        if (e / 3 >= s->flat.n) return false;
        Seen2 view = cut_view(s->flat.p[e / 3]);
        Three t = three(e);
        for (int j = 0; j < 3; j++) { int32_t at = G(s->half, t.e[j]).from; if (at >= 0 && (size_t)at < s->at.n) v[j] = seen(&view, s->at.p[at]); }
        bool open = cut_turn(v[0], v[1], v[2], s->tol) > 0, longest = first_longest(v[0], v[1], v[2]);
        if (!side && (open || !longest)) return false;
        if (side) return open || longest;
    }
    return false;
}
static void slivers_turned(Cut *w, Solid3 *s, int32_t first_new) {
    if (!s->flat.n) return;
    Sizes which = {0};
    for (size_t i = 0; i < s->half.n; i++) if (thin_there(w, s, i, first_new)) PUSH(w->mem, which, i);
    if (!which.n) return;
    Turning t = {0};
    SIZED(w->mem, t.seen, s->half.n);
    FILL(t.seen, -1);
    for (size_t k = 0; k < which.n; k++) {
        t.tag++;
        turn(w, s, (int32_t)which.p[k], &t);
        while (t.next.n) { int32_t e = t.next.p[--t.next.n]; turn(w, s, e, &t); }
    }
}

// ---- no point with two fans, no two edges between the same points
static void points_split(Cut *w, Solid3 *s) {
    size_t n = s->half.n, m = s->at.n;
    Flags of = {0}, done = {0};
    SIZED(w->mem, of, m);
    SIZED(w->mem, done, n);
    memset(of.p, 0, m);
    memset(done.p, 0, n);
    for (size_t i = 0; i < n; i++) {
        int32_t v = s->half.p[i].from;
        if (done.p[i] || v < 0) continue;
        bool again = (size_t)v < m && of.p[v];
        int32_t new_ = (int32_t)s->at.n;
        if (again) { D3 p = s->at.p[v]; PUSH(w->mem, s->at, p); }
        else if ((size_t)v < m) of.p[v] = 1;
        for (size_t h = i;;) {
            int32_t pair = s->half.p[h].pair;
            if (pair < 0) break;
            h = (size_t)next_of(pair);
            if (h >= n) break;
            done.p[h] = 1;
            if (again) {
                s->half.p[h].from = new_;
                if (s->half.p[h].pair >= 0) G(s->half, s->half.p[h].pair).to = new_;
            }
            if (h == i) break;
        }
    }
}
typedef struct { int32_t v; size_t least_; } Ending;
LIST(Ending, Endings);
static size_t *ending(Endings *e, int32_t v) { for (size_t i = 0; i < e->n; i++) if (e->p[i].v == v) return &e->p[i].least_; return NULL; }
static void doubles_round(Cut *w, const Solid3 *s, size_t i, Endings *e, Flags *done, Sizes *twice) {
    e->n = 0;
    done->p[i] = 1;
    PUSH(w->mem, *e, (Ending){s->half.p[i].to, i});
    for (int again = 0; again < 2; again++) {
        size_t h = i;
        if (again) { size_t *l = ending(e, s->half.p[i].to); if (l && *l != i) PUSH(w->mem, *twice, i); }
        for (size_t k = 1; k <= s->half.n; k++) {
            int32_t pair = G(s->half, h).pair;
            if (pair < 0) break;
            h = (size_t)next_of(pair);
            if (h == i) break;
            Half x = G(s->half, h);
            if (again) {
                size_t *l = x.to >= 0 ? ending(e, x.to) : NULL;
                if (l && *l != h) PUSH(w->mem, *twice, h);
                continue;
            }
            done->p[h] = 1;
            if (x.from < 0 || x.to < 0) continue;
            size_t *l = ending(e, x.to);
            if (!l) PUSH(w->mem, *e, (Ending){x.to, h});
            else if (h < *l) *l = h;
        }
    }
}
static bool still_twice(Cut *w, const Solid3 *s, size_t edge) {
    Half e = G(s->half, edge);
    if (e.from < 0 || e.to < 0) return false;
    size_t h = edge;
    for (size_t k = 0; k <= s->half.n; k++) {
        int32_t pair = G(s->half, h).pair;
        if (pair < 0) return false;
        h = (size_t)next_of(pair);
        if (h == edge) return false;
        if (G(s->half, h).to == e.to) return true;
    }
    return false;
}
/// The fan that `begin` is of gets a point of its own, where `like` is.
static void fan_apart(Cut *w, Solid3 *s, size_t begin, int32_t like) {
    int32_t new_ = (int32_t)s->at.n;
    D3 p = G(s->at, like);
    PUSH(w->mem, s->at, p);
    for (size_t h = begin;;) {
        G(s->half, h).from = new_;
        int32_t pair = s->half.p[h].pair;
        if (pair < 0) break;
        G(s->half, pair).to = new_;
        h = (size_t)next_of(pair);
        if (h == begin) break;
    }
}
/// A face more, from `a` to `b` to where `beside` begins, put in at `beside`; its first edge has no pair yet.
static size_t face_in(Cut *w, Solid3 *s, int32_t a, int32_t b, size_t beside) {
    size_t at = s->half.n, f = beside / 3;
    Half h = G(s->half, beside);
    PUSH(w->mem, s->half, (Half){a, b, -1});
    PUSH(w->mem, s->half, (Half){b, h.from, -1});
    PUSH(w->mem, s->half, (Half){h.from, a, -1});
    paired(w, s, at + 2, (size_t)h.pair);
    paired(w, s, at + 1, beside);
    if (s->whence.n) { Whence x = G(s->whence, f); PUSH(w->mem, s->whence, x); }
    if (s->flat.n) { D3 x = G(s->flat, f); PUSH(w->mem, s->flat, x); }
    return at;
}
static void once(Cut *w, Solid3 *s, size_t edge) {
    Half e = G(s->half, edge);
    int32_t side = G(s->half, next_of((int32_t)edge)).pair;
    if (e.pair < 0 || side < 0) return;
    size_t h = (size_t)side;
    while (h != edge) {
        if (G(s->half, h).from == e.from) {
            // Two faces more join the two edges, and one of them ends at a point of its own.
            int32_t new_ = (int32_t)s->at.n;
            D3 p = G(s->at, e.to);
            PUSH(w->mem, s->at, p);
            int32_t next = G(s->half, next_of((int32_t)h)).pair;
            if (next < 0) break;
            h = (size_t)next;
            size_t across = (size_t)G(s->half, next_of((int32_t)edge)).pair;
            point_named(w, s, new_, h, across);
            size_t a = face_in(w, s, e.to, new_, h), b = face_in(w, s, new_, e.to, across);
            paired(w, s, b, a);
            break;
        }
        int32_t next = G(s->half, next_of((int32_t)h)).pair;
        if (next < 0) break;
        h = (size_t)next;
    }
    if (h == edge) fan_apart(w, s, (size_t)next_of((int32_t)h), e.to);
    int32_t twin = G(s->half, edge).pair;
    if (twin < 0) return;
    int32_t c = G(s->half, next_of(twin)).pair;
    if (c < 0) return;
    while (c != twin) {
        if (G(s->half, c).from == e.to) return;
        int32_t next = G(s->half, next_of(c)).pair;
        if (next < 0) return;
        c = next;
    }
    fan_apart(w, s, (size_t)next_of(c), e.to);
}
void cut_split(Cut *w, Solid3 *s) {
    if (!s->half.n) return;
    points_split(w, s);
    Endings ends = {0};
    Sizes twice = {0};
    Flags done = {0};
    for (size_t k = s->half.n; k--;) {
        size_t n = s->half.n;
        SIZED(w->mem, done, n);
        memset(done.p, 0, n);
        twice.n = 0;
        for (size_t i = 0; i < n; i++) if (!done.p[i] && s->half.p[i].from >= 0 && s->half.p[i].to >= 0) doubles_round(w, s, i, &ends, &done, &twice);
        if (!twice.n) break;
        for (size_t i = 0; i < twice.n; i++) if (still_twice(w, s, twice.p[i])) once(w, s, twice.p[i]);
    }
}
void cut_tidy(Cut *w, Solid3 *s, int32_t first_new) {
    if (!s->half.n) return;
    cut_split(w, s);
    short_taken(w, s, first_new);
    straight_taken(w, s, first_new);
    slivers_turned(w, s, first_new);
    cut_normals(w, s);
}
void cut_clean(Cut *w, Solid3 *s, int32_t first_new) {
    if (!s->half.n) return;
    cut_split(w, s);
    short_taken(w, s, first_new);
    slivers_turned(w, s, first_new);
    cut_normals(w, s);
}
