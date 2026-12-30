// Some edges rounded or cut off, the rest left as they are. Each edge becomes a strip from one of its faces to the other; where edges meet, what is
// left between their strips is a patch of its own. Every section is the round that touches both faces: an arc drawn from its two ends and the edge
// itself, so that in a mitre, where the section is longer, it still fits what comes from the other side.
#include "edit/in.h"

/// Round a point, from edge to edge as its faces lie: `corner[i]` is the corner of face i there, `edge[i]` the edge before that face, `edge[i + 1]` the one after it.
/// Where the mesh ends the first and the last edge are of one face, and `open`.
typedef struct { Ids corner, edge; bool open; } Fan;
/// Where a corner of the old mesh goes: the points that stand there now, in the order of its face.
LIST(D3, Spots);
typedef struct {
    Edit *w;
    const EditNet *n;
    const Flags *on;
    double r;
    uint32_t seg;
    EditSets put;                           // by corner: the points it is now
    EditSets ends[2];                       // by edge, at its end a and at b: the points of its section there, from the face of c[0] to that of c[1]
    double room;
    D3 tight;
    EditTitle title;
} Bevel;

static Fan fan_at(Mem *own, const EditMesh *e, const EditNet *n, uint32_t start) {
    Fan f = {0};
    // Back to where the mesh ends, or once round.
    uint32_t c = start;
    for (size_t i = 0; i < 4096; i++) {
        const uint32_t t = edit_twin(n, c);         // the face on the other side of the edge that goes out
        if (t == NONE) { f.open = true; break; }
        c = edit_next(e, n, t);
        if (c == start) break;
    }
    // Now the other way, over the edge that comes in.
    const uint32_t first = c;
    PUSH(own, f.edge, AT(n->edge, c));
    for (size_t i = 0; i < 4096; i++) {
        PUSH(own, f.corner, c);
        const uint32_t in = edit_prev(e, n, c);
        PUSH(own, f.edge, AT(n->edge, in));
        const uint32_t t = edit_twin(n, in);
        if (t == NONE || t == first) break;
        c = t;
    }
    return f;
}
static D3 leaves(const EditMesh *e, const EditNet *n, uint32_t edge, uint32_t v) {
    const EditEdge *x = &AT(n->e, edge);
    return dsub(AT(e->at, x->a == v ? x->b : x->a), AT(e->at, v));
}
/// Into a face, square to one of its edges, from a point both have. `after`: the edge is the one after the face, that comes in.
static D3 across(const EditMesh *e, D3 along, uint32_t face, bool after) { const D3 d = dway(dcross(edit_normal(e, face), along)); return after ? dmul(d, -1.) : d; }

/// The points of a round from `p` to `q` about the corner `c`, `half` of its turn: 0 a line.
static D3 rounded(D3 p, D3 c, D3 q, double half, double t) {
    if (half < .01) return dbetween(p, q, t);
    half = least(half, 1.45);
    const double b = (2. * t - 1.) * half, s = (1. - cos(b) * cos(half)) / (sin(half) * sin(half)), d = sin(b) / sin(half);
    return dadd(dadd(dmul(p, (s - d) * .5), dmul(q, (s + d) * .5)), dmul(c, 1. - s));
}
static double half_turn(const EditMesh *e, const EditNet *n, uint32_t edge) {
    const EditEdge *x = &AT(n->e, edge);
    const D3 a = edit_normal(e, edit_face_at(n, x, 0)), b = edit_normal(e, edit_face_at(n, x, 1));
    return atan2(dlen(dcross(a, b)), ddot(a, b)) * .5;
}
/// A section between two points at one end of an edge: its points, `first` and `last` among them.
static Ids section(Bevel *b, uint32_t edge, uint32_t v, uint32_t first, uint32_t last) {
    Edit *w = b->w;
    EditMesh *e = w->e;
    Ids out = {0};
    PUSH(w->own, out, first);
    if (first == last) return out;
    const D3 o = AT(e->at, v), u = dway(leaves(e, b->n, edge, v)), p = AT(e->at, first), q = AT(e->at, last);
    const D3 c = dadd(o, dmul(u, (ddot(dsub(p, o), u) + ddot(dsub(q, o), u)) * .5));
    const double half = half_turn(e, b->n, edge);
    for (uint32_t k = 1; k < b->seg; k++) { const uint32_t x = edit_point(w, rounded(p, c, q, half, (double)k / (double)b->seg), v); PUSH(w->own, out, x); }
    PUSH(w->own, out, last);
    return out;
}
static Ids turned(Mem *own, const Ids *l) { Ids o = {0}; for (size_t i = l->n; i-- > 0;) PUSH(own, o, l->p[i]); return o; }
/// Keeps the section of an edge at one end; given as it runs round the point, from the face before the edge to the one after it.
static void keep(Bevel *b, uint32_t edge, uint32_t v, Ids l) {
    const EditEdge *x = &AT(b->n->e, edge);
    // Round a point the faces come as each one's edge that comes in is the next one's that goes out: the face after the edge runs it away from the point.
    // At a that is c[0], the first of what is asked for, so it is the other way round there.
    AT(b->ends[x->a == v ? 0 : 1], edge) = x->a == v ? turned(b->w->own, &l) : l;
}

