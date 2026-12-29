// A figure's garments as they are settled where its joints bend far: what lies on what, what holds what, and what is sewn on.
#include "flex/in.h"

#define HANGS_FREE 0.20f                                     // what swings hangs free from this far over the hips; higher up it lies on what it lay on at rest
#define SEWN 0.014f                                          // how far off a garment's own cloth a pocket may lie all over and still be sewn on it
#define WHOLE_ 0.046f                                        // a piece no larger than this from its middle, a button or a buckle, goes whole
#define HELD_BY 0.03f                                        // an upper end that lies this near to what is under it is held to it: a waistband
#define HELD_WIDE 0.15f                                      // the least such an end is across: not the lip of a slash
#define HELD_WHOLE 0.02f                                     // so far down from there it is held as much,
#define HELD_TO 0.06f                                        // and from here on not at all
#define BELTED 0.012f                                        // what has a belt no further over it is held by that,
#define BELT_HIGH 0.15f                                      // and this is the most a belt is from its lowest to its highest
enum { UNDER_MOST = 120 };

V3s flex_outs(Mem *m, V3s x, Tris tris) {
    V3s n = {0};
    ZEROES(m, n, x.n);
    for (size_t t = 0; t < tris.n; t++) {
        const Tri3 p = tri_at(x, tris.p[t]);
        const V3 d = side_out(&p);
        for (int i = 0; i < 3; i++) { V3 *o = &AT(n, tris.p[t].v[i]); *o = add(*o, d); }
    }
    for (size_t v = 0; v < n.n; v++) n.p[v] = unit(n.p[v]);
    return n;
}
static uint32_t root(Ids up, uint32_t v) { while (AT(up, v) != v) { up.p[v] = AT(up, up.p[v]); v = up.p[v]; } return v; }
static uint32_t bits(float x) { uint32_t b; memcpy(&b, &x, 4); return b; }

typedef struct { V3s at; Tris own; Ids of, large; Bvh tree; Flags on; float k; } Sewing;
static void sewn_some(void *of, size_t from_, size_t to) {
    Sewing *w = of;
    for (size_t t = from_; t < to; t++) {
        const float k = w->k;
        const Tri3 t3 = tri_at(w->at, w->own.p[t]);
        const V3 n = facing(t3);
        V3 from = add(middle3(&t3), mul(n, -5e-5f * k));
        float left = SEWN * k;
        w->on.p[t] = 0;
        for (int i = 0; i < 6; i++) {
            Hit h;
            if (!bvh_ray(&w->tree, from, mul(n, -1.f), left, &h)) break;
            const uint32_t q = h.tri;
            if (AT(w->of, q) != w->of.p[t] && AT(w->large, w->of.p[q]) > AT(w->large, w->of.p[t]) && dot(n, facing(tri_at(w->at, w->own.p[q]))) > 0.3f) { w->on.p[t] = 1; break; }
            from = add(from, mul(n, -h.t - 5e-5f * k));
            left = left - h.t - 5e-5f * k;
            if (left <= 0.f) break;
        }
    }
}
/// Which faces of a garment's outer side are of a piece sewn on it: it touches nothing of the rest and has that close under it all over.
static Flags sewn(Mem *m, V3s at, Tris own, float k, unsigned threads) {
    Sewing w = {.at = at, .own = own, .k = k};
    ZEROES(m, w.on, own.n);
    // One place, one point: a sheet's pieces lie apart in its picture.
    Threes place = threes_of(m, own.n);
    Tris tris = {0};
    Ids up = {0};
    SIZED(m, tris, own.n);
    for (size_t t = 0; t < own.n; t++) for (int i = 0; i < 3; i++) {
        const V3 p = AT(at, own.p[t].v[i]);
        bool is_new;
        tris.p[t].v[i] = threes_at(&place, bits(p.c[0]), bits(p.c[1]), bits(p.c[2]), &is_new);
        if (is_new) PUSH(m, up, (uint32_t)up.n);
    }
    for (size_t t = 0; t < tris.n; t++) for (int i = 1; i < 3; i++) { uint32_t a = root(up, tris.p[t].v[0]), b = root(up, tris.p[t].v[i]); if (a != b) up.p[a > b ? a : b] = a > b ? b : a; }
    SIZED(m, w.of, own.n);
    ZEROES(m, w.large, up.n);
    size_t pieces = 0;
    for (size_t t = 0; t < tris.n; t++) { w.of.p[t] = root(up, tris.p[t].v[0]); pieces += !AT(w.large, w.of.p[t])++; }
    if (pieces < 2) return w.on;
    w.tree = tree_of(m, at, own, threads);
    share(own.n, 256, threads, sewn_some, &w);
    Ids much = {0};
    ZEROES(m, much, up.n);
    for (size_t t = 0; t < own.n; t++) much.p[w.of.p[t]] += w.on.p[t];
    for (size_t t = 0; t < own.n; t++) w.on.p[t] = (size_t)much.p[w.of.p[t]] * 10 > (size_t)w.large.p[w.of.p[t]] * 8;
    return w.on;
}

