// src/shelf.rs, src/tex/shelf.rs and what of src/cache.rs keeps the disk in C: what took long to make, kept in a folder under a BLAKE3 key of
// all it was made from. A file's name begins with the build of the program that wrote it, so none reads what another build left, the Rust's
// neither; its last 32 bytes are the BLAKE3 of the rest and of its name, so one that is cut short, changed or another's is not read and the thing is made
// anew.
#pragma once
#include <stdatomic.h>
#include "file/bytes.h"
#include "other/blake3/blake3.h"

typedef struct { uint8_t b[32]; } ShelfKey;
/// `dir`: NULL for nowhere. `worth`: what took so many milliseconds is written down. `cap`: how many bytes the folder may hold.
typedef struct Shelf { const char *dir; double worth; uint64_t cap; _Atomic uint64_t since; } Shelf;
#define SHELF_WORTH 250.
#define SHELF_CAP ((uint64_t)4096 << 20)
/// The largest thing that is kept.
#define SHELF_MOST ((size_t)320 << 20)

/// What names a thing: BLAKE3 of the bytes told.
ShelfKey shelf_key(const void *of, size_t n);
/// Another thing found out of the one with this key.
ShelfKey shelf_key_with(const ShelfKey *k, const void *of, size_t n);
/// The last 32 bytes of what lies at `path`: of all before them, and of its folder's and its own name.
ShelfKey shelf_tag(const void *all, size_t n, const char *path);
/// The build of this program: its file's size and when it was written.
uint64_t shelf_build(void);
/// What lies there of this kind and key, without its check; false when nothing does, or it is not whole. It counts as used now.
bool shelf_get(Mem *m, const Shelf *s, const char *kind, const ShelfKey *key, Bytes *out);
/// Writes it down, or does not: that is no matter but of time. Every so often the folder is trimmed after.
void shelf_put(Shelf *s, const char *kind, const ShelfKey *key, const Bytes *b);
/// The same of what is written straight into `all`, so that a large thing lies in memory once: begin, put it after what is there already, end.
void shelf_begin(Mem *m, Bytes *all, size_t most);
void shelf_end(Mem *m, Shelf *s, const char *kind, const ShelfKey *key, Bytes *all);
/// The same of what is too large to lie there twice, or once: what stands in a list is taken from it, and the list is empty again.
typedef struct { Mem m; Shelf *s; FilePour to; blake3_hasher h; const char *path; size_t n; } ShelfPour;
void shelf_pour_begin(ShelfPour *p, Shelf *s, const char *kind, const ShelfKey *key);
void shelf_pour(ShelfPour *p, Bytes *b);
void shelf_pour_list(ShelfPour *p, const void *of, size_t n, size_t size);      // as `shelf_list` lays one
void shelf_pour_end(ShelfPour *p);
/// Holds what `shelf_put` wrote in a folder within `cap` bytes, what was used longest ago gone first; what else lies there is not counted
/// and stays. How many files went, and how many bytes.
size_t shelf_trim(const char *dir, uint64_t cap, uint64_t *freed);
/// Whoever makes room there says what went: the file's name and when it was last used. Where this build of the program put it there and used it within
/// hours, whoever works there has too little room: that is written down, and `shelf_short` is true of it once, and not again for a day.
void shelf_went(const char *dir, const char *name, int64_t used);
bool shelf_short(const char *dir);

// ---- lists as bytes, each with its length before it
typedef struct { const uint8_t *p; size_t n; } ShelfRead;
void shelf_list(Mem *m, Bytes *to, const void *p, size_t n, size_t size);
/// The next of them, of things so large; false when it is not all there. NULL for none at all.
bool shelf_next(Mem *m, ShelfRead *r, size_t size, void **p, size_t *n);
#define SHELF_LIST(m, to, list) do { __auto_type l_ = (list); shelf_list(m, to, l_.p, l_.n, sizeof *l_.p); } while (0)
#define SHELF_NEXT(m, r, list) ({ __auto_type l_ = &(list); void *p_ = NULL; size_t n_ = 0; bool ok_ = shelf_next(m, r, sizeof *l_->p, &p_, &n_); l_->p = p_; l_->n = l_->cap = n_; ok_; })
#define SHELF_ONE(m, to, x) bytes_put(m, to, &(x), sizeof(x))
#define SHELF_THAT(r, x) shelf_that(r, &(x), sizeof(x))
bool shelf_that(ShelfRead *r, void *to, size_t n);
