// src/daemon.rs, the side that serves; and what is kept on the disk held within its size (src/cache.rs, `trim_disk`).
#define _GNU_SOURCE
#include "service/daemon.h"
#include "service/in.h"
#include "paint/shelf.h"
#include <dirent.h>
#include <errno.h>
#include <malloc.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

/// The longest request, a line: the Rust has no end to it, and here it would be the end of the program.
#define MOST_ASKED ((size_t)256 << 20)
const char *const serve_worker[] = {"/proc/self/exe", "worker", NULL};

static const char *join(Mem *m, const char *a, const char *b) { size_t n = strlen(a); return tree_fmt(m, "%s%s%s", a, !n || a[n - 1] == '/' ? "" : "/", b); }
const char *serve_shelf(Mem *m) {
    const char *d = getenv("XDG_CACHE_HOME"), *h = getenv("HOME");
    if (!d && !h) return NULL;
    return join(m, d ? d : join(m, h, ".cache"), "relay-art");
}
/// The same folder by its one true name.
static const char *true_name(Mem *m, const char *p) {
    size_t n = strlen(p);
    while (n && p[n - 1] != '/') n--;
    char *r = realpath(n ? tree_word_of(m, (Text){p, n}) : ".", NULL);
    if (!r) return p;
    const char *o = join(m, r, "relay-art");
    free(r);
    return o;
}
const char *serve_socket(Mem *m) {
    const char *own = "", *s = getenv("RELAY_ART_SOCKET"), *run = getenv("XDG_RUNTIME_DIR"), *home = getenv("HOME"), *tmp = getenv("TMPDIR"), *user = getenv("USER"), *d = serve_shelf(m);
    if (s) return tree_word_of(m, tree_t(s));
    // Whoever keeps what is made in another folder than the usual one has a daemon of its own.
    if (d) d = true_name(m, d);
    if (d && (!home || strcmp(d, true_name(m, join(m, home, ".cache/relay-art"))))) { ShelfKey k = shelf_key(d, strlen(d)); own = tree_fmt(m, "-%02x%02x%02x%02x", k.b[0], k.b[1], k.b[2], k.b[3]); }
    return run ? join(m, run, tree_fmt(m, "relay-art%s.sock", own)) : join(m, tmp ? tmp : "/tmp", tree_fmt(m, "relay-art-%s%s.sock", user ? user : "user", own));
}

// ---- the folder on the disk
typedef struct { struct timespec at; uint64_t n; const char *path; bool top; } Lying;
LIST(Lying, Lyings);
static void walk(Mem *m, const char *dir, bool top, int deep, Lyings *out) {
    DIR *d = deep < 64 ? opendir(dir) : NULL;
    for (struct dirent *e; d && (e = readdir(d));) {
        // A file being written goes in under a name with a dot first: left alone.
        if (e->d_name[0] == '.') continue;
        const char *p = join(m, dir, e->d_name);
        struct stat s;
        if (lstat(p, &s)) continue;
        if (S_ISDIR(s.st_mode)) walk(m, p, false, deep + 1, out);
        else if (S_ISREG(s.st_mode)) PUSH(m, *out, (Lying){s.st_mtim, (uint64_t)s.st_size, p, top});
    }
    if (d) closedir(d);
}
static bool old_glb(const Lying *l) {
    const char *n = strrchr(l->path, '/');
    n = n ? n + 1 : l->path;
    return l->top && strspn(n, "0123456789abcdefABCDEF") == 64 && !strcmp(n + 64, ".glb");
}
static int by_age(const void *a, const void *b) {
    const Lying *x = a, *y = b;
    if (x->at.tv_sec != y->at.tv_sec) return x->at.tv_sec < y->at.tv_sec ? -1 : 1;
    if (x->at.tv_nsec != y->at.tv_nsec) return x->at.tv_nsec < y->at.tv_nsec ? -1 : 1;
    if (x->n != y->n) return x->n < y->n ? -1 : 1;
    return strcmp(x->path, y->path);
}
void serve_trim(const char *dir, uint64_t cap, size_t *gone, uint64_t *freed) {
    Mem m;
    Lyings all = {0};
    uint64_t held = 0;
    *gone = 0;
    *freed = 0;
    mem_open(&m);
    walk(&m, dir, true, 0, &all);
    size_t kept = 0;
    for (size_t i = 0; i < all.n; i++) {
        Lying *l = &AT(all, i);
        if (old_glb(l) && !unlink(l->path)) { ++*gone; *freed += l->n; } else { held += l->n; AT(all, kept++) = *l; }
    }
    all.n = kept;
    if (all.n) qsort(all.p, all.n, sizeof *all.p, by_age);
    for (size_t i = 0; i < all.n && held > cap; i++) {
        const Lying *l = &AT(all, i);
        if (!unlink(l->path)) { held -= l->n; ++*gone; *freed += l->n; }
    }
    mem_close(&m);
}
uint64_t serve_cap(void) {
    const char *s = getenv("RELAY_ART_DISK_MB");
    uint64_t n = 0;
    Text t = tree_trim(tree_t(s ? s : ""));
    size_t i = t.n > 1 && t.p[0] == '+';
    bool good = i < t.n;
    for (; i < t.n && good; i++) good = t.p[i] >= '0' && t.p[i] <= '9' && !__builtin_mul_overflow(n, 10, &n) && !__builtin_add_overflow(n, (uint64_t)(t.p[i] - '0'), &n);
    return (good ? n : 4096) << 20;
}

