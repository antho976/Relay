// Where a mesh lies in its picture, the ways its pictures are read by, and one mesh read into the pictures of another.
#include "stuff/said.h"
#include "paint/bake.h"
#include "paint/paint.h"
#include "door/door.h"
#include "base/sort.h"
#include <stdlib.h>

static const char *sized(Door *d, uint32_t *out) {
    const double x = door_real(d, "size", 1024.);
    if (!(x >= 16. && x <= 8192.)) return jot_fmt(d->m, "size is the pixels of a side of the picture, 16 to 8192, not %g", x);
    *out = (uint32_t)x;
    return NULL;
}
/// What is wrong, a line each, as `check` says it.
static void flawed(Door *d, const BakeFlaws *l) {
    for (size_t i = 0; i < l->n; i++) door_note(d, "wrong", jot_fmt(d->m, "%s: %s. Fix: %s", l->p[i].check, l->p[i].message, l->p[i].fix));
}
static const char *mm(Mem *m, double x) { return x >= 1. ? jot_fmt(m, "%.3g m", x) : x >= .01 ? jot_fmt(m, "%.3g cm", x * 100.) : jot_fmt(m, "%.2g mm", x * 1e3); }
static void told(Door *d, const UvSaid *s) {
    Mem *m = d->m;
    jot_set(m, d->say, "pieces", jot_whole(m, (int64_t)s->pieces));
    jot_set(m, d->say, "coverage", jot_real(m, round((double)s->coverage * 1e3) / 1e3));
    jot_set(m, d->say, "stretch", jot_real(m, round((double)s->worst * 100.) / 100.));
    jot_set(m, d->say, "px_per_m", jot_real(m, round((double)s->density * 10.) / 10.));
}
/// Long round things as strips where that gives the whole more pixels, and as ever where it does not: what tapers to a point is drawn out on a strip.
static Layout laid(Mem *m, const Mesh *of, Flags on, UvAsk ask, Floats dense, unsigned threads) {
    const Layout strips = uv_unwrap(m, of, on, ask, dense, threads);
    if (!strips.said.tubes) return strips;
    ask.tubes = false;
    const Layout other = uv_unwrap(m, of, on, ask, dense, threads);
    return (double)strips.said.density / sqrt(most((double)strips.said.worst, 1.)) >= (double)other.said.density / sqrt(most((double)other.said.worst, 1.)) ? strips : other;
}
/// Of a skin so rough that its shading cuts it into crumbs, which its maker can have soft: how much of the picture goes to the room beside those, and, where that is a good part of it,
/// what it is when nothing but right angles cuts. Said only when that is worth it, for crumbs by themselves are no harm: their rims are edges that are shaded hard anyway.
static bool crumbled(Door *d, const Mesh *of, const Layout *l, Flags on, UvAsk ask, Floats dense) {
    static const double TAKEN = .12, WORTH = 1.15;
    Mem own;
    mem_open(&own);
    Reals area = {0}, rim = {0};
    SIZED(&own, area, l->said.pieces); SIZED(&own, rim, l->said.pieces);
    FILL(area, 0.); FILL(rim, 0.);
    const Ids twin = uv_twins(&own, of, on, d->threads);
    const double side = (double)ask.size;
    double all = 0., room = 0.;
    for (size_t f = 0; f < l->piece.n; f++) {
        const uint32_t p = l->piece.p[f];
        if (p == NONE) continue;
        const V2 *u = SPAN(l->uv, f * 3, 3);
        const double a = fabs((double)((u[1].c[0] - u[0].c[0]) * (u[2].c[1] - u[0].c[1]) - (u[1].c[1] - u[0].c[1]) * (u[2].c[0] - u[0].c[0]))) * .5 * side * side;
        AT(area, p) += a;
        all += a;
        for (size_t k = 0; k < 3; k++) {
            const uint32_t t = AT(twin, f * 3 + k);
            if (t == NONE || AT(l->piece, t / 3) != p) AT(rim, p) += side * (double)hypotf(u[(k + 1) % 3].c[0] - u[k].c[0], u[(k + 1) % 3].c[1] - u[k].c[1]);
        }
    }
    size_t crumbs = 0;
    bool said = false;
    for (size_t i = 0; i < area.n; i++) if (area.p[i] < all * 1e-3) { crumbs++; room += rim.p[i] * (double)ask.margin * .5 + (double)ask.margin * (double)ask.margin; }
    if (crumbs >= 20 && room > side * side * TAKEN) {
        Mesh soft = *of;
        soft.layers = (Layers){0};
        for (size_t i = 0; i < of->layers.n; i++) if (strcmp(of->layers.p[i].name, "normal")) PUSH(&own, soft.layers, of->layers.p[i]);
        (void)mesh_give(&own, &soft, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = door_ways_of(&own, &soft, 90., d->threads)});
        const Layout other = laid(&own, &soft, on, ask, dense, d->threads);
        const double by = (double)other.said.density / most((double)l->said.density, 1e-30);
        if ((said = by > WORTH && other.said.pieces * 4 < area.n * 3)) door_note(d, "wrong", jot_fmt(d->m, "%zu of its %zu pieces are crumbs, cut out wherever it turns by more than 50 degrees, and the room beside them is %.0f %% of the picture. Fix: m.normals(sharp=90) before unwrap() has %zu pieces and %.2g times the pixels a metre, or m.smooth(..) before fewer()",
            crumbs, area.n, room / side / side * 100., other.said.pieces, by));
    }
    mem_close(&own);
    return said;
}
/// Of very many small pieces the room between them may be more than they are: how wide they are for it, and what less of it gives, where that is worth it.
static void crowded(Door *d, const Mesh *of, const Layout *l, Flags on, UvAsk ask, Floats dense) {
    static const float FULL = .5f;
    static const double WORTH = 1.15;
    enum { MANY = 200, LEAST = 4 };
    if (l->said.coverage > FULL || l->said.pieces < MANY || ask.margin < 2 * LEAST) return;
    Mem own;
    mem_open(&own);
    const double wide = sqrt((double)l->said.coverage / (double)l->said.pieces) * (double)ask.size;
    const uint32_t margin = ask.margin;
    // No nearer than the bake lets two pieces lie that have other pictures on them (room_told of paint/proof.c: a pixel for every 512 of the side).
    const uint32_t near = (uint32_t)(ask.size / 512);
    ask.margin = near > LEAST ? near : LEAST;
    if (ask.margin >= margin) { mem_close(&own); return; }
    const Layout other = laid(&own, of, on, ask, dense, d->threads);
    const double by = (double)other.said.density / most((double)l->said.density, 1e-30);
    if (by > WORTH) door_note(d, "wrong", jot_fmt(d->m, "only %.0f %% of the picture is on the model: it is %zu pieces, %.0f pixels wide in the mean, with %u pixels between two. Fix: unwrap(margin=%u) has %.2g times the pixels a metre, and things that are alike can share one place",
        (double)l->said.coverage * 100., l->said.pieces, wide, margin, ask.margin, by));
    mem_close(&own);
}
/// The same pieces with as many pixels, those narrower across the grain and as much longer along it: wood, brushed steel and straw change within a millimetre across and hardly in
/// a centimetre along, and square pixels fine enough for the one are wasted on the other. A piece whose grain runs every way, or out of it as at a board's end, stays as it is.
static void grained(const Mesh *of, Layout *l, const ImportArray *way, UvAsk ask, unsigned threads) {
    static const float BY = 1.7f;                   // so a pixel is 2.9 times as long as wide, which shows nowhere even on what has no grain after all
    Mem own;
    mem_open(&own);
    const size_t n = l->said.pieces;
    typedef struct { double x, y, all, laid, flat; } Runs;
    LIST(Runs, Running);
    Running r = {0};
    SIZED(&own, r, n);
    FILL(r, (Runs){0});
    LIST(V2s, Corners);
    Corners at = {0};
    SIZED(&own, at, n);
    for (size_t i = 0; i < n; i++) at.p[i] = (V2s){0};
    for (size_t f = 0; f < faces_of(of); f++) {
        if (l->piece.p[f] == NONE) continue;
        Runs *x = &AT(r, l->piece.p[f]);
        const V2 *q = &AT(l->flat, f * 3), *u = &AT(l->uv, f * 3);
        const D3 p = wide(AT(of->at, AT(of->corners, f * 3))), a = dsub(wide(AT(of->at, AT(of->corners, f * 3 + 1))), p), b = dsub(wide(AT(of->at, AT(of->corners, f * 3 + 2))), p);
        D3 w = d3(import_at(way, f, 0, 0), import_at(way, f, 0, 1), import_at(way, f, 0, 2));
        const double ax = (double)(q[1].c[0] - q[0].c[0]), ay = (double)(q[1].c[1] - q[0].c[1]), bx = (double)(q[2].c[0] - q[0].c[0]), by = (double)(q[2].c[1] - q[0].c[1]), flat = fabs(ax * by - ay * bx);
        x->flat += flat; x->all += flat;
        x->laid += fabs((double)(u[1].c[0] - u[0].c[0]) * (double)(u[2].c[1] - u[0].c[1]) - (double)(u[1].c[1] - u[0].c[1]) * (double)(u[2].c[0] - u[0].c[0]));
        const double aa = ddot(a, a), ab = ddot(a, b), bb = ddot(b, b), det = aa * bb - ab * ab, long_ = dlen(w);
        if (!(det > 1e-12 * aa * bb) || !(long_ > 0.)) continue;
        w = dmul(w, 1. / long_);
        const double wa = ddot(w, a), wb = ddot(w, b), s = (wa * bb - wb * ab) / det, t = (wb * aa - wa * ab) / det, gx = s * ax + t * bx, gy = s * ay + t * by;
        x->x += flat * (gx * gx - gy * gy); x->y += flat * 2. * gx * gy;
    }
    for (size_t f = 0; f < faces_of(of); f++) {
        if (l->piece.p[f] == NONE) continue;
        const Runs *x = &AT(r, l->piece.p[f]);
        const bool runs = hypot(x->x, x->y) > .5 * x->all;
        const float turn = runs ? (float)(.5 * atan2(x->y, x->x)) : 0.f, c = cosf(turn), s = sinf(turn), along = runs ? 1.f / BY : 1.f, across = runs ? BY : 1.f;
        for (size_t k = 0; k < 3; k++) {
            const V2 q = AT(l->flat, f * 3 + k);
            const float a = (q.c[0] * c + q.c[1] * s) * along, b = (q.c[1] * c - q.c[0] * s) * across;
            PUSH(&own, AT(at, l->piece.p[f]), ((V2){{a * c - b * s, a * s + b * c}}));
        }
    }
    Shapes shapes = {0};
    for (size_t i = 0; i < n; i++) PUSH(&own, shapes, uv_shape(&own, at.p[i], (float)sqrt(r.p[i].laid / most(r.p[i].flat, 1e-30))));
    const PackedUp put = uv_packed(&own, shapes, ask.size, ask.margin, 0.f, threads);
    Ids next = {0};
    SIZED(&own, next, n);
    FILL(next, 0);
    for (size_t f = 0; f < faces_of(of); f++) {
        const uint32_t i = l->piece.p[f];
        if (i == NONE) continue;
        const float by = put.scale * (float)sqrt(AT(r, i).laid / most(r.p[i].flat, 1e-30));
        for (size_t k = 0; k < 3; k++) AT(l->uv, f * 3 + k) = uv_place(&AT(put.puts, i), AT(at.p[i], AT(next, i)++), by);
    }
    l->said.density *= put.scale;                   // of what it was: the pieces came as large as they lay
    l->said.coverage = put.fill;
    mem_close(&own);
}
const char *door_unwrap(Door *d) {
    Mem *m = d->m;
    Mesh *of = &d->in.p[0].mesh;
    uint32_t size = 0;
    const char *why = sized(d, &size);
    if (why) return why;
    const double margin = door_real(d, "margin", most(2., (double)size / 256.));
    if (!(margin >= 0. && margin <= (double)size / 8.)) return jot_fmt(m, "margin is the pixels between two pieces, 0 to %u, not %g", size / 8, margin);
    Flags on = {0};
    Floats dense = {0};
    SIZED(m, on, faces_of(of));
    FILL(on, 1);
    const ImportArray *a = door_array(m, &d->in.p[0], "dense", faces_of(of), 1, 1, &why);
    if (why) return why;
    SIZED(m, dense, faces_of(of));
    for (size_t f = 0; f < dense.n; f++) {
        const double x = a ? import_at(a, f, 0, 0) : 1.;
        if (!(x > .01 && x < 100.)) return jot_fmt(m, "dense[%zu] is how many times finer that triangle is laid, .01 to 100, not %g", f, x);
        dense.p[f] = (float)x;
    }
    // A picture cannot go over an edge that is shaded hard: those that write() and bake() make hard are cut.
    const bool own = mesh_layer(of, "normal") != NULL;
    if (!own) (void)mesh_give(m, of, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = door_ways_of(m, of, 50., d->threads)});
    const UvAsk ask = {.size = size, .margin = (uint32_t)margin, .tubes = true};
    const ImportArray *way = door_array(m, &d->in.p[0], "along", faces_of(of), 1, 3, &why);
    if (why) return why;
    Layout l = laid(m, of, on, ask, dense, d->threads);
    if (way) grained(of, &l, way, ask, d->threads);
    door_give(d, "uv", l.uv.p, faces_of(of), 3, 2, 'f', 4);
    if (!own) door_give(d, "n", mesh_layer(of, "normal")->data.v3.p, faces_of(of), 3, 3, 'f', 4);
    door_give(d, "piece", l.piece.p, faces_of(of), 1, 1, 'u', 4);
    if (l.said.overlaps) {
        size_t twice;
        const Model model = bake_model(m, of, &l, bake_tangents(m, of, l.uv));
        const BakeFlaws w = bake_overlaid(m, &model, bake_raster(m, &l, size, 0, d->threads, &twice), size, NULL);
        flawed(d, &w);
    }
    if (!way && (own || !crumbled(d, of, &l, on, ask, dense))) crowded(d, of, &l, on, ask, dense);
    if (l.said.blunt > .02f) {
        const size_t c = (size_t)l.said.blunt_at * 3;
        const V3 q = AT(of->at, AT(of->corners, c));
        door_note(d, "wrong", jot_fmt(m, "%.0f %% of the surface get less than half of the pixels dense= asks for them, as at (%.3f, %.3f, %.3f): a piece is as fine as two fifths of it want, and what wants more lies strewn in it. Fix: dense alike over whole places", (double)l.said.blunt * 100., (double)q.c[0], (double)q.c[1], (double)q.c[2]));
    }
    told(d, &l.said);
    return NULL;
}

