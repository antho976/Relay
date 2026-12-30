// Cut across without taking anything away: a loop through a ring of four-sided faces, a plane through any, each face into smaller ones, and all of them
// rounded off by Catmull and Clark's rule with creases held.
#include "edit/in.h"
#include <stdlib.h>

Why edit_loop(Edit *w) {
    EditMesh *e = w->e;
    const EditStep *s = w->s;
    const EditNet n = edit_net(w->own, e);
    EditPick p;
    EditChoice what = s->what;
    what.ring = true;
    Why why = edit_pick(w->m, w->own, e, &n, &what, EDGES, &p);
    if (why) return why;
    if (p.n < 2) {
        for (uint32_t i = 0; i < p.on.n; i++) if (p.on.p[i]) return edit_why(w->m, "no loop goes through the edge at %s: neither face beside it has four sides. cut(at=.., way=\"z\") goes through any face", edit_spot(w->own, dbetween(AT(e->at, AT(n.e, i).a), AT(e->at, AT(n.e, i).b), .5)));
    }
    edit_forget(w);
    const EditTitle title = edit_title(w, "");
    // From the low end up, each place once: said in another order the faces between them would run back over each other.
    Reals at = {0};
    for (size_t i = 0; i < s->at.n; i++) {
        const double x = AT(s->at, i);
        size_t k = at.n;
        bool had = false;
        for (size_t q = 0; q < at.n; q++) had |= fabs(at.p[q] - x) < 1e-9;
        if (had) continue;
        PUSH(w->own, at, x);
        for (; k && at.p[k - 1] > x; k--) at.p[k] = at.p[k - 1];
        at.p[k] = x;
    }
    const size_t faces = e->f.n, cuts = at.n;
    // Which way round an edge its places are counted: as the edge that was chosen runs, low to high, and all others of the ring as it does.
    Ids first = {0};                        // by edge: its first new point
    Flags turned = {0}, known = {0};
    SIZED(w->own, first, n.e.n); SIZED(w->own, turned, n.e.n); SIZED(w->own, known, n.e.n);
    FILL(first, NONE); FILL(turned, 0); FILL(known, 0);
    for (int pass = 0; pass < 2; pass++) for (uint32_t i = 0; i < n.e.n; i++) {
        if (!p.on.p[i] || AT(known, i)) continue;
        // The first of each ring, the one that runs most along an axis, decides: from its low end.
        Ids todo = {0};
        const D3 d = dsub(AT(e->at, AT(n.e, i).b), AT(e->at, AT(n.e, i).a));
        const int x = fabs(d.c[2]) >= fabs(d.c[0]) - 1e-9 && fabs(d.c[2]) >= fabs(d.c[1]) - 1e-9 ? 2 : fabs(d.c[0]) >= fabs(d.c[1]) - 1e-9 ? 0 : 1;
        AT(turned, i) = d.c[x] < 0.;
        AT(known, i) = 1;
        PUSH(w->own, todo, i);
        while (todo.n) {
            const uint32_t k = todo.p[--todo.n];
            for (int side = 0; side < 2; side++) {
                const uint32_t c = AT(n.e, k).c[side];
                if (c == NONE || AT(e->f, AT(n.face, c)).n != 4) continue;
                const uint32_t o = edit_next(e, &n, edit_next(e, &n, c)), j = AT(n.edge, o);
                if (AT(known, j)) continue;
                // Across a face its opposite edges run against each other.
                const bool runs = AT(e->c, c) == AT(n.e, k).a, runs2 = AT(e->c, o) == AT(n.e, j).a;
                AT(turned, j) = (runs == runs2) != (AT(turned, k) != 0);
                AT(known, j) = 1;
                PUSH(w->own, todo, j);
            }
        }
    }
    for (uint32_t i = 0; i < n.e.n; i++) {
        if (!p.on.p[i]) continue;
        const uint32_t a = AT(turned, i) ? n.e.p[i].b : n.e.p[i].a, b = AT(turned, i) ? n.e.p[i].a : n.e.p[i].b;
        AT(first, i) = (uint32_t)e->at.n;
        float crease;
        const uint32_t label = edit_marked(e, &n, i, &crease);
        uint32_t was = a;
        for (size_t k = 0; k < cuts; k++) { const uint32_t x = edit_between(w, a, b, AT(at, k)); edit_mark(w, was, x, label, crease); was = x; }
        edit_mark(w, was, b, label, crease);
    }
    for (uint32_t f = 0; f < faces; f++) {
        const EditFace x = AT(e->f, f);
        uint32_t on = 0;
        for (uint32_t k = 0; k < x.n; k++) on += AT(p.on, AT(n.edge, x.from + k)) != 0;
        if (!on) continue;
        // The points on one edge of the face, in the order the face runs it.
        #define ALONG(k, i) ({ const uint32_t c_ = x.from + (k) % 4, j_ = AT(n.edge, c_); const bool back_ = (AT(e->c, c_) == AT(n.e, j_).a) == (AT(turned, j_) != 0); AT(first, j_) + (uint32_t)(back_ ? cuts - 1 - (i) : (i)); })
        if (x.n == 4 && on == 2 && (AT(p.on, AT(n.edge, x.from)) != 0) == (AT(p.on, AT(n.edge, x.from + 2)) != 0)) {
            const uint32_t k = AT(p.on, AT(n.edge, x.from)) ? 0 : 1, a = AT(e->c, x.from + k), b = AT(e->c, x.from + k + 1), c = AT(e->c, x.from + (k + 2) % 4), d = AT(e->c, x.from + (k + 3) % 4);
            uint32_t low = a, high = d;
            for (size_t i = 0; i < cuts; i++) {
                const uint32_t l = ALONG(k, i), h = ALONG(k + 2, cuts - 1 - i), q[4] = {low, l, h, high};
                (void)edit_face(w, q, 4, f);
                edit_call_edge(w, l, h, title);
                low = l;
                high = h;
            }
            const uint32_t q[4] = {low, b, c, high};
            edit_reface(w, f, q, 4);
        } else if (x.n == 4 && on == 4) {
            // Two loops cross here: a grid.
            EditSets rows = {0};
            for (size_t r = 0; r < cuts + 2; r++) {
                Ids row = {0};
                for (size_t c = 0; c < cuts + 2; c++) {
                    const bool l = !c, h = c == cuts + 1, lo = !r, hi = r == cuts + 1;
                    const uint32_t v[4] = {AT(e->c, x.from), AT(e->c, x.from + 1), AT(e->c, x.from + 2), AT(e->c, x.from + 3)};
                    uint32_t q;
                    if (lo) q = l ? v[0] : h ? v[1] : ALONG(0, c - 1);
                    else if (hi) q = l ? v[3] : h ? v[2] : ALONG(2, cuts - c);
                    else if (l) q = ALONG(3, cuts - r);
                    else if (h) q = ALONG(1, r - 1);
                    else {
                        // Where the two lines meet, by how far up the side it is.
                        const uint32_t low = ALONG(0, c - 1), high = ALONG(2, cuts - c), on_side = ALONG(3, cuts - r);
                        const double all = dlen(dsub(AT(e->at, v[3]), AT(e->at, v[0])));
                        q = edit_between(w, low, high, all > 0. ? dlen(dsub(AT(e->at, on_side), AT(e->at, v[0]))) / all : .5);
                    }
                    PUSH(w->own, row, q);
                }
                PUSH(w->own, rows, row);
            }
            for (size_t r = 0; r <= cuts; r++) for (size_t c = 0; c <= cuts; c++) {
                const uint32_t q[4] = {AT(AT(rows, r), c), AT(AT(rows, r), c + 1), AT(AT(rows, r + 1), c + 1), AT(AT(rows, r + 1), c)};
                (void)edit_face(w, q, 4, f);
                if (r) edit_call_edge(w, q[0], q[1], title);
                if (c) edit_call_edge(w, q[0], q[3], title);
            }
            edit_reface(w, f, NULL, 0);
        } else {
            // Where the ring ends the points are the face's too.
            Ids now = {0};
            for (uint32_t k = 0; k < x.n; k++) {
                const uint32_t c = x.from + k, j = AT(n.edge, c);
                PUSH(w->own, now, AT(e->c, c));
                if (!AT(p.on, j)) continue;
                const bool back = (AT(e->c, c) == AT(n.e, j).a) == (AT(turned, j) != 0);
                for (size_t i = 0; i < cuts; i++) PUSH(w->own, now, AT(first, j) + (uint32_t)(back ? cuts - 1 - i : i));
            }
            edit_reface(w, f, now.p, now.n);
        }
        #undef ALONG
    }
    return NULL;
}

