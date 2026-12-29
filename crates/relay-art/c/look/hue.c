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
/// The swatch for a colour that is `by` lighter than `c` and else the same: of the swatch's own hue and strength, or grey stone is speckled with blue.
size_t guise_hue_beside(const Hues *h, Lab c, float by) {
    const size_t at = guise_hue_nearest(h, c);
    if (h->own) return at;
    const Lab to = SPOT(h->c, at);
    size_t o = at;
    float best = fabsf(by);
    for (size_t i = 0; i < h->n; i++) {
        const Lab x = SPOT(h->c, i);
        const float a = x.a - to.a, b = x.b - to.b, far = fabsf(x.l - to.l - by);
        if (a * a + b * b < 1.2e-4f * (1.f + 12.f * sqrtf(to.a * to.a + to.b * to.b)) && far < best) { best = far; o = i; }
    }
    return o;
}
float guise_hue_far(Lab x, Lab y) { const float l = x.l - y.l, a = x.a - y.a, b = x.b - y.b; return l * l + 2.6f * (a * a + b * b); }

static Lab polar(float l, float c, float degrees) { const float t = degrees * .0174532925f; return (Lab){l, c * cosf(t), c * sinf(t)}; }
Hues guise_hue_all(const RGuise *l) {
    Hues o = {.own = l && l->palette.n};
    if (o.own) {
        // In four tones each, for what stands in shade and what faces the light.
        static const float TONE[4] = {.80f, .90f, 1.f, 1.09f};
        const size_t n = l->palette.n < 64 ? l->palette.n : 64;
        for (size_t t = 0; t < 4; t++) for (size_t i = 0; i < n; i++) {
            const D3 c = l->palette.p[i];
            Lab x = guise_hue_lab(v3((float)c.c[0], (float)c.c[1], (float)c.c[2]));
            x.l = leastf(x.l * SPOT(TONE, t), 1.f);
            SPOT(o.c, o.n) = guise_hue_lab(guise_hue_light(x));
            o.n++;
        }
        return o;
    }
    // More of them where wood, earth, skin and brick are than among the blues.
    static const float TURN[20] = {5.f, 20.f, 31.f, 41.f, 50.f, 58.f, 66.f, 75.f, 85.f, 97.f, 112.f, 128.f, 145.f, 165.f, 192.f, 222.f, 250.f, 277.f, 306.f, 337.f};
    // Twenty hues, twelve tones, and from hardly a colour to a strong one, strongest in the middle; and greys.
    static const float MUCH[4] = {.030f, .065f, .105f, .155f};
    for (int l = 0; l < 12; l++) for (int c = 0; c < 4; c++) for (int k = 0; k < 20; k++) {
        const float light = .17f + .068f * (float)l, room = 1.f - .55f * fabsf(light - .60f) / .43f;
        SPOT(o.c, o.n++) = guise_hue_lab(guise_hue_light(polar(light, SPOT(MUCH, c) * room, SPOT(TURN, k))));
    }
    for (int k = 0; k < 64; k++) SPOT(o.c, o.n++) = (Lab){.06f + .0146f * (float)k, 0.f, .002f};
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
enum { SWATCH = 4, SIDE = 256 };
V2 guise_hue_place(size_t which, Finish_ f) {
    const size_t x = which % 32 + (f & 1 ? 32 : 0), y = which / 32 + (f & 2 ? 32 : 0);
    return (V2){{((float)x + .5f) / 64.f, 1.f - ((float)y + .5f) / 64.f}};
}
GuiseSheet guise_hue_sheet(Mem *m, const Hues *h, const char *material) {
    GuiseSheet o = {.material = material, .size = SIDE};
    Bytes px[3] = {{0}, {0}, {0}};
    for (int k = 0; k < 3; k++) SIZED(m, px[k], SIDE * SIDE * 3);
    for (size_t y = 0; y < SIDE; y++) for (size_t x = 0; x < SIDE; x++) {
        const size_t i = (y * SIDE + x) * 3, cx = x / SWATCH, cy = y / SWATCH, at = (cy % 32) * 32 + cx % 32, f = (cy / 32) * 2 + cx / 32;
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
