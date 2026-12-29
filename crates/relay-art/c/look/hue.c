// Colours as an eye tells them apart (OKLab), the ones a look keeps to, and the one small picture that holds them for every thing of a game: a
// swatch a colour, each four times over: matte, with a gloss, as metal, and shining by itself.
#include "look/in.h"
#include "file/png.h"

float guise_hue_srgb(float x) { x = withinf(x, 0.f, 1.f); return x <= .0031308f ? x * 12.92f : 1.055f * powf(x, 1.f / 2.4f) - .055f; }
float guise_hue_linear(float x) { return x <= .04045f ? x / 12.92f : powf((x + .055f) / 1.055f, 2.4f); }
Lab guise_hue_lab(V3 c) {
    const float r = mostf(c.c[0], 0.f), g = mostf(c.c[1], 0.f), b = mostf(c.c[2], 0.f);
    const float l = cbrtf(.4122214708f * r + .5363325363f * g + .0514459929f * b), m = cbrtf(.2119034982f * r + .6806995451f * g + .1073969566f * b), s = cbrtf(.0883024619f * r + .2817188376f * g + .6299787005f * b);
    return (Lab){.2104542553f * l + .7936177850f * m - .0040720468f * s, 1.9779984951f * l - 2.4285922050f * m + .4505937099f * s, .0259040371f * l + .7827717662f * m - .8086757660f * s};
}
static V3 light(Lab c) {
    float l = c.l + .3963377774f * c.a + .2158037573f * c.b, m = c.l - .1055613458f * c.a - .0638541728f * c.b, s = c.l - .0894841775f * c.a - 1.2914855480f * c.b;
    l = l * l * l; m = m * m * m; s = s * s * s;
    return v3(4.0767416621f * l - 3.3077115913f * m + .2309699292f * s, -1.2684380046f * l + 2.6097574011f * m - .3413193965f * s, -.0041960863f * l - .7034186147f * m + 1.7076147010f * s);
}
static bool shown(V3 c) { for (int k = 0; k < 3; k++) if (c.c[k] < -.0005f || c.c[k] > 1.0005f) return false; return true; }
V3 guise_hue_light(Lab c) {
    c.l = withinf(c.l, 0.f, 1.f);
    V3 o = light(c);
    // What is too strong for a screen keeps its lightness and its hue, and gives up strength.
    if (!shown(o)) {
        float lo = 0.f, hi = 1.f;
        for (int i = 0; i < 12; i++) { const float mid = (lo + hi) / 2.f; if (shown(light((Lab){c.l, c.a * mid, c.b * mid}))) lo = mid; else hi = mid; }
        o = light((Lab){c.l, c.a * lo, c.b * lo});
    }
    return v3(withinf(o.c[0], 0.f, 1.f), withinf(o.c[1], 0.f, 1.f), withinf(o.c[2], 0.f, 1.f));
}
float guise_hue_far(Lab x, Lab y) { const float l = x.l - y.l, a = x.a - y.a, b = x.b - y.b; return l * l + 1.6f * (a * a + b * b); }