/// What stays the same from one garment to the next.
typedef struct {
    Mem *m; const Figure *f; float k, free; unsigned threads; V3s at, normal; Tris tris; Ids worn, swing, part, still; Flags arm; Words names;
    Bvh over_it, swung; bool any_still, any_swung; IdsList foot; Pose stands;
} Dressing;
/// One garment being told.
typedef struct {
    const Dressing *d; Garment *g; bool loose; V3s here, out; Bvh tree; Ids nth, low, other; Flags armed, on_top, has; Ids asked; Lids lids; Withs with; Mem *m;
} Telling;

static float held_by(const Dressing *d, uint32_t v, Flags of) { const Hang *h = &AT(d->f->skin, v); float s = -0.f; for (int i = 0; i < HANGS; i++) if (AT(of, h->c[i].bone)) s += h->c[i].by; return s; }
static bool on_arm(const Dressing *d, uint32_t v) { return held_by(d, v, d->arm) > 0.3f; }
static bool swings(const Dressing *d, size_t t) { return d->swing.n && AT(d->swing, t) > 0; }
static bool outside(const Dressing *d, size_t t) { uint32_t w = AT(d->worn, t); return w > 1 && w % 2 == 0; }
static bool mostly(const Dressing *d, size_t t, Flags of) { for (int i = 0; i < 3; i++) if (held_by(d, AT(d->tris, t).v[i], of) > 0.5f) return true; return false; }
/// What lies bare under what swings: the crumpled tail of a shirt in the trousers is no wall to a coat. Nor what is carried over it, a scabbard.
static bool bare(const Dressing *d, uint32_t t) {
    if (!d->worn.p[t] && d->part.n && AT(d->part, t)) return false;
    const Tri3 t3 = tri_at(d->at, d->tris.p[t]);
    const V3 n = facing(t3), p = add(middle3(&t3), mul(n, 5e-4f * d->k));
    Hit h;
    if (!d->any_still || !bvh_ray(&d->over_it, p, n, 0.06f * d->k, &h)) return true;
    const uint32_t o = AT(d->still, h.tri);
    return !(d->worn.p[o] / 2 > d->worn.p[t] / 2 && dot(n, facing(tri_at(d->at, d->tris.p[o]))) > 0.f);
}
/// Whether a garment is over a point, straight out from there, and how far off.
static bool over_point(const Telling *w, uint32_t v, float *far, V3 *at) {
    const float k = w->d->k;
    const V3 p = AT(w->d->at, v), n = AT(w->d->normal, v);
    Hit h;
    if (!bvh_ray(&w->tree, sub(p, mul(n, 0.001f * k)), n, 0.06f * k, &h)) return false;
    if (dot(n, facing(tri_at(w->here, AT(w->g->tris, h.tri)))) <= 0.f) return false;
    *far = h.t;
    *at = add(p, mul(n, h.t));
    return true;
}
static Ids faces_by(const Telling *w, V3 q, float far) {
    Ids o = {0};
    for (size_t t = 0; t < w->g->tris.n; t++) if (len(sub(w->here.p[w->g->tris.p[t].v[0]], q)) < far) PUSH(w->m, o, (uint32_t)t);
    return o;
}
static int by_far(const void *a, const void *b) { const Keyed *x = a, *y = b; return x->key < y->key ? -1 : x->key > y->key ? 1 : (x->v > y->v) - (x->v < y->v); }
static void on_some(void *of, size_t from, size_t to) {
    const Telling *w = of;
    const Dressing *d = w->d;
    const float k = d->k;
    Mem own;
    mem_open(&own);
    Keyeds l = {0};
    for (size_t i = from; i < to; i++) {
        const V3 p = w->here.p[i];
        const bool sleeve = on_arm(d, w->g->points.p[i]);
        l.n = 0;
        for (size_t q = 0; q < w->low.n; q++) {
            if (!sleeve && w->armed.p[q]) continue;
            const Tri3 t3 = tri_at(d->at, d->tris.p[w->low.p[q]]);
            if (len(sub(t3.p[0], p)) > 2.f * FLEX_NEAR * k || dot(w->out.p[i], facing(t3)) < 0.2f) continue;
            const float far = len(sub(nearest_on(p, &t3), p));
            if (far < FLEX_NEAR * k) PUSH(&own, l, ((Keyed){(rank_key(far) << 32) | bits(far), w->low.p[q]}));
        }
        if (l.n) qsort(l.p, l.n, sizeof *l.p, by_far);
        if (l.n > UNDER_MOST) l.n = UNDER_MOST;
        Ids o = {0};
        for (size_t q = 0; q < l.n; q++) PUSH(w->m, o, l.p[q].v);
        w->g->on.p[i] = o;
        float first = 0.f;
        w->g->rest.p[i] = FLT_MAX;
        if (l.n) { const uint32_t b = (uint32_t)l.p[0].key; memcpy(&first, &b, 4); w->g->rest.p[i] = first; first = withinf(first, APART[0] * k, APART[1] * k); }
        w->g->gap.p[i] = first;
    }
    mem_close(&own);
}
static void under_some(void *of, size_t from, size_t to) {
    const Telling *w = of;
    const Dressing *d = w->d;
    for (size_t i = from; i < to; i++) {
        const uint32_t v = w->asked.p[i];
        Lid *o = &w->lids.p[i];
        float far;
        V3 q;
        *o = (Lid){.v = v};
        if (w->loose && AT(d->at, v).c[2] < d->free) { w->has.p[i] = !on_arm(d, v); o->gap = APART[1] * d->k; continue; }
        w->has.p[i] = over_point(w, v, &far, &q);
        if (!w->has.p[i]) continue;
        o->faces = faces_by(w, q, FLEX_NEAR * d->k);
        o->gap = withinf(far, APART[0] * d->k, APART[1] * d->k);
    }
}
static void tucked_some(void *of, size_t from, size_t to) {
    const Telling *w = of;
    const float k = w->d->k;
    for (size_t i = from; i < to; i++) {
        const uint32_t v = w->asked.p[i];
        const V3 p = AT(w->d->at, v);
        Near near;
        Hit h;
        w->has.p[i] = 0;
        if (!bvh_nearest(&w->tree, p, 0.06f * k, &near)) continue;
        // The way out of its lining is in.
        const V3 n = facing(tri_at(w->here, AT(w->g->tris, near.tri)));
        if (!bvh_ray(&w->tree, sub(p, mul(n, 0.01f * k)), n, 0.07f * k, &h)) continue;
        w->has.p[i] = 1;
        w->lids.p[i] = (Lid){v, faces_by(w, p, 1.4f * FLEX_NEAR * k), APART[0] * k};
    }
}
static Lids told_lids(Telling *w, Ids asked, Job job) {
    Lids o = {0};
    w->asked = asked;
    w->lids = (Lids){0};
    w->has = (Flags){0};
    SIZED(w->m, w->lids, asked.n);
    ZEROES(w->m, w->has, asked.n);
    share(asked.n, 64, w->d->threads, job, w);
    for (size_t i = 0; i < asked.n; i++) if (w->has.p[i]) PUSH(w->m, o, w->lids.p[i]);
    return o;
}
/// How little of what a point hangs on a face does.
static float unlike(const Telling *w, uint32_t v, Tri t) {
    const Hang *h = &AT(w->d->f->skin, v);
    float all = -0.f;
    for (int i = 0; i < HANGS; i++) {
        if (!(h->c[i].by > 0.f)) continue;
        float s = -0.f;
        for (int c = 0; c < 3; c++) { const Hang *o = &AT(w->d->f->skin, w->g->points.p[t.v[c]]); for (int j = 0; j < HANGS; j++) if (o->c[j].bone == h->c[i].bone) s += o->c[j].by; }
        all += leastf(h->c[i].by, s / 3.f);
    }
    return 1.f - all;
}
/// Across from a point is a face that looks the other way: beside a hem the nearest may be another's. And one that hangs on the same bones:
/// where a hem lies folded on itself the nearest is often the next fold's, and goes elsewhere. `n` NULL: the nearest of all.
static bool across(const Telling *w, V3 p, const V3 *n, uint32_t v, Tri *on, V3 *part) {
    const float k = w->d->k;
    float best = 0.05f * k;
    V3 at = {0};
    size_t which = NO_BONE;
    for (size_t i = 0; i < w->g->tris.n; i++) {
        const Tri3 t3 = tri_at(w->here, w->g->tris.p[i]);
        if (len(sub(t3.p[0], p)) > 0.08f * k) continue;
        const V3 q = nearest_on(p, &t3);
        const float d = len(sub(p, q)) + (n ? (dot(*n, facing(t3)) > -0.3f ? 0.01f * k : 0.f) + 0.04f * k * unlike(w, v, w->g->tris.p[i]) : 0.f);
        if (d < best) { best = d; at = q; which = i; }
    }
    if (which == NO_BONE) return false;
    *on = w->g->tris.p[which];
    *part = part_of(at, tri_at(w->here, *on));
    return true;
}
static void with_some(void *of, size_t from, size_t to) {
    const Telling *w = of;
    const float k = w->d->k;
    for (size_t i = from; i < to; i++) {
        const uint32_t v = w->other.p[i];
        const V3 p = AT(w->d->at, v), looks = AT(w->d->normal, v);
        With o = {.point = v};
        w->has.p[i] = across(w, p, AT(w->on_top, v) ? NULL : &looks, v, &o.on, &o.part);
        if (!w->has.p[i]) continue;
        const V3 e = sub(p, way_at(w->here, o.on, o.part)), n = unit(way_at(w->out, o.on, o.part));
        o.off = dot(e, n);
        o.goes = !(len(sub(e, mul(n, o.off))) < 0.005f * k);
        w->with.p[i] = o;
    }
}
static void lid_some(void *of, size_t from, size_t to) {
    const Telling *w = of;
    const float k = w->d->k;
    for (size_t i = from; i < to; i++) {
        Hit h;
        const V3 n = w->out.p[i];
        w->g->lid.p[i] = !w->loose && w->d->any_swung && bvh_ray(&w->d->swung, sub(w->here.p[i], mul(n, 0.005f * k)), n, 0.10f * k, &h) ? 1.f : 0.f;
    }
}
/// The points marked, in order.
static Ids marked(Mem *m, Flags of) { Ids o = {0}; for (size_t v = 0; v < of.n; v++) if (of.p[v]) PUSH(m, o, (uint32_t)v); return o; }
static int by_ends(const void *a, const void *b) { const Side_ *x = a, *y = b; return x->a != y->a ? (x->a > y->a) - (x->a < y->a) : (x->b > y->b) - (x->b < y->b); }

