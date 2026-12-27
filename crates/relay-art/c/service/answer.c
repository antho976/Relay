// One request answered: src/service.rs, `handle` and `answer`. Who may ask, what is asked, and which part answers.
#include "service/in.h"
#include <malloc.h>
#include <unistd.h>

static const struct { const char *op; Tree *(*by)(Ask *a); } CALLS[] = {
    {"build", op_build}, {"check", op_check}, {"query", op_query}, {"where", op_where}, {"view", op_later}, {"export", op_export}, {"diff", op_diff}, {"rig", op_later}, {"film", op_later}, {"convert", op_later}, {"render", op_later},
    {"effect", op_later}, {"grain", op_later}, {"match", op_later}, {"trace", op_later}, {"review", op_later}, {"brief", op_later}, {"snap", op_later}, {"show", op_show},
};

Service *service_open(const ServiceSet *set) {
    size_t cap = 0;
    Mem said;
    mem_open(&said);
    Service *s = mem_grow(&said, NULL, &cap, 1, sizeof *s);
    *s = (Service){.threads = set->threads, .worker = set->worker, .keep = set->keep ? set->keep : (size_t)256 << 20, .started = service_clock()};
    if (set->shelf) s->shelf = tree_word_of(&said, tree_t(set->shelf));
    if (pthread_mutex_init(&s->lock, NULL) || pthread_mutex_init(&s->kept_lock, NULL) || pthread_mutex_init(&s->records, NULL) || pthread_mutex_init(&s->shows, NULL)) give_up("no lock to be had");
    s->said = said;
    return s;
}
void service_close(Service *s) {
    for (size_t i = 0; i < IDLE_TOOLS; i++) if (s->idle[i].t) make_close(s->idle[i].t);
    for (KeptThing *k = s->kept, *next; k; k = next) { next = k->after; Mem own = k->mem; mem_close(&own); }
    pthread_mutex_destroy(&s->lock);
    pthread_mutex_destroy(&s->kept_lock);
    pthread_mutex_destroy(&s->records);
    pthread_mutex_destroy(&s->shows);
    Mem said = s->said;                     // it stands in that itself
    mem_close(&said);
}
/// A tool makes one recipe at a time, so each call has its own; a few that nobody works with are kept.
static MakeTool *take(Service *s, unsigned threads) {
    MakeTool *t = NULL;
    pthread_mutex_lock(&s->lock);
    for (size_t i = 0; i < IDLE_TOOLS && !t; i++) if (s->idle[i].t && s->idle[i].threads == threads) { t = s->idle[i].t; s->idle[i].t = NULL; }
    pthread_mutex_unlock(&s->lock);
    return t ? t : make_open(&(MakeSet){.threads = threads, .shelf = s->shelf});
}
static void give(Service *s, MakeTool *t, unsigned threads) {
    pthread_mutex_lock(&s->lock);
    size_t i = 0;
    while (i < IDLE_TOOLS && s->idle[i].t) i++;
    MakeTool *old = NULL;
    if (i == IDLE_TOOLS) { i = 0; old = s->idle[0].t; }
    s->idle[i].t = t;
    s->idle[i].threads = threads;
    pthread_mutex_unlock(&s->lock);
    if (old) make_close(old);
}

