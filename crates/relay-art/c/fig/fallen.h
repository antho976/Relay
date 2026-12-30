// What a figure asks of the cloth on it, which cloths.h keeps.
#pragma once
#include "fig/cloths.h"
#include "dress/press.h"
#include "dress/swing.h"
#include "cloth/cut.h"

/// What a fall says of itself, as a figure carries it (rig.h).
struct FallSaid { ClothSaid said; };
/// What was hung on a body and not put on; NULL for what was not.
const RHang *fig_cloth_hung(const RShape *of);
/// As it fell; what comes out is the cloths' own and only read.
Why fig_cloth_fell(FigCloths *c, const RClothFall *of, const ClothFallen **out);
/// A garment as fine as it fell, for a normal map; no points for what is none.
Why fig_cloth_fine(FigCloths *c, Mem *m, const RShape *of, Mesh *out);
/// The sheet a shape of cloth was made from; no points for what is none.
DressSewn fig_cloth_sewn(FigCloths *c, Mem *m, const RShape *of);
/// The band an apron is tied by; false: it is none.
bool fig_cloth_girt(FigCloths *c, Mem *m, const RShape *of, V3s *at, Tris *tris);
/// A garment let fall again where it comes out from under another (src/cloth/tuck.rs); false: it stays as it is.
bool fig_cloth_loosened(FigCloths *c, Mem *m, const RClothFall *of, V3s at, Flags under, V3s *out);
/// A body with all it wears as it stands, without its shapes of a face: the cloths' own, and only read.
Why fig_body_stood(FigCloths *c, const RFigureRecipe *of, const Figure **out);
/// What its falls say of themselves, in order.
void fig_cloth_said(FigCloths *c, Mem *m, const RShape *of, FallSaids *out);
/// On the shelf (kept.c): how a cloth fell. What is read may be anything: every place in it is one there is, or it is refused.
bool fig_fall_keep(Mem *m, Bytes *to, const ClothFallen *f);
bool fig_fall_kept(Mem *m, const uint8_t *p, size_t n, ClothFallen *out);
