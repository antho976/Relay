#include "file/json.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

enum { PIECE = 1 << 20 };

void *file_room(Mem *m, Room *r, size_t bytes) {
    if (bytes > SIZE_MAX / 4) give_up("a thing larger than memory");
    size_t n = (bytes + 15) & ~(size_t)15, cap = 0;
    if (n > PIECE / 8) return mem_grow(m, NULL, &cap, n, 1);
    if (n > r->left) { r->p = mem_grow(m, NULL, &cap, PIECE, 1); r->left = cap; }
    void *at = r->p;
    if (!at) give_up("no room");
    r->p += n;
    r->left -= n;
    return at;
}

bool file_wrong(Wrong *w, const char *how, ...) {
    va_list a;
    va_start(a, how);
    const int n = vsnprintf(w->why, sizeof w->why, how, a);
    va_end(a);
    // Too long, it ends before the letter it was cut in: half a one would make no JSON of the answer it is told in.
    if (n >= (int)sizeof w->why) w->why[utf8_good((const uint8_t *)w->why, sizeof w->why - 1)] = 0;
    return false;
}

/// Reads until `n` bytes or the end: how many, or -1.
static ssize_t read_all(int f, uint8_t *to, size_t n) {
    size_t had = 0;
    while (had < n) {
        ssize_t r = read(f, to + had, n - had);
        if (r < 0 && errno == EINTR) continue;
        if (r < 0) return -1;
        if (!r) break;
        had += (size_t)r;
    }
    return (ssize_t)had;
}

/// Whether the file holds just these bytes; `back` is room for a PIECE of it.
static bool holds(uint8_t *back, const char *path, const uint8_t *bytes, size_t n) {
    int f = open(path, O_RDONLY | O_CLOEXEC);
    if (f < 0) return false;
    bool same = true;
    for (size_t at = 0; same; ) {
        ssize_t r = read_all(f, back, PIECE);
        if (r < 0 || (size_t)r > n - at) { same = false; break; }
        if (!r) { same = at == n; break; }
        same = !memcmp(back, bytes + at, (size_t)r);
        at += (size_t)r;
    }
    close(f);
    return same;
}

static bool write_all(int f, const uint8_t *from, size_t n) {
    while (n) {
        ssize_t w = write(f, from, n < 1 << 30 ? n : 1 << 30);
        if (w < 0 && errno == EINTR) continue;
        if (w <= 0) return false;
        from += w;
        n -= (size_t)w;
    }
    return true;
}

