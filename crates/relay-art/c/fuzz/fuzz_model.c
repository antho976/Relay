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
        Mesh body;
        why = adopt_body(&m, a, &(AdoptAsk){.path = "x", .up = "z", .front = "-y", .loose = .01}, 1, &body, NULL);
        if (why && !*why) give_up("refused without a reason");
        // Its light takes seconds whatever the file: of a few only.
        uint8_t few = 0;
        for (size_t i = 0; i < n; i++) few = (uint8_t)(few * 31 + p[i]);
        if (few < 6) (void)adopt_lit(a, 1);
        for (int k = 0; k < 9; k++) {
            AdoptSpot s;
            adopt_spot(a, v3((float)(k % 3) / 2.f, (float)(k / 3) / 2.f, .5f), 1.f, v3(0.f, 0.f, 0.f), &s);
            const V3 c = add(add(adopt_color(a, &s, .01f, 1.f), adopt_lean(a, &s, 0.f)), add(adopt_glow(a, &s, 0.f), adopt_orm(a, &s, 0.f)));
            if (!isfinite(dot(c, c))) give_up("a look that is no number");
        }
        pthread_mutex_destroy(a->lock);
    }
    mem_close(&m);
    return 0;
}
