// `adopt`: a model that no recipe made (or a picture, which a project's own generator makes one of) becomes an asset in one call: a recipe of three
// lines beside it, built, checked and exported as any other, so that whoever goes on works on a recipe. What it was and what was mended is said;
// where it came from is kept beside it (<file>.origin.json), and an export's manifest repeats it.
#define _GNU_SOURCE
#include "service/in.h"
#include "others/brought.h"
#include "adopt/adopt.h"
#include "paint/paint.h"
#include "view/folder.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
extern char **environ;

/// One of the other calls, asked from here. The answer, or NULL with `wrong`.
static Tree *asked_of(Duty *a, Tree *(*call)(Duty *a), Tree *req) {
    const Tree *was = a->req;
    a->req = req;
    Tree *v = call(a);
    a->req = was;
    return v;
}
static Tree *ask_new(Duty *a, const char *key, const char *is) {
    Tree *q = jot_object(a->m);
    const Tree *roots = jot_get(a->req, "write_roots");
    jot_set(a->m, q, "root", jot_words(a->m, jot_t(a->root)));
    if (!jot_none(roots)) jot_set(a->m, q, "write_roots", jot_copy(a->m, roots));
    jot_set(a->m, q, key, jot_words(a->m, jot_t(is)));
    return q;
}
static const char *stem_of(Mem *m, const char *rel) {
    const char *s = strrchr(rel, '/') ? strrchr(rel, '/') + 1 : rel, *dot = strrchr(s, '.');
    return jot_word_of(m, (Text){s, dot && dot != s ? (size_t)(dot - s) : strlen(s)});
}
/// `a/b/dog.glb` with another end: `a/b/dog` and `end`.
static const char *beside(Mem *m, const char *rel, const char *end) { const char *s = strrchr(rel, '/'); return jot_fmt(m, "%.*s%s%s", s ? (int)(s + 1 - rel) : 0, rel, stem_of(m, rel), end); }
/// SM_ and the words of a name, each with a capital, of what an engine takes.
static const char *asset_name(Mem *m, const char *stem) {
    Bytes b = {0};
    bool first = true;
    bytes_put(m, &b, "SM_", 3);
    if (!strncasecmp(stem, "SM_", 3)) stem += 3;
    for (const char *p = stem; *p && b.n < 60; p++) {
        char c = *p;
        const bool digit = c >= '0' && c <= '9', low = c >= 'a' && c <= 'z';
        if (!digit && !low && !(c >= 'A' && c <= 'Z')) { if (!first && AT(b, b.n - 1) != '_') bytes_put(m, &b, "_", 1); first = true; continue; }
        if (first && low) c = (char)(c - 'a' + 'A');
        bytes_put(m, &b, &c, 1);
        first = false;
    }
    while (b.n > 3 && AT(b, b.n - 1) == '_') b.n--;
    if (b.n == 3) bytes_put(m, &b, "Model", 5);
    bytes_put(m, &b, "", 1);
    return (const char *)b.p;
}

// ---- where it came from
static const char *origin_path(Mem *m, const char *rel) { return jot_fmt(m, "%s.origin.json", rel); }
Tree *duty_origin(Duty *a, const char *rel) {
    Tree *wrong = NULL;
    Bytes b;
    JsonWrong w;
    const char *p = service_inside(a->m, a->root, jot_t(origin_path(a->m, rel)), &wrong);
    if (!p || access(p, F_OK) || service_read(a->m, p, true, &b)) return NULL;
    Tree *v = jot_read(a->m, (Text){(const char *)b.p, b.n}, &w);
    return v && v->kind == JSON_OBJECT ? v : NULL;
}
static bool origin_keep(Duty *a, const char *rel, const Tree *is) {
    const char *p = service_inside(a->m, a->root, jot_t(origin_path(a->m, rel)), &a->wrong), *why;
    if (!p) return false;
    const Text t = jot_text(a->m, is, true);
    if ((why = service_write(a->m, p, t.p, t.n))) { a->wrong = service_fail(a->m, "%s: %s", origin_path(a->m, rel), why); return false; }
    return true;
}

