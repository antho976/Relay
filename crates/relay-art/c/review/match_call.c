// See match.h.
#include "review/match_in.h"
#include "review/measure.h"
#include "view/folder.h"
#include "view/view.h"
#include "other/blake3/blake3.h"
#include <stdio.h>

static const char VERSION[] = "relay-art 306";              // ENGINE_VERSION
static const char *text_at(Mem *m, const Json *req, const char *k) { const Json *j = json_get(req, k); return j && j->kind == JSON_TEXT ? ask_say(m, "%.*s", (int)j->n, j->text) : NULL; }
static bool list_of(const Doc *d) { return stuff_doc_is(d, JSON_LIST); }
static size_t many(const Doc *d) { return list_of(d) ? d->of.n : 0; }
/// What is under a key of an object that was read: such a key ends where its length says.
static const Doc *under_n(const Doc *d, const char *key, size_t n) {
    if (stuff_doc_is(d, JSON_OBJECT)) for (size_t i = 0; i < d->of.n; i++) if (d->of.p[i].len == n && !memcmp(d->of.p[i].key, key, n)) return d->of.p[i].is;
    return NULL;
}
static const Doc *under(const Doc *d, const char *key) { return under_n(d, key, strlen(key)); }
/// Nothing there is as null is.
static bool alike(const Doc *a, const Doc *b) {
    if (!a || !b) return (!a || a->kind == JSON_NULL) && (!b || b->kind == JSON_NULL);
    if (a->kind != b->kind) return false;
    if (a->kind == JSON_TEXT || a->kind == JSON_NUMBER) return a->n == b->n && !memcmp(a->text, b->text, a->n);
    if (a->kind != JSON_LIST && a->kind != JSON_OBJECT) return true;
    if (a->of.n != b->of.n) return false;
    for (size_t i = 0; i < a->of.n; i++) {
        const DocPart *p = &a->of.p[i];
        const Doc *q = a->kind == JSON_LIST ? b->of.p[i].is : under_n(b, p->key, p->len);
        if (!q || !alike(p->is, q)) return false;
    }
    return true;
}
/// A whole number, with a sign or without; false for any other.
static bool int_of(const Doc *d, int64_t *out) {
    uint64_t u = 0;
    if (!stuff_doc_is(d, JSON_NUMBER) || !d->n) return false;
    bool minus = d->text[0] == '-';
    for (size_t i = minus; i < d->n; i++) { unsigned c = (unsigned)d->text[i] - '0'; if (c > 9 || u > (UINT64_MAX - c) / 10) return false; u = u * 10 + c; }
    if ((minus && d->n == 1) || u > (uint64_t)INT64_MAX + minus) return false;
    *out = minus ? (int64_t)(0 - u) : (int64_t)u;
    return true;
}
static int64_t less(int64_t a, int64_t b) { return (int64_t)((uint64_t)a - (uint64_t)b); }
static Doc *say_int(Mem *m, int64_t x) { Json j = {.kind = JSON_NUMBER, .text = ask_say(m, "%lld", (long long)x)}; j.n = strlen(j.text); return stuff_doc(m, &j); }
static const char *hash12(Mem *m, const Bytes *b) {
    blake3_hasher h;
    uint8_t s[6];
    blake3_hasher_init(&h);
    blake3_hasher_update(&h, b->p, b->n);
    blake3_hasher_finalize(&h, s, sizeof s);
    return ask_say(m, "%02x%02x%02x%02x%02x%02x", s[0], s[1], s[2], s[3], s[4], s[5]);
}
/// A file name of its own for each thing matched. What is not ASCII stays as it is.
static const char *for_file(Mem *m, const char *s) {
    Bytes b = {0};
    for (; *s; s++) PUSH(m, b, (uint8_t)((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || *s == '_' || *s == '-' || *s & 0x80 ? *s : '_'));
    PUSH(m, b, 0);
    return (const char *)b.p;
}
/// The name of a path without its folders and its ending.
static const char *stem_of(Mem *m, const char *path) {
    size_t n = strlen(path);
    for (;;) { if (n > 1 && path[n - 1] == '/') n--; else if (n > 2 && path[n - 1] == '.' && path[n - 2] == '/') n -= 2; else break; }
    size_t a = n;
    while (a && path[a - 1] != '/') a--;
    size_t dot_ = n;
    while (dot_ > a && path[dot_ - 1] != '.') dot_--;
    return ask_say(m, "%.*s", (int)((dot_ > a + 1 ? dot_ - 1 : n) - a), path + a);
}
static bool aim_of(const Doc *v, AimCam *out) {
    float a[7];
    size_t n = 0;
    double x;
    for (size_t i = 0; i < many(v); i++) if (stuff_doc_f64(v->of.p[i].is, &x)) { if (n < 7) a[n] = (float)x; n++; }
    if (n != 7) return false;
    *out = (AimCam){a[0], a[1], a[2], a[3], a[4], {a[5], a[6]}};
    return true;
}
static bool cut_of(Mem *m, const char *rel, const Bytes *file, const Json *says, const Bytes *mask, unsigned threads, PlateOf *p, CutOf *c, Doc **bad) {
    const char *why;
    if (snap_read(m, file->p, file->n, 1280, threads, p, &why) && subject_of(m, p, says, mask ? mask->p : NULL, mask ? mask->n : 0, threads, c, &why)) return true;
    *bad = folder_fail(m, ask_say(m, "%s: %s", rel, why));
    return false;
}

// ---- what got better and worse since another look at the same thing
typedef struct { int64_t by; const char *text; } Moved;
LIST(Moved, Moveds);
static bool fault_at(const Doc *v, size_t i, const Doc **key, const Doc **text) {
    const Doc *f = under(under(v, "kept"), "faults"), *x = i < many(f) ? f->of.p[i].is : NULL;
    *key = stuff_doc_at(x, 0);
    *text = stuff_doc_at(x, 1);
    return stuff_doc_is(*key, JSON_TEXT) && stuff_doc_is(*text, JSON_TEXT);
}
/// The first four faults of one that the other has not, and the four largest changes after them.
static void changed(Mem *m, Doc *out, const char *name, const char *what, const Doc *of, const Doc *not_in, Moveds *zones) {
    Doc *l = stuff_doc_list(m);
    const Doc *k, *t, *k2, *t2;
    for (size_t i = 0; i < many(under(under(of, "kept"), "faults")) && l->of.n < 4; i++) {
        size_t j = 0, n = many(under(under(not_in, "kept"), "faults"));
        if (!fault_at(of, i, &k, &t)) continue;
        while (j < n && !(fault_at(not_in, j, &k2, &t2) && alike(k, k2))) j++;
        if (j == n) stuff_doc_add(m, l, stuff_doc_text(m, ask_say(m, "%s: %.*s", what, (int)t->n, t->text)));
    }
    for (size_t i = 1; i < zones->n; i++) { Moved x = zones->p[i]; size_t j = i; for (; j && x.by > zones->p[j - 1].by; j--) zones->p[j] = zones->p[j - 1]; zones->p[j] = x; }
    for (size_t i = 0; i < zones->n && i < 4; i++) stuff_doc_add(m, l, stuff_doc_text(m, zones->p[i].text));
    if (l->of.n) stuff_doc_set(m, out, name, l);
}
static Doc *since(Mem *m, const Doc *now, const Doc *then) {
    static const char *const SCORES[5] = {"all", "shape", "colour", "detail", "light"}, *const WHAT[2] = {"colour", "detail"};
    Doc *by = stuff_doc_object(m), *out = stuff_doc_object(m);
    Moveds up = {0}, down = {0};
    for (int i = 0; i < 5; i++) {
        int64_t a = 0, b = 0;
        int_of(under(under(now, "score"), SCORES[i]), &a);
        int_of(under(under(then, "score"), SCORES[i]), &b);
        if (a != b) stuff_doc_set(m, by, SCORES[i], say_int(m, less(a, b)));
    }
    const Doc *zones = under(under(now, "kept"), "zones"), *old = under(under(then, "kept"), "zones");
    if (stuff_doc_is(zones, JSON_OBJECT)) for (size_t i = 0; i < zones->of.n; i++) for (size_t k = 0; k < 2; k++) {
        const DocPart *p = &zones->of.p[i];
        int64_t a, b;
        if (!int_of(stuff_doc_at(p->is, k), &a) || !int_of(stuff_doc_at(under_n(old, p->key, p->len), k), &b)) continue;
        int64_t d = less(a, b);
        if (d >= 8) PUSH(m, up, ((Moved){d, ask_say(m, "%.*s %s +%lld", (int)p->len, p->key, WHAT[k], (long long)d)}));
        else if (d <= -8) PUSH(m, down, ((Moved){less(0, d), ask_say(m, "%.*s %s %lld", (int)p->len, p->key, WHAT[k], (long long)d)}));
    }
    stuff_doc_set(m, out, "score", by);
    changed(m, out, "better", "gone", then, now, &up);
    changed(m, out, "worse", "new", now, then, &down);
    return out;
}

/// The looks kept of a thing, or none; NULL where there are some that cannot be read.
static Doc *looks_of(Mem *m, const char *root, const char *file, Doc **all, const char **why) {
    Json j;
    bool is;
    *all = NULL;
    if (!folder_json(m, root, file, false, &j, &is, why)) return NULL;
    if (is) *all = stuff_doc(m, &j);
    const Doc *l = under(*all, "looks");
    if (list_of(l)) for (size_t i = 0; i < (*all)->of.n; i++) if ((*all)->of.p[i].is == l) return (*all)->of.p[i].is;
    Doc *none = stuff_doc_list(m);
    *all = stuff_doc_object(m);
    stuff_doc_set(m, *all, "looks", none);
    return none;
}
static Doc *beside_last(Mem *m, const char *root, const Json *req, const char *rel, const char *name, const char *kept, MatchOf o, const Doc *own, const Doc *with);
Doc *match_call(Mem *m, Star *s, const char *root, const Json *req, const MatchMaker *k, unsigned threads) {
    static const char *const HANGS[9] = {"box", "polygon", "mask", "landmarks", "turn", "tilt", "lens", "clip", "time"};
    const char *rel = text_at(m, req, "reference"), *mask = text_at(m, req, "mask"), *mine = text_at(m, req, "mine"), *why, *name, *of;
    Bytes file, masked;
    PlateOf plate;
    CutOf cut;
    Doc *bad = NULL, *all;
    MatchOf o;
    if (!rel) return folder_fail(m, "match needs reference: a picture in the worktree");
    if (!folder_read(m, root, rel, &file, &why) || (mask && !folder_read(m, root, mask, &masked, &why))) return folder_fail(m, why);
    if (!cut_of(m, rel, &file, req, mask ? &masked : NULL, threads, &plate, &cut, &bad)) return bad;
    Doc *with = stuff_doc_text(m, hash12(m, &file)), *asked = stuff_doc_list(m);
    // What of the request the camera hangs on, and which way of looking this is.
    for (int i = 0; i < 9; i++) { const Json *j = json_get(req, HANGS[i]); stuff_doc_add(m, asked, j ? stuff_doc(m, j) : stuff_doc_none(m)); }
    stuff_doc_add(m, asked, stuff_doc_text(m, VERSION));
    if (mine) {
        static const Json none = {.kind = JSON_NULL};
        const Json *says = json_get(req, "mine_says");
        Bytes own;
        PlateOf p;
        CutOf c;
        if (!folder_read(m, root, mine, &own, &why)) return folder_fail(m, why);
        if (!cut_of(m, mine, &own, says ? says : &none, NULL, threads, &p, &c, &bad)) return bad;
        name = stem_of(m, mine);
        o = match_pictures(m, &p, &c, &plate, &cut, threads);
        of = hash12(m, &own);
    } else {
        const char *path = text_at(m, req, "path"), *thing = text_at(m, req, "asset");
        BriefBody b;
        Aimed known;
        AimCam before;
        MatchAsked a = {.says = req};
        if (!path) path = text_at(m, req, "recipe");
        if (!path) return folder_fail(m, "match needs what is yours: path (a recipe or a .glb) and asset, or mine (a finished picture)");
        if (!thing) thing = text_at(m, req, "figure");
        if (!k->thing(k->of, m, path, thing, &b, &bad)) return bad;
        name = b.body->name;
        of = ask_say(m, "%.12s", b.key);
        // Another look at the same reference, asked the same: with the same camera, as far as may be.
        const Doc *last = looks_of(m, root, ask_say(m, ".relay-art/match/%s.json", for_file(m, name)), &all, &why), *own = stuff_doc_text(m, of);
        if (!last) return folder_fail(m, why);
        bool first = true;
        for (size_t i = last->of.n; i; i--) {
            const Doc *x = last->of.p[i - 1].is, *kept = under(x, "kept"), *two = under(kept, "other");
            double worse;
            if (!alike(under(x, "reference"), with) || !under(kept, "asked") || !alike(under(kept, "asked"), asked)) continue;
            if (first && aim_of(under(kept, "aim"), &before)) a.before = &before;
            first = false;
            if (!alike(under(x, "of"), own)) continue;
            known = (Aimed){0};
            if (aim_of(under(kept, "aim"), &known.aim)) a.known = &known;
            if (many(two) > 1 && aim_of(two->of.p[0].is, &known.other) && stuff_doc_f64(two->of.p[1].is, &worse)) { known.is = true; known.worse = (float)worse; }
            break;
        }
        if (!match_body(m, s, b.body, &plate, &cut, &a, threads, &o, &why)) return folder_fail(m, why);
        stuff_doc_set(m, stuff_doc_get(o.said, "kept"), "asked", asked);
    }
    Doc *own = stuff_doc_text(m, of);
    stuff_doc_set(m, o.said, "of", own);
    stuff_doc_set(m, o.said, "reference", with);
    const char *kept = ask_say(m, ".relay-art/match/%s.json", for_file(m, name));
    // Two at once: the second reads what the first wrote.
    int held;
    if (!folder_hold(m, root, kept, &held, &why)) return folder_fail(m, why);
    Doc *v = beside_last(m, root, req, rel, name, kept, o, own, with);
    folder_let(held);
    return v;
}
/// Which look at a thing this one is told beside: the one `against` names, or the last of another build at the same reference. False: `bad`.
static bool then_of(Mem *m, const Json *req, const char *name, const Doc *looks, const Doc *own, const Doc *with, const Doc **then, Doc **bad) {
    const Doc *against = NULL;
    const Json *asks = json_get(req, "against");
    if (asks) against = stuff_doc(m, asks);
    *then = NULL;
    if (against && stuff_doc_u64(against, &(uint64_t){0})) {
        for (size_t i = 0; i < looks->of.n && !*then; i++) if (alike(under(looks->of.p[i].is, "id"), against)) *then = looks->of.p[i].is;
        if (!*then) {
            const char *there = "";
            for (size_t i = 0; i < looks->of.n; i++) { const Doc *x = under(looks->of.p[i].is, "id"); Bytes t = {0}; if (x) t = folder_text(m, x); there = ask_say(m, "%s%s%.*s", there, i ? ", " : "", x ? (int)t.n : 4, x ? (const char *)t.p : "null"); }
            return *bad = folder_fail(m, ask_say(m, "no match %.*s of %s; there are %s", (int)against->n, against->text, name, there)), false;
        }
    } else if (against && against->kind != JSON_FALSE && against->kind != JSON_NULL) return *bad = folder_fail(m, "against is the id of an earlier match (its answer says it), or false"), false;
    else if (!against || against->kind == JSON_NULL) for (size_t i = looks->of.n; i && !*then; i--) { const Doc *l = looks->of.p[i - 1].is; if (alike(under(l, "reference"), with) && !alike(under(l, "of"), own)) *then = l; }
    return true;
}
/// Puts a look with the others of its thing, in the place of the same one if there is one, and gives it its number; the last twelve stay.
static void put_look(Mem *m, Doc *looks, Doc *said, const char *rel, const Doc *own, const Doc *with) {
    uint64_t id = 0;
    // The highest there is, not the last one's: a look asked again goes to the end with its old number, and the next would get one that is taken.
    for (size_t i = 0; i < looks->of.n; i++) { uint64_t x; if (stuff_doc_u64(under(looks->of.p[i].is, "id"), &x) && x > id) id = x; }
    // The same thing against the same picture is the same look.
    size_t same = 0;
    while (same < looks->of.n && !(alike(under(looks->of.p[same].is, "reference"), with) && alike(under(looks->of.p[same].is, "of"), own))) same++;
    const Doc *was = same < looks->of.n ? under(looks->of.p[same].is, "id") : NULL;
    stuff_doc_set(m, said, "id", same == looks->of.n ? stuff_doc_whole(m, id + 1) : was ? stuff_doc_copy(m, was) : stuff_doc_none(m));
    Doc *keep = stuff_doc_copy(m, said);
    stuff_doc_set(m, keep, "with", stuff_doc_text(m, rel));
    if (same < looks->of.n) { for (size_t i = same; i + 1 < looks->of.n; i++) looks->of.p[i] = looks->of.p[i + 1]; looks->of.n--; }
    stuff_doc_add(m, looks, keep);
    if (looks->of.n > 12) { size_t gone = looks->of.n - 12; for (size_t i = 0; i < 12; i++) looks->of.p[i] = looks->of.p[i + gone]; looks->of.n = 12; }
}
static Doc *beside_last(Mem *m, const char *root, const Json *req, const char *rel, const char *name, const char *kept, MatchOf o, const Doc *own, const Doc *with) {
    const char *why;
    Doc *all, *bad, *looks = looks_of(m, root, kept, &all, &why);
    if (!looks) return folder_fail(m, why);
    const Doc *then;
    if (!then_of(m, req, name, looks, own, with, &then, &bad)) return bad;
    if (then) {
        Doc *d = since(m, o.said, then);
        const Doc *x = under(then, "id");
        stuff_doc_set(m, d, "against", x ? stuff_doc_copy(m, x) : stuff_doc_none(m));
        stuff_doc_set(m, o.said, "since", d);
    }
    put_look(m, looks, o.said, rel, own, with);
    Bytes text = folder_text(m, all), png = see_png(m, &o.paper);
    if (!folder_write(m, root, kept, text.p, text.n, &why)) return folder_fail(m, why);
    stuff_doc_take(o.said, "kept");
    stuff_doc_take(o.said, "of");
    stuff_doc_take(o.said, "reference");
    const char *out = ask_say(m, ".relay-art/match/%s.png", for_file(m, name));
    if (!folder_write(m, root, out, png.p, png.n, &why)) return folder_fail(m, why);
    stuff_doc_set(m, o.said, "path", stuff_doc_text(m, out));
    stuff_doc_set(m, o.said, "tokens", stuff_doc_whole(m, see_tokens(&o.paper)));
    const Json *in = json_get(req, "inline");
    if (in && in->kind == JSON_TRUE) stuff_doc_set(m, o.said, "png_base64", view_base64(m, &png));
    return o.said;
}
bool match_keep(Mem *m, const char *root, const Json *req, const char *name, const char *of, MatchLook *l, size_t n, Doc **bad) {
    const char *why, *kept = ask_say(m, ".relay-art/match/%s.json", for_file(m, name));
    Doc *all, *looks, *own = stuff_doc_text(m, of);
    int held;
    if (!folder_hold(m, root, kept, &held, &why)) { *bad = folder_fail(m, why); return false; }
    bool is = (looks = looks_of(m, root, kept, &all, &why));
    if (!is) *bad = folder_fail(m, why);
    for (size_t i = 0; i < n && is; i++) {
        const Doc *with = stuff_doc_text(m, l[i].reference);
        stuff_doc_set(m, l[i].said, "of", own);
        stuff_doc_set(m, l[i].said, "reference", stuff_doc_copy(m, with));
        is = then_of(m, req, name, looks, own, with, &l[i].then, bad);
        if (is && l[i].then) l[i].then = stuff_doc_copy(m, l[i].then);
        if (is) put_look(m, looks, l[i].said, l[i].path, own, with);
    }
    if (is) { const Bytes text = folder_text(m, all); is = folder_write(m, root, kept, text.p, text.n, &why); if (!is) *bad = folder_fail(m, why); }
    folder_let(held);
    return is;
}
const char *match_hash(Mem *m, const Bytes *b) { return hash12(m, b); }
const char *match_file(Mem *m, const char *name) { return for_file(m, name); }
const char *match_stem(Mem *m, const char *path) { return stem_of(m, path); }
