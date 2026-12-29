// A font file, and letters drawn from it.
#include "fuzz/fuzz.h"
#include "flat/flat.h"
#include "model/font.h"
static void to(void *of, V2 p) { *(float *)of += p.c[0]; }
static void bend(void *of, V2 a, V2 p) { *(float *)of += a.c[0] + p.c[1]; }
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Font f;
    const char *why = font_open(p, n, &f);
    if (why) { if (!*why) give_up("refused without a reason"); return 0; }
    float sum = 0.f;
    FontPen pen = {&sum, to, to, bend};
    static const uint32_t CODES[] = {0, 'A', 'g', '&', 0xc4, 0x16a0, 0xffff, 0x10ffff};
    for (size_t i = 0; i < sizeof CODES / sizeof *CODES; i++) { uint16_t id; if (font_letter(&f, CODES[i], &id)) { (void)font_wide(&f, id); font_draw(&f, id, &pen); } }
    for (uint16_t id = 0; id < 40; id++) { (void)font_wide(&f, id); font_draw(&f, id, &pen); }
    Mem m;
    mem_open(&m);
    Letters l = {0};
    Fonts fonts = {{p, n}, {p, n}};
    Flatwork flat = flat_work(1);
    why = letter_written(&m, "Ag&\xc3\x84", .1, "serif", .01, .5, 0., &fonts, &flat, &l);
    if (why && !*why) give_up("refused without a reason");
    if (!why && l.n) { const Shape s = letter_slab(&m, l, .02, .004), t = letter_tubes(&m, l, .004, 0.); fuzz_look(&s, sizeof s); fuzz_look(&t, sizeof t); }
    mem_close(&m);
    return 0;
}
