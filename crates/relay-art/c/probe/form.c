// The shape of a file by itself: what is open, turned, thin, loose or in the way, and where.
#include <float.h>
#include <stdlib.h>
#include "base/sort.h"
#include "mesh/winding.h"
#include "probe/probe.h"

#define F(...) jot_fmt(m, __VA_ARGS__)
static float gap_to(const BvhNode *n, V3 p) { float d2 = 0.f; for (int k = 0; k < 3; k++) { const float d = mostf(mostf(n->lo.c[k] - p.c[k], p.c[k] - n->hi.c[k]), 0.f); d2 += d * d; } return d2; }
bool probe_near(const Bvh *b, V3 p, float far, ProbeLets lets, const void *of, Near *out) {
    uint32_t stack[128];
    size_t n = 0;
    float best = far * far;
    bool any = false;
    if (!b->nodes.n) return false;
    SPOT(stack, n) = 0; n++;
    while (n) {
        n--;
        const BvhNode *x = &AT(b->nodes, SPOT(stack, n));
        if (gap_to(x, p) > best) continue;
        for (uint32_t k = x->first; x->count && k < x->first + x->count; k++) {
            const uint32_t t = AT(b->order, k);
            if (lets && !lets(of, t)) continue;
            const V3 q = nearest_on(p, &AT(b->tris, t)), d = sub(q, p);
            const float d2 = dot(d, d);
            if (d2 < best || (!any && d2 <= best)) { best = d2; any = true; *out = (Near){sqrtf(d2), q, t}; }
        }
        if (x->count) continue;
        const float l = gap_to(&AT(b->nodes, x->first), p), r = gap_to(&AT(b->nodes, x->right), p);
        SPOT(stack, n) = l <= r ? x->right : x->first; n++;
        SPOT(stack, n) = l <= r ? x->first : x->right; n++;
    }
    return any;
}

static uint32_t top(Ids up, uint32_t v) { while (AT(up, v) != v) { AT(up, v) = AT(up, AT(up, v)); v = AT(up, v); } return v; }
static void tied(Ids up, uint32_t a, uint32_t b) { a = top(up, a); b = top(up, b); if (a != b) AT(up, a < b ? b : a) = a < b ? a : b; }
static Ids alone(Mem *m, size_t n) { Ids up = {0}; SIZED(m, up, n); for (size_t i = 0; i < n; i++) up.p[i] = (uint32_t)i; return up; }

typedef struct {
    Mem *m;
    const ProbeFile *f;
    ProbeForm *o;
    EdgeMap e;
    ProbeFinds *out;
    unsigned threads;
    float floor;                 // its lowest point
    V3s way;                     // of each triangle of o->mesh
} Work;
static uint32_t part_of(const Work *w, uint32_t t) { return AT(w->f->part, AT(w->o->tri, t)); }
static const ProbeMat *mat_of(const Work *w, uint32_t part) { const uint32_t i = AT(w->f->parts, part).mat; return i < w->f->mats.n ? &w->f->mats.p[i] : NULL; }
static Tri3 tri_of(const Mesh *s, size_t t) { Tri3 o; for (size_t k = 0; k < 3; k++) o.p[k] = AT(s->at, AT(s->corners, t * 3 + k)); return o; }
static V3 mid_of(const Tri3 *t) { return mul(add(add(t->p[0], t->p[1]), t->p[2]), 1.f / 3.f); }
static const char *many_of(Mem *m, const ProbeSpot *s) { return F("%u", s->many); }
static const char *long_of(Mem *m, const ProbeSpot *s) { return probe_mm(m, (double)s->much); }
static const char *also_of(Mem *m, const ProbeSpot *s) { (void)m; return s->also; }
static const char *through_of(Mem *m, const ProbeSpot *s) { return s->also ? F("%s, %s deep", s->also, probe_mm(m, (double)s->much)) : F("%s deep", probe_mm(m, (double)s->much)); }
static const char *round_of(Mem *m, const ProbeSpot *s) { return F("%s round", probe_mm(m, (double)s->much)); }
static ProbeFind *tell(Work *w, const char *check, bool error, const char *message, const char *fix, ProbeSpots at, const char *unit) {
    PUSH(w->m, *w->out, ((ProbeFind){check, error, message, fix, at, unit, false, {{0}, {0}, 0.f}}));
    return &AT(*w->out, w->out->n - 1);
}
/// For pictures: a line, a face, all faces of some pieces.
static void lined(const Work *w, ProbeMarks *to, V3 a, V3 b) { if (w->f->marked) { PUSH(w->m, to->lines, a); PUSH(w->m, to->lines, b); } }
static void faced(const Work *w, ProbeMarks *to, Tri3 t) { if (w->f->marked) PUSH(w->m, to->faces, t); }
static ProbeMarks pieces_marked(const Work *w, const Ids *which) {
    ProbeMarks o = {0};
    if (!w->f->marked || !which->n) return o;
    Flags is = {0};
    SIZED(w->m, is, w->o->pieces.n);
    FILL(is, 0);
    for (size_t i = 0; i < which->n; i++) AT(is, which->p[i]) = 1;
    for (size_t t = 0; t < w->o->piece.n; t++) if (AT(is, w->o->piece.p[t])) PUSH(w->m, o.faces, tri_of(&w->o->mesh, t));
    return o;
}
/// Most lines have a count and the places it is at.
static void counted(Work *w, const char *check, bool error, const ProbeSpots *l, const char *what, const char *fix, ProbeMarks marks) {
    Mem *m = w->m;
    size_t many = 0;
    for (size_t i = 0; i < l->n; i++) many += l->p[i].many;
    if (!many) return;
    const ProbeSpots g = probe_grouped(m, l, w->o->big * 0.08f);
    ProbeFind *f = tell(w, check, error, F("%zu %s: %s", many, what, probe_where(m, w->f, &g, 3, g.n > 1 ? many_of : NULL)), fix, g, "count");
    f->quiet = !error;                                  // nobody sees them: they matter to who cuts, bakes or prints it
    marks.reach = w->o->big * 0.08f;
    f->marks = marks;
}

// ---- what is seen of its wrong sides
/// Of all that is seen in one view, how much has to be a wrong side before it is told of. Of 150 sound models three have more, all of them open where one
/// looks in; the next has half as much (c/cloud/78.md).
static const float SEEN = .001f;
enum { WRONG_HOLE = PROBE_HOLE, WRONG_SHEET = PROBE_SHEET, WRONG_INSIDE = PROBE_INSIDE, WRONG_TURNED = PROBE_TURNED, WRONG_THROUGH = PROBE_THROUGH, WRONGS = PROBE_BACKS };
typedef struct { Flags is[WRONGS]; Ids kind; Floats at_most[WRONGS]; size_t worst[WRONGS]; } Wrongs;       // `is`: of each piece; `at_most`: of each piece, the largest share of a view it has wrong
static void wrong_sides(Work *w, const Flags *flipped, Wrongs *o) {
    Mem *m = w->m;
    const ProbeForm *f = w->o;
    const ProbeSeen *s = &f->seen;
    const size_t n = f->pieces.n;
    Ids right = {0}, wrong = {0}, here = {0}, touched = {0};
    *o = (Wrongs){0};
    SIZED(m, right, n); SIZED(m, wrong, n); SIZED(m, here, n); SIZED(m, o->kind, n);
    FILL(right, 0); FILL(wrong, 0); FILL(here, 0); FILL(o->kind, WRONGS);
    for (int k = 0; k < WRONGS; k++) { SIZED(m, o->is[k], n); FILL(o->is[k], 0); SIZED(m, o->at_most[k], n); FILL(o->at_most[k], 0.f); }
    for (size_t t = 0; t < s->looks.n; t++) AT(right, AT(f->piece, t)) += s->looks.p[t];
    for (size_t i = 0; i < s->wrong.n; i++) AT(wrong, AT(f->piece, s->wrong.p[i].tri))++;
    size_t looks = 50000000, asked = 400000000;         // thousands of pieces are not looked for in thousands
    for (size_t i = 0; i < n; i++) {
        const ProbePiece *p = &f->pieces.p[i];
        if (!wrong.p[i]) continue;
        // Through a thin plate that is inside out one sees its far side, the right way round: as many of the one as of the other. What it holds tells: less than nothing.
        const bool shut = !p->open && p->volume < -1e-5 * (double)f->big * p->area;
        o->kind.p[i] = AT(*flipped, i) ? WRONG_TURNED : p->sheet ? WRONG_SHEET : shut || wrong.p[i] > right.p[i] * 2 ? WRONG_INSIDE : p->open ? WRONG_HOLE : WRONG_THROUGH;
        if (o->kind.p[i] != WRONG_INSIDE || !(p->volume < 0.)) continue;
        // The inner wall of something hollow looks inward, and rightly: where it is seen it comes out through the outer one.
        for (size_t k = 0; k < n && looks && o->kind.p[i] == WRONG_INSIDE; k++, looks--) {
            const ProbePiece *q = &f->pieces.p[k];
            bool within_ = q->volume > -p->volume;
            for (int a = 0; a < 3; a++) { const float give = .15f * (p->hi.c[a] - p->lo.c[a]); within_ = within_ && q->lo.c[a] <= p->lo.c[a] + give && q->hi.c[a] >= p->hi.c[a] - give; }
            if (!within_) continue;
            // A plate lies in the box of the body it is on, and is no inner wall of it.
            if (asked < f->piece.n || mesh_shut_in(&f->mesh, f->piece, (uint32_t)i)) o->kind.p[i] = WRONG_THROUGH;
            asked -= asked < f->piece.n ? asked : f->piece.n;
            break;
        }
    }
    // View by view, for a model has most of what is wrong with it on one side.
    for (size_t i = 0; i < s->wrong.n;) {
        const uint32_t view = s->wrong.p[i].view;
        size_t many[WRONGS] = {0};
        float shut = 0.f;
        const float all = mostf((float)AT(s->views, view).shown, 1.f);
        touched.n = 0;
        for (; i < s->wrong.n && s->wrong.p[i].view == view; i++) { const uint32_t p = AT(f->piece, s->wrong.p[i].tri); if (!here.p[p]++) PUSH(m, touched, p); SPOT(many, AT(o->kind, p))++; }
        for (int k = 0; k < WRONGS; k++) w->o->back[k] = mostf(w->o->back[k], (float)many[k] / all);
        for (size_t k = 0; k < touched.n; k++) {
            const uint32_t p = touched.p[k], is = AT(o->kind, p);
            const float share_ = (float)here.p[p] / all;
            here.p[p] = 0;
            SPOT(o->at_most, is).p[p] = mostf(o->at_most[is].p[p], share_);
            // Of many each is little and all together is not: a tree's leaves.
            if ((float)many[is] < SEEN * all || many[is] < 4) continue;
            if (share_ >= .1f * SEEN) o->is[is].p[p] = 1;
            if (is == WRONG_INSIDE && !f->pieces.p[p].open) shut += share_;
        }
        w->o->turned = mostf(w->o->turned, shut);
    }
}

