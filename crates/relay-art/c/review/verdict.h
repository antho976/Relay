// The look before a thing is called done: all that is found of what a recipe makes, the worst first, at most ten findings, each with the
// part, what a player sees of it and the call that mends it; and one sheet to look at. The C of src/review/verdict.rs.
//
// Handed in: the bodies with what `fault_look` finds of them, and to those what `check` finds (`verdict_known`), by whoever builds and
// checks them; how the brief stands.
#pragma once
#include "review/leave.h"
#include "review/model.h"

/// Findings as `check` has them in an answer (check, severity, message, fix, of, time), as faults added to `out`. `clip`: whose they are, or NULL.
void verdict_known(Mem *m, const Json *found, const char *clip, Faults *out);
typedef struct { const BodyOf *body; Faults found; const Doc *cost; } VerdictOf;
/// How a brief stands: what of it is not met, and the words of an answer for it.
typedef struct { size_t unmet; Doc *said; } VerdictBrief;
/// The answer, or one that says no. `rel`: the recipe, or a model's file (`file`); `leaves`: what was given leave for; `brief`: NULL for none.
Doc *verdict_of(Mem *m, const char *root, const char *rel, bool file, const VerdictOf *all, size_t n, const Leaves *leaves, const VerdictBrief *brief, bool inline_, unsigned threads);
