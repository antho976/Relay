// What only moves points: no face is made or lost.
#include "edit/in.h"
#include "base/sort.h"

static Why chosen(Edit *w, EditNet *n, EditPick *p, uint32_t want) {
    *n = edit_net(w->own, w->e);
    return edit_pick(w->m, w->own, w->e, n, &w->s->what, want, p);
}
/// What was moved has the step's name: faces, edges or points, as they were chosen.
static void called(Edit *w, const EditNet *n, const EditPick *p) {
    edit_forget(w);
    const EditTitle t = edit_title(w, "");
    for (uint32_t i = 0; i < p->on.n; i++) {
        if (!p->on.p[i]) continue;
        if (p->kind == FACES) edit_call_face(w, i, t);
        else if (p->kind == EDGES) edit_call_edge(w, AT(n->e, i).a, AT(n->e, i).b, t);
        else AT(w->e->label, i) = edit_titled(w, AT(w->e->label, i), t);
    }
}
/// Points in lots that hang together by the edges among them; NONE for what is not chosen.
static uint32_t lots(Mem *own, const EditNet *n, const Flags *points, Ids *lot) {
    SIZED(own, *lot, points->n);
    for (uint32_t v = 0; v < points->n; v++) lot->p[v] = points->p[v] ? v : NONE;
    #define TOP(v) ({ uint32_t t_ = (v); while (AT(*lot, t_) != t_) { const uint32_t o_ = AT(*lot, AT(*lot, t_)); AT(*lot, t_) = o_; t_ = o_; } t_; })
    for (size_t i = 0; i < n->e.n; i++) {
        const uint32_t a = n->e.p[i].a, b = n->e.p[i].b;
        if (AT(*lot, a) == NONE || AT(*lot, b) == NONE) continue;
        const uint32_t x = TOP(a), y = TOP(b);
        if (x != y) AT(*lot, x < y ? y : x) = x < y ? x : y;
    }
    uint32_t many = 0;
    Ids no = {0};
    SIZED(own, no, points->n);
    for (uint32_t v = 0; v < points->n; v++) if (lot->p[v] != NONE && TOP(v) == v) no.p[v] = many++;
    for (uint32_t v = 0; v < points->n; v++) if (lot->p[v] != NONE) lot->p[v] = TOP(v);
    #undef TOP
    for (uint32_t v = 0; v < points->n; v++) if (lot->p[v] != NONE) lot->p[v] = no.p[lot->p[v]];
    return many;
}
static D3 put_by(const Xf *x, D3 a) { D3 q; for (int r = 0; r < 3; r++) q.c[r] = x->m[r][0] * a.c[0] + x->m[r][1] * a.c[1] + x->m[r][2] * a.c[2] + x->m[r][3]; return q; }
/// How far each point is from the nearest that is chosen, up to `far`, and which that is.
typedef struct { double far; uint32_t of; } Off;
LIST(Off, Offs);
static Offs away(Mem *own, const EditMesh *e, const Flags *points, double far) {
    Keyeds by = {0}, spare = {0};
    D3 lo = d3(INFINITY, INFINITY, INFINITY);
    for (size_t v = 0; v < e->at.n; v++) for (int k = 0; k < 3; k++) lo.c[k] = least(lo.c[k], e->at.p[v].c[k]);
    const double cell = most(far, edit_span(e) / 1048576.);
    #define CELL(x, y, z) ((uint64_t)(x) << 42 | (uint64_t)(y) << 21 | (uint64_t)(z))
    #define PART(v, k) (uint32_t)((AT(e->at, v).c[k] - lo.c[k]) / cell + 1.)
    for (uint32_t v = 0; v < e->at.n; v++) if (AT(*points, v)) PUSH(own, by, (Keyed){CELL(PART(v, 0), PART(v, 1), PART(v, 2)), v});
    sort_keyed(own, &by, &spare, 1);
    Offs out = {0};
    for (uint32_t v = 0; v < e->at.n; v++) {
        Off o = {AT(*points, v) ? 0. : INFINITY, v};
        const uint32_t x = PART(v, 0), y = PART(v, 1), z = PART(v, 2);
        for (uint32_t i = 0; o.far > 0. && i < 27; i++) {
            const uint64_t key = CELL(x + i / 9 - 1, y + i / 3 % 3 - 1, z + i % 3 - 1);
            size_t a = 0, b = by.n;
            while (a < b) { const size_t mid = a + (b - a) / 2; if (by.p[mid].key < key) a = mid + 1; else b = mid; }
            for (; a < by.n && by.p[a].key == key; a++) { const double d = dlen(dsub(AT(e->at, by.p[a].v), AT(e->at, v))); if (d < o.far) o = (Off){d, by.p[a].v}; }
        }
        PUSH(own, out, o);
    }
    #undef CELL
    #undef PART
    return out;
}
Why edit_move(Edit *w) {
    EditMesh *e = w->e;
    const EditStep *s = w->s;
    EditNet n;
    EditPick p;
    Why why = chosen(w, &n, &p, ANY_KIND);
    if (why) return why;
    const Flags points = edit_points_of(w->own, e, &n, &p);
    called(w, &n, &p);
    // Turned and sized about its own middle, or each lot of it about its own.
    Ids lot = {0};
    uint32_t many = 1;
    if (s->each) many = lots(w->own, &n, &points, &lot);
    else for (size_t v = 0; v < points.n; v++) PUSH(w->own, lot, points.p[v] ? 0 : NONE);
    D3s lo = {0}, hi = {0};
    for (uint32_t i = 0; i < many; i++) { PUSH(w->own, lo, d3(INFINITY, INFINITY, INFINITY)); PUSH(w->own, hi, d3(-INFINITY, -INFINITY, -INFINITY)); }
    for (size_t v = 0; v < points.n; v++) {
        if (!points.p[v]) continue;
        D3 *a = &AT(lo, lot.p[v]), *b = &AT(hi, lot.p[v]);
        for (int k = 0; k < 3; k++) { a->c[k] = least(a->c[k], AT(e->at, v).c[k]); b->c[k] = most(b->c[k], AT(e->at, v).c[k]); }
    }
    const D3s normals = s->by != 0. ? edit_normals(w->own, e) : (D3s){0};
    const Offs off = s->soft > 0. ? away(w->own, e, &points, s->soft) : (Offs){0};
    D3s now = {0};
    for (uint32_t v = 0; v < e->at.n; v++) {
        const D3 at = AT(e->at, v);
        double much = AT(points, v) ? 1. : 0.;
        uint32_t l = AT(lot, v);
        if (!AT(points, v) && off.n && AT(off, v).far < s->soft) { const double t = 1. - AT(off, v).far / s->soft; much = t * t * (3. - 2. * t); l = AT(lot, AT(off, v).of); }
        if (much == 0.) { PUSH(w->own, now, at); continue; }
        const D3 mid = s->has_about ? s->about : dbetween(AT(lo, l), AT(hi, l), .5);
        D3 to = dadd(mid, put_by(&s->xf, dsub(at, mid)));
        if (s->by != 0.) to = dadd(to, dmul(AT(normals, v), s->by));
        PUSH(w->own, now, dbetween(at, to, much));
    }
    for (size_t v = 0; v < now.n; v++) e->at.p[v] = now.p[v];
    return NULL;
}
Why edit_slide(Edit *w) {
    EditMesh *e = w->e;
    const EditStep *s = w->s;
    EditNet n;
    EditPick p;
    Why why = chosen(w, &n, &p, ANY_KIND);
    if (why) return why;
    if (p.kind == FACES) return "it slides edges or points along the edges beside them, and these are faces: move(..) shifts them";
    const Flags points = edit_points_of(w->own, e, &n, &p);
    const D3 way = dway(s->way);
    typedef struct { uint32_t to; double good; } Best;
    LIST(Best, Bests);
    Bests best = {0};
    SIZED(w->own, best, e->at.n);
    FILL(best, ((Best){NONE, 0.}));
    for (size_t i = 0; i < n.e.n; i++) for (int k = 0; k < 2; k++) {
        const uint32_t v = k ? n.e.p[i].b : n.e.p[i].a, o = k ? n.e.p[i].a : n.e.p[i].b;
        if (!AT(points, v) || AT(points, o)) continue;
        const double d = ddot(dway(dsub(AT(e->at, o), AT(e->at, v))), way);
        if (d > AT(best, v).good) AT(best, v) = (Best){o, d};
    }
    double room = INFINITY;
    D3 tight = {{0., 0., 0.}};
    size_t moved = 0;
    for (uint32_t v = 0; v < points.n; v++) {
        if (!points.p[v] || AT(best, v).to == NONE || AT(best, v).good < .1) continue;
        const double d = dlen(dsub(AT(e->at, AT(best, v).to), AT(e->at, v)));
        moved++;
        if (d < room) { room = d; tight = AT(e->at, v); }
    }
    if (!moved) return edit_why(w->m, "no edge leads from these toward %s", edit_spot(w->own, way));
    if (s->by >= room * (1. - 1e-6)) return edit_why(w->m, "by=%g is farther than the edge goes at %s: less than %.4g", s->by, edit_spot(w->own, tight), room);
    called(w, &n, &p);
    for (uint32_t v = 0; v < points.n; v++) {
        if (!points.p[v] || AT(best, v).to == NONE || AT(best, v).good < .1) continue;
        AT(e->at, v) = dadd(AT(e->at, v), dmul(dway(dsub(AT(e->at, AT(best, v).to), AT(e->at, v))), s->by));
    }
    return NULL;
}
/// The plane that lies best among some points: by the outlines of the faces, or where there are none by what spreads least.
static D3 plane_of(const EditMesh *e, const EditPick *p, const Flags *points, D3 mid) {
    D3 way = {{0., 0., 0.}};
    if (p->kind == FACES) {
        for (uint32_t f = 0; f < e->f.n; f++) if (p->on.p[f]) way = dadd(way, edit_area(e, f));
        if (dlen(way) > 1e-12) return dway(way);
    }
    // The direction of least spread: the power method on what is left of the spread's inverse would do; three rounds of cross products over far pairs do as well.
    double a[3][3] = {{0}};
    for (size_t v = 0; v < points->n; v++) if (points->p[v]) { const D3 d = dsub(AT(e->at, v), mid); for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) a[i][j] += d.c[i] * d.c[j]; }
    const double all = a[0][0] + a[1][1] + a[2][2];
    D3 best = d3(0., 0., 1.);
    // all - a has the direction wanted as its largest: multiplied by itself till nothing else is left.
    double b[3][3];
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) b[i][j] = (i == j ? 1. : 0.) - (all > 0. ? a[i][j] / all : 0.);
    for (int round_ = 0; round_ < 40; round_++) {
        double c[3][3] = {{0}}, top = 0.;
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { for (int k = 0; k < 3; k++) c[i][j] += b[i][k] * b[k][j]; top = most(top, fabs(c[i][j])); }
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) b[i][j] = c[i][j] / most(top, 1e-300);
    }
    double long_ = 0.;
    for (int j = 0; j < 3; j++) { const D3 c = d3(b[0][j], b[1][j], b[2][j]); if (dlen(c) > long_) { long_ = dlen(c); best = c; } }
    return dway(best);
}
static D3 mean_of(const EditMesh *e, const Flags *points) {
    D3 sum = {{0., 0., 0.}};
    double many = 0.;
    for (size_t v = 0; v < points->n; v++) if (points->p[v]) { sum = dadd(sum, AT(e->at, v)); many += 1.; }
    return dmul(sum, 1. / most(many, 1.));
}
Why edit_flatten(Edit *w) {
    EditMesh *e = w->e;
    const EditStep *s = w->s;
    EditNet n;
    EditPick p;
    Why why = chosen(w, &n, &p, ANY_KIND);
    if (why) return why;
    const Flags points = edit_points_of(w->own, e, &n, &p);
    called(w, &n, &p);
    const D3 mid = mean_of(e, &points), way = s->has_way ? dway(s->way) : plane_of(e, &p, &points, mid);
    const double at = s->at.n ? s->at.p[0] : ddot(mid, way);
    for (size_t v = 0; v < points.n; v++) if (points.p[v]) e->at.p[v] = dadd(e->at.p[v], dmul(way, at - ddot(e->at.p[v], way)));
    return NULL;
}
Why edit_rounded(Edit *w) {
    EditMesh *e = w->e;
    const EditStep *s = w->s;
    EditNet n;
    EditPick p;
    Why why = chosen(w, &n, &p, ANY_KIND);
    if (why) return why;
    if (p.kind == POINTS) return "it takes faces, or edges that go once round, and these are points";
    EditSets rims = {0};
    Ids piece = {0};
    if (p.kind == FACES) {
        const uint32_t many = edit_pieces(w->own, e, &n, &p.on, false, &piece);
        for (uint32_t g = 0; g < many; g++) {
            const EditLoops l = edit_outline(w->own, e, &n, &piece, g);
            for (size_t i = 0; i < l.n; i++) { Ids r = {0}; for (size_t k = 0; k < l.p[i].n; k++) PUSH(w->own, r, AT(e->c, l.p[i].p[k])); PUSH(w->own, rims, r); }
        }
    } else {
        Ids to[2] = {{0}};
        for (int k = 0; k < 2; k++) { SIZED(w->own, to[k], e->at.n); FILL(to[k], NONE); }
        for (size_t i = 0; i < p.on.n; i++) {
            if (!p.on.p[i]) continue;
            const uint32_t v[2] = {n.e.p[i].a, n.e.p[i].b};
            for (int k = 0; k < 2; k++) {
                if (AT(to[0], v[k]) == NONE) AT(to[0], v[k]) = v[1 - k];
                else if (AT(to[1], v[k]) == NONE) AT(to[1], v[k]) = v[1 - k];
                else return edit_why(w->m, "more than two of these edges meet at %s: it takes edges that go once round", edit_spot(w->own, AT(e->at, v[k])));
            }
        }
        Flags seen = {0};
        SIZED(w->own, seen, e->at.n);
        FILL(seen, 0);
        for (uint32_t v = 0; v < e->at.n; v++) {
            if (AT(to[0], v) == NONE || AT(seen, v)) continue;
            Ids r = {0};
            uint32_t was = NONE, x = v;
            while (x != NONE && !AT(seen, x)) { AT(seen, x) = 1; PUSH(w->own, r, x); const uint32_t o = AT(to[0], x) != was ? AT(to[0], x) : AT(to[1], x); was = x; x = o; }
            if (x != v) return edit_why(w->m, "these edges do not go once round: they end at %s. loop=True goes on", edit_spot(w->own, AT(e->at, r.p[r.n - 1])));
            PUSH(w->own, rims, r);
        }
    }
    called(w, &n, &p);
    for (size_t i = 0; i < rims.n; i++) {
        const Ids *r = &rims.p[i];
        D3 mid = {{0., 0., 0.}}, way = {{0., 0., 0.}};
        double far = 0.;
        for (size_t k = 0; k < r->n; k++) mid = dadd(mid, dmul(AT(e->at, r->p[k]), 1. / (double)r->n));
        for (size_t k = 0; k < r->n; k++) way = dadd(way, dcross(dsub(AT(e->at, r->p[k]), mid), dsub(AT(e->at, r->p[(k + 1) % r->n]), mid)));
        way = dway(way);
        for (size_t k = 0; k < r->n; k++) { const D3 d = dsub(AT(e->at, r->p[k]), mid); far += dlen(dsub(d, dmul(way, ddot(d, way)))) / (double)r->n; }
        if (dlen(way) < .5 || !(far > 0.)) return edit_why(w->m, "what is at %s has no width to be made round", edit_spot(w->own, mid));
        const D3 x = frame_upright(way), y = dcross(way, x);
        // Even steps round, begun where all together turn least.
        double c = 0., q = 0.;
        for (size_t k = 0; k < r->n; k++) {
            const D3 d = dsub(AT(e->at, r->p[k]), mid);
            const double a = atan2(ddot(d, y), ddot(d, x)) - TAU64 * (double)k / (double)r->n;
            c += cos(a);
            q += sin(a);
        }
        const double first = atan2(q, c), size = s->size > 0. ? s->size : far;
        for (size_t k = 0; k < r->n; k++) { const double a = first + TAU64 * (double)k / (double)r->n; AT(e->at, r->p[k]) = dadd(mid, dadd(dmul(x, cos(a) * size), dmul(y, sin(a) * size))); }
    }
    return NULL;
}
Why edit_warp(Edit *w) {
    EditMesh *e = w->e;
    const EditStep *s = w->s;
    EditNet n;
    EditPick p;
    Why why = chosen(w, &n, &p, ANY_KIND);
    if (why) return why;
    const Flags points = edit_points_of(w->own, e, &n, &p);
    // As a solid's bend(), twist() and taper(), on those points alone.
    Mesh some = {0};
    for (size_t v = 0; v < points.n; v++) if (points.p[v]) PUSH(w->own, some.at, small(e->at.p[v]));
    const ShapeWarp how = {.how = s->warp, .amount = s->by, .axis = s->axis, .has_from = s->has_from, .has_to = s->has_to, .from = s->from, .to = s->until};
    why = solid_warped(w->own, &some, &how);
    if (why) return edit_why(w->m, "%s", why);
    called(w, &n, &p);
    size_t k = 0;
    for (size_t v = 0; v < points.n; v++) if (points.p[v]) e->at.p[v] = wide(AT(some.at, k++));
    return NULL;
}
