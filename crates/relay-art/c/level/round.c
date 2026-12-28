// src/render/around.rs in C, what of it knows a clip.
#include "level/round.h"
#include "motion/move.h"

typedef struct { Pose at; float fps, from; bool round; } Borne_;

Xf level_carried(const void *of, float t) {
    const Borne_ *c = of;
    const size_t last = c->at.n - 1, lap = last ? last : 1;
    float k = (c->from + t) * c->fps;
    if (c->round && k > (float)last) { k = fmodf(k, (float)lap); if (k < 0.f) k += (float)lap; }
    else k = withinf(k, 0.f, (float)last);
    size_t i = place((double)k);
    if (i > last) i = last;
    const Trs x = trs_mix(&c->at.p[i], &c->at.p[i + 1 < last ? i + 1 : last], k - (float)i);
    return trs_xf(&x);
}
LevelRounds level_round(Mem *m, const void *of, const Xf *put, float from, const Box3s *there, unsigned threads) {
    const Clip *c = of;
    const Stage *s = stage_of(c);
    LevelRounds out = {0};
    for (size_t i = 0; i < s->things.n; i++) {
        const StageThing *t = s->things.p[i];
        const Box3 box = around_box(&t->mesh.at, put);
        bool had = false;
        for (size_t k = 0; k < there->n && !had; k++) had = around_same(&box, &there->p[k]);
        if (had) continue;
        const bool water = !strcmp(t->name, "the water");
        LevelRound r = {.name = t->name, .mesh = around_mesh(m, &t->mesh, threads), .color = water ? v3(0.05f, 0.13f, 0.2f) : v3(0.30f, 0.29f, 0.275f), .rough = water ? 0.08f : 0.8f};
        for (size_t k = 0; k < c->props.n; k++) {
            const Prop *p = &c->props.p[k];
            if (p->thing != i || !p->at.n) continue;
            size_t cap = 0;
            Borne_ *b = mem_grow(m, NULL, &cap, 1, sizeof *b);
            *b = (Borne_){.at = p->at, .fps = c->fps, .from = from, .round = clip_round(c)};
            r.carried = b;
            break;
        }
        PUSH(m, out, r);
    }
    return out;
}
