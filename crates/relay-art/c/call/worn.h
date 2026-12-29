// What a figure is given of the forge, on the recipe of one: star_plate.rs, star_hat.rs, `figure.gun` of star_gun.rs, `forge.hold` and
// `forge.rig` of star_arms.rs. Each reads the options bound for it, tells in the Rust's words what is wrong with them (star_fail) and adds
// to the figure; who calls looks at star_failed once.
#pragma once
#include "call/forged.h"

extern const char *const call_PLATE[45], *const call_ARMOR[23], *const call_HELMET[13], *const call_HAT[17], *const call_SADDLE[12], *const call_GUN[15], *const call_HOLD[6], *const call_RIG[3];
void call_plate(RFigureRecipe *f, Bound *b, RSpan at), call_armor(RFigureRecipe *f, Bound *b, RSpan at), call_helmet(RFigureRecipe *f, Bound *b, RSpan at);
/// `on`: the body as cloth lies on it (star_figure `body_of`); NULL: there is none.
void call_hat(RFigureRecipe *f, Bound *b, const RShape *on, RSpan at);
void call_saddle(RFigureRecipe *f, Bound *b, RSpan at);
void call_gun(RFigureRecipe *f, Bound *b, RSpan at);
extern const char *const call_FLAG[14];
void call_flag(RFigureRecipe *f, Bound *b, RSpan at);                      // flag.c
/// `hold(figure, weapon, ..)`: false when what it was given as a figure is none, before which its other mistakes are told.
typedef RFigureRecipe *(*CallFigure)(Star *s, Val v);
void call_hold(Bound *b, CallFigure figure), call_rig(Bound *b, CallFigure figure);
/// The name on the other side: `hand_l`, `ball_l_02`, `LeftHand`. None: it has no side.
RTextOpt call_twin(Star *s, Text name);
/// A number written in a text, as the Rust's `x.trim().parse::<f64>()` has it.
bool call_real_in(Text t, double *out);
double call_size_of(const RFigureRecipe *f);                                // star_plate `size`: how tall it is against the usual
