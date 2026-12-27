// An asset made in a process of its own (built.h): whatever stops it, a place outside a list or a fault nobody foresaw, costs that asset and nothing
// of whoever asked for it. New here: the Rust makes all in one process (c/PLAN.md, "When there is no Rust to hold it against", 4).
//
// The program is started anew (posix_spawn) and never only copied (fork): it has none of the asker's threads, locks and open files. It is asked and
// answers over one socket pair, in the bytes of paint/shelf.h; what it says on its way down goes into a file in memory and is read when it is gone.
#define _GNU_SOURCE
#include "built/built.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#define FIRST_WORDS "relay-art: make one asset 1"
enum { MOST_SAID = 2000 };
extern char **environ;

static void text_put(Mem *m, Bytes *to, const char *p, size_t n) { shelf_list(m, to, p, n, 1); }
static bool text_next(Mem *m, ShelfRead *r, const char **p, size_t *n) {
    Bytes b;
    if (!SHELF_NEXT(m, r, b)) return false;
    *p = jot_word_of(m, (Text){(const char *)b.p, b.n});
    *n = b.n;
    return true;
}
static bool send_all(int to, const uint8_t *p, size_t n) {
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

// ---- the program's side
int built_work(int in, int out) {
    // Nobody waits for it once its asker is gone.
    prctl(PR_SET_PDEATHSIG, SIGKILL);
    Mem m;
    mem_open(&m);
    Bytes asked = {0}, said = {0};
    for (;;) {
        uint8_t *to = bytes_more(&m, &asked, 65536);
        ssize_t k = read(in, to, 65536);
        asked.n -= 65536 - (size_t)(k > 0 ? k : 0);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) break;
    }
    ShelfRead r = {asked.p, asked.n};
    const char *first, *file, *text, *root, *shelf;
    size_t n, len, root_n, shelf_n;
    uint64_t index;
    uint32_t threads;
    int end = 2;
    if (!text_next(&m, &r, &first, &n) || strcmp(first, FIRST_WORDS) || !text_next(&m, &r, &file, &n) || !text_next(&m, &r, &text, &len) || !text_next(&m, &r, &root, &root_n) || !text_next(&m, &r, &shelf, &shelf_n)
        || !SHELF_THAT(&r, index) || !SHELF_THAT(&r, threads) || r.n) { fputs("this is no asset to be made\n", stderr); goto over; }
    MakeTool *t = make_open(&(MakeSet){.threads = threads > 1024 ? 1024 : threads, .shelf = shelf_n ? shelf : NULL});
    BuiltRecipe recipe;
    MakeWrong wrong = {0};
    MakeNeeds needs;
    RSpan at = {0};
    Why why = NULL;
    const Built *b = NULL;
    make_needs(&needs, t, t->threads);
    if (!built_read(t, &m, file, text, len, &recipe, &wrong)) { why = wrong.message; at.line = wrong.line; at.col = wrong.col; }
    else if (index == UINT64_MAX) why = "";                // it was only to be run
    else if (index >= recipe.recipe->assets.n) why = "there is no such asset";
    else {
        why = make_files(&m, root_n ? root : NULL, &recipe.recipe->files, &needs.files, &at);
        if (!why) { make_cloths(&needs, &recipe.said); b = built_asset(t, &m, &recipe.recipe->assets.p[index], &needs, &at, &why); }
    }
    uint8_t ok = b != NULL;
    SHELF_ONE(&m, &said, ok);
    if (b) built_write(&m, &said, b);
    else { SHELF_ONE(&m, &said, at.line); SHELF_ONE(&m, &said, at.col); text_put(&m, &said, why, strlen(why)); }
    end = send_all(out, said.p, said.n) ? 0 : 1;
    make_needs_done(&needs);
    make_close(t);
over:
    mem_close(&m);
    return end;
}

