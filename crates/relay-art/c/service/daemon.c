// src/daemon.rs, the side that serves; and what is kept on the disk held within its size (src/cache.rs, `trim_disk`).
#define _GNU_SOURCE
#include "service/daemon.h"
#include "service/in.h"
#include "paint/shelf.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <malloc.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/file.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/time.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

static const char *join(Mem *m, const char *a, const char *b) { size_t n = strlen(a); return jot_fmt(m, "%s%s%s", a, !n || a[n - 1] == '/' ? "" : "/", b); }
const char *serve_shelf(Mem *m) {
    const char *d = getenv("XDG_CACHE_HOME"), *h = getenv("HOME");
    if (!d && !h) return NULL;
    return join(m, d ? d : join(m, h, ".cache"), "relay-art");
}
/// The same folder by its one true name.
static const char *true_name(Mem *m, const char *p) {
    size_t n = strlen(p);
    while (n && p[n - 1] != '/') n--;
    char *r = realpath(n ? jot_word_of(m, (Text){p, n}) : ".", NULL);
    if (!r) return p;
    const char *o = join(m, r, "relay-art");
    free(r);
    return o;
}
const char *serve_socket(Mem *m) {
    const char *own = "", *s = getenv("RELAY_ART_SOCKET"), *run = getenv("XDG_RUNTIME_DIR"), *home = getenv("HOME"), *tmp = getenv("TMPDIR"), *user = getenv("USER"), *d = serve_shelf(m);
    const char *checks = getenv("RELAY_ART_CHECKED");
    if (s) return jot_word_of(m, jot_t(s));
    // Whoever keeps what is made in another folder than the usual one has a daemon of its own.
    if (d) d = true_name(m, d);
    if (d && (!home || strcmp(d, true_name(m, join(m, home, ".cache/relay-art"))))) { ShelfKey k = shelf_key(d, strlen(d)); own = jot_fmt(m, "-%02x%02x%02x%02x", k.b[0], k.b[1], k.b[2], k.b[3]); }
    // Nor does one that has its asks answered by the program with the checkers (guard.h) serve anybody else.
    if (checks && *checks && strcmp(checks, "0")) own = jot_fmt(m, "%s-checked", own);
    return run ? join(m, run, jot_fmt(m, "relay-art%s.sock", own)) : join(m, tmp ? tmp : "/tmp", jot_fmt(m, "relay-art-%s%s.sock", user ? user : "user", own));
}

// ---- the folder on the disk
typedef struct { struct timespec at; uint64_t n; const char *path; bool top; } Lying;
LIST(Lying, Lyings);
static void walk(Mem *m, const char *dir, bool top, int deep, Lyings *out) {
    DIR *d = deep < 64 ? opendir(dir) : NULL;
    for (struct dirent *e; d && (e = readdir(d));) {
        // A file being written goes in under a name with a dot first: left alone.
        if (e->d_name[0] == '.' || (top && !strncmp(e->d_name, "short", 5))) continue;       // nor what shelf_went notes
        const char *p = join(m, dir, e->d_name);
        struct stat s;
        if (lstat(p, &s)) continue;
        if (S_ISDIR(s.st_mode)) walk(m, p, false, deep + 1, out);
        else if (S_ISREG(s.st_mode)) PUSH(m, *out, (Lying){file_used(p, &s), (uint64_t)s.st_size, p, top});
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
        if (!unlink(l->path)) { held -= l->n; ++*gone; *freed += l->n; shelf_went(dir, l->path, l->at.tv_sec); }
    }
    mem_close(&m);
}
/// Unsaid, a quarter of what the disk has left, from 4 GB to 32: a maker's hours fill four, and what is thrown away is made again.
static uint64_t cap_unsaid(const char *dir) {
    const uint64_t low = (uint64_t)4096 << 20, high = (uint64_t)32768 << 20;
    struct statvfs d;
    char at[4096];
    if (!dir || strlen(dir) >= sizeof at) return low;
    memcpy(at, dir, strlen(dir) + 1);
    // Before anything was kept there is no such folder: the disk is that of the one it will lie in. Whoever asked then held it to 4 GB for as long as he lived.
    while (statvfs(at, &d)) { char *cut = strrchr(at, '/'); if (!cut || cut == at) return low; *cut = 0; }
    const uint64_t left = (uint64_t)d.f_bavail * (uint64_t)d.f_frsize / 4;
    return (left < low ? low : left > high ? high : left) >> 20 << 20;
}
uint64_t serve_cap(const char *dir) {
    const char *s = getenv("RELAY_ART_DISK_MB");
    uint64_t n = 0;
    Text t = jot_trim(jot_t(s ? s : ""));
    size_t i = t.n > 1 && t.p[0] == '+';
    bool good = i < t.n;
    for (; i < t.n && good; i++) good = t.p[i] >= '0' && t.p[i] <= '9' && !__builtin_mul_overflow(n, 10, &n) && !__builtin_add_overflow(n, (uint64_t)(t.p[i] - '0'), &n);
    return good ? n << 20 : cap_unsaid(dir);
}