// ---- pieces and edges
static void pieces(Work *w) {
    Mem *m = w->m;
    ProbeForm *o = w->o;
    const Mesh *s = &o->mesh;
    const size_t n = faces_of(s);
    Ids up = alone(m, s->at.n), of = {0};
    for (size_t t = 0; t < n; t++) { const uint32_t *c = SPAN(s->corners, t * 3, 3); tied(up, c[0], c[1]); tied(up, c[1], c[2]); }
    SIZED(m, of, s->at.n);
    FILL(of, PROBE_NONE);
    SIZED(m, o->piece, n);
    for (size_t t = 0; t < n; t++) {
        const uint32_t v = top(up, AT(s->corners, t * 3));
        const Tri3 x = tri_of(s, t);
        if (AT(of, v) == PROBE_NONE) { of.p[v] = (uint32_t)o->pieces.n; PUSH(m, o->pieces, ((ProbePiece){.part = part_of(w, (uint32_t)t), .lo = x.p[0], .hi = x.p[0], .closed = true})); }
        const uint32_t i = o->piece.p[t] = of.p[v];
        ProbePiece *p = &AT(o->pieces, i);
        const V3 way = AT(w->way, t);
        const double area = (double)len(way);
        p->tris++;
        p->area += area;
        p->volume += ddot(wide(x.p[0]), dcross(wide(x.p[1]), wide(x.p[2]))) / 6.;
        p->mid = add(p->mid, mul(mid_of(&x), (float)area));
        for (int k = 0; k < 3; k++) { p->lo = lower(p->lo, x.p[k]); p->hi = upper(p->hi, x.p[k]); }
        o->area += area;
    }
    for (size_t i = 0; i < o->pieces.n; i++) { ProbePiece *p = &o->pieces.p[i]; p->mid = p->area > 0. ? mul(p->mid, (float)(1. / p->area)) : p->lo; }
}
static uint32_t edge_face(const Work *w, size_t e, size_t k) { return AT(w->e.corner_face, AT(w->e.corners, AT(w->e.start, e) + k)); }
/// Whether a place on the rim of a small piece lies on, or close by, one that is a good deal larger.
typedef struct { const ProbeForm *o; uint32_t own; float big; } Larger;
static float span_of(const ProbePiece *p) { return len(sub(p->hi, p->lo)); }
static bool larger(const void *of, uint32_t t) { const Larger *l = of; const uint32_t i = AT(l->o->piece, t); return i != l->own && span_of(&AT(l->o->pieces, i)) > 2.f * l->big; }
static bool stands(const Work *w, uint32_t piece, V3 at) {
    const float big = span_of(&AT(w->o->pieces, piece));
    Near n;
    return big < .25f * w->o->big && probe_near(&w->o->tree, at, .15f * big, larger, &(Larger){w->o, piece, big}, &n);
}
/// The edges between faces that look opposite ways, of those pieces whose wrong side is seen.
static void turned_over(Work *w, const Wrongs *of, const ProbeSpots *all, ProbeMarks marks) {
    Mem *m = w->m;
    ProbeSpots l = {0}, hid = {0};
    for (size_t i = 0; i < all->n; i++) { ProbeSpot x = all->p[i]; const bool is = AT(of->is[WRONG_TURNED], x.part); x.part = AT(w->o->pieces, x.part).part; PUSH(m, *(is ? &l : &hid), x); }
    if (l.n) counted(w, "turned", true, &l, "edges whose two faces look opposite ways, and one sees the wrong side", "turn one side's faces over (their corners the other way round)", marks);
    else counted(w, "turned", false, &hid, "edges whose two faces look opposite ways, and nobody sees it", "turn one side's faces over (their corners the other way round)", marks);
}
/// Which rims one looks in through: of each place where a wrong side is seen the smallest rim that the look goes
/// through, or where it seems to go through none, for one is bent, the one it passes nearest.
static Flags looked_into(Work *w, const Wrongs *of, const ProbeSpots *rims) {
    Mem *m = w->m;
    const ProbeForm *o = w->o;
    Flags is = {0};
    Ids first = {0}, next = {0}, many = {0};
    SIZED(m, is, rims->n); SIZED(m, next, rims->n); SIZED(m, many, rims->n); SIZED(m, first, o->pieces.n);
    FILL(is, 0); FILL(first, PROBE_NONE); FILL(many, 0);
    for (size_t i = rims->n; i--;) { next.p[i] = AT(first, rims->p[i].part); first.p[rims->p[i].part] = (uint32_t)i; }
    size_t looks = 20000000;
    for (size_t i = 0; i < o->seen.wrong.n; i++) {
        const ProbeWrong *x = &o->seen.wrong.p[i];
        const uint32_t p = AT(o->piece, x->tri);
        if (!of->is[WRONG_HOLE].p[p]) continue;
        const V3 back = AT(o->seen.views, x->view).from;
        uint32_t best = PROBE_NONE;
        float least_ = FLT_MAX, small = FLT_MAX;
        for (uint32_t r = first.p[p]; r != PROBE_NONE && looks; r = next.p[r], looks--) {
            const ProbeSpot *q = &rims->p[r];
            const V3 off = sub(mul(q->at, 1.f / q->much), x->at);
            const float along = dot(off, back), d = len(sub(off, mul(back, along))) / q->much;      // against its length round: a third of that is far outside
            if (!(along > -.2f * q->much)) continue;
            if (d < .17f ? q->much < small : small == FLT_MAX && d < least_) { least_ = d; best = r; }
            if (d < .17f) small = leastf(small, q->much);
        }
        if (best != PROBE_NONE) many.p[best]++;
    }
    // A look or two beside the edge of one may be given to another.
    for (size_t i = 0; i < rims->n; i++) { uint32_t *best = &AT(first, rims->p[i].part); *best = 0; }
    for (size_t i = 0; i < rims->n; i++) { uint32_t *best = &first.p[rims->p[i].part]; if (many.p[i] > *best) *best = many.p[i]; }
    for (size_t i = 0; i < rims->n; i++) is.p[i] = many.p[i] * 50 > first.p[rims->p[i].part];
    return is;
}
static void edges(Work *w) {
    Mem *m = w->m;
    ProbeForm *o = w->o;
    const Mesh *s = &o->mesh;
    ProbeSpots crowded = {0}, turned_ = {0};
    ProbeMarks three = {0}, against = {0}, rim = {0};
    Ids bare_ones = {0};
    struct { uint32_t *p; size_t n, cap; } open = {0};
    Ids up = {0};
    Flags flipped = {0};
    SIZED(m, flipped, o->pieces.n);
    FILL(flipped, 0);
    for (size_t e = 0; e < w->e.ends.n; e++) {
        const EdgeKind k = edge_kind(&w->e, s, e);
        if (k == EDGE_WHOLE || k == EDGE_NONE) continue;
        const uint32_t t = edge_face(w, e, 0);
        const Edge ends = w->e.ends.p[e];
        const ProbeSpot at = {.at = lerp(AT(s->at, ends.v[0]), AT(s->at, ends.v[1]), 0.5f), .much = 1.f, .many = 1, .part = part_of(w, t)};
        if (k != EDGE_OPEN) lined(w, k == EDGE_CROWDED ? &three : &against, AT(s->at, ends.v[0]), AT(s->at, ends.v[1]));
        if (k == EDGE_CROWDED) { PUSH(m, crowded, at); continue; }
        if (k == EDGE_FLIPPED) { PUSH(m, turned_, at); AT(turned_, turned_.n - 1).part = AT(o->piece, t); AT(o->pieces, AT(o->piece, t)).closed = false; AT(flipped, AT(o->piece, t)) = 1; continue; }
        if (!up.n) up = alone(m, s->at.n);
        tied(up, ends.v[0], ends.v[1]);
        PUSH(m, open, (uint32_t)e);
    }
    counted(w, "crowded", false, &crowded, "edges with three faces or more", "take the double or inner face out, or move one of the two shapes that meet there by 0.1 mm", three);
    // What is open: edges that hang together are one rim.
    ProbeSpots rims = {0}, holes = {0}, shut = {0}, ends_ = {0}, stood = {0};
    Floats high = {0};
    Flags lifted = {0};
    Ids of = {0};
    if (open.n) { SIZED(m, of, s->at.n); FILL(of, PROBE_NONE); }
    for (size_t i = 0; i < open.n; i++) {
        const Edge ends = AT(w->e.ends, open.p[i]);
        const uint32_t t = edge_face(w, open.p[i], 0), r = top(up, ends.v[0]);
        const V3 a = AT(s->at, ends.v[0]), b = AT(s->at, ends.v[1]);
        const float l = len(sub(a, b));
        if (AT(of, r) == PROBE_NONE) { of.p[r] = (uint32_t)rims.n; PUSH(m, rims, ((ProbeSpot){.at = v3(0.f, 0.f, 0.f), .part = AT(o->piece, t)})); PUSH(m, high, -FLT_MAX); PUSH(m, lifted, 0); }
        ProbeSpot *x = &AT(rims, of.p[r]);
        x->at = add(x->at, mul(lerp(a, b, 0.5f), l + 1e-12f));
        x->much += l + 1e-12f;
        x->many++;
        AT(high, of.p[r]) = mostf(high.p[of.p[r]], mostf(a.c[2], b.c[2]));
        ProbePiece *p = &AT(o->pieces, x->part);
        p->closed = false;
        p->open++;
    }
    Floats round_ = {0};
    SIZED(m, round_, o->pieces.n);
    FILL(round_, 0.f);
    for (size_t i = 0; i < rims.n; i++) round_.p[rims.p[i].part] += rims.p[i].much;
    size_t sheets = 0, lone = 0, unseen = 0;
    const char *bare = NULL;
    ProbeSpots thin = {0};
    for (size_t i = 0; i < o->pieces.n; i++) {
        ProbePiece *p = &o->pieces.p[i];
        const double r = (double)round_.p[i];
        p->sheet = p->open && r * r > 8. * p->area && p->lo.c[2] > w->floor - 1.f;
    }
    const float ground = w->floor + mostf(0.002f * o->big, 0.001f);
    // What lies on the ground is open below, however flat it is: known of all rims before any is told of.
    for (size_t i = 0; i < rims.n; i++) if (high.p[i] <= ground) AT(o->pieces, rims.p[i].part).sheet = false;
    // Asked only of those it is told of by: thousands of strips of hair have thousands of rims, and each is a sheet.
    for (size_t i = 0; i < open.n; i++) {
        const Edge ends = AT(w->e.ends, open.p[i]);
        const uint32_t r = AT(of, top(up, ends.v[0]));
        if (AT(lifted, r) || high.p[r] <= ground || AT(o->pieces, rims.p[r].part).sheet) continue;
        if (!stands(w, rims.p[r].part, lerp(AT(s->at, ends.v[0]), AT(s->at, ends.v[1]), 0.5f))) lifted.p[r] = 1;
    }
    Wrongs wrong;
    wrong_sides(w, &flipped, &wrong);
    turned_over(w, &wrong, &turned_, against);
    const Flags open_ = looked_into(w, &wrong, &rims);
    for (size_t i = 0; i < rims.n; i++) {
        ProbeSpot x = rims.p[i];
        ProbePiece *p = &AT(o->pieces, x.part);
        const bool under = high.p[i] <= ground;
        x.at = mul(x.at, 1.f / x.much);
        x.part = p->part;
        if (under) { o->under += (double)x.much; continue; }
        if (p->sheet) continue;
        // The foot of a rivet, a boss, a strap that stands on something larger is seen by nobody; the open end a helmet or a bell has below, by who lies under it.
        if (!lifted.p[i]) { PUSH(m, stood, x); continue; }
        const bool below = x.much > 1.2f * o->big && x.at.c[2] < p->lo.c[2] + .35f * (p->hi.c[2] - p->lo.c[2]);
        p->holes++;
        if (!open_.p[i]) unseen++;
        PUSH(m, *(open_.p[i] ? &holes : below ? &ends_ : &shut), x);
        if (open_.p[i]) high.p[i] = FLT_MAX;            // told of
    }
    for (size_t i = 0; w->f->marked && i < open.n; i++) {
        const Edge ends = AT(w->e.ends, open.p[i]);
        if (high.p[AT(of, top(up, ends.v[0]))] != FLT_MAX) continue;
        // The way its face goes round, so that all of a rim say together which way the hole looks.
        const bool back = AT(s->corners, AT(w->e.corners, AT(w->e.start, open.p[i]))) != ends.v[0];
        lined(w, &rim, AT(s->at, ends.v[back]), AT(s->at, ends.v[!back]));
    }
    for (size_t i = 0; i < o->pieces.n; i++) {
        const ProbePiece *p = &o->pieces.p[i];
        if (!p->sheet) continue;
        sheets++;
        const ProbeMat *mat = mat_of(w, p->part);
        if (!wrong.is[WRONG_SHEET].p[i]) continue;
        lone++;
        if (!bare) bare = mat ? mat->name : "its material";
        PUSH(m, thin, ((ProbeSpot){p->mid, (float)p->area, 1, p->part, NULL}));
        if (w->f->marked) PUSH(m, bare_ones, (uint32_t)i);
    }
    o->sheets = sheets;
    o->open = open.n;
    if (holes.n) {
        const ProbeSpots g = probe_grouped(m, &holes, 0.f);
        tell(w, "hole", false, F("one looks into it, at faces a game does not draw from behind, through %s %s%s", holes.n == 1 ? "a hole" : F("%zu holes:", holes.n), probe_where(m, w->f, &g, 4, round_of), unseen ? F("; %zu more, where nobody looks in", unseen) : ""),
            "close it, or make its material doubleSided where one is meant to see in", g, "m round")->marks = rim;
    } else if (shut.n + ends_.n + stood.n) {
        // Buried in another part, or below: told to who asks.
        ProbeSpots g = probe_grouped(m, &shut, 0.f);
        const char *t = !shut.n ? "no hole" : shut.n == 1 ? F("a hole %s (%u edges)", probe_where(m, w->f, &g, 1, round_of), shut.p[0].many) : F("%zu holes: %s", shut.n, probe_where(m, w->f, &g, 4, round_of));
        if (ends_.n) { const ProbeSpots l = probe_grouped(m, &ends_, 0.f); t = F("%s; besides, its own open end below, %s", t, probe_where(m, w->f, &l, 2, round_of)); for (size_t i = 0; i < l.n; i++) PUSH(m, g, l.p[i]); }
        if (stood.n) t = F("%s; %zu small part%s open only where %s", t, stood.n, stood.n == 1 ? " is" : "s are", stood.n == 1 ? "it stands on another" : "they stand on another");
        ProbeFind *f = tell(w, "hole", false, F("%s. Nobody who goes round it sees in there, or both sides are drawn", t), "nothing, for a game", g, "m round");
        f->marks = rim;
        f->quiet = true;
    }
    if (lone) {
        const ProbeSpots g = probe_grouped(m, &thin, o->big * 0.08f);
        tell(w, "one_sided", false, F("%zu of %zu open sheets (leaves, cards, cloth) %s drawn from one side only, and seen from the other: %s", lone, sheets, lone == 1 ? "is" : "are", probe_where(m, w->f, &g, 2, NULL)), F("make %s doubleSided", bare), g, "m2")->marks = pieces_marked(w, &bare_ones);
    }
    Ids which = {0};
    ProbeSpots in = {0};
    for (size_t i = 0; i < o->pieces.n; i++) if (wrong.is[WRONG_INSIDE].p[i]) { const ProbePiece *p = &o->pieces.p[i]; PUSH(m, in, ((ProbeSpot){p->mid, (float)p->area, 1, p->part, NULL})); PUSH(m, which, (uint32_t)i); }
    if (in.n) tell(w, "inside_out", true, F("%zu piece%s inside out: %s", in.n, in.n == 1 ? " is" : "s are", probe_where(m, w->f, &in, 3, NULL)), "turn all of its faces over", in, "m2")->marks = pieces_marked(w, &which);
    // All closed, right round its outside, and yet one sees a back: something of it comes out through itself.
    ProbeSpots through = {0};
    Ids those = {0};
    for (size_t i = 0; i < o->seen.wrong.n; i++) {
        const uint32_t t = o->seen.wrong.p[i].tri, p = AT(o->piece, t);
        if (wrong.is[WRONG_THROUGH].p[p]) PUSH(m, through, ((ProbeSpot){o->seen.wrong.p[i].at, 1.f, 1, AT(o->pieces, p).part, NULL}));
    }
    for (size_t i = 0; i < o->pieces.n; i++) if (wrong.is[WRONG_THROUGH].p[i]) PUSH(m, those, (uint32_t)i);
    if (through.n) {
        const ProbeSpots g = probe_grouped(m, &through, o->big * 0.08f);
        tell(w, "through", false, F("one sees the back of faces where an inner wall or a fold comes out through the outside: %s", probe_where(m, w->f, &g, 3, NULL)), "a thicker wall, or less pushed in there", g, "looks")->marks = pieces_marked(w, &those);
    }
}

