// Whoever asks the daemon: src/daemon.rs's Client, and what is said meanwhile of a long call (src/now.rs, `watch`, `Local`, `ended`).
#define _GNU_SOURCE
#include "service/daemon.h"
#include "service/in.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
extern char **environ;

static int reach(const char *path) {
    struct sockaddr_un at = {.sun_family = AF_UNIX};
    size_t n = strlen(path);
    if (n >= sizeof at.sun_path) return -1;
    copy(at.sun_path, path, n);
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) return -1;
    if (connect(fd, (struct sockaddr *)&at, sizeof at)) { close(fd); return -1; }
    return fd;
}
bool client_any(const char *socket) { int fd = reach(socket); if (fd >= 0) close(fd); return fd >= 0; }

/// This program as the daemon, `serve`: a process group of its own, so that ending the chat that happened to start it does not end it for every
/// other; and none of that chat's Relay identity, by which Relay takes away what a chat left.
static const char *start(Mem *m) {
    static const char *const NOT[] = {"RELAY_SESSION=", "RELAY_TOKEN=", "RELAY_ACTOR=", "RELAY_INSTANCE=", "RELAY_STORE="};
    LIST(char *, Env);
    Env env = {0};
    for (char **e = environ; e && *e; e++) {
        bool out = false;
        for (size_t i = 0; i < sizeof NOT / sizeof *NOT; i++) out |= !strncmp(*e, NOT[i], strlen(NOT[i]));
        if (!out) PUSH(m, env, *e);
    }
    PUSH(m, env, NULL);
    char exe[4096], serve[] = "serve";
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe);
    Text t = {exe, n > 0 ? (size_t)n : 0};
    // A new build was put in this one's place: that is the one to start.
    while (tree_ends(t, " (deleted)")) t.n -= 10;
    char name[4097] = {0};
    copy(name, t.p, t.n);
    char *args[] = {name, serve, NULL};
    int none = open("/dev/null", O_RDWR | O_CLOEXEC), said[2];
    if (none < 0 || pipe2(said, O_CLOEXEC)) { const char *why = service_os(m, errno); if (none >= 0) close(none); return why; }
    pid_t pid = fork();
    if (!pid) {
        // Its parent is gone at once, so that nobody has to take it in when it ends: this program may run for days.
        pid_t own = fork();
        if (own) _exit(own < 0);
        sigset_t all;
        sigemptyset(&all);
        sigprocmask(SIG_SETMASK, &all, NULL);
        signal(SIGPIPE, SIG_DFL);
        setpgid(0, 0);
        if (dup2(none, 0) >= 0 && dup2(none, 1) >= 0 && dup2(none, 2) >= 0) execve(name, args, env.p);
        int e = errno;
        ssize_t k = write(said[1], &e, sizeof e);
        _exit(k < 0);
    }
    int e = pid < 0 ? errno : 0, status = 0;
    close(none);
    close(said[1]);
    if (pid > 0) {
        while (waitpid(pid, &status, 0) < 0 && errno == EINTR) { }
        int is;
        if (status) e = EAGAIN;
        else if (read(said[0], &is, sizeof is) == sizeof is) e = is;
    }
    close(said[0]);
    return e ? service_os(m, e) : NULL;
}
const char *client_open(Client *c, Mem *m) {
    const char *path = serve_socket(m), *why;
    *c = (Client){.m = m, .fd = reach(path), .next = 1};
    if (c->fd >= 0) return NULL;
    if ((why = start(m))) return why;
    double from = service_clock();
    while ((c->fd = reach(path)) < 0) {
        if (service_clock() - from > 5.) return tree_fmt(m, "relay-art did not start at %s", path);
        nanosleep(&(struct timespec){.tv_nsec = 5000000}, NULL);
    }
    return NULL;
}
void client_close(Client *c) { if (c->fd >= 0) close(c->fd); c->fd = -1; c->in.n = 0; }

