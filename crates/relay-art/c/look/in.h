// What the files of c/look share.
#pragma once
#include "look/guise.h"
#include "mesh/bvh.h"
#include <math.h>

// ---- hue.c: colours as an eye tells them apart, and the picture all swatches lie in
typedef struct { float l, a, b; } Lab;
LIST(Lab, Labs);
Lab guise_hue_lab(V3 linear);
V3 guise_hue_light(Lab c);                                     // held to what a screen shows
float guise_hue_far(Lab x, Lab y);
float guise_hue_srgb(float x);
float guise_hue_linear(float x);
static inline float guise_hue_chroma(Lab c) { return sqrtf(c.a * c.a + c.b * c.b); }
/// The colours a game has: `n` at most 64 of its own in four tones each, or the 1024 that come with this.
enum { HUES = 1024 };
typedef struct { Lab c[HUES]; size_t n; bool own; } Hues;
Hues guise_hue_all(const RGuise *l);
size_t guise_hue_nearest(const Hues *h, Lab c);
size_t guise_hue_beside(const Hues *h, Lab c, float by);
typedef enum { FINISH_MATTE, FINISH_GLOSS, FINISH_METAL, FINISH_GLOW } Finish_;
V2 guise_hue_place(size_t which, Finish_ f);                   // where a swatch lies in the picture, v up
GuiseSheet guise_hue_sheet(Mem *m, const Hues *h, const char *material);
/// A colour drawn towards the nearest of the look's own, `much` of the way; as it is where the look has none.
Lab guise_hue_drawn(const Hues *h, Lab c, float much);

// ---- tone.c: what a thing's surface looks like anywhere
typedef struct { size_t side; const uint8_t *px; } Mip;
typedef struct { Mip c[14]; size_t n; } Mips;
typedef struct { V3 color; float rough, metal, shade; V3 glow; float there; } Tone;
typedef enum { SLOT_SOLID, SLOT_CLEAR, SLOT_LEAF, SLOT_THREAD } SlotIs;   // seen through or bent by light; a card with leaves on it; a strip with hair on it
typedef struct { SlotIs is; Tone plain; bool pictured, inked, tint; Mips pic[GUISE_PICS]; const RStuff *stuff; } Slot;
LIST(Slot, Slots);
typedef struct {
    const Guised *g;
    Slots slots;
    const Ids *mat;
    const V2s *uv; const V3s *normal; const Rgbas *color; const Ids *part;     // NULL: none
    Tri3s tris; Bvh tree;                                // of every face that is solid; `face`: which each is
    Ids face;
    float over;                                          // more than 0: what lies on a face, no farther off, is what it looks like: it stands for that too
} Skin;
/// Everything there is to know of `g`; `tree` only when asked for.
Skin guise_tone_skin(Mem *m, const Guised *g, const GuiseHelp *help, bool tree, unsigned threads);
/// At a place of face `f`, `wide` metres seen at once.
Tone guise_tone_at(const Skin *s, uint32_t f, V3 share, float wide);
/// How much a point is of a head or a hand, 0 to 1.
float guise_tone_fine(const Guised *g, uint32_t point);
uint32_t guise_tone_slot(const Skin *s, uint32_t f);
/// The colour each part of a body has, all in all, `clearer` times as strong a swatch: what was put on by itself, and the skin. `crumb`: those that
/// are too small to be more than a speck, buttons and studs.
typedef struct { Labs c; Flags crumb; } Parts;
Parts guise_tone_parts(Mem *m, const Skin *s, const Hues *h, float clearer);
Lab guise_tone_calm(const Skin *s, const Parts *of, uint32_t f, Lab c);       // what face `f` shows, drawn to the colour of its part
V3 guise_tone_share(V3 p, const Tri3 *t);
Tri3 guise_tone_tri(const Mesh *m, uint32_t f);
Bytes guise_tone_png(Mem *m, const uint8_t *px, size_t side, unsigned channels, bool srgb);

