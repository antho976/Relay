// See model.h.
#include "review/model.h"
#include "review/bones.h"
#include "ask/look.h"
#include "review/apart.h"
#include "render/opts.h"
#include <float.h>
#include <strings.h>

/// The sides it is looked at from: all round, from above and from below; of them those a player has are the first ABOVE.
enum { SIDES_ = 14, ABOVE = 11, PX = 300, SMALL = 128 };
static const float SIDES[SIDES_][2] = {{0.f, 4.f}, {45.f, 12.f}, {90.f, 4.f}, {135.f, 12.f}, {180.f, 4.f}, {-135.f, 12.f}, {-90.f, 4.f}, {-45.f, 12.f}, {20.f, 50.f}, {140.f, 50.f}, {-100.f, 50.f}, {30.f, -35.f}, {150.f, -35.f}, {-90.f, -35.f}};
/// It from all sides. `px`: pixels each triangle was seen by, from above the ground; `any`: whether it was from anywhere.
typedef struct { Mem *m; const BodyOf *b; const Mesh *s; SeeCam cam[SIDES_]; SeeSeen seen[SIDES_]; Ids px; Flags any; uint32_t all; Linear line; unsigned threads; Faults out; } Round;
typedef struct { uint32_t t, n; } Shown;
LIST(Shown, Showns);
#define SAY(...) ask_say(r->m, __VA_ARGS__)
static const char *deci(const Round *r, float x, double by) { return measure_text(r->m, measure_near(x, by)); }
static size_t or1(size_t n) { return n ? n : 1; }
static const Ids *slots(const Round *r) { static const Ids NONE = {0}; const Layer *l = mesh_layer(r->s, "mat"); return l && l->data.kind == OF_U32 ? &l->data.u32 : &NONE; }
/// What a triangle is made of; NULL where that is not known.
static const Material *stuff(const Round *r, const Ids *slot, size_t t) { size_t k = t < slot->n ? slot->p[t] : 0; return k < r->b->looks.n ? &r->b->looks.p[k] : NULL; }
static bool clear(const Material *m) { return m->glass > 0.f || m->alpha < 0.99f || m->holes != HOLES_NONE; }
static V3 middle_of(const Mesh *s, uint32_t t) { Tri3 x = review_tri(s, t); return mul(add(add(x.p[0], x.p[1]), x.p[2]), 1.f / 3.f); }
/// Out of a triangle, as long as twice its area.
static V3 out_of(const Tri3 *t) { return cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0])); }

typedef struct { const Ids *slot; const Materials *looks; } Solid1;
static bool solid(const void *of, uint32_t t) { const Solid1 *s = of; size_t k = t < s->slot->n ? s->slot->p[t] : SIZE_MAX; return k >= s->looks->n || !clear(&s->looks->p[k]); }
static void round_of(Round *r) {
    static const size_t SIZE[2] = {PX, PX};
    size_t n = faces_of(r->s);
    SIZED(r->m, r->px, n);
    SIZED(r->m, r->any, n);
    FILL(r->px, 0);
    for (size_t i = 0; i < SIDES_; i++) {
        r->cam[i] = see_eye(r->m, r->s, SIDES[i][0], SIDES[i][1], SIZE, 0.94f);
        r->seen[i] = see_seen(r->m, r->s, &r->cam[i], SIZE, NULL, r->threads);
        if (i < ABOVE) for (size_t k = 0; k < r->seen[i].tri.n; k++) if (r->seen[i].tri.p[k] != SEE_NONE) AT(r->px, r->seen[i].tri.p[k])++;
    }
    for (size_t t = 0; t < n; t++) { r->any.p[t] = r->px.p[t] > 0; r->all += r->px.p[t]; }
    for (size_t i = ABOVE; i < SIDES_; i++) for (size_t k = 0; k < r->seen[i].tri.n; k++) if (r->seen[i].tri.p[k] != SEE_NONE) AT(r->any, r->seen[i].tri.p[k]) = 1;
    // What is behind glass, or cloth one sees through, is seen: a flame in its lantern.
    bool some = false;
    for (size_t i = 0; i < r->b->looks.n; i++) some |= clear(&r->b->looks.p[i]);
    if (!some) return;
    Solid1 of = {slots(r), &r->b->looks};
    for (size_t i = 0; i < SIDES_; i++) {
        SeeSeen g = see_seen(r->m, r->s, &r->cam[i], SIZE, &(SeeAsk){.of = &of, .only = solid}, r->threads);
        for (size_t k = 0; k < g.tri.n; k++) if (g.tri.p[k] != SEE_NONE) AT(r->any, g.tri.p[k]) = 1;
    }
}
static uint32_t shown_of(const Round *r, size_t part) { uint32_t n = 0; const Ids *t = &r->b->parts.p[part].tris; for (size_t i = 0; i < t->n; i++) n += AT(r->px, t->p[i]); return n; }
static float share_of(const Round *r, size_t part) { return (float)shown_of(r, part) / (float)or1(r->all); }
/// The middle of what is seen of some triangles: where the most of them are, and how far round it they go.
static V3 middle(const Round *r, const Showns *tris, float *near) {
    uint32_t n = 0;
    V3 m = {{0.f, 0.f, 0.f}}, on;
    Floats d = {0};
    for (size_t i = 0; i < tris->n; i++) n += tris->p[i].n;
    for (size_t i = 0; i < tris->n; i++) m = add(m, mul(middle_of(r->s, tris->p[i].t), (float)tris->p[i].n / (float)or1(n)));
    on = m;
    // On the thing itself: the mean of a ring is in its hole.
    float least_ = 0.f;
    for (size_t i = 0; i < tris->n; i++) { V3 q = middle_of(r->s, tris->p[i].t); float l = len(sub(q, m)); if (!i || rank(l) < rank(least_)) { least_ = l; on = q; } }
    for (size_t i = 0; i < tris->n; i++) PUSH(r->m, d, len(sub(middle_of(r->s, tris->p[i].t), on)));
    subject_sort(r->m, &d);
    *near = d.n ? d.p[d.n * 3 / 4] : 0.f;
    return on;
}
static Fault *found(Round *r, const char *check, float worth, const char *part, const char *text, const char *fix) {
    PUSH(r->m, r->out, ((Fault){.check = check, .worth = worth, .part = part, .text = text, .fix = fix}));
    return &r->out.p[r->out.n - 1];
}
/// The same, and where it is seen: from the side that has the most of it.
static void seen(Round *r, Fault *f, const Showns *tris) {
    Flags of = {0};
    size_t most_ = 0;
    SIZED(r->m, of, faces_of(r->s));
    FILL(of, 0);
    for (size_t i = 0; i < tris->n; i++) AT(of, tris->p[i].t) = 1;
    for (size_t i = 0; i < ABOVE; i++) {
        size_t n = 0;
        for (size_t k = 0; k < r->seen[i].tri.n; k++) if (r->seen[i].tri.p[k] != SEE_NONE) n += AT(of, r->seen[i].tri.p[k]);
        if (n > most_) { most_ = n; f->sided = true; memcpy(f->way, SIDES[i], sizeof f->way); }
    }
    f->at = (MaybeV3){true, middle(r, tris, &f->near)};
}
/// Of each part the triangles something was counted of, in their order.
LIST(Showns, Parted);
static Parted parted(const Round *r, const Ids *count) {
    Parted out = {0};
    SIZED(r->m, out, r->b->parts.n);
    FILL(out, ((Showns){0}));
    for (size_t t = 0; t < count->n; t++) if (count->p[t]) PUSH(r->m, AT(out, AT(r->b->part, t)), ((Shown){(uint32_t)t, count->p[t]}));
    return out;
}
static uint32_t sum(const Showns *s) { uint32_t n = 0; for (size_t i = 0; i < s->n; i++) n += s->p[i].n; return n; }
static bool hair(const BodyPiece *p) { return strcasestr(p->mat, "hair") != NULL; }

