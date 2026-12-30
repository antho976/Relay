// Whole assets by themselves, with no Rust round them, for the tools that find memory errors and threads that clash (check.sh).
//   test all <recipe>        everything it makes on one thread, on eight, again by the same tool, and off the shelf: the same to the last byte,
//                            and files of the shelf cut short or changed are not read
//   test fuzz <recipe> <n>   n times one of its lines, spoilt at random: made, or refused with a reason
//   test race <recipe> <n>   n threads that make it at once with one tool and one shelf
//   test sound <n>           n meshes with normals and UVs that are none: they are sound after, and only those corners are others
//   test nowhere 1           what has a point at no place is refused with a reason, a sculpted one too: it was worked on for hours
//   test refused 1           a model from outside whose clean mesh is refused, twelve times by one tool: nothing is left of what it was worked on in
//   test room <n>            turns at memory: n threads, never more at once than there is room for
//   test near 1              what stands about one's feet in a street keeps to the budget that the tool's own check holds it to
//   test own 1               a dense model from a file: thinned and baked, or refused before anything is made
// run: own 1
// run: near 1
// run: nowhere 1
// run: refused 1
// run: all ../tests/whole/small.star
// run: all ../tests/whole/clay.star
// run: all ../tests/whole/form.star
// run: all ../tests/whole/parts.star
// run: all ../tests/whole/swell.star
// run: all ../tests/whole/stages.star
// run: all ../tests/whole/broken.star
// run: all ../tests/whole/broken_toon.star
// run: all ../tests/whole/insect.star
// run: all ../tests/whole/looked.star
// run: all ../tests/whole/comb.star
// run: fuzz ../tests/whole/small.star 120
// run: room 6
// run: sound 200
// threads: race ../tests/whole/small.star 3
// threads: room 6
#include "make/make.h"
#include "make/in.h"
#include "make/figure.h"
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
        // A wing that is seen through is not cut out by its picture (fig/write.c).
        for (size_t i = 0; i < out.n; i++) { const MakeFile *x = &out.p[i]; if (x->b.n > 4 && memmem(x->b.p, x->b.n, "_Wing\",", 7) && memmem(x->b.p, x->b.n, "KHR_materials_diffuse", 21) && (!memmem(x->b.p, x->b.n, "\"BLEND\"", 7) || memmem(x->b.p, x->b.n, "\"MASK\"", 6))) SAY("%s: its wings are cut out and not seen through\n", x->name); }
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
    MakeTool *t = make_open(&(MakeSet){.threads = 2, .shelf = shelf});
    t->seen = counts;
    t->seen_of = &many;
    if (make(t, text, n, &f, &b, true) != same) SAY("seen, it is another\n");
    size_t first = many;
    if (!first || make(t, text, n, &f, &b, true) != same || many != 2 * first) SAY("%zu assets seen, then %zu\n", first, (size_t)many - first);
    make_close(t);
}
static uint64_t alone(const char *text, size_t n, unsigned threads, const char *shelf, size_t *files, size_t *bytes) {
    MakeTool *t = make_open(&(MakeSet){.threads = threads, .shelf = shelf});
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
static int sound(int many) {
    uint32_t s = 5;
    size_t mended = 0;
    for (int i = 0; i < many; i++) {
        Mem m;
        mem_open(&m);
        Mesh a = {0};
        const size_t faces = 1 + next(&s) % 9;
        Data n = {.kind = OF_V3}, uv = {.kind = OF_V2};
        for (int k = 0; k < 8; k++) PUSH(&m, a.at, v3((float)(k & 1), (float)(k >> 1 & 1), (float)(k >> 2)));
        PUSH(&m, a.from, 0);
        for (size_t t = 0; t < faces; t++) {
            // Some have no area.
            for (int k = 0; k < 3; k++) { PUSH(&m, a.corners, next(&s) % 8); PUSH(&m, n.v3, v3(0.f, 0.f, 1.f)); PUSH(&m, uv.v2, ((V2){{.25f, .5f}})); }
            PUSH(&m, a.from, (uint32_t)a.corners.n);
        }
        Flags bad = {0};
        SIZED(&m, bad, faces * 3);
        for (size_t c = 0; c < bad.n; c++) {
            const uint32_t how = next(&s) % 8;
            bad.p[c] = how < 5;
            if (how == 0) n.v3.p[c] = v3(0.f, 0.f, -0.f);
            if (how == 1) n.v3.p[c].c[1] = NAN;
            if (how == 2) n.v3.p[c] = v3(INFINITY, 0.f, 0.f);
            if (how == 3) uv.v2.p[c].c[0] = NAN;
            if (how == 4) uv.v2.p[c].c[1] = -INFINITY;
        }
        if (!mesh_set(&m, &a, "normal", BY_CORNER, &n) || !mesh_set(&m, &a, "uv", BY_CORNER, &uv)) SAY("no layers\n");
        const V3 *was = mesh_layer(&a, "normal")->data.v3.p;
        const V2 *had = mesh_layer(&a, "uv")->data.v2.p;
        Mesh b = a;                                                    // has a's lists, which are to stay as they were
        make_sound_mesh(&m, &b);
        const V3 *is = mesh_layer(&b, "normal")->data.v3.p;
        const V2 *at = mesh_layer(&b, "uv")->data.v2.p;
        if (mesh_layer(&a, "normal")->data.v3.p != was || memcmp(was, n.v3.p, bad.n * sizeof *was) || mesh_layer(&a, "uv")->data.v2.p != had || memcmp(had, uv.v2.p, bad.n * sizeof *had)) SAY("the other mesh's list is another\n");
        for (size_t c = 0; c < bad.n; c++) {
            if (!(fabsf(dot(is[c], is[c]) - 1.f) < 1e-5f)) SAY("corner %zu looks nowhere\n", c);
            if (!isfinite(at[c].c[0]) || !isfinite(at[c].c[1])) SAY("corner %zu has a UV that is no number\n", c);
            if (!bad.p[c] && (memcmp(&is[c], &was[c], sizeof *is) || memcmp(&at[c], &had[c], sizeof *at))) SAY("corner %zu was sound and is another\n", c);
            mended += bad.p[c];
        }
        mem_close(&m);
    }
    printf("%zu corners mended\n", mended);
    return 0;
}

typedef struct { size_t tris, open, many; } Seen1;
static void looked(void *of, const Mesh *finished, const RAssetRecipe *a) { const Report r = mesh_report(finished, 1); *(Seen1 *)of = (Seen1){r.tris, r.open, ((Seen1 *)of)->many + 1}; (void)a; }
typedef struct { size_t most, many; char name[64]; } Kit;
static void weighed(void *of, const Mesh *finished, const RAssetRecipe *a) {
    Kit *k = of; const size_t n = mesh_report(finished, 1).tris;
    if (a->name.n < 7 || memcmp(a->name.p, "SM_Near", 7)) return;
    k->many++;
    if (n <= k->most) return;
    k->most = n; snprintf(k->name, sizeof k->name, "%.*s", (int)a->name.n, a->name.p);
}
/// A tub of ferns was of 122,866 once its earth was split finer: the recipe of whoever asked for a street was refused for it.
static int near_kit(void) {
    static const char *const ONLY[] = {"SM_NearKerb1_1", "SM_NearGoods1_1", "SM_NearGoods2_1", "SM_NearBins1_1", "SM_NearBins2_1", "SM_NearTub1_1", "SM_NearPost1_1", "SM_NearSeat1_1"};
    static const char STREET[] = "g = Asset(\"SM_G\")\ng.box((160, 160, 1), at=(0, 0, -.5), mat=\"Land\")\ng.done(collide=\"none\")\ntex.cover(\"Land\", \"cobbles\")\n"
        "h = Asset(\"SM_H\")\nh.add(world.house(\"plaster\", storeys=2, width=6, seed=4))\nh.done()\np = world.place(g, eye=(1, -12), look=(0, 30, 2), up=1.7)\np.row([h], [(0, -14), (0, 30)], wide=9)\n";
    Mem m; MakeFiles out; MakeNotes notes; MakeWrong wrong; Kit kit = {0};
    MakeTool *tool = make_open(&(MakeSet){.threads = 2, .shelf = NULL});
    tool->seen = weighed; tool->seen_of = &kit;
    mem_open(&m);
    if (!make_recipe(tool, &m, &(MakeAsk){.file = "test.star", .text = STREET, .n = sizeof STREET - 1, .root = "../tests/whole", .only = ONLY, .many = sizeof ONLY / sizeof *ONLY}, &out, &notes, &wrong)) SAY("%s\n", wrong.message);
    if (kit.many < sizeof ONLY / sizeof *ONLY || kit.most > 120000) SAY("%zu things lie near by, and %s is of %zu triangles\n", kit.many, kit.name, kit.most);
    printf("%zu things near by, %s of %zu triangles the most\n", kit.many, kit.name, kit.most);
    make_close(tool);
    mem_close(&m);
    return 0;
}
static uint64_t budget_is;
static bool closed_is;
static void limits(const char *root, const char *asset, uint64_t *budget, bool *closed) { (void)root; (void)asset; *budget = budget_is; *closed = closed_is; }
/// `why`: a word of the reason it is refused with, before anything is made; NULL: it is made. `to`: where its first model goes.
static Seen1 filed(const char *root, const char *text, const char *why, const char *to) {
    Mem m;
    MakeFiles out;
    MakeNotes notes;
    MakeWrong wrong;
    Seen1 is = {0};
    MakeTool *t = make_open(&(MakeSet){.threads = 2, .shelf = NULL});
    t->seen = looked; t->seen_of = &is; t->limits = limits;
    mem_open(&m);
    const bool ok = make_recipe(t, &m, &(MakeAsk){.file = "test.star", .text = text, .n = strlen(text), .root = root}, &out, &notes, &wrong);
    if (ok != !why) SAY("%s\n%s\n", text, ok ? "it was made" : wrong.message);
    if (why && !strstr(wrong.message, why)) SAY("%s\nrefused with: %s\n", text, wrong.message);
    if (why && is.many) SAY("%s\nit was made before it was refused\n", text);
    if (to) {
        char at[4096];
        Wrong w;
        for (size_t i = 0; i < out.n; i++) if (strstr(out.p[i].name, ".glb")) { snprintf(at, sizeof at, "%s/%s", root, to); if (!file_save(at, out.p[i].b.p, out.p[i].b.n, &w)) SAY("%s\n", w.why); break; }
    }
    make_close(t);
    mem_close(&m);
    return is;
}
static int own(void) {
    char root[] = "/tmp/art-own-XXXXXX";
    uint32_t s = 1;
    if (!mkdtemp(root)) SAY("no folder to be had\n");
    budget_is = 120000;
#define ASSET "a = Asset(\"SM_X\")\n"
    const Seen1 ball = filed(root, ASSET "a.add(solid.ball(.1, seg=160), \"Clay\")\na.done()\n", NULL, "ball.glb");
    const Seen1 sheet = filed(root, ASSET "a.add(solid.surface(lambda u, v: (u, v, .05 * math.sin(9 * u)), nu=120, nv=120), \"Clay\")\na.done()\n", NULL, "sheet.glb");
    if (ball.tris < 21000 || sheet.tris < 21000 || !sheet.open) SAY("the files are not dense: %zu, %zu\n", ball.tris, sheet.tris);
#define FILED(name) ASSET "a.add(solid.file(\"" name ".glb\"), \"Clay\")\n"
#define PAINT "a.texture({\"Clay\": tex.layer(color=\"#806040\")}, size=128)\n"
    Seen1 x = filed(root, FILED("ball") "a.done()\n", NULL, NULL);
    if (x.tris != ball.tris) SAY("under its budget it is another: %zu\n", x.tris);
    x = filed(root, FILED("ball") PAINT "a.done(tris=3000)\n", NULL, NULL);
    if (x.tris > 3000 || x.tris < 2000 || x.open) SAY("thinned to %zu, %zu open\n", x.tris, x.open);
    x = filed(root, FILED("ball") "a.done(tris=3000)\n", NULL, NULL);
    if (x.tris > 3000 || x.tris < 2000) SAY("with no paint thinned to %zu\n", x.tris);
    x = filed(root, FILED("sheet") PAINT "a.done(tris=3000)\n", NULL, NULL);
    if (x.tris > 3000 || !x.open) SAY("a sheet became %zu, %zu open\n", x.tris, x.open);
    // Rays on more shapes than are kept, in turns: each meets its own, as near to the round as its sides are.
    (void)filed(root, ASSET "of = [solid.ball(.1 + .01 * i, seg=96) for i in range(6)]\nfor k in range(200):\n    r = .1 + .01 * (k * 7 % 6)\n    z = .09 * ((k * 37 % 100) / 50. - 1)\n    y = of[k * 7 % 6].on((0, -1, z), (0, 1, 0)).at[1]\n"
        "    if abs(y * y + z * z - r * r) > .001: a.add(\"a ray met another shape\")\na.add(of[0], \"Clay\")\na.done()\n", NULL, NULL);
    // Its rim is of faces with four sides; and one that is sculpted on.
    x = filed(root, ASSET "a.add(solid.file(\"sheet.glb\").thicken(.0015), \"Clay\")\n" PAINT "a.done(tris=3000)\n", NULL, NULL);
    if (x.tris > 3000 || x.tris < 500) SAY("a sheet made thick became %zu\n", x.tris);
    x = filed(root, ASSET "a.add(solid.file(\"sheet.glb\").thicken(.02).worn(), \"Clay\")\n" PAINT "a.done(tris=3000)\n", NULL, NULL);
    if (x.tris > 3000 || x.tris < 500) SAY("a thick sheet that is worn became %zu\n", x.tris);
    budget_is = 5000;
    x = filed(root, FILED("ball") PAINT "a.done()\n", NULL, NULL);
    if (x.tris > 5000 || x.tris < 500) SAY("over its budget thinned to %zu\n", x.tris);
    (void)filed(root, FILED("ball") "a.done(full=True)\n", "over the budget", NULL);
    (void)filed(root, FILED("ball") "a.done(tris=9000)\n", "over the budget", NULL);
    closed_is = true;
    x = filed(root, FILED("ball") PAINT "a.done(tris=3000)\n", NULL, NULL);
    (void)filed(root, FILED("sheet") PAINT "a.done(tris=3000)\n", "not closed", NULL);
    folder(root, true, &s);
    printf("%zu triangles of a file became %zu\n", ball.tris, x.tris);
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
    const Bytes b = make_glb(&m, "SM_Bare", &mesh, mats, &none, NULL, &worn, NULL, &why);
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
    // Two numbers of the rock side by side may read as the place of what it was cut from, which then stays (base/safe.c, reach): by chance once, not three
    // times, each with everything lying elsewhere.
    size_t left = SIZE_MAX, is = 0;
    for (int i = 0; i < 3 && left > (size_t)17 << 20; i++) {
        Mem one;
        mem_open(&one);
        Mesh out;
        const Why why = shape_mesh(&one, &of, &needs.by, &out);
        if (why) SAY("no rock: %s\n", why);
        is = mesh_bytes(&out);
        left = mem_held(&one) - is;
        mem_over(&m, &one);
        mem_close(&one);
    }
    if (left > (size_t)17 << 20) SAY("a rock of %zu bytes leaves %zu more behind\n", is, left);
    make_needs_done(&needs);
    mem_close(&m); mem_close(&own);
    make_close(t);
}
/// An endless number in a place or a turn.
static int nowhere(void) {
    static const char *const ALL[] = {
        "a = Asset(\"SM_A\")\na.add(solid.box((1, 1, 1)).move(rot=(0, float(\"inf\"), 0)), \"M\")\na.done()\n",
        "a = Asset(\"SM_A\")\na.box((1, 1, 1), mat=\"M\", at=(0, float(\"inf\"), 0))\na.done()\n",
        "a = Asset(\"SM_A\")\na.add(solid.clay(fine=.005).ball((0, 0, 0), .4).move(rot=(0, float(\"inf\"), 0)), \"M\")\na.done()\n",
        "a = Asset(\"SM_A\")\na.add(solid.clay(fine=.02).ball((0, 0, 0), .1), \"M\", at=(0, float(\"inf\"), 0))\na.done()\n",
    };
    MakeTool *tool = make_open(&(MakeSet){.threads = 2});
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) {
        Mem m;
        mem_open(&m);
        MakeFiles out;
        MakeNotes notes;
        MakeWrong wrong;
        if (make_recipe(tool, &m, &(MakeAsk){.file = "test.star", .text = ALL[i], .n = strlen(ALL[i]), .root = "."}, &out, &notes, &wrong)) SAY("%zu: it was made\n", i);
        if ((!strstr(wrong.message, "at no place") && !strstr(wrong.message, "is endless (inf)")) || wrong.line != 2) SAY("%zu: line %u: %s\n", i, wrong.line, wrong.message);
        mem_close(&m);
    }
    make_close(tool);
    printf("nowhere: refused\n");
    return 0;
}

