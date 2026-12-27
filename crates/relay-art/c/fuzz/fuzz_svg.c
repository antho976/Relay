// The `d` of an SVG's path, and what its outlines are made into.
#include "fuzz/fuzz.h"
#include "flat/flat.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (n < 2) return 0;
    Mem m;
    mem_open(&m);
    size_t cap = 0;
    char *d = mem_grow(&m, NULL, &cap, n, 1);
    copy(d, p + 1, n - 1);
    d[n - 1] = 0;
    Maybe size = {p[0] & 1, p[0] & 2 ? .1 : p[0]};
    Flats l = {0};
    Why why = letter_svg(&m, d, p[0] & 4 ? &size : NULL, &l);
    if (why && !*why) give_up("refused without a reason");
    if (!why) { Flatwork flat = flat_work(1); (void)letter_regions(&m, l, &flat); }
    mem_close(&m);
    return 0;
}