// ---- serving
typedef struct Server Server;
typedef struct Line Line;
struct Line { Server *of; int fd; Line *next; };
struct Server {
    Service *s;
    Mem m;                                  // the lines; what else it needs is there from its beginning
    pthread_mutex_t lock;
    Line *free;
    const char *socket, *keeps, *program;
    struct stat was;                        // the program's file when this began
    bool known;
    double idle, started;
    uint64_t last;                          // the second of the last call
    unsigned busy;
    pthread_attr_t apart;
};
static uint64_t second(const Server *v) { double s = service_clock() - v->started; return s > 0. ? (uint64_t)s : 0; }
/// Whether all of it went.
static bool say(int fd, const Tree *t) {
    Mem m;
    mem_open(&m);
    Text x = tree_text(&m, t, false);
    Bytes b = {0};
    SIZED(&m, b, x.n + 1);
    copy(b.p, x.p, x.n);
    b.p[x.n] = '\n';
    size_t at = 0;
    while (at < b.n) {
        ssize_t k = send(fd, b.p + at, b.n - at, MSG_NOSIGNAL);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) break;
        at += (size_t)k;
    }
    bool all = at == b.n;
    mem_close(&m);
    return all;
}
static void farewell(void *of, int fd, const Tree *t) {
    (void)of;
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &(struct timeval){.tv_usec = 100000}, sizeof(struct timeval));
    say(fd, t);
}
/// Ends the program, whatever its other threads are in the middle of.
static _Noreturn void quit(Server *v) { service_over(v->s, farewell, v); _exit(0); }

