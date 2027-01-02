// A maker's own look at a file, by itself, for the tools that find memory errors and threads that clash (check.sh).
//   test asks <part>   (0: a first look and the next, 1: how deep and how large, 2: what hides and ages, 3 and 4: what glows, 5: the two sheets, 6: what a stranger gets; each a run of its own) each thing that can be asked, of balls made here: what is said, how large its sheet is, what is clicked, what stays
//   test wrong         each thing that cannot: what is said, and that the right way to ask is in it
//   test photo         a photograph's camera is found again from places on it, by metres and by clicks
//   test greys         a grey ball in each light comes out as onlook_greys says
//   test race          two looks at once at one kept heap of models
// run: asks 0
// run: asks 1
// run: asks 2
// run: asks 3
// run: asks 4
// run: asks 5
// run: asks 6
// run: wrong
// run: photo
// run: greys
// threads: race
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "onlook/in.h"
#include "view/folder.h"

#define FAIL(...) do { printf(__VA_ARGS__); printf("\n"); fflush(stdout); exit(1); } while (0)
static char top[40];
static const char *aglow = "";               // what the first ball's material has besides
static void words(Mem *m, Bytes *b, const char *t) { bytes_put(m, b, (const uint8_t *)t, strlen(t)); }
static double high;                    // how much higher the first lies
/// Balls of a base colour each, .2 m wide and .25 m apart along x, one node each: "b0", "b1", ..
static double sunk;                    // how much lower than the others the last ball lies
static void balls(Mem *m, const char *rel, const float (*color)[3], size_t n, float wide_) {
    enum { UP = 24, ROUND = 48 };
    Bytes bin = {0}, js = {0}, out = {0};
    Floats at = {0};
    Ids is = {0};
    const char *why;
    for (int i = 0; i <= UP; i++) for (int j = 0; j <= ROUND; j++) {
        const float a = 3.14159265f * (float)i / (float)UP, b = 6.2831853f * (float)j / (float)ROUND;
        PUSH(m, at, sinf(a) * cosf(b)); PUSH(m, at, cosf(a)); PUSH(m, at, sinf(a) * sinf(b));
    }
    for (uint32_t i = 0; i < UP; i++) for (uint32_t j = 0; j < ROUND; j++) {
        const uint32_t a = i * (ROUND + 1) + j, b = a + ROUND + 1, q[6] = {a, a + 1, b, a + 1, b + 1, b};
        for (int k = 0; k < 6; k++) PUSH(m, is, q[k]);
    }
    const size_t points = at.n / 3, each = at.n * 4;
    for (size_t i = 0; i < at.n; i++) { const float x = at.p[i] * wide_ / 2.f; bytes_put(m, &bin, (const uint8_t *)&x, 4); }
    bytes_put(m, &bin, (const uint8_t *)at.p, each);
    bytes_put(m, &bin, (const uint8_t *)is.p, is.n * 4);
    words(m, &js, "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[");
    for (size_t i = 0; i < n; i++) words(m, &js, ask_say(m, "%s%zu", i ? "," : "", i));
    words(m, &js, "]}],\"nodes\":[");
    for (size_t i = 0; i < n; i++) words(m, &js, ask_say(m, "%s{\"name\":\"b%zu\",\"mesh\":%zu,\"translation\":[%g,%g,0]}", i ? "," : "", i, i, (double)i * .25, i + 1 == n ? .1 - sunk : i ? .1 : .1 + high));
    words(m, &js, "],\"meshes\":[");
    for (size_t i = 0; i < n; i++) words(m, &js, ask_say(m, "%s{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":1},\"indices\":2,\"material\":%zu}]}", i ? "," : "", i));
    words(m, &js, "],\"materials\":[");
    for (size_t i = 0; i < n; i++) words(m, &js, ask_say(m, "%s{\"name\":\"M%zu\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[%g,%g,%g,1],\"metallicFactor\":0,\"roughnessFactor\":1}%s}", i ? "," : "", i, (double)color[i][0], (double)color[i][1], (double)color[i][2], i ? "" : aglow));
    words(m, &js, ask_say(m, "],\"buffers\":[{\"byteLength\":%zu}],\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":%zu},{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu},{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu}],", bin.n, each, each, each, each * 2, is.n * 4));
    words(m, &js, ask_say(m, "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":%zu,\"type\":\"VEC3\",\"min\":[%g,%g,%g],\"max\":[%g,%g,%g]},{\"bufferView\":1,\"componentType\":5126,\"count\":%zu,\"type\":\"VEC3\"},{\"bufferView\":2,\"componentType\":5125,\"count\":%zu,\"type\":\"SCALAR\"}]}",
        points, (double)-wide_ / 2., (double)-wide_ / 2., (double)-wide_ / 2., (double)wide_ / 2., (double)wide_ / 2., (double)wide_ / 2., points, is.n));
    while (js.n % 4) words(m, &js, " ");
    const uint32_t head[5] = {0x46546C67u, 2, (uint32_t)(28 + js.n + bin.n), (uint32_t)js.n, 0x4E4F534Au}, next[2] = {(uint32_t)bin.n, 0x004E4942u};
    bytes_put(m, &out, (const uint8_t *)head, sizeof head);
    bytes_put(m, &out, js.p, js.n);
    bytes_put(m, &out, (const uint8_t *)next, sizeof next);
    bytes_put(m, &out, bin.p, bin.n);
    if (!folder_write(m, top, rel, out.p, out.n, &why)) FAIL("%s", why);
}
static const float GREY[3] = {.2158605f, .2158605f, .2158605f}, THREE[3][3] = {{.2158605f, .2158605f, .2158605f}, {.6f, .05f, .05f}, {.05f, .1f, .6f}};
static const char *asked(Mem *m, OnlookKept *k, const char *t, unsigned threads) {
    Json j;
    JsonWrong w;
    if (!json_read(m, t, strlen(t), &j, &w)) FAIL("the test's own question: %s", t);
    JsonOut o = json_out(m, false);
    stuff_doc_put(&o, onlook_call(m, k, &(OnlookWith){.root = top, .threads = threads}, &j));
    PUSH(m, o.to, 0);
    return (const char *)o.to.p;
}
static void has(const char *said, const char *is, const char *of) { if (!strstr(said, is)) FAIL("%s\n  says: %s\n  and not: %s", of, said, is); }
static void hasnt(const char *said, const char *is, const char *of) { if (strstr(said, is)) FAIL("%s\n  says: %s", of, said); }
static void begin(void) { snprintf(top, sizeof top, "/tmp/relay-onlook-XXXXXX"); if (!mkdtemp(top)) FAIL("no folder to be had"); }
static void end(void) { char t[80]; snprintf(t, sizeof t, "rm -r %s", top); if (system(t)) FAIL("the folder stays"); }