/// What lies between the strips where three or more edges meet: rings, each with two points less on a side than the one round it, down to a middle.
static void patch(Bevel *b, uint32_t v, const EditSets *sides) {
    Edit *w = b->w;
    EditMesh *e = w->e;
    const size_t k = sides->n;
    Ids ring = {0};
    for (size_t i = 0; i < k; i++) for (size_t j = 0; j + 1 < sides->p[i].n; j++) PUSH(w->own, ring, sides->p[i].p[j]);
    uint32_t seg = b->seg;
    // The ball that lies nearest to its rim: what is within lies on that, moved as the rim is off it.
    D3 mid = d3(0., 0., 0.);
    for (size_t i = 0; i < ring.n; i++) mid = dadd(mid, AT(e->at, ring.p[i]));
    mid = dmul(mid, 1. / (double)ring.n);
    double a[4][5] = {{0}};
    for (size_t i = 0; i < ring.n; i++) {
        const D3 q = dsub(AT(e->at, ring.p[i]), mid);
        const double row[5] = {2. * q.c[0], 2. * q.c[1], 2. * q.c[2], b->r, ddot(q, q)};
        for (int r = 0; r < 4; r++) for (int c = 0; c < 5; c++) SPOT(SPOT(a, r), c) += SPOT(row, r) * SPOT(row, c);
    }
    double tilt = 0.;
    for (int r = 0; r < 4; r++) tilt = most(tilt, SPOT(SPOT(a, r), r));
    for (int r = 0; r < 4; r++) SPOT(SPOT(a, r), r) += tilt * 1e-9;
    for (int r = 0; r < 4; r++) {
        int at = r;
        for (int i = r + 1; i < 4; i++) if (fabs(SPOT(SPOT(a, i), r)) > fabs(SPOT(SPOT(a, at), r))) at = i;
        for (int c = 0; c < 5; c++) { const double t = SPOT(SPOT(a, r), c); SPOT(SPOT(a, r), c) = SPOT(SPOT(a, at), c); SPOT(SPOT(a, at), c) = t; }
        for (int i = 0; i < 4; i++) {
            if (i == r) continue;
            const double t = SPOT(SPOT(a, i), r) / SPOT(SPOT(a, r), r);
            for (int c = r; c < 5; c++) SPOT(SPOT(a, i), c) -= t * SPOT(SPOT(a, r), c);
        }
    }
    const D3 centre = d3(a[0][4] / a[0][0], a[1][4] / a[1][1], a[2][4] / a[2][2]);
    const double far = sqrt(most(a[3][4] / a[3][3] * b->r + ddot(centre, centre), 0.));
    // Flat, or as good as: no ball.
    const bool ball = isfinite(far) && far < 50. * b->r && far > 1e-3 * b->r;
    const D3s rim = ({ D3s l = {0}; for (size_t i = 0; i < ring.n; i++) PUSH(w->own, l, dsub(AT(e->at, ring.p[i]), mid)); l; });
    const uint32_t all = seg;
    while (seg >= 2) {
        // Each point of the next ring, by where it lies among the first: a side's place and how deep.
        const uint32_t less = seg - 2, step = (all - less) / 2;
        Ids in = {0};
        for (size_t i = 0; i < k; i++) for (uint32_t j = 0; j < (less ? less : 1); j++) {
            if (!less && i) { PUSH(w->own, in, in.p[0]); continue; }
            // Between the two sides that meet at the nearer corner: how far along one, how far along the other.
            D3 q = d3(0., 0., 0.);
            if (!less) {
                for (size_t x = 0; x < k; x++) q = dadd(q, dmul(AT(rim, x * all + all / 2), 1. / (double)k));
                D3 corner = d3(0., 0., 0.);
                for (size_t x = 0; x < k; x++) corner = dadd(corner, dmul(AT(rim, x * all), 1. / (double)k));
                q = dbetween(q, corner, k == 3 ? 1. / 3. : .5);
            } else {
                const D3 here = AT(rim, i * all + step + j), left = AT(rim, ((i + k - 1) % k) * all + all - step), right = AT(rim, ((i + 1) % k) * all + step);
                // Straight in from its side, towards the middle, as deep as its ring.
                D3 heart = d3(0., 0., 0.);
                for (size_t x = 0; x < rim.n; x++) heart = dadd(heart, dmul(rim.p[x], 1. / (double)rim.n));
                const double deep = 2. * (double)step / (double)all, along = (double)j / (double)less;
                const D3 inner = dbetween(left, right, along * (double)less / (double)all + (double)step / (double)all);
                q = dbetween(dbetween(here, inner, .5), dbetween(here, heart, deep), .6);
            }
            if (ball) {
                // What the rim is off the ball there, fading inward.
                D3 on = dsub(q, centre), off = d3(0., 0., 0.);
                double much = 0.;
                for (size_t x = 0; x < rim.n; x++) {
                    const D3 c = dsub(rim.p[x], centre);
                    const double d = 1. / most(ddot(dsub(rim.p[x], q), dsub(rim.p[x], q)), 1e-18 * b->r * b->r);
                    off = dadd(off, dmul(dsub(c, dmul(dway(c), far)), d * d));
                    much += d * d;
                }
                q = dadd(dadd(centre, dmul(dway(on), far)), dmul(off, 1. / much));
            }
            const uint32_t x = edit_point(w, dadd(mid, q), v);
            PUSH(w->own, in, x);
        }
        const size_t n = ring.n, m = less ? in.n : k;
        #define IN(i) AT(in, less ? (i) % m : 0)
        for (size_t i = 0; i < k; i++) {
            const size_t c = i * seg;
            const uint32_t q[4] = {AT(ring, c), AT(ring, (c + 1) % n), IN(i * less), AT(ring, (c + n - 1) % n)};
            edit_call_face(w, edit_face(w, q, 4, NONE), b->title);
            for (uint32_t j = 0; j < less; j++) {
                const uint32_t p[4] = {AT(ring, c + 1 + j), AT(ring, (c + 2 + j) % n), IN(i * less + j + 1), IN(i * less + j)};
                edit_call_face(w, edit_face(w, p, 4, NONE), b->title);
            }
        }
        #undef IN
        if (!less) return;
        ring = in;
        seg = less;
    }
    edit_call_face(w, edit_face(w, ring.p, ring.n, NONE), b->title);
}