/// Holes: the back of a surface is seen, which a game does not draw.
static void behind(Round *r) {
    Ids back = {0};
    const Ids *slot = slots(r);
    SIZED(r->m, back, faces_of(r->s));
    FILL(back, 0);
    for (size_t v = 0; v < ABOVE; v++) for (size_t i = 0; i < r->seen[v].tri.n; i++) {
        const SeeSeen *g = &r->seen[v];
        uint32_t t = g->tri.p[i];
        if (t == SEE_NONE) continue;
        Tri3 p = review_tri(r->s, t);
        V3 n = out_of(&p), o, d;
        see_ray(&r->cam[v], ((float)(i % g->w) + 0.5f) / (float)g->w, ((float)(i / g->w) + 0.5f) / (float)g->h, &o, &d);
        if (dot(n, d) > 0.02f * len(n)) back.p[t]++;
    }
    Parted by = parted(r, &back);
    for (size_t p = 0; p < by.n; p++) {
        const BodyPiece *q = &r->b->parts.p[p];
        if (!by.p[p].n) continue;
        // What one sees through is drawn from both sides, and hair is as a rule.
        const Material *m = q->tris.n ? stuff(r, slot, q->tris.p[0]) : NULL;
        if (hair(q) || (m && clear(m))) continue;
        uint32_t n = sum(&by.p[p]);
        // Between two pixels at an outline a sliver of a far side is seen: that is no hole.
        float share = (float)n / (float)or1(r->all), own = (float)n / (float)or1(shown_of(r, p));
        if (share < 0.002f || n < 200 || own < 0.02f) continue;
        bool whole_ = own > 0.6f;
        Fault *f = found(r, "back_faces", 60.f + share * 800.f, q->name, whole_ ? SAY("%s is inside out: a game shows its inside and not its outside", q->name) : SAY("the inside of %s is seen (%.0f%% of what shows of it): a game draws nothing there", q->name, (double)roundf(own * 100.f)),
            whole_ ? "turn its faces: the loops of a loft in the other order, no negative scale; or a two-sided material in the engine" : "close it: .thicken(.004), or a cap; a two-sided material costs more and lights wrongly");
        f->stops = true;
        seen(r, f, &by.p[p]);
    }
}

typedef struct { bool is; uint32_t x, y, t; V3 at; } Meets;
LIST(Meets, Meetss);
LIST(Bvh, Bvhs);
typedef struct { const Round *r; const Bvhs *trees; const Box3s *boxes; const BodySpots *points; const Ids *shown; float thin; Meets *out; } Fights;
static void fights_job(void *of, size_t from, size_t to) {
    const Fights *f = of;
    const BodyPieces *parts = &f->r->b->parts;
    for (size_t i = from; i < to; i++) {
        const BodySpot *p = &f->points->p[i];
        uint32_t t = AT(*f->shown, p->tri), own = AT(f->r->b->part, t);
        f->out[i] = (Meets){0};
        for (uint32_t o = 0; o < parts->n; o++) {
            Near n;
            const Box3 *b = &f->boxes->p[o];
            if (o == own || !parts->p[o].tris.n || !strcmp(parts->p[o].mat, parts->p[own].mat)) continue;
            bool off = false;
            for (int k = 0; k < 3; k++) off |= p->at.c[k] < b->lo.c[k] - f->thin || p->at.c[k] > b->hi.c[k] + f->thin;
            if (off || !bvh_nearest(&f->trees->p[o], p->at, f->thin, &n)) continue;
            if (dot(unit(out_of(&AT(f->trees->p[o].tris, n.tri))), p->way) > 0.9999f) { f->out[i] = (Meets){true, o < own ? o : own, o < own ? own : o, t, p->at}; break; }
        }
    }
}
/// Two parts with a face in the same place: they flicker through each other as the camera moves.
static void fights(Round *r) {
    const BodyPieces *parts = &r->b->parts;
    Ids shown = {0};
    if (parts->n < 2) return;
    for (size_t t = 0; t < r->px.n; t++) if (r->px.p[t]) PUSH(r->m, shown, (uint32_t)t);
    Tri3s tris = measure_tris(r->m, r->s, &shown);
    float area = 0.f;
    for (size_t i = 0; i < tris.n; i++) area += len(out_of(&tris.p[i])) / 2.f;
    BodySpots points = review_sprinkle(r->m, tris.p, tris.n, 24000);
    if (!points.n) return;
    float each = area / (float)points.n, size = mostf(review_size(r->b->mesh), 1e-3f), thin = withinf(size * 1.5e-5f, 2e-5f, 1e-3f);
    // Every part by itself, so that a point does not meet its own.
    Bvhs trees = {0};
    Box3s boxes = {0};
    Meetss hits = {0};
    for (size_t p = 0; p < parts->n; p++) {
        PUSH(r->m, boxes, measure_box(r->s, &parts->p[p].tris));
        PUSH(r->m, trees, parts->p[p].tris.n ? bvh_new(r->m, measure_tris(r->m, r->s, &parts->p[p].tris), r->threads) : (Bvh){0});
    }
    SIZED(r->m, hits, points.n);
    share(points.n, 128, r->threads, fights_job, &(Fights){r, &trees, &boxes, &points, &shown, thin, hits.p});
    // Pair by pair, in their order.
    for (uint64_t last = 0;;) {
        uint64_t next = UINT64_MAX;
        for (size_t i = 0; i < hits.n; i++) if (hits.p[i].is) { uint64_t k = ((uint64_t)hits.p[i].x << 32 | hits.p[i].y) + 1; if (k > last && k < next) next = k; }
        if (next == UINT64_MAX) return;
        last = next;
        size_t x = (size_t)((next - 1) >> 32), y = (size_t)((next - 1) & UINT32_MAX);
        Showns few = {0};
        for (size_t i = 0; i < hits.n; i++) if (hits.p[i].is && hits.p[i].x == x && hits.p[i].y == y) PUSH(r->m, few, ((Shown){hits.p[i].t, 1}));
        // Each place was met from both parts, if both show.
        float cm2 = (float)few.n * each * 1e4f / 2.f;
        if (few.n < 6 || cm2 < mostf(size * size * 1e4f * 0.0004f, 0.05f)) continue;
        const char *a = parts->p[x].name, *b = parts->p[y].name;
        Fault *f = found(r, "z_fight", 45.f + leastf(cm2 / (size * size * 1e4f) * 900.f, 50.f), b, SAY("%s and %s have %s cm2 of face in the same place: they flicker", a, b, deci(r, cm2, 10.)), SAY("move or grow %s by 1 mm there, or cut %s away under it", b, a));
        f->stops = true;
        seen(r, f, &few);
    }
}