/// A question and its answer; NULL: `*why`, and in `*slow` whether it was only that nothing came in time.
static Tree *ask(Client *c, Mem *m, Tree *req, const char **why, bool *slow) {
    if (slow) *slow = false;
    tree_set(m, req, "id", tree_whole(m, (int64_t)c->next));
    const char *kept = serve_shelf(m);
    if (kept) tree_set(m, req, "cache", tree_words(m, tree_t(kept)));
    c->next++;
    Text t = tree_text(m, req, false);
    t = tree_t(tree_fmt(m, "%.*s\n", TREE_T(t)));
    for (size_t at = 0; at < t.n;) {
        ssize_t k = send(c->fd, t.p + at, t.n - at, MSG_NOSIGNAL);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) { *why = service_os(m, errno); return NULL; }
        at += (size_t)k;
    }
    for (size_t looked = 0;;) {
        const uint8_t *end = c->in.n > looked ? memchr(c->in.p + looked, '\n', c->in.n - looked) : NULL;
        if (end) {
            size_t n = (size_t)(end - c->in.p);
            JsonWrong w;
            Tree *v = tree_read(m, tree_t(tree_word_of(m, (Text){(const char *)c->in.p, n})), &w);
            memmove(c->in.p, c->in.p + n + 1, c->in.n - n - 1);
            c->in.n -= n + 1;
            if (!v) *why = tree_fmt(m, "%s at line %zu column %zu", w.why, w.line, w.column);
            return v;
        }
        looked = c->in.n;
        enum { MORE = 1 << 16 };
        ssize_t k = recv(c->fd, bytes_more(c->m, &c->in, MORE), MORE, 0);
        int e = errno;
        c->in.n -= MORE - (size_t)(k > 0 ? k : 0);
        if (k < 0 && e == EINTR) continue;
        if (k > 0) continue;
        if (k < 0 && slow && (e == EAGAIN || e == EWOULDBLOCK)) *slow = true;
        *why = k ? service_os(m, e) : "relay-art closed the connection";
        return NULL;
    }
}
bool client_ended(Client *c) {
    setsockopt(c->fd, SOL_SOCKET, SO_RCVTIMEO, &(struct timeval){.tv_sec = 5}, sizeof(struct timeval));
    char b[256];
    ssize_t k;
    do k = recv(c->fd, b, sizeof b, 0); while (k < 0 && errno == EINTR);
    return k == 0 && !c->in.n;
}

// ---- meanwhile
/// Tells what is being done, first after four seconds, then when it is something else or every ten.
typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t over;
    bool stop;
    pthread_t thread;
    const char *(*now)(void *of, Mem *m);   // NULL: nothing is known
    ClientTold *each;
    void *of;
} Watch;
static void *watching(void *of) {
    Watch *w = of;
    double from = service_clock(), at = 0.;
    char last[400] = "";
    pthread_mutex_lock(&w->lock);
    for (;;) {
        struct timespec t;
        clock_gettime(CLOCK_MONOTONIC, &t);
        t.tv_sec += at == 0. ? 4 : 2;
        int e = 0;
        while (!w->stop && e != ETIMEDOUT) e = pthread_cond_timedwait(&w->over, &w->lock, &t);
        if (w->stop) break;
        pthread_mutex_unlock(&w->lock);
        Mem m;
        mem_open(&m);
        const char *now = w->now(w->of, &m);
        if (now) {
            const char *end = strstr(now, " (");
            size_t n = end ? (size_t)(end - now) : strlen(now);
            if (n >= sizeof last) n = sizeof last - 1;
            if (strlen(last) != n || strncmp(last, now, n) || at == 0. || service_clock() - at >= 10.) {
                w->each(w->of, now, (uint64_t)(service_clock() - from));
                copy(last, now, n);
                last[n] = 0;
                at = service_clock();
            }
        }
        mem_close(&m);
        pthread_mutex_lock(&w->lock);
    }
    pthread_mutex_unlock(&w->lock);
    return NULL;
}
static void watch_from(Watch *w) {
    pthread_condattr_t a;
    if (pthread_condattr_init(&a) || pthread_condattr_setclock(&a, CLOCK_MONOTONIC) || pthread_cond_init(&w->over, &a) || pthread_mutex_init(&w->lock, NULL) || pthread_create(&w->thread, NULL, watching, w)) give_up("no thread to be had");
    pthread_condattr_destroy(&a);
}
static void watch_done(Watch *w) {
    pthread_mutex_lock(&w->lock);
    w->stop = true;
    pthread_cond_signal(&w->over);
    pthread_mutex_unlock(&w->lock);
    pthread_join(w->thread, NULL);
    pthread_cond_destroy(&w->over);
    pthread_mutex_destroy(&w->lock);
}
const char *client_epitaph(Mem *m, const Tree *v) {
    const char *word[3];
    for (int i = 0; i < 3; i++) { Text t; word[i] = tree_word(tree_get(v, (const char *const[]){"op", "of", "now"}[i]), &t) ? tree_word_of(m, t) : ""; }
    const Tree *gb = tree_get(v, "gb");
    Text g = tree_text(m, gb, false), secs = tree_text(m, tree_get(v, "secs"), false);
    const char *held = gb->kind == JSON_NUMBER ? tree_fmt(m, ", holding %.*s GB", TREE_T(g)) : "";
    bool told = tree_yes(tree_get(v, "told"));
    return tree_fmt(m, "%s %s was %s after about %.*s s%s, at: %s. %s", word[0], word[1], told ? "ended" : "killed", TREE_T(secs), held, word[2],
        told ? "It was told to end (SIGTERM: a kill, a time limit such as `timeout`, or the end of the session it ran in), not stopped for its memory"
             : "It was killed: relay-art says so itself when it fails, when `stop` ends it and when it is told to end, so this was a memory limit or a kill -9. A smaller texture size=, or fewer assets in one call, takes less");
}

