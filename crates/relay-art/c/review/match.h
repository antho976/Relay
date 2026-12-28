// A model beside the picture it is made after: finds the subject and the camera, then says in centimetres and by part what is not as it
// should be, where the colours and the detail differ, and how it all scores; with one small picture that shows the same. The C of
// src/review/matching.rs, for a body without bones: its poses, its arms held otherwise and its landmarks by name wait for a figure.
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
