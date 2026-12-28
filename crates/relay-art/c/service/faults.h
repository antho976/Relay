// What a check found, as places for a picture (sight/sight.h): of a file in probed.c, of a recipe's model and of what moves in faults.c.
#pragma once
#include "service/in.h"
#include "sight/sight.h"

/// `only`: the checks asked for, all where it is empty; `rest`: the names of those that have no place.
struct SightFaultsOf { SightFaults l; Words only, rest; };
static inline bool faults_wanted(const struct SightFaultsOf *o, const char *check) { return !o->only.n || duty_among(&o->only, check) || duty_among(&o->only, "all"); }
/// A finding without a place.
static inline void faults_beside(Mem *m, struct SightFaultsOf *o, const char *check) { if (!duty_among(&o->rest, check)) PUSH(m, o->rest, check); }
const char *duty_placeless(Mem *m, const char *said);                                      // faults.c: its words, the place left out: it stands beside its number
bool duty_body(Duty *a, const char *rel, const char *name, BodyOf *out);                  // judge.c: what is looked at
