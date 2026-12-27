// The calls that are being answered, whether anybody still waits for the answer, and what each makes: src/jobs.rs, now.rs, threads.rs. One whose
// client went away ends at the next place that asks (`service_goes_on`) instead of working for nobody while others wait.
#include "service/in.h"
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

/// How long a call nobody waits for may go on where nothing asks: after that a daemon with no other call ends itself.
#define LEFT 10.

double service_clock(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec * 1e-9; }
static int64_t since(double t) { double s = service_clock() - t; return s > 0. ? (int64_t)s : 0; }
#define HOLD(s) pthread_mutex_lock(&(s)->lock)
#define FREE(s) pthread_mutex_unlock(&(s)->lock)

static const char *word(Mem *m, const Tree *req, const char *key) { Text t; return tree_word(tree_get(req, key), &t) ? tree_word_of(m, t) : NULL; }
static const Tree *first(const Tree *req, const char *const *keys, size_t n) { for (size_t i = 0; i < n; i++) if (tree_get(req, keys[i])->kind == JSON_TEXT) return tree_get(req, keys[i]); return NULL; }
const char *service_file_of(const Tree *req) { const Tree *t = first(req, (const char *const[]){"recipe", "path"}, 2); return t ? t->text.p : NULL; }
bool service_is_work(const Tree *req) { const Tree *op = tree_get(req, "op"); return !(tree_is(op, "ping") || tree_is(op, "spec") || tree_is(op, "stats") || tree_is(op, "now")); }