// ---- a project's generator
/// `command` as words, `{picture}`, `{out}` and `{seed}` put in: no shell reads it, so a name with a space or worse in it is a name.
static bool words_in(Duty *a, const char *command, const char *picture, const char *out, const char *seed, Words *to) {
    const struct { const char *is, *by; } PUT[] = {{"{picture}", picture}, {"{out}", out}, {"{seed}", seed}};
    bool says = false;
    for (const char *p = command; *p;) {
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;
        Bytes b = {0};
        for (char q = 0; *p && (q || (*p != ' ' && *p != '\t'));) {
            if (q ? *p == q : *p == '"' || *p == '\'') { q = q ? 0 : *p; p++; continue; }
            size_t k = 0;
            while (k < 3 && strncmp(p, PUT[k].is, strlen(PUT[k].is))) k++;
            if (k < 3) { bytes_put(a->m, &b, PUT[k].by, strlen(PUT[k].by)); p += strlen(PUT[k].is); says |= k == 1; } else bytes_put(a->m, &b, p++, 1);
        }
        bytes_put(a->m, &b, "", 1);
        const char *w = (const char *)b.p, *home = getenv("HOME");
        if (!to->n && w[0] == '~' && w[1] == '/' && home) w = jot_fmt(a->m, "%s%s", home, w + 1);
        PUSH(a->m, *to, w);
    }
    if (!to->n || !says) { a->wrong = service_fail(a->m, "art.toml: [generate] command is a program and its words, {picture} and {out} among them, and {seed}: \"gen {picture} {out} {seed}\""); return false; }
    return true;
}
/// The last of what it said, on one line.
static const char *last_said(Mem *m, const char *log) {
    Bytes b;
    if (service_read(m, log, false, &b) || !b.n) return "it said nothing";
    const size_t n = b.n < 400 ? b.n : 400;
    char *t = (char *)(uintptr_t)jot_word_of(m, jot_trim((Text){(const char *)b.p + b.n - n, n}));
    for (char *p = t; *p; p++) if ((unsigned char)*p < ' ' || (unsigned char)*p > '~') *p = ' ';
    return t;
}
static bool generated(Duty *a, const CheckGenerate *g, const char *picture, const char *out, const char *seed, const char *log_) {
    Mem *m = a->m;
    Words words = {0};
    if (!words_in(a, g->command, picture, out, seed, &words)) return false;
    LIST(char *, Args);
    Args args = {0};
    for (size_t i = 0; i < words.n; i++) PUSH(m, args, (char *)(uintptr_t)words.p[i]);
    PUSH(m, args, NULL);
    const char *log = service_inside(m, a->root, jot_t(log_), &a->wrong), *why;
    if (!log) return false;
    if ((why = service_write(m, log, "", 0))) { a->wrong = service_fail(m, "%s", why); return false; }
    posix_spawn_file_actions_t files;
    posix_spawnattr_t attr;
    pid_t child;
    int end = 0;
    posix_spawn_file_actions_init(&files);
    posix_spawn_file_actions_addopen(&files, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&files, 1, log, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    posix_spawn_file_actions_adddup2(&files, 1, 2);
    posix_spawnattr_init(&attr);
    // A group of its own, so that what it starts ends with it.
    posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP);
    posix_spawnattr_setpgroup(&attr, 0);
    const int e = posix_spawnp(&child, args.p[0], &files, &attr, args.p, environ);
    posix_spawn_file_actions_destroy(&files);
    posix_spawnattr_destroy(&attr);
    if (e) { a->wrong = service_fail(m, "art.toml's generator %s: %s", args.p[0], service_os(m, e)); return false; }
    const uint64_t id = service_doing(a->s, a->job, a->job ? a->job->file : "", jot_fmt(m, "a model of a picture, seed %s", seed));
    const double begun = service_clock();
    bool over = false, late = false;
    while (!over) {
        const pid_t is = waitpid(child, &end, WNOHANG);
        if (is == child || (is < 0 && errno != EINTR)) break;
        late = service_clock() - begun > g->seconds;
        over = late || !duty_goes_on(a);
        if (over) { kill(-child, SIGKILL); while (waitpid(child, &end, 0) < 0 && errno == EINTR) { } }
        else nanosleep(&(struct timespec){.tv_nsec = 100000000}, NULL);
    }
    service_done(a->s, id);
    if (over) { a->wrong = service_fail(m, late ? "the generator was stopped after %.0f s (art.toml [generate] seconds): %s" : "nobody waits for it any more (%.0f s): %s", g->seconds, last_said(m, log)); return false; }
    if (!WIFEXITED(end) || WEXITSTATUS(end) || access(out, R_OK)) { a->wrong = service_fail(m, "the generator made no model (seed %s): %s", seed, last_said(m, log)); return false; }
    return true;
}
/// How sound a raw model is and how near to its picture: 0 to 100, and in words.
static double judged(Duty *a, const char *glb, const char *picture, const char **said) {
    Mem *m = a->m;
    Mem own;
    Bytes b;
    Why why = NULL;
    AdoptTold told;
    Mesh mesh;
    const char *p = service_inside(m, a->root, jot_t(glb), &a->wrong);
    if (!p || service_read(m, p, false, &b)) { a->wrong = NULL; *said = "it cannot be read"; return -1.; }
    mem_open(&own);
    const AdoptFile *f = adopt_read(&own, b.p, b.n, glb, a->tool->threads, &why);
    const AdoptAsk ask = {.path = glb, .up = "z", .front = "-y", .loose = .01, .skin = 0};
    if (f) why = adopt_body(&own, f, &ask, a->tool->threads, &mesh, &told);
    *said = why ? jot_fmt(m, "%s", why) : "";
    mem_close(&own);
    if (!f || why) return -1.;
    Tree *q = ask_new(a, "path", glb);
    jot_set(m, q, "reference", jot_words(m, jot_t(picture)));
    const Tree *v = asked_of(a, duty_do_match, q);
    double shape = 50.;
    const bool seen = v && (jot_f64(jot_get(jot_get(v, "score"), "outline"), &shape) || jot_f64(jot_get(jot_get(v, "score"), "shape"), &shape));
    a->wrong = NULL;
    const double open = (double)told.open / (double)(told.tris * 3 / 2 + 1), torn = least(open * 400., 30.) + least((double)told.left * .5, 20.) + least((double)told.crumbs * .5, 5.);
    *said = jot_fmt(m, "%s%.0f of 100 like the picture's outline, %zu open edges%s", seen ? "" : "not measured: ", shape, told.open, told.left ? ", some past mending" : "");
    return most(shape - torn, 0.);                      // below 0 is one that cannot be used, and this can
}
/// Whoever waits for a model that another call is at says so.
typedef struct { Duty *a; const char *what; uint64_t id; } Waits;
static bool waits(void *of) {
    Waits *w = of;
    if (!w->id) w->id = service_doing(w->a->s, w->a->job, w->a->job ? w->a->job->file : "", w->what);
    return duty_goes_on(w->a);
}
/// Its model of this picture and seed at `rel`, made unless it lies there. Of calls that want the same one at once one makes it, and the others take that.
static bool of_seed(Duty *a, const CheckGenerate *g, const char *picture, const char *from, const char *seed, const char *rel, const char *to, bool *had) {
    Mem *m = a->m;
    const ShelfKey of = shelf_key(rel, strlen(rel));
    // A folder of its own: what it says, and the model until it is whole. Half a one would be taken for one that is there already.
    const char *dir = jot_fmt(m, ".relay-art/generate/%s-%02x%02x%02x", stem_of(m, rel), of.b[0], of.b[1], of.b[2]), *log = jot_fmt(m, "%s/said.log", dir), *why;
    Waits w = {a, jot_fmt(m, "waits: another call makes the model of seed %s", seed), 0};
    int held;
    // One that is there was paid for already.
    if ((*had = !access(to, F_OK))) return true;
    const bool got = folder_hold_while(m, a->root, log, waits, &w, &held, &why);
    if (w.id) service_done(a->s, w.id);
    if (!got) return WRONG(a, "%s", why ? why : "it was stopped");
    bool ok = (*had = !access(to, F_OK));
    if (!ok) {
        const char *part = service_inside(m, a->root, jot_t(jot_fmt(m, "%s/model.part-%s.glb", dir, service_unlike(m))), &a->wrong);
        // Of one that was ended in the middle.
        const char *at = part ? service_inside(m, a->root, jot_t(dir), &a->wrong) : NULL;
        if (at) service_swept(m, at, 0, 0);
        ok = at && generated(a, g, from, part, seed, log);
        // Where it came from is kept before the model lies there: one that is there is asked for it no more.
        if (ok) {
            Tree *o = jot_object(m);
            jot_set(m, o, "by", jot_words(m, jot_t(g->name ? g->name : "art.toml's generator")));
            jot_set(m, o, "from", jot_words(m, jot_t(picture)));
            jot_set(m, o, "seed", jot_words(m, jot_t(seed)));
            if (g->licence) jot_set(m, o, "licence", jot_words(m, jot_t(g->licence)));
            ok = origin_keep(a, rel, o);
        }
        if (ok && rename(part, to)) { a->wrong = service_fail(m, "%s: %s", rel, service_os(m, errno)); ok = false; }
        if (!ok && part) unlink(part);
    }
    folder_let(held);
    return ok;
}
/// The model made of a picture: the best of its seeds. What was made is said in `v`.
static const char *of_picture(Duty *a, const char *picture, Tree *v) {
    Mem *m = a->m;
    CheckConfig cfg;
    double n = 0., first = 1.;
    if (!duty_config(a, &cfg)) return NULL;
    const CheckGenerate *g = &cfg.generate;
    if (!g->command) return WRONG(a, "%s is a picture, and this project names no program that makes a model of one: adopt a .glb, or say it in art.toml: [generate] command = \"program {picture} {out} {seed}\", licence = \"..\"", picture);
    if (!duty_number(a->req, "seeds", &n)) n = (double)g->seeds;
    if (!duty_number(a->req, "seed", &first)) first = 1.;
    if (!(n >= 1. && n <= 16. && n == floor(n)) || !(first >= 0. && first <= 1e9 && first == floor(first))) return WRONG(a, "adopt's seeds is how many are made, 1 to 16, and seed the first one's number");
    const char *from = service_inside(m, a->root, jot_t(picture), &a->wrong), *best = NULL;
    if (!from) return NULL;
    if (access(from, R_OK)) return WRONG(a, "%s: %s", picture, service_near(m, from, picture, service_os(m, errno)));
    double most_ = -1e9;
    Tree *tried = jot_list(m);
    for (int64_t i = 0; i < (int64_t)n; i++) {
        const char *seed = jot_fmt(m, "%lld", (long long)first + (long long)i), *rel = beside(m, picture, jot_fmt(m, "_%s.glb", seed)), *said = "";
        const char *to = service_inside(m, a->root, jot_t(rel), &a->wrong);
        if (!to) return NULL;
        bool had;
        if (!of_seed(a, g, picture, from, seed, rel, to, &had)) { if (best && a->wrong && duty_goes_on(a)) { a->wrong = NULL; continue; } return NULL; }
        const double is = n > 1. ? judged(a, rel, picture, &said) : 0.;
        jot_push(m, tried, jot_say(m, "%s%s%s%s", rel, had ? " (was there)" : "", *said ? ": " : "", said));
        if (is >= 0. && is > most_) { most_ = is; best = rel; }
    }
    if (n > 1.) jot_set(m, v, "seeds", tried);
    if (!best) return WRONG(a, "none of its models can be used");
    return best;
}

