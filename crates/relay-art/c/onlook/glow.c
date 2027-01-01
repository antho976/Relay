// A glow that a screen does not show in its own colour: over white the tone curve takes the colour out of it, so an orange flame of power 4 is salmon.
#include "onlook/in.h"
#include "render/shoot.h"

typedef struct { float hue, full; } Hued;
static float on_screen(float x) { return x <= .0031308f ? x * 12.92f : 1.055f * powf(x, 1.f / 2.4f) - .055f; }
static uint32_t byte(float x) { return (uint32_t)(on_screen(withinf(x, 0.f, 1.f)) * 255.f + .5f); }
static const char *hex(Mem *m, V3 c) { return SAY("#%02x%02x%02x", byte(c.c[0]), byte(c.c[1]), byte(c.c[2])); }
/// Degrees round the wheel, and how far from grey: of a screen's numbers.
static Hued hued(V3 c) {
    const float r = on_screen(withinf(c.c[0], 0.f, 1.f)), g = on_screen(withinf(c.c[1], 0.f, 1.f)), b = on_screen(withinf(c.c[2], 0.f, 1.f)), hi = mostf(r, mostf(g, b)), wide = hi - leastf(r, leastf(g, b));
    if (!(wide > 1e-4f)) return (Hued){0.f, 0.f};
    const float h = hi == r ? (g - b) / wide : hi == g ? 2.f + (b - r) / wide : 4.f + (r - g) / wide;
    return (Hued){h < 0.f ? h * 60.f + 360.f : h * 60.f, wide / hi};
}
static bool kept(V3 own, float power, float least_, float turn) {
    const Hued a = hued(own), b = hued(print_tone(TONE_NEUTRAL, mul(own, power)));
    const float off = fabsf(a.hue - b.hue);
    return b.full >= a.full * least_ && leastf(off, 360.f - off) <= turn;
}
/// The colour most of its light has, its brightest channel 1, and how strong that is. Black where it has none.
static V3 light_of(const Material *a, const Linear *l, float *power) {
    enum { ACROSS = 64 };
    V3 c = a->emit;
    if (a->emit_map.of) {
        const Picture *p = a->emit_map.of;
        V3 sum = v3(0.f, 0.f, 0.f);
        float many = 0.f;
        for (size_t i = 0; i < ACROSS * ACROSS && p->wide && p->high; i++) {
            const Rgba x = picture_dot(p, (i % ACROSS * 2 + 1) * p->wide / (ACROSS * 2), (i / ACROSS * 2 + 1) * p->high / (ACROSS * 2));
            const V3 is = v3(a->emit.c[0] * l->t[x.c[0]], a->emit.c[1] * l->t[x.c[1]], a->emit.c[2] * l->t[x.c[2]]);
            const float w = mostf(is.c[0], mostf(is.c[1], is.c[2]));
            sum = add(sum, mul(is, w));
            many += w;
        }
        c = many > 0.f ? mul(sum, 1.f / many) : v3(0.f, 0.f, 0.f);
    }
    *power = mostf(c.c[0], mostf(c.c[1], c.c[2]));
    return *power > 0.f ? mul(c, 1.f / *power) : c;
}
const char *onlook_glows(Mem *m, const OnlookModel *a) {
    enum { MOST = 3 };
    Linear l;
    const char *t = "";
    int many = 0;
    material_linear(&l);
    for (size_t i = 0; i < a->body.looks.n && many < MOST; i++) {
        const Material *x = &a->body.looks.p[i];
        float is;
        const V3 own = light_of(x, &l, &is);
        // Of cards that are seen through no one is as bright as it says.
        if (material_sheds(x)) continue;
        // What is nearly white by itself loses nothing.
        if (!(is > 1.f) || !isfinite(is) || hued(own).full < .5f || kept(own, is, .6f, 10.f)) continue;
        float fits = is;
        while (fits > 1.f && !kept(own, fits, .72f, 6.f)) fits -= .1f;
        t = SAY("%s%s%s at power %.3g shows as %s, not %s: power=%.2g keeps it", t, *t ? "; " : "", x->name, (double)is, hex(m, print_tone(TONE_NEUTRAL, mul(own, is))), hex(m, own), (double)mostf(fits, 1.f));
        many++;
    }
    return *t ? SAY("%s. Over white a screen loses colour", t) : t;
}
