// A .glb of a game's made whole for any program (c/others/abroad.c): it only ever reads what this tool wrote, but it takes a file apart and puts it together anew.
#include "fuzz/fuzz.h"
#include "others/abroad.h"
#include "probe/pack.h"
static void guess(Text name, float color[3], float *metal, float *rough, float *glass) { color[0] = color[1] = color[2] = name.n % 2 ? .5f : 1.f; *metal = 0.f; *rough = .5f; *glass = name.n % 3 ? 0.f : 1.f; }
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem own, *m = &own;
    mem_open(m);
    static const uint8_t PIC[] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    const AbroadSheet sheets[] = {{.material = "T_Wall", .metres = 2., .pic = {[ABROAD_COLOR] = {PIC, sizeof PIC}, [ABROAD_NORMAL] = {PIC, sizeof PIC}}}, {.material = "Marks", .over = true, .pic = {[ABROAD_COLOR] = {PIC, sizeof PIC}, [ABROAD_ORM] = {PIC, sizeof PIC}}}};
    Bytes b, c;
    const char *why = abroad_glb(m, p, n, sheets, 2, guess, &b);
    if (why) { if (!*why) give_up("refused without a reason"); }
    else {
        LOOK(b);
        if ((why = abroad_glb(m, b.p, b.n, sheets, 2, guess, &c))) give_up(why);      // what it made it takes again
    }
    mem_close(m);
    return 0;
}
