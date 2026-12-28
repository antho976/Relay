// What lies on the shelf, as each part reads it back: the sum at its end is taken as right, as after a bug in what wrote it. The first byte says whose.
#include "fuzz/fuzz.h"
#define P_KINDS STAR_KINDS           // tex/field.h has another
#include "effect/keep.h"
#undef P_KINDS
#include "make/make.h"
#include "paint/again.h"
#include "world/course.h"
// As make/in.h has it, which has words that paint/again.h has too.
bool make_had(Mem *m, const Shelf *s, const ShelfKey *key, MakeFiles *out);
static Bytes lies;
/// In place of paint/shelf.c's (run.sh lets the first of two be the one).
bool shelf_get(Mem *m, const Shelf *s, const char *kind, const ShelfKey *key, Bytes *out) { (void)s; (void)kind; (void)key; *out = (Bytes){0}; bytes_put(m, out, lies.p, lies.n); return true; }
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (!n) return 0;
    Mem m;
    mem_open(&m);
    Shelf shelf = {.dir = "nowhere"};
    ShelfKey key = {{0}};
    lies = (Bytes){(uint8_t *)(uintptr_t)(p + 1), n - 1, n - 1};
    if (p[0] % 4 == 0) {
        MakeFiles f;
        if (make_had(&m, &shelf, &key, &f)) for (size_t i = 0; i < f.n; i++) { fuzz_look(f.p[i].name, strlen(f.p[i].name)); LOOK(f.p[i].b); }
    } else if (p[0] % 4 == 1) {
        EffectKeep k;
        effect_keep_open(&k, &shelf, 1 << 20);
        PlumeKeep keep = effect_keep(&k);
        Cloud c;
        if (keep.had_disk(keep.of, key.b, &m, &c)) { LOOK(c.thick); LOOK(c.heat); LOOK(c.blocks); keep.put(keep.of, key.b, &c); }
        effect_keep_close(&k);
    } else if (p[0] % 4 == 3) {
        Ground g;
        if (terra_unpack(&m, &(ShelfRead){p + 1, n - 1}, &g)) { LOOK(g.h); LOOK(g.flow); LOOK(g.soil); LOOK(g.rock); LOOK(g.wet); LOOK(g.way); LOOK(g.feet); LOOK(g.stones); for (size_t i = 0; i < g.lines.n; i++) LOOK(g.lines.p[i].p); for (size_t i = 0; i < g.stills.n; i++) LOOK(g.stills.p[i].rim); }
    } else {
        Ids faces = {0};
        for (int i = 0; i < 64; i++) PUSH(&m, faces, i % 5 ? (uint32_t)i : UINT32_MAX);
        Painted *a = again_unpack(&(ShelfRead){p + 1, n - 1}, faces, 1);
        if (a) { LOOK(a->kinds); LOOK(a->from); LOOK(a->raw); for (size_t i = 0; i < a->notes.n; i++) fuzz_look(a->notes.p[i], strlen(a->notes.p[i])); paint_done(a); }
    }
    mem_close(&m);
    return 0;
}
