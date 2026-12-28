// Where a model is not as a photograph has it, seen by the photograph's own camera: the places its outline is off, each with which way and how far
// to move what is there; and by place how its colour differs once the light of the whole is taken out.
#pragma once
#include "photo/find.h"
#include "review/apart.h"

typedef enum { PHOTO_MOVED, PHOTO_MISSING, PHOTO_EXTRA } PhotoKind;
/// `seen`: in the ground's pixels; `at`: on the model, where the outline is now; `by`: how to move it, in the world's metres, across the picture only;
/// `far`: how far it is off, metres; `size`: how wide and high, metres, what is missing or too much is; `tip`: 1 a tip, -1 a notch, 0 an edge.
/// `gap`: it lies within the outline: a hole that only one of them has, and `far` is half as far as that goes.
typedef struct { PhotoKind kind; bool gap; V2 seen; V3 at, by; float far, right, up, size[2]; int tip; uint32_t tri; } PhotoPlace;
LIST(PhotoPlace, PhotoPlaces);
/// `mean`: metres between the outlines, `most` at the worst place; `within`: the share of the outline that is off by less than a hundredth of the subject's longer side.
typedef struct { float mean, most, within, side; PhotoPlaces places; } PhotoOffs;
PhotoOffs photo_offs(Mem *m, const ApartGround *g, const PhotoRim *rim, const SeeCam *cam, size_t most_, unsigned threads);

/// A patch where the two differ in colour: `seen` its middle, on the ground; what each has there as it is on the picture, and how much lighter mine is than the
/// photograph after the whole was made alike; `apart`: how far, as eyes see it.
typedef struct { V2 seen; V3 at; Rgba theirs, mine; float lighter, apart; uint32_t tri; } PhotoTone;
LIST(PhotoTone, PhotoTones);
/// `grey`: the photograph has no colour, so that only light and dark are told apart.
typedef struct { Rgba theirs, mine; float lighter; PhotoTones places; bool grey; } PhotoToned;
PhotoToned photo_toned(Mem *m, const ApartGround *g, const SeeSeen *seen, const SeeCam *cam, size_t most_);
/// Where a pixel of what is seen lies.
V3 photo_there(const SeeSeen *seen, const SeeCam *cam, size_t i);
