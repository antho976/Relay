// The questions of query.h.
#include "query/query.h"
#include "mesh/winding.h"
#include <float.h>

static const float TOUCH = 0.0005f;
static float r4(float x) { return roundf(x * 1e4f) / 1e4f; }
static V3 r4v(V3 v) { return v3(r4(v.c[0]), r4(v.c[1]), r4(v.c[2])); }
static Tree *point(Mem *m, V3 v) { v = r4v(v); return jot_reals32(m, v.c, 3); }
static const char *shown(Mem *m, V3 v) { v = r4v(v); return jot_d32s(m, v.c, 3); }

QueryItem query_item(Mem *m, const char *label, const Built *b, const RAssetRecipe *recipe, const Xf *at, const RSpan *put, unsigned threads) {
    QueryItem i = {.label = label, .asset = b->name, .world = mesh_copy(m, &b->mesh), .recipe = recipe, .threads = threads};
    mesh_move(m, &i.world, at);
    i.tree = bvh_new(m, mesh_tri3s(m, i.world.at, i.world.corners), threads);
    if (!mesh_box(&i.world, &i.box)) i.box = (Box3){0};
    const Layer *l = mesh_layer(&i.world, "part");
    if (l && l->data.kind == OF_U32) i.part = l->data.u32;
    else { SIZED(m, i.part, faces_of(&i.world)); FILL(i.part, 0); }
    if (put) { i.is_put = true; i.put = *put; }
    return i;
}
QueryItem query_placed(Mem *m, const RPlaced *p, const Built *b, const RAssetRecipe *recipe, unsigned threads) {
    const char *name = jot_word_of(m, p->mesh);
    Xf at = xf_at(d3(p->at.c[0], p->at.c[1], p->at.c[2]), d3(p->rot.c[0], p->rot.c[1], p->rot.c[2]));
    return query_item(m, jot_fmt(m, "%s@%s,%s,%s", name, jot_r64(m, p->at.c[0]), jot_r64(m, p->at.c[1]), jot_r64(m, p->at.c[2])), b, recipe, &at, &p->span, threads);
}
/// The recipe line that made a triangle, under a name, where there is one.
static void line_of(Mem *m, Tree *to, const char *key, const QueryItem *i, uint32_t t) {
    if (!i->recipe || t >= i->part.n || i->part.p[t] >= i->recipe->parts.n) return;
    const RSpan *s = &i->recipe->parts.p[i->part.p[t]].span;
    Tree *o = jot_object(m);
    jot_set(m, o, "file", jot_words(m, s->file));
    jot_set(m, o, "line", jot_whole(m, s->line));
    jot_set(m, o, "col", jot_whole(m, s->col));
    jot_set(m, to, key, o);
    if (s->by && s->by != s->line) jot_set(m, to, "called_from", jot_whole(m, s->by));
}

Tree *query_box(Mem *m, const QueryItem *i) {
    V3 lo = i->box.lo, hi = i->box.hi, mid;
    for (int k = 0; k < 3; k++) mid.c[k] = (lo.c[k] + hi.c[k]) / 2.f;
    Tree *o = jot_object(m);
    jot_set(m, o, "min", point(m, lo));
    jot_set(m, o, "max", point(m, hi));
    jot_set(m, o, "size", point(m, sub(hi, lo)));
    jot_set(m, o, "center", point(m, mid));
    return o;
}