typedef struct { Mem m; const char *file, *socket; const Tree *gb; const char *now; uint64_t secs; ClientTold *each; void *of; } Heard;
static const char *heard_now(void *of, Mem *m) {
    // On a connection of its own, for the other waits for its answer; none is started for it.
    Heard *h = of;
    Client c = {.m = m, .fd = reach(h->socket), .next = 1};
    if (c.fd < 0) return NULL;
    setsockopt(c.fd, SOL_SOCKET, SO_RCVTIMEO, &(struct timeval){.tv_sec = 5}, sizeof(struct timeval));
    Tree *q = tree_object(m);
    tree_set(m, q, "op", tree_words(m, tree_t("now")));
    tree_set(m, q, "recipe", h->file ? tree_words(m, tree_t(h->file)) : tree_null(m));
    const char *why = NULL, *out = NULL;
    bool slow;
    const Tree *v = ask(&c, m, q, &why, &slow);
    Text t;
    if (v) { h->gb = tree_copy(&h->m, tree_get(v, "gb")); if (tree_word(tree_get(v, "now"), &t)) out = tree_word_of(m, t); }
    else if (slow) out = "the daemon answers nothing, not even what it is at";
    client_close(&c);
    return out;
}
static void heard_each(void *of, const char *now, uint64_t secs) {
    Heard *h = of;
    h->now = tree_word_of(&h->m, tree_t(now));
    h->secs = secs;
    if (h->each) h->each(h->of, now, secs);
}
Tree *client_call(Client *c, Mem *m, Tree *req, ClientTold *each, void *of, const char **why, bool *ended) {
    Text t;
    const Tree *file = tree_get(req, "recipe");
    if (!tree_word(file, &t)) file = tree_get(req, "path");
    Heard h = {.file = tree_word(file, &t) ? tree_word_of(m, t) : NULL, .socket = serve_socket(m), .each = each, .of = of};
    Watch w = {.now = heard_now, .each = heard_each, .of = &h};
    mem_open(&h.m);
    watch_from(&w);
    Tree *v = ask(c, m, req, why, NULL);
    watch_done(&w);
    *ended = false;
    // One that ends because it was told to says so to all who wait. This one said nothing.
    if (!v && h.now) {
        *ended = true;
        Tree *e = tree_object(m);
        tree_set(m, e, "op", tree_copy(m, tree_get(req, "op")));
        if (h.file) tree_set(m, e, "of", tree_words(m, tree_t(h.file)));
        tree_set(m, e, "secs", tree_whole(m, (int64_t)h.secs));
        tree_set(m, e, "now", tree_words(m, tree_t(h.now)));
        if (h.gb) tree_set(m, e, "gb", tree_copy(m, h.gb));
        *why = client_epitaph(m, e);
    }
    mem_close(&h.m);
    return v;
}