// ---- cells.c: what is in a thing, by cells
typedef struct { size_t n[3]; V3 lo; float cell; Flags in; Ids face; } Cells;       // face: the nearest of its faces for one its skin runs through; UINT32_MAX
/// `thin`: a cell counts as in it when its middle is no farther than this share of it from the skin.
Cells guise_cells_of(Mem *m, const Skin *s, float cell, size_t pad, float thin, unsigned threads);
/// How large a cell is for a thing: `least_`, doubled until its longest side has no more than `most_` of them.
float guise_cells_wide(const Mesh *of, float least_, size_t most_);
static inline size_t guise_cells_at(const Cells *c, size_t x, size_t y, size_t z) { return (z * c->n[1] + y) * c->n[0] + x; }

// ---- form.c, voxel.c, leaf.c: other forms. Each answers with points and triangles, `mat` the slot each face had, and `tint` the colour of
//      those that only the form knows a colour of
/// Its loose pieces, a number a face; how many.
size_t guise_form_pieces(Mem *m, const Mesh *of, Ids *out);
Mesh guise_form_solid(Mem *m, const Skin *s, SlotIs is, float swell);         // the faces of one kind, points at one place made one, grown outward by `swell`
const char *guise_form_low(Mem *m, Skin *s, float most_, float crumb, float swell, unsigned threads, Mesh *out);
/// How far each point of a figure made with few faces is to draw back, so that what is worn over it stays over it.
void guise_form_covered(Mem *m, const Skin *s, const Mesh *io, unsigned threads, Floats *out);
const char *guise_form_clay(Mem *m, const Skin *s, float cell, float soft, size_t tris, float swell, uint32_t seed, unsigned threads, Mesh *out);
bool guise_form_fewer(Mem *m, const Mesh *of, size_t tris, Mesh *out);      // thin.c: about so many triangles; false: none would be left
bool guise_form_near(Mem *m, const Mesh *of, float off, Mesh *out);         // thin.c: as few as stay so near to it
V3s guise_form_ways(Mem *m, const Mesh *of);                 // thin.c: each point's way
void guise_leaf_clumps(Mem *m, const Skin *s, size_t many, unsigned round, float rough, Mesh *out);
void guise_leaf_fewer(Mem *m, Mesh *io, size_t many);          // of very many small pieces some, larger
void guise_leaf_round(Mem *m, const Skin *s, Mesh *io);        // cards of leaves lit as the round crown they are on, not each by itself
const char *guise_voxel(Mem *m, const RGuise *look, const Guised *g, const Skin *s, const Hues *h, float share, unsigned threads, Guised *out);

// ---- onto.c: a new form painted from the old one
void guise_onto_hangs(Mem *m, const Guised *g, const Skin *s, Guised *out, unsigned threads);
void guise_onto_swatches(Mem *m, const RGuise *look, const Guised *g, const Skin *s, const Hues *h, Guised *out, unsigned threads);
void guise_onto_pictures(Mem *m, const RGuise *look, const Guised *g, const Skin *s, const Hues *h, Guised *out, unsigned threads);
/// Card in the colour of what it is of, folded: the colours lie in its points, and one picture has the folds of all there is.
void guise_onto_cards(Mem *m, const RGuise *look, const Guised *g, const Skin *s, const Hues *h, Guised *out, unsigned threads);
GuiseSheet guise_onto_card(Mem *m, const char *material);
/// Colours in its points and one coarse grain over all, as an old console has them.
void guise_onto_pixels(Mem *m, const RGuise *look, const Guised *g, const Skin *s, const Hues *h, Guised *out, unsigned threads);
GuiseSheet guise_onto_pixel(Mem *m, const char *material);
/// A sheet of light alone as if it were kneaded: `set` its pictures.
void guise_onto_kneaded(Mem *m, const Slot *set, double across, uint32_t side, unsigned threads, GuiseSheet *out);
void guise_onto_normals(Mem *m, Mesh *io, float sharp);        // 0: every face flat

// ---- paint.c: the pictures a thing has, in another hand
void guise_paint_over(Mem *m, const RGuise *look, const Guised *g, const Skin *s, const Hues *h, Guised *out, unsigned threads);

// ---- luck without a state
static inline uint32_t chance(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; return x ^ x >> 16; }
static inline float chance01(uint32_t x) { return (float)(chance(x) >> 8) * (1.f / 16777216.f); }
#define LOOK_NEW(m, T) ({ size_t cap_ = 0; (T *)mem_grow(m, NULL, &cap_, 1, sizeof(T)); })
const char *guise_say(Mem *m, const char *how, ...) __attribute__((format(printf, 2, 3)));
