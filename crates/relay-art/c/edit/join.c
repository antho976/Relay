// Openings and what closes them: bridges, fills, faces and points taken out or made one.
#include "edit/in.h"
#include "base/sort.h"

/// One end of a bridge: the points of a rim, in the order the faces that stood in it ran it.
typedef struct { Ids at; D3 mid, way; } Rim;
/// What is chosen as one closed rim. Faces go, and leave it.
static Why rim_of(Edit *w, const EditNet *n, const EditChoice *what, const char *who, Rim *out) {
    EditMesh *e = w->e;
    EditPick p;
    Why why = edit_pick(w->m, w->own, e, n, what, ANY_KIND, &p);
    if (why) return edit_why(w->m, "%s: %s", who, why);
    if (p.kind == POINTS) return edit_why(w->m, "%s are points: a bridge goes from faces or from open edges", who);
    if (p.kind == FACES) {
        for (uint32_t f = 0; f < e->f.n; f++) if (AT(p.on, f) && !AT(e->f, f).n) return edit_why(w->m, "%s are faces that the other end takes out too: each end has faces of its own", who);
        EditPieces all = edit_pieces(w->own, e, n, &p.on, false);
        const size_t many = all.faces.n;
        if (many != 1) return edit_why(w->m, "%s are %zu pieces apart from each other: near= takes one", who, many);
        const EditSets l = edit_outline(w->own, e, n, &all, 0);
        if (l.n != 1) return edit_why(w->m, "%s have %zu outlines: a bridge begins at one", who, l.n);
        for (size_t i = 0; i < l.p[0].n; i++) PUSH(w->own, out->at, AT(e->c, l.p[0].p[i]));
        for (uint32_t f = 0; f < e->f.n; f++) if (p.on.p[f]) { out->way = dadd(out->way, edit_area(e, f)); edit_reface(w, f, NULL, 0); }
    } else {
        // Along the open edges, against the faces that are there.
        Ids next = {0};
        SIZED(w->own, next, e->at.n);
        FILL(next, NONE);
        uint32_t first = NONE;
        size_t many = 0;
        for (uint32_t i = 0; i < p.on.n; i++) {
            if (!p.on.p[i]) continue;
            const EditEdge *x = &AT(n->e, i);
            if (x->many != 1) return edit_why(w->m, "%s: the edge at %s has faces on both sides. Choose the faces that stand in the opening, or delete(..) them", who, edit_spot(w->own, dbetween(AT(e->at, x->a), AT(e->at, x->b), .5)));
            const uint32_t c = x->c[0] == NONE ? x->c[1] : x->c[0];
            if (!AT(e->f, AT(n->face, c)).n) return edit_why(w->m, "%s are edges of the faces the other end takes out", who);
            const uint32_t a = AT(e->c, c), b = AT(e->c, edit_next(e, n, c));
            if (AT(next, b) != NONE) return edit_why(w->m, "%s touch themselves at %s", who, edit_spot(w->own, AT(e->at, b)));
            AT(next, b) = a;
            first = b;
            many++;
        }
        uint32_t v = first;
        do { PUSH(w->own, out->at, v); v = AT(next, v); } while (v != NONE && v != first && out->at.n <= many);
        if (v != first) return edit_why(w->m, "%s do not close: they end at %s. loop=True goes on round the opening", who, edit_spot(w->own, AT(e->at, out->at.p[out->at.n - 1])));
        if (out->at.n != many) return edit_why(w->m, "%s are more than one opening: %zu edges, of which %zu go round. near= with loop=True takes one", who, many, out->at.n);
    }
    for (size_t i = 0; i < out->at.n; i++) out->mid = dadd(out->mid, dmul(AT(e->at, out->at.p[i]), 1. / (double)out->at.n));
    if (dlen(out->way) == 0.) for (size_t i = 0; i < out->at.n; i++) out->way = dadd(out->way, dcross(dsub(AT(e->at, out->at.p[i]), out->mid), dsub(AT(e->at, out->at.p[(i + 1) % out->at.n]), out->mid)));
    out->way = dway(out->way);
    return NULL;
}
/// Where on a rim a share of the way round it is.
static D3 share_of(const EditMesh *e, const Ids *rim, const Reals *run, double t) {
    const size_t n = rim->n;
    t -= floor(t);
    size_t i = 0, end = n - 1;
    while (i < end) { const size_t k = (i + end) / 2; if (AT(*run, k + 1) <= t) i = k + 1; else end = k; }
    const double a = AT(*run, i), b = i + 1 < n ? AT(*run, i + 1) : 1.;
    return dbetween(AT(e->at, rim->p[i]), AT(e->at, rim->p[(i + 1) % n]), b > a ? (t - a) / (b - a) : 0.);
}
static Reals runs_of(Mem *own, const EditMesh *e, const Ids *rim) {
    Reals out = {0};
    double all = 0.;
    for (size_t i = 0; i < rim->n; i++) { PUSH(own, out, all); all += dlen(dsub(AT(e->at, rim->p[(i + 1) % rim->n]), AT(e->at, rim->p[i]))); }
    for (size_t i = 0; i < out.n; i++) out.p[i] /= most(all, 1e-300);
    return out;
}
/// Between two rims of any number of points each: of four sides where their points keep step, of three where one has more.
static void stitched(Edit *w, const Ids *a, const Reals *ra, const Ids *b, const Reals *rb, EditTitle title) {
    const size_t n = a->n, m = b->n;
    size_t i = 0, j = 0;
    while (i < n || j < m) {
        const double x = i + 1 < n ? AT(*ra, i + 1) : 1. + (i >= n), y = j + 1 < m ? AT(*rb, j + 1) : 1. + (j >= m);
        const uint32_t p = a->p[i % n], q = b->p[j % m];
        // As near as half a step of the finer one: together.
        const double near = .5 / (double)(n > m ? n : m);
        if (i < n && j < m && (n == m || fabs(x - y) < near)) {
            const uint32_t c[4] = {p, a->p[(i + 1) % n], b->p[(j + 1) % m], q};
            edit_call_face(w, edit_face(w, c, 4, NONE), title);
            i++;
            j++;
        } else if (j >= m || (i < n && x < y)) {
            const uint32_t c[3] = {p, a->p[(i + 1) % n], q};
            edit_call_face(w, edit_face(w, c, 3, NONE), title);
            i++;
        } else {
            const uint32_t c[3] = {p, b->p[(j + 1) % m], q};
            edit_call_face(w, edit_face(w, c, 3, NONE), title);
            j++;
        }
    }
}
Why edit_bridge(Edit *w) {
    EditMesh *e = w->e;
    const EditStep *s = w->s;
    const EditNet n = edit_net(w->own, e);
    Rim a = {0}, b = {0};
    Why why = rim_of(w, &n, &s->what, "the first", &a);
    // Both by the mesh as it was: what is already gone has no corners, and no edges are asked for twice.
    if (!why) why = rim_of(w, &n, &s->to, "the second", &b);
    if (why) return why;
    for (size_t i = 0; i < a.at.n; i++) for (size_t k = 0; k < b.at.n; k++) if (a.at.p[i] == b.at.p[k]) return edit_why(w->m, "the two ends touch at %s", edit_spot(w->own, AT(e->at, a.at.p[i])));
    edit_forget(w);
    // The second the other way round, so that both run alike as seen from one side.
    Ids other = {0};
    for (size_t i = b.at.n; i-- > 0;) PUSH(w->own, other, b.at.p[i]);
    const Reals ra = runs_of(w->own, e, &a.at);
    // Turned till its points lie nearest to those over against them, both laid middle on middle and face to face.
    const D3 from = b.way, to = dmul(a.way, -1.), k = dcross(from, to);
    const double turn = atan2(dlen(k), ddot(from, to));
    const D3 axis = dlen(k) > 1e-9 ? dway(k) : ({ const D3 over = dsub(b.mid, a.mid); const D3 x = dcross(a.way, over); dlen(x) > 1e-9 ? dway(x) : frame_upright(a.way); });
    size_t best = 0;
    double least_ = INFINITY;
    // Of a rim of very many points every so many of its turns, and then each of those round the best of them. What one turn needs goes after it.
    const size_t by = other.n > 400 ? other.n / 200 : 1, tries = (other.n + by - 1) / by, more = by > 1 ? 2 * by - 1 : 0;
    for (size_t i = 0, coarse = 0; i < tries + more; i++) {
        if (i == tries) coarse = best;
        const size_t o = i < tries ? i * by : (coarse + other.n - by + 1 + i - tries) % other.n;
        Mem own;
        Ids l = {0};
        mem_open(&own);
        for (size_t k = 0; k < other.n; k++) PUSH(&own, l, other.p[(k + o) % other.n]);
        const Reals rl = runs_of(&own, e, &l);
        double sum = 0.;
        for (size_t k = 0; k < a.at.n; k++) {
            const D3 p = dsub(AT(e->at, a.at.p[k]), a.mid), q = frame_turned(dsub(share_of(e, &l, &rl, a.at.n == other.n ? AT(rl, k) : ra.p[k]), b.mid), axis, turn);
            sum += ddot(dsub(p, q), dsub(p, q));
        }
        mem_close(&own);
        if (sum < least_ - 1e-9 * least_ || !isfinite(least_)) { least_ = sum; best = o; }
    }
    const size_t m = other.n;
    best = (best + (size_t)(((int64_t)s->twist % (int64_t)m) + (int64_t)m)) % m;
    Ids end = {0};
    for (size_t i = 0; i < m; i++) PUSH(w->own, end, other.p[(i + best) % m]);
    const Reals rb = runs_of(w->own, e, &end);
    const EditTitle title = edit_title(w, "");
    const uint32_t steps = s->n > 1 ? s->n : 1;
    Ids was = a.at;
    Reals rwas = ra;
    const double facing = ddot(a.way, dmul(b.way, -1.)), pull = (1. / 3. + (1. - facing) / 6.) * s->round;
    for (uint32_t i = 1; i < steps; i++) {
        const double t = (double)i / steps, u = 1. - t;
        Ids now = {0};
        for (size_t j = 0; j < a.at.n; j++) {
            const D3 p = AT(e->at, a.at.p[j]), q = share_of(e, &end, &rb, a.at.n == m ? AT(rb, j) : ra.p[j]);
            const double far = dlen(dsub(q, p)) * pull;
            D3 x;
            if (s->round <= 0.) x = dbetween(p, q, t);
            else {
                const D3 p1 = dadd(p, dmul(a.way, far)), q1 = dadd(q, dmul(b.way, far));
                x = dadd(dadd(dmul(p, u * u * u), dmul(p1, 3. * u * u * t)), dadd(dmul(q1, 3. * u * t * t), dmul(q, t * t * t)));
            }
            const uint32_t o = edit_point(w, x, NONE);
            PUSH(w->own, now, o);
        }
        for (size_t j = 0; j < now.n; j++) {
            const size_t o = (j + 1) % now.n;
            const uint32_t c[4] = {was.p[j], was.p[o], now.p[o], now.p[j]};
            edit_call_face(w, edit_face(w, c, 4, NONE), title);
        }
        was = now;
        rwas = ra;
    }
    stitched(w, &was, &rwas, &end, &rb, title);
    return NULL;
}
Why edit_fill(Edit *w) {
    EditMesh *e = w->e;
    const EditNet n = edit_net(w->own, e);
    EditPick p;
    Why why = edit_pick(w->m, w->own, e, &n, &w->s->what, EDGES, &p);
    if (why) return why;
    edit_forget(w);
    const EditTitle title = edit_title(w, "");
    // Each opening that one of them is of, all round.
    Ids next = {0};
    Flags want = {0};
    SIZED(w->own, next, e->at.n); SIZED(w->own, want, e->at.n);
    FILL(next, NONE); FILL(want, 0);
    size_t open = 0;
    for (uint32_t i = 0; i < n.e.n; i++) {
        const EditEdge *x = &n.e.p[i];
        if (x->many != 1) continue;
        const uint32_t c = x->c[0] == NONE ? x->c[1] : x->c[0];
        AT(next, AT(e->c, edit_next(e, &n, c))) = AT(e->c, c);
        if (p.on.p[i]) { AT(want, x->a) = 1; open++; }
    }
    if (!open) return "none of these edges is open: there is nothing to fill";
    for (uint32_t s = 0; s < next.n; s++) {
        if (!AT(want, s) || AT(next, s) == NONE) continue;
        Ids l = {0};
        uint32_t v = s;
        while (v != NONE && AT(next, v) != NONE && l.n <= next.n) { PUSH(w->own, l, v); const uint32_t o = AT(next, v); AT(next, v) = NONE; v = o; }
        if (v == s && l.n >= 3) edit_call_face(w, edit_face(w, l.p, l.n, NONE), title);
    }
    return NULL;
}

