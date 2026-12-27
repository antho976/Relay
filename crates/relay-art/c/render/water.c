// How water is seen: its top leans with ripples that go down its UVs, is white where the mesh says it breaks, and sends some light back
// from within. The C of src/render/water.rs; the same is in the Unreal material that the importer builds.
#include "render/cover.h"
#include "render/sample.h"

typedef struct { const Tile *ripples, *white; bool falls; float ripple, foam, metres[2]; } Rippled;
/// The colour of foam in white light.
static const float FOAM[3] = {0.84f, 0.88f, 0.90f};
static inline float step(float a, float b, float x) { float t = withinf((x - a) / (b - a), 0.f, 1.f); return t * t * (3.f - 2.f * t); }

static float there(const void *of, V2 uv, V3 marks, float foot) {
    const Rippled *w = of;
    float k = 1.f / w->metres[1], a = laid_at(w->white, uv.c[0] * k, uv.c[1] * k, foot * k).c[6];
    // What is thick there stays to the end; what is thin goes first. No two breadths of it are alike.
    float some = laid_at(w->white, uv.c[0] * k * 0.23f + 0.41f, uv.c[1] * k * 0.11f + 0.67f, foot * k * 0.23f).c[6];
    return step(0.f, 0.55f, a * 1.75f + marks.c[0] * 0.80f * leastf(w->foam, 1.5f) - 1.94f + 0.62f * some);
}
/// White on what is under it: clear water, or as much of a film of it as `film` says, which darkens what it wets and shines.
static WaterTop laid(float u, float v, float white, V3 color, float film) {
    float all = white + (1.f - white) * 0.78f * film, part = white / mostf(all, 1e-3f);
    WaterTop o = {{u, v}, all, 0.06f + 0.44f * part, color};
    for (int k = 0; k < 3; k++) o.color.c[k] = color.c[k] * part + 0.012f * (1.f - part);
    return o;
}
static float thread(const Rippled *s, V2 uv, float w, float foot, float k, float o) { return laid_at(s->white, uv.c[0] * w * k + o, uv.c[1] * w * k * 0.11f + o * 1.7f, foot * w * k).c[0]; }
static void top(const void *of, V2 uv, V3 marks, float foot, WaterTop *out) {
    const Rippled *s = of;
    float k = 1.f / s->metres[0], u = uv.c[0], v = uv.c[1];
    if (s->falls) {
        float w = 1.f / s->metres[1];
        TileAt t = laid_at(s->white, u * w, v * w, foot * w);
        *out = (WaterTop){{t.c[3] * s->ripple, t.c[4] * s->ripple}, 1.f, 0.5f, v3(t.c[0], t.c[1], t.c[2])};
        return;
    }
    // How small a water it is: a brook has no waves as long as a river's. Past a half it is a film over a step.
    float fast = marks.c[2], small = leastf(marks.c[1] * 2.f, 1.f), film = mostf(marks.c[1] * 2.f - 1.f, 0.f);
    k = k * (1.f + 1.6f * small);
    // Three trains of them, one across the others; a little longer along the way it flows where it is fast. Four times as long they were a
    // picture drawn out.
    float longer = 1.f / (1.15f + 0.7f * fast);
    TileAt a = laid_at(s->ripples, u * k, v * k * longer, foot * k);
    TileAt b = laid_at(s->ripples, v * k * 2.3f * longer + 0.37f, u * k * 2.3f + 0.61f, foot * k * 2.3f);
    TileAt c = laid_at(s->ripples, u * k * 5.7f + 0.13f, v * k * 5.7f * longer + 0.29f, foot * k * 5.7f);
    float by = s->ripple * (0.14f + 0.95f * fast), w = (1.f + 0.9f * small) / s->metres[1];
    float lean_u = (a.c[3] + 0.45f * b.c[4] + 0.40f * c.c[3]) * by, lean_v = (a.c[4] + 0.45f * b.c[3] + 0.40f * c.c[4]) * by;
    float near = laid_at(s->white, u * w, v * w * longer, foot * w).c[0], fine = laid_at(s->white, u * w * 2.7f + 0.2f, v * w * 2.7f * longer + 0.7f, foot * w * 2.7f).c[0];
    // Only where it breaks: lines of it drawn out down a calm river were scratches on it.
    float net = near * 0.6f + fine * 0.4f, much = leastf(marks.c[0] * s->foam, 1.f);
    // Little of it is a net of threads, all of it is white; its edge is bubbles, or it is smoke in the water.
    float white = step(0.f, 0.20f, net * 0.95f + much * 0.98f - 0.90f) * step(0.02f, 0.2f, much);
    // Where it falls it is drawn out into threads, dark water between them.
    float falls = step(0.55f, 0.95f, fast);
    V3 color = v3(FOAM[0], FOAM[1], FOAM[2]);
    if (falls > 0.f) {
        static const float power[3] = {1.25f, 1.05f, 0.95f};
        float thick = thread(s, uv, w, foot, 0.8f, 0.13f) * 0.6f + thread(s, uv, w, foot, 2.3f, 0.57f) * 0.4f;
        float drawn = step(0.02f, 0.42f, thick * 1.1f + much * 0.62f - 0.62f), dark = 0.50f + 0.50f * step(0.15f, 0.75f, thick);
        white = white + (drawn - white) * falls;
        for (int i = 0; i < 3; i++) color.c[i] = FOAM[i] * (1.f + (powf(dark, power[i]) - 1.f) * falls);
    }
    *out = laid(lean_u, lean_v, white, color, film);
}
Water *laid_water(Mem *mem, const RWater *of, const Tile *ripples, const Tile *white) {
    size_t cap = 0, one = 0;
    Rippled *s = mem_grow(mem, NULL, &cap, 1, sizeof *s);
    Water *w = mem_grow(mem, NULL, &one, 1, sizeof *w);
    *s = (Rippled){ripples, white, of->falls, (float)of->ripple, (float)of->foam, {(float)of->metres.c[0], (float)of->metres.c[1]}};
    *w = (Water){.of = s, .falls = of->falls, .top = top, .there = there};
    // Light that has gone in and come out again has some of the colour it goes through.
    if (of->murk > 0. && !of->falls) {
        w->murk.is = true;
        for (int k = 0; k < 3; k++) w->murk.at.c[k] = powf((float)of->color.c[k], 0.7f) * 0.85f;
        w->per = (float)(of->murk * 1.1 / of->clear);
    }
    return w;
}

bool laid_water_told(Mem *mem, const Water *w, GpuWater *out) {
    if (w->top != top) return false;
    const Rippled *s = w->of;
    *out = (GpuWater){.falls = s->falls, .ripples = laid_tile_told(mem, s->ripples), .white = laid_tile_told(mem, s->white), .ripple = s->ripple, .foam = s->foam, .metres = {s->metres[0], s->metres[1]}, .murk = w->murk, .per = w->per};
    return true;
}