/// How far from the point the new one between two chosen edges lies, or beside one: `r` from each.
static D3 between(D3 a, D3 b, double r) {
    const double k = 1. + ddot(a, b);
    return k > .05 ? dmul(dadd(a, b), r / k) : dmul(a, r);
}
static void at_point(Bevel *b, uint32_t v, uint32_t some, Flags *seen) {
    Edit *w = b->w;
    EditMesh *e = w->e;
    const EditNet *n = b->n;
    const Fan f = fan_at(w->own, e, n, some);
    const size_t faces = f.corner.n;
    for (size_t i = 0; i < faces; i++) AT(*seen, f.corner.p[i]) = 1;
    const D3 o = AT(e->at, v);
    Ids chosen = {0};                       // their places in f.edge; the last of a closed fan is the first again
    for (size_t i = 0; i < (f.open ? faces + 1 : faces); i++) if (AT(*b->on, AT(f.edge, i))) PUSH(w->own, chosen, (uint32_t)i);
    if (!chosen.n) return;
    #define FACE(i) AT(n->face, AT(f.corner, (i) % faces))
    #define EDGE(i) AT(f.edge, f.open ? (i) : (i) % faces)
    #define UNIT(i) dway(leaves(e, n, EDGE(i), v))
    // The gap after each chosen edge, up to the next: one point stands for all of it.
    const size_t gaps = f.open ? chosen.n + 1 : chosen.n;
    Ids gap = {0};
    // Edges between faces that lie as one, as those that only part the face round a hole, are none here: what goes along an edge goes along the first that is one.
    #define PARTS(i) (ddot(edit_normal(e, FACE((i) + faces - 1)), edit_normal(e, FACE(i))) > .999999)
    // One edge alone, others beside it: the point stays, but for the two edges next to it.
    if (chosen.n == 1 && !f.open) {
        const size_t c = AT(chosen, 0);
        if (faces < 3) { AT(b->ends[AT(n->e, EDGE(c)).a == v ? 0 : 1], EDGE(c)) = ({ Ids l = {0}; PUSH(w->own, l, v); l; }); return; }
        size_t on = 1, back = 1;
        while (on + 1 < faces && PARTS(c + on)) on++;
        while (back + 1 < faces && PARTS(c + faces - back)) back++;
        if (on + back >= faces) on = back = 1;
        const D3 u = UNIT(c), a = UNIT(c + on), z = UNIT(c + faces - back);
        const double sa = most(ddot(a, across(e, u, FACE(c), false)), .05), sz = most(ddot(z, across(e, u, FACE(c + faces - 1), true)), .05);
        const uint32_t p = edit_point(w, dadd(o, dmul(a, b->r / sa)), v), q = edit_point(w, dadd(o, dmul(z, b->r / sz)), v);
        const Ids arc = section(b, EDGE(c), v, q, p);
        keep(b, EDGE(c), v, arc);
        // The faces between the two: where they lie as one the round is cut out of them, and what parted them ends on it. Else the point stays.
        const size_t from = on, to = faces - back;
        bool one = true;
        for (size_t i = from + 1; i < to; i++) one = one && PARTS(c + i);
        size_t high = arc.n - 1;                                  // the round runs from q to p, the faces from p to q
        for (size_t i = 0; i < faces; i++) {
            Ids now = {0};
            // Out along the edge after the face, in along the one before it: the face comes to the point by the later edge.
            if (i < from) PUSH(w->own, now, p);
            else if (i >= to) PUSH(w->own, now, q);
            else if (one) {
                size_t low = 0;
                if (i + 1 < to) {
                    double best = -2.;
                    for (size_t k = 0; k <= high; k++) { const double d = ddot(dway(dsub(AT(e->at, arc.p[k]), o)), UNIT(c + i + 1)); if (d > best) { best = d; low = k; } }
                }
                for (size_t k = low; k <= high; k++) PUSH(w->own, now, arc.p[k]);
                high = low;
            } else {
                if (i + 1 == to) PUSH(w->own, now, q);
                PUSH(w->own, now, v);
                if (i == from) PUSH(w->own, now, p);
            }
            AT(b->put, AT(f.corner, (c + i) % faces)) = now;
        }
        if (!one) {                         // the round's end, shut toward the point that stays
            Ids shut = {0};
            for (size_t k = 0; k < arc.n; k++) PUSH(w->own, shut, arc.p[k]);
            PUSH(w->own, shut, v);
            edit_call_face(w, edit_face(w, shut.p, shut.n, NONE), b->title);
        }
        return;
    }
    for (size_t g = 0; g < gaps; g++) {
        // From chosen edge `i` to `j`; an open fan has one before its first and one after its last.
        const bool from_rim = f.open && g == 0, to_rim = f.open && g == gaps - 1;
        const size_t i = from_rim ? 0 : AT(chosen, f.open ? g - 1 : g), j = to_rim ? faces : AT(chosen, f.open ? g : (g + 1) % chosen.n) + (!f.open && g + 1 == chosen.n ? faces : 0);
        if (i == j) { PUSH(w->own, gap, NONE); continue; }          // the rim itself is chosen, which has but one face: not asked for (edit_bevel)
        D3 d;
        if (from_rim || to_rim) {
            const D3 u = UNIT(from_rim ? j : i), in = from_rim ? across(e, u, FACE(j - 1), true) : across(e, u, FACE(i), false), side = UNIT(from_rim ? j - 1 : i + 1);
            d = j - i == 1 ? dmul(side, b->r / most(ddot(side, in), .05)) : dmul(in, b->r);
        } else {
            const D3 a = across(e, UNIT(i), FACE(i), false), z = across(e, UNIT(j), FACE(j - 1), true);
            size_t real = 0, which = 0;
            for (size_t k = i + 1; k < j; k++) if (!PARTS(k)) { real++; which = k; }
            if (real == 1) {                // down the one edge between them, which both faces have
                const D3 s = UNIT(which);
                const double gain = (ddot(s, a) + ddot(s, z)) * .5, same = ddot(edit_normal(e, FACE(which - 1)), edit_normal(e, FACE(which)));
                // Where the two are as good as flat and it goes off aslant, the edge may turn.
                d = gain > .1 && (gain > .5 || same < .94) ? dmul(s, b->r / gain) : between(a, z, b->r);
            } else d = between(a, z, b->r);
        }
        PUSH(w->own, gap, edit_point(w, dadd(o, d), v));
        for (size_t k = i; k < j; k++) { Ids now = {0}; PUSH(w->own, now, AT(gap, g)); AT(b->put, AT(f.corner, k % faces)) = now; }
    }
    EditSets sides = {0};
    for (size_t c = 0; c < chosen.n; c++) {
        const uint32_t before = AT(gap, f.open ? c : (c + gaps - 1) % gaps), after = AT(gap, f.open ? c + 1 : c), edge = EDGE(AT(chosen, c));
        // Two that go on into one another have one section between them, half of each.
        if (!f.open && chosen.n == 2 && c == 1) {
            Ids l = AT(sides, 0), back = turned(w->own, &l);
            const D3 p = AT(e->at, before), q = AT(e->at, after), u = dway(leaves(e, n, edge, v)), at = dadd(o, dmul(u, (ddot(dsub(p, o), u) + ddot(dsub(q, o), u)) * .5));
            const double half = half_turn(e, n, edge);
            for (uint32_t k = 1; k < b->seg; k++) { const uint32_t x = AT(back, k); AT(e->at, x) = dbetween(AT(e->at, x), rounded(p, at, q, half, (double)k / (double)b->seg), .5); }
            keep(b, edge, v, back);
            continue;
        }
        const Ids l = section(b, edge, v, before, after);
        PUSH(w->own, sides, l);
        keep(b, edge, v, l);
    }
    if (!f.open && chosen.n > 2) patch(b, v, &sides);
    if (f.open && chosen.n > 1) {           // at the mesh's own rim: one face, straight along that
        Ids flat = {0};
        for (size_t i = 0; i < sides.n; i++) for (size_t k = i ? 1 : 0; k < sides.p[i].n; k++) PUSH(w->own, flat, sides.p[i].p[k]);
        edit_call_face(w, edit_face(w, flat.p, flat.n, NONE), b->title);
    }
    #undef PARTS
    #undef FACE
    #undef EDGE
    #undef UNIT
}

