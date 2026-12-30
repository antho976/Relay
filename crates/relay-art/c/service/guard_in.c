// A process that answers asks, one at a time: the program's side of guard.h. What stops it leaves word on its stderr, which is a file in memory of the
// one that waits: what it said last, the signal, and where it was, as places `addr2line` reads.
#define _GNU_SOURCE
#include "service/guard.h"
#include "service/daemon.h"
#include "service/in.h"
#include "gpu/gpu.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <link.h>
#include <malloc.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <ucontext.h>
#include <unistd.h>

enum { LINE = 0, SAID = 2, NOTE = 3, LOCKS = 4 };

// ---- its fall. Nothing here but system calls and its own few variables: the rest of the program is no more to be trusted.
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#define OTHERS_TELL 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(memory_sanitizer) || __has_feature(thread_sanitizer)
#define OTHERS_TELL 1
#endif
#endif
#ifndef OTHERS_TELL
/// Where this program's own code lies. Written once, before there is a second thread.
static struct { uintptr_t bias, from, to; } code;
static volatile sig_atomic_t falling;
static int own_code(struct dl_phdr_info *i, size_t n, void *none) {
    (void)n;
    (void)none;
    code.bias = i->dlpi_addr;
    for (int k = 0; k < i->dlpi_phnum; k++) if (i->dlpi_phdr[k].p_type == PT_LOAD && i->dlpi_phdr[k].p_flags & PF_X) { code.from = i->dlpi_addr + i->dlpi_phdr[k].p_vaddr; code.to = code.from + i->dlpi_phdr[k].p_memsz; }
    return 1;                               // the first is the program itself
}
typedef struct { char b[1500]; size_t n; } LastWords;
static void word(LastWords *o, const char *w) { while (*w && o->n < sizeof o->b) o->b[o->n++] = *w++; }
static void number(LastWords *o, uintptr_t x, unsigned base) {
    char d[24];
    int n = 0;
    do { d[n++] = "0123456789abcdef"[x % base]; x /= base; } while (x);
    while (n && o->n < sizeof o->b) o->b[o->n++] = d[--n];
}
/// Whether `at` is where a call comes back to: that is what tells such a place on the stack from any other number.
static bool comes_back(uintptr_t at) {
    if (at < code.from + 8 || at >= code.to) return false;
    const uint8_t *p = (const uint8_t *)at;
    if (p[-5] == 0xe8) {
        const uintptr_t to = at + (uintptr_t)(intptr_t)(int32_t)((uint32_t)p[-4] | (uint32_t)p[-3] << 8 | (uint32_t)p[-2] << 16 | (uint32_t)p[-1] << 24);
        if (to >= code.from && to < code.to) return true;
    }
    for (int k = 2; k <= 7; k++) if (p[-k] == 0xff && (p[-k + 1] >> 3 & 7) == 2) return true;
    return false;
}
static void fell(int sig, siginfo_t *info, void *of) {
    // Two threads may fall over the same thing.
    if (falling) for (;;) pause();
    falling = 1;
    const ucontext_t *c = of;
    const uintptr_t at = (uintptr_t)c->uc_mcontext.gregs[REG_RIP];
    uintptr_t sp = (uintptr_t)c->uc_mcontext.gregs[REG_RSP], stack[512], last = 0;
    LastWords o = {.n = 0};
    word(&o, "\nsignal ");
    number(&o, (uintptr_t)sig, 10);
    if (sig != SIGABRT) { word(&o, " over address 0x"); number(&o, (uintptr_t)info->si_addr, 16); }
    word(&o, "\nwhere, the last first: addr2line -fpie relay-art");
    if (at >= code.from && at < code.to) { word(&o, " 0x"); number(&o, at - code.bias, 16); }
    // Every place on the stack a call comes back to; some are of calls that are over. Read by way of the kernel: past its end that says no.
    int many = 0;
    for (int k = 0; k < 64 && many < 60; k++) {
        struct iovec to = {stack, sizeof stack}, from = {(void *)sp, sizeof stack}; // NOLINT
        const ssize_t got = process_vm_readv(getpid(), &to, 1, &from, 1, 0);
        for (ssize_t i = 0; i < got / (ssize_t)sizeof *stack && many < 60; i++) if (stack[i] != last && comes_back(stack[i])) { last = stack[i]; word(&o, " 0x"); number(&o, stack[i] - 1 - code.bias, 16); many++; }
        if (got < (ssize_t)sizeof stack) break;
        sp += sizeof stack;
    }
    word(&o, "\n");
    (void)!write(SAID, o.b, o.n);
    // What it gave the graphics card ends in some hundredths of a second, if it may: a program taken away under that is a fault of the desktop's too.
    if (gpu_open()) nanosleep(&(struct timespec){.tv_nsec = 400000000}, NULL);
    // Nobody wants the whole of its memory on the disk; and then it ends by what it fell over.
    prctl(PR_SET_DUMPABLE, 0);
    signal(sig, SIG_DFL);
    sigset_t all;
    sigemptyset(&all);
    sigaddset(&all, sig);
    sigprocmask(SIG_UNBLOCK, &all, NULL);
    kill(getpid(), sig);
    for (;;) pause();
}
static void told_of(void) {
    static uint8_t room[1 << 16];           // a stack of its own: the usual one may be what ran out
    static const int OF[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT, SIGTRAP, SIGSYS};
    dl_iterate_phdr(own_code, NULL);
    sigaltstack(&(stack_t){.ss_sp = room, .ss_size = sizeof room}, NULL);
    struct sigaction a = {.sa_sigaction = fell, .sa_flags = SA_SIGINFO | SA_ONSTACK};
    sigfillset(&a.sa_mask);
    for (size_t i = 0; i < sizeof OF / sizeof *OF; i++) sigaction(OF[i], &a, NULL);
}
#else
static void told_of(void) { }               // the checkers tell more than this could
#endif

