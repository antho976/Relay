#include "world/cutter.h"
#include "solid/body.h"

bool cutter_cut(Mem *m, const Mesh *of, const Mesh *with, bool keep, Mesh *out) {
    Mem own; Body a, b; Mesh o; bool ok;
    mem_open(&own);
    Shop *s = shop_open(&own, 1);
    *out = (Mesh){0};
    ok = !shop_body(s, of, false, "a part", &a) && !shop_body(s, with, true, "a break", &b);
    if (ok) {
        a = shop_mix(s, a, b, keep ? BODY_KEEP : BODY_CUT);
        if (!shop_empty(s, a) && (ok = !shop_mesh(s, &own, a, &o))) *out = mesh_copy(m, &o);
    }
    shop_close(s);
    mem_close(&own);
    return ok;
}
