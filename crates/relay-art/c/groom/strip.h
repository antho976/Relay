// What the files that make strips of hair share: the picture they draw on (sheet.c), a strip and its kinds.
#pragma once
#include "groom/cards.h"
#include "groom/in.h"

// ---- sheet.c: hairs drawn as lines, each pixel with its colour, how much is there, how much light gets to it, whose hair it is and its ways
/// What a hair is drawn with. lean: which way its lock is round there, -1 to 1 across. tilt: how far its face is turned along it, as a slope.
typedef struct { V3 color, glow; float light, id, rough, lean, tilt; } GroomInk;
/// Light, hair, roughness, the way out to the side, how far across the picture it goes on its way down, and the way out along it.
typedef struct { float c[6]; } GroomMore;
LIST(GroomMore, GroomMores);
/// long_: how long a pixel is over how wide, on the strip it is laid on. glow: the light it gives itself; empty where none does.
typedef struct { Mem *m; size_t wide, high; V3s color, glow; Floats there; GroomMores more; float long_; } GroomSheet;
LIST(GroomSheet, GroomSheets);
typedef struct { size_t x, y, wide, high, side; } GroomSpot;
LIST(GroomSpot, GroomSpots);
static inline float bright_of(V3 c) { return 0.2126f * c.c[0] + 0.7152f * c.c[1] + 0.0722f * c.c[2]; }
static inline float seen_of(float c) { return c <= .0031308f ? c * 12.92f : 1.055f * powf(c, 1.f / 2.4f) - .055f; }      // render's material_to_srgb
static inline uint8_t byte_of(float x) { x = withinf(x, 0.f, 1.f) * 255.f + 0.5f; return x > 0.f ? (uint8_t)x : 0; }
/// A place on it as a mesh says it: `x` across, `v` down from its top.
static inline V2 spot_uv(const GroomSpot *s, float x, float v) {
    float a = ((float)s->x + 1.f + withinf(x, 0.f, 1.f) * ((float)s->wide - 2.f)) / (float)s->side, b = ((float)s->y + 1.f + withinf(v, 0.f, 1.f) * ((float)s->high - 2.f)) / (float)s->side;
    return (V2){{a, 1.f - b}};
}
/// The smallest square that holds all of them, and where each lies: `at` has their sizes.
size_t groom_room(GroomSpots *at);
GroomSheet groom_sheet_new(Mem *m, size_t wide, size_t high);
void groom_sheet_ground(GroomSheet *s, V3 color, float light);
/// A piece of hair, `half` as wide as it is, over what is there; `much`: how much of what is behind it hides.
/// What half a line's width, in pixels for one that runs straight down, is times for one from a to b on a picture whose pixels are `pixel` metres wide and high: where
/// they are four times as high as wide, one that crosses is otherwise drawn up to four times too thick.
float groom_sheet_aslant(V2 a, V2 b, V2 pixel);
void groom_sheet_line(GroomSheet *s, V2 a, V2 b, float half, float much, const GroomInk *ink);
void groom_sheet_lit(GroomSheet *s, float want);
void groom_sheet_thin(GroomSheet *s, const V2 at[3], const float left[3]);
void groom_sheet_fill(GroomSheet *s);
float groom_sheet_power(const GroomSheet *s);                    // of the brightest of its own light; 0 for none
void groom_sheet_put(GroomSheet *s, const GroomSheet *one, const GroomSpot *at);
float groom_sheet_covers(const GroomSheet *s, V2 uv);
GroomPics groom_sheet_pictures(Mem *m, const GroomSheet *s, unsigned threads);
void groom_png(Mem *m, const uint8_t *px, size_t side, uint8_t kind, Bytes *out);

