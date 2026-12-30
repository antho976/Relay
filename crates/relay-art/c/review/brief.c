// See brief.h.
#include "review/brief.h"
#include "review/bones.h"
#include "review/leave.h"
#include "review/measure.h"
#include "ask/look.h"
#include "render/opts.h"
#include "view/folder.h"
#include "other/blake3/blake3.h"
#include <stdio.h>
#include <strings.h>
#include <sys/stat.h>

static const char KEPT_IN[] = "art.brief.json";
static const char HOW[] = "art_brief(path, asset, set={\"reference\": \"refs/x.png\", \"must\": [\"halo ring behind the head\"], \"size\": [w, d, h], \"tris\": 60000, \"score\": {\"all\": 70, \"shape\": 80}, \"clips\": [\"Walk\"]})";

static Text text_of(const char *s) { return (Text){s, strlen(s)}; }
static const char *quoted(Mem *m, Star *s, const char *t) { Text q = opts_quoted(s, text_of(t)); return ask_say(m, "%.*s", (int)q.n, q.p); }
static const char *quoted_key(Mem *m, Star *s, const DocPart *p) { Text q = opts_quoted(s, (Text){p->key, p->len}); return ask_say(m, "%.*s", (int)q.n, q.p); }
/// NULL for what is no text.
static const char *word(Mem *m, const Doc *d) { return stuff_doc_is(d, JSON_TEXT) ? ask_say(m, "%.*s", (int)d->n, d->text) : NULL; }
static const char *word_or(Mem *m, const Doc *d) { const char *w = word(m, d); return w ? w : ""; }
static const char *key_of(Mem *m, const DocPart *p) { return ask_say(m, "%.*s", (int)p->len, p->key); }
/// What is under a key of an object. (A key that was read ends where its length says.)
static Doc *under(const Doc *d, const char *key) {
    size_t n = strlen(key);
    if (stuff_doc_is(d, JSON_OBJECT)) for (size_t i = 0; i < d->of.n; i++) if (d->of.p[i].len == n && !memcmp(d->of.p[i].key, key, n)) return d->of.p[i].is;
    return NULL;
}
static void put(Mem *m, Doc *d, const char *key, Doc *is) {
    size_t n = strlen(key);
    if (d->kind == JSON_OBJECT) for (size_t i = 0; i < d->of.n; i++) if (d->of.p[i].len == n && !memcmp(d->of.p[i].key, key, n)) { d->of.p[i].is = is; return; }
    stuff_doc_set(m, d, key, is);
}
static bool list_of(const Doc *d) { return stuff_doc_is(d, JSON_LIST); }
static size_t many(const Doc *d) { return list_of(d) ? d->of.n : 0; }
/// A whole number, with a sign or without; false for any other.
static bool int_of(const Doc *d, int64_t *out) {
    uint64_t u = 0;
    if (!stuff_doc_is(d, JSON_NUMBER) || !d->n) return false;
    bool minus = d->text[0] == '-';
    for (size_t i = minus; i < d->n; i++) { unsigned c = (unsigned)d->text[i] - '0'; if (c > 9 || u > (UINT64_MAX - c) / 10) return false; u = u * 10 + c; }
    if (minus && d->n == 1) return false;
    if (u > (uint64_t)INT64_MAX + minus) return false;
    *out = minus ? (int64_t)(0 - u) : (int64_t)u;
    return true;
}

