// What things are made of: a glTF material with its pictures. The C of src/render/material.rs, but for what a material's name or its
// file says it is (`of_look`, `by_name`), which whoever reads those does.
//
// Handed in: a picture's pixels, whatever file they were in (c/file reads PNG; the Rust reads JPEG and WebP by crates); the fine tiles
// (`GrainAt`: stuff/grain.h has them); what a fire makes of a place, which goes by `burns` and the tile there.
#pragma once
#include "mesh/mesh.h"
#include "render/eye.h"
#include "render/surface.h"
#include "live/live.h"

/// A picture on a surface, wide * high pixels: neither side is 0. `px`: all of them, four bytes each; or NULL, and it is held tight (tight.c): where each
/// cell of eight by eight begins in `bits`. Whoever may be handed one of a material asks `picture_at`.
typedef struct { size_t wide, high; const Rgba *px; const uint32_t *cells; const uint8_t *bits; } Picture;
enum { PICTURE_CELL = 3, PICTURE_HEAD = 8 };
/// The pixel `x` across and `y` down, both within it.
static inline Rgba picture_dot(const Picture *p, size_t x, size_t y) {
    if (p->px) return p->px[y * p->wide + x];
    const uint8_t *q = p->bits + p->cells[(y >> PICTURE_CELL) * ((p->wide + 7) >> PICTURE_CELL) + (x >> PICTURE_CELL)];
    const size_t bit = ((y & 7) << PICTURE_CELL | (x & 7)) * q[7];
    uint64_t v;
    memcpy(&v, q + PICTURE_HEAD + (bit >> 3), 8);
    v >>= bit & 7;
    const uint32_t n[4] = {q[4] & 15u, q[4] >> 4, q[5] & 15u, q[5] >> 4};
    Rgba o;
    for (int k = 0; k < 4; k++) { o.c[k] = (uint8_t)(q[k] + (v & ((1u << n[k]) - 1))); v >>= n[k]; }
    if (q[6]) { o.c[1] = (uint8_t)(o.c[1] + o.c[0]); o.c[2] = (uint8_t)(o.c[2] + o.c[0]); }
    return o;
}
/// `of` held tight, in `m`; false, and nothing done, where that saves too little or it is a small one.
bool picture_tight(Mem *m, const Picture *of, unsigned threads, Picture *out);
/// All its pixels one after another: its own, or unpacked into `m`.
const Rgba *picture_whole(Mem *m, const Picture *of);
size_t picture_bytes(const Picture *of);
/// A picture as a material lays it: two rows of a transform on the file's UVs, v down. None where `of` is null.
/// `hard`: its pixels as they are, squares where they are seen large.
typedef struct { const Picture *of; float by[2][3]; bool hard; } MatLaid;
MatLaid material_laid(const Picture *of, float scale);

/// What the fine tiles add at a place (`share`: how much of it is of the tile asked for), and the number of the one that lies there.
typedef struct { float lean[2], tone, rough, share, spread; } GrainAdds;      // `spread`: how uneven the surface is that is too fine to be seen (stuff/grain.h)
/// Where a place is on a mesh's second set of UVs, and how a leaning in the frame of that is one in the first's.
typedef struct { V2 at; float turn[2][2]; } GrainOn;
typedef struct {
    const void *of;            // null: none
    bool (*at)(const void *of, V2 uv, const V2 *second, float wide, uint8_t tile, GrainAdds *out);
    uint8_t (*number)(const void *of, V2 uv);
    float by;                  // how many times they go over one of its UVs
    bool second;               // they lie by the mesh's second set of UVs ("uv_fine")
} GrainAt;

typedef enum { HOLES_NONE, HOLES_CUT, HOLES_BLEND } Holes;
/// What a groom's strips say of the hair they stand for. `kind`: which of a picture's hair it is, or HAIR_NONE.
typedef struct { float dense, shine, wet, thin; uint32_t kind; } Strips;
#define HAIR_NONE UINT32_MAX
/// What is laid on by how a thing faces, in the world's metres (cover.rs): what lies at a place. `marks`: how worn and how dirty it is,
/// how wet a land is and how much of a path, and the number of its piece; `foot`: how many metres one look covers; `far`: its colours on
/// the whole will do. `uv` and `ways` (the mesh's own there) for one that `follows` them, or null.
typedef struct { V3 color; float rough; V3 ns; } Lies;
typedef struct { const void *of; bool follows; void (*lies)(const void *of, V3 p, V3 n, const float marks[5], float foot, bool far, const V2 *uv, const V3 *ways, Lies *out); } Cover;
/// Water (water.rs): `murk`, what is in it, its colour and how much of it a metre has. `top`: its face at a place, seen so wide at once;
/// `there`: how much of falling water is there.
typedef struct { float lean[2], white, rough; V3 color; } WaterTop;
typedef struct {
    const void *of;
    bool falls;
    MaybeV3 murk;
    float per;
    void (*top)(const void *of, V2 uv, V3 vertex, float wide, WaterTop *out);
    float (*there)(const void *of, V2 uv, V3 vertex, float foot);
} Water;