// ---- faces by themselves
static uint64_t bits_of(V3 p) {
    uint64_t h = 0x9e3779b97f4a7c15u;
    for (int k = 0; k < 3; k++) { uint32_t b; const float x = p.c[k] + 0.f; memcpy(&b, &x, 4); h ^= b; h *= 0xbf58476d1ce4e5b9u; h ^= h >> 29; }
    return h;
}
/// The same for a face whichever way round its corners run.
static uint64_t face_key(const ProbeFile *f, size_t t) { uint64_t h = 0; for (size_t k = 0; k < 3; k++) h += bits_of(AT(f->at, f->tris.p[t].v[k])); return h; }
static const float TURNED = -.5f, NO_AREA = 2.f, NO_WAY = 3.f;
/// How a face lies to the normals at its corners: the cosine; NO_AREA: it has none, NO_WAY: they are nothing.
static float faced_by(const ProbeFile *f, size_t t, D3 *way, V3 *mid) {
    Tri3 x;
    V3 n = {{0.f, 0.f, 0.f}};
    for (size_t k = 0; k < 3; k++) { const uint32_t v = f->tris.p[t].v[k]; x.p[k] = AT(f->at, v); n = add(n, AT(f->way, v)); }
    *way = dcross(dsub(wide(x.p[1]), wide(x.p[0])), dsub(wide(x.p[2]), wide(x.p[0])));
    *mid = mid_of(&x);
    const double a = dlen(*way), b = dlen(wide(n));
    return a / 2. < 1e-12 ? NO_AREA : b < 1e-6 ? NO_WAY : (float)(ddot(*way, wide(n)) / (a * b));
}
ProbeWays probe_ways(Mem *m, const ProbeFile *f) {
    ProbeWays out = {0};
    Keyeds keyed = {0}, spare = {0};
    Floats is = {0};
    Flags twin = {0};
    SIZED(m, is, f->tris.n);
    SIZED(m, out.wrong, f->tris.n);
    FILL(out.wrong, 0);
    for (size_t i = 0; i < f->parts.n; i++) {
        const ProbePart *p = &f->parts.p[i];
        const ProbeMat *mat = p->mat < f->mats.n ? &f->mats.p[p->mat] : NULL;
        ProbeWay o = {.faces = p->to - p->from};
        double minus = 0., with = 0., off = 0.;
        D3 mid = d3(0., 0., 0.), way;
        V3 at;
        for (size_t t = p->from; p->has_way && t < p->to; t++) {
            const float c = is.p[t] = faced_by(f, t, &way, &at);
            const double a = dlen(way) / 2.;
            if (c == NO_AREA) continue;
            o.area += a;
            mid = dadd(mid, dmul(wide(at), a));
            if (c == NO_WAY) o.none += a; else if (c < 0.f) { minus += a; if (c >= TURNED) o.leaning += a; }
        }
        if (minus > 0.) {
            // Those that stand up from what their normals are taken from are wrong when all of them lean the wrong way.
            const bool all_lean = minus > .9 * o.area;
            const float bound = all_lean ? 0.f : TURNED;
            keyed.n = 0;
            for (size_t t = p->from; t < p->to; t++) if (is.p[t] < bound) PUSH(m, keyed, ((Keyed){face_key(f, t), (uint32_t)t}));
            if (keyed.n) sort_keyed(m, &keyed, &spare, 1);
            // The same face the right way round as well: somebody made both sides, with one normal for the two.
            SIZED(m, twin, keyed.n);
            FILL(twin, 0);
            for (size_t t = p->from; keyed.n && t < p->to; t++) {
                if (is.p[t] < bound || is.p[t] >= NO_AREA) continue;
                const uint64_t key = face_key(f, t);
                size_t lo = 0, hi = keyed.n;
                while (lo < hi) { const size_t k = (lo + hi) / 2; if (AT(keyed, k).key < key) lo = k + 1; else hi = k; }
                for (; lo < keyed.n && keyed.p[lo].key == key; lo++) twin.p[lo] = 1;
            }
            mid = dmul(mid, 1. / o.area);
            for (size_t k = 0; k < keyed.n; k++) {
                const uint32_t t = keyed.p[k].v;
                faced_by(f, t, &way, &at);
                const double a = dlen(way) / 2., x = ddot(way, dsub(wide(at), mid));
                if (twin.p[k]) { o.twins += a; continue; }
                AT(out.wrong, t) = 1;
                o.turned += a;
                o.many++;
                with += x;
                off += fabs(x);
                PUSH(m, o.at, ((ProbeSpot){at, (float)a, 1, (uint32_t)i, NULL}));
            }
            // Cards that stand every way with a ball's normals are a little off as often as far off; strips that lie on what theirs are taken from are right, or far off.
            o.meant = mat && mat->both && !all_lean && o.turned <= 4. * o.leaning;
            // Drawn from one side only, a face that leans away from its normals is black where one sees it.
            for (size_t t = p->from; t < p->to; t++) { if (o.meant) out.wrong.p[t] = 0; else if (!(mat && mat->both) && is.p[t] < 0.f && is.p[t] >= bound) out.wrong.p[t] = 1; }
        }
        o.out = fabs(with) > .2 * off ? (with > 0. ? 1. : -1.) : 0.;
        const double all = most(o.area, 1e-30);
        o.turned /= all; o.leaning /= all; o.none /= all; o.twins /= all;
        PUSH(m, out, o);
    }
    return out;
}
static void faces(Work *w) {
    Mem *m = w->m;
    const ProbeFile *f = w->f;
    ProbeSpots flat = {0}, against = {0};
    ProbeMarks needle = {0}, other_way = {0};
    size_t none = 0;
    const char *whose = NULL;
    const ProbeWays ways = probe_ways(m, f);
    for (size_t t = 0; t < f->tris.n; t++) {
        Tri3 x;
        for (size_t k = 0; k < 3; k++) x.p[k] = AT(f->at, f->tris.p[t].v[k]);
        const D3 way = dcross(dsub(wide(x.p[1]), wide(x.p[0])), dsub(wide(x.p[2]), wide(x.p[0])));
        const ProbeSpot at = {.at = mid_of(&x), .much = 1.f, .many = 1, .part = f->part.p[t]};
        if (dlen(way) / 2. < 1e-12) { PUSH(m, flat, at); for (int k = 0; k < 3; k++) lined(w, &needle, x.p[k], x.p[(k + 1) % 3]); continue; }
        if (AT(ways.wrong, t)) { PUSH(m, against, at); faced(w, &other_way, x); }
    }
    for (size_t i = 0; i < f->parts.n; i++) if (!f->parts.p[i].has_way) { none++; if (!whose) whose = f->parts.p[i].name; }
    counted(w, "flat", false, &flat, "triangles without area", "take them out: they make black dots and spoil tangents", needle);
    const ProbeSeen *seen = &w->o->seen;
    size_t looks = 0;
    for (size_t t = 0; t < seen->looks.n && against.n; t++) {
        if (AT(ways.wrong, AT(w->o->tri, t))) looks += seen->looks.p[t];
    }
    counted(w, "against", false, &against, "faces look the other way than their own normals", "make the normals of those points anew from the faces (they shade black or shine from behind)", other_way);
    if (against.n) AT(*w->out, w->out->n - 1).quiet = (float)looks < SEEN * (float)seen->shown;
    if (none) tell(w, "normals", false, F("%zu part%s no normals (%s)", none, none == 1 ? " has" : "s have", whose), "write smooth normals, split at hard edges: without them each viewer makes its own", (ProbeSpots){0}, NULL);
}

