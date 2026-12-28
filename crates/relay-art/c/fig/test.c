// Whole figures by themselves, with no Rust round them, for the tools that find memory errors and threads that clash (check.sh). People and
// beasts take too long for all of those: tests/c_figure.rs makes them under one (CHECK=1).
//   test all <recipes>          each on one thread, on eight and again: the same to the last byte
//   test fuzz <recipes> <n>     n times one of their lines, spoilt at random: made, or refused with a reason
//   test files <recipes> <n>    a body written, in a .glb, and one in a .fbx, n times cut short or changed and read: a body, or a reason
//   test race <recipes> <n>     n threads that make them at once, each with a tool of its own
//   test held <recipes> <n>     each on four threads: never more than n megabytes of ours at once. Two thirds of what it took is free to grow; before a
//                               step let go of what it made on the way (mem_keep) each took several times as much
//   test speed <recipes> <n>    the least of n times, on one thread and on eight
// run: all ../tests/c_fig/light.star
// run: fuzz ../tests/c_fig/light.star 300
// run: files ../tests/c_fig/light.star 3000
// run: held ../tests/c_fig/worn.star 430
// threads: all ../tests/c_fig/light.star
// threads: race ../tests/c_fig/light.star 3
#include "make/make.h"
#include "fig/ask.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
enum { MOST = 32, ROOM = 1 << 14 };
static char folder[] = "/tmp/art-fig-XXXXXX";
static const char *text[MOST];                                 // each recipe, NUL at its end
static size_t many;
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static uint64_t hashed(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }

/// All the files of a recipe as one number; `first`: the first of them is put there.
static uint64_t make(MakeTool *t, const char *of, size_t *files, size_t *bytes, bool must, Bytes *first, Mem *to) {
    Mem m; MakeFiles out; MakeNotes notes; MakeWrong wrong; uint64_t h = 14695981039346656037u;
    mem_open(&m);
    if (make_recipe(t, &m, &(MakeAsk){.file = "test.star", .text = of, .n = strlen(of), .root = folder}, &out, &notes, &wrong)) {
        for (size_t i = 0; i < out.n; i++) { h = hashed(hashed(h, out.p[i].name, strlen(out.p[i].name)), out.p[i].b.p, out.p[i].b.n); *bytes += out.p[i].b.n; }
        for (size_t i = 0; i < notes.n; i++) h = hashed(h, notes.p[i], strlen(notes.p[i]));
        *files += out.n;
        if (first && out.n) for (size_t i = 0; i < out.p[0].b.n; i++) PUSH(to, *first, out.p[0].b.p[i]);
    } else {
        if (must) SAY("%u:%u: %s\nof%s\n", wrong.line, wrong.col, wrong.message, of);
        if (!wrong.message || !*wrong.message || out.n) SAY("refused without a reason\n");
        if (getenv("SAID")) printf("  %s\n", wrong.message);
        h = hashed(1, wrong.message, strlen(wrong.message));
    }
    mem_close(&m);
    return h;
}
static uint64_t every(unsigned threads, size_t *files, size_t *bytes) {
    MakeTool *t = make_open(&(MakeSet){.threads = threads}); uint64_t h = 0;
    for (size_t i = 0; i < many; i++) h = h * 31 + make(t, text[i], files, bytes, true, NULL, NULL);
    make_close(t);
    return h;
}
static void *runs(void *of) { size_t files = 0, bytes = 0; *(uint64_t *)of = every(2, &files, &bytes); return NULL; }

static void put(const char *name, Bytes b) {
    char path[64];
    snprintf(path, sizeof path, "%s/%s", folder, name);
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(b.p, 1, b.n, f) != b.n || fclose(f)) SAY("%s cannot be written\n", path);
}
static Bytes got(Mem *m, const char *path) {
    Bytes b = {0}; int c; FILE *f = fopen(path, "rb");
    if (!f) SAY("no %s\n", path);
    while ((c = fgetc(f)) != EOF) PUSH(m, b, (uint8_t)c);
    fclose(f);
    return b;
}
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec * 1e-9; }

