// Finished assets as bytes and back, for the tools that find memory errors and threads that clash (check.sh).
//   test back <recipe> <n>    each asset written and read again, the same; and n times spoilt: refused, or a mesh whose places are all there
//   test told 1               what a recipe that is wrong in several places is told, and what a ray meets of a solid
// run: back ../tests/whole/small.star 150
// run: told 1
//   test torn <recipe>        one on the shelf whose mesh has a layer of ours of another kind, or faces that are no triangles, its sum right all the same: refused
// run: torn ../tests/whole/small.star
//   test form              the form a look is of, made and then taken from the shelf: the same
// run: form
//   test within               a ball in a ball, hundreds of metres and kilometres out: it is in it, and that is found in the end
// run: within
// threads: back ../tests/whole/small.star 5
#define _GNU_SOURCE
#include "built/built.h"
#include "paint/shelf.h"
#include <dirent.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
typedef struct { Mem m; MakeTool *t; BuiltRecipe r; BuiltOnes ones; MakeWrong w; } All;
static bool all(All *a, const char *path) {
    Bytes b = {0};
    Wrong w;
    mem_open(&a->m);
    a->ones = (BuiltOnes){0};
    a->w = (MakeWrong){0};
    a->t = make_open(&(MakeSet){.threads = 2});
    if (!file_load(&a->m, path, 1 << 20, &b, &w)) SAY("%s\n", w.why);
    PUSH(&a->m, b, 0);
    b.n--;
    if (!built_read(a->t, &a->m, "small.star", (const char *)b.p, b.n, &a->r, &a->w)) SAY("%u: %s\n", a->w.line, a->w.message);
    return built_make(a->t, &a->m, &a->r, "../tests/whole", NULL, 0, NULL, &a->ones, &a->w);
}
static void done(All *a) { make_close(a->t); mem_close(&a->m); }
/// Everything of it is there to be used.
static size_t used(Mem *m, const Built *b) {
    size_t n = b->glb.n;
    for (size_t i = 0; i < b->mesh.corners.n; i++) n += (size_t)(AT(b->mesh.at, AT(b->mesh.corners, i)).c[0] < 0.f);
    for (size_t f = 0; f < faces_of(&b->mesh); f++) n += AT(b->mesh.from, f + 1) - AT(b->mesh.from, f);
    BuiltLooks l = built_looks(m, &b->mesh);
    return n + l.n;
}
static void back(const char *path, int many) {
    All a;
    uint32_t s = 9;
    size_t good = 0, assets = 0;
    if (!all(&a, path)) SAY("%u: %s\n", a.w.line, a.w.message);
    for (size_t i = 0; i < a.ones.n; i++) {
        const Built *b = AT(a.ones, i).built;
        Mem m;
        Bytes said = {0}, again = {0};
        mem_open(&m);
        built_write(&m, &said, b);
        Built *o = NEW(&m, Built, {0});
        if (!built_back(&m, said.p, said.n, &b->stuffs, 2, o)) SAY("%s does not come back\n", b->name);
        built_write(&m, &again, o);
        if (again.n != said.n || memcmp(again.p, said.p, said.n) || used(&m, o) != used(&m, b)) SAY("%s comes back as another\n", b->name);
        assets++;
        for (int k = 0; k < many; k++) {
            Mem own;
            Bytes x = {0};
            mem_open(&own);
            size_t n = k % 3 == 2 ? next(&s) % (said.n + 1) : said.n;
            SIZED(&own, x, n);
            copy(x.p, said.p, n);
            for (uint32_t c = 1 + next(&s) % 4; n && c; c--) x.p[next(&s) % (next(&s) % 2 && n > 400 ? 400 : n)] = (uint8_t)(next(&s) % 2 ? 255 : next(&s));
            Built *z = NEW(&own, Built, {0});
            if (built_back(&own, x.p, n, &b->stuffs, 1, z)) { good++; used(&own, z); }
            mem_close(&own);
        }
        mem_close(&m);
    }
    if (!assets) SAY("nothing was made\n");
    done(&a);
    printf("%zu assets come back, %zu of %zu spoilt ones are taken\n", assets, good, assets * (size_t)many);
}
/// Whoever reads a finished one takes `uv` for two numbers a corner, and its faces by threes, without a look.
static void torn(const char *path) {
    static const char *const ALL[] = {"nothing", "its normals are one number each", "its uv are one number each", "its parts are places", "a mark lies by faces", "its faces have one corner", "a hull's faces have one corner", "its colours are whole numbers"};
    All a;
    if (!all(&a, path) || !a.ones.n) SAY("%u: %s\n", a.w.line, a.w.message);
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) {
        Mem m;
        mem_open(&m);
        Built b = *AT(a.ones, 0).built, *o = NEW(&m, Built, {0});
        Mesh *x = &b.mesh, hull = mesh_copy(&m, &b.mesh);
        *x = mesh_copy(&m, x);
        b.collision = (Meshes){0};
        PUSH(&m, b.collision, hull);
        Data one = {.kind = OF_F32}, place = {.kind = OF_V3}, whole = {.kind = OF_U32};
        for (size_t c = 0; c < x->corners.n; c++) { PUSH(&m, one.f32, 1.f); PUSH(&m, whole.u32, 1); }
        for (size_t f = 0; f < faces_of(x); f++) PUSH(&m, place.v3, v3(0.f, 0.f, 0.f));
        switch (i) {
        case 0: break;
        case 1: mesh_set(&m, x, "normal", BY_CORNER, &one); break;
        case 2: mesh_set(&m, x, "uv", BY_CORNER, &one); break;
        case 3: mesh_set(&m, x, "part", BY_FACE, &place); break;
        case 4: one.f32.n = faces_of(x); mesh_set(&m, x, "mark:dirt", BY_FACE, &one); break;
        case 7: mesh_set(&m, x, "color", BY_CORNER, &whole); break;
        default: { Mesh *of = i == 5 ? x : &b.collision.p[0]; of->layers = (Layers){0}; of->from = (Ids){0}; for (size_t c = 0; c <= of->corners.n; c++) PUSH(&m, of->from, (uint32_t)c); }
        }
        Bytes said = {0};
        built_write(&m, &said, &b);
        if (built_back(&m, said.p, said.n, &b.stuffs, 1, o) != !i) SAY("%s: %s\n", ALL[i], i ? "it comes back as if it were sound" : "it does not come back");
        mem_close(&m);
    }
    done(&a);
    puts("none of them comes back");
}
static void within_(void) {
    size_t n = 0;
    for (int out = 0; out < 6; out++) for (int turn = 0; turn < 40; turn++) {
        static const float FAR[6] = {0.f, 600.f, 1500.f, 3000.f, 5000.f, 9000.f};
        enum { ROUND = 9, HIGH = 6 };
        Mem m;
        Mesh o = {0};
        Ids part = {0};
        mem_open(&m);
        PUSH(&m, o.from, 0);
        for (uint32_t b = 0; b < 2; b++) {
            const float r = b ? 1.f : 3.f, by = (float)turn * .037f;
            const uint32_t first = (uint32_t)o.at.n;
            for (int j = 0; j <= HIGH; j++) for (int i = 0; i < ROUND; i++) {
                const float a = ((float)i + by) / (float)ROUND * 6.2831853f, e = (float)j / (float)HIGH * 3.14159265f;
                PUSH(&m, o.at, v3(r * sinf(e) * cosf(a) + FAR[out], r * sinf(e) * sinf(a) - FAR[out] * .3f, r * cosf(e) + by + FAR[out]));
            }
            for (uint32_t j = 0; j < HIGH; j++) for (uint32_t i = 0; i < ROUND; i++) {
                const uint32_t a = first + j * ROUND + i, c = first + j * ROUND + (i + 1) % ROUND;
                PUSH(&m, o.corners, a); PUSH(&m, o.corners, a + ROUND); PUSH(&m, o.corners, c + ROUND); PUSH(&m, o.corners, c);
                PUSH(&m, o.from, (uint32_t)o.corners.n);
                PUSH(&m, part, b);
            }
        }
        BuiltParts p = built_parts(&m, &o, &part, 2);
        alarm(20);
        const float gap = built_gap(&m, &p, 0, 1, 0.f);
        alarm(0);
        if (gap != 0.f) SAY("a ball in a ball, %g m out, turn %d, is %g m off it\n", (double)FAR[out], turn, (double)gap);
        n++;
        mem_close(&m);
    }
    printf("%zu balls are in their balls\n", n);
}
/// Its bytes, without how long its pictures took.
/// A recipe made: its assets, or with `why` what it says instead.
static void says(const char *text, const char *why, size_t warned, size_t hulls) {
    Mem m;
    MakeWrong w = {0};
    BuiltRecipe r;
    BuiltOnes ones = {0};
    mem_open(&m);
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    const bool ok = built_read(t, &m, "told.star", text, strlen(text), &r, &w) && built_make(t, &m, &r, "../tests/whole", NULL, 0, NULL, &ones, &w);
    if (ok == !!why || (why && strcmp(w.message, why))) SAY("%s\n%s\nnot\n%s\n", text, ok ? "it was made" : w.message, why ? why : "made");
    if (ok && (r.recipe->warnings.n != warned || AT(ones, 0).built->collision.n != hulls)) SAY("%s\n%zu warnings, %zu hulls\n", text, r.recipe->warnings.n, AT(ones, 0).built->collision.n);
    make_close(t);
    mem_close(&m);
}
/// A mistake in a step of a shape: of the line that step stands on, whatever line its part is added on.
static void stepped(void) {
#define S_ "a = Asset(\"SM_A\")\ns = solid.box((1, 1, 1))\n"
#define ADD_ "a.add(s, \"Oak\")\na.done()\n"
    static const struct { const char *text; uint32_t line, col; const char *why; } ALL[] = {
        {S_ "s = s.bend(90, axis=\"x\", start=.4, end=.2)\n" ADD_, 3, 1, "bend() has no length along that axis: it goes from start=0.4 to end=0.2, and the thing lies from -0.5 to 0.5 on x (in the part of line 4)"},
        {S_ "s = s.bend(90, axis=\"x\", start=.4, end=.2)\n\ns = s.bevel(.01).cut(solid.ball(.1))\n" ADD_, 3, 1, "bend() has no length along that axis: it goes from start=0.4 to end=0.2, and the thing lies from -0.5 to 0.5 on x (in the part of line 6)"},
        {S_ "s = s.inset(2, deep=.01, side=\"top\")\n" ADD_, 3, 1, "its flat faces on that side are too small for a margin of 2 m (in the part of line 4)"},
        {S_ "a.add(s.bend(90, axis=\"x\", start=.4, end=.2), \"Oak\")\na.done()\n", 3, 1, "bend() has no length along that axis: it goes from start=0.4 to end=0.2, and the thing lies from -0.5 to 0.5 on x"},
        {S_ "e = s.edit()\ne = e.bevel(\"sharp\", .02, near=(50, 0, 50))\ns = e\n" ADD_, 4, 1, "bevel(): near=(50, 0, 50) is 70 m off all of it: a place is in metres, (0.5, 0, 0.5) (in the part of line 6)"},
        {S_ "s = s.edit().inset(\"top\", .1, deep=5)\n" ADD_, 3, 1, "inset(): deep=5 goes out on the other side: all of it is 1 by 1 by 1 m (in the part of line 4)"},
        {S_ "s = s.edit().move(\"last\", (0, 0, 1))\n" ADD_, 3, 1, "move(): \"last\" is what the step before made or moved, and there is none of that yet: say it of the thing, \"top\", or \"edges\" with near= (in the part of line 4)"},
        // What is right stays so: a well as deep as the thing, a place beside it.
        {S_ "s = s.edit().inset(\"top\", .1, deep=.9).bevel(\"sharp\", .01, near=(3, 0, 5))\n" ADD_, 0, 0, NULL},
    };
    MakeTool *t = make_open(&(MakeSet){.threads = 2});
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) {
        Mem m;
        MakeWrong w = {0};
        BuiltRecipe r;
        BuiltOnes ones = {0};
        mem_open(&m);
        const bool ok = built_read(t, &m, "told.star", ALL[i].text, strlen(ALL[i].text), &r, &w) && built_make(t, &m, &r, "../tests/whole", NULL, 0, NULL, &ones, &w);
        if (ok != !ALL[i].why || (!ok && (strcmp(w.message, ALL[i].why) || w.line != ALL[i].line || w.col != ALL[i].col))) SAY("%s\n%u:%u: %s\nnot\n%u:%u: %s\n", ALL[i].text, w.line, w.col, ok ? "it was made" : w.message, ALL[i].line, ALL[i].col, ALL[i].why ? ALL[i].why : "made");
        mem_close(&m);
    }
    make_close(t);
}
static void wrongs(void) {
    stepped();
#define NONE_(name) name " = Asset(\"SM_" name "\")\n" name ".add(solid.box((1, 1, 1)).cut(solid.box((2, 2, 2))), \"Oak\")\n" name ".done()\n"
#define GOOD_ "g = Asset(\"SM_G\")\ng.box((1, 1, 1), mat=\"Oak\").done()\n"
    says(GOOD_ NONE_("a"), "cut() leaves nothing", 0, 0);
    says(NONE_("a") GOOD_ NONE_("b") NONE_("c"), "cut() leaves nothing. Also line 7: cut() leaves nothing; line 10: cut() leaves nothing", 0, 0);
    // Where a ray meets it: from outside, from inside, past it, and with no way at all.
#define ON_ "b = solid.box((1, 2, 3))\ndef near(a, b):\n    for i in range(3):\n        if abs(a[i] - b[i]) > 1e-6: fail(\"%r is not %r\" % (a, b))\n"
    says(ON_ "p = b.on((5, .3, .2), way=(-2, 0, 0))\nnear(p.at, (.5, .3, .2))\nnear(p.out, (1, 0, 0))\nnear(p.point((0, .1, .01)), (.51, .3, .3))\nnear(b.on((.1, .1, 9)).at, (.1, .1, 1.5))\nnear(b.on((.1, .1, 0)).out, (0, 0, -1))\n" GOOD_, NULL, 0, 1);
    says("p = solid.box((1, 2, 3)).on((5, 0, 9))\n", "on(): nothing of it lies that way from (5, 0, 9): it goes from (-0.5, -1, -1.5) to (0.5, 1, 1.5)", 0, 0);
    // None is no body, and a rim as wide as its stamp is told, once.
    says("g = Asset(\"SM_G\")\ng.box((1, 1, 1), mat=\"Oak\").done(collide=None)\n", NULL, 0, 0);
    says(GOOD_ "for i in range(3): x = tex.stamp((0, 0, 0), .1, ring=.05)\ny = tex.stamp((0, 0, 0), .1, ring=.02)\n", NULL, 1, 1);
    puts("each mistake told");
}
static void form(void) {
    char dir[] = "/tmp/art-form-XXXXXX";
    static const char TEXT[] = "b = Asset(\"SM_B\")\nb.add(solid.box((1, 1, 1)).cut(solid.ball(.6)), \"Oak\")\nb.box((2, 2, .1), (0, 0, -.5), \"Iron\")\nb.done()\n";
    Bytes said[3] = {{0}};
    Mem m;
    mem_open(&m);
    if (!mkdtemp(dir)) SAY("no folder to be had\n");
    // Made, taken from the shelf, and made with no shelf at all.
    for (int k = 0; k < 3; k++) {
        MakeWrong w = {0};
        BuiltRecipe r;
        Mesh mesh = {0};
        Words mats = {0};
        MakeTool *t = make_open(&(MakeSet){.threads = 2, .shelf = k < 2 ? dir : NULL});
        t->shelf.worth = 0.;
        if (!built_read(t, &m, "form.star", TEXT, sizeof TEXT - 1, &r, &w) || !built_draft(t, &m, &r, NULL, &AT(r.recipe->assets, 0), 200, NULL, &mesh, &mats, &w)) SAY("%s\n", w.message);
        if (!mesh.corners.n || mats.n != 2) SAY("a form of %zu corners and %zu materials\n", mesh.corners.n, mats.n);
        built_write(&m, &said[k], &(Built){.name = "form", .mesh = mesh, .mats = mats});
        make_close(t);
        if (said[k].n != said[0].n || memcmp(said[k].p, said[0].p, said[0].n)) SAY("a form is another %s\n", k == 1 ? "from the shelf" : "without one");
    }
    size_t kept = 0;
    DIR *d = opendir(dir);
    for (struct dirent *e; d && (e = readdir(d));) { kept += strstr(e->d_name, "form") != NULL; if (e->d_name[0] != '.') unlinkat(dirfd(d), e->d_name, 0); }
    if (d) closedir(d);
    rmdir(dir);
    if (kept != 1) SAY("%zu forms on the shelf\n", kept);
    printf("a form comes back, %zu bytes\n", said[0].n);
    mem_close(&m);
}
int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "form")) { form(); return 0; }
    if (argc == 3 && !strcmp(argv[1], "told")) { wrongs(); return 0; }
    if (argc == 4 && !strcmp(argv[1], "back")) back(argv[2], atoi(argv[3]));
    else if (argc == 3 && !strcmp(argv[1], "torn")) torn(argv[2]);
    else if (argc == 2 && !strcmp(argv[1], "within")) within_();
    else return 2;
    return 0;
}
