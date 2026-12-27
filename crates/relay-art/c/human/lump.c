// What a recipe melts into a head made from the cage: a horn, a tusk, a snout. The head's own triangles stay as they are; where the melted
// skin stands out of it, it is meshed on its own, its rim just under the skin. Where something is taken out, the head's skin sinks into it.
// The C of src/rig/human/lump.rs.
#include "human/head.h"
#include <float.h>

typedef struct { Form form; V3 lo, hi; } Stands;
LIST(Stands, Standing);
static V3 less3(V3 p, float k) { return v3(p.c[0] - k, p.c[1] - k, p.c[2] - k); }
static V3 more3(V3 p, float k) { return v3(p.c[0] + k, p.c[1] + k, p.c[2] + k); }
/// The pieces a recipe added that reach a head whose skin is `head` metres off a place, as boxes.
static Box3s near_boxes(Mem *m, const FleshField *f, PlaceNumber head, bool join, float cm) {
    Box3s out = {0};
    for (size_t i = 0; i < f->pieces.n; i++) {
        const Flesh *p = &AT(f->pieces, i);
        if (p->part.is != PART_OWN || (p->what.is == FLESH_JOIN) != join || p->shape.is != SHAPE_FORM) continue;
        float k = p->what.is == FLESH_JOIN || p->what.is == FLESH_TAKE ? p->what.by : 0.f;
        Box3 b = grow_box(&p->shape.form);
        // Does any of its skin come near the head's?
        bool hit = false;
        for (int j = 0; j < 729 && !hit; j++) {
            int t[3] = {j % 9, j / 9 % 9, j / 81};
            V3 q;
            for (int x = 0; x < 3; x++) q.c[x] = b.lo.c[x] + (b.hi.c[x] - b.lo.c[x]) * ((float)t[x] / 8.f);
            hit = fabsf(number_at(head, q)) < 0.6f * cm + k && grow_far(&p->shape.form, q) < 0.3f * cm + k;
        }
        if (hit) PUSH(m, out, ((Box3){less3(b.lo, k), more3(b.hi, k)}));
    }
    return out;
}
static bool same3(V3 a, V3 b) { return a.c[0] == b.c[0] && a.c[1] == b.c[1] && a.c[2] == b.c[2]; }
static bool stands_on(const Stands *s, PlaceNumber cut, Box3s reach, const Standing *all) {
    bool over = true;
    for (int i = 0; i < 8 && over; i++) over = number_at(cut, v3(i & 1 ? s->hi.c[0] : s->lo.c[0], i & 2 ? s->hi.c[1] : s->lo.c[1], i & 4 ? s->hi.c[2] : s->lo.c[2])) > 0.f;
    if (over) return true;
    for (size_t i = 0; i < reach.n; i++) if (same3(AT(reach, i).lo, s->lo) && same3(AT(reach, i).hi, s->hi)) return true;
    for (size_t i = 0; i < all->n; i++) { const Stands *o = &AT(*all, i); bool meets = true; for (int k = 0; k < 3; k++) meets &= s->lo.c[k] < o->hi.c[k] && s->hi.c[k] > o->lo.c[k]; if (meets) return true; }
    return false;
}
/// The pieces that stand out of a head: those that reach it, those that reach them, and those over the neck altogether.
static Standing standing(Mem *m, const FleshField *f, PlaceNumber head, PlaceNumber cut, float cm) {
    Standing rest = {0}, all = {0};
    for (size_t i = 0; i < f->pieces.n; i++) {
        const Flesh *p = &AT(f->pieces, i);
        if (p->part.is != PART_OWN || p->what.is != FLESH_JOIN || p->shape.is != SHAPE_FORM) continue;
        Box3 b = grow_box(&p->shape.form);
        PUSH(m, rest, ((Stands){p->shape.form, less3(b.lo, p->what.by), more3(b.hi, p->what.by)}));
    }
    Box3s reach = near_boxes(m, f, head, true, cm);
    for (;;) {
        // What a round finds is added after it, so that it does not count in the same one.
        Standing on = {0}, off = {0};
        for (size_t i = 0; i < rest.n; i++) { Stands s = AT(rest, i); if (stands_on(&s, cut, reach, &all)) PUSH(m, on, s); else PUSH(m, off, s); }
        rest = off;
        if (!on.n) return all;
        for (size_t i = 0; i < on.n; i++) PUSH(m, all, AT(on, i));
    }
}
/// How thick a piece is by a place.
static float thick(const Form *l, V3 p) {
    if (l->is == FORM_BAR) { V3 d = sub(l->b, l->a); return l->ra + (l->rb - l->ra) * withinf(dot(sub(p, l->a), d) / mostf(dot(d, d), 1e-9f), 0.f, 1.f); }
    return leastf(leastf(leastf(FLT_MAX, l->b.c[0]), l->b.c[1]), l->b.c[2]);
}
typedef struct { Standing forms; PlaceNumber head, cut, size; float cm, cell; } Out;
static float right_of(const void *of, V3 p) { (void)of; return p.c[0]; }
static float over_cut(const void *of, V3 p) { const Out *o = of; return number_at(o->cut, p) - 0.3f * o->cm; }
static float out_of(const void *of, V3 p) { const Out *o = of; return number_at(o->head, p) - 0.06f * o->cm; }
/// Fine where it grows out of the skin, and as fine as it is thin.
static float fine(const void *of, V3 p) {
    const Out *o = of;
    float by = o->cm, least = 0.f;
    for (size_t i = 0; i < o->forms.n; i++) { const Form *l = &AT(o->forms, i).form; float far = fabsf(grow_far(l, p)); if (!i || rank(far) < rank(least)) { least = far; by = thick(l, p); } }
    return leastf(leastf(number_at(o->size, p), mostf(0.8f * by, 1.2f * o->cell)), 0.3f * o->cm + 0.3f * mostf(number_at(o->head, p), 0.f));
}
Rind lump_out(Mem *m, const FleshField *f, PlaceNumber head, PlaceNumber cut, float cm, PlaceNumber size, unsigned threads) {
    Out o = {.forms = standing(m, f, head, cut, cm), .head = head, .cut = cut, .size = size, .cm = cm};
    if (!o.forms.n) return (Rind){0};
    V3 lo = all3(FLT_MAX), hi = all3(-FLT_MAX);
    for (size_t i = 0; i < o.forms.n; i++) { lo = lower(lo, AT(o.forms, i).lo); hi = upper(hi, AT(o.forms, i).hi); }
    // Fine enough for the melt, and never so fine that a great horn asks for too much.
    float wide = mostf(mostf(mostf(0.f, hi.c[0] - lo.c[0]), hi.c[1] - lo.c[1]), hi.c[2] - lo.c[2]), c = o.cell = mostf(0.20f * cm, wide / 160.f);
    hi.c[0] = mostf(hi.c[0], -lo.c[0]);
    RindRoom r = {v3(-2.f * c, lo.c[1] - 2.f * c, lo.c[2] - 2.f * c), {v3(1.f, 0.f, 0.f), v3(0.f, 1.f, 0.f), v3(0.f, 0.f, 1.f)}, v3(hi.c[0] + 4.f * c, hi.c[1] - lo.c[1] + 4.f * c, hi.c[2] - lo.c[2] + 4.f * c), c};
    Rind s = rind_of(m, f, &r, threads);
    rind_keep(m, &s, (PlaceNumber){right_of, 0}, c * 0.3f, threads);
    rind_keep(m, &s, (PlaceNumber){over_cut, &o}, c * 0.25f, threads);
    rind_keep(m, &s, (PlaceNumber){out_of, &o}, c * 0.2f, threads);
    if (!s.tris.n) return s;
    Map3 none = {0};
    rind_even(m, &s, f, (PlaceNumber){fine, &o}, 6, &none, false, threads);
    // The rim goes under the skin it grows from.
    Edges rims = rind_rims(m, &s);
    Flags rim = {0};
    SIZED(m, rim, s.at.n);
    FILL(rim, 0);
    for (size_t i = 0; i < rims.n; i++) { Edge e = AT(rims, i); if (AT(s.at, e.v[0]).c[0] > 1e-7f || AT(s.at, e.v[1]).c[0] > 1e-7f) AT(rim, e.v[0]) = AT(rim, e.v[1]) = 1; }
    for (size_t v = 0; v < s.at.n; v++) {
        if (!AT(rim, v)) continue;
        V3 p = AT(s.at, v), g;
        float d = number_at(head, p), e = 0.05f * cm;
        if (d > 0.8f * cm) continue;
        for (int k = 0; k < 3; k++) { V3 a = p, b = p; a.c[k] += e; b.c[k] -= e; g.c[k] = (number_at(head, a) - number_at(head, b)) / (2.f * e); }
        float l = dot(g, g);
        if (l < 1e-3f) continue;
        V3 to = sub(p, mul(g, (d + 0.07f * cm) / l));
        if (p.c[0] < 1e-7f) to.c[0] = 0.f;
        AT(s.at, v) = to;
    }
    return s;
}
Box3s lump_taken(Mem *m, const FleshField *f, PlaceNumber head, float cm) { return near_boxes(m, f, head, false, cm); }
static bool in_boxes(Box3s all, V3 q) {
    for (size_t i = 0; i < all.n; i++) { Box3 b = AT(all, i); bool in = true; for (int k = 0; k < 3; k++) in &= q.c[k] > b.lo.c[k] && q.c[k] < b.hi.c[k]; if (in) return true; }
    return false;
}
V3 lump_taken_on(Box3s taken, float cm, const FleshField *f, V3 p) {
    if (!(in_boxes(taken, p) || in_boxes(taken, over_x(p))) || flesh_at(f, p) < 0.04f * cm) return p;
    V3 q = p;
    for (int i = 0; i < 12; i++) {
        V3 by = sub(flesh_onto(f, q, 0.05f * cm, 0.5f * cm, 3), q);
        q = add(q, by);
        if (len(by) < 0.005f * cm) break;
    }
    if (p.c[0] == 0.f) q.c[0] = 0.f;
    return q;
}
