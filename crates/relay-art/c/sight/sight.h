// `view` of any model, a file's too, the way one asks for it: what is to be seen (lit, clay, one of its pictures, how those lie on it, faces turned
// wrong), from where (a word, an axis, two angles, a photograph's camera), close to what (a place or a part, the camera found by itself), under
// which light, and as large as a game shows it from so many metres; several of each in one sheet, packed tight, each with its name; and in words
// what is amiss and where. All on the processor, tens of milliseconds a picture.
#pragma once
#include "solid/close.h"
#include "file/json.h"
#include "review/match.h"

/// Whether a request is one for here: a file, or something only this one has.
bool sight_is(const Json *req);
/// The whole call, of a body made already.
Doc *sight_call(Mem *m, Star *s, const char *root, const Json *req, const BodyOf *b, unsigned threads);

// ---- traced.c: a model on the photograph it is made after
/// Whether a request names a photograph to lay it on (`photo`).
bool sight_on_photo(const Json *req);
/// The photograph with the model's outline and main inner edges on it, and beside it the model as clay in the same frame; with `near` such pairs close up. By the camera the recipe's own
/// clay was written for (`a`, NULL for a file), or the one `match` keeps.
/// `finer` (NULL: none) makes the same model for a close look; false: it stays as it is.
struct RAssetRecipe;
typedef struct { void *of; bool (*make)(void *of, const SolidClose *close, const Mesh **out); } SightFiner;
Doc *sight_traced(Mem *m, Star *s, const char *root, const Json *req, const BodyOf *b, const struct RAssetRecipe *a, const SightFiner *finer, unsigned threads);
/// Whether nothing is asked for that a form alone does not show: the body may then be a draft (make/in.h).
bool sight_only_form(const Json *req);

// ---- hulls.c: what a game bumps into
/// `share` of it is wrong, `most_` metres at `at`, of that `hull`.
typedef struct { double share; float most_; V3 at; size_t hull; } SightHull;
/// The model with its hulls drawn over it, slot 0 the model and each hull the next in the layers "mat" and "part". `air`: how much of what a body can touch of
/// them stands off the model; `through`: how much of the model's skin none of them holds.
Mesh sight_hulls(Mem *m, const Mesh *model, const Mesh *hulls, size_t n, unsigned threads, SightHull *air, SightHull *through);

// ---- faults.c: what a check found, where it is
bool sight_for_faults(const Json *req);
enum { SIGHT_PLACES = 60 };                                 // no more places of one finding are of use to a sheet
/// How the faulty faces are known where the check does not name them: those of the part `of` that lie bare round the place where at rest `by` is over them, what is seen from its wrong
/// side there, what is drawn out longer than at rest, the piece that is there, the flat side that is; of `lines`, those that hang together round it.
typedef enum { SIGHT_HERE, SIGHT_BARE, SIGHT_BACK, SIGHT_DRAWN, SIGHT_PIECE, SIGHT_SIDE, SIGHT_RIM } SightHow;
/// One place of a finding. `says`: what, in few words, the place left out; `nth`: which of its finding's places, the worst 0; `clip`, `time`: when, NULL at rest;
/// `bone`: it is where that is, `at` is not said. `faces`, `lines` (two points each): the faulty ones, NULL where none are known; `reach`: how far from `at` its own lie;
/// `from`: it was found seen from `turn`, `tilt`.
typedef struct { const char *check, *says, *clip, *bone, *of, *by; bool error, from; size_t nth; float time, reach, turn, tilt; V3 at; const Tri3s *faces; const V3s *lines; SightHow how; } SightFault;
LIST(SightFault, SightFaults);
/// `rest`: what else was found and is not on the sheet, in words, or NULL.
Doc *sight_faults(Mem *m, Star *s, const char *root, const Json *req, const BodyOf *b, const SightFaults *l, const char *rest, unsigned threads);
