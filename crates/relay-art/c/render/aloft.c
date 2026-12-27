// A sky and its air told to an engine. The C of src/render/aloft.rs.
#include "fluid/four.h"
#include "render/aloft.h"
#include "render/exr.h"
#include "render/sample.h"

/// How a mist throws light on, on the whole and towards the sun: as far.c has it.
#define AHEAD 0.55f
#define LN_2_F 0.693147180559945309417232121458f

typedef struct { const Weather *w; size_t wide; float fine; V3 *to; } Round;
static void round_some(void *of, size_t from, size_t to) {
    const Round *r = of;
    for (size_t i = from; i < to; i++) {
        float u = ((float)(i % r->wide) + 0.5f) / (float)r->wide * TAU_F, v = ((float)(i / r->wide) + 0.5f) / (float)(r->wide / 2) * PI_F;
        float luck = (float)(strewn((uint32_t)i ^ 0x51) >> 8) / 16777216.f;
        r->to[i] = sky_seen(r->w, v3(-sinf(u) * sinf(v), -cosf(u) * sinf(v), cosf(v)), r->fine, luck, true, false);
    }
}
void aloft_picture(Mem *mem, const Weather *w, size_t wide, unsigned threads, Bytes *out) {
    Mem own;
    mem_open(&own);
    V3s px = {0};
    SIZED(&own, px, wide * wide / 2);
    share(px.n, 64, threads, round_some, &(Round){w, wide, TAU_F / (float)wide, px.p});
    exr_write(mem, wide, wide / 2, &px, threads, out);
    mem_close(&own);
}

/// Ten to a whole power, as the Rust's `powi` comes by it.
static double tens(int n) {
    double r = 1., a = 10.;
    for (int k = n; k; k /= 2, a *= a) if (k % 2) r *= a;
    return n < 0 ? 1. / r : r;
}
/// Five places of it, whatever its size.
static double five(float x) {
    if (x == 0.f || !isfinite(x)) return 0.;
    double by = tens(4 - (int)floor(log10((double)fabsf(x))));
    return round((double)x * by) / by;
}
static void put(JsonOut *o, const char *key, float x) { json_key(o, key); json_real(o, five(x)); }
static void put_three(JsonOut *o, const char *key, V3 c) {
    json_key(o, key);
    json_open(o, '[');
    for (int k = 0; k < 3; k++) json_real(o, five(c.c[k]));
    json_close(o, ']');
}
static float hg(float g, float cos) { float d = 1.f + g * g - 2.f * g * cos; return (1.f - g * g) / (4.f * PI_F * d * sqrtf(d)); }
// Its fog halves by powers of two over thousandths of a centimetre: what a metre stops, and in how many metres up it is e times thinner, in
// those.
static float thick(float stops) { return 10.f * stops / LN_2_F; }
static float falls(float by) { return 10.f / (by * LN_2_F); }

void aloft_told(const Weather *w, float low, const float sunlit[2], JsonOut *o) {
    float hid = sky_hid(w), open = -0.f;
    // Over the disc, since a cloud's edge may cross it.
    for (int i = 0; i < 16; i++) {
        float a = (float)i * 2.399963f, s = sinf(a), c = cosf(a), r = sqrtf((float)i / 16.f) * 0.0045f, left;
        sky_clouds(w, unit(add(w->way, v3(s * r, c * r, c * s * r))), 1e-3f, 0.5f, &left);
        open += left;
    }
    open = open / 16.f;
    json_open(o, '{');
    json_key(o, "sun");
    json_open(o, '{');
    // The way its light goes, Y the other way round.
    put_three(o, "way", v3(-w->way.c[0], w->way.c[1], -w->way.c[2]));
    put_three(o, "lux", mul(w->sun, 1.f - hid));
    put(o, "angle", 0.6f + 6.f * hid);
    put_three(o, "disc", mul(sky_disc(w), open * (1.f - hid)));
    json_close(o, '}');
    put_three(o, "shade", w->shade);
    if (!w->ask.aired) { json_close(o, '}'); return; }
    const AirAsk *air = &w->ask.air;
    // Round about: what far things fade to, and what near air has before it.
    enum { WAYS = 32 };
    V3 edge = {{0.f, 0.f, 0.f}}, blue = edge;
    for (int i = 0; i < WAYS; i++) {
        float a = ((float)i + 0.5f) / (float)WAYS * TAU_F, s = sinf(a), c = cosf(a);
        edge = add(edge, mul(sky_edge(w, v3(s, c, 0.f)), 1.f / (float)WAYS));
        blue = add(blue, mul(sky_open(w, unit(v3(s, c, 0.45f))), 1.f / (float)WAYS));
    }
    V3 tint = air->color.is ? air->color.at : v3(1.f, 1.f, 1.f), mist, toward, far;
    // What a hill shades is lit by the sky alone, as far.c has it.
    float lit = 1.f - air->rays * (1.f - sunlit[0]), toward_it = 1.f - air->rays * (1.f - sunlit[1]);
    for (int k = 0; k < 3; k++) {
        mist.c[k] = (w->sun.c[k] * lit * 0.92f / (4.f * PI_F) + w->shade.c[k] * 0.86f) * tint.c[k];
        toward.c[k] = w->sun.c[k] * toward_it * 0.92f * AHEAD * mostf(hg(0.72f, 0.93f) - 1.f / (4.f * PI_F), 0.f) * tint.c[k];
        far.c[k] = (blue.c[k] * (1.f - 0.65f * lit) + edge.c[k] * 0.65f * lit) * (0.42f + 0.58f * lit);
    }
    float level = air->level.is ? air->level.x : low, haze = thick(1.07f / air->far), narrow = 4.f, up = 0.f, by = 1.f, dense = 0.f;
    V3 light = far, sunward = mul(w->sun, 0.05f);
    bool misty = air->mist > 0.f;
    if (misty) {
        // One that lies flat has its top where the other is half gone.
        bool flat = air->flat > 0.5f;
        up = flat ? level + air->mist : level;
        by = flat ? air->mist * 0.12f : air->mist / (LN_2_F * 1.6f);
        dense = thick((flat ? 0.5f : 1.f) / air->thick);
        // One colour has to do for both: each counts for as much of it as it is thick, and over the mist, where hills stand before the sun,
        // nothing glows towards it.
        float part = dense / (dense + haze);
        for (int k = 0; k < 3; k++) light.c[k] = far.c[k] * (1.f - part) + mist.c[k] * part;
        sunward = mul(toward, part * part);
        narrow = 10.f;
    }
    json_key(o, "fog");
    json_open(o, '{');
    put(o, "height", low * 100.f);
    put(o, "density", haze);
    put(o, "falloff", falls(1400.f));
    put_three(o, "light", light);
    put_three(o, "sunward", sunward);
    json_key(o, "narrow");
    json_real(o, (double)narrow);
    put(o, "rays", air->rays);
    if (misty) {
        json_key(o, "mist");
        json_open(o, '{');
        put(o, "density", dense);
        put(o, "falloff", falls(mostf(by, 0.2f)));
        put(o, "offset", (up - low) * 100.f);
        json_close(o, '}');
    }
    json_close(o, '}');
    json_close(o, '}');
}
