// See snap.h.
#include "review/snap.h"
#include "review/bones.h"
#include "review/measure.h"
#include "ask/look.h"
#include "paint/shelf.h"
#include "render/opts.h"
#include "view/folder.h"
#include <unistd.h>

enum { THUMB = 144, KEPT = 8 };                             // a small picture's side; snapshots of one recipe that are kept
static double short_(float x) { return round((double)x * 1e4) / 1e4; }
/// A name that can be a file's. What is not ASCII stays as it is.
static const char *plain(Mem *m, const char *s, size_t n) {
    Bytes b = {0};
    for (size_t i = 0; i < n; i++) { char c = s[i]; PUSH(m, b, (uint8_t)((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c & 0x80 ? c : '_')); }
    return ask_say(m, "%.*s", (int)b.n, b.n ? (const char *)b.p : "");
}
static const char *of_recipe(Mem *m, const char *rel) {
    size_t n = strlen(rel);
    while (n >= 5 && !memcmp(rel + n - 5, ".star", 5)) n -= 5;
    return plain(m, rel, n);
}
static Doc *three(Mem *m, const float v[3]) { Doc *d = stuff_doc_list(m); for (int k = 0; k < 3; k++) stuff_doc_add(m, d, stuff_doc_real(m, short_(v[k]))); return d; }
SnapPrint snap_print(Mem *m, const BodyOf *b, const char *key, unsigned threads) {
    static const size_t SIZE[2] = {THUMB, THUMB};
    Box3 all = {{{0.f}}, {{0.f}}};
    Doc *d = stuff_doc_object(m), *parts = stuff_doc_list(m);
    if (!mesh_box(b->mesh, &all)) all = (Box3){{{0.f}}, {{0.f}}};
    for (size_t i = 0; i < b->parts.n; i++) {
        const BodyPiece *p = &b->parts.p[i];
        if (!p->tris.n) continue;
        Box3 x = measure_box(b->mesh, &p->tris);
        float mid[3], size[3];
        for (int k = 0; k < 3; k++) { mid[k] = (x.lo.c[k] + x.hi.c[k]) / 2.f; size[k] = x.hi.c[k] - x.lo.c[k]; }
        Doc *l = stuff_doc_list(m);
        stuff_doc_add(m, l, stuff_doc_text(m, p->name));
        stuff_doc_add(m, l, stuff_doc_text(m, p->mat));
        stuff_doc_add(m, l, stuff_doc_whole(m, p->tris.n));
        stuff_doc_add(m, l, three(m, mid));
        stuff_doc_add(m, l, three(m, size));
        stuff_doc_add(m, parts, l);
    }
    stuff_doc_set(m, d, "name", stuff_doc_text(m, b->name));
    stuff_doc_set(m, d, "key", stuff_doc_text(m, key));
    stuff_doc_set(m, d, "tris", stuff_doc_whole(m, b->mesh->corners.n / 3));
    stuff_doc_set(m, d, "lo", three(m, all.lo.c));
    stuff_doc_set(m, d, "hi", three(m, all.hi.c));
    stuff_doc_set(m, d, "parts", parts);
    // A clip as where some of the bones are at five moments of it.
    Doc *clips = stuff_doc_list(m);
    for (size_t i = 0; i < review_clips(b); i++) {
        Doc *l = stuff_doc_list(m);
        float long_;
        const char *is = review_prints(m, b, i, &long_);
        stuff_doc_add(m, l, stuff_doc_text(m, review_clip(b, i)));
        stuff_doc_add(m, l, stuff_doc_real(m, short_(long_)));
        stuff_doc_add(m, l, stuff_doc_text(m, is));
        stuff_doc_add(m, clips, l);
    }
    stuff_doc_set(m, d, "clips", clips);
    SeeCam cam = see_eye(m, b->mesh, 35.f, 14.f, SIZE, 0.9f);
    return (SnapPrint){b->name, d, see_photo(m, b, b->mesh, &cam, SIZE, 2, SEE_LIGHT, threads)};
}
void snap_print_out(Mem *m, Bytes *b, const SnapPrint *p) {
    JsonOut o = json_out(m, false);
    stuff_doc_put(&o, p->said);
    SHELF_LIST(m, b, o.to);
    SHELF_LIST(m, b, p->thumb.px);
}
bool snap_print_in(Mem *m, const Bytes *b, const char *name, const char *key, SnapPrint *out) {
    ShelfRead r = {b->p, b->n};
    Bytes said = {0};
    Rgbas px = {0};
    Json j;
    JsonWrong w;
    if (!SHELF_NEXT(m, &r, said) || !SHELF_NEXT(m, &r, px) || r.n || px.n != THUMB * THUMB || !json_read(m, said.p, said.n, &j, &w)) return false;
    if (!json_is(json_get(&j, "key"), key) || !json_is(json_get(&j, "name"), name)) return false;
    // A part and a clip are lists of so much, and what is made of them reads as much.
    static const struct { const char *of; size_t n; } LISTS[] = {{"parts", 5}, {"clips", 3}};
    for (size_t k = 0; k < sizeof LISTS / sizeof *LISTS; k++) {
        const Json *l = json_get(&j, LISTS[k].of);
        if (l->kind != JSON_LIST) return false;
        for (size_t i = 0; i < l->n; i++) if (l->list[i].kind != JSON_LIST || l->list[i].n != LISTS[k].n) return false;
    }
    *out = (SnapPrint){name, stuff_doc(m, &j), {THUMB, THUMB, px}};
    return true;
}

/// How much of what is seen in either picture is another in the two, from 0 to 1.
static float unlike(const SeePhoto *a, const SeePhoto *b) {
    uint32_t odd = 0, all = 0;
    for (size_t i = 0; i < a->px.n && i < b->px.n; i++) {
        const uint8_t *p = a->px.p[i].c, *q = b->px.p[i].c;
        if (p[3] < 128 && q[3] < 128) continue;
        bool is = (p[3] < 128) != (q[3] < 128);
        for (int k = 0; k < 3; k++) is = is || abs(p[k] - q[k]) > 14;
        all++;
        odd += is;
    }
    return (float)odd / (float)(all ? all : 1);
}
/// A key that was read ends where its length says, not with a zero.
static const Doc *under(const Doc *d, const DocPart *p) { for (size_t i = 0; i < d->of.n; i++) if (d->of.p[i].len == p->len && !memcmp(d->of.p[i].key, p->key, p->len)) return d->of.p[i].is; return NULL; }
static bool alike(const Doc *a, const Doc *b) {
    if (!a || !b) return (!a || a->kind == JSON_NULL) && (!b || b->kind == JSON_NULL);
    if (a->kind != b->kind) return false;
    if (a->kind == JSON_TEXT || a->kind == JSON_NUMBER) return a->n == b->n && !memcmp(a->text, b->text, a->n);
    if (a->kind != JSON_LIST && a->kind != JSON_OBJECT) return true;
    if (a->of.n != b->of.n) return false;
    for (size_t i = 0; i < a->of.n; i++) if (!alike(a->of.p[i].is, a->kind == JSON_LIST ? b->of.p[i].is : under(b, &a->of.p[i]))) return false;
    return true;
}
static float num(const Doc *v, size_t k) { double x = 0.; stuff_doc_f64(stuff_doc_at(v, k), &x); return (float)x; }
static const char *word(Mem *m, const Doc *d) { return stuff_doc_is(d, JSON_TEXT) ? ask_say(m, "%.*s", (int)d->n, d->text) : ""; }
static const char *written(Mem *m, const Doc *d) { if (!d) return "null"; Bytes b = folder_text(m, d); return ask_say(m, "%.*s", (int)b.n, (const char *)b.p); }
static const char *cm(Mem *m, float x) { return measure_text(m, measure_cm(x)); }
/// The first of a list's lists that begins with the same.
static const Doc *found(const Doc *l, const Doc *name) {
    for (size_t i = 0; stuff_doc_is(l, JSON_LIST) && i < l->of.n; i++) if (alike(stuff_doc_at(l->of.p[i].is, 0), name)) return l->of.p[i].is;
    return NULL;
}
static size_t many(const Doc *l) { return stuff_doc_is(l, JSON_LIST) ? l->of.n : 0; }
/// What of one list the other has not: the first few by name, NULL for none.
static const char *lacking(Mem *m, const Doc *in, const Doc *from) {
    BodyNames v = {0};
    const char *out = "";
    for (size_t i = 0; i < many(in); i++) { const Doc *n = stuff_doc_at(in->of.p[i].is, 0); if (!found(from, n)) PUSH(m, v, word(m, n)); }
    if (!v.n) return NULL;
    for (size_t i = 0; i < (v.n > 4 ? 3 : v.n); i++) out = ask_say(m, "%s%s%s", out, i ? ", " : "", v.p[i]);
    return v.n > 4 ? ask_say(m, "%s and %zu more", out, v.n - 3) : out;
}
typedef struct { float by; const char *say; } Moved;
LIST(Moved, Moveds);
/// What is another between two prints of one thing, in words; NULL for nothing.
static const char *told(Mem *m, const Doc *a, const Doc *b, float unlike_) {
    static const char *const WAYS[] = {"wide", "deep", "high"};
    const char *out = NULL;
#define SAY_IT(...) do { const char *w_ = ask_say(m, __VA_ARGS__); out = out ? ask_say(m, "%s; %s", out, w_) : w_; } while (0)
    float x[3], y[3], all = 1e-6f;
    for (size_t k = 0; k < 3; k++) {
        x[k] = num(stuff_doc_get(a, "hi"), k) - num(stuff_doc_get(a, "lo"), k);
        y[k] = num(stuff_doc_get(b, "hi"), k) - num(stuff_doc_get(b, "lo"), k);
    }
    for (size_t k = 0; k < 6; k++) all = mostf(all, k < 3 ? x[k] : y[k - 3]);
    for (size_t k = 0; k < 3; k++) if (fabsf(x[k] - y[k]) > all * 0.003f) SAY_IT("%s to %s cm %s", cm(m, x[k]), cm(m, y[k]), WAYS[k]);
    if (!alike(stuff_doc_get(a, "tris"), stuff_doc_get(b, "tris"))) SAY_IT("%s to %s triangles", written(m, stuff_doc_get(a, "tris")), written(m, stuff_doc_get(b, "tris")));
    const Doc *pa = stuff_doc_get(a, "parts"), *pb = stuff_doc_get(b, "parts"), *ca = stuff_doc_get(a, "clips"), *cb = stuff_doc_get(b, "clips");
    const char *gone = lacking(m, pa, pb), *new_ = lacking(m, pb, pa);
    if (gone) SAY_IT("gone: %s", gone);
    if (new_) SAY_IT("new: %s", new_);
    Moveds moved = {0};
    for (size_t i = 0; i < many(pa); i++) {
        const Doc *p = pa->of.p[i].is, *q = found(pb, stuff_doc_at(p, 0));
        if (!q) continue;
        const char *name = word(m, stuff_doc_at(p, 0));
        const Doc *at = stuff_doc_at(p, 3), *to = stuff_doc_at(q, 3);
        float d = len(sub(v3(num(at, 0), num(at, 1), num(at, 2)), v3(num(to, 0), num(to, 1), num(to, 2)))), g = 0.f;
        // Of two as large the last.
        for (size_t k = 0; k < 3; k++) { float is = num(stuff_doc_at(q, 4), k) - num(stuff_doc_at(p, 4), k); if (!k || rank(fabsf(is)) >= rank(fabsf(g))) g = is; }
        if (fabsf(g) > all * 0.004f) PUSH(m, moved, ((Moved){fabsf(g), ask_say(m, "%s is %s cm %s", name, cm(m, fabsf(g)), g > 0.f ? "larger" : "smaller")}));
        else if (d > all * 0.004f) PUSH(m, moved, ((Moved){d, ask_say(m, "%s moved %s cm", name, cm(m, d))}));
        if (!alike(stuff_doc_at(p, 1), stuff_doc_at(q, 1))) PUSH(m, moved, ((Moved){all, ask_say(m, "%s is %s now, not %s", name, word(m, stuff_doc_at(q, 1)), word(m, stuff_doc_at(p, 1)))}));
    }
    // The four largest; of those as large, the first.
    for (size_t k = 0; k < 4 && k < moved.n; k++) {
        size_t best = 0;
        while (!moved.p[best].say) best++;
        for (size_t i = best + 1; i < moved.n; i++) if (moved.p[i].say && rank(moved.p[i].by) > rank(moved.p[best].by)) best = i;
        SAY_IT("%s", moved.p[best].say);
        moved.p[best].say = NULL;
    }
    for (size_t i = 0; i < many(ca); i++) {
        const Doc *c = ca->of.p[i].is, *d = found(cb, stuff_doc_at(c, 0));
        const char *name = word(m, stuff_doc_at(c, 0));
        if (!d) SAY_IT("clip %s gone", name);
        else if (!alike(stuff_doc_at(c, 1), stuff_doc_at(d, 1))) SAY_IT("clip %s %s to %s s", name, written(m, stuff_doc_at(c, 1)), written(m, stuff_doc_at(d, 1)));
        else if (!alike(stuff_doc_at(c, 2), stuff_doc_at(d, 2))) SAY_IT("clip %s moves otherwise", name);
    }
    for (size_t i = 0; i < many(cb); i++) if (!found(ca, stuff_doc_at(cb->of.p[i].is, 0))) SAY_IT("clip %s new", word(m, stuff_doc_at(cb->of.p[i].is, 0)));
    if (!out) {
        if (unlike_ < 0.002f) return NULL;
        out = "its look only";
    }
    SAY_IT("%d%% of its picture", (int)mostf(roundf(unlike_ * 100.f), 1.f));
#undef SAY_IT
    return out;
}

/// One line of what changed: whether nobody meant it, how much, what is said, and before and after, where it is in both.
typedef struct { bool stray; float by; Doc *say; const char *name; const SnapPrint *a, *b; } Row;
LIST(Row, Rows);
static bool before(const Row *a, const Row *b) { return a->stray != b->stray ? a->stray : rank(a->by) > rank(b->by); }
static bool among_(const BodyNames *l, const char *n) { for (size_t i = 0; i < l->n; i++) if (!strcmp(l->p[i], n)) return true; return false; }
static const SnapPrint *named(const SnapPrints *l, const char *n) { for (size_t i = 0; i < l->n; i++) if (!strcmp(l->p[i].name, n)) return &l->p[i]; return NULL; }
static Doc *change(Mem *m, const char *of, const char *what) { Doc *d = stuff_doc_object(m); stuff_doc_set(m, d, "of", stuff_doc_text(m, of)); stuff_doc_set(m, d, "change", stuff_doc_text(m, what)); return d; }
Doc *snap_changes(Mem *m, const char *root, const char *rel, const SnapPrints *then, const SnapPrints *now, const BodyNames *meant) {
    Rows rows = {0};
    size_t same = 0;
    for (size_t i = 0; i < then->n; i++) {
        const SnapPrint *a = &then->p[i], *b = named(now, a->name);
        if (!b) { PUSH(m, rows, ((Row){true, 1.f, change(m, a->name, "gone"), a->name, NULL, NULL})); continue; }
        if (alike(stuff_doc_get(a->said, "key"), stuff_doc_get(b->said, "key"))) { same++; continue; }
        float d = unlike(&a->thumb, &b->thumb);
        const char *t = told(m, a->said, b->said, d);
        if (!t) { same++; continue; }
        bool stray = meant->n && !among_(meant, a->name);
        Doc *v = change(m, a->name, t);
        if (stray) stuff_doc_set(m, v, "not_meant", stuff_doc_true(m, true));
        PUSH(m, rows, ((Row){stray, d, v, a->name, a, b}));
    }
    for (size_t i = 0; i < now->n; i++) if (!named(then, now->p[i].name)) PUSH(m, rows, ((Row){false, 0.f, change(m, now->p[i].name, "new"), now->p[i].name, NULL, NULL}));
    for (size_t i = 1; i < rows.n; i++) { Row r = rows.p[i]; size_t j = i; for (; j && before(&r, &rows.p[j - 1]); j--) rows.p[j] = rows.p[j - 1]; rows.p[j] = r; }
    Doc *v = stuff_doc_object(m), *list = stuff_doc_list(m), *still = stuff_doc_list(m);
    for (size_t i = 0; i < rows.n && i < 16; i++) stuff_doc_add(m, list, rows.p[i].say);
    stuff_doc_set(m, v, "same", stuff_doc_whole(m, same));
    stuff_doc_set(m, v, "changed", list);
    if (rows.n > 16) stuff_doc_set(m, v, "more", stuff_doc_whole(m, rows.n - 16));
    for (size_t i = 0; i < meant->n; i++) { size_t k = 0; while (k < rows.n && strcmp(rows.p[k].name, meant->p[i])) k++; if (k == rows.n) stuff_doc_add(m, still, stuff_doc_text(m, meant->p[i])); }
    if (still->of.n) stuff_doc_set(m, v, "meant_and_same", still);
    Rows shown = {0};
    for (size_t i = 0; i < rows.n && shown.n < 6; i++) if (rows.p[i].a) PUSH(m, shown, rows.p[i]);
    if (!shown.n) return v;
    size_t cell = THUMB * 2 + 5;
    SeePaper p = see_paper(m, (shown.n < 3 ? shown.n : 3) * cell - 3, (shown.n + 2) / 3 * (THUMB + 11) - 2);
    for (size_t i = 0; i < shown.n; i++) {
        size_t x = i % 3 * cell, y = i / 3 * (THUMB + 11);
        Bytes up = {0};
        for (const char *c = shown.p[i].name; *c; c++) PUSH(m, up, (uint8_t)(*c >= 'a' && *c <= 'z' ? *c - 32 : *c));
        see_say(&p, ask_say(m, "%.*s BEFORE", (int)up.n, up.n ? (const char *)up.p : ""), (int64_t)x + 1, (int64_t)y + 1, 1, (Rgba){{232, 234, 238, 255}});
        see_say(&p, "AFTER", (int64_t)(x + THUMB) + 3, (int64_t)y + 1, 1, (Rgba){{232, 234, 238, 255}});
        for (size_t k = 0; k < 2; k++) {
            see_fill(&p, x + k * (THUMB + 2), y + 9, THUMB, THUMB, (Rgba){{58, 60, 66, 255}});
            see_put(&p, k ? &shown.p[i].b->thumb : &shown.p[i].a->thumb, x + k * (THUMB + 2), y + 9);
        }
    }
    const char *out = ask_say(m, ".relay-art/snap/%s.png", of_recipe(m, rel)), *why;
    Bytes png = see_png(m, &p);
    if (!folder_write(m, root, out, png.p, png.n, &why)) return folder_fail(m, why);
    stuff_doc_set(m, v, "path", stuff_doc_text(m, out));
    stuff_doc_set(m, v, "tokens", stuff_doc_whole(m, see_tokens(&p)));
    return v;
}

static bool says_no(const Doc *d) { return stuff_doc_is(stuff_doc_get(d, "ok"), JSON_FALSE); }
static const char *folder_of(Mem *m, const char *rel) { return ask_say(m, ".relay-art/snap/%s", of_recipe(m, rel)); }
/// The snapshots there are of a recipe, oldest first; none where the file is none.
static bool snaps(Mem *m, const char *root, const char *rel, Doc **out, const char **why) {
    Json j;
    bool is;
    *out = stuff_doc_list(m);
    if (!folder_json(m, root, ask_say(m, "%s/snaps.json", folder_of(m, rel)), true, &j, &is, why)) return false;
    if (is) *out = stuff_doc(m, &j);
    return true;
}
static const char *thumb_of(Mem *m, const char *rel, const Doc *id, const Doc *name) { const char *n = word(m, name); return ask_say(m, "%s/%s-%s.png", folder_of(m, rel), written(m, id), plain(m, n, strlen(n))); }
static SnapPrints kept(Mem *m, const char *root, const char *rel, const Doc *snap) {
    SnapPrints out = {0};
    const Doc *things = stuff_doc_get(snap, "things");
    for (size_t i = 0; i < many(things); i++) {
        Doc *t = things->of.p[i].is;
        const Doc *name = stuff_doc_get(t, "name");
        const char *why;
        Bytes b;
        Picture p;
        if (!stuff_doc_is(name, JSON_TEXT)) continue;
        SnapPrint one = {word(m, name), t, {THUMB, THUMB, {0}}};
        SIZED(m, one.thumb.px, THUMB * THUMB);
        FILL(one.thumb.px, ((Rgba){{0, 0, 0, 0}}));
        if (folder_read(m, root, thumb_of(m, rel, stuff_doc_get(snap, "id"), name), &b, &why) && look_picture(m, b.p, b.n, &p, &why) && p.wide == THUMB && p.high == THUMB) copy(one.thumb.px.p, p.px, THUMB * THUMB * sizeof(Rgba));
        PUSH(m, out, one);
    }
    return out;
}
static bool now_(Mem *m, const char *root, const char *rel, const SnapMaker *k, SnapPrints *out, Doc **bad) {
    Bytes b;
    const char *why;
    if (!folder_read(m, root, rel, &b, &why)) { *bad = folder_fail(m, why); return false; }
    return k->prints(k->of, m, rel, (Text){(const char *)b.p, b.n}, out, bad);
}
Doc *snap_since(Mem *m, Star *s, const char *root, const char *rel, const char *with, const BodyNames *meant, const SnapMaker *k) {
    SnapPrints now = {0}, then = {0};
    Doc *bad = NULL, *all;
    const char *why;
    if (!now_(m, root, rel, k, &now, &bad)) return bad;
    if (!strcmp(with, "HEAD")) {
        Text was;
        if (!snap_head(m, root, rel, &was, &why)) return folder_fail(m, why);
        if (!k->prints(k->of, m, rel, was, &then, &bad)) return bad;
    } else {
        if (!snaps(m, root, rel, &all, &why)) return folder_fail(m, why);
        const Doc *one = NULL;
        // Its number, with a sign or zeros before it if one likes.
        const char *digits = with + (*with == '+');
        while (*digits == '0' && digits[1]) digits++;
        for (size_t i = all->of.n; i && !one; i--) {
            const Doc *x = all->of.p[i - 1].is, *label = stuff_doc_get(x, "label");
            uint64_t id;
            if (!strcmp(with, "last") || (stuff_doc_is(label, JSON_TEXT) && !strcmp(word(m, label), with)) || (stuff_doc_u64(stuff_doc_get(x, "id"), &id) && !strcmp(ask_say(m, "%llu", (unsigned long long)id), digits))) one = x;
        }
        if (!one && !all->of.n) return folder_fail(m, ask_say(m, "%s has no snapshot yet: art_snap(path) before the edit, or against=\"HEAD\"", rel));
        if (!one) {
            Text q = opts_quoted(s, (Text){with, strlen(with)});
            why = ask_say(m, "no snapshot %.*s: ", (int)q.n, q.p);
            for (size_t i = 0; i < all->of.n; i++) { const Doc *x = all->of.p[i].is, *l = stuff_doc_get(x, "label"); why = ask_say(m, "%s%s%s", why, i ? ", " : "", stuff_doc_is(l, JSON_TEXT) ? word(m, l) : written(m, stuff_doc_get(x, "id"))); }
            return folder_fail(m, why);
        }
        then = kept(m, root, rel, one);
    }
    Doc *v = snap_changes(m, root, rel, &then, &now, meant);
    if (!says_no(v)) stuff_doc_set(m, v, "against", stuff_doc_text(m, with));
    return v;
}
static const char *text_at(Mem *m, const Json *req, const char *k) { const Json *j = json_get(req, k); return j && j->kind == JSON_TEXT ? ask_say(m, "%.*s", (int)j->n, j->text) : NULL; }
static Doc *keep_(Mem *m, const char *root, const char *rel, const char *label, SnapPrints now, Doc *v);
Doc *snap_call(Mem *m, Star *s, const char *root, const Json *req, const SnapMaker *k) {
    const char *rel = text_at(m, req, "path"), *with = text_at(m, req, "against"), *label = text_at(m, req, "label"), *why;
    const Json *names = json_get(req, "meant"), *keep = json_get(req, "keep");
    BodyNames meant = {0};
    SnapPrints now = {0};
    Bytes text;
    Doc *all, *bad = NULL, *v;
    int held;
    if (!rel) rel = text_at(m, req, "recipe");
    if (!rel) return folder_fail(m, "snap needs path: a recipe");
    if (folder_figure(rel)) return folder_fail(m, "snap keeps what a recipe makes; a file is its own copy");
    for (size_t i = 0; names && names->kind == JSON_LIST && i < names->n; i++) if (names->list[i].kind == JSON_TEXT) PUSH(m, meant, ask_say(m, "%.*s", (int)names->list[i].n, names->list[i].text));
    if (!folder_read(m, root, rel, &text, &why) || !snaps(m, root, rel, &all, &why)) return folder_fail(m, why);
    if (!with && all->of.n) with = "last";
    if (with) { v = snap_since(m, s, root, rel, with, &meant, k); if (says_no(v)) return v; }
    else { v = stuff_doc_object(m); stuff_doc_set(m, v, "first", stuff_doc_true(m, true)); }
    if (keep && keep->kind == JSON_FALSE) return v;
    if (!now_(m, root, rel, k, &now, &bad)) return bad;
    if (!now.n) return folder_fail(m, ask_say(m, "%s makes nothing to keep: no asset has done()", rel));
    // Two at once: the second reads what the first wrote.
    if (!folder_hold(m, root, ask_say(m, "%s/snaps.json", folder_of(m, rel)), &held, &why)) return folder_fail(m, why);
    v = keep_(m, root, rel, label, now, v);
    folder_let(held);
    return v;
}
static Doc *keep_(Mem *m, const char *root, const char *rel, const char *label, SnapPrints now, Doc *v) {
    const char *why;
    Doc *all, *things = stuff_doc_list(m), *was = NULL, *one = stuff_doc_object(m);
    if (!snaps(m, root, rel, &all, &why)) return folder_fail(m, why);
    for (size_t i = 0; i < now.n; i++) stuff_doc_add(m, things, now.p[i].said);
    // Nothing is another: the last one stays, and its label may change.
    uint64_t id = 0, last;
    const Doc *end = all->of.n ? all->of.p[all->of.n - 1].is : NULL;
    bool known = stuff_doc_u64(stuff_doc_get(end, "id"), &last);
    if (end && known && alike(stuff_doc_get(end, "things"), things)) { id = last; was = stuff_doc_get(end, "label"); all->of.n--; }
    else id = (known ? last : 0) + 1;
    Doc *number = stuff_doc_whole(m, id);
    for (size_t i = 0; i < now.n; i++) {
        Bytes png = see_clear(m, &now.p[i].thumb);
        if (!folder_write(m, root, thumb_of(m, rel, number, stuff_doc_get(now.p[i].said, "name")), png.p, png.n, &why)) return folder_fail(m, why);
    }
    stuff_doc_set(m, one, "id", number);
    stuff_doc_set(m, one, "label", label ? stuff_doc_text(m, label) : was ? was : stuff_doc_none(m));
    stuff_doc_set(m, one, "things", things);
    stuff_doc_add(m, all, one);
    size_t old = all->of.n > KEPT ? all->of.n - KEPT : 0;
    for (size_t i = 0; i < old; i++) {
        const Doc *x = all->of.p[i].is, *l = stuff_doc_get(x, "things");
        const char *real_;
        for (size_t t = 0; t < many(l); t++) if (folder_inside(m, root, thumb_of(m, rel, stuff_doc_get(x, "id"), stuff_doc_get(l->of.p[t].is, "name")), &real_, &why)) unlink(real_);
    }
    Doc *left = stuff_doc_list(m), *said = stuff_doc_object(m);
    for (size_t i = old; i < all->of.n; i++) stuff_doc_add(m, left, all->of.p[i].is);
    Bytes b = folder_text(m, left);
    if (!folder_write(m, root, ask_say(m, "%s/snaps.json", folder_of(m, rel)), b.p, b.n, &why)) return folder_fail(m, why);
    stuff_doc_set(m, said, "id", number);
    stuff_doc_set(m, said, "things", stuff_doc_whole(m, now.n));
    stuff_doc_set(m, v, "kept", said);
    return v;
}
