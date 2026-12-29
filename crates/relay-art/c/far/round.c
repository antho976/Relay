// Pictures from all sides: of a thing that stands (an impostor), and of one that turns to the eye and moves.
#include "far/in.h"
#include <float.h>

static float sheet_metres(const RStand *st, float metres_a_pixel, float least_) { return st->from.is ? (float)st->from.v : mostf(AFAR_EVEN * metres_a_pixel, least_); }
/// Where of a picture anything is, 0 to 1 each way, v up; the middle is always in it, by which the shaders tell its corners apart.
static void there(const AfarPics *p, const AfarShot *s, V2 *lo, V2 *hi) {
    uint32_t a[2] = {s->cell[0], s->cell[1]}, b[2] = {0, 0};
    for (uint32_t y = 0; y < s->cell[1]; y++) for (uint32_t x = 0; x < s->cell[0]; x++) {
        if (!AT(p->color, (size_t)(s->y + y) * p->side + s->x + x).c[3]) continue;
        const uint32_t v = s->cell[1] - 1 - y;
        if (x < a[0]) a[0] = x;
        if (x + 1 > b[0]) b[0] = x + 1;
        if (v < a[1]) a[1] = v;
        if (v + 1 > b[1]) b[1] = v + 1;
    }
    for (int k = 0; k < 2; k++) { lo->c[k] = leastf((float)a[k] / (float)s->cell[k], .49f); hi->c[k] = mostf((float)b[k] / (float)s->cell[k], .51f); }
}
static AfarCard card(const AfarPics *p, const AfarShot *s, V3 right, V3 up, float shift) {
    const float side = (float)p->side;
    AfarCard c = {.mid = s->mid, .right = right, .up = up, .half = {s->half[0], s->half[1]}, .shift = shift,
        .at = {{(float)s->x / side, 1.f - (float)(s->y + s->cell[1]) / side}}, .cell = {{(float)s->cell[0] / side, (float)s->cell[1] / side}}};
    there(p, s, &c.lo, &c.hi);
    return c;
}
static V3 middle(const Box3 *b) { return mul(add(b->lo, b->hi), .5f); }

Why afar_impostor(Mem *m, const SceneTables *tables, const RStand *st, const AfarThing *of, const char *material, unsigned threads, Mesh *mesh, Maps *maps, AfarFacts *f) {
    Mem own;
    mem_open(&own);
    const uint32_t n = st->views, cell = st->size / n / 4 * 4;
    AfarPuts one = {0};
    PUSH(&own, one, ((AfarPut){of, xf_none()}));
    const AfarScene *scene = afar_scene(&own, tables, one, threads);
    const V3 mid = middle(&scene->box);
    float reach = 0.f;
    for (size_t i = 0; i < of->mesh.at.n; i++) reach = mostf(reach, len(sub(of->mesh.at.p[i], mid)));
    reach *= 1.f + 3.f / (float)cell;                      // a pixel of nothing round each
    AfarPics pics = afar_pics(&own, st->size, scene->glow > 0.f);
    AfarShots shots = {0};
    for (uint32_t j = 0; j < n; j++) for (uint32_t i = 0; i < n; i++) {
        AfarShot s = {.of = scene, .way = afar_way(n, st->all, i, j), .mid = mid, .half = {reach, reach}, .reach = reach, .x = i * cell, .y = j * cell, .cell = {cell, cell}};
        afar_ways(s.way, &s.right, &s.up);
        PUSH(&own, shots, s);
    }
    afar_shoot(&pics, &shots, scene->glow, threads);
    // At rest it is three of its pictures crossed, for whoever has no shader for it: from before, from the side and from above.
    static const V3 LOOKS[3] = {{{0.f, -1.f, 0.f}}, {{1.f, 0.f, 0.f}}, {{0.f, 0.f, 1.f}}};
    AfarCards cards = {0};
    for (int k = 0; k < 3; k++) {
        size_t best = 0;
        for (size_t i = 1; i < shots.n; i++) if (dot(shots.p[i].way, LOOKS[k]) > dot(shots.p[best].way, LOOKS[k]) + 1e-6f) best = i;
        const AfarShot *s = &AT(shots, best);
        PUSH(&own, cards, card(&pics, s, s->right, s->up, k ? 2.f : 0.f));
    }
    *mesh = afar_cards(m, &cards);
    *maps = afar_maps(m, material, &pics, threads);
    const float px = 2.f * reach / (float)cell;
    maps->said.pieces = n * n;
    maps->said.px_per_m = 1.f / px;
    f->mid = mid; f->reach = f->high = reach;
    f->cell = (V2){{(float)cell / (float)st->size, (float)cell / (float)st->size}};
    f->wide = n;
    f->glow = scene->glow;
    f->metres = sheet_metres(st, px, reach * 4.f);
    afar_held(scene, NULL, &pics, f, threads);
    mem_close(&own);
    return NULL;
}

