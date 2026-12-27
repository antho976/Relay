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
/// The folder a file lies in, made if it is not there.
bool folder_make(Mem *m, const char *root, const char *rel, const char **dir, const char **why);

/// An answer that says no: {"ok": false, "error": {"message": ..}}, and with a place in a recipe and what to write instead.
Doc *folder_fail(Mem *m, const char *why);
Doc *folder_wrong(Mem *m, const char *file, uint32_t line, uint32_t col, const char *message, const char *fix);
Bytes folder_text(Mem *m, const Doc *d);
bool folder_figure(const char *path);          // a name that ends as a model's file does
const char *folder_beside(Mem *m, const char *out, const char *what);     // `a/b.png` with something before its ending
