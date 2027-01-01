// The pictures of one set of a sheet as they lie on the shelf with where each corner is on them (paint/apply.c, which reads them for itself alone), and as they are
// read again by who shows them. What is changed at random is now and then one that is well, as the part itself writes it.
#include "paint/apply.c"
#include "fuzz/fuzz.h"
enum { CORNERS = 6, LONG = 8 };
static Bytes lies_;
/// In place of paint/shelf.c's (run.sh lets the first of two be the one).
bool shelf_get(Mem *m, const Shelf *s, const char *kind, const ShelfKey *key, Bytes *out) { (void)s; (void)kind; (void)key; *out = (Bytes){0}; bytes_put(m, out, lies_.p, lies_.n); return true; }
static Bytes *wrote;
static Mem *in_;
void shelf_put(Shelf *s, const char *kind, const ShelfKey *key, const Bytes *b) { (void)s; (void)kind; (void)key; if (wrote) bytes_put(in_, wrote, b->p, b->n); }
static void well(Mem *m, Bytes *to) {
    Set s = {0};
    uint8_t px[LONG * LONG * 3];
    for (size_t i = 0; i < sizeof px; i++) px[i] = (uint8_t)(i * 5);
    for (size_t i = 0; i < CORNERS; i++) { PUSH(m, s.uv, ((V2){{(float)(i % 2), (float)(i / 3)}})); PUSH(m, s.tangent, ((V4){{1.f, 0.f, 0.f, 1.f}})); }
    s.maps.said = (Said){.size = LONG, .pieces = 1, .has_high = true, .flaws = "one"};
    PUSH(m, s.maps.said.notes, "a note");
    for (uint32_t i = 0; i < 3; i++) { Bytes b = {0}; Wrong w; if (!png_write(m, &(PngAsk){.wide = LONG, .high = LONG, .kind = PNG_RGB, .bits = 8}, px, sizeof px, &b, &w)) give_up(w.why); PUSH(m, s.maps.files, ((Pic){.is = i, .png = b})); }
    Shelf shelf = {.dir = "nowhere"};
    wrote = to; in_ = m;
    set_write(&shelf, &s);
    wrote = NULL;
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
    Mem m, own;
    mem_open(&m);
    mem_open(&own);
    const Shelf shelf = {.dir = "nowhere"};
    const Sheet t = {.size = LONG};
    Set s = {0};
    lies_ = (Bytes){(uint8_t *)(uintptr_t)p, n, n};
    if (set_read(&m, &own, &shelf, &t, CORNERS, &s)) {
        LOOK(s.uv); LOOK(s.tangent);
        for (size_t i = 0; i < s.maps.said.notes.n; i++) fuzz_look(s.maps.said.notes.p[i], strlen(s.maps.said.notes.p[i]));
        for (size_t i = 0; i < s.maps.files.n; i++) { Png o; Wrong w; const Bytes *b = &s.maps.files.p[i].png; if (png_rgba(&m, b->p, b->n, &o, &w)) LOOK(o.px); const V3s fine = paint_fine(&m, *b); LOOK(fine); const Bytes turned = paint_green_down(&m, *b); LOOK(turned); }
    }
    mem_close(&own);
    mem_close(&m);
    return 0;
}
