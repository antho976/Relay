// `view` of any model, a file's too, the way one asks for it: what is to be seen (lit, clay, one of its pictures, how those lie on it, faces turned
// wrong), from where (a word, an axis, two angles, a photograph's camera), close to what (a place or a part, the camera found by itself), under
// which light, and as large as a game shows it from so many metres; several of each in one sheet, packed tight, each with its name; and in words
// what is amiss and where. All on the processor, tens of milliseconds a picture.
#pragma once
#include "file/json.h"
#include "review/match.h"

/// Whether a request is one for here: a file, or something only this one has.
bool sight_is(const Json *req);
/// The whole call, of a body made already.
Doc *sight_call(Mem *m, Star *s, const char *root, const Json *req, const BodyOf *b, unsigned threads);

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
