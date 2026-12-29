// Whole assets by themselves, with no Rust round them, for the tools that find memory errors and threads that clash (check.sh).
//   test all <recipe>        everything it makes on one thread, on eight, again by the same tool, and off the shelf: the same to the last byte,
//                            and files of the shelf cut short or changed are not read
//   test fuzz <recipe> <n>   n times one of its lines, spoilt at random: made, or refused with a reason
//   test race <recipe> <n>   n threads that make it at once with one tool and one shelf
//   test room <n>            turns at memory: n threads, never more at once than there is room for
// run: all ../tests/whole/small.star
// run: all ../tests/whole/clay.star
// run: fuzz ../tests/whole/small.star 120
// run: room 6
// threads: race ../tests/whole/small.star 3
// threads: room 6
#include "make/make.h"
#include "make/in.h"
#include <dirent.h>
#include <unistd.h>

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static uint64_t hashed(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }
typedef struct { const char *text; size_t n; } Line1;
static uint64_t make(MakeTool *t, const char *text, size_t n, size_t *files, size_t *bytes, bool must) {
    Mem m;
    mem_open(&m);
    MakeFiles out;
    MakeNotes notes;
    MakeWrong wrong;
    MakeAsk ask = {.file = "test.star", .text = text, .n = n, .root = "../tests/whole"};
    uint64_t h = 14695981039346656037u;
    if (make_recipe(t, &m, &ask, &out, &notes, &wrong)) {
        for (size_t i = 0; i < out.n; i++) { h = hashed(h, out.p[i].name, strlen(out.p[i].name)); h = hashed(h, out.p[i].b.p, out.p[i].b.n); *bytes += out.p[i].b.n; }
        *files += out.n;
    } else {
        if (must) SAY("%u:%u: %s\n", wrong.line, wrong.col, wrong.message);
        if (!wrong.message || !*wrong.message || out.n) SAY("refused without a reason\n");
        if (getenv("SAID")) printf("  %s\n", wrong.message);
        h = hashed(1, wrong.message, strlen(wrong.message));
    }
    mem_close(&m);
    return h;
}
static void counts(void *of, const Mesh *finished, const RAssetRecipe *a) {
    if (!finished->at.n || !a->name.n) SAY("shown an asset that is nothing\n");
    atomic_fetch_add((_Atomic size_t *)of, 1);
}
/// Who asked to see what is made sees each of it, off the shelf or not, and gets the same files.
static void seen(const char *text, size_t n, const char *shelf, uint64_t same) {
    _Atomic size_t many = 0;
    size_t f = 0, b = 0;
    MakeTool *t = make_open(&(MakeSet){2, shelf});
    t->seen = counts;
    t->seen_of = &many;
    if (make(t, text, n, &f, &b, true) != same) SAY("seen, it is another\n");
    size_t first = many;
    if (!first || make(t, text, n, &f, &b, true) != same || many != 2 * first) SAY("%zu assets seen, then %zu\n", first, (size_t)many - first);
    make_close(t);
}
static uint64_t alone(const char *text, size_t n, unsigned threads, const char *shelf, size_t *files, size_t *bytes) {
    MakeTool *t = make_open(&(MakeSet){threads, shelf});
    uint64_t a = make(t, text, n, files, bytes, true);
    size_t f = 0, b = 0;
    if (make(t, text, n, &f, &b, true) != a) SAY("a second time it is another\n");
    make_close(t);
    return a;
}
/// Every file of a folder, spoilt; or gone, and the folder with them.
static void folder(const char *path, bool gone, uint32_t *s) {
    DIR *d = opendir(path);
    if (!d) return;
    for (struct dirent *e; (e = readdir(d));) {
        char at[4096];
        if (e->d_name[0] == '.' || snprintf(at, sizeof at, "%s/%s", path, e->d_name) >= (int)sizeof at) continue;
        if (e->d_type == DT_DIR) { folder(at, gone, s); continue; }
        if (gone) { unlink(at); continue; }
        FILE *f = fopen(at, "r+b");
        if (!f) continue;
        fseek(f, 0, SEEK_END);
        long n = ftell(f);
        if (n > 0 && next(s) % 2) { if (ftruncate(fileno(f), (long)(next(s) % (uint32_t)n))) SAY("cannot cut %s\n", at); }
        else if (n > 0) { fseek(f, (long)(next(s) % (uint32_t)n), SEEK_SET); fputc((int)(next(s) & 255), f); }
        fclose(f);
    }
    closedir(d);
    if (gone) rmdir(path);
}
typedef struct { MakeTool *t; const char *text; size_t n; uint64_t h; } Run;
static void *runs(void *of) { Run *r = of; size_t f = 0, b = 0; r->h = make(r->t, r->text, r->n, &f, &b, true); return NULL; }

