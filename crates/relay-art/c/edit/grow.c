// Drawn out, set in, copied, mirrored, and another mesh put beside.
#include "edit/in.h"

/// The points of one piece, and the place of each among them: good till the next piece is asked for.
typedef struct { Ids stamp, place, all; } Points;
static void points_in(Mem *own, const EditMesh *e, const Ids *faces, uint32_t which, Points *p) {
    while (p->stamp.n < e->at.n) { PUSH(own, p->stamp, NONE); PUSH(own, p->place, 0); }
    p->all = (Ids){0};
    for (size_t i = 0; i < faces->n; i++) for (uint32_t k = 0; k < AT(e->f, faces->p[i]).n; k++) {
        const uint32_t v = AT(e->c, AT(e->f, faces->p[i]).from + k);
        if (AT(p->stamp, v) == which) continue;
        AT(p->stamp, v) = which;
        AT(p->place, v) = (uint32_t)p->all.n;
        PUSH(own, p->all, v);
    }
}
/// Where each point of a piece goes so that each of its faces there moves by one along its own normal: straight out of a flat one, farther at an edge. What meets all of
/// them best where they cannot all have it.
static D3s lifts(Mem *own, const EditMesh *e, const Ids *faces, const Points *points) {
    typedef struct { double a[3][3], b[3]; } Sum;
    LIST(Sum, Sums);
    Sums sum = {0};
    D3s out = {0};
    SIZED(own, sum, points->all.n);
    FILL(sum, (Sum){0});
    for (size_t x = 0; x < faces->n; x++) {
        const EditFace *f = &AT(e->f, faces->p[x]);
        const D3 n = edit_normal(e, faces->p[x]);
        for (uint32_t k = 0; k < f->n; k++) {
            Sum *s = &AT(sum, AT(points->place, AT(e->c, f->from + k)));
            for (int i = 0; i < 3; i++) { s->b[i] += n.c[i]; for (int j = 0; j < 3; j++) s->a[i][j] += n.c[i] * n.c[j]; }
        }
    }
    for (size_t i = 0; i < sum.n; i++) {
        const Sum *s = &sum.p[i];
        D3 c[3], b = d3(s->b[0], s->b[1], s->b[2]);
        const double hold = 1e-7 * (s->a[0][0] + s->a[1][1] + s->a[2][2]);
        for (int j = 0; j < 3; j++) { c[j] = d3(s->a[0][j], s->a[1][j], s->a[2][j]); c[j].c[j] += hold; }
        const double det = ddot(c[0], dcross(c[1], c[2]));
        D3 to = det > 0. ? d3(ddot(b, dcross(c[1], c[2])) / det, ddot(c[0], dcross(b, c[2])) / det, ddot(c[0], dcross(c[1], b)) / det) : d3(0., 0., 0.);
        // At a very sharp corner no farther than thrice.
        if (dlen(to) > 3.) to = dmul(to, 3. / dlen(to));
        PUSH(own, out, to);
    }
    return out;
}
/// The middle of a piece and which way it looks, by how large its faces are.
static void middle_of(const EditMesh *e, const Ids *faces, D3 *at, D3 *way) {
    double much = 0.;
    *at = *way = d3(0., 0., 0.);
    for (size_t i = 0; i < faces->n; i++) {
        const D3 a = edit_area(e, faces->p[i]);
        *at = dadd(*at, dmul(edit_middle(e, faces->p[i]), dlen(a)));
        *way = dadd(*way, a);
        much += dlen(a);
    }
    *at = dmul(*at, 1. / most(much, 1e-300));
    *way = dway(*way);
}
/// The shortest turn from one way to another, put on a third.
static D3 swung(D3 v, D3 from, D3 to) {
    const D3 k = dcross(from, to);
    const double s = dlen(k), c = ddot(from, to);
    if (s < 1e-12) return c > 0. ? v : frame_turned(v, dway(frame_upright(from)), PI64);
    return frame_turned(v, dway(k), atan2(s, c));
}

