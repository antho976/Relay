// The one that waits: see guard.h. It starts processes, hands each an ask at a time, and tells of one that ended without an answer.
#define _GNU_SOURCE
#include "service/guard.h"
#include "service/daemon.h"
#include "service/in.h"
#include "paint/shelf.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
extern char **environ;

/// READERS: processes over those at work, for the questions that are asked meanwhile. LEAVE: seconds one has to end by itself once nobody waits for
/// it. IDLE: after so many unused all go, the last too: it may hold a gigabyte and room on the graphics card, and another is there in a hundredth of a second; IDLE_HELD: what they may hold together. REPORTS: of so many that stopped something is kept.
enum { READERS = 4, REPORTS = 20, SAID_MOST = 60000, ASK_MOST = 60000 };
#define LEAVE 2.
#define LEAVE_CARD 12.                      // it is at the graphics card: what goes away under that is a fault of the desktop's too
#define IDLE 60.
#define IDLE_HELD ((size_t)1 << 30)

/// CALLS: of so many calls it is known what they took.
enum { CALLS = 512 };
typedef struct { ShelfKey key, file; bool all; size_t most; } Took;          // `all`: it made all of its file
typedef struct Proc Proc;
struct Proc { Proc *next; pid_t pid; int line, said, note; bool free, card; double used; ShelfKey last; uint64_t kept[4]; };
struct Guard {
    int low[5];                             // held so that nothing else is there
    GuardSet set;
    Mem m;                                  // the processes' places, used again and again
    Service *s;
    pthread_mutex_t lock;
    pthread_cond_t back;                    // one is free or gone
    Proc *all, *spare;
    unsigned many;
    bool over;
    int locks;
    uint64_t hits, misses;                  // of those that are gone
    Took took[CALLS];                       // what calls took at their most, the last asked in the place of the first
    size_t next;
};
#define HOLD(g) pthread_mutex_lock(&(g)->lock)
#define FREE(g) pthread_mutex_unlock(&(g)->lock)