#define ASK(t) asked(&m, k, t, 2)
static void first_looks(OnlookKept *k) {
    Mem m;
    mem_open(&m);
    balls(&m, "a.glb", THREE, 3, .2f);
    const char *q = ASK("{\"path\":\"a.glb\",\"stages\":true}");
    has(q, "\"path\":", "a first look"); has(q, "\"pictures\"", "a first look reads"); has(q, "neutral light", "it is lit"); hasnt(q, "wrong", "nothing is wrong with balls");
    q = ASK("{\"path\":\"a.glb\",\"show\":\"clay\",\"stages\":true}");
    hasnt(q, "\"pictures\"", "again, and it is not read"); hasnt(q, "\"lit\"", "clay is not lit");
    // By name, by place, by a pixel of the last sheet: the front of the middle ball.
    q = ASK("{\"path\":\"a.glb\",\"from\":\"front\",\"show\":\"color\"}");
    has(q, "path", "from the front");
    q = ASK("{\"path\":\"a.glb\",\"near\":[350,115],\"show\":\"color\"}");
    has(q, "b1 [", "a click in the middle is on the middle ball");
    q = ASK("{\"path\":\"a.glb\",\"near\":[\"b2\",\"M0\",[0.25,-0.1,0.1,0.05]],\"show\":[\"clay\",\"color\"]}");
    has(q, "b2 [", "by a node's name"); has(q, "M0 [", "or its stuff's"); has(q, "0.05 m wide", "or a place, so wide");
    has(ASK("{\"path\":\"a.glb\",\"near\":[0.25,-0.06,0.1,0.05],\"show\":\"color\"}"), "hidden: what lies over it, [", "a place inside a ball shows its skin, not the dark");
    for (int i = 0; i < 2; i++) has(ASK(i ? "{\"path\":\"a.glb\",\"near\":\"b2\",\"show\":\"normals,texels\"}" : "{\"path\":\"a.glb\",\"near\":[0,-0.1,0.1,20,5,0.1],\"show\":\"color\"}"), "\"path\":", "with angles, and two words");
    has(ASK("{\"path\":\"a.glb\",\"show\":\"color\",\"before\":true}"), "there is none yet", "one version");
    has(ASK("{\"path\":\"a.glb\",\"show\":\"color\",\"size\":[0.7,null,0.4]}"), "z (high) is 0.2 m, the brief has 0.4", "it is half as high as it should be");
    hasnt(ASK("{\"path\":\"a.glb\",\"show\":\"color\",\"size\":[0.7,0.2,0.2]}"), "wrong", "it is as the brief has it");
    // Another version of it: it is read again, its cameras stay while it fits, and how it was lies beside it.
    balls(&m, "a.glb", (const float[3][3]){{.6f, .6f, .1f}, {.6f, .05f, .05f}, {.05f, .1f, .6f}}, 3, .2f);
    q = ASK("{\"path\":\"a.glb\",\"show\":\"color\",\"before\":true,\"stages\":true}");
    has(q, "\"pictures\"", "it is another file now"); hasnt(q, "none yet", "there was one before"); hasnt(q, "fitted anew", "it is as large");
    balls(&m, "a.glb", THREE, 1, .2f);
    has(ASK("{\"path\":\"a.glb\",\"show\":\"color\"}"), "fitted anew", "it is a third as wide");
    has(ASK("{\"path\":\"a.glb\",\"show\":\"color\",\"inline\":true}"), "png_base64", "the picture itself");
    mem_close(&m);
}
static void how_large(OnlookKept *k) {
    Mem m;
    mem_open(&m);
    balls(&m, "a.glb", THREE, 1, .2f);
    const char *q = ASK("{\"path\":\"a.glb\",\"show\":\"color\"}");
    has(q, "\"path\":", "a first look"); hasnt(q, "wrong", "nothing is wrong with a ball");
    // In centimetres now: held against the last look, which is said once, and against the brief for as long as it is so.
    balls(&m, "a.glb", THREE, 1, 20.f);
    has(ASK("{\"path\":\"a.glb\",\"show\":\"color\"}"), "it is 100 times too large", "it was .2 m a moment ago");
    hasnt(ASK("{\"path\":\"a.glb\",\"show\":\"color\"}"), "wrong", "that was said");
    has(ASK("{\"path\":\"a.glb\",\"show\":\"color\",\"size\":[0.2,0.2,null]}"), "100 times too large: a .glb is in metres, so multiply its points by 0.01", "the brief says how large it is");
    balls(&m, "a.glb", THREE, 1, .2f);
    has(ASK("{\"path\":\"a.glb\",\"show\":\"color\"}"), "100 times too small", "and back");
    // One that lies in the ground the others stand on is told of by how deep, and a hair's breadth is not; nor where nothing stands, or all of it goes far down.
    static const struct { double by; size_t n; const char *is; } SUNK[] = {{.03, 3, "\"under\":\"M2 goes 30 mm under z = 0, at [0.5, 0, -0.03]\""}, {.001, 3, NULL}, {.03, 1, NULL}, {.15, 3, NULL}};
    for (size_t i = 0; i < sizeof SUNK / sizeof *SUNK; i++) {
        sunk = SUNK[i].by;
        balls(&m, "a.glb", THREE, SUNK[i].n, .2f);
        q = ASK("{\"path\":\"a.glb\",\"show\":\"color\"}");
        if (SUNK[i].is) has(q, SUNK[i].is, "a ball in the ground"); else hasnt(q, "\"under\"", "none to tell of");
    }
    // Of something as high as a beast a claw in the ground by some millimetres is told of, and by a few it is pressed in.
    high = 1.9;
    for (int i = 0; i < 2; i++) {
        sunk = i ? .013 : .005;
        balls(&m, "a.glb", THREE, 3, .2f);
        q = ASK("{\"path\":\"a.glb\",\"show\":\"color\"}");
        if (i) has(q, "M2 goes 13 mm under", "13 mm under a beast of 2 m"); else hasnt(q, "\"under\"", "5 mm are no fault in a thing of 2 m");
    }
    high = 0.;
    sunk = 0.;
    // So many ways it was that the oldest go; and what was before is there all the same.
    for (size_t i = 0; i < 14; i++) { balls(&m, "a.glb", THREE, 1 + i % 3, .2f + .001f * (float)i); q = ASK("{\"path\":\"a.glb\",\"show\":\"color\",\"before\":true}"); hasnt(q, "none yet", "there were many before"); }
    mem_close(&m);
}
static void hides(OnlookKept *k) {
    Mem m;
    mem_open(&m);
    const char *q;
    // What stands before the place is named, with a side it is seen from; seen from there nothing is said. And a file that was not written since the last look is told of by its age.
    balls(&m, "a.glb", THREE, 3, .2f);
    has(ASK("{\"path\":\"a.glb\",\"near\":[0.35,0,0.1,90,0,0.1],\"show\":\"color\"}"), "near: [0.35, 0, 0.1] is not seen from there: b2 is before it, 0.048 m off; near=[0.35, 0, 0.1, 22.5, 10, 0.1]", "a ball before the place");
    hasnt(ASK("{\"path\":\"a.glb\",\"near\":[0.35,0,0.1,22.5,10,0.1],\"show\":\"color\"}"), "not seen from", "the side it named is a free one");
    q = ASK("{\"path\":\"a.glb\",\"near\":[0.25,-0.1,0.1,0,0,0.1],\"show\":\"color\"}");
    hasnt(q, "not seen from", "nothing is before it"); hasnt(q, "the same as at", "written a moment ago");
    if (system(ask_say(&m, "touch -d '-20 minutes' %s/a.glb", top))) FAIL("the file is not made old");
    has(ASK("{\"path\":\"a.glb\",\"show\":\"color\"}"), "\"file\":\"the same as at the last look, written 20 minutes ago\"", "an old file");
    balls(&m, "a.glb", THREE, 2, .2f);
    hasnt(ASK("{\"path\":\"a.glb\",\"show\":\"color\"}"), "\"file\"", "another file");
    mem_close(&m);
}
/// Two of the four, for each takes three pictures with their light.
static void glows(OnlookKept *k, size_t from) {
    Mem m;
    mem_open(&m);
    const char *q;
    // An orange glow is salmon at 4: said once, in a lit look; at 1.5 it is orange, and a white one is white at any.
    #define GLOW(c, power) ",\"emissiveFactor\":" c ",\"extensions\":{\"KHR_materials_emissive_strength\":{\"emissiveStrength\":" power "}}"
    static const struct { const char *is; bool tells; } LIT[] = {{GLOW("[1,0.1946,0.0103]", "4"), true}, {GLOW("[1,0.1946,0.0103]", "1.5"), false}, {GLOW("[1,0.8,0.6]", "12"), false}, {GLOW("[0.03,0.35,1]", "6"), true}};
    for (size_t i = from; i < from + 2 && i < sizeof LIT / sizeof *LIT; i++) {
        aglow = LIT[i].is;
        balls(&m, "a.glb", THREE, 1, .2f);
        q = ASK("{\"path\":\"a.glb\",\"show\":\"lit\"}");
        if (LIT[i].tells) { has(q, "M0 at power", "a glow of another colour"); hasnt(ASK("{\"path\":\"a.glb\",\"show\":\"lit\"}"), "\"glow\"", "said once"); } else hasnt(q, "\"glow\"", "a glow of its own colour");
        if (!i) has(q, "shows as #fdb097, not #ff7a1a: power=1.5 keeps it", "with its numbers");
    }
    aglow = "";
    onlook_let(k);
    has(ASK("{\"path\":\"a.glb\",\"show\":\"color\"}"), "\"path\":", "what was let go is read again");
    mem_close(&m);
}
static void glows_0(OnlookKept *k) { glows(k, 0); }
static void glows_2(OnlookKept *k) { glows(k, 2); }
static void drawn_(const char *rel, size_t to[2]) {
    char t[120];
    uint8_t b[24];
    snprintf(t, sizeof t, "%s/.relay-art/look/%s", top, rel);
    FILE *f = fopen(t, "rb");
    if (!f || fread(b, 1, sizeof b, f) != sizeof b || memcmp(b, "\x89PNG", 4)) FAIL("%s is no picture", t);
    fclose(f);
    for (int k = 0; k < 2; k++) to[k] = (size_t)b[16 + 4 * k] << 24 | (size_t)b[17 + 4 * k] << 16 | (size_t)b[18 + 4 * k] << 8 | b[19 + 4 * k];
}
/// All of it and its nearest places: by itself once for each new file, by name whenever asked, never a verdict.
static void two_sheets(OnlookKept *k) {
    static const char *const BAD[] = {"[4]", "[0.5,4]", "[-1,0.5]", "\"4,\"", "\"x\"", "7", "[4,0.5,1]"};
    Mem m;
    mem_open(&m);
    balls(&m, "w.glb", THREE, 3, .2f);
    const char *q = ASK("{\"path\":\"w.glb\",\"sheets\":[3,0.1]}");
    has(q, "w_glb-whole.png", "all of it"); has(q, "w_glb-near.png", "the nearest"); hasnt(q, "\"path\"", "those two alone"); has(q, "\"A [", "its places have letters");
    has(q, "form, proportion", "it says what nothing has judged");
    size_t was[2], is[2];
    drawn_("w_glb-whole.png", was); drawn_("w_glb-near.png", is);
    if (was[0] > 1600 || was[1] < 100 || is[0] < 1400 || is[1] < 380) FAIL("the sheets are %zu x %zu and %zu x %zu", was[0], was[1], is[0], is[1]);
    // Nothing is new: not again by itself.
    hasnt(ASK("{\"path\":\"w.glb\"}"), "whole.png", "the same file's second look"); hasnt(ASK("{\"path\":\"w.glb\",\"sheets\":\"new\"}"), "whole.png", "nor for a check");
    // Another version, as large: by itself, and how it was under it.
    balls(&m, "w.glb", (const float[3][3]){{.6f, .6f, .1f}, {.6f, .05f, .05f}, {.05f, .1f, .6f}}, 3, .2f);
    has(ASK("{\"path\":\"w.glb\",\"sheets\":\"new\"}"), "whole.png", "a new version, as check asks");
    drawn_("w_glb-whole.png", is);
    if (is[1] < was[1] * 3 / 2) FAIL("how it was is not under it: %zu rows, %zu before", is[1], was[1]);
    balls(&m, "w.glb", THREE, 2, .2f);
    has(ASK("{\"path\":\"w.glb\"}"), "whole.png", "a plain look at a new version gives both");
    balls(&m, "w.glb", THREE, 1, .2f);
    hasnt(ASK("{\"path\":\"w.glb\",\"sheets\":false}"), "whole.png", "not wanted"); hasnt(ASK("{\"path\":\"w.glb\",\"near\":\"b0\"}"), "whole.png", "asked for a place alone");
    has(ASK("{\"path\":\"w.glb\",\"sheets\":\"4,.5\"}"), "whole.png", "as a command line says it");
    for (size_t i = 0; i < sizeof BAD / sizeof *BAD; i++) has(ASK(ask_say(&m, "{\"path\":\"w.glb\",\"sheets\":%s}", SPOT(BAD, i))), "sheets is true,", SPOT(BAD, i));
    mem_close(&m);
}
/// What somebody gets who has not made it; and who is told of them, once, where a check found no error.
static void strangers(OnlookKept *k) {
    static const char *const BAD[] = {"true", "\"\"", "\"ball\"", "7"};
    Mem m;
    mem_open(&m);
    balls(&m, "w.glb", THREE, 3, .2f);
    hasnt(ASK("{\"path\":\"w.glb\",\"sheets\":\"new\",\"clean\":true}"), "stranger", "it has no paint");
    for (size_t i = 0; i < sizeof BAD / sizeof *BAD; i++) has(ASK(ask_say(&m, "{\"path\":\"w.glb\",\"words\":%s}", SPOT(BAD, i))), "words is what it is", SPOT(BAD, i));
    const char *q = ASK("{\"path\":\"w.glb\",\"words\":\"three balls, to be thrown by a child\"}");
    has(q, "w_glb-stranger", "its folder"); has(q, "fresh agent", "who gets it");
    static const char *const OF[] = {"sides", "turned", "near-1", "near-2"};
    size_t is[2];
    for (size_t i = 0; i < 4; i++) { drawn_(ask_say(&m, "w_glb-stranger/%s.png", SPOT(OF, i)), is); if (is[0] > 1600 || is[1] > 1600 || is[0] < 300) FAIL("%s is %zu x %zu", SPOT(OF, i), is[0], is[1]); }
    mem_close(&m);
}
static int asks(int part) {
    static void (*const PARTS[])(OnlookKept *) = {first_looks, how_large, hides, glows_0, glows_2, two_sheets, strangers};
    if (part < 0 || part > 6) return 2;
    Mem m;
    begin();
    mem_open(&m);
    OnlookKept *k = onlook_kept(&m);
    SPOT(PARTS, part)(k);
    onlook_let(k);
    mem_close(&m);
    end();
    printf("all that can be asked is answered\n");
    return 0;
}
static int refused(void) {
    static const char *const ASKS[][2] = {
        {"{}", "needs path"}, {"{\"path\":\"none.glb\"}", "none.glb"}, {"{\"path\":\"a.glb\",\"show\":\"wire\"}", "lit, clay"}, {"{\"path\":\"a.glb\",\"show\":[]}", "lit, clay"}, {"{\"path\":\"a.glb\",\"show\":3}", "lit, clay"},
        {"{\"path\":\"a.glb\",\"light\":\"dusk\"}", "neutral, day or night"}, {"{\"path\":\"a.glb\",\"from\":\"up\"}", "3/4"}, {"{\"path\":\"a.glb\",\"near\":\"nose\"}", "there are b0"}, {"{\"path\":\"a.glb\",\"near\":[1]}", "[x, y, z"},
        {"{\"path\":\"a.glb\",\"near\":[5,5]}", "no last sheet"}, {"{\"path\":\"a.glb\",\"across\":-1}", "metres"}, {"{\"path\":\"a.glb\",\"clean\":1}", "true or false"}, {"{\"path\":\"a.glb\",\"before\":[]}", "before is true"},
        {"{\"path\":\"a.glb\",\"size\":[1,2]}", "[wide, deep, high] in metres"}, {"{\"path\":\"a.glb\",\"piece\":[0,0,1,1]}", "say photo="}, {"{\"path\":\"a.glb\",\"photo\":\"none.png\"}", "none.png"}, {"{\"path\":\"a.glb\",\"photo\":\"p.png\",\"points\":[[1,2,3,4]]}", "four or more"},
        {"{\"path\":\"a.glb\",\"photo\":\"p.png\",\"points\":[[1,2,3,4,5],[1,2,3,4,5],[1,2,3,4,5],[999,2,3,4,5]]}", "point 4 is not on the photo"}, {"{\"path\":\"a.glb\",\"photo\":\"p.png\",\"piece\":[0.5,0,0.2,1]}", "[left, top"}, {"{\"path\":\"bad.glb\"}", "bad.glb"}};
    Mem m;
    const char *why;
    begin();
    mem_open(&m);
    OnlookKept *k = onlook_kept(&m);
    balls(&m, "a.glb", THREE, 2, .2f);
    SeePaper p = see_paper(&m, 60, 40);
    const Bytes png = see_png(&m, &p);
    if (!folder_write(&m, top, "p.png", png.p, png.n, &why) || !folder_write(&m, top, "bad.glb", "glTF", 4, &why)) FAIL("%s", why);
    for (size_t i = 0; i < sizeof ASKS / sizeof *ASKS; i++) { const char *q = asked(&m, k, ASKS[i][0], 2); has(q, "\"ok\":false", ASKS[i][0]); has(q, ASKS[i][1], ASKS[i][0]); }
    onlook_let(k);
    mem_close(&m);
    end();
    printf("%zu things that cannot be asked are said to be so\n", sizeof ASKS / sizeof *ASKS);
    return 0;
}
/// How large the sheet is that an answer names.
static void large(Mem *m, const char *answer, size_t to[2]) {
    const char *at = strstr(answer, "\"path\":\""), *end = at ? strchr(at + 8, '"') : NULL;
    to[0] = to[1] = 0;
    if (!end) return;
    FILE *f = fopen(ask_say(m, "%s/%.*s", top, (int)(end - at - 8), at + 8), "rb");
    unsigned char b[24];
    if (!f) return;
    if (fread(b, 1, sizeof b, f) == sizeof b) for (int i = 0; i < 2; i++) to[i] = (size_t)b[16 + 4 * i] << 24 | (size_t)b[17 + 4 * i] << 16 | (size_t)b[18 + 4 * i] << 8 | b[19 + 4 * i];
    fclose(f);
}
/// A photograph is taken here by a camera that is known, and found again.
static int photo(void) {
    enum { WIDE = 600, HIGH = 400, POINTS = 8 };
    Mem m;
    const char *why;
    begin();
    mem_open(&m);
    OnlookKept *k = onlook_kept(&m);
    balls(&m, "a.glb", THREE, 3, .2f);
    SeePaper p = see_paper(&m, WIDE, HIGH);
    const Bytes png = see_png(&m, &p);
    if (!folder_write(&m, top, "p.png", png.p, png.n, &why)) FAIL("%s", why);
    const OnlookEye e = {.from = {{.7f, -1.1f, .5f}}, .to = {{.25f, 0.f, .1f}}, .lens = 50.f, .size = {WIDE, HIGH}, .part = {0.f, 0.f, 1.f, 1.f}};
    const SeeCam c = onlook_cam(&e);
    static const float AT[POINTS][3] = {{-.1f, 0.f, .1f}, {0.f, 0.f, .2f}, {0.f, -.1f, .1f}, {.25f, 0.f, .2f}, {.25f, -.1f, .1f}, {.5f, 0.f, .2f}, {.6f, 0.f, .1f}, {.5f, 0.f, 0.f}};
    const char *t = "";
    for (int i = 0; i < POINTS; i++) { const V2 q = see_at(&c, v3(AT[i][0], AT[i][1], AT[i][2])); t = ask_say(&m, "%s%s[%.2f,%.2f,%g,%g,%g]", t, i ? "," : "", (double)(q.c[0] * (float)WIDE), (double)(q.c[1] * (float)HIGH), (double)AT[i][0], (double)AT[i][1], (double)AT[i][2]); }
    // No camera of it is known yet: it lies there once, and the near ones are as large as without it: one, two or three of them in a row.
    static const char *const NEARS[] = {"\"b1\"", "[\"b0\",\"b1\"]", "[\"b0\",\"b1\",\"b2\"]", "[\"b0\",\"b1\",\"b2\",\"b0\",\"b1\"]"};
    static const size_t IS[][2] = {{1403, 709}, {1403, 1421}, {1386, 941}, {1560, 941}};
    for (int i = 0; i < 4; i++) {
        size_t is[2];
        large(&m, asked(&m, k, ask_say(&m, "{\"path\":\"a.glb\",\"photo\":\"p.png\",\"show\":\"color\",\"near\":%s}", NEARS[i]), 2), is);
        if (is[0] != IS[i][0] || is[1] != IS[i][1]) FAIL("beside %d near ones a photograph makes the sheet %zu by %zu", i, is[0], is[1]);
    }
    const char *q = asked(&m, k, ask_say(&m, "{\"path\":\"a.glb\",\"photo\":\"p.png\",\"show\":\"color\",\"points\":[%s]}", t), 2), *off = strstr(q, "the points are ");
    if (!off || !(strtod(off + 15, NULL) < 2.) || strstr(q, "misread")) FAIL("its camera is not found: %s", q);
    // Kept: the next look has it without the points.
    q = asked(&m, k, "{\"path\":\"a.glb\",\"photo\":\"p.png\",\"show\":\"color\",\"near\":\"b1\"}", 2);
    has(q, "\"path\":", "close, the same piece beside");
    q = asked(&m, k, ask_say(&m, "{\"path\":\"a.glb\",\"photo\":\"p.png\",\"show\":\"color\",\"points\":[%s,[20,380,0.25,0,0.2]]}", t), 2);
    has(q, "point 9 by", "one that was misread is named");
    // By clicks: the photo's pixel and that of a sheet, which here is of the same place.
    has(asked(&m, k, "{\"path\":\"a.glb\",\"from\":\"front\",\"show\":\"color\"}", 2), "\"path\":", "a sheet to click in");
    has(asked(&m, k, "{\"path\":\"a.glb\",\"photo\":\"p.png\",\"show\":\"color\",\"points\":[[1,1,1,1],[1,1,1,1],[1,1,1,1],[1,1,1,1]]}", 2), "point 1: pixel [1, 1]", "a click beside every picture");
    onlook_let(k);
    mem_close(&m);
    end();
    printf("a photograph's camera is found from places on it\n");
    return 0;
}
static int greys(void) {
    Mem m;
    begin();
    mem_open(&m);
    OnlookKept *k = onlook_kept(&m);
    balls(&m, "a.glb", &GREY, 1, .2f);
    Onlook o = {.m = &m, .with = &(OnlookWith){.root = top, .threads = 2}, .k = k, .star = star_open(&m, NULL), .since = shoot_now()};
    OnlookModel *a = onlook_model(&o, top, "a.glb");
    if (!a) FAIL("%s", o.why);
    const OnlookStand s = onlook_whole(&o, a, (const float[2]){38.f, 16.f}, "3/4", 200);
    for (int l = 0; l < ONLOOK_LIGHTS; l++) {
        SeePhoto is;
        OnlookDrawn how;
        const size_t size[2] = {100, 100};
        if (!onlook_draw(&o, a, &s.eye, size, (OnlookHow){.show = ONLOOK_LIT, .light = (OnlookLight)l}, &is, &how)) FAIL("%s", o.why);
        // The middle third of it, from dark to light.
        size_t many[256] = {0}, all = 0;
        for (size_t y = 25; y < 75; y++) for (size_t x = 33; x < 67; x++) { const Rgba c = is.px.p[y * is.w + x]; many[(c.c[0] * 299 + c.c[1] * 587 + c.c[2] * 114) / 1000]++; all++; }
        const size_t share_[2] = {all / 2, all * 98 / 100};
        for (int q = 0; q < 2; q++) {
            size_t sum = 0;
            int v = 0;
            while (v < 255 && (sum += many[v]) < share_[q]) v++;
            if (abs(v - onlook_greys[l][q]) > 9) FAIL("in the %s light a grey comes out %d and not %d", onlook_lights[l], v, onlook_greys[l][q]);
        }
    }
    onlook_let(k);
    mem_close(&m);
    end();
    printf("a grey comes out as it is said to\n");
    return 0;
}
typedef struct { OnlookKept *k; const char *path; } Racer;
static void *racer(void *of) {
    const Racer *r = of;
    Mem m;
    mem_open(&m);
    for (int i = 0; i < 2; i++) has(asked(&m, r->k, ask_say(&m, "{\"path\":\"%s\",\"show\":[\"clay\",\"color\"]}", r->path), 2), "\"path\":", "two at once");
    mem_close(&m);
    return NULL;
}
static int race(void) {
    static const char *const FILES[3] = {"a.glb", "b.glb", "c.glb"};
    Mem m;
    pthread_t t[3];
    Racer r[3];
    begin();
    mem_open(&m);
    OnlookKept *k = onlook_kept(&m);
    for (size_t i = 0; i < 3; i++) balls(&m, FILES[i], THREE, i + 1, .2f);
    for (int i = 0; i < 3; i++) { r[i] = (Racer){k, FILES[i]}; if (pthread_create(&t[i], NULL, racer, &r[i])) FAIL("no thread to be had"); }
    for (int i = 0; i < 3; i++) pthread_join(t[i], NULL);
    onlook_let(k);
    mem_close(&m);
    end();
    printf("three ask at once\n");
    return 0;
}
int main(int n, char **v) {
    static const struct { const char *is; int (*run)(void); } RUNS[] = {{"wrong", refused}, {"photo", photo}, {"greys", greys}, {"race", race}};
    // The driver of a graphics card is not ours to look for faults in.
    setenv("RELAY_ART_GPU", "0", 1);
    if (n > 2 && !strcmp(v[1], "asks")) return asks(atoi(v[2]));
    for (size_t i = 0; i < sizeof RUNS / sizeof *RUNS && n > 1; i++) if (!strcmp(v[1], RUNS[i].is)) return RUNS[i].run();
    printf("see the head of test.c\n");
    return 2;
}
