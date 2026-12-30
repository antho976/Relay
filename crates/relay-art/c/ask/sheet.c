// See call.h.
#include "ask/call.h"
#include "effect/effect.h"
#include "fx/in.h"
#include "render/shoot.h"
#include "view/folder.h"
#include "ask/thing.h"
#include "paint/shelf.h"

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
    stuff_doc_set(m, v, "name", text(m, ask_say(m, "%s.look%s", name, folder_mark(m, req, NULL))));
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
/// What is put behind a sheet's name, and what it is called.
static const char *const ENDS[][2] = {{"", "color"}, {"_6P", "light_positive"}, {"_6N", "light_negative"}, {"_MV", "motion"}};
/// A sheet as bytes: seconds of moving air for each frame, and an agent asks for the same again under another name, or in another worktree.
void ask_sheet_out(Mem *m, Bytes *b, const EffectMade *e) {
    const uint64_t many[] = {e->pictures.n, e->film.n, e->film_size[0], e->film_size[1]};
    bytes_put(m, b, many, sizeof many);
    for (size_t i = 0; i < e->pictures.n; i++) { shelf_list(m, b, e->pictures.p[i].end, strlen(e->pictures.p[i].end) + 1, 1); SHELF_LIST(m, b, e->pictures.p[i].png); }
    shelf_list(m, b, e->told.p, e->told.n, 1);
    SHELF_LIST(m, b, e->preview);
    for (size_t i = 0; i < e->film.n; i++) SHELF_LIST(m, b, e->film.p[i]);
}
/// False where it is none, whatever lies there: every frame is as large as a film of that size reads it, and what is told is an object.
bool ask_sheet_in(Mem *m, const Bytes *b, EffectMade *e) {
    ShelfRead r = {b->p, b->n};
    uint64_t many[4] = {0};
    Json j;
    JsonWrong w;
    Bytes t = {0};
    *e = (EffectMade){0};
    bool ok = SHELF_THAT(&r, many);
    for (uint64_t i = 0; ok && i < many[0]; i++) {
        Bytes end = {0};
        EffectPicture p = {0};
        ok = SHELF_NEXT(m, &r, end) && SHELF_NEXT(m, &r, p.png) && end.n && !end.p[end.n - 1] && p.png.n;
        bool known = false;
        for (size_t k = 0; ok && k < sizeof ENDS / sizeof *ENDS; k++) known |= end.n == strlen(ENDS[k][0]) + 1 && !strcmp(ENDS[k][0], (const char *)end.p);
        ok = ok && known;
        p.end = (const char *)end.p;
        if (ok) PUSH(m, e->pictures, p);
    }
    ok = ok && SHELF_NEXT(m, &r, t) && SHELF_NEXT(m, &r, e->preview);
    e->told = (Text){(const char *)t.p, t.n};
    ok = ok && (!many[1] || (many[2] && many[3] && many[2] <= 1 << 14 && many[3] <= 1 << 14));
    for (uint64_t i = 0; ok && i < many[1]; i++) { Bytes one = {0}; ok = SHELF_NEXT(m, &r, one) && one.n == many[2] * many[3] * 3; if (ok) PUSH(m, e->film, one); }
    e->film_size[0] = (size_t)many[2];
    e->film_size[1] = (size_t)many[3];
    ok = ok && !r.n && json_read(m, t.p, t.n, &j, &w) && j.kind == JSON_OBJECT;
    if (!ok) *e = (EffectMade){0};
    return ok;
}
static bool sheet_drawn(Mem *m, const AskTool *t, Doc *own, bool fresh, const EffectAsk *ask, EffectMade *out, Wrong *w) {
    Shelf *s = t->kept;
    Bytes b = {0};
    ShelfKey key = {{0}};
    if (s && s->dir) {
        Doc *said = stuff_doc_copy(m, own);
        stuff_doc_take(said, "out");                         // where it goes is no part of it
        b = folder_text(m, said);
        key = shelf_key(b.p, b.n);
        Bytes had = {0};
        if (!fresh && shelf_get(m, s, "sheet", &key, &had) && ask_sheet_in(m, &had, out)) return true;
    }
    const double begun = shoot_now();
    if (!effect_draw(m, ask, t->threads, out, w)) return false;
    if (s && s->dir && (shoot_now() - begun) * 1e3 >= s->worth) { b = (Bytes){0}; ask_sheet_out(m, &b, out); shelf_put(s, "sheet", &key, &b); }
    return true;
}
Doc *ask_smoke(Mem *m, const AskTool *t, const Json *req) {
    static const char *const NOT[] = {"op", "root", "id", "write_roots", "fresh"};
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
    // All of its endings come off, as `trim_end_matches` has it.
    size_t n = path.n;
    while (n >= 4 && !memcmp(path.p + n - 4, ".png", 4)) n -= 4;
    const char *stem = ask_say(m, "%.*s", (int)n, path.p), *name = "effect";
    size_t to = n;
    while (to && stem[to - 1] == '/') to--;
    size_t from = to;
    while (from && stem[from - 1] != '/') from--;
    if (to > from && !(to - from == 2 && !memcmp(stem + from, "..", 2))) name = ask_say(m, "%.*s", (int)(to - from), stem + from);
    if (!folder_ours(m, t->root, ask_say(m, "%s.json", stem), "images", &why)) return folder_fail(m, why);
    if (!sheet_drawn(m, t, own, json_get(req, "fresh")->kind == JSON_TRUE, &ask, &made, &w)) return folder_fail(m, w.why);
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
    return ask_view_made(m, t->root, t->maker->of, asked, rel, (Text){(const char *)b.p, b.n}, name);
}