// ---- gone, and the rest as it was
Why edit_delete(Edit *w) {
    EditMesh *e = w->e;
    const bool keep = w->s->is == EDIT_KEEP;
    const EditNet n = edit_net(w->own, e);
    EditPick p;
    Why why = edit_pick(w->m, w->own, e, &n, &w->s->what, keep ? FACES : ANY_KIND, &p);
    if (why) return why;
    Flags gone = {0};
    size_t left = 0;
    const Flags points = p.kind == POINTS ? p.on : (Flags){0};
    for (uint32_t f = 0; f < e->f.n; f++) {
        bool g = p.kind == FACES && p.on.p[f];
        for (uint32_t k = 0; p.kind != FACES && k < AT(e->f, f).n; k++) { const uint32_t c = AT(e->f, f).from + k; g |= p.kind == EDGES ? AT(p.on, AT(n.edge, c)) : AT(points, AT(e->c, c)); }
        if (keep) g = !g;
        PUSH(w->own, gone, g);
        left += !g;
    }
    if (!left) return "nothing of it would be left";
    // The names that are asked for here go on standing for what is left of them.
    if (!keep) {
        edit_forget(w);
        const EditTitle title = edit_title(w, "");
        for (uint32_t i = 0; i < n.e.n; i++) {
            const EditEdge *x = &n.e.p[i];
            const uint32_t f = edit_face_at(&n, x, 0), g = edit_face_at(&n, x, 1);
            if (f != NONE && g != NONE && AT(gone, f) != AT(gone, g)) edit_call_edge(w, x->a, x->b, title);
        }
    }
    for (uint32_t f = 0; f < gone.n; f++) if (gone.p[f]) edit_reface(w, f, NULL, 0);
    return NULL;
}
Why edit_dissolve(Edit *w) {
    EditMesh *e = w->e;
    const EditNet n = edit_net(w->own, e);
    EditPick p;
    Why why = edit_pick(w->m, w->own, e, &n, &w->s->what, ANY_KIND, &p);
    if (why) return why;
    Flags inner = {0};                      // the edges that go
    SIZED(w->own, inner, n.e.n);
    FILL(inner, 0);
    for (uint32_t i = 0; i < n.e.n; i++) {
        const EditEdge *x = &n.e.p[i];
        const uint32_t f = edit_face_at(&n, x, 0), g = edit_face_at(&n, x, 1);
        if (x->many != 2 || f == NONE || g == NONE) continue;
        AT(inner, i) = p.kind == EDGES ? p.on.p[i] : p.kind == FACES ? p.on.p[f] && p.on.p[g] : AT(p.on, x->a) || AT(p.on, x->b);
    }
    // Faces that share one that goes are one.
    EditPieces all = {0};
    SIZED(w->own, all.of, e->f.n);
    SIZED(w->own, all.seen, e->c.n);
    FILL(all.of, NONE);
    FILL(all.seen, 0);
    for (uint32_t s = 0; s < e->f.n; s++) {
        bool any = false;
        for (uint32_t k = 0; k < AT(e->f, s).n; k++) any |= AT(inner, AT(n.edge, AT(e->f, s).from + k)) != 0;
        if (!any || AT(all.of, s) != NONE) continue;
        Ids mine = {0};
        AT(all.of, s) = (uint32_t)all.faces.n;
        PUSH(w->own, mine, s);
        for (size_t i = 0; i < mine.n; i++) for (uint32_t k = 0; k < AT(e->f, mine.p[i]).n; k++) {
            const uint32_t c = AT(e->f, mine.p[i]).from + k, t = edit_twin(&n, c), o = t == NONE ? NONE : AT(n.face, t);
            if (o == NONE || !AT(inner, AT(n.edge, c)) || AT(all.of, o) != NONE) continue;
            AT(all.of, o) = (uint32_t)all.faces.n;
            PUSH(w->own, mine, o);
        }
        PUSH(w->own, all.faces, mine);
    }
    const uint32_t many = (uint32_t)all.faces.n;
    if (!many) return p.kind == FACES ? "no two of these faces lie beside each other: there is nothing between them to take out" : "none of these has a face on both sides";
    edit_forget(w);
    const EditTitle title = edit_title(w, "");
    Flags touched = {0};
    SIZED(w->own, touched, e->at.n);
    FILL(touched, 0);
    for (uint32_t i = 0; i < n.e.n; i++) if (AT(inner, i)) AT(touched, n.e.p[i].a) = AT(touched, n.e.p[i].b) = 1;
    for (uint32_t g = 0; g < many; g++) {
        const EditSets l = edit_outline(w->own, e, &n, &all, g);
        const uint32_t one = all.faces.p[g].p[0];
        if (l.n != 1) return edit_why(w->m, "what is round %s would be one face with %s: dissolve less of it", edit_spot(w->own, edit_middle(e, one)), l.n ? "a hole in it" : "no outline");
        Ids now = {0};
        for (size_t i = 0; i < l.p[0].n; i++) PUSH(w->own, now, AT(e->c, l.p[0].p[i]));
        edit_call_face(w, edit_face(w, now.p, now.n, one), title);
        for (size_t i = 0; i < all.faces.p[g].n; i++) edit_reface(w, all.faces.p[g].p[i], NULL, 0);
    }
    // A point that only two edges are left at goes with what went through it.
    Ids left = {0};
    SIZED(w->own, left, e->at.n);
    FILL(left, 0);
    for (size_t f = 0; f < e->f.n; f++) for (uint32_t k = 0; k < e->f.p[f].n; k++) AT(left, AT(e->c, e->f.p[f].from + k))++;
    Flags less = {0};
    for (size_t v = 0; v < e->at.n; v++) PUSH(w->own, less, AT(touched, v) && left.p[v] <= 2);
    const size_t now_faces = e->f.n;
    for (uint32_t f = 0; f < now_faces; f++) {
        const EditFace x = AT(e->f, f);
        Ids now = {0};
        for (uint32_t k = 0; k < x.n; k++) if (!AT(less, AT(e->c, x.from + k))) PUSH(w->own, now, AT(e->c, x.from + k));
        if (now.n == x.n) continue;
        if (now.n < 3) return edit_why(w->m, "a face at %s would be left with %zu points", edit_spot(w->own, edit_middle(e, f)), now.n);
        edit_reface(w, f, now.p, now.n);
    }
    return NULL;
}

