// A recipe made into its files: the .glb of each asset, its sparser versions and its pieces, and the pictures beside them. The C of
// src/engine.rs (`make`, `files`, `asset`), build.rs, and of src/service.rs what an export writes, for props, figures and worlds.
//
//   MakeTool *t = make_open(&(MakeSet){.threads = 8});
//   if (!make_recipe(t, &mem, &ask, &files, &wrong)) .. wrong.line, wrong.message ..
//   make_close(t);
#pragma once
#include "file/bytes.h"

typedef struct {
    unsigned threads;
    const char *shelf;                  // a folder for what took long to make; NULL for none
    uint64_t cap;                       // how many bytes it may hold; 0: 4 GB
} MakeSet;
typedef struct MakeTool MakeTool;
/// What is kept from one recipe to the next. One recipe at a time.
MakeTool *make_open(const MakeSet *set);
void make_close(MakeTool *t);
void make_worth(MakeTool *t, double ms);      // what took so long lies on the shelf from now on: for a test of what lies there
/// What the calls of a recipe are answered with (call/call.h), for a test that reads recipes and makes nothing.
void *make_helped(MakeTool *t);

typedef struct { const char *name; Bytes b; } MakeFile;
LIST(MakeFile, MakeFiles);
LIST(const char *, MakeNotes);
/// `line` 0: it is about no line of the recipe.
typedef struct { uint32_t line, col; const char *message, *fix; } MakeWrong;
/// A mistake of the part at `at`; one that begins with "line 12: " or "line 12, bend(): " is of that line, and says which part it is for. False.
bool make_wrong(Mem *m, MakeWrong *w, RSpan at, const char *message);
typedef struct {
    const char *file, *text;            // what the recipe is called, and its text, `n` bytes
    size_t n;
    const char *root;                   // the folder the files it reads are in; NULL for none
    const char *const *only;            // the assets wanted, or their pieces: `many`, 0 for all
    size_t many;
} MakeAsk;
/// Everything is of `m`, which is to be open. Nothing is written to the disk here. False with why, and then `out` is empty. `notes`: what the
/// recipe has that was left out, as its C is not there yet (figures that only move something), and what is odd about it. What is not a model of its
/// own is told in one file, `level.json`: where each thing stands, its place, its lands and its effects.
bool make_recipe(MakeTool *t, Mem *m, const MakeAsk *ask, MakeFiles *out, MakeNotes *notes, MakeWrong *wrong);
