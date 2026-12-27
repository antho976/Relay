// JSON that can be changed (tree.h).
#include "tree/tree.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

static const Tree NOTHING = {.kind = JSON_NULL};
static Tree *made(Mem *m, JsonKind kind) { size_t cap = 0; Tree *t = mem_grow(m, NULL, &cap, 1, sizeof *t); *t = (Tree){.kind = kind}; return t; }
static Text kept(Mem *m, Text t) { size_t cap = 0; char *p = mem_grow(m, NULL, &cap, t.n + 1, 1); copy(p, t.p, t.n); p[t.n] = 0; return (Text){p, t.n}; }
Tree *tree_null(Mem *m) { return made(m, JSON_NULL); }
Tree *tree_bool(Mem *m, bool is) { return made(m, is ? JSON_TRUE : JSON_FALSE); }
static Tree *number(Mem *m, const char *p, size_t n) { Tree *t = made(m, JSON_NUMBER); t->text = kept(m, (Text){p, n}); return t; }
Tree *tree_whole(Mem *m, int64_t x) { char to[32]; int n = snprintf(to, sizeof to, "%lld", (long long)x); return number(m, to, (size_t)(n < 0 ? 0 : n)); }
Tree *tree_real(Mem *m, double x) { char to[REAL_ROOM]; if (!isfinite(x)) return tree_null(m); size_t n = real_text(x, to); return number(m, to, n); }
Tree *tree_real32(Mem *m, float x) { char to[REAL_ROOM]; if (!isfinite(x)) return tree_null(m); size_t n = real32_text(x, to); return number(m, to, n); }
Tree *tree_reals32(Mem *m, const float *p, size_t n) { Tree *l = tree_list(m); for (size_t i = 0; i < n; i++) tree_push(m, l, tree_real32(m, p[i])); return l; }
Tree *tree_words(Mem *m, Text t) { Tree *o = made(m, JSON_TEXT); o->text = kept(m, t); return o; }
Tree *tree_list(Mem *m) { return made(m, JSON_LIST); }
Tree *tree_object(Mem *m) { return made(m, JSON_OBJECT); }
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
const char *tree_fmt(Mem *m, const char *how, ...) { va_list a; va_start(a, how); const char *p = told(m, how, a); va_end(a); return p; }
Tree *tree_say(Mem *m, const char *how, ...) { va_list a; va_start(a, how); Tree *t = made(m, JSON_TEXT); t->text = tree_t(told(m, how, a)); va_end(a); return t; }

static void join(Mem *m, Tree *to, TreePair one) {
    if (to->n == to->cap) to->p = mem_grow(m, to->p, &to->cap, to->n + 1, sizeof *to->p);
    to->p[to->n++] = one;
}
// Brackets lie within each other no deeper than JSON that was read may have them, and answers hardly at all.
Tree *tree_of(Mem *m, const Json *j) {
    Tree *t = made(m, j->kind);
    if (j->kind == JSON_TEXT || j->kind == JSON_NUMBER) t->text = kept(m, (Text){j->text, j->n});
    if (j->kind == JSON_LIST) for (size_t i = 0; i < j->n; i++) join(m, t, (TreePair){{NULL, 0}, tree_of(m, &j->list[i])});
    if (j->kind == JSON_OBJECT) for (size_t i = 0; i < j->n; i++) join(m, t, (TreePair){kept(m, (Text){j->pairs[i].key, j->pairs[i].len}), tree_of(m, &j->pairs[i].is)});
    return t;
}
Tree *tree_copy(Mem *m, const Tree *of) {
    Tree *t = made(m, of->kind);
    if (of->kind == JSON_TEXT || of->kind == JSON_NUMBER) t->text = kept(m, of->text);
    for (size_t i = 0; i < of->n; i++) join(m, t, (TreePair){kept(m, of->p[i].key), tree_copy(m, of->p[i].is)});
    return t;
}
Tree *tree_read(Mem *m, Text t, JsonWrong *w) {
    JsonWrong none;
    Json j;
    return json_read(m, t.p, t.n, &j, w ? w : &none) ? tree_of(m, &j) : NULL;
}

