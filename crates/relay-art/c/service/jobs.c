// The calls that are being answered, whether anybody still waits for the answer, and what each makes: src/jobs.rs, now.rs, threads.rs. One whose
// client went away ends at the next place that asks (`service_goes_on`) instead of working for nobody while others wait.
#define _GNU_SOURCE
#include "service/in.h"
#include "gpu/gpu.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

double service_clock(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec * 1e-9; }
static int64_t since(double t) { double s = service_clock() - t; return s > 0. ? (int64_t)s : 0; }
#define HOLD(s) pthread_mutex_lock(&(s)->lock)
#define FREE(s) pthread_mutex_unlock(&(s)->lock)

static const char *word(Mem *m, const Tree *req, const char *key) { Text t; return jot_word(jot_get(req, key), &t) ? jot_word_of(m, t) : NULL; }
static const Tree *first(const Tree *req, const char *const *keys, size_t n) { for (size_t i = 0; i < n; i++) if (jot_get(req, keys[i])->kind == JSON_TEXT) return jot_get(req, keys[i]); return NULL; }
const char *service_file_of(const Tree *req) { const Tree *t = first(req, (const char *const[]){"recipe", "path"}, 2); return t ? t->text.p : NULL; }
bool service_is_work(const Tree *req) { const Tree *op = jot_get(req, "op"); return !(jot_is(op, "ping") || jot_is(op, "spec") || jot_is(op, "stats") || jot_is(op, "now")); }

