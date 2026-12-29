// What the daemon is asked: one line of JSON, for a folder made here. `root` is always that folder, no path leads out of it (that they are refused is
// for service/test.c, in a folder where nothing can be lost), and nothing is asked for large.
#include "fuzz/fuzz_text.h"
#include "fuzz/fuzz_work.h"
static bool tame(const Tree *t, int deep) {
    if (deep > 40) return false;
    if (t->kind == JSON_TEXT) { Text x = t->text; return !(x.n && x.p[0] == '/') && !(x.n > 1 && memmem(x.p, x.n, "..", 2)); }
    if (t->kind == JSON_LIST || t->kind == JSON_OBJECT) for (size_t i = 0; i < t->n; i++) if (!tame(t->p[i].is, deep + 1)) return false;
    return true;
}
static void smaller(Mem *m, Tree *t) {
    static const char *const MANY[] = {"size", "samples", "frames", "bounces", "fps", "turns", "secs", "wide", "high", "sheet", "video", "sizes", "count", "scale"};
    double x;
    for (size_t i = 0; i < sizeof MANY / sizeof *MANY; i++) {
        Tree *v = jot_there(t, MANY[i]);
        if (v && (v->kind == JSON_LIST || v->kind == JSON_OBJECT || (jot_f64(v, &x) && !(fabs(x) <= 64.)))) jot_set(m, t, MANY[i], jot_whole(m, i ? 2 : 48));
    }
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    work();
    Mem m;
    JsonWrong w;
    mem_open(&m);
    Tree *q = jot_read(&m, (Text){(const char *)p, n}, &w);
    // A body looked at from every side takes seconds under the checkers: one of eight such asks is answered. To take a model in is a painted asset, a
    // minute of work: one of 64, or a run is spent on nothing else.
    const Tree *op = q && q->kind == JSON_OBJECT ? jot_there(q, "op") : NULL;
    if (op && n % 64 && jot_is(op, "adopt")) { mem_close(&m); return 0; }
    if (op && n % 8 && (jot_is(op, "convert") || jot_is(op, "rig") || jot_is(op, "film"))) { mem_close(&m); return 0; }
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