/// How many pictures side by side leave each the largest.
static uint32_t across(uint32_t all, uint32_t side, float wide, float high, uint32_t cell[2]) {
    uint32_t best = 1;
    float most_ = 0.f;
    for (uint32_t c = 1; c <= all; c++) {
        const uint32_t rows = (all + c - 1) / c;
        const float s = leastf((float)(side / c) / wide, (float)(side / rows) / high);
        if (s > most_) { most_ = s; best = c; }
    }
    cell[0] = (uint32_t)(most_ * wide) / 4 * 4;
    cell[1] = (uint32_t)(most_ * high) / 4 * 4;
    return best;
}
Why afar_turning(Mem *m, const SceneTables *tables, const RStand *st, const AfarThing *of, const char *material, unsigned threads, Mesh *mesh, Maps *maps, AfarFacts *f) {
    Mem own;
    mem_open(&own);
    const char *clip = st->clip.is ? make_word(&own, st->clip.v) : NULL;
    bool round_ = true;
    const float long_ = clip ? afar_clip(of, clip, &round_) : 0.f;
    if (clip && !(long_ > 0.f)) { const Why w = make_say(m, "%s has no clip %s", of->name, clip); mem_close(&own); return w; }
    // It, as it is at each moment.
    AfarThings moments = {0};
    Box3 box = {{{FLT_MAX, FLT_MAX, FLT_MAX}}, {{-FLT_MAX, -FLT_MAX, -FLT_MAX}}};
    for (uint32_t i = 0; i < st->frames; i++) {
        AfarThing t = *of;
        const float at = long_ * (float)i / (float)(round_ ? st->frames : st->frames > 1 ? st->frames - 1 : 1);
        if (clip && !afar_posed(of, &own, clip, at, &t.mesh)) { const Why w = make_say(m, "%s cannot be shown in its clip %s", of->name, clip); mem_close(&own); return w; }
        for (size_t k = 0; k < t.mesh.at.n; k++) { box.lo = lower(box.lo, t.mesh.at.p[k]); box.hi = upper(box.hi, t.mesh.at.p[k]); }
        PUSH(&own, moments, t);
    }
    const V3 mid = middle(&box);
    float about = 0.f;
    for (size_t i = 0; i < moments.n; i++) for (size_t k = 0; k < moments.p[i].mesh.at.n; k++) { const V3 d = sub(moments.p[i].mesh.at.p[k], mid); about = mostf(about, sqrtf(d.c[0] * d.c[0] + d.c[1] * d.c[1])); }
    const float tilt = to_radians((float)st->tilt), tall = (box.hi.c[2] - box.lo.c[2]) / 2.f, high = tall * cosf(tilt) + about * sinf(tilt), all_ = sqrtf(about * about + tall * tall) * 1.01f;
    uint32_t cell[2];
    const uint32_t many = st->views * st->frames, wide = across(many, st->size, about, high, cell);
    if (cell[0] < 16 || cell[1] < 16) {
        const Why w = make_say(m, "%u sides of %u moments leave each picture %u by %u pixels: fewer sides= or frames=, or a larger size=", st->views, st->frames, cell[0], cell[1]);
        mem_close(&own);
        return w;
    }
    const float half[2] = {about * (1.f + 3.f / (float)cell[0]), high * (1.f + 3.f / (float)cell[1])};
    float glow = 0.f;
    for (size_t i = 0; i < of->mats.n; i++) glow = of->glow;
    AfarPics pics = afar_pics(&own, st->size, glow > 0.f);
    AfarCards cards = {0};
    // One moment after another: a scene of each at once would be a crowd.
    for (uint32_t i = 0; i < st->frames; i++) {
        Mem now;
        mem_open(&now);
        AfarPuts one = {0};
        AfarShots shots = {0};
        PUSH(&now, one, ((AfarPut){&moments.p[i], xf_none()}));
        const AfarScene *scene = afar_scene(&now, tables, one, threads);
        for (uint32_t k = 0; k < st->views; k++) {
            const uint32_t at = i * st->views + k;
            const float a = TAU_F * (float)k / (float)st->views;
            AfarShot s = {.of = scene, .way = v3(sinf(a) * cosf(tilt), -cosf(a) * cosf(tilt), sinf(tilt)), .mid = mid, .half = {half[0], half[1]}, .reach = all_, .x = at % wide * cell[0], .y = at / wide * cell[1], .cell = {cell[0], cell[1]}};
            afar_ways(s.way, &s.right, &s.up);
            PUSH(&now, shots, s);
        }
        afar_shoot(&pics, &shots, glow, threads);
        // At rest: from before, from the side and from between, crossed.
        const uint32_t REST[3] = {0, st->views / 4, st->views / 8};
        for (int k = 0; k < 3 && !i; k++) { const AfarShot *s = &AT(shots, REST[k]); PUSH(&own, cards, card(&pics, s, s->right, v3(0.f, 0.f, 1.f), k ? 2.f : 0.f)); }
        mem_close(&now);
    }
    *mesh = afar_cards(m, &cards);
    *maps = afar_maps(m, material, &pics, threads);
    const float px = 2.f * half[0] / (float)cell[0];
    maps->said.pieces = many;
    maps->said.px_per_m = 1.f / px;
    f->mid = mid; f->reach = half[0]; f->high = half[1];
    f->cell = (V2){{(float)cell[0] / (float)st->size, (float)cell[1] / (float)st->size}};
    f->wide = wide;
    f->tilt = (float)st->tilt;
    f->glow = glow;
    f->seconds = long_;
    // From where the step from one side to the next moves nothing by more than three pixels.
    f->metres = sheet_metres(st, px, mostf(about * 4.f, AFAR_EVEN * about * sinf(PI_F / (float)st->views) / 3.f));
    AfarPuts first = {0};
    PUSH(&own, first, ((AfarPut){&moments.p[0], xf_none()}));
    afar_held(afar_scene(&own, tables, first, threads), NULL, &pics, f, threads);
    mem_close(&own);
    return NULL;
}
