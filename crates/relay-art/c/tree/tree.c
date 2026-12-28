// JSON that can be changed (tree.h).
#include "tree/tree.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

static const Tree NOTHING = {.kind = JSON_NULL};
static Tree *made(Mem *m, JsonKind kind) { size_t cap = 0; Tree *t = mem_grow(m, NULL, &cap, 1, sizeof *t); *t = (Tree){.kind = kind}; return t; }
static Text kept(Mem *m, Text t) { size_t cap = 0; char *p = mem_grow(m, NULL, &cap, t.n + 1, 1); copy(p, t.p, t.n); p[t.n] = 0; return (Text){p, t.n}; }
Tree *jot_null(Mem *m) { return made(m, JSON_NULL); }
Tree *jot_bool(Mem *m, bool is) { return made(m, is ? JSON_TRUE : JSON_FALSE); }
static Tree *number(Mem *m, const char *p, size_t n) { Tree *t = made(m, JSON_NUMBER); t->text = kept(m, (Text){p, n}); return t; }
Tree *jot_whole(Mem *m, int64_t x) { char to[32]; int n = snprintf(to, sizeof to, "%lld", (long long)x); return number(m, to, (size_t)(n < 0 ? 0 : n)); }
Tree *jot_real(Mem *m, double x) { char to[REAL_ROOM]; if (!isfinite(x)) return jot_null(m); size_t n = real_text(x, to); return number(m, to, n); }
Tree *jot_real32(Mem *m, float x) { char to[REAL_ROOM]; if (!isfinite(x)) return jot_null(m); size_t n = real32_text(x, to); return number(m, to, n); }
Tree *jot_reals32(Mem *m, const float *p, size_t n) { Tree *l = jot_list(m); for (size_t i = 0; i < n; i++) jot_push(m, l, jot_real32(m, p[i])); return l; }
Tree *jot_words(Mem *m, Text t) { Tree *o = made(m, JSON_TEXT); o->text = kept(m, t); return o; }
Tree *jot_list(Mem *m) { return made(m, JSON_LIST); }
Tree *jot_object(Mem *m) { return made(m, JSON_OBJECT); }
static const char *told(Mem *m, const char *how, va_list a) {
    va_list b;
    va_copy(b, a);
    int n = vsnprintf(NULL, 0, how, b);
    va_end(b);
    size_t cap = 0, room = (size_t)(n < 0 ? 0 : n) + 1;
    char *p = mem_grow(m, NULL, &cap, room, 1);
    if (n > 0) vsnprintf(p, room, how, a);
    return p;
}
const char *jot_fmt(Mem *m, const char *how, ...) { va_list a; va_start(a, how); const char *p = told(m, how, a); va_end(a); return p; }
Tree *jot_say(Mem *m, const char *how, ...) { va_list a; va_start(a, how); Tree *t = made(m, JSON_TEXT); t->text = jot_t(told(m, how, a)); va_end(a); return t; }

static void join(Mem *m, Tree *to, TreePair one) {
    if (to->n == to->cap) to->p = mem_grow(m, to->p, &to->cap, to->n + 1, sizeof *to->p);
    to->p[to->n++] = one;
}
// Brackets lie within each other no deeper than JSON that was read may have them, and answers hardly at all.
Tree *jot_of(Mem *m, const Json *j) {
    Tree *t = made(m, j->kind);
    if (j->kind == JSON_TEXT || j->kind == JSON_NUMBER) t->text = kept(m, (Text){j->text, j->n});
    if (j->kind == JSON_LIST) for (size_t i = 0; i < j->n; i++) join(m, t, (TreePair){{NULL, 0}, jot_of(m, &j->list[i])});
    if (j->kind == JSON_OBJECT) for (size_t i = 0; i < j->n; i++) join(m, t, (TreePair){kept(m, (Text){j->pairs[i].key, j->pairs[i].len}), jot_of(m, &j->pairs[i].is)});
    return t;
}
Tree *jot_copy(Mem *m, const Tree *of) {
    Tree *t = made(m, of->kind);
    if (of->kind == JSON_TEXT || of->kind == JSON_NUMBER) t->text = kept(m, of->text);
    for (size_t i = 0; i < of->n; i++) join(m, t, (TreePair){kept(m, of->p[i].key), jot_copy(m, of->p[i].is)});
    return t;
}
Tree *jot_read(Mem *m, Text t, JsonWrong *w) {
    JsonWrong none;
    Json j;
    return json_read(m, t.p, t.n, &j, w ? w : &none) ? jot_of(m, &j) : NULL;
}

