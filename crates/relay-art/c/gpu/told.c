// What a picture of c/render is made of, as the plain lists the graphics card is told (gpu.h). What is private to a file is told there: a
// cover, water and fine tiles (render/cover.c, water.c, fine.c), a wide view's air (render/far.c), effects (fx/glow.c). Here the rest.
#include "stuff/said.h"
#include "gpu/told.h"
#include "fluid/four.h"
#include "render/cover.h"
#include "render/fine.h"
#include "render/volume_in.h"

static bool cover(void *of, Mem *m, const Cover *c, GpuCover *out) { (void)of; return laid_cover_told(m, c, out); }
static bool water(void *of, Mem *m, const Water *w, GpuWater *out) { (void)of; return laid_water_told(m, w, out); }
static bool grain(void *of, const GrainAt *g, GpuGrain *out) { (void)of; return fine_told(g, out); }
static bool tile(void *of, uint32_t number, GpuFine *out) { return fine_tile_told(of, number, out); }
GpuOpens gpu_opens(GrainShelf *shelf) { return (GpuOpens){shelf, cover, water, grain, tile}; }

static GpuPlaces places(const AirRoom *r) { return (GpuPlaces){{r->n[0], r->n[1], r->n[2]}, r->lo, r->per}; }
const GpuAir *gpu_told_air(Mem *m, const Air *a) {
    if (!a || volume_empty(a)) return NULL;
    LIST(GpuAir, Airs); LIST(GpuCloud, Clouds);
    Airs o = {0};
    Clouds clouds = {0};
    for (size_t i = 0; i < a->hung.n; i++) {
        const AirHung *h = &a->hung.p[i];
        Ids fire = {0};
        if (h->fire) fire = flame_words(m, h->fire);
        PUSH(m, clouds, (GpuCloud){&h->puff, h->soft.p, {h->soft_n[0], h->soft_n[1], h->soft_n[2]}, h->lo, h->hi, h->step, places(&h->eye), places(&h->lamps), h->fire ? h->light : SIZE_MAX, fire.p, fire.n});
    }
    PUSH(m, o, (GpuAir){.haze = a->hazy ? &a->haze : NULL, .clouds = clouds.p, .n = clouds.n, .stir = a->stir->v, .stirs = STIR_ALL, .fine = a->fine, .rounds = haze_rounds(a)});
    if (a->hazy) o.p->places = places(&a->lamps);
    return o.p;
}

/// A strand's own colour in one word: the root of each part in ten bits, all ones where it has none.
static uint32_t tone(const MaybeV3 *own) {
    uint32_t o = 0;
    if (!own->is) return UINT32_MAX;
    for (int k = 0; k < 3; k++) o |= (uint32_t)roundf(sqrtf(withinf(own->at.c[k], 0.f, 1.f)) * 1023.f) << (10 * k);
    return o;
}
const GpuHair *gpu_told_hair(Mem *m, const Hair *h, HairParts parts) {
    LIST(GpuHair, Hairs); LIST(GpuHairKind, Kinds);
    typedef struct { uint32_t v[4]; } Four;
    LIST(Four, Fours);
    Hairs o = {0};
    Kinds kinds = {0};
    Fours own = {0};
    SIZED(m, own, h->own.n);
    for (size_t i = 0; i < own.n; i++) {
        const HairOwn *s = &h->own.p[i];
        own.p[i] = (Four){{(s->groom & 0xffff) | (uint32_t)s->tint.streak << 16 | (uint32_t)roundf(withinf(s->tint.gray, 0.f, 1.f) * 255.f) << 17, 0, tone(&s->tint.own), tone(&s->tint.tip)}};
        memcpy(&own.p[i].v[1], &s->tint.bright, 4);
    }
    for (size_t i = 0; i < h->kinds.n; i++) {
        const HairKind *k = &h->kinds.p[i];
        const HairLook *l = &k->look;
        LIST(Cell4, Table);
        Table table = {0};
        SIZED(m, table, HAIR_SPREADS);
        for (size_t j = 0; j < table.n; j++) { const Spread *s = &k->table[j]; table.p[j] = (Cell4){{s->on, s->back, s->far, s->far_wide}}; }
        uint32_t has = (uint32_t)l->root.is | (uint32_t)l->tip.is << 1 | (uint32_t)l->streak.is << 2 | (uint32_t)l->glow.is << 3;
        V3 none = v3(0.f, 0.f, 0.f), c[5] = {l->color, l->root.is ? l->root.at : none, l->tip.is ? l->tip.at : none, l->streak.is ? l->streak.at : none, l->glow.is ? l->glow.at : none};
        const float x[5] = {(float)has, 1.f - 0.55f * l->wet, k->lobes.s, k->darkens, l->glow.is ? l->glows : 0.f};
        GpuHairKind a = {.table = table.p, .many = table.n};
        for (int j = 0; j < 5; j++) { memcpy(a.numbers + 4 * j, c[j].c, 12); a.numbers[4 * j + 3] = x[j]; }
        for (int j = 0; j < 4; j++) a.numbers[20 + j] = k->lobes.v[j].v;
        a.numbers[24] = k->lobes.glance;
        a.numbers[25] = l->banded;
        PUSH(m, kinds, a);
    }
    PUSH(m, o, (GpuHair){.parts = parts.p, .n = parts.n, .own = own.n ? &own.p[0].v : NULL, .strands = own.n, .kinds = kinds.p, .n_kinds = kinds.n, .named = h->named.p, .n_named = h->named.n,
        .lo = h->grid.lo, .cell = h->grid.cell, .cells = {h->grid.n[0], h->grid.n[1], h->grid.n[2]}, .at = h->grid.at.p, .n_at = h->grid.at.n, .open = h->grid.open.p, .n_open = h->grid.open.n});
    return o.p;
}
