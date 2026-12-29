// A body from elsewhere out of its file, made one that all here knows and given back; or bones put into one that has none (retarget/).
#include "fuzz/fuzz_glb.h"
#include "fig/fig.h"
#include "retarget/retarget.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    const char *why = NULL;
    Figure f = {0};
    if (n && fig_read(&m, p + 1, n - 1, "x", 1, &f, &why)) {
        Pair2s map = {0}; const FigMaps none = {0}; RetargetWay way; Figure x = f;
        if (p[0] & 1 && f.joints.n) PUSH(&m, map, ((Pair2){f.joints.p[(p[0] >> 2) % f.joints.n].name, p[0] & 2 ? "head" : "hand_l"}));
        way = retarget_way(&m, &f, map);
        if (!(way.scale > 0.f)) give_up("made nothing of");
        why = NULL;
        if (retarget_in(&m, &x, map, true, 1, &why)) {
            if (x.joints.n != f.joints.n) give_up("bones lost on the way in");
            for (size_t j = 0; j < x.joints.n; j++) if (x.joints.p[j].parent != NO_BONE && x.joints.p[j].parent >= j) give_up("a bone hangs on one after it");
            const Figure o = retarget_out(&m, &x);
            if (o.joints.n != f.joints.n) give_up("bones lost on the way out");
            const Bytes b = fig_write(&m, &x, &none, true);
            LOOK(b);
        } else if (!why || !*why) give_up("refused without a reason");
        x = f; why = NULL;
        if (!retarget_fit(&m, &x, 1, p[0] & 4 ? &way : NULL, &why) && (!why || !*why)) give_up("no bones put in, and no reason");
    }
    mem_close(&m);
    return 0;
}
