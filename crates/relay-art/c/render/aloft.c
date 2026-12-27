// See aloft.h.
#include "render/aloft.h"
#include "render/exr.h"
#include "render/in.h"
#include "tex/noise.h"

#define EACH(k) for (int k = 0; k < 3; k++)
#define LN2_F 0.693147180559945309417f
/// How a mist throws light on, on the whole and towards the sun: as far.c has it.
#define AHEAD .55f

typedef struct { const Weather *w; size_t wide; V3s px; } Rounds;
static void rounds(void *of, size_t from, size_t to) {
    Rounds *g = of;
    float fine = TAU_F / (float)g->wide;
    for (size_t i = from; i < to; i++) {
        float u = noise_unit(sample_hash((uint32_t)i ^ 0x51));
        AT(g->px, i) = sky_seen(g->w, world_way(((float)(i % g->wide) + .5f) / (float)g->wide, ((float)(i / g->wide) + .5f) / (float)(g->wide / 2)), fine, u, true, false);
    }
}
void aloft_picture(Mem *m, const Weather *w, size_t wide, unsigned threads, Bytes *out) {
    if (wide < 2 || wide % 2) give_up("a sky all round of an odd number across");
    Mem own;
    mem_open(&own);
    Rounds g = {.w = w, .wide = wide};
    SIZED(&own, g.px, wide * (wide / 2));
    share(g.px.n, 64, threads, rounds, &g);
    exr_write(m, wide, wide / 2, &g.px, threads, out);
    mem_close(&own);
}

/// Five places of it, whatever its size.
static double five(float x) {
    if (x == 0.f || !isfinite(x)) return 0.;
    int n = 4 - (int)floor(log10((double)fabsf(x)));
    // Ten to a whole power, multiplied out as the Rust's `powi` does.
    double by = 1., a = 10.;
    for (unsigned k = (unsigned)(n < 0 ? -n : n); k; k >>= 1) { if (k & 1) by *= a; a *= a; }
    if (n < 0) by = 1. / by;
    return round((double)x * by) / by;
}
static void say(JsonOut *o, const char *key, float x) { json_key(o, key); json_real(o, five(x)); }
static void say3(JsonOut *o, const char *key, V3 c) { json_key(o, key); json_open(o, '['); EACH(k) json_real(o, five(c.c[k])); json_close(o, ']'); }
static float throws(float g, float cos) { float d = 1.f + g * g - 2.f * g * cos; return (1.f - g * g) / (4.f * PI_F * d * sqrtf(d)); }
/// An engine's fog halves by powers of two over thousandths of a centimetre: what a metre stops, and in how many metres up it is e times
/// thinner, in those.
static float thick_of(float stops) { return 10.f * stops / LN2_F; }
static float falls_of(float by) { return 10.f / (by * LN2_F); }

void aloft_told(JsonOut *o, const Weather *w, float low, const float sunlit[2]) {
    float hid = sky_hid(w), open = 0.f;
    // Over the disc, since a cloud's edge may cross it.
    for (int i = 0; i < 16; i++) {
        float a = (float)i * 2.399963f, s = sinf(a), c = cosf(a), r = sqrtf((float)i / 16.f) * .0045f, left;
        sky_clouds(w, unit(add(w->way, v3(s * r, c * r, c * s * r))), 1e-3f, .5f, &left);
        open += left;
    }
    open /= 16.f;
    json_open(o, '{');
    json_key(o, "sun");
    json_open(o, '{');
    // The way its light goes, Y the other way round.
    say3(o, "way", v3(-w->way.c[0], w->way.c[1], -w->way.c[2]));
    say3(o, "lux", mul(w->sun, 1.f - hid));
    say(o, "angle", .6f + 6.f * hid);
    say3(o, "disc", mul(sky_disc(w), open * (1.f - hid)));
    json_close(o, '}');
    say3(o, "shade", w->shade);
    if (w->ask.aired) {
        const AirAsk *a = &w->ask.air;
        // Round about: what far things fade to, and what near air has before it.
        enum { WAYS = 32 };
        V3 edge = {{0.f, 0.f, 0.f}}, blue = edge, tint = a->color.is ? a->color.at : v3(1.f, 1.f, 1.f), mist, toward, light;
        for (int i = 0; i < WAYS; i++) {
            float t = ((float)i + .5f) / (float)WAYS * TAU_F, s = sinf(t), c = cosf(t);
            edge = add(edge, mul(sky_edge(w, v3(s, c, 0.f)), 1.f / (float)WAYS));
            blue = add(blue, mul(sky_open(w, unit(v3(s, c, .45f))), 1.f / (float)WAYS));
        }
        // What a hill shades is lit by the sky alone, as far.c has it.
        float lit = 1.f - a->rays * (1.f - sunlit[0]), toward_it = 1.f - a->rays * (1.f - sunlit[1]);
        EACH(k) {
            mist.c[k] = (w->sun.c[k] * lit * .92f / (4.f * PI_F) + w->shade.c[k] * .86f) * tint.c[k];
            toward.c[k] = w->sun.c[k] * toward_it * .92f * AHEAD * mostf(throws(.72f, .93f) - 1.f / (4.f * PI_F), 0.f) * tint.c[k];
            light.c[k] = (blue.c[k] * (1.f - .65f * lit) + edge.c[k] * .65f * lit) * (.42f + .58f * lit);
        }
        float level = a->level.is ? a->level.x : low, haze = thick_of(1.07f / a->far), narrow = 4.f;
        V3 sunward = mul(w->sun, .05f);
        // One that lies flat has its top where the other is half gone.
        bool flat = a->flat > .5f, lies = a->mist > 0.f;
        float up = flat ? level + a->mist : level, by = flat ? a->mist * .12f : a->mist / (LN2_F * 1.6f), much = flat ? .5f : 1.f;
        if (lies) {
            // One colour has to do for both: each counts for as much of it as it is thick, and over the mist, where hills stand before the
            // sun, nothing glows towards it.
            float part = thick_of(much / a->thick) / (thick_of(much / a->thick) + haze);
            EACH(k) light.c[k] = light.c[k] * (1.f - part) + mist.c[k] * part;
            sunward = mul(toward, part * part);
            narrow = 10.f;
        }
        json_key(o, "fog");
        json_open(o, '{');
        say(o, "height", low * 100.f);
        say(o, "density", haze);
        say(o, "falloff", falls_of(1400.f));
        say3(o, "light", light);
        say3(o, "sunward", sunward);
        json_key(o, "narrow");
        json_real(o, (double)narrow);
        say(o, "rays", a->rays);
        if (lies) {
            json_key(o, "mist");
            json_open(o, '{');
            say(o, "density", thick_of(much / a->thick));
            say(o, "falloff", falls_of(mostf(by, .2f)));
            say(o, "offset", (up - low) * 100.f);
            json_close(o, '}');
        }
        json_close(o, '}');
    }
    json_close(o, '}');
}