// ---- files in memory, and messages
static bool put_all(int to, const uint8_t *p, size_t n) {
    while (n) {
        ssize_t k = send(to, p, n, MSG_NOSIGNAL);
        if (k < 0 && errno == ENOTSOCK) k = write(to, p, n);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) return false;
        p += k;
        n -= (size_t)k;
    }
    return true;
}
int guard_file(const void *p, size_t n) {
    int f = memfd_create("relay-art", MFD_CLOEXEC);
    if (f >= 0 && !put_all(f, p, n)) { close(f); f = -1; }
    return f;
}
bool guard_send(int to, const GuardHead *h_, const Text t[GUARD_TEXTS], int file) {
    GuardHead h = *h_;
    struct iovec v[GUARD_TEXTS + 1] = {{&h, sizeof h}};
    for (int i = 0; i < GUARD_TEXTS; i++) {
        const size_t most_ = i == GUARD_ID ? GUARD_ID_LONG : GUARD_LONG;
        size_t n = t ? t[i].n : 0;
        if (n > most_) n = utf8_good((const uint8_t *)t[i].p, most_);
        h.len[i] = (uint32_t)n;
        v[i + 1] = (struct iovec){(void *)(uintptr_t)(n ? t[i].p : ""), n};
    }
    union { struct cmsghdr of; char b[CMSG_SPACE(sizeof(int))]; } c = {0};
    struct msghdr m = {.msg_iov = v, .msg_iovlen = GUARD_TEXTS + 1};
    if (file >= 0) {
        m.msg_control = c.b;
        m.msg_controllen = sizeof c.b;
        struct cmsghdr *x = CMSG_FIRSTHDR(&m);
        x->cmsg_level = SOL_SOCKET;
        x->cmsg_type = SCM_RIGHTS;
        x->cmsg_len = CMSG_LEN(sizeof(int));
        memcpy(CMSG_DATA(x), &file, sizeof(int));
    }
    ssize_t k;
    do k = sendmsg(to, &m, MSG_NOSIGNAL); while (k < 0 && errno == EINTR);
    return k > 0;
}
int guard_hear(int from, Mem *m, GuardHead *h, Text t[GUARD_TEXTS], int *file) {
    uint8_t b[GUARD_ROOM];
    struct iovec v = {b, sizeof b};
    union { struct cmsghdr of; char b[CMSG_SPACE(sizeof(int))]; } c = {0};
    struct msghdr g = {.msg_iov = &v, .msg_iovlen = 1, .msg_control = c.b, .msg_controllen = sizeof c.b};
    ssize_t k;
    *file = -1;
    do k = recvmsg(from, &g, MSG_CMSG_CLOEXEC); while (k < 0 && errno == EINTR);
    if (k <= 0) return 0;
    for (struct cmsghdr *x = CMSG_FIRSTHDR(&g); x; x = CMSG_NXTHDR(&g, x)) if (x->cmsg_level == SOL_SOCKET && x->cmsg_type == SCM_RIGHTS && x->cmsg_len == CMSG_LEN(sizeof(int))) memcpy(file, CMSG_DATA(x), sizeof(int));
    size_t at = sizeof *h;
    bool good = !(g.msg_flags & (MSG_TRUNC | MSG_CTRUNC)) && (size_t)k >= sizeof *h;
    if (good) memcpy(h, b, sizeof *h);
    for (int i = 0; i < GUARD_TEXTS && good; i++) {
        const size_t n = h->len[i];
        good = n <= (size_t)k - at && utf8_good(b + at, n) == n;
        if (!good) break;
        // An end behind each, for whoever wants a C string: these are cut at a zero in them.
        t[i] = (Text){jot_word_of(m, (Text){(const char *)b + at, n}), n};
        at += n;
    }
    if (good && at == (size_t)k) return 1;
    if (*file >= 0) close(*file);
    *file = -1;
    return -1;
}
int guard_line(GuardLines *l, int *line, bool *whole) {
    size_t held = 0;
    *line = -1;
    for (;;) {
        if (l->at == l->n) {
            ssize_t k = read(l->fd, l->b, sizeof l->b);
            if (k < 0 && errno == EINTR) continue;
            // The last line may have no end.
            if (k <= 0) { *whole = false; return *line >= 0; }
            l->at = 0;
            l->n = (size_t)k;
        }
        const uint8_t *p = l->b + l->at, *end = memchr(p, '\n', l->n - l->at);
        const size_t n = end ? (size_t)(end - p) : l->n - l->at;
        l->at += n + (end != NULL);
        held += n;
        if (n && *line < 0) *line = memfd_create("relay-art", MFD_CLOEXEC);
        if (held > GUARD_LONGEST || (n && (*line < 0 || !put_all(*line, p, n)))) { if (*line >= 0) close(*line); *line = -1; return -1; }
        if (end && held) { *whole = true; return 1; }
    }
}
bool guard_say(int out, const GuardSaid *s) {
    if (s->fd < 0) return put_all(out, (const uint8_t *)s->text.p, s->text.n);
    uint8_t b[1 << 16];
    for (off_t at = 0;;) {
        ssize_t k = pread(s->fd, b, sizeof b, at);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) return !k;
        if (!put_all(out, b, (size_t)k)) return false;
        at += k;
    }
}
Text guard_text(Mem *m, const Tree *a, Text id) {
    const Text t = jot_text(m, a, false);
    Bytes b = {0};
    const bool in = id.n && t.n > 1 && t.p[t.n - 1] == '}';
    bytes_put(m, &b, t.p, t.n - in);
    // It was read and written by a process that could: it goes in as it is.
    if (in) { bytes_put(m, &b, ",\"id\":", 6); bytes_put(m, &b, id.p, id.n); PUSH(m, b, '}'); }
    PUSH(m, b, '\n');
    return (Text){(const char *)b.p, b.n};
}