// ---- how thick it is, and how narrow what is between
typedef struct { const Work *w; Wide tree; float far; size_t step; Floats in, out; } Rays;
/// `left`: how many faces 512 rays may look at. 256 each are far more than a wall has; ten thousand triangles in one place are all met by each ray.
/// `looks`: how many nodes of the tree. Those that lie in one plane with where a ray begins are never met, and were all tried for each.
typedef struct { const Work *w; uint32_t own; V3 way; size_t left, looks; } Facing;
static bool opposite(void *of, const Met *h) {
    Facing *x = of;
    const ProbeForm *o = x->w->o;
    if (x->left) x->left--;
    if (AT(o->piece, h->tri) != AT(o->piece, x->own) || dot(unit(AT(x->w->way, h->tri)), x->way) > -0.7f) return false;
    const uint32_t *a = SPAN(o->mesh.corners, (size_t)x->own * 3, 3), *b = SPAN(o->mesh.corners, (size_t)h->tri * 3, 3);
    for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) if (a[i] == b[k]) return false;
    return true;
}
static void across(void *of, size_t from, size_t to) {
    Rays *r = of;
    const ProbeForm *o = r->w->o;
    Facing x = {.w = r->w, .left = (size_t)1 << 17, .looks = (size_t)1 << 21};
    for (size_t i = from; i < to; i++) {
        const size_t t = i * r->step;
        AT(r->in, i) = AT(r->out, i) = FLT_MAX;
        if (!x.left || !x.looks) continue;
        x.own = (uint32_t)t;
        x.way = unit(AT(r->w->way, t));
        const Tri3 c = tri_of(&o->mesh, t);
        const V3 p = mid_of(&c);
        Met h;
        AT(r->in, i) = wide_first_of(&r->tree, p, mul(x.way, -1.f), r->far, opposite, &x, &x.looks, &h) ? h.t : FLT_MAX;
        AT(r->out, i) = wide_first_of(&r->tree, p, x.way, r->far, opposite, &x, &x.looks, &h) ? h.t : FLT_MAX;
    }
}
static void narrow(Work *w) {
    enum { RAYS = 80000 };
    Mem *m = w->m;
    ProbeForm *o = w->o;
    const size_t n = faces_of(&o->mesh);
    Rays r = {.w = w, .far = leastf(o->big / 500.f, 0.001f), .step = n / RAYS + 1};
    const size_t many = (n + r.step - 1) / r.step;
    if (!n) return;
    r.tree = bvh_wide(m, &o->tree, w->threads);
    SIZED(m, r.in, many);
    SIZED(m, r.out, many);
    share(many, 512, w->threads, across, &r);
    for (int side = 0; side < 2; side++) {
        const Floats *l = side ? &r.out : &r.in;
        ProbeSpots at = {0};
        ProbeMarks these = {.reach = o->big * 0.08f};
        double area = 0.;
        float least_ = FLT_MAX;
        for (size_t i = 0; i < many; i++) {
            if (l->p[i] == FLT_MAX) continue;
            const Tri3 c = tri_of(&o->mesh, i * r.step);
            const float a = len(AT(w->way, i * r.step));
            PUSH(m, at, ((ProbeSpot){mid_of(&c), a, 1, part_of(w, (uint32_t)(i * r.step)), NULL}));
            faced(w, &these, c);
            area += (double)a * (double)r.step;
            least_ = leastf(least_, l->p[i]);
        }
        // A few among tens of thousands are where two sides meet in an edge.
        if (area < 0.0005 * o->area) continue;
        const ProbeSpots g = probe_grouped(m, &at, o->big * 0.08f);
        const char *share_ = jot_fmt(m, "%.2g %% of its surface", area / o->area * 100.), *where = probe_where(m, w->f, &g, 3, NULL);
        // Which of two sides is seen behind the other is no question to a game, which draws the one that looks at it: this is for who prints it or bakes it.
        if (side) tell(w, "slot", false, F("slots or tunnels narrower than %s (down to %s), %s: %s", probe_mm(m, (double)r.far), probe_mm(m, (double)least_), share_, where), "close it or open it wider: it shows as a black line and light leaks there", g, "m2")->marks = these;
        else tell(w, "thin", false, F("walls thinner than %s (down to %s), %s: %s", probe_mm(m, (double)r.far), probe_mm(m, (double)least_), share_, where), "make it thicker where it is seen edge on, or a sheet with a doubleSided material", g, "m2")->marks = these;
        AT(*w->out, w->out->n - 1).quiet = true;
    }
}