/// Its other side goes along with the point across from it, and a button whole with the one it is on.
static void sewn_with(Telling *w, uint32_t g, Tris patches) {
    const Dressing *d = w->d;
    Mem *m = w->m;
    const float k = d->k;
    Tris rest = {0};
    for (size_t t = 0; t < d->tris.n; t++) if (d->worn.p[t] == g * 2 + 1) PUSH(m, rest, d->tris.p[t]);
    ZEROES(m, w->on_top, d->at.n);
    for (size_t t = 0; t < patches.n; t++) { PUSH(m, rest, patches.p[t]); for (int i = 0; i < 3; i++) AT(w->on_top, patches.p[t].v[i]) = 1; }
    Flags is = {0};
    ZEROES(m, is, d->at.n);
    for (size_t t = 0; t < rest.n; t++) for (int i = 0; i < 3; i++) if (AT(w->nth, rest.p[t].v[i]) == NO_POINT) AT(is, rest.p[t].v[i]) = 1;
    w->other = marked(m, is);
    const size_t n = w->other.n;
    Ids where = {0};
    SIZED(m, where, d->at.n);
    FILL(where, NO_POINT);
    for (size_t i = 0; i < n; i++) where.p[w->other.p[i]] = (uint32_t)i;
    w->with = (Withs){0};
    w->has = (Flags){0};
    SIZED(m, w->with, n);
    ZEROES(m, w->has, n);
    share(n, 64, d->threads, with_some, w);
    Tris own = {0};
    for (size_t t = 0; t < rest.n; t++) {
        const Tri q = {{where.p[rest.p[t].v[0]], where.p[rest.p[t].v[1]], where.p[rest.p[t].v[2]]}};
        if (q.v[0] != NO_POINT && q.v[1] != NO_POINT && q.v[2] != NO_POINT) PUSH(m, own, q);
    }
    const IdsList link = dress_round(m, own, n);
    Flags seen = {0};
    Ids piece = {0};
    ZEROES(m, seen, n);
    for (size_t v = 0; v < n; v++) {
        if (seen.p[v]) continue;
        seen.p[v] = 1;
        piece.n = 0;
        PUSH(m, piece, (uint32_t)v);
        for (size_t i = 0; i < piece.n; i++) { const Ids l = AT(link, piece.p[i]); for (size_t q = 0; q < l.n; q++) if (!AT(seen, l.p[q])) { seen.p[l.p[q]] = 1; PUSH(m, piece, l.p[q]); } }
        V3 mid = v3(0.f, 0.f, 0.f);
        for (size_t i = 0; i < piece.n; i++) mid = add(mid, d->at.p[w->other.p[piece.p[i]]]);
        mid = mul(mid, 1.f / (float)piece.n);
        bool large = piece.n < 3;
        for (size_t i = 0; i < piece.n && !large; i++) large = len(sub(d->at.p[w->other.p[piece.p[i]]], mid)) > WHOLE_ * k;
        Tri on;
        V3 part;
        if (large || !across(w, mid, NULL, 0, &on, &part)) continue;
        for (size_t i = 0; i < piece.n; i++) { With *o = &w->with.p[piece.p[i]]; if (w->has.p[piece.p[i]]) *o = (With){o->point, on, part, 0.f, true}; }
    }
    for (size_t i = 0; i < n; i++) if (w->has.p[i]) PUSH(m, w->g->with, w->with.p[i]);
    Sides all = {0};
    for (size_t t = 0; t < rest.n; t++) for (int i = 0; i < 3; i++) {
        const uint32_t x = rest.p[t].v[i], y = rest.p[t].v[(i + 1) % 3], a = x < y ? x : y, b = x < y ? y : x;
        if (w->nth.p[a] == NO_POINT || w->nth.p[b] == NO_POINT) PUSH(m, all, (Side_){a, b, len(sub(d->at.p[a], d->at.p[b]))});
    }
    if (all.n) qsort(all.p, all.n, sizeof *all.p, by_ends);
    for (size_t i = 0; i < all.n; i++) if (!i || by_ends(&all.p[i - 1], &all.p[i])) PUSH(m, w->g->seams, all.p[i]);
}

