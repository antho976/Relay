// Between the one that waits and the processes at work (service/guard.h): a message as it comes over the socket, whatever its bytes are; a message sent and
// heard again; and the lines of a pipe. The first byte says which.
#include "fuzz/fuzz.h"
#include "file/bytes.h"
#include "file/json.h"
#include "service/guard.h"
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
static void two(int s[2]) { if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, s)) give_up("no socket"); }
static void looked(const GuardHead *h, const Text t[GUARD_TEXTS]) {
    fuzz_look(h, sizeof *h);
    for (int i = 0; i < GUARD_TEXTS; i++) { fuzz_look(t[i].p, t[i].n + 1); if (t[i].p[t[i].n]) give_up("a text without an end behind it"); if (utf8_good((const uint8_t *)t[i].p, t[i].n) != t[i].n) give_up("a text that is none"); }
}
/// As it comes; every other time with a file, which is let go of when the message is none.
static void heard(Mem *m, const uint8_t *p, size_t n) {
    int s[2], file;
    GuardHead h;
    Text t[GUARD_TEXTS];
    if (!n) return;
    two(s);
    if (send(s[0], p, n, MSG_DONTWAIT) == (ssize_t)n) {
        const int is = guard_hear(s[1], m, &h, t, &file);
        if (is == 1) looked(&h, t);
        if (!is || file >= 0) give_up("a message that is no end, and no file came with it");
    }
    close(s[0]);
    if (guard_hear(s[1], m, &h, t, &file)) give_up("the other side is gone and that is not said");
    close(s[1]);
}
/// What is said is what is heard, cut where it is longer than it may be and never within a letter.
static void said(Mem *m, const uint8_t *p, size_t n) {
    static const size_t MOST[GUARD_TEXTS] = {GUARD_LONG, GUARD_LONG, GUARD_LONG, GUARD_ID_LONG};
    if (n < 6) return;
    int s[2], file;
    GuardHead h = {.kind = p[0], .what = p[1], .n = {p[2], p[3]}}, b;
    Text t[GUARD_TEXTS], o[GUARD_TEXTS];
    const size_t many = p[4] % 7 * 1500 + 1, with = p[5] % 2;
    p += 6; n -= 6;
    n = utf8_good(p, n);
    for (int i = 0; i < GUARD_TEXTS; i++) {
        const size_t from = n * (size_t)i / GUARD_TEXTS, end = n * (size_t)(i + 1) / GUARD_TEXTS;
        Bytes x = {0};
        if (utf8_good(p + from, end - from) == end - from) for (size_t k = 0; k < (i == (int)(many % GUARD_TEXTS) ? many : 1); k++) bytes_put(m, &x, p + from, end - from);
        t[i] = (Text){(const char *)x.p, x.n};
    }
    two(s);
    const int f = with ? guard_file("x", 1) : -1;
    if (!guard_send(s[0], &h, t, f)) give_up("not sent");
    if (guard_hear(s[1], m, &b, o, &file) != 1) give_up("sent and not heard");
    looked(&b, o);
    if (b.kind != h.kind || b.what != h.what || memcmp(b.n, h.n, sizeof h.n) || (file >= 0) != with) give_up("another message than was sent");
    for (int i = 0; i < GUARD_TEXTS; i++) {
        const size_t is = t[i].n > MOST[i] ? utf8_good((const uint8_t *)t[i].p, MOST[i]) : t[i].n;
        if (o[i].n != is || (is && memcmp(o[i].p, t[i].p, is))) give_up("another text than was sent");
    }
    if (f >= 0) close(f);
    if (file >= 0) close(file);
    close(s[0]);
    close(s[1]);
}
/// Each line of a pipe is a file with just its bytes, and none is made of an empty one.
static void lines(const uint8_t *p, size_t n) {
    static GuardLines l;
    static uint8_t b[1 << 17];
    if (n > sizeof b) return;
    int f[2], line;
    bool whole;
    if (pipe(f)) give_up("no pipe");
    size_t at = 0;
    if (n && write(f[1], p, n) != (ssize_t)n) give_up("the pipe is full");
    close(f[1]);
    l.fd = f[0];
    l.at = l.n = 0;
    for (int is; (is = guard_line(&l, &line, &whole));) {
        struct stat s;
        if (is < 0) give_up("no room for a line");
        while (at < n && p[at] == '\n') at++;
        const uint8_t *end = at < n ? memchr(p + at, '\n', n - at) : NULL;
        const size_t k = end ? (size_t)(end - p) - at : n - at;
        if (!k || whole != (end != NULL) || fstat(line, &s) || (size_t)s.st_size != k || pread(line, b, k, 0) != (ssize_t)k || memcmp(b, p + at, k)) give_up("another line than was written");
        close(line);
        at += k + whole;
    }
    while (at < n && p[at] == '\n') at++;
    if (at < n) give_up("a line that was not read");
    close(f[0]);
}
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) {
    // Now and then a message whose lengths are those of what follows.
    if ((!n || seed % 5 == 0) && most_ > sizeof(GuardHead) + 1) {
        GuardHead h = {.kind = 1 + seed / 5 % 9, .what = seed / 45 % 3};
        size_t left = n > 1 + sizeof h ? n - 1 - sizeof h : 0;
        for (int i = 0; i < GUARD_TEXTS; i++) { h.len[i] = i + 1 < GUARD_TEXTS ? (uint32_t)(left / 3) : (uint32_t)left; left -= h.len[i]; }
        p[0] = 0;
        memcpy(p + 1, &h, sizeof h);
        if (n < 1 + sizeof h) n = 1 + sizeof h;
        if (seed % 3) return n;
    }
    return LLVMFuzzerMutate(p, n, most_);
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (!n) return 0;
    Mem m;
    mem_open(&m);
    switch (p[0] % 3) { case 0: heard(&m, p + 1, n - 1); break; case 1: said(&m, p + 1, n - 1); break; default: lines(p + 1, n - 1); }
    mem_close(&m);
    return 0;
}