// ---- one read into the pictures of another
/// Whose colour and numbers a pixel has that found nothing: those of another pixel, or of a place on one of the heavy mesh's faces; neither: none.
typedef struct { uint32_t pixel, face; V3 at; } Taken;
LIST(Taken, Takens);
typedef struct {
    const Model *model; const High *high; const Ids *faces, *from; const Unders *hits; size_t side;
    const float *colour; size_t deep;               // of the points of the mesh that is read, `deep` a point; NULL for none
    const float *own; size_t many;                  // the maker's own numbers by point, `many` a point
    uint8_t *normal, *color, *mask; float *height, *p, *n, *owned; int32_t *face, *mat;
    float cage;
    const uint32_t *hmat; uint32_t faces_high; const Ids *which;
    const Taken *taken;                             // by pixel, NULL where every one found its own
} Reading;
/// `hmat`: which stuff each of the detailed model's faces is of, by the number it has in the maker's own mesh, which is `which` of it where only some of those are read; from `faces_high` on they are the light mesh's own.
static uint8_t eighth(float x) { return x >= 1.f ? 255 : x > 0.f ? (uint8_t)(x * 255.f + .5f) : 0; }
static void rows(void *of, size_t from, size_t to) {
    const Reading *w = of;
    for (size_t i = from * w->side; i < to * w->side; i++) {
        // Between the pieces stands what the nearest pixel of one has.
        const uint32_t at = AT(*w->from, i);
        if (w->mask) w->mask[i] = AT(*w->faces, i) == NONE ? 0 : 255;
        if (w->normal) { w->normal[i * 3] = w->normal[i * 3 + 1] = 128; w->normal[i * 3 + 2] = 255; }
        if (w->face) w->face[i] = -1;
        if (w->mat) w->mat[i] = -1;
        if (at == NONE) continue;
        const uint32_t face = AT(*w->faces, at);
        const float x = (float)(at % w->side) + .5f, y = (float)(at / w->side) + .5f;
        V3 out = v3(0.f, 0.f, 0.f);
        Spot s = bake_spot(w->model, face, w->side, x, y, true, &out);
        const Under *u = w->high ? &AT(*w->hits, at) : NULL;
        if (w->normal && u) {
            const V2 b = u->n;
            const float up = sqrtf(mostf(1.f - b.c[0] * b.c[0] - b.c[1] * b.c[1], .0025f));
            const V3 v = unit(v3(b.c[0], b.c[1], up));
            for (size_t k = 0; k < 3; k++) w->normal[i * 3 + k] = eighth(v.c[k] * .5f + .5f);
        }
        if (w->height && u && u->face != NONE) w->height[i] = w->cage - u->t;
        if (w->high) s = bake_moved(w->high, s, out, u);
        for (size_t k = 0; k < 3; k++) { if (w->p) w->p[i * 3 + k] = s.p.c[k]; if (w->n) w->n[i * 3 + k] = unit(s.n).c[k]; }
        const uint32_t is = !w->high ? face : u->face < w->faces_high ? u->face : NONE, its = is != NONE && w->which && w->which->n ? AT(*w->which, is) : is;
        if (w->face && is != NONE) w->face[i] = (int32_t)its;
        if (w->mat && is != NONE) w->mat[i] = (int32_t)(!w->high ? s.mat : w->hmat ? w->hmat[its] : 0);
        if (!w->color && !w->owned) continue;
        uint32_t of_ = is;
        if (of_ == NONE && w->taken) {
            const Taken *t = &w->taken[at];
            of_ = t->face; s.p = t->at;
            if (t->pixel != NONE) {
                const Under *v = &AT(*w->hits, t->pixel);
                V3 way = v3(0.f, 0.f, 0.f);
                const Spot by = bake_spot(w->model, AT(*w->faces, t->pixel), w->side, (float)(t->pixel % w->side) + .5f, (float)(t->pixel / w->side) + .5f, true, &way);
                of_ = v->face; s = bake_moved(w->high, by, way, v);
            }
        }
        if (of_ != NONE) {
            const Round r = w->high ? bake_high_points(w->high, of_, s.p) : bake_points(w->model, face, w->side, x, y);
            for (size_t k = 0; k < w->many; k++) for (size_t j = 0; j < 3; j++) w->owned[i * w->many + k] += w->own[(size_t)r.v[j] * w->many + k] * r.w[j];
            if (w->color) for (size_t k = 0; k < 3; k++) { float c = 0.f; for (size_t j = 0; j < 3; j++) c += w->colour[(size_t)r.v[j] * w->deep + k] * r.w[j]; w->color[i * 3 + k] = eighth(c); }
        }
    }
}
/// Where rays found nothing of the heavy mesh, a hair past its rim or beside a step of it, the picture goes on as it is right beside, or as the heavy mesh is nearest there: left 0, those few
/// were pale or black flecks, taken for something that comes through. Only of parts whose detail is all in the heavy mesh: beside a badge there is no more of the badge.
static const Taken *taken_of(Mem *m, const Model *model, const High *h, Ids faces, const Unders *hits, uint32_t side, uint32_t first) {
    Takens out = {0};
    Ids left = {0}, got = {0}, next = {0};
    for (size_t i = 0; i < faces.n; i++) if (faces.p[i] != NONE && AT(*hits, i).face >= first && bake_high_laid(h, model->part[faces.p[i]])) PUSH(m, left, (uint32_t)i);
    if (!left.n) return NULL;
    SIZED(m, out, faces.n);
    FILL(out, ((Taken){NONE, NONE, {{0.f, 0.f, 0.f}}}));
    // A ring at a time, each from what was there before it, so that no order of them matters.
    for (;;) {
        got.n = next.n = 0;
        for (size_t k = 0; k < left.n; k++) {
            const uint32_t i = left.p[k], piece = AT(model->layout->piece, faces.p[i]), x = i % side, y = i / side;
            const uint32_t by[4] = {x ? i - 1 : NONE, x + 1 < side ? i + 1 : NONE, y ? i - side : NONE, y + 1 < side ? i + side : NONE};
            uint32_t is = NONE;
            for (int j = 0; j < 4 && is == NONE; j++) {
                const uint32_t b = by[j];
                if (b == NONE || faces.p[b] == NONE || AT(model->layout->piece, faces.p[b]) != piece) continue;
                is = hits->p[b].face < first ? b : out.p[b].pixel;
            }
            if (is == NONE) { PUSH(m, next, i); continue; }
            PUSH(m, got, i); PUSH(m, got, is);
        }
        if (!got.n) break;
        for (size_t k = 0; k < got.n; k += 2) out.p[got.p[k]].pixel = got.p[k + 1];
        const Ids was = left;
        left = next; next = was;
    }
    Box3 box;
    if (!mesh_box(model->mesh, &box)) return out.p;
    const float reach = len(sub(box.hi, box.lo)) * .03f;
    for (size_t k = 0; k < left.n; k++) {
        const uint32_t i = left.p[k];
        const Spot s = bake_spot(model, faces.p[i], side, (float)(i % side) + .5f, (float)(i / side) + .5f, true, NULL);
        const uint32_t f = bake_near(h, s.p, face_way(model->mesh, faces.p[i]), reach, &out.p[i].at);
        if (f < first) out.p[i].face = f;
    }
    return out.p;
}
typedef struct { const Small *of; const Ids *from; size_t side; uint8_t *to; bool turned; const Taken *taken; } Shading;
static void shade_rows(void *of, size_t from, size_t to) {
    const Shading *w = of;
    for (size_t i = from * w->side; i < to * w->side; i++) {
        uint32_t at = AT(*w->from, i);
        if (at != NONE && w->taken && w->taken[at].pixel != NONE) at = w->taken[at].pixel;         // one that found nothing lies under the heavy mesh, in the dark
        const float x = at == NONE ? 0.f : small_at(w->of, ((float)(at % w->side) + .5f) / (float)w->side, ((float)(at / w->side) + .5f) / (float)w->side);
        w->to[i] = eighth(w->turned ? 1.f - x : x);
    }
}
/// The heavy mesh with the light one laid under it as what wears its pictures, so that rays are judged as in a recipe's bake (paint/bake.c, `laying`): a finger's not by the next one's.
/// The heavy one's faces and points are the first, by their own numbers; its stuffs are the light one's where they have the same name.
typedef struct { const Mesh *of; const V3s *own; const Ids *is, *slot; size_t first, points; uint32_t own_parts; bool light; Tris tris; V3s way; Ids mat, part; } Joining;
static void joined_some(void *of, size_t from, size_t to) {
    Joining *w = of;
    for (size_t f = from; f < to; f++) {
        const size_t at = w->first + f;
        for (size_t c = 0; c < 3; c++) { AT(w->tris, at).v[c] = AT(w->of->corners, f * 3 + c) + (uint32_t)w->points; AT(w->way, at * 3 + c) = AT(*w->own, f * 3 + c); }
        const uint32_t stuff = w->is ? AT(*w->is, f) : 0;
        AT(w->part, at) = w->light ? stuff : w->own_parts;
        AT(w->mat, at) = w->light ? stuff : stuff < w->slot->n ? w->slot->p[stuff] : NONE;
    }
}
typedef struct { const Mesh *of; V3s *to; } Facing;
static void facing_some(void *of, size_t from, size_t to) {
    Facing *w = of;
    for (size_t f = from; f < to; f++) { const uint32_t *v = SPAN(w->of->corners, f * 3, 3); const V3 a = AT(w->of->at, v[0]), n = unit(cross(sub(AT(w->of->at, v[1]), a), sub(AT(w->of->at, v[2]), a))); for (size_t k = 0; k < 3; k++) AT(*w->to, f * 3 + k) = n; }
}
/// `shaded`: how the heavy one is shaded is seen in what is asked. Where it is not, one of millions of triangles that says nothing of it is taken as it lies: to find out takes more room than all else here.
enum { LIES = 1000000 };
static Mesh both_of(Door *d, const Mesh *high, const Mesh *low, const DoorNames *names, const DoorNames *lows, bool shaded) {
    Mem *m = d->m, own_;             // of six million triangles each list that stays is a tenth of a gigabyte
    mem_open(&own_);
    const Mesh *const of[2] = {high, low};
    V3s at = {0};
    Ids slot = {0};             // which of the light one's stuffs each of the heavy one's is, by its name
    for (size_t i = 0; i < names->n; i++) { size_t x = 0; while (x < lows->n && strcmp(lows->p[x], names->p[i])) x++; PUSH(&own_, slot, x < lows->n ? (uint32_t)x : NONE); }
    const size_t first = faces_of(high), faces = first + faces_of(low);
    Joining w = {.slot = &slot, .own_parts = (uint32_t)lows->n};
    SIZED(&own_, at, high->at.n + low->at.n); SIZED(m, w.way, faces * 3); SIZED(&own_, w.tris, faces); SIZED(m, w.mat, faces); SIZED(m, w.part, faces);
    for (size_t k = 0; k < 2; k++) {
        const Layer *n = mesh_layer(of[k], "normal"), *is = mesh_layer(of[k], "mat");
        V3s own = n ? n->data.v3 : (V3s){0};
        if (!n && !k && !shaded && first > LIES) { SIZED(&own_, own, first * 3); share(first, 4096, d->threads, facing_some, &(Facing){high, &own}); }
        else if (!n) own = door_ways_of(&own_, of[k], door_real(d, "sharp", 60.), d->threads);
        w.of = of[k]; w.own = &own; w.is = is ? &is->data.u32 : NULL; w.first = k ? first : 0; w.points = k ? high->at.n : 0; w.light = k;
        for (size_t i = 0; i < of[k]->at.n; i++) AT(at, w.points + i) = of[k]->at.p[i];
        share(faces_of(of[k]), 4096, d->threads, joined_some, &w);
    }
    Mesh o = mesh_of_tris(m, at, w.tris);
    (void)mesh_give(m, &o, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = w.way});
    (void)mesh_give(m, &o, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = w.mat});
    (void)mesh_give(m, &o, "part", BY_FACE, &(Data){.kind = OF_U32, .u32 = w.part});
    mem_close(&own_);
    return o;
}
/// Of a heavy mesh that is the whole thing, and has the light one's stuff by its name, what is no detail of the light one: a part of another stuff that stands off it. The stock a bow lies in,
/// where it touches the bow, was drawn on the bow, and the bow said to be too small. What is another stuff's and lies close on it all over, a rivet, stays. None: NULL.
typedef struct { const Bvh *tree; const Mesh *of; const Ids *part; float near; Flags off; } Standing;
static void standing_some(void *of, size_t from, size_t to) {
    Standing *w = of;
    Near n;
    for (size_t v = from; v < to; v++) AT(w->off, v) = AT(*w->part, v) != NONE && !bvh_nearest(w->tree, w->of->at.p[v], w->near, &n);
}
static Flags strangers(Mem *m, const Mesh *high, const Mesh *low, const DoorNames *names, const DoorNames *lows, unsigned threads) {
    const Layer *is = mesh_layer(high, "mat"), *own_ = mesh_layer(low, "mat");
    Flags none = {0}, mine = {0}, known = {0}, here = {0};
    if (!is || !names->n || !lows->n) return none;
    Mem own;
    mem_open(&own);
    SIZED(&own, here, lows->n); SIZED(&own, mine, names->n); SIZED(&own, known, names->n);
    FILL(here, 0); FILL(mine, 0); FILL(known, 0);
    for (size_t f = 0; f < faces_of(low); f++) { const uint32_t k = own_ ? AT(own_->data.u32, f) : 0; if (k < here.n) here.p[k] = 1; }
    bool any = false, other = false;
    for (size_t i = 0; i < names->n; i++) for (size_t k = 0; k < lows->n; k++) if (!strcmp(names->p[i], lows->p[k])) { known.p[i] = 1; mine.p[i] |= here.p[k]; }
    for (size_t f = 0; f < faces_of(high); f++) { const uint32_t k = AT(is->data.u32, f); if (k < mine.n && mine.p[k]) any = true; else other = true; }
    Box3 box;
    // Without that stuff in it, all of it is what there is of detail. Where the light mesh has the other stuff too, rays know it by what lies nearest (paint/bake.c, `others_own`).
    if (!any || !other || !mesh_box(low, &box)) { mem_close(&own); return none; }
    Ids part = {0}, line = {0};
    SIZED(&own, part, high->at.n);
    FILL(part, NONE);
    for (size_t c = 0; c < high->corners.n; c++) { const uint32_t k = AT(is->data.u32, c / 3); if (!(k < mine.n && (mine.p[k] || known.p[k]))) { const uint32_t v = high->corners.p[c]; if (AT(part, v) == NONE) { part.p[v] = v; PUSH(&own, line, v); } } }
#define ROOT(x) ({ uint32_t x_ = (x); while (part.p[x_] != x_) { part.p[x_] = part.p[part.p[x_]]; x_ = part.p[x_]; } x_; })
#define ONE(a, b) do { const uint32_t a_ = ROOT(a), b_ = ROOT(b); if (a_ != b_) part.p[a_ > b_ ? a_ : b_] = a_ < b_ ? a_ : b_; } while (0)
    // Points at one place are one.
    Keyeds key = {0}, spare = {0};
    SIZED(&own, key, line.n);
    for (size_t i = 0; i < line.n; i++) {
        uint32_t x[3];
        memcpy(x, &high->at.p[line.p[i]], sizeof x);
        key.p[i] = (Keyed){((uint64_t)x[0] << 32 | x[1]) * 0x9e3779b97f4a7c15u ^ x[2] * 0xff51afd7ed558ccdu, line.p[i]};
    }
    sort_keyed(&own, &key, &spare, threads);
    for (size_t i = 1; i < key.n; i++) if (!memcmp(&high->at.p[key.p[i].v], &high->at.p[key.p[i - 1].v], sizeof(V3))) ONE(key.p[i].v, key.p[i - 1].v);
    for (size_t f = 0; f < faces_of(high); f++) { const uint32_t *v = SPAN(high->corners, f * 3, 3); if (part.p[v[0]] != NONE && part.p[v[1]] != NONE && part.p[v[2]] != NONE) { ONE(v[0], v[1]); ONE(v[0], v[2]); } }
    const Bvh tree = bvh_new(&own, mesh_tri3s(&own, low->at, low->corners), threads);
    Standing w = {.tree = &tree, .of = high, .part = &part, .near = len(sub(box.hi, box.lo)) * .02f};
    SIZED(&own, w.off, high->at.n);
    share(high->at.n, 2048, threads, standing_some, &w);
    Ids all = {0}, off = {0};
    SIZED(&own, all, high->at.n); SIZED(&own, off, high->at.n);
    FILL(all, 0); FILL(off, 0);
    for (size_t i = 0; i < line.n; i++) { const uint32_t r = ROOT(line.p[i]); all.p[r]++; off.p[r] += w.off.p[line.p[i]]; }
    Flags out = {0};
    SIZED(m, out, faces_of(high));
    bool some = false;
    for (size_t f = 0; f < out.n; f++) {
        const uint32_t k = AT(is->data.u32, f), v = high->corners.p[f * 3];
        out.p[f] = 0;
        if ((k < mine.n && (mine.p[k] || known.p[k])) || part.p[v] == NONE) continue;
        const uint32_t r = ROOT(v);
        some |= out.p[f] = off.p[r] * 10u > all.p[r];
    }
#undef ONE
#undef ROOT
    mem_close(&own);
    return some ? out : none;
}
/// Those of its faces that are not `off`, and all after the first `off.n`; `which`: of each the number it had.
static Mesh without(Mem *m, const Mesh *of, Flags off, Ids *which) {
    Tris tris = {0};
    V3s way = {0};
    Ids mat = {0}, part = {0};
    const V3s n = mesh_layer(of, "normal")->data.v3;
    const Ids mats = mesh_layer(of, "mat")->data.u32, parts = mesh_layer(of, "part")->data.u32;
    for (size_t f = 0; f < faces_of(of); f++) if (f >= off.n || !off.p[f]) PUSH(m, *which, (uint32_t)f);
    SIZED(m, tris, which->n); SIZED(m, way, which->n * 3); SIZED(m, mat, which->n); SIZED(m, part, which->n);
    for (size_t i = 0; i < which->n; i++) {
        const size_t f = which->p[i];
        for (size_t c = 0; c < 3; c++) { tris.p[i].v[c] = AT(of->corners, f * 3 + c); way.p[i * 3 + c] = AT(n, f * 3 + c); }
        mat.p[i] = AT(mats, f); part.p[i] = AT(parts, f);
    }
    Mesh o = mesh_of_tris(m, of->at, tris);
    (void)mesh_give(m, &o, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = way});
    (void)mesh_give(m, &o, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = mat});
    (void)mesh_give(m, &o, "part", BY_FACE, &(Data){.kind = OF_U32, .u32 = part});
    return o;
}
/// What is wrong with a bake, for its maker: of the parts that lie under the heavy mesh what paint/proof.c finds, and which do not.
/// `drawn`: some picture of it has high's detail; of shade alone it is no matter how far off or aside that lies.
static void proved(Door *d, const Model *model, High *h, Ids faces, uint32_t side, const Mesh *high, const Mesh *low, const DoorNames *lows, bool drawn, bool filled) {
    Mem *m = d->m;
    size_t laid = 0;
    const char *bare = "";
    float most_ = 0.f;
    for (uint32_t k = 0; k < lows->n; k++) {
        bool any = false;
        for (size_t f = 0; f < faces_of(low) && !any; f++) any = model->part[f] == k;
        if (!any) continue;
        laid += bake_high_laid(h, k);
        most_ = mostf(most_, bake_high_share(h, k));
        if (!bake_high_laid(h, k)) bare = jot_fmt(m, "%s%s%s (%.0f %%)", bare, *bare ? ", " : "", lows->p[k], floor((double)bake_high_share(h, k) * 100.));
    }
    Box3 a, b;
    if (!mesh_box(high, &a) || !mesh_box(low, &b)) return;
    const V3 is = sub(a.hi, a.lo), own = sub(b.hi, b.lo);
    if (!laid && (most_ < .02f || (most_ < .25f && (len(is) > 5.f * len(own))))) {
        flawed(d, &(BakeFlaws){.p = (BakeFlaw[]){{"bake_apart", jot_fmt(m, "high does not lie on it, so rays find next to nothing: it is %.3g x %.3g x %.3g m, this one %.3g x %.3g x %.3g m, their middles %s apart", (double)is.c[0], (double)is.c[1], (double)is.c[2],
            (double)own.c[0], (double)own.c[1], (double)own.c[2], mm(m, (double)len(sub(mul(add(a.lo, a.hi), .5f), mul(add(b.lo, b.hi), .5f))))),
            len(is) > 5.f * len(own) ? jot_fmt(m, "one size, in metres: high is %.3g times as large", (double)(len(is) / len(own))) : "both in one place"}}, .n = 1});
        return;
    }
    if (!drawn) return;
    if (*bare) flawed(d, &(BakeFlaws){.p = (BakeFlaw[]){{"bake_bare", jot_fmt(m, "high lies over too little of it%s to be all of its detail: %s. The rest of that stays flat", bake_high_by_place(h) ? "" : " within your cage=", bare), bake_high_by_place(h) ? "right for a badge or rivets; else high.join(..) with what is missing" : "right for a badge or rivets; else no cage=, or a larger one; or high.join(..) with what is missing"}}, .n = 1});
    const BakeProof p = {.model = model, .high = h, .faces = faces, .side = side, .names = lows->p, .n = lows->n, .kept = true, .parts = lows->p, .door = true, .filled = filled};
    const BakeFlaws l = bake_proved(m, &p, d->threads);
    flawed(d, &l);
}
/// Whether anything stands out in it: as good as nothing does, or all of it alike, as the whole of a thing that is thinner than its rays go.
typedef enum { SHOWS, DARK_ALL, BRIGHT_ALL } Shown;
/// Only what lies on the model counts, `faces` in a picture `side` wide: round a sharp edge flat ground is as black as what is beside it.
static Shown shown(const Small *s, Ids faces, uint32_t side) {
    size_t lit = 0, on = 0, any = 0;
    for (size_t y = 0; y < s->side; y++) for (size_t x = 0; x < s->side; x++) {
        const float v = AT(s->v, y * s->side + x);
        any += v > .125f;
        if (AT(faces, (y * 2 + 1) * side / (s->side * 2) * side + (x * 2 + 1) * side / (s->side * 2)) == NONE) continue;
        on++;
        lit += v > .125f;
    }
    return any * 2000 < s->v.n ? DARK_ALL : on && lit * 10 > on * 9 ? BRIGHT_ALL : SHOWS;
}
/// A field that shows nothing for how far its rays go: finer than the pixels, shorter than anything there turns, or longer than all of it is thick. `had`: what it came out as.
static void reached(Door *d, const Model *model, High *h, const Field *f, const char *is, const Small *had, Ids faces, uint32_t side, double density) {
    Mem *m = d->m;
    // Under a pixel wide it fades: against one drawn four times as large it has the same place and strength down to that (door/tried.py).
    const double least_ = most(1., density) > 1. ? 1. / density : 0.;
    if (f->a < least_) {
        // How large a picture would draw it.
        uint32_t draws = side;
        for (double a = least_; a > f->a && draws < 65536; draws *= 2) a *= .5;
        jot_set(m, d->say, "draws", jot_whole(m, draws));
        flawed(d, &(BakeFlaws){.p = (BakeFlaw[]){{"bake_thin", jot_fmt(m, "%s=%.2g is %.1g of a pixel wide, too fine to draw", is, f->a, f->a / least_), jot_fmt(m, "%s=%.2g or more, or a larger size", is, ceil(least_ * 1e4) / 1e4)}}, .n = 1});
        return;
    }
    const Shown got_ = f->is == F_EDGE ? shown(had, faces, side) : SHOWS;
    if (got_ == SHOWS) return;
    Box3 box;
    if (!mesh_box(model->mesh, &box)) return;
    const double size = (double)len(sub(box.hi, box.lo));
    Fields other = {0};
    const double by = got_ == DARK_ALL ? 2. : .5;
    // Ten times as wide is no edge any more but the thing's own shape.
    for (double a = f->a * by; a < size * .2 && a >= least_ && other.n < (got_ == DARK_ALL ? 3 : 6); a *= by) { Field x = field_num(a); x.is = F_EDGE; PUSH(m, other, x); }
    size_t at = 0;
    if (other.n) {
        const Probes got = bake_probes(m, model, h, other, got_ == DARK_ALL ? 256 : side > 1024 ? 1024 : side, d->threads);
        while (at < got.n && shown(&AT(got, at).small, faces, side) != SHOWS) at++;
    }
    const char *const why = got_ == DARK_ALL ? jot_fmt(m, "%s=%.2g is empty: nothing of it turns within %s", is, f->a, mm(m, f->a)) : jot_fmt(m, "%s=%.2g is bright all over: all of it is as thin as %s", is, f->a, mm(m, f->a));
    flawed(d, &(BakeFlaws){.p = (BakeFlaw[]){{"bake_empty", why, at < other.n ? jot_fmt(m, "%s=%.2g finds its edges", is, AT(other, at).a) : "it is round or flat all over: leave it out"}}, .n = 1});
}
#define ROOM(T, n) ({ size_t cap_ = 0; (T *)mem_grow(m, NULL, &cap_, (n), sizeof(T)); })
/// Places a hair outside the picture, as a computed 1.0003 is, go onto its rim; where one lies truly outside, which stuff it is of, how far out and how many.
static const char *tucked(Door *d, Mesh *low, uint32_t side) {
    Mem *m = d->m;
    Layer *l = mesh_layer(low, "uv");
    if (!l || l->by != BY_CORNER || l->data.kind != OF_V2) return NULL;
    const float hair = 2.f / (float)side;
    size_t out = 0, worst = 0;
    float most_ = 0.f;
    for (size_t f = 0; f < faces_of(low); f++) {
        float far = 0.f;
        for (uint32_t c = AT(low->from, f); c < AT(low->from, f + 1); c++) for (int k = 0; k < 2; k++) {
            float *x = &AT(l->data.v2, c).c[k];
            if (!isfinite(*x)) return jot_fmt(m, "its uv has no number at triangle %zu", f);
            const float by = *x < 0.f ? -*x : *x - 1.f;
            if (by > far) far = by;
            if (by > 0.f && by <= hair) *x = *x < 0.f ? 0.f : 1.f;
        }
        if (far <= hair) continue;
        out++;
        if (far > most_) { most_ = far; worst = f; }
    }
    if (!out) return NULL;
    const Layer *mat = mesh_layer(low, "mat");
    const DoorNames names = door_names(d, "lows");
    const size_t is = mat && mat->data.kind == OF_U32 ? AT(mat->data.u32, worst) : 0;
    const V3 at = AT(low->at, AT(low->corners, AT(low->from, worst)));
    return jot_fmt(m, "its uv goes outside the picture, 0 to 1, at %zu of its %zu triangles, by up to %.3g: worst at triangle %zu%s%s, (%.3g, %.3g, %.3g). Fix: scale those into 0 to 1; what is a tile has no picture of its own to bake", out, faces_of(low), (double)most_, worst,
        is < names.n ? " of " : "", is < names.n ? names.p[is] : "", (double)at.c[0], (double)at.c[1], (double)at.c[2]);
}
const char *door_bake(Door *d) {
    Mem *m = d->m;
    static const struct { const char *is; FieldIs field; } RAYS[] = {{"ao", F_AO}, {"edge", F_EDGE}, {"cavity", F_CAVITY}, {"thin", F_THIN}, {"proud", F_PROUD}};
    static const char *const PLAIN[] = {"normal", "color", "height", "p", "n", "face", "mat", "mask"};
    enum { W_NORMAL, W_COLOR, W_HEIGHT, W_P, W_N, W_FACE, W_MAT, W_MASK, W_MANY };
    Mesh *low = &d->in.p[0].mesh;
    const Mesh *high = d->in.n > 1 ? &d->in.p[1].mesh : NULL, *read_ = high ? high : low;
    uint32_t side = 0;
    const char *why = sized(d, &side);
    if (why) return why;
    if (!mesh_layer(low, "uv")) return "the mesh that gets the pictures has no uv: unwrap it first";
    bool want[W_MANY] = {0};
    Fields rays = {0};
    DoorNames shades = {0}, asked = {0};
    Flags own = {0};               // whether how far they go was the maker's own word
    const DoorNames all = door_names(d, "want");
    for (size_t i = 0; i < all.n; i++) {
        size_t k = 0;
        while (k < W_MANY && strcmp(PLAIN[k], all.p[i])) k++;
        if (k < W_MANY) { want[k] = true; continue; }
        // A field of rays may say how far they go: edge=.004.
        const char *cut = strchr(all.p[i], '=');
        const size_t n = cut ? (size_t)(cut - all.p[i]) : strlen(all.p[i]);
        for (k = 0; k < sizeof RAYS / sizeof *RAYS; k++) if (strlen(RAYS[k].is) == n && !memcmp(RAYS[k].is, all.p[i], n)) break;
        if (k == sizeof RAYS / sizeof *RAYS) return jot_fmt(m, "bake() has no picture %s: normal, color, height, p, n, face, mat, mask, and ao, edge, cavity, thin, proud, each of these also with how far in metres, \"edge=.004\"", jot_quoted(m, jot_t(all.p[i])));
        Box3 box = {0};
        (void)mesh_box(read_, &box);
        const double size = (double)len(sub(box.hi, box.lo)), usual = RAYS[k].field == F_AO ? most(least(.1, size * .25), size * .05) : size * .01, far = cut ? strtod(cut + 1, NULL) : usual;
        if (!(far > 0. && far < 1e3)) return jot_fmt(m, "%s: how far its rays go is metres, over 0", all.p[i]);
        Field f = field_num(far);
        f.is = RAYS[k].field;
        PUSH(m, rays, f);
        PUSH(m, shades, RAYS[k].is);
        PUSH(m, asked, all.p[i]);
        PUSH(m, own, cut != NULL);
    }
    // Looked at before there are trees of the high one, which end with `bake_high_bare` below and nowhere else.
    const ImportArray *c = want[W_COLOR] ? door_array(m, &d->in.p[d->in.n - 1], "c", read_->at.n, 1, 3, &why) : NULL;
    if (want[W_COLOR] && !c) return why ? why : "color is read from the colours of its points, c, and the mesh has none";
    const ImportArray *own_ = NULL;
    const DoorIn *read_in = &d->in.p[d->in.n - 1];
    for (size_t i = 0; i < read_in->all.n; i++) if (!strcmp(read_in->all.p[i].name, "by")) own_ = &read_in->all.p[i];
    if (own_ && (own_->rows != read_->at.n || own_->deep != 1 || !own_->each || own_->each > 64)) return jot_fmt(m, "by is (%zu, %zu, %zu), and it is (%zu, 1 to 64), numbers by point", own_->rows, own_->deep, own_->each, read_->at.n);
    Flags on = {0};
    Wrong w = {{0}};
    Layout l;
    SIZED(m, on, faces_of(low));
    FILL(on, 1);
    if ((why = tucked(d, low, side))) return why;
    if (!uv_kept(m, low, on, side, d->threads, &l, &w)) return jot_fmt(m, "its uv cannot be used: %s", w.why);
    const size_t margin = (size_t)within(door_real(d, "margin", most(2., (double)side / 128.)), 0., (double)side), px = (size_t)side * side;
    Ids faces = bake_raster(m, &l, side, 2, d->threads, &l.said.overlaps);
    const Ids from = paint_spread(m, faces, side, margin, d->threads);
    if (!mesh_layer(low, "normal")) (void)mesh_give(m, low, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = door_ways_of(m, low, 50., d->threads)});
    const DoorNames mats = door_names(d, "mats");
    DoorNames lows = door_names(d, "lows");
    if (!lows.n) PUSH(m, lows, "it");
    {
        // A part of it is what has one stuff.
        const Layer *stuff = mesh_layer(low, "mat");
        Ids part = {0};
        SIZED(m, part, faces_of(low));
        for (size_t f = 0; f < part.n; f++) if ((part.p[f] = stuff ? AT(stuff->data.u32, f) : 0) >= lows.n) return jot_fmt(m, "triangle %zu is of stuff %u, and there are %zu names", f, part.p[f], lows.n);
        (void)mesh_give(m, low, "part", BY_FACE, &(Data){.kind = OF_U32, .u32 = part});
    }
    const Model model = bake_model(m, low, &l, bake_tangents(m, low, l.uv));
    Unders hits = {0};
    High *h = NULL;
    Mesh both, some;
    Ids which = {0};
    size_t first = high ? faces_of(high) : 0;        // from here on they are the light mesh's own
    if (high) {
        const double cage = door_real(d, "cage", 0.);
        both = both_of(d, high, low, &mats, &lows, want[W_NORMAL] || want[W_N]);
        const Flags off = strangers(m, high, low, &mats, &lows, d->threads);
        if (off.n) { some = without(m, &both, off, &which); first = which.n - faces_of(low); }
        h = bake_high(m, off.n ? &some : &both, (uint32_t)lows.n, low, (float)cage, d->threads);
        if (off.n) bake_high_round(h, &both);
        float missed = 0.f;
        hits = bake_under(m, &model, h, faces, side, want[W_NORMAL], d->threads, &missed);
        // Where the light mesh stood in for itself nothing was found either.
        size_t own = 0, all_ = 0;
        for (size_t i = 0; i < px; i++) if (faces.p[i] != NONE) { all_++; own += hits.p[i].face != NONE && hits.p[i].face >= first; }
        jot_set(m, d->say, "missed", jot_real(m, round(((double)missed + (double)own / (double)(all_ ? all_ : 1)) * 1e4) / 1e4));
        // As far out as anything was found that is in the pictures: a cage= of that finds it again.
        float out = 0.f;
        for (size_t i = 0; i < px; i++) if (faces.p[i] != NONE && hits.p[i].face < first) out = mostf(out, bake_cage(h) - hits.p[i].t);
        jot_set(m, d->say, "cage", jot_real(m, ceil((double)(cage > 0. ? (float)cage : out) * 1e5) / 1e5));
        proved(d, &model, h, faces, side, high, low, &lows, want[W_NORMAL] || want[W_COLOR] || want[W_HEIGHT] || want[W_P] || want[W_N] || own_, own_ || want[W_COLOR]);
    }
    if (l.said.overlaps) { const BakeFlaws twice = bake_overlaid(m, &model, faces, side, lows.p); flawed(d, &twice); }
    told(d, &l.said);
    const Layer *stuffs = high ? mesh_layer(high, "mat") : NULL;
    Reading r = {.hmat = stuffs ? stuffs->data.u32.p : NULL, .faces_high = (uint32_t)first, .which = &which, .model = &model, .high = h, .faces = &faces, .from = &from, .hits = &hits, .side = side, .cage = h ? bake_cage(h) : 0.f};
    if (want[W_COLOR]) {
        float *to = ROOM(float, read_->at.n * 3);
        const float by = c->kind == 'f' ? 1.f : 1.f / 255.f;
        for (size_t i = 0; i < c->rows; i++) for (size_t k = 0; k < 3; k++) to[i * 3 + k] = (float)import_at(c, i, 0, k) * by;
        r.colour = to; r.deep = 3;
        door_give(d, "color", r.color = ROOM(uint8_t, px * 3), side, side, 3, 'u', 1);
    }
    if (own_) {
        float *to = ROOM(float, read_->at.n * own_->each);
        for (size_t i = 0; i < own_->rows; i++) for (size_t k = 0; k < own_->each; k++) {
            const float x = (float)import_at(own_, i, 0, k);
            if (!(fabsf(x) < 1e30f)) { if (h) bake_high_bare(h); return jot_fmt(m, "by[%zu, %zu] is no number", i, k); }
            to[i * own_->each + k] = x;
        }
        r.own = to; r.many = own_->each;
        door_give(d, "by", r.owned = ROOM(float, px * own_->each), side, side, own_->each, 'f', 4);
    }
    if (want[W_NORMAL]) door_give(d, "normal", r.normal = ROOM(uint8_t, px * 3), side, side, 3, 'u', 1);
    if (want[W_HEIGHT]) door_give(d, "height", r.height = ROOM(float, px), side, side, 1, 'f', 4);
    if (want[W_P]) door_give(d, "p", r.p = ROOM(float, px * 3), side, side, 3, 'f', 4);
    if (want[W_N]) door_give(d, "n", r.n = ROOM(float, px * 3), side, side, 3, 'f', 4);
    if (want[W_FACE]) door_give(d, "face", r.face = ROOM(int32_t, px), side, side, 1, 'i', 4);
    if (want[W_MAT]) door_give(d, "mat", r.mat = ROOM(int32_t, px), side, side, 1, 'i', 4);
    if (want[W_MASK]) door_give(d, "mask", r.mask = ROOM(uint8_t, px), side, side, 1, 'u', 1);
    if (h && (own_ || want[W_COLOR] || rays.n)) r.taken = taken_of(m, &model, h, faces, &hits, side, r.faces_high);
    share(side, 8, d->threads, rows, &r);
    BakePictures shaded = {0};
    if (rays.n) {
        const Probes got = bake_probes_last(m, &model, h, rays, side > 512 ? side / 2 : side, d->threads);
        // One for each that was asked, in their order: two may be of one kind.
        for (size_t i = 0; i < got.n; i++) {
            const size_t k = i;
            Shading s = {.of = &got.p[i].small, .from = &from, .side = side, .to = ROOM(uint8_t, px), .taken = r.taken};
            share(side, 8, d->threads, shade_rows, &s);
            door_give(d, asked.p[k], s.to, side, side, 1, 'u', 1);
            PUSH(m, shaded, ((BakePicture){shades.p[k], s.to, 1}));
            if (rays.p[k].is == F_EDGE || (own.p[k] && rays.p[k].is != F_AO)) reached(d, &model, h, &rays.p[k], shades.p[k], &got.p[i].small, faces, side, (double)l.said.density);
        }
    }
    if (h) {
        BakePictures these = {0};
        if (r.normal) PUSH(m, these, ((BakePicture){"normal", r.normal, 3}));
        if (r.color) PUSH(m, these, ((BakePicture){"color", r.color, 3}));
        for (size_t k = 0; k < shaded.n; k++) PUSH(m, these, shaded.p[k]);
        const BakeProof p = {.model = &model, .high = h, .faces = faces, .side = side, .kept = true, .door = true};
        const BakeFlaws near = bake_crowded(m, &p, these, d->threads);
        flawed(d, &near);
        bake_high_bare(h);
    }
    return NULL;
}