// ---- by a plane
/// Where the outline of a face goes over the plane: the corner there, or the first and last of those that lie in it.
typedef struct { size_t first, last; double at, to; } Over;
LIST(Over, Overs);
static int nearer(const void *a, const void *b) { const Over *x = a, *y = b; return x->at < y->at ? -1 : x->at > y->at ? 1 : x->first < y->first ? -1 : 1; }
Why edit_sliced(Edit *w, const Flags *on, D3 way, double at, EditTitle title, size_t *cuts) {
    EditMesh *e = w->e;
    const EditNet n = edit_net(w->own, e);
    const double eps = most(edit_span(e) * 1e-6, 1e-9);
    Reals off = {0};
    Ids mid = {0};
    const size_t faces = e->f.n;
    *cuts = 0;
    for (size_t v = 0; v < e->at.n; v++) { const double d = ddot(e->at.p[v], way) - at; PUSH(w->own, off, fabs(d) <= eps ? 0. : d); }
    SIZED(w->own, mid, n.e.n);
    FILL(mid, NONE);
    for (uint32_t i = 0; i < n.e.n; i++) {
        const EditEdge *x = &n.e.p[i];
        const double a = AT(off, x->a), b = AT(off, x->b);
        const uint32_t f = edit_face_at(&n, x, 0), g = edit_face_at(&n, x, 1);
        const bool of = (f != NONE && AT(*on, f)) || (g != NONE && AT(*on, g));
        float crease;
        if (of && a == 0. && b == 0. && title.last != NONE) { edit_call_edge(w, x->a, x->b, title); (*cuts)++; }
        if (!of || !(a * b < 0.)) continue;
        const uint32_t label = edit_marked(e, &n, i, &crease), q = edit_between(w, x->a, x->b, a / (a - b));
        AT(mid, i) = q;
        PUSH(w->own, off, 0.);
        edit_mark(w, x->a, q, label, crease);
        edit_mark(w, q, x->b, label, crease);
    }
    for (uint32_t f = 0; f < faces; f++) {
        const EditFace x = AT(e->f, f);
        Ids l = {0};
        bool more = false;
        for (uint32_t k = 0; k < x.n; k++) {
            const uint32_t q = AT(mid, AT(n.edge, x.from + k));
            PUSH(w->own, l, AT(e->c, x.from + k));
            if (q != NONE) { PUSH(w->own, l, q); more = true; }
        }
        if (more) edit_reface(w, f, l.p, l.n);
        if (!AT(*on, f)) continue;
        // The places where it goes from one side to the other, along the line the plane cuts it in; between the first and the second it lies in the face, and so on.
        const D3 line = dway(dcross(edit_normal(e, f), way));
        Overs over = {0};
        for (size_t k = 0; k < l.n; k++) {
            if (AT(off, AT(l, k)) != 0. || AT(off, AT(l, (k + l.n - 1) % l.n)) == 0.) continue;
            size_t j = k;
            while (AT(off, AT(l, (j + 1) % l.n)) == 0. && j - k < l.n) j++;
            if (AT(off, AT(l, (k + l.n - 1) % l.n)) * AT(off, AT(l, (j + 1) % l.n)) >= 0.) continue;
            PUSH(w->own, over, (Over){k, j % l.n, ddot(AT(e->at, AT(l, k)), line), ddot(AT(e->at, AT(l, j % l.n)), line)});
        }
        if (over.n) qsort(over.p, over.n, sizeof *over.p, nearer);
        EditSets parts = {0};
        PUSH(w->own, parts, l);
        for (size_t i = 0; i + 1 < over.n; i += 2) {
            const Over *a = &over.p[i], *b = &over.p[i + 1];
            const uint32_t u = AT(l, a->to > a->at ? a->last : a->first), v = AT(l, b->to < b->at ? b->last : b->first);
            if (u == v) continue;
            for (size_t j = 0; j < parts.n; j++) {
                const Ids *q = &parts.p[j];
                size_t iu = q->n, iv = q->n;
                for (size_t k = 0; k < q->n; k++) { if (q->p[k] == u) iu = k; if (q->p[k] == v) iv = k; }
                if (iu == q->n || iv == q->n || (iu + 1) % q->n == iv || (iv + 1) % q->n == iu) continue;
                Ids one = {0}, two = {0};
                for (size_t k = iu; ; k = (k + 1) % q->n) { PUSH(w->own, one, q->p[k]); if (k == iv) break; }
                for (size_t k = iv; ; k = (k + 1) % q->n) { PUSH(w->own, two, q->p[k]); if (k == iu) break; }
                parts.p[j] = one;
                PUSH(w->own, parts, two);
                if (title.last != NONE) edit_call_edge(w, u, v, title);
                (*cuts)++;
                break;
            }
        }
        if (parts.n < 2) continue;
        for (size_t j = 0; j < parts.n; j++) { if (j) (void)edit_face(w, parts.p[j].p, parts.p[j].n, f); else edit_reface(w, f, parts.p[0].p, parts.p[0].n); }
    }
    return NULL;
}
Why edit_cut(Edit *w) {
    EditMesh *e = w->e;
    const EditStep *s = w->s;
    EditPick p;
    {
        const EditNet n = edit_net(w->own, e);
        Why why = edit_pick(w->m, w->own, e, &n, &s->what, FACES, &p);
        if (why) return why;
    }
    edit_forget(w);
    // What was chosen is known by a name while the faces get others: each cut settles them anew.
    const uint32_t mine = edit_named(w->m, e, "last.chosen");
    for (uint32_t f = 0; f < p.on.n; f++) if (p.on.p[f]) AT(e->f, f).label = edit_label(w->m, e, AT(e->f, f).label, mine);
    const EditTitle title = edit_title(w, "");
    const D3 way = dway(s->way);
    double lo = INFINITY, hi = -INFINITY;
    for (uint32_t f = 0; f < e->f.n; f++) for (uint32_t k = 0; edit_has(e, AT(e->f, f).label, mine) && k < AT(e->f, f).n; k++) { const double d = ddot(AT(e->at, AT(e->c, AT(e->f, f).from + k)), way); lo = least(lo, d); hi = most(hi, d); }
    for (size_t i = 0; i < s->at.n; i++) {
        Flags on = {0};
        for (size_t f = 0; f < e->f.n; f++) PUSH(w->own, on, edit_has(e, e->f.p[f].label, mine));
        size_t cuts = 0;
        Why why = edit_sliced(w, &on, way, s->at.p[i], title, &cuts);
        if (why) return why;
        if (!cuts) return edit_why(w->m, "at=%g does not go through what is chosen: along %s that lies from %.4g to %.4g", s->at.p[i], edit_spot(w->own, way), lo, hi);
        edit_settle(w);
    }
    // Nobody asked for that name.
    for (size_t f = 0; f < e->f.n; f++) {
        uint32_t label = 0;
        const Ids l = AT(e->sets, e->f.p[f].label);
        for (size_t k = 0; k < l.n; k++) if (l.p[k] != mine) label = edit_label(w->m, e, label, l.p[k]);
        e->f.p[f].label = label;
    }
    return NULL;
}