static Tree *stats(Service *s, Mem *m) {
    Tree *v = tree_object(m), *kept = tree_object(m), *parts = tree_object(m), *assets = tree_object(m);
    pthread_mutex_lock(&s->kept_lock);
    size_t n[4] = {s->entries, s->held, s->hits, s->misses};
    pthread_mutex_unlock(&s->kept_lock);
    tree_set(m, v, "uptime_s", tree_whole(m, (int64_t)(service_clock() - s->started)));
    tree_set(m, v, "memory_mb", tree_whole(m, (int64_t)(service_resident() >> 20)));
    struct mallinfo2 i = mallinfo2();
    tree_set(m, kept, "things", tree_whole(m, (int64_t)n[0]));
    tree_set(m, kept, "in_use_mb", tree_whole(m, (int64_t)((i.hblkhd + i.uordblks) >> 20)));
    tree_set(m, v, "kept", kept);
    tree_set(m, v, "calls", service_calls(s, m));
    // Parts are not kept by themselves here: an asset is kept whole.
    static const char *const OF[] = {"entries", "bytes", "hits", "misses"};
    for (int k = 0; k < 4; k++) { tree_set(m, parts, OF[k], tree_whole(m, 0)); tree_set(m, assets, OF[k], tree_whole(m, (int64_t)n[k])); }
    tree_set(m, v, "parts", parts);
    tree_set(m, v, "assets", assets);
    tree_set(m, v, "threads", tree_whole(m, service_threads(s)));
    return v;
}
static Tree *of_the_daemon(Service *s, Mem *m, const Tree *req, const char *op) {
    Tree *v = tree_object(m);
    Text t;
    if (!strcmp(op, "stats")) return stats(s, m);
    if (!strcmp(op, "spec")) {
        Text name = {"", 0};
        tree_word(tree_get(req, "topic"), &name);
        tree_set(m, v, "text", told_topic(name, &t) ? tree_words(m, t) : tree_say(m, "no such topic; ask for %.*s", TREE_T(told_topics())));
    } else if (!strcmp(op, "now")) {
        const char *file = tree_word(tree_get(req, "recipe"), &t) ? tree_word_of(m, t) : NULL, *now = service_now(s, m, file);
        tree_set(m, v, "gb", tree_real(m, round((double)service_resident() / 1e8) / 10.));
        tree_set(m, v, "now", now ? tree_words(m, tree_t(now)) : tree_null(m));
    } else {
        tree_set(m, v, "pong", tree_bool(m, true));
        tree_set(m, v, "pid", tree_whole(m, getpid()));
        tree_set(m, v, "version", tree_words(m, tree_t(TOLD_VERSION)));
        tree_set(m, v, "engine", tree_words(m, tree_t(TOLD_ENGINE)));
        tree_set(m, v, "stale", tree_bool(m, service_is_stale(s)));
    }
    return v;
}
static Tree *work(Ask *a, const char *op) {
    const Tree *root = tree_get(a->req, "root");
    Text t;
    if (!tree_word(root, &t)) return WRONG(a, "every call names its worktree: root");
    if (!t.n || t.p[0] != '/') return WRONG(a, "root must be an absolute path");
    a->root = tree_word_of(a->m, t);
    // A path ends at a zero for the machine: this one would be another there, so it is none.
    const bool cut = memchr(t.p, 0, t.n);
    if (!ask_may_use(a->m, cut ? "" : a->root, a->req)) return WRONG(a, "%s is outside the write roots this session may change; relay-art reads and writes only inside them", a->root);
    if ((a->wrong = ask_wrong(a, op))) return NULL;
    size_t i = 0;
    while (i < sizeof CALLS / sizeof *CALLS && strcmp(CALLS[i].op, op)) i++;
    if (i == sizeof CALLS / sizeof *CALLS) return WRONG(a, "no call named %s; calls are spec, build, check, query, where, view, diff, export, rig, film, convert, render, effect, match, trace, review, brief, snap, show, grain, stats", tree_quoted(a->m, tree_t(op)));
    if (cut) return WRONG(a, "root %s: file name contained an unexpected NUL byte", a->root);
    unsigned threads = service_threads(a->s);
    a->tool = take(a->s, threads);
    Tree *v = CALLS[i].by(a);
    if (v && (!strcmp(op, "build") || !strcmp(op, "export"))) op_shown_again(a, v);
    give(a->s, a->tool, threads);
    a->tool = NULL;
    return v;
}
Tree *service_handle(Service *s, Mem *m, const Tree *req, int line) {
    double begun = service_clock();
    Text t;
    const char *op = tree_word(tree_get(req, "op"), &t) ? tree_word_of(m, t) : "";
    Tree *v;
    if (!service_is_work(req)) v = of_the_daemon(s, m, req, op);
    else {
        ServiceJob job;
        service_begin(s, &job, m, req, line);
        Ask a = {.s = s, .m = m, .req = req, .job = &job};
        v = work(&a, op);
        const bool done = v != NULL;
        if (!v) v = a.wrong;
        if (!v) v = service_fail(m, "nothing was answered");
        // Whatever became of it on its way here: a call that was to end did not fail. It is told so and no more, as the Rust has it.
        if (!done && !service_goes_on(s, &job)) {
            pthread_mutex_lock(&s->lock);
            const char *why = job.why ? job.why : s->over && s->why ? tree_word_of(m, tree_t(s->why)) : NULL;
            pthread_mutex_unlock(&s->lock);
            v = service_ended(m, why);
            service_end(s, &job);
            return v;
        }
        service_end(s, &job);
    }
    bool said = false;
    for (size_t i = 0; i < v->n; i++) said |= recipe_is(v->p[i].key, "ok");
    if (!said) tree_set(m, v, "ok", tree_bool(m, true));
    tree_set(m, v, "ms", tree_real(m, ask_round2((service_clock() - begun) * 1e3)));
    for (size_t i = 0; req->kind == JSON_OBJECT && i < req->n; i++) if (recipe_is(req->p[i].key, "id")) tree_set(m, v, "id", tree_copy(m, req->p[i].is));
    return v;
}
