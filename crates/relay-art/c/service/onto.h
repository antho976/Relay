// A light model's file held to the heavy one its detail comes from (onto.c).
#pragma once
#include "probe/probe.h"
#include "service/in.h"

/// A heavy mesh and what its materials are called.
typedef struct { Mesh mesh; const char *const *names; size_t n; const char *called; } OntoHeavy;
LIST(OntoHeavy, OntoHeavies);
/// What is wrong with a bake of all of them on it, each a finding, and what was looked at, a line each. `px`: how large a picture is meant, 0 for the file's own. NULL, or why it cannot be.
const char *onto_held(Mem *m, const ProbeFile *f, const OntoHeavies *heavy, size_t px, unsigned threads, ProbeFinds *out, Words *said);
/// The same as `check` is asked for it; NULL with `wrong`.
Tree *duty_onto(Duty *a, const ProbeFile *f, const Tree *high, ProbeFinds *out);