// ---- points that stick out
static void spikes(Work *w) {
    Mem *m = w->m;
    const ProbeForm *o = w->o;
    const Mesh *s = &o->mesh;
    V3s sum = {0};
    Ids many = {0};
    Floats far = {0};
    Reals all = {0};
    Ids count = {0};
    ProbeSpots at = {0};
    SIZED(m, sum, s->at.n);
    SIZED(m, many, s->at.n);
    SIZED(m, far, s->at.n);
    SIZED(m, all, o->pieces.n);
    SIZED(m, count, o->pieces.n);
    FILL(sum, v3(0.f, 0.f, 0.f));
    FILL(many, 0);
    FILL(far, 0.f);
    FILL(all, 0.);
    FILL(count, 0);
    for (size_t e = 0; e < w->e.ends.n; e++) {
        const Edge x = w->e.ends.p[e];
        const V3 a = AT(s->at, x.v[0]), b = AT(s->at, x.v[1]);
        const uint32_t p = AT(o->piece, edge_face(w, e, 0));
        sum.p[x.v[0]] = add(AT(sum, x.v[0]), b);
        sum.p[x.v[1]] = add(AT(sum, x.v[1]), a);
        many.p[x.v[0]]++;
        many.p[x.v[1]]++;
        AT(all, p) += (double)len(sub(a, b));
        AT(count, p)++;
    }
    for (size_t v = 0; v < s->at.n; v++) if (many.p[v]) sum.p[v] = mul(sum.p[v], 1.f / (float)many.p[v]);
    for (size_t e = 0; e < w->e.ends.n; e++) {
        const Edge x = w->e.ends.p[e];
        for (int k = 0; k < 2; k++) { const uint32_t v = x.v[k]; far.p[v] = mostf(far.p[v], len(sub(AT(s->at, x.v[1 - k]), sum.p[v]))); }
    }
    Flags told = {0};
    SIZED(m, told, s->at.n);
    FILL(told, 0);
    for (size_t e = 0; e < w->e.ends.n; e++) {
        const Edge x = w->e.ends.p[e];
        const uint32_t t = edge_face(w, e, 0), p = AT(o->piece, t);
        const double usual = AT(all, p) / (double)AT(count, p);
        const ProbeMat *mat = mat_of(w, part_of(w, t));
        const bool strip = mat && (mat->cut || mat->blend) && AT(o->pieces, p).open;
        for (int k = 0; k < 2; k++) {
            const uint32_t v = x.v[k];
            const float high = len(sub(AT(s->at, v), sum.p[v]));
            // A strip cut out by its picture ends in a point nobody sees: the picture is not there any more.
            if (told.p[v] || strip || many.p[v] < 3 || high < 2.5f * far.p[v] || high < 0.01f * o->big || (double)high < 4. * usual) continue;
            told.p[v] = 1;
            PUSH(m, at, ((ProbeSpot){AT(s->at, v), high, 1, part_of(w, t), NULL}));
        }
    }
    if (!at.n) return;
    ProbeMarks these = {0};
    for (size_t e = 0; w->f->marked && e < w->e.ends.n; e++) { const Edge x = w->e.ends.p[e]; if (told.p[x.v[0]] || told.p[x.v[1]]) lined(w, &these, AT(s->at, x.v[0]), AT(s->at, x.v[1])); }
    const ProbeSpots g = probe_grouped(m, &at, 0.f);
    tell(w, "spike", false, F("%zu point%s out alone, far past what is round %s: %s", at.n, at.n == 1 ? " sticks" : "s stick", at.n == 1 ? "it" : "them", probe_where(m, w->f, &g, 3, long_of)), "bring it back to the points round it", g, "m")->marks = these;
}

// ---- what touches what
typedef struct { uint32_t a, b; V3 at; } Pair;
LIST(Pair, Pairs);
typedef struct { V3 at; uint32_t piece; } Spot;
LIST(Spot, Spots);
typedef struct { Mem mem; Pairs l; } Own;
LIST(Own, Owns);
typedef struct { const Work *w; Spots at; float reach; Owns own; } Touch;
enum { TOUCHES = 2048 };
/// Every other piece that comes within reach of a point.
static void touches(void *of, size_t from, size_t to) {
    Touch *t = of;
    const ProbeForm *o = t->w->o;
    const Bvh *b = &o->tree;
    Own *own = &AT(t->own, from / TOUCHES);
    const float far = t->reach * t->reach;
    uint32_t stack[128];
    for (size_t i = from; i < to; i++) {
        const Spot s = AT(t->at, i);
        const size_t begun = own->l.n;
        size_t n = 1;
        stack[0] = 0;
        while (n) {
            n--;
            const BvhNode *x = &AT(b->nodes, SPOT(stack, n));
            if (gap_to(x, s.at) > far) continue;
            if (!x->count) { SPOT(stack, n) = x->first; n++; SPOT(stack, n) = x->right; n++; continue; }
            for (uint32_t k = x->first; k < x->first + x->count; k++) {
                const uint32_t tri = AT(b->order, k), p = AT(o->piece, tri);
                if (p == s.piece) continue;
                const V3 d = sub(nearest_on(s.at, &AT(b->tris, tri)), s.at);
                if (dot(d, d) > far) continue;
                const uint32_t lo = p < s.piece ? p : s.piece, hi = p < s.piece ? s.piece : p;
                bool known = false;
                for (size_t q = own->l.n; q > 0 && q + 8 > own->l.n && !known; q--) known = own->l.p[q - 1].a == lo && own->l.p[q - 1].b == hi;
                for (size_t q = begun; q < own->l.n && !known; q++) known = own->l.p[q].a == lo && own->l.p[q].b == hi;
                if (!known) PUSH(&own->mem, own->l, ((Pair){lo, hi, s.at}));
            }
        }
    }
}
/// Points along the edges of each piece but the largest, or of that alone, no further apart than `step`.
static Spots strewn(Work *w, float step, uint32_t most_, bool alone_) {
    Mem *m = w->m;
    const ProbeForm *o = w->o;
    Spots l = {0};
    for (size_t e = 0; e < w->e.ends.n; e++) {
        const Edge x = w->e.ends.p[e];
        const uint32_t p = AT(o->piece, edge_face(w, e, 0));
        if ((p == most_) != alone_) continue;
        const V3 a = AT(o->mesh.at, x.v[0]), b = AT(o->mesh.at, x.v[1]);
        const size_t n = place((double)leastf(ceilf(len(sub(a, b)) / step), 40.f));
        for (size_t i = 0; i < (n ? n : 1); i++) PUSH(m, l, ((Spot){lerp(a, b, n ? (float)i / (float)n : 0.f), p}));
    }
    return l;
}
typedef struct { const Work *w; const Ids *group; uint32_t own; } Others;
static bool other(const void *of, uint32_t t) { const Others *x = of; return AT(*x->group, AT(x->w->o->piece, t)) != x->own; }
typedef struct { const ProbeForm *o; uint32_t piece; size_t hits; } Within;
static bool counts(void *of, const Met *h) { Within *x = of; x->hits += AT(x->o->piece, h->tri) == x->piece; return false; }
typedef struct { const Ids *piece; uint32_t is; } Only;
static bool only(const void *of, uint32_t t) { const Only *x = of; return AT(*x->piece, t) == x->is; }
static bool only_met(void *of, const Met *h) { return only(of, h->tri); }

