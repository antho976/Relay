// The call itself: which version is meant, both made, each thing they make beside itself, what is said of it in ten lines and shown in one picture.
#include "since/in.h"
#include "photo/photo.h"
#include "render/opts.h"
#include <strings.h>

enum { LINES = 10, THINGS = 8, PICTURES = 4 };
static const char *text_at(Mem *m, const Json *req, const char *k) { const Json *j = json_get(req, k); return j->kind == JSON_TEXT ? SAY("%.*s", (int)j->n, j->text) : NULL; }
static bool no_(const Doc *d) { return stuff_doc_is(stuff_doc_get(d, "ok"), JSON_FALSE); }
static bool among_(const BodyNames *l, const char *n) { for (size_t i = 0; i < l->n; i++) if (!strcmp(l->p[i], n)) return true; return false; }
static const SinceThing *thing_of(const SinceThings *l, const char *name) { for (size_t i = 0; i < l->n; i++) if (!strcmp(l->p[i].name, name)) return &l->p[i]; return NULL; }
/// One thing that is another now: `a` before, `b` now, one of them NULL for what is new or gone.
typedef struct { const SinceThing *a, *b; const BodyOf *of[2]; SinceTold told; SinceSight sight; float by; bool stray; } Row;
LIST(Row, Rows);
typedef struct { const char *asset, *photo; BodyNames meant; const char *then; bool look; } How;