/// Faces lit as if they faced another way: dark smears and dents that are not there.
static void broken(Round *r) {
    const Layer *l = mesh_layer(r->s, "normal");
    Ids bad = {0};
    if (!l || l->data.kind != OF_V3) return;
    SIZED(r->m, bad, r->px.n);
    FILL(bad, 0);
    for (size_t t = 0; t < r->px.n; t++) {
        if (r->px.p[t] <= 2) continue;
        Tri3 p = review_tri(r->s, t);
        V3 f = unit(out_of(&p)), mean = {{0.f, 0.f, 0.f}};
        bool off = false;
        for (size_t k = 0; k < 3; k++) { V3 n = AT(l->data.v3, t * 3 + k); mean = add(mean, n); off |= dot(f, n) < 0.4f; }
        // One corner that is off is a rounding; the whole face being off is a smear.
        if (dot(f, unit(mean)) < 0.72f && off) bad.p[t] = r->px.p[t];
    }
    Parted by = parted(r, &bad);
    for (size_t p = 0; p < by.n; p++) {
        const BodyPiece *q = &r->b->parts.p[p];
        if (!by.p[p].n) continue;
        uint32_t px = sum(&by.p[p]);
        float own = (float)px / (float)or1(shown_of(r, p)), share = (float)px / (float)or1(r->all);
        if (share < 0.006f || own < 0.03f || hair(q)) continue;
        seen(r, found(r, "shading", 12.f + share * 400.f, q->name, SAY("%.0f%% of %s is lit as if it faced another way: smears where long thin triangles meet a curve", (double)roundf(own * 100.f), q->name), "a small bevel on its edges (bev=), done(sharp=35), or more even triangles: .remesh() before done()"), &by.p[p]);
    }
}

