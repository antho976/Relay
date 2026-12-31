// relay-art without any Rust: a recipe (docs/ART.md) made into the files a game reads.
//
//   art build <recipe.star> [names ..] -o <folder> [-j <threads>] [--kept <folder>] [--root <folder>]
//   art asks ..                      answers calls for whoever started it (c/service/guard.h)
//   art <anything else>              the calls, the daemon and MCP as relay-art has them (c/service/words.c, src/main.rs)
//
// --kept: where what took long is kept from one run to the next. --root: the folder that holds all a recipe may read; else this one.
// 0: made. 1: something is wrong with the recipe, or a file could not be written, and stderr says what. 2: not asked as above.
//
// Built by c/art/build.sh, which says ART_PROGRAM; without it there is nothing here, so that what builds every .c of c/ gets no `main`.
#pragma GCC diagnostic ignored "-Wpragmas"
#pragma GCC diagnostic ignored "-Wunknown-warning-option"
#pragma GCC diagnostic ignored "-Wc23-extensions"
#include "door/sums.h"
#include "far/far.h"
#include "make/make.h"
#include "service/daemon.h"
#ifdef ART_PROGRAM
#ifdef ART_TRIALS
#include "service/trial.h"
#endif
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <sys/stat.h>
#include <unistd.h>

#if defined(__AVX512BW__) || defined(__AVX2__)
/// Before all else, and in words any x86-64 knows: a program for a newer processor would only end with SIGILL, wherever it came to it first.
__attribute__((constructor(101), target("no-avx,no-avx2,no-avx512f"))) static void fits(void) {
    static const char NO[] = "relay-art was built for a newer processor than this one: c/install.sh here builds it anew, or FOR=any c/art/build.sh for every one\n";
    __builtin_cpu_init();
#ifdef __AVX512BW__
    if (__builtin_cpu_supports("x86-64-v4")) return;
#else
    if (__builtin_cpu_supports("x86-64-v3")) return;
#endif
    if (write(2, NO, sizeof NO - 1) < 0) _exit(127);
    _exit(126);
}
#endif
static int usage(void) {
    fputs("art build <recipe.star> [names ..] -o <folder> [-j <threads>] [--kept <folder>] [--root <folder>]\n", stderr);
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
    t->stand = afar_stand;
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
#ifdef ART_SUMS
static const char SUMS_[] = {
#embed ART_SUMS
};
#endif
int main(int argc, char **argv) {
#ifdef ART_SUMS
    door_sums = (DoorSums){SUMS_, sizeof SUMS_};
#endif
#ifdef M_MMAP_THRESHOLD
    // What is larger than this has a place of its own, which goes back to the machine the moment it is freed (src/mem.rs, `tidy`).
    mallopt(M_MMAP_THRESHOLD, 1 << 20);
#endif
    if (argc > 1 && !strcmp(argv[1], "asks")) return guard_work(argc - 2, argv + 2);
    bool folder_said = false;
    for (int i = 2; i < argc; i++) folder_said |= !strcmp(argv[i], "-o");
    if (argc < 2 || strcmp(argv[1], "build") || !folder_said) return serve_words(argc, argv);
    const char *recipe = NULL, *to = NULL, *kept = NULL, *root = ".";
    long cores = sysconf(_SC_NPROCESSORS_ONLN);
    unsigned threads = cores > 0 && cores < 1024 ? (unsigned)cores : 8;
    Mem m;
    LIST(const char *, Names);
    Names names = {0};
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
