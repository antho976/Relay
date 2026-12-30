// Where a call may read and write, and files read and written: `inside`, the write roots, `write_atomic` of src/service.rs.
#define _GNU_SOURCE
#include "file/near.h"
#include "service/guard.h"
#include "service/in.h"
#include "probe/pack.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

const char *service_near(Mem *m, const char *path, const char *rel, const char *why) {
    if (strncmp(why, "No such file", 12) && strncmp(why, "Not a directory", 15)) return why;
    const char *more = file_near(m, path, rel);
    return *more ? jot_fmt(m, "no such file%s", more) : why;
}
const char *service_os(Mem *m, int e) { char b[160]; return jot_fmt(m, "%s (os error %d)", strerror_r(e, b, sizeof b), e); }
Tree *service_fail(Mem *m, const char *how, ...) {
    va_list a, b;
    va_start(a, how);
    va_copy(b, a);
    int n = vsnprintf(NULL, 0, how, b);
    va_end(b);
    size_t cap = 0, room = (size_t)(n < 0 ? 0 : n) + 1;
    char *p = mem_grow(m, NULL, &cap, room, 1);
    if (n > 0) vsnprintf(p, room, how, a);
    va_end(a);
    Tree *v = jot_object(m), *e = jot_object(m);
    jot_set(m, v, "ok", jot_bool(m, false));
    jot_set(m, e, "message", jot_words(m, jot_t(p)));
    jot_set(m, v, "error", e);
    return v;
}
/// realpath of the C library in memory of ours; NULL, and errno says why.
static const char *real(Mem *m, const char *p) {
    char *r = realpath(p, NULL);
    if (!r) return NULL;
    const char *o = jot_word_of(m, jot_t(r));
    free(r);
    return o;
}
static bool lies_in(const char *path, const char *root) { size_t n = strlen(root); return !strncmp(path, root, n) && (n == 1 || !path[n] || path[n] == '/'); }
static const char *joined(Mem *m, const char *a, const char *b) { return *b == '/' ? b : jot_fmt(m, "%s%s%s", a, a[0] && a[strlen(a) - 1] == '/' ? "" : "/", b); }

const char *service_inside(Mem *m, const char *root, Text rel, Tree **wrong) {
    const char *top = real(m, root), *real_ = NULL;
    if (!top) { *wrong = service_fail(m, "root %s: %s", root, service_os(m, errno)); return NULL; }
    // A path ends at a zero for the machine, and would be another one there than the one that was looked at here.
    if (rel.n && memchr(rel.p, 0, rel.n)) { *wrong = service_fail(m, "%s: file name contained an unexpected NUL byte", jot_word_of(m, rel)); return NULL; }
    const char *asked = jot_word_of(m, rel), *full = joined(m, top, asked);
    size_t n = strlen(full), cap = 0;
    char *probe = mem_grow(m, NULL, &cap, n + 1, 1);
    copy(probe, full, n);
    Words tail = {0};
    // The nearest part that exists decides where it really is.
    while (!(real_ = real(m, probe))) {
        n = strlen(probe);
        for (;;) {                          // slashes at its end and `.` name nothing
            if (n > 1 && probe[n - 1] == '/') probe[--n] = 0;
            else if (n > 2 && probe[n - 1] == '.' && probe[n - 2] == '/') { n -= 1; probe[n] = 0; }
            else break;
        }
        char *cut = strrchr(probe, '/');
        if (!cut || !cut[1] || !strcmp(cut + 1, "..")) { *wrong = service_fail(m, "%s is not inside the worktree", asked); return NULL; }
        PUSH(m, tail, jot_word_of(m, jot_t(cut + 1)));
        cut[cut == probe] = 0;
    }
    for (size_t i = tail.n; i-- > 0;) real_ = joined(m, real_, tail.p[i]);
    if (!lies_in(real_, top)) { *wrong = service_fail(m, "%s is outside the worktree %s: use a folder inside it, or --root a folder that holds both", asked, top); return NULL; }
    return real_;
}