// ---- a strip
/// What the hairs of one are: of the mass, some that go beside it, or short fine ones where it begins. Under the mass lie a few wide full ones.
typedef enum { OF_MASS, OF_UNDER, OF_LOOSE, OF_SHORT } GroomOf;
/// Hairs that go on one strip of `n` places. end: up to what share of a guide's length it goes; dense: how much of its width its hairs would cover
/// side by side; edge: how much of it grows on the edge of the scalp; mid: the small lock in the middle of it; out: out of the head across the
/// way it goes, what light is reckoned by; lead: what share of it lies before the middle of its roots; skip: how much of its picture it does not
/// show; bulge: how far its middle stands out before its two sides, a share of its half width, NULL where it is flat.
typedef struct { V3 *line, *side, *up, *out; float *wide, *bulge; size_t n; float end, dense, edge, lead, skip; uint32_t mid; V3 tone; GroomOf of; bool streak; } GroomLock;
LIST(GroomLock, GroomLocks);
LIST(GroomLocks, GroomLocksList);
GroomLock groom_lock_new(Mem *m, size_t n);
static inline float lock_mean(const GroomLock *l) { float s = -0.f; for (size_t i = 0; i < l->n; i++) s += l->wide[i]; return s / (float)l->n; }
static inline float lock_long(const GroomLock *l) { return groom_long(l->line, l->n); }
static inline V3 way_of(const V3 *line, size_t j, size_t n) { return unit(sub(line[least_of(j + 1, n - 1)], line[most_of(j, 1) - 1])); }
/// Floats in the order of the Rust's total_cmp, like after like.
static inline void order_floats(float *v, size_t n) { for (size_t i = 1; i < n; i++) { float x = v[i]; size_t j = i; for (; j && rank(v[j - 1]) > rank(x); j--) v[j] = v[j - 1]; v[j] = x; } }
static inline uint64_t key_of(float x) { return (uint64_t)((uint32_t)rank(x) ^ 0x80000000u); }
/// As the Rust's `(x * n) as usize`.
static inline size_t of_many(float x, size_t n) { return place((double)(x * (float)n)); }
/// Many short lists of numbers: those of `k` are at of[start[k]] up to of[start[k + 1]].
typedef struct { Ids start, of; } GroomHeaps;
static inline size_t heap_n(const GroomHeaps *h, size_t k) { return AT(h->start, k + 1) - AT(h->start, k); }
static inline const uint32_t *heap_at(const GroomHeaps *h, size_t k) { return SPAN(h->of, AT(h->start, k), heap_n(h, k)); }
/// `to`: the list each goes on, UINT32_MAX for none; each list in the order they come.
GroomHeaps groom_heaps(Mem *m, Ids to, size_t many);

/// Places found by where they are, those of a cell in the order they came: lay.c's and pelt.c's.
typedef struct { float cell; Map3 at; GroomHeaps in; } GroomCells;
GroomCells groom_cells(Mem *m, const V3 *at, size_t n, float cell);
static inline void cell_key(V3 p, float cell, int32_t k[3]) { for (int c = 0; c < 3; c++) k[c] = to_i32(floorf(p.c[c] / cell)); }

/// The place at a share of a line's length, round its points and not from one straight to the next.
static inline V3 line_curve(const V3 *s, size_t n, float end, float u) {
    float x = withinf(u / end, 0.f, 1.f) * (float)(n - 1);
    size_t i = least_of(place((double)x), n - 2);
    float t = x - (float)i;
    V3 a = s[most_of(i, 1) - 1], b = s[i], c = s[i + 1], d = s[least_of(i + 2, n - 1)], o;
    for (int k = 0; k < 3; k++) o.c[k] = b.c[k] + 0.5f * t * (c.c[k] - a.c[k] + t * (2.f * a.c[k] - 5.f * b.c[k] + 4.f * c.c[k] - d.c[k] + t * (3.f * (b.c[k] - c.c[k]) + d.c[k] - a.c[k])));
    return o;
}
static inline V3 line_at(const V3 *s, size_t n, float end, float u) {
    float x = withinf(u / end, 0.f, 1.f) * (float)(n - 1);
    size_t i = least_of(place((double)x), n - 2);
    return lerp(s[i], s[i + 1], x - (float)i);
}
/// The same, and past its end straight on: a strip of a few lashes goes by all of them all the way, or it jumps aside wherever one of them ends.
static inline V3 line_past(const V3 *s, size_t n, float end, float u) {
    const size_t back = most_of(n / 4, 1);
    return u > end ? add(s[n - 1], mul(sub(s[n - 1], s[n - 1 - back]), (u - end) / end * (float)(n - 1) / (float)back)) : line_at(s, n, end, u);
}

// ---- strand.c: where the small locks lie, `p->n` points each
V3s groom_lies(Mem *m, const Groom *g, const GroomPosed *p, unsigned threads);

// ---- cards.c
bool groom_baked(const Groom *g);                                // curls too close for a strip to follow: they are on its picture
float groom_turns(const Groom *g);                               // how often a strip goes round with its curl
float groom_waves(const Groom *g);                               // how often a wave goes to and fro, where it is one that is seen
float groom_end(const Groom *g, uint32_t i);                     // up to what share of its guides' length a hair is seen as itself
float groom_whole(const Groom *g, uint32_t i);                   // how long it is, a share of its guides
bool groom_woven(const Groom *g);                                // its plait hangs, and is of three ropes
float groom_rough(const Groom *g);
size_t groom_budget(const Groom *g);                             // triangles its strips are given, unless the recipe says
/// The strips a sample of its hairs of one kind lies on: `of` says which each small lock goes on.
GroomLocks groom_locks_laid(Mem *m, const Groom *g, const GroomPosed *p, const GroomStrands *few, Ids of, size_t many, GroomOf kind, unsigned threads);
/// Which strips hairs of one kind go on: small locks that start, go and end near each other. UINT32_MAX: it has none of it.
Ids groom_sorted(Mem *m, const Groom *g, const GroomPosed *p, size_t many, GroomOf kind, unsigned threads);
bool groom_has(const Groom *g, const GroomRoot *r, GroomOf kind);

