// JSON as serde_json has it (with `preserve_order` and `arbitrary_precision`): the same texts taken and refused, at the same
// line and column and in the same words, the same bytes written.
//
// Limits: 127 brackets within each other. What is read takes at most 40 bytes of memory for each byte of its text (`[[],[],..`).
// Unlike the Rust's, texts and numbers without escapes are not copied: they point into what was read, which has to live as long.
#pragma once
#include "file/bytes.h"

typedef enum { JSON_NULL, JSON_FALSE, JSON_TRUE, JSON_NUMBER, JSON_TEXT, JSON_LIST, JSON_OBJECT } JsonKind;
typedef struct Json Json;
typedef struct JsonPair JsonPair;
struct Json {
    uint8_t kind, log;          // log: an object of many keys has a table of 2^log places before its pairs
    size_t n;                   // bytes of a text or number, things in a list, pairs of an object
    union { const char *text; const Json *list; const JsonPair *pairs; };
};
struct JsonPair { const char *key; size_t len; Json is; };

typedef struct { char why[160]; size_t line, column; } JsonWrong;
bool json_read(Mem *m, const void *text, size_t n, Json *out, JsonWrong *w);

/// `j` is a thing everywhere, never none: `clang --analyze -Xclang -analyzer-config -Xclang suppress-null-return-paths=false` tells of a way by which none
/// comes here (NonNullParamChecker), and the checkers of whoever hands one over.
#define A_JSON __attribute__((nonnull(1)))
/// What is at a place of a list, or under a key; null where there is nothing, or `j` is no list or object: a Json of that kind, never none.
A_JSON const Json *json_at(const Json *j, uint64_t i);
A_JSON const Json *json_get_n(const Json *j, const char *key, size_t len);
A_JSON static inline const Json *json_get(const Json *j, const char *key) { return json_get_n(j, key, strlen(key)); }
/// The number, if it is one of this kind: whole and not below zero; any that is finite.
A_JSON bool json_u64(const Json *j, uint64_t *out);
A_JSON bool json_f64(const Json *j, double *out);
A_JSON static inline uint64_t json_u64_or(const Json *j, uint64_t other) { uint64_t x; return json_u64(j, &x) ? x : other; }
A_JSON static inline bool json_is(const Json *j, const char *text) { size_t n = strlen(text); return j->kind == JSON_TEXT && j->n == n && !memcmp(j->text, text, n); }

/// Writing, thing by thing: the commas, colons and lines are put in as needed. Whoever writes closes what they open.
typedef struct { Mem *m; Bytes to; bool pretty, first, keyed; unsigned deep; } JsonOut;
static inline JsonOut json_out(Mem *m, bool pretty) { return (JsonOut){.m = m, .pretty = pretty, .first = true}; }
void json_open(JsonOut *o, char bracket);
void json_close(JsonOut *o, char bracket);
void json_key_n(JsonOut *o, const char *key, size_t n);
static inline void json_key(JsonOut *o, const char *key) { json_key_n(o, key, strlen(key)); }
void json_say_n(JsonOut *o, const char *text, size_t n);
static inline void json_say(JsonOut *o, const char *text) { json_say_n(o, text, strlen(text)); }
void json_whole(JsonOut *o, uint64_t x);
void json_real(JsonOut *o, double x);     // null for what is no number
void json_real32(JsonOut *o, float x);
void json_word(JsonOut *o, const char *word);   // true, false, null
/// Something written before, as it is.
void json_raw(JsonOut *o, const void *text, size_t n);
void json_put(JsonOut *o, const Json *j);

/// The shortest digits that read back as the same number, as serde_json writes them; how many bytes: 25 at most, but all
/// the room may be written to. `x` is finite.
enum { REAL_ROOM = 64 };
size_t real_text(double x, char to[REAL_ROOM]);
size_t real32_text(float x, char to[REAL_ROOM]);

/// How many bytes from the start are good UTF-8: `n` if all are.
size_t utf8_good(const uint8_t *p, size_t n);