static bool save_in(Mem *m, const char *asked, const uint8_t *bytes, size_t n, Wrong *w) {
    Room r = {0};
    // Where a link points to, so the link stays one.
    char real[PATH_MAX];
    const char *from = realpath(asked, real) ? real : asked;
    size_t len = strlen(from) + 1;
    char *path = file_room(m, &r, len), *part = file_room(m, &r, len + 32), *dir = file_room(m, &r, len + 2);
    memcpy(path, from, len);
    struct stat old;
    bool there = !stat(path, &old);
    if (there && !S_ISREG(old.st_mode)) return file_wrong(w, "%s: not a file", asked);
    // All the room there is need of, before there is a file beside it: where there is none left the job ends here, and nothing stays behind.
    size_t cap = 0;
    uint8_t *back = mem_grow(m, NULL, &cap, PIECE, 1);
    int f = -1;
    for (unsigned i = 0; i < 1000 && f < 0; i++) {
        snprintf(part, len + 32, "%s.part-%ld-%u", path, (long)getpid(), i);
        f = open(part, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
        if (f < 0 && errno != EEXIST) break;
    }
    if (f < 0) return file_wrong(w, "%s: %s", part, strerror(errno));
    bool ok = !(there && fchmod(f, old.st_mode & 07777)) && write_all(f, bytes, n) && !fsync(f);
    int e = errno;
    if (close(f) && ok) { ok = false; e = errno; }
    if (!ok) { unlink(part); return file_wrong(w, "%s: not written: %s", asked, strerror(e)); }
    if (!holds(back, part, bytes, n)) { unlink(part); return file_wrong(w, "%s: what was written does not read back the same; the old file is as it was", asked); }
    if (rename(part, path)) { e = errno; unlink(part); return file_wrong(w, "%s: %s", asked, strerror(e)); }
    // That it has this name now is flushed too. Some file systems have no such thing for a folder: the file is there all the same.
    char *cut = strrchr(path, '/');
    if (cut) { memcpy(dir, path, (size_t)(cut - path) + 1); dir[cut - path + 1] = 0; } else { dir[0] = '.'; dir[1] = 0; }
    int d = open(dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (d >= 0) { fsync(d); close(d); }
    return true;
}

bool file_dead(long pid) {
    char at[32], b[512];
    snprintf(at, sizeof at, "/proc/%ld/stat", pid);
    const int f = open(at, O_RDONLY | O_CLOEXEC);
    if (f < 0) return errno == ENOENT || errno == ESRCH;
    const ssize_t n = read(f, b, sizeof b - 1);
    close(f);
    // Its state stands after its name, which may hold anything: one that has ended and whom nobody has asked about yet writes no more.
    b[n > 0 ? n : 0] = 0;
    const char *end = strrchr(b, ')');
    return n <= 0 || (end && !strncmp(end, ") ", 2) && (end[2] == 'Z' || end[2] == 'X'));
}
void file_orphans(const char *path) {
    const char *cut = strrchr(path, '/'), *base = cut ? cut + 1 : path;
    const size_t n = strlen(base);
    char dir[PATH_MAX], whole[PATH_MAX + 300];
    if (!n || (cut && (size_t)(cut - path) + 2 > sizeof dir)) return;
    if (cut) { memcpy(dir, path, (size_t)(cut - path) + 1); dir[cut - path + 1] = 0; } else { dir[0] = '.'; dir[1] = 0; }
    DIR *d = opendir(dir);
    if (!d) return;
    for (const struct dirent *e; (e = readdir(d));) {
        const char *at = e->d_name;
        if (strncmp(at, base, n)) continue;
        at += n;
        if (!strncmp(at, ".part-", 6)) at += 6; else if (!strncmp(at, ".tmp", 4)) at += 4; else continue;
        const size_t pid = strspn(at, "0123456789"), k = at[pid] == '-' ? strspn(at + pid + 1, "0123456789") : 0;
        if (!pid || pid > 9 || !k || at[pid + 1 + k]) continue;
        const int is = file_dead(strtol(at, NULL, 10)) ? snprintf(whole, sizeof whole, "%s/%s", dir, e->d_name) : 0;
        if (is > 0 && is < (int)sizeof whole) unlink(whole);
    }
    closedir(d);
}

struct timespec file_used(const char *path, const struct stat *s) {
    struct timespec now;
    if (clock_gettime(CLOCK_REALTIME, &now) || s->st_mtim.tv_sec <= now.tv_sec + 1) return s->st_mtim;
    now.tv_sec -= 10;
    (void)!utimensat(AT_FDCWD, path, (const struct timespec[]){now, now}, AT_SYMLINK_NOFOLLOW);
    return now;
}
bool file_save(const char *path, const void *bytes, size_t n, Wrong *w) {
    Mem m;
    mem_open(&m);
    bool ok = save_in(&m, path, bytes, n, w);
    mem_close(&m);
    return ok;
}

void file_pour_begin(Mem *m, FilePour *to, const char *path) {
    Room r = {0};
    const size_t len = strlen(path) + 1;
    *to = (FilePour){.path = file_room(m, &r, len), .part = file_room(m, &r, len + 32), .f = -1};
    memcpy(to->path, path, len);
    for (unsigned i = 0; i < 1000 && to->f < 0; i++) {
        snprintf(to->part, len + 32, "%s.part-%ld-%u", path, (long)getpid(), i);
        to->f = open(to->part, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
        if (to->f < 0 && errno != EEXIST) break;
    }
}
void file_pour(FilePour *to, const void *bytes, size_t n) { if (to->f >= 0 && !write_all(to->f, bytes, n)) file_pour_end(to, false); }
bool file_pour_end(FilePour *to, bool good) {
    if (to->f < 0) return false;
    good = good && !fsync(to->f);
    good = !close(to->f) && good && !rename(to->part, to->path);
    if (!good) unlink(to->part);
    to->f = -1;
    return good;
}

bool file_load(Mem *m, const char *path, size_t most, Bytes *out, Wrong *w) {
    // Not waiting: a pipe by this name would be waited for without end before it could be told that it is no file.
    int f = open(path, O_RDONLY | O_CLOEXEC | O_NONBLOCK);
    if (f < 0) return file_wrong(w, "%s: %s", path, strerror(errno));
    struct stat s;
    if (fstat(f, &s) || !S_ISREG(s.st_mode)) { close(f); return file_wrong(w, "%s: not a file", path); }
    if ((uint64_t)s.st_size > most) { close(f); return file_wrong(w, "%s: %lld bytes, more than the %zu that are read", path, (long long)s.st_size, most); }
    SIZED(m, *out, (size_t)s.st_size);
    ssize_t r = read_all(f, out->p, out->n);
    int e = errno;
    close(f);
    if (r < 0) return file_wrong(w, "%s: %s", path, strerror(e));
    out->n = (size_t)r;
    return true;
}
