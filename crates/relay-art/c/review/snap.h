// What a recipe makes, kept as numbers and small pictures, so that the next look says what an edit changed anywhere, also where nobody
// meant to; the same against git's HEAD. The C of src/review/snap.rs.
//
// Handed in: what a recipe makes, now and as HEAD has it (SnapMaker), by whoever builds it: a print of each body.
#pragma once
#include "review/see.h"
#include "star/star.h"
#include "stuff/doc.h"

/// A thing's numbers, and its picture.
typedef struct { const char *name; Doc *said; SeePhoto thumb; } SnapPrint;
LIST(SnapPrint, SnapPrints);
/// `key`: of its build, 64 letters of 0 to f.
SnapPrint snap_print(Mem *m, const BodyOf *b, const char *key, unsigned threads);
/// A print as it lies on the shelf, and back: false where it is none, or of another key.
void snap_print_out(Mem *m, Bytes *b, const SnapPrint *p);
bool snap_print_in(Mem *m, const Bytes *b, const char *name, const char *key, SnapPrint *out);
/// Prints of all that a recipe's text makes, or false and the answer that says no.
typedef struct { const void *of; bool (*prints)(const void *of, Mem *m, const char *rel, Text recipe, SnapPrints *out, Doc **bad); } SnapMaker;
/// Two states of a recipe beside each other: what changed, and a sheet of it. `meant`: the names of what was to change.
Doc *snap_changes(Mem *m, const char *root, const char *rel, const SnapPrints *then, const SnapPrints *now, const BodyNames *meant);
/// Now against a snapshot (`last`, a label or an id) or git's `HEAD`.
Doc *snap_since(Mem *m, Star *s, const char *root, const char *rel, const char *with, const BodyNames *meant, const SnapMaker *k);
/// The whole call.
Doc *snap_call(Mem *m, Star *s, const char *root, const Json *req, const SnapMaker *k);
/// The text of a recipe as git's HEAD has it. It starts a program, for ten seconds at most.
bool snap_head(Mem *m, const char *root, const char *rel, Text *out, const char **why);
