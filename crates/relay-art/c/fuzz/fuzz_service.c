// What the daemon is asked: one line of JSON, for a folder made here. `root` is always that folder, no path leads out of it (that they are refused is
// for service/test.c, in a folder where nothing can be lost), and nothing is asked for large.
#include "fuzz/fuzz_tame.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    work();
    Mem m;
    JsonWrong w;
    mem_open(&m);
    Tree *q = jot_read(&m, (Text){(const char *)p, n}, &w);
    const Tree *op = q && q->kind == JSON_OBJECT ? jot_there(q, "op") : NULL;
    if (seldom(op, n)) { mem_close(&m); return 0; }
    if (q && q->kind == JSON_OBJECT && tame(q, 0)) {
        smaller(&m, q);
        // Of no size it is as large as a picture for a person is.
        if (op && jot_is(op, "render")) { if (!jot_there(q, "size")) jot_set(&m, q, "size", jot_whole(&m, 48)); if (!jot_there(q, "samples")) jot_set(&m, q, "samples", jot_whole(&m, 2)); }
        jot_set(&m, q, "root", jot_say(&m, "%s", work_root));
        work_ask(&m, q);
    }
    mem_close(&m);
    return 0;
}
