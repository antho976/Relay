// A model a recipe reads: `solid.file`'s .glb, and an .stl (model/import.c).
#include "fuzz/fuzz.h"
#include "model/model.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    Imported o = {0};
    Why why = import_glb(&m, p, n, (Named){"x", 1}, &o);
    if (why && !*why) give_up("refused without a reason");
    if (!why) for (size_t i = 0; i < o.mesh.corners.n; i++) if (o.mesh.corners.p[i] >= o.mesh.at.n) give_up("a corner past the points");
    V3s at = {0};
    Facings f = {0};
    why = import_stl(&m, p, n, &at, &f);
    if (why && !*why) give_up("refused without a reason");
    if (!why && f.n != at.n) give_up("not a way for each corner");
    mem_close(&m);
    return 0;
}
