// An effect's sheet as it lies on the shelf (ask/sheet.c): the sum at a file's end is taken as right, as after a bug in what wrote it. What is taken is written
// again as it was, and each frame of its film is as long as who makes the film reads.
#include "fuzz/fuzz.h"
#include "effect/effect.h"
bool ask_sheet_in(Mem *m, const Bytes *b, EffectMade *e);
void ask_sheet_out(Mem *m, Bytes *b, const EffectMade *e);
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    EffectMade e;
    mem_open(&m);
    const Bytes b = {(uint8_t *)(uintptr_t)p, n, n};
    if (ask_sheet_in(&m, &b, &e)) {
        for (size_t i = 0; i < e.pictures.n; i++) { fuzz_look(e.pictures.p[i].end, strlen(e.pictures.p[i].end)); LOOK(e.pictures.p[i].png); }
        for (size_t i = 0; i < e.film.n; i++) fuzz_look(e.film.p[i].p, e.film_size[0] * e.film_size[1] * 3);
        fuzz_look(e.told.p, e.told.n);
        LOOK(e.preview);
        Bytes again = {0};
        ask_sheet_out(&m, &again, &e);
        if (again.n != n || memcmp(again.p, p, n)) give_up("a sheet written again is another");
    }
    mem_close(&m);
    return 0;
}
