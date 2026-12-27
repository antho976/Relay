#include "stuff/doc.h"
#include "base/vec.h"

static Doc *new_doc(Mem *m, uint8_t kind) {
    size_t cap = 0;
    Doc *d = mem_grow(m, NULL, &cap, 1, sizeof *d);
    *d = (Doc){.kind = kind};
    return d;
}
Doc *stuff_doc_none(Mem *m) { return new_doc(m, JSON_NULL); }
Doc *stuff_doc_list(Mem *m) { return new_doc(m, JSON_LIST); }
Doc *stuff_doc_object(Mem *m) { return new_doc(m, JSON_OBJECT); }
Doc *stuff_doc_true(Mem *m, bool yes) { return new_doc(m, yes ? JSON_TRUE : JSON_FALSE); }
static Doc *written(Mem *m, uint8_t kind, const char *text, size_t n) {
    size_t cap = 0;
    char *t = mem_grow(m, NULL, &cap, n ? n : 1, 1);
    copy(t, text, n);
    Doc *d = new_doc(m, kind);
    d->text = t;
    d->n = n;
    return d;
}
Doc *stuff_doc_word(Mem *m, const char *text, size_t n) { return written(m, JSON_TEXT, text, n); }
Doc *stuff_doc_real(Mem *m, double x) {
    char t[REAL_ROOM];
    if (!isfinite(x)) return stuff_doc_none(m);
    size_t n = real_text(x, t);
    return written(m, JSON_NUMBER, t, n);
}
Doc *stuff_doc_whole(Mem *m, uint64_t x) {
    char t[20];
    size_t n = 0;
    do t[19 - n++] = (char)('0' + x % 10); while (x /= 10);
    return written(m, JSON_NUMBER, t + 20 - n, n);
}

// As deep as what was read may be, which is 127.
Doc *stuff_doc(Mem *m, const Json *j) {
    Doc *d = new_doc(m, j->kind);
    if (j->kind == JSON_NUMBER || j->kind == JSON_TEXT) { d->text = j->text; d->n = j->n; }
    else if (j->kind == JSON_LIST) for (size_t i = 0; i < j->n; i++) stuff_doc_add(m, d, stuff_doc(m, &j->list[i]));
    else if (j->kind == JSON_OBJECT) for (size_t i = 0; i < j->n; i++) PUSH(m, d->of, (DocPart){j->pairs[i].key, j->pairs[i].len, stuff_doc(m, &j->pairs[i].is)});
    return d;
}
Doc *stuff_doc_copy(Mem *m, const Doc *of) {
    Doc *d = new_doc(m, of->kind);
    d->text = of->text;
    d->n = of->n;
    for (size_t i = 0; i < of->of.n; i++) { DocPart p = AT(of->of, i); p.is = stuff_doc_copy(m, p.is); PUSH(m, d->of, p); }
    return d;
}
void stuff_doc_put(JsonOut *o, const Doc *d) {
    switch (d->kind) {
        case JSON_FALSE: json_word(o, "false"); break;
        case JSON_TRUE: json_word(o, "true"); break;
        case JSON_NUMBER: json_raw(o, d->text, d->n); break;
        case JSON_TEXT: json_say_n(o, d->text, d->n); break;
        case JSON_LIST: json_open(o, '['); for (size_t i = 0; i < d->of.n; i++) stuff_doc_put(o, AT(d->of, i).is); json_close(o, ']'); break;
        case JSON_OBJECT: json_open(o, '{'); for (size_t i = 0; i < d->of.n; i++) { const DocPart *p = &AT(d->of, i); json_key_n(o, p->key, p->len); stuff_doc_put(o, p->is); } json_close(o, '}'); break;
        default: json_word(o, "null");
    }
}

static size_t place_of(const Doc *d, const char *key) {
    size_t n = strlen(key), i = 0;
    while (i < d->of.n && (AT(d->of, i).len != n || memcmp(AT(d->of, i).key, key, n))) i++;
    return i;
}
Doc *stuff_doc_get(const Doc *d, const char *key) {
    if (!stuff_doc_is(d, JSON_OBJECT)) return NULL;
    size_t i = place_of(d, key);
    return i < d->of.n ? AT(d->of, i).is : NULL;
}
void stuff_doc_set(Mem *m, Doc *d, const char *key, Doc *is) {
    if (d->kind == JSON_NULL) d->kind = JSON_OBJECT;
    if (d->kind != JSON_OBJECT) give_up("a file of ours whose materials are not told as such");
    size_t i = place_of(d, key);
    if (i < d->of.n) AT(d->of, i).is = is; else PUSH(m, d->of, (DocPart){key, strlen(key), is});
}
Doc *stuff_doc_in(Mem *m, Doc *d, const char *key) {
    Doc *there = stuff_doc_get(d, key);
    if (there) return there;
    there = stuff_doc_none(m);
    stuff_doc_set(m, d, key, there);
    return there;
}
Doc *stuff_doc_take(Doc *d, const char *key) {
    if (!stuff_doc_is(d, JSON_OBJECT)) return NULL;
    size_t i = place_of(d, key);
    if (i == d->of.n) return NULL;
    Doc *was = AT(d->of, i).is;
    AT(d->of, i) = AT(d->of, d->of.n - 1);
    d->of.n--;
    return was;
}
void stuff_doc_add(Mem *m, Doc *list, Doc *is) { PUSH(m, list->of, (DocPart){"", 0, is}); }
bool stuff_doc_u64(const Doc *d, uint64_t *out) { Json j = {.kind = JSON_NUMBER}; if (!stuff_doc_is(d, JSON_NUMBER)) return false; j.n = d->n; j.text = d->text; return json_u64(&j, out); }
bool stuff_doc_f64(const Doc *d, double *out) { Json j = {.kind = JSON_NUMBER}; if (!stuff_doc_is(d, JSON_NUMBER)) return false; j.n = d->n; j.text = d->text; return json_f64(&j, out); }
