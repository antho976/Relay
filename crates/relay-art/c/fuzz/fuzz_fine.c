// A tile and stitches laid on a model of any kind (fine/put.c), for our own pictures and for plain viewers; what comes out is read again.
#include "fuzz/fuzz_glb.h"
#include "fine/fine.h"
#include "probe/pack.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    Bytes b = {0}, out = {0}, again = {0};
    bytes_put(&m, &b, p, n);
    const char *why = probe_plain(&m, &b, false);
    if (!why) {
        FineWish w = {.plain = n % 2};
        FineTold told = {0};
        PUSH(&m, w.lays, ((FineLay){.tile = "cordura", .size = 1., .strong = 1., .along = (FineAlong)(n % 3)}));
        if (n % 5 == 0) PUSH(&m, w.lays, ((FineLay){.tile = "leather", .size = 2., .strong = .5, .turn = 30., .boxed = true, .box = {v3(-1.f, -1.f, -1.f), v3(1.f, 1.f, .1f)}}));
        FineSeam l = {.length = .03, .gap = .01, .wide = .007};
        PUSH(&m, l.line, v3(0.f, 0.f, 0.f)); PUSH(&m, l.line, v3(.2f, 0.f, .1f)); PUSH(&m, l.line, v3(.2f, .3f, .1f));
        if (n % 3 == 0) PUSH(&m, w.seams, l);
        why = weft_put(&m, b.p, b.n, &w, 1, &out, &told);
        if (!why) {
            LOOK(out);
            if (told.bytes > out.n) give_up("told of more than there is");
            bytes_put(&m, &again, out.p, out.n);
            FineTold more = {0};
            const char *no = probe_plain(&m, &again, false);
            Bytes twice = {0};
            if (w.lays.n > 1) w.lays.n = 1; // two sizes on one material are refused, and the threads may lie in the box
            if (no || (no = weft_put(&m, again.p, again.n, &w, 1, &twice, &more))) give_up("it cannot read what it wrote");
        }
    }
    if (why && !*why) give_up("refused without a reason");
    mem_close(&m);
    return 0;
}
