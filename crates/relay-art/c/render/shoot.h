// A picture from its paths: more of them where it is not yet clean, then cleaned, then given the range of a screen. The C of
// src/render/shoot.rs, and of what is done to a film beside it: meter.rs, local.rs and relief.rs.
#pragma once
#include "file/png.h"
#include "render/eye.h"
#include "render/scene.h"

/// `samples`: most of them a pixel. `noise`: the error at which a part of the picture is done, as a share of a screen's range. `until`:
/// stop at that `shoot_now`, done or not, 0 for never; a picture that stops by the clock is not the same twice. `exposure`: what light is
/// made larger by before it is measured for noise. `clean`: it is to be cleaned: a part that is one plain surface needs less, as its
/// neighbours help it.
typedef struct { uint32_t size[2], samples; float noise; double until; uint32_t seed; Rules rules; float exposure; bool clean, quick; } Shot;
/// Seconds of a clock that only goes on.
double shoot_now(void);

/// What the paths brought, a pixel each: src/render/shoot.rs, Film. Those of its lists that are not wanted are empty.
typedef struct {
    size_t size[2];
    V3s light;
    Floats spread, clear, subject;
    V2s shade;
    Floats doubt;
    V3s color, normal;
    Floats dull;
    V2s hair;
    V3s glow, unsure, air;
    Floats veil;
    float mean;
    uint32_t top;
    float noise, worst;
    uint32_t worst_at[2];
    bool done, late;
    double sums[3];
    Reals spent;
    double took[2];
    float own;                              // how bright, as a screen shows it, the subject's colours are of themselves; 0: not known
} Film;
/// `stop`, asked before each part of the work, says whether to leave off: what is given then is of no use. May be null.
typedef struct { bool (*stop)(void *of); void *of; } Stop;

/// Follows paths until every part is as clean as asked, or its samples or the time are spent.
Film shoot_film(Mem *m, const RenderScene *s, const Eye *eye, const Shot *shot, const Stop *stop, unsigned threads);
/// The same and cleaned where the shot asks for it, a band of rows after another: only what is needed to print it, with its glow if `glow`.
Film shoot_develop(Mem *m, const RenderScene *s, const Eye *eye, const Shot *shot, bool glow, const Stop *stop, unsigned threads);
/// `rows` of them at a time, made up to whole tiles. How many changes nothing in the picture.
Film shoot_bands(Mem *m, const RenderScene *s, const Eye *eye, const Shot *shot, bool glow, size_t rows, const Stop *stop, unsigned threads);
/// Noise taken out: the light, how much is clear and the floor's light.
void shoot_cleaned(Mem *m, const Film *f, unsigned threads, V3s *light, Floats *clear, V2s *shade);
/// Bright places throw a halo round them. `long_`: the longer side of the whole picture this is, or is a part of.
void shoot_bloom(Film *f, float by, float exposure, float long_, unsigned threads);
/// A place in a pixel and a little over its edge, most often near its middle.
static inline float shoot_tent(float u) { return u < .5f ? sqrtf(2.f * u) - 1.f : 1.f - sqrtf(2.f - 2.f * u); }

typedef enum { TONE_NEUTRAL, TONE_AGX, TONE_ACES, TONE_PLAIN } Tone;
V3 print_tone(Tone tone, V3 c);
/// Linear light, times how much is there, and that.
typedef struct { float c[4]; } RenderPixel;
LIST(RenderPixel, RenderPixels);
typedef struct { size_t size[2]; RenderPixels px; } Print;
/// `on`: a colour behind everything, as it is to look on the screen, or null.
Print print_of(Mem *m, const Film *f, Tone tone, float exposure, const V3 *on, float shadow, unsigned threads);
Print print_glow(Mem *m, const Film *f);
Print print_empty(Mem *m, size_t wide, size_t high);
/// Smaller, each point the mean of all it stands for.
Print print_smaller(Mem *m, const Print *p, size_t wide, size_t high, unsigned threads);
/// Copied into this one at a place.
void print_put(Print *to, const Print *p, size_t x, size_t y);
Bytes print_rgba8(Mem *m, const Print *p, unsigned threads);
/// `soon`: one to be looked at now and not kept, some larger and there several times as soon.
Bytes print_png(Mem *m, const Print *p, bool deep, bool soon, unsigned threads);

// ---- meter.c: a place looked at as an engine's camera or an eye does it
enum { METER_LONG = 96, METER_SAMPLES = 24 };
void meter_small(const uint32_t size[2], uint32_t out[2]);
/// How many stops lighter all of it is shown, and how much more dark and bright parts are brought together.
typedef struct { float stops, hold; } MeterLook;
MeterLook meter_look(Mem *m, const Film *f, float exposure, float by);
/// Local exposure (local.rs). `by`: 0 not at all, 1 all that is large as light as the middle.
void meter_even(Film *f, float by, float exposure, float long_, unsigned threads);
/// What a flat picture's shape was (relief.rs), for a 2D game to light it by. `span`: how far off along the view its nearest and
/// farthest are.
typedef struct { Print normal, depth; } RenderRelief;
RenderRelief sprite_of(Mem *m, const RenderScene *s, const Eye *eye, const uint32_t size[2], uint32_t seed, const float span[2], unsigned threads);
RenderRelief sprite_smaller(Mem *m, const RenderRelief *r, size_t wide, size_t high, unsigned threads);
/// The two as files; `down`: green points down, as Unreal has it.
void sprite_files(Mem *m, const RenderRelief *r, bool bits16, bool down, Bytes out[2]);
