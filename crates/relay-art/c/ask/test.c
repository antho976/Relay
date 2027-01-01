// Asks for pictures by themselves, with no Rust round them, for the tools that find memory errors and threads that clash (check.sh).
//   test words <n>    n asks of a picture, spoilt at random in their words, numbers and brackets: read, or refused with a reason
//   test files <n>    n .glb files spoilt at random: read, or refused with a reason
//   test jpegs <n>    n JPEG files, most of them spoilt: read, or refused with a reason
//   test calls <n>    n whole asks of a small recipe, some spoilt, with one thread and with three: the same files, the same words
//   test read <n>    .glb files made by hand, some with n nodes, and pictures of recipes whose models and tiles are put for others
//   test card <n> [from to]  the asks above that are a picture, each n times by a graphics card that is not there (gpu/fake.h): drawn, going wrong at
//                     one of its calls and then drawn by the processor as if there were none, stopped in the middle, kept, and two at once
//   test soft 1      a cushion by itself, asked for quickly (render draft=True) before anything of its recipe was made
//   test laid <n>    a model asked for quickly n times before and after it was made whole: painted small, and then over the pictures it has
//   test newer 1      a picture that is asked for again is the kept one, unless the program was built anew since
//   test looks <n>    what was once wrong to look at: gold brown in an icon's light, a fire's smoke pink
//   test cut <n>      n heaps of boxes, rings and sheets, turned and mirrored, taken off above a height: nothing is higher than that, and what is
//                     closed there is as large as what was cut through
//   test beside <n>  n painted things in one picture, each with files of its own, two and two of them the same to the byte
// The real card is asked for nothing here.
// run: meant 1
// run: words 6000
// run: files 1500
// run: jpegs 6000
// run: calls 15
// run: card 6 0 4
// run: card 6 4 9
// run: read 3000
// run: laid 2
// run: soft 1
// run: newer 1
// run: looks 1
// run: cut 400
// run: beside 6
// threads: calls 8
// threads: card 1
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include "ask/call.h"
#include "ask/thing.h"
#include "gpu/fake.h"
#include "view/folder.h"

#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
Json ask_meant(Star *s, const Json *v);      // of ask/in.h, whose names do not go with gpu/fake.h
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
    "{\"path\":\"a.star\",\"of\":\"SM_Cup\",\"size\":20,\"samples\":1,\"camera\":{\"on\":\"Tin\",\"near\":0.1},\"floor\":\"T_Slab\",\"bits\":16,\"out\":\"cup.png\"}",
    "{\"path\":\"a.star\",\"of\":\"SM_Block\",\"effects\":[\"Fire\",{\"kind\":\"dust\",\"at\":[0,0,0.4],\"size\":0.2}],\"size\":20,\"samples\":1,\"glow\":true}",
    "{\"path\":\"a.star\",\"of\":\"SM_Block\",\"size\":16,\"samples\":1,\"camera\":[{\"name\":\"a\",\"turn\":10},{\"name\":\"b\",\"from\":[1,1,1],\"to\":[0,0,0]}],\"background\":\"#203040\"}",
    "{\"path\":\"a.star\",\"of\":\"SM_Block\",\"size\":16,\"samples\":1,\"light\":{\"preset\":\"night\",\"power\":2},\"lights\":[{\"ball\":[1,1,1],\"power\":20,\"color\":\"#ffeeaa\"}],\"mood\":\"crypt\",\"fog\":0.1}",
    "{\"path\":\"a.star\",\"of\":\"SM_Block\",\"sheet\":{\"turns\":[0,90],\"cols\":2},\"size\":16,\"samples\":1}",
    "{\"path\":\"a.star\",\"of\":\"SM_Cup\",\"size\":16,\"sizes\":[8,32],\"samples\":1}",
    "{\"path\":\"a.star\",\"of\":[{\"of\":\"SM_Block\",\"without\":[]}],\"cut\":{\"at\":0.2,\"color\":\"#101010\"},\"size\":16,\"samples\":1}",
    // Nothing is named so, and that is found only when all is made: the reason once lay in memory that was gone.
    "{\"path\":\"a.star\",\"of\":\"SM_Cup\",\"size\":16,\"samples\":1,\"camera\":{\"on\":\"\"}}",
    "{\"recipe\":\"a.star\",\"asset\":\"SM_Block\",\"size\":64,\"overlay\":\"parts\"}",
    "{\"recipe\":\"a.star\",\"asset\":\"T_Slab\",\"size\":64}",
    "{\"kind\":\"torch\",\"size\":128,\"frames\":2}",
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