// ---- processes
static const char *checked(Mem *m) {
    const char *s = getenv("RELAY_ART_CHECKED");
    char exe[4096];
    if (!s || !*s || !strcmp(s, "0")) return NULL;
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe);
    Text p = {exe, n > 0 ? (size_t)n : 0};
    while (jot_ends(p, " (deleted)")) p.n -= 10;
    return jot_fmt(m, "%.*s-checked", TREE_T(p));
}
static bool start(Guard *g, Mem *m, Proc *p, const char **why) {
    int two[2] = {-1, -1};
    const char *other = g->set.program ? g->set.program[0] : checked(m), *program = other ? other : "/proc/self/exe";
    p->said = memfd_create("relay-art-said", MFD_CLOEXEC);
    p->note = memfd_create("relay-art-note", MFD_CLOEXEC);
    p->line = -1;
    if (p->said < 0 || p->note < 0 || fcntl(p->said, F_SETFL, O_APPEND) || socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, two)) {
        *why = jot_fmt(m, "no process for it: %s", service_os(m, errno));
        if (p->said >= 0) close(p->said);
        if (p->note >= 0) close(p->note);
        return false;
    }
    LIST(const char *, Args);
    Args args = {0};
    PUSH(m, args, g->set.program ? g->set.program[0] : "relay-art");
    for (size_t i = 1; g->set.program && g->set.program[i]; i++) PUSH(m, args, g->set.program[i]);
    PUSH(m, args, "asks");
    if (g->set.mcp) { PUSH(m, args, "mcp"); PUSH(m, args, g->set.mcp); }
    else { PUSH(m, args, "calls"); PUSH(m, args, g->set.shelf ? g->set.shelf : ""); PUSH(m, args, jot_fmt(m, "%zu", g->set.keep)); }
    PUSH(m, args, NULL);
    posix_spawn_file_actions_t acts;
    posix_spawnattr_t attr;
    sigset_t none, usual;
    sigemptyset(&none);
    sigemptyset(&usual);
    for (int i = 0; i < 4; i++) sigaddset(&usual, (const int[]){SIGTERM, SIGINT, SIGPIPE, SIGHUP}[i]);
    if (posix_spawn_file_actions_init(&acts) || posix_spawnattr_init(&attr)) give_up("no process to be had");
    // 0: its line to here. 1: what an MCP server prints meanwhile; else nobody reads it. 2: what it says on its way down. 3: the recipe it is at. 4: the locks.
    int bad = posix_spawn_file_actions_adddup2(&acts, two[1], 0);
    if (!g->set.mcp) bad |= posix_spawn_file_actions_addopen(&acts, 1, "/dev/null", O_WRONLY, 0);
    bad |= posix_spawn_file_actions_adddup2(&acts, p->said, 2) | posix_spawn_file_actions_adddup2(&acts, p->note, 3) | posix_spawn_file_actions_adddup2(&acts, g->locks, 4);
    if (bad) give_up("no process to be had");
    // What the asker has heard and held back of signals is its own. A group of its own, so that what it starts goes with it.
    posix_spawnattr_setsigmask(&attr, &none);
    posix_spawnattr_setsigdefault(&attr, &usual);
    posix_spawnattr_setpgroup(&attr, 0);
    posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETPGROUP);
    const int e = posix_spawn(&p->pid, program, &acts, &attr, (char *const *)(uintptr_t)args.p, environ);
    posix_spawn_file_actions_destroy(&acts);
    posix_spawnattr_destroy(&attr);
    close(two[1]);
    p->line = two[0];
    if (!e) return true;
    *why = jot_fmt(m, "no process for it: %s: %s%s", other ? other : "this program", service_os(m, e), other && !g->set.program ? ". RELAY_ART_CHECKED is set, which wants the program built with the checkers beside this one: art/build.sh --checked" : "");
    close(p->line);
    close(p->said);
    close(p->note);
    return false;
}
/// Takes it out of the list: from here on it is the caller's alone.
static void out_of(Guard *g, Proc *p) {
    for (Proc **at = &g->all; *at; at = &(*at)->next) if (*at == p) { *at = p->next; break; }
    g->many--;
    g->hits += p->kept[2];
    g->misses += p->kept[3];
    pthread_cond_broadcast(&g->back);
}
/// Ends it with all it started, `hard`: at once, and waits until it is gone. Its place is free after `forgotten`.
static void ended(Guard *g, Proc *p, bool hard, int *status, struct rusage *used) {
    HOLD(g);
    out_of(g, p);
    FREE(g);
    // One that has ended keeps how it did: its number is nobody else's until it is waited for.
    // One that has the card lets go of that first, when it sees that nobody is here (guard_in.c).
    close(p->line);
    for (int i = 0; p->card && !hard && i < 1600; i++) {
        siginfo_t is = {0};
        if (waitid(P_PID, (id_t)p->pid, &is, WEXITED | WNOWAIT | WNOHANG) || is.si_pid) break;
        nanosleep(&(struct timespec){.tv_nsec = 5000000}, NULL);
    }
    kill(-p->pid, SIGKILL);
    while (wait4(p->pid, status, 0, used) < 0) if (errno != EINTR) { *status = 0; break; }
}
static void forgotten(Guard *g, Proc *p) {
    close(p->said);
    close(p->note);
    HOLD(g);
    p->next = g->spare;
    g->spare = p;
    FREE(g);
}
static void let_go(Guard *g, Proc *p) { int status; struct rusage used; ended(g, p, false, &status, &used); forgotten(g, p); }
/// The one unused for longest, taken: but for the last of all, if `one` is to stay.
static Proc *oldest(Guard *g, bool one, double before) {
    Proc *old = NULL, *last = NULL;
    HOLD(g);
    for (Proc *p = g->all; p; p = p->next) if (p->free) { if (!old || p->used < old->used) old = p; if (!last || p->used >= last->used) last = p; }
    if (old && ((one && old == last) || old->used > before)) old = NULL;
    if (old) old->free = false;
    FREE(g);
    return old;
}
static size_t idle_held(Guard *g) {
    size_t n = 0;
    HOLD(g);
    for (const Proc *p = g->all; p; p = p->next) if (p->free) n += service_resident_of(p->pid);
    FREE(g);
    return n;
}
void guard_tend(Guard *g) { for (Proc *p; (p = oldest(g, false, service_clock() - (g->set.idle > 0. ? g->set.idle : IDLE)));) let_go(g, p); }
static size_t down(void *of, size_t bytes, bool all) {
    Guard *g = of;
    size_t gone = 0;
    if (all && idle_held(g) < bytes) return 0;
    for (Proc *p; gone < bytes && (p = oldest(g, false, INFINITY));) { gone += service_resident_of(p->pid); let_go(g, p); }
    return gone;
}
/// `card`: it is of the kind that is drawn by the graphics card.
static Proc *take(Guard *g, Mem *m, const ShelfKey *key, bool card, const char **why) {
    *why = "the program ends";
    HOLD(g);
    while (!g->over) {
        Proc *best = NULL;
        for (Proc *p = g->all; p; p = p->next) {
            if (!p->free) continue;
            // The one that had this recipe before has it still; else the one used last.
            // And one that has the graphics card has all its programs and meshes there.
            const int a = (key && !memcmp(&p->last, key, sizeof *key)) + 2 * (card && p->card), b = best ? (key && !memcmp(&best->last, key, sizeof *key)) + 2 * (card && best->card) : 0;
            if (!best || a > b || (a == b && p->used > best->used)) best = p;
        }
        if (best) {
            best->free = false;
            FREE(g);
            // One that was ended while it had nothing to do is no matter: another is started.
            struct pollfd f = {.fd = best->line, .events = POLLIN};
            if (poll(&f, 1, 0) <= 0) return best;
            let_go(g, best);
            HOLD(g);
        } else if (g->many < g->set.most + READERS) {
            Proc *p = g->spare;
            size_t cap = 0;
            if (p) g->spare = p->next; else p = mem_grow(&g->m, NULL, &cap, 1, sizeof *p);
            // In the list only once it runs; counted from now on.
            g->many++;
            FREE(g);
            *p = (Proc){0};
            if (start(g, m, p, why)) { HOLD(g); p->next = g->all; g->all = p; const bool over = g->over; FREE(g); if (!over) return p; *why = "the program ends"; let_go(g, p); return NULL; }
            HOLD(g);
            g->many--;
            p->next = g->spare;
            g->spare = p;
            pthread_cond_broadcast(&g->back);
            break;
        } else pthread_cond_wait(&g->back, &g->lock);
    }
    FREE(g);
    return NULL;
}
static void give(Guard *g, Proc *p, const ShelfKey *key) {
    HOLD(g);
    // One that only looked what a line was is as long unused as before.
    if (key) { p->last = *key; p->used = service_clock(); }
    p->free = true;
    pthread_cond_broadcast(&g->back);
    FREE(g);
    if (key) while (idle_held(g) > IDLE_HELD && (p = oldest(g, true, INFINITY))) let_go(g, p);
}