// ---- the asker's side
static const char *how_ended(Mem *m, int status) {
    if (WIFSIGNALED(status)) return jot_fmt(m, "it was ended by signal %d (%s)", WTERMSIG(status), strsignal(WTERMSIG(status)));
    return jot_fmt(m, "it ended with %d and no answer", WEXITSTATUS(status));
}
/// The last it wrote, a line, without what is no text.
static const char *last_said(Mem *m, int from) {
    off_t n = lseek(from, 0, SEEK_END);
    if (n <= 0) return NULL;
    size_t many = n > MOST_SAID ? MOST_SAID : (size_t)n;
    Bytes b = {0};
    SIZED(m, b, many);
    ssize_t k = pread(from, b.p, many, n - (off_t)many);
    if (k <= 0) return NULL;
    Bytes o = {0};
    for (size_t i = 0; i < (size_t)k; i++) { uint8_t c = b.p[i]; if (c == '\n' || c == '\t') c = ' '; if (c >= 32 && c < 127) PUSH(m, o, c); }
    Text t = jot_trim((Text){(const char *)o.p, o.n});
    return t.n ? jot_word_of(m, t) : NULL;
}
/// Asks a program for one asset, or with UINT64_MAX for no more than a run of the recipe; `*said` is what it answered, whole. False: `*why`.
static bool asked(MakeTool *t, Mem *m, Mem *own, const char *name, const char *file, Text text, const char *root, uint64_t which, unsigned threads_, const BuiltHow *how, Bytes *said, const char **ended, Why *why) {
    int two[2] = {-1, -1}, told = memfd_create("relay-art-said", MFD_CLOEXEC);
    if (told < 0 || socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, two)) { *why = jot_fmt(m, "%s cannot be made: no process for it: %s", name, strerror(errno)); if (told >= 0) close(told); return false; }
    posix_spawn_file_actions_t acts;
    posix_spawnattr_t attr;
    if (posix_spawn_file_actions_init(&acts) || posix_spawnattr_init(&attr)) give_up("no process to be had");
    if (posix_spawn_file_actions_adddup2(&acts, two[1], 0) || posix_spawn_file_actions_adddup2(&acts, two[1], 1) || posix_spawn_file_actions_adddup2(&acts, told, 2)) give_up("no process to be had");
    // What the asker has heard and held back of signals is its own.
    sigset_t none, usual;
    sigemptyset(&none);
    sigemptyset(&usual);
    for (int s = 0; s < 4; s++) sigaddset(&usual, (const int[]){SIGTERM, SIGINT, SIGPIPE, SIGHUP}[s]);
    posix_spawnattr_setsigmask(&attr, &none);
    posix_spawnattr_setsigdefault(&attr, &usual);
    posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF);
    pid_t pid = 0;
    int e = posix_spawn(&pid, how->worker[0], &acts, &attr, (char *const *)(uintptr_t)how->worker, environ);
    posix_spawn_file_actions_destroy(&acts);
    posix_spawnattr_destroy(&attr);
    close(two[1]);
    if (e) { *why = jot_fmt(m, "%s cannot be made: %s: %s", name, how->worker[0], strerror(e)); close(two[0]); close(told); return false; }
    Bytes ask = {0};
    uint32_t threads = threads_;
    text_put(own, &ask, FIRST_WORDS, strlen(FIRST_WORDS));
    text_put(own, &ask, file, strlen(file));
    text_put(own, &ask, text.p, text.n);
    text_put(own, &ask, root ? root : "", root ? strlen(root) : 0);
    text_put(own, &ask, t->shelf.dir ? t->shelf.dir : "", t->shelf.dir ? strlen(t->shelf.dir) : 0);
    SHELF_ONE(own, &ask, which);
    SHELF_ONE(own, &ask, threads);
    bool left = false;
    if (send_all(two[0], ask.p, ask.n)) shutdown(two[0], SHUT_WR);
    for (;;) {
        enum { AT_ONCE = 1 << 20 };
        struct pollfd p = {.fd = two[0], .events = POLLIN};
        int n = poll(&p, 1, 200);
        if (how->go_on && !how->go_on(how->of)) { left = true; kill(pid, SIGKILL); break; }
        if (n < 0 && errno != EINTR) break;
        if (n <= 0) continue;
        uint8_t *to = bytes_more(own, said, AT_ONCE);
        ssize_t k = read(two[0], to, AT_ONCE);
        said->n -= AT_ONCE - (size_t)(k > 0 ? k : 0);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) break;
    }
    close(two[0]);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0) if (errno != EINTR) { status = 0; break; }
    if (left) *why = "it was stopped";
    else if (!WIFEXITED(status) || WEXITSTATUS(status)) {
        const char *last = last_said(m, told);
        *ended = last ? jot_fmt(m, "%s: %s", how_ended(m, status), last) : how_ended(m, status);
    }
    close(told);
    return !left && !*ended;
}
static Why stopped(Mem *m, const BuiltHow *how, const BuiltRecipe *r, const char *asset, const char *ended) {
    return how->stopped ? how->stopped(how->of, m, r, asset, ended) : jot_fmt(m, "making %s stopped the program that makes it: %s", asset ? asset : r->file, ended);
}
Why built_tried(MakeTool *t, Mem *m, const char *file, Text text, const BuiltHow *how) {
    Mem own;
    mem_open(&own);
    Bytes said = {0};
    const char *ended = NULL;
    Why why = NULL;
    BuiltRecipe r = {.file = file, .text = text};
    if (!asked(t, m, &own, file, file, text, NULL, UINT64_MAX, 1, how, &said, &ended, &why) && ended) why = stopped(m, how, &r, NULL, ended);
    mem_close(&own);
    return why;
}
const Built *built_apart(MakeTool *t, Mem *m, const BuiltRecipe *r, const char *root, const RAssetRecipe *a, size_t index, unsigned threads, const BuiltHow *how, RSpan *at, Why *why) {
    const char *name = jot_word_of(m, a->name), *ended = NULL, *w;
    const Built *out = NULL;
    Mem own;
    mem_open(&own);
    Bytes said = {0};
    uint8_t ok = 2;
    size_t n;
    *at = a->span;
    if (asked(t, m, &own, name, r->file, r->text, root, index, threads, how, &said, &ended, why)) {
        ShelfRead s = {said.p, said.n};
        if (!SHELF_THAT(&s, ok) || ok > 1) ended = "it ended well and gave no answer";
        else if (ok) {
            Built *b = NEW(m, Built, {0});
            RStuffs stuffs = stuff_worn(m, a->name, a->texture, &a->stuffs);
            if (built_back(m, s.p, s.n, &stuffs, t->threads, b)) out = b; else *why = jot_fmt(m, "making %s gave something that is no model", name);
        } else if (!SHELF_THAT(&s, at->line) || !SHELF_THAT(&s, at->col) || !text_next(m, &s, &w, &n)) *why = jot_fmt(m, "making %s gave no reason", name);
        else *why = w;
    }
    if (ended) *why = stopped(m, how, r, name, ended);
    mem_close(&own);
    return out;
}