static size_t place_of(const Tree *of, Text key) { if (of->kind == JSON_OBJECT) for (size_t i = 0; i < of->n; i++) if (jot_alike(of->p[i].key, key)) return i; return SIZE_MAX; }
void jot_set_text(Mem *m, Tree *to, Text key, Tree *is) {
    if (to->kind == JSON_NULL) *to = (Tree){.kind = JSON_OBJECT};
    if (to->kind != JSON_OBJECT) give_up("a key of what is no object");
    size_t i = place_of(to, key);
    if (i != SIZE_MAX) { to->p[i].is = is; return; }
    join(m, to, (TreePair){kept(m, key), is});
}
void jot_set(Mem *m, Tree *to, const char *key, Tree *is) { jot_set_text(m, to, jot_t(key), is); }
void jot_push(Mem *m, Tree *to, Tree *is) { if (to->kind != JSON_LIST) give_up("one more for what is no list"); join(m, to, (TreePair){{NULL, 0}, is}); }
void jot_drop(Tree *of, const char *key) {
    size_t i = place_of(of, jot_t(key));
    if (i == SIZE_MAX) return;
    memmove(of->p + i, of->p + i + 1, (of->n - i - 1) * sizeof *of->p);
    of->n--;
}
void jot_out(Tree *of, const char *key) {
    size_t i = place_of(of, jot_t(key));
    if (i != SIZE_MAX) of->p[i] = of->p[--of->n];
}
const Tree *jot_get_text(const Tree *of, Text key) { size_t i = place_of(of, key); return i == SIZE_MAX ? &NOTHING : of->p[i].is; }
const Tree *jot_get(const Tree *of, const char *key) { return jot_get_text(of, jot_t(key)); }
Tree *jot_there(Tree *of, const char *key) { size_t i = place_of(of, jot_t(key)); return i == SIZE_MAX ? NULL : of->p[i].is; }
const Tree *jot_at(const Tree *of, size_t i) { return of->kind == JSON_LIST && i < of->n ? of->p[i].is : &NOTHING; }
bool jot_is(const Tree *t, const char *word) { return t->kind == JSON_TEXT && jot_alike(t->text, jot_t(word)); }
bool jot_word(const Tree *t, Text *out) { if (t->kind != JSON_TEXT) return false; *out = t->text; return true; }
bool jot_u64(const Tree *t, uint64_t *out) { Json j = {.kind = JSON_NUMBER, .n = t->text.n, .text = t->text.p}; return t->kind == JSON_NUMBER && json_u64(&j, out); }
bool jot_f64(const Tree *t, double *out) { Json j = {.kind = JSON_NUMBER, .n = t->text.n, .text = t->text.p}; return t->kind == JSON_NUMBER && json_f64(&j, out); }
bool jot_same(const Tree *a, const Tree *b) {
    if (a->kind != b->kind || a->n != b->n) return false;
    if (a->kind == JSON_TEXT || a->kind == JSON_NUMBER) return jot_alike(a->text, b->text);
    for (size_t i = 0; i < a->n; i++) {
        if (a->kind == JSON_LIST) { if (!jot_same(a->p[i].is, b->p[i].is)) return false; continue; }
        size_t k = place_of(b, a->p[i].key);
        if (k == SIZE_MAX || !jot_same(a->p[i].is, b->p[k].is)) return false;
    }
    return true;
}
void jot_put(JsonOut *o, const Tree *t) {
    switch (t->kind) {
        case JSON_NULL: json_word(o, "null"); return;
        case JSON_FALSE: json_word(o, "false"); return;
        case JSON_TRUE: json_word(o, "true"); return;
        case JSON_NUMBER: json_raw(o, t->text.p, t->text.n); return;
        case JSON_TEXT: json_say_n(o, t->text.p, t->text.n); return;
        case JSON_LIST: json_open(o, '['); for (size_t i = 0; i < t->n; i++) jot_put(o, t->p[i].is); json_close(o, ']'); return;
        case JSON_OBJECT: json_open(o, '{'); for (size_t i = 0; i < t->n; i++) { json_key_n(o, t->p[i].key.p, t->p[i].key.n); jot_put(o, t->p[i].is); } json_close(o, '}'); return;
    }
}
Text jot_text(Mem *m, const Tree *t, bool pretty) {
    JsonOut o = json_out(m, pretty);
    jot_put(&o, t);
    size_t n = o.to.n;
    bytes_put(m, &o.to, "", 1);
    return (Text){(const char *)o.to.p, n};
}