// ---- serving
/// So many calls are at work at once at the most: each is a process, on all the threads there are.
enum { AT_ONCE = 12 };
typedef struct Server Server;
typedef struct Line Line;
struct Line { Server *of; int fd; Line *next, *each; };     // fd -1: nobody's; each: the next of all there ever were
struct Server {
    Guard *g;
    Service *s;                             // the calls it is at
    Mem m;                                  // the lines; what else it needs is there from its beginning
    pthread_mutex_t lock;
    Line *free, *lines;
    const char *socket, *keeps, *program;
    struct stat was, next;                  // the program's file when this began, and at the last look
    bool known, left;                       // left: nobody new comes in any more
    double idle, started;
    uint64_t last;                          // the second of the last call
    unsigned busy;
    int only;                               // locked while the socket is its own; -1: it is no more
    pthread_attr_t apart;
};
static uint64_t second(const Server *v) { double s = service_clock() - v->started; return s > 0. ? (uint64_t)s : 0; }
/// Whether all of it went.
static bool say(int fd, const Tree *t) {
    Mem m;
    mem_open(&m);
    Text x = jot_text(&m, t, false);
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
static void farewell(void *of, int fd, Text id, const Tree *t) {
    (void)of;
    Mem m;
    mem_open(&m);
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &(struct timeval){.tv_usec = 100000}, sizeof(struct timeval));
    guard_say(fd, &(GuardSaid){.fd = -1, .text = guard_text(&m, t, id)});
    mem_close(&m);
}
/// Nobody finds it any more. The socket goes once and before the lock does: from then on another may serve at the same place, and that one's is left alone.
static void unfound(Server *v) {
    pthread_mutex_lock(&v->lock);
    if (v->only >= 0) { unlink(v->socket); close(v->only); }
    v->only = -1;
    pthread_mutex_unlock(&v->lock);
}
/// Whoever comes from now on finds the next daemon: what is asked here already is answered, and nobody who asks on and on keeps this one for ever. To a line on
/// which nothing more can be asked its other end says so at once, and that is asked again on a new one (client_call's callers).
static void leaves(Server *v) {
    unfound(v);
    pthread_mutex_lock(&v->lock);
    v->left = true;
    for (Line *l = v->lines; l; l = l->each) if (l->fd >= 0) shutdown(l->fd, SHUT_RD);
    pthread_mutex_unlock(&v->lock);
}
/// What programs that have ended left half written there.
static void halves(const char *dir) {
    if (!dir) return;
    Mem m;
    mem_open(&m);
    service_swept(&m, dir, 2, 0);
    mem_close(&m);
}
/// Ends the program, whatever its other threads are in the middle of.
static _Noreturn void quit(Server *v) { service_over(v->s, farewell, v); guard_end(v->g); halves(v->keeps); _exit(0); }

