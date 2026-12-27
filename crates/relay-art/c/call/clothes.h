// What a recipe says of clothes: src/star_cloth.rs (cloth.c), star_sew.rs (sew.c), star_suit.rs (suit.c) and star_fitted.rs (fitted.c). As
// everywhere in c/call only what was asked is written down; c/cloth lets it fall and c/dress puts it on.
#pragma once
#include "call/figure.h"

// ---- of a Figure, for figure.c's table: METHOD(do_strap, "strap", call_STRAP, 2, call_strap(f, &b, at);) and the same for the others
extern const char *const call_STRAP[9], *const call_SHOES[23], *const call_GLOVES[14];
void call_strap(RFigureRecipe *f, Bound *b, RSpan at), call_shoes(RFigureRecipe *f, Bound *b, RSpan at), call_gloves(RFigureRecipe *f, Bound *b, RSpan at);

// ---- cloth.* and tex.suit, for eval.c
extern const Native call_CLOTHS[], call_SEWS[], call_SUITS[];
extern const size_t call_N_CLOTHS, call_N_SEWS, call_N_SUITS;
/// Methods of a solid that is a cloth: solid.c's table holds them.
Val call_on_row(CALL_ARGS), call_on_ribbon(CALL_ARGS), call_on_frill(CALL_ARGS);

// ---- what these files share
/// `on`: a figure as cloth lies on it. False where it is none, or where that is told.
static inline bool call_as_body(Star *s, Val v, RShape *out) { if (!held(v, &call_FIGURE)) return false; const RFigureRecipe *f = call_figure(s, v); return f && call_body_of(s, f, out); }
static inline double call_among(Star *s, const char *what, double v, double lo, double hi) { if (!among(v, lo, hi)) star_fail(s, "%s is from %g to %g, not %g", what, lo, hi, v); return v; }
static inline Val call_or_none(Bound *b, const char *n) { Val v = got(b, n); return given(v) ? v : star_none(); }
static inline uint32_t call_as_count(double x) { return (uint32_t)within(most(x, 0.), 0., 4294967295.); }
/// A cloth flat before it is laid, for who says where each of its points starts (cuts.c): `cloth_rect` and `cloth_outline`.
void call_cut_rect(Mem *m, double w, double h, double step, D3s *at);
const char *call_cut_outline(Mem *m, D2s outer, const D2s *holes, size_t many, double step, D3s *at);      // NULL: fine
