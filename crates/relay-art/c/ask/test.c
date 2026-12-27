// Asks for pictures by themselves, with no Rust round them, for the tools that find memory errors and threads that clash (check.sh).
//   test words <n>    n asks of a picture, spoilt at random in their words, numbers and brackets: read, or refused with a reason
//   test files <n>    n .glb files spoilt at random: read, or refused with a reason
//   test calls <n>    n whole asks of a small recipe, some spoilt, with one thread and with three: the same files, the same words
// run: words 6000
// run: files 1500
// run: calls 36
// threads: calls 8
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "ask/call.h"
#include "ask/thing.h"
#include "view/folder.h"

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static uint64_t hashed(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }

static const char RECIPE[] =
    "stone = tex.tile(\"T_Slab\", tex.like(\"stone\"), metres = 1, size = 64)\n"
    "effect(\"Orb\", \"orb\", at=[0, 0, .3], size=.2)\neffect(\"Fire\", \"flame\", like=\"candle\", at=\"Wick\", size=.1)\n"
    "a = Asset(\"SM_Block\")\na.add(solid.box((.3, .3, .3), at=(0, 0, .15)), \"Gold\")\na.add(solid.box((.05, .05, .1), at=(0, 0, .35)), \"Wick\")\na.done()\n"
    "p = Asset(\"SM_Cup\")\np.add(solid.box((.1, .1, .12), at=(0, 0, .06)), \"Tin\")\np.texture({\"Tin\": tex.like(\"steel\")}, size = 64)\np.done()\n"
    "render(\"near\", of=\"SM_Block\", size=[24, 16], samples=1, camera={\"on\": \"Wick\", \"near\": .2})\n";
static const char *const ASKS[] = {
    "{\"path\":\"a.star\",\"of\":\"SM_Block\",\"size\":20,\"samples\":1}",
    "{\"path\":\"a.star\",\"of\":[\"SM_Block\",{\"of\":\"SM_Cup\",\"at\":[0.4,0,0],\"rot\":[0,20,0],\"mats\":{\"*\":{\"rough\":0.9,\"color\":\"#ff2200\"}}}],\"size\":[24,16],\"samples\":2,\"camera\":{\"turn\":40,\"tilt\":20,\"lens\":35},\"light\":\"night\"}",
    "{\"path\":\"a.star\",\"name\":\"near\"}",
    "{\"path\":\"a.star\",\"of\":\"SM_Cup\",\"size\":20,\"samples\":1,\"camera\":{\"on\":\"Tin\",\"near\":0.1},\"floor\":\"T_Slab\",\"exr\":true}",
    "{\"path\":\"a.star\",\"of\":\"SM_Block\",\"effects\":[\"Fire\",{\"kind\":\"smoke\",\"at\":[0,0,0.4],\"size\":0.2}],\"size\":20,\"samples\":1,\"time\":0.5}",
    "{\"path\":\"a.star\",\"of\":\"SM_Block\",\"size\":16,\"samples\":1,\"camera\":[{\"name\":\"a\",\"turn\":10},{\"name\":\"b\",\"from\":[1,1,1],\"to\":[0,0,0]}],\"depth\":true,\"background\":\"#203040\"}",
    "{\"path\":\"a.star\",\"of\":\"SM_Block\",\"size\":16,\"samples\":1,\"light\":{\"sun\":{\"turn\":30,\"tilt\":20,\"power\":2,\"color\":[1,0.8,0.6]},\"sky\":0.4,\"lamps\":[{\"at\":[1,1,1],\"power\":20,\"color\":\"#ffeeaa\"}]},\"mood\":{\"fog\":0.1}}",
    "{\"path\":\"a.star\",\"of\":\"SM_Block\",\"sheet\":{\"frames\":3,\"spin\":true},\"size\":16,\"samples\":1}",
    "{\"path\":\"a.star\",\"of\":\"SM_Pole\",\"size\":16}",
    "{\"path\":\"a.star\",\"asset\":\"SM_Block\",\"size\":64,\"overlay\":\"parts\"}",
    "{\"path\":\"a.star\",\"asset\":\"T_Slab\",\"size\":64}",
    "{\"kind\":\"flame\",\"size\":32,\"count\":2,\"like\":\"torch\"}",
};
enum { MANY = sizeof ASKS / sizeof *ASKS };
/// An ask with one of its words, numbers or brackets put for another, or a byte that is anything.
static Bytes spoilt(Mem *m, const char *a, uint32_t *s, uint32_t times) {
    static const char *const ODD[] = {"null", "-1", "0", "1e300", "-1e-9", "\"x\"", "[]", "{}", "[0,0]", "true", "false", "99999999999", "0.5", "\"Gold\"", "[1,2,3]", "\"#12\"", "\"a.star\"", "[[1,2],3]", "{\"at\":4}", "\"\\u00e9\"", "\"\""};
    Bytes b = {0};
    bytes_put(m, &b, a, strlen(a));
    for (; times; times--) {
        size_t at = next(s) % b.n, to = at;
        if (next(s) % 8 == 0) { b.p[at] = (uint8_t)next(s); continue; }
        while (at && !strchr(":,[", b.p[at - 1])) at--;
        while (to < b.n && !strchr(",]}", b.p[to])) to++;
        const char *odd = SPOT(ODD, next(s) % (sizeof ODD / sizeof *ODD));
        Bytes c = {0};
        bytes_put(m, &c, b.p, at);
        bytes_put(m, &c, odd, strlen(odd));
        if (to > at) bytes_put(m, &c, b.p + to, b.n - to);
        b = c;
    }
    return b;
}
static int words(int n) {
    uint32_t s = 3;
    int good = 0, bad = 0, none = 0;
    uint64_t h = 1;
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        Star *star = star_open(&m, NULL);
        // What a call says beside the picture is not of the ask.
        const char *a_ = SPOT(ASKS, next(&s) % (MANY - 3)), *path = "{\"path\":\"a.star\",";
        char own[1024];
        snprintf(own, sizeof own, "{%s", a_ + strlen(path));
        Bytes b = spoilt(&m, own, &s, (uint32_t)i % 4);
        Json j;
        JsonWrong w;
        Ask a;
        if (!json_read(&m, b.p, b.n, &j, &w)) none++;
        else if (ask_read(star, &j, &a)) good++;
        else {
            const StarWrong *why = star_wrong(star);
            if (!why || !why->why.n) SAY("refused without a reason: %.*s\n", (int)b.n, (const char *)b.p);
            h = hashed(h, why->why.p, why->why.n);
            bad++;
        }
        mem_close(&m);
    }
    printf("%d read, %d refused, %d no JSON, %016llx\n", good, bad, none, (unsigned long long)h);
    return 0;
}

