// Seeing a body fast: which triangle is at each pixel, how far off, and a plain studio picture of it with its materials, a shadow and its
// creases darkened. Tens of milliseconds, the same bytes on any number of threads; c/render makes the fine pictures. The C of
// src/review/see.rs.
#pragma once
#include "review/body.h"
#include "file/bytes.h"

#define SEE_NONE UINT32_MAX
/// What is at each pixel: the nearest triangle, or SEE_NONE, and how far off it is, along where the camera looks.
typedef struct { size_t w, h; Ids tri; Floats z; } SeeSeen;
/// A camera, or a part of what one sees. `off`: how far the middle of this picture is from the lens's own, in halves of it.
typedef struct { Eye eye; float off[2]; } SeeCam;
SeeCam see_crop(const SeeCam *c, const float box[4]);           // in shares: left, top, right, bottom
V2 see_at(const SeeCam *c, V3 p);                               // where a point is in the picture, 0 to 1 across and down
void see_ray(const SeeCam *c, float x, float y, V3 *o, V3 *d);
float see_far(const SeeCam *c, V3 p);                           // how far off a point is, along where the camera looks
float see_pixel(const SeeCam *c, size_t w, float z);            // metres a pixel is wide at a distance

/// `only` leaves the other triangles out; `lets` is asked for each place of a triangle whether it is there, of those alone that `holed`
/// names. Any may be NULL.
typedef struct { const void *of; bool (*only)(const void *of, uint32_t t); bool (*lets)(const void *of, uint32_t t, V3 share, size_t x, size_t y); bool (*holed)(const void *of, uint32_t t); } SeeAsk;
SeeSeen see_seen(Mem *m, const Mesh *s, const SeeCam *cam, const size_t size[2], const SeeAsk *ask, unsigned threads);
/// A camera on a whole body from a side: `turn` 0 is its front, 90 its left, 180 its back.
SeeCam see_eye(Mem *m, const Mesh *s, float turn, float tilt, const size_t size[2], float fill);
SeeCam see_around(Mem *m, const V3 *points, size_t n, const View *v, const size_t size[2]);
/// Where the main light stands, from the camera: degrees to its right and up; and how bright. `clean`: no weave of
/// its shadow's own dots over what it falls on aslant, for looking at a surface; its shadows begin a little farther from what throws them.
/// `clay`: no materials, one grey in a light of its own (see_clay.c), whatever `key` says.
typedef struct { float turn, tilt, key; bool clean, clay; } SeeLight;
#define SEE_LIGHT ((SeeLight){-38.f, 42.f, 1.f, false, false})
#define SEE_CLAY ((SeeLight){-56.f, 38.f, 1.f, true, true})
enum { SEE_SLICES = 2, SEE_STEPS = 6 };
typedef struct { int32_t x, y; float far; } SeeStep;               // so many pixels away, and that length by itself
/// What clay looks like at a pixel whose surface looks along `way`, as light: all it asks is how far off each pixel is.
typedef struct { const SeeCam *cam; const SeeSeen *g; V3 key, fill, half, row[3]; float wrap, gain, wide; V2 way[4 * SEE_SLICES]; SeeStep step[4 * SEE_SLICES][4][2][SEE_STEPS]; } SeeClay;
SeeClay see_clay_of(const Mesh *s, const SeeCam *cam, const SeeSeen *g, SeeLight light);
void see_clay_whole(SeeSeen *g);
float see_clay(const SeeClay *c, size_t i, V3 way);
/// A picture with what is behind it left clear: straight colours, eight bits.
typedef struct { size_t w, h; Rgbas px; } SeePhoto;
/// Draws a body with its materials, each pixel `fine` by `fine` times.
SeePhoto see_photo(Mem *m, const BodyOf *b, const Mesh *s, const SeeCam *cam, const size_t size[2], size_t fine, SeeLight light, unsigned threads);
/// The same at one look a pixel. `only`, if it is not NULL: the pixels that are asked for, the others stay empty. `seen`, if it is not NULL: what is at each pixel,
/// asked for or not, with nothing left out for a hole in a material.
SeePhoto see_lit(Mem *m, const BodyOf *b, const Mesh *s, const SeeCam *cam, const size_t size[2], SeeLight light, const Flags *only, unsigned threads, SeeSeen *seen);
/// The light that comes from each pixel, as grey, before a screen's tone is laid over it; 0 where nothing is.
Floats see_bare(Mem *m, const BodyOf *b, const Mesh *s, const SeeCam *cam, const size_t size[2], size_t fine, SeeLight light, unsigned threads);
/// Which way the surface looks at each pixel, by the camera's own right, up and back.
V3s see_facing(Mem *m, const Mesh *s, const SeeCam *cam, const SeeSeen *g, unsigned threads);
V3 see_weights(V3 p, V3 a, V3 b, V3 c);                         // how much of each corner a point on a triangle is

/// A picture for the agent, put together of others.
typedef struct { size_t w, h; Rgbas px; } SeePaper;
SeePaper see_paper(Mem *m, size_t w, size_t h);
void see_dot(SeePaper *p, int64_t x, int64_t y, Rgba c);
void see_put(SeePaper *p, const SeePhoto *of, size_t x, size_t y);
void see_fill(SeePaper *p, size_t x, size_t y, size_t w, size_t h, Rgba c);
void see_frame(SeePaper *p, int64_t x, int64_t y, int64_t w, int64_t h, Rgba c);
/// Words in small capitals, on a dark ground so they read on anything; how wide they are.
int64_t see_say(SeePaper *p, const char *text, int64_t x, int64_t y, int64_t big, Rgba c);
Bytes see_png(Mem *m, const SeePaper *p);
Bytes see_clear(Mem *m, const SeePhoto *p);                     // a photo with its clear ground kept clear
static inline size_t see_tokens(const SeePaper *p) { return (p->w * p->h + 749) / 750; }
