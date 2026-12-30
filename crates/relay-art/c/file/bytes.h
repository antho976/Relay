// Bytes: a list of them that grows, room for many small things that go together, and saving a file so that the old one is
// never lost to a new one that was not whole.
#pragma once
#include <string.h>
#include <time.h>
#include "base/safe.h"

LIST(uint8_t, Bytes);

/// `n` more bytes at the end of the list, to be written by the caller.
static inline uint8_t *bytes_more(Mem *m, Bytes *b, size_t n) {
    if (n > b->cap - b->n) { if (n > SIZE_MAX / 4) give_up("a list longer than memory"); b->p = mem_grow(m, b->p, &b->cap, b->n + n, 1); }
    uint8_t *at = b->p + b->n;
    b->n += n;
    return at;
}
static inline void bytes_put(Mem *m, Bytes *b, const void *from, size_t n) {
    if (!n) return;
    uint8_t *to = bytes_more(m, b, n);
    if (!to) give_up("bytes without a place");
    memcpy(to, from, n);
}
static inline void bytes_u32(Mem *m, Bytes *b, uint32_t x) { uint8_t *p = bytes_more(m, b, 4); for (int i = 0; i < 4; i++) p[i] = (uint8_t)(x >> 8 * i); }

/// Room for small things that stay where they are: a piece of a larger block each, all of them gone with their `Mem`.
typedef struct { uint8_t *p; size_t left; } Room;
void *file_room(Mem *m, Room *r, size_t bytes);

/// Why something was not done, in words for whoever asked.
typedef struct { char why[240]; } Wrong;
bool file_wrong(Wrong *w, const char *how, ...) __attribute__((format(printf, 2, 3)));   // always false

/// Saves a file: written beside its place, flushed to the disk, read back and compared, and only then put in the old one's
/// place, all at once. Whatever goes wrong, the old file is as it was and nothing is left beside it.
bool file_save(const char *path, const void *bytes, size_t n, Wrong *w);
/// The same of what is written as it is made, so that it need not lie in memory whole; it is not read back, so what is in it has to tell by itself
/// whether it is good. `f` -1: something went wrong, and all that is still poured goes nowhere.
typedef struct { char *path, *part; int f; } FilePour;
void file_pour_begin(Mem *m, FilePour *to, const char *path);
void file_pour(FilePour *to, const void *bytes, size_t n);
/// Puts it in its place; or, where it is not `good` or could not be written, takes it away. Whether it is there now.
bool file_pour_end(FilePour *to, bool good);
bool file_dead(long pid);        // whether that program is no more
/// When a file was last written, for whoever keeps the newest of many. The clock may have been turned back since: what is of a time to come would be the newest for as
/// long, and whatever is written now the first to go. Such a one is of ten seconds ago, and says so from then on.
struct stat;
struct timespec file_used(const char *path, const struct stat *s);
/// Takes away what was being written in the place of `path`, here or in service/paths.c, when its program ended: its names, of programs that are no more.
void file_orphans(const char *path);
/// A whole file, no longer than `most`.
bool file_load(Mem *m, const char *path, size_t most, Bytes *out, Wrong *w);