// ---- its asks
typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t more;
    bool has;
    GuardHead h;
    int file;
    Service *s;                             // NULL: an MCP server's
} Post;
/// What it has started and is at work still, a project's generator above all: each has a group of its own, so whoever ends this one does not end those.
static void children_end(void) {
    char path[330], child[24];
    DIR *d = opendir("/proc/self/task");
    for (const struct dirent *e; d && (e = readdir(d));) {
        snprintf(path, sizeof path, "/proc/self/task/%s/children", e->d_name);
        FILE *f = e->d_name[0] == '.' ? NULL : fopen(path, "rb");
        while (f && fscanf(f, "%23s", child) == 1) {
            const pid_t p = (pid_t)strtol(child, NULL, 10);
            // But for a daemon that an MCP server had to start: that agent was ended, and with it went what all the others waited for.
            if (p > 1 && !client_started(p) && kill(-p, SIGKILL)) kill(p, SIGKILL);
        }
        if (f) fclose(f);
    }
    if (d) closedir(d);
}
/// Hears what is asked while the ask before is still at work: that nobody waits for it, above all, and that nobody is there any more.
static void *hears(void *of) {
    Post *in = of;
    for (;;) {
        Mem m;
        GuardHead h;
        Text t[GUARD_TEXTS];
        int file;
        mem_open(&m);
        const int k = guard_hear(LINE, &m, &h, t, &file);
        mem_close(&m);
        // What the graphics card is at has to end first: its programs go with this one.
        if (k != 1) { if (in->s) service_nobody(in->s, true); children_end(); gpu_rest(); _exit(0); }
        if (h.kind == GUARD_LEAVE) {
            if (in->s) service_nobody(in->s, true);
            if (gpu_open()) guard_send(LINE, &(GuardHead){.kind = GUARD_CARD}, NULL, -1);
            continue;
        }
        // Said before it is looked at: from here on it is this ask that ends the process, if any does.
        guard_send(LINE, &(GuardHead){.kind = GUARD_HAS}, NULL, -1);
        if (in->s) service_nobody(in->s, false);
        pthread_mutex_lock(&in->lock);
        in->h = h;
        in->file = file;
        in->has = true;
        pthread_cond_signal(&in->more);
        pthread_mutex_unlock(&in->lock);
    }
}
/// The next one. What the last ones used goes back to the machine once nothing is asked for a while, and after a longer one what is held for the next too.
static int next_of(Post *in, GuardHead *h) {
    static const int PAUSES[] = {3, 100, 500};
    pthread_mutex_lock(&in->lock);
    for (size_t i = 0; !in->has; i++) {
        if (i >= 3) { pthread_cond_wait(&in->more, &in->lock); continue; }
        struct timespec until;
        clock_gettime(CLOCK_MONOTONIC, &until);
        until.tv_sec += PAUSES[i];
        int e = 0;
        while (!in->has && e != ETIMEDOUT) e = pthread_cond_clockwait(&in->more, &in->lock, CLOCK_MONOTONIC, &until);
        if (!in->has) { if (i > 1 && in->s) service_looks_down(in->s); else if (i && in->s) service_light(in->s, true); else { mem_rest(); malloc_trim(0); } }
    }
    in->has = false;
    *h = in->h;
    const int file = in->file;
    pthread_mutex_unlock(&in->lock);
    return file;
}
/// All of the line; false: it is no text.
static bool line_in(Mem *m, int file, bool whole, Text *out) {
    struct stat s;
    Bytes b = {0};
    if (fstat(file, &s)) return false;
    SIZED(m, b, (size_t)s.st_size);
    for (size_t at = 0; at < b.n;) {
        const ssize_t k = pread(file, b.p + at, b.n - at, (off_t)at);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) return false;
        at += (size_t)k;
    }
    if (whole && b.n && b.p[b.n - 1] == '\r') b.n--;
    *out = (Text){(const char *)b.p, b.n};
    return utf8_good(b.p, b.n) == b.n;
}
static void is(uint32_t what, uint64_t n, const Text t[GUARD_TEXTS]) { guard_send(LINE, &(GuardHead){.kind = GUARD_IS, .what = what, .n = {n & 1, n >> 1}}, t, -1); }
static void answered(Mem *m, Service *s, const Tree *a) {
    GuardHead h = {.kind = GUARD_ANSWER, .what = (jot_get(a, "ended")->kind == JSON_TEXT ? GUARD_ENDED : 0) | (gpu_open() ? GUARD_HELD : 0)};
    if (s) { pthread_mutex_lock(&s->kept_lock); for (int i = 0; i < 4; i++) h.n[i] = (uint64_t[]){s->entries, s->held, s->hits, s->misses}[i]; pthread_mutex_unlock(&s->kept_lock); }
    Text t = guard_text(m, a, (Text){"", 0});
    int file = guard_file(t.p, t.n);
    if (file < 0) { t = guard_text(m, service_fail(m, "the answer has no room in memory: %s", service_os(m, errno)), (Text){"", 0}); file = guard_file(t.p, t.n); }
    if (file < 0) give_up("no room in memory for an answer");
    guard_send(LINE, &h, NULL, file);
    close(file);
}
static const char *text_of(Mem *m, const Tree *t, const char *key) { Text x; return jot_word(jot_get(t, key), &x) ? jot_word_of(m, x) : NULL; }
/// What it is asked, of a line that was read. False: it was answered already.
static bool looked(Mem *m, Service *s, const char *shelf, const Tree *req) {
    Text t[GUARD_TEXTS], id = {"", 0};
    for (size_t i = 0; req->kind == JSON_OBJECT && i < req->n; i++) if (recipe_is(req->p[i].key, "id")) id = jot_text(m, req->p[i].is, false);
    if (id.n > GUARD_ID_LONG) { answered(m, s, service_fail(m, "an id of more than %d bytes", GUARD_ID_LONG)); return false; }
    const char *cache = text_of(m, req, "cache"), *root = text_of(m, req, "root"), *file = service_file_of(req);
    Text recipe;
    const Tree *op = jot_get(req, "op");
    if (jot_is(op, "shutdown")) {
        const Text none = {"null", 4};
        for (int i = 0; i < GUARD_TEXTS; i++) t[i] = (Text){"", 0};
        t[GUARD_ROOT] = jot_t(root ? root : "");
        t[GUARD_ID] = id.n ? id : none;
        is(jot_yes(jot_get(req, "force")) ? GUARD_FORCE : GUARD_STOP, 0, t);
        return false;
    }
    if (jot_is(op, "spec")) { answered(m, s, service_handle(s, m, req, -1)); return false; }
    const bool work = service_is_work(req);
    if (cache && *shelf && strcmp(cache, shelf) && work) {
        answered(m, s, service_fail(m, "this daemon keeps what it makes in %s, and this call wants it in %s: two caches do not mix. Unset RELAY_ART_SOCKET, and each cache folder has a daemon of its own; or give each a socket of its own", shelf, cache));
        return false;
    }
    const bool said = jot_word(jot_get(req, "recipe"), &recipe);
    t[GUARD_OF] = jot_t(service_call_of(m, req));
    t[GUARD_FILE] = work ? jot_t(file ? jot_word_of(m, jot_t(file)) : "") : said ? recipe : (Text){"", 0};
    t[GUARD_ROOT] = jot_t(root ? root : "");
    t[GUARD_ID] = id;
    is(work ? GUARD_CALL : jot_is(op, "ping") ? GUARD_PING : jot_is(op, "stats") ? GUARD_STATS : GUARD_NOW, said | (jot_is(op, "render") || jot_is(op, "look")) << 1, t);
    return true;
}
static void calls(Post *in, const char *shelf) {
    for (;;) {
        GuardHead h;
        const int file = next_of(in, &h);
        Mem m;
        mem_open(&m);
        Text t;
        JsonWrong w;
        const bool good = line_in(&m, file, h.what, &t);
        if (!good) is(GUARD_CLOSE, 0, NULL);
        else if (!jot_trim(t).n) is(GUARD_NOTHING, 0, NULL);
        else {
            Tree *req = jot_read(&m, t, &w);
            if (req && guard_trial) guard_trial(h.kind == GUARD_WORK ? "start" : "read", req);
            if (!req) answered(&m, in->s, service_fail(&m, "not JSON: %s at line %zu column %zu", w.why, w.line, w.column));
            else if (h.kind != GUARD_WORK) looked(&m, in->s, shelf, req);
            else {
                if (req->kind == JSON_OBJECT) jot_drop(req, "cache");
                answered(&m, in->s, service_handle(in->s, &m, req, -1));
            }
        }
        close(file);
        mem_close(&m);
        service_light(in->s, false);
    }
}
static void lines(Post *in, const char *root) {
    McpLine *of = NULL;
    Mem all;
    mem_open(&all);
    for (;;) {
        GuardHead h;
        const int file = next_of(in, &h);
        Mem m;
        mem_open(&m);
        Text t[GUARD_TEXTS] = {{"", 0}, {"", 0}, {"", 0}, {"", 0}}, line;
        if (!line_in(&m, file, false, &line)) is(GUARD_CLOSE, 0, NULL);
        else {
            const Tree *msg = mcp_read(&m, line, &t[GUARD_OF], &t[GUARD_ID]), *a = NULL;
            // Known before anything is done about it, so that whoever waits can say whose answer never came.
            is(GUARD_CALL, 0, t);
            if (msg && guard_trial) guard_trial("line", (Tree *)(uintptr_t)jot_get(jot_get(msg, "params"), "arguments"));
            if (msg) a = mcp_answer(&all, &of, &m, msg, root);
            if (a) answered(&m, NULL, a); else is(GUARD_NOTHING, 0, NULL);
        }
        close(file);
        mem_close(&m);
    }
}
static void told(void *of, uint64_t id, const char *what) {
    (void)of;
    const Text t[GUARD_TEXTS] = {jot_t(what ? what : ""), {"", 0}, {"", 0}, {"", 0}};
    guard_send(LINE, &(GuardHead){.kind = what ? GUARD_DOING : GUARD_DONE, .n = {id}}, t, -1);
}
int guard_work(int argc, char **argv) {
    struct stat s;
    // Not for whoever types it.
    if (argc < 2 || fstat(LINE, &s) || !S_ISSOCK(s.st_mode)) { fputs("asks: started by relay-art itself\n", stderr); return 2; }
#ifdef M_MMAP_THRESHOLD
    mallopt(M_MMAP_THRESHOLD, 1 << 20);
#endif
    told_of();
    for (int f = 0; f <= LOCKS; f++) if (f != 1 && f != 2) fcntl(f, F_SETFD, FD_CLOEXEC);
    // Where memory runs out this goes before the one that waits, and before what else the machine is at.
    const int adj = open("/proc/self/oom_score_adj", O_RDWR | O_CLOEXEC);
    char b[16] = {0};
    if (adj >= 0) {
        long n = read(adj, b, sizeof b - 1) > 0 ? strtol(b, NULL, 10) + 200 : 200;
        const int k = snprintf(b, sizeof b, "%ld", n > 1000 ? 1000 : n);
        (void)!pwrite(adj, b, (size_t)k, 0);
        close(adj);
    }
    Post in = {.file = -1};
    pthread_t t;
    const bool mcp = !strcmp(argv[0], "mcp");
    const char *shelf = argv[1];
    if (pthread_mutex_init(&in.lock, NULL) || pthread_cond_init(&in.more, NULL)) give_up("no lock to be had");
    if (!mcp) in.s = service_open(&(ServiceSet){.shelf = *shelf ? shelf : NULL, .keep = argc > 2 ? strtoull(argv[2], NULL, 10) : 0, .told = told, .locks = LOCKS, .note = NOTE});
    if (pthread_create(&t, NULL, hears, &in)) give_up("no thread to be had");
    if (mcp) lines(&in, argv[1]); else calls(&in, shelf);
    return 0;
}