// ---- rope.c: dreadlocks, a plait, rows along the skull
typedef struct { float round, v, out; } GroomRopeAt;             // a hair's point on it: how far round, along and out
LIST(GroomRopeAt, GroomRopeAts);
typedef struct { V3s line, side, up; Floats round; size_t sides; Ids hairs, from; GroomRopeAts at; size_t guide; float span[2]; bool is; } GroomRope;
LIST(GroomRope, GroomRopes);
GroomRopes groom_ropes(Mem *m, const Groom *g, const GroomPosed *p, const GroomStrands *few, size_t sides, unsigned threads);
GroomSheet groom_unrolled(Mem *m, const Groom *g, const GroomRope *r, const GroomStrands *s, size_t wide, size_t high);

// ---- tile.c
GroomSheet groom_tile(Mem *m, const Groom *g, const GroomLock *l, const GroomStrands *s, size_t wide, size_t high);
GroomSheet groom_capped(Mem *m, const Groom *g, const GroomCap *c, const GroomPosed *p, unsigned threads);
V2 groom_flat_of(const GroomCap *c, V3 p);                       // where on the flat round picture of a head a place of it is

// ---- tuft.c: strips as a game's artists lay them
typedef struct { GroomOf of; bool streak; float wide, long_; } GroomDrawn;       // for which width and length a picture was drawn, metres
LIST(GroomDrawn, GroomDrawns);
/// `cover`: of brows, how much hair there is over how much face its strips have: as much is drawn on them. A brow is read by the skin between its hairs.
typedef struct { const Groom *g; Groom still; GroomHeaps own; Floats edge; bool coiled, winds; float cover; } GroomLaying;
GroomLaying groom_laying(Mem *m, const Groom *g, bool coiled);
GroomLaying groom_laying_under(Mem *m, const Groom *g);
GroomLocks groom_few(Mem *m, const GroomLaying *on, const GroomPosed *p, size_t many, GroomOf kind, unsigned threads);
GroomLocks groom_many(Mem *m, const GroomLaying *on, const GroomPosed *p, Ids of, size_t many, GroomOf kind, unsigned threads);
void groom_pictures(Mem *m, const GroomLaying *on, GroomLocks locks, GroomOf kind, size_t many, size_t wide, size_t high, unsigned threads, GroomDrawns *drawn, GroomSheets *sheets);
size_t groom_suits(const GroomLock *l, GroomDrawns of, bool coiled, float luck);              // SIZE_MAX for none
bool groom_tufted(const Groom *g);                               // tress::is_for: what lies on a head or a chin
GroomLocks groom_shaved(Mem *m, const Groom *g, const GroomPosed *p, size_t many, GroomOf of, unsigned threads);
void groom_shaven(Mem *m, const Groom *g, size_t many, GroomOf of, GroomDrawns *drawn, GroomSheets *sheets);

