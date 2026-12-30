// src/shelf.rs and the disk of src/cache.rs in C.
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "base/vec.h"
#include "paint/shelf.h"

static const uint8_t HEAD[8] = {'a', 'r', 't', '-', 'c', 0, 0, 1};

ShelfKey shelf_key(const void *of, size_t n) {
    blake3_hasher h;
    ShelfKey k;
    blake3_hasher_init(&h);
    blake3_hasher_update(&h, of, n);
    blake3_hasher_finalize(&h, k.b, sizeof k.b);
    return k;
}
ShelfKey shelf_key_with(const ShelfKey *with, const void *of, size_t n) {
    blake3_hasher h;
    ShelfKey k;
    blake3_hasher_init(&h);
    blake3_hasher_update(&h, with->b, sizeof with->b);
    blake3_hasher_update(&h, of, n);
    blake3_hasher_finalize(&h, k.b, sizeof k.b);
    return k;
}
uint64_t shelf_build(void) {
#ifdef SHELF_BUILD
    return SHELF_BUILD;                                              // whoever works on one part and knows that all else on the shelf is as it was
#endif
    struct stat s;
    if (stat("/proc/self/exe", &s)) return 0;
    uint64_t at = (uint64_t)s.st_mtim.tv_sec * 1000000000u + (uint64_t)s.st_mtim.tv_nsec, n = (uint64_t)s.st_size;
    return at ^ (n << 40 | n >> 24);
}

/// Letters one after another, a 0 after them.
static const char *said(Mem *m, const char *a, const char *b, const char *c) {
    size_t cap = 0, x = strlen(a), y = strlen(b), z = strlen(c);
    char *t = mem_grow(m, NULL, &cap, x + y + z + 1, 1);
    memcpy(t, a, x);
    memcpy(t + x, b, y);
    memcpy(t + x + y, c, z + 1);
    return t;
}
static const char *path_of(Mem *m, const Shelf *s, const char *kind, const ShelfKey *key) {
    char name[64];
    int n = snprintf(name, sizeof name, "%016llx-", (unsigned long long)shelf_build());
    for (size_t i = 0; i < 20; i++) n += snprintf(name + n, sizeof name - (size_t)n, "%02x", key->b[i]);
    return said(m, said(m, s->dir, "/", kind), "/", name);
}

/// The end of a file's seal: its name goes in too, so that a file under another's is none.
static ShelfKey sealed(blake3_hasher *h, const char *path) {
    ShelfKey k;
    const char *of = path + strlen(path);
    for (int up = 0; of > path && (of[-1] != '/' || ++up < 2); of--) {}
    blake3_hasher_update(h, of, strlen(of));
    blake3_hasher_finalize(h, k.b, sizeof k.b);
    return k;
}
ShelfKey shelf_tag(const void *all, size_t n, const char *path) {
    blake3_hasher h;
    blake3_hasher_init(&h);
    blake3_hasher_update(&h, all, n);
    return sealed(&h, path);
}