// ---- how two things meet
typedef struct { V3 at; uint32_t a, b; } Cross;
static bool in_box(const Box3 *b, V3 p, float pad) { for (int k = 0; k < 3; k++) if (!(p.c[k] >= b->lo.c[k] - pad && p.c[k] <= b->hi.c[k] + pad)) return false; return true; }
/// The first edge of `a` that passes through a face of `b`.
static bool crossing(const QueryItem *a, const QueryItem *b, Cross *out) {
    for (size_t t = 0; t < faces_of(&a->world); t++) for (size_t k = 0; k < 3; k++) {
        V3 p = AT(a->world.at, AT(a->world.corners, t * 3 + k)), q = AT(a->world.at, AT(a->world.corners, t * 3 + (k + 1) % 3));
        Hit h;
        if (!in_box(&b->box, p, 1e-4f) && !in_box(&b->box, q, 1e-4f)) continue;
        // Ends that merely rest on the other's surface do not count as crossing.
        if (bvh_between(&b->tree, p, q, &h) && h.t > 1e-3f && h.t < 1.f - 1e-3f) { *out = (Cross){lerp(p, q, h.t), (uint32_t)t, h.tri}; return true; }
    }
    return false;
}
static bool cross_either(const QueryItem *a, const QueryItem *b, Cross *out) {
    if (crossing(a, b, out)) return true;
    if (!crossing(b, a, out)) return false;
    uint32_t t = out->a;
    out->a = out->b;
    out->b = t;
    return true;
}
enum { AT_ONCE = 512 };
typedef struct { const QueryItem *b; const Winding *w; const V3 *in; size_t n; float *best; bool *any; } Deep;
static void deep_some(void *of, size_t from, size_t to) {
    Deep *d = of;
    Near near;
    for (size_t i = from; i < to; i++) for (size_t v = i * AT_ONCE; v < (i + 1) * AT_ONCE && v < d->n; v++) {
        // Whether it is in there takes a hundred times as long as how near the outside is: it is asked only of one that would be the deepest.
        if (!bvh_nearest(&d->b->tree, d->in[v], 1e3f, &near) || (d->any[i] && rank(near.d) <= rank(d->best[i])) || !winding_inside(d->w, d->in[v])) continue;
        d->best[i] = near.d;
        d->any[i] = true;
    }
}
/// How far the corners of `a` that are in `b` are from its outside, at most.
static bool deepest(const QueryItem *a, const QueryItem *b, float *out) {
    Mem own;
    mem_open(&own);
    LIST(bool, Bools);
    V3s in = {0};
    Floats best = {0};
    Bools had = {0};
    bool any = false;
    for (size_t i = 0; i < a->world.at.n; i++) if (in_box(&b->box, a->world.at.p[i], 0.f)) PUSH(&own, in, a->world.at.p[i]);
    if (in.n) {
        const Winding w = winding_of(&own, &b->world, b->threads);
        const size_t n = (in.n + AT_ONCE - 1) / AT_ONCE;
        SIZED(&own, best, n);
        SIZED(&own, had, n);
        share(n, 1, b->threads, deep_some, &(Deep){b, &w, in.p, in.n, best.p, had.p});
        for (size_t i = 0; i < n; i++) if (had.p[i] && (!any || rank(best.p[i]) > rank(*out))) { *out = best.p[i]; any = true; }
    }
    mem_close(&own);
    return any;
}
typedef struct { const QueryItem *x, *y; float reach; Near *best; bool *any; } Close;
static void close_some(void *of, size_t from, size_t to) {
    Close *c = of;
    for (size_t i = from; i < to; i++) {
        size_t end = i * AT_ONCE + AT_ONCE < c->x->world.at.n ? i * AT_ONCE + AT_ONCE : c->x->world.at.n;
        for (size_t v = i * AT_ONCE; v < end; v++) {
            V3 p = c->x->world.at.p[v];
            float d2 = 0.f;
            Near near;
            for (int k = 0; k < 3; k++) { float d = mostf(mostf(c->y->box.lo.c[k] - p.c[k], 0.f), p.c[k] - c->y->box.hi.c[k]); d2 += d * d; }
            if (sqrtf(d2) > c->reach || !bvh_nearest(&c->y->tree, p, c->reach, &near)) continue;
            if (!c->any[i] || rank(near.d) < rank(c->best[i].d)) { c->best[i] = near; c->any[i] = true; }
        }
    }
}
static bool closest(const QueryItem *x, const QueryItem *y, float reach, Near *out) {
    LIST(Near, Nears);
    LIST(bool, Bools);
    Mem own;
    mem_open(&own);
    Nears best = {0};
    Bools any = {0};
    size_t n = (x->world.at.n + AT_ONCE - 1) / AT_ONCE;
    bool is = false;
    SIZED(&own, best, n);
    SIZED(&own, any, n);
    share(n, 1, x->threads, close_some, &(Close){x, y, reach, best.p, any.p});
    for (size_t i = 0; i < n; i++) if (any.p[i] && (!is || rank(best.p[i].d) < rank(out->d))) { *out = best.p[i]; is = true; }
    mem_close(&own);
    return is;
}
typedef struct { const char *kind; float distance, deep; bool is_deep; V3 at; bool a, b; uint32_t a_tri, b_tri; } Contact;
/// `how_deep`: whether anybody wants to know how far one is in the other, which takes longer than all else here.
static Contact clearance(const QueryItem *a, const QueryItem *b, float near, bool how_deep) {
    Cross c;
    if (cross_either(a, b, &c)) {
        if (!how_deep) return (Contact){.kind = "intersecting", .at = c.at, .a = true, .b = true, .a_tri = c.a, .b_tri = c.b};
        float x = 0.f, y = 0.f;
        bool is_x = deepest(a, b, &x), is_y = deepest(b, a, &y), is = is_x || is_y;
        float deep = is_x && is_y ? mostf(x, y) : is_x ? x : y;
        return (Contact){is && deep <= TOUCH ? "touching" : "intersecting", 0.f, roundf(deep * 1e5f) / 1e5f, is, c.at, true, true, c.a, c.b};
    }
    float reach = mostf(near, TOUCH) * 4.f + 1.f;
    Near ab, ba;
    bool is_ab = closest(a, b, reach, &ab), is_ba = closest(b, a, reach, &ba);
    if (!is_ab && !is_ba) {
        // Far apart: the gap between their boxes is enough to say so.
        float sum = 0.f;
        for (int k = 0; k < 3; k++) { float d = mostf(mostf(b->box.lo.c[k] - a->box.hi.c[k], a->box.lo.c[k] - b->box.hi.c[k]), 0.f); sum += d * d; }
        return (Contact){.kind = "apart", .distance = r4(sqrtf(sum))};
    }
    bool first = is_ab && (!is_ba || ab.d <= ba.d);
    Near n = first ? ab : ba;
    return (Contact){.kind = n.d <= TOUCH ? "touching" : n.d <= near ? "near" : "apart", .distance = r4(n.d), .at = n.at, .a = !first, .b = first, .a_tri = n.tri, .b_tri = n.tri};
}
Tree *query_clearance(Mem *m, const QueryItem *a, const QueryItem *b, float near) {
    Contact c = clearance(a, b, near, true);
    Tree *o = jot_object(m);
    jot_set(m, o, "kind", jot_words(m, jot_t(c.kind)));
    jot_set(m, o, "distance", jot_real32(m, c.distance));
    if (c.is_deep) jot_set(m, o, "deep", jot_real32(m, c.deep));
    jot_set(m, o, "at", point(m, c.at));
    if (c.a) line_of(m, o, "a_line", a, c.a_tri);
    if (c.b) line_of(m, o, "b_line", b, c.b_tri);
    return o;
}

