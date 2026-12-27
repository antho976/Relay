// What makes a picture of a thing a picture of a place: haze and smoke, embers, a halo, what is far behind, and the last touch of
// colour. Here is what is asked for, as it is once read; the C of src/render/mood.rs, but for the reading of it, which is `ask`'s.
#pragma once
#include "render/eye.h"

/// A place: three numbers, or the name of a thing, a material or a bone in the picture and how far off it.
typedef struct { const char *of; V3 at; } Spot;

typedef struct {
    float much;
    V3 color;
    MaybeV3 far;               // its colour far behind the subject, when that is another
    float ahead;
    MaybeF low;                // how high it lies, in metres; everywhere when none
    float uneven;
    MaybeF billows, reach;
} HazeAsk;

typedef struct {
    Spot from;
    const char *kind;
    MaybeF size;
    float much;
    MaybeV3 color;
    bool burns;                // whether `fire` is said: hot, cool
    V3 fire[2];
    float glow, wind[2];
    MaybeF time;
    uint32_t seed;
    bool solid;                // it goes round what stands in its way
    MaybeF round;              // seconds after which it begins again, of one that goes off once
    float pace, comes;         // how fast its time goes, times the usual; how high up it comes in, a share of its height
} SmokeAsk;
