// The recipe language by itself: any text runs to its end or is refused with a reason, in the steps and the room it may have.
#include "fuzz/fuzz_text.h"
#include "star/star.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    StarRules r = star_rules();
    r.steps = 20000;
    r.bytes = (size_t)64 << 20;
    r.file = "fuzz.star";
    Star *s = star_open(&m, &r);
    star_math(s);
    if (!star_run(s, (const char *)p, n) && !star_wrong(s)->why.n) give_up("refused without a reason");
    mem_close(&m);
    return 0;
}
