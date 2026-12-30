// A light model's file held to the heavy ones its detail comes from (onto.c), with no call round it.
#pragma once
#include "probe/probe.h"

/// A heavy mesh and what its materials are called.
typedef struct { Mesh mesh; const char *const *names; size_t n; const char *called; } OntoHeavy;
LIST(OntoHeavy, OntoHeavies);
/// What is wrong with a bake of all of them on it, each a finding, and what was looked at, a line each. `px`: how large a picture is meant, 0 for the file's own. NULL, or why it cannot be.
const char *onto_held(Mem *m, const ProbeFile *f, const OntoHeavies *heavy, size_t px, unsigned threads, ProbeFinds *out, ProbeSaid *said);
