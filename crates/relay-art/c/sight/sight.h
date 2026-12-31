// `view` of any model, a file's too, the way one asks for it: what is to be seen (lit, clay, one of its pictures, how those lie on it, faces turned
// wrong), from where (a word, an axis, two angles, a photograph's camera), close to what (a place or a part, the camera found by itself), under
// which light, and as large as a game shows it from so many metres; several of each in one sheet, packed tight, each with its name; and in words
// what is amiss and where. All on the processor, tens of milliseconds a picture.
#pragma once
#include "solid/close.h"
#include "file/json.h"
#include "review/match.h"
#include "review/cut.h"

/// Whether a request is one for here: a file, or something only this one has.
bool sight_is(const Json *req);
/// The real hairs of a body (hairs/hairs.h), for its lit pictures: `draw` makes one with them in place of the strips. `said`: what the answer says of which of the two is seen;
/// `head`: of the strips' pictures too, where there are both; `ends`: how far they reach, so that both are seen from one place. `draw` NULL: strips are drawn.
typedef struct { void *of; bool (*draw)(void *of, Mem *m, const SeeCam *cam, const size_t size[2], SeeLight light, SeePhoto *out, const char **why); const char *said; bool both; V3s ends; } SightHairs;
/// The whole call, of a body made already. `hairs`: NULL where it has none.
Doc *sight_call(Mem *m, Star *s, const char *root, const Json *req, const BodyOf *b, const SightHairs *hairs, unsigned threads);

// ---- traced.c: a model on the photograph it is made after
/// Whether a request names a photograph to lay it on (`photo`).
bool sight_on_photo(const Json *req);
/// The photograph with the model's outline and main inner edges on it, and beside it the model as clay in the same frame; with `near` such pairs close up. By the camera the recipe's own
/// clay was written for (`a`, NULL for a file), or the one `match` keeps.
/// `finer` (NULL: none) makes the same model for a close look; false: it stays as it is.
struct RAssetRecipe;
typedef struct { void *of; bool (*make)(void *of, const SolidClose *close, const Mesh **out); } SightFiner;
Doc *sight_traced(Mem *m, Star *s, const char *root, const Json *req, const BodyOf *b, const struct RAssetRecipe *a, const SightFiner *finer, const SightHairs *hairs, unsigned threads);
// ---- outline.c: how far the model's outline leaves the photograph's
/// What a camera sees of a model, `w` by `h`: whether it is there, how many metres a pixel is there, and where that is. A pixel lies at `from` + (it + a half) * `by` of the photograph's own pixels
/// once that is turned; of the picture as it lies that is (x c - y s + x0, x s + y c + y0), `turn` {c, s, x0, y0}. `name`: what is there, or NULL.
typedef struct { size_t w, h; Flags on; Floats metre; V3s at; float from[2], by[2], turn[4]; const char *(*name)(void *of, size_t pixel); void *of; } SightShape;
typedef struct { const char **p; size_t n, cap; } SightWords;
/// The worst one or two places, a line each, none where it fits; one line where the photograph's ground is not plain. Of what is only a part of the thing just what sticks out.
SightWords sight_outline(Mem *to, const PlateOf *plate, const SightShape *s, unsigned threads);
// ---- marks.c: whether it is too clean
/// The photograph and the model at the same `w` by `h` pixels, as light from black 0 to white 1; `stuff`: what of `names` is there, UINT32_MAX where nothing is or its edge is near; `metre`:
/// how many a pixel is. A name of NULL is not looked at.
typedef struct { size_t w, h; Floats photo, model, metre; Ids stuff; const char *const *names; size_t names_n; } SightMarks;
/// One line where the photograph shows far more of threads, scratches and pores than the model has; NULL: near enough, or the photograph cannot tell.
const char *sight_marks(Mem *to, const SightMarks *s);
/// Whether nothing is asked for that a form alone does not show: the body may then be a draft (make/in.h).
bool sight_only_form(const Json *req);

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
