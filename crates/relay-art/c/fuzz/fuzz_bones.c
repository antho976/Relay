// Bones found in any body at all (bones/): a file somebody made, and what a recipe says of it. They hang together, hold each point whole, and bend.
#include "fuzz/fuzz_glb.h"
#include "bones/bones.h"
#include "fig/fig.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    const char *why = NULL;
    Figure f = {0};
    if (n > 4 && fig_read(&m, p + 4, n - 4, "x", 1, &f, &why) && f.mesh.at.n < 20000) {
        BonesFound b = {0}; BonesAsk ask = {.parts = p[0] & 1, .floor = p[0] & 2, .each = p[0] & 4 ? p[1] : 0, .cubes = 3000};
        if (p[0] & 8 && f.mesh.at.n) { BonesSaid x = {.name = "named_l"}; for (uint32_t k = 0; k <= p[2] % 4u; k++) PUSH(&m, x.at, f.mesh.at.p[(p[2] * 31u + p[3] * (k + 1)) % f.mesh.at.n]); PUSH(&m, ask.said, x); }
        if (p[0] & 16) PUSH(&m, ask.drop, p[3] & 1 ? "leg" : "arm_1_l");
        if (p[0] & 32 && f.mesh.at.n) { ask.has_root = true; ask.root = f.mesh.at.p[p[3] % f.mesh.at.n]; }
        ask.only = p[0] & 64;
        why = NULL;
        // Joints of his own: some of its points, each on one before it, or on any.
        BonesJoints own = {0}; static const char *const NAMES[] = {"root", "hip_l", "hip_r", "knee_l", "a", "jaw", "tail_02", ""};
        for (uint32_t k = 0; p[0] & 128 && f.mesh.at.n && k <= p[1] % 8u; k++) PUSH(&m, own, ((BonesJoint){NAMES[k], k ? NAMES[p[2] & 1 ? p[3] % 8u : p[3] % k] : NULL, f.mesh.at.p[(p[2] * 31u + p[3] * (k + 1)) % f.mesh.at.n]}));
        if (own.n ? bones_given(&m, &f.mesh, own, 1, &b, &why) : bones_find(&m, &f.mesh, &ask, 1, &b, &why)) {
            for (size_t j = 0; j < b.joints.n; j++) if (j ? b.joints.p[j].parent >= j : b.joints.p[j].parent != NO_BONE) give_up("a bone hangs on none before it");
            const Hangs h = bones_hold(&m, &b, &f.mesh, (Flags){0}, 1);
            if (h.n != f.mesh.at.n) give_up("a point is held by nothing");
            for (size_t v = 0; v < h.n; v++) { float all = 0.f; for (int k = 0; k < HANGS; k++) { all += h.p[v].c[k].by; if (h.p[v].c[k].by > 0.f && h.p[v].c[k].bone >= b.joints.n) give_up("a point is held by a bone that is none"); } if (!(fabsf(all - 1.f) < 1e-3f)) give_up("a point is not held whole"); }
            const Figure x = {.name = "SK_X", .joints = b.joints, .mesh = mesh_triangulate(&m, &f.mesh), .skin = h};
            const BonesBent t = bones_bend(&m, &x, 80.f, 1);
            LOOK(t.of);
        } else if (!why || !*why) give_up("no bones, and no reason");
    }
    mem_close(&m);
    return 0;
}
