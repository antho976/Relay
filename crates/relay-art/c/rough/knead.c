// Steps of a clay put down, moved and made larger, and what a recipe's words are looked up by.
#include "rough/in.h"

static const V3 WAYS[3] = {{{1.f, 0.f, 0.f}}, {{0.f, 1.f, 0.f}}, {{0.f, 0.f, 1.f}}};
static V3 over(V3 p) { return v3(-p.c[0], p.c[1], p.c[2]); }
RoughStep *knead_last(RoughSteps *s) { return &AT(*s, s->n - 1); }
/// Its other half too: the same with left and right changed over.
static void twice(Mem *m, RoughSteps *s, bool both) {
    if (!both) return;
    RoughStep one = *knead_last(s), o = one;
    o.at = o.by = o.more = (V3s){0};
    for (size_t i = 0; i < one.at.n; i++) PUSH(m, o.at, over(AT(one.at, i)));
    for (size_t i = 0; i < one.by.n; i++) { V3 b = AT(one.by, i); PUSH(m, o.by, one.is == ROUGH_LIMB ? v3(b.c[0], b.c[1], -b.c[2]) : b); }
    for (size_t i = 0; i < one.more.n; i++) PUSH(m, o.more, over(AT(one.more, i)));
    for (int k = 0; k < 3; k++) o.ways[k] = over(o.ways[k]);
    PUSH(m, *s, o);
}
static RoughStep step(RoughIs is, float join) { RoughStep o = {.is = is, .join = join}; for (int k = 0; k < 3; k++) o.ways[k] = WAYS[k]; return o; }
void knead_ball(Mem *m, RoughSteps *s, V3 at, V3 r, float join, bool both) {
    RoughStep o = step(ROUGH_BALL, join);
    PUSH(m, o.at, at); PUSH(m, o.by, r);
    PUSH(m, *s, o);
    twice(m, s, both);
}
void knead_limb(Mem *m, RoughSteps *s, const V3 *at, const V3 *by, size_t n, V3 up, float join, bool both) {
    RoughStep o = step(ROUGH_LIMB, join);
    o.ways[2] = unit(up);
    for (size_t i = 0; i < n; i++) { PUSH(m, o.at, at[i]); PUSH(m, o.by, by[i]); }
    PUSH(m, *s, o);
    twice(m, s, both);
}
void knead_flap(Mem *m, RoughSteps *s, const V3 *rim, size_t n, const V3 *in, size_t more, V3 to, float thick, float join, bool both) {
    RoughStep o = step(ROUGH_FLAP, join);
    V3 z = unit(to), x = unit(cross(fabsf(z.c[2]) < 0.9f ? WAYS[2] : WAYS[1], z));
    o.ways[0] = x, o.ways[1] = cross(z, x), o.ways[2] = z, o.thick = thick;
    for (size_t i = 0; i < n; i++) PUSH(m, o.at, rim[i]);
    for (size_t i = 0; i < more; i++) PUSH(m, o.more, in[i]);
    PUSH(m, *s, o);
    twice(m, s, both);
}
void knead_line(Mem *m, RoughSteps *s, const V3 *at, size_t n, float wide, float high, bool both) {
    RoughStep o = step(ROUGH_LINE, 0.f);
    o.wide = wide, o.high = high;
    for (size_t i = 0; i < n; i++) PUSH(m, o.at, at[i]);
    PUSH(m, *s, o);
    twice(m, s, both);
}
void knead_mesh(Mem *m, RoughSteps *s, V3s at, Tris tris, const char *mark) {
    if (!tris.n) return;
    struct { Mesh *p; size_t n, cap; } one = {0};
    PUSH(m, one, mesh_of_tris(m, at, tris));
    RoughStep o = step(ROUGH_BODY, 0.f);
    o.body = one.p, o.mark = mark;
    PUSH(m, *s, o);
}
void knead_keep(Mem *m, RoughSteps *s, V3 at, V3 way, float far) {
    // A box whose one side is the plane.
    V3 z = unit(way), x = unit(cross(fabsf(z.c[2]) < 0.9f ? WAYS[2] : WAYS[1], z)), y = cross(z, x);
    static const Tri SIDES[12] = {{{0, 2, 1}}, {{1, 2, 3}}, {{4, 5, 6}}, {{5, 7, 6}}, {{0, 1, 4}}, {{1, 5, 4}}, {{2, 6, 3}}, {{3, 6, 7}}, {{0, 4, 2}}, {{2, 4, 6}}, {{1, 3, 5}}, {{3, 7, 5}}};
    V3s p = {0};
    Tris t = {0};
    for (int i = 0; i < 8; i++) PUSH(m, p, add(at, add(add(mul(x, i & 1 ? far : -far), mul(y, i & 2 ? far : -far)), mul(z, i & 4 ? 2.f * far : 0.f))));
    for (int i = 0; i < 12; i++) PUSH(m, t, SIDES[i]);
    knead_mesh(m, s, p, t, NULL);
    knead_last(s)->keep = true;
}
/// A body's mesh belongs to this list alone, made by `knead_mesh`.
static Mesh *own_mesh(RoughStep *s) { return s->body ? (Mesh *)(uintptr_t)s->body : NULL; }
void knead_move(RoughSteps *s, V3 by) {
    for (size_t i = 0; i < s->n; i++) {
        RoughStep *x = &AT(*s, i);
        Mesh *b = own_mesh(x);
        if (b) for (size_t k = 0; k < b->at.n; k++) AT(b->at, k) = add(AT(b->at, k), by);
        for (size_t k = 0; k < x->at.n; k++) AT(x->at, k) = add(AT(x->at, k), by);
        for (size_t k = 0; k < x->more.n; k++) AT(x->more, k) = add(AT(x->more, k), by);
    }
}
void knead_turn(RoughSteps *s, Quat q) {
    for (size_t i = 0; i < s->n; i++) {
        RoughStep *x = &AT(*s, i);
        Mesh *b = own_mesh(x);
        if (b) for (size_t k = 0; k < b->at.n; k++) AT(b->at, k) = quat_turn(q, AT(b->at, k));
        for (size_t k = 0; k < x->at.n; k++) AT(x->at, k) = quat_turn(q, AT(x->at, k));
        for (size_t k = 0; k < x->more.n; k++) AT(x->more, k) = quat_turn(q, AT(x->more, k));
        for (int k = 0; k < 3; k++) x->ways[k] = quat_turn(q, x->ways[k]);
    }
}
void knead_size(RoughSteps *s, float by) {
    for (size_t i = 0; i < s->n; i++) {
        RoughStep *x = &AT(*s, i);
        Mesh *b = own_mesh(x);
        if (b) for (size_t k = 0; k < b->at.n; k++) AT(b->at, k) = mul(AT(b->at, k), by);
        for (size_t k = 0; k < x->at.n; k++) AT(x->at, k) = mul(AT(x->at, k), by);
        for (size_t k = 0; k < x->more.n; k++) AT(x->more, k) = mul(AT(x->more, k), by);
        for (size_t k = 0; k < x->by.n; k++) { V3 r = AT(x->by, k); AT(x->by, k) = x->is == ROUGH_LIMB ? v3(r.c[0] * by, r.c[1] * by, r.c[2]) : mul(r, by); }
        x->thick *= by;
        if (x->join > 0.f) x->join *= by;
        x->wide *= by, x->high *= by;
    }
}

float rough_set(const RoughAsk *a, const char *name, float usual) {
    for (size_t i = 0; i < a->sets.n; i++) if (!strcmp(AT(a->sets, i).name, name)) return AT(a->sets, i).v;
    return usual;
}
static const char *sided(Mem *m, const char *name, const char *side) {
    const char *star = strchr(name, '*');
    return star ? rig_words(m, "%.*s%s%s", (int)(star - name), name, side, star + 1) : name;
}
void rough_spot(Mem *m, RoughSpots *s, const char *name, V3 at, bool both) {
    PUSH(m, *s, (RoughSpot){sided(m, name, "l"), at});
    if (both) PUSH(m, *s, (RoughSpot){sided(m, name, "r"), over(at)});
}
void rough_moved(RoughSpots *s, Quat q, V3 by, float size) { for (size_t i = 0; i < s->n; i++) AT(*s, i).at = mul(add(quat_turn(q, AT(*s, i).at), by), size); }