/// A model from outside whose clean mesh is refused: what it was worked on in goes with it, or each time costs a program that stays all of that once more.
static int refused(uint32_t seed) {
    char text[8192], root[] = "/tmp/art-refused-XXXXXX";
    uint32_t s = seed * 7919u + 7u;
    if (!mkdtemp(root)) SAY("no folder to be had\n");
    size_t n = (size_t)snprintf(text, sizeof text, "a = Asset(\"SM_A\")\n");
    for (int i = 0; i < 60; i++) { double at[3]; for (int k = 0; k < 3; k++) at[k] = (double)(next(&s) % 4000) / 1000. - 2.; n += (size_t)snprintf(text + n, sizeof text - n, "a.add(solid.ball(.05, seg=24), \"M\", at=(%.3f, %.3f, %.3f))\n", at[0], at[1], at[2]); }
    snprintf(text + n, sizeof text - n, "a.done(\"none\")\n");
    (void)filed(root, text, NULL, "crumbs.glb");
    static const char AGAIN[] = "a = Asset(\"SM_B\")\na.add(solid.adopt(\"crumbs.glb\").retopo(24, mirror=\"xyz\"), \"M\")\na.done()\n";
    MakeTool *tool = make_open(&(MakeSet){.threads = 2});
    size_t was = 0;
    for (int i = 0; i < 12; i++) {
        Mem m;
        mem_open(&m);
        MakeFiles out;
        MakeNotes notes;
        MakeWrong wrong;
        if (make_recipe(tool, &m, &(MakeAsk){.file = "test.star", .text = AGAIN, .n = sizeof AGAIN - 1, .root = root}, &out, &notes, &wrong)) SAY("it was made of nothing\n");
        if (!strstr(wrong.message, "retopo(): nothing is left") || wrong.line != 2) SAY("line %u: %s\n", wrong.line, wrong.message);
        mem_close(&m);
        (void)mem_most();
        const size_t held = mem_most();
        // Each thread tells of what it holds by the megabyte.
        if (i > 1 && held > was + ((size_t)3 << 20)) SAY("%zu MB are held that were not before it was asked again\n", (held - was) >> 20);
        if (i < 2) was = held;
    }
    make_close(tool);
    folder(root, true, &s);
    printf("refused: nothing is left behind\n");
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 3) return 2;
    if (!strcmp(argv[1], "refused")) return refused((uint32_t)atoi(argv[2]));
    if (!strcmp(argv[1], "own")) return own();
    if (!strcmp(argv[1], "near")) return near_kit();
    if (!strcmp(argv[1], "nowhere")) return nowhere();
    if (!strcmp(argv[1], "room")) return room(atoi(argv[2]));
    if (!strcmp(argv[1], "sound")) return sound(atoi(argv[2]));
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
        MakeTool *tool = make_open(&(MakeSet){.threads = 2, .shelf = shelf});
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
        MakeTool *tool = make_open(&(MakeSet){.threads = 2, .shelf = NULL});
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