static void fuzz(size_t times) {
    static const char *const ODD[] = {"None", "-1", "0", "1e300", "nan", "\"x\"", "()", "[]", "f", "(0, 0, 0)", "\"head\"", "\"root\"", "99999", ".0001", "True"};
    uint32_t s = 11; size_t files = 0, bytes = 0, good = 0; char *room = malloc(ROOM); MakeTool *t = make_open(&(MakeSet){.threads = 2});
    if (!room) exit(1);
    for (size_t i = 0; i < times; i++) {
        const char *of = text[next(&s) % many]; size_t n = strlen(of), from = next(&s) % n, end, was = files;
        // Where a value begins and where it ends, more often than not.
        for (int k = 0; k < 40 && !strchr("=(,", of[from]); k++) from = next(&s) % n;
        end = ++from > n ? (from = n) : from;
        while (end < n && !strchr(",)\n", of[end])) end++;
        if (snprintf(room, ROOM, "%.*s%s%s", (int)from, of, next(&s) % 5 ? ODD[next(&s) % (sizeof ODD / sizeof *ODD)] : "", of + end) >= ROOM) continue;
        make(t, room, &files, &bytes, false, NULL, NULL);
        good += files > was;
    }
    make_close(t);
    free(room);
    printf("%zu spoilt, %zu made all the same, %zu files\n", times, good, files);
}
static void files(const Bytes *of, size_t kinds, size_t times) {
    uint32_t s = 5; size_t good = 0, points = 0;
    for (size_t i = 0; i < times; i++) {
        const Bytes *b = &of[i % kinds]; Mem m; Bytes x = {0}; Mesh mesh; FigNotes mats = {0}; const char *why = NULL;
        mem_open(&m);
        SIZED(&m, x, b->n);
        memcpy(x.p, b->p, b->n);
        // Most of what matters stands in its words, which are at the beginning.
        for (uint32_t k = 0, n = 1 + next(&s) % 6; k < n; k++) x.p[next(&s) % (next(&s) % 4 ? (x.n < 6000 ? x.n : 6000) : x.n)] = next(&s) % 3 ? (uint8_t)("0123456789-.,[]{}\""[next(&s) % 18]) : (uint8_t)next(&s);
        if (next(&s) % 8 == 0) x.n = next(&s) % x.n;
        if (fig_mesh_in(&m, x.p, x.n, "spoilt", &mesh, &mats, &why)) { good++; points += mesh.at.n; } else if (!why || !*why) SAY("refused without a reason\n");
        mem_close(&m);
    }
    printf("%zu files spoilt, %zu read all the same, %zu points\n", times, good, points);
}
int main(int n, char **a) {
    if (n < 3 || !mkdtemp(folder)) return 1;
    Mem m; mem_open(&m);
    Bytes all = got(&m, a[2]), kinds[2] = {{0}, {0}}; size_t times = n > 3 ? (size_t)atoi(a[3]) : 0, made = 0, bytes = 0;
    PUSH(&m, all, 0);
    char *p = strstr((char *)all.p, "\n# ---\n");
    for (; p && many < MOST; many++) { text[many] = p + 1; char *q = strstr(p + 1, "\n# ---\n"); if (q) *q = 0; p = q; }
    if (!many) SAY("no recipe\n");
    char path[512];
    snprintf(path, sizeof path, "%.*sbody.fbx", (int)(strrchr(a[2], '/') + 1 - a[2]), a[2]);
    kinds[1] = got(&m, path);
    put("body.fbx", kinds[1]);
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    make(t, text[0], &made, &bytes, true, &kinds[0], &m);
    make_close(t);
    put("body.glb", kinds[0]);
    made = bytes = 0;
    if (!strcmp(a[1], "all")) {
        uint64_t h = every(1, &made, &bytes); size_t f = 0, b = 0;
        if (every(8, &f, &b) != h || every(8, &f, &b) != h) SAY("not the same on eight threads\n");
        printf("%zu recipes, %zu files, %zu bytes, %016llx\n", many, made, bytes, (unsigned long long)h);
    } else if (!strcmp(a[1], "race")) {
        pthread_t on[16]; uint64_t h[16] = {0}; if (times > 16) times = 16;
        for (size_t i = 0; i < times; i++) if (pthread_create(&on[i], NULL, runs, &h[i])) return 1;
        for (size_t i = 0; i < times; i++) pthread_join(on[i], NULL);
        for (size_t i = 0; i < times; i++) if (h[i] != h[0]) SAY("not the same side by side\n");
        printf("%zu threads, %zu recipes each\n", times, many);
    } else if (!strcmp(a[1], "held")) {
        for (size_t i = 0, all_ = many; i < all_; i++) {
            text[0] = text[i]; many = 1;
            mem_most();
            every(4, &made, &bytes);
            const size_t held = mem_most() >> 20;
            if (getenv("SAID")) printf("%zu MB\n", held);
            if (held > times) SAY("%zu megabytes at once, and no more than %zu are needed\nof%s\n", held, times, text[0]);
        }
        printf("%zu files, %zu bytes, within %zu megabytes\n", made, bytes, times);
    } else if (!strcmp(a[1], "speed")) {
        for (unsigned k = 1; k <= 8; k += 7) { double best = 1e9; for (size_t i = 0; i < times; i++) { double from = now(); every(k, &made, &bytes); double d = now() - from; if (d < best) best = d; } printf("%u threads: %.1f ms\n", k, best * 1e3); }
    } else if (!strcmp(a[1], "fuzz")) fuzz(times);
    else files(kinds, 2, times);
    snprintf(path, sizeof path, "%s/body.glb", folder); unlink(path);
    snprintf(path, sizeof path, "%s/body.fbx", folder); unlink(path);
    rmdir(folder);
    mem_close(&m);
    return 0;
}