// ---- calls
const char *service_call_of(Mem *m, const Tree *req) {
    const char *op = word(m, req, "op");
    const Tree *of = first(req, (const char *const[]){"recipe", "path", "a", "kind"}, 4);
    // Without white space behind it: a stone before it holds what is in front.
    return jot_word_of(m, jot_trim(jot_t(jot_fmt(m, ".%s %s", op ? op : "?", of ? jot_word_of(m, of->text) : "")))) + 1;
}
void service_begin(Service *s, ServiceJob *j, Mem *m, const Tree *req, int line) {
    const char *file = service_file_of(req), *root = word(m, req, "root");
    service_begin_of(s, j, m, service_call_of(m, req), file ? file : "", root ? root : "", line);
}
void service_begin_of(Service *s, ServiceJob *j, Mem *m, const char *of, const char *file, const char *root, int line) {
    *j = (ServiceJob){.of = jot_word_of(m, jot_t(of)), .file = jot_word_of(m, jot_t(file)), .root = jot_word_of(m, jot_t(root)), .begun = service_clock(), .line = line, .m = m};
    HOLD(s);
    j->before = s->last;
    if (s->last) s->last->after = j; else s->jobs = j;
    s->last = j;
    FREE(s);
}
void service_end(Service *s, ServiceJob *j) {
    HOLD(s);
    if (j->before) j->before->after = j->after; else s->jobs = j->after;
    if (j->after) j->after->before = j->before; else s->last = j->before;
    // One that was stopped has not said that what it made is over.
    for (size_t i = 0; i < s->doings.n; i++) if (s->doings.p[i].call == j) s->doings.p[i].id = 0;
    pthread_cond_broadcast(&s->ended);
    FREE(s);
}
bool service_goes_on(Service *s, const ServiceJob *j) { HOLD(s); bool on = !s->over && !s->nobody && (!j || j->gone == 0.); FREE(s); return on; }
void service_gone(Service *s, ServiceJob *j) { HOLD(s); if (j->gone == 0.) j->gone = service_clock(); FREE(s); }
void service_known_as(Service *s, ServiceJob *j, Text id) { HOLD(s); j->id = id; FREE(s); }
void service_at_work(Service *s, ServiceJob *j, long pid) { const size_t had = (size_t)service_resident_of(pid); HOLD(s); j->had = had; j->pid = pid; FREE(s); }
void service_nobody(Service *s, bool is) { HOLD(s); s->nobody = is; pthread_cond_broadcast(&s->ended); FREE(s); }
const char *service_why(Service *s, Mem *m, const ServiceJob *j) {
    HOLD(s);
    const char *why = j->why ? j->why : s->over ? s->why : NULL;
    if (why) why = jot_word_of(m, jot_t(why));
    FREE(s);
    return why;
}
Tree *service_ended(Mem *m, const char *why) {
    if (!why) why = "nobody waited for it any more";
    // For want of memory the same ask ends the same way.
    const bool want = jot_starts(jot_t(why), SERVICE_WANT);
    Tree *v = service_fail(m, want ? "ended %s" : "ended: %s. Nothing is wrong with the recipe: ask again", why), *e = want ? jot_there(v, "error") : NULL;
    if (e) jot_set(m, e, "fix", jot_words(m, jot_t("a smaller size=, fewer triangles or fewer pictures in one call, less of your own held beside it, or a larger limit")));
    jot_set(m, v, "ended", jot_words(m, jot_t(why)));
    return v;
}
Tree *service_others(Service *s, Mem *m, const char *root) {
    Tree *l = jot_list(m);
    HOLD(s);
    for (const ServiceJob *j = s->jobs; j; j = j->after) {
        if (!strcmp(j->root, root) || j->gone != 0.) continue;
        Tree *o = jot_object(m);
        jot_set(m, o, "call", jot_words(m, jot_t(j->of)));
        jot_set(m, o, "folder", jot_words(m, jot_t(j->root)));
        jot_set(m, o, "seconds", jot_whole(m, since(j->begun)));
        jot_push(m, l, o);
    }
    FREE(s);
    return l;
}
Tree *service_end_of(Service *s, Mem *m, const char *root, const char *why) {
    Tree *l = jot_list(m);
    HOLD(s);
    for (ServiceJob *j = s->jobs; j; j = j->after) {
        if (strcmp(j->root, root) || j->gone != 0.) continue;
        j->why = jot_word_of(j->m, jot_t(why));
        j->gone = service_clock();
        Tree *o = jot_object(m);
        jot_set(m, o, "call", jot_words(m, jot_t(j->of)));
        jot_set(m, o, "seconds", jot_whole(m, since(j->begun)));
        jot_push(m, l, o);
    }
    FREE(s);
    return l;
}
void service_because(Service *s, const char *why) { HOLD(s); if (!s->why) s->why = jot_word_of(&s->said, jot_t(why)); FREE(s); }
void service_fell(Service *s, size_t bytes) { HOLD(s); if (bytes > s->fell) s->fell = bytes; FREE(s); }
/// The most that one call held or holds: of those that were killed, and of those at work.
size_t service_largest(Service *s) {
    HOLD(s);
    size_t most_ = s->fell;
    for (const ServiceJob *j = s->jobs; j; j = j->after) { const size_t now = j->pid ? (size_t)service_resident_of(j->pid) : 0; if (now > most_) most_ = now; }
    FREE(s);
    return most_;
}
const char *service_rest(Service *s) {
    HOLD(s);
    s->over = true;
    FREE(s);
    // Of its own lock: a picture that is at work asks meanwhile whether it goes on.
    pthread_mutex_lock(&s->rests);
    if (!s->card) s->card = s->rest ? s->rest(s->of) : gpu_rest();
    const char *card = s->card;
    pthread_mutex_unlock(&s->rests);
    return card;
}
void service_over(Service *s, void (*tell)(void *of, int line, Text id, const Tree *answer), void *of) {
    // A program of the card whose code goes away while it runs is a fault of the whole card, the desktop's part of it too.
    service_rest(s);
    // Those that still wait are told, if their calls come to an end soon.
    for (int i = 0; i < 30; i++) {
        bool none = true;
        HOLD(s);
        for (const ServiceJob *j = s->jobs; j; j = j->after) none &= !j->file[0];
        FREE(s);
        if (none) break;
        nanosleep(&(struct timespec){.tv_nsec = 10000000}, NULL);
    }
    nanosleep(&(struct timespec){.tv_nsec = 10000000}, NULL);
    Mem m;
    mem_open(&m);
    HOLD(s);
    if (s->why && tell) { Tree *v = service_ended(&m, s->why); for (const ServiceJob *j = s->jobs; j; j = j->after) if (j->gone == 0. && j->line >= 0) tell(of, j->line, j->id, v); }
    FREE(s);
    mem_close(&m);
}
void service_leave_soon(Service *s) { HOLD(s); s->leaving = true; FREE(s); }
bool service_leaving(Service *s) { HOLD(s); bool is = s->leaving; FREE(s); return is; }
void service_stale(Service *s, bool is) { HOLD(s); s->stale = is; FREE(s); }
bool service_is_stale(Service *s) { HOLD(s); bool is = s->stale; FREE(s); return is; }

