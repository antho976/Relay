// The calls, the daemon and what speaks to it, by themselves, for the tools that find memory errors and threads that clash (check.sh). Every
// folder and every socket is made with mkdtemp; no other daemon is spoken to.
//   test calls <n>       the calls as they are meant, then n of them spoilt: an answer each, and nothing written outside the folder
//   test side <n>        n calls at once, some that nobody waits for
//   test daemon <n>      a daemon, n spoilt lines over several connections, then it is told to end; a program it starts for an asset is stopped
//   test trim <n>        a folder of n files kept within a size
//   test worker | bang   what makes one asset for it; the same, but the second asset of a recipe stops it
// run: calls 700
// run: side 12
// run: daemon 300
// run: trim 60
// threads: side 8
// threads: daemon 60
#define _GNU_SOURCE
#include "service/daemon.h"
#include "service/in.h"
#include <dirent.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#define SAY(...) do { printf(__VA_ARGS__); fflush(stdout); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static const char CRATE_[] = "a = Asset(\"SM_Crate\")\na.box((.6, .4, .04), (0, 0, .02), \"Oak\")\na.done()\nb = Asset(\"SM_Pole\")\nb.lathe([(0, 0), (.02, 0), (.02, .3), (0, .3)], \"Steel\")\nb.texture({\"Steel\": tex.like(\"steel\")}, size=64)\nb.done(lods=[.5])\nput(\"SM_Crate\", (1, 0, 0))\nput(\"SM_Pole\", (1, 0, .04), 30)\n";
static const char *fmt3(Mem *m, const char *a, const char *b) { return tree_fmt(m, "%s/%s", a, b); }
static void put(const char *path, const void *p, size_t n) { Wrong w; if (!file_save(path, p, n, &w)) SAY("%s\n", w.why); }
/// A folder of this program's own with what the calls are about in it.
static const char *work_in(Mem *m, char dir[]) {
    if (!mkdtemp(dir)) SAY("no folder\n");
    const char *root = fmt3(m, dir, "work");
    Bytes b = {0};
    Wrong w;
    if (mkdir(root, 0777) || mkdir(fmt3(m, dir, "else"), 0777)) SAY("no folder\n");
    put(fmt3(m, root, "crate.star"), CRATE_, sizeof CRATE_ - 1);
    put(fmt3(m, root, "bad.star"), "a = Asset(\n", 11);
    if (!file_load(m, "../tests/whole/crate.glb", 1 << 24, &b, &w)) SAY("%s\n", w.why);
    put(fmt3(m, root, "crate.glb"), b.p, b.n);
    if (symlink("../else", fmt3(m, root, "link"))) SAY("no link\n");
    return root;
}
/// How many files are in it; `gone`: none any more, and only ever one of mkdtemp's.
static size_t walk(const char *dir, bool gone) {
    size_t n = 0;
    DIR *d = opendir(dir);
    if (!d) return 0;
    Mem m;
    mem_open(&m);
    for (struct dirent *e; (e = readdir(d));) {
        struct stat s;
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        const char *p = fmt3(&m, dir, e->d_name);
        if (lstat(p, &s)) continue;
        if (S_ISDIR(s.st_mode)) n += walk(p, gone); else { n++; if (gone) unlink(p); }
    }
    closedir(d);
    if (gone) rmdir(dir);
    mem_close(&m);
    return n;
}
static const char *const ASKED[] = {
    "{\"op\":\"build\",\"recipe\":\"crate.star\",\"root\":\"@\",\"id\":7}", "{\"op\":\"check\",\"path\":\"crate.glb\",\"root\":\"@\"}", "{\"op\":\"query\",\"recipe\":\"crate.star\",\"q\":{\"layout\":true},\"root\":\"@\"}",
    "{\"op\":\"query\",\"recipe\":\"crate.star\",\"q\":{\"clearance\":[\"SM_Crate\",\"SM_Pole\"]},\"root\":\"@\"}", "{\"op\":\"query\",\"recipe\":\"crate.star\",\"q\":{\"ray\":{\"from\":[1,0,9],\"dir\":[0,0,-1]}},\"root\":\"@\"}", "{\"op\":\"where\",\"recipe\":\"crate.star\",\"point\":[1,0,0.04],\"root\":\"@\"}",
    "{\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"out\",\"root\":\"@\"}", "{\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"game\",\"engine\":\"godot\",\"root\":\"@\"}", "{\"op\":\"show\",\"path\":\"crate.star\",\"title\":\"A crate\",\"pins\":[{\"at\":[0,0,1],\"text\":\"x\"}],\"root\":\"@\"}", "{\"op\":\"show\",\"path\":\"crate.glb\",\"root\":\"@\"}",
    "{\"op\":\"diff\",\"a\":\"crate.star\",\"b\":\"bad.star\",\"root\":\"@\"}", "{\"op\":\"spec\",\"topic\":\"show\"}", "{\"op\":\"stats\"}", "{\"op\":\"now\",\"recipe\":\"crate.star\"}", "{\"op\":\"ping\",\"id\":[1]}", "{\"op\":\"rig\",\"path\":\"crate.glb\",\"root\":\"@\"}",
};
enum { ALL = sizeof ASKED / sizeof *ASKED, WELL = 10 };
/// One of them with its folder in it, and spoilt `k` times.
static Text asked(Mem *m, uint32_t *s, size_t which, const char *root, uint32_t k) {
    static const char *const WORDS[] = {"../else", "link", "link/x.star", "/etc", ".", "..", "", "crate.star", "SM_Pole", "\\u0000", "\xC3\xBC", "1e99", "op", "root", "recipe", "path", "build", "show", "a", "\"", "\":[\"", "\",\"id\":\"", "bad.star", "crate.glb/x"};
    const char *q = ASKED[which], *at = strchr(q, '@');
    q = at ? tree_fmt(m, "%.*s%s%s", (int)(at - q), q, root, at + 1) : q;
    Bytes b = {0};
    for (const char *p = q; *p; p++) PUSH(m, b, (uint8_t)*p);
    while (k--) {
        size_t n = b.n, to = next(s) % (n + 1), end = to;
        const char *w = WORDS[next(s) % (sizeof WORDS / sizeof *WORDS)];
        if (next(s) % 3) {
            // A text or a number for another: more is read of one that is still JSON.
            size_t quotes = 0;
            for (size_t i = 0; i < n; i++) quotes += b.p[i] == '"';
            for (size_t i = 0, k_ = quotes > 1 ? next(s) % (quotes / 2) * 2 + 1 : SIZE_MAX, at_ = 0; i < n; i++) if (b.p[i] == '"' && ++at_ == k_) { to = i + 1; end = to; while (end < n && b.p[end] != '"') end++; break; }
        }
        Bytes o = {0};
        for (size_t i = 0; i < to; i++) PUSH(m, o, b.p[i]);
        for (; *w; w++) PUSH(m, o, (uint8_t)*w);
        for (size_t i = end; i < n; i++) PUSH(m, o, b.p[i]);
        b = o;
    }
    return (Text){(const char *)b.p, b.n};
}
static bool good(const Tree *a) { return a->kind == JSON_OBJECT && (tree_yes(tree_get(a, "ok")) || tree_get(tree_get(a, "error"), "message")->kind == JSON_TEXT); }
static void calls(int many) {
    char dir[] = "/tmp/art-service-XXXXXX";
    Mem m;
    uint32_t s = 41;
    size_t told = 0, refused = 0, none = 0;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    Service *v = service_open(&(ServiceSet){.threads = 2, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 20});
    for (int i = -ALL; i < many; i++) {
        Mem own;
        JsonWrong w;
        mem_open(&own);
        const size_t which = i < 0 ? (size_t)(i + ALL) : next(&s) % ALL;
        const Text t = asked(&own, &s, which, root, i < 0 ? 0 : 1 + next(&s) % 3);
        const Tree *q = tree_read(&own, t, &w);
        // Roots of its own making are for the comparison (tests/c_service.rs); here nothing is to be touched but this folder.
        Text r;
        const bool here = q && (!tree_word(tree_get(q, "root"), &r) || tree_starts(r, dir) || !r.n || r.p[0] != '/');
        if (!q || !here) none++;
        else {
            const Tree *a = service_handle(v, &own, q, -1);
            if (!good(a)) SAY("%.*s: no answer\n", TREE_T(t));
            if (i < 0 && which < WELL && !tree_yes(tree_get(a, "ok"))) SAY("%.*s: %.*s\n", TREE_T(t), TREE_T(tree_text(&own, a, false)));
            if (tree_yes(tree_get(a, "ok"))) told++; else refused++;
        }
        mem_close(&own);
    }
    service_close(v);
    if (walk(fmt3(&m, dir, "else"), false)) SAY("a call wrote where it may not\n");
    if (walk(root, false) < 10) SAY("nothing was written\n");
    walk(dir, true);
    mem_close(&m);
    printf("%zu answered, %zu refused, %zu no JSON or of another folder\n", told, refused, none);
}
typedef struct { Service *v; const char *root; int which, fd; bool ok; } One;
static void *one(void *of) {
    One *o = of;
    Mem m;
    JsonWrong w;
    uint32_t s = 1;
    mem_open(&m);
    const Tree *a = service_handle(o->v, &m, tree_read(&m, asked(&m, &s, (size_t)o->which % WELL, o->root, 0), &w), o->fd);
    o->ok = good(a) && (o->fd >= 0 || tree_yes(tree_get(a, "ok")));
    mem_close(&m);
    return NULL;
}
static void side(int many) {
    char dir[] = "/tmp/art-service-XXXXXX";
    static const char *const WORKS[] = {"/proc/self/exe", "worker", NULL};
    Mem m;
    LIST(One, Some);
    LIST(pthread_t, Threads);
    Some all = {0};
    Threads t = {0};
    mem_open(&m);
    const char *root = work_in(&m, dir);
    Service *v = service_open(&(ServiceSet){.threads = 2, .worker = many % 8 ? WORKS : NULL});
    SIZED(&m, all, (size_t)many);
    SIZED(&m, t, (size_t)many);
    for (int i = 0; i < many; i++) {
        int two[2] = {-1, -1};
        // Every third over a line whose other end is closed at once.
        if (i % 3 == 2) { if (socketpair(AF_UNIX, SOCK_STREAM, 0, two)) SAY("no line\n"); close(two[1]); }
        AT(all, i) = (One){v, root, i, two[0], false};
        if (pthread_create(&AT(t, i), NULL, one, &AT(all, i))) SAY("no thread\n");
    }
    for (int i = 0; i < 20; i++) {
        Mem own;
        mem_open(&own);
        service_watch(v);
        tree_text(&own, service_calls(v, &own), false);
        service_now(v, &own, i % 2 ? NULL : "crate.star");
        service_others(v, &own, "/nowhere");
        service_stuck(v);
        mem_close(&own);
        nanosleep(&(struct timespec){.tv_nsec = 3000000}, NULL);
    }
    for (int i = 0; i < many; i++) { pthread_join(AT(t, i), NULL); if (!AT(all, i).ok) SAY("call %d has no answer\n", i); if (AT(all, i).fd >= 0) close(AT(all, i).fd); }
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    printf("%d at once\n", many);
}

