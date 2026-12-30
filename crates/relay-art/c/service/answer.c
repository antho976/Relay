// One request answered: src/service.rs, `handle` and `answer`. Who may ask, what is asked, and which part answers.
#include "service/daemon.h"
#include "service/in.h"
#include "onlook/onlook.h"
#include "far/far.h"
#include "paint/shelf.h"
#include "gpu/gpu.h"
#include "photo/photo.h"
#include "view/folder.h"
#include <malloc.h>
#include <unistd.h>

static const struct { const char *op; Tree *(*by)(Duty *a); } CALLS[] = {
    {"build", duty_do_build}, {"check", duty_do_check}, {"query", duty_do_query}, {"where", duty_do_where}, {"view", duty_do_view}, {"export", duty_do_export}, {"diff", duty_do_diff}, {"rig", duty_do_rig}, {"film", duty_do_film}, {"convert", duty_do_convert}, {"render", duty_do_render},
    {"effect", duty_do_effect}, {"grain", duty_do_grain}, {"match", duty_do_match}, {"trace", duty_do_trace}, {"review", duty_do_review}, {"eye", duty_do_eye}, {"look", duty_do_look}, {"brief", duty_do_brief}, {"snap", duty_do_snap}, {"show", duty_do_show}, {"adopt", duty_do_adopt}, {"ready", duty_do_ready}, {"door", duty_do_door}, {"fine", duty_do_fine}, {"settle", duty_do_settle}, {"taut", duty_do_taut}, {"rays", duty_do_rays},
};
/// The table's own names, so that none is left out of what is said of them.
static const char *calls(Mem *m) {
    const char *l = "";
    for (size_t i = 0; i < sizeof CALLS / sizeof *CALLS; i++) l = jot_fmt(m, "%s, %s", l, CALLS[i].op);
    return l;
}

