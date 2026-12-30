// See folder.h.
#include "probe/pack.h"
#include "file/near.h"
#include "view/folder.h"
#include "ask/look.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdlib.h>
#include <strings.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

LIST(const char *, Parts);
static const char *error(Mem *m, int e) { return ask_say(m, "%s (os error %d)", strerror(e), e); }
/// Its folders and its name, without the empty ones and those that stay where they are.
static Parts parts_of(Mem *m, const char *path) {
    Parts o = {0};
    for (const char *p = path; *p;) {
        size_t n = strcspn(p, "/");
        if (n && !(n == 1 && *p == '.')) PUSH(m, o, ask_say(m, "%.*s", (int)n, p));
        p += n;
        while (*p == '/') p++;
    }
    return o;
}
static const char *joined(Mem *m, const Parts *p, size_t n) {
    Bytes b = {0};
    for (size_t i = 0; i < n; i++) { bytes_put(m, &b, "/", 1); bytes_put(m, &b, p->p[i], strlen(p->p[i])); }
    if (!n) bytes_put(m, &b, "/", 1);
    PUSH(m, b, 0);
    return (const char *)b.p;
}
bool folder_inside(Mem *m, const char *root, const char *rel, const char **real, const char **why) {
    char whole[PATH_MAX], at[PATH_MAX];
    if (!realpath(root, whole)) { *why = ask_say(m, "root %s: %s", root, error(m, errno)); return false; }
    Parts p = parts_of(m, *rel == '/' ? rel : ask_say(m, "%s/%s", whole, rel));
    // The nearest part that exists decides where it really is.
    size_t n = p.n;
    struct stat s;
    while (stat(joined(m, &p, n), &s)) {
        if (!n || !strcmp(p.p[n - 1], "..")) { *why = ask_say(m, "%s is not inside the worktree", rel); return false; }
        n--;
    }
    if (!realpath(joined(m, &p, n), at)) { *why = ask_say(m, "%s: %s", rel, error(m, errno)); return false; }
    const char *o = ask_say(m, "%s", at);
    for (; n < p.n; n++) o = ask_say(m, "%s/%s", strcmp(o, "/") ? o : "", p.p[n]);
    size_t k = strcmp(whole, "/") ? strlen(whole) : 0;
    if (strncmp(o, whole, k) || (o[k] && o[k] != '/')) { *why = ask_say(m, "%s is outside the worktree %s: use a folder inside it, or --root a folder that holds both", rel, whole); return false; }
    *real = o;
    return true;
}
bool folder_read(Mem *m, const char *root, const char *rel, Bytes *out, const char **why) {
    const char *path;
    *out = (Bytes){0};
    if (!folder_inside(m, root, rel, &path, why)) return false;
    int f = open(path, O_RDONLY | O_CLOEXEC), e = f < 0 ? errno : 0;
    struct stat s;
    if (!e && fstat(f, &s)) e = errno;
    if (!e) {
        size_t room = s.st_size > 0 ? (size_t)s.st_size + 1 : 4096;
        for (;;) {
            uint8_t *to = bytes_more(m, out, room);
            ssize_t got = read(f, to, room);
            out->n -= room;
            if (got < 0 && errno == EINTR) continue;
            if (got < 0) e = errno;
            if (got <= 0) break;
            out->n += (size_t)got;
            if (out->cap - out->n < 4096) room = 1 << 20; else room = out->cap - out->n;
        }
    }
    if (f >= 0) close(f);
    if (e) {
        const char *more = e == ENOENT || e == ENOTDIR ? file_near(m, path, rel) : "";
        *why = *more ? ask_say(m, "%s: no such file%s", rel, more) : ask_say(m, "%s: %s", rel, error(m, e));
        return false;
    }
    if ((*why = probe_whole(m, path, out))) { *why = ask_say(m, "%s: %s", rel, *why); return false; }
    return true;
}
bool folder_make(Mem *m, const char *root, const char *rel, const char **dir, const char **why) {
    const char *path;
    if (!folder_inside(m, root, rel, &path, why)) return false;
    Parts p = parts_of(m, path);
    size_t n = p.n ? p.n - 1 : 0;
    *dir = joined(m, &p, n);
    for (size_t i = 1; i <= n; i++) {
        struct stat s;
        const char *one = joined(m, &p, i);
        if (mkdir(one, 0777) && !(errno == EEXIST && !stat(one, &s) && S_ISDIR(s.st_mode))) { *why = ask_say(m, "%s: %s", rel, error(m, errno)); return false; }
    }
    return true;
}
bool folder_write(Mem *m, const char *root, const char *rel, const void *bytes, size_t n, const char **why) {
    const char *dir, *path;
    Wrong w;
    if (!folder_make(m, root, rel, &dir, why) || !folder_inside(m, root, rel, &path, why)) return false;
    struct stat s;
    if (!stat(path, &s) && S_ISDIR(s.st_mode)) { *why = ask_say(m, "%s: %s", rel, error(m, EISDIR)); return false; }
    errno = 0;
    file_orphans(path);
    if (!file_save(path, bytes, n, &w)) { *why = ask_say(m, "%s: %s", rel, errno ? error(m, errno) : w.why); return false; }
    return true;
}

