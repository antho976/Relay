// Of what lies on the shelf: a body whose hand holds a thing, in armour (fuzz_held.h), a clip of it, what its clothes
// needed mended, and all of it finished. The first byte says
// which. What comes back is used as the program does, which looks at no place again. What is changed at random is now and then one that is well.
#include "dress/mend.h"
#include "fig/mends.h"
#include "fuzz/fuzz_held.h"

enum { FEW = 1 };                                                           // digits: the fewer, the more of the bytes say something
static FigMended mended_well(Mem *m, const Figure *f) {
    FigMended d = {0};
    Morph fold = {.name = MEND_NAME "1"};
    Morphs of = {0};
    Floats much = {0};
    FloatsList each = {0};
    Ids gone = {0};
    PUSH(m, fold.moves, ((Move){2, v3(0.f, .01f, 0.f)}));
    PUSH(m, d.is.shapes, fold);
    PUSH(m, of, fold);
    PUSH(m, d.is.lods, of);
    PUSH(m, much, .5f);
    for (int i = 0; i < 2; i++) PUSH(m, each, much);
    for (size_t i = 0; i < f->clips.n; i++) PUSH(m, d.is.amounts, each);
    for (uint32_t i = 0; i < 2; i++) PUSH(m, gone, i * 3);
    for (int i = 0; i < 2; i++) PUSH(m, d.is.gone, gone);
    return d;
}
static void well(Mem *m, uint8_t which, Bytes *to) {
    const Figure f = held_all(m, FEW);
    if (which == 0) { if (!fig_body_keep(m, to, &f)) give_up("a sound body is not kept"); }
    else if (which == 1) { if (!fig_clip_keep(m, to, &(FigClipOf){&f, f.clips.p})) give_up("a sound clip is not kept"); }
    else if (which == 3) { Figure less = f; less.clips.n = 0; const FigAll all = {.is = (struct Figure *)(uintptr_t)&f, .lods = &less, .many = 1}; const FigNotes none = {0}; if (!fig_keep(m, to, &all, &none)) give_up("a sound figure is not kept"); }
    else { const FigMended d = mended_well(m, &f); fig_mended_keep(m, to, &d); }
}
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) {
    if (!n || seed % 61 == 0) {
        Mem m;
        mem_open(&m);
        Bytes b = {0};
        const uint8_t which = (uint8_t)(seed / 61 % 4);
        bytes_put(&m, &b, &which, 1);
        well(&m, which, &b);
        if (b.n <= most_) { copy(p, b.p, b.n); n = b.n; }
        mem_close(&m);
        if (n && seed % 3) return n;
    }
    // A place, or how many: eight bytes, or four, that are a small number, made another one. Of itself it meets one in some thousand changes.
    if (n > 16 && seed % 3) {
        const size_t wide = seed >> 2 & 1 ? 8 : 4;
        size_t at = 1 + (seed >> 8) % (n - wide - 1);
        for (size_t i = 0; i < 400; i++, at = at + 1 < n - wide ? at + 1 : 1) { uint64_t x = 0; memcpy(&x, p + at, wide); if (x < 300) { x = seed >> 3 & 1 ? x + 1 : seed >> 4 & 1 ? (seed >> 5 & 7) : 1u << (seed >> 5 & 31); memcpy(p + at, &x, wide); return n; } }
    }
    return LLVMFuzzerMutate(p, n, most_);
}
static void used(Mem *m, const Figure *f, const Clip *c) {
    for (size_t j = 0; j < c->props.n; j++) for (size_t l = 0; l < c->props.p[j].by.n; l++) { const Hold *h = c->props.p[j].by.p[l].by; if (h && h->hand) held_hand(m, f, h->hand); }
    Off o;
    for (size_t i = 0; c->stage && i <= c->stage->things.n; i++) { (void)stage_from(c->stage, i, v3(0.f, 0.f, 1.f), 1.f, &o); const char *s = stage_name(c->stage, i); fuzz_look(s, strlen(s)); }
}
static void all_of_it(Mem *m, const Figure *f) {
    for (size_t i = 0; i < f->holds.n; i++) if (f->holds.p[i]->hand) held_hand(m, f, f->holds.p[i]->hand);
    for (size_t i = 0; i < f->clips.n; i++) used(m, f, &f->clips.p[i]);
    const Pose g = rig_stands(m, f);
    for (size_t i = 0; i < f->slides.n; i++) harness_put(&f->slides.p[i], g, g);
    for (size_t i = 0; i < f->slides.n; i++) for (size_t k = 0; f->slides.p[i].more && k < f->slides.p[i].more->laps.n; k++) { LapUnder u; (void)slip_new(m, &f->slides.p[i].more->laps.p[k], v3(0.f, 0.f, 0.f), &u); }
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (!n) return 0;
    Mem m;
    mem_open(&m);
    const Bytes b = {(uint8_t *)(uintptr_t)(p + 1), n - 1, n - 1};
    Figure f = {0};
    if (p[0] % 4 == 0) {
        if (fig_body_kept(&m, b.p, b.n, &f)) all_of_it(&m, &f);
    } else if (p[0] % 4 == 1) {
        Clip c;
        f = held_all(&m, FEW);
        if (fig_clip_kept(&m, &b, &f, &c)) used(&m, &f, &c);
    } else if (p[0] % 4 == 3) {
        FigAll all; FigNotes unmade = {0};
        if (fig_kept(&m, b.p, b.n, &all, &unmade)) { all_of_it(&m, all.is); for (size_t i = 0; i < all.many; i++) all_of_it(&m, &all.lods[i]); }
    } else {
        FigMended d;
        f = held_all(&m, FEW);
        Figure less = f;
        if (fig_mended_kept(&m, b.p, b.n, f.mesh.at.n, &d)) {
            // As fig/made.c asks before it takes one for this body (mended_before).
            bool fits = true;
            for (size_t i = 0; i < d.is.lods.n && i < 1; i++) for (size_t k = 0; k < d.is.lods.p[i].n; k++) for (size_t j = 0; j < d.is.lods.p[i].p[k].moves.n; j++) fits &= d.is.lods.p[i].p[k].moves.p[j].v < less.mesh.at.n;
            if (fits) mend_onto(&m, &d.is, &f, &less, 1);
        }
    }
    mem_close(&m);
    return 0;
}