static const char *text_of(Mem *m, const Tree *t, const char *key) { Text x; return jot_word(jot_get(t, key), &x) ? jot_word_of(m, x) : NULL; }
static Tree *stop(Server *v, Mem *m, const GuardSaid *asked, int fd) {
    const bool force = asked->force;
    const char *root = asked->root;
    Tree *others = force ? jot_list(m) : service_others(v->s, m, root);
    if (others->n) {
        // It is not that folder's alone: its own calls end, and the daemon once the others have what they wait for.
        Tree *own = service_end_of(v->s, m, root, jot_fmt(m, "`relay-art stop` was called in its folder, %s", root));
        service_leave_soon(v->s);
        leaves(v);
        const char *whose = "";
        for (size_t i = 0; i < others->n; i++) {
            const Tree *o = jot_at(others, i);
            const char *f = text_of(m, o, "folder");
            whose = jot_fmt(m, "%s%s%s for %s (%.*s s)", whose, i ? "; " : "", text_of(m, o, "call"), f && *f ? f : "a folder it does not name", TREE_T(jot_get(o, "seconds")->text));
        }
        Tree *a = service_fail(m, "not stopped: the daemon is at work for somebody else: %s. It ends by itself once that is done; %s `stop force=true` ends those too", whose, own->n ? "what was being made for this folder is ended." : "nothing of this folder was being made.");
        jot_set(m, a, "stopping", jot_bool(m, false));
        jot_set(m, a, "when_done", jot_bool(m, true));
        jot_set(m, a, "others", others);
        jot_set(m, a, "left", own);
        return a;
    }
    service_because(v->s, jot_fmt(m, "`relay-art stop%s` was called in %s", force ? " force=true" : "", *root ? root : "a folder it did not name"));
    // And then it ends, whatever is still being made. Who asks after this is told by its own end of the line, and asks the next one: nothing more is taken and left unanswered.
    leaves(v);
    Tree *a = jot_object(m);
    jot_set(m, a, "ok", jot_bool(m, true));
    jot_set(m, a, "stopping", jot_bool(m, true));
    jot_set(m, a, "left", service_calls(v->s, m));
    jot_set(m, a, "card", jot_words(m, jot_t(service_rest(v->s))));
    guard_say(fd, &(GuardSaid){.fd = -1, .text = guard_text(m, a, asked->id)});
    quit(v);
}
/// One request, a file in memory that nobody here looks into. False: nobody hears the answer, or it was no text.
static bool answer(Server *v, int line, bool whole, int fd) {
    Mem m;
    GuardSaid said;
    mem_open(&m);
    guard_ask(v->g, &m, line, whole, fd, &said);
    // One that goes on is said under its own id as all else is: whoever asked several at once on this line could not tell whose it was.
    if (said.stop) { said.text = guard_text(&m, stop(v, &m, &said, fd), said.id); said.fd = -1; }
    const bool heard = !said.close && guard_say(fd, &said);
    if (said.fd >= 0) close(said.fd);
    mem_close(&m);
    return heard;
}
static void *line_of(void *of) {
    Line *l = of;
    Server *v = l->of;
    Mem m;
    mem_open(&m);
    GuardLines *in = NEW(&m, GuardLines, {.fd = l->fd});
    int line, more;
    bool whole, open = true;
    while (open && (more = guard_line(in, &line, &whole))) {
        if (more < 0) { say(l->fd, service_fail(&m, "a request is one line of at most %zu MB", GUARD_LONGEST >> 20)); break; }
        pthread_mutex_lock(&v->lock);
        v->busy++;
        pthread_mutex_unlock(&v->lock);
        open = answer(v, line, whole, l->fd);
        close(line);
        pthread_mutex_lock(&v->lock);
        v->busy--;
        v->last = second(v);
        pthread_mutex_unlock(&v->lock);
    }
    mem_close(&m);
    // Its last call is over: nobody looks at this line any more, and its number may be another's.
    pthread_mutex_lock(&v->lock);
    close(l->fd);
    l->fd = -1;
    l->next = v->free;
    v->free = l;
    pthread_mutex_unlock(&v->lock);
    return NULL;
}
static void wait_for(double s) { struct timespec t = {.tv_sec = (time_t)s, .tv_nsec = (long)((s - floor(s)) * 1e9)}; nanosleep(&t, NULL); }
static bool same_file(const struct stat *a, const struct stat *b) { return a->st_ino == b->st_ino && a->st_size == b->st_size && a->st_mtim.tv_sec == b->st_mtim.tv_sec && a->st_mtim.tv_nsec == b->st_mtim.tv_nsec; }
/// Whether the program's file is no more the one this was started from. `there`: another is in its place, whole: the same at two looks.
static bool replaced(Server *v, bool *there) {
    struct stat s;
    *there = false;
    if (!v->known) return false;
    if (stat(v->program, &s)) { v->next = v->was; return true; }
    if (same_file(&s, &v->was)) return false;
    *there = same_file(&s, &v->next) && s.st_mode & S_IXUSR;
    v->next = s;
    return true;
}
static void *watch(void *of) {
    Server *v = of;
    const double whole_ = v->idle < 2. ? v->idle : 2., step = whole_ < 0.5 ? whole_ : 0.5;
    double looked = service_clock();
    uint64_t given = 0, late = 0;
    for (bool soon = false;;) {
        wait_for(soon ? 0.002 : step > 0.001 ? step : 0.001);
        guard_tend(v->g);
        if (!soon && service_clock() - looked < whole_) continue;
        looked = service_clock();
        bool there;
        if (replaced(v, &there)) service_stale(v->s, true);
        pthread_mutex_lock(&v->lock);
        uint64_t at = v->last, now = second(v), quiet = now > at ? now - at : 0;
        bool none = !v->busy, left = v->left, open = false;
        for (const Line *l = v->lines; l; l = l->each) open |= l->fd >= 0;
        pthread_mutex_unlock(&v->lock);
        if (there && !left) leaves(v);
        // Done for now: what the last calls used goes back to the machine, once, and once more a while after.
        if (none && ((quiet >= 3 && at != given) || (quiet >= 100 && at != late))) {
#ifdef __GLIBC__
            malloc_trim(0);
            mem_rest();
#endif
            given = at;
            if (quiet >= 100) late = at;
        }
        // An ask that was sent before the door was shut may lie there unread: each line reads what it has and closes, and then it is over.
        soon = none && ((double)quiet >= v->idle || service_is_stale(v->s) || service_leaving(v->s));
        if (soon && left && !open) quit(v);
        if (soon && !left) leaves(v);
    }
}
static void *told_to_end(void *of) {
    Server *v = of;
    sigset_t set;
    int which = 0;
    const MakeKilled was = make_killed();
    sigemptyset(&set);
    sigaddset(&set, SIGTERM);
    while (sigwait(&set, &which)) { }
    Mem m;
    mem_open(&m);
    const MakeKilled now = make_killed();
    const size_t held = service_largest(v->s);
    service_because(v->s, now.own <= was.own ? jot_fmt(&m, "the machine told the daemon to end (SIGTERM). %s", make_ended_by(&m, was, now))
        : jot_fmt(&m, SERVICE_WANT ": what relay-art was started from and all it started%s, and that was full%s", now.most ? jot_fmt(&m, " may have %.3g GB together", (double)now.most / 0x1p30) : " have a limit together",
            held > (size_t)1 << 28 ? jot_fmt(&m, "; the largest call here held %.2g GB of it", (double)held / 0x1p30) : ""));
    mem_close(&m);
    unfound(v);
    quit(v);
}
static void *trims(void *of) {
    Server *v = of;
    // Of a daemon too that was killed before it could.
    halves(v->keeps);
    for (;;) { size_t gone; uint64_t freed; serve_trim(v->keeps, serve_cap(v->keeps), &gone, &freed); wait_for(600.); }
    return NULL;
}
const char *serve_start(Mem *m, const ServeSet *set) {
    struct sockaddr_un at = {.sun_family = AF_UNIX};
    const char *cut = strrchr(set->socket, '/'), *why;
    if (cut && cut > set->socket && (why = service_folder(m, jot_word_of(m, (Text){set->socket, (size_t)(cut - set->socket)})))) return why;
    if (strlen(set->socket) >= sizeof at.sun_path) return "path must be shorter than SUN_LEN";
    // Two that are started at once both find nobody there, and the second took the first one's socket away under it. A lock tells, and goes with whoever has it.
    const int only = open(jot_fmt(m, "%s.lock", set->socket), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (only < 0) return service_os(m, errno);
    if (flock(only, LOCK_EX | LOCK_NB) && errno == EWOULDBLOCK) { close(only); return jot_fmt(m, "relay-art is already serving at %s", set->socket); }
    if (!access(set->socket, F_OK)) {
        if (client_any(set->socket)) { close(only); return jot_fmt(m, "relay-art is already serving at %s", set->socket); }
        if (unlink(set->socket)) { const int e = errno; close(only); return service_os(m, e); }
    }
    copy(at.sun_path, set->socket, strlen(set->socket));
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) { const int e = errno; close(only); return service_os(m, e); }
    // Nobody else's from its first moment on.
    mode_t mask = umask(0177);
    int bad = bind(fd, (struct sockaddr *)&at, sizeof at), e = errno;
    umask(mask);
    if (bad || chmod(set->socket, 0600) || listen(fd, 128)) { if (!bad) e = errno; close(fd); if (!bad) unlink(set->socket); close(only); return service_os(m, e); }
    // A line, and what each process has, takes some files.
    struct rlimit files;
    if (!getrlimit(RLIMIT_NOFILE, &files) && files.rlim_cur < files.rlim_max) { files.rlim_cur = files.rlim_max; setrlimit(RLIMIT_NOFILE, &files); }
    size_t cap = 0;
    Server *v = mem_grow(m, NULL, &cap, 1, sizeof *v);
    *v = (Server){.socket = set->socket, .keeps = set->shelf, .idle = set->idle, .started = service_clock(), .only = only};
    mem_open(&v->m);
    char exe[4096];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe);
    Text p = {exe, n > 0 ? (size_t)n : 0};
    while (jot_ends(p, " (deleted)")) p.n -= 10;
    v->program = jot_word_of(m, p);
    v->known = p.n && !stat(v->program, &v->was);
    v->next = v->was;
    if (pthread_mutex_init(&v->lock, NULL) || pthread_attr_init(&v->apart) || pthread_attr_setdetachstate(&v->apart, PTHREAD_CREATE_DETACHED)) give_up("no thread to be had");
    // That word is for the one thread that waits for it: heeded before there are others.
    sigset_t term;
    sigemptyset(&term);
    sigaddset(&term, SIGTERM);
    pthread_sigmask(SIG_BLOCK, &term, NULL);
    v->g = guard_open(&(GuardSet){.program = set->program, .shelf = set->shelf, .keep = set->keep, .left = set->left, .most = AT_ONCE});
    v->s = guard_calls(v->g);
    pthread_t t;
    if (pthread_create(&t, &v->apart, told_to_end, v) || pthread_create(&t, &v->apart, watch, v) || (v->keeps && pthread_create(&t, &v->apart, trims, v))) give_up("no thread to be had");
    for (;;) {
        int to = accept4(fd, NULL, NULL, SOCK_CLOEXEC);
        if (to < 0) { if (errno != EINTR && errno != ECONNABORTED) wait_for(0.01); continue; }
        pthread_mutex_lock(&v->lock);
        v->last = second(v);
        Line *l = v->free;
        if (l) v->free = l->next; else { cap = 0; l = mem_grow(&v->m, NULL, &cap, 1, sizeof *l); *l = (Line){.each = v->lines}; v->lines = l; }
        *l = (Line){.of = v, .fd = to, .each = l->each};
        if (v->left) shutdown(to, SHUT_RD);
        pthread_mutex_unlock(&v->lock);
        if (pthread_create(&t, &v->apart, line_of, l)) {
            pthread_mutex_lock(&v->lock);
            close(to);
            l->fd = -1;
            l->next = v->free;
            v->free = l;
            pthread_mutex_unlock(&v->lock);
        }
    }
}
