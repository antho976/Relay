// What the files of c/caught share: one stuff of a model, with its pictures read pixel by pixel as they lie on it.
#pragma once
#include "ask/look.h"
#include "base/sort.h"
#include "caught/caught.h"
#include "review/cut.h"
#include <float.h>

#define SAY(...) ask_say(m, __VA_ARGS__)
#define CAUGHT_NONE UINT32_MAX
/// The pictures of a stuff over one grid as fine as its colour, or half, a third .. of that where it has more than `CAUGHT_SIDE` a side.
enum { CAUGHT_SIDE = 2048, CAUGHT_LEAST = 256, CAUGHT_TILE = 64, CAUGHT_RIM = 8, CAUGHT_WIDE = CAUGHT_TILE + 2 * CAUGHT_RIM };
typedef struct {
    const BodyOf *b;
    const Material *a;
    const V2s *uv;
    uint32_t mat;
    unsigned threads;
    float cube[1025];            // cube roots of 0 to 1
    float light[256];
    size_t w, h;
    bool tiled;                  // laid again and again: the whole picture is in use, and a pixel is of no one triangle
    Ids tris, chart;             // its triangles; of each the piece of UVs it is in
    Floats metres;               // of each triangle: how long a pixel is on it
    Ids own;                     // of each pixel: which of `tris`, or CAUGHT_NONE
    V3s face;                    // of each triangle the way it faces
    double area;                 // of all of it, in square metres
    float pixel;                 // metres a pixel is long on most of it
} CaughtStuff;
/// Of one tile and a rim round it: `l` light as the eye has it (0 to 1), `n` how the relief leans, `r` roughness, `k` metal.
typedef struct { float l[CAUGHT_WIDE * CAUGHT_WIDE], n[2][CAUGHT_WIDE * CAUGHT_WIDE], r[CAUGHT_WIDE * CAUGHT_WIDE], k[CAUGHT_WIDE * CAUGHT_WIDE]; } CaughtTile;

/// The stuff of material `mat`; false: it has no picture to judge, or is glass, hair, light.
bool caught_stuff(Mem *m, const BodyOf *b, const V2s *uv, const Ids *slots, uint32_t mat, unsigned threads, CaughtStuff *out);
/// The pixels from (x, y) on, which may begin outside the picture; false: hardly any of the tile is in use.
bool caught_tile(const CaughtStuff *s, size_t tx, size_t ty, CaughtTile *out);
Rgba caught_dot(const CaughtStuff *s, const MatLaid *a, size_t x, size_t y);
/// The mean of `(2 r + 1)` squared pixels round each of the tile, where the rim has room for them.
void caught_mean(const float *of, int r, float *out);
/// Where a pixel is on the model.
V3 caught_at(const CaughtStuff *s, size_t x, size_t y, uint32_t *tri);
/// Of a triangle: the name of its part, "" where it has none.
const char *caught_name(const CaughtStuff *s, uint32_t tri);
static inline uint32_t caught_own(const CaughtStuff *s, int64_t x, int64_t y) {
    if (s->tiled) { x = ((x % (int64_t)s->w) + (int64_t)s->w) % (int64_t)s->w; y = ((y % (int64_t)s->h) + (int64_t)s->h) % (int64_t)s->h; }
    return x < 0 || y < 0 || x >= (int64_t)s->w || y >= (int64_t)s->h ? CAUGHT_NONE : s->own.p[(size_t)y * s->w + (size_t)x];
}

/// What was measured of a stuff's marks. Shares are 0 to 1, of the strength of its marks where nothing else is said.
typedef struct {
    double marks;                // of its surface under marks: colour that jumps by a twentieth of black to white within a few pixels
    double bare;                 // of the marks, without an answer
    double relief, shine, mesh;  // answered by each
    double spread;               // of its tiles that have more than a few unanswered ones
    double flat;                 // of what lies round the unanswered, quite without noise: print has a flat ground
    double rough, metal, dark, strong, lean, lean_all;       // of the unanswered: roughness, metal, how many are darker than what is round them, how strong, degrees of relief; degrees of all of it
    uint32_t x, y;               // the worst tile
    double worst;                // of that tile's marks, unanswered
} CaughtDrawn;
/// `marked`: of each pixel, how strong its mark is (1 to 127, in 254ths of black to white), 128 more for one darker than what is round it; 0: none.
void caught_drawn(Mem *m, const CaughtStuff *s, Flags *marked, CaughtDrawn *out);

/// The light marks of one piece of UVs. `n`: how many; `long_`: how long the middle one is, in metres; `sizes`: how far the logarithms of their sizes spread; `strengths`: how
/// their strengths spread, over their mean; `even`: how much more their number differs from place to place than strewing by chance does (1; gathered: many); `share`: of the piece, under them.
/// `clear`: how much lighter they are than what is round them (0 to 1), `noise`: how uneven that is; `dark`: marks darker than their ground, to each of light ones;
/// `ways`: 0 all lie one way, 1 every way; `slim`: how many times longer than wide.
typedef struct { size_t n, cells; double clear, noise, dark, ways, long_, slim, sizes, strengths, even, share, area; uint32_t x, y, chart; } CaughtStrewn;
LIST(CaughtStrewn, CaughtStrewns);
CaughtStrewns caught_strewn(Mem *m, const CaughtStuff *s, const Flags *marked);
/// A pixel's colour in linear numbers, and such a colour as the eye has it (OKLab).
V3 caught_linear(const CaughtStuff *s, size_t x, size_t y);
V3 caught_eye(V3 linear);