static void loose(Work *w) {
    Mem *m = w->m;
    ProbeForm *o = w->o;
    const size_t n = o->pieces.n;
    uint32_t largest = 0;
    o->groups = n;
    if (n < 2) return;
    for (size_t i = 1; i < n; i++) if (o->pieces.p[i].area > o->pieces.p[largest].area) largest = (uint32_t)i;
    // A millimetre, but of what is a few centimetres large no more than a fiftieth of it: else all of it touches all.
    const float near_ = leastf(0.001f, 0.02f * o->big);
    Touch t = {.w = w, .reach = mostf(0.002f * o->big, near_)};
    t.at = strewn(w, mostf(0.004f * o->big, near_), largest, false);
    SIZED(m, t.own, t.at.n / TOUCHES + 1);
    for (size_t i = 0; i < t.own.n; i++) { t.own.p[i] = (Own){0}; mem_open(&t.own.p[i].mem); }
    share(t.at.n, TOUCHES, w->threads, touches, &t);
    Pairs all = {0};
    Keyeds keyed = {0}, spare = {0};
    for (size_t i = 0; i < t.own.n; i++) {
        const Own *x = &t.own.p[i];
        for (size_t k = 0; k < x->l.n; k++) { PUSH(m, keyed, ((Keyed){(uint64_t)x->l.p[k].a << 32 | x->l.p[k].b, (uint32_t)all.n})); PUSH(m, all, x->l.p[k]); }
        mem_close(&t.own.p[i].mem);
    }
    if (keyed.n) sort_keyed(m, &keyed, &spare, w->threads);
    Ids up = alone(m, n);
    Pairs once = {0};
    for (size_t i = 0; i < keyed.n; i++) if (!i || keyed.p[i].key != keyed.p[i - 1].key) { const Pair p = AT(all, keyed.p[i].v); PUSH(m, once, p); tied(up, p.a, p.b); }

    // ---- in the air: no other group within reach, nor the ground
    Ids group = {0}, slot = {0};
    SIZED(m, group, n);
    SIZED(m, slot, n);
    FILL(slot, PROBE_NONE);
    typedef struct { double area; float low; uint32_t piece; } Group;
    struct { Group *p; size_t n, cap; } groups = {0};
    for (size_t i = 0; i < n; i++) {
        const uint32_t g = group.p[i] = top(up, (uint32_t)i);
        const ProbePiece *p = &o->pieces.p[i];
        if (slot.p[g] == PROBE_NONE) { slot.p[g] = (uint32_t)groups.n; PUSH(m, groups, ((Group){0., FLT_MAX, (uint32_t)i})); }
        Group *x = &AT(groups, slot.p[g]);
        if (p->area > o->pieces.p[x->piece].area) x->piece = (uint32_t)i;
        x->area += p->area;
        x->low = leastf(x->low, p->lo.c[2]);
    }
    o->groups = groups.n;
    size_t main_ = 0;
    for (size_t i = 1; i < groups.n; i++) if (groups.p[i].area > groups.p[main_].area) main_ = i;
    // How far each is from the nearest thing: asked of some of its points.
    Floats gap = {0};
    Ids asked = {0}, points = {0};
    SIZED(m, gap, groups.n);
    FILL(gap, 0.2f * o->big);
    SIZED(m, asked, groups.n);
    FILL(asked, 0);
    SIZED(m, points, groups.n);
    FILL(points, 0);
    // The largest piece is mostly in the main group, of which nothing is asked. Where it is not, its points are wanted too.
    Spots asks = t.at;
    if (AT(slot, AT(group, largest)) != main_) {
        const Spots more = strewn(w, mostf(0.004f * o->big, near_), largest, true);
        asks = (Spots){0};
        for (size_t i = 0; i < t.at.n; i++) PUSH(m, asks, t.at.p[i]);
        for (size_t i = 0; i < more.n; i++) PUSH(m, asks, more.p[i]);
    }
    if (groups.n > 1) for (size_t i = 0; i < asks.n; i++) AT(points, AT(slot, AT(group, asks.p[i].piece)))++;
    for (size_t i = 0; groups.n > 1 && i < asks.n; i++) {
        enum { ASKS = 300 };
        const Spot s = asks.p[i];
        const uint32_t g = AT(group, s.piece), k = AT(slot, g);
        if (k == main_ || groups.p[k].low <= w->floor + 2.f * near_ || AT(asked, k)++ % (points.p[k] / ASKS + 1)) continue;
        const Others x = {w, &group, g};
        Near h;
        if (probe_near(&o->tree, s.at, gap.p[k], other, &x, &h)) gap.p[k] = h.d;
    }
    // One that lies whole inside another, a tooth let deep into a closed gum, touches no surface and yet hangs nowhere. Asked of what is not
    // near anything alone, against all that is: a closed skin goes round what is in it once, also one that is made of several stuffs.
    Flags in = {0};
    SIZED(m, in, groups.n);
    FILL(in, 0);
    #define ALOFT(i) ((i) != main_ && AT(groups, i).low > w->floor + 2.f * near_ && AT(gap, i) > mostf(0.003f * o->big, 1.5f * near_))
    size_t far_ = 0;
    for (size_t i = 0; i < groups.n; i++) far_ += ALOFT(i);
    if (far_) {
        enum { LOOKS = 9 };
        Mem own;
        mem_open(&own);
        Tri3s rest = {0};
        for (size_t f = 0; f < o->piece.n; f++) if (!ALOFT(AT(slot, AT(group, o->piece.p[f])))) PUSH(&own, rest, tri_of(&o->mesh, f));
        const Winding round_ = winding_new(&own, rest, w->threads);
        Ids seen = {0}, held = {0}, passed = {0};
        SIZED(&own, seen, groups.n);
        SIZED(&own, held, groups.n);
        SIZED(&own, passed, groups.n);
        FILL(seen, 0);
        FILL(held, 0);
        FILL(passed, 0);
        for (size_t i = 0; i < asks.n; i++) {
            const size_t k = AT(slot, AT(group, asks.p[i].piece));
            if (!ALOFT(k) || AT(passed, k)++ % (points.p[k] / LOOKS + 1)) continue;
            seen.p[k]++;
            held.p[k] += winding_at(&round_, asks.p[i].at) > .9f;
        }
        for (size_t i = 0; i < groups.n; i++) in.p[i] = held.p[i] && held.p[i] * 2 > seen.p[i];
        mem_close(&own);
    }
    ProbeSpots air = {0};
    Flags flies = {0};
    SIZED(m, flies, groups.n);
    FILL(flies, 0);
    for (size_t i = 0; i < groups.n; i++) {
        const Group *x = &groups.p[i];
        if (!ALOFT(i) || in.p[i]) continue;
        const float down = x->low - w->floor;
        const ProbePiece *p = &AT(o->pieces, x->piece);
        PUSH(m, air, ((ProbeSpot){p->mid, leastf(gap.p[i], down), 1, p->part, F("a piece %s across, %s%s from the nearest thing", probe_mm(m, (double)len(sub(p->hi, p->lo))), probe_mm(m, (double)gap.p[i]), gap.p[i] >= 0.2f * o->big ? " or more" : "")}));
        flies.p[i] = 1;
    }
    #undef ALOFT
    // A lamp's shade, a firefly, the hands of a watch hang so by right, and a cone on ground that is not there: of one alone nobody can tell. But where ten and
    // more pieces of the same stuff are there and nine in ten of them touch something, the few that do not were forgotten: no blades of grass, and
    // with something of the model under them that they should lie on, for else the ground they stand on is not in the file.
    struct { size_t *p, n, cap; } kin = {0}, hang = {0};
    SIZED(m, kin, w->f->mats.n + 1);
    SIZED(m, hang, w->f->mats.n + 1);
    FILL(kin, 0);
    FILL(hang, 0);
    #define STUFF_OF(piece) (AT(w->f->parts, AT(o->pieces, piece).part).mat < w->f->mats.n ? AT(w->f->parts, AT(o->pieces, piece).part).mat : w->f->mats.n)
    for (uint32_t k = 0; air.n && k < n; k++) { AT(kin, STUFF_OF(k))++; AT(hang, STUFF_OF(k)) += AT(flies, AT(slot, group.p[k])); }
    for (int lost = 1; lost >= 0 && air.n; lost--) {
        ProbeSpots some = {0};
        Ids these = {0};
        Flags is = {0};
        SIZED(m, is, groups.n);
        FILL(is, 0);
        for (size_t i = 0, k = 0; i < groups.n; i++) {
            if (!flies.p[i]) continue;
            const uint32_t piece = groups.p[i].piece;
            const size_t stuff = STUFF_OF(piece);
            const ProbeMat *a = mat_of(w, AT(o->pieces, piece).part);
            const ProbePiece *q = &AT(o->pieces, piece);
            Hit under;
            const bool own = kin.p[stuff] >= 10 && hang.p[stuff] * 10 <= kin.p[stuff] && !q->sheet && bvh_ray(&o->tree, v3(q->mid.c[0], q->mid.c[1], q->lo.c[2] - 1e-4f * o->big), v3(0.f, 0.f, -1.f), o->big, &under) && !(a && (a->cut || a->blend || a->clear || a->glows));
            if (own == (lost == 1)) { PUSH(m, some, AT(air, k)); is.p[i] = 1; }
            k++;
        }
        for (uint32_t k = 0; w->f->marked && k < n; k++) if (AT(is, AT(slot, group.p[k]))) PUSH(m, these, k);
        if (!some.n) continue;
        const ProbeSpots g = probe_grouped(m, &some, 0.f);
        ProbeFind *l = tell(w, "in_air", false, F("%zu piece%s in the air, touching nothing%s: %s", some.n, some.n == 1 ? " hangs" : "s hang", lost ? ", where nearly all others of the same stuff do" : "", probe_where(m, w->f, &g, 3, also_of)), "take the crumb out (s.mend(loose=.02) drops what is under a fiftieth of the solid), or bring it to what it belongs to", g, "m to the nearest thing");
        l->marks = pieces_marked(w, &these);
        l->quiet = !lost;
    }
    #undef STUFF_OF
    // How many there are is in the line that says what the model is.
    if (air.n) { const ProbeSpots g = probe_grouped(m, &air, 0.f); o->aloft = air.n; o->gap = AT(g, 0); }

    // ---- into each other: how deep the points of the one lie in the other, which has to be closed for that
    const size_t each = once.n ? place(within(60000. / (double)once.n, 4., 48.)) : 0;
    Wide tree = {0};
    if (once.n) tree = bvh_wide(m, &o->tree, w->threads);
    Ids start = {0};
    SIZED(m, start, n + 1);
    FILL(start, 0);
    for (size_t i = 0; i < t.at.n; i++) start.p[t.at.p[i].piece + 1]++;
    for (size_t i = 0; i < n; i++) start.p[i + 1] += start.p[i];
    Ids by = {0}, next = {0};
    SIZED(m, by, t.at.n);
    SIZED(m, next, n);
    for (size_t i = 0; i < n; i++) next.p[i] = start.p[i];
    for (size_t i = 0; i < t.at.n; i++) by.p[next.p[t.at.p[i].piece]++] = (uint32_t)i;
    ProbeSpots deep = {0}, glass = {0}, rims = {0};
    Ids pushed = {0}, cutting = {0}, held_ = {0};
    // And the faces of each piece, for the panes.
    Ids face = {0}, first = {0};
    SIZED(m, first, n + 1);
    FILL(first, 0);
    SIZED(m, face, o->piece.n);
    for (size_t f = 0; f < o->piece.n; f++) first.p[o->piece.p[f] + 1]++;
    for (size_t i = 0; i < n; i++) first.p[i + 1] += first.p[i];
    for (size_t i = 0; i < n; i++) next.p[i] = first.p[i];
    for (size_t f = 0; f < o->piece.n; f++) face.p[next.p[o->piece.p[f]]++] = (uint32_t)f;
    for (size_t i = 0; i < once.n && i < 60000; i++) {
        const Pair x = once.p[i];
        float most_ = 0.f;
        V3 at = x.at;
        for (int k = 0; k < 2; k++) {
            const uint32_t in = k ? x.a : x.b, of = k ? x.b : x.a;
            const ProbePiece *o_ = &AT(o->pieces, of);
            const uint32_t from = start.p[in], many = start.p[in + 1] - from;
            if (!o_->closed || !many) continue;
            const Only it = {&o->piece, of};
            for (size_t q = 0; q < each && q < many; q++) {
                const V3 p = t.at.p[AT(by, from + q * many / (many < each ? many : each))].at;
                bool out = false;
                for (int a = 0; a < 3; a++) out |= p.c[a] < o_->lo.c[a] || p.c[a] > o_->hi.c[a];
                if (out) continue;
                Within c = {o, of, 0};
                Met h;
                Near d;
                wide_first(&tree, 0, p, unit(v3(0.5137f, 0.3391f, 0.7877f)), 4.f * o->big, counts, &c, &h);
                if (c.hits % 2 && probe_near(&o->tree, p, o->big, only, &it, &d) && d.d > most_) { most_ = d.d; at = p; }
            }
        }
        const ProbePiece *a = &AT(o->pieces, x.a), *b = &AT(o->pieces, x.b);
        const ProbeMat *ma = mat_of(w, a->part), *mb = mat_of(w, b->part);
        const uint32_t small = a->area < b->area ? a->part : b->part, large = small == a->part ? b->part : a->part;
        const char *names = small != large ? F("%s into %s", AT(w->f->parts, small).name, AT(w->f->parts, large).name) : NULL;
        const uint32_t less = a->area < b->area ? x.a : x.b;
        if (most_ > 0.0003f) { PUSH(m, deep, ((ProbeSpot){at, most_, 1, small, names})); PUSH(m, pushed, less); }
        // A flame is seen through too, and no pane: what it burns on stands in it.
        const bool pane_a = ma && ma->clear && !(ma->blend && ma->glows), pane_b = mb && mb->clear && !(mb->blend && mb->glows);
        if (pane_a == pane_b) continue;
        // Glass: does an edge of the one go through a face of the other?
        float cut = 0.f;
        V3 where = {{0.f, 0.f, 0.f}};
        size_t cuts = 0;
        for (int k = 0; k < 2; k++) {
            const uint32_t in = k ? x.a : x.b, of = k ? x.b : x.a;
            const ProbePiece *o_ = &AT(o->pieces, of);
            Only it = {&o->piece, of};
            for (uint32_t f = first.p[in]; f < first.p[in + 1]; f++) {
                const Tri3 c = tri_of(&o->mesh, AT(face, f));
                for (int e = 0; e < 3; e++) {
                    const V3 p = c.p[e], q = c.p[(e + 1) % 3], d = sub(q, p);
                    bool out = false;
                    for (int j = 0; j < 3; j++) out |= mostf(p.c[j], q.c[j]) < o_->lo.c[j] || leastf(p.c[j], q.c[j]) > o_->hi.c[j];
                    Met h;
                    if (out || !(len(d) > 0.f) || !wide_first(&tree, 0, p, unit(d), len(d), only_met, &it, &h)) continue;
                    const float past = leastf(h.t, len(d) - h.t);
                    where = add(where, add(p, mul(unit(d), h.t)));
                    cuts++;
                    cut = mostf(cut, past);
                }
            }
        }
        if (!cuts) continue;
        // Where a pane ends it is held: only what goes through the middle of it is seen.
        const ProbePiece *pane = pane_a ? a : b;
        where = mul(where, 1.f / (float)cuts);
        const V3 size = sub(pane->hi, pane->lo);
        const float widest = mostf(size.c[0], mostf(size.c[1], size.c[2]));
        bool held = false;
        for (int j = 0; j < 3; j++) held |= size.c[j] > 0.25f * widest && (where.c[j] < pane->lo.c[j] + 0.12f * size.c[j] || where.c[j] > pane->hi.c[j] - 0.12f * size.c[j]);
        const uint32_t through = pane_a ? x.b : x.a;
        if (held) { PUSH(m, rims, ((ProbeSpot){where, cut, 1, small, names})); PUSH(m, held_, through); } else { PUSH(m, glass, ((ProbeSpot){where, cut, 1, small, names})); PUSH(m, cutting, through); }
    }
    if (glass.n) {
        const ProbeSpots g = probe_grouped(m, &glass, 0.f);
        tell(w, "glass", false, F("%zu piece%s through a pane one sees through: %s", glass.n, glass.n == 1 ? " cuts" : "s cut", probe_where(m, w->f, &g, 3, through_of)), "seat the pane in a groove or on a rim: a cut shows as a line in the glass", g, "m")->marks = pieces_marked(w, &cutting);
        // A frame round a window, a wire through a shade: right in eleven models of eleven.
        AT(*w->out, w->out->n - 1).quiet = true;
    }
    if (rims.n) {
        const ProbeSpots g = probe_grouped(m, &rims, 0.f);
        ProbeFind *l = tell(w, "glass_rim", false, F("%zu pieces cut a pane at its rim: %s", rims.n, probe_where(m, w->f, &g, 3, NULL)), "nothing, where a frame holds it", g, "m");
        l->quiet = true;
        l->marks = pieces_marked(w, &held_);
        l->marks.reach = w->o->big * 0.03f;
    }
    if (deep.n) {
        const ProbeSpots g = probe_grouped(m, &deep, 0.f);
        ProbeFind *l = tell(w, "into", false, F("%zu pairs of pieces push into each other: %s", deep.n, probe_where(m, w->f, &g, 3, long_of)), "nothing, where they are fastened so", g, "m deep");
        l->quiet = true;
        l->marks = pieces_marked(w, &pushed);
        l->marks.reach = w->o->big * 0.03f;
    }
}
/// Whether the points something stands on lie on all sides of a place: no way from it has all of them on one side.
static bool stands_round(const V3s *l, V3 p) {
    enum { WAYS = 48 };
    for (int i = 0; i < WAYS; i++) {
        const float a = (float)i * (6.2831853f / (float)WAYS), x = cosf(a), y = sinf(a);
        bool beyond = false;
        for (size_t k = 0; k < l->n && !beyond; k++) beyond = (l->p[k].c[0] - p.c[0]) * x + (l->p[k].c[1] - p.c[1]) * y > 0.f;
        if (!beyond) return false;
    }
    return true;
}
/// What nearly stands: a foot like those it stands on, a little higher than they are and with nothing under it. A foot has a sole, which lies level and looks
/// down, and it stands apart: all that hangs together near the ground is one foot, so a rim, a wall's lowest course or a rolled blanket has none that is short.
typedef struct { V3 at; double area; float low, sole; V3 lo, hi; uint32_t part; } Foot;
LIST(Foot, Feet);
static int by_area(const void *a, const void *b) { const double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }
/// How far apart two stand, seen from above.
static float between(const Foot *a, const Foot *b) { float d2 = 0.f; for (int k = 0; k < 2; k++) { const float d = mostf(mostf(a->lo.c[k] - b->hi.c[k], b->lo.c[k] - a->hi.c[k]), 0.f); d2 += d * d; } return sqrtf(d2); }
static void feet(Work *w) {
    enum { MOST = 400 };
    Mem *m = w->m;
    const ProbeForm *o = w->o;
    const Mesh *s = &o->mesh;
    const float high = o->hi.c[2] - o->lo.c[2], tol = mostf(0.001f, 0.002f * high), upto = 0.03f * high, band = w->floor + 2.f * upto;
    // What goes into the ground stands in it, however little: a post, roots, stones.
    if (!(upto > tol) || w->floor < -tol) return;
    Ids up = alone(m, s->at.n), of = {0};
    Feet all = {0};
    V3s stands = {0};
    Reals area = {0};
    ProbeSpots at = {0};
    SIZED(m, of, s->at.n);
    FILL(of, PROBE_NONE);
    for (size_t c = 0; c < s->corners.n; c++) {
        const uint32_t a = s->corners.p[c], b = AT(s->corners, c % 3 == 2 ? c - 2 : c + 1);
        if (AT(s->at, a).c[2] <= band && AT(s->at, b).c[2] <= band) tied(up, a, b);
    }
    for (uint32_t v = 0; v < s->at.n; v++) {
        const V3 p = s->at.p[v];
        if (!(p.c[2] <= band)) continue;
        const uint32_t r = top(up, v);
        if (of.p[r] == PROBE_NONE) { of.p[r] = (uint32_t)all.n; PUSH(m, all, ((Foot){.low = FLT_MAX, .sole = FLT_MAX, .lo = p, .hi = p})); }
        Foot *y = &AT(all, of.p[r]);
        y->lo = lower(y->lo, p);
        y->hi = upper(y->hi, p);
        y->low = leastf(y->low, p.c[2]);
    }
    for (size_t t = 0; t < faces_of(s); t++) {
        const Tri3 x = tri_of(s, t);
        const V3 n = w->way.p[t];
        const float a = len(n), lo = leastf(x.p[0].c[2], leastf(x.p[1].c[2], x.p[2].c[2]));
        if (lo > w->floor + upto || !(n.c[2] < -.99f * a) || !(a > 0.f)) continue;
        // By its lowest corner, for the others may be over what is looked at.
        size_t first = t * 3;
        for (size_t c = first; c < t * 3 + 3; c++) if (AT(s->at, AT(s->corners, c)).c[2] < AT(s->at, AT(s->corners, first)).c[2]) first = c;
        Foot *y = &AT(all, AT(of, top(up, AT(s->corners, first))));
        if (!(y->area > 0.)) y->part = part_of(w, (uint32_t)t);
        y->at = add(y->at, mul(mid_of(&x), a));
        y->area += (double)a;
        y->sole = leastf(y->sole, lo);
    }
    if (all.n > MOST) return;
    for (size_t i = 0; i < all.n; i++) {
        Foot *y = &all.p[i];
        if (!(y->area > 0.)) continue;
        y->at = mul(y->at, (float)(1. / y->area));
        if (y->low > w->floor + tol) continue;
        PUSH(m, stands, y->at);
        PUSH(m, area, y->area);
    }
    // One that stands on a single foot has none that is short.
    if (area.n < 2) return;
    qsort(area.p, area.n, sizeof *area.p, by_area);
    const double usual = area.p[(area.n - 1) / 2];
    for (size_t i = 0; i < all.n; i++) {
        const Foot *y = &all.p[i];
        Hit h;
        if (y->low <= w->floor + tol || y->sole > w->floor + upto || y->area < .5 * usual || y->area > 2. * usual) continue;
        // Bricks of one course, toes of one paw: what stands beside it nearer than it is wide is one foot with it.
        const float wide_ = leastf(y->hi.c[0] - y->lo.c[0], y->hi.c[1] - y->lo.c[1]);
        bool apart = true;
        for (size_t k = 0; k < all.n && apart; k++) apart = k == i || between(y, &all.p[k]) > .5f * wide_;
        // Something of the thing itself under it, and it is no foot; what is higher between the feet is none either.
        if (!apart || bvh_ray(&o->tree, sub(y->at, v3(0.f, 0.f, 1e-4f * o->big)), v3(0.f, 0.f, -1.f), o->big, &h) || stands_round(&stands, y->at)) continue;
        PUSH(m, at, ((ProbeSpot){v3(y->at.c[0], y->at.c[1], y->sole), y->sole - w->floor, 1, y->part, NULL}));
    }
    // Few of many: where more are short than stand it is made so, and so are the claws of a bee.
    size_t like = 0;
    for (size_t i = 0; i < area.n; i++) like += area.p[i] > .5 * usual && area.p[i] < 2. * usual;
    if (!at.n || at.n >= like || usual < 2e-5 * (double)o->big * (double)o->big) return;
    const ProbeSpots g = probe_grouped(m, &at, 0.f);
    tell(w, "foot", false, F("it does not stand on all of its feet: %s over the ground", probe_where(m, w->f, &g, 3, long_of)), "bring them down to the lowest one, or tilt it until they rest", g, "m over the ground");
}