static bool kept(Mem *m, const char *root, Doc **out, Doc **bad) {
    const char *why, *real_;
    Bytes b;
    Json j;
    JsonWrong w;
    struct stat st;
    *out = stuff_doc_object(m);
    // One that cannot be read is as one that is not there.
    if (!folder_inside(m, root, KEPT_IN, &real_, &why) || stat(real_, &st) || !folder_read(m, root, KEPT_IN, &b, &why)) return true;
    if (!json_read(m, b.p, b.n, &j, &w) || j.kind != JSON_OBJECT) { *bad = folder_fail(m, ask_say(m, "%s is not JSON as art_brief writes it: mend it by hand or take it from git", KEPT_IN)); return false; }
    *out = stuff_doc(m, &j);
    return true;
}
/// In small letters, with one space between its words.
static Text plain(Mem *m, Star *s, Text t) {
    Text low = star_lower(s, t);
    Bytes b = {0};
    for (size_t i = 0; i < low.n;) {
        while (i < low.n && (low.p[i] == ' ' || (low.p[i] >= '\t' && low.p[i] <= '\r'))) i++;
        if (i < low.n && b.n) PUSH(m, b, (uint8_t)' ');
        while (i < low.n && !(low.p[i] == ' ' || (low.p[i] >= '\t' && low.p[i] <= '\r'))) PUSH(m, b, (uint8_t)low.p[i++]);
    }
    return (Text){(const char *)b.p, b.n};
}
static bool same(Mem *m, Star *s, const Doc *a, Text b) {
    if (!stuff_doc_is(a, JSON_TEXT)) return false;
    Text x = plain(m, s, (Text){a->text, a->n}), y = plain(m, s, b);
    return x.n == y.n && (!x.n || !memcmp(x.p, y.p, x.n));
}
/// Which of the must-haves is meant: all of it, its number, or words only it has. One written by hand may be no object, and then nothing can be
/// noted beside it.
static bool which(Mem *m, Star *s, const Doc *list, Text say, size_t *out, Doc **bad) {
    for (size_t i = 0; i < many(list); i++) if (same(m, s, under(list->of.p[i].is, "what"), say)) { *out = i; return true; }
    size_t n = 0, at = say.n && say.p[0] == '+', got = 0;
    bool number = at < say.n;
    for (; at < say.n && number; at++) { unsigned c = (unsigned)say.p[at] - '0'; number = c <= 9 && n < 100000000; n = n * 10 + (number ? c : 0); }
    if (number && n >= 1 && n <= many(list)) {
        *out = n - 1;
        if (stuff_doc_is(list->of.p[n - 1].is, JSON_OBJECT)) return true;
        *bad = folder_fail(m, ask_say(m, "must-have %zu in %s is not as art_brief writes it, {\"what\": \"..\"}: mend it by hand", n, KEPT_IN));
        return false;
    }
    Text low = star_lower(s, say);
    for (size_t i = 0; i < many(list); i++) {
        const Doc *w = under(list->of.p[i].is, "what");
        if (!stuff_doc_is(w, JSON_TEXT)) continue;
        Text is = star_lower(s, (Text){w->text, w->n});
        if (!low.n || (is.n >= low.n && memmem(is.p, is.n, low.p, low.n))) { got++; *out = i; }
    }
    if (got == 1 && low.n > 2) return true;
    Text q = opts_quoted(s, say);
    const char *why = ask_say(m, "no must-have %.*s: ", (int)q.n, q.p);
    for (size_t i = 0; i < many(list); i++) why = ask_say(m, "%s%s%zu. %s", why, i ? "; " : "", i + 1, word_or(m, under(list->of.p[i].is, "what")));
    *bad = folder_fail(m, why);
    return false;
}

