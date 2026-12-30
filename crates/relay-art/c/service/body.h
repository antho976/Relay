// What a recipe makes beside its assets, for the calls about recipes: its figures with all that an export has of them, and its level with everything
// at rest. body.c makes them with c/make; what is said of a figure is whole.c's, which knows what one is.
#pragma once
#include "service/in.h"
#include "level/made.h"
#include "make/figure.h"
#include "service/figure.h"

/// `maps`: its pictures as c/paint has them, those of its hair and of what hangs on it too, NULL for none; `bare`: those its recipe painted.
typedef struct { const char *name; FigAll all; const RFigureRecipe *recipe; const Maps *maps, *bare; float hair_mb; double ms; FigNotes unmade; } DutyBody;
LIST(DutyBody, DutyBodies);
/// The figures asked for, all where nothing is; false with `wrong`. Each once a call: who asks again gets the same. They lie there until the call
/// is over. `still`: without their clips.
bool duty_bodies(Duty *a, const char *rel, const Made *of, const Words *only, bool still, DutyBodies *out);
/// What a build says of one, but for its pictures: made once, and a copy of it.
Tree *duty_measured(Duty *a, const DutyBody *b);
Tree *duty_figure_said(Duty *a, const DutyBody *b, const CheckRules *rules);      // build.c: that, and what is wrong with its pictures
bool duty_sound(const Tree *measured);
void duty_figure_faults(Duty *a, const Tree *measured, Flaws *out);
/// Once a recipe: where an Unreal project's agent reads how a body moves and a hand holds. NULL: there is no need to say it.
const char *duty_body_hint(Duty *a, const char *rel, const DutyBodies *made);
/// Pictures as a file has them that holds them all itself (show.c).
Maps duty_within(Mem *m, const Maps *x);
/// A figure as a call about figures has it, for a file (.glb, .fbx).
FigureCall *duty_figures(Duty *a);

/// A recipe's level with all that was let go of at rest; false with `wrong`. `by`: what made it, for who asks more of its assets; may be NULL.
bool duty_level(Duty *a, const char *rel, const Made *of, const LevelAll **out, LevelMade **by);