Tree *query_section(Mem *m, const QueryItem *i, float z) {
    const Mesh *w = &i->world;
    int64_t segs = 0;
    float length = 0.f, lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX};
    for (size_t t = 0; t < faces_of(w); t++) {
        float cut[3][2];
        int n = 0;
        for (size_t k = 0; k < 3; k++) {
            V3 a = AT(w->at, AT(w->corners, t * 3 + k)), b = AT(w->at, AT(w->corners, t * 3 + (k + 1) % 3));
            if (!((a.c[2] - z) * (b.c[2] - z) < 0.f)) continue;
            float s = (z - a.c[2]) / (b.c[2] - a.c[2]);
            cut[n][0] = a.c[0] + (b.c[0] - a.c[0]) * s;
            cut[n++][1] = a.c[1] + (b.c[1] - a.c[1]) * s;
        }
        if (n != 2) continue;
        segs++;
        length += hypotf(cut[0][0] - cut[1][0], cut[0][1] - cut[1][1]);
        for (int c = 0; c < 2; c++) for (int k = 0; k < 2; k++) { lo[k] = leastf(lo[k], cut[c][k]); hi[k] = mostf(hi[k], cut[c][k]); }
    }
    for (int k = 0; k < 2; k++) { lo[k] = r4(lo[k]); hi[k] = r4(hi[k]); }
    Tree *o = jot_object(m);
    jot_set(m, o, "z", jot_real32(m, z));
    jot_set(m, o, "segments", jot_whole(m, segs));
    jot_set(m, o, "length", jot_real32(m, r4(length)));
    if (segs) { jot_set(m, o, "min", jot_reals32(m, lo, 2)); jot_set(m, o, "max", jot_reals32(m, hi, 2)); }
    return o;
}