bool shelf_get(Mem *m, const Shelf *s, const char *kind, const ShelfKey *key, Bytes *out) {
    if (!s || !s->dir) return false;
    const char *path = path_of(m, s, kind, key);
    Wrong w;
    Bytes b = {0};
    if (!file_load(m, path, SHELF_MOST + 40, &b, &w) || b.n < 40 || memcmp(b.p, HEAD, 8)) return false;
    ShelfKey tag = shelf_tag(b.p, b.n - 32, path);
    if (memcmp(tag.b, b.p + b.n - 32, 32)) return false;
    // What is used stays: the folder is held under its cap by when a file was last written.
    (void)!utimensat(AT_FDCWD, path, NULL, 0);
    *out = (Bytes){b.p + 8, b.n - 40, b.n - 40};
    return true;
}
/// A folder and all above it.
static bool folder(Mem *m, const char *path) {
    size_t cap = 0, n = strlen(path) + 1;
    char *b = mem_grow(m, NULL, &cap, n, 1);
    memcpy(b, path, n);
    for (size_t i = 1; i < n; i++) if (b[i] == '/' || !b[i]) {
        char was = b[i];
        b[i] = 0;
        if (mkdir(b, 0777) && errno != EEXIST) return false;
        b[i] = was;
    }
    return true;
}
void shelf_begin(Mem *m, Bytes *all, size_t most) {
    *all = (Bytes){0};
    SIZED(m, *all, 8 + most + 32);
    all->n = 0;
    bytes_put(m, all, HEAD, 8);
}
/// So much more lies there: now and then the folder is trimmed. The first of a run always: a call with no daemon has no other time to.
static void put_more(Shelf *s, size_t n) {
    if (atomic_fetch_add_explicit(&s->since, n, memory_order_relaxed) != 0 && atomic_load_explicit(&s->since, memory_order_relaxed) <= s->cap / 16) return;
    atomic_store_explicit(&s->since, 1, memory_order_relaxed);
    uint64_t freed;
    shelf_trim(s->dir, s->cap, &freed);
}
void shelf_end(Mem *b, Shelf *s, const char *kind, const ShelfKey *key, Bytes *all) {
    if (!s || !s->dir || all->n > 8 + SHELF_MOST) return;
    Mem m;
    mem_open(&m);
    Wrong w;
    const char *path = path_of(&m, s, kind, key);
    const ShelfKey tag = shelf_tag(all->p, all->n, path);
    bytes_put(b, all, tag.b, 32);
    if (folder(&m, said(&m, s->dir, "/", kind)) && file_save(path, all->p, all->n, &w)) put_more(s, all->n);
    mem_close(&m);
}
static void pour_raw(ShelfPour *p, const void *of, size_t n) {
    if (!n) return;
    blake3_hasher_update(&p->h, of, n);
    file_pour(&p->to, of, n);
    p->n += n;
}
void shelf_pour_begin(ShelfPour *p, Shelf *s, const char *kind, const ShelfKey *key) {
    *p = (ShelfPour){.s = s, .to = {.f = -1}};
    mem_open(&p->m);
    blake3_hasher_init(&p->h);
    p->path = s && s->dir ? path_of(&p->m, s, kind, key) : "";
    if (*p->path && folder(&p->m, said(&p->m, s->dir, "/", kind))) file_pour_begin(&p->m, &p->to, p->path);
    pour_raw(p, HEAD, 8);
}
void shelf_pour(ShelfPour *p, Bytes *b) { pour_raw(p, b->p, b->n); b->n = 0; }
void shelf_pour_list(ShelfPour *p, const void *of, size_t n, size_t size) { const uint64_t many = n; pour_raw(p, &many, 8); pour_raw(p, of, n * size); }
void shelf_pour_end(ShelfPour *p) {
    const ShelfKey tag = sealed(&p->h, p->path);
    file_pour(&p->to, tag.b, sizeof tag.b);
    if (file_pour_end(&p->to, p->n <= 8 + SHELF_MOST)) put_more(p->s, p->n + sizeof tag.b);
    mem_close(&p->m);
}
void shelf_put(Shelf *s, const char *kind, const ShelfKey *key, const Bytes *b) {
    if (!s || !s->dir || b->n > SHELF_MOST) return;
    Mem m;
    Bytes all;
    mem_open(&m);
    shelf_begin(&m, &all, b->n);
    bytes_put(&m, &all, b->p, b->n);
    shelf_end(&m, s, kind, key, &all);
    mem_close(&m);
}

