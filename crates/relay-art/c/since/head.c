// The one part of since.h that starts a program: git, asked for a file as HEAD has it.
#define _GNU_SOURCE
#include "since/since.h"
#include "ask/look.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
extern char **environ;

static int64_t clock_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000; }
bool since_head(Mem *m, const char *root, const char *rel, Text *out, const char **why) {
    enum { LONG_MS = 10000 };
    const size_t most_ = 8u << 20;
    char *args[] = {(char[]){"git"}, (char[]){"-C"}, NULL, (char[]){"show"}, (char[]){"--no-textconv"}, NULL, NULL};
    int to[2], end = 0;
    pid_t child;
    Bytes b = {0}, at = {0}, name = {0};
    // Room of our own: whoever is started takes words that could be written to.
    const char *path = ask_say(m, "HEAD:./%s", rel);
    bytes_put(m, &at, root, strlen(root) + 1);
    bytes_put(m, &name, path, strlen(path) + 1);
    args[2] = (char *)&AT(at, 0);
    args[5] = (char *)&AT(name, 0);
    if (pipe2(to, O_CLOEXEC)) { *why = "git: no output"; return false; }
    posix_spawn_file_actions_t files;
    posix_spawn_file_actions_init(&files);
    posix_spawn_file_actions_addopen(&files, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_adddup2(&files, to[1], 1);
    posix_spawn_file_actions_addopen(&files, 2, "/dev/null", O_WRONLY, 0);
    int e = posix_spawnp(&child, "git", &files, NULL, args, environ);
    posix_spawn_file_actions_destroy(&files);
    close(to[1]);
    if (e) { close(to[0]); *why = ask_say(m, "git: %s (os error %d)", strerror(e), e); return false; }
    int64_t last = clock_ms() + LONG_MS;
    // One that never ends, as on a lost network disk, is stopped.
    for (;;) {
        struct pollfd p = {.fd = to[0], .events = POLLIN};
        int64_t left = last - clock_ms();
        if (left <= 0 || b.n >= most_) break;
        int got = poll(&p, 1, (int)left);
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) break;
        uint8_t some[4096];
        ssize_t n = read(to[0], some, most_ - b.n < sizeof some ? most_ - b.n : sizeof some);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        bytes_put(m, &b, some, (size_t)n);
    }
    close(to[0]);
    for (;;) {
        pid_t is = waitpid(child, &end, WNOHANG);
        if (is == child) break;
        if ((is < 0 && errno != EINTR) || clock_ms() > last) { kill(child, SIGKILL); waitpid(child, &end, 0); *why = "git did not answer"; return false; }
        nanosleep(&(struct timespec){.tv_nsec = 3000000}, NULL);
    }
    if (!WIFEXITED(end) || WEXITSTATUS(end)) { *why = ask_say(m, "git's HEAD has no %s: commit it once, or compare with a version kept here", rel); return false; }
    if (utf8_good(b.p, b.n) != b.n) { *why = ask_say(m, "%s in HEAD is not text", rel); return false; }
    *out = (Text){(const char *)b.p, b.n};
    return true;
}
