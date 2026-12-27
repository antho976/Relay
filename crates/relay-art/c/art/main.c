// relay-art without any Rust: a recipe (docs/ART.md) made into the files a game reads.
//
//   art build <recipe.star> [names ..] -o <folder> [-j <threads>] [--kept <folder>] [--root <folder>]
//   art render <recipe or file> [name] [more ..]            a finished picture; `more` is words such as light=night size=[640,400], or one JSON object
//   art effect <kind> [more ..]                             smoke, fire or a blast as a sheet of frames
//   art view <recipe> <name> [--overlay O] [--views V] [--size N] [--turn D] [--tilt D] [--zoom N] [--at X,Y,Z]
//
// The last three as `relay-art` takes them, with --root <folder> (else where one is), --pretty and -j; they answer with one line of JSON.
//
// --kept: where what took long is kept from one run to the next. --root: the folder that holds all a recipe may read; else this one.
// 0: made. 1: something is wrong with the recipe, or a file could not be written, and stderr says what. 2: not asked as above.
//
// Built by c/art/build.sh, which says ART_PROGRAM; without it there is nothing here, so that what builds every .c of c/ gets no `main`.
#include "make/make.h"
#ifdef ART_PROGRAM
#include "ask/call.h"
#include "view/folder.h"
#include <limits.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <sys/stat.h>
#include <unistd.h>

