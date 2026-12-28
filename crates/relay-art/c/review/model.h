// What a review looks for in one thing, beside what `check` already says: what a player would see and no number of the recipe shows, each
// measured where it can be seen, from fourteen sides, at the size the thing has in the game. The C of src/review/model.rs, for a body
// without bones: what is buried in a figure, or moves into something as it plays a clip, waits for a figure.
#pragma once
#include "review/measure.h"

/// Something wrong with it. `worth`: how much a player sees of it, 100 and over ruins it. `stops`: it keeps the thing from being done.
/// `at`, `near`: where to look; `way`: the side it is seen best from.
typedef struct { const char *check; float worth; bool stops; const char *part, *text, *fix; MaybeV3 at; float near; bool sided; float way[2]; } Fault;
LIST(Fault, Faults);
/// What one thing may cost on a machine: triangles, draw calls and megabytes, for a prop and for a figure.
typedef struct { size_t tris, draws; float mb; } FaultMost;
typedef struct { const char *name; FaultMost prop, figure; } FaultOn;
/// NULL: `why`.
const FaultOn *fault_on(Mem *m, Star *s, const char *name, const char **why);
/// All that is found of one body; `lods` its sparser versions, the nearest first; `on` may be NULL. `cost`: what it costs.
Faults fault_look(Mem *m, const BodyOf *b, const Mesh *lods, size_t n, const FaultOn *on, unsigned threads, Doc **cost);
/// A photograph of where a finding is, near enough to see it, `w` wide and high, and the place in it. False: it is nowhere.
bool fault_close(Mem *m, const BodyOf *b, const Fault *f, size_t w, unsigned threads, SeePhoto *out, V2 *on);
