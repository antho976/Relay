// `solid.pictures()`: a first rough shape from one to six pictures of a thing (c/hull makes it), and `.over()`, which lays one of them over it for clay to be drawn on in its pixels.
#include "call/figure.h"
#include "hull/hewn.h"

static const char *const SAID[] = {"path", "turn", "tilt", "lens", "box", "polygon"};
static const char *const LIKE = "{\"front\": \"refs/front.png\", \"right\": \"refs/side.png\"}, a list of {\"path\": .., \"turn\": 30}, or of \"photo:1\" (cameras match found)";
/// A name for it: the file's, without its folder and end; its whole path if that one is taken.
static const char *stem(Star *s, const HewnPics *all, const char *path) {
    const char *slash = strrchr(path, '/'), *name = slash ? slash + 1 : path, *dot_ = strrchr(name, '.');
    const char *o = call_say(s, "%.*s", (int)(dot_ && dot_ != name ? (size_t)(dot_ - name) : strlen(name)), name);
    for (size_t i = 0; i < all->n; i++) if (!strcmp(all->p[i].name, o)) return path;
    return o;
}
/// One picture: what was written for it, and the side it is under, if it is under one.
static void picture(Star *s, Val v, const char *side, HewnPics *all) {
    HewnPic o = {0};
    Json says = {.kind = JSON_OBJECT};
    Text path = said(v);
    if (v.kind == V_DICT) {
        says = call_json(s, v);
        if (BAD) return;
        for (size_t i = 0; i < says.n; i++) {
            const Text k = {says.pairs[i].key, says.pairs[i].len};
            bool is = false;
            for (size_t c = 0; c < COUNT(SAID); c++) is |= recipe_is(k, SAID[c]);
            if (!is) { star_fail(s, "solid.pictures(): a picture has no %q; it takes %t", k, call_listed(s, SAID, COUNT(SAID))); return; }
        }
        const Json *p = json_get(&says, "path");
        path = p->kind == JSON_TEXT ? (Text){p->text, p->n} : (Text){0};
        if (!path.n) { star_fail(s, "solid.pictures(): `%v` has no \"path\"", v); return; }
        if (side && json_get(&says, "turn")->kind != JSON_NULL) { star_fail(s, "solid.pictures(): the picture under %q has a turn of its own; put it in a list: [{\"path\": .., \"turn\": ..}]", recipe_words(side)); return; }
    } else if (!is_text(v)) { star_fail(s, "solid.pictures() takes %s, not `%v`", LIKE, v); return; }
    if (path.n > 6 && !memcmp(path.p, "photo:", 6)) {
        // One whose camera match found by its points.
        const Json *j = call_photo(s, (Text){path.p + 6, path.n - 6});
        RClay c = {0};
        if (!j) return;
        if (side) { star_fail(s, "solid.pictures(): %q has its own camera: give it in a list, without a side", path); return; }
        call_photo_eye(s, j, &c);
        const Json *file = json_get(j, "photo"), *named = json_get(j, "points");
        bool any = false;
        for (size_t i = 0; named->kind == JSON_OBJECT && i < named->n; i++) {
            const Json *at = &named->pairs[i].is;
            D3 p = {0};
            bool is = at->kind == JSON_LIST && at->n == 3;
            for (size_t k = 0; k < 3 && is; k++) is = json_f64(json_at(at, k), &p.c[k]) && fabs(p.c[k]) < 1e4;
            if (!is) continue;
            for (int k = 0; k < 3; k++) { o.lo.c[k] = any ? least(o.lo.c[k], p.c[k]) : p.c[k]; o.hi.c[k] = any ? most(o.hi.c[k], p.c[k]) : p.c[k]; }
            any = true;
        }
        if (BAD) return;
        if (file->kind != JSON_TEXT || !file->n) { star_fail(s, "art.photos.json does not say which file %q is: match it again", path); return; }
        o.has = true;
        o.name = call_ended(s, path);
        o.eye = (RHewnView){.right = c.ways.p[0], .up = c.ways.p[1], .back = c.ways.p[2], .from = c.ways.p[3], .f = c.ways.p[4].c[0], .away = c.at.c[2], .mid = {{c.at.c[0], c.at.c[1]}}};
        path = (Text){file->text, file->n};
    }
    if (!call_reads_picture(s, path)) return;
    o.path = call_ended(s, path);
    if (!o.name) o.name = side ? side : stem(s, all, o.path);
    if (side) {
        JsonPair *p = star_room(s, (says.n + 1) * sizeof *p);
        for (size_t i = 0; i < says.n; i++) p[i] = says.pairs[i];
        p[says.n] = (JsonPair){"turn", 4, {.kind = JSON_TEXT, .n = strlen(side), .text = side}};
        says = (Json){.kind = JSON_OBJECT, .n = says.n + 1, .pairs = p};
    }
    o.says = NEW(Json, says);
    const CallHelp *help = store(s)->help;
    Bytes b = {0};
    const char *why = NULL;
    if (!help->picture) { call_later(s, "solid.pictures"); return; }
    if (!help->picture(s, o.path, &b, &why)) { star_fail(s, "solid.pictures(): %s", why); return; }
    o.file = b.p; o.n = b.n;
    ADD(*all, o);
}
Val call_pictures(CALL_ARGS) {
    UNUSED_;
    OPTIONS(b, "solid.pictures", 1, "of", "height", "width", "length", "round", "deep", "mirror", "fine", "at", "rot", "m");
    static const char *const SIZES[] = {"width", "length", "height"}, *const SIDES[] = {"front", "right", "back", "left", "top", "below", "bottom"};
    HewnAsk ask = {.mirror = has(&b, "mirror") ? flag(&b, "mirror", true) : -1, .round = has(&b, "round") ? call_share(&b, "round", 1.) : -1., .deep = has(&b, "deep") ? call_above(&b, "deep", 1.) : 0., .fine = has(&b, "fine") ? call_above(&b, "fine", 1.) : 0.};
    const Val v = got(&b, "of"), *p = NULL;
    size_t n = 0;
    for (int k = 0; k < 3; k++) if (has(&b, SIZES[k])) { ask.size[k] = call_above(&b, SIZES[k], 1.); if (ask.size[k] > 1000.) star_fail(s, "solid.pictures() `%s` is in metres: %g is past the 1000 there may be", SIZES[k], ask.size[k]); }
    if (ask.deep > 1000.) star_fail(s, "solid.pictures() `deep` is in metres, not %g", ask.deep);
    if (BAD) return WRONG_;
    if (v.kind == V_DICT && star_items(s, v, &p, &n)) {
        // One picture written out, or some of them under the sides they show.
        bool one = false;
        for (size_t i = 0; i < n; i++) one |= is_text(p[i]) && recipe_is(said(p[i]), "path");
        if (one) picture(s, v, NULL, &ask.pics);
        else for (size_t i = 0; i < n && !BAD; i++) {
            size_t k = 0;
            while (k < COUNT(SIDES) && !(is_text(p[i]) && recipe_is(said(p[i]), SIDES[k]))) k++;
            if (k == COUNT(SIDES)) STOP("solid.pictures() has no side `%v`; there are %t (right is its own right), and for others a list: [{\"path\": .., \"turn\": 30, \"tilt\": 10}]", p[i], call_listed(s, SIDES, COUNT(SIDES)));
            picture(s, star_get(s, v, p[i]), SIDES[k], &ask.pics);
        }
    } else if (v.kind == V_LIST || v.kind == V_TUPLE) { if (star_items(s, v, &p, &n)) for (size_t i = 0; i < n && !BAD; i++) picture(s, p[i], NULL, &ask.pics); }
    else picture(s, v, NULL, &ask.pics);
    if (BAD) return WRONG_;
    for (size_t i = 0; i < ask.pics.n; i++) if (ask.pics.p[i].has) for (int k = 0; k < 3; k++) if (has(&b, SIZES[k])) STOP("solid.pictures() `%s` is what match was told (size=) with \"photo:..\": it is as large and lies as match has it", SIZES[k]);
    RHewn h; HewnSaid came; const char *why = "";
    if (!hewn_seen(store(s)->m, &ask, store(s)->help->threads ? store(s)->help->threads : 1, &h, &came, &why)) STOP("solid.pictures(): %s", why);
    for (size_t i = 0; i < came.notes.n; i++) ADD(store(s)->recipe.printed, recipe_words(came.notes.p[i]));
    return call_set(s, solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, (ROp){.is = OP_HEWN, .hewn = h})}), &b);
}

