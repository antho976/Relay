// What the files of c/ask share among themselves.
#pragma once
#include "ask/ask.h"
#include "star/in.h"

#define COUNT(list) (sizeof(list) / sizeof *(list))
/// A number that may be left out.
static inline MaybeF ask_part(const Opts *o, const char *k, float lo, float hi) { bool is = opts_get(o, k) != NULL; return (MaybeF){is, is ? opts_part(o, k, lo, lo, hi) : 0.f}; }
bool ask_one_of(Star *s, const char *what, Text said, const char *const *there, size_t n);
Gobo ask_gobo(const Opts *o, Text said, Gobo or);          // said: none where its text is NULL
const char *ask_bundle(Star *s, Text name);                // JSON; NULL: told
void ask_mood(const Opts *o, Mood *m);
Json ask_meant(Star *s, const Json *v);                     // the same ask in this tool's own words
/// An effect's pictures as they lie on the shelf, and back (sheet.c).
void ask_sheet_out(Mem *m, Bytes *b, const EffectMade *e);
bool ask_sheet_in(Mem *m, const Bytes *b, EffectMade *e);
