// Where a mesh lies in its picture, the ways its pictures are read by, and one mesh read into the pictures of another.
#include "stuff/said.h"
#include "paint/bake.h"
#include "paint/paint.h"
#include "door/door.h"
#include <stdlib.h>

static const char *sized(Door *d, uint32_t *out) {
    const double x = door_real(d, "size", 1024.);
    if (!(x >= 16. && x <= 8192.)) return jot_fmt(d->m, "size is the pixels of a side of the picture, 16 to 8192, not %g", x);
    *out = (uint32_t)x;
    return NULL;
}
static void told(Door *d, const UvSaid *s) {
    Mem *m = d->m;
    jot_set(m, d->say, "pieces", jot_whole(m, (int64_t)s->pieces));
    jot_set(m, d->say, "coverage", jot_real(m, round((double)s->coverage * 1e3) / 1e3));
    jot_set(m, d->say, "stretch", jot_real(m, round((double)s->worst * 100.) / 100.));
    jot_set(m, d->say, "px_per_m", jot_real(m, round((double)s->density * 10.) / 10.));
    if (s->overlaps) jot_set(m, d->say, "overlaps", jot_whole(m, (int64_t)s->overlaps));
}
const char *door_unwrap(Door *d) {
    Mem *m = d->m;
    const Mesh *of = &d->in.p[0].mesh;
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
    const Layout l = uv_unwrap(m, of, on, (UvAsk){.size = size, .margin = (uint32_t)margin}, dense, d->threads);
    door_give(d, "uv", l.uv.p, faces_of(of), 3, 2, 'f', 4);
    door_give(d, "piece", l.piece.p, faces_of(of), 1, 1, 'u', 4);
    told(d, &l.said);
    return NULL;
}