// ---- with no daemon
struct ClientLocal { Watch w; Service *s; const char *op, *of, *file; double begun; pthread_t told; };
static const char *local_now(void *of, Mem *m) { ClientLocal *l = of; const char *n = service_now(l->s, m, NULL); return n ? n : "at work"; }
static Tree *local_word(Mem *m, const ClientLocal *l, uint64_t secs) {
    Tree *v = tree_object(m);
    tree_set(m, v, "op", tree_words(m, tree_t(l->op)));
    tree_set(m, v, "of", tree_words(m, tree_t(l->of)));
    tree_set(m, v, "secs", tree_whole(m, (int64_t)secs));
    return v;
}
static void local_each(void *of, const char *now, uint64_t secs) {
    ClientLocal *l = of;
    double gb = (double)service_resident() / 1e9;
    fprintf(stderr, "relay-art: %llu s, %.1f GB: %s\n", (unsigned long long)secs, gb, now);
    Mem m;
    mem_open(&m);
    Tree *v = local_word(&m, l, secs);
    tree_set(&m, v, "gb", tree_real(&m, round(gb * 10.) / 10.));
    tree_set(&m, v, "now", tree_words(&m, tree_t(now)));
    Text t = tree_text(&m, v, false);
    service_write(&m, l->file, t.p, t.n);
    mem_close(&m);
}
static void *local_told(void *of) {
    ClientLocal *l = of;
    sigset_t set;
    int which = 0;
    sigemptyset(&set);
    sigaddset(&set, SIGTERM);
    while (sigwait(&set, &which)) { }
    // It leaves word that it was told to end; nobody takes this thread away any more.
    pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, NULL);
    Mem m;
    mem_open(&m);
    Tree *v = local_word(&m, l, (uint64_t)(service_clock() - l->begun));
    tree_set(&m, v, "now", tree_words(&m, tree_t(local_now(l, &m))));
    tree_set(&m, v, "told", tree_bool(&m, true));
    fprintf(stderr, "relay-art: %s\n", client_epitaph(&m, v));
    unlink(l->file);
    service_over(l->s, NULL, NULL);
    _exit(143);
}
ClientLocal *client_local(Mem *m, Service *s, const char *root, const Tree *req) {
    Text t;
    const Tree *op = tree_get(req, "op");
    if (!tree_word(op, &t) || tree_is(op, "spec") || tree_is(op, "stats")) return NULL;
    size_t cap = 0;
    ClientLocal *l = mem_grow(m, NULL, &cap, 1, sizeof *l);
    const char *dir = tree_fmt(m, "%s/.relay-art", root), *of = service_file_of(req);
    *l = (ClientLocal){.s = s, .op = tree_word_of(m, t), .of = of ? tree_word_of(m, tree_t(of)) : "", .file = tree_fmt(m, "%s/now.%d.json", dir, (int)getpid()), .begun = service_clock()};
    DIR *d = opendir(dir);
    for (struct dirent *e; d && (e = readdir(d));) {
        // now.<pid>.json of a program that is no more.
        size_t n = strlen(e->d_name), k = n > 9 ? n - 9 : 0;
        if (!k || k > 9 || strncmp(e->d_name, "now.", 4) || strcmp(e->d_name + 4 + k, ".json") || strspn(e->d_name + 4, "0123456789") != k) continue;
        long pid = strtol(e->d_name + 4, NULL, 10);
        if (pid == (long)getpid() || !access(tree_fmt(m, "/proc/%ld", pid), F_OK)) continue;
        const char *f = tree_fmt(m, "%s/%s", dir, e->d_name);
        Bytes b;
        JsonWrong w;
        const Tree *v = service_read(m, f, true, &b) ? NULL : tree_read(m, (Text){(const char *)b.p, b.n}, &w);
        if (v) fprintf(stderr, "relay-art: %s\n", client_epitaph(m, v));
        unlink(f);
    }
    if (d) closedir(d);
    sigset_t term;
    sigemptyset(&term);
    sigaddset(&term, SIGTERM);
    pthread_sigmask(SIG_BLOCK, &term, NULL);
    if (pthread_create(&l->told, NULL, local_told, l)) give_up("no thread to be had");
    l->w = (Watch){.now = local_now, .each = local_each, .of = l};
    watch_from(&l->w);
    return l;
}
void client_local_done(ClientLocal *l) {
    if (!l) return;
    // The last word is written before the file goes.
    watch_done(&l->w);
    pthread_cancel(l->told);
    pthread_join(l->told, NULL);
    unlink(l->file);
}
