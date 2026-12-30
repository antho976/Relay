// See folder.h.
#include "probe/pack.h"
#include "view/folder.h"
#include "ask/look.h"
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
    if (e) { *why = ask_say(m, "%s: %s", rel, error(m, e)); return false; }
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
bool folder_figure(const char *path) { size_t n = strlen(path); return probe_gltf(path) || (n >= 4 && (!strcasecmp(path + n - 4, ".glb") || !strcasecmp(path + n - 4, ".fbx"))); }
const char *folder_beside(Mem *m, const char *out, const char *what) {
    size_t n = strlen(out);
    if (n >= 4 && !strcmp(out + n - 4, ".png")) n -= 4;
    return ask_say(m, "%.*s%s", (int)n, out, what);
}
