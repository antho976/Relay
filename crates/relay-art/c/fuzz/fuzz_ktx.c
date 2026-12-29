// A packed picture (small/ktx.c): a .ktx2 at each of its sizes, and the same bytes as what Zstandard packed.
#include "fuzz/fuzz.h"
#include "small/in.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    for (uint32_t level = 0; level < 3; level++) {
        Mem m;
        mem_open(&m);
        SlimPic o = {0};
        SlimTold told = {0};
        const char *why = slim_unktx(&m, p, n, level, &o, &told);
        if (why) { if (!*why) give_up("refused without a reason"); }
        else { if (o.px.n != (size_t)o.wide * o.high * 4 || !o.px.n) give_up("not as many pixels as it says"); LOOK(o.px); }
        mem_close(&m);
    }
    Mem m;
    mem_open(&m);
    Bytes out = {0};
    if (!slim_unsqueeze(&m, p, n, (size_t)1 << 20, &out)) LOOK(out);
    mem_close(&m);
    return 0;
}
