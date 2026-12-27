// A photograph of a sky: .exr and .hdr, as a picture and as the world round a scene.
#include "fuzz/fuzz.h"
#include "render/exr.h"
#include "render/light.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    size_t w = 0, h = 0;
    V3s px = {0};
    Wrong why = {{0}};
    if (exr_is(p, n)) {
        if (exr_read(&m, p, n, &w, &h, &px, &why)) { if (px.n != w * h) give_up("not as many pixels as it says"); LOOK(px); }
        else if (!why.why[0]) give_up("refused without a reason");
    }
    World o;
    why = (Wrong){{0}};
    if (world_read(&m, p, n, &o, &why)) { (void)world_see(&o, v3(.3f, .4f, .5f)); (void)world_aim(&o, (V2){{.2f, .7f}}); }
    else if (!why.why[0]) give_up("refused without a reason");
    mem_close(&m);
    return 0;
}