// ---- the recipe
static const char MADE[] = "# made by art adopt; ";
static Text sum_of(Mem *m, Text of) { const ShelfKey k = shelf_key(of.p, of.n); Bytes b = {0}; for (int i = 0; i < 6; i++) { const char *h = jot_fmt(m, "%02x", k.b[i]); bytes_put(m, &b, h, 2); } return (Text){(const char *)b.p, b.n}; }
/// Whether the recipe there is as this call left it. One that somebody worked on is not written over.
static bool untouched(Mem *m, const char *path) {
    Bytes b;
    if (access(path, F_OK)) return true;
    if (service_read(m, path, true, &b)) return false;
    const Text t = {(const char *)b.p, b.n};
    const size_t n = sizeof MADE - 1, line = jot_find(t, "\n");
    if (line == SIZE_MAX || t.n < n + 12 || memcmp(t.p, MADE, n)) return false;
    return jot_alike(sum_of(m, (Text){t.p + line + 1, t.n - line - 1}), (Text){t.p + n, 12});
}
static void text_put(Mem *m, Bytes *b, const char *t) { bytes_put(m, b, t, strlen(t)); }
static const char *quoted(Mem *m, const char *t) { return jot_quoted(m, jot_t(t)); }
Tree *duty_do_adopt(Duty *a) {
    Mem *m = a->m;
    const double begun = service_clock();
    const char *path = duty_said(a, a->req, "path"), *why = NULL;
    Tree *v = jot_object(m);
    if (!path) return WRONG(a, "adopt needs path: a model (.glb, .gltf, .fbx, .obj, .ply, .stl), or a picture when art.toml names a generator");
    const char *const PICTURES[] = {".png", ".jpg", ".jpeg", ".webp"};
    bool picture = false;
    for (size_t i = 0; i < 4; i++) picture |= strlen(path) > strlen(PICTURES[i]) && !strcasecmp(path + strlen(path) - strlen(PICTURES[i]), PICTURES[i]);
    if (picture && !(path = of_picture(a, path, v))) return NULL;
    const char *p = service_inside(m, a->root, jot_t(path), &a->wrong);
    if (!p) return NULL;
    Bytes b;
    if ((why = brought_no(m, path)) || (why = service_read(m, p, false, &b))) return WRONG(a, "%s: %s", path, service_near(m, p, path, why));
    const Tree *said = jot_get(a->req, "origin");
    if (!jot_none(said)) {
        if (said->kind != JSON_OBJECT) return WRONG(a, "adopt's origin is where it came from, {\"by\": \"TripoSG\", \"licence\": \"MIT\", \"seed\": \"1\"}");
        if (!origin_keep(a, path, said)) return NULL;
    }
    // Read once here for what is to be said of it.
    const char *up = duty_said(a, a->req, "up"), *front = duty_said(a, a->req, "front"), *only = duty_said(a, a->req, "only"), *name = duty_said(a, a->req, "name");
    double height = 0., size = 0., tris = 20000., unlit = 1.;
    const bool high = duty_number(a->req, "height", &height), wide_ = duty_number(a->req, "size", &size), lit_said = duty_number(a->req, "unlit", &unlit) || !jot_none(jot_get(a->req, "unlit"));
    if (jot_no(jot_get(a->req, "unlit"))) unlit = 0.;
    if (duty_number(a->req, "tris", &tris) && !(tris >= 100. && tris <= 2e6)) return WRONG(a, "adopt's tris is how many triangles it may have, 100 to 2000000, not %s", jot_r64(m, tris));
    const int skin = jot_yes(jot_get(a->req, "skin")) ? 1 : jot_no(jot_get(a->req, "skin")) ? 0 : -1;
    Mem own;
    mem_open(&own);
    AdoptTold told = {0};
    AdoptLook look = {0};
    float light = 0.f, shares[ADOPT_COLOURS];
    V3 colours[ADOPT_COLOURS];
    size_t many = 0;
    const AdoptFile *f = adopt_read(&own, b.p, b.n, path, a->tool->threads, &why);
    if (f) {
        const AdoptAsk ask = {.path = path, .height = high && height > 0. ? height : 0., .size = wide_ && size > 0. ? size : 0., .up = up ? up : "z", .front = front ? front : "-y", .only = only, .loose = .01, .skin = skin};
        Mesh mesh;
        why = adopt_body(&own, f, &ask, a->tool->threads, &mesh, &told);
        look = adopt_look(f);
        if (!why && unlit > 0.) light = adopt_lit(f, a->tool->threads);
        if (!why && look.pictured) many = adopt_colours(f, (float)unlit, colours, shares);
        if (why) why = jot_fmt(m, "%s", why);
    } else why = jot_fmt(m, "%s", why ? why : "it is no model");
    mem_close(&own);
    if (why) return WRONG(a, "%s: %s", path, why);

    if (!name) name = asset_name(m, stem_of(m, path));
    const char *mat = strncmp(name, "SM_", 3) ? name : name + 3, *recipe = duty_said(a, a->req, "recipe"), *dir = duty_said(a, a->req, "dir");
    if (!recipe) recipe = beside(m, path, ".star");
    if (!dir) { const char *s = strrchr(path, '/'); dir = jot_fmt(m, "%.*s%s", s ? (int)(s + 1 - path) : 0, path, name); }
    Bytes t = {0};
    text_put(m, &t, jot_fmt(m, "a = Asset(%s)\na.add(solid.adopt(%s", quoted(m, name), quoted(m, path)));
    if (high) text_put(m, &t, jot_fmt(m, ", height=%s", jot_r64(m, height)));
    if (wide_) text_put(m, &t, jot_fmt(m, ", size=%s", jot_r64(m, size)));
    if (up) text_put(m, &t, jot_fmt(m, ", up=%s", quoted(m, up)));
    if (front) text_put(m, &t, jot_fmt(m, ", front=%s", quoted(m, front)));
    if (only) text_put(m, &t, jot_fmt(m, ", only=%s", quoted(m, only)));
    if (skin >= 0) text_put(m, &t, skin ? ", skin=True" : ", skin=False");
    text_put(m, &t, jot_fmt(m, "), %s)\n", quoted(m, mat)));
    if (lit_said || look.glows) {
        text_put(m, &t, jot_fmt(m, "a.texture({%s: tex.adopt(%s", quoted(m, mat), quoted(m, path)));
        if (lit_said) text_put(m, &t, jot_fmt(m, ", unlit=%s", jot_r64(m, unlit)));
        text_put(m, &t, look.glows ? ", glow=True)})\n" : ")})\n");
    }
    text_put(m, &t, jot_fmt(m, "a.done(tris=%.0f, lods=\"auto\", collide=\"convex\")\n", tris));
    const char *to = service_inside(m, a->root, jot_t(recipe), &a->wrong);
    if (!to) return NULL;
    if (!jot_ends(jot_t(recipe), ".star")) return WRONG(a, "adopt's recipe is the .star it writes, not %s", recipe);
    if (!untouched(m, to)) return WRONG(a, "%s is there and is not as adopt left it: go on in it (art_build, art_export), or give recipe= another name", recipe);
    Bytes all = {0};
    const Text sum = sum_of(m, (Text){(const char *)t.p, t.n});
    bytes_put(m, &all, MADE, sizeof MADE - 1);
    bytes_put(m, &all, sum.p, sum.n);
    bytes_put(m, &all, "\n", 1);
    bytes_put(m, &all, t.p, t.n);
    if ((why = service_write(m, to, all.p, all.n))) return WRONG(a, "%s: %s", recipe, why);

    const Tree *built = asked_of(a, duty_do_build, ask_new(a, "recipe", recipe));
    if (!built) return NULL;
    const Tree *one = jot_at(jot_get(built, "assets"), 0);
    if (jot_no(jot_get(built, "ok"))) return jot_copy(m, built);
    static const char *const TAKEN[] = {"asset", "ok", "tris", "lods", "texture", "findings"};
    Tree *o = jot_object(m), *notes = jot_list(m);
    jot_set(m, o, "recipe", jot_words(m, jot_t(recipe)));
    for (size_t i = 0; i < sizeof TAKEN / sizeof *TAKEN; i++) if (!jot_none(jot_get(one, TAKEN[i]))) jot_set(m, o, TAKEN[i], jot_copy(m, jot_get(one, TAKEN[i])));
    Tree *is = jot_list(m);
    for (int k = 0; k < 3; k++) jot_push(m, is, jot_real(m, round((double)told.now.c[k] * 1e3) / 1e3));
    jot_set(m, o, "size_m", is);
    const char *mended = "";
    if (told.open) mended = jot_fmt(m, "%zu open edges closed", told.open);
    if (told.crowded) mended = jot_fmt(m, "%s%s%zu edges of three faces parted", mended, *mended ? ", " : "", told.crowded);
    if (told.crumbs) mended = jot_fmt(m, "%s%s%zu crumbs left out", mended, *mended ? ", " : "", told.crumbs);
    if (told.hidden) mended = jot_fmt(m, "%s%s%zu unseen inner pieces left out", mended, *mended ? ", " : "", told.hidden);
    if (told.skinned) mended = jot_fmt(m, "%s%smade one new skin, as it could not be closed", mended, *mended ? ", " : "");
    if (*mended) jot_set(m, o, "mended", jot_words(m, jot_t(mended)));
    if (many) {
        // For tex.adopt's swap and tex.adopted.
        Tree *has = jot_object(m);
        for (size_t i = 0; i < many; i++) {
            int c[3];
            for (int k = 0; k < 3; k++) c[k] = (int)lroundf(paint_seen(colours[i].c[k]) * 255.f);
            jot_set(m, has, jot_fmt(m, "#%02x%02x%02x", c[0], c[1], c[2]), jot_real(m, round((double)shares[i] * 100.) / 100.));
        }
        jot_set(m, o, "colours", has);
    }
    if (told.left) jot_push(m, notes, jot_say(m, "%zu edges are still open or crowded: skin=true makes it one closed skin", told.left));
    if (light > 0.f) jot_push(m, notes, jot_say(m, "light was painted into its colour (%.0f%% of its shading): taken out; unlit=false keeps it", (double)light * 100.));
    if (!look.pictured && !look.bumped) jot_push(m, notes, jot_say(m, "it came with no pictures: paint it, a.texture({\"%s\": tex.like(\"stone\")})", mat));
    else if (!look.rough_pictured) jot_push(m, notes, jot_say(m, "one roughness (%.2f) and metal (%.0f) for all of it: a.texture({\"%s\": tex.mat(tex.adopt(path), tex.layer(rough=.., metal=..))}) says better", (double)look.rough, (double)look.metal, mat));
    if (look.holes) jot_push(m, notes, jot_words(m, T("its cut-outs are not kept: cards of leaves or hair come out as solid sheets")));
    if (look.boned) jot_push(m, notes, jot_words(m, T("its bones and clips are left out; art_convert keeps them")));
    const Tree *origin = duty_origin(a, path);
    if (origin) jot_set(m, o, "origin", jot_copy(m, origin));
    // What nobody said, in one line.
    const bool free_ = !origin || jot_none(jot_get(origin, "licence")), sized = high || wide_;
    if (!sized || !front || free_) jot_push(m, notes, jot_say(m, "not said, so taken as the file has it: %s%s%s%s%s", sized ? "" : "size (height= metres)", !sized && !front ? ", " : "",
        front ? "" : "front +Z (front= x, -x or y where the picture shows it turned)", free_ && !(sized && front) ? ", " : "", free_ ? "licence unknown (origin={\"by\": .., \"licence\": ..})" : ""));
    if (v->n) jot_set(m, o, "seeds", jot_copy(m, jot_get(v, "seeds")));
    // The picture says what no number does: whether it stands and faces as it should.
    Tree *q = ask_new(a, "recipe", recipe);
    jot_set(m, q, "asset", jot_words(m, jot_t(name)));
    jot_set(m, q, "overlay", jot_words(m, T("textured")));
    const Tree *seen = asked_of(a, duty_do_view, q);
    if (seen && !jot_none(jot_get(seen, "path"))) jot_set(m, o, "picture", jot_copy(m, jot_get(seen, "path")));
    a->wrong = NULL;
    if (jot_no(jot_get(one, "ok"))) jot_push(m, notes, jot_say(m, "not exported: a check fails. Mend it in %s, then art_export", recipe));
    else {
        q = ask_new(a, "recipe", recipe);
        jot_set(m, q, "dir", jot_words(m, jot_t(dir)));
        const Tree *engine = jot_get(a->req, "engine");
        if (!jot_none(engine)) jot_set(m, q, "engine", jot_copy(m, engine));
        const Tree *out = asked_of(a, duty_do_export, q);
        if (!out) return NULL;
        if (jot_no(jot_get(out, "ok"))) return jot_copy(m, out);
        jot_set(m, o, "dir", jot_words(m, jot_t(dir)));
    }
    jot_set(m, o, "notes", notes);
    jot_set(m, o, "s", jot_real(m, round((service_clock() - begun) * 10.) / 10.));
    return o;
}
