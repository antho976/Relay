// JSON that can be changed: serde_json's `Value` in C, with its order of keys (preserve_order) and its numbers kept as they were written
// (arbitrary_precision), and numbers and texts as the Rust's `{}` and `{:?}` print them. What an answer is put together of.
//
//   Tree *v = jot_object(m); jot_set(m, v, "ok", jot_bool(m, true)); Text t = jot_text(m, v, false);
#pragma once
#include "base/vec.h"
#include "file/json.h"
#include "star/star.h"

typedef struct Tree Tree;
typedef struct { Text key; Tree *is; } TreePair;
struct Tree {
    JsonKind kind;
    Text text;                  // of a text, or of a number as it is written
    TreePair *p; size_t n, cap; // what a list or an object holds; a list has no keys
};
LIST(Tree *, Trees);

Tree *jot_null(Mem *m);
Tree *jot_bool(Mem *m, bool is);
Tree *jot_whole(Mem *m, int64_t x);
Tree *jot_real(Mem *m, double x);              // null for what is no number
Tree *jot_real32(Mem *m, float x);
Tree *jot_reals32(Mem *m, const float *p, size_t n);
Tree *jot_words(Mem *m, Text t);               // the bytes are copied
Tree *jot_say(Mem *m, const char *how, ...) __attribute__((format(printf, 2, 3)));
Tree *jot_list(Mem *m);
Tree *jot_object(Mem *m);
Tree *jot_of(Mem *m, const Json *j);
Tree *jot_copy(Mem *m, const Tree *t);
/// The JSON of a text; NULL when it is none, and then `w` says why.
Tree *jot_read(Mem *m, Text t, JsonWrong *w);

/// Sets a key: a new one goes last, one that is there stays where it is. A null becomes an object by it, as the Rust's v["key"] = has it.
void jot_set(Mem *m, Tree *to, const char *key, Tree *is);
void jot_set_text(Mem *m, Tree *to, Text key, Tree *is);
void jot_push(Mem *m, Tree *to, Tree *is);
void jot_drop(Tree *of, const char *key);      // what follows moves up
void jot_out(Tree *of, const char *key);       // the last comes into its place, as serde_json's `remove` has it
/// What is under a key, or at a place; a null where there is nothing. Never NULL.
const Tree *jot_get(const Tree *of, const char *key);
const Tree *jot_get_text(const Tree *of, Text key);
const Tree *jot_at(const Tree *of, size_t i);
Tree *jot_there(Tree *of, const char *key);    // the same to be changed; NULL where there is nothing
static inline bool jot_none(const Tree *t) { return t->kind == JSON_NULL; }
static inline bool jot_yes(const Tree *t) { return t->kind == JSON_TRUE; }
static inline bool jot_no(const Tree *t) { return t->kind == JSON_FALSE; }
bool jot_is(const Tree *t, const char *word);  // that text
bool jot_word(const Tree *t, Text *out);       // whether it is a text, and which
bool jot_u64(const Tree *t, uint64_t *out);
bool jot_f64(const Tree *t, double *out);
/// `==` of the Rust: an object's order is no matter, a number is the same only when it is written the same.
bool jot_same(const Tree *a, const Tree *b);
Text jot_text(Mem *m, const Tree *t, bool pretty);
void jot_put(JsonOut *o, const Tree *t);

// ---- texts
#define TREE_T(t) (int)(t).n, (t).p             // for %.*s
const char *jot_fmt(Mem *m, const char *how, ...) __attribute__((format(printf, 2, 3)));
const char *jot_word_of(Mem *m, Text t);       // with a 0 behind it
static inline Text jot_t(const char *s) { return (Text){s, strlen(s)}; }
static inline bool jot_alike(Text a, Text b) { return a.n == b.n && (!a.n || !memcmp(a.p, b.p, a.n)); }
bool jot_starts(Text t, const char *with);
bool jot_ends(Text t, const char *with);
size_t jot_find(Text in, const char *what);    // where it first is; SIZE_MAX where it is not
Text jot_trim(Text t);                         // without the white space at its ends, of any script
/// Numbers as `{}` and as `{:?}` have them: no exponent in the one, `.0` behind a whole one and an exponent where it is very large or small in
/// the other.
const char *jot_f32(Mem *m, float x);
const char *jot_d32(Mem *m, float x);
const char *jot_r64(Mem *m, double x);
const char *jot_d64(Mem *m, double x);
const char *jot_d32s(Mem *m, const float *p, size_t n);        // `{:?}` of a row: [0.0, 1.0]
/// `{:.n}`: its word for what is no number is the Rust's.
const char *jot_fix(Mem *m, double x, int digits);
const char *jot_quoted(Mem *m, Text t);        // `{:?}` of a text
/// The next letter of a text and how many bytes it has; a byte that is no letter is U+FFFD.
uint32_t jot_letter(Text t, size_t at, size_t *n);
bool jot_white(uint32_t c);                    // char::is_whitespace