/// One stage of what is drawn out: where each point of the piece is there, by its place in `points`.
static Why drawn(Edit *w, const Ids *faces, const Points *of, D3s *stages, size_t *many) {
    const Ids *points = &of->all;
    const EditStep *s = w->s;
    const EditMesh *e = w->e;
    D3 mid, face;
    middle_of(e, faces, &mid, &face);
    const size_t steps = s->n > 1 ? s->n : 1;
    if (!s->path.n) {
        // Out along the normals, or one way, in even steps; sized and turned more with each.
        const D3s lift = lifts(w->own, e, faces, of);
        const D3 way = s->has_way ? dway(s->way) : face;
        *many = steps;
        for (size_t k = 1; k <= steps; k++) {
            const double t = (double)k / (double)steps, size = 1. + (s->size - 1.) * t, turn = s->turn * t * PI64 / 180.;
            for (size_t i = 0; i < points->n; i++) {
                const D3 p = AT(e->at, points->p[i]), by = s->has_way ? way : AT(lift, i);
                D3 q = dsub(p, mid);
                if (turn != 0.) q = frame_turned(q, way, turn);
                PUSH(w->own, *stages, dadd(dadd(mid, dmul(q, size)), dmul(by, s->by * t)));
            }
        }
        return NULL;
    }
    // Along a path from its middle: each stage square to the way there, as wide as it was across a bend.
    D3s line = {0};
    PUSH(w->own, line, mid);
    for (size_t i = 0; i < s->path.n; i++) if (dlen(dsub(s->path.p[i], AT(line, line.n - 1))) > 1e-9) PUSH(w->own, line, s->path.p[i]);
    if (line.n < 2) return edit_why(w->m, "to=%s is where it is already", edit_spot(w->own, s->path.p[0]));
    if (steps > 1) line = curve_even(w->own, line, steps * (line.n - 1), false);
    *many = line.n - 1;
    const double all = curve_long(line, false);
    double run = 0.;
    D3 was = dlen(face) > .5 ? face : dway(dsub(line.p[1], line.p[0]));
    D3s at = {0};
    for (size_t i = 0; i < points->n; i++) PUSH(w->own, at, dsub(AT(e->at, points->p[i]), mid));
    for (size_t k = 1; k < line.n; k++) {
        const D3 in = dway(dsub(line.p[k], line.p[k - 1])), out = k + 1 < line.n ? dway(dsub(line.p[k + 1], line.p[k])) : in;
        D3 way = dadd(in, out);
        if (dlen(way) < 1e-3) return edit_why(w->m, "to= turns back on itself at %s", edit_spot(w->own, line.p[k]));
        way = dway(way);
        for (size_t i = 0; i < at.n; i++) at.p[i] = swung(at.p[i], was, way);
        was = way;
        run += dlen(dsub(line.p[k], line.p[k - 1]));
        const double t = run / all, size = 1. + (s->size - 1.) * t, turn = s->turn * t * PI64 / 180.;
        // In a bend the section lies in the mitre, and is so much wider across it.
        const D3 over = dsub(out, dmul(way, ddot(out, way)));
        const double wider = least(1. / most(ddot(in, way), .2), 3.);
        for (size_t i = 0; i < at.n; i++) {
            D3 q = at.p[i];
            if (turn != 0.) q = frame_turned(q, way, turn);
            if (dlen(over) > 1e-6) { const D3 x = dway(over); q = dadd(q, dmul(x, ddot(q, x) * (wider - 1.))); }
            PUSH(w->own, *stages, dadd(line.p[k], dmul(q, size)));
        }
    }
    return NULL;
}
/// Edges with one face: a new face on each, out of the old one's plane or one way.
static Why hemmed(Edit *w, const EditNet *n, const EditPick *p) {
    EditMesh *e = w->e;
    const EditStep *s = w->s;
    if (s->path.n) return "to= is for faces; edges go by= so far, way= such a way";
    for (size_t i = 0; i < p->on.n; i++) if (p->on.p[i] && AT(n->e, i).many != 1) return edit_why(w->m, "it draws out faces, or edges that are open; the edge at %s has a face on both sides", edit_spot(w->own, dbetween(AT(e->at, n->e.p[i].a), AT(e->at, n->e.p[i].b), .5)));
    D3s by = {0};
    Reals much = {0};
    Ids to = {0};
    SIZED(w->own, by, e->at.n); SIZED(w->own, much, e->at.n); SIZED(w->own, to, e->at.n);
    FILL(by, ((D3){{0., 0., 0.}})); FILL(much, 0.); FILL(to, NONE);
    const EditTitle title = edit_title(w, ""), side = edit_title(w, ".side");
    for (size_t i = 0; i < p->on.n; i++) {
        if (!p->on.p[i]) continue;
        const uint32_t c = n->e.p[i].c[0] == NONE ? n->e.p[i].c[1] : n->e.p[i].c[0], a = AT(e->c, c), b = AT(e->c, edit_next(e, n, c));
        const D3 out = s->has_way ? dway(s->way) : dcross(dway(dsub(AT(e->at, b), AT(e->at, a))), edit_normal(e, AT(n->face, c)));
        AT(by, a) = dadd(AT(by, a), out); AT(by, b) = dadd(AT(by, b), out);
        AT(much, a) += 1.; AT(much, b) += 1.;
    }
    const size_t points = by.n;
    for (uint32_t v = 0; v < points; v++) {
        if (AT(much, v) == 0.) continue;
        // Each edge as far as was asked, so a corner between two farther.
        const D3 mean = dmul(AT(by, v), 1. / AT(much, v));
        AT(to, v) = edit_point(w, dadd(AT(e->at, v), dmul(mean, s->by / most(ddot(mean, mean), .15))), v);
    }
    for (size_t i = 0; i < p->on.n; i++) {
        if (!p->on.p[i]) continue;
        const uint32_t c = n->e.p[i].c[0] == NONE ? n->e.p[i].c[1] : n->e.p[i].c[0], a = AT(e->c, c), b = AT(e->c, edit_next(e, n, c)), q[4] = {b, a, AT(to, a), AT(to, b)};
        const uint32_t f = edit_face(w, q, 4, AT(n->face, c));
        AT(e->f, f).label = 0;
        edit_call_face(w, f, side);
        edit_call_edge(w, q[2], q[3], title);
    }
    return NULL;
}
Why edit_extrude(Edit *w) {
    EditMesh *e = w->e;
    const EditNet n = edit_net(w->own, e);
    EditPick p;
    Why why = edit_pick(w->m, w->own, e, &n, &w->s->what, ANY_KIND, &p);
    if (why) return why;
    if (p.kind == POINTS) return "it takes faces, or open edges, and these are points";
    edit_forget(w);
    if (p.kind == EDGES) return hemmed(w, &n, &p);
    EditPieces all = edit_pieces(w->own, e, &n, &p.on, w->s->each);
    const uint32_t pieces = (uint32_t)all.faces.n;
    if (w->s->path.n && pieces > 1) {
        const char *at = "";
        for (uint32_t g = 0; g < pieces && g < 4; g++) { D3 mid, way; middle_of(e, &all.faces.p[g], &mid, &way); at = edit_why(w->own, "%s%s%s", at, g ? ", " : "", edit_spot(w->own, mid)); }
        return edit_why(w->m, "to= takes one place out to another, and these are %u apart from each other: at %s%s. near= takes one of them", pieces, at, pieces > 4 ? " .." : "");
    }
    const EditTitle cap = edit_title(w, ""), side = edit_title(w, ".side"), foot = edit_title(w, ".foot");
    // The names a face had stay with it where it goes; what is new is the step's.
    Points here = {0};
    for (uint32_t g = 0; g < pieces; g++) {
        const Ids *mine = &all.faces.p[g];
        points_in(w->own, e, mine, g, &here);
        const Ids points = here.all;
        const EditSets rims = edit_outline(w->own, e, &n, &all, g);
        if (!rims.n) return "these faces are all there is of the body: nothing is left for them to be drawn out of. Choose some of them, or move(.., by=) them all";
        D3s stages = {0};
        size_t many = 0;
        why = drawn(w, mine, &here, &stages, &many);
        if (why) return why;
        const uint32_t first = (uint32_t)e->at.n;
        for (size_t k = 0; k < many; k++) for (size_t i = 0; i < points.n; i++) (void)edit_point(w, AT(stages, k * points.n + i), points.p[i]);
        #define STAGE(k, v) ((k) ? first + (uint32_t)(((k) - 1) * points.n) + AT(here.place, v) : (v))
        for (size_t l = 0; l < rims.n; l++) for (size_t i = 0; i < rims.p[l].n; i++) {
            const uint32_t c = rims.p[l].p[i], a = AT(e->c, c), b = AT(e->c, edit_next(e, &n, c));
            float crease;
            const uint32_t label = edit_marked(e, &n, AT(n.edge, c), &crease);
            for (size_t k = 0; k < many; k++) {
                const uint32_t q[4] = {STAGE(k, a), STAGE(k, b), STAGE(k + 1, b), STAGE(k + 1, a)}, f = edit_face(w, q, 4, AT(n.face, c));
                AT(e->f, f).label = 0;
                edit_call_face(w, f, side);
            }
            edit_call_edge(w, a, b, foot);
            edit_mark(w, STAGE(many, a), STAGE(many, b), label, crease);
        }
        for (size_t i = 0; i < mine->n; i++) {
            Ids now = {0};
            const uint32_t f = mine->p[i];
            const EditFace x = AT(e->f, f);
            for (uint32_t k = 0; k < x.n; k++) {
                const uint32_t c = x.from + k, v = AT(e->c, c), o = AT(e->c, edit_next(e, &n, c));
                float crease;
                const uint32_t label = edit_marked(e, &n, AT(n.edge, c), &crease);
                edit_mark(w, STAGE(many, v), STAGE(many, o), label, crease);
                PUSH(w->own, now, STAGE(many, v));
            }
            edit_reface(w, f, now.p, now.n);
            edit_call_face(w, f, cap);
        }
        #undef STAGE
    }
    return NULL;
}

