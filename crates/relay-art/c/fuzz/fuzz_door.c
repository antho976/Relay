// The door (door/): a maker's arrays by numpy's .npz and what is asked of them: refused with a reason, or done and an .npz or a .glb of it.
#include "fuzz/fuzz.h"
#include "door/door.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    // The first byte: which ask; two for how long the first file is, and a second behind it.
    static const char *const ASKS[] = {
        "{\"do\": \"unwrap\", \"size\": 32}", "{\"do\": \"bake\", \"size\": 16, \"want\": [\"normal\", \"color\", \"height\", \"p\", \"n\", \"face\", \"mat\", \"mask\"], \"mats\": [\"A\", \"B\"]}",
        "{\"do\": \"bake\", \"size\": 16, \"want\": [\"ao\", \"edge\", \"cavity=.01\"], \"cage\": 0.1, \"mats\": [\"A\"]}", "{\"do\": \"normals\", \"sharp\": 40}", "{\"do\": \"far\", \"tris\": [0.5, 4], \"mats\": [\"A\", \"B\"]}",
        "{\"do\": \"collide\", \"how\": \"mesh\"}", "{\"do\": \"collide\", \"how\": \"convex\", \"pieces\": 3}", "{\"do\": \"bones\", \"mats\": [\"A\"], \"hard\": [\"A\"]}", "{\"do\": \"write\", \"mats\": [\"A\", \"B\"], \"fades\": [\"B\", 3], \"sockets\": {\"x\": [0, 0, 1]}}",
        "{\"do\": \"write\", \"mats\": [\"A\"], \"bones\": [\"root\", \"top\"], \"clips\": [\"Nod\"], \"clip\": [{\"fps\": 10, \"loop\": true}], \"shapes\": [\"wide\"]}", "{\"do\": \"pixels\"}",
        "{\"do\": \"heap\", \"n\": [12], \"sizes\": [[0.2, 0.5]], \"at\": [[0, 0, null, 0.5, 1]], \"core\": true, \"mats\": [\"A\"]}", "{\"do\": \"broken\", \"stuff\": \"brick\", \"along\": [[0.1, 0, -1], [0, 0, 1]], \"bite\": 0.4, \"slot\": 1, \"most\": 8}",
        "{\"do\": \"broken\", \"stuff\": \"plaster\", \"much\": 0.4, \"bite\": 0.5, \"most\": 8}", "{\"do\": \"shown\"}", "{\"do\": \"onebody\", \"names\": [\"a\"]}", "{\"do\": \"hung\", \"whole\": true, \"strips\": true}", "{\"do\": \"hung\"}", "{\"do\": \"swaths\", \"tris\": 300, \"strands\": 40, \"real\": true}"};
    if (n < 3) return 0;
    Mem m;
    JsonWrong w;
    Text job;
    mem_open(&m);
    const size_t told_ = (size_t)p[1] | (size_t)p[2] << 8, first = told_ < n - 3 ? told_ : n - 3, is = p[0] % (sizeof ASKS / sizeof *ASKS);
    // Bones take seconds under the checkers whatever comes in, a grid of one size: not at every try, or nothing else gets its turn.
    if (strstr(ASKS[is], "\"bones\", \"mats") && (p[0] != is || (n ^ p[n - 1]) % 8)) return 0;
    const Tree *q = jot_read(&m, jot_t(ASKS[is]), &w);
    Bytes files[2] = {{0}}, glb = {0};
    bytes_put(&m, &files[0], p + 3, first);
    bytes_put(&m, &files[1], p + 3 + first, n - 3 - first);
    DoorNames names = {0};
    PUSH(&m, names, "a.npz");
    if (files[1].n) PUSH(&m, names, "b.npz");
    Door d = {.m = &m, .req = q, .threads = 1, .say = jot_object(&m)};
    if (!jot_word(jot_get(q, "do"), &job)) give_up("an ask that is none");
    const char *why = door_do(&d, jot_word_of(&m, job), &names, files, &glb);
    if (why && !*why) give_up("refused without a reason");
    if (!why && !glb.n) {
        const Bytes b = import_npz_of(&m, d.out.p, d.out.n);
        ImportArrays back = {0};
        if (import_arrays(&m, b.p, b.n, NULL, 0, &back) || back.n != d.out.n) give_up("what it answers cannot be read");
        for (size_t i = 0; i < d.out.n; i++) if (d.out.p[i].kind == 'f') for (size_t r = 0; r < d.out.p[i].rows * d.out.p[i].deep * d.out.p[i].each; r++) if (!isfinite(((const float *)(const void *)d.out.p[i].p)[r])) give_up(jot_fmt(&m, "%s has what is no number", d.out.p[i].name));
    }
    mem_close(&m);
    return 0;
}