static const char *text_of(Mem *m, const Tree *t, const char *key) { Text x; return tree_word(tree_get(t, key), &x) ? tree_word_of(m, x) : NULL; }
static Tree *stop(Server *v, Mem *m, const Tree *req, int fd) {
    bool force = tree_yes(tree_get(req, "force"));
    const char *root = text_of(m, req, "root");
    Tree *others = force ? tree_list(m) : service_others(v->s, m, root ? root : "");
    if (others->n) {
        // It is not that folder's alone: its own calls end, and the daemon once the others have what they wait for.
        Tree *own = service_end_of(v->s, m, root ? root : "", tree_fmt(m, "`relay-art stop` was called in its folder, %s", root ? root : ""));
        service_leave_soon(v->s);
        const char *whose = "";
        for (size_t i = 0; i < others->n; i++) {
            const Tree *o = tree_at(others, i);
            const char *f = text_of(m, o, "folder");
            whose = tree_fmt(m, "%s%s%s for %s (%.*s s)", whose, i ? "; " : "", text_of(m, o, "call"), f && *f ? f : "a folder it does not name", TREE_T(tree_get(o, "seconds")->text));
        }
        Tree *a = service_fail(m, "not stopped: the daemon is at work for somebody else: %s. It ends by itself once that is done; %s `stop force=true` ends those too", whose, own->n ? "what was being made for this folder is ended." : "nothing of this folder was being made.");
        tree_set(m, a, "stopping", tree_bool(m, false));
        tree_set(m, a, "when_done", tree_bool(m, true));
        tree_set(m, a, "others", others);
        tree_set(m, a, "left", own);
        return a;
    }
    service_because(v->s, tree_fmt(m, "`relay-art stop%s` was called in %s", force ? " force=true" : "", root ? root : "a folder it did not name"));
    // Nobody finds it any more, and then it ends, whatever is still being made.
    unlink(v->socket);
    Tree *a = tree_object(m);
    tree_set(m, a, "ok", tree_bool(m, true));
    tree_set(m, a, "stopping", tree_bool(m, true));
    tree_set(m, a, "left", service_calls(v->s, m));
    tree_set(m, a, "card", tree_words(m, tree_t("not in use")));
    tree_set(m, a, "id", tree_copy(m, tree_get(req, "id")));
    say(fd, a);
    quit(v);
}
/// One request, a line without its end. False: nobody hears the answer.
static bool answer(Server *v, Text line, int fd) {
    Mem m;
    mem_open(&m);
    JsonWrong w;
    Tree *req = tree_read(&m, line, &w), *a;
    if (!req) a = service_fail(&m, "not JSON: %s at line %zu column %zu", w.why, w.line, w.column);
    else if (tree_is(tree_get(req, "op"), "shutdown")) a = stop(v, &m, req, fd);
    else {
        const char *cache = text_of(&m, req, "cache");
        if (cache && v->keeps && strcmp(cache, v->keeps) && service_is_work(req))
            a = service_fail(&m, "this daemon keeps what it makes in %s, and this call wants it in %s: two caches do not mix. Unset RELAY_ART_SOCKET, and each cache folder has a daemon of its own; or give each a socket of its own", v->keeps, cache);
        else {
            if (req->kind == JSON_OBJECT) tree_drop(req, "cache");
            a = service_handle(v->s, &m, req, fd);
        }
    }
    bool heard = say(fd, a);
    mem_close(&m);
    return heard;
}
static void *line_of(void *of) {
    Line *l = of;
    Server *v = l->of;
    Mem m;
    Bytes in = {0};
    size_t looked = 0;
    bool open = true;
    mem_open(&m);
    while (open) {
        enum { MORE = 1 << 16 };
        ssize_t k = recv(l->fd, bytes_more(&m, &in, MORE), MORE, 0);
        int e = errno;
        in.n -= MORE - (size_t)(k > 0 ? k : 0);
        if (k < 0 && e == EINTR) continue;
        if (k <= 0) open = false;
        size_t from = 0;
        while (from < in.n) {
            const uint8_t *end = memchr(in.p + looked, '\n', in.n - looked);
            if (!end && open) break;
            size_t to = end ? (size_t)(end - in.p) : in.n;      // the last line may have no end
            looked = end ? to + 1 : to;
            Text t = {(const char *)in.p + from, to - from};
            from = looked;
            if (end && t.n && t.p[t.n - 1] == '\r') t.n--;
            if (utf8_good((const uint8_t *)t.p, t.n) != t.n) { open = false; break; }
            if (!tree_trim(t).n) continue;
            pthread_mutex_lock(&v->lock);
            v->busy++;
            pthread_mutex_unlock(&v->lock);
            bool heard = answer(v, t, l->fd);
            pthread_mutex_lock(&v->lock);
            v->busy--;
            v->last = second(v);
            pthread_mutex_unlock(&v->lock);
            if (!heard) { open = false; break; }
        }
        if (!open) break;
        // What is asked for next goes to the front.
        if (from) { memmove(in.p, in.p + from, in.n - from); in.n -= from; }
        looked = in.n;
        if (in.n > MOST_ASKED) {
            say(l->fd, service_fail(&m, "a request is one line of at most %zu MB", MOST_ASKED >> 20));
            break;
        }
    }
    mem_close(&m);
    // Its last call is over: nobody looks at this line any more, and its number may be another's.
    close(l->fd);
    pthread_mutex_lock(&v->lock);
    l->next = v->free;
    v->free = l;
    pthread_mutex_unlock(&v->lock);
    return NULL;
}
static void wait_for(double s) { struct timespec t = {.tv_sec = (time_t)s, .tv_nsec = (long)((s - floor(s)) * 1e9)}; nanosleep(&t, NULL); }
/// Whether the program's file is still the one this was started from.
static bool replaced(const Server *v) {
    struct stat s;
    if (!v->known) return false;
    return stat(v->program, &s) || s.st_ino != v->was.st_ino || s.st_size != v->was.st_size || s.st_mtim.tv_sec != v->was.st_mtim.tv_sec || s.st_mtim.tv_nsec != v->was.st_mtim.tv_nsec;
}
static void *watch(void *of) {
    Server *v = of;
    const double whole_ = v->idle < 2. ? v->idle : 2., step = whole_ < 0.5 ? whole_ : 0.5;
    double looked = service_clock();
    uint64_t given = 0, late = 0;
    for (;;) {
        wait_for(step > 0.001 ? step : 0.001);
        service_watch(v->s);
        if (service_clock() - looked < whole_) continue;
        looked = service_clock();
        if (replaced(v)) service_stale(v->s, true);
        pthread_mutex_lock(&v->lock);
        uint64_t at = v->last, now = second(v), quiet = now > at ? now - at : 0;
        bool none = !v->busy;
        pthread_mutex_unlock(&v->lock);
        // Done for now: what the last calls used goes back to the machine, once, and once more a while after.
        if (none && ((quiet >= 3 && at != given) || (quiet >= 100 && at != late))) {
#ifdef __GLIBC__
            malloc_trim(0);
#endif
            given = at;
            if (quiet >= 100) late = at;
        }
        // Or it works for nobody, and does not come to where it would see that.
        if ((none && ((double)quiet >= v->idle || service_is_stale(v->s) || service_leaving(v->s))) || service_stuck(v->s)) { unlink(v->socket); quit(v); }
    }
}
static void *told_to_end(void *of) {
    Server *v = of;
    sigset_t set;
    int which = 0;
    sigemptyset(&set);
    sigaddset(&set, SIGTERM);
    while (sigwait(&set, &which)) { }
    service_because(v->s, "the machine told the daemon to end (SIGTERM: a kill, a time limit, or the end of the session it runs in)");
    unlink(v->socket);
    quit(v);
}
static void *trims(void *of) {
    Server *v = of;
    for (;;) { size_t gone; uint64_t freed; serve_trim(v->keeps, serve_cap(), &gone, &freed); wait_for(600.); }
    return NULL;
}
const char *serve_start(Mem *m, const ServeSet *set) {
    struct sockaddr_un at = {.sun_family = AF_UNIX};
    const char *cut = strrchr(set->socket, '/'), *why;
    if (!access(set->socket, F_OK)) {
        if (client_any(set->socket)) return tree_fmt(m, "relay-art is already serving at %s", set->socket);
        if (unlink(set->socket)) return service_os(m, errno);
    }
    if (cut && cut > set->socket && (why = service_folder(m, tree_word_of(m, (Text){set->socket, (size_t)(cut - set->socket)})))) return why;
    if (strlen(set->socket) >= sizeof at.sun_path) return "path must be shorter than SUN_LEN";
    copy(at.sun_path, set->socket, strlen(set->socket));
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) return service_os(m, errno);
    // Nobody else's from its first moment on.
    mode_t mask = umask(0177);
    int bad = bind(fd, (struct sockaddr *)&at, sizeof at), e = errno;
    umask(mask);
    if (bad || chmod(set->socket, 0600) || listen(fd, 128)) { if (!bad) e = errno; close(fd); if (!bad) unlink(set->socket); return service_os(m, e); }
    size_t cap = 0;
    Server *v = mem_grow(m, NULL, &cap, 1, sizeof *v);
    *v = (Server){.socket = set->socket, .keeps = set->shelf, .idle = set->idle, .started = service_clock()};
    mem_open(&v->m);
    char exe[4096];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe);
    Text p = {exe, n > 0 ? (size_t)n : 0};
    while (tree_ends(p, " (deleted)")) p.n -= 10;
    v->program = tree_word_of(m, p);
    v->known = p.n && !stat(v->program, &v->was);
    if (pthread_mutex_init(&v->lock, NULL) || pthread_attr_init(&v->apart) || pthread_attr_setdetachstate(&v->apart, PTHREAD_CREATE_DETACHED)) give_up("no thread to be had");
    // That word is for the one thread that waits for it: heeded before there are others.
    sigset_t term;
    sigemptyset(&term);
    sigaddset(&term, SIGTERM);
    pthread_sigmask(SIG_BLOCK, &term, NULL);
    v->s = service_open(&(ServiceSet){.shelf = set->shelf, .worker = set->worker, .keep = set->keep});
    pthread_t t;
    if (pthread_create(&t, &v->apart, told_to_end, v) || pthread_create(&t, &v->apart, watch, v) || (v->keeps && pthread_create(&t, &v->apart, trims, v))) give_up("no thread to be had");
    for (;;) {
        int to = accept4(fd, NULL, NULL, SOCK_CLOEXEC);
        if (to < 0) { if (errno != EINTR && errno != ECONNABORTED) wait_for(0.01); continue; }
        pthread_mutex_lock(&v->lock);
        v->last = second(v);
        Line *l = v->free;
        if (l) v->free = l->next;
        pthread_mutex_unlock(&v->lock);
        if (!l) { cap = 0; l = mem_grow(&v->m, NULL, &cap, 1, sizeof *l); }
        *l = (Line){.of = v, .fd = to};
        if (pthread_create(&t, &v->apart, line_of, l)) {
            close(to);
            pthread_mutex_lock(&v->lock);
            l->next = v->free;
            v->free = l;
            pthread_mutex_unlock(&v->lock);
        }
    }
}