// ---- what is being made
uint64_t service_doing(Service *s, const ServiceJob *j, const char *file, const char *what) {
    size_t n = strlen(file), k = strlen(what);
    HOLD(s);
    // Its own two texts lie in one piece that the next one at this place takes over, so nothing grows with the calls that were.
    size_t at = 0;
    while (at < s->doings.n && s->doings.p[at].id) at++;
    if (at == s->doings.n) PUSH(&s->said, s->doings, (Doing){0});
    Doing *d = &AT(s->doings, at);
    if (n + k + 2 > d->room) { d->file = mem_grow(&s->said, d->file, &d->room, n + k + 2, 1); }
    d->what = d->file + n + 1;
    copy(d->file, file, n + 1);
    copy(d->what, what, k + 1);
    d->id = ++s->next;
    d->call = j;
    d->since = service_clock();
    uint64_t id = d->id;
    FREE(s);
    if (s->told) s->told(s->of, id, what);
    return id;
}
void service_done(Service *s, uint64_t id) { HOLD(s); for (size_t i = 0; i < s->doings.n; i++) if (s->doings.p[i].id == id) s->doings.p[i].id = 0; FREE(s); if (s->told) s->told(s->of, id, NULL); }
/// The next one begun before `under`, of a call or of a recipe (or of all).
static const Doing *before(const Service *s, uint64_t under, const ServiceJob *call, const char *file) {
    const Doing *best = NULL;
    for (size_t i = 0; i < s->doings.n; i++) {
        const Doing *d = &s->doings.p[i];
        if (!d->id || d->id >= under || (call && d->call != call) || (file && d->file[0] && strcmp(d->file, file))) continue;
        if (!best || d->id > best->id) best = d;
    }
    return best;
}
const char *service_now(Service *s, Mem *m, const char *file) {
    HOLD(s);
    const char *o = NULL;
    size_t many = 0;
    for (const Doing *d = before(s, UINT64_MAX, NULL, file); d; d = before(s, d->id, NULL, file), many++) {
        if (!many) o = jot_fmt(m, "%s (%.0f s)", d->what, (double)(float)(service_clock() - d->since));
        else if (many < 3) o = jot_fmt(m, "%s, %s", o, d->what);
    }
    if (many > 3) o = jot_fmt(m, "%s and %zu more", o, many - 3);
    if (!o && file && file[0]) {
        o = "the daemon knows of no such call any more; if this goes on, stop it and ask again";
        for (const ServiceJob *j = s->jobs; j; j = j->after) if (!strcmp(j->file, file)) o = "at work";
    }
    FREE(s);
    return o;
}
Tree *service_calls(Service *s, Mem *m) {
    Tree *l = jot_list(m);
    HOLD(s);
    for (const ServiceJob *j = s->jobs; j; j = j->after) {
        Tree *o = jot_object(m), *all = jot_list(m);
        jot_set(m, o, "call", jot_words(m, jot_t(j->of)));
        jot_set(m, o, "seconds", jot_whole(m, since(j->begun)));
        // Of many things done side by side the two begun last say most.
        for (const Doing *d = before(s, UINT64_MAX, j, NULL); d && all->n < 2; d = before(s, d->id, j, NULL)) jot_push(m, all, jot_say(m, "%s (%lld s)", d->what, (long long)since(d->since)));
        if (all->n) jot_set(m, o, "doing", all);
        if (j->gone != 0.) jot_set(m, o, "nobody_waits", jot_bool(m, true));
        jot_push(m, l, o);
    }
    FREE(s);
    return l;
}