typedef struct {
    const char *name;
    V3 color;
    MatLaid color_map;
    float alpha;
    Holes holes;
    float cut;                 // HOLES_CUT: gone where the picture's alpha is under this
    float metal, rough;
    MatLaid orm_map, normal_map;  // roughness in green, metal in blue
    float bump;                // how far the normal map leans
    GrainAt grain;
    V3 emit;
    MatLaid emit_map;
    Live live;                 // how its light changes; whoever makes a picture asks for the moment (ask/draw.c)
    float coat, coat_rough, glass, ior, shine;
    MatLaid clear_map;         // red: how much of its glass is glass there; the rest is as matte as any other thing of its colour
    bool thin;
    bool lens;                 // the clear of an eye: it need not close, and light aimed for under it is found bent (render/lens.h)
    V3 back;                   // of the light that falls through it into a pupil, how much goes back the way it came
    V3 absorb, dye;
    float soft;
    uint8_t soft_on;
    float over;
    V3 sheen;
    MaybeV3 other, wear, dirt;
    bool tint, dyed;
    const GlassTable *table;
    const Cover *cover;       // or null
    const Water *water;       // or null
    bool hair;                 // strips that stand for it
    Strips strips;
    bool layered;
    uint8_t burns;
    // Of a look (look/guise.h): in how many steps light falls on it, 0 for as it falls; the line round what is drawn, which only the eye sees, and
    // only from its front.
    uint8_t bands;
    bool ink;
} Material;
LIST(Material, Materials);

/// A point of a surface with everything read there.
typedef struct { Surface surface; V3 emit; bool bumped; V3 bump; float soft; } Read;

/// How bright each of the 256 steps of a screen's picture is. The Rust has it once for the program; here whoever draws makes it.
typedef struct { float t[256]; } Linear;
void material_linear(Linear *out);
float material_to_linear(float c);
float material_to_srgb(float c);
Material material_plain(void);
/// A table of what its glass keeps, where it is rough.
void material_ready(Mem *m, Material *a, unsigned threads);
void material_as_pane(Material *a);
void material_tint_over(Material *a, V3 c, float depth);
bool material_pane(const Material *a);
bool material_needs_uv(const Material *a);
V3 material_mean(const Linear *l, const Picture *p);
V3 material_mean_emit(const Material *a, const Linear *l);
/// Which way the hair goes that a strip shows at a place of its picture.
V3 material_runs(const Material *a, V2 uv, V3 across, V3 down);
/// How much of it is glass at a place of its picture.
float material_clear(const Material *a, V2 uv);
V3 material_tint(const Material *a, const Linear *l, V2 uv);                 // its colour there, with nothing of its vertices
/// How much of the surface is there. `vertex`: what the vertices say of it.
float material_there(const Material *a, const Linear *l, V2 uv, float vertex);
/// The same, seen with `cos` between the way and the surface's own: thin cloth hides more from the side.
static inline float material_from(float there, float cos) { return 1.f - powf(1.f - there, 1.f / mostf(fabsf(cos), .08f)); }
/// Light that stands in the air, a card of a flame: it is seen through, and all it sends is added to what is behind it. So many of these lie behind one another that to
/// meet one of them by chance is a picture of dots.
static inline bool material_sheds(const Material *a) { return a->holes == HOLES_BLEND && a->over <= 0.f && a->glass <= 0.f && !a->hair && !a->ink && !a->water && !a->layered && (a->emit.c[0] > 0.f || a->emit.c[1] > 0.f || a->emit.c[2] > 0.f); }
static inline bool material_slants(const Material *a, float there) { return !(a->over <= 0.f || a->holes != HOLES_BLEND || there <= 0.f || there >= 1.f); }
/// `ior` is ahead over behind, for glass; `least` the roughness (squared) it is taken to have at least; `wide` how many metres of it are
/// seen at once.
void material_read(const Material *a, const Linear *l, V2 uv, V3 vertex, float ior, float least, float wide, Read *out);
/// The same where fine tiles may lie by the second set; `on`: NULL for no such.
void material_read_on(const Material *a, const Linear *l, V2 uv, const GrainOn *on, V3 vertex, float ior, float least, float wide, Read *out);