/// The body from pictures a solid is, or the first that went into its clay, and how it lies.
static const RHewn *hewn_in(const RShape *o, Xf *lies, int deep) {
    while (o->is == SHAPE_SOLID && o->solid->is == SOLID_MOVED) { *lies = xf_after(lies, &o->solid->moved.xf); o = &o->solid->moved.of; }
    if (o->is != SHAPE_SOLID || o->solid->is != SOLID_MODEL) return NULL;
    const ROp *p = o->solid->model;
    if (p->is == OP_HEWN) return &p->hewn;
    if (p->is != OP_CLAY || deep > 4) return NULL;
    for (size_t i = 0; i < p->clay.steps.n; i++) for (size_t k = 0; k < p->clay.steps.p[i].of.n; k++) {
        Xf at = *lies;
        const RHewn *h = hewn_in(&p->clay.steps.p[i].of.p[k], &at, deep + 1);
        if (h) { *lies = at; return h; }
    }
    return NULL;
}
static D3 lain(const Xf *x, D3 v, bool place_) { D3 o; for (int k = 0; k < 3; k++) o.c[k] = x->m[k][0] * v.c[0] + x->m[k][1] * v.c[1] + x->m[k][2] * v.c[2] + (place_ ? x->m[k][3] : 0.); return o; }
bool call_hewn_eye(Star *s, const RShape *of, Text name, RClay *c) {
    Xf lies = xf_none();
    const RHewn *h = hewn_in(of, &lies, 0);
    const char *there = "";
    if (!h) { star_fail(s, "over() lays a picture over what solid.pictures() made; there is none in this solid"); return false; }
    for (size_t i = 0; i < h->views.n; i++) {
        const RHewnView *v = &h->views.p[i];
        if (!recipe_alike(v->name, name)) { there = call_say(s, "%s%s%.*s", there, *there ? ", " : "", (int)v->name.n, v->name.p); continue; }
        const D3 right = lain(&lies, v->right, false), up = lain(&lies, v->up, false), back = lain(&lies, v->back, false);
        const double by = dlen(right);
        if (!(by > 1e-9) || fabs(dlen(up) / by - 1.) > 1e-3 || fabs(dlen(back) / by - 1.) > 1e-3 || ddot(dcross(right, up), back) <= 0.) { star_fail(s, "over(): it was mirrored or stretched since, and no picture shows it so: draw on it first, then turn it over"); return false; }
        c->ways = (D3s){0};
        ADD(c->ways, dmul(right, 1. / by)); ADD(c->ways, dmul(up, 1. / by)); ADD(c->ways, dmul(back, 1. / by)); ADD(c->ways, lain(&lies, v->from, true));
        ADD(c->ways, d3(v->f, fabs(back.c[1]) > fabs(back.c[0]) ? 1. : 0., 0.));
        c->seen = true;
        c->at = d3(v->mid.c[0], v->mid.c[1], v->away * by);
        c->unit = v->away * by / v->f;
        return true;
    }
    star_fail(s, "over() has no picture %q; there are %s", name, there);
    return false;
}
