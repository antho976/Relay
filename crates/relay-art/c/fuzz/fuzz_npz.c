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
    // And as it is looked at: read or refused alike, the same faces, each with its normals.
    Bytes seen = {0};
    bytes_put(&m, &seen, p, n);
    if (import_is_npz(p, n) && !import_over(&m, &seen) != !why) give_up("one way reads it, the other does not");
    if (import_is_npz(p, n) && !why) {
        Imported a = {0}, b = {0};
        if (import_glb(&m, glb.p, glb.n, (Named){"x", 1}, &a) || (why = import_glb(&m, seen.p, seen.n, (Named){"x", 1}, &b))) give_up(why ? why : "read once only");
        if (faces_of(&a.mesh) != faces_of(&b.mesh) || !mesh_layer(&b.mesh, "normal") || (mesh_layer(&b.mesh, "color") != NULL) != colored) give_up("looked at, it is another mesh");
    }
    mem_close(&m);
    return 0;
}
