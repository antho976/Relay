// The camera: a lens on a 36 mm picture, or a flat view; put so that what is asked for fills the picture, and focused. The C of
// src/render/eye.rs.
#pragma once
#include "render/sample.h"

/// How a camera goes about in some time: `spin` radians round `about`; to its own right and up; and metres.
typedef struct { V3 about; float spin, pan[2]; V3 shift; } EyeGoes;
/// `back`: from what is looked at to the eye. `half`: half of what is seen across and up, at 1 metre off, or anywhere for a flat view;
/// `off`: how far the picture's middle is from straight ahead, measured as `half` is. `lens`: its radius in metres, `focus` how far off
/// it is sharp. `go`, if it `goes`: how it goes about while the picture is taken; this is where it is half way through.
typedef struct { V3 at, right, up, back; float half[2], off[2]; bool flat; float lens, focus; bool goes; EyeGoes go; } Eye;

typedef struct { bool is; V3 at; } MaybeV3;
typedef struct { bool is; float x; } MaybeF;
/// What is asked of a camera: src/render/eye.rs, View, but for what is said by name, which whoever asks has looked up.
typedef struct {
    float turn, tilt, roll;
    MaybeV3 from, to;
    float lens;
    bool flat;
    MaybeF across;
    float fill;
    MaybeF fstop;
    MaybeV3 focus;
    float spin, pan[2];
    V3 speed;
} View;
View eye_view(void);
bool eye_goes(const View *v, V3 middle, EyeGoes *out);
void eye_ways(const View *v, V3 middle, V3 out[3]);
/// The camera for a picture of `size` that all `points` fill.
Eye eye_fit(const View *v, const uint32_t size[2], const V3 *points, size_t n, V3 middle, float reach);
/// Moved back so far that it is over the floor.
Eye eye_over(Eye e, float floor, float least);
Eye eye_gone(const Eye *e, const EyeGoes *g, float by);
/// The ray through a place of the picture, 0 to 1 across and down, `when` (0 to 1) in the time it takes; a lens takes two numbers of `r`,
/// or with none is looked through in the middle.
void eye_ray(const Eye *e, float x, float y, float when, Sampler *r, V3 *o, V3 *d);
void eye_along(const Eye *e, V3 way, V3 d, float out[2]);
Eye eye_part(const Eye *e, const float part[4]);
void eye_pixels(const Eye *e, uint32_t across, float out[2]);
float eye_pixel(const Eye *e, V3 p, uint32_t across);
void eye_see(const Eye *e, V3 p, float out[2]);
/// The same, for where very many are asked for.
static inline void eye_saw(const Eye *e, V3 p, float out[2]) {
    const V3 q = sub(p, e->at);
    const float z = e->flat ? 1.f : mostf(-dot(q, e->back), 1e-9f);
    out[0] = ((dot(q, e->right) / z - e->off[0]) / e->half[0] + 1.f) / 2.f;
    out[1] = (1.f - (dot(q, e->up) / z - e->off[1]) / e->half[1]) / 2.f;
}
static inline void eye_slope(const Eye *e, float x, float y, float out[2]) {
    out[0] = (x * 2.f - 1.f) * e->half[0] + e->off[0]; out[1] = (1.f - y * 2.f) * e->half[1] + e->off[1];
}
