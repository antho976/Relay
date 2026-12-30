// Hair as a picture sees it: strands as lines with a width, in a tree of their own, and the way light goes on from one: off its outside,
// through it, and round its inside and back (Marschner 2003, as Chiang 2016 has it). Light goes through very many hairs before it is
// done; what has gone through others first is reckoned (Zinke 2008): how many lie on the way is read off a grid of how dense the hair is,
// and how light spreads and is stained by as many is known beforehand. With `exact` each hair is met. The C of src/render/hair.rs;
// comb.c is what makes it, hair.c what is asked of it.
//
// Handed in: the strands themselves (groom's), as plain lists.
#pragma once
#include "render/scene.h"

/// What a groom's hair is like: the C of groom::Look and Tint, as far as a picture asks. `streak`, `glow`: a colour, and how many locks have
/// it or how strong it is.
typedef struct { V3 color; MaybeV3 root, tip, streak; float streaks, gray; MaybeV3 glow; float glows, wet, shine, vary, banded; } HairLook;
/// What a strand has of its colour that others have not.
typedef struct { bool streak; float gray, bright; MaybeV3 own, tip; } HairTint;
#define HAIR_PLAIN ((HairLook){.color = {{.042f, .0194f, .0091f}}, .shine = 1.f, .vary = .25f})
HairTint hair_tint(const HairLook *l, uint32_t seed, uint32_t strand, uint32_t lock);
/// A strand's colour a share of the way from root to tip, and the light it gives itself.
V3 hair_color(const HairLook *l, const HairTint *own, float u, V3 *glow);

/// One groom's strands put where they are drawn: `points` each, one after another; half as thick as each is at its root, its number in the
/// groom, and the large lock it is of. `tones`: each strand's own colour by its number, or empty. `thin`: how much it is by itself, 0 for a
/// full head of hair and 1 for a brow.
typedef struct { size_t points; V3s at; Floats wide; Ids which, lock; HairLook look; V3s tones, tips; uint32_t seed; float thin; } Tress;
/// A thing that has strips of hair on it: they say how dense it is, as strands do.
typedef struct { const Mesh *mesh; Xf xf; Materials mats; } Sheaf;

/// Of light that meets a hair: how much goes on ahead and how much comes back; `far` of what goes on was thrown off the outside or round
/// the inside, and strays `far_wide` along the hair.
typedef struct { float on, back, far, far_wide; } Spread;
/// How far light strays along a hair, and what of `along` hangs on that alone.
typedef struct { float v, in, log, sinh; } Stray;
/// How smooth a hair is, along it and round it. `low`, `all`: what of its round part lies under half a turn back, and within one turn.
typedef struct { Stray v[4]; float s, round, tilt[3][2], glance, low, all; } Lobes;
/// `table`: HAIR_SPREADS of them.
enum { HAIR_SPREADS = 40 * 12 };
typedef struct { HairLook look; float thin, darkens; Lobes lobes; Spread *table; } HairKind;
LIST(HairKind, HairKinds);

/// One straight piece of a strand; and four of them, each in one of four lanes. The tree over them: `to` a node, or a pack with HAIR_LEAF.
typedef struct { V3 a, b; float r; uint32_t id, ways[2]; float span; } HairPart;
LIST(HairPart, HairParts);
typedef struct { _Alignas(16) float a[3][4], b[3][4], r[4]; uint32_t id[4], ways[2][4]; float span[4]; } HairPack;
LIST(HairPack, HairPacks);
typedef struct { _Alignas(16) float lo[3][4], hi[3][4]; uint32_t to[4]; } HairNode;
LIST(HairNode, HairNodes);
#define HAIR_LEAF (1u << 31)
/// Bits of a part's number that say how far along its strand it is.
enum { HAIR_ALONG = 12 };
typedef struct { uint32_t groom; HairTint tint; } HairOwn;
LIST(HairOwn, HairOwns);
/// How dense hair is, a cell each: the shade a metre of it throws and the way it goes there; or 0, and how many cells off the nearest is
/// that has something. `open`: how much of the light a place sends out all round gets out of the hair.
typedef struct { float shade, way[3]; } HairCell;
LIST(HairCell, HairCells);
typedef struct { V3 lo; float cell; size_t n[3]; HairCells at; Floats open; } HairGrid;
LIST(Strips, StripKinds);
/// `under`: what hair of the first kind leaves of light that has come through very many.
typedef struct { HairNodes nodes; HairPacks packs; HairOwns own; HairKinds kinds; StripKinds named; HairGrid grid; V3 under; bool exact; } Hair;

/// false: there is none.
bool hair_new(Mem *m, const SceneTables *t, const Tress *tresses, size_t n, const Sheaf *sheaves, size_t many, bool exact, unsigned threads, Hair *out);
/// The same for the graphics card, which has a tree of its own: without one, and with the parts it would be over. gpu/told.c makes lists of it.
bool hair_combs(Mem *m, const SceneTables *t, const Tress *tresses, size_t n, const Sheaf *sheaves, size_t many, unsigned threads, Hair *out, HairParts *parts);
/// And then the tree after all, as hair_new has it: for a picture the card did not draw.
void hair_grown(Mem *m, Hair *h, HairParts parts, bool exact, unsigned threads);
/// Tells each material that is strips of hair which kind of this hair it is.
void hair_name(const Hair *h, Material *mats, size_t n);
/// The same with what is asked of the hair: its `many` strips, which are the last of its `kinds`.
void hair_named(const Strips *named, size_t many, size_t kinds, Material *mats, size_t n);
/// A mesh with strips of hair on it as a picture takes it: what their corners say of the way they face is the way their hair goes there.
/// false: it has no strips.
bool hair_combed(Mem *m, const Mesh *a, const Material *mats, size_t n, Mesh *out);

/// As the scene asks it.
SceneHair hair_hooks(const Hair *h);
bool hair_first(const void *of, V3 o, V3 d, float near, float far, HairMet *out);
void hair_met(const void *of, const HairMet *m, const HairShown *on, V3 at, V3 d, HairStrand *out);
float hair_many(const void *of, V3 o, V3 d, float far, float luck, float own);
V3 hair_shade(const void *of, V3 o, V3 d, float far);
V3 hair_answer(const void *of, const HairStrand *s, V3 way, float n, float u);
void hair_bounce(const void *of, const HairStrand *s, float pick, V3 u, V3 *way, V3 *keep);
V3 hair_leaves(const void *of, const HairStrand *s);

// ---- between hair.c and comb.c
HairKind hair_kind(Mem *m, const HairLook *l, float thin, unsigned threads);
V3 hair_under(const HairKind *k, V3 color);
static inline float hair_ease(float x) { x = withinf(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
static inline float hair_mix(float a, float b, float t) { return a + (b - a) * t; }
