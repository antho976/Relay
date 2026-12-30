// What the last change of a recipe (or of a model's file) did, for an agent that works in rounds: the version now against the one before, a named one or
// git's, each thing it makes part by part: what moved, turned, grew, lost form, has another colour, and where; and one picture of both side by side at the
// place that changed most. Every version that was made is kept as a small worktree of its own (kept.c), so that any can be made again, or brought back.
//
// Handed in: what a version makes, by whoever builds it (SinceMaker).
#pragma once
#include "review/body.h"
#include "star/star.h"
#include "stuff/doc.h"

/// Where a version lies: a folder that holds the file under its own path; `has`: the text to take in place of that file's.
typedef struct { const char *root, *rel; bool has; Text text; } SinceAt;
/// A thing it makes: `key` says what it is, 64 letters of 0 to f. `recipe`: an asset's, or NULL; `of`: the maker's own.
typedef struct { const char *name, *key; const RAssetRecipe *recipe; const void *of; } SinceThing;
LIST(SinceThing, SinceThings);
typedef struct {
    void *of;
    /// All that a version makes, and the files it was made of, itself first. False: the answer that says no.
    bool (*things)(void *of, Mem *m, const SinceAt *at, SinceThings *out, BodyNames *files, Doc **bad);
    /// One of them as what is looked at.
    bool (*body)(void *of, Mem *m, const SinceThing *t, BodyOf *out, Doc **bad);
} SinceMaker;
/// The whole call.
Doc *since_call(Mem *m, Star *s, const char *root, const Json *req, const SinceMaker *k, unsigned threads);
/// Only the look: now against `last` or `HEAD`, nothing named or kept.
Doc *since_look(Mem *m, Star *s, const char *root, const char *rel, const char *with, const SinceMaker *k, unsigned threads);

// ---- kept.c
/// Keeps the version there is now, if it is none of those kept: `files` are what it is made of, itself first. A few milliseconds where nothing changed. For whoever made
/// something of it; what goes wrong is no fault of theirs and is not told.
void since_note(const char *root, const char *rel, const BodyNames *files);
// ---- head.c
/// The text of a recipe as git's HEAD has it. It starts a program, for ten seconds at most.
bool since_head(Mem *m, const char *root, const char *rel, Text *out, const char **why);
// ---- call.c, for who puts a version before beside the new one itself
/// The version that `with` means (`before`, a name, a number, `HEAD`; NULL: the last that was looked at), and where it lies. `*is` false: there is none
/// before. What is there now has to be kept already (since_note). False: `why`.
bool since_then(Mem *m, Star *s, const char *root, const char *rel, const char *with, SinceAt *at, const char **called, bool *is, const char **why);
