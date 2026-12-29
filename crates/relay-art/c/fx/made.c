// One effect made for one picture. The C of src/fx/mod.rs.
#include "fx/in.h"

float fx_phase(const FxNow *n) {
    // In steps far finer than a picture, so that a loop on it is the same number and not nearly so.
    return frest(roundf((n->time + n->ask->time) / n->ask->round * 65536.f) / 65536.f, 1.f);
}
float fx_off(const FxNow *n, size_t k) { return n->moments < 2 ? 0.f : n->open * ((float)k / (float)(n->moments - 1) - 0.5f); }
V3 fx_speed(const FxNow *n, size_t i) {
    if (!(n->open > 0.f) || n->moments < 2) return NOUGHT;
    V3 d = sub(AT(n->here[n->moments - 1].at, i), AT(n->here[0].at, i));
    return v3(d.c[0] / n->open, d.c[1] / n->open, d.c[2] / n->open);
}
V3 fx_to_eye(const FxNow *n, V3 p) {
    if (n->eye->flat) return n->eye->back;
    V3 d = sub(n->eye->at, p);
    float l = mostf(sqrtf(dot(d, d)), 1e-9f);
    return v3(d.c[0] / l, d.c[1] / l, d.c[2] / l);
}

bool fx_solid(Mem *mem, const FxNow *n, const float *offs, size_t many, FxSolid *out) { return fx_flies(n->ask->kind) ? fx_flying_solid(mem, n, offs, many, out) : fx_water_solid(mem, n, offs, many, out); }
FxGlow fx_made(Mem *mem, const FxNow *n) {
    const FxAsk *a = n->ask;
    if (a->kind == FX_SPLASH) return (FxGlow){.lines = fx_spray(mem, n), .open = n->open};
    if (fx_small(a->kind)) return (FxGlow){.lines = fx_flecks(mem, n), .open = n->open};
    FxGlow g = {0};
    float cast = 2.f;
    switch (a->kind) {
        case FX_ORB: g = fx_orb(mem, n); cast = 10.f; break;
        case FX_BEAM: g = fx_beam(mem, n); break;
        case FX_LIGHTNING: g = fx_lightning(mem, n); cast = 17.f; break;
        case FX_STREAM: g = fx_stream(mem, n); break;
        case FX_RING: g = fx_ring(mem, n); break;
        case FX_TRAIL: g = fx_trail(mem, n); break;
        case FX_SHIELD: g = fx_shield(mem, n); cast = 5.f; break;
        case FX_AURA: g = fx_aura(mem, n); break;
        case FX_FLAME: g = fx_flame(mem, n); cast = a->like.casts; break;
        case FX_EXPLOSION: g = fx_blast(mem, n); cast = 18.f; break;
        case FX_MUZZLE: g = fx_muzzle(mem, n); cast = 12.f; break;
        default: break;
    }
    float k = a->glow / n->exposure;
    // What is lit is no brighter for how bright its lights are.
    for (size_t i = 0; i < g.lines.n; i++) for (size_t j = 0; j < AT(g.lines, i).n; j++) {
        FxLine *l = &AT(AT(g.lines, i), j);
        if (l->hides == 0.f) for (int e = 0; e < 2; e++) l->c[e] = mul(l->c[e], k);
    }
    for (size_t i = 0; i < g.balls.n; i++) AT(g.balls, i).by *= k;
    for (size_t i = 0; i < g.mists.n; i++) AT(g.mists, i).glow *= k;
    for (size_t i = 0; i < g.fires.n; i++) AT(g.fires, i).c = mul(AT(g.fires, i).c, k);
    for (size_t i = 0; i < g.chars.n; i++) AT(g.chars, i).by *= k;
    // What is too bright to look at is shown no brighter than white; what it lights knows how bright it is.
    g.cast = a->light * cast;
    g.open = n->open;
    return g;
}