// Three small JPEG files of ImageMagick: 40x24 in one go at half size, 30x20 progressive with marks to begin again at, 20x20 of four inks.
static const char *const JPEGS[] = {
    "\xff\xd8\xff\xe0\x00\x10\x4a\x46\x49\x46\x00\x01\x01\x00\x00\x01\x00\x01\x00\x00\xff\xdb\x00\x43\x00\x0d\x09\x0a\x0b\x0a\x08\x0d\x0b\x0a\x0b\x0e\x0e\x0d\x0f\x13\x20\x15\x13\x12\x12\x13\x27\x1c\x1e\x17\x20\x2e\x29\x31\x30\x2e\x29\x2d\x2c\x33\x3a\x4a\x3e\x33\x36\x46\x37\x2c\x2d\x40\x57\x41\x46\x4c\x4e\x52\x53\x52\x32\x3e\x5a\x61\x5a\x50\x60\x4a\x51\x52\x4f\xff\xdb\x00\x43\x01\x0e\x0e\x0e\x13\x11\x13\x26\x15\x15\x26\x4f\x35\x2d\x35\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\x4f\xff\xc0\x00\x11\x08\x00\x18\x00\x28\x03\x01\x22\x00\x02\x11\x01\x03\x11\x01\xff\xc4\x00\x19\x00\x01\x00\x03\x01\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x02\x04\x05\x01\x03\xff\xc4\x00\x21\x10\x00\x02\x02\x01\x04\x02\x03\x00\x00\x00\x00\x00\x00\x00\x00\x00\x01\x02\x00\x11\x03\x04\x12\x21\x41\x51\x61\x22\x31\xa1\xff\xc4\x00\x18\x01\x00\x03\x01\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x03\x06\x02\x04\xff\xc4\x00\x1f\x11\x00\x01\x03\x04\x03\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x01\x00\x02\x11\x04\x05\x21\x31\x03\x13\x41\x51\xff\xda\x00\x0c\x03\x01\x00\x02\x11\x03\x11\x00\x3f\x00\xc7\xc3\x98\xe2\x04\xad\x38\x3f\x93\xb9\x35\xa8\xca\x55\x51\x77\x79\x99\x2b\xad\xd8\x4e\xdb\xa9\x16\xd6\x2e\x46\xe1\x4d\xfb\x9d\x06\xdd\x27\x22\x55\x23\x6e\x4c\x76\x27\x2a\xf2\x6a\x00\xaf\x8c\xbc\x72\xe2\xcb\x8a\x85\xa9\xeb\xc1\x98\x43\x3d\xf1\xb6\x7a\xae\x7b\x20\x59\x8d\x16\xc2\x04\x80\x9a\xca\xf6\xea\x55\xe7\x2a\xa4\x82\x36\xc4\xa2\xf9\x99\x9a\xae\x20\xea\x10\x76\x13\x1b\x70\x2a\x96\xe0\x72\x13\xd1\x91\x6a\x04\x92\x39\xeb\xd4\x44\xb6\xea\x67\xc5\x15\xe4\xa5\xb3\xfd\x55\x89\x24\x66\x26\x8d\x44\x40\x31\xb0\x70\xb3\xda\xf9\x99\x52\x0f\xc9\xb2\x38\x88\x89\x93\x4f\xc6\x76\x13\x9b\x53\xc8\x02\xff\xd9",
    "\xff\xd8\xff\xe0\x00\x10\x4a\x46\x49\x46\x00\x01\x01\x00\x00\x01\x00\x01\x00\x00\xff\xdb\x00\x43\x00\x14\x0e\x0f\x12\x0f\x0d\x14\x12\x10\x12\x17\x15\x14\x18\x1e\x32\x21\x1e\x1c\x1c\x1e\x3d\x2c\x2e\x24\x32\x49\x40\x4c\x4b\x47\x40\x46\x45\x50\x5a\x73\x62\x50\x55\x6d\x56\x45\x46\x64\x88\x65\x6d\x77\x7b\x81\x82\x81\x4e\x60\x8d\x97\x8c\x7d\x96\x73\x7e\x81\x7c\xff\xdb\x00\x43\x01\x15\x17\x17\x1e\x1a\x1e\x3b\x21\x21\x3b\x7c\x53\x46\x53\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\x7c\xff\xc2\x00\x11\x08\x00\x14\x00\x1e\x03\x01\x21\x00\x02\x11\x01\x03\x11\x01\xff\xc4\x00\x19\x00\x00\x02\x03\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x03\x01\x02\x04\x05\xff\xc4\x00\x17\x01\x01\x01\x01\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x01\x03\x02\x00\xff\xdd\x00\x04\x00\x02\xff\xda\x00\x0c\x03\x01\x00\x02\x10\x03\x10\x00\x00\x01\x49\x18\xd9\x86\x3f\xff\xd0\xd8\x62\x6e\xce\xbf\xff\xd1\xec\x1c\x4c\x0f\xff\xc4\x00\x1b\x10\x00\x01\x05\x01\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x01\x02\x10\x11\x12\x03\x13\xff\xda\x00\x08\x01\x01\x00\x01\x05\x02\xa3\x2a\x7f\xff\xd0\xc2\x99\x3f\xff\xd1\xf2\x13\x9d\x1f\xff\xd2\xc0\xe6\x1f\xff\xd3\x8f\xff\xd4\x8f\xff\xc4\x00\x19\x11\x00\x02\x03\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x01\x02\x10\x11\x12\xff\xda\x00\x08\x01\x03\x01\x01\x3f\x01\xe5\x18\x7f\xff\xd0\x62\x89\xff\xd1\xaf\xff\xc4\x00\x17\x11\x00\x03\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x10\x11\x12\xff\xda\x00\x08\x01\x02\x01\x01\x3f\x01\x86\x4f\xff\xd0\x8b\xff\xd1\x5f\xff\xc4\x00\x17\x10\x01\x01\x01\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x10\x00\x21\x31\xff\xda\x00\x08\x01\x01\x00\x06\x3f\x02\x3f\xff\xd0\xb6\xff\xd1\xe1\xff\xd2\x3f\xff\xd3\x3f\xff\xd4\x3f\xff\xc4\x00\x1b\x10\x01\x01\x00\x02\x03\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x01\x00\x11\x31\x10\x21\x71\x81\xff\xda\x00\x08\x01\x01\x00\x01\x3f\x21\xea\x5f\x4b\xff\xd0\x80\x4f\xff\xd1\x43\xb9\x93\xab\xff\xd2\xf1\x30\xea\xff\xd3\xe3\xff\xd4\x93\x37\xff\xda\x00\x0c\x03\x01\x00\x02\x00\x03\x00\x00\x00\x10\xe9\xff\xd0\xe2\xff\xd1\x87\xff\xc4\x00\x19\x11\x00\x03\x01\x01\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x01\x11\x31\x41\x21\xff\xda\x00\x08\x01\x03\x01\x01\x3f\x10\x68\x74\x87\x9a\x7f\xff\xd0\xb4\xe1\xeb\x4f\xff\xd1\xe9\xd3\xff\xc4\x00\x18\x11\x00\x03\x01\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x01\x11\x21\x31\xff\xda\x00\x08\x01\x02\x01\x01\x3f\x10\xd2\x83\x87\x4f\xff\xd0\x55\xa3\x9d\x87\xff\xd1\x11\xff\xc4\x00\x1d\x10\x01\x00\x03\x00\x03\x00\x03\x00\x00\x00\x00\x00\x00\x00\x00\x00\x01\x00\x11\x21\x31\x41\x61\x71\x81\xb1\xff\xda\x00\x08\x01\x01\x00\x01\x3f\x10\x6f\x23\xbf\x91\x57\x13\xe0\x4f\xff\xd0\x01\xeb\x76\x24\xaa\x59\xe4\xff\xd1\xe9\x9f\x46\x0e\x17\x27\xff\xd2\xaa\x61\xfb\x9d\x19\x73\xff\xd3\x70\x89\x7c\xcf\xff\xd4\x38\xa8\x38\x67\xff\xd9",
    "\xff\xd8\xff\xee\x00\x0e\x41\x64\x6f\x62\x65\x00\x64\x00\x00\x00\x00\x02\xff\xdb\x00\x43\x00\x1b\x12\x14\x17\x14\x11\x1b\x17\x16\x17\x1e\x1c\x1b\x20\x28\x42\x2b\x28\x25\x25\x28\x51\x3a\x3d\x30\x42\x60\x55\x65\x64\x5f\x55\x5d\x5b\x6a\x78\x99\x81\x6a\x71\x90\x73\x5b\x5d\x85\xb5\x86\x90\x9e\xa3\xab\xad\xab\x67\x80\xbc\xc9\xba\xa6\xc7\x99\xa8\xab\xa4\xff\xdb\x00\x43\x01\x1c\x1e\x1e\x28\x23\x28\x4e\x2b\x2b\x4e\xa4\x6e\x5d\x6e\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xa4\xff\xc0\x00\x14\x08\x00\x14\x00\x14\x04\x01\x12\x00\x02\x11\x01\x03\x11\x01\x04\x11\x00\xff\xc4\x00\x19\x00\x00\x03\x01\x01\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x03\x04\x05\x01\x02\xff\xc4\x00\x23\x10\x00\x02\x02\x00\x04\x07\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x01\x02\x11\x03\x21\x31\x41\x04\x05\x12\x14\x22\x51\x61\x91\xff\xc4\x00\x17\x01\x01\x01\x01\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x03\x04\x02\x00\xff\xc4\x00\x1d\x11\x00\x03\x00\x02\x02\x03\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x01\x02\x11\x31\x03\x04\x12\x13\x32\xff\xda\x00\x0e\x04\x01\x00\x02\x11\x03\x11\x04\x00\x00\x3f\x00\xc7\xee\x31\x26\xaa\x2e\x98\x8b\xfb\x9f\xc2\xa7\x4f\x19\x29\x5c\x97\xa6\xcb\xe7\xcb\x5e\x1c\x15\xb9\x49\x69\x49\xe8\x39\xe3\xcb\x49\xd3\x92\xdc\x52\x4a\xbc\x9e\x7e\xc2\xf7\xd2\xf9\x6f\x07\x79\x36\x23\xb1\xb7\x93\x92\x57\xb9\x5e\x1f\x12\xdc\x6c\x8f\xa9\xed\x27\xfa\x6d\x76\x28\x49\xe6\xa4\x8a\x17\x06\xd2\xf2\x87\x53\xf6\x81\x45\x55\xdb\xd0\x09\xb2\xc9\x11\xab\xb9\xcc\x3d\x00\x69\xd0\x90\x14\x78\x94\x9a\x93\x40\x16\x8c\x02\x3f\xff\xd9",
};
static int jpegs(int n) {
    static const size_t LONG[] = {463, 746, 423};
    uint32_t s = 13;
    int good = 0;
    uint64_t h = 1;
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        size_t which = (size_t)i % 3, len_ = LONG[which];
        // Of just its length, so that a read past its end is seen.
        Bytes b = {0};
        Picture p;
        const char *why = NULL;
        SIZED(&m, b, len_);
        copy(b.p, JPEGS[which], len_);
        for (int t = i / 3 % 4; t; t--) { size_t at = next(&s) % len_; b.p[at] = (uint8_t)next(&s); }
        if (i % 7 == 6) len_ = next(&s) % len_;
        uint8_t *own = malloc(len_ ? len_ : 1);
        if (!own) SAY("no memory\n");
        copy(own, b.p, len_);
        if (look_picture(&m, own, len_, &p, &why)) { good++; h = hashed(h, p.px, p.wide * p.high * 4); }
        else if (i < 3 || !why || !*why) SAY("%d: %s\n", i, why ? why : "refused without a reason");
        else h = hashed(h, why, strlen(why));
        free(own);
        mem_close(&m);
    }
    // A WebP that moves, and one that ends after its first part, say how large they are and nothing of it is there: 57861 by 65537 here, 15 GB of pixels.
    static const uint8_t FIRST[2][31] = {"RIFF\x16\0\0\0WEBPVP8X\x0a\0\0\0\x2f\xac\x27\xbd\x04\xe2\0\0\0\x01", "RIFF\x16\0\0\0WEBPVP8X\x0a\0\0\0\0\0\0\xec\x04\xe2\0\0\0\x01"};
    static const char *const SAID[] = {"moves", "not whole"};
    Mem m;
    Picture p;
    mem_open(&m);
    mem_most();
    for (int i = 0; i < 2; i++) { const char *why = NULL; if (look_picture(&m, FIRST[i], 30, &p, &why) || !why || !strstr(why, SAID[i])) SAY("half a WebP: %s\n", why ? why : "read"); }
    if (mem_most() > 64 << 20) SAY("30 bytes are refused with too much memory\n");
    mem_close(&m);
    printf("%d of %d read, %016llx\n", good, n, (unsigned long long)h);
    return 0;
}
typedef struct { MakeTool *t; AskMaker maker; } Maker;
/// A file of 1.5 KB with forty surfaces of sixteen million points each, none of which it holds: it is refused before there is room made for them.
static void hollow(void) {
    Mem m; mem_open(&m); Bytes b = {0}; DrawModel a; Look look; Notes notes = {0}; const char *why = NULL, *all = "";
    for (int i = 0; i < 40; i++) all = ask_say(&m, "%s%s{\"attributes\":{\"POSITION\":0}}", all, i ? "," : "");
    const char *t = ask_say(&m, "{\"nodes\":[{\"mesh\":0}],\"accessors\":[{\"componentType\":5126,\"count\":16000000,\"type\":\"VEC3\"}],\"meshes\":[{\"primitives\":[%s]}]}", all);
    const uint32_t n = (uint32_t)strlen(t);
    bytes_put(&m, &b, "glTF", 4); bytes_u32(&m, &b, 2); bytes_u32(&m, &b, n + 20); bytes_u32(&m, &b, n); bytes_put(&m, &b, "JSON", 4); bytes_put(&m, &b, t, n);
    if (viewed_read(&m, b.p, b.n, "x", &a, &look, &notes, &why) || !why || !strstr(why, "more numbers than a file of its length")) SAY("a file of points it does not hold: %s\n", why ? why : "read");
    mem_close(&m);
}
static Maker maker(unsigned threads) { MakeTool *t = make_open(&(MakeSet){.threads = threads}); return (Maker){t, ask_maker(t)}; }
static int files(int n) {
    hollow();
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
    for (size_t i = 0; i < 2; i++) if (!k.maker.asset(k.maker.of, &m, NULL, r, &r->assets.p[i], i ? "SM_Cup" : "SM_Block", 0, &glb[i], NULL, &w)) SAY("%s\n", w.message);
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
        if (viewed_read(&o, b.p, b.n, "x", &a, &look, &notes, &why)) {
            // On more threads the same comes of it.
            DrawModel also;
            Look its;
            const char *no = NULL;
            if (!viewed_read_by(&o, b.p, b.n, "x", 3, &also, &its, &notes, &no) || also.mesh.at.n != a.mesh.at.n || also.mesh.corners.n != a.mesh.corners.n || (a.mesh.at.n && memcmp(also.mesh.at.p, a.mesh.at.p, a.mesh.at.n * 12))
                || (a.mesh.corners.n && memcmp(also.mesh.corners.p, a.mesh.corners.p, a.mesh.corners.n * 4)) || also.mesh.layers.n != a.mesh.layers.n) SAY("three threads read another thing than one\n");
            for (size_t l = 0; l < a.mesh.layers.n; l++) {
                const Data *x = &a.mesh.layers.p[l].data, *y = &also.mesh.layers.p[l].data;
                if (x->kind != y->kind || data_len(x) != data_len(y) || (x->kind == OF_V3 && x->v3.n && memcmp(x->v3.p, y->v3.p, x->v3.n * 12)) || (x->kind == OF_V2 && x->v2.n && memcmp(x->v2.p, y->v2.p, x->v2.n * 8))
                    || (x->kind == OF_U32 && x->u32.n && memcmp(x->u32.p, y->u32.p, x->u32.n * 4)) || (x->kind == OF_RGBA8 && x->rgba.n && memcmp(x->rgba.p, y->rgba.p, x->rgba.n * 4))) SAY("three threads read other %s than one\n", a.mesh.layers.p[l].name);
            }
            good++; h = hashed(h, a.mesh.at.p, a.mesh.at.n * 12); }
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
/// `SM_Cup` as its file is. `quick`: how large it is painted at most, 0 for whole.
static Bytes cup(Maker *k, Mem *m, const char *root, const char *text, uint32_t quick) {
    const RRecipe *r;
    AskWrong w;
    Bytes b;
    if (!k->maker.recipe(k->maker.of, m, "a.star", text, strlen(text), &r, &w)) SAY("%s\n", w.message);
    // As one is whose size was left to the tool: what is said of small ones is never written down.
    RAssetRecipe a = r->assets.p[0];
    RTexture t = *a.texture;
    t.auto_ = true;
    a.texture = &t;
    if (!k->maker.asset(k->maker.of, m, root, r, &a, "SM_Cup", quick, &b, NULL, &w)) SAY("%s\n", w.message);
    return b;
}
static bool same_bytes(const Bytes *a, const Bytes *b) { return a->n == b->n && !memcmp(a->p, b->p, a->n); }
/// What fell is laid by who makes all of a recipe; one asset by itself, as a draft picture wants it, was refused it.
static int soft(void) {
    static const char TEXT[] = "a = Asset(\"SM_Cup\")\na.add(cloth.cushion(.3, .3, .1, step=.05), \"Felt\")\na.texture({\"Felt\": tex.like(\"felt\")}, size = 64)\na.done()\n";
    Mem m;
    mem_open(&m);
    // Who adopts a file has no shelf, and asks for its fine tiles all the same: it read an empty one.
    if (look_grain(&(LookKit){0}, "x", 1, 1.f, 1.f, &(GrainAt){0})) SAY("fine tiles from no shelf\n");
    Maker k = maker(2);
    const Bytes b = cup(&k, &m, NULL, TEXT, 64);
    if (!b.n) SAY("no file\n");
    printf("a cushion by itself: %zu bytes\n", b.n);
    make_close(k.t);
    mem_close(&m);
    return 0;
}
static int laid(int n) {
#define CUP(high, stuff) "p = Asset(\"SM_Cup\")\np.add(solid.box((.1, .1, " high ")), \"Tin\")\np.texture({\"Tin\": tex.like(\"" stuff "\")}, size = 64)\np.done()\n"
    static const char *const TEXT[] = {CUP(".12", "steel"), CUP(".12", "oak"), CUP(".2", "steel")};
#undef CUP
    Maker bare = maker(2);
    for (int i = 0; i < n; i++) {
        char at[] = "/tmp/art-laid-XXXXXX";
        if (!mkdtemp(at)) SAY("no folder\n");
        Mem m;
        mem_open(&m);
        MakeTool *t = make_open(&(MakeSet){.threads = 2, .shelf = at});
        Maker k = {t, ask_maker(t)};
        const Bytes small = cup(&bare, &m, at, TEXT[0], 32), whole = cup(&bare, &m, at, TEXT[0], 0);
        Bytes b = cup(&k, &m, at, TEXT[0], 32);
        if (!same_bytes(&b, &small) || same_bytes(&b, &whole)) SAY("one never made is not painted small\n");
        b = cup(&k, &m, at, TEXT[0], 0);
        if (!same_bytes(&b, &whole)) SAY("a whole one is another with a shelf\n");
        b = cup(&k, &m, at, TEXT[0], 32);
        if (!same_bytes(&b, &whole)) SAY("one made whole is not painted over as it lies\n");
        const Bytes other = cup(&bare, &m, at, TEXT[1], 0), longer = cup(&bare, &m, at, TEXT[2], 32);
        b = cup(&k, &m, at, TEXT[1], 32);
        if (!same_bytes(&b, &other)) SAY("in another stuff it is laid out again\n");
        b = cup(&k, &m, at, TEXT[2], 32);
        if (!same_bytes(&b, &longer)) SAY("another shape is taken for one that lies there\n");
        // One that is read from a file beside the recipe.
        static const char READ[] = "p = Asset(\"SM_Cup\")\np.add(solid.file(\"in.glb\"), \"Tin\")\np.texture({\"Tin\": tex.like(\"steel\")}, size = 64)\np.done()\n";
        const char *why;
        if (!folder_write(&m, at, "in.glb", whole.p, whole.n, &why)) SAY("%s\n", why);
        const Bytes little = cup(&k, &m, at, READ, 32), full = cup(&k, &m, at, READ, 0);
        b = cup(&k, &m, at, READ, 32);
        if (same_bytes(&little, &full) || !same_bytes(&b, &full)) SAY("one read from a file is not painted as another is\n");
        make_close(t);
        folder(at, true);
        mem_close(&m);
    }
    make_close(bare.t);
    printf("%d times painted small, then as it lay\n", n);
    return 0;
}
static uint64_t asked_(const char *root, unsigned threads, const Bytes *ask, size_t which, bool *good) {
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
        uint64_t x = asked_(dir[0], 1, &b, which, &one), y = asked_(dir[1], 3, &b, which, &two);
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

// ---- files that are read, and pictures of what they had in them
static void filed(const char *dir, const char *name, const void *p, size_t n) {
    char at[64];
    if (snprintf(at, sizeof at, "%s/%s", dir, name) >= (int)sizeof at) SAY("no room for a name\n");
    FILE *f = fopen(at, "wb");
    if (!f || fwrite(p, 1, n, f) != n || fclose(f)) SAY("no file to be had\n");
}
/// One triangle `size` large, of material `mat` of one, on whichever `nodes` have mesh 0.
static void model(const char *dir, const char *name, const char *nodes, const char *top, float size, int mat) {
    Mem m;
    mem_open(&m);
    const float at[9] = {0, 0, 0, size, 0, 0, 0, size, 0};
    const char *j = ask_say(&m, "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[%s]}],\"nodes\":[%s],\"materials\":[{\"name\":\"One\"}],"
        "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"material\":%d}]}],\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"}],"
        "\"bufferViews\":[{\"buffer\":0,\"byteLength\":36}],\"buffers\":[{\"byteLength\":36}]}", top, nodes, mat);
    while (strlen(j) % 4) j = ask_say(&m, "%s ", j);
    const uint32_t n = (uint32_t)strlen(j), head[5] = {0x46546c67, 2, 28 + n + 36, n, 0x4e4f534a}, bin[2] = {36, 0x004e4942};
    Bytes b = {0};
    bytes_put(&m, &b, head, sizeof head);
    bytes_put(&m, &b, j, n);
    bytes_put(&m, &b, bin, sizeof bin);
    bytes_put(&m, &b, at, sizeof at);
    filed(dir, name, b.p, b.n);
    mem_close(&m);
}
/// The plain maker knows no folder to read a model from: what is of a file is here the file itself.
static const char *read_from;
static AskMaker plain;
static bool as_filed(void *of, Mem *m, const char *root, const RRecipe *r, const RAssetRecipe *a, const char *name, uint32_t quick, Bytes *glb, Mesh *own, AskWrong *wrong) {
    const char *why;
    if (strcmp(name, "SM_Read")) return plain.asset(of, m, root, r, a, name, quick, glb, own, wrong);
    if (!folder_read(m, read_from, "m.glb", glb, &why)) SAY("%s\n", why);
    return true;
}
/// Whether it was drawn, and what: `why` is what it has to say when it is not. The picture as a number; 0 for none.
static uint64_t pictured(const char *dir, const char *ask, const char *out, const char *why) {
    Mem m;
    mem_open(&m);
    Maker k = maker(2);
    plain = k.maker;
    read_from = dir;
    k.maker.asset = as_filed;
    AskTool t = {.root = dir, .maker = &k.maker, .threads = 2};
    Json j;
    JsonWrong w;
    uint64_t h = 0;
    if (!json_read(&m, (const uint8_t *)ask, strlen(ask), &j, &w)) SAY("%s: no JSON\n", ask);
    Doc *d = ask_render(&m, &t, &j);
    const Doc *said = stuff_doc_get(stuff_doc_get(d, "error"), "message");
    if (said ? !why || !memmem(said->text, said->n, why, strlen(why)) : why != NULL) SAY("%s: %.*s\n", ask, said ? (int)said->n : 5, said ? said->text : "drawn");
    if (!said) {
        Bytes b;
        const char *no;
        // Under its own name, with a mark of what was asked for behind it.
        const Doc *at = stuff_doc_get(d, "path");
        const char *rel = at ? ask_say(&m, "%.*s", (int)at->n, at->text) : "";
        if (!strstr(rel, ask_say(&m, "renders/%s", out))) SAY("%s: drawn as %s\n", ask, rel);
        if (!folder_read(&m, dir, rel, &b, &no)) SAY("%s: %s\n", ask, no);
        h = hashed(1, b.p, b.n);
    }
    make_close(k.t);
    mem_close(&m);
    return h;
}
static int read_(int n) {
    char dir[] = "/tmp/art-ask-XXXXXX";
    if (!mkdtemp(dir)) SAY("no folder to be had\n");
    model(dir, "good.glb", "{\"mesh\":0}", "0", 1.f, 0);
    model(dir, "other.glb", "{\"mesh\":0}", "0", 1.f, 7);
    model(dir, "ring.glb", "{\"children\":[1,2]},{\"mesh\":0},{\"children\":[1]},{\"children\":[4]},{\"children\":[3]}", "0", 1.f, 0);
    model(dir, "none.glb", "{}", "0", 1.f, 0);
#define OF(F) "{\"path\":\"" F "\",\"size\":16,\"samples\":1}"
    pictured(dir, OF("good.glb"), "good", NULL);
    pictured(dir, OF("other.glb"), "other", NULL);
    pictured(dir, OF("ring.glb"), "ring", "its nodes hang in a ring");
    pictured(dir, OF("none.glb"), "none", "nothing in the picture is seen");
    // As many nodes, all of one name; and as many, each on the one before. Either took half a minute to read. Few of a chain have a mesh:
    // what is looked at in each part that moves takes its time, and is not what is asked here.
    Mem m;
    mem_open(&m);
    Bytes same = {0}, chain = {0}, top = {0};
    for (int i = 0; i < n; i++) {
        const char *a = ask_say(&m, "%s{\"name\":\"A\",\"mesh\":0}", i ? "," : ""), *t = ask_say(&m, "%s%d", i ? "," : "", i);
        const char *b = i < n - 1 ? ask_say(&m, "%s{%s\"children\":[%d]}", i ? "," : "", i % 1000 ? "" : "\"mesh\":0,", i + 1) : ",{\"mesh\":0}";
        bytes_put(&m, &same, a, strlen(a)); bytes_put(&m, &chain, b, strlen(b)); bytes_put(&m, &top, t, strlen(t));
    }
    bytes_put(&m, &same, "", 1); bytes_put(&m, &chain, "", 1); bytes_put(&m, &top, "", 1);
    model(dir, "same.glb", (const char *)same.p, (const char *)top.p, 1.f, 0);
    model(dir, "chain.glb", (const char *)chain.p, "0", 1.f, 0);
    const clock_t from = clock();                                // the work done and not the time gone by: others may be at work beside it
    pictured(dir, OF("same.glb"), "same", NULL);
    pictured(dir, OF("chain.glb"), "chain", NULL);
    const double took = (double)(clock() - from) / CLOCKS_PER_SEC;
    mem_close(&m);
    if (took > 15.) SAY("%.0f s of work for two pictures of %d nodes\n", took, n);
    // A recipe that is as it was, of a model that is not.
    static const char FILED[] = "a = Asset(\"SM_Read\")\na.add(solid.file(\"m.glb\"), \"Clay\")\na.done()\n";
    static const char READ[] = "{\"path\":\"f.star\",\"of\":\"SM_Read\",\"size\":16,\"samples\":1,\"camera\":{\"from\":[2,-2,2],\"to\":[0,0,0]}}";
    filed(dir, "f.star", FILED, sizeof FILED - 1);
    model(dir, "m.glb", "{\"mesh\":0}", "0", 1.f, 0);
    const uint64_t small = pictured(dir, READ, "SM_Read", NULL);
    model(dir, "m.glb", "{\"mesh\":0}", "0", 2.f, 0);
    if (small == pictured(dir, READ, "SM_Read", NULL)) SAY("a model was put for another, and the picture is of the one before\n");
    // Two recipes of one picture, each with a tile of one name.
    static const char TILED[] = "tex.tile(\"T_Slab\", tex.like(\"%s\"), metres = 1, size = 64)\na = Asset(\"SM_Slab\")\na.add(solid.box((.3, .3, .3), at=(0, 0, .15)), \"Slab\")\na.done()\n";
    static const char BOTH[] = "{\"path\":\"one.star\",\"of\":[{\"of\":\"one.star\",\"figure\":\"SM_Slab\"},{\"of\":\"two.star\",\"figure\":\"SM_Slab\",\"at\":[0.4,0,0]}],\"name\":\"both\",\"size\":24,\"samples\":1}";
    uint64_t both[2];
    for (int i = 0; i < 2; i++) {
        char r[256];
        snprintf(r, sizeof r, TILED, "stone");
        filed(dir, "one.star", r, strlen(r));
        snprintf(r, sizeof r, TILED, i ? "gold" : "stone");
        filed(dir, "two.star", r, strlen(r));
        both[i] = pictured(dir, BOTH, "both", NULL);
    }
    if (both[0] == both[1]) SAY("the second recipe's tile is drawn as the first's\n");
    folder(dir, true);
    printf("%d nodes, and models and tiles that were put for others\n", n);
    return 0;
}