// ---- among all of them
static Tree *found(Mem *m, const QueryItem *i, float d, V3 at, uint32_t tri) {
    Tree *o = jot_object(m);
    jot_set(m, o, "asset", jot_words(m, jot_t(i->asset)));
    jot_set(m, o, "item", jot_words(m, jot_t(i->label)));
    jot_set(m, o, "distance", jot_real32(m, r4(d)));
    jot_set(m, o, "point", point(m, at));
    line_of(m, o, "line", i, tri);
    return o;
}
Tree *query_ray(Mem *m, const QueryItems *items, V3 from, V3 dir, float far) {
    V3 d = unit(dir);
    Hit best = {0}, h;
    const QueryItem *is = NULL;
    for (size_t i = 0; i < items->n; i++) if (bvh_ray(&items->p[i].tree, from, d, far, &h) && (!is || rank(h.t) < rank(best.t))) { best = h; is = &items->p[i]; }
    return is ? found(m, is, best.t, add(from, mul(d, best.t)), best.tri) : NULL;
}
static const QueryItem *near_to(const QueryItems *items, V3 p, float far, Near *best) {
    const QueryItem *is = NULL;
    Near n;
    for (size_t i = 0; i < items->n; i++) if (bvh_nearest(&items->p[i].tree, p, far, &n) && (!is || rank(n.d) < rank(best->d))) { *best = n; is = &items->p[i]; }
    return is;
}
Tree *query_at(Mem *m, const QueryItems *items, V3 p, float far) {
    Near n = {0};
    const QueryItem *is = near_to(items, p, far, &n);
    return is ? found(m, is, n.d, n.at, n.tri) : NULL;
}
float query_across(const QueryItems *items, V3 from) {
    float far = 1.f;
    for (size_t i = 0; i < items->n; i++) {
        V3 d;
        for (int k = 0; k < 3; k++) d.c[k] = mostf(fabsf(items->p[i].box.lo.c[k] - from.c[k]), fabsf(items->p[i].box.hi.c[k] - from.c[k]));
        far = mostf(far, len(d));
    }
    return far * 1.01f;
}
const char *query_missed(Mem *m, const QueryItems *items, const RRecipe *r, const float *max) {
    const char *whose = r->figures.n ? jot_word_of(m, r->figures.p[0].name) : "";
    const char *body = r->figures.n ? jot_fmt(m, "%s is a figure, and these questions are of assets. Of a figure: {\"sizes\": \"%s\", \"round\": \"spine_02\"} gives points of a line round it on its skin (or \"round\": [x, y, z], \"way\": [0, 1, 0]), {\"parts\": \"%s\"} where its parts are", whose, whose, whose) : NULL;
    if (!items->n) return body ? body : "the recipe has no asset with a done()";
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t i = 0; i < items->n; i++) { lo = lower(lo, items->p[i].box.lo); hi = upper(hi, items->p[i].box.hi); }
    return jot_fmt(m, "nothing lies that way%s: all there is goes from %s to %s%s%s", max ? jot_fmt(m, " within max=%s metres", jot_f32(m, *max)) : "", shown(m, lo), shown(m, hi), body ? "; " : "", body ? body : "");
}
Tree *query_nearest(Mem *m, const QueryItems *items, const RRecipe *r, const char *name, V3 p, const float *max) {
    float far = max ? *max : 0.25f;
    Tree *o = jot_object(m), *w = query_at(m, items, p, far);
    if (w) { jot_set(m, o, name, w); return o; }
    Near n = {0};
    const QueryItem *is = near_to(items, p, query_across(items, p), &n);
    float d = r4(n.d);
    jot_set(m, o, name, jot_null(m));
    jot_set(m, o, "why", jot_words(m, jot_t(is ? jot_fmt(m, "nothing within %s metres; the nearest is %s, %s metres off at %s: max=%s finds it", jot_f32(m, far), is->label, jot_f32(m, d), shown(m, n.at), jot_f32(m, ceilf(d * 10.f) / 10.f + 0.1f))
        : query_missed(m, items, r, NULL))));
    return o;
}

