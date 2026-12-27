// src/tex/orn.rs in C: ornament on a surface: which panels a design is asked for on, each drawn once (c/orn) for as fine as the picture
// can show. Nothing here is kept from one painting to another: what paints keeps what is found (the Rust has 192 MB of pictures for all).
// Handed in: which corner lies across each corner's edge (src/tex/uv.rs, `twins`), and where a line runs or a point is on the shape.
#pragma once
#include "mesh/mesh.h"

typedef struct RDesign GildDesign;               // c/recipe's
/// A panel's picture.
typedef struct GildPic GildPic;
LIST(const GildPic *, GildPics);
/// A number of a design at a place, as recipes know them (`Is`).
typedef enum { GILD_MASK, GILD_CREST, GILD_OFF, GILD_GROUND } GildIs;
float gild_at(const GildPic *d, GildIs is, V2 p, float px);
static inline float gild_none(GildIs is) { return is == GILD_OFF ? 1.f : 0.f; }

typedef Ids (*GildTwins)(Mem *m, const Mesh *mesh, Flags on, unsigned threads);
/// Which flat piece each face of a model is on (NONE for none), and where on it its corners are, in metres.
typedef struct { Ids id; V2s at; struct GildMore *more; } GildSheets;
/// `piece` and `flat`: how the model is unrolled, by face and by corner.
GildSheets gild_sheets(Mem *m, const Mesh *mesh, Ids piece, V2s flat, GildTwins twins, unsigned threads);
/// The panels of a model whose material is one of `uses`, by their piece's number; NULL for a piece with nothing on it. `any`: whether there is one.
GildPics gild_panels(Mem *m, const GildDesign *d, const Mesh *mesh, const GildSheets *sheets, Flags uses, float px, bool *any, unsigned threads);
/// On a panel of its own, so wide and high.
const GildPic *gild_one(Mem *m, const GildDesign *d, float w, float h, bool round, float px, unsigned threads);
/// A band by itself from 0 to `long_` along a line; NULL where that is no longer than it is wide.
const GildPic *gild_strip(Mem *m, const GildDesign *d, float long_, float px, unsigned threads);