Service *service_open(const ServiceSet *set) {
    size_t cap = 0;
    Mem said;
    mem_open(&said);
    Service *s = mem_grow(&said, NULL, &cap, 1, sizeof *s);
    *s = (Service){.threads = set->threads, .told = set->told, .down = set->down, .rest = set->rest, .of = set->of, .most = set->most, .locks_in = set->locks, .note = set->note, .keep = set->keep ? set->keep : (size_t)256 << 20, .started = service_clock(), .left = set->left ? set->left : make_left};
    if (set->shelf) s->shelf = jot_word_of(&said, jot_t(set->shelf));
    if (pthread_mutex_init(&s->lock, NULL) || pthread_cond_init(&s->ended, NULL) || pthread_mutex_init(&s->kept_lock, NULL) || pthread_mutex_init(&s->rests, NULL)) give_up("no lock to be had");
    for (int i = 0; i < SERVICE_LOCKS; i++) if (pthread_mutex_init(&s->locks[i], NULL)) give_up("no lock to be had");
    s->looks = onlook_kept(&said);
    if (s->shelf) gpu_keep_in(jot_fmt(&said, "%s/gpu", s->shelf));
    if (s->locks_in) gpu_shared(s->locks_in);
    s->said = said;
    return s;
}
void service_close(Service *s) {
    onlook_let(s->looks);
    for (size_t i = 0; i < IDLE_TOOLS; i++) if (s->idle[i].t) make_close(s->idle[i].t);
    for (KeptThing *k = s->kept, *next; k; k = next) { next = k->after; Mem own = k->mem; mem_close(&own); }
    pthread_mutex_destroy(&s->lock);
    pthread_cond_destroy(&s->ended);
    pthread_mutex_destroy(&s->kept_lock);
    for (int i = 0; i < SERVICE_LOCKS; i++) pthread_mutex_destroy(&s->locks[i]);
    pthread_mutex_destroy(&s->rests);
    Mem said = s->said;                     // it stands in that itself
    mem_close(&said);
}
/// What an asset may have, known before it is made: c/make has no art.toml of its own.
static void limits(const char *root, const char *asset, uint64_t *budget, bool *closed) {
    Mem own;
    mem_open(&own);
    Bytes text;
    CheckConfig cfg = check_plain();
    if (service_read(&own, jot_fmt(&own, "%s/art.toml", root), true, &text) || !check_config(&own, (Text){(const char *)text.p, text.n}, &cfg)) {
        const CheckRules *rules = check_rules(&cfg, asset);
        *budget = rules->budget;
        *closed = rules->closed;
    }
    mem_close(&own);
}
/// A tool makes one recipe at a time, so each call has its own; a few that nobody works with are kept.
static MakeTool *take(Service *s, unsigned threads) {
    MakeTool *t = NULL;
    pthread_mutex_lock(&s->lock);
    for (size_t i = 0; i < IDLE_TOOLS && !t; i++) if (s->idle[i].t && s->idle[i].threads == threads) { t = s->idle[i].t; s->idle[i].t = NULL; }
    pthread_mutex_unlock(&s->lock);
    if (!t) { t = make_open(&(MakeSet){.threads = threads, .shelf = s->shelf, .cap = serve_cap(s->shelf) ? serve_cap(s->shelf) : 1}); t->limits = limits; t->stand = afar_stand; }
    return t;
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
/// What the tools nobody works with hold of paintings, baked models and lands, a gigabyte of it: another finds it on the shelf.
static void tools_down(Service *s) {
    MakeTool *old[IDLE_TOOLS];
    pthread_mutex_lock(&s->lock);
    for (size_t i = 0; i < IDLE_TOOLS; i++) { old[i] = s->idle[i].t; s->idle[i].t = NULL; }
    pthread_mutex_unlock(&s->lock);
    for (size_t i = 0; i < IDLE_TOOLS; i++) if (old[i]) make_close(old[i]);
}
/// Whether more is held than may be: HELD_MOST, and on a machine that has little room left a quarter of it, for another is to be served there too.
static bool too_much(void) {
    const uint64_t is = service_resident_of(getpid());
    return is > HELD_MOST || (is > HELD_MOST / 4 && make_left() < HELD_MOST / 2 * 3);
}
static void to_the_machine(void) { mem_rest(); malloc_trim(0); }
void service_looks_down(Service *s) { onlook_let(s->looks); to_the_machine(); }
void service_light(Service *s, bool all) {
    // With no shelf it would all have to be made again.
    if (!s->shelf) { if (all) to_the_machine(); return; }
    if (all) { tools_down(s); kept_down(s, SIZE_MAX, false); }
    else if (!too_much()) return;
    to_the_machine();
    if (!all && too_much()) { tools_down(s); to_the_machine(); }
}

static Tree *stats(Service *s, Mem *m) {
    Tree *v = jot_object(m), *kept = jot_object(m), *parts = jot_object(m), *assets = jot_object(m);
    pthread_mutex_lock(&s->kept_lock);
    size_t n[4] = {s->entries, s->held, s->hits, s->misses}, beside = s->beside;
    pthread_mutex_unlock(&s->kept_lock);
    jot_set(m, v, "uptime_s", jot_whole(m, (int64_t)(service_clock() - s->started)));
    jot_set(m, v, "memory_mb", jot_whole(m, (int64_t)(service_resident() >> 20)));
    struct mallinfo2 i = mallinfo2();
    jot_set(m, kept, "things", jot_whole(m, (int64_t)n[0]));
    jot_set(m, kept, "in_use_mb", jot_whole(m, (int64_t)((i.hblkhd + i.uordblks + mem_large() + beside) >> 20)));
    jot_set(m, v, "kept", kept);
    jot_set(m, v, "calls", service_calls(s, m));
    // Parts are not kept by themselves here: an asset is kept whole.
    static const char *const OF[] = {"entries", "bytes", "hits", "misses"};
    for (int k = 0; k < 4; k++) { jot_set(m, parts, OF[k], jot_whole(m, 0)); jot_set(m, assets, OF[k], jot_whole(m, (int64_t)n[k])); }
    jot_set(m, v, "parts", parts);
    jot_set(m, v, "assets", assets);
    jot_set(m, v, "threads", jot_whole(m, service_threads(s)));
    return v;
}
static Tree *of_the_daemon(Service *s, Mem *m, const Tree *req, const char *op) {
    Tree *v = jot_object(m);
    Text t;
    if (!strcmp(op, "stats")) return stats(s, m);
    if (!strcmp(op, "spec")) {
        Text name = {"", 0};
        jot_word(jot_get(req, "topic"), &name);
        jot_set(m, v, "text", (t = told_answer(m, name)).n ? jot_words(m, t) : jot_words(m, jot_t(told_none(m))));
    } else if (!strcmp(op, "now")) {
        const char *file = jot_word(jot_get(req, "recipe"), &t) ? jot_word_of(m, t) : NULL, *now = service_now(s, m, file);
        jot_set(m, v, "gb", jot_real(m, round((double)service_resident() / 1e8) / 10.));
        jot_set(m, v, "now", now ? jot_words(m, jot_t(now)) : jot_null(m));
    } else {
        jot_set(m, v, "pong", jot_bool(m, true));
        jot_set(m, v, "pid", jot_whole(m, getpid()));
        jot_set(m, v, "version", jot_words(m, jot_t(TOLD_VERSION)));
        jot_set(m, v, "engine", jot_words(m, jot_t(TOLD_ENGINE)));
        jot_set(m, v, "stale", jot_bool(m, service_is_stale(s)));
    }
    return v;
}
static Tree *work(Duty *a, const char *op) {
    const Tree *root = jot_get(a->req, "root");
    Text t;
    if (!jot_word(root, &t)) return WRONG(a, "every call names its worktree: root");
    if (!t.n || t.p[0] != '/') return WRONG(a, "root must be an absolute path");
    a->root = jot_word_of(a->m, t);
    // A path ends at a zero for the machine: this one would be another there, so it is none.
    const bool cut = memchr(t.p, 0, t.n);
    if (!duty_may_use(a->m, cut ? "" : a->root, a->req)) return WRONG(a, "%s is outside the write roots this session may change; relay-art reads and writes only inside them", a->root);
    a->req = duty_meant(a->m, a->req, op);
    if ((a->wrong = duty_wrong(a, op))) return NULL;
    size_t i = 0;
    while (i < sizeof CALLS / sizeof *CALLS && strcmp(CALLS[i].op, op)) i++;
    if (i == sizeof CALLS / sizeof *CALLS) return WRONG(a, "no call named %s; calls are spec%s", jot_quoted(a->m, jot_t(op)), calls(a->m));
    if (cut) return WRONG(a, "root %s: file name contained an unexpected NUL byte", a->root);
    unsigned threads = service_threads(a->s);
    a->tool = take(a->s, threads);
    // What match found of the photographs, for the recipes of this worktree.
    a->tool->help.root = a->root;
    Bytes photos = {0};
    const char *none;
    a->tool->help.photos = folder_read(a->m, a->root, PHOTO_POINTS, &photos, &none) ? (Text){(const char *)photos.p, photos.n} : (Text){0};
    // And the look all of its recipes have. What is wrong in art.toml is told by the call that goes by the rest of it.
    Bytes toml = {0};
    const char *look = folder_read(a->m, a->root, "art.toml", &toml, &none) ? check_look(a->m, (Text){(const char *)toml.p, toml.n}) : NULL;
    if (look) a->tool->help.look = jot_t(look);
    Tree *v = CALLS[i].by(a);
    if (v && (!strcmp(op, "build") || !strcmp(op, "export") || !strcmp(op, "convert") || !strcmp(op, "fine") || !strcmp(op, "adopt") || !strcmp(op, "ready"))) duty_do_shown_again(a, v);
    if (v && v->kind == JSON_OBJECT && serve_cap(a->s->shelf) >> 20 && shelf_short(a->s->shelf)) jot_set(a->m, v, "store", jot_say(a->m, "full at %llu MB: things made in the last hours had to go and are made anew. RELAY_ART_DISK_MB=%llu (then relay-art stop) keeps more", (unsigned long long)(serve_cap(a->s->shelf) >> 20), (unsigned long long)(serve_cap(a->s->shelf) >> 19)));
    duty_over(a);
    a->tool->help.photos = a->tool->help.look = (Text){0};
    a->tool->help.root = NULL;
    give(a->s, a->tool, threads);
    a->tool = NULL;
    return v;
}
Tree *service_handle(Service *s, Mem *m, const Tree *req, int line) {
    double begun = service_clock();
    Text t;
    const char *op = jot_word(jot_get(req, "op"), &t) ? jot_word_of(m, t) : "";
    Tree *v;
    if (!service_is_work(req)) v = of_the_daemon(s, m, req, op);
    else {
        ServiceJob job;
        service_begin(s, &job, m, req, line);
        Duty a = {.s = s, .m = m, .req = req, .job = &job};
        v = service_room(s, &job) ? work(&a, op) : NULL;
        const bool done = v != NULL;
        if (!v) v = a.wrong;
        if (!v) v = service_fail(m, "nothing was answered");
        // Whatever became of it on its way here: a call that was to end did not fail. It is told so and no more, as the Rust has it.
        if (!done && !service_goes_on(s, &job)) {
            v = service_ended(m, service_why(s, m, &job));
            service_end(s, &job);
            return v;
        }
        service_end(s, &job);
    }
    bool said = false;
    for (size_t i = 0; i < v->n; i++) said |= recipe_is(v->p[i].key, "ok");
    if (!said) jot_set(m, v, "ok", jot_bool(m, true));
    jot_set(m, v, "ms", jot_real(m, duty_round2((service_clock() - begun) * 1e3)));
    for (size_t i = 0; req->kind == JSON_OBJECT && i < req->n; i++) if (recipe_is(req->p[i].key, "id")) jot_set(m, v, "id", jot_copy(m, req->p[i].is));
    return v;
}
