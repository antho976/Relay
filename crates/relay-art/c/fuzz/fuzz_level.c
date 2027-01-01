// A whole level as it lies on the shelf: what stands in it, what was strewn and sprayed, and what was thrown on all that (level/level.c, which reads it for itself alone).
// What is changed at random is now and then one that is well, as the part itself writes it.
#include "level/level.c"
#include "fuzz/fuzz.h"
static Bytes lies_;
/// In place of paint/shelf.c's (run.sh lets the first of two be the one).
bool shelf_get(Mem *m, const Shelf *s, const char *kind, const ShelfKey *key, Bytes *out) { (void)s; (void)kind; (void)key; *out = (Bytes){0}; bytes_put(m, out, lies_.p, lies_.n); return true; }
static Text say(const char *s) { return (Text){s, strlen(s)}; }
static void well(Mem *m, Bytes *to) {
    LevelAll l = {0};
    RPlaced one = {.mesh = say("SM_A"), .kind = say("mesh"), .span = {.file = say("a.star"), .line = 2, .col = 1}, .props = {.kind = JSON_OBJECT}};
    PUSH(m, l.placed, one);
    PlaceStrewn s = {.mesh = say("SM_B")};
    PUSH(m, s.twins, ((__typeof__(*s.twins.p)){0}));
    PUSH(m, l.of.strewn, s);
    PUSH(m, l.of.said, say("{}"));
    PUSH(m, l.of.spray, ((PlaceSpray){.r = 1.f, .much = 1.f}));
    DecalLot d = {.sheet = say("T_Rust")};
    PUSH(m, d.laid, ((DecalLaid){.wide = 1.f, .tall = 1.f, .deep = .1f}));
    for (int i = 0; i < 3; i++) { PUSH(m, d.at, v3((float)(i % 2), (float)(i / 2), 0.f)); PUSH(m, d.normal, v3(0.f, 0.f, 1.f)); PUSH(m, d.uv, ((V2){{(float)(i % 2), (float)(i / 2)}})); }
    PUSH(m, l.marks, d);
    Io o = {.m = m, .to = to, .ok = true};
    level_io(&o, &l);
}
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) {
    if (!n || seed % 61 == 0) {
        Mem m;
        mem_open(&m);
        Bytes b = {0};
        well(&m, &b);
        if (b.n <= most_) { copy(p, b.p, b.n); n = b.n; }
        mem_close(&m);
        if (n && seed % 3) return n;
    }
    return LLVMFuzzerMutate(p, n, most_);
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    const Shelf shelf = {.dir = "nowhere"};
    LevelAll l = {0};
    lies_ = (Bytes){(uint8_t *)(uintptr_t)p, n, n};
    if (lies(&m, &shelf, (const uint8_t[32]){0}, &l)) {
        const Text made[2] = {say("SM_A"), say("SM_B")};
        const LevelItems is = level_items(&m, made, 2, &l);
        for (size_t i = 0; i < is.n; i++) if (is.p[i].which >= 2) give_up("a level has what was not made");
        for (size_t i = 0; i < l.of.strewn.n; i++) LOOK(l.of.strewn.p[i].twins);
        for (size_t i = 0; i < l.marks.n; i++) { const Mesh x = decal_skin(&m, &l.marks.p[i], .5, .001f); LOOK(x.at); LOOK(x.corners); LOOK(l.marks.p[i].laid); }
        const LevelAll two = again(&m, &l);
        if (two.placed.n != l.placed.n || two.marks.n != l.marks.n) give_up("a level kept is another");
    }
    mem_close(&m);
    return 0;
}
