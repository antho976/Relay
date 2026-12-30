// How like the thing itself its far version is, from where it takes over: both looked at from the same places, pixel by pixel, unlit.
#include "far/in.h"

/// What either has at a pixel: how much of it is there, and of what colour.
typedef struct { float there; V3 color, n; } Dot;
typedef struct { const AfarScene *real, *mesh; const AfarSheet *sheet; float metres; uint32_t side, sides; V3 mid; float reach; double *sums; } Liking;
enum { SUMS = 6, RAYS = 4 };
/// Round it, a little and well above it: those a game sees it from. What turns to the eye is only seen from beside.
static V3 from_(const Liking *w, uint32_t k) {
    static const float HIGH[3] = {.05f, .25f, .6f};
    const float a = (float)k * 2.399963f + .2f, z = w->sheet && w->sheet->f.is == RSTAND_TURNING ? sinf(to_radians(w->sheet->f.tilt)) : HIGH[k % 3], r = sqrtf(1.f - z * z);
    return v3(r * sinf(a), -r * cosf(a), z);
}
static Dot seen(const AfarScene *s, V3 eye, V3 on, V3 right, V3 up, float foot, float far, float reach, uint32_t *dice) {
    Dot o = {0};
    AfarMet leaf = {0};
    V3 n = {{0.f, 0.f, 0.f}};
    for (int i = 0; i < RAYS; i++) {
        const float x = ((float)(i & 1) + afar_unit(dice)) * .5f - .5f, y = ((float)(i >> 1) + afar_unit(dice)) * .5f - .5f;
        AfarMet met;
        if (!afar_look(s, eye, unit(sub(add(on, add(mul(right, x * foot), mul(up, y * foot))), eye)), far, foot, afar_unit(dice), &met)) continue;
        o.there += 1.f / (float)RAYS;
        o.color = add(o.color, met.color);
        n = add(n, met.n);
        if (met.leaf) leaf = met;
    }
    if (o.there > 0.f) { o.color = mul(o.color, 1.f / (o.there * (float)RAYS)); o.n = unit(n); }
    // A leaf's colour on a far version is less what the others take from its light (sheet.c): so it is here.
    if (leaf.leaf) { float near; (void)afar_open(s, leaf.at, leaf.n, reach * .5f, *dice, 6, &near); o.color = mul(o.color, near * len(n) / (o.there * (float)RAYS)); }
    return o;
}
static void rows(void *of, size_t from, size_t to) {
    const Liking *w = of;
    for (size_t i = from; i < to; i++) {
        const uint32_t k = (uint32_t)(i / w->side), y = (uint32_t)(i % w->side);
        const V3 way = from_(w, k), eye = add(w->mid, mul(way, w->metres));
        V3 right, up;
        afar_ways(way, &right, &up);
        const float foot = 2.f * w->reach / (float)w->side;
        double *sum = w->sums + i * SUMS;
        uint32_t dice = (uint32_t)i * 0x9e3779b9u ^ 0x1b873593u;
        for (uint32_t x = 0; x < w->side; x++) {
            const V3 on = add(w->mid, add(mul(right, ((float)x + .5f) * foot - w->reach), mul(up, w->reach - ((float)y + .5f) * foot)));
            const Dot a = seen(w->real, eye, on, right, up, foot, w->metres * 2.f + w->reach * 2.f, w->reach, &dice);
            Dot b;
            if (w->sheet) { AfarDot d; afar_see(w->sheet, eye, on, foot, &d); b = (Dot){withinf(d.there, 0.f, 1.f), d.color, d.n}; }
            else b = seen(w->mesh, eye, on, right, up, foot, w->metres * 2.f + w->reach * 2.f, w->reach, &dice);
            const bool p = a.there >= .5f, q = b.there >= .4f;
            sum[0] += p && q; sum[1] += p || q;
            sum[2] += (double)a.there; sum[3] += (double)b.there;
            if (p && q) { for (int c = 0; c < 3; c++) sum[4] += (double)fabsf(material_to_srgb(a.color.c[c]) - material_to_srgb(b.color.c[c])) / 3.; sum[5] += 1.; }
        }
    }
}
AfarLike afar_like(const AfarScene *real, const AfarScene *mesh, const AfarSheet *sheet, float metres, unsigned threads) {
    Mem own;
    mem_open(&own);
    Liking w = {.real = real, .mesh = mesh, .sheet = sheet, .side = 96, .sides = 9, .mid = mul(add(real->box.lo, real->box.hi), .5f), .reach = len(sub(real->box.hi, real->box.lo)) * .5f};
    w.metres = mostf(metres, w.reach * 1.2f);
    LIST(double, Doubles);
    Doubles sums = {0};
    SIZED(&own, sums, (size_t)w.side * w.sides * SUMS);
    for (size_t i = 0; i < sums.n; i++) sums.p[i] = 0.;
    w.sums = sums.p;
    share((size_t)w.side * w.sides, 4, threads, rows, &w);
    double s[SUMS] = {0.};
    for (size_t i = 0; i < sums.n; i++) s[i % SUMS] += sums.p[i];
    mem_close(&own);
    return (AfarLike){.outline = (float)(s[0] / most(s[1], 1.)), .color = (float)(1. - s[4] / most(s[5], 1.)), .much = (float)(s[3] / most(s[2], 1e-6))};
}
void afar_held(const AfarScene *real, const Mesh *mesh, const AfarPics *p, AfarFacts *f, unsigned threads) {
    Mem own;
    mem_open(&own);
    const Picture color = {.wide = p->side, .high = p->side, .px = p->color.p}, normal = {.wide = p->side, .high = p->side, .px = p->normal.p};
    const Picture orm = {.wide = p->side, .high = p->side, .px = p->orm.p};
    const AfarSheet sheet = {.f = *f, .color = &color, .normal = &normal, .orm = &orm};
    const AfarScene *made = NULL;
    if (mesh) {
        Material x = material_plain();
        x.color = v3(1.f, 1.f, 1.f);
        x.color_map = material_laid(&color, 1.f);
        x.holes = HOLES_CUT;
        x.cut = .5f;
        AfarThing *t = NEW(&own, AfarThing, {.name = "", .mesh = *mesh});
        PUSH(&own, t->mats, x);
        AfarPuts one = {0};
        PUSH(&own, one, ((AfarPut){t, xf_none()}));
        made = afar_scene(&own, real->s.tables, one, threads);
    }
    const AfarLike l = afar_like(real, made, mesh ? NULL : &sheet, f->metres, threads);
    f->outline = l.outline;
    f->color = l.color;
    mem_close(&own);
}
