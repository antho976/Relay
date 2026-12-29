// A figure's file, .glb or .fbx (fig/read.c, fig/fbx.c over ufbx), read and written again; and a .glb as the window is given it (service/packed.c).
#include "fuzz/fuzz_glb.h"
#include "fig/fig.h"
#include "service/packed.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    const char *why = NULL;
    Figure f = {0};
    if (fig_read(&m, p, n, "x", 1, &f, &why)) { const FigMaps none = {0}; Bytes b = fig_write(&m, &f, &none, true); LOOK(b); }
    else if (!why || !*why) give_up("refused without a reason");
    if (n > 4 && !memcmp(p, "glTF", 4)) {
        Bytes one = {0}, whole = {0};
        bytes_put(&m, &one, p, n);
        why = packed_gathered(&m, "/nowhere", &one, "/nowhere/x.glb", &whole);
        PackedPiece x = {.name = "x", .glb = why ? one : whole, .runs = PACKED_ALL};
        PackedStand s = {{{0.f, 0.f, 0.f}}, false, {0}, 0};
        PUSH(&m, x.stands, s);
        Packed *k = packed_open(&m);
        why = packed_add(k, &x);
        if (why && !*why) give_up("refused without a reason");
        if (!why) { Bytes b = packed_done(k, jot_list(&m)); LOOK(b); }
    }
    mem_close(&m);
    return 0;
}