/// How far along the cloth each point is from those marked, no more than `most_`.
static Floats along_from(Mem *m, const Garment *g, Flags from, float most_) {
    Floats o = {0};
    SIZED(m, o, from.n);
    for (size_t v = 0; v < o.n; v++) o.p[v] = from.p[v] ? 0.f : most_;
    for (bool more = true; more;) {
        more = false;
        for (size_t i = 0; i < g->sides.n; i++) {
            const Side_ *s = &g->sides.p[i];
            float *a = &AT(o, s->a), *b = &AT(o, s->b);
            if (*a + s->long_ < *b) { *b = *a + s->long_; more = true; }
            if (*b + s->long_ < *a) { *a = *b + s->long_; more = true; }
        }
    }
    return o;
}
/// What the points marked hold, and less and less of what is beside them.
static void hold_from(Mem *m, Garment *g, Flags from, float k) {
    const Floats far = along_from(m, g, from, HELD_TO * k);
    for (size_t v = 0; v < far.n; v++) if (g->on.p[v].n) g->held.p[v] = mostf(g->held.p[v], ease01((HELD_TO * k - far.p[v]) / ((HELD_TO - HELD_WHOLE) * k)));
}
/// The upper end of a garment, if it lies close all round, holds it to the body: a waistband, the top of a stocking, a belt.
static void held_up(Mem *m, Garment *g, V3s here, Edges hem, float k) {
    Ids up = {0};
    Flags top = {0};
    SIZED(m, up, here.n);
    ZEROES(m, top, here.n);
    for (size_t v = 0; v < up.n; v++) up.p[v] = (uint32_t)v;
    for (size_t v = 0; v < here.n; v++) {
        if (!g->ends.p[v] || g->rest.p[v] > HELD_BY * k) continue;
        // The cloth goes down from there.
        V3 to = v3(0.f, 0.f, 0.f);
        const Ids l = g->round.p[v];
        for (size_t i = 0; i < l.n; i++) to = add(to, sub(AT(here, l.p[i]), here.p[v]));
        top.p[v] = unit(to).c[2] < -0.5f;
    }
    for (size_t e = 0; e < hem.n; e++) {
        if (!AT(top, hem.p[e].v[0]) || !AT(top, hem.p[e].v[1])) continue;
        const uint32_t a = root(up, hem.p[e].v[0]), b = root(up, hem.p[e].v[1]);
        if (a != b) up.p[a > b ? a : b] = a > b ? b : a;
    }
    V3s low = {0}, high = {0};
    SIZED(m, low, here.n);
    SIZED(m, high, here.n);
    for (size_t v = 0; v < here.n; v++) low.p[v] = high.p[v] = here.p[v];
    for (size_t v = 0; v < here.n; v++) { const uint32_t r = root(up, (uint32_t)v); for (int i = 0; i < 3; i++) { low.p[r].c[i] = leastf(low.p[r].c[i], here.p[v].c[i]); high.p[r].c[i] = mostf(high.p[r].c[i], here.p[v].c[i]); } }
    for (size_t v = 0; v < here.n; v++) if (top.p[v]) { const uint32_t r = root(up, (uint32_t)v); top.p[v] = mostf(high.p[r].c[0] - low.p[r].c[0], high.p[r].c[1] - low.p[r].c[1]) > HELD_WIDE * k; }
    hold_from(m, g, top, k);
}
/// What was put on over a garment and is of no garment itself: a pouch, a dagger, a belt. Cloth is not laid on it.
static bool carried_over(const Dressing *d, size_t t, uint32_t part) { return !d->worn.p[t] && d->part.n && AT(d->part, t) > part && d->part.p[t] < d->tris.n; }
/// What lies close under a belt is held by it.
static void held_belted(const Dressing *d, Garment *g, V3s here, uint32_t part) {
    const float k = d->k;
    LIST(Box3, Boxes);
    Boxes box = {0};
    for (size_t t = 0; t < d->tris.n; t++) {
        if (!carried_over(d, t, part)) continue;
        while (box.n <= d->part.p[t]) PUSH(d->m, box, ((Box3){v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)}));
        Box3 *b = &AT(box, d->part.p[t]);
        for (int i = 0; i < 3; i++) { const V3 p = AT(d->at, d->tris.p[t].v[i]); b->lo = lower(b->lo, p); b->hi = upper(b->hi, p); }
    }
    Tris belts = {0};
    for (size_t t = 0; t < d->tris.n; t++) {
        if (!carried_over(d, t, part)) continue;
        const Box3 *b = &AT(box, d->part.p[t]);
        const V3 size = sub(b->hi, b->lo);
        if (leastf(size.c[0], size.c[1]) > HELD_WIDE * k && size.c[2] < BELT_HIGH * k) PUSH(d->m, belts, d->tris.p[t]);
    }
    if (!belts.n) return;
    const Bvh tree = tree_of(d->m, d->at, belts, d->threads);
    Flags under = {0};
    ZEROES(d->m, under, here.n);
    bool any = false;
    for (size_t v = 0; v < under.n; v++) { Near q; under.p[v] = g->rest.p[v] < HELD_BY * k && bvh_nearest(&tree, here.p[v], BELTED * k, &q); any |= under.p[v]; }
    if (any) hold_from(d->m, g, under, k);
}

