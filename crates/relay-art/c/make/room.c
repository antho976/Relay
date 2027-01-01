// How much memory there is, and turns at what takes much of it: a picture painted at 4096 px holds over a gigabyte while it is painted.
// src/mem.rs, for the calls one tool is at.
#define _GNU_SOURCE
#include "make/in.h"
#include <errno.h>
#include <time.h>

/// The number a small file of the kernel's begins with, or stands behind `word` at the start of a line. False: none is there.
static bool number_in(const char *path, const char *word, uint64_t *out) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    char line[256];
    bool is = false;
    size_t n = strlen(word);
    while (!is && fgets(line, sizeof line, f)) if (!strncmp(line, word, n)) { char *end; errno = 0; *out = strtoull(line + n, &end, 10); is = end != line + n && !errno; if (!n) break; }
    fclose(f);
    return is;
}
MakeKilled make_killed(void) {
    MakeKilled o = {0};
    char at[4096] = "", path[4200], line[4000];
    FILE *f = fopen("/proc/self/cgroup", "rb");
    while (f && fgets(line, sizeof line, f)) if (!strncmp(line, "0::/", 4)) { line[strcspn(line, "\n")] = 0; snprintf(at, sizeof at, "/sys/fs/cgroup/%s", line + 4); break; }
    if (f) fclose(f);
    for (bool first = true; strlen(at) > 15; first = false) {
        uint64_t n;
        snprintf(path, sizeof path, "%s/memory.events", at);
        if (number_in(path, "oom_kill ", &n)) { if (first) o.own = n; o.above = n; o.is = true; }
        snprintf(path, sizeof path, "%s/memory.max", at);
        if (first && number_in(path, "", &n)) o.most = n;
        *strrchr(at, '/') = 0;
    }
    return o;
}
const char *make_ended_by(Mem *m, MakeKilled was, MakeKilled now) {
    static const char WHO[] = "a kill, a time limit such as `timeout`, or the end of the job or session it ran in";
    if (!was.is || !now.is) return make_say(m, "By whom is not known here: %s, or a job that ran out of memory", WHO);
    if (now.own > was.own) return make_say(m, "The kernel had stopped %llu of its job for lack of memory while it ran, for which systemd can end the whole job: a smaller texture size=, fewer at a time, or more room for the job", (unsigned long long)(now.own - was.own));
    if (now.above > was.above) return make_say(m, "While it ran the kernel stopped %llu for lack of memory, none of them in this job: whether that ended it is not known. Else %s", (unsigned long long)(now.above - was.above), WHO);
    return make_say(m, "The kernel stopped nothing for lack of memory while it ran, as far as can be read here: %s", WHO);
}
size_t make_left(void) {
    uint64_t kb = 0, out;
    if (!number_in("/proc/meminfo", "MemAvailable:", &kb) || kb > SIZE_MAX >> 10) return SIZE_MAX;
    out = kb << 10;
    char at[4096] = "/sys/fs/cgroup", path[4200], line[4000];
    FILE *f = fopen("/proc/self/cgroup", "rb");
    while (f && fgets(line, sizeof line, f)) if (!strncmp(line, "0::/", 4)) { line[strcspn(line, "\n")] = 0; if (line[4]) snprintf(at, sizeof at, "/sys/fs/cgroup/%s", line + 4); break; }
    if (f) fclose(f);
    while (!strncmp(at, "/sys/fs/cgroup", 14)) {
        uint64_t most_, now, files = 0;
        snprintf(path, sizeof path, "%s/memory.max", at);
        bool is = number_in(path, "", &most_);
        snprintf(path, sizeof path, "%s/memory.current", at);
        if (is && number_in(path, "", &now)) {
            // What it read of files counts for it, and goes when something else needs the room.
            snprintf(path, sizeof path, "%s/memory.stat", at);
            number_in(path, "file ", &files);
            now = now > files ? now - files : 0;
            uint64_t rest = most_ > now ? most_ - now : 0;
            if (rest < out) out = rest;
        }
        char *cut = strrchr(at, '/');
        *cut = 0;
    }
    return out > SIZE_MAX ? SIZE_MAX : (size_t)out;
}

unsigned make_at_once(unsigned threads, size_t each) {
    const size_t left = make_left() / each;
    return left >= threads ? threads : left > 1 ? (unsigned)left : 1;
}
double make_now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec * 1e-9; }
void make_turns(MakeTurns *t) { *t = (MakeTurns){0}; if (pthread_mutex_init(&t->lock, NULL) || pthread_cond_init(&t->free, NULL)) give_up("no lock to be had"); }
void make_turns_done(MakeTurns *t) { pthread_mutex_destroy(&t->lock); pthread_cond_destroy(&t->free); }
/// Waits until there is room for `bytes` more beside what other calls are at. A call never waits for itself, nor anyone when nobody else is
/// at work: what does not fit then would not fit later. No longer than `most`, seconds: whoever is before them may wait for something of theirs.
void make_turn(MakeTurns *t, const void *who, size_t bytes, size_t (*left)(void), double most_) {
    double from = make_now();
    pthread_mutex_lock(&t->lock);
    for (;;) {
        size_t theirs = 0;
        bool others = false;
        for (int i = 0; i < MAKE_AT_ONCE; i++) if (t->at[i].who) { theirs += t->at[i].bytes; others |= t->at[i].who != who; }
        // What the others took a moment ago is not all in use yet: as if none of it were.
        if (!others || make_now() - from >= most_) break;
        size_t l = left();
        if (l == SIZE_MAX || (theirs <= SIZE_MAX - bytes && theirs + bytes <= l / 4 * 3)) break;
        struct timespec until;
        clock_gettime(CLOCK_MONOTONIC, &until);        // not the wall's clock: turned back an hour, this would wait that hour
        until.tv_nsec += 500000000;
        if (until.tv_nsec >= 1000000000) { until.tv_nsec -= 1000000000; until.tv_sec++; }
        pthread_cond_clockwait(&t->free, &t->lock, CLOCK_MONOTONIC, &until);
    }
    // More at once than there are places for are not counted: they only wait for nobody.
    for (int i = 0; i < MAKE_AT_ONCE; i++) if (!t->at[i].who) { t->at[i].who = who; t->at[i].bytes = bytes; break; }
    pthread_mutex_unlock(&t->lock);
}
void make_turn_over(MakeTurns *t, const void *who, size_t bytes) {
    pthread_mutex_lock(&t->lock);
    for (int i = 0; i < MAKE_AT_ONCE; i++) if (t->at[i].who == who && t->at[i].bytes == bytes) { t->at[i].who = NULL; break; }
    pthread_cond_broadcast(&t->free);
    pthread_mutex_unlock(&t->lock);
}