Why edit_bevel(Edit *w) {
    EditMesh *e = w->e;
    const EditStep *s = w->s;
    const EditNet n = edit_net(w->own, e);
    EditPick p;
    Why why = edit_pick(w->m, w->own, e, &n, &s->what, EDGES, &p);
    if (why) return why;
    size_t flat = 0, open = 0;
    for (uint32_t i = 0; i < p.on.n; i++) {
        if (!p.on.p[i]) continue;
        // Between two faces as good as flat there is nothing to round.
        if (n.e.p[i].many != 2 || edit_face_at(&n, &n.e.p[i], 0) == NONE || edit_face_at(&n, &n.e.p[i], 1) == NONE) { p.on.p[i] = 0; open++; }
        else if (half_turn(e, &n, i) < .0087) { p.on.p[i] = 0; flat++; }
    }
    if (open + flat == p.n) return edit_why(w->m, "of the %zu edges chosen %zu lie flat and %zu have not two faces: nothing to round", p.n, flat, open);
    edit_forget(w);
    Bevel b = {.w = w, .n = &n, .on = &p.on, .r = s->by, .seg = s->n ? s->n : 1, .room = INFINITY, .title = edit_title(w, "")};
    SIZED(w->own, b.put, e->c.n); SIZED(w->own, b.ends[0], n.e.n); SIZED(w->own, b.ends[1], n.e.n);
    FILL(b.put, (Ids){0}); FILL(b.ends[0], (Ids){0}); FILL(b.ends[1], (Ids){0});
    const size_t faces = e->f.n;
    // By corner: where two parts of it touch in a point each has its own turn.
    Flags seen = {0};
    SIZED(w->own, seen, e->c.n);
    FILL(seen, 0);
    for (size_t f = 0; f < faces; f++) for (uint32_t k = 0; k < AT(e->f, f).n; k++) {
        const uint32_t c = AT(e->f, f).from + k, v = AT(e->c, c);
        const uint32_t in = edit_prev(e, &n, c);
        if (AT(seen, c) || !(AT(p.on, AT(n.edge, c)) || AT(p.on, AT(n.edge, in)))) continue;
        at_point(&b, v, c, &seen);
    }
    // Each old face with its corners where they went; an edge of it that has turned round was too short.
    for (uint32_t f = 0; f < faces; f++) {
        const EditFace x = AT(e->f, f);
        Ids now = {0};
        bool any = false;
        for (uint32_t k = 0; k < x.n; k++) {
            const uint32_t c = x.from + k, c2 = x.from + (k + 1) % x.n;
            const Ids *l = &AT(b.put, c), *l2 = &AT(b.put, c2);
            const uint32_t a = AT(e->c, c), z = AT(e->c, c2), a2 = l->n ? l->p[l->n - 1] : a, z2 = l2->n ? l2->p[0] : z;
            const D3 was = dsub(AT(e->at, z), AT(e->at, a)), is = dsub(AT(e->at, z2), AT(e->at, a2));
            const double left = ddot(is, dway(was)), whole_ = dlen(was);
            if (left < whole_ - 1e-12 * whole_ && whole_ / (whole_ - left) * b.r < b.room) { b.room = whole_ / (whole_ - left) * b.r; b.tight = dbetween(AT(e->at, a), AT(e->at, z), .5); }
            if (l->n) { any = true; for (size_t i = 0; i < l->n; i++) PUSH(w->own, now, l->p[i]); } else PUSH(w->own, now, a);
            float crease;
            const uint32_t label = edit_marked(e, &n, AT(n.edge, c), &crease);
            if (!AT(p.on, AT(n.edge, c))) edit_mark(w, a2, z2, label, crease);
        }
        if (any) edit_reface(w, f, now.p, now.n);
    }
    if (b.r > b.room * (1. - 1e-6)) return edit_why(w->m, "r=%g is more than there is room for: less than %.4g, or the edge at %s is used up%s", b.r, b.room, edit_spot(w->own, b.tight),
        b.r > 4. * b.room ? "; weld(r=) first makes one of points that near, and a soft seam between two round bodies is a.blend(b, r=) of the solids" : "");
    for (uint32_t i = 0; i < p.on.n; i++) {
        if (!p.on.p[i]) continue;
        const Ids *a = &AT(b.ends[0], i), *z = &AT(b.ends[1], i);
        const size_t many = a->n > 1 || z->n > 1 ? b.seg : 0;
        // From the face that runs it from a to b over to the other.
        for (size_t k = 0; k < many; k++) {
            const uint32_t a0 = AT(*a, a->n > 1 ? k : 0), a1 = AT(*a, a->n > 1 ? k + 1 : 0), z0 = AT(*z, z->n > 1 ? k : 0), z1 = AT(*z, z->n > 1 ? k + 1 : 0), q[4] = {z0, a0, a1, z1};
            edit_call_face(w, edit_face(w, q, 4, NONE), b.title);
        }
    }
    // Rounded edges are where a thing is worn, as those of a solid are.
    for (size_t f = faces; f < e->f.n; f++) e->f.p[f].wear = 1.f;
    return NULL;
}