static bool garment(const Dressing *d, uint32_t g, Garment *o) {
    Mem *m = d->m;
    const float k = d->k;
    const size_t n = d->tris.n;
    Telling w = {.d = d, .g = o, .m = m};
    Tris all = {0}, patches = {0};
    Flags ball = {0};
    SIZED(m, ball, d->names.n);
    for (size_t j = 0; j < ball.n; j++) ball.p[j] = begins(d->names.p[j], "ball_");
    for (size_t t = 0; t < n; t++) if (d->worn.p[t] == g * 2) {
        if (mostly(d, t, ball)) return false;
        w.loose |= swings(d, t);
        PUSH(m, all, d->tris.p[t]);
    }
    if (!all.n) return false;
    // What is sewn on it goes with the cloth it is on, whatever that does: laid by itself it came off it and through it.
    const Flags is = sewn(m, d->at, all, k, d->threads);
    Flags points = {0};
    ZEROES(m, points, d->at.n);
    for (size_t t = 0; t < all.n; t++) if (is.p[t]) PUSH(m, patches, all.p[t]); else { PUSH(m, o->tris, all.p[t]); for (int i = 0; i < 3; i++) AT(points, all.p[t].v[i]) = 1; }
    o->points = marked(m, points);
    const size_t many = o->points.n;
    SIZED(m, w.nth, d->at.n);
    FILL(w.nth, NO_POINT);
    SIZED(m, w.here, many);
    for (size_t i = 0; i < many; i++) { w.nth.p[o->points.p[i]] = (uint32_t)i; w.here.p[i] = d->at.p[o->points.p[i]]; }
    for (size_t t = 0; t < o->tris.n; t++) for (int i = 0; i < 3; i++) o->tris.p[t].v[i] = w.nth.p[o->tris.p[t].v[i]];
    o->round = dress_round(m, o->tris, many);
    for (uint32_t a = 0; a < many; a++) { const Ids l = o->round.p[a]; for (size_t i = 0; i < l.n; i++) if (l.p[i] > a) PUSH(m, o->sides, (Side_){a, l.p[i], len(sub(w.here.p[a], AT(w.here, l.p[i])))}); }
    w.tree = tree_of(m, w.here, o->tris, d->threads);
    ZEROES(m, o->ends, many);
    const Edges hem = dress_hems(m, o->tris);
    for (size_t e = 0; e < hem.n; e++) AT(o->ends, hem.p[e].v[0]) = AT(o->ends, hem.p[e].v[1]) = 1;
    // What is tucked into it: a garment put on before it whose lowest end is under it.
    Flags within_ = {0};
    ZEROES(m, within_, d->foot.n);
    for (size_t l = 1; !w.loose && l < d->foot.n && l < g; l++) {
        size_t under = 0;
        float far;
        V3 q;
        for (size_t i = 0; i < d->foot.p[l].n; i++) under += over_point(&w, d->foot.p[l].p[i], &far, &q);
        within_.p[l] = under * 2 > d->foot.p[l].n;
    }
    uint32_t part = 0;
    for (size_t t = 0; d->part.n && t < n; t++) if (d->worn.p[t] == g * 2) { part = AT(d->part, t); break; }
    // What it lies on: all that is under it and stays by it. An arm that hangs beside a shirt's side does not.
    Flags below = {0}, in = {0};
    ZEROES(m, below, d->at.n);
    ZEROES(m, in, d->at.n);
    for (size_t t = 0; t < n; t++) {
        const uint32_t on = d->worn.p[t];
        if (carried_over(d, t, part)) continue;
        const bool moves = swings(d, t), of_it = AT(within_, on / 2) && !moves;
        if (of_it) for (int i = 0; i < 3; i++) AT(in, d->tris.p[t].v[i]) = 1;
        if (on / 2 >= g || on % 2 || moves || of_it || (w.loose && !bare(d, (uint32_t)t))) continue;
        PUSH(m, w.low, (uint32_t)t);
        PUSH(m, w.armed, mostly(d, t, d->arm));
        for (int i = 0; i < 3; i++) AT(below, d->tris.p[t].v[i]) = 1;
    }
    w.out = flex_outs(m, w.here, o->tris);
    ZEROES(m, o->on, many);
    SIZED(m, o->gap, many);
    SIZED(m, o->rest, many);
    ZEROES(m, o->held, many);
    share(many, 64, d->threads, on_some, &w);
    if (!w.loose) { held_up(m, o, w.here, hem, k); held_belted(d, o, w.here, part); }
    o->under = told_lids(&w, marked(m, below), under_some);
    o->tucked = told_lids(&w, marked(m, in), tucked_some);
    SIZED(m, o->lid, many);
    share(many, 64, d->threads, lid_some, &w);
    for (int i = 0; i < 4; i++) {
        const Floats was = SAME_OF(m, o->lid);
        for (size_t v = 0; v < many; v++) { const Ids l = o->round.p[v]; float s = -0.f; for (size_t q = 0; q < l.n; q++) s += AT(was, l.p[q]); o->lid.p[v] = (was.p[v] + s) / (float)(l.n + 1); }
    }
    sewn_with(&w, g, patches);
    for (size_t t = 0; t < o->tris.n; t++) {
        const Tri v = o->tris.p[t];
        const Tri3 q = tri_at(w.here, v);
        float side[3];
        for (int i = 0; i < 3; i++) side[i] = len(sub(q.p[(i + 1) % 3], q.p[(i + 2) % 3]));
        int c = 0;
        for (int i = 1; i < 3; i++) if (rank(side[i]) >= rank(side[c])) c = i;
        const int a = (c + 1) % 3, b = (c + 2) % 3;
        const V3 e = sub(q.p[b], q.p[a]);
        const float s = withinf(dot(sub(q.p[c], q.p[a]), e) / mostf(dot(e, e), 1e-12f), 0.f, 1.f), off = len(sub(q.p[c], add(q.p[a], mul(e, s))));
        if (off < 0.35f * len(e)) PUSH(m, o->thin, (Thin){v.v[c], v.v[a], v.v[b], s, off});
    }
    o->swings = w.loose;
    o->free = d->free;
    if (w.loose) for (size_t i = 0; i < w.low.n; i++) if (!w.armed.p[i]) PUSH(m, o->low, w.low.p[i]);
    return true;
}