typedef struct { MakeTool *t; AskMaker maker; } Maker;
static Maker maker(unsigned threads) { MakeTool *t = make_open(&(MakeSet){.threads = threads}); return (Maker){t, ask_maker(t)}; }
static int files(int n) {
    Mem m;
    mem_open(&m);
    Maker k = maker(2);
    const RRecipe *r;
    AskWrong w;
    Bytes glb[2];
    uint32_t s = 5;
    int good = 0;
    uint64_t h = 1;
    if (!k.maker.recipe(k.maker.of, &m, "a.star", RECIPE, sizeof RECIPE - 1, &r, &w)) SAY("%s\n", w.message);
    for (size_t i = 0; i < 2; i++) if (!k.maker.asset(k.maker.of, &m, &r->assets.p[i], i ? "SM_Cup" : "SM_Block", 0, &glb[i], NULL, &w)) SAY("%s\n", w.message);
    for (int i = 0; i < n; i++) {
        Mem o;
        mem_open(&o);
        const Bytes *was = &glb[i % 2];
        Bytes b = {0};
        DrawModel a;
        Look look;
        Notes notes = {0};
        const char *why = NULL;
        bytes_put(&o, &b, was->p, was->n);
        // Most often in its words, which are at its beginning.
        for (uint32_t t = (uint32_t)i % 5; t; t--) AT(b, next(&s) % (next(&s) % 4 ? 1500 : b.n)) = (uint8_t)(next(&s) % 3 ? '0' + next(&s) % 10 : next(&s));
        if (i % 7 == 6) b.n = next(&s) % b.n;
        if (thing_read(&o, b.p, b.n, "x", &a, &look, &notes, &why)) { good++; h = hashed(h, a.mesh.at.p, a.mesh.at.n * 12); }
        else if (!why || !*why) SAY("refused without a reason\n");
        else h = hashed(h, why, strlen(why));
        mem_close(&o);
    }
    make_close(k.t);
    mem_close(&m);
    printf("%d of %d read, %016llx\n", good, n, (unsigned long long)h);
    return 0;
}

