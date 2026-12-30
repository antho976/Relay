// `fine`: small tiles and stitches on a model of any origin (fine/fine.h). Here is what it is asked, and in what words it answers.
#include "service/in.h"
#include "fine/fine.h"
#include "fine/tell.h"
#include "probe/pack.h"

typedef struct { Duty *a; const char *what; size_t i; } Asked;
static bool no(const Asked *k, const char *why) { k->a->wrong = service_fail(k->a->m, "%s %zu: %s", k->what, k->i + 1, why); return false; }
static bool numbers(const Tree *t, size_t n, double *out) { if (t->kind != JSON_LIST || t->n != n) return false; for (size_t i = 0; i < n; i++) if (!jot_f64(jot_at(t, i), &out[i]) || !(fabs(out[i]) < 1e6)) return false; return true; }
static bool points(const Asked *k, const Tree *t, const char *key, V3s *out) {
    double p[3];
    // One place is a list of one.
    if (numbers(t, 3, p)) { PUSH(k->a->m, *out, v3((float)p[0], (float)p[1], (float)p[2])); return true; }
    if (t->kind != JSON_LIST || t->n > 100000) return no(k, jot_fmt(k->a->m, "%s is [[x, y, z], ..], metres, z up, the front to -y", key));
    for (size_t i = 0; i < t->n; i++) { if (!numbers(jot_at(t, i), 3, p)) return no(k, jot_fmt(k->a->m, "%s is [[x, y, z], ..], metres, z up, the front to -y", key)); PUSH(k->a->m, *out, v3((float)p[0], (float)p[1], (float)p[2])); }
    return true;
}
static bool png_in(const Asked *k, const Tree *t, const char *key, FinePng *out) {
    Text w;
    Bytes b;
    const char *p, *why;
    if (jot_none(t)) return true;
    if (!jot_word(t, &w)) return no(k, jot_fmt(k->a->m, "%s is a .png by its path", key));
    if (!(p = service_inside(k->a->m, k->a->root, w, &k->a->wrong))) return false;
    if ((why = service_read(k->a->m, p, false, &b))) return no(k, jot_fmt(k->a->m, "%.*s: %s", TREE_T(w), why));
    if (b.n < 8 || memcmp(b.p, "\x89PNG", 4)) return no(k, jot_fmt(k->a->m, "%.*s is no PNG", TREE_T(w)));
    *out = (FinePng){b.p, b.n};
    return true;
}
static bool real_in(const Asked *k, const Tree *of, const char *key, double lo, double hi, double *out) {
    const Tree *t = jot_get(of, key);
    if (jot_none(t)) return true;
    if (jot_f64(t, out) && *out >= lo && *out <= hi) return true;
    return no(k, jot_fmt(k->a->m, "%s is a number from %g to %g", key, lo, hi));
}
static bool takes(const Asked *k, const Tree *t, const char *const *keys) {
    if (t->kind != JSON_OBJECT) return no(k, "is one object");
    for (size_t i = 0; i < t->n; i++) {
        size_t j = 0;
        const char *all = "";
        while (keys[j] && !jot_alike(t->p[i].key, jot_t(keys[j]))) j++;
        if (keys[j]) continue;
        for (j = 0; keys[j]; j++) all = jot_fmt(k->a->m, "%s%s%s", all, j ? ", " : "", keys[j]);
        return no(k, jot_fmt(k->a->m, "it takes no %.*s; it takes %s", TREE_T(t->p[i].key), all));
    }
    return true;
}
static bool lay_in(const Asked *k, const Tree *t, FineLay *o) {
    static const char *const KEYS[] = {"tile", "on", "at", "box", "mask", "along", "turn", "size", "strong", NULL}, *const OWN[] = {"normal", "color", "rough", "mm", NULL};
    Mem *m = k->a->m;
    Text w;
    double way[3], box[6], mm[2];
    *o = (FineLay){.size = 1., .strong = 1.};
    if (!takes(k, t, KEYS)) return false;
    const Tree *tile = jot_get(t, "tile"), *along = jot_get(t, "along"), *b = jot_get(t, "box");
    if (jot_word(tile, &w)) {
        o->tile = jot_word_of(m, w);
        if (grain_number(o->tile) < 1) {
            const char *all = "";
            for (int i = 0; i < GRAIN_TILES; i++) all = jot_fmt(m, "%s%s%s", all, i ? " " : "", grain_tiles[i].name);
            return no(k, jot_fmt(m, "there is no tile %s; there are %s; or your own: {\"normal\": \"n.png\", \"color\": \"c.png\", \"mm\": [20, 20]}", o->tile, all));
        }
    } else if (tile->kind == JSON_OBJECT) {
        FineOwn *own = NEW(m, FineOwn, {0});
        if (!takes(k, tile, OWN)) return false;
        if (!png_in(k, jot_get(tile, "normal"), "normal", &own->normal) || !png_in(k, jot_get(tile, "color"), "color", &own->color) || !png_in(k, jot_get(tile, "rough"), "rough", &own->rough)) return false;
        if (!own->normal.n && !own->color.n && !own->rough.n) return no(k, "its own tile has no picture: normal, color or rough");
        if (!numbers(jot_get(tile, "mm"), 2, mm) || !(mm[0] >= .5 && mm[1] >= .5 && mm[0] <= 5000. && mm[1] <= 5000.)) return no(k, "its own tile needs mm: [wide, high], how large it is in truth");
        own->size[0] = (float)(mm[0] / 1e3); own->size[1] = (float)(mm[1] / 1e3);
        o->own = own;
    } else return no(k, "tile is missing: a name such as cordura, or your own pictures");
    if (jot_word(jot_get(t, "on"), &w)) o->on = jot_word_of(m, w);
    if (!jot_none(jot_get(t, "at")) && !points(k, jot_get(t, "at"), "at", &o->at)) return false;
    if (!jot_none(b)) {
        if (!numbers(b, 6, box)) return no(k, "box is [x, y, z, x, y, z]: its lowest and its highest corner");
        o->boxed = true;
        for (int i = 0; i < 3; i++) { o->box.lo.c[i] = (float)least(box[i], box[i + 3]); o->box.hi.c[i] = (float)most(box[i], box[i + 3]); }
    }
    if (jot_is(along, "up")) o->along = FINE_UP;
    else if (jot_is(along, "long")) o->along = FINE_LONG;
    else if (numbers(along, 3, way) && way[0] * way[0] + way[1] * way[1] + way[2] * way[2] > 1e-12) { o->along = FINE_WAY; o->way = v3((float)way[0], (float)way[1], (float)way[2]); }
    else if (!jot_none(along)) return no(k, "along is \"up\", \"long\" (each piece's own long way) or a way [x, y, z]; left out: long for a band, up for the rest");
    return png_in(k, jot_get(t, "mask"), "mask", &o->mask) && real_in(k, t, "turn", -360., 360., &o->turn) && real_in(k, t, "size", .1, 10., &o->size) && real_in(k, t, "strong", .05, 3., &o->strong);
}
static bool seam_in(const Asked *k, const Tree *t, FineSeam *o) {
    static const char *const KEYS[] = {"line", "long", "gap", "wide", "color", "loose", NULL};
    Mem *m = k->a->m;
    Text w;
    double mm[3] = {3., 1., .7}, color[3];
    *o = (FineSeam){.color = {.02f, .02f, .02f}};
    if (!takes(k, t, KEYS) || !points(k, jot_get(t, "line"), "line", &o->line)) return false;
    if (o->line.n < 2) return no(k, "line is two places or more, along the seam");
    if (!real_in(k, t, "long", .3, 50., &mm[0]) || !real_in(k, t, "gap", 0., 50., &mm[1]) || !real_in(k, t, "wide", .1, 10., &mm[2])) return false;
    o->length = mm[0] / 1e3; o->gap = mm[1] / 1e3; o->wide = mm[2] / 1e3;
    double all = 0.;
    for (size_t i = 0; i + 1 < o->line.n; i++) all += (double)len(sub(o->line.p[i + 1], o->line.p[i]));
    if (all / (o->length + o->gap) > 20000.) return no(k, "it is more than 20000 stitches: long, gap and wide are millimetres, line is metres");
    if (jot_word(jot_get(t, "color"), &w)) {
        unsigned c[3];
        if (w.n != 7 || w.p[0] != '#' || sscanf(jot_word_of(m, w) + 1, "%2x%2x%2x", &c[0], &c[1], &c[2]) != 3) return no(k, "color is \"#rrggbb\"");
        for (int i = 0; i < 3; i++) { const double x = (double)c[i] / 255.; o->color[i] = (float)(x <= .04045 ? x / 12.92 : pow((x + .055) / 1.055, 2.4)); }
    } else if (numbers(jot_get(t, "color"), 3, color)) for (int i = 0; i < 3; i++) o->color[i] = (float)within(color[i], 0., 1.);
    else if (!jot_none(jot_get(t, "color"))) return no(k, "color is \"#rrggbb\"");
    o->loose = jot_yes(jot_get(t, "loose"));
    return true;
}
Tree *duty_do_fine(Duty *a) {
    Mem *m = a->m;
    Text path, out;
    Bytes b, to = {0};
    FineWish ask = {.plain = jot_yes(jot_get(a->req, "plain"))};
    FineTold told;
    const char *p, *why;
    if (!jot_word(jot_get(a->req, "path"), &path)) return WRONG(a, "fine needs path, a .glb");
    if (!(p = service_inside(m, a->root, path, &a->wrong))) return NULL;
    if ((why = service_read(m, p, false, &b)) || (why = probe_whole(m, p, &b))) return WRONG(a, "%.*s: %s", TREE_T(path), why);
    static const char *const LISTS[] = {"lay", "stitch"};
    for (int i = 0; i < 2; i++) {
        const Tree *l = jot_get(a->req, LISTS[i]);
        Tree *one = NULL;
        if (jot_none(l)) continue;
        // One of them is a list of one, and a name alone is a tile over all.
        if (!i && l->kind == JSON_TEXT) { Tree *t = jot_object(m); jot_set(m, t, "tile", jot_copy(m, l)); one = jot_list(m); jot_push(m, one, t); l = one; }
        else if (l->kind == JSON_OBJECT) { one = jot_list(m); jot_push(m, one, jot_copy(m, l)); l = one; }
        if (l->kind != JSON_LIST || l->n > 500) return WRONG(a, i ? "stitch is [{\"line\": [[x,y,z], ..]}, ..]" : "lay is [{\"tile\": \"cordura\", \"on\": \"Cloth\"}, ..]");
        for (size_t k = 0; k < l->n; k++) {
            const Asked at = {a, LISTS[i], k};
            FineLay lay;
            FineSeam seam;
            if (i ? !seam_in(&at, jot_at(l, k), &seam) : !lay_in(&at, jot_at(l, k), &lay)) return NULL;
            if (i) PUSH(m, ask.seams, seam); else PUSH(m, ask.lays, lay);
        }
    }
    if (!ask.lays.n && !ask.seams.n) {
        if (!jot_none(jot_get(a->req, "out"))) return WRONG(a, "fine needs lay=[{\"tile\": \"cordura\", \"on\": \"Cloth\"}] or stitch=[{\"line\": [[x,y,z], ..]}] to write anything");
        BodyOf body;
        if (!duty_file_body(a, jot_word_of(m, path), &body)) return NULL;
        const Faults l = weft_faults(m, &body, a->tool->threads);
        Tree *v = jot_object(m), *all = jot_list(m);
        for (size_t i = 0; i < l.n; i++) if (l.p[i].worth >= 1.f) jot_push(m, all, jot_say(m, "%s; %s", l.p[i].text, l.p[i].fix));
        jot_set(m, v, "ok", jot_bool(m, true));
        jot_set(m, v, "findings", all);
        return v;
    }
    if (!jot_word(jot_get(a->req, "out"), &out) || !jot_ends(out, ".glb")) return WRONG(a, "fine needs out, the .glb it writes");
    if (!(p = service_inside(m, a->root, out, &a->wrong))) return NULL;
    if ((why = weft_put(m, b.p, b.n, &ask, a->tool->threads, &to, &told))) return WRONG(a, "%.*s: %s", TREE_T(path), why);
    if ((why = service_write(m, p, to.p, to.n))) return WRONG(a, "%.*s: %s", TREE_T(out), why);
    Tree *v = jot_object(m), *l = jot_list(m), *said = jot_list(m);
    jot_set(m, v, "ok", jot_bool(m, true));
    jot_set(m, v, "out", jot_words(m, out));
    for (size_t i = 0; i < told.laid.n; i++) {
        const FineLaid *q = &told.laid.p[i];
        jot_push(m, l, jot_say(m, "%s: %.3g m2 in %zu piece%s%s", q->tile, q->area, q->pieces, q->pieces == 1 ? "" : "s", q->off > .1 ? jot_fmt(m, "; %.0f%% of it does not lie flat, so there it is more than a fifth too large or small: cut its UVs where a tailor would", q->off * 100.) : ""));
    }
    if (l->n) jot_set(m, v, "laid", l);
    if (told.stitches) jot_set(m, v, "stitches", jot_say(m, "%zu, %zu triangles", told.stitches, told.tris));
    for (size_t i = 0; i < told.said.n; i++) jot_push(m, said, jot_words(m, jot_t(told.said.p[i])));
    if (said->n) jot_set(m, v, "said", said);
    jot_set(m, v, "costs", jot_say(m, "%.0f KB, %zu more draw%s", (double)told.bytes / 1024., told.draws, told.draws == 1 ? "" : "s"));
    return v;
}