typedef struct { int64_t sec, ns; uint64_t n; const char *path; } Lying;
LIST(Lying, Lyings);
/// A name `path_of` gives, or one of a file being written (file_save), which whoever was stopped at it leaves behind.
static bool our_name(const char *n) {
    return strspn(n, "0123456789abcdef") == 16 && n[16] == '-' && strspn(n + 17, "0123456789abcdef") == 40 && (!n[57] || !strncmp(n + 57, ".part-", 6));
}
/// Only what `shelf_put` wrote: the folder is whatever somebody named, their own files may lie in it, and none of those is ever touched.
static void walk(Mem *m, const char *dir, bool kind, Lyings *out) {
    DIR *d = opendir(dir);
    if (!d) return;
    for (struct dirent *e; (e = readdir(d));) {
        if (e->d_name[0] == '.' || (kind && !our_name(e->d_name))) continue;
        const char *path = said(m, dir, "/", e->d_name);
        struct stat s;
        if (lstat(path, &s)) continue;
        if (S_ISDIR(s.st_mode) && !kind) walk(m, path, true, out);
        else if (S_ISREG(s.st_mode) && kind) { const struct timespec at = file_used(path, &s); PUSH(m, *out, (Lying){at.tv_sec, at.tv_nsec, (uint64_t)s.st_size, path}); }
    }
    closedir(d);
}
static int older(const void *a_, const void *b_) {
    const Lying *a = a_, *b = b_;
    if (a->sec != b->sec) return a->sec < b->sec ? -1 : 1;
    if (a->ns != b->ns) return a->ns < b->ns ? -1 : 1;
    if (a->n != b->n) return a->n < b->n ? -1 : 1;
    return strcmp(a->path, b->path);
}
size_t shelf_trim(const char *dir, uint64_t cap, uint64_t *freed) {
    Mem m;
    mem_open(&m);
    Lyings left = {0};
    size_t gone = 0;
    uint64_t held = 0;
    *freed = 0;
    walk(&m, dir, false, &left);
    for (size_t i = 0; i < left.n; i++) held += left.p[i].n;
    if (left.n) qsort(left.p, left.n, sizeof *left.p, older);
    // Notes of a few bytes, of how large a thing was painted and the like, go only when all else is gone: they free nothing, and a draft hangs on them.
    enum { NOTE = 256 };
    for (int notes = 0; notes < 2; notes++) for (size_t i = 0; i < left.n && held > cap; i++) {
        if ((left.p[i].n <= NOTE) != notes || unlink(left.p[i].path)) continue;
        held -= left.p[i].n;
        gone++;
        shelf_went(dir, left.p[i].path, left.p[i].sec);
        *freed += left.p[i].n;
    }
    mem_close(&m);
    return gone;
}
static const char SHORT[] = "/short", SHORT_TOLD[] = "/short.told";
enum { SOON = 6 * 3600, DAY = 24 * 3600 };
void shelf_went(const char *dir, const char *path, int64_t used) {
    char own[24];
    const int64_t now = (int64_t)time(NULL);
    const char *name = strrchr(path, '/');
    name = name ? name + 1 : path;
    snprintf(own, sizeof own, "%016llx-", (unsigned long long)shelf_build());
    if (now - used > SOON || strncmp(name, own, 17)) return;
    Mem m;
    mem_open(&m);
    struct stat s;
    if (stat(said(&m, dir, SHORT_TOLD, ""), &s) || now - (int64_t)s.st_mtim.tv_sec > DAY) {
        const int f = open(said(&m, dir, SHORT, ""), O_WRONLY | O_CREAT | O_CLOEXEC, 0666);
        if (f >= 0) close(f);
    }
    mem_close(&m);
}
bool shelf_short(const char *dir) {
    if (!dir) return false;
    Mem m;
    mem_open(&m);
    // Of several calls that look at once one gets it.
    const char *told = said(&m, dir, SHORT_TOLD, "");
    const bool is = !rename(said(&m, dir, SHORT, ""), told);
    if (is) (void)!utimensat(AT_FDCWD, told, NULL, 0);
    mem_close(&m);
    return is;
}

void shelf_list(Mem *m, Bytes *to, const void *p, size_t n, size_t size) {
    uint64_t many = n;
    bytes_put(m, to, &many, 8);
    bytes_put(m, to, p, n * size);
}
bool shelf_that(ShelfRead *r, void *to, size_t n) {
    if (r->n < n) return false;
    copy(to, r->p, n);
    r->p += n;
    r->n -= n;
    return true;
}
bool shelf_next(Mem *m, ShelfRead *r, size_t size, void **p, size_t *n) {
    uint64_t many;
    if (!shelf_that(r, &many, 8) || many > r->n / size) return false;
    *n = 0;
    *p = NULL;
    if (many) *p = mem_grow(m, NULL, n, (size_t)many, size);
    *n = (size_t)many;
    return shelf_that(r, *p, (size_t)many * size);
}
