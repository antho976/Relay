// A model a recipe reads: `solid.file`'s .glb, and an .stl (model/import.c), and `solid.adopt`'s with its pictures (c/adopt).
#define OWN_CHANGES
#include "fuzz/fuzz_file.h"
#include "model/model.h"
#include "adopt/in.h"
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) { return file_changed(p, n, most_, seed); }
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    Imported o = {0};
    Why why = import_glb(&m, p, n, (Named){"x", 1}, &o);
    if (why && !*why) give_up("refused without a reason");
    if (!why) for (size_t i = 0; i < o.mesh.corners.n; i++) if (o.mesh.corners.p[i] >= o.mesh.at.n) give_up("a corner past the points");
    V3s at = {0};
    Facings f = {0};
    why = import_stl(&m, p, n, &at, &f);
    if (why && !*why) give_up("refused without a reason");
    if (!why && f.n != at.n) give_up("not a way for each corner");
    why = NULL;
    const AdoptFile *a = adopt_read(&m, p, n, "x", 1, &why);
    if (!a && (!why || !*why)) give_up("refused without a reason");
    if (a) {
        // Asked in one of many ways, by what the file is; its light takes seconds and a skin made anew ten, whatever the file: of a few only.
        uint8_t few = 0;
        for (size_t i = 0; i < n; i++) few = (uint8_t)(few * 31 + p[i]);
        static const char *const WAYS[] = {"z", "y", "x", "-y", "-x", "-z"};
        const AdoptAsk ask = {.path = "x", .up = WAYS[few % 6], .front = WAYS[few % 5], .loose = few % 3 ? .01 : 0., .height = few % 4 ? 0. : 1.8, .size = few % 7 ? 0. : .3, .skin = few == 7 || few == 12 ? 1 : 0, .cell = few == 7 ? .25 : 0., .only = few % 9 ? NULL : "Wood"};
        Mesh body;
        why = adopt_body(&m, a, &ask, 1, &body, NULL);
        if (why && !*why) give_up("refused without a reason");
        if (!why && (why = mesh_wrong(&body))) give_up(why);
        if (few < 6) (void)adopt_lit(a, 1);
        V3 has[ADOPT_COLOURS];
        float shares[ADOPT_COLOURS];
        const size_t many = adopt_colours(a, few < 6 ? 1.f : 0.f, has, shares);
        for (size_t i = 0; i < many; i++) if (!isfinite(dot(has[i], has[i])) || !isfinite(shares[i])) give_up("a colour that is no number");
        const AdoptLook look = adopt_look(a);
        if (!isfinite(dot(look.color, look.color)) || !isfinite(look.rough) || !isfinite(look.metal)) give_up("a mean look that is no number");
        for (int k = 0; k < 9; k++) {
            AdoptSpot s;
            adopt_spot(a, v3((float)(k % 3) / 2.f, (float)(k / 3) / 2.f, .5f), 1.f, v3(0.f, 0.f, 0.f), &s);
            const V3 c = add(add(adopt_color(a, &s, .01f, 1.f), adopt_lean(a, &s, .1f)), add(adopt_glow(a, &s, 3.f), adopt_orm(a, &s, 0.f)));
            if (!isfinite(dot(c, c))) give_up("a look that is no number");
        }
        pthread_mutex_destroy(a->lock);
    }
    mem_close(&m);
    return 0;
}
