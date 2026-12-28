// A model's file looked at through and through (c/gauge): a .glb, or, where it begins with a brace, a .gltf that is made one first.
#include "fuzz/fuzz.h"
#include "gauge/gauge.h"
#include "gauge/pack.h"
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
    GaugeFile f;
    if (n && *p == '{') { Bytes b; why = gauge_pack(m, p, n, (GaugeFrom){NULL, beside}, &b); p = b.p; n = b.n; }
    if (!why) why = gauge_read(m, p, n, &f);
    if (why) { if (!*why) give_up("refused without a reason"); }
    else {
        GaugeFinds l = {0};
        const GaugeForm s = gauge_form(m, &f, 1, &l);
        const GaugeSkins k = gauge_skin(m, &f, &s, 1, &l);
        gauge_beside(m, &s, &s, 1);
        LOOK(f.at); LOOK(f.way); LOOK(f.uv); LOOK(f.tan); LOOK(l); LOOK(k);
        for (size_t i = 0; i < l.n; i++) if (!*l.p[i].check || !*l.p[i].message) give_up("a finding with no words");
    }
    mem_close(m);
    return 0;
}
