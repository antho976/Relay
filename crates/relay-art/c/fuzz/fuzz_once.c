// What of a figure lies on the shelf by itself: the marks of its skin, a clip of it, and what its clips make of its hair (its strips: fuzz_strips.c).
// The first byte says which. What is changed at random is now and then one that is well, as the part itself writes it.
#include "fig/kept.h"
#include "dress/swung.h"
#include "fig/swayed.h"
#include "fuzz/fuzz.h"
#include "hide/hide.h"

static const char *const BONES[2] = {"root", "head"};
static Figure stood(Mem *m) {
    Figure f = {.name = "SK_A"};
    for (size_t i = 0; i < 2; i++) PUSH(m, f.joints, ((Joint){.name = BONES[i], .parent = i ? 0 : NO_BONE}));
    Clip c = {.name = "Idle", .fps = 30.f};
    for (int k = 0; k < 2; k++) { Pose p = {0}; for (int i = 0; i < 2; i++) PUSH(m, p, (Trs){0}); PUSH(m, c.frames, p); }
    PUSH(m, f.clips, c);
    PUSH(m, f.grooms, NULL);
    return f;
}
static void well(Mem *m, uint8_t which, Bytes *to) {
    const Figure f = stood(m);
    if (which == 0) {
        HideMarks h = {.side = 0.01f, .s = 1.f};
        PUSH(m, h.bits, ((HideBit){.line = HIDE_LINE_FOLD, .b = {{0.01f, 0.f, 0.f}}, .wide = {0.001f, 0.001f}, .long_ = 0.01f}));
        PUSH(m, h.dots, ((HideDot){.spot = HIDE_SPOT_MOLE, .up = {{0.f, 0.f, 1.f}}, .way = {{1.f, 0.f, 0.f}}, .long_ = 1.f, .r = 0.001f}));
        for (int i = 0; i < 2; i++) PUSH(m, h.skin, (MarkedHere){0});
        hide_marks_pack(m, to, &h);
    } else if (which == 1) fig_clip_keep(m, to, &(FigClipOf){&f, f.clips.p});
    else if (which == 3) fig_thin_keep(m, to, &f);
    else {
        FigSwayed s = {0};
        Pose p = {0};
        Poses all = {0};
        Hangs none = {0};
        PUSH(m, s.joints, ((Joint){.name = "hair_1", .parent = 1}));
        PUSH(m, p, (Trs){0});
        for (int k = 0; k < 2; k++) PUSH(m, all, p);
        PUSH(m, s.clips, all);
        PUSH(m, s.swung, ((struct Swung){.of = "hair", .bones = 1}));
        PUSH(m, none, (Hang){0});
        PUSH(m, s.hang, none);
        fig_swayed_keep(m, to, &s);
    }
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
    return LLVMFuzzerMutate(p, n, most_);
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (!n) return 0;
    Mem m;
    mem_open(&m);
    const Bytes b = {(uint8_t *)(uintptr_t)(p + 1), n - 1, n - 1};
    const Figure f = stood(&m);
    if (p[0] % 4 == 0) {
        HideMarks h;
        if (hide_marks_unpack(&m, &b, 2, 1, &h)) {
            V3s at = {0}, up = {0};
            for (int i = 0; i < 8; i++) { PUSH(&m, at, v3((float)i * 0.003f, 0.f, 0.f)); PUSH(&m, up, v3(0.f, 0.f, 1.f)); }
            float said[8][MARKED_SAYS];
            hide_run(&h, at, up, 0.001f, said);
            fuzz_look(said, sizeof said);
            LOOK(h.skin);
            hide_marks_done(&h);
        }
    } else if (p[0] % 4 == 3) {
        Figure less;
        if (fig_thin_kept(&m, &b, &f, &less)) { LOOK(less.mesh.at); LOOK(less.mesh.corners); LOOK(less.skin); for (size_t i = 0; i < less.morphs.n; i++) LOOK(less.morphs.p[i].moves); }
    } else if (p[0] % 4 == 1) {
        Clip c;
        if (fig_clip_kept(&m, &b, &f, &c)) { fuzz_look(c.name, strlen(c.name)); for (size_t i = 0; i < c.frames.n; i++) LOOK(c.frames.p[i]); }
    } else {
        FigSwayed s;
        if (fig_swayed_kept(&m, &b, &f, &s)) { for (size_t i = 0; i < s.joints.n; i++) fuzz_look(s.joints.p[i].name, strlen(s.joints.p[i].name)); for (size_t i = 0; i < s.hang.n; i++) LOOK(s.hang.p[i]); }
    }
    mem_close(&m);
    return 0;
}
