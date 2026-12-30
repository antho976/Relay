// A model as text or numbers that anybody's program wrote (c/others/brought.c): the first letter says which kind it is taken for, o p or s. What is read is a .glb that
// holds: every corner has its point. What lies beside it is the text itself again.
#include "fuzz/fuzz.h"
#include "others/brought.h"
#include "probe/probe.h"
typedef struct { const uint8_t *p; size_t n; } Same;
static const char *beside(void *of, Mem *m, const char *name, Bytes *out) {
    const Same *s = of;
    if (strlen(name) % 3 == 0) return "there is no such file";
    bytes_put(m, out, s->p, s->n);
    return NULL;
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (!n) return 0;
    Mem own, *m = &own;
    mem_open(m);
    Bytes b;
    ProbeFile f;
    const char *why = brought_glb(m, *p == 'p' ? "a.ply" : *p == 's' ? "a.stl" : "a.obj", p + 1, n - 1, (ProbeFrom){&(Same){p + 1, n - 1}, beside}, &b);
    if (why) { if (!*why) give_up("refused without a reason"); }
    else {
        if (!(why = probe_plain(m, &b, false))) why = probe_read(m, b.p, b.n, &f);
        // A file that is not one is never made. One of hulls alone (an object called UBX_) has nothing to be seen, rightly.
        if (why && !strstr(why, "more triangles") && !strstr(why, "no mesh in its scene")) give_up("what it made is not read");
        if (!why) { for (size_t t = 0; t < f.tris.n; t++) for (int k = 0; k < 3; k++) if (f.tris.p[t].v[k] >= f.at.n) give_up("a corner at no point"); LOOK(f.at); LOOK(f.uv); LOOK(f.color); }
    }
    mem_close(m);
    return 0;
}