static size_t few(void) { return 1000; }
typedef struct { MakeTurns *t; _Atomic int *at; } Wait;
static void *waits(void *of) {
    Wait *w = of;
    for (int i = 0; i < 3; i++) {
        make_turn(w->t, of, 400, few, 60.);
        if (atomic_fetch_add(w->at, 1)) SAY("two at once where there was room for one\n");
        usleep(2000);
        atomic_fetch_sub(w->at, 1);
        make_turn_over(w->t, of, 400);
    }
    return NULL;
}
static int room(int many) {
    MakeTurns t;
    _Atomic int at = 0;
    pthread_t on[16];
    Wait w[16];
    make_turns(&t);
    if (many > 16) many = 16;
    for (int i = 0; i < many; i++) { w[i] = (Wait){&t, &at}; if (pthread_create(&on[i], NULL, waits, &w[i])) return 1; }
    for (int i = 0; i < many; i++) pthread_join(on[i], NULL);
    // Nobody waits for itself, nor for ever.
    int a = 0, b = 0;
    make_turn(&t, &a, 900, few, 60.);
    make_turn(&t, &a, 900, few, 60.);
    double from = make_now();
    make_turn(&t, &b, 900, few, .2);
    if (make_now() - from < .15) SAY("it did not wait\n");
    make_turns_done(&t);
    if (make_left() < 1 << 20) SAY("no memory at all?\n");
    printf("%d threads took turns\n", many);
    return 0;
}