// ---- points made one
/// Every point that has another in `to` is that one from now on.
static void moved_into(Edit *w, const Ids *to) {
    EditMesh *e = w->e;
    for (size_t i = 0; i < e->c.n; i++) e->c.p[i] = AT(*to, e->c.p[i]);
    for (size_t i = 0; i < e->e.n; i++) {
        EditMark *k = &e->e.p[i];
        const uint32_t a = AT(*to, k->a), b = AT(*to, k->b);
        k->a = a < b ? a : b;
        k->b = a < b ? b : a;
    }
    size_t many = 0;
    for (size_t i = 0; i < e->e.n; i++) if (e->e.p[i].a != e->e.p[i].b) e->e.p[many++] = e->e.p[i];
    e->e.n = many;
}
Why edit_merge(Edit *w) {
    EditMesh *e = w->e;
    const EditNet n = edit_net(w->own, e);
    EditPick p;
    Why why = edit_pick(w->m, w->own, e, &n, &w->s->what, POINTS, &p);
    if (why) return why;
    edit_forget(w);
    // Each lot that hangs together by edges to its middle.
    Ids to = {0}, todo = {0}, start = {0}, at = {0}, put = {0};
    SIZED(w->own, start, e->at.n + 1);
    FILL(start, 0);
    for (size_t i = 0; i < n.e.n; i++) { AT(start, n.e.p[i].a + 1)++; AT(start, n.e.p[i].b + 1)++; }
    for (size_t v = 0; v < e->at.n; v++) AT(start, v + 1) += AT(start, v);
    SIZED(w->own, at, n.e.n * 2); SIZED(w->own, put, start.n);
    copy(put.p, start.p, start.n * sizeof *start.p);
    for (size_t i = 0; i < n.e.n; i++) { AT(at, AT(put, n.e.p[i].a)++) = n.e.p[i].b; AT(at, AT(put, n.e.p[i].b)++) = n.e.p[i].a; }
    for (uint32_t v = 0; v < e->at.n; v++) PUSH(w->own, to, v);
    const EditTitle title = edit_title(w, "");
    for (uint32_t v = 0; v < to.n; v++) {
        if (!p.on.p[v]) continue;
        D3 sum = {{0., 0., 0.}};
        double many = 0.;
        p.on.p[v] = 0;
        PUSH(w->own, todo, v);
        while (todo.n) {
            const uint32_t x = todo.p[--todo.n];
            sum = dadd(sum, AT(e->at, x));
            many += 1.;
            AT(to, x) = v;
            for (uint32_t i = AT(start, x); i < AT(start, x + 1); i++) if (p.on.p[AT(at, i)]) { p.on.p[AT(at, i)] = 0; PUSH(w->own, todo, AT(at, i)); }
        }
        AT(e->at, v) = w->s->has_about ? w->s->about : dmul(sum, 1. / many);
        AT(e->label, v) = edit_titled(w, AT(e->label, v), title);
    }
    moved_into(w, &to);
    return NULL;
}
Why edit_weld(Edit *w) {
    EditMesh *e = w->e;
    const double near = w->s->by;
    const EditNet n = edit_net(w->own, e);
    EditPick p;
    Why why = edit_pick(w->m, w->own, e, &n, &w->s->what, POINTS, &p);
    if (why) return why;
    // Cells as wide as they may be apart; each point with the first in its own and those round it.
    Keyeds by = {0}, spare = {0};
    D3 lo = d3(INFINITY, INFINITY, INFINITY);
    for (size_t v = 0; v < e->at.n; v++) for (int k = 0; k < 3; k++) lo.c[k] = least(lo.c[k], e->at.p[v].c[k]);
    const double cell = most(near, edit_span(e) / 1048576.);
    #define CELL(x, y, z) ((uint64_t)(x) << 42 | (uint64_t)(y) << 21 | (uint64_t)(z))
    #define PART(v, k) (uint32_t)((AT(e->at, v).c[k] - lo.c[k]) / cell + 1.)
    for (uint32_t v = 0; v < e->at.n; v++) if (p.on.p[v]) PUSH(w->own, by, (Keyed){CELL(PART(v, 0), PART(v, 1), PART(v, 2)), v});
    sort_keyed(w->own, &by, &spare, 1);
    Ids to = {0};
    for (uint32_t v = 0; v < e->at.n; v++) PUSH(w->own, to, v);
    size_t many = 0;
    for (uint32_t v = 0; v < e->at.n; v++) {
        if (!p.on.p[v]) continue;
        const uint32_t x = PART(v, 0), y = PART(v, 1), z = PART(v, 2);
        uint32_t best = v;
        for (uint32_t i = 0; i < 27; i++) {
            const uint64_t key = CELL(x + i / 9 - 1, y + i / 3 % 3 - 1, z + i % 3 - 1);
            size_t a = 0, b = by.n;
            while (a < b) { const size_t mid = a + (b - a) / 2; if (by.p[mid].key < key) a = mid + 1; else b = mid; }
            for (; a < by.n && by.p[a].key == key; a++) { const uint32_t o = by.p[a].v; if (o < best && AT(to, o) == o && dlen(dsub(AT(e->at, o), AT(e->at, v))) <= near) best = o; }
        }
        if (best != v) { AT(to, v) = best; many++; }
    }
    #undef CELL
    #undef PART
    if (!many) return edit_why(w->m, "no two of its points are within %g of each other", near);
    moved_into(w, &to);
    // Two faces that now lie back to back on the same points were a wall between two rooms of one body: both go.
    Flags met = {0};
    SIZED(w->own, met, e->at.n);
    FILL(met, 0);
    for (uint32_t v = 0; v < to.n; v++) if (AT(to, v) != v) AT(met, AT(to, v)) = 1;
    Keyeds sums = {0};
    for (uint32_t f = 0; f < e->f.n; f++) {
        const EditFace x = e->f.p[f];
        uint64_t sum = x.n;
        bool any = false;
        for (uint32_t k = 0; k < x.n; k++) { const uint32_t v = AT(e->c, x.from + k); any |= AT(met, v); sum += (v + 1ull) * 0x9e3779b97f4a7c15ull ^ (v + 1ull) << 29; }
        if (any && x.n > 2) PUSH(w->own, sums, (Keyed){sum, f});
    }
    spare.n = 0;
    sort_keyed(w->own, &sums, &spare, 1);
    Flags gone = {0};
    SIZED(w->own, gone, e->f.n);
    FILL(gone, 0);
    for (size_t i = 0; i < sums.n; i++) for (size_t j = i + 1; j < sums.n && sums.p[j].key == sums.p[i].key; j++) {
        const uint32_t f = sums.p[i].v, g = sums.p[j].v;
        const EditFace a = AT(e->f, f), b = AT(e->f, g);
        if (AT(gone, f) || AT(gone, g) || a.n != b.n) continue;
        uint32_t s = 0;
        while (s < b.n && AT(e->c, b.from + s) != AT(e->c, a.from)) s++;
        bool same = s < b.n;
        for (uint32_t k = 1; k < a.n && same; k++) same = AT(e->c, a.from + k) == AT(e->c, b.from + (s + b.n - k) % b.n);
        if (same) AT(gone, f) = AT(gone, g) = 1;
    }
    for (uint32_t f = 0; f < gone.n; f++) if (gone.p[f]) edit_reface(w, f, NULL, 0);
    return NULL;
}