// ---- one that ended without an answer
typedef struct { int status; double secs; uint64_t bytes; pid_t pid; Text said; Bytes recipe; } Fall;
static Text text_in(Mem *m, int f, size_t most_, bool plain) {
    Bytes b = {0}, o = {0};
    struct stat s;
    if (fstat(f, &s) || s.st_size <= 0) return (Text){"", 0};
    SIZED(m, b, (uint64_t)s.st_size > most_ ? most_ : (size_t)s.st_size);
    const ssize_t k = pread(f, b.p, b.n, 0);
    b.n = k > 0 ? (size_t)k : 0;
    if (!plain) return (Text){(const char *)b.p, b.n};
    // What is no text is left out: it may have been written by a program that knew no more what it did.
    for (size_t i = 0; i < b.n; i++) { const uint8_t c = b.p[i]; if (c == '\n' || (c >= 32 && c < 127)) PUSH(m, o, c); }
    return (Text){(const char *)o.p, o.n};
}
static int newest(const void *a, const void *b) { return strcmp(*(const char *const *)b, *(const char *const *)a); }
/// `20261227-181530-1234.txt`: what `kept` writes, and nothing else.
static bool a_report(const char *n, const char *end) {
    size_t k = strspn(n, "0123456789");
    if (k != 8 || n[8] != '-' || strspn(n + 9, "0123456789") != 6 || n[15] != '-') return false;
    k = strspn(n + 16, "0123456789");
    return k && !strcmp(n + 16 + k, end);
}
/// Where it is told of, without its ending; NULL: nowhere.
static const char *kept(Guard *g, Mem *m, const Fall *f, const char *at, const char *how, int line) {
    if (!g->set.shelf) return NULL;
    const char *dir = jot_fmt(m, "%s/stopped", g->set.shelf);
    char when[32];
    struct tm t;
    const time_t now = time(NULL);
    if (!gmtime_r(&now, &t) || !strftime(when, sizeof when, "%Y%m%d-%H%M%S", &t)) return NULL;
    const char *name = jot_fmt(m, "%s/%s-%ld", dir, when, (long)f->pid);
    const Text ask = text_in(m, line, ASK_MOST, false);
    struct stat s;
    const char *text = jot_fmt(m, "relay-art %s, engine %s, build %016llx\nwhen: %s UTC\nask: %.*s%s\nat: %s\nhow: %s, after %.1f s, at most %llu MB held\n%.*s\n", TOLD_VERSION, TOLD_ENGINE, (unsigned long long)shelf_build(), when,
        TREE_T(ask), !fstat(line, &s) && s.st_size > ASK_MOST ? " .. (longer)" : "", at, how, f->secs, (unsigned long long)f->bytes >> 20, TREE_T(f->said));
    if (service_write(m, jot_fmt(m, "%s.txt", name), text, strlen(text))) return NULL;
    if (f->recipe.n) service_write(m, jot_fmt(m, "%s.star", name), f->recipe.p, f->recipe.n);
    for (int k = 0; k < 2; k++) {
        const char *end = k ? ".star" : ".txt";
        Words all = {0};
        DIR *d = opendir(dir);
        for (const struct dirent *e; d && (e = readdir(d));) if (a_report(e->d_name, end)) PUSH(m, all, jot_word_of(m, jot_t(e->d_name)));
        if (d) closedir(d);
        if (all.n) qsort(all.p, all.n, sizeof *all.p, newest);
        for (size_t i = REPORTS; i < all.n; i++) unlink(jot_fmt(m, "%s/%s", dir, all.p[i]));
    }
    return name;
}
/// What a process that has ended was writing.
static void swept(const Guard *g, Mem *m, const char *root, long pid) {
    if (root && root[0] == '/') { service_swept(m, jot_fmt(m, "%s/.relay-art", root), 4, pid); service_swept(m, root, 3, pid); }
    if (g->set.shelf) service_swept(m, g->set.shelf, 2, pid);
}
static Tree *told(Guard *g, Mem *m, const Fall *f, const char *call, const char *at, const char *root, int line) {
    const int sig = WIFSIGNALED(f->status) ? WTERMSIG(f->status) : 0;
    const char *how = sig ? jot_fmt(m, "it was ended by signal %d (%s)", sig, strsignal(sig)) : jot_fmt(m, "it ended with %d and no answer", WEXITSTATUS(f->status));
    // Its own words: the first line that has any.
    Text words = {"", 0};
    for (size_t i = 0, n; i < f->said.n && !words.n; i += n + 1) {
        const char *p = f->said.p + i, *end = memchr(p, '\n', f->said.n - i);
        n = end ? (size_t)(end - p) : f->said.n - i;
        for (size_t k = 0; k < n && !words.n && !jot_starts((Text){p, n}, "signal ") && !jot_starts((Text){p, n}, "where, "); k++) if ((p[k] | 32) >= 'a' && (p[k] | 32) <= 'z') words = (Text){p, n > 300 ? 300 : n};
    }
    const char *where = kept(g, m, f, at ? at : "-", how, line);
    swept(g, m, root, f->pid);
    Tree *v = service_fail(m, "`%s` stopped the program that worked on it%s%s after %.0f s (%s%s%.*s). %s, and cost nothing but this call: whatever else was asked goes on, and no file was left half written%s%s%s", call, at ? ", at: " : "", at ? at : "", f->secs, how, words.n ? ": " : "", TREE_T(words),
        sig == SIGKILL ? "relay-art does not do that itself, so it was a memory limit or a kill -9" : "This is a fault in relay-art, not in the recipe",
        where ? jot_fmt(m, ". What is known of it is kept as %s.txt", where) : "", where && f->recipe.n ? ", the recipe beside it" : "",
        sig == SIGKILL ? jot_fmt(m, ". It held %.1f GB: a smaller texture size=, or fewer assets in one call, takes less", (double)f->bytes / 1e9) : ". Change what that part of the recipe asks for, and report this line");
    jot_set(m, v, "stopped", jot_whole(m, sig));
    return v;
}

