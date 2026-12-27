// JSON that is changed in place, as serde_json's `Value` with its order kept: what a .glb says of its materials is told over in it.
#pragma once
#include "file/json.h"

typedef struct Doc Doc;
typedef struct { const char *key; size_t len; Doc *is; } DocPart;       // a list's have no key
LIST(DocPart, DocParts);
struct Doc { uint8_t kind; const char *text; size_t n; DocParts of; };   // JsonKind

/// A copy whose lists can be changed; texts and numbers point into what was read.
Doc *stuff_doc(Mem *m, const Json *j);
Doc *stuff_doc_copy(Mem *m, const Doc *d);
void stuff_doc_put(JsonOut *o, const Doc *d);

/// What is under a key or at a place: NULL where there is nothing, or `d` is NULL or neither.
Doc *stuff_doc_get(const Doc *d, const char *key);
static inline Doc *stuff_doc_at(const Doc *d, uint64_t i) { return d && d->kind == JSON_LIST && i < d->of.n ? AT(d->of, i).is : NULL; }
static inline bool stuff_doc_is(const Doc *d, uint8_t kind) { return d && d->kind == kind; }
/// Puts a thing under a key, in the old one's place or last. An empty one becomes an object, which nothing else may be.
void stuff_doc_set(Mem *m, Doc *d, const char *key, Doc *is);
/// What is under a key, an empty one put there if there is none.
Doc *stuff_doc_in(Mem *m, Doc *d, const char *key);
/// Takes a key out: the last one comes in its place, as the Rust has it.
Doc *stuff_doc_take(Doc *d, const char *key);
void stuff_doc_add(Mem *m, Doc *list, Doc *is);
bool stuff_doc_u64(const Doc *d, uint64_t *out);
bool stuff_doc_f64(const Doc *d, double *out);

Doc *stuff_doc_none(Mem *m);
Doc *stuff_doc_list(Mem *m);
Doc *stuff_doc_object(Mem *m);
Doc *stuff_doc_word(Mem *m, const char *text, size_t n);
static inline Doc *stuff_doc_text(Mem *m, const char *zero_ended) { return stuff_doc_word(m, zero_ended, strlen(zero_ended)); }
Doc *stuff_doc_real(Mem *m, double x);          // null for what is no number
Doc *stuff_doc_whole(Mem *m, uint64_t x);
Doc *stuff_doc_true(Mem *m, bool yes);