// ---- calls
void service_begin(Service *s, ServiceJob *j, Mem *m, const Tree *req, int line) {
    const char *op = word(m, req, "op"), *file = service_file_of(req), *root = word(m, req, "root");
    const Tree *of = first(req, (const char *const[]){"recipe", "path", "a", "kind"}, 4);
    // Without white space behind it: a stone before it holds what is in front.
    Text t = tree_trim(tree_t(tree_fmt(m, ".%s %s", op ? op : "?", of ? tree_word_of(m, of->text) : "")));
    *j = (ServiceJob){.of = tree_word_of(m, t) + 1, .file = file ? tree_word_of(m, tree_t(file)) : "", .root = root ? root : "", .begun = service_clock(), .line = line, .m = m};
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
    FREE(s);
}
bool service_goes_on(Service *s, const ServiceJob *j) { HOLD(s); bool on = !s->over && (!j || j->gone == 0.); FREE(s); return on; }
Tree *service_ended(Mem *m, const char *why) {
    if (!why) why = "nobody waited for it any more";
    Tree *v = service_fail(m, "ended: %s. Nothing is wrong with the recipe: ask again", why);
    tree_set(m, v, "ended", tree_words(m, tree_t(why)));
    return v;
}
Tree *service_others(Service *s, Mem *m, const char *root) {
    Tree *l = tree_list(m);
    HOLD(s);
    for (const ServiceJob *j = s->jobs; j; j = j->after) {
        if (!strcmp(j->root, root) || j->gone != 0.) continue;
        Tree *o = tree_object(m);
        tree_set(m, o, "call", tree_words(m, tree_t(j->of)));
        tree_set(m, o, "folder", tree_words(m, tree_t(j->root)));
        tree_set(m, o, "seconds", tree_whole(m, since(j->begun)));
        tree_push(m, l, o);
    }
    FREE(s);
    return l;
}
Tree *service_end_of(Service *s, Mem *m, const char *root, const char *why) {
    Tree *l = tree_list(m);
    HOLD(s);
    for (ServiceJob *j = s->jobs; j; j = j->after) {
        if (strcmp(j->root, root) || j->gone != 0.) continue;
        j->why = tree_word_of(j->m, tree_t(why));
        j->gone = service_clock();
        Tree *o = tree_object(m);
        tree_set(m, o, "call", tree_words(m, tree_t(j->of)));
        tree_set(m, o, "seconds", tree_whole(m, since(j->begun)));
        tree_push(m, l, o);
    }
    FREE(s);
    return l;
}
void service_watch(Service *s) {
    HOLD(s);
    for (ServiceJob *j = s->jobs; j; j = j->after) {
        // One that only has no more to ask still waits.
        struct pollfd p = {.fd = j->line, .events = 0};
        if (j->gone == 0. && j->line >= 0 && poll(&p, 1, 0) > 0 && p.revents & (POLLHUP | POLLERR)) j->gone = service_clock();
    }
    FREE(s);
}
bool service_stuck(Service *s) {
    HOLD(s);
    bool is = s->jobs != NULL;
    for (const ServiceJob *j = s->jobs; j; j = j->after) is &= j->gone != 0. && service_clock() - j->gone > LEFT;
    FREE(s);
    return is;
}
void service_because(Service *s, const char *why) { HOLD(s); if (!s->why) s->why = tree_word_of(&s->said, tree_t(why)); FREE(s); }
void service_over(Service *s, void (*tell)(void *of, int line, const Tree *answer), void *of) {
    HOLD(s);
    s->over = true;
    FREE(s);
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
    if (s->why && tell) { Tree *v = service_ended(&m, s->why); for (const ServiceJob *j = s->jobs; j; j = j->after) if (j->gone == 0. && j->line >= 0) tell(of, j->line, v); }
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
    return id;
}
void service_done(Service *s, uint64_t id) { HOLD(s); for (size_t i = 0; i < s->doings.n; i++) if (s->doings.p[i].id == id) s->doings.p[i].id = 0; FREE(s); }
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
        if (!many) o = tree_fmt(m, "%s (%.0f s)", d->what, (double)(float)(service_clock() - d->since));
        else if (many < 3) o = tree_fmt(m, "%s, %s", o, d->what);
    }
    if (many > 3) o = tree_fmt(m, "%s and %zu more", o, many - 3);
    if (!o && file && file[0]) {
        o = "the daemon knows of no such call any more; if this goes on, stop it and ask again";
        for (const ServiceJob *j = s->jobs; j; j = j->after) if (!strcmp(j->file, file)) o = "at work";
    }
    FREE(s);
    return o;
}
Tree *service_calls(Service *s, Mem *m) {
    Tree *l = tree_list(m);
    HOLD(s);
    for (const ServiceJob *j = s->jobs; j; j = j->after) {
        Tree *o = tree_object(m), *all = tree_list(m);
        tree_set(m, o, "call", tree_words(m, tree_t(j->of)));
        tree_set(m, o, "seconds", tree_whole(m, since(j->begun)));
        // Of many things done side by side the two begun last say most.
        for (const Doing *d = before(s, UINT64_MAX, j, NULL); d && all->n < 2; d = before(s, d->id, j, NULL)) tree_push(m, all, tree_say(m, "%s (%lld s)", d->what, (long long)since(d->since)));
        if (all->n) tree_set(m, o, "doing", all);
        if (j->gone != 0.) tree_set(m, o, "nobody_waits", tree_bool(m, true));
        tree_push(m, l, o);
    }
    FREE(s);
    return l;
}

// ---- how many threads
/// The least of the quotas of the cgroup this runs in and of all above it; 0: there is none.
static unsigned quota(void) {
    char line[4000], path[4200], at[4096] = "";
    unsigned best = 0;
    FILE *f = fopen("/proc/self/cgroup", "rb");
    while (f && fgets(line, sizeof line, f)) if (!strncmp(line, "0::", 3)) {
        Text t = tree_trim(tree_t(line + 3));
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
unsigned service_threads(Service *s) {
    if (s->threads) return s->threads;
    HOLD(s);
    if (!s->many || service_clock() - s->looked > 0.5) {
        long n = sysconf(_SC_NPROCESSORS_ONLN);
        const char *asked = getenv("RELAY_ART_THREADS");
        unsigned of = quota(), most = n > 0 && n < 4096 ? (unsigned)n : 1;
        char *end;
        unsigned long k = asked ? strtoul(asked, &end, 10) : 0;
        if (k && k < most && !tree_trim(tree_t(end)).n) most = (unsigned)k;
        s->many = of && of < most ? of : most;
        s->looked = service_clock();
    }
    unsigned out = s->many;
    FREE(s);
    return out;
}
uint64_t service_resident(void) {
    unsigned long long all, here = 0;
    FILE *f = fopen("/proc/self/statm", "rb");
    if (!f) return 0;
    if (fscanf(f, "%llu %llu", &all, &here) != 2) here = 0;
    fclose(f);
    return here * 4096;
}
