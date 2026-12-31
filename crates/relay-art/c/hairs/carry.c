// See hairs.h. By the skin's own turn and not by its bones: so it is right for shapes and for whatever else moves a skin. What is out of the skin its corners' normals say and not the triangle:
// so Unreal does it (HairStrandsBindingCommon.ush), and where soft weights pinch the inside of an elbow the two part, and short hair goes under the skin there. By the triangle's own way out it
// lay whole in this picture and was bald in the game.
#include "hairs/hairs.h"
#include "mesh/bvh.h"
#include <stdlib.h>

typedef struct { const Bvh *tree; const Ids *of; const V3s *lines; size_t n; HairsHeld *to; } Holding;
static void hold_some(void *of, size_t from, size_t to) {
    const Holding *a = of;
    for (size_t i = from; i < to; i++) {
        const V3 p = AT(*a->lines, i * a->n);
        Near q;
        const bool is = bvh_nearest(a->tree, p, FLT_MAX, &q);
        AT(a->to->tri, i) = is ? AT(*a->of, q.tri) : UINT32_MAX;
        AT(a->to->foot, i) = is ? q.at : p;
    }
}
HairsHeld hairs_held(Mem *m, const V3s *rest, const Ids *corners, const Flags *keep, const V3s *lines, size_t n, unsigned threads) {
    Mem own;
    Tri3s tris = {0};
    Ids of = {0};
    HairsHeld o = {0};
    mem_open(&own);
    for (size_t t = 0; t < keep->n; t++) {
        Tri3 x;
        if (!keep->p[t]) continue;
        for (int k = 0; k < 3; k++) x.p[k] = AT(*rest, AT(*corners, t * 3 + (size_t)k));
        // One without a face has no way to turn.
        if (!(len(cross(sub(x.p[1], x.p[0]), sub(x.p[2], x.p[0]))) > 1e-14f)) continue;
        PUSH(&own, tris, x);
        PUSH(&own, of, (uint32_t)t);
    }
    SIZED(m, o.tri, lines->n / n);
    SIZED(m, o.foot, o.tri.n);
    const Bvh tree = bvh_on(&own, tris, threads);
    share(o.tri.n, 256, threads, hold_some, &(Holding){&tree, &of, lines, n, &o});
    mem_close(&own);
    return o;
}

/// A triangle's own three ways: along its first side, across that in it, and out of it; and its corners by the first two, the first at nought.
typedef struct { V3 way[3]; float x1, x2, y2; } Ways;
static bool lies(const V3 p[3], Ways *o) {
    const V3 a = sub(p[1], p[0]), b = sub(p[2], p[0]), out = cross(a, b);
    if (!(len(out) > 1e-14f)) return false;
    o->way[0] = unit(a); o->way[2] = unit(out); o->way[1] = cross(o->way[2], o->way[0]);
    o->x1 = len(a); o->x2 = dot(b, o->way[0]); o->y2 = dot(b, o->way[1]);
    return o->x1 > 1e-9f && o->y2 > 1e-9f;
}
typedef struct { const HairsHeld *h; const V3s *rest, *now, *out_rest, *out_now; const Ids *corners; V3s *lines; size_t n, by; } Carrying;
/// `way` turned the least that has its third as the skin is smooth there, by the shares of its corners.
static void smooth(V3 way[3], const V3s *out, size_t t, const float share[3]) {
    V3 o = v3(0.f, 0.f, 0.f);
    for (size_t k = 0; k < 3; k++) o = add(o, mul(AT(*out, t * 3 + k), share[k]));
    if (!(len(o) > 1e-6f)) return;
    o = unit(o);
    const V3 a = sub(way[0], mul(o, dot(way[0], o)));
    if (!(len(a) > 1e-3f)) return;
    way[2] = o; way[0] = unit(a); way[1] = cross(o, way[0]);
}
static void carry_some(void *of, size_t from, size_t to) {
    const Carrying *a = of;
    for (size_t i = from; i < to; i++) {
        const uint32_t t = AT(a->h->tri, i * a->by);
        const V3 foot = AT(a->h->foot, i * a->by);
        V3 *line = SPAN(*a->lines, i * a->n, a->n), was[3], is[3];
        if (t == UINT32_MAX) continue;
        for (size_t k = 0; k < 3; k++) { const uint32_t c = AT(*a->corners, (size_t)t * 3 + k); was[k] = AT(*a->rest, c); is[k] = AT(*a->now, c); }
        Ways w, s;
        if (!lies(was, &w)) continue;
        // Where on it: shares of its corners, which it keeps however it is drawn out.
        const V3 off = sub(foot, was[0]);
        const float v = dot(off, w.way[1]) / w.y2, u = (dot(off, w.way[0]) - v * w.x2) / w.x1;
        const float share_[3] = {1.f - u - v, u, v};
        const V3 now = add(is[0], add(mul(sub(is[1], is[0]), u), mul(sub(is[2], is[0]), v)));
        V3 way[3] = {w.way[0], w.way[1], w.way[2]};
        if (lies(is, &s)) {
            // Its first side alone would turn a hair by how the triangle is pulled askew: what of that is turning is the nearest turn to all of it.
            const float f00 = s.x1 / w.x1, f01 = (s.x2 - s.x1 * w.x2 / w.x1) / w.y2, f11 = s.y2 / w.y2, l = hypotf(f00 + f11, f01), c = (f00 + f11) / l, d = -f01 / l;
            way[0] = add(mul(s.way[0], c), mul(s.way[1], d));
            way[1] = sub(mul(s.way[1], c), mul(s.way[0], d));
            way[2] = s.way[2];
        }
        if (a->out_rest && a->out_now) { smooth(w.way, a->out_rest, t, share_); smooth(way, a->out_now, t, share_); }
        for (size_t k = 0; k < a->n; k++) {
            const V3 q = sub(line[k], foot);
            line[k] = add(now, add(add(mul(way[0], dot(q, w.way[0])), mul(way[1], dot(q, w.way[1]))), mul(way[2], dot(q, w.way[2]))));
        }
    }
}
static const V3s *outs(const Mesh *a, size_t n) { const Layer *l = mesh_layer(a, "normal"); return l && l->by == BY_CORNER && l->data.kind == OF_V3 && l->data.v3.n == n ? &l->data.v3 : NULL; }
void hairs_carry(const HairsHeld *h, const Mesh *rest, const Mesh *now, V3s *lines, size_t n, size_t by, unsigned threads) {
    // Its corners are the rest's: a lining that does not show has none at a moment.
    const size_t all = rest->corners.n;
    share(lines->n / n, 1024, threads, carry_some, &(Carrying){h, &rest->at, &now->at, outs(rest, all), outs(now, all), &rest->corners, lines, n, by});
}

