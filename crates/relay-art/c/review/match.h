// A model beside the picture it is made after: finds the subject and the camera, then says in centimetres and by part what is not as it
// should be, where the colours and the detail differ, and how it all scores; with one small picture that shows the same. The C of
// src/review/matching.rs.
//
// Handed in: what a recipe makes, by whoever builds it (MatchMaker).
#pragma once
#include "review/aim.h"
#include "review/brief.h"
#include "stuff/doc.h"

/// What was found, for the answer and the review.
typedef struct { Doc *said; SeePaper paper; } MatchOf;
/// `before`: the camera found last time for the same reference, or NULL, to stay with when it is as good. `known`: for the same build too,
/// to be taken as it is, with the other that fitted nearly as well, if there `is` one.
typedef struct { const Json *says; const AimCam *before; const Aimed *known; } MatchAsked;
/// A model against a reference. False: `why`.
bool match_body(Mem *m, Star *s, const BodyOf *b, const PlateOf *plate, const CutOf *cut, const MatchAsked *ask, unsigned threads, MatchOf *out, const char **why);
/// Two pictures, neither of them known in depth: laid over each other by their subjects.
MatchOf match_pictures(Mem *m, const PlateOf *mine, const CutOf *at, const PlateOf *plate, const CutOf *cut, unsigned threads);
/// The body of a name that a file makes (NULL: the only one), or false and the answer that says no.
typedef BriefMaker MatchMaker;
/// The whole call: matches, and keeps the match beside the others of its thing for the next to be compared with.
Doc *match_call(Mem *m, Star *s, const char *root, const Json *req, const MatchMaker *k, unsigned threads);
/// A look at a thing beside one picture, as another part had it (c/photo): `said` with the `score` and the `kept` that a brief reads, `reference` the picture's
/// match_hash and `path` its file. `then`: the last look at it of another build, or the one `against` names; NULL for none.
typedef struct { Doc *said; const char *reference, *path; const Doc *then; } MatchLook;
/// Keeps looks where match_call does. `of`: the build. False: `bad`.
bool match_keep(Mem *m, const char *root, const Json *req, const char *name, const char *of, MatchLook *l, size_t n, Doc **bad);
const char *match_hash(Mem *m, const Bytes *b);
const char *match_file(Mem *m, const char *name);         // a file name of its own for a thing
const char *match_stem(Mem *m, const char *path);         // the name of a path without its folders and its ending
