// What start() has, seen from the other side of the engine (the maker's, whose words are others than those of the calls): its kinds, and the places by
// name that a solid of a run has.
#pragma once
#include "call/call.h"

typedef struct { const char *name; double usual, lo, hi; bool count; size_t n_words; const char *const *words; } StartMadeSlider;     // words: it is one of these
typedef struct { const char *name; D3 size; double wall; bool loose; size_t n; const StartMadeSlider *sliders; } StartMadeKind;
typedef struct { Text name; Xf at; D2 wide; } StartMadePlace;

/// Of a run that is over. NULL or fewer: `*why` says it.
const StartMadeKind *start_seen_kinds(const CallStore *run, size_t *n);
const StartMadePlace *start_seen_places(const CallStore *run, const RShape *of, size_t *n);
/// The one place, or why there is none by that name.
bool start_seen_place(const CallStore *run, const RShape *of, const char *name, StartMadePlace *to, Text *why);
