// Trees, rocks, land, water and what is built, by themselves, with no Rust round them, for the tools that find memory errors and threads
// that clash (check.sh).
//   test kinds         one of each kind and each word (said.h), each from two distances, on one thread and on four
//   test spoilt <n>    n of them with some of their numbers and words changed: refused with a reason, or made
//   test race <n>      n threads at once, with one memory of what was raised
// run: kinds
// run: spoilt 500
// threads: race 4
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include "world/tree.h"
#include "world/world.h"

static const char *const SAID[] = {
#include "world/said.h"
};
enum { MANY = sizeof SAID / sizeof *SAID };
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static uint64_t more(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 0x100000001B3u; return h ^ h >> 29; }
static uint64_t sum_mesh(uint64_t h, const Mesh *m) {
    const char *wrong = mesh_wrong(m);
    if (wrong) give_up(wrong);
    for (size_t i = 0; i < m->at.n; i++) for (int k = 0; k < 3; k++) { float x = AT(m->at, i).c[k]; if (x != x) x = 0.f; h = more(h, &x, 4); }
    return more(more(h, m->from.p, m->from.n * 4), m->corners.p, m->corners.n * 4);
}
/// What ivy climbs, a castle stands on or a ruin was: a box, whatever is asked for.
static Why thinned(void *of, Mem *m, const RShape *s, size_t most_, Mesh *out) {
    (void)of; (void)s; (void)most_;
    static const uint32_t FACES[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
    V3s at = {0}; Ids from = {0}, corners = {0};
    for (int i = 0; i < 8; i++) PUSH(m, at, v3(i & 1 ? 2.f : -2.f, i & 2 ? 1.f : -1.f, i & 4 ? 3.f : 0.f));
    PUSH(m, from, 0u);
    for (int f = 0; f < 6; f++) { for (int k = 0; k < 4; k++) PUSH(m, corners, FACES[f][k]); PUSH(m, from, (uint32_t)corners.n); }
    *out = mesh_of_faces(m, at, from, corners);
    return NULL;
}
static uint64_t grown(const char *said, int level, unsigned threads, WorldKept *kept, bool may_refuse, size_t *made) {
    Mem m; mem_open(&m);
    RGrown g; Mesh out = {0}; uint64_t h = 7; Text t = {said, strlen(said)};
    if (!recipe_read(&m, recipe_way_RGrown(), t, &g)) { if (!may_refuse) give_up("one of said.h cannot be read"); mem_close(&m); return 1; }
    if (level >= 0) g.level = (uint8_t)level;
    WorldNeeds needs = {NULL, threads, kept, thinned};
    Why why = wild_grow(&m, &g, &needs, &out);
    if (why) h = more(h, why, strlen(why)); else { h = sum_mesh(h, &out); if (made) ++*made; }
    mem_close(&m);
    return h;
}
static void kinds(void) {
    uint64_t h = 1; size_t made = 0; WorldKept kept;
    wild_keep(&kept);
    for (int i = 0; i < MANY; i++) for (int level = 1; level < 3; level++) {
        if (getenv("TELL")) fprintf(stderr, "%ld %.60s\n", (long)(clock() / 1000), SAID[i]);
        uint64_t a = grown(SAID[i], level, 1, NULL, false, &made), b = grown(SAID[i], level, 4, &kept, false, NULL);
        if (a != b) { printf("%s\n", SAID[i]); give_up("one thread and four do not make the same"); }
        h = more(h, &a, 8);
    }
    wild_forget(&kept);
    printf("%d kinds from two distances, %zu made: %016llx\n", MANY, made, (unsigned long long)h);
}
/// A land another call raised lies on the disk: what is read back grows the same.
static void laid(void) {
    char dir[] = "/tmp/art-land-XXXXXX", in[64];
    if (!mkdtemp(dir)) give_up("no folder to be had");
    Shelf shelf = {.dir = dir, .cap = 1 << 30};
    WorldKept had[2];
    uint64_t freed = 0;
    int many = 0;
    for (int k = 0; k < 2; k++) { wild_keep(&had[k]); had[k].shelf = &shelf; }
    for (int i = 0; i < MANY; i++) if (strstr(SAID[i], "Land")) { if (grown(SAID[i], 1, 2, &had[0], false, NULL) != grown(SAID[i], 1, 2, &had[1], false, NULL)) { printf("%s\n", SAID[i]); give_up("a land from the disk is another"); } many++; }
    for (int k = 0; k < 2; k++) wild_forget(&had[k]);
    shelf_trim(dir, 0, &freed);
    snprintf(in, sizeof in, "%s/land", dir);
    if (rmdir(in) || rmdir(dir) || !freed) give_up("no land was kept");
    printf("%d on the disk; ", many);
}
/// Digits changed for others, a sign put before a number, words cut: what is read of it is odd, but not so large that it takes for ever.
static void spoil(char *t, uint32_t *s) {
    size_t n = strlen(t), many = 1 + next(s) % 4;
    for (size_t k = 0; k < many; k++) for (int tries = 0; tries < 50; tries++) {
        size_t i = 1 + next(s) % (n - 1);
        if (t[i] >= '1' && t[i] <= '9' && t[i - 1] != '.' && next(s) % 3) { t[i] = (char)('1' + next(s) % 9); break; }
        if (t[i] >= '1' && t[i] <= '9' && t[i - 1] == ' ') { t[i] = "-0"[next(s) % 2]; break; }
        if (t[i] >= 'a' && t[i] <= 'z' && next(s) % 40 == 0) { t[i] = 'q'; break; }
    }
}
static void spoilt(int n) {
    uint64_t h = 1; size_t made = 0; static char t[4096];
    for (int i = 0; i < n; i++) {
        uint32_t s = (uint32_t)i * 2654435761u + 5;
        const char *of = SAID[next(&s) % MANY];
        if (strlen(of) >= sizeof t) continue;
        memcpy(t, of, strlen(of) + 1);
        spoil(t, &s);
        if (getenv("TELL")) { fprintf(stderr, "%d %s\n", i, t); }
        uint64_t a = grown(t, 1 + (int)(next(&s) % 2), 1, NULL, true, &made);
        h = more(h, &a, 8);
    }
    printf("%d spoilt, %zu made: %016llx\n", n, made, (unsigned long long)h);
}
typedef struct { WorldKept *kept; uint64_t h; } Racer;
static void *run(void *of) { Racer *r = of; for (int i = 0; i < MANY; i++) { uint64_t a = grown(SAID[i], 2, 3, r->kept, false, NULL); r->h = more(r->h, &a, 8); } return NULL; }
static void race(int n) {
    WorldKept kept; pthread_t t[16]; Racer r[16];
    if (n > 16) n = 16;
    wild_keep(&kept);
    for (int i = 0; i < n; i++) { r[i] = (Racer){&kept, 1}; if (pthread_create(&t[i], NULL, run, &r[i])) give_up("no thread"); }
    for (int i = 0; i < n; i++) pthread_join(t[i], NULL);
    for (int i = 1; i < n; i++) if (r[i].h != r[0].h) give_up("two threads did not make the same");
    wild_forget(&kept);
    printf("%d threads alike: %016llx\n", n, (unsigned long long)r[0].h);
}
/// The roots of a flat crown's rolls are those `pow` gives, as in the Rust: these three are not what `sqrt` gives.
static void rooted(void) {
    static const double ROLLS[] = {0x1.1eaeec862c1b5p-1, 0x1.e6830444a3a82p-1, 0x1.5e00f754e59ap-3};
    volatile double half = 0.5;
    for (size_t i = 0; i < COUNT(ROLLS); i++) if (grove_out(ROLLS[i], false) != pow(ROLLS[i], half)) give_up("a flat crown's roll is not rooted as the Rust roots it");
}
/// A flat crown with no bare trunk under it had a trunk of no height, and places that were 0 / 0.
static void bare(void) {
    static const char *const FLAT[] = {"umbrella", "giant"};
    for (size_t i = 0; i < COUNT(FLAT); i++) for (uint8_t part = 0; part < (i ? 1 : 2); part++) {
        Mem mem, *m = &mem;
        mem_open(m);
        const RGrown g = {.what = {.is = GROWN_KIND_TREE, .tree = {.kind = recipe_words(FLAT[i]), .high = 14., .wide = 18.9, .seed = 6, .leaves = 1., .own.clear = {true, 0.}}}, .part = part, .level = 1};
        const WorldNeeds needs = {NULL, 2, NULL, thinned};
        Mesh out = {0};
        if (wild_grow(m, &g, &needs, &out)) give_up("no tree without a bare trunk");
        for (size_t p = 0; p < out.at.n; p++) if (!(len(AT(out.at, p)) < 100.f)) give_up("a tree has places that are none");
        mem_close(m);
    }
}
int main(int argc, char **argv) {
    const char *what = argc > 1 ? argv[1] : "kinds"; int n = argc > 2 ? atoi(argv[2]) : 100;
    if (!strcmp(what, "kinds")) { rooted(); bare(); laid(); kinds(); } else if (!strcmp(what, "spoilt")) spoilt(n); else race(n);
    return 0;
}
