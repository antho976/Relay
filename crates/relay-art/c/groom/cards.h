// Hair for a game: strips with a picture of hairs on them, ropes and plaits as tubes, a thin cap that has the roots, and the layers of a short
// coat, made from the strands of a groom. The C of src/groom/{sheet,cards,tress,lay,pelt}.rs, to the last bit.
//
//   GroomCardsList c = groom_cards_all(m, "SK_Saint", f, grooms, lods, most, &with);
//   for (..) groom_cards_onto(m, &AT(c, i), f, sparser, n);       // more triangles at the end of the mesh, a material more
//
// The pictures are `files`, PNGs by what they are (PicIs of paint/sheet.h has the same numbers, but cannot stand beside a recipe's words):
// groom/maps.h makes a set of them for the parts that paint.
#pragma once
#include "groom/groom.h"
#include "groom/pics.h"

/// Strips, tubes and a cap as one piece of mesh. side: along the picture's width; stir: how far its points go with a face shape, which shape and
/// which point; open: how much light from round about gets to each point, empty where all does; tone: the vertex colour of each, linear, and how
/// much of its picture is there, empty where all of it is as it is.
typedef struct { uint32_t shape, v; V3 by; } GroomStirred;
LIST(GroomStirred, GroomStirreds);
typedef struct { V3s at, up, side; V2s uv; Hangs hang; Tris tris; GroomStirreds stir; Floats open; V4s tone; } GroomPiece;
LIST(GroomPiece, GroomPieces);
/// All the hair of one material: a piece for the model and one for each of its sparser versions, its pictures, `size` a side and made of so many
/// drawings, its material as a .glb says it, but for the pictures, and where it cannot look as it should, and what mends that. few: so few
/// triangles for a maker's own coat that each strip is far wider than its hair asks.
typedef struct { const char *mat; GroomPieces lods; GroomPics files; uint32_t size; size_t drawings; Json said; Words notes; bool few; } GroomCards;
LIST(GroomCards, GroomCardsList);

/// What a coat's layers need that rig/ makes: `Figure::fewer`, a figure with about so many triangles. false: it cannot be. pictured: the colours of a
/// maker's own coat are in its pictures, and none in its points.
typedef struct { const void *of; bool (*fewer)(const void *of, Mem *m, const Figure *f, size_t tris, Figure *out); unsigned threads; bool pictured; } GroomCardsWith;

/// All grooms of one material as a game has them. on: whose they are; lods: shares of the triangles for sparser versions; of: a share of them all.
GroomCards groom_cards(Mem *m, Grooms grooms, const Figure *on, const char *mat, double of, Reals lods, const GroomCardsWith *with);
/// The layers of a figure's coat, for the model and each of its sparser versions. false: it has none.
bool groom_pelt(Mem *m, const Groom *g, const Figure *f, const char *mat, Reals lods, const GroomCardsWith *with, GroomCards *out);
bool groom_is_coat(const Groom *g);                              // it lies on a skin, not hair that hangs
/// The hair of a figure, a piece for each material of it. most: triangles the whole figure may have, or none said.
GroomCardsList groom_cards_all(Mem *m, const char *figure, const Figure *on, Grooms grooms, Reals lods, RU32Opt most, const GroomCardsWith *with);
/// disk.c: all of it as bytes (`of`: a GroomCardsList), and again: false when they are none.
bool groom_cards_pack(Mem *m, Bytes *to, const void *of);
bool groom_cards_unpack(Mem *m, const Bytes *from, GroomCardsList *out);
/// Joined to a figure as one more part of it, of the material `mat`. m: the memory the figure's own mesh, skin, materials and shapes lie in, which grow: no
/// other figure may share those lists.
void groom_piece_onto(Mem *m, const GroomPiece *p, Figure *f, const char *mat);
/// Put on a figure and its sparser versions, all but the pictures: groom_maps_with (maps.h) puts those with a figure's others.
void groom_cards_onto(Mem *m, const GroomCards *c, Figure *f, Figure *lods, size_t n);

// ---- bald.c: a figure without what stands for its strands in a game
/// `keep`: these faces of it only.
Figure groom_faces(Mem *m, const Figure *f, Flags keep);
/// Its mesh, skin and face shapes with no strips; the caller puts right its pictures (groom_maps_bare).
Figure groom_in_strands(Mem *m, const Figure *f);
/// How much hair it has, a line each, and the triangles of its strips; mb: what the pictures of its hair take. false: it has none.
bool groom_said(Mem *m, const Figure *f, float mb, Json *out);