const char *service_at(Service *s, Mem *m, const ServiceJob *j) {
    const char *o = NULL;
    int many = 0;
    HOLD(s);
    for (const Doing *d = before(s, UINT64_MAX, j, NULL); d && many < 2; d = before(s, d->id, j, NULL), many++) o = o ? jot_fmt(m, "%s, %s", o, d->what) : jot_word_of(m, jot_t(d->what));
    FREE(s);
    return o;
}

// ---- how many threads
/// The least of the quotas of the cgroup this runs in and of all above it; 0: there is none.
static unsigned quota(void) {
    char line[4000], path[4200], at[4096] = "";
    unsigned best = 0;
    FILE *f = fopen("/proc/self/cgroup", "rb");
    while (f && fgets(line, sizeof line, f)) if (!strncmp(line, "0::", 3)) {
        Text t = jot_trim(jot_t(line + 3));
        while (t.n && *t.p == '/') { t.p++; t.n--; }
        snprintf(at, sizeof at, "/sys/fs/cgroup%s%.*s", t.n ? "/" : "", TREE_T(t));
        break;
    }
    if (f) fclose(f);
    while (!strncmp(at, "/sys/fs/cgroup", 14)) {
        double most, period;
        snprintf(path, sizeof path, "%s/cpu.max", at);
        f = fopen(path, "rb");
        if (f && fscanf(f, "%lf %lf", &most, &period) == 2 && period > 0.) { double n = ceil(most / period); unsigned k = n < 1. ? 1 : n > 4096. ? 4096 : (unsigned)n; if (!best || k < best) best = k; }
        if (f) fclose(f);
        if (!at[14]) break;
        *strrchr(at, '/') = 0;
    }
    return best;
}
unsigned service_threads_here(void) {
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    const char *asked = getenv("RELAY_ART_THREADS");
    unsigned of = quota(), most = n > 0 && n < 4096 ? (unsigned)n : 1;
    char *end;
    unsigned long k = asked ? strtoul(asked, &end, 10) : 0;
    if (k && k < most && !jot_trim(jot_t(end)).n) most = (unsigned)k;
    return of && of < most ? of : most;
}
unsigned service_threads(Service *s) {
    if (s->threads) return s->threads;
    HOLD(s);
    if (!s->many || service_clock() - s->looked > 0.5) { s->many = service_threads_here(); s->looked = service_clock(); }
    unsigned out = s->many;
    FREE(s);
    return out;
}

