// See call.h.
#include "ask/call.h"
#include "effect/effect.h"
#include "fx/in.h"
#include "render/shoot.h"
#include "view/folder.h"
#include "ask/thing.h"

static Doc *text(Mem *m, const char *s) { return stuff_doc_text(m, s); }
static Doc *parsed(Mem *m, const void *p, size_t n) {
    Json j;
    JsonWrong w;
    if (!json_read(m, p, n, &j, &w)) give_up("what was just written is no JSON");
    return stuff_doc(m, &j);
}
static bool solid(uint32_t k) { return k == FX_SPLASH || k == FX_WATER || (fx_flies((FxKind)k) && !fx_small((FxKind)k)); }
static bool has(const Json *j, const char *k) { for (size_t i = 0; j->kind == JSON_OBJECT && i < j->n; i++) if (j->pairs[i].len == strlen(k) && !memcmp(j->pairs[i].key, k, strlen(k))) return true; return false; }
bool ask_named(Mem *m, const AskTool *t, Star *s, const char *rel, const char *name, bool *is, FxAsk *out, Doc **no) {
    size_t n = strlen(rel);
    const char *why;
    Bytes b;
    const RRecipe *r;
    AskWrong w;
    *is = false;
    if (n < 5 || strcmp(rel + n - 5, ".star")) return true;
    if (!folder_read(m, t->root, rel, &b, &why)) { *no = folder_fail(m, why); return false; }
    if (utf8_good(b.p, b.n) != b.n) { *no = folder_fail(m, ask_say(m, "%s: stream did not contain valid UTF-8", rel)); return false; }
    // What is wrong with the recipe is said by the call itself.
    if (!t->maker->recipe(t->maker->of, m, rel, (const char *)b.p, b.n, &r, &w)) return true;
    const REffectRecipe *e = NULL;
    for (size_t i = 0; name && i < r->effects.n && !e; i++) if (recipe_is(r->effects.p[i].name, name)) e = &r->effects.p[i];
    if (!name && !r->figures.n && r->effects.n == 1) e = r->effects.p;
    if (!e) return true;
    *is = fx_read(s, &e->ask, e->name, out);
    if (!*is) { Text no_ = star_wrong(s)->why; *no = folder_fail(m, ask_say(m, "%.*s", (int)no_.n, no_.p)); }
    return *is;
}
static uint64_t count(const Json *req, const char *k, uint64_t or) { uint64_t x; return json_u64(json_get(req, k), &x) ? x : or; }
static uint64_t held(uint64_t x, uint64_t lo, uint64_t hi) { return x < lo ? lo : x > hi ? hi : x; }
Doc *ask_look(Mem *m, const AskTool *t, const char *rel, const FxAsk *a, const Json *req, bool film) {
    Doc *v = stuff_doc_object(m), *of = stuff_doc_list(m), *camera = stuff_doc_object(m);
    const char *name = ask_say(m, "%.*s", (int)a->name.n, a->name.p);
    // What is light is seen in the dark; what is a thing, in light.
    bool lit = fx_flies((FxKind)a->kind) || solid(a->kind);
    stuff_doc_set(m, v, "path", text(m, rel));
    stuff_doc_set(m, v, "name", text(m, ask_say(m, "%s.look", name)));
    stuff_doc_add(m, of, text(m, name));
    stuff_doc_set(m, v, "of", of);
    stuff_doc_set(m, v, "light", text(m, lit ? "studio" : "none"));
    stuff_doc_set(m, v, "background", text(m, lit ? "#242a33" : "#0a0a0d"));
    if (json_get(req, "turn")->kind == JSON_NUMBER) stuff_doc_set(m, camera, "turn", stuff_doc(m, json_get(req, "turn")));
    if (json_get(req, "tilt")->kind == JSON_NUMBER) stuff_doc_set(m, camera, "tilt", stuff_doc(m, json_get(req, "tilt")));
    if (camera->of.n) stuff_doc_set(m, v, "camera", camera);
    if (film && json_get(req, "video")->kind == JSON_TRUE) {
        stuff_doc_set(m, v, "video", stuff_doc_true(m, true));
        stuff_doc_set(m, v, "size", stuff_doc_whole(m, held(count(req, "size", 384), 64, 1024)));
        stuff_doc_set(m, v, "samples", stuff_doc_whole(m, lit ? 24 : 6));
    } else {
        Doc *sheet = stuff_doc_object(m);
        uint64_t n = film ? held(count(req, "frames", 8), 2, 32) : 4;
        stuff_doc_set(m, sheet, "frames", stuff_doc_whole(m, n));
        stuff_doc_set(m, sheet, "cols", stuff_doc_whole(m, !film ? 2 : n < 4 ? n : 4));
        stuff_doc_set(m, v, "sheet", sheet);
        stuff_doc_set(m, v, "size", stuff_doc_whole(m, film ? held(count(req, "size", 260), 64, 1024) : held(count(req, "size", 768), 128, 2048) / 2));
        stuff_doc_set(m, v, "samples", stuff_doc_whole(m, lit ? 32 : 6));
    }
    if (film && has(req, "out")) stuff_doc_set(m, v, "out", stuff_doc(m, json_get(req, "out")));
    if (has(req, "fresh")) stuff_doc_set(m, v, "fresh", stuff_doc(m, json_get(req, "fresh")));
    Bytes b = folder_text(m, v);
    Json j;
    JsonWrong w;
    if (!json_read(m, b.p, b.n, &j, &w)) give_up("what was just written is no JSON");
    Doc *out = ask_render(m, t, &j), *no = stuff_doc_get(out, "error");
    if (no) return out;
    JsonOut o = json_out(m, false);
    json_open(&o, '{');
    fx_put_said(&o, a);
    json_close(&o, '}');
    Doc *said = parsed(m, o.to.p, o.to.n);
    for (size_t i = 0; i < said->of.n; i++) {
        const DocPart *p = &said->of.p[i];
        Doc *had = stuff_doc_get(out, "findings");
        const char *k = ask_say(m, "%.*s", (int)p->len, p->key);
        if (!strcmp(k, "findings") && stuff_doc_is(had, JSON_LIST)) for (size_t q = 0; q < p->is->of.n; q++) stuff_doc_add(m, had, p->is->of.p[q].is);
        else stuff_doc_set(m, out, k, p->is);
    }
    return out;
}
Doc *ask_smoke(Mem *m, const AskTool *t, const Json *req) {
    static const char *const NOT[] = {"op", "root", "id", "write_roots", "fresh"};
    static const char *const ENDS[][2] = {{"", "color"}, {"_6P", "light_positive"}, {"_6N", "light_negative"}, {"_MV", "motion"}};
    double start = shoot_now();
    Star *s = star_open(m, NULL);
    Doc *own = stuff_doc(m, req);
    if (own->kind != JSON_OBJECT) own = stuff_doc_object(m);
    for (size_t i = 0; i < sizeof NOT / sizeof *NOT; i++) stuff_doc_take(own, NOT[i]);
    Bytes b = folder_text(m, own);
    Json j;
    JsonWrong bad;
    EffectAsk ask;
    EffectMade made = {0};
    Text path;
    Wrong w = {{0}};
    const char *why, *real;
    if (!json_read(m, b.p, b.n, &j, &bad)) give_up("what was just written is no JSON");
    if (!effect_read(s, &j, &ask, &path)) { Text no = star_wrong(s)->why; return folder_fail(m, ask_say(m, "%.*s", (int)no.n, no.p)); }
    const char *out = ask_say(m, "%.*s", (int)path.n, path.p);
    if (!folder_inside(m, t->root, out, &real, &why)) return folder_fail(m, why);
    if (!effect_draw(m, &ask, t->threads, &made, &w)) return folder_fail(m, w.why);
    // All of its endings come off, as `trim_end_matches` has it.
    size_t n = path.n;
    while (n >= 4 && !memcmp(path.p + n - 4, ".png", 4)) n -= 4;
    const char *stem = ask_say(m, "%.*s", (int)n, path.p), *name = "effect";
    size_t to = n;
    while (to && stem[to - 1] == '/') to--;
    size_t from = to;
    while (from && stem[from - 1] != '/') from--;
    if (to > from && !(to - from == 2 && !memcmp(stem + from, "..", 2))) name = ask_say(m, "%.*s", (int)(to - from), stem + from);
    Doc *told = parsed(m, made.told.p, made.told.n), *all = stuff_doc_copy(m, told), *images = stuff_doc_object(m), *files = stuff_doc_list(m), *v = stuff_doc_object(m);
    typedef struct { const char *path; Bytes b; } File;
    LIST(File, Files);
    Files f = {0};
    for (size_t i = 0; i < made.pictures.n; i++) {
        const EffectPicture *p = &made.pictures.p[i];
        const char *is = "normal";
        for (size_t k = 0; k < sizeof ENDS / sizeof *ENDS; k++) if (!strcmp(ENDS[k][0], p->end)) is = ENDS[k][1];
        stuff_doc_set(m, images, is, text(m, ask_say(m, "%s%s.png", name, p->end)));
        PUSH(m, f, (File){ask_say(m, "%s%s.png", stem, p->end), p->png});
    }
    stuff_doc_set(m, all, "images", images);
    JsonOut o = json_out(m, true);
    stuff_doc_put(&o, all);
    PUSH(m, f, (File){ask_say(m, "%s.json", stem), o.to});
    const char *film = NULL, *note = NULL;
    if (made.film.n) {
        LIST(const uint8_t *, Frames);
        Frames frames = {0};
        for (size_t i = 0; i < made.film.n; i++) PUSH(m, frames, made.film.p[i].p);
        FilmMade e = film_encode(m, &(FilmOf){frames.p, frames.n, {made.film_size[0], made.film_size[1]}, ask.fps}, false, t->film, t->threads);
        film = !strcmp(e.end, ".png") ? ask_say(m, "%s.film.png", stem) : ask_say(m, "%s%s", stem, e.end);
        note = e.note;
        PUSH(m, f, (File){film, e.bytes});
    }
    const char *see = ask_say(m, ".relay-art/views/%s.effect.png", name);
    PUSH(m, f, (File){see, made.preview});
    for (size_t i = 0; i < f.n; i++) if (!folder_write(m, t->root, f.p[i].path, f.p[i].b.p, f.p[i].b.n, &why)) return folder_fail(m, why);
    for (size_t i = 1; i + 1 < f.n; i++) stuff_doc_add(m, files, text(m, f.p[i].path));
    stuff_doc_set(m, v, "kind", stuff_doc_word(m, ask.kind.p, ask.kind.n));
    stuff_doc_set(m, v, "path", text(m, out));
    stuff_doc_set(m, v, "files", files);
    stuff_doc_set(m, v, "preview", text(m, see));
    stuff_doc_set(m, v, "ms", stuff_doc_real(m, round((shoot_now() - start) * 1e3)));
    for (size_t i = 0; i < told->of.n; i++) {
        const char *k = ask_say(m, "%.*s", (int)told->of.p[i].len, told->of.p[i].key);
        if (strcmp(k, "unreal") && strcmp(k, "godot")) stuff_doc_set(m, v, k, told->of.p[i].is);
    }
    if (film) stuff_doc_set(m, v, "video", text(m, film));
    if (note) stuff_doc_set(m, v, "note", text(m, note));
    return v;
}
Doc *ask_viewing(Mem *m, const AskTool *t, const Json *req) {
    const Json *rel_ = json_get(req, "recipe"), *name_ = json_get(req, "asset");
    if (rel_->kind != JSON_TEXT) return folder_fail(m, "view needs recipe");
    if (name_->kind != JSON_TEXT) return folder_fail(m, "view needs asset");
    const char *rel = ask_say(m, "%.*s", (int)rel_->n, rel_->text), *name = ask_say(m, "%.*s", (int)name_->n, name_->text), *why;
    Star *s = star_open(m, NULL);
    FxAsk fx;
    Doc *no;
    bool is;
    Bytes b;
    const RRecipe *r;
    const RAssetRecipe *a;
    AskWrong w = {0};
    void *asked;
    if (!ask_named(m, t, s, rel, name, &is, &fx, &no)) return no;
    if (is) return ask_look(m, t, rel, &fx, req, false);
    if ((why = ask_viewed(m, req, &asked)) || !folder_read(m, t->root, rel, &b, &why)) return folder_fail(m, why);
    if (utf8_good(b.p, b.n) != b.n) return folder_fail(m, ask_say(m, "%s: stream did not contain valid UTF-8", rel));
    if (!t->maker->recipe(t->maker->of, m, rel, (const char *)b.p, b.n, &r, &w)) return folder_wrong(m, rel, w.line, w.col, w.message, w.fix);
    if (!ask_known(m, s, r, name, &a, &why)) return folder_fail(m, why);
    for (size_t i = 0; i < r->tiles.n; i++) if (recipe_is(r->tiles.p[i].name, name)) return ask_view_tile(m, t->root, t->maker->of, asked, &r->tiles.p[i]);
    if (!a) return folder_fail(m, "not in C yet: a view of a figure");
    Mesh own;
    Bytes glb = {0};
    if (!t->maker->asset(t->maker->of, m, a, name, 0, &glb, &own, &w)) return w.line ? folder_wrong(m, rel, w.line, w.col, w.message, w.fix) : folder_fail(m, w.message);
    if (!recipe_is(a->name, name)) return folder_fail(m, "not in C yet: a view of one piece of what was burst");
    DrawNames mats = {0};
    if (a->texture) {
        // Painted, it is of what it was painted on, as its file says.
        DrawModel model;
        Look look;
        Notes notes = {0};
        if (!viewed_read(m, glb.p, glb.n, name, &model, &look, &notes, &why)) return folder_fail(m, why);
        mats = model.mats;
    } else for (size_t i = 0; i < a->parts.n; i++) for (int in = 0; in < 2; in++) {
        const RPart *p = &a->parts.p[i];
        if (in && !p->inside.is) continue;
        Text x = in ? p->inside.v : p->mat;
        size_t k = 0;
        while (k < mats.n && !recipe_is(x, mats.p[k])) k++;
        if (k == mats.n) PUSH(m, mats, ask_say(m, "%.*s", (int)x.n, x.p));
    }
    return ask_view_model(m, t->root, t->maker->of, asked, name, &own, mats.p, mats.n, a->texture != NULL, a->stuffs.n > 0);
}