// ---- how much a call takes: known once it was asked, so that a question of a hundredth of a second does not wait for room as if it were a scene
/// `file`: of a call that is asked for the first time it is known by the others of its recipe, once one of them has made all of it.
static size_t took_before(Guard *g, const ShelfKey *key, const ShelfKey *file) {
    size_t n = 0, near = 0;
    bool all = false;
    HOLD(g);
    for (size_t i = 0; i < CALLS && !n; i++) {
        const Took *t = &g->took[i];
        if (!t->most) continue;
        if (!memcmp(&t->key, key, sizeof *key)) n = t->most;
        if (memcmp(&t->file, file, sizeof *file)) continue;
        all |= t->all;
        if (t->most > near) near = t->most;
    }
    FREE(g);
    return n ? n : all ? near : 0;
}
static void took_now(Guard *g, const ShelfKey *key, const ShelfKey *file, bool all, size_t n) {
    HOLD(g);
    size_t i = 0;
    while (i < CALLS && !(g->took[i].most && !memcmp(&g->took[i].key, key, sizeof *key))) i++;
    // The most it ever took: from what is kept in memory it takes next to nothing, and may have to be made whole the next time.
    if (i == CALLS) { i = g->next++ % CALLS; g->took[i] = (Took){.key = *key, .file = *file, .all = all}; }
    if (n >= g->took[i].most) g->took[i].most = n ? n : 1;
    FREE(g);
}
/// From here on the kernel counts anew how much that process holds at its most.
static void peak_anew(pid_t pid) {
    char path[40];
    snprintf(path, sizeof path, "/proc/%ld/clear_refs", (long)pid);
    const int f = open(path, O_WRONLY | O_CLOEXEC);
    if (f >= 0) { (void)!write(f, "5", 1); close(f); }
}
static size_t peak_of(pid_t pid) {
    char path[40], line[128];
    unsigned long long n = 0;
    snprintf(path, sizeof path, "/proc/%ld/status", (long)pid);
    FILE *f = fopen(path, "re");
    while (f && !n && fgets(line, sizeof line, f)) if (!strncmp(line, "VmHWM:", 6)) n = strtoull(line + 6, NULL, 10);
    if (f) fclose(f);
    return (size_t)n << 10;
}