// ---- the daemon
static int line_to(const char *path) {
    struct sockaddr_un at = {.sun_family = AF_UNIX};
    snprintf(at.sun_path, sizeof at.sun_path, "%s", path);
    for (int i = 0; i < 1000; i++) {
        int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (!connect(fd, (struct sockaddr *)&at, sizeof at)) { setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &(struct timeval){.tv_sec = 100}, sizeof(struct timeval)); return fd; }
        close(fd);
        nanosleep(&(struct timespec){.tv_nsec = 10000000}, NULL);
    }
    SAY("no daemon at %s\n", path);
}
/// Lines until one with `id` in it is there; how many. -1: the line was closed.
static int until(Mem *m, int fd, const char *id, Text *last) {
    Bytes b = {0};
    size_t from = 0;
    for (int n = 0;;) {
        const uint8_t *end = b.n > from ? memchr(b.p + from, '\n', b.n - from) : NULL;
        if (end) {
            const Text t = {(const char *)b.p + from, (size_t)(end - b.p) - from};
            from += t.n + 1;
            n++;
            if (tree_find(t, id) != SIZE_MAX) { *last = t; return n; }
            continue;
        }
        uint8_t *to = bytes_more(m, &b, 4096);
        ssize_t k = recv(fd, to, 4096, 0);
        b.n -= 4096 - (size_t)(k > 0 ? k : 0);
        if (k < 0 && errno == EINTR) continue;
        if (k < 0) SAY("no answer: %s\n", strerror(errno));
        if (!k) return -1;
    }
}
static void tell(int fd, Text t) { while (t.n) { ssize_t k = send(fd, t.p, t.n, MSG_NOSIGNAL); if (k <= 0) break; t.p += k; t.n -= (size_t)k; } }
static void daemon_(int many) {
    char dir[] = "/tmp/art-service-XXXXXX";
    static const char *const BANGS[] = {"/proc/self/exe", "bang", NULL};
    Mem m;
    uint32_t s = 77;
    Text last;
    mem_open(&m);
    const char *root = work_in(&m, dir), *path = fmt3(&m, dir, "run/a.sock"), *shelf = fmt3(&m, dir, "shelf");
    fflush(stdout);
    const pid_t pid = fork();
    if (!pid) {
        prctl(PR_SET_PDEATHSIG, SIGKILL);
        const char *why = serve_start(&m, &(ServeSet){.socket = path, .idle = 60., .shelf = shelf, .worker = BANGS});
        printf("it does not serve: %s\n", why);
        _exit(3);
    }
    int fd = line_to(path), answers = 0, closed = 0;
    struct stat st;
    if (stat(path, &st) || (st.st_mode & 0777) != 0600) SAY("its socket is not its owner's alone\n");
    for (int i = 0; i < many; i++) {
        Mem own;
        mem_open(&own);
        Text t = asked(&own, &s, next(&s) % ALL, root, next(&s) % 4);
        if (i % 25 == 24) t = (Text){"\xFF\xFE", 2};
        // Another folder's root is asked about by the comparison, not here.
        if (tree_find(t, "\"root\":\"/") != SIZE_MAX && tree_find(t, dir) == SIZE_MAX) t = (Text){"[", 1};
        tell(fd, t);
        tell(fd, tree_t(tree_fmt(&own, "\n{\"op\":\"now\",\"recipe\":\"\",\"id\":\"n%d.\"}\n", i)));
        const int n = until(&own, fd, tree_fmt(&own, "\"n%d.\"", i), &last);
        if (n < 0) { closed++; close(fd); fd = line_to(path); } else answers += n;
        if (i % 9 == 8) { int more = line_to(path); tell(more, asked(&own, &s, 0, root, 0)); tell(more, tree_t("\n")); close(more); }
        mem_close(&own);
    }
    // The second asset of the recipe stops the program that makes it; the first is made, and the daemon goes on.
    put(fmt3(&m, root, "stops.star"), tree_fmt(&m, "%s# another\n", CRATE_), sizeof CRATE_ - 1 + 10);
    if (walk(fmt3(&m, shelf, "stopped"), true) == 0) SAY("what stopped a program was not kept\n");
    tell(fd, tree_t(tree_fmt(&m, "{\"op\":\"build\",\"recipe\":\"stops.star\",\"root\":\"%s\",\"id\":\"stops\"}\n", root)));
    if (until(&m, fd, "\"stops\"", &last) != 1 || tree_find(last, "making SM_Pole stopped the program that made it") == SIZE_MAX || tree_find(last, "a mistake made on purpose") == SIZE_MAX) SAY("one that stops is not told of: %.*s\n", TREE_T(last));
    // Those who went away had it stopped too.
    if (walk(fmt3(&m, shelf, "stopped"), false) < 2) SAY("its recipe is not kept\n");
    tell(fd, tree_t(tree_fmt(&m, "{\"op\":\"build\",\"recipe\":\"stops.star\",\"assets\":[\"SM_Crate\"],\"root\":\"%s\",\"id\":\"on\"}\n", root)));
    if (until(&m, fd, "\"on\"", &last) != 1 || tree_find(last, "\"ok\":true,\"ms\"") == SIZE_MAX) SAY("it does not go on: %.*s\n", TREE_T(last));
    tell(fd, tree_t("{\"op\":\"shutdown\",\"force\":true,\"id\":\"end\"}\n"));
    if (until(&m, fd, "\"end\"", &last) != 1) SAY("it does not say that it ends\n");
    int status = -1;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) { }
    if (status || !access(path, F_OK)) SAY("it ended with %d\n", status);
    close(fd);
    if (walk(fmt3(&m, dir, "else"), false)) SAY("a call wrote where it may not\n");
    walk(dir, true);
    mem_close(&m);
    if (answers < many || !closed) SAY("%d answers, %d closed\n", answers, closed);
    printf("%d lines, each answered or its line closed; it ended when it was told to\n", many);
}
static void trim(int many) {
    char dir[] = "/tmp/art-service-XXXXXX";
    if (!mkdtemp(dir)) SAY("no folder\n");
    Mem m;
    size_t gone;
    uint64_t freed;
    mem_open(&m);
    if (mkdir(fmt3(&m, dir, "a"), 0777)) SAY("no folder\n");
    for (int i = 0; i < many; i++) {
        const char *p = tree_fmt(&m, "%s/%s%d", dir, i % 2 ? "a/f" : "f", i);
        put(p, CRATE_, 100);
        if (utimes(p, (struct timeval[]){{.tv_sec = 1000 + i}, {.tv_sec = 1000 + i}})) SAY("no time\n");
    }
    put(fmt3(&m, dir, "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef.glb"), CRATE_, 50);
    put(fmt3(&m, dir, ".being-written"), CRATE_, 50);
    serve_trim(dir, 1000, &gone, &freed);
    if (gone != (size_t)many - 10 + 1 || freed != ((uint64_t)many - 10) * 100 + 50 || walk(dir, false) != 11) SAY("%zu gone, %llu bytes\n", gone, (unsigned long long)freed);
    if (access(tree_fmt(&m, "%s/a/f%d", dir, many - 1), F_OK)) SAY("the newest is gone\n");
    serve_trim(fmt3(&m, dir, "none"), 0, &gone, &freed);
    if (gone) SAY("something of nothing\n");
    walk(dir, true);
    mem_close(&m);
    printf("%d files, the ten newest left\n", many);
}
/// What makes assets, and stops at the second of a recipe as a mistake in it would.
static int bang(void) {
    int in = memfd_create("in", 0);
    uint8_t last[12] = {0}, b[65536];
    size_t held = 0;
    for (ssize_t n; (n = read(0, b, sizeof b)) > 0;) {
        // Which asset it is stands before the threads, at the end.
        for (ssize_t i = n > 12 ? n - 12 : 0; i < n; i++) { memmove(last, last + 1, 11); last[11] = b[i]; }
        held += (size_t)n;
        if (write(in, b, (size_t)n) != n) return 3;
    }
    uint64_t which;
    memcpy(&which, last, 8);
    if (held >= 12 && which == 1) give_up("a mistake made on purpose");
    lseek(in, 0, SEEK_SET);
    return built_work(in, 1);
}
int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "worker")) return built_work(0, 1);
    if (argc == 2 && !strcmp(argv[1], "bang")) return bang();
    if (argc != 3) return 2;
    if (!strcmp(argv[1], "calls")) calls(atoi(argv[2]));
    else if (!strcmp(argv[1], "side")) side(atoi(argv[2]));
    else if (!strcmp(argv[1], "daemon")) daemon_(atoi(argv[2]));
    else if (!strcmp(argv[1], "trim")) trim(atoi(argv[2]));
    else return 2;
    return 0;
}
