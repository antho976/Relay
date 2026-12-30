// Levels by themselves, with no Rust round them, for the tools that find memory errors and threads that clash (check.sh): recipes with a place
// and with things that fall, laid, seen from elsewhere, written for an engine; cameras found from pins; lines on a picture; what is round a body.
//   test all          each recipe on one thread, on three, and again by what was kept: the same to the last byte
//   test spoilt <n>   n of them with some of their numbers and words changed: refused with a reason, or laid
//   test pins <n>     n cameras and lines, some of them of odd numbers
//   test round        a clip with things about it and one that is carried
//   test kept 1       each laid by one tool lies on the disk for the next, which builds nothing for it and has the same; one that is spoilt is laid again
//   test race <n>     n threads that lay them at once with one tool
// run: all
// run: spoilt 40
// run: pins 60
// run: round
// run: kept 1
// threads: race 3
#include <dirent.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
// Three small functions have the same names in render/ and in rig/: here, and only here, both stand together.
#define to_radians picture_radians
#define to_degrees picture_degrees
#define each_mul picture_mul
#include "ask/made.h"
#include "level/made.h"
#include "level/round.h"
#include "level/trace.h"
#include "make/make.h"
#undef to_radians
#undef to_degrees
#undef each_mul
#include "motion/move.h"

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
#define LAND "land = Asset('SM_Land')\nland.add(world.terrain(40, 4, 'hills', seed=4, res=65, name='Glen'), 'Ground')\nland.done()\n"
#define THINGS "k = Asset('SM_K')\nk.add(solid.box((.4, .3, .3)), 'Oak')\nk.done('hull')\nlamp = Asset('SM_Lamp')\nlamp.add(solid.box((.2, .2, 1), at=(0, 0, .5)), 'Glow')\nmaterial('Glow', glow='#ffcc88', power=30)\nlamp.done()\n"
static const char *const SAID[] = {
    LAND THINGS "p = world.place(land, eye=(0, -12), look=(0, 9), wild=0)\np.put(lamp, at=(1, 2))\np.put(k, at=(-2, 3), yaw=20)\np.strew(k, n=60)\np.mist((0, 5), r=6, much=.4)\np.sky('dusk', sun=(30, 6), air='valley')\nphysics.pile(k, n=3, at=(2, -2, 5))\n",
    LAND THINGS "p = world.place(land, wild=0)\np.put(lamp, at=(1, 2))\n",
    THINGS "put(lamp, (0, 0, 0), kind='Lamp', much=[1, {'a': 2}])\nput(k, (0, 0, 2), rot=(10, 0, 0))\nphysics.settle()\nphysics.drop(k, n=2, at=(1, 0, 1), floor=None)\n",
    THINGS "put(k, (0, 0, 0))\n",
    THINGS,
    THINGS "effect('Orb', 'orb', at=[0, 0, 1], size=.3)\n",
    // What breaks where it lands, and pieces asked for by their names.
    "v = Asset('SM_V')\nv.add(solid.box((.3, .3, .3)), 'Clay')\nv.done(shatter=shatter(5, of='stone'))\nphysics.drop(v, at=(0, 0, 1.5), breaks=2)\nput('SM_V_S01', (2, 0, 0))\nphysics.pile('SM_V_S00', n=4, at=(4, 0, 0))\n",
};
enum { MANY = sizeof SAID / sizeof *SAID };
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static uint64_t more(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 0x100000001B3u; return h ^ h >> 29; }
static uint64_t words(uint64_t h, const char *t) { return more(h, t, strlen(t)); }