static const V2s *uv_of(const Round *r) { const Layer *l = mesh_layer(r->s, "uv"); return l && l->data.kind == OF_V2 ? &l->data.v2 : NULL; }
/// Where on its pictures each corner is, and how wide they are.
static const V2s *uvs(const Round *r, float *size) {
    size_t most_ = 0;
    bool any = false;
    if (!r->b->painted) return NULL;
    for (size_t i = 0; i < r->b->looks.n; i++) { const Picture *p = r->b->looks.p[i].color_map.of; if (p) { any = true; if (p->wide > most_) most_ = p->wide; } }
    *size = (float)most_;
    return any ? uv_of(r) : NULL;
}
typedef struct { float d; uint32_t n; } Dense;
LIST(Dense, Denses);
static int by_dense(const void *a, const void *b) { int32_t x = rank(((const Dense *)a)->d), y = rank(((const Dense *)b)->d); return (x > y) - (x < y); }
/// Pixels a metre, as half of what is seen of some triangles has fewer of. False: none has any.
static bool dense(const Round *r, const V2s *uv, float size, const Ids *some, float *out) {
    Denses v = {0};
    uint64_t all = 0, run = 0;
    for (size_t i = 0; i < (some ? some->n : r->px.n); i++) {
        size_t t = some ? some->p[i] : i;
        if (!AT(r->px, t)) continue;
        Tri3 p = review_tri(r->s, t);
        float area = len(out_of(&p));
        V2 a = AT(*uv, t * 3), b = AT(*uv, t * 3 + 1), c = AT(*uv, t * 3 + 2);
        float on = fabsf((b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (c.c[0] - a.c[0]) * (b.c[1] - a.c[1]));
        if (area > 1e-12f && on > 0.f) { PUSH(r->m, v, ((Dense){sqrtf(on / area) * size, r->px.p[t]})); all += r->px.p[t]; }
    }
    if (v.n) qsort(v.p, v.n, sizeof *v.p, by_dense);
    for (size_t i = 0; i < v.n; i++) { run += v.p[i].n; if (run * 2 >= or1(all)) { *out = v.p[i].d; return true; } }
    return false;
}
/// One part blurred beside the others.
static void texels(Round *r) {
    float size, all, own;
    const V2s *uv = uvs(r, &size);
    if (!uv || !dense(r, uv, size, NULL, &all)) return;
    for (size_t p = 0; p < r->b->parts.n; p++) {
        const BodyPiece *q = &r->b->parts.p[p];
        float share = share_of(r, p);
        if (!dense(r, uv, size, &q->tris, &own) || share < 0.02f || own > all / 2.6f) continue;
        Showns shown = {0};
        for (size_t i = 0; i < q->tris.n; i++) if (AT(r->px, q->tris.p[i])) PUSH(r->m, shown, ((Shown){q->tris.p[i], r->px.p[q->tris.p[i]]}));
        seen(r, found(r, "texel_uneven", 8.f + share * 60.f * logf(all / own), q->name, SAY("%s has %.0f pixels a metre where the rest has %.0f: it is blurred beside it", q->name, (double)roundf(own), (double)roundf(all)), "give it more of the picture (texture(.., size=2048), or its own asset), or smaller surfaces that nobody sees"), &shown);
    }
}

typedef struct { const char *name; float rough, rough2, light, light2, w; uint32_t px; } Seems;
LIST(Seems, Seemss);
/// What the light and the paint make of it: all alike, or nothing painted at all.
static void flat(Round *r) {
    float size, lo = 1.f, hi = 0.f;
    const Ids *slot = slots(r);
    Seemss by = {0};
    size_t many = 0;
    const V2s *uv = uvs(r, &size);
    if (!uv) return;
    for (size_t t = 0; t < r->px.n; t++) {
        const Material *m = r->px.p[t] ? stuff(r, slot, t) : NULL;
        if (!m) continue;
        V2 at;
        Read l;
        for (int k = 0; k < 2; k++) at.c[k] = (AT(*uv, t * 3).c[k] + AT(*uv, t * 3 + 1).c[k] + AT(*uv, t * 3 + 2).c[k]) / 3.f;
        material_read(m, &r->line, at, v3(1.f, 1.f, 1.f), m->ior, 0.02f, FLT_MAX, &l);
        float rough = sqrtf(l.surface.alpha), light = (l.surface.color.c[0] + l.surface.color.c[1] + l.surface.color.c[2]) / 3.f, w = (float)r->px.p[t];
        const char *name = AT(r->b->parts, AT(r->b->part, t)).mat;
        size_t k = 0;
        while (k < by.n && strcmp(by.p[k].name, name) < 0) k++;
        if (k == by.n || strcmp(by.p[k].name, name)) { PUSH(r->m, by, (Seems){0}); memmove(&by.p[k + 1], &by.p[k], (by.n - 1 - k) * sizeof *by.p); by.p[k] = (Seems){.name = name}; }
        Seems *e = &by.p[k];
        e->rough += rough * w;
        e->rough2 += rough * rough * w;
        e->light += light * w;
        e->light2 += light * light * w;
        e->w += w;
        e->px += r->px.p[t];
    }
    size_t n = 0;
    for (size_t i = 0; i < by.n; i++) {
        Seems e = by.p[i];
        if (!((float)e.px > (float)r->all * 0.03f)) continue;
        float a = e.rough / e.w, c = e.light / e.w;
        by.p[n++] = (Seems){.name = e.name, .rough = a, .rough2 = sqrtf(mostf(e.rough2 / e.w - a * a, 0.f)), .light = c, .light2 = sqrtf(mostf(e.light2 / e.w - c * c, 0.f))};
    }
    many = n;
    for (size_t i = 0; i < many; i++) { lo = leastf(lo, by.p[i].rough); hi = mostf(hi, by.p[i].rough); }
    if (many >= 3 && hi - lo < 0.07f) found(r, "one_shine", 22.f, "", SAY("all %zu materials are about as rough (%.2f to %.2f): they catch the light alike, like one plastic", many, (double)lo, (double)hi), "give each its own: metal rough=.3, leather .55, cloth .85");
    for (size_t i = 0; i < many; i++) {
        const Seems *e = &by.p[i];
        if (e->rough2 < 0.004f && e->light2 < 0.006f * mostf(e->light, 0.05f)) found(r, "flat_paint", 14.f, e->name, SAY("%s is one flat colour and shine all over", e->name), SAY("tex.like(\"...\") for %s, or wear=, dirt= and a noise in its colour", e->name));
    }
}

/// Parts nobody can see.
static void hidden(Round *r) {
    Showns lost = {0};
    size_t n = 0, all = or1(faces_of(r->s));
    for (size_t p = 0; p < r->b->parts.n; p++) {
        const BodyPiece *q = &r->b->parts.p[p];
        bool any = false;
        for (size_t i = 0; i < q->tris.n; i++) any |= AT(r->any, q->tris.p[i]) != 0;
        if (q->kind == BODY_OWN || any || !q->tris.n) continue;
        n += q->tris.n;
        PUSH(r->m, lost, ((Shown){(uint32_t)p, (uint32_t)q->tris.n}));
        for (size_t k = lost.n - 1; k && lost.p[k - 1].n <= lost.p[k].n; k--) { Shown t = lost.p[k]; lost.p[k] = lost.p[k - 1]; lost.p[k - 1] = t; }
    }
    if (n < 300 || n * 20 < all) return;
    const char *names = "";
    for (size_t i = 0; i < lost.n && i < 3; i++) names = SAY("%s%s%s", names, i ? ", " : "", r->b->parts.p[lost.p[i].t].name);
    found(r, "never_seen", 6.f + 20.f * (float)n / (float)all, r->b->parts.p[lost.p[0].t].name, SAY("%s cannot be seen from any side: %zu triangles of %zu", names, n, all), "leave out what is inside, unless it opens; or make it larger if it was meant to show");
}

static float height_of(const Mesh *s) { Box3 b; return mesh_box(s, &b) ? b.hi.c[2] - b.lo.c[2] : 0.f; }
static float scale_of(const Round *r) { return withinf(height_of(r->b->mesh) / 1.75f, 0.05f, 50.f); }
/// Hair hangs over what it likes.
static bool covers(const BodyPiece *p) {
    static const char *const HAIR[] = {"hair", "lash", "brow", "beard", "fur", "mane"};
    bool is = p->kind != BODY_SOLID;
    for (int i = 0; i < 6 && is; i++) is = !strcasestr(p->mat, HAIR[i]);
    return is;
}
typedef struct { const Round *r; const Bvh *tree, *skin; const Ids *cover; float k; Fault *out; Showns *shown; bool *is; Mem *m; } Buried;
static void buried_some(void *of, size_t from, size_t to) {
    const Buried *w = of;
    const BodyOf *b = w->r->b;
    const float k = w->k;
    for (size_t p = from; p < to; p++) {
        const BodyPiece *q = &b->parts.p[p];
        w->is[p] = false;
        if (q->kind != BODY_SOLID || !q->tris.n) continue;
        Mem *m = &w->m[p];
        const Tri3s tris = measure_tris(m, w->r->s, &q->tris);
        const Bvh own = bvh_new(m, tris, 1);
        const BodySpots spots = review_sprinkle(m, tris.p, tris.n, 1200);
        Floats under = {0};
        Ids out = {0}, on = {0}, by = {0};
        SIZED(m, by, b->parts.n);
        FILL(by, 0);
        for (size_t i = 0; i < spots.n; i++) {
            const V3 at = spots.p[i].at, n = spots.p[i].way;
            Near near;
            Hit lid, h;
            float high = 1.f;
            // How far above the skin a place is, and whether a face there looks away from the body: the lining of a plate looks at it.
            if (bvh_nearest(w->skin, at, 0.12f * k, &near)) {
                const V3 up = out_of(&AT(w->skin->tris, near.tri));
                high = dot(up, sub(at, near.at)) < 0.f ? -near.d : near.d;
                if (!(dot(up, n) > 0.f)) continue;
            }
            const V3 start = add(at, mul(n, 2e-4f * k));
            // Its own lining, or the inside of it, is not what is meant to show.
            const bool has = bvh_ray(w->tree, start, n, 0.12f * k, &lid);
            if (bvh_ray(&own, start, n, 0.12f * k, &h) && (!has || h.t < lid.t)) continue;
            if (has) { PUSH(m, under, bvh_nearest(w->tree, at, lid.t, &near) ? near.d : lid.t); AT(by, AT(b->part, AT(*w->cover, lid.tri)))++; }
            // Deeper in the body than any lid is near.
            else if (high < 0.f) PUSH(m, under, -high);
            else { PUSH(m, out, AT(q->tris, spots.p[i].tri)); if (bvh_ray(w->tree, at, mul(n, -1.f), 0.08f * k, &h)) PUSH(m, on, AT(b->part, AT(*w->cover, h.tri))); }
        }
        const float part = (float)under.n / (float)or1(under.n + out.n);
        size_t lid = SIZE_MAX, through = 0;
        for (size_t i = 0; i < by.n; i++) if (by.p[i] && (lid == SIZE_MAX || by.p[i] >= by.p[lid])) lid = i;
        if (lid == SIZE_MAX) continue;
        // What comes out at a hem has nothing of the cloth beneath it: a hilt under a coat. This has it above in one place and beneath in
        // another, so it goes through it.
        for (size_t i = 0; i < on.n; i++) through += on.p[i] == lid;
        if (!(part >= 0.45f && part < 0.97f) || out.n < 12 || through * 2 < out.n || share_of(w->r, p) < 0.001f) continue;
        subject_sort(m, &under);
        const float deep = under.p[under.n * 9 / 10];
        const Box3 box = measure_box(w->r->s, &q->tris);
        float large = 0.f;
        for (int c = 0; c < 3; c++) large = mostf(large, box.hi.c[c] - box.lo.c[c]);
        const bool is_large = large > 0.1f * height_of(b->mesh);
        const char *over = b->parts.p[lid].name;
        // Those that show, each once, in their order.
        Flags seen_ = {0};
        SIZED(m, seen_, w->r->px.n);
        FILL(seen_, 0);
        for (size_t i = 0; i < out.n; i++) AT(seen_, out.p[i]) = 1;
        for (size_t t = 0; t < seen_.n; t++) if (seen_.p[t] && w->r->px.p[t]) PUSH(m, w->shown[p], ((Shown){(uint32_t)t, w->r->px.p[t]}));
        if (!w->shown[p].n) continue;
        w->is[p] = true;
        w->out[p] = (Fault){.check = "buried", .worth = 30.f + 50.f * part * (is_large ? 1.f : 0.4f), .stops = is_large && part > 0.55f, .part = q->name,
            .text = ask_say(m, "%.0f%% of %s is under %s, most of it within %s mm: it comes through in patches", (double)roundf(part * 100.f), q->name, over, measure_text(m, ceil(measure_mm(deep)))),
            .fix = ask_say(m, "worn over %s: make %s about %s mm larger all round, or move it out; worn under it: smaller, and %s fitted after it", over, q->name, measure_text(m, ceil(measure_mm(deep + 0.003f * k))), over)};
    }
}
/// Armour on a figure that lies half under the cloth or the skin it was put on, and comes through in patches.
static void buried(Round *r) {
    const BodyPieces *parts = &r->b->parts;
    Ids cover = {0}, own = {0};
    if (!r->b->figure) return;
    for (size_t p = 0; p < parts->n; p++) if (covers(&parts->p[p])) for (size_t i = 0; i < parts->p[p].tris.n; i++) { PUSH(r->m, cover, parts->p[p].tris.p[i]); if (parts->p[p].kind == BODY_OWN) PUSH(r->m, own, parts->p[p].tris.p[i]); }
    if (!cover.n) return;
    const Bvh tree = bvh_new(r->m, measure_tris(r->m, r->s, &cover), r->threads), skin = bvh_new(r->m, measure_tris(r->m, r->s, &own), r->threads);
    LIST(Mem, Mems);
    Mems own_ = {0};
    Parted shown = {0};
    Faults out = {0};
    LIST(bool, Bools);
    Bools is = {0};
    SIZED(r->m, own_, parts->n);
    SIZED(r->m, shown, parts->n);
    SIZED(r->m, out, parts->n);
    SIZED(r->m, is, parts->n);
    FILL(shown, ((Showns){0}));
    for (size_t p = 0; p < parts->n; p++) mem_open(&own_.p[p]);
    share(parts->n, 1, r->threads, buried_some, &(Buried){r, &tree, &skin, &cover, scale_of(r), out.p, shown.p, is.p, own_.p});
    for (size_t p = 0; p < parts->n; p++) {
        if (is.p[p]) {
            Fault *f = found(r, out.p[p].check, out.p[p].worth, out.p[p].part, SAY("%s", out.p[p].text), SAY("%s", out.p[p].fix));
            f->stops = out.p[p].stops;
            seen(r, f, &shown.p[p]);
        }
        mem_close(&own_.p[p]);
    }
}

typedef struct { uint32_t a, c; } Pair;
LIST(Pair, Pairs);
typedef struct { bool is; size_t clip; float time; MeasureGap gap; float rest; } Meeting;
LIST(Meeting, Meetings);
static Ids just(Mem *m, uint32_t p) { Ids o = {0}; PUSH(m, o, p); return o; }
typedef struct { const Round *r; const Pairs *pairs; size_t clips, most_; float k; Meeting *out; } Goes;
static void goes_some(void *of, size_t from, size_t to) {
    const Goes *g = of;
    for (size_t i = from; i < to; i++) {
        Mem own;
        mem_open(&own);
        const Ids a = just(&own, g->pairs->p[i].a), c = just(&own, g->pairs->p[i].c);
        const MeasureSide x = measure_parts(&own, g->r->b, g->r->s, &a, 400, 1), y = measure_parts(&own, g->r->b, g->r->s, &c, 400, 1);
        MeasureGap rest;
        Meeting o = {0};
        if (measure_gap(&own, &x, &y, 1, &rest)) for (size_t n = 0; n < g->clips; n++) {
            Mem one;
            ReviewSwept w;
            mem_open(&one);
            if (review_swept(&one, g->r->b, n, &a, &c, g->most_, 400, 1, &w) && (!o.is || rank(w.gap.least) < rank(o.gap.least))) o = (Meeting){true, n, w.time, w.gap, rest.least};
            mem_close(&one);
        }
        g->out[i] = o;
        mem_close(&own);
    }
}
typedef struct { size_t clip; float time; } WhenAt;
LIST(WhenAt, Whens);
/// How far off what they lay on some parts are at some times: a row of parts a time.
typedef struct { const Round *r; const Ids *parts, *under; const Whens *at; Meeting *out; } Offs;
static void offs_some(void *of, size_t from, size_t to) {
    const Offs *o = of;
    const BodyOf *b = o->r->b;
    for (size_t i = from; i < to; i++) {
        Mem own;
        mem_open(&own);
        const WhenAt at = o->at->p[i];
        const Mesh now = {.at = review_there(&own, b, at.clip, at.time, 1), .corners = b->mesh->corners};
        const MeasureSide y = measure_parts(&own, b, &now, o->under, 10, 1);
        for (size_t p = 0; p < o->parts->n; p++) {
            const Ids a = just(&own, o->parts->p[p]);
            const MeasureSide x = measure_parts(&own, b, &now, &a, 300, 1);
            Meeting *to_ = &o->out[i * o->parts->n + p];
            *to_ = (Meeting){.clip = at.clip, .time = at.time};
            to_->is = measure_gap(&own, &x, &y, 1, &to_->gap);
        }
        mem_close(&own);
    }
}
static Fault *moved(Round *r, const char *check, float worth, const char *part, const char *text, const char *fix, const Meeting *w, float near) {
    Fault *f = found(r, check, worth, part, text, fix);
    f->clip = review_clip(r->b, w->clip);
    f->time = w->time;
    f->at = (MaybeV3){true, w->gap.at};
    f->near = near;
    return f;
}
/// What of a figure goes into or comes off something as it moves that did not at rest.
static void moving(Round *r) {
    const BodyOf *b = r->b;
    const BodyPieces *parts = &b->parts;
    const size_t clips = review_clips(b);
    if (!clips) return;
    const float k = scale_of(r);
    Ids solids = {0}, under = {0}, lay = {0};
    Box3s boxes = {0};
    Pairs pairs = {0};
    Meetings all = {0};
    for (size_t p = 0; p < parts->n; p++) {
        PUSH(r->m, boxes, measure_box(r->s, &parts->p[p].tris));
        if (parts->p[p].kind != BODY_SOLID) PUSH(r->m, under, (uint32_t)p);
        else if (parts->p[p].tris.n && share_of(r, p) > 0.001f) PUSH(r->m, solids, (uint32_t)p);
    }
    for (size_t i = 0; i < solids.n; i++) for (size_t j = i + 1; j < solids.n && pairs.n < 60; j++) {
        const uint32_t a = solids.p[i], c = solids.p[j];
        // Two parts that one bone holds never move against each other.
        bool may = !(parts->p[a].bone >= 0 && parts->p[a].bone == parts->p[c].bone);
        // Far apart at rest they may still meet, as a plate on an arm and one on the chest do.
        for (int x = 0; x < 3; x++) may &= boxes.p[a].lo.c[x] - 0.35f * k < boxes.p[c].hi.c[x] && boxes.p[c].lo.c[x] - 0.35f * k < boxes.p[a].hi.c[x];
        if (may) PUSH(r->m, pairs, ((Pair){a, c}));
    }
    const size_t each = 60 / clips, most_ = each < 6 ? 6 : each > 14 ? 14 : each, before = r->out.n;
    SIZED(r->m, all, pairs.n);
    share(pairs.n, 1, r->threads, goes_some, &(Goes){r, &pairs, clips, most_, k, all.p});
    for (size_t i = 0; i < pairs.n; i++) {
        const Meeting *w = &all.p[i];
        if (!w->is) continue;
        // What already is in the other at rest was put so; only what goes deeper is a fault.
        const float deeper = leastf(w->rest, 0.f) - w->gap.least;
        if (w->gap.least > -0.004f * k || deeper < 0.006f * k) continue;
        const char *x = parts->p[pairs.p[i].a].name, *y = parts->p[pairs.p[i].c].name;
        moved(r, "through", 25.f + (float)measure_mm(deeper) * 1.2f, x, SAY("%s goes %s mm into %s in %s at %s s", x, measure_text(r->m, measure_mm(-w->gap.least)), y, review_clip(b, w->clip), deci(r, w->time, 100.)),
            SAY("less turn of that joint there, hang %s on the bone %s is on, or make it smaller where they meet", x, y), w, 0.12f * k)->stops = deeper > 0.03f * k;
    }
    for (size_t i = before + 1; i < r->out.n; i++) { const Fault x = r->out.p[i]; size_t j = i; for (; j > before && rank(x.worth) > rank(r->out.p[j - 1].worth); j--) r->out.p[j] = r->out.p[j - 1]; r->out.p[j] = x; }
    if (r->out.n > before + 4) r->out.n = before + 4;
    // ---- what is let go of by what it lay on
    if (!under.n) return;
    const MeasureSide ground = measure_parts(r->m, b, r->s, &under, 10, r->threads);
    for (size_t i = 0; i < solids.n; i++) {
        const Ids a = just(r->m, solids.p[i]);
        const MeasureSide x = measure_parts(r->m, b, r->s, &a, 300, r->threads);
        MeasureGap rest;
        if (measure_gap(r->m, &x, &ground, r->threads, &rest) && !(rest.least > 0.004f * k)) PUSH(r->m, lay, solids.p[i]);
    }
    if (!lay.n) return;
    Whens at = {0};
    Meetings off = {0};
    for (size_t c = 0; c < clips; c++) { const Floats t = review_times(r->m, b, c, most_ < 8 ? most_ : 8); for (size_t i = 0; i < t.n; i++) PUSH(r->m, at, ((WhenAt){c, t.p[i]})); }
    SIZED(r->m, off, at.n * lay.n);
    share(at.n, 1, r->threads, offs_some, &(Offs){r, &lay, &under, &at, off.p});
    for (size_t p = 0; p < lay.n; p++) {
        const Meeting *worst = NULL;
        for (size_t i = 0; i < at.n; i++) { const Meeting *x = &off.p[i * lay.n + p]; if (x->is && (!worst || rank(x->gap.least) >= rank(worst->gap.least))) worst = x; }
        if (!worst || worst->gap.least < 0.025f * k) continue;
        const char *name = parts->p[lay.p[p]].name;
        moved(r, "comes_off", 30.f + (float)measure_cm(worst->gap.least) * 4.f, name, SAY("%s hangs %s cm clear of what it lay on, in %s at %s s", name, measure_text(r->m, measure_cm(worst->gap.least)), review_clip(b, worst->clip), deci(r, worst->time, 100.)),
            SAY("bone= the bone that moves what is under it: f.add(%s, .., bone=..)", name), worst, 0.15f * k);
    }
}

/// How long things of a name are, in metres: the longest side, generously. The last word of a name says what it is.
static const struct { const char *name; float a, z; } SIZES[] = {
    {"cup", 0.05f, 0.22f}, {"mug", 0.06f, 0.2f}, {"glass", 0.05f, 0.3f}, {"goblet", 0.08f, 0.4f}, {"chalice", 0.1f, 0.5f}, {"bottle", 0.08f, 0.6f}, {"plate", 0.1f, 0.6f}, {"bowl", 0.06f, 0.7f}, {"spoon", 0.08f, 0.6f}, {"fork", 0.1f, 0.4f},
    {"knife", 0.08f, 0.6f}, {"pan", 0.12f, 0.9f}, {"kettle", 0.12f, 0.5f}, {"teapot", 0.1f, 0.45f}, {"jug", 0.1f, 0.6f}, {"key", 0.02f, 0.3f}, {"coin", 0.01f, 0.08f}, {"book", 0.08f, 0.6f}, {"candle", 0.03f, 0.6f}, {"lantern", 0.12f, 1.f},
    {"lamp", 0.12f, 2.6f}, {"chair", 0.5f, 1.6f}, {"stool", 0.25f, 1.2f}, {"table", 0.35f, 4.5f}, {"desk", 0.6f, 3.f}, {"bed", 0.9f, 3.f}, {"sofa", 1.f, 4.f}, {"bench", 0.5f, 4.f}, {"door", 1.4f, 5.f}, {"window", 0.3f, 4.f},
    {"sword", 0.5f, 2.4f}, {"dagger", 0.15f, 0.6f}, {"axe", 0.25f, 1.9f}, {"hammer", 0.15f, 2.f}, {"shield", 0.25f, 1.8f}, {"helmet", 0.18f, 0.7f}, {"helm", 0.18f, 0.8f}, {"bow", 0.6f, 2.4f}, {"arrow", 0.3f, 1.3f}, {"spear", 1.f, 4.f}, {"staff", 0.8f, 3.f},
    {"pistol", 0.1f, 0.5f}, {"rifle", 0.5f, 1.7f}, {"crate", 0.2f, 2.5f}, {"barrel", 0.3f, 1.8f}, {"chest", 0.2f, 2.f}, {"bucket", 0.12f, 0.7f}, {"basket", 0.1f, 1.2f}, {"ladder", 0.8f, 10.f}, {"tree", 1.f, 60.f}, {"car", 2.f, 8.f}, {"wheel", 0.1f, 3.f},
    {"knob", 0.01f, 0.15f}, {"tap", 0.05f, 0.6f}, {"coffin", 1.f, 3.f}, {"throne", 0.9f, 5.f}, {"ring", 0.01f, 0.06f}, {"crown", 0.1f, 0.5f}, {"pillow", 0.2f, 1.1f}, {"broom", 0.6f, 2.f}, {"vase", 0.06f, 1.5f}, {"phone", 0.05f, 0.35f}, {"potion", 0.04f, 0.35f}, {"dog", 0.2f, 2.f}, {"cat", 0.2f, 1.1f}, {"horse", 1.2f, 3.6f},
};
static bool one_of(const char *w, const char *const *all, size_t n) { for (size_t i = 0; i < n; i++) if (!strcmp(w, all[i])) return true; return false; }
#define ONE_OF(w, ...) one_of(w, (const char *const[]){__VA_ARGS__}, sizeof((const char *const[]){__VA_ARGS__}) / sizeof(char *))
static bool small_(char c) { return c >= 'a' && c <= 'z'; }
static bool large_(char c) { return c >= 'A' && c <= 'Z'; }
/// The words of a name: `SM_HobRing_02` is hob, ring.
static BodyNames words(Mem *m, const char *name) {
    BodyNames out = {0};
    for (const char *c = name; *c; ) {
        size_t n = 0;
        if (!small_(*c) && !large_(*c) && !(*c & 0x80)) { c++; continue; }
        while (c[n] && (small_(c[n]) || (c[n] & 0x80) || (large_(c[n]) && (!n || !small_(c[n - 1]))))) n++;
        char w[256];
        size_t k = 0;
        for (; k < n && k < sizeof w - 1; k++) w[k] = large_(c[k]) ? (char)(c[k] + 32) : c[k];
        w[k] = 0;
        c += n;
        if (!ONE_OF(w, "sm", "sk", "s", "a", "b", "c", "l", "r", "small", "large", "big", "old", "new", "broken", "left", "right")) PUSH(m, out, ask_say(m, "%s", w));
    }
    return out;
}
/// A cup half a metre tall, and a thing that turns about a place outside itself.
static void sized(Round *r) {
    if (review_joints(r->b) >= 2) return;
    Box3 b = {0};
    float size = review_size(r->b->mesh), by = 0.f;
    mesh_box(r->s, &b);
    BodyNames w = words(r->m, r->b->name);
    // Only a name that is it and what it is made of: a table lamp is no table, an oven door no door.
    bool plain = w.n > 0;
    for (size_t i = 0; i + 1 < w.n; i++) plain &= ONE_OF(w.p[i], "wood", "wooden", "iron", "steel", "gold", "golden", "silver", "bronze", "copper", "stone", "clay", "tin", "leather", "oak", "marble", "bone", "rusty", "worn", "fancy", "plain", "round", "square", "tall", "short", "long", "simple", "royal", "holy", "magic", "cursed");
    for (size_t i = 0; plain && i < sizeof SIZES / sizeof *SIZES; i++) {
        if (strcmp(SIZES[i].name, w.p[w.n - 1])) continue;
        float a = SIZES[i].a, z = SIZES[i].z;
        if (size < a || size > z) {
            Fault *f = found(r, "real_size", 50.f, "", SAY("it is %s cm at its longest; a %s is %s to %s cm", measure_text(r->m, measure_cm(size)), SIZES[i].name, measure_text(r->m, measure_cm(a)), measure_text(r->m, measure_cm(z))),
                SAY("scale it by about %s, or name it for what it is", deci(r, (size < a ? a : z) * 0.8f / mostf(size, 1e-6f), 100.)));
            f->stops = size > z * 2.f || size < a / 2.f;
        }
        break;
    }
    for (int k = 0; k < 3; k++) by = mostf(by, mostf(mostf(b.lo.c[k], -b.hi.c[k]), 0.f));
    if (by > size * 0.25f) found(r, "pivot_off", 24.f, "", SAY("its pivot is %s cm outside it: it turns and is placed about an empty point", measure_text(r->m, measure_cm(by))), "build it round 0, 0, 0 (its base at z=0), or .at(..) it back");
}

/// A sparser version that has not the outline of the full one, at the size it is swapped in.
static void sparser(Round *r, const Mesh *lods, size_t n) {
    static const float TURNS[] = {0.f, 45.f, 90.f, 180.f};
    for (size_t i = 0; i < n; i++) {
        size_t px = i + 1 < 64 && ((size_t)512 >> (i + 1)) > 48 ? (size_t)512 >> (i + 1) : 48, size[2] = {px, px};
        float far = 0.f, odd = 0.f;
        bool lost = false;
        uint32_t tri = SEE_NONE;
        for (size_t v = 0; v < 4; v++) {
            SeeCam cam = see_eye(r->m, r->s, TURNS[v], 8.f, size, 0.94f);
            SeeSeen g = see_seen(r->m, r->s, &cam, size, NULL, r->threads), h = see_seen(r->m, &lods[i], &cam, size, NULL, r->threads);
            Flags a = {0}, c = {0};
            Floats da, dc;
            Ids at;
            size_t best = 0, here = 0, other = 0;
            for (size_t k = 0; k < g.tri.n; k++) { PUSH(r->m, a, g.tri.p[k] != SEE_NONE); PUSH(r->m, c, h.tri.p[k] != SEE_NONE); here += a.p[k]; other += a.p[k] != c.p[k]; }
            // How deep into what differs one can go: a lost pixel along an edge is nothing.
            subject_far(r->m, c.p, px, px, r->threads, &da, &at);
            subject_far(r->m, a.p, px, px, r->threads, &dc, &at);
            float most_ = 0.f;
            for (size_t k = 0; k < g.tri.n; k++) {
                float d = a.p[k] && !c.p[k] ? AT(da, k) : c.p[k] && !a.p[k] ? AT(dc, k) : 0.f;
                if (!k || rank(d) >= rank(most_)) { most_ = d; best = k; }
            }
            if (v && rank(most_) < rank(far)) continue;
            far = most_;
            lost = a.p[best] && !c.p[best];
            tri = lost ? g.tri.p[best] : SEE_NONE;
            odd = (float)other / (float)or1(here);
        }
        if (far < 3.2f && odd < 0.08f) continue;
        const char *part = tri == SEE_NONE ? "" : AT(r->b->parts, AT(r->b->part, tri)).name;
        const char *what = lost ? SAY("%s is gone from its outline by %.0f pixels", part, (double)roundf(far)) : SAY("its outline is another by %.0f pixels", (double)roundf(far));
        Fault *f = found(r, "lod_outline", 14.f + far * 2.f, part, SAY("LOD%zu (%zu triangles) at %zu pixels: %s, so it is seen to jump", i + 1, faces_of(&lods[i]), px, what), "more triangles for that LOD: done(lods=[.5, .25]), or fewer LODs");
        float no;
        if (tri != SEE_NONE) { Showns one = {0}; PUSH(r->m, one, ((Shown){tri, 1})); f->at = (MaybeV3){true, middle(r, &one, &no)}; }
        f->near = review_size(r->b->mesh) * 0.12f;
    }
}

typedef struct { uint32_t p, q, n; float d; } Border;
LIST(Border, Borders);
/// At the size it has in the game, a part that melts into its neighbour.
static void told_apart(Round *r) {
    static const size_t SIZE[2] = {SMALL, SMALL};
    const BodyPieces *parts = &r->b->parts;
    if (!r->b->painted || parts->n < 2) return;
    SeeCam cam = see_eye(r->m, r->s, 25.f, 10.f, SIZE, 0.94f);
    SeeSeen g = see_seen(r->m, r->s, &cam, SIZE, NULL, r->threads);
    SeePhoto shot = see_photo(r->m, r->b, r->s, &cam, SIZE, 2, SEE_LIGHT, r->threads);
    V3s lab = {0}, on = {0};
    Floats l = {0};
    Borders by = {0};
    SIZED(r->m, lab, shot.px.n);
    for (size_t i = 0; i < lab.n; i++) { lab.p[i] = subject_lab(shot.px.p[i]); if (AT(g.tri, i) != SEE_NONE) { PUSH(r->m, on, lab.p[i]); PUSH(r->m, l, lab.p[i].c[0]); } }
    subject_sort(r->m, &l);
    if (l.n > 100) {
        float lo = l.p[l.n / 20], hi = l.p[l.n * 19 / 20];
        if (hi - lo < 0.13f && sides_colours(r->m, &on, 4).n < 2) found(r, "one_tone", 16.f, "", SAY("small, as in the game, it is one tone: its lightest and darkest are %.0f%% apart", (double)roundf((hi - lo) * 100.f)), "a lighter or darker material on the part that matters most, or dirt= in the creases");
    }
    // Along the line between two parts of other stuff.
    for (size_t i = 0; i < SMALL * (SMALL - 1); i++) for (int down = 0; down < 2; down++) {
        size_t j = down ? i + SMALL : i + 1;
        if ((!down && j % SMALL == 0) || g.tri.p[i] == SEE_NONE || g.tri.p[j] == SEE_NONE) continue;
        uint32_t p = AT(r->b->part, g.tri.p[i]), q = AT(r->b->part, g.tri.p[j]);
        if (p == q || !strcmp(parts->p[p].mat, parts->p[q].mat)) continue;
        if (p > q) { uint32_t t = p; p = q; q = t; }
        V3 e = sub(lab.p[i], lab.p[j]);
        float d = sqrtf(e.c[0] * e.c[0] + e.c[1] * e.c[1] + e.c[2] * e.c[2]);
        size_t k = 0;
        while (k < by.n && (by.p[k].p < p || (by.p[k].p == p && by.p[k].q < q))) k++;
        if (k == by.n || by.p[k].p != p || by.p[k].q != q) { PUSH(r->m, by, (Border){0}); memmove(&by.p[k + 1], &by.p[k], (by.n - 1 - k) * sizeof *by.p); by.p[k] = (Border){p, q, 0, 0.f}; }
        by.p[k].d += d;
        by.p[k].n++;
    }
    for (size_t i = 0; i < by.n; i++) {
        Border e = by.p[i];
        if (e.n < 16 || e.d / (float)e.n > 0.035f || leastf(share_of(r, e.p), share_of(r, e.q)) < 0.05f) continue;
        const char *x = parts->p[e.p].name, *y = parts->p[e.q].name;
        found(r, "melts", 10.f, x, SAY("small, as in the game, %s cannot be told from %s: the same tone where they meet", x, y), SAY("make %s lighter or darker, or put an edge between them", x));
    }
}

/// Writing that is seen the wrong way round. Only pictures that hold writing say so (`text`, `logo` in a material's name).
static void mirrored(Round *r) {
    const V2s *uv = uv_of(r);
    if (!uv) return;
    for (size_t p = 0; p < r->b->parts.n; p++) {
        const BodyPiece *q = &r->b->parts.p[p];
        BodyNames w = words(r->m, q->mat);
        bool writes = false;
        uint32_t wrong = 0, all = 0;
        Showns shown = {0};
        for (size_t i = 0; i < w.n; i++) writes |= ONE_OF(w.p[i], "text", "label", "logo", "sign", "letters", "decal", "poster", "writing", "cover");
        if (!writes) continue;
        for (size_t i = 0; i < q->tris.n; i++) {
            size_t t = q->tris.p[i];
            uint32_t px = AT(r->px, t);
            V2 a = AT(*uv, t * 3), b = AT(*uv, t * 3 + 1), c = AT(*uv, t * 3 + 2);
            // glTF's v goes down: a picture seen the right way round turns the other way there.
            float turn = (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (c.c[0] - a.c[0]) * (b.c[1] - a.c[1]);
            all += px;
            if (turn > 0.f) wrong += px;
            if (px) PUSH(r->m, shown, ((Shown){(uint32_t)t, px}));
        }
        if (all < 60 || wrong * 2 < all) continue;
        Fault *f = found(r, "mirrored", 55.f, q->name, SAY("%s (%s) shows its picture the wrong way round: writing on it is mirrored", q->name, q->mat), "turn it round instead of mirroring it");
        f->stops = true;
        seen(r, f, &shown);
    }
}

// ---- what it costs
static const FaultOn ON[] = {
    {"mobile", {5000, 2, 3.f}, {18000, 3, 6.f}},
    {"switch", {15000, 3, 8.f}, {40000, 5, 16.f}},
    {"console", {80000, 6, 24.f}, {120000, 10, 64.f}},
    {"pc", {150000, 8, 48.f}, {200000, 12, 96.f}},
};
const FaultOn *fault_on(Mem *m, Star *s, const char *name, const char **why) {
    for (size_t i = 0; i < 4; i++) if (!strcmp(ON[i].name, name)) return &ON[i];
    Text q = opts_quoted(s, (Text){name, strlen(name)});
    *why = ask_say(m, "platform is mobile, switch, console, pc, not %.*s", (int)q.n, q.p);
    return NULL;
}
/// What it costs, and what of that is too much.
static Doc *cost(Round *r, const FaultOn *on) {
    const BodyOf *b = r->b;
    size_t tris = faces_of(b->mesh), draws = or1(b->mats.n);
    float mb = 0.f;
    // As a card holds them, packed: a byte a pixel, and a third more for the smaller copies.
    if (b->painted) for (size_t i = 0; i < b->looks.n; i++) {
        const Material *x = &b->looks.p[i];
        const Picture *maps[] = {x->color_map.of, x->orm_map.of, x->normal_map.of, x->emit_map.of};
        float own = 0.f;
        for (int k = 0; k < 4; k++) if (maps[k]) own += (float)(maps[k]->wide * maps[k]->high) * 4.f / 3.f / 1048576.f;
        mb += own;
    }
    Doc *d = stuff_doc_object(r->m);
    stuff_doc_set(r->m, d, "tris", stuff_doc_whole(r->m, tris));
    stuff_doc_set(r->m, d, "draw_calls", stuff_doc_whole(r->m, draws));
    if (mb > 0.f) stuff_doc_set(r->m, d, "texture_mb", stuff_doc_real(r->m, measure_near(mb, 10.)));
    if (!on) return d;
    const bool body = review_joints(b) > 1;
    const FaultMost o = body ? on->figure : on->prop;
    const char *kind = body ? "figure" : "prop";
    if (tris > o.tris) {
        const BodyPiece *p = NULL;
        for (size_t i = 0; i < b->parts.n; i++) if (!p || b->parts.p[i].tris.n >= p->tris.n) p = &b->parts.p[i];
        float by = (float)tris / (float)o.tris;
        found(r, "platform", 25.f + 10.f * leastf(by, 5.f), "", SAY("%zu triangles%s; a %s on %s has %zu", tris, p ? SAY(", %zu of them %s", p->tris.n, p->name) : "", kind, on->name, o.tris), "done(tris=) with that number, and lods")->stops = by > 1.5f;
    }
    if (draws > o.draws) {
        float by = (float)draws / (float)o.draws;
        found(r, "platform", 25.f + 10.f * leastf(by, 5.f), "", SAY("%zu materials, each a draw call; a %s on %s has %zu", draws, kind, on->name, o.draws), "texture() it: one picture holds them all")->stops = by > 1.5f;
    }
    if (mb > o.mb) {
        float by = mb / o.mb;
        found(r, "platform", 25.f + 10.f * leastf(by, 5.f), "", SAY("%s MB of pictures; a %s on %s has %.0f", deci(r, mb, 10.), kind, on->name, (double)o.mb), "texture(.., size=) half as large is a quarter of it")->stops = by > 1.5f;
    }
    return d;
}

Faults fault_look(Mem *m, const BodyOf *b, const Mesh *lods, size_t n, const FaultOn *on, unsigned threads, Doc **cost_) {
    Round r = {.m = m, .b = b, .s = b->mesh, .threads = threads};
    material_linear(&r.line);
    round_of(&r);
    behind(&r);
    fights(&r);
    broken(&r);
    texels(&r);
    flat(&r);
    hidden(&r);
    buried(&r);
    sized(&r);
    sparser(&r, lods, n);
    moving(&r);
    told_apart(&r);
    mirrored(&r);
    *cost_ = cost(&r, on);
    return r.out;
}
bool fault_close(Mem *m, Star *s, const BodyOf *b, const Fault *f, size_t w, unsigned threads, SeePhoto *out, V2 *on) {
    ReviewStand st;
    const char *why;
    if (!f->at.is || !review_stand(m, s, b, (ReviewWhen){f->clip, f->time}, threads, &st, &why)) return false;
    float size = review_size(b->mesh), r = withinf(f->near * 1.5f, size * 0.06f, size * 0.45f);
    V3 at = f->at.at, corners[8];
    size_t most_ = 0;
    View v = eye_view();
    // From the side it can be seen best: the way there most of it is free.
    Bvh tree = bvh_new(m, mesh_tri3s(m, st.mesh->at, st.mesh->corners), threads);
    const V3 round_[6] = {{{0.f, 0.f, 0.f}}, {{r * 0.2f, 0.f, 0.f}}, {{-r * 0.2f, 0.f, 0.f}}, {{0.f, r * 0.2f, 0.f}}, {{0.f, 0.f, r * 0.2f}}, {{0.f, 0.f, -r * 0.2f}}};
    for (size_t i = 0; i < ABOVE; i++) {
        float t = to_radians(SIDES[i][0]), p = to_radians(SIDES[i][1]);
        V3 d = v3(sinf(t) * cosf(p), -cosf(t) * cosf(p), sinf(p));
        size_t free_ = 0;
        for (int k = 0; k < 6; k++) { Hit h; free_ += bvh_ray(&tree, add(add(at, round_[k]), mul(d, size * 3.f)), mul(d, -1.f), size * 6.f, &h) && h.t > size * 3.f - r * 0.35f; }
        size_t good = free_ * 100 + 20 + (f->sided && f->way[0] == SIDES[i][0] && f->way[1] == SIDES[i][1] ? 350 : 0) - i;
        if (good >= most_) { most_ = good; v.turn = SIDES[i][0]; v.tilt = SIDES[i][1]; }
    }
    for (int i = 0; i < 8; i++) for (int k = 0; k < 3; k++) corners[i].c[k] = at.c[k] + ((i >> k & 1) == 0 ? -r * 0.6f : r * 0.6f);
    v.flat = true;
    v.fill = 1.f;
    SeeCam cam = see_around(m, corners, 8, &v, (size_t[2]){w, w});
    *out = see_photo(m, b, st.mesh, &cam, (size_t[2]){w, w}, 2, SEE_LIGHT, threads);
    *on = see_at(&cam, at);
    return true;
}
