// The machine going wrong on purpose, for c/fuzz/faults.py: linked into the whole program with the linker's --wrap, so every call that our C and what
// others wrote for it makes comes through here first. No recipe and no file brings these about, so no random input ever tries what is behind them.
//
//   RELAY_FAULT=<kind>:<k>   the k-th place of that kind that is passed, over all processes of the run together, goes wrong:
//     none:0    nothing does; the places are only counted
//     full:k    the disk is full from there on: half of what is written still goes in, then ENOSPC, and no file and no folder can be made
//     one:k     that one call fails (EIO), all after it are well
//     kill:k    the process is ended there with SIGKILL, before the call; one that writes has written half
//     mem:k     that one ask for memory is told there is none; memout:k: every one from there on
//     fds:k     no more files may be open from there on (EMFILE)
//     short:k   nothing fails, but a read or a write does only a part each time, and is interrupted now and then: k is the seed
//   RELAY_FAULT_COUNT=<file>  where the counting is done (shared by all of them), eight bytes a kind: files, memory, opened
//   RELAY_FAULT_SAID=<file>   gets a line for what was made to fail
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>
#define REAL(ret, name, ...) ret __real_##name(__VA_ARGS__); ret __wrap_##name(__VA_ARGS__)
enum { NONE, FULL, ONE, KILL, MEM, MEMOUT, FDS, SHORT };
enum { FILES, MEMORY, OPENED, COUNTS };
static int kind;
static uint64_t at;
static _Atomic uint64_t *count, alone[COUNTS];
static _Atomic uint32_t dice;
static const char *said;
/// Before anything else of the program runs. Only system calls: nothing here may ask for memory itself.
__attribute__((constructor(101))) static void begun(void) {
    static const char *const KINDS[] = {"none:", "full:", "one:", "kill:", "mem:", "memout:", "fds:", "short:"};
    const char *how = getenv("RELAY_FAULT"), *file = getenv("RELAY_FAULT_COUNT");
    said = getenv("RELAY_FAULT_SAID");
    count = alone;
    for (int i = 0; how && i < 8; i++) if (!strncmp(how, KINDS[i], strlen(KINDS[i]))) { kind = i; at = strtoull(how + strlen(KINDS[i]), NULL, 10); }
    if (file) {
        const int f = (int)syscall(SYS_openat, AT_FDCWD, file, O_RDWR | O_CREAT | O_CLOEXEC, 0666);
        if (f < 0 || syscall(SYS_ftruncate, f, sizeof alone)) _exit(99);
        void *p = (void *)syscall(SYS_mmap, NULL, sizeof alone, PROT_READ | PROT_WRITE, MAP_SHARED, f, 0);
        if (p == MAP_FAILED) _exit(99);
        count = p;
        syscall(SYS_close, f);
    }
    atomic_store(&dice, (uint32_t)at * 2654435761u + 1);
}
static void tell(const char *what, const char *of) {
    if (!said) return;
    char b[600];
    const int n = snprintf(b, sizeof b, "%s %s\n", what, of ? of : ""), f = (int)syscall(SYS_openat, AT_FDCWD, said, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0666);
    if (f < 0) return;
    (void)!syscall(SYS_write, f, b, n < (int)sizeof b ? n : (int)sizeof b);
    syscall(SYS_close, f);
}
static const char *of_fd(int f, char *b, size_t n) {
    char at_[40];
    snprintf(at_, sizeof at_, "/proc/self/fd/%d", f);
    const long k = syscall(SYS_readlink, at_, b, n - 1);
    b[k > 0 ? k : 0] = 0;
    return b;
}
enum { WELL, FAILS, ENDS };
/// One place more where a file is changed.
static int passed(const char *what, const char *of) {
    const uint64_t k = atomic_fetch_add(&count[FILES], 1) + 1;
    if (kind == FULL && k >= at) { if (k == at) tell(what, of); errno = ENOSPC; return FAILS; }
    if (k != at || (kind != ONE && kind != KILL)) return WELL;
    tell(what, of);
    errno = EIO;
    return kind == KILL ? ENDS : FAILS;
}
_Noreturn static void end(void) { kill(getpid(), SIGKILL); for (;;) pause(); }
static uint32_t next(void) { uint32_t x = atomic_load(&dice), y; do y = x * 1664525u + 1013904223u; while (!atomic_compare_exchange_weak(&dice, &x, y)); return y >> 8; }
/// Whether it is a file on the disk, and not a pipe, a socket, one in memory, or what a program says.
static bool a_file(int f) {
    struct stat s;
    char b[300];
    return f > 2 && !fstat(f, &s) && S_ISREG(s.st_mode) && strncmp(of_fd(f, b, sizeof b), "/memfd:", 7) && strncmp(b, "/proc/", 6);
}

