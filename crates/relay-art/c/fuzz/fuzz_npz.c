// numpy's arrays of a mesh (model/npz.c): refused with a reason, or a .glb that is read.
#include "fuzz/fuzz.h"
#include "model/model.h"
#include "model/npz.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    Bytes glb = {0};
    bool colored = false;
    Why why = import_npz(&m, p, n, &colored, &glb);
    if (why && !*why) give_up("refused without a reason");
    if (!why) {
        Imported o = {0};
        if ((why = import_glb(&m, glb.p, glb.n, (Named){"x", 1}, &o))) give_up(why);
        if (!faces_of(&o.mesh) || mesh_wrong(&o.mesh) || (mesh_layer(&o.mesh, "color") != NULL) != colored) give_up("another mesh than the arrays had");
    }
    mem_close(&m);
    return 0;
}