bool folder_json(Mem *m, const char *root, const char *rel, bool list, Json *out, bool *is, const char **why) {
    const char *path;
    Bytes b;
    JsonWrong w;
    struct stat s;
    *is = false;
    if (!folder_inside(m, root, rel, &path, why)) return false;
    if (stat(path, &s) && (errno == ENOENT || errno == ENOTDIR)) return true;
    if (!folder_read(m, root, rel, &b, why)) return false;
    if (!json_read(m, b.p, b.n, out, &w) || out->kind != (list ? JSON_LIST : JSON_OBJECT)) {
        *why = ask_say(m, "%s cannot be read any more, so nothing is written over it: mend it by hand, or move it away to begin a new one", rel);
        return false;
    }
    *is = true;
    return true;
}
bool folder_ours(Mem *m, const char *root, const char *rel, const char *key, const char **why) {
    const char *path;
    Bytes b;
    Json j;
    JsonWrong w;
    struct stat s;
    if (!folder_inside(m, root, rel, &path, why)) return false;
    if (stat(path, &s) || (folder_read(m, root, rel, &b, why) && json_read(m, b.p, b.n, &j, &w) && j.kind == JSON_OBJECT && json_get(&j, key)->kind != JSON_NULL)) return true;
    *why = ask_say(m, "%s is there already and is not one this call wrote: it would be written over. Say another out", rel);
    return false;
}
bool folder_hold_while(Mem *m, const char *root, const char *rel, bool (*go_on)(void *of), void *of, int *held, const char **why) {
    const char *dir;
    *held = -1;
    if (!folder_make(m, root, rel, &dir, why)) return false;
    int f = open(dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC), e = f < 0 ? errno : 0;
    // The first wait is of a millisecond, for most have it as long as a small file takes; an export may have it for a minute.
    long wait = 1000000;
    while (f >= 0 && flock(f, go_on ? LOCK_EX | LOCK_NB : LOCK_EX)) {
        if (errno == EINTR) continue;
        // A drive that knows no locks (some of a network's) is written to as before.
        if (errno != EWOULDBLOCK) break;
        if (!go_on(of)) { close(f); *why = NULL; return false; }
        nanosleep(&(struct timespec){.tv_nsec = wait}, NULL);
        if (wait < 50000000) wait *= 2;
    }
    if (f < 0) { *why = ask_say(m, "%s: %s", rel, error(m, e)); return false; }
    *held = f;
    return true;
}
bool folder_hold(Mem *m, const char *root, const char *rel, int *held, const char **why) { return folder_hold_while(m, root, rel, NULL, NULL, held, why); }
void folder_let(int held) { if (held >= 0) close(held); }