// ---- set in
/// How far the point between two edges of an outline goes for each to be one farther in. `u`, `v`: the edges' ways, `n`, `m`: their faces' normals.
static D3 inward(D3 u, D3 v, D3 n, D3 m) {
    const D3 a = dway(dcross(n, u)), b = dway(dcross(m, v)), s = dadd(a, b);
    const double k = 1. + ddot(a, b);
    return k > .08 ? dmul(s, 1. / k) : dmul(dway(dsub(v, u)), 3.);
}
/// A point of an outline on its way in: where it is and goes, and the edge after it, its way and the normal of its face.
typedef struct { D3 at, by, way, out; uint32_t id; } Post;
LIST(Post, Posts);
static double off_line(D3 p, D3 a, D3 b) {
    const D3 way = dsub(b, a);
    return dlen(dsub(p, dadd(a, dmul(way, within(ddot(dsub(p, a), way) / most(ddot(way, way), 1e-300), 0., 1.)))));
}
/// Whether an outline set in, edges of two points each, comes nearer than `by` to some of the one it came from: two parts of that have met. Where.
static bool crowded(const D3s *in, const D3s *out, double by, D3 *where) {
    for (size_t i = 0; i + 1 < in->n; i += 2) for (size_t j = 0; j + 1 < out->n; j += 2)
        if (off_line(in->p[i], out->p[j], out->p[j + 1]) < by || off_line(out->p[j], in->p[i], in->p[i + 1]) < by) { *where = in->p[i]; return true; }
    return false;
}
Why edit_inset(Edit *w) {
    EditMesh *e = w->e;
    const EditStep *s = w->s;
    const EditNet n = edit_net(w->own, e);
    EditPick p;
    Why why = edit_pick(w->m, w->own, e, &n, &s->what, FACES, &p);
    if (why) return why;
    edit_forget(w);
    Ids to = {0};
    EditPieces all = edit_pieces(w->own, e, &n, &p.on, s->each);
    const uint32_t pieces = (uint32_t)all.faces.n;
    const EditTitle in = edit_title(w, ""), ring = edit_title(w, ".ring");
    SIZED(w->own, to, e->at.n);
    double room = INFINITY;
    D3 tight = {{0., 0., 0.}};
    Points here = {0};
    for (uint32_t g = 0; g < pieces; g++) {
        const Ids *mine = &all.faces.p[g];
        const EditSets rims = edit_outline(w->own, e, &n, &all, g);
        if (!rims.n) return "these faces are all there is of the body, they have no outline to be set in from";
        points_in(w->own, e, mine, g, &here);
        for (size_t i = 0; i < here.all.n; i++) AT(to, here.all.p[i]) = here.all.p[i];
        D3s inner = {0}, outer = {0};
        for (size_t l = 0; l < rims.n; l++) {
            const Ids *r = &rims.p[l];
            D3s by = {0};
            Ids now = {0};
            for (size_t i = 0; i < r->n; i++) {
                const uint32_t c = AT(*r, i), was = AT(*r, (i + r->n - 1) % r->n), v = AT(e->c, c);
                const D3 at = AT(e->at, v), u = dway(dsub(at, AT(e->at, AT(e->c, was)))), x = dway(dsub(AT(e->at, AT(e->c, edit_next(e, &n, c))), at));
                D3 d = inward(u, x, edit_normal(e, AT(n.face, was)), edit_normal(e, AT(n.face, c)));
                // With one edge of the piece leading in from here it goes along that, and stays on the form.
                uint32_t lead = NONE, leads = 0, k = edit_next(e, &n, was);
                for (uint32_t turn = 0; k != c && turn < 64; turn++) { lead = AT(e->c, edit_next(e, &n, k)); leads++; k = edit_twin(&n, k); if (k == NONE) break; k = edit_next(e, &n, k); }
                if (leads == 1) {
                    const D3 along = dway(dsub(AT(e->at, lead), at)), a = dway(dcross(edit_normal(e, AT(n.face, was)), u)), b = dway(dcross(edit_normal(e, AT(n.face, c)), x));
                    const double gain = (ddot(along, a) + ddot(along, b)) * .5;
                    if (gain > .3) { d = dmul(along, 1. / gain); const double far = dlen(dsub(AT(e->at, lead), at)) * gain; if (far < room) { room = far; tight = at; } }
                }
                PUSH(w->own, by, d);
            }
            // Each edge goes in by as much; one that has come to nothing on the way is gone, and the two beside it meet.
            Posts post = {0};
            for (size_t i = 0; i < r->n; i++) {
                const uint32_t c = AT(*r, i), v = AT(e->c, c);
                PUSH(w->own, post, (Post){AT(e->at, v), AT(by, i), dway(dsub(AT(e->at, AT(e->c, edit_next(e, &n, c))), AT(e->at, v))), edit_normal(e, AT(n.face, c)), (uint32_t)i});
            }
            Ids at = {0};                       // by point of the rim: the post it goes with
            for (uint32_t i = 0; i < r->n; i++) PUSH(w->own, at, i);
            for (double gone = 0.; gone < s->by; ) {
                double next = s->by - gone;
                size_t least_ = SIZE_MAX;
                for (size_t i = 0; i < post.n; i++) {
                    const Post *a = &post.p[i], *b = &post.p[(i + 1) % post.n];
                    const double long_ = ddot(dsub(b->at, a->at), a->way), shrinks = ddot(dsub(a->by, b->by), a->way);
                    if (shrinks > 1e-9 && long_ / shrinks < next * (1. + 1e-6)) { next = most(long_ / shrinks, 0.); least_ = i; }
                }
                gone += next;
                if (least_ != SIZE_MAX && post.n < 4) { if (gone < room) { room = gone; tight = post.p[least_].at; } break; }
                for (size_t i = 0; i < post.n; i++) post.p[i].at = dadd(post.p[i].at, dmul(post.p[i].by, next));
                if (least_ == SIZE_MAX) break;
                const size_t j = (least_ + 1) % post.n, i = least_, before = (i + post.n - 1) % post.n;
                Post *a = &AT(post, i);
                const Post b = AT(post, j);
                for (size_t k = 0; k < at.n; k++) if (at.p[k] == b.id) at.p[k] = a->id;
                a->at = dbetween(a->at, b.at, .5);
                a->way = b.way;
                a->out = b.out;
                a->by = inward(AT(post, before).way, b.way, AT(post, before).out, b.out);
                for (size_t k = j; k + 1 < post.n; k++) post.p[k] = post.p[k + 1];
                post.n--;
            }
            if (s->by >= room * (1. - 1e-6)) continue;
            Ids point = {0};
            SIZED(w->own, point, r->n);
            for (size_t i = 0; i < post.n; i++) {
                AT(point, post.p[i].id) = edit_point(w, post.p[i].at, AT(e->c, AT(*r, post.p[i].id)));
                PUSH(w->own, inner, post.p[i].at);
                PUSH(w->own, inner, post.p[(i + 1) % post.n].at);
            }
            for (size_t i = 0; i < r->n; i++) {
                const uint32_t o = AT(point, AT(at, i));
                PUSH(w->own, now, o);
                AT(to, AT(e->c, AT(*r, i))) = o;
                PUSH(w->own, outer, AT(e->at, AT(e->c, AT(*r, i))));
                PUSH(w->own, outer, AT(e->at, AT(e->c, AT(*r, (i + 1) % r->n))));
            }
            for (size_t i = 0; i < r->n; i++) {
                const size_t j = (i + 1) % r->n;
                const uint32_t c = AT(*r, i), q[4] = {AT(e->c, c), AT(e->c, AT(*r, j)), AT(now, j), AT(now, i)}, f = edit_face(w, q, 4, AT(n.face, c));
                edit_call_face(w, f, ring);
            }
        }
        // Two parts of an outline that have met: across a neck, or a hole's with the one round it.
        D3 mid, face;
        middle_of(e, mine, &mid, &face);
        bool flat = inner.n < 4000;
        for (size_t i = 0; i < mine->n && flat; i++) flat = ddot(edit_normal(e, mine->p[i]), face) > .999;
        if (flat && crowded(&inner, &outer, s->by * .99, &tight)) return edit_why(w->m, "set in by %g the outline runs into itself at %s: less, or slice() it there first", s->by, edit_spot(w->own, tight));
        for (size_t i = 0; i < mine->n; i++) {
            Ids now = {0};
            const uint32_t f = mine->p[i];
            const EditFace x = AT(e->f, f);
            for (uint32_t k = 0; k < x.n; k++) {
                const uint32_t c = x.from + k, v = AT(e->c, c), o = AT(e->c, edit_next(e, &n, c)), t = edit_twin(&n, c);
                PUSH(w->own, now, AT(to, v));
                if (t == NONE || AT(all.of, AT(n.face, t)) != g) continue;
                float crease;
                const uint32_t label = edit_marked(e, &n, AT(n.edge, c), &crease);
                edit_mark(w, AT(to, v), AT(to, o), label, crease);
            }
            edit_reface(w, f, now.p, now.n);
            edit_call_face(w, f, in);
        }
    }
    if (s->by >= room * (1. - 1e-6)) return edit_why(w->m, "%g is wider than there is room for: less than %.4g, or it closes up at %s", s->by, room, edit_spot(w->own, tight));
    if (s->deep == 0.) return NULL;
    // Then down, with walls: what an extrude() of what was just set in would do.
    edit_settle(w);
    // Deeper than all of a closed thing is long: out on its other side, and inside out from there.
    const EditNet whole = edit_net(w->own, e);
    bool closed = true;
    D3 lo = d3(INFINITY, INFINITY, INFINITY), hi = d3(-INFINITY, -INFINITY, -INFINITY);
    for (uint32_t c = 0; c < e->c.n && s->deep > 0. && closed; c++) closed = edit_twin(&whole, c) != NONE;
    for (size_t i = 0; i < e->at.n; i++) for (size_t k = 0; k < 3; k++) { lo.c[k] = least(lo.c[k], e->at.p[i].c[k]); hi.c[k] = most(hi.c[k], e->at.p[i].c[k]); }
    if (closed && s->deep > dlen(dsub(hi, lo))) return edit_why(w->m, "deep=%g goes out on the other side: all of it is %.3g by %.3g by %.3g m", s->deep, hi.c[0] - lo.c[0], hi.c[1] - lo.c[1], hi.c[2] - lo.c[2]);
    static const char *const LAST[1] = {"last"};
    EditStep then = {.is = EDIT_EXTRUDE, .what = {.of = {(const char **)(uintptr_t)LAST, 1, 1}}, .by = -s->deep, .size = 1., .each = s->each};
    const uint32_t had = s->name ? edit_named(w->m, e, s->name) : NONE;
    Edit more = {w->m, w->own, e, &then};
    why = edit_extrude(&more);
    if (why) return why;
    // Its own name is on the bottom still; the walls get theirs.
    if (had != NONE) {
        const uint32_t wall = edit_named(w->m, e, edit_why(w->own, "%s.side", s->name)), was = edit_named(w->m, e, "last.side");
        for (size_t f = 0; f < e->f.n; f++) if (edit_has(e, e->f.p[f].label, was)) e->f.p[f].label = edit_label(w->m, e, e->f.p[f].label, wall);
    }
    return NULL;
}

