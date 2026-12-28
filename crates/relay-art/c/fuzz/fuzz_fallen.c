// A cloth that fell and a body made once, as they lie on the shelf (fuzz_kept.c has the first kinds). The first byte says which. What is changed at
// random is now and then one that is well, as the part itself writes it.
#include "cloth/make.h"
#include "human/human.h"
#include "fig/body.h"
#include "fig/fallen.h"
#include "fuzz/fuzz.h"
static ClothFallen square(Mem *m) {
    ClothFallen f = {0};
    ClothPattern *p = &f.pattern;
    ClothLine l = {.name = "hem", .closed = true};
    RideGrid g = {.n = {1, 1}};
    SlackLimb limb = {.leg = true};
    ClothRide *r = NULL;
    ClothSlack *s = NULL;
    size_t cap[2] = {0, 0};
    r = mem_grow(m, NULL, &cap[0], 1, sizeof *r);
    s = mem_grow(m, NULL, &cap[1], 1, sizeof *s);
    *r = (ClothRide){0};
    *s = (ClothSlack){.folds = 1., .seed = 3};
    for (uint32_t i = 0; i < 4; i++) {
        PUSH(m, p->at, d3(i % 2, i / 2, 0.));
        PUSH(m, l.v, i);
        PUSH(m, r->at, thin3(AT(p->at, i)));
        PUSH(m, r->on, ((__typeof__(*r->on.p)){.grid = 0}));
    }
    for (uint32_t t = 0; t < 2; t++) {
        PUSH(m, p->tris, ((Tri){{0, 1 + t, 3 - t}}));
        PUSH(m, r->tris, ((Tri){{0, 1 + t, 3 - t}}));
        PUSH(m, p->flat, ((__typeof__(*p->flat.p)){0}));
    }
    PUSH(m, p->held, 1u);
    PUSH(m, p->lines, l);
    PUSH(m, r->grids, g);
    PUSH(m, s->limbs, limb);
    p->ride = r;
    p->slack = s;
    PUSH(m, f.said.findings, ((__typeof__(*f.said.findings.p)){.message = "it moves", .fix = "time=5"}));
    return f;
}
static Human body(Mem *m) {
    Human h = {0};
    HumanGroup g = {0};
    HumanMove v = {.name = "smile"};
    for (uint32_t i = 0; i < 3; i++) {
        Shares s = {0};
        PUSH(m, s, ((Share){.bone = 0, .by = 1.f}));
        PUSH(m, g.at, v3((float)(i % 2), (float)(i / 2), 0.f));
        PUSH(m, g.up, v3(0.f, 0.f, 1.f));
        PUSH(m, v.by, v3(0.f, 0.f, 0.f));
        PUSH(m, g.hang, s);
    }
    PUSH(m, g.tris, ((Tri){{0, 1, 2}}));
    PUSH(m, g.mats, "Skin");
    PUSH(m, g.moves, v);
    PUSH(m, h.parts, g);
    PUSH(m, h.names, "root");
    return h;
}
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) {
    if (!n || seed % 61 == 0) {
        Mem m;
        mem_open(&m);
        Bytes b = {0};
        const uint8_t which = seed / 61 % 2;
        PUSH(&m, b, which);
        if (which) { const Human h = body(&m); fig_human_keep(&m, &b, &h); } else { const ClothFallen f = square(&m); fig_fall_keep(&m, &b, &f); }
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
    Bytes again = {0};
    if (p[0] % 2) {
        Human h;
        if (fig_human_kept(&m, (Bytes){(uint8_t *)(uintptr_t)(p + 1), n - 1, n - 1}, &h)) {
            for (size_t i = 0; i < h.parts.n; i++) { const HumanGroup *g = &AT(h.parts, i); LOOK(g->at); LOOK(g->tris); LOOK(g->up); LOOK(g->still); }
            if (!fig_human_keep(&m, &again, &h)) abort();
        }
    } else {
        ClothFallen f;
        if (fig_fall_kept(&m, p + 1, n - 1, &f)) { LOOK(f.pattern.at); LOOK(f.pattern.tris); LOOK(f.pattern.flat); if (!fig_fall_keep(&m, &again, &f)) abort(); }
    }
    LOOK(again);
    mem_close(&m);
    return 0;
}
