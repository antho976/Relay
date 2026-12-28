// What a piece must be, said before it is made and kept in the worktree beside art.toml (art.brief.json, in git): a review checks it, and
// an export writes nothing while something of it is unmet. Silence never passes, only a proof that is there. The C of src/review/brief.rs.
//
// Handed in: the bodies of a recipe, by whoever builds them (BriefMaker). A body has no bones and no clips until there is a figure in C.
#pragma once
#include "review/see.h"
#include "star/star.h"
#include "stuff/doc.h"

/// What a build is, 64 letters of 0 to f: a match is of exactly this one.
typedef struct { const BodyOf *body; const char *key; } BriefBody;
LIST(BriefBody, BriefBodies);
/// The body of a name that a recipe makes, or false and the answer that says no.
typedef struct { const void *of; bool (*thing)(const void *of, Mem *m, const char *rel, const char *name, BriefBody *out, Doc **bad); } BriefMaker;

/// What is not as it must be: which thing, what about it, and what to do.
typedef struct { const char *of, *must, *fix; } BriefOpen;
LIST(BriefOpen, BriefOpens);
typedef struct { bool any; BriefOpens open; size_t met; } BriefStand;
/// How the brief of a recipe stands with these builds; `any`: whether it has one for them. False and `bad`: the answer that says no.
bool brief_of(Mem *m, Star *s, const char *root, const char *rel, const BriefBodies *made, unsigned threads, BriefStand *out, Doc **bad);
/// The same in an answer's words.
Doc *brief_said(Mem *m, const BriefStand *b);
/// The whole call.
Doc *brief_call(Mem *m, Star *s, const char *root, const Json *req, const BriefMaker *k, unsigned threads);