// ---- copies
Why edit_array(Edit *w) {
    EditMesh *e = w->e;
    const EditStep *s = w->s;
    const EditNet n = edit_net(w->own, e);
    EditPick p;
    Why why = edit_pick(w->m, w->own, e, &n, &s->what, FACES, &p);
    if (why) return why;
    if ((double)s->n * (double)p.n > 4e6) return edit_why(w->m, "%u copies of %zu faces are more than it makes", s->n, p.n);
    edit_forget(w);
    const EditTitle title = edit_title(w, "");
    const EditPick of = {.kind = FACES, .on = p.on};
    const Flags points = edit_points_of(w->own, e, &n, &of);
    const size_t faces = e->f.n, had = e->at.n;
    const bool turned = xf_size(&s->xf) < 0.;
    Xf by = s->xf;
    Ids to = {0};
    SIZED(w->own, to, had);
    for (uint32_t k = 1; k < s->n; k++, by = xf_after(&s->xf, &by)) {
        for (uint32_t v = 0; v < had; v++) {
            if (!AT(points, v)) continue;
            const D3 a = AT(e->at, v);
            D3 q;
            for (int r = 0; r < 3; r++) q.c[r] = by.m[r][0] * a.c[0] + by.m[r][1] * a.c[1] + by.m[r][2] * a.c[2] + by.m[r][3];
            AT(to, v) = edit_point(w, q, v);
        }
        for (uint32_t f = 0; f < faces; f++) {
            if (!AT(p.on, f)) continue;
            Ids now = {0};
            const EditFace x = AT(e->f, f);
            for (uint32_t i = 0; i < x.n; i++) {
                const uint32_t c = x.from + (turned && k % 2 ? x.n - 1 - i : i);
                PUSH(w->own, now, AT(to, AT(e->c, c)));
                float crease;
                const uint32_t label = edit_marked(e, &n, AT(n.edge, x.from + i), &crease);
                edit_mark(w, AT(to, AT(e->c, x.from + i)), AT(to, AT(e->c, edit_next(e, &n, x.from + i))), label, crease);
            }
            edit_call_face(w, edit_face(w, now.p, now.n, f), title);
        }
    }
    return NULL;
}
Why edit_add(Edit *w) {
    EditMesh *e = w->e;
    const EditMesh *o = w->s->with;
    if (!o) return "there is nothing to add";
    edit_forget(w);
    const EditTitle title = edit_title(w, "");
    const uint32_t first = (uint32_t)e->at.n;
    // Its names are its own still, behind this step's where it has one: "arm.hand".
    Ids label = {0}, name = {0};
    for (size_t i = 0; i < o->names.n; i++) {
        const char *x = o->names.p[i];
        const bool last = !strncmp(x, "last", 4) && (!x[4] || x[4] == '.');
        PUSH(w->own, name, last ? NONE : edit_named(w->m, e, w->s->name ? edit_why(w->own, "%s.%s", w->s->name, x) : x));
    }
    for (size_t i = 0; i < o->sets.n; i++) {
        uint32_t l = 0;
        for (size_t k = 0; k < o->sets.p[i].n; k++) { const uint32_t x = AT(name, o->sets.p[i].p[k]); if (x != NONE) l = edit_label(w->m, e, l, x); }
        PUSH(w->own, label, l);
    }
    for (size_t i = 0; i < o->at.n; i++) {
        const uint32_t v = edit_point(w, o->at.p[i], NONE);
        AT(e->label, v) = AT(label, o->label.p[i]);
    }
    for (size_t l = 0; l < o->layers.n; l++) {
        EditLayer *to = NULL;
        for (size_t k = 0; k < e->layers.n; k++) if (!strcmp(e->layers.p[k].name, o->layers.p[l].name)) to = &e->layers.p[k];
        if (!to) {
            EditLayer more = {.name = edit_why(w->m, "%s", o->layers.p[l].name)};
            for (size_t i = 0; i < e->at.n; i++) PUSH(w->m, more.v, 0.f);
            PUSH(w->m, e->layers, more);
            to = &e->layers.p[e->layers.n - 1];
        }
        for (size_t i = 0; i < o->at.n; i++) AT(to->v, first + i) = AT(o->layers.p[l].v, i);
    }
    for (size_t f = 0; f < o->f.n; f++) {
        const EditFace x = o->f.p[f];
        Ids now = {0};
        for (uint32_t k = 0; k < x.n; k++) PUSH(w->own, now, first + AT(o->c, x.from + k));
        const uint32_t g = edit_face(w, now.p, now.n, NONE);
        AT(e->f, g).wear = x.wear;
        AT(e->f, g).inner = x.inner;
        AT(e->f, g).label = AT(label, x.label);
        edit_call_face(w, g, title);
    }
    for (size_t i = 0; i < o->shown.n; i++) {
        const uint32_t x = AT(name, o->shown.p[i]);
        bool there = x == NONE;
        for (size_t k = 0; k < e->shown.n; k++) there |= e->shown.p[k] == x;
        if (!there && e->shown.n < 12) PUSH(w->m, e->shown, x);
    }
    for (size_t i = 0; i < o->e.n; i++) edit_mark(w, first + o->e.p[i].a, first + o->e.p[i].b, AT(label, o->e.p[i].label), o->e.p[i].crease);
    return NULL;
}
Why edit_mirror(Edit *w) {
    EditMesh *e = w->e;
    const EditStep *s = w->s;
    const double at = s->at.n ? s->at.p[0] : 0., eps = most(edit_span(e) * 1e-6, 1e-9);
    const uint32_t x = s->axis;
    Flags all = {0};
    SIZED(w->own, all, e->f.n);
    FILL(all, 1);
    D3 way = {{0., 0., 0.}};
    way.c[x] = 1.;
    size_t cuts;
    const EditTitle none = {NONE, NONE};
    Why why = edit_sliced(w, &all, way, at, none, &cuts);
    if (why) return why;
    edit_settle(w);
    for (size_t v = 0; v < e->at.n; v++) if (fabs(e->at.p[v].c[x] - at) <= eps) e->at.p[v].c[x] = at;
    size_t left = 0;
    for (uint32_t f = 0; f < e->f.n; f++) {
        const double off = edit_middle(e, f).c[x] - at;
        // A face that lies in the mirror would lie between the two halves.
        if (fabs(off) <= eps || (off > 0.) != s->above) edit_reface(w, f, NULL, 0); else left++;
    }
    if (!left) return edit_why(w->m, "nothing of it lies on the %s side of %c = %g; keep=\"%s\" takes the other", s->above ? "+" : "-", "xyz"[x], at, s->above ? "-" : "+");
    edit_settle(w);
    const EditNet n = edit_net(w->own, e);
    const size_t faces = e->f.n, had = e->at.n;
    Ids to = {0};
    for (uint32_t v = 0; v < had; v++) {
        D3 q = AT(e->at, v);
        if (q.c[x] == at) { PUSH(w->own, to, v); continue; }
        q.c[x] = 2. * at - q.c[x];
        PUSH(w->own, to, edit_point(w, q, v));
    }
    for (uint32_t f = 0; f < faces; f++) {
        Ids now = {0};
        const EditFace o = AT(e->f, f);
        for (uint32_t i = o.n; i-- > 0;) PUSH(w->own, now, AT(to, AT(e->c, o.from + i)));
        (void)edit_face(w, now.p, now.n, f);
    }
    const size_t marks = e->e.n;
    for (size_t i = 0; i < marks; i++) { const EditMark k = e->e.p[i]; edit_mark(w, AT(to, k.a), AT(to, k.b), k.label, k.crease); }
    (void)n;
    return NULL;
}