/// A model's file is as large as it is, and nothing is left of the making of it.
static void bare_file(void) {
    Mem m, own;
    mem_open(&m); mem_open(&own);
    V3s at = {0};
    Tris tris = {0};
    for (uint32_t i = 0; i < 3000; i++) { for (uint32_t k = 0; k < 3; k++) PUSH(&own, at, v3((float)i, (float)k, (float)(k & 1))); PUSH(&own, tris, (Tri){{i * 3, i * 3 + 1, i * 3 + 2}}); }
    const Mesh mesh = mesh_of_tris(&own, at, tris);
    Words mats = {0};
    for (int i = 0; i < 40; i++) PUSH(&own, mats, make_say(&own, "Mat_%d", i));
    RStuffs worn = {0};
    PUSH(&own, worn, ((RStuff){.name = recipe_words("Other")}));
    const Meshes none = {0};
    Why why = NULL;
    const Bytes b = make_glb(&m, "SM_Bare", &mesh, mats, &none, NULL, &worn, &why);
    if (why || b.n < 1000) SAY("no file: %s\n", why ? why : "");
    if (b.cap != b.n || mem_held(&m) > b.n + 1024) SAY("a file of %zu bytes in a room of %zu, and %zu are held\n", b.n, b.cap, mem_held(&m));
    mem_close(&own); mem_close(&m);
}
/// A rock is cut from a field many times as large as itself, which goes with the step that made it.
static void bare_step(void) {
    static const char SAID[] = "a = Asset(\"SM_R\"); a.add(world.rock((2, 2, 2), \"boulder\", seed=9), \"Rock\"); a.done(\"none\")\n";
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    Mem m, own;
    mem_open(&m); mem_open(&own);
    CallStore said; CallWrong wrong = {0}; StarRules rules = star_rules();
    rules.file = "rock.star";
    if (!call_eval(&own, &rules, SAID, sizeof SAID - 1, make_helped(t), &said, &wrong) || !call_settle(&said, &wrong)) SAY("no recipe: %.*s\n", (int)wrong.message.n, wrong.message.p);
    MakeNeeds needs;
    make_needs(&needs, t, 2);
    const Shape of = make_shape(&own, &said.recipe.assets.p[0].parts.p[0].shape, &needs.kit);
    Mesh out;
    const Why why = shape_mesh(&m, &of, &needs.by, &out);
    if (why) SAY("no rock: %s\n", why);
    if (mem_held(&m) > mesh_bytes(&out) + (17 << 20)) SAY("a rock of %zu bytes leaves %zu behind\n", mesh_bytes(&out), mem_held(&m));
    make_needs_done(&needs);
    mem_close(&m); mem_close(&own);
    make_close(t);
}
int main(int argc, char **argv) {
    if (argc < 3) return 2;
    if (!strcmp(argv[1], "room")) return room(atoi(argv[2]));
    Mem m;
    Bytes text = {0};
    Wrong w;
    mem_open(&m);
    if (!file_load(&m, argv[2], 1 << 20, &text, &w)) SAY("%s\n", w.why);
    const char *t = (const char *)text.p;
    int many = argc > 3 ? atoi(argv[3]) : 1;
    uint32_t s = 7;
    size_t files = 0, bytes = 0;
    char shelf[] = "/tmp/art-make-XXXXXX";
    if (!strcmp(argv[1], "all")) {
        bare_file();
        bare_step();
        if (!mkdtemp(shelf)) SAY("no folder to be had\n");
        uint64_t one = alone(t, text.n, 1, NULL, &files, &bytes);
        size_t f = 0, b = 0;
        if (alone(t, text.n, 8, NULL, &f, &b) != one) SAY("eight threads make another\n");
        if (alone(t, text.n, 2, shelf, &f, &b) != one) SAY("what is put by is another\n");
        if (alone(t, text.n, 2, shelf, &f, &b) != one) SAY("off the shelf it is another\n");
        seen(t, text.n, shelf, one);
        folder(shelf, false, &s);
        if (alone(t, text.n, 2, shelf, &f, &b) != one) SAY("over a spoilt shelf it is another\n");
        folder(shelf, true, &s);
        printf("%zu files, %zu bytes, %016llx\n", files, bytes, (unsigned long long)one);
    } else if (!strcmp(argv[1], "race")) {
        if (!mkdtemp(shelf)) SAY("no folder to be had\n");
        MakeTool *tool = make_open(&(MakeSet){2, shelf});
        pthread_t on[16];
        Run r[16];
        if (many > 16) many = 16;
        for (int i = 0; i < many; i++) { r[i] = (Run){tool, t, text.n, 0}; if (pthread_create(&on[i], NULL, runs, &r[i])) return 1; }
        for (int i = 0; i < many; i++) pthread_join(on[i], NULL);
        for (int i = 1; i < many; i++) if (r[i].h != r[0].h) SAY("two threads made two things\n");
        make_close(tool);
        folder(shelf, true, &s);
        printf("%d threads, all the same\n", many);
    } else {
        static const char *const ODD[] = {"None", "-1", "0", "1e300", "1e-9", "\"x\"", "()", "[]", "(0, 0)", "a", ")", "(", ",", "=", "99999", "*", "float(\"nan\")", "2.5"};
        LIST(Line1, Lines);
        Lines l = {0};
        MakeTool *tool = make_open(&(MakeSet){2, NULL});
        int good = 0;
        for (size_t from = 0, i = 0; i < text.n; i++) if (t[i] == '\n') { if (i > from && t[from] != '#') PUSH(&m, l, (Line1){t + from, i - from}); from = i + 1; }
        for (int i = 0; i < many; i++) {
            Line1 x = AT(l, next(&s) % l.n);
            Bytes b = {0};
            size_t at = next(&s) % x.n, rest;
            // Most often a number or a word after one of these.
            for (int k = 0; k < 40 && !strchr("(,=[ ", x.text[at]); k++) at = next(&s) % x.n;
            rest = at = at + 1 < x.n ? at + 1 : at;
            while (rest < x.n && !strchr("(),=[] ", x.text[rest])) rest++;
            const char *odd = SPOT(ODD, next(&s) % (sizeof ODD / sizeof *ODD));
            bytes_put(&m, &b, x.text, at);
            bytes_put(&m, &b, odd, strlen(odd));
            bytes_put(&m, &b, x.text + rest, x.n - rest);
            PUSH(&m, b, '\n');
            size_t f = 0;
            if (argc > 4) printf("%.*s", (int)b.n, (const char *)b.p);
        make(tool, (const char *)b.p, b.n, &f, &bytes, false);
            good += f > 0;
        }
        make_close(tool);
        printf("%d spoilt, %d made all the same, %zu bytes\n", many, good, bytes);
    }
    mem_close(&m);
    return 0;
}