// ---- a layout
static bool overlap(const Box3 *a, const Box3 *b, float pad) { for (int k = 0; k < 3; k++) if (!(a->lo.c[k] <= b->hi.c[k] + pad && b->lo.c[k] <= a->hi.c[k] + pad)) return false; return true; }
static void tell(Mem *m, Tree *to, const char *kind, const QueryItem *a, const QueryItem *b, const char *message, const QueryItem *put) {
    Tree *o = jot_object(m), *l = jot_list(m);
    jot_push(m, l, jot_words(m, jot_t(a->label)));
    if (b) jot_push(m, l, jot_words(m, jot_t(b->label)));
    jot_set(m, o, "kind", jot_words(m, jot_t(kind)));
    jot_set(m, o, "items", l);
    jot_set(m, o, "message", jot_words(m, jot_t(message)));
    if (put->is_put) {
        Tree *s = jot_object(m);
        jot_set(m, s, "file", jot_words(m, put->put.file));
        jot_set(m, s, "line", jot_whole(m, put->put.line));
        jot_set(m, s, "col", jot_whole(m, put->put.col));
        jot_set(m, o, "put", s);
    }
    jot_push(m, to, o);
}
Tree *query_layout(Mem *m, const QueryItems *items, const V3 *room, float gap, bool (*embeds)(const void *of, const char *name), const void *of) {
    Tree *out = jot_list(m);
    for (size_t i = 0; i < items->n; i++) {
        const QueryItem *it = &items->p[i];
        bool outside = false;
        for (int k = 0; room && k < 3; k++) outside |= it->box.lo.c[k] < room[0].c[k] - 1e-3f || it->box.hi.c[k] > room[1].c[k] + 1e-3f;
        if (outside) tell(m, out, "outside", it, NULL, jot_fmt(m, "%s reaches %s to %s, outside the room", it->label, shown(m, it->box.lo), shown(m, it->box.hi)), it);
        // Held: on the floor, or within the gap of something else.
        if (fabsf(it->box.lo.c[2]) <= gap) continue;
        // Within a hand's width, to say how far the nearest thing is.
        float d = FLT_MAX;
        for (size_t j = 0; j < items->n && d > gap; j++) {
            if (j == i || !overlap(&it->box, &items->p[j].box, 0.1f)) continue;
            Contact c = clearance(it, &items->p[j], 0.1f, false);
            if (strcmp(c.kind, "apart") || c.distance > 0.f) d = leastf(d, c.distance);
        }
        if (d > gap) tell(m, out, "floating", it, NULL, jot_fmt(m, "%s touches nothing: %s, bottom at z = %s", it->label, d >= FLT_MAX ? "nothing within reach" : jot_fmt(m, "%s mm from the nearest thing", jot_f32(m, r4(d * 1000.f))), jot_f32(m, r4(it->box.lo.c[2]))), it);
    }
    typedef struct { const QueryItem *a, *b; V3 at; float deep; } Met;
    LIST(Met, Mets);
    Mem own;
    Mets met = {0};
    mem_open(&own);
    for (size_t i = 0; i < items->n; i++) for (size_t j = i + 1; j < items->n; j++) {
        const QueryItem *a = &items->p[i], *b = &items->p[j];
        Cross c;
        if (!overlap(&a->box, &b->box, -1e-3f) || embeds(of, a->asset) || embeds(of, b->asset)) continue;
        if (!cross_either(a, b, &c)) continue;
        // How deep tells a foot settled between two flags from a cupboard in a wall. Not known where neither has a corner in the other: two bars crossed.
        float x = 0.f, y = 0.f;
        const bool is_x = deepest(a, b, &x), is_y = deepest(b, a, &y);
        const float d = is_x && is_y ? mostf(x, y) : is_x ? x : is_y ? y : -1.f;
        if (d < 0.f || d > TOUCH) PUSH(&own, met, (Met){a, b, c.at, d});
    }
    // The deepest first; those of which it is not known before them.
    for (size_t done = 0; done < met.n; done++) {
        size_t next = SIZE_MAX;
        for (size_t i = 0; i < met.n; i++) { const float d = met.p[i].deep; if (d > -2.f && (next == SIZE_MAX || (met.p[next].deep >= 0.f && (d < 0.f || d > met.p[next].deep)))) next = i; }
        Met *t = &AT(met, next);
        const char *deep = t->deep < 0.f ? "" : jot_fmt(m, ", %s mm deep", jot_f32(m, roundf(t->deep * 1e4f) / 10.f));
        tell(m, out, "intersecting", t->a, t->b, jot_fmt(m, "%s and %s pass through each other at %s%s", t->a->label, t->b->label, shown(m, t->at), deep), t->b);
        t->deep = -2.f;
    }
    mem_close(&own);
    return out;
}
