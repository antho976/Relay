// A model somebody made (solid.file's .glb), whatever is in it, laid in clean rows and written for another program (c/retopo).
#include "fuzz/fuzz_glb.h"
#include "retopo/retopo.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    Imported o = {0};
    Bytes b = {0};
    size_t fours, threes;
    const char *why = retopo_glb_obj(&m, p, n, "x y", &b, &fours, &threes);
    if (why && !*why) give_up("refused without a reason");
    if (!why) LOOK(b);
    // What it does to the skin takes seconds where faces are many: of small ones only.
    if (!import_glb(&m, p, n, (Named){"x", 1}, &o) && faces_of(&o.mesh) && faces_of(&o.mesh) < 400 && o.mesh.at.n < 2000) {
        const Mesh body = mesh_triangulate(&m, &o.mesh);
        uint8_t few = 0;
        for (size_t i = 0; i < n; i++) few = (uint8_t)(few * 31 + p[i]);
        RetopoAsk ask = {.tris = 12 + few % 60, .halves = few % 9 - 1, .sharp = few % 3 ? 0.f : (float)few, .bend = (float)(few % 5) * .5f, .threads = 1};
        if (few % 4 == 0) PUSH(&m, ask.rings, ((RetopoRing){AT(body.at, few % body.at.n), .1f}));
        RetopoTold told;
        Mesh low = {0};
        why = retopo_mesh(&m, &body, &ask, &low, &told);
        if (why && !*why) give_up("refused without a reason");
        if (!why && (why = mesh_wrong(&low))) give_up(why);
        if (!why) for (size_t i = 0; i < low.at.n; i++) for (int k = 0; k < 3; k++) if (!isfinite(AT(low.at, i).c[k])) give_up("a place that is no number");
    }
    mem_close(&m);
    return 0;
}
