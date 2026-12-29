// What the files that draw marks share: a canvas in metres, shapes on it, and how far off their edge each place is.
#pragma once
#include "decal/decal.h"
#include "tex/noise.h"

#define TAU 6.28318530717958647692f
LIST(float, Field2);
/// One mark being drawn. Its middle is (0, 0), x to the right and y up, in metres. Each list is a number for each pixel, rows from the top.
/// `there`: how much of it there is, 0 to 1; `high`: metres it stands over what it lies on.
typedef struct {
    Mem *m;
    const DecalAsk *ask;
    size_t w, h;
    float px, wide, tall;      // metres: of a pixel, and of the mark
    uint32_t nth, seed;
    Field2 there, high, rough, metal;
    V3s color, glow;           // glow: empty until something glows
} Canvas;
static inline float at_x(const Canvas *c, size_t i) { return ((float)i + .5f - (float)c->w * .5f) * c->px; }
static inline float at_y(const Canvas *c, size_t j) { return ((float)c->h * .5f - (float)j - .5f) * c->px; }

// ---- chance
typedef struct { uint32_t seed; int32_t n; } Luck;
static inline float luck(Luck *l) { return noise_unit(noise_hash(l->n++, 7919, 0, l->seed)); }
static inline float luck_to(Luck *l, float a, float b) { return a + (b - a) * luck(l); }
/// Many small and few large, 0 to 1.
static inline float luck_few(Luck *l) { const float a = luck(l); return a * a * a; }

// ---- patterns: `size` metres a feature, 0 to 1 and .5 in the middle
static inline float flat_noise(float x, float y, uint32_t seed) { return .5f + .72f * noise_smooth(v3(x, y, .37f), seed, (Wrap){0}); }
float decal_fbm(float x, float y, float size, int octaves, uint32_t seed);
/// Of a sheet of points, one a square: how far the nearest is, the second, and a number of the nearest's own.
typedef struct { float near, next, own, dx, dy; } Cells2;
Cells2 decal_cells(float x, float y, float size, uint32_t seed);
static inline float rise(float a, float b, float x) { const float t = withinf((x - a) / (b - a), 0.f, 1.f); return t * t * (3.f - 2.f * t); }
static inline float mixf(float a, float b, float t) { return a + (b - a) * t; }
V3 decal_hex(const char *t);

// ---- shapes
/// A drop, or a stroke that goes from one width to another.
typedef struct { float ax, ay, bx, by, ra, rb; } Stroke;
LIST(Stroke, Strokes);
static inline Stroke dab(float x, float y, float r) { return (Stroke){x, y, x, y, r, r}; }
/// How far each place is outside of them all, below 0 inside; where they come near each other they run together, over `soft` metres.
Field2 decal_blend(const Canvas *c, const Strokes *of, float soft);
/// The same without running together: the nearest. `along`: may be NULL; how far along its stroke the nearest place is, plus the stroke's number.
Field2 decal_near(const Canvas *c, const Strokes *of, float far, Field2 *along);
/// How far off the edge of a shape each place is, below 0 inside, from how much of each pixel it covers.
Field2 decal_edge(const Canvas *c, const Field2 *cover);
void decal_blur(const Canvas *c, Field2 *f, float metres);
Field2 decal_none(const Canvas *c, float value);
static inline float covers(const Canvas *c, float off) { return withinf(.5f - off / c->px, 0.f, 1.f); }
/// Closed outlines, in and out by which way they go round: how much of each pixel they cover, added to `to`.
LIST(V2, Loop2);
LIST(Loop2, Loops2);
void decal_fill(const Canvas *c, const Loops2 *of, Field2 *to);

// ---- letters (letter.c)
/// A line of text in one of the fonts, as outlines: capitals `size` high, its middle at `x` and its foot at `y`; pressed together where it would be wider than `most_`.
void decal_line_in(const Canvas *c, const char *t, size_t n, bool serif, float x, float y, float size, float most_, Loops2 *out);
float decal_wide(const Canvas *c, const char *t, size_t n, bool serif, float size);
/// By hand: strokes of a finger or a can, `thick` wide. Gives how wide it became.
float decal_by_hand(const Canvas *c, const char *t, size_t n, float x, float y, float size, float thick, float wild, Luck *l, Strokes *out);

// ---- the kinds
/// Puts a colour on a place, over what is there already.
static inline void put_on(Canvas *c, size_t i, float there, V3 color, float rough) {
    if (!(there > 0.f)) return;
    const float had = c->there.p[i], all = there + had * (1.f - there), t = there / mostf(all, 1e-6f);
    c->color.p[i] = lerp(c->color.p[i], color, t);
    c->rough.p[i] = mixf(c->rough.p[i], rough, t);
    c->metal.p[i] *= 1.f - t;
    c->there.p[i] = all;
}
/// Lays a fluid of a kind where `cover` says; `thin`: how much less of it lies there, or NULL.
void decal_lay(Canvas *c, const char *kind, Field2 *cover, const Field2 *thin);
void decal_run(Canvas *c, Luck *l, float x, float y, float long_, float wide_, Strokes *s, Strokes *ends);
/// What a shape covers, its edge pushed in and out by so many metres, in a pattern so large.
Field2 decal_ragged(const Canvas *c, const Field2 *off, float rough, float grain);
/// What is written on this one, or what is usual.
const char *decal_said(const Canvas *c, const char *const *usual, size_t n);
typedef void (*Drawer)(Canvas *c);
void decal_fluid(Canvas *c), decal_puddle(Canvas *c), decal_leak(Canvas *c);                                   // fluid.c
void decal_dirt(Canvas *c), decal_moss(Canvas *c), decal_leaves(Canvas *c);                                     // ground.c
void decal_steps(Canvas *c), decal_tyre(Canvas *c);                                                            // track.c
void decal_crack(Canvas *c), decal_bullet(Canvas *c), decal_burn(Canvas *c), decal_scratch(Canvas *c);           // broken.c
void decal_poster(Canvas *c), decal_graffiti(Canvas *c), decal_road(Canvas *c), decal_line(Canvas *c), decal_sign(Canvas *c), decal_writing(Canvas *c), decal_sigil(Canvas *c);     // poster.c, spray.c, road.c
void decal_own(Canvas *c);                                                                                    // sheet.c: the edge alone, what it is of comes after
float decal_round(const Canvas *c, float x, float y, float size, float stretch, int octaves, uint32_t seed);     // a pattern that meets itself end to end
static inline bool like(const Canvas *c, const char *word) { return c->ask->like && !strcmp(c->ask->like, word); }
/// The colour asked for, or this one.
static inline V3 dye(const Canvas *c, const char *usual) { return c->ask->colored ? v3((float)c->ask->color.c[0], (float)c->ask->color.c[1], (float)c->ask->color.c[2]) : decal_hex(usual); }
static inline float wet_of(const Canvas *c, float usual) { return c->ask->wet >= 0. ? (float)c->ask->wet : usual; }