typedef struct { uint64_t h; bool laid; size_t things, files; char why[160]; } Came;
static Came lain(MakeTool *t, const char *text, bool files) {
    Mem m;
    mem_open(&m);
    Came c = {.h = 7};
    MakeWrong no = {0};
    AskWrong not_read = {0};
    LevelWrong wrong = {0};
    LevelAll l;
    const RRecipe *read;
    LevelMade *b = NULL;
    const AskMaker maker = ask_maker(t);
    if (!maker.recipe(maker.of, &m, "maps/old mill.star", text, strlen(text), &read, &not_read)) { c.h = words(c.h, not_read.message); snprintf(c.why, sizeof c.why, "%s", not_read.message); mem_close(&m); return c; }
    if (!(b = level_made(&m, t, NULL, read, &wrong)) || !level_make(&m, b, read, &l, &wrong)) { c.h = more(c.h, wrong.message.p, wrong.message.n); snprintf(c.why, sizeof c.why, "%.*s", (int)wrong.message.n, wrong.message.p); if (!wrong.message.n) SAY("refused and no word of why\n"); level_made_done(b); mem_close(&m); return c; }
    c.laid = true;
    c.things = l.placed.n;
    JsonOut o = json_out(&m, false);
    level_placed(&o, &l.placed);
    Text names[64];
    size_t n = 0;
    for (size_t i = 0; i < read->assets.n && n < 64; i++) names[n++] = read->assets.p[i].name;
    for (size_t i = 0; i < read->assets.n; i++) {
        const LevelBuilt *one = level_asset(b, read->assets.p[i].name, &wrong);
        if (!one) SAY("an asset that is not built\n");
        const LevelThing x = level_thing(&m, &read->assets.p[i], one);
        if (x.slot.n + 1 != one->mesh.from.n) SAY("a slot for each face\n");
        c.h = more(c.h, x.slot.p, x.slot.n * sizeof *x.slot.p);
    }
    const LevelItems items = level_items(&m, names, n, &l);
    for (size_t i = 0; i < items.n; i++) c.h = more(c.h, &items.p[i].put, sizeof items.p[i].put);
    for (size_t i = 0; i < l.of.strewn.n; i++) c.things += l.of.strewn.p[i].twins.n;
    if (read->place) {
        const LevelBuilt *land = level_asset(b, read->place->land, &wrong);
        if (!land) SAY("a level and no land\n");
        // From three other places, one of them under the ground, one off the land.
        for (int i = 0; i < 3; i++) {
            Doc *said = stuff_doc_object(&m), *camera = stuff_doc_object(&m), *at = stuff_doc_list(&m);
            static const double AT[3][2] = {{3., -9.}, {0., 0.}, {900., 3.}};
            for (int k = 0; k < 2; k++) stuff_doc_add(&m, at, stuff_doc_real(&m, AT[i][k]));
            stuff_doc_set(&m, camera, "from", at);
            stuff_doc_set(&m, said, "camera", camera);
            if (read->place->eye) level_own_eye(&m, said, read->place->eye);
            level_on_ground(&m, said, &land->mesh, 1.7);
            stuff_doc_put(&o, said);
            View v = {.lens = 35.f, .fill = 0.9f};
            v.from = (MaybeV3){true, v3((float)AT[i][0], (float)AT[i][1], i == 1 ? -30.f : 2.f)};
            v.to = (MaybeV3){true, v3(0.f, 9.f, 1.f)};
            LevelOn on = {.is = i == 2, .named = true, .name = read->place->land};
            RPlaceEye eye;
            RPlaceEyes eyes = {0};
            RRecipe other;
            LevelAll seen;
            const char *note;
            if (!level_settle(&m, &v, &on, &l, &land->mesh, (uint32_t[2]){160, 90}, &eye, &note)) continue;
            if (note) c.h = words(c.h, note);
            PUSH(&m, eyes, eye);
            if (!level_seen_from(&m, read, &eyes, &other)) continue;
            if (!level_make(&m, b, &other, &seen, &wrong)) SAY("seen from elsewhere it is refused: %.*s\n", (int)wrong.message.n, wrong.message.p);
            c.h = more(c.h, &seen.of.strewn.n, sizeof seen.of.strewn.n);
        }
    }
    c.h = more(c.h, o.to.p, o.to.n);
    level_made_done(b);
    if (files) {
        MakeFiles out;
        MakeNotes notes;
        const MakeAsk ask = {.file = "maps/old mill.star", .text = text, .n = strlen(text)};
        if (!make_recipe(t, &m, &ask, &out, &notes, &no)) SAY("a level and no files: %s\n", no.message);
        c.files = out.n;
        for (size_t i = 0; i < out.n; i++) c.h = more(words(c.h, out.p[i].name), out.p[i].b.p, out.p[i].b.n);
    }
    mem_close(&m);
    return c;
}
/// The first is laid only: a sky's picture for an engine is place/test.c's, and takes minutes under the checkers.
static void all(void) {
    MakeTool *one = make_open(&(MakeSet){.threads = 1}), *three = make_open(&(MakeSet){.threads = 3});
    size_t things = 0, files = 0;
    for (int i = 0; i < MANY; i++) {
        const Came a = lain(one, SAID[i], i > 0), b = lain(three, SAID[i], i > 0), c = lain(three, SAID[i], i > 0);
        if (!a.laid) SAY("recipe %d is refused: %s\n", i, a.why);
        if (a.h != b.h || b.h != c.h) SAY("recipe %d is another on more threads or asked again\n", i);
        if (i == MANY - 1 && a.things != 10) SAY("5 pieces, 1 and 4 are %zu\n", a.things);
        things += a.things; files += a.files;
    }
    make_close(one);
    make_close(three);
    printf("%d recipes, %zu things, %zu files\n", (int)MANY, things, files);
}
static void spoilt(int n) {
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    uint32_t s = 5;
    int laid = 0;
    for (int i = 0; i < n; i++) {
        static const char *const ODD[] = {"0", "-1", "9", "None", "''", "[]", ".01", "k", "nan", "(1, 2)"};
        const char *text = SAID[i % 4];
        char now[2048];
        const size_t len = strlen(text), from = strlen(i % 4 < 2 ? LAND THINGS : THINGS);
        // One number behind what is made, for another or for something that is none.
        size_t at = 0, end;
        for (int k = 0; k < 200 && !(at >= from && text[at] >= '0' && text[at] <= '9'); k++) at = from + next(&s) % (len - from);
        for (end = at; end < len && text[end] >= '0' && text[end] <= '9'; end++) {}
        snprintf(now, sizeof now, "%.*s%s%s", (int)at, text, ODD[next(&s) % 10], text + end);
        laid += lain(t, now, false).laid;
    }
    make_close(t);
    printf("%d spoilt, %d laid\n", n, laid);
}
static double part(uint32_t *s) { return (double)(next(s) % 10000) / 1e4; }
static void pins(int n) {
    uint32_t s = 9;
    uint64_t h = 7;
    int found = 0, lines = 0;
    static const char *const LINE[] = {"[[0, 0], [0.5, 0.1, \"!\"], [1, 1]]", "[[3, 4]]", "[]", "[[1, 2, 3, 4]]", "[[1e9, 2]]", "[[-9, 5], [99999, -99999], [5, 5, true]]", "{\"a\": 1}", "[[null, 1]]"};
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        LevelPins p = {0};
        const double odd[4] = {1e300, 0. / 1., -1e30, 1e-300};
        for (size_t k = next(&s) % 12; k--;) {
            // One after the other: which of a call's words is worked out first is the compiler's own choice.
            double d[5];
            for (int j = 0; j < 5; j++) d[j] = part(&s);
            if (i % 7 == 6) d[3] = odd[next(&s) % 4];
            PUSH(&m, p, (LevelPin){v3((float)d[0], (float)d[1], (float)d[2] * 2.f), {d[3], d[4]}});
        }
        const double lens = 8. + part(&s) * 1000., turn = part(&s) * 90.;
        LevelFound f;
        const char *no = level_found(&m, &p, (float[2]){1600.f, 900.f}, i % 3 ? NULL : &lens, i % 4 ? NULL : &turn, v3(0.f, 0.f, 1.f), &f);
        if (!no) {
            // Of a number that is none the compiler chooses the sign: one is as good as another.
            for (int j = 0; j < 3; j++) { const float x = isnan(f.from.c[j]) ? 0.f : f.from.c[j]; h = more(h, &x, sizeof x); }
            for (size_t j = 0; j < 2 * p.n; j++) { const double x = isnan(f.off[j / 2][j % 2]) ? 0. : f.off[j / 2][j % 2]; h = more(h, &x, sizeof x); }
            found++;
        }
        Json j;
        JsonWrong w;
        LevelSpots l;
        const char *text = LINE[i % 8];
        if (!json_read(&m, text, strlen(text), &j, &w)) SAY("%s is no JSON\n", text);
        if (!level_line(&m, &j, "brow", &l)) {
            const LevelSpots all_ = level_eased(&m, &l, i % 8 == 5 ? 600.f : 0.01f);
            uint8_t px[40 * 10 * 4] = {0};
            for (size_t k = 0; k + 1 < all_.n; k++) level_draw(px, 20, 10, i & 1 ? 20 : 0, 40, all_.p[k].at, all_.p[k + 1].at, (const uint8_t[3]){1, 2, 3});
            h = more(h, px, sizeof px);
            lines++;
        }
        mem_close(&m);
    }
    printf("%d asks, %d cameras, %d lines, %llx\n", n, found, lines, (unsigned long long)h);
}
static void around(void) {
    Mem m;
    mem_open(&m);
    static const uint32_t FACES[4][3] = {{0, 2, 1}, {0, 1, 3}, {1, 2, 3}, {0, 3, 2}};
    V3s at = {0};
    Tris tris = {0};
    PUSH(&m, at, v3(0.f, 0.f, 0.f)); PUSH(&m, at, v3(1.f, 0.f, 0.f)); PUSH(&m, at, v3(0.f, 1.f, 0.f)); PUSH(&m, at, v3(0.f, 0.f, 1.f));
    for (int i = 0; i < 4; i++) PUSH(&m, tris, (Tri){{FACES[i][0], FACES[i][1], FACES[i][2]}});
    const Mesh mesh = mesh_of_tris(&m, at, tris);
    Stage stage = stage_NONE;
    stage_put(&m, &stage, "a bench", &mesh, false);
    stage_put(&m, &stage, "the water", &mesh, true);
    Clip c = {.name = "Walk", .fps = 30.f, .looped = true, .stage = &stage, .things = 2};
    Prop one = {.name = "cup", .thing = 1};
    for (int i = 0; i < 5; i++) PUSH(&m, one.at, trs_at(v3((float)i, 0.f, 0.f)));
    PUSH(&m, c.props, one);
    const Xf here = xf_none();
    Box3s none = {0}, there = {0};
    PUSH(&m, there, around_box(&at, &here));
    const LevelRounds two = level_round(&m, &c, &here, 0.1f, &none, 2), gone = level_round(&m, &c, &here, 0.1f, &there, 1);
    if (two.n != 2 || gone.n || two.p[0].carried || !two.p[1].carried) SAY("%zu things and %zu\n", two.n, gone.n);
    static const float WHEN[] = {0.f, 0.05f, 1.f, -9.f, 1e9f, -1e30f};
    uint64_t h = 7;
    for (int k = 0; k < 6; k++) for (int r = 0; r < 2; r++) { c.looped = r; const LevelRounds x = level_round(&m, &c, &here, 0.1f, &none, 1); const Xf p = level_carried(x.p[1].carried, WHEN[k]); h = more(h, &p, sizeof p); }
    mem_close(&m);
    printf("two things, one carried, %llx\n", (unsigned long long)h);
}
/// Everything a level is, and how many assets were asked for to lay it.
static bool counted_(void *of, Mem *m, const RAssetRecipe *a, LevelBuilt *out) { (void)m; (void)a; (void)out; ++*(size_t *)of; return false; }
static uint64_t all_of(MakeTool *t, const char *text, size_t *asked) {
    Mem m;
    mem_open(&m);
    AskWrong not_read = {0};
    LevelWrong wrong = {0};
    LevelAll l;
    const RRecipe *read;
    const AskMaker maker = ask_maker(t);
    if (!maker.recipe(maker.of, &m, "maps/old mill.star", text, strlen(text), &read, &not_read)) SAY("%s\n", not_read.message);
    LevelMade *b = level_made(&m, t, NULL, read, &wrong);
    *asked = 0;
    if (b) level_from(b, counted_, asked);
    if (!b || !level_make(&m, b, read, &l, &wrong)) SAY("%.*s\n", (int)wrong.message.n, wrong.message.p);
    const PlaceLaid *p = &l.of;
    const Text placed = recipe_debug(&m, recipe_way_RPlaceds(), &l.placed);
    uint64_t h = more(7, placed.p, placed.n);
    for (size_t i = 0; i < p->strewn.n; i++) { h = more(h, p->strewn.p[i].mesh.p, p->strewn.p[i].mesh.n); h = more(h, p->strewn.p[i].twins.p, p->strewn.p[i].twins.n * sizeof *p->strewn.p[i].twins.p); }
    for (size_t i = 0; i < p->said.n; i++) h = more(h, p->said.p[i].p, p->said.p[i].n);
    h = more(h, p->spray.p, p->spray.n * sizeof *p->spray.p);
    h = more(h, (const double[]){p->seen, p->eye.c[0], p->eye.c[1], p->eye.c[2], p->look.c[0], p->look.c[1], p->look.c[2], p->lens, p->sun.is, (double)p->sun.v[0], (double)p->sun.v[1], p->open.is, (double)p->open.v[0], (double)p->open.v[1]}, 14 * sizeof(double));
    level_made_done(b);
    mem_close(&m);
    return h;
}
static void kept(void) {
    char dir[] = "/tmp/art-level-XXXXXX", at[4096];
    size_t asked, files = 0;
    if (!mkdtemp(dir)) SAY("no folder\n");
    MakeTool *plain = make_open(&(MakeSet){.threads = 2});
    // Each round is another program, for all it knows; before the last what lies there is spoilt.
    uint64_t is[4];
    for (int k = 0; k < 4; k++) is[k] = all_of(plain, SAID[k], &asked);
    make_close(plain);
    for (int round_ = 0; round_ < 3; round_++) {
        MakeTool *t = make_open(&(MakeSet){.threads = 2, .shelf = dir});
        make_worth(t, 0.);
        for (int k = 0; k < 3; k++) {
            if (all_of(t, SAID[k], &asked) != is[k]) SAY("recipe %d is another in round %d\n", k, round_);
            if ((asked == 0) != (round_ == 1)) SAY("recipe %d in round %d: %zu assets are asked for\n", k, round_, asked);
        }
        make_close(t);
        snprintf(at, sizeof at, "%s/level", dir);
        DIR *d = opendir(at);
        for (const struct dirent *e; round_ == 1 && d && (e = readdir(d));) {
            snprintf(at, sizeof at, "%s/level/%s", dir, e->d_name);
            FILE *f = e->d_name[0] == '.' ? NULL : fopen(at, "r+b");
            if (!f) continue;
            fseek(f, 40, SEEK_SET);
            fputc(200, f);
            fclose(f);
            files++;
        }
        if (d) closedir(d);
    }
    if (files != 3) SAY("%zu levels lie there\n", files);
    static const char *const KINDS[] = {"level", "asset", "size", "sculpted", "land"};
    for (size_t k = 0; k < sizeof KINDS / sizeof *KINDS; k++) {
        snprintf(at, sizeof at, "%s/%s", dir, KINDS[k]);
        DIR *d = opendir(at);
        for (const struct dirent *e; d && (e = readdir(d));) { snprintf(at, sizeof at, "%s/%s/%s", dir, KINDS[k], e->d_name); unlink(at); }
        if (d) closedir(d);
        snprintf(at, sizeof at, "%s/%s", dir, KINDS[k]);
        rmdir(at);
    }
    if (rmdir(dir)) SAY("something else lies in %s\n", dir);
    printf("3 levels, laid once\n");
}
static MakeTool *SHARED;
static void *racing(void *out) { uint64_t *h = out; for (int i = 0; i < 4; i++) h[i] = lain(SHARED, SAID[i], false).h; return NULL; }
static void race(int n) {
    if (n < 1 || n > 8) SAY("1 to 8 threads\n");
    SHARED = make_open(&(MakeSet){.threads = 2});
    pthread_t t[8];
    uint64_t h[8][4];
    for (int i = 0; i < n; i++) if (pthread_create(&t[i], NULL, racing, h[i])) SAY("no thread\n");
    for (int i = 0; i < n; i++) pthread_join(t[i], NULL);
    for (int i = 1; i < n; i++) if (memcmp(h[i], h[0], sizeof h[0])) SAY("thread %d has another\n", i);
    make_close(SHARED);
    printf("%d threads the same\n", n);
}
int main(int argc, char **argv) {
    const char *how = argc > 1 ? argv[1] : "all";
    const int n = argc > 2 ? atoi(argv[2]) : 3;
    if (!strcmp(how, "all")) all();
    else if (!strcmp(how, "spoilt")) spoilt(n);
    else if (!strcmp(how, "pins")) pins(n);
    else if (!strcmp(how, "round")) around();
    else if (!strcmp(how, "race")) race(n);
    else if (!strcmp(how, "kept")) kept();
    else SAY("all, spoilt, pins, round, kept or race\n");
    return 0;
}
