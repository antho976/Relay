// What start() has, seen from the other side of the engine (the maker's, whose words are others than those of the calls): its kinds, and the places by
// name that a solid of a run has.
#pragma once
#include "call/call.h"

typedef struct { const char *name; double usual, lo, hi; bool count; size_t n_words; const char *const *words; } StartSlider;     // words: it is one of these
typedef struct { const char *name; D3 size; double wall; bool loose; size_t n; const StartSlider *sliders; } StartKind;
typedef struct { Text name; Xf at; D2 wide; } StartPlace;

/// Of a run that is over. NULL or fewer: `*why` says it.
const StartKind *start_seen_kinds(const CallStore *run, size_t *n);
const StartPlace *start_seen_places(const CallStore *run, const RShape *of, size_t *n);
/// The one place, or why there is none by that name.
bool start_seen_place(const CallStore *run, const RShape *of, const char *name, StartPlace *to, Text *why);