// ---- turns
/// What the largest calls take at their most, a figure painted at 4096 px and drawn.
#define ONE ((size_t)2400 << 20)
/// What a process has in the machine's memory; with `all` those it started have theirs in it, and those they did. Where the kernel does not say which
/// they are only its own: then calls wait sooner.
static uint64_t resident_of(const char *who, int all_) {
    unsigned long long all, here = 0;
    char path[64];
    snprintf(path, sizeof path, "/proc/%s/statm", who);
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    if (fscanf(f, "%llu %llu", &all, &here) != 2) here = 0;
    fclose(f);
    uint64_t n = here * 4096;
    snprintf(path, sizeof path, "/proc/%s/task", who);
    DIR *d = all_ ? opendir(path) : NULL;
    for (const struct dirent *e; d && (e = readdir(d));) {
        char deeper[330], child[24];
        snprintf(deeper, sizeof deeper, "%s/%s/children", path, e->d_name);
        f = e->d_name[0] == '.' ? NULL : fopen(deeper, "rb");
        while (f && fscanf(f, "%23s", child) == 1) n += resident_of(child, all_ - 1);
        if (f) fclose(f);
    }
    if (d) closedir(d);
    return n;
}
uint64_t service_resident(void) { return resident_of("self", 3); }
uint64_t service_resident_of(long pid) { char who[24]; snprintf(who, sizeof who, "%ld", pid); return resident_of(who, 0); }
/// What a call may come to: a large one, unless it was asked before. Twice what it took then, for a line of its recipe was changed since.
static size_t need_of(const ServiceJob *j) { const size_t most_ = j->need * 2 + ((size_t)128 << 20); return j->need && j->need < ONE / 2 && most_ < ONE ? most_ : ONE; }
/// How many bytes `j` is short of beside those at work and what they may still come to.
static size_t short_of(const Service *s, const ServiceJob *j) {
    size_t more = 0;
    bool apart = false;
    for (const ServiceJob *k = s->jobs; k; k = k->after) {
        if (!k->in) continue;
        apart |= k->pid != 0;
        const size_t now = k->pid ? (size_t)service_resident_of(k->pid) : 0, took = now > k->had ? now - k->had : 0, need = need_of(k);
        more += need > took ? need - took : 0;
    }
    // All of them in this one process: what each took of it nobody can tell.
    const size_t held = apart ? 0 : (size_t)service_resident(), left = s->left();
    more = (more > held ? more - held : 0) + need_of(j);
    return more > left ? more - left : 0;
}
static void let_go(Service *s, size_t bytes, bool all) { kept_down(s, bytes, all); if (s->down) s->down(s->of, bytes, all); }
bool service_room(Service *s, ServiceJob *j) {
    uint64_t said = 0;
    bool given = false, on;
    HOLD(s);
    // The first always goes on. It holds nothing while it waits, so nobody can be waiting for it.
    while ((on = !s->over && !s->nobody && j->gone == 0.)) {
        size_t n = 0;
        for (const ServiceJob *k = s->jobs; k; k = k->after) n += k->in;
        const size_t less = n ? short_of(s, j) : 0;
        const bool many = s->most && n >= s->most;
        if (!less && !many) { j->in = true; break; }
        if (!given) {
            // What earlier calls left goes first, where that can make the room: letting go of a little helps nobody and is made again.
            FREE(s);
            if (less) let_go(s, less, true);
            said = service_doing(s, j, j->file, less ? "waits for its turn: there is not memory enough for one more call beside those at work" : "waits for its turn: as many calls are at work as may be at once");
            given = true;
            HOLD(s);
            continue;
        }
        struct timespec until;
        clock_gettime(CLOCK_MONOTONIC, &until);        // somebody may turn the wall's clock meanwhile
        until.tv_nsec += 500000000;
        if (until.tv_nsec >= 1000000000) { until.tv_nsec -= 1000000000; until.tv_sec++; }
        pthread_cond_clockwait(&s->ended, &s->lock, CLOCK_MONOTONIC, &until);
    }
    FREE(s);
    if (said) service_done(s, said);
    const size_t left = s->left(), need = need_of(j);
    if (on && left < need) let_go(s, need - left, false);
    return on;
}

// ---- one at a time
void service_lock(Service *s, int which) {
    pthread_mutex_lock(&s->locks[which]);
    struct flock l = {.l_type = F_WRLCK, .l_whence = SEEK_SET, .l_start = which, .l_len = 1};
    // A process that ends lets go of what it holds, however it ends.
    if (s->locks_in) while (fcntl(s->locks_in, F_SETLKW, &l) && errno == EINTR) { }
}
void service_unlock(Service *s, int which) {
    struct flock l = {.l_type = F_UNLCK, .l_whence = SEEK_SET, .l_start = which, .l_len = 1};
    if (s->locks_in) fcntl(s->locks_in, F_SETLK, &l);
    pthread_mutex_unlock(&s->locks[which]);
}
