// What hide.c has for stain.c and ink.c: where the places of a call are, and lists that several threads make piece by piece.
#pragma once
#include "hide/hide.h"
#include "hide/in.h"

/// Where a word or a place on a bone is; the middle of it on the skin, when it was asked for and there is one.
typedef struct { HideWhere of; bool has; HideFoot mid; } HideFound;
LIST(HideFound, HideFounds);
/// The places a call names, each other side's too when it says `both`. one: the middles of words are asked for; reach: NULL for the usual.
bool hide_find(Mem *m, const HideGround *g, const PlaceAsk *look, const RTexts *at, bool one, bool both, const double *reach, unsigned threads, HideFounds *out, const char **why);
const char *hide_plain(Mem *m, Text t);                                          // with a 0 at its end
static inline bool hide_says(Text t, const char *w) { return t.n == strlen(w) && !memcmp(t.p, w, t.n); }
const char *hide_named(Mem *m, const char *said, const char *was, const char *is);       // `said` with each `was` in it as `is`
HideMarks hide_none(const uint8_t key[32]);                                      // marks with nothing in them

/// What some threads found: `n` things asked in pieces of GRAIN, each with a list of its own, so that they come in the order they were asked in.
#define HIDE_PIECES(m, Type, n, grain) ({ size_t cap_ = 0, many_ = ((size_t)(n) + (grain) - 1) / (grain); (Type *)mem_grow(m, NULL, &cap_, many_ ? many_ : 1, sizeof(Type)); })
#define HIDE_JOINED(m, pieces, n, grain, into) do { size_t many_ = ((size_t)(n) + (grain) - 1) / (grain); for (size_t a_ = 0; a_ < many_; a_++) for (size_t b_ = 0; b_ < (pieces)[a_].n; b_++) PUSH(m, into, (pieces)[a_].p[b_]); } while (0)