Tree *service_write_roots(Mem *m) {
    const char *all = getenv("RELAY_ART_WRITE_ROOTS");
    Tree *l = jot_list(m);
    for (; all && *all;) {
        size_t n = strcspn(all, ":");
        if (n && *all == '/') jot_push(m, l, jot_words(m, (Text){all, n}));
        all += n;
        if (*all) all++;
    }
    return l->n ? l : NULL;
}
bool duty_may_use(Mem *m, const char *root, const Tree *req) {
    const Tree *l = jot_get(req, "write_roots");
    bool any = false;
    const char *at = real(m, root);
    for (size_t i = 0; l->kind == JSON_LIST && i < l->n; i++) {
        Text t;
        if (!jot_word(l->p[i].is, &t)) continue;
        any = true;
        const char *w = t.n && !memchr(t.p, 0, t.n) ? real(m, jot_word_of(m, t)) : NULL;
        if (at && w && lies_in(at, w)) return true;
    }
    return !any;
}

const char *service_read(Mem *m, const char *path, bool text, Bytes *out) {
    enum { MORE = 1 << 16 };
    static const size_t MOST = ((size_t)2 << 30) - 1;          // an int holds it, so that "%.*s" can say any part of it
    *out = (Bytes){0};
    int f = open(path, O_RDONLY | O_CLOEXEC);
    if (f < 0) return service_os(m, errno);
    struct stat s;
    if (!fstat(f, &s) && s.st_size > 0) { if ((uint64_t)s.st_size > MOST) { close(f); return "a file of more than 2 GB"; } SIZED(m, *out, (size_t)s.st_size + 1); out->n = 0; }
    for (;;) {
        size_t room = out->cap - out->n > MORE ? out->cap - out->n : MORE;
        ssize_t k = read(f, bytes_more(m, out, room), room);
        int e = errno;
        out->n -= room - (size_t)(k > 0 ? k : 0);
        if (k < 0 && e == EINTR) continue;
        if (k < 0) { close(f); return service_os(m, e); }
        if (!k) break;
        if (out->n > MOST) { close(f); return "a file of more than 2 GB"; }
    }
    close(f);
    if (text) for (size_t at = 0, n; at < out->n; at += n) {
        if (out->p[at] < 0x80) { n = 1; continue; }
        if (jot_letter((Text){(const char *)out->p, out->n}, at, &n) == 0xFFFD && n == 1) return "stream did not contain valid UTF-8";
    }
    return text ? NULL : probe_whole(m, path, out);
}
const char *service_read_if(Mem *m, const char *path, bool text, Bytes *out, bool *is) {
    struct stat s;
    *out = (Bytes){0};
    *is = !(stat(path, &s) && (errno == ENOENT || errno == ENOTDIR));
    return *is ? service_read(m, path, text, out) : NULL;
}
const char *service_folder(Mem *m, const char *path) {
    struct stat s;
    // As std has it: the folder itself first, and what it lies in only where that is not there.
    if (!*path || !mkdir(path, 0777)) return NULL;
    if (errno == ENOENT) {
        size_t n = strlen(path);
        while (n > 1 && path[n - 1] == '/') n--;
        while (n && path[n - 1] != '/') n--;
        while (n > 1 && path[n - 1] == '/') n--;
        const char *why = n && n < strlen(path) ? service_folder(m, jot_word_of(m, (Text){path, n})) : service_os(m, ENOENT);
        if (why) return why;
        if (!mkdir(path, 0777)) return NULL;
    }
    int e = errno;
    return !stat(path, &s) && S_ISDIR(s.st_mode) ? NULL : service_os(m, e);
}
const char *service_unlike(Mem *m) {
    static _Atomic uint64_t many;           // counts what this program wrote, and nothing hangs on it but a name
    return jot_fmt(m, "%d-%llu", (int)getpid(), (unsigned long long)atomic_fetch_add(&many, 1));
}
/// A new file, on the drive when this ends and not only on its way there: else a name given to it could outlast what is in it when the power goes.
const char *duty_write_new(Mem *m, const char *path, const void *p, size_t n) {
    int f = open(path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0666);
    if (f < 0) return service_os(m, errno);
    const uint8_t *b = p;
    const size_t all = n;
    bool tried = !guard_trial;
    while (n) {
        if (!tried && n < all) { tried = true; guard_trial("write", NULL); }
        ssize_t k = write(f, b, tried ? n : n / 2 + 1);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) { int e = errno; close(f); unlink(path); return service_os(m, e); }
        b += k;
        n -= (size_t)k;
    }
    // Some file systems have no such thing; there is nothing more to be had of those.
    if (fsync(f) && errno != EINVAL && errno != ENOTSUP) { int e = errno; close(f); unlink(path); return service_os(m, e); }
    if (close(f)) { int e = errno; unlink(path); return service_os(m, e); }
    return NULL;
}
void duty_names_kept(const char *dir) {
    int d = open(dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (d >= 0) { fsync(d); close(d); }
}
const char *service_write(Mem *m, const char *path, const void *p, size_t n) {
    const char *cut = strrchr(path, '/'), *why = cut && cut > path ? service_folder(m, jot_word_of(m, (Text){path, (size_t)(cut - path)})) : NULL;
    if (why) return why;
    file_orphans(path);
    const char *tmp = jot_fmt(m, "%s.tmp%s", path, service_unlike(m));
    why = duty_write_new(m, tmp, p, n);
    if (why) return why;
    if (guard_trial) guard_trial("move", NULL);
    if (rename(tmp, path)) { int e = errno; unlink(tmp); return service_os(m, e); }
    duty_names_kept(cut ? cut > path ? jot_word_of(m, (Text){path, (size_t)(cut - path)}) : "/" : ".");
    return NULL;
}
/// The program that was writing a file of this name; 0: it is no such name. `X.tmp<pid>-<n>` and `.X.<pid>-<n>.tmp` are of here, `X.part-<pid>-<n>` of file/save.c, `model.part-<pid>-<n>.glb` of adopt.c, `.film-<pid>-<letters>.mp4` of view/film_run.c.
static long writer_of(const char *name) {
    const char *at = NULL, *end = name + strlen(name);
    if (!strncmp(name, ".film-", 6)) { const size_t k = strspn(name + 6, "0123456789"); return k && k < 10 && name[6 + k] == '-' ? strtol(name + 6, NULL, 10) : 0; }
    if (!strncmp(name, "model.part-", 11) && !strcmp(end - 4, ".glb")) end -= 4;
    for (const char *p = name; (p = strstr(p, ".tmp")); p++) if (p[4]) at = p + 4;
    if (!at) for (const char *p = name; (p = strstr(p, ".part-")); p++) at = p + 6;
    if (!at && name[0] == '.' && end - name > 5 && !strcmp(end - 4, ".tmp")) { end -= 4; at = end; while (at > name && at[-1] != '.') at--; }
    if (!at) return 0;
    const size_t pid = strspn(at, "0123456789");
    if (!pid || pid > 9 || at[pid] != '-') return 0;
    const char *n = at + pid + 1;
    const size_t k = strspn(n, "0123456789");
    return k && n + k == end ? strtol(at, NULL, 10) : 0;
}
size_t service_swept(Mem *m, const char *dir, int deep, long pid) {
    size_t gone = 0;
    DIR *d = opendir(dir);
    for (const struct dirent *e; d && (e = readdir(d));) {
        struct stat s;
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        const char *at = joined(m, dir, e->d_name);
        if (lstat(at, &s)) continue;
        if (S_ISDIR(s.st_mode) && deep && strcmp(e->d_name, ".git")) { gone += service_swept(m, at, deep - 1, pid); continue; }
        const long of = S_ISREG(s.st_mode) ? writer_of(e->d_name) : 0;
        if (of && (pid ? of == pid : file_dead(of)) && !unlink(at)) gone++;
    }
    if (d) closedir(d);
    return gone;
}
Text service_base64(Mem *m, const uint8_t *p, size_t n) {
    static const char T[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    Bytes o = {0};
    for (size_t i = 0; i < n; i += 3) {
        size_t left = n - i;
        uint32_t x = (uint32_t)p[i] << 16 | (left > 1 ? (uint32_t)p[i + 1] << 8 : 0) | (left > 2 ? p[i + 2] : 0);
        for (size_t k = 0; k < 4; k++) PUSH(m, o, (uint8_t)(k <= left ? T[x >> (18 - 6 * k) & 63] : '='));
    }
    return (Text){(const char *)o.p, o.n};
}
const char *service_nearest(Mem *m, Text name, const char *const *names, size_t n) {
    StarRules rules = star_rules();
    return star_nearest(star_open(m, &rules), name, names, n);
}
