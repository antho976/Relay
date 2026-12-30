// See asset.h.
#include "view/asset.h"
#include "view/folder.h"
#include "view/lit.h"
#include <time.h>

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec * 1e-9; }
static double ms(double from) { return round((now() - from) * 1e3 * 100.) / 100.; }
static const char *say(Mem *m, const char *a, const char *b, const char *c, const char *d) {
    const char *all[4] = {a, b, c, d};
    Bytes t = {0};
    for (int i = 0; i < 4; i++) bytes_put(m, &t, all[i], strlen(all[i]));
    PUSH(m, t, 0);
    return (const char *)t.p;
}
const char *view_ask(const Json *req, ViewAsk *out) {
    const Json *o = json_get(req, "overlay"), *at = json_get(req, "at");
    double x;
    uint64_t n;
    *out = (ViewAsk){.said = o->kind != JSON_NULL, .show = SHOT_KINDS, .size = 768, .eye = shot_eye()};
    for (uint32_t i = 0; i < SHOT_KINDS; i++) if (json_is(o, shot_shows[i])) out->show = i;
    if (out->said && out->show == SHOT_KINDS) {
        uint32_t i = 0;
        while (i < VIEW_OVERLAYS && !json_is(o, view_overlays[i])) i++;
        if (i == VIEW_OVERLAYS) return "overlay is materials, wear, dirt or parts; of what texture() paints also textured, clay, checker, uv, maps, color, normal, orm, ao, rough, metal, height, edge or glow";
        out->overlay = (ViewOverlay)i;
    }
    for (size_t i = 0; i < req->n && req->kind == JSON_OBJECT; i++) out->sheeted |= req->pairs[i].len == 5 && !memcmp(req->pairs[i].key, "views", 5);
    if (out->sheeted) {
        uint32_t i = 0;
        while (i < VIEW_VIEWS && !json_is(json_get(req, "views"), view_views[i])) i++;
        if (i == VIEW_VIEWS) return "views is sheet, front, side, top or solid";
        out->views = (ViewOf)i;
    }
    const Json *size = json_get(req, "size");
    if (size->kind != JSON_NULL && !json_f64(size, &x)) return "size is pixels a side, a number";
    if (json_u64(size, &n) && n > 8192) return "size is pixels a side, 64 to 2048";
    if (json_u64(size, &n)) out->size = n < 64 ? 64 : n > 2048 ? 2048 : (uint32_t)n;
    if (json_f64(json_get(req, "zoom"), &x)) out->eye.zoom = (float)within(x, .1, 200.);
    if (at->kind == JSON_LIST && at->n == 3) {
        out->eye.is_at = true;
        for (uint64_t k = 0; k < 3; k++) out->eye.at.c[k] = json_f64(json_at(at, k), &x) ? (float)x : 0.f;
    }
    // A side that is turned is that side seen from there: from the front turned by 30, not the front as ever.
    const bool turned = json_f64(json_get(req, "turn"), &x), side = out->sheeted && (out->views == VIEW_FRONT || out->views == VIEW_SIDE || out->views == VIEW_TOP);
    const float base[2] = {out->views == VIEW_SIDE && side ? 90.f : 0.f, out->views == VIEW_TOP && side ? 90.f : 0.f};
    if (turned) out->eye.turn = (float)x + base[0]; else if (side) x = 0.;
    const bool tilted = json_f64(json_get(req, "tilt"), &x);
    out->turned = turned || tilted;
    if (out->turned) out->eye.tilt = tilted ? (float)x : side ? base[1] : 25.f;
    if (out->turned && side) { if (!turned) out->eye.turn = base[0]; out->views = VIEW_SOLID; }
    out->inline_ = json_get(req, "inline")->kind == JSON_TRUE;
    return NULL;
}
static Doc *number(Mem *m, float x) {
    char t[REAL_ROOM];
    size_t n = real32_text(x, t);
    Doc *d = stuff_doc_word(m, "", 0);
    Bytes b = {0};
    bytes_put(m, &b, t, n);
    d->kind = JSON_NUMBER;
    d->text = (const char *)b.p;
    d->n = n;
    return d;
}
static Doc *paned(Mem *m, const char *view, bool flat, float across, float up, const uint32_t area[4]) {
    Doc *p = stuff_doc_object(m), *a = stuff_doc_list(m);
    stuff_doc_set(m, p, "view", stuff_doc_text(m, view));
    if (flat) { stuff_doc_set(m, p, "across", number(m, across)); stuff_doc_set(m, p, "up", number(m, up)); }
    for (int k = 0; k < 4; k++) stuff_doc_add(m, a, stuff_doc_whole(m, area[k]));
    stuff_doc_set(m, p, "area", a);
    return p;
}
Doc *view_base64(Mem *m, const Bytes *b) {
    static const char T[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    Bytes o = {0};
    for (size_t i = 0; i < b->n; i += 3) {
        size_t left = b->n - i;
        uint32_t n = (uint32_t)b->p[i] << 16 | (left > 1 ? (uint32_t)AT(*b, i + 1) << 8 : 0) | (left > 2 ? AT(*b, i + 2) : 0);
        for (uint32_t k = 0; k < 4; k++) PUSH(m, o, (uint8_t)(k <= left ? T[n >> (18 - 6 * k) & 63] : '='));
    }
    return stuff_doc_word(m, (const char *)o.p, o.n);
}
/// Written, and what is said of it: up to the panes, which come after `tris` where there are any.
static Doc *told(Mem *m, const char *root, const char *name, const char *kind, const char *mark, const Bytes *png, uint32_t wide, uint32_t high, const uint64_t *tris, Doc *panes, bool *is) {
    const char *rel = say(m, ".relay-art/views/", name, ".", say(m, kind, mark ? mark : "", ".png", "")), *before, *why;
    Doc *v = stuff_doc_object(m);
    *is = folder_picture(m, root, rel, png->p, png->n, &before, &why);
    if (!*is) return folder_fail(m, why);
    if (mark && *mark) folder_few(m, root, ".relay-art/views", say(m, name, ".", kind, ""));
    stuff_doc_set(m, v, "asset", stuff_doc_text(m, name));
    stuff_doc_set(m, v, "path", stuff_doc_text(m, rel));
    if (before) stuff_doc_set(m, v, "before", stuff_doc_text(m, before));
    stuff_doc_set(m, v, "width", stuff_doc_whole(m, wide));
    stuff_doc_set(m, v, "height", stuff_doc_whole(m, high));
    stuff_doc_set(m, v, "tokens", stuff_doc_whole(m, view_tokens(wide, high)));
    if (tris) stuff_doc_set(m, v, "tris", stuff_doc_whole(m, *tris));
    stuff_doc_set(m, v, "panes", panes);
    return v;
}
static Doc *textured(Mem *m, const char *root, unsigned threads, const ViewAsk *a, const char *name, const ShotOf *f, ShotShow show, ViewOf views) {
    double t = now();
    ShotPicture p;
    const char *why;
    if (show <= SHOT_CHECKER) why = view_lit(m, f, show, (ShotViews)(a->eye.is_at && !a->sheeted ? VIEW_SOLID : views), a->size, a->eye, threads, &p);
    else if (show == SHOT_UV) why = shot_layout(m, f, a->size, threads, &p);
    else why = f->maps ? view_maps(m, f->maps, show, a->size, threads, &p) : "it has no pictures";
    if (why) return folder_fail(m, why);
    double drawn = ms(t);
    bool is;
    Bytes png = view_png(m, &(ViewSheet){.wide = p.wide, .high = p.high, .rgba = p.rgba}, threads);
    Doc *panes = stuff_doc_list(m);
    for (size_t i = 0; i < p.panes.n; i++) { const ShotPane *q = &p.panes.p[i]; stuff_doc_add(m, panes, paned(m, q->view, q->flat, q->across, q->up, q->area)); }
    Doc *v = told(m, root, name, shot_shows[show], a->mark, &png, p.wide, p.high, NULL, panes, &is);
    if (!is) return v;
    stuff_doc_set(m, v, "draw_ms", stuff_doc_real(m, drawn));
    if (a->inline_) stuff_doc_set(m, v, "png_base64", view_base64(m, &png));
    return v;
}
Doc *view_tile(Mem *m, const char *root, unsigned threads, const ViewAsk *a, const char *name, double metres, const Maps *maps) {
    const char *mats[1] = {name};
    Mesh slab = shot_slab(m, (float)metres);
    ShotOf f = {.mesh = &slab, .mats = {mats, 1, 1}, .maps = maps};
    return textured(m, root, threads, a, name, &f, a->show == SHOT_KINDS ? SHOT_TEXTURED : (ShotShow)a->show, a->sheeted ? a->views : a->turned ? VIEW_SOLID : VIEW_TOP);
}
Doc *view_model(Mem *m, const char *root, unsigned threads, const ViewAsk *a, const char *name, const ShotOf *f, uint64_t tris) {
    if (a->show != SHOT_KINDS || (!a->said && (f->maps || f->stuffs.n))) {
        ShotShow show = a->show == SHOT_KINDS ? SHOT_TEXTURED : (ShotShow)a->show;
        if (!f->maps && (!f->stuffs.n || show != SHOT_TEXTURED)) return folder_fail(m, say(m, name, " has no pictures: a.texture(mats={...}) before done() makes them", "", ""));
        return textured(m, root, threads, a, name, f, show, a->views);
    }
    double t = now();
    ViewSheet s;
    bool is;
    if (!view_picture(m, f->mesh, f->mats.p, f->mats.n, a->overlay, a->views, a->size, a->eye.turn, a->eye.tilt, threads, &s)) return folder_fail(m, say(m, name, " has no triangles that can be drawn, or more than a picture takes: 1000000 triangles, 3000000 corners", "", ""));
    double drawn = ms(t);
    t = now();
    Bytes png = view_png(m, &s, threads);
    double packed = ms(t);
    Doc *panes = stuff_doc_list(m);
    for (size_t i = 0; i < s.panes.n; i++) { const ViewPane *q = &s.panes.p[i]; stuff_doc_add(m, panes, paned(m, q->view, q->flat, q->across, q->up, q->area)); }
    Doc *v = told(m, root, name, view_overlays[a->overlay], a->mark, &png, s.wide, s.high, &tris, panes, &is);
    if (!is) return v;
    stuff_doc_set(m, v, "draw_ms", stuff_doc_real(m, drawn));
    stuff_doc_set(m, v, "encode_ms", stuff_doc_real(m, packed));
    if (a->inline_) stuff_doc_set(m, v, "png_base64", view_base64(m, &png));
    return v;
}
