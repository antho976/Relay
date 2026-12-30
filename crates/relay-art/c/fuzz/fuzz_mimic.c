// A face given to any body at all (mimic/): a file somebody made, and what a recipe says of it. It is refused with a reason, or each point is held, each face has
// its points and each shape moves what is there, by numbers that are numbers; and what looks at it afterwards (mimic_judge) comes to an end.
#include "fuzz/fuzz_glb.h"
#include "fig/fig.h"
#include "human/skull.h"
#include "mimic/mimic.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    static Mem always; static const HeadLore *lore; Mem m;
    if (!lore) { mem_open(&always); lore = skull_lore(&always, 1); }
    mem_open(&m);
    const char *why = NULL;
    Figure f = {0};
    if (n > 4 && fig_read(&m, p + 4, n - 4, "x", 1, &f, &why) && f.mesh.at.n < 12000 && f.mesh.at.n) {
        MimicAsk ask = {.ball = p[0] & 1 ? "Skin" : "Eye", .teeth = !(p[0] & 2)};
        f.mesh = mesh_triangulate(&m, &f.mesh);
        if (f.skin.n != f.mesh.at.n) { f.skin = (Hangs){0}; if (!f.joints.n) PUSH(&m, f.joints, ((Joint){"root", NO_BONE, TRS_HERE})); for (size_t v = 0; v < f.mesh.at.n; v++) PUSH(&m, f.skin, rig_whole(0)); }
        for (int k = 0; k < 3; k++) if (p[0] & (4 << k)) { MimicSaid x = {.name = mimic_POINTS[k]}; for (uint32_t i = 0; i < (k ? 1u : 2u); i++) PUSH(&m, x.at, f.mesh.at.p[(p[1] * 257u + p[2] * (i + 1) * 31u) % f.mesh.at.n]); PUSH(&m, ask.said, x); }
        if (p[0] & 32) PUSH(&m, ask.much, ((MimicMuch){p[3] & 1 ? "jawOpen" : "eyeBlink", (float)p[3] / 127.f}));
        why = NULL;
        if (mimic_make(&m, lore, &ask, &f, 1, &why)) {
            for (size_t c = 0; c < f.mesh.corners.n; c++) if (f.mesh.corners.p[c] >= f.mesh.at.n) give_up("a corner of no point");
            if (f.skin.n != f.mesh.at.n) give_up("a point is held by nothing");
            for (size_t i = 0; i < f.morphs.n; i++) for (size_t j = 0; j < f.morphs.p[i].moves.n; j++) { const Move x = f.morphs.p[i].moves.p[j]; const float far = len(x.by); if (x.v >= f.mesh.at.n || !(far >= 0.f)) give_up("a shape moves what is not there, or by no number"); }
            const RigFindings l = mimic_judge(&m, &f, 1);
            LOOK(l);
        } else if (!why || !*why) give_up("no face, and no reason");
    }
    mem_close(&m);
    return 0;
}
