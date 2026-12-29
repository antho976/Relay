// A model made small (small/glb.c), of each class, packed and plain; what comes out is read again.
#include "fuzz/fuzz_glb.h"
#include "probe/pack.h"
#include "small/model.h"
#include "small/small.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    Bytes b = {0}, out = {0}, far[2] = {0};
    bytes_put(&m, &b, p, n);
    const char *why = probe_plain(&m, &b, false);
    if (!why) {
        const SlimFile one = {"SM_One", b.p, b.n};
        SlimReport told;
        const SlimWant want = {.class = (SlimClass)(n % SLIM_CLASSES), .tris = n % 7 ? 0 : 60, .side = 64, .kb = 30, .plain = n % 3 == 0, .threads = 1};
        why = slim_glb(&m, &one, 1, &want, &out, want.plain ? far : NULL, &told);
        if (!why) {
            LOOK(out);
            if (told.bytes != out.n) give_up("told of another size");
            SlimModel is = {0};
            const char *no = probe_plain(&m, &out, false);
            if (no || (no = slim_model(&m, "SM_One", out.p, out.n, &is))) give_up("it cannot read what it wrote");
        }
    }
    if (why && !*why) give_up("refused without a reason");
    mem_close(&m);
    return 0;
}