Garments flex_garments(Mem *m, const Figure *f, float k, unsigned threads) {
    Garments o = {0};
    Dressing d = {.m = m, .f = f, .k = k, .threads = threads, .at = f->mesh.at, .worn = dress_layer(&f->mesh, "worn"), .swing = dress_layer(&f->mesh, "swing"), .part = dress_layer(&f->mesh, "part")};
    if (!d.worn.n) return o;
    d.tris = dress_tris(m, &f->mesh);
    d.names = moved_plains(m, f);
    d.arm = cloth_arm_bones(m, f, d.names);
    d.normal = rig_smooth_normals(m, &f->mesh);
    const Pose g = rig_stands(m, f);
    float hips = -FLT_MAX;
    for (size_t j = 0; j < d.names.n; j++) if (begins(d.names.p[j], "thigh_")) hips = mostf(hips, g.p[j].t.c[2]);
    d.free = hips + HANGS_FREE * k;
    uint32_t most_ = 0;
    Tris moving = {0}, still = {0};
    for (size_t t = 0; t < d.tris.n; t++) {
        most_ = high_of(most_, AT(d.worn, t) / 2);
        if (!outside(&d, t)) continue;
        if (swings(&d, t)) { PUSH(m, moving, d.tris.p[t]); continue; }
        PUSH(m, still, d.tris.p[t]);
        PUSH(m, d.still, (uint32_t)t);
    }
    d.any_swung = moving.n > 0;
    d.any_still = still.n > 0;
    if (moving.n) d.swung = tree_of(m, d.at, moving, threads);
    if (still.n) d.over_it = tree_of(m, d.at, still, threads);
    // The lowest end of each garment but of its sleeves: a shirt whose hem is in the trousers is tucked into them.
    ZEROES(m, d.foot, (size_t)most_ + 1);
    for (uint32_t l = 1; l <= most_; l++) {
        Tris own = {0};
        for (size_t t = 0; t < d.tris.n; t++) if (d.worn.p[t] == l * 2) PUSH(m, own, d.tris.p[t]);
        const Edges e = dress_hems(m, own);
        float low = FLT_MAX;
        for (size_t i = 0; i < e.n; i++) if (!on_arm(&d, e.p[i].v[0])) low = leastf(low, d.at.p[e.p[i].v[0]].c[2]);
        for (size_t i = 0; i < e.n; i++) if (!on_arm(&d, e.p[i].v[0]) && d.at.p[e.p[i].v[0]].c[2] < low + 0.08f * k) PUSH(m, d.foot.p[l], e.p[i].v[0]);
    }
    for (uint32_t l = 1; l <= most_; l++) { Garment one = {0}; if (garment(&d, l, &one)) PUSH(m, o, one); }
    return o;
}