static const char *photos(Mem *m, const char *root, const char *name, const char *only, const Row *r, unsigned threads, const char **why) {
    PhotoBesides l;
    const char *o = "";
    if (!photo_beside(m, root, name, only, r->b->recipe, r->of, threads, &l, why)) return NULL;
    for (size_t i = 0; i < l.n; i++) {
        const PhotoBeside *b = &l.p[i];
        const float by = b->side < 3.f ? 1e3f : b->side < 60.f ? 1e2f : 1.f, d = b->off[1] - b->off[0], in = b->inside[1] - b->inside[0];
        // Both by what an eye would notice; a thousandth of the thing and two lines of a hundred are nothing.
        const float out = fabsf(d) < mostf(0.03f * b->off[0], 1e-4f * b->side) ? 0.f : -d / mostf(mostf(b->off[0], b->off[1]), 1e-9f), inner = !b->in || fabsf(in) < 0.02f ? 0.f : 3.f * in, both = out + inner;
        const char *says = out * inner < 0.f && fabsf(both) < 0.1f ? out > 0.f ? "its outline nearer, but not what lies within" : "nearer within, but not its outline" : both > 0.f ? "nearer" : both < 0.f ? "farther" : "as near as before";
        o = SAY("%s%sphoto %s: %s; outline %.1f to %.1f %s off%s", o, *o ? "; " : "", b->name, says, (double)(b->off[0] * by), (double)(b->off[1] * by), by > 500.f ? "mm" : by > 50.f ? "cm" : "m",
            b->in ? SAY(", inside %.0f to %.0f of 100", (double)roundf(mostf(b->inside[0], 0.f) * 100.f), (double)roundf(mostf(b->inside[1], 0.f) * 100.f)) : "");
    }
    return o;
}
/// What is another of all of a thing, how much of that one sees, and where most.
static const char *head_of(Mem *m, const Row *r) {
    const float s = r->sight.seen;
    const SinceTold *t = &r->told;
    const char *o = SAY("%s%s%s", t->head, *t->head ? "; " : "", s <= 0.f ? t->when.clip ? "nothing to see at that moment" : "not to be seen from any side" : s < 0.005f ? "under 1% of what one sees" : SAY("%.0f%% of what one sees", (double)roundf(s * 100.f)));
    const bool many = r->of[1]->parts.n > 1;
    // Where all of it is another there is no one place.
    if (r->sight.is && !r->sight.whole) o = SAY("%s, most at %s%s%s", o, many ? r->sight.part : "", many ? " " : "", since_place(m, r->sight.mesh[1], r->sight.at));
    if (t->when.clip) o = SAY("%s, as it stands %.2f s into %s", o, (double)t->when.time, t->when.clip);
    return strcmp(r->a->name, r->b->name) ? SAY("was %s; %s", r->a->name, o) : o;
}
static Doc *compared(Mem *m, Star *star, const char *root, const char *rel, const SinceThings *was, const SinceThings *now, const How *how, const SinceMaker *k, unsigned threads) {
    Rows rows = {0};
    size_t same = 0;
    Doc *bad = NULL;
    BodyNames quiet = {0};
    for (size_t i = 0; i < was->n; i++) {
        const SinceThing *a = &was->p[i], *b = thing_of(now, a->name);
        if (b && !strcmp(a->key, b->key)) same++; else PUSH(m, rows, ((Row){.a = a, .b = b}));
    }
    for (size_t i = 0; i < now->n; i++) if (!thing_of(was, now->p[i].name)) PUSH(m, rows, ((Row){.b = &now->p[i]}));
    // One gone and one new are one that has another name now.
    size_t gone = SIZE_MAX, new_ = SIZE_MAX, many = 0;
    for (size_t i = 0; i < rows.n; i++) { if (rows.p[i].a && !rows.p[i].b) { gone = i; many++; } if (!rows.p[i].a) { new_ = i; many++; } }
    if (many == 2 && gone != SIZE_MAX && new_ != SIZE_MAX) { rows.p[gone].b = rows.p[new_].b; for (size_t i = new_; i + 1 < rows.n; i++) rows.p[i] = rows.p[i + 1]; rows.n--; }
    for (size_t i = 0; i < rows.n; i++) {
        Row *r = &rows.p[i];
        const char *name = (r->b ? r->b : r->a)->name;
        r->stray = how->meant.n && !among_(&how->meant, name) && !(r->a && among_(&how->meant, r->a->name));
        r->by = 1.f;
        if (!r->a || !r->b) continue;
        BodyOf *x = mem_grow(m, NULL, &(size_t){0}, 2, sizeof *x);
        if (!k->body(k->of, m, r->a, &x[0], &bad) || !k->body(k->of, m, r->b, &x[1], &bad)) return bad;
        r->of[0] = &x[0];
        r->of[1] = &x[1];
        r->told = since_told(m, &x[0], &x[1], threads);
        since_asked(m, r->a->recipe, r->b->recipe, x[1].mesh, &r->told);
        ReviewStand st[2] = {{.mesh = x[0].mesh}, {.mesh = x[1].mesh}};
        const char *why;
        if (r->told.when.clip) for (int q = 0; q < 2; q++) if (!review_stand(m, star, &x[q], r->told.when, threads, &st[q], &why)) st[q].mesh = x[q].mesh;
        r->sight = since_sight(m, &x[0], st[0].mesh, &x[1], st[1].mesh, threads);
        r->by = r->sight.seen;
    }
    // Another key and nothing to tell: what makes it is written otherwise and gives the same.
    for (size_t i = 0; i < rows.n;) { const Row *r = &rows.p[i]; if (r->a && r->b && !r->told.any && !(r->sight.seen > 0.f)) { PUSH(m, quiet, r->b->name); for (size_t q = i; q + 1 < rows.n; q++) rows.p[q] = rows.p[q + 1]; rows.n--; } else i++; }
    for (size_t i = 1; i < rows.n; i++) { const Row r = rows.p[i]; size_t j = i; for (; j && (r.stray != rows.p[j - 1].stray ? r.stray : rank(r.by) > rank(rows.p[j - 1].by)); j--) rows.p[j] = rows.p[j - 1]; rows.p[j] = r; }
    Doc *v = stuff_doc_object(m), *l = stuff_doc_list(m), *still = stuff_doc_list(m);
    stuff_doc_set(m, v, "against", stuff_doc_text(m, how->then));
    stuff_doc_set(m, v, "same", stuff_doc_whole(m, same));
    // Whoever changed one of those would look for it in vain.
    if (quiet.n) { Doc *q = stuff_doc_list(m); for (size_t i = 0; i < quiet.n && i < THINGS; i++) stuff_doc_add(m, q, stuff_doc_text(m, quiet.p[i])); stuff_doc_set(m, v, "looks_same", q); }
    SinceShowns shown = {0};
    const size_t things = rows.n < THINGS ? rows.n : THINGS;
    // Each thing has its first line; what is left of the ten goes round, the most changed first, to those that have more to say.
    size_t left = LINES > things ? LINES - things : 0;
    const char *near[THINGS] = {0};
    size_t has[THINGS] = {0}, gets[THINGS] = {0};
    for (size_t i = 0; i < things; i++) {
        const Row *r = &rows.p[i];
        const char *why;
        if (!r->a || !r->b) continue;
        // Photographs are asked where the thing was matched with some, or one is named.
        const char *x = how->look ? "" : photos(m, root, r->b->name, how->photo, r, threads, &why);
        if (!x && how->photo) return folder_fail(m, why);
        SPOT(near, i) = x && *x ? x : NULL;
        SPOT(has, i) = r->told.lines.n + (SPOT(near, i) != NULL);
    }
    for (bool any = true; any && left;) { any = false; for (size_t i = 0; i < things && left; i++) if (SPOT(gets, i) < SPOT(has, i)) { SPOT(gets, i)++; left--; any = true; } }
    for (size_t i = 0; i < things; i++) {
        const Row *r = &rows.p[i];
        Doc *o = stuff_doc_object(m), *says = stuff_doc_list(m);
        const char *name = (r->b ? r->b : r->a)->name;
        stuff_doc_set(m, o, "of", stuff_doc_text(m, name));
        if (r->stray) stuff_doc_set(m, o, "not_meant", stuff_doc_true(m, true));
        stuff_doc_set(m, o, "change", says);
        stuff_doc_add(m, l, o);
        if (!r->a || !r->b) { stuff_doc_add(m, says, stuff_doc_text(m, r->a ? "gone" : "new")); continue; }
        stuff_doc_add(m, says, stuff_doc_text(m, head_of(m, r)));
        size_t own = SPOT(gets, i);
        if (SPOT(near, i) && own) { stuff_doc_add(m, says, stuff_doc_text(m, SPOT(near, i))); own--; }
        const SinceLines *all = &r->told.lines;
        // The last there is room for says how many are left out.
        for (size_t q = 0; q < all->n && own; q++, own--) stuff_doc_add(m, says, stuff_doc_text(m, own == 1 && all->n - q > 1 ? SAY("%s (and %zu lesser changes)", since_line(m, &all->p[q]), all->n - q - 1) : since_line(m, &all->p[q])));
        if (r->sight.seen > 0.f && shown.n < PICTURES) PUSH(m, shown, ((SinceShown){name, r->sight}));
    }
    stuff_doc_set(m, v, "changed", l);
    if (rows.n > things) stuff_doc_set(m, v, "more", stuff_doc_whole(m, rows.n - things));
    for (size_t i = 0; i < how->meant.n; i++) { bool is = false; for (size_t q = 0; q < rows.n; q++) is |= !strcmp((rows.p[q].b ? rows.p[q].b : rows.p[q].a)->name, how->meant.p[i]); if (!is) stuff_doc_add(m, still, stuff_doc_text(m, how->meant.p[i])); }
    if (still->of.n) stuff_doc_set(m, v, "meant_and_same", still);
    if (!shown.n) return v;
    const SeePaper p = since_page(m, &shown, how->then, threads);
    const Bytes png = see_png(m, &p);
    const char *out = SAY("%s.png", since_home(m, rel)), *why;
    if (!folder_write(m, root, out, png.p, png.n, &why)) return folder_fail(m, why);
    stuff_doc_set(m, v, "path", stuff_doc_text(m, out));
    stuff_doc_set(m, v, "tokens", stuff_doc_whole(m, see_tokens(&p)));
    return v;
}
static SinceThings only_(Mem *m, const SinceThings *l, const char *name) { SinceThings o = {0}; for (size_t i = 0; i < l->n; i++) if (!name || !strcmp(l->p[i].name, name)) PUSH(m, o, l->p[i]); return o; }
static bool a_file(const char *w) { const size_t n = strlen(w); return folder_figure(w) || (n > 5 && !strcmp(w + n - 5, ".star")); }
/// The version that is meant, as a place it can be made at; what is there now was just kept and is the newest. False: `bad`; `is` false: there is none yet.
static bool then_of(Mem *m, Star *s, const char *root, const char *rel, const char *with, SinceAt *at, const char **called, bool *is, Doc **bad) {
    const char *why;
    SinceVersions all;
    const SinceVersion *v = NULL;
    *is = true;
    *at = (SinceAt){.root = root, .rel = rel};
    if (with && !strcmp(with, "HEAD")) {
        if (!since_head(m, root, rel, &at->text, &why)) { *bad = folder_fail(m, why); return false; }
        at->has = true;
        *called = "HEAD";
        return true;
    }
    if (!since_versions(m, root, rel, &all, &why)) { *bad = folder_fail(m, why); return false; }
    const bool last = !with || !strcmp(with, "last"), before = with && !strcmp(with, "before");
    if (!last && !before) {
        v = since_named(m, &all, with);
        if (!v && a_file(with)) { at->rel = with; *called = with; return true; }
        if (!v) { const Text q = opts_quoted(s, (Text){with, strlen(with)}); *bad = folder_fail(m, SAY("no version %.*s of %s: %s", (int)q.n, q.p, rel, all.n ? since_listed(m, &all, false) : "none is kept yet")); return false; }
    }
    // The newest that is not what is there now: one that was looked at or named, or, where there is none, one that was only made.
    for (int turn = before ? 1 : 0; turn < 2 && !v; turn++) for (size_t i = all.n; i && !v; i--) if ((turn || all.p[i - 1].said) && !since_same(&all.p[i - 1].files, &all.p[all.n - 1].files)) v = &all.p[i - 1];
    if (!v) { *is = false; return true; }
    if (!since_lies(m, root, rel, v, &at->root, &why)) { *bad = folder_fail(m, why); return false; }
    *called = SAY("version %s", since_titled(m, v));
    return true;
}
bool since_then(Mem *m, Star *s, const char *root, const char *rel, const char *with, SinceAt *at, const char **called, bool *is, const char **why) {
    Doc *bad = NULL;
    if (then_of(m, s, root, rel, with, at, called, is, &bad)) return true;
    const Doc *e = stuff_doc_get(bad, "error"), *w = stuff_doc_is(e, JSON_TEXT) ? e : stuff_doc_get(e, "message");
    *why = stuff_doc_is(w, JSON_TEXT) ? SAY("%.*s", (int)w->n, w->text) : "that version cannot be had";
    return false;
}
Doc *since_look(Mem *m, Star *s, const char *root, const char *rel, const char *with, const SinceMaker *k, unsigned threads) {
    SinceThings now = {0}, was = {0};
    BodyNames files = {0}, none = {0};
    Doc *bad = NULL;
    SinceAt at;
    How how = {.look = true};
    bool is;
    if (!k->things(k->of, m, &(SinceAt){.root = root, .rel = rel}, &now, &files, &bad)) return bad;
    since_note(root, rel, &files);
    if (!then_of(m, s, root, rel, with, &at, &how.then, &is, &bad)) return bad;
    // The only one there is lies there now: nothing is another, and it is said that there was none before.
    if (!is) { Doc *v = stuff_doc_object(m); stuff_doc_set(m, v, "first", stuff_doc_true(m, true)); stuff_doc_set(m, v, "same", stuff_doc_whole(m, now.n)); stuff_doc_set(m, v, "changed", stuff_doc_list(m)); return v; }
    if (!k->things(k->of, m, &at, &was, &none, &bad)) return bad;
    return compared(m, s, root, rel, &was, &now, &how, k, threads);
}
static Doc *back_to(Mem *m, Star *s, const char *root, const char *rel, const char *name) {
    SinceVersions all;
    SinceVersion old;
    const char *why;
    BodyNames files = {0}, wrote = {0};
    if (!since_versions(m, root, rel, &all, &why)) return folder_fail(m, why);
    const SinceVersion *v = since_named(m, &all, name);
    if (!v && !strcmp(name, "before") && all.n > 1) v = &all.p[all.n - 2];
    if (!v) { const Text q = opts_quoted(s, (Text){name, strlen(name)}); return folder_fail(m, SAY("no version %.*s of %s: %s", (int)q.n, q.p, rel, all.n ? since_listed(m, &all, false) : "none is kept yet")); }
    // What is there now is kept first, so that this too can be taken back.
    PUSH(m, files, rel);
    for (size_t i = 1; i < v->files.n; i++) PUSH(m, files, v->files.p[i].path);
    const SinceVersion *top = &all.p[all.n - 1];
    for (size_t i = 1; i < top->files.n; i++) if (!among_(&files, top->files.p[i].path)) PUSH(m, files, top->files.p[i].path);
    const SinceVersion want = *v;
    Bytes b;
    const char *no;
    const bool there = folder_read(m, root, rel, &b, &no);
    if (there && !since_keep(m, root, rel, &files, NULL, false, &old, &why)) return folder_fail(m, why);
    if (!since_restore(m, root, rel, &want, &wrote, &why)) return folder_fail(m, why);
    Doc *d = stuff_doc_object(m), *l = stuff_doc_list(m);
    stuff_doc_set(m, d, "back", stuff_doc_text(m, since_titled(m, &want)));
    for (size_t i = 0; i < wrote.n; i++) stuff_doc_add(m, l, stuff_doc_text(m, wrote.p[i]));
    stuff_doc_set(m, d, "wrote", l);
    if (there && old.id != want.id) stuff_doc_set(m, d, "was", stuff_doc_text(m, SAY("version %s, still kept", since_titled(m, &old))));
    BodyNames own = {0};
    SinceVersion now;
    for (size_t i = 0; i < want.files.n; i++) PUSH(m, own, want.files.p[i].path);
    if (!since_keep(m, root, rel, &own, NULL, false, &now, &why)) return folder_fail(m, why);
    return d;
}
Doc *since_call(Mem *m, Star *s, const char *root, const Json *req, const SinceMaker *k, unsigned threads) {
    const char *rel = text_at(m, req, "path"), *with = text_at(m, req, "against"), *label = text_at(m, req, "label"), *back = text_at(m, req, "back"), *why;
    const Json *names = json_get(req, "meant"), *id = json_get(req, "against"), *to = json_get(req, "back");
    const bool keep = json_get(req, "keep")->kind != JSON_FALSE;
    SinceThings now = {0}, was = {0};
    BodyNames files = {0}, none = {0};
    How how = {.asset = text_at(m, req, "asset"), .photo = text_at(m, req, "photo")};
    SinceVersion own;
    Doc *bad = NULL, *v;
    SinceAt at;
    uint64_t n;
    bool is;
    if (!rel) rel = text_at(m, req, "recipe");
    if (!rel) return folder_fail(m, "snap needs path: a recipe or a .glb");
    if (strlen(rel) > 5 && !strcasecmp(rel + strlen(rel) - 5, ".gltf")) return folder_fail(m, "a .gltf lies in several files: snap a .glb, or the recipe");
    if (!with && json_u64(id, &n)) with = SAY("%llu", (unsigned long long)n);
    if (!back && json_u64(to, &n)) back = SAY("%llu", (unsigned long long)n);
    if (json_get(req, "label")->kind != JSON_NULL && !label) label = "0";         // no text: told as below
    if (label && (!*label || strlen(label) > 60 || !strcmp(label, "last") || !strcmp(label, "before") || !strcmp(label, "HEAD") || strspn(label, "0123456789") == strlen(label))) return folder_fail(m, "label is a short name of its own: not last, before, HEAD or a number, which mean other versions");
    if (back) return back_to(m, s, root, rel, back);
    for (size_t i = 0; names->kind == JSON_LIST && i < names->n; i++) if (names->list[i].kind == JSON_TEXT) PUSH(m, how.meant, SAY("%.*s", (int)names->list[i].n, names->list[i].text));
    if (!k->things(k->of, m, &(SinceAt){.root = root, .rel = rel}, &now, &files, &bad)) return bad;
    if (!now.n) return folder_fail(m, SAY("%s makes nothing to keep: no asset has done()", rel));
    if (how.asset && !thing_of(&now, how.asset)) {
        const char *l = "";
        for (size_t i = 0; i < now.n; i++) l = SAY("%s%s%s", l, i ? ", " : "", now.p[i].name);
        return folder_fail(m, SAY("%s has no %s: %s", rel, how.asset, l));
    }
    if (!since_keep(m, root, rel, &files, NULL, false, &own, &why)) return folder_fail(m, why);
    if (!then_of(m, s, root, rel, with, &at, &how.then, &is, &bad)) return bad;
    if (is) {
        if (!k->things(k->of, m, &at, &was, &none, &bad)) return bad;
        const SinceThings x = only_(m, &was, how.asset), y = only_(m, &now, how.asset);
        v = compared(m, s, root, rel, &x, &y, &how, k, threads);
        if (no_(v)) return v;
    } else { v = stuff_doc_object(m); stuff_doc_set(m, v, "first", stuff_doc_true(m, true)); }
    // Named and marked only now: what went wrong above leaves the last look where it was.
    if (keep && !since_keep(m, root, rel, &files, label, true, &own, &why)) return folder_fail(m, why);
    SinceVersions all;
    if (!since_versions(m, root, rel, &all, &why)) return folder_fail(m, why);
    stuff_doc_set(m, v, "now", stuff_doc_text(m, SAY("version %s", since_titled(m, &own))));
    const char *others = since_listed(m, &all, true);
    if (*others && all.n > 1) stuff_doc_set(m, v, "named", stuff_doc_text(m, others));
    return v;
}