Doc *folder_fail(Mem *m, const char *why) {
    Doc *d = stuff_doc_object(m), *e = stuff_doc_object(m);
    stuff_doc_set(m, d, "ok", stuff_doc_true(m, false));
    stuff_doc_set(m, e, "message", stuff_doc_text(m, why));
    stuff_doc_set(m, d, "error", e);
    return d;
}
Doc *folder_wrong(Mem *m, const char *file, uint32_t line, uint32_t col, const char *message, const char *fix) {
    Doc *d = stuff_doc_object(m), *e = stuff_doc_object(m), *at = stuff_doc_object(m);
    stuff_doc_set(m, at, "file", stuff_doc_text(m, file));
    stuff_doc_set(m, at, "line", stuff_doc_whole(m, line));
    stuff_doc_set(m, at, "col", stuff_doc_whole(m, col));
    stuff_doc_set(m, e, "at", at);
    stuff_doc_set(m, e, "message", stuff_doc_text(m, message));
    stuff_doc_set(m, e, "fix", fix ? stuff_doc_text(m, fix) : stuff_doc_none(m));
    stuff_doc_set(m, d, "ok", stuff_doc_true(m, false));
    stuff_doc_set(m, d, "error", e);
    return d;
}
Bytes folder_text(Mem *m, const Doc *d) { JsonOut o = json_out(m, false); stuff_doc_put(&o, d); return o.to; }
enum { MARK = 5, CALLS = 24 };
const char *folder_mark(Mem *m, const Json *req, const char *but) {
    static const char *const OF[] = {"op", "root", "id", "write_roots", "path", "recipe", "asset", "figure", "name", "out", "fresh", "inline", "full", "cache", "gpu"};
    uint64_t sum = 0;
    if (req->kind != JSON_OBJECT) return "";
    // In whatever order it is said.
    for (size_t i = 0; i < req->n; i++) {
        const JsonPair *p = &req->pairs[i];
        bool of = p->is.kind == JSON_NULL || (but && strlen(but) == p->len && !memcmp(but, p->key, p->len)) || (p->len == 2 && !memcmp(p->key, "of", 2) && p->is.kind == JSON_TEXT);
        for (size_t k = 0; k < sizeof OF / sizeof *OF; k++) of |= strlen(OF[k]) == p->len && !memcmp(OF[k], p->key, p->len);
        if (of) continue;
        JsonOut o = json_out(m, false);
        json_say_n(&o, p->key, p->len);
        json_put(&o, &p->is);
        uint64_t h = 0xcbf29ce484222325ull;
        for (size_t k = 0; k < o.to.n; k++) h = (h ^ o.to.p[k]) * 0x100000001b3ull;
        sum += h | 1;
    }
    sum ^= sum >> 29;
    if (!sum) return "";
    char t[MARK + 1] = "-";
    for (int i = 1; i < MARK; i++, sum /= 32) t[i] = "abcdefghijkmnpqrstuvwxyz23456789"[sum % 32];
    return ask_say(m, "%s", t);
}
bool folder_picture(Mem *m, const char *root, const char *rel, const void *bytes, size_t n, const char **before, const char **why) {
    Mem own;
    const char *no;
    const uint8_t *is = NULL;
    size_t many = 0;
    mem_open(&own);
    Bytes b = {0};
    if (folder_read(&own, root, rel, &b, &no)) { is = b.p; many = b.n; }
    *before = NULL;
    if (many && (many != n || memcmp(is, bytes, n))) { const char *to = folder_beside(m, rel, ".before.png"); if (folder_write(m, root, to, is, many, &no)) *before = to; }
    mem_close(&own);
    return folder_write(m, root, rel, bytes, n, why);
}
typedef struct { char mark[MARK]; struct timespec last; } CallOf;
LIST(CallOf, CallsOf);
static bool later(struct timespec a, struct timespec b) { return a.tv_sec != b.tv_sec ? a.tv_sec > b.tv_sec : a.tv_nsec > b.tv_nsec; }
/// `<stem>-xxxx.` or `<stem>-xxxx_`: where the mark stands; NULL: another's file.
static const char *mark_in(const char *name, const char *stem) {
    const size_t n = strlen(stem);
    if (strncmp(name, stem, n) || name[n] != '-') return NULL;
    for (size_t i = 1; i < MARK; i++) if (!name[n + i] || !strchr("abcdefghijkmnpqrstuvwxyz23456789", name[n + i])) return NULL;
    return name[n + MARK] == '.' || name[n + MARK] == '_' ? name + n : NULL;
}
void folder_few(Mem *m, const char *root, const char *dir, const char *stem) {
    const char *path, *why, *mark;
    CallsOf all = {0};
    Parts files = {0};
    DIR *d;
    if (!folder_inside(m, root, dir, &path, &why) || !(d = opendir(path))) return;
    for (struct dirent *e; (e = readdir(d));) {
        struct stat s;
        size_t i = 0;
        const char *file = ask_say(m, "%s/%s", path, e->d_name);
        if (!(mark = mark_in(e->d_name, stem)) || stat(file, &s) || !S_ISREG(s.st_mode)) continue;
        const struct timespec at = file_used(file, &s);
        PUSH(m, files, file);
        while (i < all.n && memcmp(all.p[i].mark, mark, MARK)) i++;
        if (i == all.n) { CallOf c = {.last = at}; copy(c.mark, mark, MARK); PUSH(m, all, c); }
        else if (later(at, all.p[i].last)) all.p[i].last = at;
    }
    closedir(d);
    for (; all.n > CALLS; all.n--) {
        size_t old = 0;
        for (size_t i = 1; i < all.n; i++) if (later(all.p[old].last, all.p[i].last)) old = i;
        for (size_t i = 0; i < files.n; i++) if (!memcmp(mark_in(strrchr(files.p[i], '/') + 1, stem), all.p[old].mark, MARK)) unlink(files.p[i]);
        all.p[old] = all.p[all.n - 1];
    }
}
bool folder_figure(const char *path) { return probe_file(path); }
const char *folder_beside(Mem *m, const char *out, const char *what) {
    size_t n = strlen(out);
    if (n >= 4 && !strcmp(out + n - 4, ".png")) n -= 4;
    return ask_say(m, "%.*s%s", (int)n, out, what);
}
