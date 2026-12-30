// A light model's file held to a heavy one (service/onto.c): the file is what comes from outside, and the heavy one is its own surface moved a little, so that something of it is found.
#include "fuzz/fuzz_model.h"
#include "probe/pack.h"
#include "service/held.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem own, *m = &own;
    mem_open(m);
    ProbeFile f;
    Bytes all = {0};
    bytes_put(m, &all, p, n);
    const char *why = probe_plain(m, &all, false);
    if (!why) why = probe_read(m, all.p, all.n, &f);
    if (!why && f.tris.n && f.tris.n < 1000) {
        V3s at = {0};
        for (size_t i = 0; i < f.at.n; i++) PUSH(m, at, add(f.at.p[i], mul(f.way.p[i], (float)(n % 5) * .001f)));
        ProbeSaid names = {0};
        for (size_t i = 0; i < f.mats.n; i++) PUSH(m, names, f.mats.p[i].name);
        OntoHeavies heavy = {0};
        for (size_t i = 0; i < 1 + n % 2; i++) {
            OntoHeavy h = {.mesh = mesh_of_tris(m, at, f.tris), .names = names.p, .n = names.n, .called = "heavy"};
            Data mat = {.kind = OF_U32, .u32 = {0}};
            for (size_t t = 0; t < f.tris.n; t++) PUSH(m, mat.u32, (uint32_t)((t + n) % (names.n + 1)));
            mesh_set(m, &h.mesh, "mat", BY_FACE, &mat);
            PUSH(m, heavy, h);
        }
        ProbeFinds l = {0};
        ProbeSaid said = {0};
        why = onto_held(m, &f, &heavy, n % 97 ? n % 3 ? 32 : 64 : 0, 1, &l, &said);
        if (why && !*why) give_up("refused without a reason");
        for (size_t i = 0; i < l.n; i++) if (!*l.p[i].check || !*l.p[i].message || !*l.p[i].fix) give_up("a finding with no words"); else LOOK(l);
        for (size_t i = 0; i < said.n; i++) if (!*said.p[i]) give_up("a line with no words");
    }
    mem_close(m);
    return 0;
}
