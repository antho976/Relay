// Smoke, fire and blasts for a game: a real simulation (c/fluid) drawn as a sheet of frames, lit from six sides at once so that a
// game can light it as it likes, and once by a lamp of our own for one that does not. The C of src/effect.
//
// Not here: writing the files and the film (`op_effect`: the service's, and video.rs). Whoever fills an `EffectAsk` without `effect_read`
// keeps within the limits said at its parts.
#pragma once
#include "file/bytes.h"
#include "fluid/fluid.h"
#include "file/json.h"

typedef struct {
    Text kind;                   // one of plume_kinds, or "blast"
    uint32_t size, frames;       // the whole sheet's longer side in pixels: a power of two from 128 to 8192; 1 to 256
    uint32_t cols;               // a power of two up to 256; 0 when not said
    float fps;
    bool looped;
    V3 color, fire[2];           // and what burns: its middle, and its cooler edge
    float glow, thick, wind;
    uint32_t seed;
    float pace;                  // how many steps of the air a frame is
    bool sixway, vectors, normal, video;
} EffectAsk;
/// What a kind is when nothing more is said: `fills` is what of its box it is ever seen in: how far to a side, up and down.
typedef struct { V3 color, fire[2]; float pace; bool looped; float thick, glow, fills[3]; } EffectUsual;
EffectUsual effect_usual(Text kind);
EffectAsk effect_plain(Text kind);                                       // one of which nothing is said but its kind
/// Reads an ask (read.c); `out`: the path of the first picture, a .png. False: what is wrong was told to `s`.
bool effect_read(Star *s, const Json *v, EffectAsk *ask, Text *out);
bool effect_plume(const EffectAsk *ask, size_t high, Plume *out);        // what makes it, for frames so many pixels high; false: no such kind

typedef struct { const char *end; Bytes png; } EffectPicture;
LIST(EffectPicture, EffectPictures);
LIST(Bytes, EffectFrames);
typedef struct {
    EffectPictures pictures;     // the end of each one's name, and its bytes
    Text told;                   // JSON
    Bytes preview;
    EffectFrames film;           // it moving, over a dark ground, three bytes a pixel, when that was asked for; one that goes round is there three times
    size_t film_size[2];
} EffectMade;
bool effect_draw(Mem *mem, const EffectAsk *ask, unsigned threads, EffectMade *out, Wrong *w);

/// For a game's own shader, square pictures `one` wide at those steps of the air, `cols` beside each other: how much light from the
/// eye gets to it, its own light hot and warm, how much of it is there; half as large, how much light gets to it from four sides; and a
/// quarter as large, how far it goes until the next, `goes` of a picture at the most. `on`: how much of it is left in a picture.
typedef float (*EffectOn)(void *of, size_t i);
bool effect_numbers(Mem *mem, const EffectAsk *ask, PlumeSteps steps, size_t cols, size_t one, float goes, EffectOn on, void *of, unsigned threads, Bytes out[3]);
void effect_card(const EffectAsk *ask, float out[3]);                    // how wide a square picture is, how high, how far under its source