static size_t place_of(const Tree *of, Text key) { if (of->kind == JSON_OBJECT) for (size_t i = 0; i < of->n; i++) if (tree_alike(of->p[i].key, key)) return i; return SIZE_MAX; }
void tree_set_text(Mem *m, Tree *to, Text key, Tree *is) {
    if (to->kind == JSON_NULL) *to = (Tree){.kind = JSON_OBJECT};
    if (to->kind != JSON_OBJECT) give_up("a key of what is no object");
    size_t i = place_of(to, key);
    if (i != SIZE_MAX) { to->p[i].is = is; return; }
    join(m, to, (TreePair){kept(m, key), is});
}
void tree_set(Mem *m, Tree *to, const char *key, Tree *is) { tree_set_text(m, to, tree_t(key), is); }
void tree_push(Mem *m, Tree *to, Tree *is) { if (to->kind != JSON_LIST) give_up("one more for what is no list"); join(m, to, (TreePair){{NULL, 0}, is}); }
void tree_drop(Tree *of, const char *key) {
    size_t i = place_of(of, tree_t(key));
    if (i == SIZE_MAX) return;
    memmove(of->p + i, of->p + i + 1, (of->n - i - 1) * sizeof *of->p);
    of->n--;
}
const Tree *tree_get_text(const Tree *of, Text key) { size_t i = place_of(of, key); return i == SIZE_MAX ? &NOTHING : of->p[i].is; }
const Tree *tree_get(const Tree *of, const char *key) { return tree_get_text(of, tree_t(key)); }
Tree *tree_there(Tree *of, const char *key) { size_t i = place_of(of, tree_t(key)); return i == SIZE_MAX ? NULL : of->p[i].is; }
const Tree *tree_at(const Tree *of, size_t i) { return of->kind == JSON_LIST && i < of->n ? of->p[i].is : &NOTHING; }
bool tree_is(const Tree *t, const char *word) { return t->kind == JSON_TEXT && tree_alike(t->text, tree_t(word)); }
bool tree_word(const Tree *t, Text *out) { if (t->kind != JSON_TEXT) return false; *out = t->text; return true; }
bool tree_u64(const Tree *t, uint64_t *out) { Json j = {.kind = JSON_NUMBER, .n = t->text.n, .text = t->text.p}; return t->kind == JSON_NUMBER && json_u64(&j, out); }
bool tree_f64(const Tree *t, double *out) { Json j = {.kind = JSON_NUMBER, .n = t->text.n, .text = t->text.p}; return t->kind == JSON_NUMBER && json_f64(&j, out); }
bool tree_same(const Tree *a, const Tree *b) {
    if (a->kind != b->kind || a->n != b->n) return false;
    if (a->kind == JSON_TEXT || a->kind == JSON_NUMBER) return tree_alike(a->text, b->text);
    for (size_t i = 0; i < a->n; i++) {
        if (a->kind == JSON_LIST) { if (!tree_same(a->p[i].is, b->p[i].is)) return false; continue; }
        size_t k = place_of(b, a->p[i].key);
        if (k == SIZE_MAX || !tree_same(a->p[i].is, b->p[k].is)) return false;
    }
    return true;
}
void tree_put(JsonOut *o, const Tree *t) {
    switch (t->kind) {
        case JSON_NULL: json_word(o, "null"); return;
        case JSON_FALSE: json_word(o, "false"); return;
        case JSON_TRUE: json_word(o, "true"); return;
        case JSON_NUMBER: json_raw(o, t->text.p, t->text.n); return;
        case JSON_TEXT: json_say_n(o, t->text.p, t->text.n); return;
        case JSON_LIST: json_open(o, '['); for (size_t i = 0; i < t->n; i++) tree_put(o, t->p[i].is); json_close(o, ']'); return;
        case JSON_OBJECT: json_open(o, '{'); for (size_t i = 0; i < t->n; i++) { json_key_n(o, t->p[i].key.p, t->p[i].key.n); tree_put(o, t->p[i].is); } json_close(o, '}'); return;
    }
}
Text tree_text(Mem *m, const Tree *t, bool pretty) {
    JsonOut o = json_out(m, pretty);
    tree_put(&o, t);
    size_t n = o.to.n;
    bytes_put(m, &o.to, "", 1);
    return (Text){(const char *)o.to.p, n};
}