// ---- each face into smaller ones, as flat as it was
typedef struct { const EditMesh *e; const EditNet *n; const Ids *first; uint32_t many; } Sides;
/// The k-th of the points along the edge that a corner begins: 0 its own point, `many` the next one's.
static uint32_t side_point(const Sides *s, uint32_t corner, uint32_t k) {
    const uint32_t j = AT(s->n->edge, corner);
    const EditEdge *x = &AT(s->n->e, j);
    const bool back = AT(s->e->c, corner) != x->a;
    return !k ? AT(s->e->c, corner) : k == s->many ? (back ? x->a : x->b) : AT(*s->first, j) + (back ? s->many - 1 - k : k - 1);
}
Why edit_split(Edit *w) {
    EditMesh *e = w->e;
    const EditStep *s = w->s;
    const EditNet n = edit_net(w->own, e);
    EditPick p;
    Why why = edit_pick(w->m, w->own, e, &n, &s->what, FACES, &p);
    if (why) return why;
    const uint32_t many = s->n;
    if ((double)many * (double)many * (double)p.n > 4e6) return edit_why(w->m, "%zu faces in %u by %u each are more than it makes", p.n, many, many);
    size_t odd = 0;
    D3 at = {{0., 0., 0.}};
    for (uint32_t f = 0; f < e->f.n; f++) if (p.on.p[f] && AT(e->f, f).n != 4 && !odd++) at = edit_middle(e, f);
    if (odd && many % 2) return edit_why(w->m, "n=%u takes faces of four sides, and %zu of the %zu have others, such as that at %s: n=2 or 4 takes any", many, odd, p.n, edit_spot(w->own, at));
    edit_forget(w);
    const EditTitle title = edit_title(w, "");
    Ids first = {0};
    SIZED(w->own, first, n.e.n);
    FILL(first, NONE);
    const size_t faces = e->f.n;
    // By the faces: an edge that three have names two of them only.
    Flags cut = {0};
    SIZED(w->own, cut, n.e.n);
    FILL(cut, 0);
    for (uint32_t f = 0; f < faces; f++) if (p.on.p[f]) for (uint32_t k = 0; k < AT(e->f, f).n; k++) AT(cut, AT(n.edge, AT(e->f, f).from + k)) = 1;
    for (uint32_t i = 0; i < n.e.n; i++) {
        if (!cut.p[i]) continue;
        float crease;
        const uint32_t label = edit_marked(e, &n, i, &crease), a = n.e.p[i].a, b = n.e.p[i].b;
        AT(first, i) = (uint32_t)e->at.n;
        uint32_t was = a;
        for (uint32_t k = 1; k < many; k++) { const uint32_t x = edit_between(w, a, b, (double)k / many); edit_mark(w, was, x, label, crease); was = x; }
        edit_mark(w, was, b, label, crease);
    }
    const Sides sides = {e, &n, &first, many};
    for (uint32_t f = 0; f < faces; f++) {
        const EditFace x = AT(e->f, f);
        if (!p.on.p[f]) {
            Ids now = {0};
            for (uint32_t k = 0; k < x.n; k++) for (uint32_t i = 0; i < (AT(first, AT(n.edge, x.from + k)) == NONE ? 1 : many); i++) PUSH(w->own, now, side_point(&sides, x.from + k, i));
            if (now.n > x.n) edit_reface(w, f, now.p, now.n);
            continue;
        }
        const D3 mid = edit_middle(e, f);
        // Of four sides one grid; of others one for each corner, up to the middle.
        const uint32_t grids = x.n == 4 ? 1 : x.n, side = x.n == 4 ? many : many / 2;
        uint32_t heart = NONE;
        Ids spokes = {0};                   // from the middle of each side in to the middle, its two ends left out
        if (grids > 1) {
            heart = edit_point(w, mid, NONE);
            for (uint32_t k = 0; k < x.n; k++) for (uint32_t i = 1; i < side; i++) PUSH(w->own, spokes, edit_between(w, side_point(&sides, x.from + k, side), heart, (double)i / side));
        }
        #define SPOKE(k, i) ((i) == 0 ? side_point(&sides, x.from + (k) % x.n, side) : (i) == side ? heart : AT(spokes, ((k) % x.n) * (side - 1) + (i) - 1))
        for (uint32_t g = 0; g < grids; g++) {
            EditSets rows = {0};
            for (uint32_t r = 0; r <= side; r++) {
                Ids row = {0};
                for (uint32_t c = 0; c <= side; c++) {
                    uint32_t q;
                    const uint32_t before = x.from + (g + x.n - 1) % x.n;
                    if (grids == 1) q = !r ? side_point(&sides, x.from, c) : r == side ? side_point(&sides, x.from + 2, side - c) : !c ? side_point(&sides, x.from + 3, side - r) : c == side ? side_point(&sides, x.from + 1, r) : edit_between(w, side_point(&sides, x.from + 3, side - r), side_point(&sides, x.from + 1, r), (double)c / side);
                    else q = !r ? side_point(&sides, x.from + g, c) : !c ? side_point(&sides, before, many - r) : r == side ? SPOKE(g + x.n - 1, c) : c == side ? SPOKE(g, r) : edit_between(w, side_point(&sides, before, many - r), SPOKE(g, r), (double)c / side);
                    PUSH(w->own, row, q);
                }
                PUSH(w->own, rows, row);
            }
            for (uint32_t r = 0; r < side; r++) for (uint32_t c = 0; c < side; c++) {
                const uint32_t q[4] = {AT(AT(rows, r), c), AT(AT(rows, r), c + 1), AT(AT(rows, r + 1), c + 1), AT(AT(rows, r + 1), c)};
                edit_call_face(w, edit_face(w, q, 4, f), title);
            }
        }
        #undef SPOKE
        edit_reface(w, f, NULL, 0);
    }
    return NULL;
}