// ---- one read into the pictures of another
typedef struct {
    const Model *model; const High *high; const Ids *faces, *from; const Unders *hits; size_t side;
    const float *colour; size_t deep;               // of the points of the mesh that is read, `deep` a point; NULL for none
    uint8_t *normal, *color, *mask; float *height, *p, *n; int32_t *face, *mat;
    float cage;
} Reading;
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
        const uint32_t is = w->high ? u->face : face;
        if (w->face && is != NONE) w->face[i] = (int32_t)is;
        if (w->mat && is != NONE) w->mat[i] = (int32_t)s.mat;
        if (w->color && is != NONE) {
            const Round r = w->high ? bake_high_points(w->high, is, s.p) : bake_points(w->model, face, w->side, x, y);
            for (size_t k = 0; k < 3; k++) { float c = 0.f; for (size_t j = 0; j < 3; j++) c += w->colour[(size_t)r.v[j] * w->deep + k] * r.w[j]; w->color[i * 3 + k] = eighth(c); }
        }
    }
}
typedef struct { const Small *of; const Ids *from; size_t side; uint8_t *to; bool turned; } Shading;
static void shade_rows(void *of, size_t from, size_t to) {
    const Shading *w = of;
    for (size_t i = from * w->side; i < to * w->side; i++) {
        const uint32_t at = AT(*w->from, i);
        const float x = at == NONE ? 0.f : small_at(w->of, ((float)(at % w->side) + .5f) / (float)w->side, ((float)(at / w->side) + .5f) / (float)w->side);
        w->to[i] = eighth(w->turned ? 1.f - x : x);
    }
}
#define ROOM(T, n) ({ size_t cap_ = 0; (T *)mem_grow(m, NULL, &cap_, (n), sizeof(T)); })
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
    DoorNames shades = {0};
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
        const double size = (double)len(sub(box.hi, box.lo)), usual = RAYS[k].field == F_AO ? least(.1, size * .25) : size * .01, far = cut ? strtod(cut + 1, NULL) : usual;
        if (!(far > 0. && far < 1e3)) return jot_fmt(m, "%s: how far its rays go is metres, over 0", all.p[i]);
        Field f = field_num(far);
        f.is = RAYS[k].field;
        PUSH(m, rays, f);
        PUSH(m, shades, RAYS[k].is);
    }
    // Looked at before there are trees of the high one, which end with `bake_high_bare` below and nowhere else.
    const ImportArray *c = want[W_COLOR] ? door_array(m, &d->in.p[d->in.n - 1], "c", read_->at.n, 1, 3, &why) : NULL;
    if (want[W_COLOR] && !c) return why ? why : "color is read from the colours of its points, c, and the mesh has none";
    Flags on = {0};
    Wrong w = {{0}};
    Layout l;
    SIZED(m, on, faces_of(low));
    FILL(on, 1);
    if (!uv_kept(m, low, on, side, d->threads, &l, &w)) return jot_fmt(m, "its uv cannot be used: %s", w.why);
    const size_t margin = (size_t)within(door_real(d, "margin", most(2., (double)side / 128.)), 0., (double)side), px = (size_t)side * side;
    Ids faces = bake_raster(m, &l, side, 2, d->threads, &l.said.overlaps);
    const Ids from = paint_spread(m, faces, side, margin, d->threads);
    if (!mesh_layer(low, "normal")) (void)mesh_give(m, low, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = door_ways_of(m, low, 50., d->threads)});
    const Model model = bake_model(m, low, &l, bake_tangents(m, low, l.uv));
    Unders hits = {0};
    High *h = NULL;
    if (high) {
        const double cage = door_real(d, "cage", 0.);
        h = bake_high(m, high, 0, low, (float)cage, d->threads);
        if (!mesh_layer(high, "normal")) bake_high_ways(h, (HighWays){.corner = door_ways_of(m, high, door_real(d, "sharp", 60.), d->threads)});
        float missed = 0.f;
        hits = bake_under(m, &model, h, faces, side, d->threads, &missed);
        jot_set(m, d->say, "missed", jot_real(m, round((double)missed * 1e4) / 1e4));
        jot_set(m, d->say, "cage", jot_real(m, round((double)bake_cage(h) * 1e5) / 1e5));
    }
    told(d, &l.said);
    Reading r = {.model = &model, .high = h, .faces = &faces, .from = &from, .hits = &hits, .side = side, .cage = h ? bake_cage(h) : 0.f};
    if (want[W_COLOR]) {
        float *to = ROOM(float, read_->at.n * 3);
        const float by = c->kind == 'f' ? 1.f : 1.f / 255.f;
        for (size_t i = 0; i < c->rows; i++) for (size_t k = 0; k < 3; k++) to[i * 3 + k] = (float)import_at(c, i, 0, k) * by;
        r.colour = to; r.deep = 3;
        door_give(d, "color", r.color = ROOM(uint8_t, px * 3), side, side, 3, 'u', 1);
    }
    if (want[W_NORMAL]) door_give(d, "normal", r.normal = ROOM(uint8_t, px * 3), side, side, 3, 'u', 1);
    if (want[W_HEIGHT]) door_give(d, "height", r.height = ROOM(float, px), side, side, 1, 'f', 4);
    if (want[W_P]) door_give(d, "p", r.p = ROOM(float, px * 3), side, side, 3, 'f', 4);
    if (want[W_N]) door_give(d, "n", r.n = ROOM(float, px * 3), side, side, 3, 'f', 4);
    if (want[W_FACE]) door_give(d, "face", r.face = ROOM(int32_t, px), side, side, 1, 'i', 4);
    if (want[W_MAT]) door_give(d, "mat", r.mat = ROOM(int32_t, px), side, side, 1, 'i', 4);
    if (want[W_MASK]) door_give(d, "mask", r.mask = ROOM(uint8_t, px), side, side, 1, 'u', 1);
    share(side, 8, d->threads, rows, &r);
    if (rays.n) {
        const Probes got = bake_probes_last(m, &model, h, rays, side > 512 ? side / 2 : side, d->threads);
        for (size_t i = 0; i < got.n; i++) for (size_t k = 0; k < rays.n; k++) {
            if (got.p[i].f.is != rays.p[k].is) continue;
            Shading s = {.of = &got.p[i].small, .from = &from, .side = side, .to = ROOM(uint8_t, px)};
            share(side, 8, d->threads, shade_rows, &s);
            door_give(d, shades.p[k], s.to, side, side, 1, 'u', 1);
        }
    }
    if (h) bake_high_bare(h);
    return NULL;
}
