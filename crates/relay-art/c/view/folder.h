// The folder a call works in: nothing outside it is read or written, whatever a path says. The C of `inside`, `write_atomic` and `fail` of
// src/service.rs, in the same words.
#pragma once
#include "file/bytes.h"
#include "stuff/doc.h"

/// Where a path really is. False: `why` says that it leads out of the folder.
bool folder_inside(Mem *m, const char *root, const char *rel, const char **real, const char **why);
/// `named`: whether `why` begins with the path, as it does for what was in the folder and could not be read.
bool folder_read(Mem *m, const char *root, const char *rel, Bytes *out, const char **why);
/// The folders it lies in are made too; an old file is whole until the new one is. `why` says which file.
bool folder_write(Mem *m, const char *root, const char *rel, const void *bytes, size_t n, const char **why);
/// folder_write of a picture `<..>.png` a call draws anew under the same name: one that lay there and was another goes to `<..>.before.png`, whose path is then `before` (else NULL).
bool folder_picture(Mem *m, const char *root, const char *rel, const void *bytes, size_t n, const char **before, const char **why);
/// A file of JSON the tool keeps for the next call. One that is not there is no fault (`is` false); one that is there and cannot be read, or is no list
/// or object as `list` says, is: `why` says so, and whoever asks writes nothing over it, for somebody's work is in it.
bool folder_json(Mem *m, const char *root, const char *rel, bool list, Json *out, bool *is, const char **why);
/// Whether `rel` may be written as a file of the tool's own: nothing lies there, or a JSON object with `key` in it, as the tool writes them.
bool folder_ours(Mem *m, const char *root, const char *rel, const char *key, const char **why);
/// The folder `rel` lies in, for one call at a time, of whatever process: nobody else comes past this before folder_let, or the process's end. No file is made for it.
bool folder_hold(Mem *m, const char *root, const char *rel, int *held, const char **why);
/// The same for who may be told to stop meanwhile: `go_on` is asked while another has it. False with `why` NULL: it said no.
bool folder_hold_while(Mem *m, const char *root, const char *rel, bool (*go_on)(void *of), void *of, int *held, const char **why);
void folder_let(int held);
/// The folder a file lies in, made if it is not there.
bool folder_make(Mem *m, const char *root, const char *rel, const char **dir, const char **why);

/// An answer that says no: {"ok": false, "error": {"message": ..}}, and with a place in a recipe and what to write instead.
Doc *folder_fail(Mem *m, const char *why);
Doc *folder_wrong(Mem *m, const char *file, uint32_t line, uint32_t col, const char *message, const char *fix);
Bytes folder_text(Mem *m, const Doc *d);
/// What tells one call's pictures from another's: "" for a call that asks for nothing but what it is of, else "-" and four letters of all else it says.
/// `but`: a key that is told by the file's name already, or NULL. The same call has the same file, so nobody looks at an old picture under a known name.
const char *folder_mark(Mem *m, const Json *req, const char *but);
/// Of the marked pictures `<dir>/<stem>-xxxx..` the last 24 calls' are kept.
void folder_few(Mem *m, const char *root, const char *dir, const char *stem);
bool folder_figure(const char *path);          // a name that ends as a model's file does
const char *folder_beside(Mem *m, const char *out, const char *what);     // `a/b.png` with something before its ending
