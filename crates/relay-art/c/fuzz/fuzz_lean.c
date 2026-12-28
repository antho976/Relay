// An answer as an agent reads it (service/lean.c), of any [ask, answer]: JSON again, and what went wrong is still told.
#include "fuzz/fuzz.h"
#include "service/service.h"
#include "tree/tree.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    JsonWrong w;
    const Tree *both = jot_read(&m, (Text){(const char *)p, n}, &w), *a = both ? jot_at(both, 1) : NULL;
    for (int i = 0; both && i < 2; i++) {
        const Tree *v = service_lean(&m, jot_at(both, 0), a, i, i);
        const Text t = jot_text(&m, v, false);
        if (!jot_read(&m, t, &w)) give_up("what was written is not read");
        if (a->kind == JSON_OBJECT && jot_no(jot_get(a, "ok")) && !jot_no(jot_get(v, "ok"))) give_up("a call that failed does not say so");
    }
    mem_close(&m);
    return 0;
}