// ---- lay.c: a coat's strips, cut along the lie of the hair
enum { PIECES = 6, ROWS = 4 };                                   // pieces a strip is bent in; rows of locks a picture may have
typedef struct { uint32_t lock; float u; } GroomFollows;
/// pieces: how many it is bent in, 0 for all; rows: 0 for one that is a hair itself. wide: half as wide as it is at each point; of: the small lock whose way it goes there, and how far along that; hairs: whose colours it has.
/// dyed: which picture it wears is said, and what colour its points have on either side.
typedef struct { V3 line[PIECES + 1], side[PIECES + 1], up[PIECES + 1]; float wide[PIECES + 1]; GroomFollows of[PIECES + 1]; const uint32_t *hairs; size_t n_hairs; V3 tone; uint32_t rows, pieces; bool dyed; uint32_t picture; V3 tones[PIECES + 1][2]; } GroomStrip;
LIST(GroomStrip, GroomStrips);
LIST(GroomStrips, GroomStripsList);
GroomStrips groom_strips(Mem *m, const Groom *g, const GroomPosed *p, size_t tris, unsigned threads);
// ---- hues.c
enum { HUE_STEPS = 8 };
/// The colour of some strips from the root to the tip, and how many of all of them have it.
typedef struct { V3 at[HUE_STEPS + 1]; float share_; } GroomHue;
LIST(GroomHue, GroomHues);
GroomHues groom_hues(Mem *m, const GroomStrips *of);
/// Which hue a strip has: of the two its own lies between, by luck, 0 to 1, the one or the other as it is near them; the nearest for 1.
size_t groom_hue_of(const GroomHues *h, const GroomStrip *s, float luck);
float groom_hues_apart(const GroomHues *h, size_t a, size_t b);
GroomSheet groom_sheet_hued(Mem *m, const GroomSheet *s, const GroomHue *h, const V3 *flat);
/// bunch.c: the strips of a coat of a maker's own numbers for each share of so many triangles, and their pictures, and in `notes` what of it cannot look as it
/// should; light: how light those are; few: whether there are too few triangles for it; hues: NULL, or its colours go into the pictures, and these they are; and of lines that are hairs themselves.
void groom_bunches(Mem *m, Mem *pics, const Groom *g, const GroomPosed *p, double tris, double said, Reals shares, unsigned threads, GroomStripsList *out, GroomSheets *sheets, GroomHues *hues, float *light, bool *few, Words *notes);
GroomStrips groom_lone(Mem *m, const Groom *g, const GroomPosed *p, size_t tris);
GroomSheet groom_strip_sheet(Mem *m, const Groom *g, const GroomStrip *s, uint32_t seed, size_t wide, size_t high, float rough);

/// Light goes from hair to hair less between strips than between hairs, least where they are short: so much lighter they are as light as those from the same place.
static inline float strip_bright(float long_) { return 1.04f + 0.14f * (1.f - ease((long_ - 0.004f) / 0.014f)); }
// ---- nap.c: what lies under the strips of a coat of a maker's own numbers
typedef enum { NAP_DENSE, NAP_THIN, NAP_EDGE, NAP_KINDS } NapKind;
/// Three corners a triangle, one after another. uv: on its own picture, from 0 to 1; root: the strand each corner goes with; kind: of each triangle, which picture
/// of hairs it wants: dense, with skin between them, or ending; wears: which of the sheet's that is.
typedef struct { V3s at, up, side, tone; V2s uv; Ids root; Flags kind; Ids wears; } GroomNap;
LIST(GroomNap, GroomNaps);
/// Of so many triangles of a coat of a maker's own the share that lies under its strips: a tenth, and of few more, or it is seen to be of triangles.
static inline double nap_share(double tris) { return most(0.1, least(0.3, 8000. / most(tris, 1.))); }
/// How high over the skin it lies under hair so long; the strips lie higher.
static inline float nap_high(float long_) { return withinf(0.04f * long_, 1.5e-4f, 2e-3f); }
/// on: whose skin it is, NULL to leave it as many triangles as that has.
GroomNap groom_nap(Mem *m, const Groom *g, const GroomPosed *p, const Figure *on, size_t tris, float light, const GroomCardsWith *with);
GroomSheet groom_nap_sheet(Mem *m, const Groom *g, float light, NapKind kind);
/// Its pictures, no more than some of the triangles of `of` wear; pictured: its colours go into them.
void groom_nap_sheets(Mem *m, Mem *pics, const Groom *g, float light, bool pictured, GroomNaps *of, GroomSheets *out);

// ---- piece.c
void groom_piece_nap(Mem *m, GroomPiece *to, const Groom *g, const GroomNap *n, const GroomSpot *spots);
void groom_piece_strip(Mem *m, GroomPiece *to, const Groom *g, const GroomLock *l, const GroomSpot *spot, const float span[2], const float lead[2], float off, size_t most_);
void groom_piece_laid(Mem *m, GroomPiece *to, const Groom *g, const GroomStrip *s, const GroomSpot *spot, bool flip);
void groom_piece_tube(Mem *m, GroomPiece *to, const Groom *g, const GroomRope *r, const GroomSpot *spot, float off, size_t most_);
void groom_piece_cap(Mem *m, GroomPiece *to, const GroomCap *c, const GroomSpot *spot, float high);

// ---- pelt.c
#define LAYERED 0.76                                             /* of the triangles a coat is given these are its layers' */
enum { COAT_USUAL = 126000 };                                    // what a coat takes that nobody gave a number
void groom_above(Mesh *s, const Bvh *whole_, unsigned threads);   // a skin of fewer triangles, put out as far as the whole one stands over it
V3s groom_outward(Mem *m, const Mesh *s);
V3 groom_among(V3 c);                                            // a colour as it is among hairs of it
