// A .glb looked at (file/glb_read.c), with its pictures and without.
#include "fuzz/fuzz_glb.h"
#include "file/glb.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    for (int bare = 0; bare < 2; bare++) {
        Mem m;
        mem_open(&m);
        Wrong w = {{0}};
        Glb o = {0};
        if (glb_read(&m, p, n, bare, DECODE_PNG, &o, &w)) {
            LOOK(o.at); LOOK(o.facing); LOOK(o.color); LOOK(o.uv); LOOK(o.pieces);
            for (size_t i = 0; i < o.faces.n; i++) for (int k = 0; k < 3; k++) if (o.faces.p[i].v[k] >= o.at.n) give_up("a corner past the points");
        } else if (!w.why[0]) give_up("refused without a reason");
        mem_close(&m);
    }
    return 0;
}
