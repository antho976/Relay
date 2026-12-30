// A first rough shape from pictures (c/hull): what is written for a picture (its side, turn, lens, box, polygon) and what is on it. The files themselves are fuzz_picture's.
// Six bytes that say how it is asked, the words as JSON up to a 0, and a byte for each pixel of one picture; beside it a second one, always the same.
#include "fuzz/fuzz.h"
#include "hull/hewn.h"
#include "file/png.h"
#include "mesh/mesh.h"

enum { SIDE = 32 };
static Bytes shot(Mem *m, const uint8_t *p, size_t n, bool clear) {
    Bytes px = {0}, o = {0};
    Wrong w;
    SIZED(m, px, (size_t)SIDE * SIDE * 4);
    for (size_t i = 0; i < (size_t)SIDE * SIDE; i++) {
        const uint8_t v = i < n ? p[i] : 0, c[4] = {v, (uint8_t)(v * 7), (uint8_t)(v >> 1), clear ? v : 255};
        copy(&AT(px, i * 4), c, 4);
    }
    if (!png_write(m, &(PngAsk){.wide = SIDE, .high = SIDE, .kind = PNG_RGBA, .bits = 8}, px.p, px.n, &o, &w)) give_up("a picture of its own");
    return o;
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    static const double SIZES[] = {0., 1., .002, 900.}, ROUND[] = {-1., 0., .5, 1.};
    if (n < 8) return 0;
    const uint8_t *text = p + 6, *end = memchr(text, 0, n - 6);
    if (!end) return 0;
    Mem m;
    mem_open(&m);
    Json says;
    JsonWrong wrong;
    if (json_read(&m, (const char *)text, (size_t)(end - text), &says, &wrong) && says.kind == JSON_OBJECT) {
        uint8_t block[SIDE * SIDE] = {0};
        for (size_t y = 6; y < 28; y++) for (size_t x = 8; x < 22; x++) block[y * SIDE + x] = y > 18 && x > 12 && x < 18 ? 0 : 255;
        const Bytes a = shot(&m, end + 1, n - (size_t)(end + 1 - p), p[0] & 1), b = shot(&m, block, sizeof block, true);
        Json right;
        static const char RIGHT[] = "{\"turn\": \"right\"}";
        if (!json_read(&m, RIGHT, sizeof RIGHT - 1, &right, &wrong)) give_up("its own words");
        HewnAsk ask = {.mirror = p[0] % 3 - 1, .round = ROUND[p[1] % 4], .deep = p[2] % 5 ? 0. : (double)p[2] / 50.};
        for (int k = 0; k < 3; k++) ask.size[k] = SIZES[p[3 + k] % 4];
        const HewnPic one = {.name = "one", .path = "one.png", .file = a.p, .n = a.n, .says = &says}, two = {.name = "two", .path = "two.png", .file = b.p, .n = b.n, .says = &right};
        PUSH(&m, ask.pics, one);
        if (p[0] & 4) PUSH(&m, ask.pics, two);
        RHewn h;
        HewnSaid said;
        const char *why = NULL;
        if (!hewn_seen(&m, &ask, 1, &h, &said, &why)) { if (!why || !*why) give_up("refused without a reason"); }
        else {
            if (hewn_wrong(&h)) give_up("what was seen is refused by what makes it");
            const D3 s = dsub(h.hi, h.lo);
            h.fine = most(most(s.c[0], s.c[1]), s.c[2]) / 40.;
            Mesh o = {0};
            why = hewn_made(&m, &h, 1, &o);
            if (why ? !*why : mesh_wrong(&o) != NULL) give_up("a body that is none");
            LOOK(o.at);
        }
    }
    mem_close(&m);
    return 0;
}
