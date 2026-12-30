// Finished assets as bytes and back, for the tools that find memory errors and threads that clash (check.sh).
//   test back <recipe> <n>    each asset written and read again, the same; and n times spoilt: refused, or a mesh whose places are all there
//   test told 1               what a recipe that is wrong in several places is told, and what a ray meets of a solid
// run: back ../tests/whole/small.star 150
// run: told 1
//   test within               a ball in a ball, hundreds of metres and kilometres out: it is in it, and that is found in the end
// run: within
// threads: back ../tests/whole/small.star 5
#define _GNU_SOURCE
#include "built/built.h"
#include "paint/shelf.h"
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
/// What stands on a big solid asks where its skin is hundreds of times: the first by all its triangles, the rest by the tree kept of them. The same is met.
static void asked_again(void) {
    says("b = solid.ball(.5, seg=96).cut(solid.cyl(.1, 2)).rough(.01, .1, seed=2)\n"
        "r = Rng(\"rays\")\n"
        "l = [(r.uniform(-.7, .7), r.uniform(-.7, .7), r.uniform(-1, 1)) for i in range(150)]\n"
        "for way in ((0, 0, -1), (0, 1, 0), (.3, -.2, .1)):\n"
        "    for p in l:\n"
        "        once = b.move(at=(0, 0, 0)).on(p, way=way, miss=None)\n"            // a solid of its own: never asked before
        "        again = b.on(p, way=way, miss=None)\n"
        "        if str(once) != str(again): fail(\"%r and %r\" % (once, again))\n"
        "if b.on((3, 0, 0), miss=7) != 7 or b.on((0, 0, 9), way=(0, 0, 1), miss=None) != None: fail(\"what is missed\")\n"
        "far = b.on((0, .3, 900))\n"                                               // from far off, where small numbers are coarse
        "if str(far.at[2]) != str(b.move(at=(0, 0, 0)).on((0, .3, 900)).at[2]): fail(\"from far\")\n"
        "g = Asset(\"SM_G\")\ng.box((1, 1, 1), mat=\"Oak\").done()\n", NULL, 0, 1);
}
/// Things made by hand, of what was missed when thirty were (cloud/73/things.md).
static void hand_made(void) {
#define NEAR_ "def near(a, b, by=1e-6):\n    for i in range(len(b)):\n        if abs(a[i] - b[i]) > by: fail(\"%r is not %r\" % (a, b))\n"
#define DONE_ "g = Asset(\"SM_G\")\ng.box((1, 1, 1), mat=\"Oak\").done()\n"
    // Ways of an xf: the first said of x, z, y is kept to the last digit, with no other z as upright as can be; and they are read again.
    says(NEAR_ "m = xf((1, 2, 3), z=(0, 1, 1))\nnear(m.at, (1, 2, 3))\nnear(m.z, (0, .70710678, .70710678))\nnear(m.out, m.z)\nnear(m.y, (0, -.70710678, .70710678))\nnear(m.x, vec.cross(m.y, m.z))\n"
        "for a in ((1, 0, 0), (0, 1, 0), (0, 0, 1), (0, 0, -1), (1, 2, -3)):\n    for b in ((0, 1, 1), (3, 0, 1)):\n"
        "        for m in (xf(x=a, y=b), xf(x=a, z=b), xf(z=a, y=b), xf(x=a), xf(y=a), xf(z=a)):\n"
        "            near((vec.length(m.x), vec.length(m.y), vec.length(m.z)), (1, 1, 1))\n            near(vec.cross(m.x, m.y), m.z)\n"
        "        near(xf(x=a, y=b).x, vec.norm(a))\n        near(xf(z=a, x=b).x, vec.norm(b))\n        near(xf(z=a, y=b).z, vec.norm(a))\n"
        "near(xf((0, 0, 1), rot=(0, 0, 90)).x, (0, 1, 0))\n" DONE_, NULL, 0, 1);
    says("xf(x=(1, 0, 0), z=(2, 0, 0))\n", "xf() `x` and `z` look along one line, which says nothing of the way it is turned", 0, 0);
    says("xf(z=(0, 0, 0))\n", "xf() `x`, `y`, `z` are the ways its axes look, such as z=(0, 1, 0), not (0, 0, 0)", 0, 0);
    says("xf(rot=(0, 0, 1), z=(0, 1, 0))\n", "xf() takes `rot`, or the ways its axes look (`x`, `y`, `z`), not both", 0, 0);
    // Places along a line: as `along` has them, both ends among them.
    says(NEAR_ "l = path.arc((0, 0, 0), 1, 0, 90) if False else [(cos(radians(i * 3)), sin(radians(i * 3)), 0) for i in range(31)]\nf = path.frames(l, n=4)\n"
        "if len(f) != 4: fail(len(f))\nnear(f[0].at, (1, 0, 0))\nnear(f[3].at, (0, 1, 0))\nnear(f[0].x, (0, 1, 0), .04)\nnear(f[1].z, (0, 0, 1))\nnear(f[3].y, (0, -1, 0), .04)\n"
        "if len(path.frames(l, every=.1)) != 17 or len(path.frames([(0, 0, 0), (1, 0, 0), (1, 1, 0)], n=6, closed=True)) != 6: fail(\"many\")\n" DONE_, NULL, 0, 1);
    // Walls: inward, or outward where it is below nothing; closed, so that it can be cut; and a pipe, which has no floor.
    says(NEAR_ "p = [(0, 0), (.05, 0), (.06, .02), (.06, .1)]\na = solid.lathe(p, wall=.004)\nnear(a.bounds()[1], (.06, .06, .1), 1e-4)\nnear(a.on((0, 0, 1)).at, (0, 0, .004), 1e-4)\nnear(a.on((0, 0, .08), way=(1, 0, 0)).at, (.056, 0, .08), 1e-3)\n"
        "near(solid.lathe(p, wall=-.004).bounds()[1], (.064, .064, .1), 1e-3)\nb = solid.lathe([(.03, 0), (.03, .1)], wall=.005)\nif b.on((0, 0, 1), miss=None) != None: fail(\"a floor\")\nnear(b.on((0, 0, .05), way=(1, 0, 0)).at, (.025, 0, .05), 1e-4)\n"
        "g = Asset(\"SM_G\")\ng.add(a.cut(solid.box((.02, .2, .02), at=(0, 0, .06))), \"Oak\")\ng.lathe(p, \"Glass\", wall=.003, m=xf((0, 0, 0)))\ng.done()\n", NULL, 0, 1);
    says("solid.lathe([(0, 0), (1, 0), (1, 1)], wall=.1, rim=[1])\n", "lathe() `rim` counts the points of an outline drawn whole: with `wall` they are other ones", 0, 0);
    // A sheet whose walls are thinner than two of its round edges closes all the same; one that goes through itself is told of.
    says("g = Asset(\"SM_G\")\nf = solid.sheet(rr(.06, .06, .005), [rr(.058, .058, .004)], .01)\ng.add(f.cut(solid.box((.01, .2, .02))), \"Oak\")\ng.done()\n", NULL, 0, 1);
    says(DONE_ "solid.sheet([(0, 0), (.1, 0), (.1, .1), (.05, -.05)], [], .003)\n", NULL, 1, 1);
    // Solids let go of: into a cup they stay, turned any way, and the same each time.
    says(NEAR_ "cup = solid.lathe([(0, 0), (.05, 0), (.06, .1)], wall=.004)\npin = solid.cyl(.003, .03)\nnut = solid.box((.008, .008, .004))\nl = physics.pile([pin, nut], n=12, on=cup, seed=3)\n"
        "if len(l) != 12: fail(len(l))\nfor i, m in l:\n    if hypot(m.at[0], m.at[1]) > .06 or m.at[2] < .003 or m.at[2] > .12: fail(m.at)\n"
        "if [i for i, m in l] != [0, 1] * 6: fail(\"turn about\")\nif str(l) != str(physics.pile([pin, nut], n=12, on=cup, seed=3)): fail(\"another\")\n"
        "d = physics.drop(nut, at=(.2, 0, .1))\nnear(d[0][1].at, (.2, 0, .002), .02)\nif len(physics.scatter([nut], n=5, wide=.1)) != 5: fail(\"strewn\")\n" DONE_, NULL, 0, 1);
    says("physics.settle([solid.box((1, 1, 1))])\n", "physics.settle() lets go of what put() placed; solids go to physics.drop(), pile() or scatter(), which say where each came to rest", 0, 0);
}
/// One of many alike is painted for all: fewer pieces lie on the picture, each finer, those alike have the same places on it, and one that is mirrored or
/// a hair longer has its own.
static void alike(void) {
    static const char OF_[] = "a = Asset(\"SM_A\")\nw = solid.sheet([(0, 0), (.03, 0), (.03, .01), (.01, .02)], [], .008)\n"
        "for k in range(12): a.add(w, \"Key\", at=(k * .05, 0, .1 + k * .01), rot=(k * 20, k * 7, 0))\n"
        "a.add(solid.sheet([(0, 0), (-.03, 0), (-.03, .01), (-.01, .02)], [], .008), \"Key\", at=(0, .3, 0))\n"
        "a.add(solid.sheet([(0, 0), (.032, 0), (.032, .01), (.01, .02)], [], .008), \"Key\", at=(.2, .3, 0))\n"
        "a.box((.2, .1, .02), mat=\"Oak\")\na.texture({\"Key\": tex.like(\"bone\"), \"Oak\": tex.like(\"oak\")}, size=256%s)\na.done()\n";
    size_t pieces[2] = {0};
    float dense[2] = {0.f};
    for (int is = 0; is < 2; is++) {
        Mem m;
        MakeWrong w = {0};
        BuiltRecipe r;
        BuiltOnes ones = {0};
        char text[sizeof OF_ + 40];
        mem_open(&m);
        MakeTool *t = make_open(&(MakeSet){.threads = 2});
        snprintf(text, sizeof text, OF_, is ? ", alike=[\"Key\"]" : "");
        if (!built_read(t, &m, "alike.star", text, strlen(text), &r, &w) || !built_make(t, &m, &r, "../tests/whole", NULL, 0, NULL, &ones, &w)) SAY("%s\n", w.message);
        const Built *b = AT(ones, 0).built;
        pieces[is] = b->maps.said.pieces;
        dense[is] = b->maps.said.px_per_m;
        if (b->maps.said.overlaps) SAY("%zu pixels are said to lie on one another\n", b->maps.said.overlaps);
        const Layer *part = mesh_layer(&b->mesh, "part"), *uv = mesh_layer(&b->mesh, "uv");
        if (!part || !uv || uv->by != BY_CORNER) SAY("no places\n");
        // How many of the fourteen have places of their own: by where the first corner of each lies.
        V2s seen = {0};
        for (uint32_t k = 0; k < 14; k++) for (size_t f = 0; f < part->data.u32.n; f++) if (AT(part->data.u32, f) == k) {
            const V2 at = AT(uv->data.v2, AT(b->mesh.from, f));
            size_t i = 0;
            while (i < seen.n && !(seen.p[i].c[0] == at.c[0] && seen.p[i].c[1] == at.c[1])) i++;
            if (i == seen.n) PUSH(&m, seen, at);
            break;
        }
        if (seen.n != (is ? 5u : 14u)) SAY("%zu of 14 have places of their own\n", seen.n);       // three of the twelve, and the two that are others
        make_close(t);
        mem_close(&m);
    }
    if (!(pieces[1] < pieces[0] && dense[1] > dense[0] * 1.1f)) SAY("%zu pieces, then %zu; %g pixels a metre, then %g\n", pieces[0], pieces[1], (double)dense[0], (double)dense[1]);
}
static void wrongs(void) {
#define NONE_(name) name " = Asset(\"SM_" name "\")\n" name ".add(solid.box((1, 1, 1)).cut(solid.box((2, 2, 2))), \"Oak\")\n" name ".done()\n"
#define GOOD_ "g = Asset(\"SM_G\")\ng.box((1, 1, 1), mat=\"Oak\").done()\n"
    says(GOOD_ NONE_("a"), "cut() leaves nothing", 0, 0);
    says(NONE_("a") GOOD_ NONE_("b") NONE_("c"), "cut() leaves nothing. Also line 7: cut() leaves nothing; line 10: cut() leaves nothing", 0, 0);
    // Where a ray meets it: from outside, from inside, past it, and with no way at all.
#define ON_ "b = solid.box((1, 2, 3))\ndef near(a, b):\n    for i in range(3):\n        if abs(a[i] - b[i]) > 1e-6: fail(\"%r is not %r\" % (a, b))\n"
    says(ON_ "p = b.on((5, .3, .2), way=(-2, 0, 0))\nnear(p.at, (.5, .3, .2))\nnear(p.out, (1, 0, 0))\nnear(p.point((0, .1, .01)), (.51, .3, .3))\nnear(b.on((.1, .1, 9)).at, (.1, .1, 1.5))\nnear(b.on((.1, .1, 0)).out, (0, 0, -1))\n" GOOD_, NULL, 0, 1);
    says("p = solid.box((1, 2, 3)).on((5, 0, 9))\n", "on(): nothing of it lies that way from (5, 0, 9): it goes from (-0.5, -1, -1.5) to (0.5, 1, 1.5); with miss=None it answers None there", 0, 0);
    asked_again();
    hand_made();
    alike();
    // None is no body, and a rim as wide as its stamp is told, once.
    says("g = Asset(\"SM_G\")\ng.box((1, 1, 1), mat=\"Oak\").done(collide=None)\n", NULL, 0, 0);
    says(GOOD_ "for i in range(3): tex.stamp((0, 0, 0), .1, ring=.05)\ntex.stamp((0, 0, 0), .1, ring=.02)\n", NULL, 1, 1);
    puts("each mistake told");
}
int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "told")) { wrongs(); return 0; }
    if (argc == 4 && !strcmp(argv[1], "back")) back(argv[2], atoi(argv[3]));
    else if (argc == 2 && !strcmp(argv[1], "within")) within_();
    else return 2;
    return 0;
}
