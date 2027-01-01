// What lies on the shelf, as each part reads it back: the sum at its end is taken as right, as after a bug in what wrote it. The first byte says whose.
#define OWN_CHANGES
#include "fuzz/fuzz_file.h"
#define P_KINDS STAR_KINDS           // tex/field.h has another
#include "effect/keep.h"
#undef P_KINDS
#include "make/make.h"
#include "paint/again.h"
#include "paint/walk.h"
// As make/in.h has it, which has words that paint/again.h has too.
bool make_had(Mem *m, const Shelf *s, const ShelfKey *key, MakeFiles *out);
bool make_fine_had(Mem *m, const Shelf *s, const ShelfKey *key, Mesh *out);
static Bytes lies;
/// In place of paint/shelf.c's (run.sh lets the first of two be the one).
bool shelf_get(Mem *m, const Shelf *s, const char *kind, const ShelfKey *key, Bytes *out) { (void)s; (void)kind; (void)key; *out = (Bytes){0}; bytes_put(m, out, lies.p, lies.n); return true; }
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) { n = file_mutated(p, n, most_); if (seed % 4) file_mend(p, n); return n; }
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (!n) return 0;
    Mem m;
    mem_open(&m);
    Shelf shelf = {.dir = "nowhere"};
    ShelfKey key = {{0}};
    lies = (Bytes){(uint8_t *)(uintptr_t)(p + 1), n - 1, n - 1};
    if (p[0] % 4 == 3) {
        Mesh k;
        if (make_fine_had(&m, &shelf, &key, &k)) {
            LOOK(k.at); LOOK(k.corners); LOOK(k.from);
            for (size_t i = 0; i < k.layers.n; i++) { const Data *d = &k.layers.p[i].data; fuzz_look(k.layers.p[i].name, strlen(k.layers.p[i].name)); switch (d->kind) { case OF_F32: LOOK(d->f32); break; case OF_V2: LOOK(d->v2); break; case OF_V3: LOOK(d->v3); break; case OF_RGBA8: LOOK(d->rgba); break; default: LOOK(d->u32); } }
            // What was read is written as it was: all of it was understood.
            Bytes b = {0};
            Io o = {.m = &m, .to = &b, .ok = true};
            mesh_io(&o, &k);
            if (b.n != n - 1 || memcmp(b.p, p + 1, b.n)) give_up("a mesh read back is not as it was");
        }
    } else if (p[0] % 4 == 0) {
        MakeFiles f;
        if (make_had(&m, &shelf, &key, &f)) for (size_t i = 0; i < f.n; i++) { fuzz_look(f.p[i].name, strlen(f.p[i].name)); LOOK(f.p[i].b); }
    } else if (p[0] % 4 == 1) {
        EffectKeep k;
        effect_keep_open(&k, &shelf, 1 << 20);
        PlumeKeep keep = effect_keep(&k);
        Cloud c;
        if (keep.had_disk(keep.of, key.b, &m, &c)) { LOOK(c.thick); LOOK(c.heat); LOOK(c.blocks); keep.put(keep.of, key.b, &c);
            // As a ray does that goes through it.
            Cloud soft; const V3 hi = cloud_hi(&c);
            for (int i = 0; i <= 8; i++) { const V3 at = lerp(c.lo, hi, (float)i / 8.f); const float is[2] = {cloud_at(&c, at), cloud_hot(&c, at)}; fuzz_look(is, sizeof is); }
            if (cloud_softened(&m, &c, .5f, &soft)) LOOK(soft.thick); }
        effect_keep_close(&k);
    } else {
        Ids faces = {0};
        for (int i = 0; i < 64; i++) PUSH(&m, faces, i % 5 ? (uint32_t)i : UINT32_MAX);
        Painted *a = again_unpack(&(ShelfRead){p + 1, n - 1}, faces, 1);
        if (a) { LOOK(a->kinds); LOOK(a->from); LOOK(a->raw); for (size_t i = 0; i < a->notes.n; i++) fuzz_look(a->notes.p[i], strlen(a->notes.p[i]));
            Bytes b = {0};
            again_pack(&m, &b, a);
            Painted *c = again_unpack(&(ShelfRead){b.p, b.n}, faces, 1);
            if (!c || c->raw.n != a->raw.n || c->files.n != a->files.n || c->notes.n != a->notes.n) give_up("a sheet written again is not read");
            paint_done(c); paint_done(a); }
    }
    mem_close(&m);
    return 0;
}