ProbeForm probe_shape(Mem *m, const ProbeFile *f, unsigned threads) {
    ProbeForm o = {0};
    Mesh all = {0};
    Data tri = {.kind = OF_U32, .u32 = {0}};
    o.lo = v3(FLT_MAX, FLT_MAX, FLT_MAX);
    o.hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    SIZED(m, tri.u32, f->tris.n);
    for (size_t t = 0; t < f->tris.n; t++) { tri.u32.p[t] = (uint32_t)t; for (int k = 0; k < 3; k++) { const V3 p = AT(f->at, f->tris.p[t].v[k]); o.lo = lower(o.lo, p); o.hi = upper(o.hi, p); } }
    const V3 size = sub(o.hi, o.lo);
    o.big = mostf(mostf(size.c[0], size.c[1]), mostf(size.c[2], 1e-9f));
    all = mesh_of_tris(m, f->at, f->tris);
    if (!mesh_set(m, &all, "tri", BY_FACE, &tri)) give_up("a triangle without its number");
    o.mesh = mesh_weld(m, &all, mostf(1e-5f * o.big, 1e-6f), threads);
    o.tri = mesh_layer(&o.mesh, "tri")->data.u32;
    o.edges = edges_of(m, &o.mesh, threads);
    o.tree = bvh_new(m, mesh_tri3s(m, o.mesh.at, o.mesh.corners), threads);
    return o;
}
void probe_pieces(Mem *m, const ProbeFile *f, ProbeForm *o) {
    Work w = {.m = m, .f = f, .o = o, .e = o->edges, .threads = 1};
    SIZED(m, w.way, faces_of(&o->mesh));
    for (size_t t = 0; t < w.way.n; t++) w.way.p[t] = face_way(&o->mesh, t);
    pieces(&w);
}
static Work begun(Mem *m, const ProbeFile *f, ProbeForm *o, unsigned threads, ProbeFinds *out) {
    Work w = {.m = m, .f = f, .o = o, .e = o->edges, .out = out, .threads = threads, .floor = o->lo.c[2]};
    const size_t n = faces_of(&o->mesh);
    SIZED(m, w.way, n);
    for (size_t t = 0; t < n; t++) w.way.p[t] = face_way(&o->mesh, t);
    pieces(&w);
    o->seen = probe_seen(m, f, o, threads);
    edges(&w);
    faces(&w);
    return w;
}
ProbeForm probe_sides(Mem *m, const ProbeFile *f, unsigned threads, ProbeFinds *out) {
    ProbeForm o = probe_shape(m, f, threads);
    begun(m, f, &o, threads, out);
    return o;
}
ProbeForm probe_form(Mem *m, const ProbeFile *f, unsigned threads, ProbeFinds *out) {
    ProbeForm o = probe_shape(m, f, threads);
    Work w = begun(m, f, &o, threads, out);
    narrow(&w);
    spikes(&w);
    loose(&w);
    feet(&w);
    return o;
}