static Lab polar(float l, float c, float degrees) { const float t = degrees * .0174532925f; return (Lab){l, c * cosf(t), c * sinf(t)}; }
Hues guise_hue_all(const RGuise *l) {
    Hues o = {.own = l && l->palette.n};
    if (o.own) {
        // In four tones each, for what stands in shade and what faces the light.
        static const float TONE[4] = {.80f, .90f, 1.f, 1.09f};
        const size_t n = l->palette.n < HUES / 4 ? l->palette.n : HUES / 4;
        for (size_t t = 0; t < 4; t++) for (size_t i = 0; i < n; i++) {
            const D3 c = l->palette.p[i];
            Lab x = guise_hue_lab(v3((float)c.c[0], (float)c.c[1], (float)c.c[2]));
            x.l = leastf(x.l * SPOT(TONE, t), 1.f);
            SPOT(o.c, o.n) = guise_hue_lab(guise_hue_light(x));
            o.n++;
        }
        return o;
    }
    static const float ALL[9][2] = {{.92f, .045f}, {.83f, .09f}, {.74f, .13f}, {.64f, .15f}, {.54f, .135f}, {.43f, .11f}, {.31f, .07f}, {.70f, .06f}, {.50f, .05f}}, EARTH[6][2] = {{.86f, .055f}, {.76f, .07f}, {.61f, .08f}, {.51f, .07f}, {.40f, .06f}, {.30f, .045f}};
    for (int k = 0; k < 9; k++) for (int h = 0; h < 24; h++) SPOT(o.c, o.n++) = guise_hue_lab(guise_hue_light(polar(ALL[k][0], ALL[k][1], (float)h * 15.f + 7.f)));
    for (int k = 0; k < 6; k++) for (int h = 0; h < 4; h++) SPOT(o.c, o.n++) = guise_hue_lab(guise_hue_light(polar(EARTH[k][0], EARTH[k][1], 44.f + 15.f * (float)h)));
    for (int k = 0; k < 16; k++) SPOT(o.c, o.n++) = (Lab){.13f + .055f * (float)k, 0.f, .004f};
    return o;
}
size_t guise_hue_nearest(const Hues *h, Lab c) {
    size_t at = 0;
    float best = HUGE_VALF;
    for (size_t i = 0; i < h->n; i++) { const float d = guise_hue_far(SPOT(h->c, i), c); if (d < best) { best = d; at = i; } }
    return at;
}
Lab guise_hue_drawn(const Hues *h, Lab c, float much) {
    if (!h->own || much <= 0.f) return c;
    const Lab to = SPOT(h->c, guise_hue_nearest(h, c));
    return (Lab){c.l + (to.l - c.l) * much * .7f, c.a + (to.a - c.a) * much, c.b + (to.b - c.b) * much};
}

// ---- the picture: 2 x 2 finishes of 16 x 16 swatches, 8 pixels each, so that the smaller copies of it do not run together at once
enum { SWATCH = 8, SIDE = 256 };
V2 guise_hue_place(size_t which, Finish_ f) {
    const size_t x = which % 16 + (f & 1 ? 16 : 0), y = which / 16 + (f & 2 ? 16 : 0);
    return (V2){{((float)x + .5f) / 32.f, 1.f - ((float)y + .5f) / 32.f}};
}
GuiseSheet guise_hue_sheet(Mem *m, const Hues *h, const char *material) {
    GuiseSheet o = {.material = material, .size = SIDE};
    Bytes px[3] = {{0}, {0}, {0}};
    for (int k = 0; k < 3; k++) SIZED(m, px[k], SIDE * SIDE * 3);
    for (size_t y = 0; y < SIDE; y++) for (size_t x = 0; x < SIDE; x++) {
        const size_t i = (y * SIDE + x) * 3, cx = x / SWATCH, cy = y / SWATCH, at = (cy % 16) * 16 + cx % 16, f = (cy / 16) * 2 + cx / 16;
        const V3 c = at < h->n ? guise_hue_light(SPOT(h->c, at)) : v3(.5f, .5f, .5f);
        static const uint8_t ORM[4][3] = {{255, 225, 0}, {255, 90, 0}, {255, 95, 255}, {255, 255, 0}};
        for (size_t k = 0; k < 3; k++) {
            const uint8_t v = (uint8_t)(guise_hue_srgb(c.c[k]) * 255.f + .5f);
            AT(px[0], i + k) = v;
            AT(px[1], i + k) = SPOT(ORM, f)[k];
            AT(px[2], i + k) = f == FINISH_GLOW ? v : 0;
        }
    }
    o.pic[GUISE_COLOR] = guise_tone_png(m, px[0].p, SIDE, 3, true);
    o.pic[GUISE_ORM] = guise_tone_png(m, px[1].p, SIDE, 3, false);
    o.pic[GUISE_GLOW] = guise_tone_png(m, px[2].p, SIDE, 3, true);
    return o;
}