// ---- with a card
/// So many times it is asked whether to stop until it is.
typedef struct { pthread_mutex_t lock; long left; } Patience;
static bool ends(void *of) { Patience *p = of; pthread_mutex_lock(&p->lock); bool is = p->left-- <= 0; pthread_mutex_unlock(&p->lock); return is; }
typedef struct { const char *root; const char *ask; bool fresh, by_hand; Patience *stop; char who[300]; bool good, cached; uint64_t h; } Shown;
static void *shown(void *of) {
    Shown *o = of;
    Mem m;
    mem_open(&m);
    Maker k = maker(2);
    AskTool t = {.root = o->root, .maker = &k.maker, .threads = 2};
    if (o->stop) t.stop = (Stop){ends, o->stop};
    const char *ask = ask_say(&m, "{%s%.*s%s}", o->by_hand ? "\"gpu\":false," : "", (int)strlen(o->ask) - 2, o->ask + 1, o->fresh ? ",\"fresh\":true" : "");
    Json j;
    JsonWrong w;
    if (!json_read(&m, ask, strlen(ask), &j, &w)) SAY("%s: %s\n", ask, w.why);
    Doc *d = ask_render(&m, &t, &j);
    o->good = !stuff_doc_is(stuff_doc_get(d, "ok"), JSON_FALSE);
    const Doc *all = stuff_doc_get(d, "pictures"), *one = all ? all->of.p[0].is : d, *who = stuff_doc_get(one, "drawn_by");
    // Of several the one that the card drew, if there is any.
    for (size_t i = 0; all && i < all->of.n && who; i++) { const Doc *x = stuff_doc_get(all->of.p[i].is, "drawn_by"); if (x && x->n && x->text[0] == 'g') who = x; }
    o->cached = stuff_doc_is(stuff_doc_get(one, "cached"), JSON_TRUE);
    snprintf(o->who, sizeof o->who, "%.*s", who ? (int)who->n : 0, who ? who->text : "");
    make_close(k.t);
    mem_close(&m);
    return NULL;
}
static bool begins(const char *a, const char *b) { return !strncmp(a, b, strlen(b)); }
static void with_card(int n, int from, int to) {
    enum { PICTURES = 9 };
    static const VkResult how[3] = {VK_ERROR_OUT_OF_DEVICE_MEMORY, VK_ERROR_DEVICE_LOST, VK_TIMEOUT};
    char dir[] = "/tmp/art-ask-XXXXXX", at[64];
    uint32_t s = 21;
    int wrong = 0, stopped = 0;
    if (!mkdtemp(dir)) SAY("no folder to be had\n");
    for (int i = 0; i < from * n * 2; i++) next(&s);               // the numbers of those before it: each has the same as in one run of all
    for (int i = from; i < to && i < PICTURES; i++) {
        snprintf(at, sizeof at, "%s/%d", dir, i);
        char star[80];
        if (mkdir(at, 0777) || snprintf(star, sizeof star, "%s/a.star", at) < 0) SAY("no folder to be had\n");
        FILE *f = fopen(star, "wb");
        if (!f || fwrite(RECIPE, 1, sizeof RECIPE - 1, f) != sizeof RECIPE - 1 || fclose(f)) SAY("no file to be had\n");
        Shown a = {.root = at, .ask = ASKS[i], .fresh = true, .by_hand = true}, b = {.root = at, .ask = ASKS[i], .fresh = true};
        open_fake(NOTHING, -1, VK_SUCCESS);
        shown(&a);
        const uint64_t plain = folder(at, false);
        if (!a.good || strcmp(a.who, "processor") || fake.calls) SAY("%s: gpu=false is drawn by %s\n", ASKS[i], a.who);
        // What the processor drew is good for one who did not ask for it, and the card's not for one who wants none.
        a.fresh = a.by_hand = false; shown(&a);
        if (!a.cached || strcmp(a.who, "processor")) SAY("%s: the processor's is not taken\n", ASKS[i]);
        fake.want = 50;
        shown(&b);
        const long calls = fake.calls;
        if (!b.good || strcmp(b.who, "graphics card")) SAY("%s: with a card it is drawn by %s\n", ASKS[i], b.who);
        a.by_hand = false; shown(&a);
        if (!a.cached || strcmp(a.who, "graphics card")) SAY("%s: the card's is not taken\n", ASKS[i]);
        a.by_hand = true; shown(&a);
        if (a.cached || strcmp(a.who, "processor") || folder(at, false) != plain) SAY("%s: the processor does not draw it anew\n", ASKS[i]);
        nothing_left();
        open_fake(NO_CARD, -1, VK_SUCCESS);
        shown(&b);
        if (!b.good || !begins(b.who, "processor: there is no graphics card") || folder(at, false) != plain) SAY("%s: with no card it is drawn by %s\n", ASKS[i], b.who);
        nothing_left();
        for (int k = 0; k < n; k++) {
            open_fake(NOTHING, next(&s) % calls, how[k % 3]);
            fake.want = 50;
            shown(&b);
            if (!b.good || (!begins(b.who, "graphics card") && !begins(b.who, "processor: "))) SAY("%s: a card that goes wrong: %s\n", ASKS[i], b.who);
            if (begins(b.who, "processor: ") && ++wrong && folder(at, false) != plain) SAY("%s: the processor draws it otherwise after a card that went wrong\n", ASKS[i]);
            nothing_left();
            open_fake(NOTHING, -1, VK_SUCCESS);
            fake.want = 50;
            Patience p = {PTHREAD_MUTEX_INITIALIZER, next(&s) % 40};
            Shown c = {.root = at, .ask = ASKS[i], .fresh = true, .stop = &p};
            shown(&c);
            stopped += !c.good;
            nothing_left();
        }
        // Side by side, over one card.
        open_fake(NOTHING, -1, VK_SUCCESS);
        fake.want = 50;
        pthread_t t[2];
        Shown two[2] = {b, b};
        for (int k = 0; k < 2; k++) { two[k].ask = ASKS[(i + k) % PICTURES]; if (pthread_create(&t[k], NULL, shown, &two[k])) SAY("no thread\n"); }
        for (int k = 0; k < 2; k++) { pthread_join(t[k], NULL); if (!two[k].good || strcmp(two[k].who, "graphics card")) SAY("%s: beside another it is drawn by %s\n", two[k].ask, two[k].who); }
        nothing_left();
    }
    folder(dir, true);
    if (n > 3 && (!wrong || !stopped)) SAY("%d went wrong, %d were stopped\n", wrong, stopped);
    if (getenv("SAY")) fprintf(stderr, "%d of %d went to the processor, %d were stopped\n", wrong, n * (to - from), stopped);        // by how fast it went
    printf("%d pictures: the card, one that goes wrong, none, and two at once\n", to - from);
}
// ---- how it looks
/// The bytes of a small picture of a block with a torch's smoke on it, `more` said too.
static Bytes smoked(Mem *m, const char *root, const char *more) {
    char text[300];
    const char *why;
    snprintf(text, sizeof text, "{\"path\":\"a.star\",\"of\":\"SM_Block\",\"size\":24,\"samples\":1,\"light\":\"night\",\"out\":\"a.png\",\"smoke\":{\"from\":\"SM_Block\",\"kind\":\"torch\",\"size\":0.5}%s}", more);
    const Bytes ask = {(uint8_t *)text, strlen(text), 0};
    bool good;
    asked_(root, 3, &ask, 0, &good);
    Bytes b = {0};
    if (!good || !folder_read(m, root, "a.png", &b, &why)) SAY("no picture of smoke\n");
    return b;
}
static int looks(void) {
    Mem m;
    mem_open(&m);
    // What lies flat, seen from above, mirrors what is over and behind it: gold there has to have something to show.
    Lamps lamps = {0};
    World world;
    ask_lights(&m, &(RigAsk){.preset = "icon", .power = 1.f}, v3(0.f, 0.f, 0.f), 1.f, v3(0.f, -1.f, 0.f), &lamps, &world);
    for (int tilt = 30; tilt <= 60; tilt += 10) {
        float a = to_radians((float)tilt), is = world_see(&world, v3(0.f, cosf(a), sinf(a))).c[1];
        if (!(is > .5f && is < 4.f)) SAY("from %d degrees over it a coin in an icon's light shows %.2f\n", tilt, (double)is);
    }
    // A file says 1 where a picture says how much it is metal: leather made smoother is leather yet, and steel is steel.
    for (int steel = 0; steel < 2; steel++) {
        const Rgba px[2] = {{{0, 128, steel ? 255 : 0, 255}}, {{0, 128, steel ? 250 : 0, 255}}};
        const Picture said = {.wide = 2, .high = 1, .px = px};
        const LookMat was = {.mat = {.name = "Hide", .metal = 1.f, .rough = 1.f, .orm_map = {.of = &said}}};
        LookMat is = {0};
        const MatAsk ask = {.rough = {true, .3f}}, less = {.metal = {true, 0.f}};
        const char *no = NULL;
        if (!look_onto(&m, &ask, &was, NULL, &is, &no) || is.mat.metal != (float)steel || is.mat.rough != .3f) SAY("a rougher %s is metal by %.2f\n", steel ? "steel" : "hide", (double)is.mat.metal);
        if (!look_onto(&m, &less, &was, NULL, &is, &no) || is.mat.metal != 0.f || fabsf(is.mat.rough - .5f) > .01f) SAY("no metal any more, it is rough by %.2f\n", (double)is.mat.rough);
    }
    // The same of one that is held in less room, as any large picture of a file is: it has no pixels lying there.
    {
        enum { WIDE = 512 };
        Rgbas px = {0};
        Picture tight = {0};
        for (size_t i = 0; i < WIDE * WIDE; i++) PUSH(&m, px, ((Rgba){{0, i % 2 ? 127 : 129, 255, 255}}));
        if (!picture_tight(&m, &(Picture){.wide = WIDE, .high = WIDE, .px = px.p}, 2, &tight) || tight.px) SAY("a large even picture is not held in less room\n");
        const LookMat was = {.mat = {.name = "Plate", .metal = 1.f, .rough = 1.f, .orm_map = {.of = &tight}}};
        LookMat is = {0};
        const char *no = NULL;
        if (!look_onto(&m, &(MatAsk){.metal = {true, 0.f}}, &was, NULL, &is, &no) || fabsf(is.mat.rough - .5f) > .01f) SAY("of a picture held in less room it is rough by %.2f\n", (double)is.mat.rough);
        if (!look_onto(&m, &(MatAsk){.rough = {true, .3f}}, &was, NULL, &is, &no) || is.mat.metal != 1.f) SAY("of a picture held in less room it is metal by %.2f\n", (double)is.mat.metal);
    }
    // Fire is orange in smoke as it is in a flame, unless another tone is said.
    char dir[] = "/tmp/art-looks-XXXXXX";
    const char *why;
    if (!mkdtemp(dir) || !folder_write(&m, dir, "a.star", RECIPE, sizeof RECIPE - 1, &why)) SAY("no folder\n");
    Bytes none = smoked(&m, dir, ""), plain = smoked(&m, dir, ",\"tone\":\"neutral\"");
    folder(dir, true);
    if (same_bytes(&none, &plain)) SAY("a fire's smoke is shown in the tone of a product, that makes it pink\n");
    // Who only reads what a file is has no shelf to lay a grain out in: it has none, as solid.adopt of our own .glb.
    GrainAt grain;
    if (look_grain(&(LookKit){.shelf = NULL}, "x", 1, .1f, 1.f, &grain)) SAY("a grain is laid out nowhere\n");
    mem_close(&m);
    printf("gold is gold and fire is orange\n");
    return 0;
}
/// A box of one thickness of wall, or of none where it is whole; `hole`: how much of it is hollow.
static Mesh boxed(Mem *m, V3 half, float hole, bool open) {
    V3s at = {0};
    Tris tris = {0};
    for (int k = 0; k < (hole > 0.f ? 2 : 1); k++) {
        const uint32_t base = (uint32_t)at.n;
        const float by = k ? hole : 1.f;
        for (int i = 0; i < 8; i++) PUSH(m, at, v3((i & 1 ? 1.f : -1.f) * half.c[0] * by, (i & 2 ? 1.f : -1.f) * half.c[1] * by, (i & 4 ? 1.f : -1.f) * half.c[2] * by));
        static const uint32_t SIDES[12][3] = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4}, {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};
        for (int i = open ? 4 : 0; i < (open ? 6 : 12); i++) PUSH(m, tris, k ? ((Tri){{base + SIDES[i][0], base + SIDES[i][2], base + SIDES[i][1]}}) : ((Tri){{base + SIDES[i][0], base + SIDES[i][1], base + SIDES[i][2]}}));
    }
    Mesh o = mesh_of_tris(m, at, tris);
    Data uv = {.kind = OF_V2}, mat = {.kind = OF_U32};
    uv.v2 = (V2s){0};
    mat.u32 = (Ids){0};
    for (size_t i = 0; i < o.corners.n; i++) PUSH(m, uv.v2, ((V2){{AT(o.at, o.corners.p[i]).c[0], AT(o.at, o.corners.p[i]).c[1]}}));
    for (size_t i = 0; i < faces_of(&o); i++) PUSH(m, mat.u32, 0);
    if (!mesh_set(m, &o, "uv", BY_CORNER, &uv) || !mesh_set(m, &o, "mat", BY_FACE, &mat)) SAY("no layers\n");
    return o;
}
static float share_of(uint32_t *s) { return (float)(next(s) % 4096) / 4096.f; }
static int cut(int n) {
    uint32_t s = 21;
    size_t closed = 0;
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        const V3 half = v3(.1f + share_of(&s), .1f + share_of(&s), .1f + share_of(&s));
        const bool open = i % 7 == 6 && i % 3 != 1, mirrored = i % 5 == 4;
        const float hole = i % 3 == 1 ? .2f + .7f * share_of(&s) : 0.f, z = (share_of(&s) * 2.6f - 1.3f) * half.c[2];
        const Mesh is = boxed(&m, half, hole, open);
        Xf xf = xf_at(wide(v3(share_of(&s) * 9.f, share_of(&s) * 9.f, 0.f)), wide(v3(0.f, 0.f, share_of(&s) * 360.f)));
        if (mirrored) for (int k = 0; k < 3; k++) xf.m[k][0] = -xf.m[k][0];
        Things all = {0};
        PUSH(&m, all, ((Thing){.mesh = &is, .xf = xf, .seen = true, .subject = true}));
        const Things out = draw_cut(&m, &all, z, v3(0.f, 0.f, 0.f));
        double top = 0.;
        for (size_t k = 0; k < out.n; k++) {
            const Mesh *a = out.p[k].mesh;
            const bool cap = out.p[k].mats.n > 0;
            for (size_t f = 0; f < faces_of(a); f++) {
                V3 p[3];
                for (uint32_t q = 0; q < 3; q++) {
                    const V3 at = AT(a->at, AT(a->corners, f * 3 + q));
                    p[q] = xf_point(&out.p[k].xf, at);
                    if (p[q].c[2] > z + 1e-4f) SAY("%d: something is left above the cut\n", i);
                    const Layer *uv = cap ? NULL : mesh_layer(a, "uv");
                    if (uv && (fabsf(AT(uv->data.v2, f * 3 + q).c[0] - at.c[0]) > 1e-4f || fabsf(AT(uv->data.v2, f * 3 + q).c[1] - at.c[1]) > 1e-4f)) SAY("%d: a picture lies elsewhere on what is cut\n", i);
                }
                const V3 way = cross(sub(p[1], p[0]), sub(p[2], p[0]));
                if (cap) top += (double)way.c[2] / 2.;
            }
        }
        const bool through = fabsf(z) < half.c[2] - 1e-3f, in = through && fabsf(z) < half.c[2] * hole;
        const double want = open || !through ? 0. : 4. * (double)half.c[0] * (double)half.c[1] * (in ? 1. - (double)hole * (double)hole : 1.);
        if (fabs(fabsf(z) / half.c[2] - hole) > 1e-3 && fabs(top - want) > 1e-3 * (1. + want)) SAY("%d: %.5f m2 are closed where %.5f are cut through\n", i, top, want);
        closed += top > 0.;
        mem_close(&m);
    }
    printf("%zu of %d cut and closed\n", closed, n);
    return 0;
}
static int beside(int n) {
    static const char *const STUFF[] = {"steel", "oak", "gold"};
    char dir[] = "/tmp/art-beside-XXXXXX"; Mem m; const char *why; Bytes text = {0}, of = {0};
    mem_open(&m);
    for (int i = 0; i < n; i++) {
        const char *cup = ask_say(&m, "p = Asset(\"SM_Cup%d\")\np.add(solid.box((.1, .1, .1)), \"Tin\")\np.texture({\"Tin\": tex.like(\"%s\")}, size = 64)\np.done()\n", i, STUFF[i / 2 % 3]), *one = ask_say(&m, "%s{\"of\":\"SM_Cup%d\",\"at\":[%.1f,0,0]}", i ? "," : "", i, .2 * i);
        bytes_put(&m, &text, cup, strlen(cup));
        bytes_put(&m, &of, one, strlen(one));
    }
    if (!mkdtemp(dir) || !folder_write(&m, dir, "a.star", text.p, text.n, &why)) SAY("no folder\n");
    Shown o = {.root = dir, .fresh = true, .ask = ask_say(&m, "{\"path\":\"a.star\",\"of\":[%.*s],\"size\":[48,16],\"samples\":1}", (int)of.n, (const char *)of.p)};
    shown(&o);
    if (!o.good) SAY("%d painted things are not drawn in one picture\n", n);
    folder(dir, true);
    mem_close(&m);
    printf("%d painted things in one picture\n", n);
    return 0;
}
/// What is said in other words, and what it is read as; what can mean two things stays as it is.
static int meant(void) {
    static const char *const SAID[][2] = {
        {"{'yaw':30,'pitch':10}", "{'camera':{'turn':30,'tilt':10}}"}, {"{'camera':{'yaw':30,'lens':50},'tilt':5}", "{'camera':{'turn':30,'lens':50,'tilt':5}}"}, {"{'camera':{'turn':1},'turn':2}", "{'camera':{'turn':1},'turn':2}"},
        {"{'camera':[{'azimuth':3},{'elevation':4}],'yaw':5}", "{'camera':[{'turn':3},{'tilt':4}],'yaw':5}"}, {"{'camera':{'position':[1,2,3],'look_at':[0,0,0]}}", "{'camera':{'from':[1,2,3],'to':[0,0,0]}}"},
        {"{'camera':{'yaw':1,'turn':2}}", "{'camera':{'yaw':1,'turn':2}}"}, {"{'yaw':'far'}", "{'yaw':'far'}"},
        {"{'floor':{'like':'wood','z':1}}", "{'floor':{'z':1,'mat':{'like':'wood'}}}"}, {"{'floor':{'mat':'#112233','like':'wood'}}", "{'floor':{'mat':'#112233','like':'wood'}}"}, {"{'floor':false,'seed':1}", "{'seed':1}"},
        {"{'sky':'mist'}", "{'sky':{'kind':'overcast','air':'misty'}}"}, {"{'sky':'dusk'}", "{'sky':'dusk'}"}, {"{'sky':{'kind':'sunset','turn':4}}", "{'sky':{'kind':'dusk','turn':4}}"}, {"{'sky':'purple'}", "{'sky':'purple'}"},
        {"{'of':'SM_A','clip':'Walk','t':1}", "{'of':{'of':'SM_A','clip':'Walk','time':1}}"}, {"{'of':{'of':'SM_A','at':1}}", "{'of':{'of':'SM_A','time':1}}"}, {"{'of':{'of':'SM_A','at':[1,0,0]}}", "{'of':{'of':'SM_A','at':[1,0,0]}}"},
        {"{'of':[{'of':'SM_A','t':1},'SM_B'],'clip':'Walk'}", "{'of':[{'of':'SM_A','time':1},'SM_B'],'clip':'Walk'}"},
        {"{'size':'640x48'}", "{'size':[640,48]}"}, {"{'width':64,'height':32,'spp':4}", "{'samples':4,'size':[64,32]}"}, {"{'size':'0x48'}", "{'size':'0x48'}"}, {"{'size':'x'}", "{'size':'x'}"}, {"{'size':'9x'}", "{'size':'9x'}"}, {"{'size':''}", "{'size':''}"},
        {"{'width':64}", "{'width':64}"}, {"{'background':'white'}", "{'background':'#ffffff'}"}, {"[1]", "[1]"}, {"{}", "{}"}};
    for (size_t i = 0; i < sizeof SAID / sizeof *SAID; i++) {
        Mem m;
        mem_open(&m);
        char text[2][256];
        for (int k = 0; k < 2; k++) { snprintf(text[k], sizeof text[k], "%s", SAID[i][k]); for (char *c = text[k]; *c; c++) if (*c == '\'') *c = '"'; }
        Json j;
        JsonWrong w;
        if (!json_read(&m, (const uint8_t *)text[0], strlen(text[0]), &j, &w)) SAY("no JSON: %s\n", text[0]);
        const Json is = ask_meant(star_open(&m, NULL), &j);
        JsonOut o = json_out(&m, false);
        json_put(&o, &is);
        if (o.to.n != strlen(text[1]) || memcmp(o.to.p, text[1], o.to.n)) SAY("%s is read as %.*s, not %s\n", text[0], (int)o.to.n, (const char *)o.to.p, text[1]);
        mem_close(&m);
    }
    printf("%zu asks in other words\n", sizeof SAID / sizeof *SAID);
    return 0;
}
/// The picture of a program that was replaced was given for the new one's: whoever mended the renderer saw no change.
/// By a copy of this program: the tests beside it run from the same file, and what those had kept a moment ago was an older program's once it was dated here (`laid` failed for that).
static int newer(int n) {
    char at[] = "/tmp/art-newer-XXXXXX", star[64];
    if (!mkdtemp(at)) SAY("no folder\n");
    if (n == 1) {
        char own[4096], does[4400];
        const ssize_t long_ = readlink("/proc/self/exe", own, sizeof own - 1);
        if (long_ <= 0) SAY("no program\n");
        own[long_] = 0;
        snprintf(does, sizeof does, "cp '%s' %s/own && %s/own newer 2", own, at, at);
        const int end = system(does);
        folder(at, true);
        return end ? 1 : 0;
    }
    snprintf(star, sizeof star, "%s/a.star", at);
    FILE *f = fopen(star, "wb");
    if (!f || fwrite(RECIPE, 1, sizeof RECIPE - 1, f) != sizeof RECIPE - 1 || fclose(f)) SAY("no file to be had\n");
    struct stat was;
    if (stat("/proc/self/exe", &was)) SAY("no program\n");
    static const char *const HOW[] = {"at first", "again", "by a newer program", "again by that one"};
    for (int i = 0; i < 4; i++) {
        // This program is its own newer one: only its date tells them apart.
        if (i == 2 && utimensat(AT_FDCWD, "/proc/self/exe", (const struct timespec[]){{.tv_nsec = UTIME_OMIT}, {.tv_sec = was.st_mtim.tv_sec + 1}}, 0)) SAY("the program cannot be dated\n");
        Shown a = {.root = at, .ask = ASKS[0]};
        shown(&a);
        if (!a.good || a.cached != (i & 1)) SAY("%s: %s\n", HOW[i], a.cached ? "the kept one" : "drawn anew");
    }
    folder(at, true);
    printf("the picture of an older program is drawn anew\n");
    return 0;
}
int main(int argc, char **argv) {
    if (argc < 3) return 2;
    int n = atoi(argv[2]);
    if (!strcmp(argv[1], "card")) { unsetenv("RELAY_ART_GPU"); with_card(n, argc > 3 ? atoi(argv[3]) : 0, argc > 4 ? atoi(argv[4]) : 9); return 0; }
    setenv("RELAY_ART_GPU", "0", 1);
    return !strcmp(argv[1], "meant") ? meant() : !strcmp(argv[1], "words") ? words(n) : !strcmp(argv[1], "beside") ? beside(n) : !strcmp(argv[1], "soft") ? soft() : !strcmp(argv[1], "laid") ? laid(n) : !strcmp(argv[1], "newer") ? newer(n) : !strcmp(argv[1], "looks") ? looks() : !strcmp(argv[1], "jpegs") ? jpegs(n) : !strcmp(argv[1], "files") ? files(n) : !strcmp(argv[1], "calls") ? calls(n) : !strcmp(argv[1], "read") ? read_(n) : !strcmp(argv[1], "cut") ? cut(n) : 2;
}