// ---- what a bend does to them
/// How far through flesh it goes, where it comes out of it again, and where it went in: what lies along the skin dips under it here and there, and that is not seen.
static float through(const Bvh *tree, const V3 *line, size_t n, V3 *at) {
    float deep = 0.f, gone = 0.f, in = -1.f;
    V3 went = line[0];
    for (size_t k = 0; k + 1 < n; k++) {
        const V3 d = sub(line[k + 1], line[k]), way = unit(d);
        const float far = len(d);
        float past = 0.f;
        Hit h;
        for (int turn = 0; turn < 8 && far > 0.f && bvh_next(tree, line[k], way, past, far, &h); turn++) {
            const Tri3 *t = &AT(tree->tris, h.tri);
            const bool out = dot(way, cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0]))) > 0.f;
            if (!out) { in = gone + h.t; went = add(line[k], mul(way, h.t)); }
            else if (in >= 0.f) { if (gone + h.t - in > deep) { deep = gone + h.t - in; *at = went; } in = -1.f; }
            past = h.t;
        }
        gone += far;
    }
    return deep;
}
/// Whether the farther half of it lies under the skin.
static bool under(const Bvh *tree, const V3 *line, size_t n) {
    for (int q = 1; q < 3; q++) {
        const V3 p = line[(n - 1) * (size_t)q / 2];
        Near h;
        if (!bvh_nearest(tree, p, FLT_MAX, &h)) return false;
        const Tri3 *t = &AT(tree->tris, h.tri);
        if (!(dot(sub(p, h.at), unit(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])))) < -2e-4f)) return false;
    }
    return true;
}
typedef struct { const HairsSome *s; const Bvh *was, *is; Floats deep, wide, along; V3s at; Flags sunk; } Looking;
static void look_some(void *of, size_t from, size_t to) {
    const Looking *a = of;
    const HairsSome *s = a->s;
    for (size_t i = from; i < to; i++) {
        const V3 *was = SPAN(s->was, i * s->n, s->n), *is = SPAN(s->is, i * s->n, s->n);
        float long_ = 0.f, size[2] = {0.f, 0.f};
        V3 none;
        for (size_t k = 0; k + 1 < s->n; k++) long_ += len(sub(is[k + 1], is[k]));
        const float deep = through(a->is, is, s->n, &AT(a->at, i));
        AT(a->deep, i) = deep > mostf(long_ * .25f, .004f) && !(through(a->was, was, s->n, &none) > deep / 2.f) ? deep : 0.f;
        AT(a->along, i) = long_;
        AT(a->sunk, i) = under(a->is, is, s->n) && !under(a->was, was, s->n);
        const uint32_t t = AT(s->tri, i);
        if (t == UINT32_MAX) { AT(a->wide, i) = 1.f; continue; }
        for (int q = 0; q < 2; q++) { V3 p[3]; for (size_t k = 0; k < 3; k++) p[k] = AT(*(q ? s->now : s->rest), AT(*s->corners, (size_t)t * 3 + k)); size[q] = len(cross(sub(p[1], p[0]), sub(p[2], p[0]))); }
        AT(a->wide, i) = size[1] / mostf(size[0], 1e-14f);
    }
}
static Tri3s skin_at(Mem *m, const HairsSome *s, const V3s *at) {
    Tri3s o = {0};
    for (size_t t = 0; t < s->keep->n; t++) if (s->keep->p[t]) { Tri3 x; for (size_t k = 0; k < 3; k++) x.p[k] = AT(*at, AT(*s->corners, t * 3 + k)); PUSH(m, o, x); }
    return o;
}
/// The barest place: a die of space as wide as a hair is long, and no narrower than 2 cm, where the most of those that stand in it, at least three of four and no fewer than ROOT there, have sunk: within a crease half of them do, and nobody sees it.
typedef struct { int64_t die[3]; uint32_t id; } InDie;
LIST(InDie, InDice);
static int by_die(const void *a, const void *b) {
    const InDie *x = a, *y = b;
    for (int k = 0; k < 3; k++) if (x->die[k] != y->die[k]) return x->die[k] < y->die[k] ? -1 : 1;
    return x->id < y->id ? -1 : x->id > y->id;
}
typedef struct { float share; V3 at; } Bare;
static Bare barest(Mem *m, const Looking *a) {
    enum { ROOT = 12 };
    const HairsSome *s = a->s;
    const size_t many = s->tri.n;
    InDice d = {0};
    double along = 0.;
    Bare o = {0};
    for (size_t i = 0; i < many; i++) along += (double)a->along.p[i];
    const float side = mostf((float)(along / (double)(many ? many : 1)), .02f);
    for (size_t i = 0; i < many; i++) {
        InDie x = {.id = (uint32_t)i};
        for (int k = 0; k < 3; k++) x.die[k] = (int64_t)floorf(withinf(AT(s->is, i * s->n).c[k] / side, -1e9f, 1e9f));
        PUSH(m, d, x);
    }
    if (d.n) qsort(d.p, d.n, sizeof *d.p, by_die);
    for (size_t i = 0, e; i < d.n; i = e) {
        size_t sunk = 0;
        V3 mid = v3(0.f, 0.f, 0.f);
        for (e = i; e < d.n && !memcmp(d.p[e].die, d.p[i].die, sizeof d.p[i].die); e++) if (a->sunk.p[d.p[e].id]) { sunk++; mid = add(mid, AT(s->is, d.p[e].id * s->n)); }
        const float share_ = (float)sunk / (float)(e - i);
        if (e - i >= ROOT && share_ >= .75f && share_ > o.share) o = (Bare){share_, mul(mid, 1.f / (float)sunk)};
    }
    return o;
}
const char *hairs_amiss(Mem *m, const HairsSome *s, unsigned threads) {
    enum { FEW = 50, WIDE = 3 };                         // one in so many is no matter; skin so many times as large has a third of its hairs
    Mem own;
    const size_t many = s->tri.n;
    mem_open(&own);
    const Bvh was = bvh_new(&own, skin_at(&own, s, s->rest), threads), is = bvh_new(&own, skin_at(&own, s, s->now), threads);
    Looking a = {.s = s, .was = &was, .is = &is};
    SIZED(&own, a.deep, many);
    SIZED(&own, a.wide, many);
    SIZED(&own, a.at, many);
    SIZED(&own, a.along, many);
    SIZED(&own, a.sunk, many);
    share(many, 64, threads, look_some, &a);
    size_t in = 0, wide_ = 0, worst[2] = {0, 0};
    for (size_t i = 0; i < many; i++) {
        in += a.deep.p[i] > 0.f;
        wide_ += a.wide.p[i] > (float)WIDE;
        if (a.deep.p[i] > a.deep.p[worst[0]]) worst[0] = i;
        if (a.wide.p[i] > a.wide.p[worst[1]]) worst[1] = i;
    }
    const char *o = NULL;
    if (many && in * FEW > many) {
        const V3 p = a.at.p[worst[0]];
        o = ask_say(m, "Here %.0f %% of them go in at one side of the skin and come out at another, worst at [%.3g, %.3g, %.3g], %.0f mm of flesh: shorter there", 100. * (double)in / (double)many, (double)p.c[0], (double)p.c[1], (double)p.c[2], (double)a.deep.p[worst[0]] * 1e3);
    }
    const Bare b = barest(&own, &a);
    if (b.share > 0.f) o = ask_say(m, "%s%s%.0f %% of those at [%.3g, %.3g, %.3g] sink under the skin, which shows bare, in Unreal too: let them stand more there, or bend over a longer stretch", o ? o : "", o ? ". " : "Here ", 100. * (double)b.share, (double)b.at.c[0], (double)b.at.c[1], (double)b.at.c[2]);
    if (many && wide_ * FEW > many) {
        const V3 p = AT(s->is, worst[1] * s->n);
        o = ask_say(m, "%s%s%.0f %% of them stand on skin drawn out to more than %d times its size, worst at [%.3g, %.3g, %.3g], %.1f times: it shows between them; softer weights there", o ? o : "", o ? ". " : "Here ", 100. * (double)wide_ / (double)many, WIDE, (double)p.c[0], (double)p.c[1], (double)p.c[2], (double)a.wide.p[worst[1]]);
    }
    mem_close(&own);
    return o;
}