// ---- files
int __real_open(const char *path, int how, ...);
int __wrap_open(const char *path, int how, ...) {
    mode_t mode = 0;
    if (how & O_CREAT) { va_list a; va_start(a, how); mode = va_arg(a, mode_t); va_end(a); }
    const uint64_t k = atomic_fetch_add(&count[OPENED], 1) + 1;
    if (kind == FDS && k >= at) { if (k == at) tell("opened", path); errno = EMFILE; return -1; }
    if (how & O_CREAT) switch (passed("open", path)) { case FAILS: return -1; case ENDS: end(); default: ; }
    return __real_open(path, how, mode);
}
static ssize_t part_of(int f, const void *p, size_t n, off_t to, ssize_t (*put)(int, const void *, size_t, off_t)) {
    char b[300];
    if (!a_file(f)) return put(f, p, n, to);
    if (kind == SHORT) { if (next() % 4 == 0) { errno = EINTR; return -1; } return put(f, p, n > 1 ? 1 + next() % n : n, to); }
    switch (passed("write", of_fd(f, b, sizeof b))) {
        case WELL: return put(f, p, n, to);
        case ENDS: (void)!put(f, p, n / 2, to); end();
        default: ;
    }
    // A disk that is full takes what there is room for, and says so only at the next.
    const int e = errno;
    if (kind == FULL && n > 1 && next() % 2) return put(f, p, n / 2, to);
    errno = e;
    return -1;
}
REAL(ssize_t, write, int f, const void *p, size_t n);
static ssize_t plain(int f, const void *p, size_t n, off_t none) { (void)none; return __real_write(f, p, n); }
ssize_t __wrap_write(int f, const void *p, size_t n) { return part_of(f, p, n, 0, plain); }
ssize_t __real_pwrite(int f, const void *p, size_t n, off_t to);
ssize_t __wrap_pwrite(int f, const void *p, size_t n, off_t to) { return part_of(f, p, n, to, __real_pwrite); }
REAL(ssize_t, read, int f, void *p, size_t n);
ssize_t __wrap_read(int f, void *p, size_t n) {
    if (kind != SHORT || !a_file(f)) return __real_read(f, p, n);
    if (next() % 4 == 0) { errno = EINTR; return -1; }
    return __real_read(f, p, n > 1 ? 1 + next() % n : n);
}
#define CHANGE(what, of, call) switch (passed(what, of)) { case FAILS: return -1; case ENDS: end(); default: return call; }
REAL(int, fsync, int f);
int __wrap_fsync(int f) { char b[300]; CHANGE("fsync", of_fd(f, b, sizeof b), __real_fsync(f)) }
REAL(int, rename, const char *from, const char *to);
int __wrap_rename(const char *from, const char *to) {
    // A full disk still renames: that takes no room.
    if (kind == FULL) { atomic_fetch_add(&count[FILES], 1); return __real_rename(from, to); }
    CHANGE("rename", to, __real_rename(from, to))
}
REAL(int, mkdir, const char *path, mode_t mode);
int __wrap_mkdir(const char *path, mode_t mode) {
    struct stat s;
    if (!stat(path, &s)) return __real_mkdir(path, mode);
    CHANGE("mkdir", path, __real_mkdir(path, mode))
}
REAL(int, unlink, const char *path);
int __wrap_unlink(const char *path) {
    if (kind == FULL) return __real_unlink(path);
    CHANGE("unlink", path, __real_unlink(path))
}
REAL(int, ftruncate, int f, off_t n);
int __wrap_ftruncate(int f, off_t n) { char b[300]; if (!a_file(f)) return __real_ftruncate(f, n); CHANGE("ftruncate", of_fd(f, b, sizeof b), __real_ftruncate(f, n)) }

// ---- memory
static bool none_left(size_t n) {
    const uint64_t k = atomic_fetch_add(&count[MEMORY], 1) + 1;
    if (!(kind == MEM && k == at) && !(kind == MEMOUT && k >= at)) return false;
    if (k == at) { char b[40]; snprintf(b, sizeof b, "%zu bytes", n); tell("memory", b); }
    errno = ENOMEM;
    return true;
}
REAL(void *, malloc, size_t n);
void *__wrap_malloc(size_t n) { return none_left(n) ? NULL : __real_malloc(n); }
REAL(void *, calloc, size_t n, size_t of);
void *__wrap_calloc(size_t n, size_t of) { return none_left(n * of) ? NULL : __real_calloc(n, of); }
REAL(void *, realloc, void *p, size_t n);
void *__wrap_realloc(void *p, size_t n) { return none_left(n) ? NULL : __real_realloc(p, n); }
void *__real_mmap(void *p, size_t n, int may, int how, int f, off_t from);
void *__wrap_mmap(void *p, size_t n, int may, int how, int f, off_t from) { return how & MAP_ANONYMOUS && none_left(n) ? MAP_FAILED : __real_mmap(p, n, may, how, f, from); }