// ---- Catmull and Clark
Why edit_smooth(Edit *w) {
    EditMesh *e = w->e;
    for (uint32_t step = 0; step < w->s->n; step++) {
        if (e->c.n > 1500000) return edit_why(w->m, "%zu faces, four times as many with each step, are more than it makes: fewer steps", e->f.n);
        const EditNet n = edit_net(w->own, e);
        const size_t points = e->at.n, faces = e->f.n;
        D3s mids = {0}, sum = {0}, hard = {0}, now = {0};
        Reals many = {0}, held[3] = {{0}};
        Ids at = {0}, edge = {0};
        for (uint32_t f = 0; f < faces; f++) PUSH(w->own, mids, edit_middle(e, f));
        SIZED(w->own, sum, points); SIZED(w->own, hard, points); SIZED(w->own, many, points);
        for (int k = 0; k < 3; k++) { SIZED(w->own, held[k], points); FILL(held[k], 0.); }
        FILL(sum, ((D3){{0., 0., 0.}})); FILL(hard, ((D3){{0., 0., 0.}})); FILL(many, 0.);
        // What an edge is held by: all of it where it has not a face on both sides.
        Reals hold = {0};
        for (uint32_t i = 0; i < n.e.n; i++) {
            float crease;
            (void)edit_marked(e, &n, i, &crease);
            const EditEdge *x = &n.e.p[i];
            const double h = x->many == 2 ? (double)crease : 1.;
            PUSH(w->own, hold, h);
            for (int k = 0; k < 2; k++) {
                const uint32_t v = k ? x->b : x->a, o = k ? x->a : x->b;
                AT(many, v) += 1.;
                AT(sum, v) = dadd(AT(sum, v), AT(e->at, o));
                // The three that hold a point most.
                double y = h;
                for (int j = 0; j < 3; j++) if (y > AT(held[j], v)) { const double t = AT(held[j], v); AT(held[j], v) = y; y = t; }
            }
        }
        for (uint32_t i = 0; i < n.e.n; i++) for (int k = 0; k < 2; k++) {
            const uint32_t v = k ? n.e.p[i].b : n.e.p[i].a, o = k ? n.e.p[i].a : n.e.p[i].b;
            // Along a crease a point leans only on its two neighbours there.
            if (AT(held[1], v) > 0. && AT(hold, i) >= AT(held[1], v)) AT(hard, v) = dadd(AT(hard, v), dsub(AT(e->at, o), AT(e->at, v)));
        }
        D3s ring = {0};
        Reals round_ = {0};
        SIZED(w->own, ring, points); SIZED(w->own, round_, points);
        FILL(ring, ((D3){{0., 0., 0.}})); FILL(round_, 0.);
        for (uint32_t f = 0; f < faces; f++) for (uint32_t k = 0; k < AT(e->f, f).n; k++) { const uint32_t v = AT(e->c, AT(e->f, f).from + k); AT(ring, v) = dadd(AT(ring, v), mids.p[f]); AT(round_, v) += 1.; }
        for (uint32_t v = 0; v < points; v++) {
            const double k = AT(many, v);
            const D3 p = AT(e->at, v), q = dmul(AT(ring, v), 1. / AT(round_, v)), r = dmul(dadd(p, dmul(AT(sum, v), 1. / k)), .5);
            const D3 soft = dadd(dmul(dadd(q, dmul(r, 2.)), 1. / k), dmul(p, (k - 3.) / k)), line = dadd(p, dmul(AT(hard, v), .125));
            // Two edges hold it to their line, three to its place.
            PUSH(w->own, now, dbetween(dbetween(soft, line, AT(held[1], v)), p, AT(held[2], v)));
        }
        for (uint32_t i = 0; i < n.e.n; i++) {
            const EditEdge *x = &n.e.p[i];
            const uint32_t q = edit_between(w, x->a, x->b, .5), f = edit_face_at(&n, x, 0), g = edit_face_at(&n, x, 1);
            const D3 mid = AT(e->at, q);
            if (x->many == 2 && f != NONE && g != NONE) AT(e->at, q) = dbetween(dbetween(mid, dbetween(mids.p[f], mids.p[g], .5), .5), mid, AT(hold, i));
            float crease;
            const uint32_t label = edit_marked(e, &n, i, &crease);
            edit_mark(w, x->a, q, label, crease);
            edit_mark(w, q, x->b, label, crease);
            PUSH(w->own, edge, q);
        }
        for (uint32_t f = 0; f < faces; f++) {
            const EditFace x = AT(e->f, f);
            const uint32_t mid = edit_point(w, mids.p[f], NONE);
            for (size_t l = 0; l < e->layers.n; l++) { float s = 0.f; for (uint32_t k = 0; k < x.n; k++) s += AT(e->layers.p[l].v, AT(e->c, x.from + k)); AT(e->layers.p[l].v, mid) = s / (float)x.n; }
            for (uint32_t k = 0; k < x.n; k++) {
                const uint32_t c = x.from + k, q[4] = {AT(e->c, c), AT(edge, AT(n.edge, c)), mid, AT(edge, AT(n.edge, edit_prev(e, &n, c)))};
                (void)edit_face(w, q, 4, f);
            }
            edit_reface(w, f, NULL, 0);
        }
        for (uint32_t v = 0; v < points; v++) AT(e->at, v) = AT(now, v);
        (void)at;
        edit_settle(w);
        // What the round before worked with is not needed any more.
        mem_close(w->own);
        mem_open(w->own);
    }
    return NULL;
}
