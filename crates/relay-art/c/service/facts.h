// What can be named of a file that is shown, read from the very file the window will draw: `Model::read` of relay-solid, as far as src/show.rs asks.
// A header without the names of its kind: file/glb.h has its own for what the rest calls V3.
#pragma once
#include "base/safe.h"

LIST(const char *, FactNames);
typedef struct { FactNames parts, clips, bones; size_t tris; } ShownFacts;
/// Why it cannot be drawn, or NULL.
const char *service_facts(Mem *m, const void *file, size_t n, ShownFacts *out);
