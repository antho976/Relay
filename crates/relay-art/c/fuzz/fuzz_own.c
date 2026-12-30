// A maker's own paint (stuff/own.c), numpy's arrays and a picture: refused with a reason, or read at places on and off it.
#include "fuzz/fuzz.h"
#include "stuff/own.h"
#include "tex/field.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    // The first byte: whether a picture comes after the arrays, and what it is of; two for how long it is.
    OwnBytes on = {p, n}, files[OWN_KINDS] = {{0}};
    if (n > 3 && p[0] < OWN_KINDS) { const size_t k = (size_t)p[1] | (size_t)p[2] << 8; if (k < n - 3) { on = (OwnBytes){p + 3, n - 3 - k}; files[p[0]] = (OwnBytes){p + n - k, k}; } }
    (void)own_is(on.p, on.n);
    Why why = NULL;
    const OwnFile *f = own_read(&m, on, files, .001, 1, &why);
    if (!f && (!why || !*why)) give_up("refused without a reason");
    if (f) {
        Batch b;
        batch_open(&b);
        b.px = .01f;
        for (int i = 0; i < 40; i++) { PUSH(&b.mem, b.p, v3((float)(i % 5) * .3f - .2f, (float)(i / 5) * .2f - .2f, (float)(i % 3) * .5f)); PUSH(&b.mem, b.n, v3(0.f, 0.f, i % 2 ? 1.f : -1.f)); }
        for (int k = 0; k < OWN_KINDS; k++) {
            float out[120];
            const size_t many = k ? 40 : 120;
            own_run(f, (ROwnIs)k, &b, out, many);
            for (size_t i = 0; i < many; i++) if (!isfinite(out[i])) give_up("a paint that is no number");
        }
        batch_close(&b);
    }
    mem_close(&m);
    return 0;
}