/// Every file of a folder of ours, as one number; or gone, and the folder with them.
static uint64_t folder(const char *path, bool gone) {
    uint64_t h = 0;
    DIR *d = opendir(path);
    if (!d) return 0;
    for (struct dirent *e; (e = readdir(d));) {
        char at[4096];
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || snprintf(at, sizeof at, "%s/%s", path, e->d_name) >= (int)sizeof at) continue;
        if (e->d_type == DT_DIR) { h += folder(at, gone); continue; }
        if (gone) { unlink(at); continue; }
        // How long it took is said in what is kept of an ask.
        FILE *f = strstr(at, ".last.json") ? NULL : fopen(at, "rb");
        if (!f) continue;
        uint64_t one = hashed(7, e->d_name, strlen(e->d_name));
        uint8_t b[4096];
        for (size_t n; (n = fread(b, 1, sizeof b, f)) > 0;) one = hashed(one, b, n);
        fclose(f);
        h += one;
    }
    closedir(d);
    if (gone) rmdir(path);
    return h;
}
static uint64_t call(const char *root, unsigned threads, const Bytes *ask, size_t which, bool *good) {
    Mem m;
    mem_open(&m);
    Maker k = maker(threads);
    AskTool t = {.root = root, .maker = &k.maker, .threads = threads};
    Json j;
    JsonWrong w;
    uint64_t h = 1;
    *good = false;
    if (json_read(&m, ask->p, ask->n, &j, &w) && j.kind == JSON_OBJECT) {
        Doc *d = which == MANY - 1 ? ask_smoke(&m, &t, &j) : which >= MANY - 3 ? ask_viewing(&m, &t, &j) : ask_render(&m, &t, &j);
        *good = !stuff_doc_is(stuff_doc_get(d, "ok"), JSON_FALSE);
        if (!*good) { const Doc *why = stuff_doc_get(stuff_doc_get(d, "error"), "message"); if (!why || !why->n) SAY("refused without a reason\n"); h = hashed(h, why->text, why->n); if (getenv("SAID")) printf("%.*s\n", (int)why->n, why->text); }
    }
    make_close(k.t);
    mem_close(&m);
    return h;
}
static int calls(int n) {
    char dir[2][32] = {"/tmp/art-ask-XXXXXX", "/tmp/art-ask-XXXXXX"};
    uint32_t s = 11;
    int good = 0;
    uint64_t h = 1;
    for (int i = 0; i < 2; i++) {
        char at[64];
        if (!mkdtemp(dir[i]) || snprintf(at, sizeof at, "%s/a.star", dir[i]) >= (int)sizeof at) SAY("no folder to be had\n");
        FILE *f = fopen(at, "wb");
        if (!f || fwrite(RECIPE, 1, sizeof RECIPE - 1, f) != sizeof RECIPE - 1 || fclose(f)) SAY("no file to be had\n");
    }
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        size_t which = (size_t)i % MANY;
        Bytes b = spoilt(&m, ASKS[which], &s, (uint32_t)i / MANY % 3);
        // One that is spoilt may ask for a picture that takes an hour.
        const char *big = "99999999999";
        bool one, two;
        if (i >= MANY && (memmem(b.p, b.n, big, strlen(big)) || memmem(b.p, b.n, "1e300", 5))) { mem_close(&m); continue; }
        uint64_t x = call(dir[0], 1, &b, which, &one), y = call(dir[1], 3, &b, which, &two);
        if (x != y || one != two) SAY("three threads say another thing of %.*s\n", (int)b.n, (const char *)b.p);
        good += one;
        h = (h ^ x) * 1099511628211u;
        mem_close(&m);
    }
    uint64_t a = folder(dir[0], false), b = folder(dir[1], false);
    folder(dir[0], true);
    folder(dir[1], true);
    if (a != b) SAY("three threads make other files\n");
    printf("%d of %d asks answered, %016llx %016llx\n", good, n, (unsigned long long)h, (unsigned long long)a);
    return 0;
}
int main(int argc, char **argv) {
    if (argc < 3) return 2;
    int n = atoi(argv[2]);
    return !strcmp(argv[1], "words") ? words(n) : !strcmp(argv[1], "files") ? files(n) : !strcmp(argv[1], "calls") ? calls(n) : 2;
}