// ---- an ask
enum { CAME, NOT_BEGUN, FELL, LEFT };
static bool cards(Guard *g, Proc *p, int is) {
    HOLD(g);
    if (is >= 0) p->card = is;
    const bool had = p->card;
    FREE(g);
    return had;
}
static int talk(Guard *g, Mem *m, Proc *p, uint32_t kind, int line, bool whole, ServiceJob *j, int client, GuardHead *h, Text t[], int *file) {
    typedef struct { uint64_t theirs, own; } Pair;
    LIST(Pair, Pairs);
    Pairs at = {0};
    bool has = !kind, gone = false;
    double said = 0.;
    if (kind && !guard_send(p->line, &(GuardHead){.kind = kind, .what = whole}, NULL, line)) return NOT_BEGUN;
    for (;;) {
        const bool on = j ? service_goes_on(g->s, j) : !gone && service_goes_on(g->s, NULL);
        if (!on && said == 0.) { said = service_clock(); guard_send(p->line, &(GuardHead){.kind = GUARD_LEAVE}, NULL, -1); }
        if (said != 0. && service_clock() - said > (cards(g, p, -1) ? LEAVE_CARD : LEAVE)) return LEFT;
        struct pollfd f[2] = {{.fd = p->line, .events = POLLIN}, {.fd = client}};
        if (poll(f, client >= 0 && !gone ? 2 : 1, 100) <= 0) continue;
        // One that only has no more to ask still waits.
        if (!gone && f[1].revents & (POLLHUP | POLLERR | POLLNVAL)) { gone = true; if (j) service_gone(g->s, j); }
        if (!f[0].revents) continue;
        Mem own;
        mem_open(&own);
        const int k = guard_hear(p->line, &own, h, t, file);
        if (k == 1 && h->kind == GUARD_HAS) has = true;
        else if (k == 1 && h->kind == GUARD_CARD) cards(g, p, 1);
        else if (k == 1 && h->kind == GUARD_DOING && j) PUSH(m, at, ((Pair){h->n[0], service_doing(g->s, j, j->file, t[GUARD_OF].p)}));
        else if (k == 1 && h->kind == GUARD_DONE && j) {
            size_t i = 0;
            while (i < at.n && at.p[i].theirs != h->n[0]) i++;
            if (i < at.n) { service_done(g->s, at.p[i].own); at.n--; at.p[i] = at.p[at.n]; }
        }
        else {
            const bool good = k == 1 && has && (h->kind == GUARD_IS || (h->kind == GUARD_ANSWER && *file >= 0));
            if (good) { mem_over(m, &own); mem_close(&own); if (h->kind == GUARD_ANSWER) { HOLD(g); memcpy(p->kept, h->n, sizeof p->kept); p->card = h->what & GUARD_HELD; FREE(g); } return CAME; }
            mem_close(&own);
            if (*file >= 0) close(*file);
            *file = -1;
            return has ? !on ? LEFT : FELL : NOT_BEGUN;
        }
        if (*file >= 0) { close(*file); *file = -1; }
        mem_close(&own);
    }
}
/// Hands it to a process and hears what comes. `more`: one that is at it already goes on, `*by`.
static int asked(Guard *g, Mem *m, uint32_t kind, int line, bool whole, ServiceJob *j, int client, const ShelfKey *key, bool card, GuardHead *h, Text t[], int *file, Proc **by, Fall *f, const char **why) {
    const double begun = service_clock();
    for (int i = 0;; i++) {
        Proc *p = kind ? take(g, m, key, card, why) : *by;
        if (!p) return NOT_BEGUN;
        if (kind) (void)!(ftruncate(p->said, 0) + ftruncate(p->note, 0));
        if (j) { peak_anew(p->pid); service_at_work(g->s, j, p->pid); }
        const int came = talk(g, m, p, kind, line, whole, j, client, h, t, file);
        *by = p;
        if (came == CAME) return CAME;
        // One that ended before it had the ask had it not to thank for its end: that is given to another.
        if (came == NOT_BEGUN && i < 3) { let_go(g, p); continue; }
        struct rusage used = {0};
        *f = (Fall){.secs = service_clock() - begun, .pid = p->pid};
        ended(g, p, came == LEFT, &f->status, &used);
        f->bytes = (uint64_t)used.ru_maxrss << 10;
        if (WIFSIGNALED(f->status) && WTERMSIG(f->status) == SIGKILL) service_fell(g->s, (size_t)f->bytes);
        f->said = text_in(m, p->said, SAID_MOST, true);
        const Text r = text_in(m, p->note, (size_t)16 << 20, false);
        bytes_put(m, &f->recipe, r.p, r.n);
        forgotten(g, p);
        *by = NULL;
        *why = "no process that was started for it came to begin";
        return came;
    }
}
static void numbers(Guard *g) {
    size_t n[4] = {0};
    HOLD(g);
    n[2] = g->hits;
    n[3] = g->misses;
    for (const Proc *p = g->all; p; p = p->next) for (int i = 0; i < 4; i++) n[i] += p->kept[i];
    FREE(g);
    Service *s = g->s;
    pthread_mutex_lock(&s->kept_lock);
    s->entries = n[0];
    s->held = s->beside = n[1];
    s->hits = n[2];
    s->misses = n[3];
    pthread_mutex_unlock(&s->kept_lock);
}
static void answer(Mem *m, const Tree *a, Text id, GuardSaid *out) { out->text = guard_text(m, a, id); }
void guard_ask(Guard *g, Mem *m, int line, bool whole, int client, GuardSaid *out) {
    GuardHead h = {0};
    Text t[GUARD_TEXTS] = {{0}};
    int file;
    Proc *p = NULL;
    Fall f = {0};
    const char *why = NULL;
    const Text none = {"", 0};
    *out = (GuardSaid){.fd = -1, .text = none, .id = none};
    int came = asked(g, m, GUARD_READ, line, whole, NULL, client, NULL, false, &h, t, &file, &p, &f, &why);
    // Somebody else ended the one that read it, and under what id it is to be answered only who has read it knows. To read a line changes nothing: another does.
    for (int again = 0; again < 3 && came == FELL && WIFSIGNALED(f.status) && WTERMSIG(f.status) == SIGKILL; again++) {
        f = (Fall){0};
        came = asked(g, m, GUARD_READ, line, whole, NULL, client, NULL, false, &h, t, &file, &p, &f, &why);
    }
    // Of an MCP server the same process goes on with what it has read.
    if (g->set.mcp) {
        Text id = {"null", 4};
        const char *call = "a line";
        if (came == CAME && h.kind == GUARD_IS && h.what == GUARD_CALL) {
            id = t[GUARD_ID];
            call = t[GUARD_OF].p;
            came = asked(g, m, 0, line, whole, NULL, client, NULL, false, &h, t, &file, &p, &f, &why);
        }
        if (came == CAME) {
            give(g, p, NULL);
            if (h.kind == GUARD_ANSWER) out->fd = file; else out->close = h.what == GUARD_CLOSE;
        } else out->text = mcp_failed(m, came == FELL ? told(g, m, &f, call, NULL, NULL, line) : service_fail(m, "%s", came == LEFT ? "the program ends" : why), call, id);
        return;
    }
    if (came == LEFT) { answer(m, service_ended(m, service_why(g->s, m, &(ServiceJob){0})), none, out); return; }
    if (came == FELL) { answer(m, told(g, m, &f, "a line that was to be read", NULL, NULL, line), none, out); return; }
    if (came == NOT_BEGUN) { answer(m, service_fail(m, "%s", why), none, out); return; }
    give(g, p, NULL);
    if (h.kind == GUARD_ANSWER) { out->fd = file; return; }
    out->id = t[GUARD_ID];
    const char *op = NULL;
    switch (h.what) {
        case GUARD_NOTHING: return;
        case GUARD_CLOSE: out->close = true; return;
        case GUARD_PING: op = "ping"; break;
        case GUARD_STATS: op = "stats"; break;
        case GUARD_NOW: op = "now"; break;
        case GUARD_FORCE: case GUARD_STOP: out->stop = true; out->force = h.what == GUARD_FORCE; out->root = t[GUARD_ROOT].p; return;
        case GUARD_CALL: break;
        default: answer(m, service_fail(m, "nothing was answered"), none, out); return;
    }
    if (op) {
        // What this knows itself.
        Tree *q = jot_object(m);
        jot_set(m, q, "op", jot_words(m, jot_t(op)));
        if (h.n[0]) jot_set(m, q, "recipe", jot_words(m, t[GUARD_FILE]));
        numbers(g);
        answer(m, service_handle(g->s, m, q, -1), out->id, out);
        return;
    }
    const double begun = service_clock();
    const char *root = t[GUARD_ROOT].p, *call = t[GUARD_OF].p;
    ShelfKey key = shelf_key(root, strlen(root) + 1);
    key = shelf_key_with(&key, t[GUARD_FILE].p, t[GUARD_FILE].n);
    ServiceJob j;
    const ShelfKey asks = shelf_key_with(&key, call, strlen(call));
    service_begin_of(g->s, &j, m, call, t[GUARD_FILE].p, root, client);
    service_known_as(g->s, &j, out->id);
    const bool all = !strncmp(call, "build ", 6);
    j.need = took_before(g, &asks, &key);
    came = service_room(g->s, &j) ? asked(g, m, GUARD_WORK, line, whole, &j, client, &key, h.n[1], &h, t, &file, &p, &f, &why) : LEFT;
    if (came == NOT_BEGUN && !service_goes_on(g->s, &j)) came = LEFT;
    if (came == CAME) {
        const size_t most_ = peak_of(p->pid);
        took_now(g, &asks, &key, all, most_ > j.had ? most_ - j.had : 0);
        give(g, p, &key);
        // It was told to end and did: why, this knows.
        if (h.what & GUARD_ENDED && !service_goes_on(g->s, &j)) { close(file); came = LEFT; } else out->fd = file;
    } else if (came == LEFT && f.pid) swept(g, m, root, f.pid);
    else if (came == FELL) took_now(g, &asks, &key, all && f.bytes, f.bytes);
    // Under its own id too: of two that were asked on one line nobody could tell which had been ended.
    if (came == LEFT) answer(m, service_ended(m, service_why(g->s, m, &j)), out->id, out);
    else if (came != CAME) {
        Tree *v = came == FELL ? told(g, m, &f, call, service_at(g->s, m, &j), root, line) : service_fail(m, "%s", why);
        jot_set(m, v, "ms", jot_real(m, duty_round2((service_clock() - begun) * 1e3)));
        answer(m, v, out->id, out);
    }
    service_end(g->s, &j);
}