// ---- told for a key
void flex_say_eye(HoardAsk *a, const LookWorn *w, const Figure *f) {
    HOARD_ONE(a, w->k);
    HOARD_LIST(a, w->tris);
    HOARD_LIST(a, w->of);
    HOARD_LIST(a, w->under);
    HOARD_LIST(a, w->rim);
    HOARD_LIST(a, w->own);
    HOARD_LIST(a, w->swings);
    HOARD_LIST(a, dress_layer(&f->mesh, "worn"));
    HOARD_LIST(a, dress_layer(&f->mesh, "swing"));
}
static void say_lids(HoardAsk *a, Lids l) {
    HOARD_ONE(a, l.n);
    for (size_t i = 0; i < l.n; i++) { HOARD_ONE(a, l.p[i].v); HOARD_ONE(a, l.p[i].gap); HOARD_LIST(a, l.p[i].faces); }
}
static void say_ids(HoardAsk *a, IdsList l) { HOARD_ONE(a, l.n); for (size_t i = 0; i < l.n; i++) HOARD_LIST(a, l.p[i]); }
void flex_say_garments(HoardAsk *a, const Garments *all) {
    HOARD_ONE(a, all->n);
    for (size_t g = 0; g < all->n; g++) {
        const Garment *l = &all->p[g];
        HOARD_ONE(a, l->swings);
        HOARD_ONE(a, l->free);
        HOARD_LIST(a, l->low);
        HOARD_LIST(a, l->ends);
        HOARD_LIST(a, l->points);
        HOARD_LIST(a, l->tris);
        say_ids(a, l->round);
        HOARD_LIST(a, l->sides);
        HOARD_LIST(a, l->thin);
        say_ids(a, l->on);
        HOARD_LIST(a, l->gap);
        HOARD_LIST(a, l->held);
        HOARD_LIST(a, l->rest);
        say_lids(a, l->under);
        say_lids(a, l->tucked);
        HOARD_LIST(a, l->lid);
        HOARD_ONE(a, l->with.n);
        for (size_t i = 0; i < l->with.n; i++) { const With *o = &l->with.p[i]; HOARD_ONE(a, o->point); HOARD_ONE(a, o->on); HOARD_ONE(a, o->part); HOARD_ONE(a, o->off); HOARD_ONE(a, o->goes); }
        HOARD_LIST(a, l->seams);
    }
}
void flex_say_pose(Mem *m, HoardAsk *a, const Figure *f, Pose pose) { Xfs by = {0}; rig_moves(m, f, pose, &by); HOARD_LIST(a, by); }
