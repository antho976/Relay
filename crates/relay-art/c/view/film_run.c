// A film made by ffmpeg: it is started, given the frames, listened to, and what it wrote is read. `through` of src/video.rs.
#define _GNU_SOURCE
#include "ask/look.h"
#include "render/shoot.h"
#include "view/film.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

extern char **environ;
enum { LONGEST = 300, SAID = 4096 };

/// Gives it the frames and hears what it says, until it is done with both or its time is up.
static void feed(int to, int from, const FilmOf *f, double until, char said[SAID], size_t *n) {
    size_t frame = 0, at = 0, all = f->size[0] * f->size[1] * 3;
    while ((to >= 0 || from >= 0) && shoot_now() < until) {
        if (to >= 0 && (frame >= f->n || !all)) { close(to); to = -1; continue; }
        struct pollfd p[2] = {{.fd = to, .events = POLLOUT}, {.fd = from, .events = POLLIN}};
        if (poll(p, 2, 200) < 0 && errno != EINTR) break;
        if (to >= 0 && p[0].revents) {
            ssize_t put = write(to, f->frames[frame] + at, all - at);
            // It may stop reading when something is wrong; what it says then is told, not that the pipe broke.
            if (put < 0 && errno != EAGAIN && errno != EINTR) { close(to); to = -1; }
            if (put > 0) { at += (size_t)put; if (at == all) { at = 0; frame++; } }
        }
        if (from >= 0 && p[1].revents) {
            char more[SAID];
            ssize_t got = read(from, more, sizeof more);
            if (got == 0 || (got < 0 && errno != EAGAIN && errno != EINTR)) { close(from); from = -1; }
            for (ssize_t i = 0; i < got && *n + 1 < SAID; i++) said[(*n)++] = more[i];
        }
    }
    if (to >= 0) close(to);
    if (from >= 0) close(from);
    said[*n] = 0;
}
static bool ended_well(pid_t child, double until) {
    for (;;) {
        int s;
        pid_t is = waitpid(child, &s, WNOHANG);
        if (is == child) return WIFEXITED(s) && !WEXITSTATUS(s);
        if (is < 0 && errno != EINTR) return false;
        if (shoot_now() >= until) { kill(child, SIGKILL); while (waitpid(child, &s, 0) < 0 && errno == EINTR) {} return false; }
        nanosleep(&(struct timespec){0, 8000000}, NULL);
    }
}
/// The first line of what it said, no longer than 160 letters.
static const char *line(Mem *m, char *said, size_t n) {
    size_t end = 0, letters = 0;
    n = utf8_good((const uint8_t *)said, n);
    while (end < n && said[end] != '\n' && (letters < 160 || (said[end] & 0xc0) == 0x80)) { if ((said[end] & 0xc0) != 0x80) letters++; end++; }
    if (end && said[end - 1] == '\r') end--;
    return n ? ask_say(m, "%.*s", (int)end, said) : "it said nothing";
}
FilmCame film_run(void *of, Mem *m, const FilmOf *f, const char *codec, const char *const *how, const char *end, Bytes *out, const char **why) {
    const char *dir = of;
    char *name = NULL, said[SAID] = {0};
    size_t cap = 0, n = strlen(dir) + strlen(end) + 48, heard = 0;
    int to[2], from[2];
    name = mem_grow(m, NULL, &cap, n, 1);
    const char *form = ask_say(m, "%s/.film-%d-XXXXXX%s", dir, (int)getpid(), end);
    copy(name, form, strlen(form) + 1);
    int own = mkostemps(name, (int)strlen(end), O_CLOEXEC);
    if (own < 0) { *why = ask_say(m, "ffmpeg did not start (%s (os error %d))", strerror(errno), errno); return FILM_BAD; }
    close(own);
    if (pipe2(to, O_CLOEXEC)) { *why = "ffmpeg did not start (no pipe)"; unlink(name); return FILM_BAD; }
    if (pipe2(from, O_CLOEXEC)) { close(to[0]); close(to[1]); *why = "ffmpeg did not start (no pipe)"; unlink(name); return FILM_BAD; }
    FilmWords w = film_words(m, f, codec, how, end, name);
    posix_spawn_file_actions_t files;
    posix_spawn_file_actions_init(&files);
    posix_spawn_file_actions_adddup2(&files, to[0], 0);
    posix_spawn_file_actions_addopen(&files, 1, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_adddup2(&files, from[1], 2);
    // Whoever writes to one that stopped reading is told so, and not ended.
    sigset_t pipe_, was;
    sigemptyset(&pipe_);
    sigaddset(&pipe_, SIGPIPE);
    pthread_sigmask(SIG_BLOCK, &pipe_, &was);
    pid_t child;
    posix_spawnattr_t ways;
    posix_spawnattr_init(&ways);
    posix_spawnattr_setflags(&ways, POSIX_SPAWN_SETSIGMASK);
    posix_spawnattr_setsigmask(&ways, &was);
    LIST(char *, Args);
    Args args = {0};
    for (size_t i = 0; i < w.n; i++) { char *a = NULL; size_t c = 0; if (w.p[i]) { a = mem_grow(m, NULL, &c, strlen(w.p[i]) + 1, 1); copy(a, w.p[i], strlen(w.p[i]) + 1); } PUSH(m, args, a); }
    int e = posix_spawnp(&child, "ffmpeg", &files, &ways, &AT(args, 0), environ);
    posix_spawnattr_destroy(&ways);
    posix_spawn_file_actions_destroy(&files);
    close(to[0]);
    close(from[1]);
    FilmCame came = FILM_BAD;
    if (e) {
        close(to[1]);
        close(from[0]);
        if (e == ENOENT) came = FILM_NONE; else *why = ask_say(m, "ffmpeg did not start (%s (os error %d))", strerror(e), e);
    } else {
        double until = shoot_now() + (double)LONGEST;
        Wrong no;
        fcntl(to[1], F_SETFL, O_NONBLOCK);
        feed(to[1], from[0], f, until, said, &heard);
        bool good = ended_well(child, until);
        *out = (Bytes){0};
        if (good && file_load(m, name, (size_t)4 << 30, out, &no) && out->n) came = FILM_DONE;
        else *why = ask_say(m, "ffmpeg could not make it (%s)", line(m, said, heard));
    }
    const struct timespec now = {0, 0};
    while (sigtimedwait(&pipe_, NULL, &now) == SIGPIPE) {}
    pthread_sigmask(SIG_SETMASK, &was, NULL);
    unlink(name);
    return came;
}
