// A model's file looked at through and through (c/probe): a .glb, or, where it begins with a brace, a .gltf that is made one first; said plainly as every one
// from outside is.
#include "fuzz/fuzz_model.h"
#include "check/spoilt.h"
#include "probe/probe.h"
#include "probe/pack.h"
#include "ask/look.h"
static const char *beside(void *of, Mem *m, const char *name, Bytes *out) {
    (void)of;
    if (strlen(name) % 3 == 0) return "there is no such file";
    for (size_t i = 0; i < 600; i++) PUSH(m, *out, (uint8_t)(i % 7 ? i : 0));
    return NULL;
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem own, *m = &own;
    mem_open(m);
    const char *why = NULL;
    ProbeFile f;
    Bytes all = {0};
    if (n && *p == '{') { Bytes b; why = probe_pack(m, p, n, (ProbeFrom){NULL, beside}, &b); p = b.p; n = b.n; }
    if (!why) bytes_put(m, &all, p, n);
    if (!why) why = probe_plain(m, &all, false);
    if (!why) why = probe_gloss(m, &all);
    if (!why) why = probe_read(m, all.p, all.n, &f);
    if (why) { if (!*why) give_up("refused without a reason"); }
    else {
        ProbeFinds l = {0};
        f.marked = n % 2;
        const ProbeForm s = probe_form(m, &f, 1, &l);
        const ProbeSkins k = probe_skin(m, &f, &s, 1, &l);
        check_spoilt(m, &f, &s, 1, &l);
        probe_out(m, &f, &s, 1, &l);
        // As who draws it does: the pictures of so many materials as there are, one with none.
        Rgba dot[1] = {{{9, 9, 9, 9}}};
        const Picture is = {.wide = 1, .high = 1, .px = dot};
        MatLaid laid[3] = {{.of = &is}, {.of = &is}, {0}};
        LookReliefs to = {0};
        for (int i = 0; i < 3; i++) PUSH(m, to, &laid[i]);
        look_by_tangents(m, all.p, all.n, to);
        probe_beside(m, &s, &s, 1);
        const V3 ways[] = {v3(0.f, 0.f, 1.f), v3(1.f, -.3f, 0.f), v3(0.f, 1e-3f, 0.f)};
        for (uint32_t i = 0; i < f.stands.n && i < 3; i++) {
            const V3 at = f.stands.p[i].at;
            if (!(len(at) < 1e6f)) continue;
            const ProbeTurned t = probe_turned(m, &f, &s, i, at, ways[i], (float)(n % 721) - 360.f, 1);
            LOOK(t.met);
        }
        LOOK(f.at); LOOK(f.way); LOOK(f.uv); LOOK(f.tan); LOOK(l); LOOK(k);
        for (size_t i = 0; i < l.n; i++) if (!*l.p[i].check || !*l.p[i].message) give_up("a finding with no words"); else { LOOK(l.p[i].marks.faces); LOOK(l.p[i].marks.lines); }
    }
    mem_close(m);
    return 0;
}