static int usage(void) {
    fputs("art build <recipe.star> [names ..] -o <folder> [-j <threads>] [--kept <folder>] [--root <folder>]\nart render <recipe or file> [name] [more ..]\nart effect <kind> [more ..]\n"
          "art view <recipe> <name> [--overlay O] [--views V] [--size N] [--turn D] [--tilt D] [--zoom N] [--at X,Y,Z]\n", stderr);
    return 2;
}
/// The folder and all it lies in.
static bool folder(Mem *m, const char *path) {
    size_t n = strlen(path), cap = 0;
    char *p = mem_grow(m, NULL, &cap, n + 1, 1);
    copy(p, path, n);
    for (size_t i = 1; i <= n; i++) {
        if (p[i] != '/' && p[i]) continue;
        char was = p[i];
        p[i] = 0;
        if (mkdir(p, 0777) && errno != EEXIST) { fprintf(stderr, "%s: %s\n", p, strerror(errno)); return false; }
        p[i] = was;
    }
    struct stat s;
    if (stat(p, &s) || !S_ISDIR(s.st_mode)) { fprintf(stderr, "%s is no folder\n", p); return false; }
    return true;
}
static int build(Mem *m, const char *recipe, const char *const *names, size_t many, const char *to, unsigned threads, const char *kept, const char *root) {
    enum { MOST = 64 << 20 };
    Bytes text = {0};
    Wrong w = {{0}};
    if (!file_load(m, recipe, MOST, &text, &w)) { fprintf(stderr, "%s\n", w.why); return 1; }
    if (!folder(m, to) || (kept && !folder(m, kept))) return 1;
    const char *name = strrchr(recipe, '/');
    MakeTool *t = make_open(&(MakeSet){.threads = threads, .shelf = kept});
    MakeAsk ask = {.file = name ? name + 1 : recipe, .text = (const char *)text.p, .n = text.n, .root = root, .only = names, .many = many};
    MakeFiles files;
    MakeNotes notes;
    MakeWrong wrong;
    int out = 0;
    if (!make_recipe(t, m, &ask, &files, &notes, &wrong)) {
        if (wrong.line) fprintf(stderr, "%s:%u:%u: ", recipe, wrong.line, wrong.col);
        fprintf(stderr, "%s\n", wrong.message);
        if (wrong.fix) fprintf(stderr, "  %s\n", wrong.fix);
        out = 1;
    }
    for (size_t i = 0; i < notes.n; i++) fprintf(stderr, "%s\n", notes.p[i]);
    if (!out && !files.n) { fputs("the recipe makes nothing by these names\n", stderr); out = 1; }
    for (size_t i = 0; i < files.n && !out; i++) {
        size_t cap = 0, n = strlen(to), k = strlen(files.p[i].name);
        char *path = mem_grow(m, NULL, &cap, n + k + 2, 1);
        copy(path, to, n);
        path[n] = '/';
        copy(path + n + 1, files.p[i].name, k);
        if (!file_save(path, files.p[i].b.p, files.p[i].b.n, &w)) { fprintf(stderr, "%s\n", w.why); out = 1; }
        else printf("%s %zu\n", files.p[i].name, files.p[i].b.n);
    }
    make_close(t);
    return out;
}
// ---- the calls that answer in JSON
typedef struct { int n; char **at; } Args;
/// The word after a name, both taken out; NULL without it. `flag`: the name alone.
static const char *option(Args *a, const char *name, bool flag) {
    for (int i = 0; i < a->n; i++) {
        if (strcmp(a->at[i], name)) continue;
        int out = flag || i + 1 == a->n ? 1 : 2;
        const char *is = flag ? name : out == 2 ? a->at[i + 1] : NULL;
        for (int k = i; k + out < a->n; k++) a->at[k] = a->at[k + out];
        a->n -= out;
        return is;
    }
    return NULL;
}
static Doc *of_json(Mem *m, const char *text) {
    Json j;
    JsonWrong w;
    return json_read(m, text, strlen(text), &j, &w) ? stuff_doc(m, &j) : NULL;
}
/// A number as a line of words has one: it may begin with its point, as in a recipe.
static bool number(const char *t, double *out) {
    const char *p = t + (*t == '-' || *t == '+');
    char *end;
    if (!((*p >= '0' && *p <= '9') || (*p == '.' && p[1] >= '0' && p[1] <= '9')) || (*p == '0' && (p[1] | 32) == 'x')) return false;
    *out = strtod(t, &end);
    return !*end;
}
/// `more` of src/main.rs: `clip=Walk size=400`, or one JSON object. NULL: neither.
static Doc *more(Mem *m, const Args *a, int from) {
    const char *one = from + 1 == a->n ? a->at[from] : "";
    if (one[strspn(one, " \t\r\n\v\f")] == '{') { Doc *d = of_json(m, one); return stuff_doc_is(d, JSON_OBJECT) ? d : NULL; }
    Doc *v = stuff_doc_object(m);
    for (int i = from; i < a->n; i++) {
        const char *w = a->at[i], *eq = strchr(w, '=');
        double x;
        if (!eq || eq == w || !star_plain_name((Text){w, (size_t)(eq - w)}, "_")) return NULL;
        Doc *is = of_json(m, eq + 1);
        if (!is) is = number(eq + 1, &x) ? stuff_doc_real(m, x) : stuff_doc_text(m, eq + 1);
        stuff_doc_set(m, v, ask_say(m, "%.*s", (int)(eq - w), w), is);
    }
    return v;
}
static Doc *view_words(Mem *m, const Args *a, Args *opts) {
    static const char *const EYE[] = {"turn", "tilt", "zoom", "at"};
    const char *overlay = option(opts, "--overlay", false), *views = option(opts, "--views", false), *size = option(opts, "--size", false), *eye[4];
    for (int i = 0; i < 4; i++) eye[i] = option(opts, ask_say(m, "--%s", EYE[i]), false);
    if (a->n < 3) return NULL;
    Doc *v = stuff_doc_object(m);
    stuff_doc_set(m, v, "recipe", stuff_doc_text(m, a->at[1]));
    stuff_doc_set(m, v, "asset", stuff_doc_text(m, a->at[2]));
    if (overlay) stuff_doc_set(m, v, "overlay", stuff_doc_text(m, overlay));
    if (views) stuff_doc_set(m, v, "views", stuff_doc_text(m, views));
    if (size && *size && strspn(size, "0123456789") == strlen(size) && strlen(size) < 19) stuff_doc_set(m, v, "size", stuff_doc_whole(m, strtoull(size, NULL, 10)));
    for (int i = 0; i < 4; i++) {
        Doc *all = stuff_doc_list(m);
        for (const char *p = eye[i]; p; ) {
            size_t n = strcspn(p, ",");
            double x;
            const char *w = ask_say(m, "%.*s", (int)n, p);
            w += strspn(w, " ");
            if (number(ask_say(m, "%.*s", (int)strcspn(w, " "), w), &x)) stuff_doc_add(m, all, stuff_doc_real(m, x));
            p = p[n] ? p + n + 1 : NULL;
        }
        if (all->of.n) stuff_doc_set(m, v, EYE[i], all->of.n == 1 ? all->of.p[0].is : all);
    }
    return v;
}
static int answer(Mem *m, Args a, unsigned threads) {
    char root[PATH_MAX];
    const char *cmd = a.at[0], *said, *j;
    bool pretty = option(&a, "--pretty", true), view = !strcmp(cmd, "view"), effect = !strcmp(cmd, "effect");
    said = option(&a, "--root", false);
    if ((j = option(&a, "-j", false))) { char *end; long n = strtol(j, &end, 10); if (*end || n < 1 || n > 1024) return usage(); threads = (unsigned)n; }
    if (!realpath(said ? said : ".", root)) { fprintf(stderr, "--root %s: %s (os error %d)\n", said ? said : ".", strerror(errno), errno); return 2; }
    Doc *v;
    if (view) v = view_words(m, &a, &a);
    else {
        if (a.n < 2) return usage();
        // A word alone is a picture's own name.
        if (!effect && a.n > 2 && a.at[2][0] && !strpbrk(a.at[2], "={")) { const char *n = ask_say(m, "name=%s", a.at[2]); size_t cap = 0; a.at[2] = mem_grow(m, NULL, &cap, strlen(n) + 1, 1); copy(a.at[2], n, strlen(n) + 1); }
        v = more(m, &a, 2);
        if (!v) { fputs("what follows is words such as clip=Walk size=400 times=[0,.5], or one JSON object, such as '{\"clip\": \"Walk\"}'\n", stderr); return 2; }
        stuff_doc_set(m, v, effect ? "kind" : "path", stuff_doc_text(m, a.at[1]));
    }
    if (!v) return usage();
    Bytes b = folder_text(m, v);
    Json req;
    JsonWrong w;
    if (!json_read(m, b.p, b.n, &req, &w)) { fprintf(stderr, "%s\n", w.why); return 2; }
    MakeTool *t = make_open(&(MakeSet){.threads = threads});
    AskMaker maker = ask_maker(t);
    // A film is written in for a moment where all else of ours is.
    const char *dir, *why;
    if (!folder_make(m, root, ".relay-art/renders/x", &dir, &why)) dir = root;
    FilmBy film = {.of = (void *)dir, .through = film_run};
    AskTool tool = {.root = root, .maker = &maker, .film = &film, .threads = threads};
    Doc *out = view ? ask_viewing(m, &tool, &req) : effect ? ask_smoke(m, &tool, &req) : ask_render(m, &tool, &req);
    bool good = !stuff_doc_is(stuff_doc_get(out, "ok"), JSON_FALSE);
    if (good) stuff_doc_set(m, out, "ok", stuff_doc_true(m, true));
    JsonOut o = json_out(m, pretty);
    stuff_doc_put(&o, out);
    fwrite(o.to.p, 1, o.to.n, stdout);
    putchar('\n');
    make_close(t);
    return good ? 0 : 1;
}
int main(int argc, char **argv) {
#ifdef M_MMAP_THRESHOLD
    // What is larger than this has a place of its own, which goes back to the machine the moment it is freed (src/mem.rs, `tidy`).
    mallopt(M_MMAP_THRESHOLD, 1 << 20);
#endif
    const char *recipe = NULL, *to = NULL, *kept = NULL, *root = ".";
    long cores = sysconf(_SC_NPROCESSORS_ONLN);
    unsigned threads = cores > 0 && cores < 1024 ? (unsigned)cores : 8;
    Mem m;
    LIST(const char *, Names);
    Names names = {0};
    if (argc > 1 && (!strcmp(argv[1], "render") || !strcmp(argv[1], "view") || !strcmp(argv[1], "effect"))) {
        mem_open(&m);
        int is = answer(&m, (Args){argc - 1, argv + 1}, threads);
        mem_close(&m);
        return is;
    }
    if (argc < 3 || strcmp(argv[1], "build")) return usage();
    mem_open(&m);
    int out = 0;
    for (int i = 2; i < argc && !out; i++) {
        const char **value = !strcmp(argv[i], "-o") ? &to : !strcmp(argv[i], "--kept") ? &kept : !strcmp(argv[i], "--root") ? &root : NULL;
        if (value || !strcmp(argv[i], "-j")) {
            if (i + 1 == argc) { out = usage(); break; }
            i++;
            if (value) { *value = argv[i]; continue; }
            char *end;
            long n = strtol(argv[i], &end, 10);
            if (*end || n < 1 || n > 1024) out = usage(); else threads = (unsigned)n;
        } else if (argv[i][0] == '-') out = usage();
        else if (!recipe) recipe = argv[i];
        else PUSH(&m, names, argv[i]);
    }
    if (!out && (!recipe || !to)) out = usage();
    if (!out) out = build(&m, recipe, names.p, names.n, to, threads, kept, root);
    mem_close(&m);
    return out;
}
#endif
