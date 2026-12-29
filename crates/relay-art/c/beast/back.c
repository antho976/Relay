// The back of an animal measured, for what it carries: cut across from its shoulders to its hips, how far out the skin is all round each cut.
#include "beast/work.h"
#include "beast/back.h"
#include <math.h>
#include <string.h>

/// From inside out to where the skin is, over the belly of the coat and all.
static float out_to(const FleshField *f, V3 from, V3 way, float most) {
    const float step = 0.012f;
    float in = 0.f;
    for (float d = step; d < most; d += step) {
        if (flesh_at(f, add(from, mul(way, d))) < 0.f) { in = d; continue; }
        float a = in, b = d;
        for (int i = 0; i < 9; i++) { const float c = (a + b) / 2.f; if (flesh_at(f, add(from, mul(way, c))) < 0.f) a = c; else b = c; }
        return b;
    }
    return most;
}
bool beast_back_of(Mem *m, const RBeastRecipe *r, unsigned threads, TackBack *out, const char **why) {
    BeastPlan p;
    FleshField f;
    if (!beast_plan(m, r, &p, why)) return false;
    if (!plan_four(&p)) { *why = rig_words(m, "a %s goes on two legs: a saddle lies on a back between four", p.kind->name); return false; }
    if (p.kind->cover == HIDE_SLICK || p.kind->cover == HIDE_PLATED || p.kind->cover == HIDE_SHELLED) { *why = rig_words(m, "no girth goes round a %s, whose legs stand out from its sides: a saddle is for a beast that stands over its feet", p.kind->name); return false; }
    if (!beast_flesh_as(m, &p, r, threads, &f, why)) return false;
    const float size = (float)r->height, from = p.fore[1].c[0] * 0.72f, to = p.hind[0].c[0] + 0.02f;
    TackBack b = {.y0 = -from, .step = (from - to) / (float)(TACK_LONG - 1), .high = 1.f};
    for (int i = 0; i < TACK_LONG; i++) {
        const float ahead = from - b.step * (float)i;
        // The middle of the trunk there, as its table has it.
        size_t k = 1;
        while (k + 1 < p.trunk.n && AT(p.trunk, k).c[0] < ahead) k++;
        const float *a = AT(p.trunk, k - 1).c, *c = AT(p.trunk, k).c, x = withinf((ahead - a[0]) / mostf(c[0] - a[0], 1e-5f), 0.f, 1.f);
        b.mid[i] = a[1] + (c[1] - a[1]) * x;
        for (int j = 0; j <= TACK_ROUND; j++) { const float w = PI_F * (float)j / (float)TACK_ROUND; b.r[i][j] = out_to(&f, aside(ahead, b.mid[i], 0.f), v3(j == TACK_ROUND ? 0.f : sinf(w), 0.f, cosf(w)), 1.1f); }
        // Where a leg goes off from it, on over the root of the leg as if there were none.
        const float wide = a[4] + (c[4] - a[4]) * x, under = a[3] + (c[3] - a[3]) * x;
        for (int j = TACK_ROUND / 2; j <= TACK_ROUND; j++) {
            const float w = PI_F * (float)j / (float)TACK_ROUND, s = sinf(w) / mostf(wide, 1e-4f), d = cosf(w) / mostf(under, 1e-4f);
            b.r[i][j] = leastf(b.r[i][j], 1.10f / sqrtf(s * s + d * d) + 0.02f);
        }
    }
    b.behind = -(p.fore[2].c[0] - p.fore_r.p[0].c[4] * 1.05f);
    b.legs = -mostf(p.hind[0].c[0] + 0.13f, p.hind[1].c[0] + 0.08f);
    // To its size.
    b.y0 *= size, b.step *= size, b.behind *= size, b.legs *= size, b.high = size;
    for (int i = 0; i < TACK_LONG; i++) { b.mid[i] *= size; for (int j = 0; j <= TACK_ROUND; j++) b.r[i][j] *= size; }
    *out = b;
    return true;
}
const char *beast_bone_under(Mem *m, const RBeastRecipe *r, float y) {
    BeastPlan p;
    const char *why, *best = NULL;
    if (!beast_plan(m, r, &p, &why)) return NULL;
    // The last of the back that is not ahead of it.
    for (size_t i = 0; i < p.back.n; i++) { const BackAt *b = &AT(p.back, i); if ((!strncmp(b->name, "spine", 5) || !strcmp(b->name, "pelvis")) && (!best || b->at.c[0] * (float)r->height <= -y + 0.02f)) best = b->name; }
    return best ? rig_words(m, "%s", best) : NULL;
}
bool beast_saddled(Mem *m, const RFigureRecipe *r, unsigned threads, BeastHide *hide, const char **why) {
    for (size_t i = 0; i < r->parts.n; i++) {
        const RSaddle *s = tack_of_shape(&r->parts.p[i].part.shape);
        if (!s) continue;
        size_t cap = 0;
        TackBack *b = mem_grow(m, NULL, &cap, 1, sizeof *b);
        if (!beast_back_of(m, &s->on, threads, b, why) || (*why = tack_lies(m, s, b, &hide->tack))) return false;
        hide->worn = tack_covers;
        return true;
    }
    return true;
}