/// A name that can be a file's. What is not ASCII stays as it is.
static const char *for_file(Mem *m, const char *s) {
    Bytes b = {0};
    for (; *s; s++) PUSH(m, b, (uint8_t)((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || *s == '_' || *s == '-' || *s & 0x80 ? *s : '_'));
    return ask_say(m, "%.*s", (int)b.n, b.n ? (const char *)b.p : "");
}
/// The last match of exactly this build with the brief's reference; NULL for none.
static const Doc *last_match(Mem *m, const char *root, const BriefBody *b, const char *reference) {
    const char *why;
    Bytes file, picture;
    Json j;
    JsonWrong w;
    if (!reference || !folder_read(m, root, ask_say(m, ".relay-art/match/%s.json", for_file(m, b->body->name)), &file, &why) || !json_read(m, file.p, file.n, &j, &w) || !folder_read(m, root, reference, &picture, &why)) return NULL;
    blake3_hasher h;
    uint8_t sum[6];
    char with[13];
    blake3_hasher_init(&h);
    blake3_hasher_update(&h, picture.p, picture.n);
    blake3_hasher_finalize(&h, sum, sizeof sum);
    for (size_t i = 0; i < sizeof sum; i++) snprintf(with + 2 * i, 3, "%02x", sum[i]);
    const Doc *looks = under(stuff_doc(m, &j), "looks");
    for (size_t i = many(looks); i; i--) {
        const Doc *l = looks->of.p[i - 1].is, *of = under(l, "of"), *r = under(l, "reference");
        if (stuff_doc_is(of, JSON_TEXT) && of->n == 12 && !memcmp(of->text, b->key, 12) && stuff_doc_is(r, JSON_TEXT) && r->n == 12 && !memcmp(r->text, with, 12)) return l;
    }
    return NULL;
}

/// The first 24 of a body's parts or materials by the alphabet, each once.
static const char *there(Mem *m, const BodyOf *b, bool part) {
    const char *out = "", *last = NULL;
    for (int k = 0; k < 24; k++) {
        const char *best = NULL;
        for (size_t i = 0; i < b->parts.n; i++) { const char *n = part ? b->parts.p[i].name : b->parts.p[i].mat; if ((!last || strcmp(n, last) > 0) && (!best || strcmp(n, best) < 0)) best = n; }
        if (!best) break;
        out = ask_say(m, "%s%s%s", out, k ? ", " : "", best);
        last = best;
    }
    return out;
}
/// Why it has no such clip, or one that is a name only; NULL: it has it.
static const char *no_clip(Mem *m, Star *s, const BodyOf *b, const char *name) {
    const char *has = "";
    if (!b->figure) return ask_say(m, "%s has no clips", b->name);
    for (size_t i = 0; i < review_clips(b); i++) {
        if (!strcmp(review_clip(b, i), name)) return review_still(b, i) ? ask_say(m, "clip %s is there and nothing moves in it", name) : NULL;
        has = ask_say(m, "%s%s%s", has, i ? ", " : "", review_clip(b, i));
    }
    return ask_say(m, "no clip %s: %s", quoted(m, s, name), has);
}
/// Whether a proof is there in what was built: NULL, or what is wrong with it.
static const char *unproven(Mem *m, Star *s, const char *root, const BriefBody *of, const Doc *proof, const char *reference, unsigned threads) {
    const BodyOf *b = of->body;
    if (!stuff_doc_is(proof, JSON_OBJECT) || proof->of.n != 1) return "a proof is one of {\"part\"}, {\"material\"}, {\"bone\"}, {\"clip\"}, {\"region\", as in \"region\": \"chest\"} of the match";
    const char *k = key_of(m, &proof->of.p[0]), *name = word_or(m, proof->of.p[0].is), *why;
    if (!*name) return ask_say(m, "the %s is named, as {\"%s\": \"...\"}", k, k);
    bool part = !strcmp(k, "part");
    if (part || !strcmp(k, "material")) {
        static const float SIDES_[5][2] = {{0.f, 5.f}, {90.f, 5.f}, {180.f, 5.f}, {-90.f, 5.f}, {30.f, 40.f}};
        static const size_t SIZE[2] = {256, 256};
        Ids is = {0};
        Flags on = {0};
        if (part) { if (!review_find(m, s, b, name, &is, &why)) return why; }
        else for (size_t i = 0; i < b->parts.n; i++) if (!strcasecmp(b->parts.p[i].mat, name)) PUSH(m, is, (uint32_t)i);
        if (!is.n || !strcmp(name, "all") || !strcmp(name, "body")) return ask_say(m, "%s has no %s %s: it has %s", b->name, k, quoted(m, s, name), there(m, b, part));
        SIZED(m, on, b->parts.n);
        FILL(on, 0);
        for (size_t i = 0; i < is.n; i++) AT(on, is.p[i]) = 1;
        // It is there only if it can be seen.
        for (int i = 0; i < 5; i++) {
            Mem own = {0};
            SeeCam cam = see_eye(&own, b->mesh, SIDES_[i][0], SIDES_[i][1], SIZE, 0.94f);
            SeeSeen g = see_seen(&own, b->mesh, &cam, SIZE, NULL, threads);
            size_t n = 0;
            for (size_t p = 0; p < g.tri.n; p++) n += g.tri.p[p] != SEE_NONE && AT(on, AT(b->part, g.tri.p[p]));
            mem_close(&own);
            if (n >= 12) return NULL;
        }
        return ask_say(m, "%s %s is there and cannot be seen from any side", k, name);
    }
    if (!strcmp(k, "bone")) {
        for (size_t i = 0; i < review_joints(b); i++) if (!strcmp(review_joint(b, i), name)) return NULL;
        return ask_say(m, "%s has no bone %s", b->name, quoted(m, s, name));
    }
    if (!strcmp(k, "clip")) return no_clip(m, s, b, name);
    if (!strcmp(k, "region")) {
        const Doc *all = last_match(m, root, of, reference);
        if (!all) return "there is no match of this build yet: art_match(path, asset, reference)";
        const Doc *zones = under(under(all, "kept"), "zones"), *z = under(zones, name);
        int64_t c, d;
        if (!int_of(stuff_doc_at(z, 0), &c) || !int_of(stuff_doc_at(z, 1), &d)) {
            why = ask_say(m, "the match has no region %s: ", quoted(m, s, name));
            for (size_t i = 0; stuff_doc_is(zones, JSON_OBJECT) && i < zones->of.n; i++) why = ask_say(m, "%s%s%s", why, i ? ", " : "", key_of(m, &zones->of.p[i]));
            return why;
        }
        return c >= 60 && d >= 50 ? NULL : ask_say(m, "%s is not like the reference yet: colour %lld (60), detail %lld (50)", name, (long long)c, (long long)d);
    }
    return ask_say(m, "a proof is a part, material, bone, clip or region, not %s", quoted_key(m, s, &proof->of.p[0]));
}

bool brief_of(Mem *m, Star *s, const char *root, const char *rel, const BriefBodies *made, unsigned threads, BriefStand *out, Doc **bad) {
    static const char *const WAYS[] = {"wide", "deep", "high"};
    Doc *all;
    *out = (BriefStand){0};
    if (!kept(m, root, &all, bad)) return false;
    const Doc *of = under(all, rel);
    if (!stuff_doc_is(of, JSON_OBJECT)) return true;
#define STANDS(ok, what, how) do { if (ok) out->met++; else PUSH(m, out->open, ((BriefOpen){b->name, what, how})); } while (0)
    for (size_t i = 0; i < made->n; i++) {
        const BodyOf *b = made->p[i].body;
        const Doc *want = under(of, b->name);
        if (!stuff_doc_is(want, JSON_OBJECT)) continue;
        out->any = true;
        const char *reference = word(m, under(want, "reference"));
        const Doc *must = under(want, "must"), *size = under(want, "size"), *clips = under(want, "clips"), *score = under(want, "score");
        for (size_t k = 0; k < many(must); k++) {
            const Doc *x = must->of.p[k].is, *proof = under(x, "proof");
            const char *what = word_or(m, under(x, "what"));
            if (under(x, "dropped")) continue;
            if (!proof) { STANDS(false, what, ask_say(m, "make it, then art_brief(path, asset=\"%s\", met={\"%s\": {\"part\": \"...\"}})", b->name, what)); continue; }
            const char *why = unproven(m, s, root, &made->p[i], proof, reference, threads);
            STANDS(!why, what, ask_say(m, "its proof does not hold: %s", why));
        }
        if (many(size) == 3) {
            Box3 box = {{{0.f}}, {{0.f}}};
            const char *off = NULL;
            if (!mesh_box(b->mesh, &box)) box = (Box3){{{0.f}}, {{0.f}}};
            for (size_t k = 0; k < 3; k++) {
                double w;
                if (!stuff_doc_f64(size->of.p[k].is, &w)) continue;
                float is = box.hi.c[k] - box.lo.c[k];
                if (fabsf(is / (float)w - 1.f) > 0.12f) off = ask_say(m, "%s%s%s %s cm, not %s", off ? off : "size: ", off ? ", " : "", WAYS[k], measure_text(m, measure_cm(is)), measure_text(m, measure_cm((float)w)));
            }
            STANDS(!off, off, "within 12% of the brief's on each side");
        }
        uint64_t most_;
        if (stuff_doc_u64(under(want, "tris"), &most_)) {
            size_t is = b->mesh->corners.n / 3;
            STANDS(is <= most_, ask_say(m, "%zu triangles, over the %llu it may have", is, (unsigned long long)most_), "done(tris=)");
        }
        for (size_t k = 0; k < many(clips); k++) if (stuff_doc_is(clips->of.p[k].is, JSON_TEXT)) {
            const char *c = word(m, clips->of.p[k].is);
            const char *no = *c ? no_clip(m, s, b, c) : "the clip is named, as {\"clip\": \"...\"}";
            STANDS(!no, ask_say(m, "clip %s: %s", c, no), "f.clip(\"name\")");
        }
        if (stuff_doc_is(score, JSON_OBJECT)) {
            const Doc *is = last_match(m, root, &made->p[i], reference);
            const char *r = reference ? reference : "";
            if (!is) STANDS(false, ask_say(m, "a match with %s", r), ask_say(m, "art_match(path, asset=\"%s\", reference=\"%s\") of this build", b->name, r));
            else for (size_t k = 0; k < score->of.n; k++) {
                const char *key = key_of(m, &score->of.p[k]);
                int64_t got = 0, least = 0;
                if (!int_of(under(under(is, "score"), key), &got)) got = 0;
                if (!int_of(score->of.p[k].is, &least)) least = 0;
                STANDS(got >= least, ask_say(m, "%s scores %lld beside %s, not %lld", key, (long long)got, r, (long long)least), "art_match says what differs most");
            }
        }
    }
#undef STANDS
    // Something a brief is for that the recipe does not make at all.
    for (size_t i = 0; i < of->of.n; i++) {
        const char *n = key_of(m, &of->of.p[i]), *why;
        size_t k = 0;
        Bytes text;
        while (k < made->n && strcmp(made->p[k].body->name, n)) k++;
        if (k < made->n || !folder_read(m, root, rel, &text, &why) || !*n || (text.n && memmem(text.p, text.n, n, strlen(n)))) continue;
        out->any = true;
        PUSH(m, out->open, ((BriefOpen){n, "to be made at all", ask_say(m, "%s does not make %s", rel, n)}));
    }
    return true;
}
Doc *brief_said(Mem *m, const BriefStand *b) {
    if (!b->open.n) return stuff_doc_text(m, ask_say(m, "all %zu met", b->met));
    Doc *d = stuff_doc_object(m), *l = stuff_doc_list(m);
    for (size_t i = 0; i < b->open.n; i++) {
        const BriefOpen *o = &b->open.p[i];
        Doc *x = stuff_doc_object(m);
        stuff_doc_set(m, x, "of", stuff_doc_text(m, o->of));
        stuff_doc_set(m, x, "must", stuff_doc_text(m, o->must));
        stuff_doc_set(m, x, "do", stuff_doc_text(m, o->fix));
        stuff_doc_add(m, l, x);
    }
    stuff_doc_set(m, d, "met", stuff_doc_whole(m, b->met));
    stuff_doc_set(m, d, "open", l);
    return d;
}

static bool above(Mem *m, const Doc *v, const char *k, double *out, Doc **bad) {
    if (stuff_doc_f64(v, out) && isfinite(*out) && *out > 0.) return true;
    *bad = folder_fail(m, ask_say(m, "%s is a number above 0", k));
    return false;
}
static Text trimmed(const Doc *d) {
    Text t = {d->text, d->n};
    while (t.n && (*t.p == ' ' || (*t.p >= '\t' && *t.p <= '\r'))) { t.p++; t.n--; }
    while (t.n && (t.p[t.n - 1] == ' ' || (t.p[t.n - 1] >= '\t' && t.p[t.n - 1] <= '\r'))) t.n--;
    return t;
}
/// What `set` says under one key, as it is kept. NULL and `bad`: what is wrong with it.
static Doc *told(Mem *m, Star *s, const char *root, const DocPart *p, const Doc *mine, Doc **bad) {
    const Doc *v = p->is;
    const char *k = key_of(m, p), *why;
    double x;
#define NO(...) do { *bad = folder_fail(m, ask_say(m, __VA_ARGS__)); return NULL; } while (0)
    if (!strcmp(k, "reference")) {
        const char *r = word(m, v), *real_;
        struct stat st;
        if (!r) NO("reference is a picture in the worktree");
        if (!folder_inside(m, root, r, &real_, &why)) NO("%s", why);
        if (stat(real_, &st) || !S_ISREG(st.st_mode)) NO("reference %s is not there", r);
        return stuff_doc_text(m, r);
    }
    if (!strcmp(k, "must")) {
        Doc *now = under(mine, "must"), *out = list_of(now) ? stuff_doc_copy(m, now) : stuff_doc_list(m);
        size_t good = 0;
        for (size_t i = 0; i < many(v); i++) good += v->of.p[i].is->kind == JSON_TEXT && trimmed(v->of.p[i].is).n > 2;
        if (!good || good != many(v)) NO("must is a list of what has to be there, each in a few words: [\"halo ring behind the head\"]");
        // Added to those there are: none is lost by leaving it out.
        for (size_t i = 0; i < v->of.n; i++) {
            Text t = trimmed(v->of.p[i].is);
            size_t j = 0;
            while (j < out->of.n && !same(m, s, under(out->of.p[j].is, "what"), t)) j++;
            if (j < out->of.n) continue;
            Doc *one = stuff_doc_object(m);
            stuff_doc_set(m, one, "what", stuff_doc_word(m, t.p, t.n));
            stuff_doc_add(m, out, one);
        }
        return out;
    }
    if (!strcmp(k, "size")) {
        if (many(v) != 3) NO("size is [wide, deep, high] in metres");
        for (size_t i = 0; i < 3; i++) if (!above(m, v->of.p[i].is, "size", &x, bad)) return NULL;
        return p->is;
    }
    if (!strcmp(k, "tris")) return above(m, v, "tris", &x, bad) ? stuff_doc_whole(m, x >= 18446744073709551616. ? UINT64_MAX : (uint64_t)x) : NULL;
    if (!strcmp(k, "clips")) {
        Doc *out = stuff_doc_list(m);
        for (size_t i = 0; i < many(v); i++) if (v->of.p[i].is->kind == JSON_TEXT) stuff_doc_add(m, out, v->of.p[i].is);
        if (!out->of.n) NO("clips is a list of names: [\"Walk\"]");
        return out;
    }
    if (!strcmp(k, "score")) {
        static const char *const OF[] = {"all", "shape", "colour", "detail", "light", "inside", "outline"};
        Doc *out = p->is;
        if (stuff_doc_f64(v, &x)) {
            out = stuff_doc_object(m);
            char number[24];
            snprintf(number, sizeof number, "%lld", x >= 9223372036854775808. ? (long long)INT64_MAX : x < -9223372036854775808. ? (long long)INT64_MIN : (long long)x);
            Json j = {.kind = JSON_NUMBER, .n = strlen(number), .text = ask_say(m, "%s", number)};
            stuff_doc_set(m, out, "all", stuff_doc(m, &j));
        }
        if (out->kind != JSON_OBJECT) NO("score is {\"all\": 70, \"shape\": 80}, of 100");
        for (size_t i = 0; i < out->of.n; i++) {
            const char *key = key_of(m, &out->of.p[i]);
            size_t j = 0;
            while (j < sizeof OF / sizeof *OF && strcmp(OF[j], key)) j++;
            if (j == sizeof OF / sizeof *OF || !stuff_doc_f64(out->of.p[i].is, &x) || !(x >= 1. && x <= 95.)) NO("score holds all, inside, outline, colour, shape (the outline of a figure), detail or light, each 1 to 95");
        }
        return out;
    }
    NO("a brief has no %s: %s", quoted_key(m, s, p), HOW);
#undef NO
}
static Doc *put_down(Mem *m, const char *root, const Doc *all, const char **why) {
    JsonOut o = json_out(m, true);
    stuff_doc_put(&o, all);
    bytes_put(m, &o.to, "\n", 1);
    return folder_write(m, root, KEPT_IN, o.to.p, o.to.n, why) ? NULL : folder_fail(m, *why);
}
static const char *text_at(Mem *m, const Json *req, const char *k) { const Json *j = json_get(req, k); return j && j->kind == JSON_TEXT ? ask_say(m, "%.*s", (int)j->n, j->text) : NULL; }
/// NULL for what is not said, or null.
static const Doc *part_of(Mem *m, const Json *req, const char *k) { const Json *j = json_get(req, k); return j && j->kind != JSON_NULL ? stuff_doc(m, j) : NULL; }
Doc *brief_call(Mem *m, Star *s, const char *root, const Json *req, const BriefMaker *k, unsigned threads) {
    const char *rel = text_at(m, req, "path"), *name = text_at(m, req, "asset"), *why, *real_;
    Doc *all, *bad = NULL, *v = stuff_doc_object(m);
    if (!rel) rel = text_at(m, req, "recipe");
    if (!rel) return folder_fail(m, "brief needs path: the recipe it is for");
    while (rel[0] == '.' && rel[1] == '/') rel += 2;
    if (!folder_inside(m, root, rel, &real_, &why)) return folder_fail(m, why);
    if (!kept(m, root, &all, &bad)) return bad;
    const Doc *set = part_of(m, req, "set"), *met = part_of(m, req, "met"), *drop = part_of(m, req, "drop");
    Doc *of = under(all, rel);
    if (!name) name = text_at(m, req, "figure");
    if (!name && stuff_doc_is(of, JSON_OBJECT) && of->of.n == 1) name = key_of(m, &of->of.p[0]);
    if (!set && !met && !drop) {
        BriefBodies made = {0};
        BriefStand st;
        if (!stuff_doc_is(of, JSON_OBJECT)) return folder_fail(m, ask_say(m, "%s has no brief yet: %s", rel, HOW));
        for (size_t i = 0; i < of->of.n; i++) { BriefBody b; Doc *no; if (k->thing(k->of, m, rel, key_of(m, &of->of.p[i]), &b, &no)) PUSH(m, made, b); }
        if (!brief_of(m, s, root, rel, &made, threads, &st, &bad)) return bad;
        stuff_doc_set(m, v, "brief", of);
        stuff_doc_set(m, v, "stands", st.any ? brief_said(m, &st) : stuff_doc_none(m));
        return v;
    }
    // What it has no word for comes first: which asset it is of would not mend that.
    static const char *const KNOWN[] = {"must", "reference", "size", "tris", "clips", "score"};
    for (size_t i = 0; set && set->kind == JSON_OBJECT && i < set->of.n; i++) {
        const char *key = key_of(m, &set->of.p[i]), *near;
        size_t j = 0;
        while (j < sizeof KNOWN / sizeof *KNOWN && strcmp(KNOWN[j], key)) j++;
        if (j == sizeof KNOWN / sizeof *KNOWN && (near = star_nearest(s, (Text){key, strlen(key)}, KNOWN, j))) return folder_fail(m, ask_say(m, "a brief has no `%s`; did you mean `%s`?", key, near));
    }
    if (!name) return folder_fail(m, "say which it is for: asset=\"SK_X\"");
    Doc *mine = under(of, name);
    mine = stuff_doc_is(mine, JSON_OBJECT) ? stuff_doc_copy(m, mine) : stuff_doc_object(m);
    if (set) {
        if (set->kind != JSON_OBJECT) return folder_fail(m, HOW);
        for (size_t i = 0; i < set->of.n; i++) {
            Doc *is = told(m, s, root, &set->of.p[i], mine, &bad);
            if (!is) return bad;
            put(m, mine, key_of(m, &set->of.p[i]), is);
        }
        if (under(mine, "score") && !under(mine, "reference")) return folder_fail(m, "score needs reference: the picture it is scored beside");
        if (!under(mine, "must") && !under(mine, "score") && !under(mine, "clips") && !under(mine, "size")) return folder_fail(m, ask_say(m, "this brief asks for nothing that could be missing. %s", HOW));
    }
    if (met) {
        BriefBody b;
        if (met->kind != JSON_OBJECT) return folder_fail(m, "met is {\"must-have\": {\"part\": \"halo\"}}: the proof is a part, material, bone, clip, or region of the match");
        if (!k->thing(k->of, m, rel, name, &b, &bad)) return bad;
        Doc *l = under(mine, "must");
        if (!list_of(l)) l = stuff_doc_list(m);
        for (size_t i = 0; i < met->of.n; i++) {
            size_t at;
            if (!which(m, s, l, (Text){met->of.p[i].key, met->of.p[i].len}, &at, &bad)) return bad;
            why = unproven(m, s, root, &b, met->of.p[i].is, word(m, under(mine, "reference")), threads);
            if (why) return folder_fail(m, ask_say(m, "%s: %s", word_or(m, under(l->of.p[at].is, "what")), why));
            put(m, l->of.p[at].is, "proof", met->of.p[i].is);
        }
        put(m, mine, "must", l);
    }
    if (drop) {
        if (drop->kind != JSON_OBJECT) return folder_fail(m, "drop is {\"must-have\": \"why it is not needed after all\"}");
        Doc *l = under(mine, "must");
        if (!list_of(l)) l = stuff_doc_list(m);
        for (size_t i = 0; i < drop->of.n; i++) {
            const char *because = word_or(m, drop->of.p[i].is);
            size_t at;
            if (leave_nothing(m, s, because)) return folder_fail(m, ask_say(m, "drop %s: why %s is no reason. Say what changed and who wanted it so: it stays in the brief, and your report repeats it", quoted_key(m, s, &drop->of.p[i]), quoted(m, s, because)));
            if (!which(m, s, l, (Text){drop->of.p[i].key, drop->of.p[i].len}, &at, &bad)) return bad;
            put(m, l->of.p[at].is, "dropped", stuff_doc_text(m, because));
        }
        put(m, mine, "must", l);
    }
    if (!stuff_doc_is(of, JSON_OBJECT)) put(m, all, rel, of = stuff_doc_object(m));
    put(m, of, name, mine);
    if ((bad = put_down(m, root, all, &why))) return bad;
    const Doc *l = under(mine, "must");
    Doc *dropped = stuff_doc_list(m);
    size_t open = 0;
    for (size_t i = 0; i < many(l); i++) {
        const Doc *x = l->of.p[i].is, *what = under(x, "what"), *no = under(x, "dropped");
        open += !under(x, "proof") && !no;
        if (stuff_doc_is(what, JSON_TEXT) && stuff_doc_is(no, JSON_TEXT)) stuff_doc_add(m, dropped, stuff_doc_text(m, ask_say(m, "%s: %s", word(m, what), word(m, no))));
    }
    stuff_doc_set(m, v, "asset", stuff_doc_text(m, name));
    stuff_doc_set(m, v, "file", stuff_doc_text(m, KEPT_IN));
    stuff_doc_set(m, v, "must", stuff_doc_whole(m, many(l)));
    stuff_doc_set(m, v, "open", stuff_doc_whole(m, open));
    stuff_doc_set(m, v, "next", stuff_doc_text(m, open ? "make them; then met={must-have: {\"part\" | \"material\" | \"bone\" | \"clip\" | \"region\": name}}. art_export waits for all of them" : "art_review"));
    if (dropped->of.n) stuff_doc_set(m, v, "dropped", dropped);
    return v;
}