Service *guard_calls(Guard *g) { return g->s; }
/// The calls are told to end by now (service_rest).
static const char *at_rest(void *of) {
    Guard *g = of;
    const double begun = service_clock();
    bool any = false;
    HOLD(g);
    g->over = true;
    pthread_cond_broadcast(&g->back);
    FREE(g);
    for (;;) {
        bool busy = false, card = false;
        HOLD(g);
        for (const Proc *p = g->all; p; p = p->next) { any |= p->card; if (!p->free) { busy = true; card |= p->card; } }
        FREE(g);
        // One that has the card says so as soon as it is told to end.
        const double t = service_clock() - begun;
        if (!busy || t > LEAVE_CARD || (!card && t > .25)) break;
        nanosleep(&(struct timespec){.tv_nsec = 5000000}, NULL);
    }
    if (!any) return "not in use";
    for (;;) {
        Proc *p = NULL;
        HOLD(g);
        for (Proc *q = g->all; q; q = q->next) if (q->card && q->free) p = q;
        if (p) p->free = false;
        bool left = false;
        for (const Proc *q = g->all; q; q = q->next) left |= q->card && q != p;
        FREE(g);
        if (!p) return left ? "still at work after 12 s" : "let go of";
        let_go(g, p);
    }
}
Guard *guard_open(const GuardSet *set) {
    size_t cap = 0;
    Mem m;
    mem_open(&m);
    Guard *g = mem_grow(&m, NULL, &cap, 1, sizeof *g);
    *g = (Guard){.set = *set};
    // The first five are what a process is started with: where nobody has them, none of ours may lie there.
    for (int f = 0; f < 5; f++) g->low[f] = fcntl(f, F_GETFD) < 0 ? open("/dev/null", O_RDWR | O_CLOEXEC) : -1;
    g->locks = memfd_create("relay-art-locks", MFD_CLOEXEC);
    if (!g->set.most) g->set.most = 1;
    if (g->locks < 0 || pthread_mutex_init(&g->lock, NULL) || pthread_cond_init(&g->back, NULL)) give_up("no lock to be had");
    g->m = m;
    g->s = service_open(&(ServiceSet){.shelf = set->shelf, .left = set->left, .most = g->set.most, .down = down, .rest = at_rest, .of = g});
    return g;
}
void guard_end(Guard *g) {
    HOLD(g);
    g->over = true;
    pthread_cond_broadcast(&g->back);
    // Whoever has one waits for its end itself, and sees it now.
    for (const Proc *p = g->all; p; p = p->next) if (!p->card || !p->free) kill(-p->pid, SIGKILL);
    FREE(g);
    for (Proc *p; (p = oldest(g, false, INFINITY));) let_go(g, p);
    for (int i = 0; i < 200; i++) {
        HOLD(g);
        const bool none = !g->many;
        FREE(g);
        if (none) break;
        nanosleep(&(struct timespec){.tv_nsec = 5000000}, NULL);
    }
}
void guard_close(Guard *g) {
    guard_end(g);
    service_close(g->s);
    close(g->locks);
    pthread_mutex_destroy(&g->lock);
    pthread_cond_destroy(&g->back);
    Mem m = g->m;                           // it stands in that itself
    mem_close(&m);
}
