// What a recipe says of a figure: src/star_figure.rs, star_human.rs, star_act.rs, star_roam.rs, star_lines.rs, star_panel.rs, and what those
// ask of the clothes a figure wears (the last part of src/cloth/mod.rs). Read here and written down; nothing is made.
//   figure.c a Figure's own calls; clip.c, acts.c, roams.c a clip's; person.c human() and hair; seams.c lines on a body; panel.c what is laid
//   on it; garb.c what clothes are, asked of their description alone.
// A shape, a texture and all else that a recipe has said already is never changed where it is: others may hold it too.
#pragma once
#include "call/flesh.h"
#include "call/worn.h"
#include "forge/forge.h"
#include "mats/mats.h"

#define SAY(...) recipe_words(call_say(s, __VA_ARGS__))
#define TX(t) (int)(t).n, (t).p                                             // for %.*s
/// A method that reads its options and changes `f`, the figure it is called on; `at` is where.
#define METHOD(name, called, names, required, ...) CALL(name) { UNUSED_; BOUND(b); if (!star_bind(s, &b, called, names, COUNT(names), required, a[0], a[1])) return WRONG_; RFigureRecipe *f = call_figure(s, self); RSpan at = here(s); (void)at; if (!f) return WRONG_; __VA_ARGS__ return BAD ? WRONG_ : self; }
#define NAMES(name, ...) static const char *const name[] = {__VA_ARGS__};

RFigureRecipe *call_figure(Star *s, Val v);                                 // `on`: the figure a call is made on. NULL: told
/// What `f.clip(name)` gives.
typedef struct { size_t figure, index; Text name; } CallClip;
extern const HostType call_CLIP;
bool call_act(Star *s, Val self, const RAct *a);                                   // `act`: one more thing done to a clip. False: told
bool call_body_of(Star *s, const RFigureRecipe *f, RShape *out);            // `body_of`: the figure as something its clothes can lie on. False: told

Val call_take(CALL_ARGS), call_put(CALL_ARGS), call_change(CALL_ARGS);         // open.c

// ---- words
/// `word`: one of a list, or told: "strike() `kind` is a, b, c, not "x"; did you mean a?".
bool call_word(Star *s, Text w, const char *const *all, size_t n, const char *what);
#define WORD(w, all, what) call_word(s, w, all, COUNT(all), what)
const char *call_ended(Star *s, Text t);                                    // with a zero at its end
RTexts call_names(Bound *b, const char *n);                                 // `texts`: a name or a list of them
double call_over_none(Star *s, double v, const char *what);                 // `above`: "should be above zero, is 0"
Text call_other(Star *s, Text name);                                        // the other side's name, or itself
bool call_split(Text *t, char c, Text *after);                              // `split_once`: `t` is what is before it
/// `manner`: which way a walk goes, and its style and stance.
typedef struct { double way; RTextOpt style, stance; } CallManner;
CallManner call_manner(Bound *b);
/// Of c/motion/move.h and c/act/act.h, whose types have names that those of c/human have too, so both cannot be read at once.
extern const char *const stance_ALL[15], *const manner_STYLES[19], *const show_STRIKES[13], *const show_BLOCKS[6], *const show_DODGES[5], *const show_FALLS[4], *const show_GESTURES[28],
    *const creature_STRIKES[5], *const creature_GESTURES[10], *const four_WORDS[10], *const grip_KINDS[7], *const fingers_READY[12], *const wield_ACTS[21];
int fingers_side(const char *name);                                            // 0 left, 1 right, -1 neither
bool palm_way(const char *word, bool fingers, bool left, D3 *out);

// ---- seams.c: lines on a body
typedef struct { D3 at, axis; double side; bool has_round; double round; bool level; D3 along; } CallLine;       // `Read`: where, along what, on which side, how far round; level: a back that lies as a beast's does, and which way
typedef struct { CallLine p; bool corner; } CallCorner;
typedef struct { CallCorner *p; size_t n, cap; } CallCorners;
typedef struct { RReal6 *p; size_t n, cap; } CallLooked;
typedef struct { CallLooked *p; size_t n, cap; } CallLookeds;
/// What reading a place needs: near may be NULL. `why` is what was wrong.
typedef struct { Mem *m; NearAsk near; const char *why; } CallRead;
bool call_line_place(CallRead *r, const RBoneRecipes *bones, Text said, uint32_t deep, CallLine *out);
bool call_line_look(CallRead *r, const RBoneRecipes *bones, Text said, RReal6 *out);
/// `says`: a place on the skin as a recipe says it, `spine_04:.42@21.5`. False: there is no telling.
bool call_line_says(CallRead *r, const RBoneRecipes *bones, const char *name, D3 p, const char **out);
PlaceAsk call_line_ask(CallRead *r, const RBoneRecipes *bones);             // for who asks for places on these bones
bool call_line_at(Star *s, const RBoneRecipes *bones, Text said, CallLine *out);           // the same, a mistake told. False: told
void call_line_through(Mem *m, const CallCorner *p, size_t n, CallLooked *out);
void call_line_ring(Mem *m, const CallLine *p, double tilt, double turn, CallLooked *out);
CallLooked call_line_other(Mem *m, const CallLooked *l);
void call_line_seams(Star *s, const RFigureRecipe *f, const RTexts *asked, CallLookeds *out);
bool call_line_is_ring(Text name);
const char *call_line_names(Star *s);
NearAsk call_near(Star *s);

// ---- panel.c
RReal6Bools call_drawn(Star *s, const RFigureRecipe *f, const RTexts *places, bool round, const char *what);
RReal6BoolsList call_body_lines(Star *s, const RFigureRecipe *f, Val v, bool round, const char *what);
extern const char *const call_LAID[14], *const call_CORD[7];
void call_panel(RFigureRecipe *f, Bound *b, RSpan at), call_cord(RFigureRecipe *f, Bound *b, RSpan at);
extern const char *const call_BANDAGE[7];
void call_bandage(RFigureRecipe *f, Bound *b, RSpan at);         // bind.c

// ---- person.c
extern const char *const call_HUMAN[20];
void call_human(Bound *b, RHumanRecipe *out);
void call_guise_human(Bound *b, RHumanRecipe *h);                     // guise.c
bool call_guise_left(Star *s, Text name);                             // whether look() leaves that one as it is
void call_guise_beast(Bound *b, RBeastRecipe *r);
void call_human_bones(Star *s, const RHumanRecipe *h, RSpan at, RBoneRecipes *out);
HumanRecipe call_human_made(Star *s, const RHumanRecipe *h);                // as c/human has it
RHumanHair call_human_hair(Bound *b, RD3Opt color);

// ---- garb.c
bool call_garb_lain_on(Star *s, RShape *of);
const RClothFall *call_garb_fall(const RShape *of);
bool call_garb_cord(const RShape *of), call_garb_worn(const RShape *of), call_garb_sewn(const RShape *of), call_garb_hangs(const RShape *of);
bool call_garb_buttons(const RShape *of, uint32_t *n);
bool call_garb_with(Star *s, const RShape *of, const char *what, double w, RShape *out);
void call_garb_collarless(Star *s, RShape *of);
RTextOpt call_garb_mat(const RShape *of, const char *what);
bool call_garb_has(const RShape *of, const char *what);
bool call_garb_uniform(Star *s, RShape *of, const char *metal);
void call_garb_outfit(Star *s, const RShape *of, RTextShapes *out);         // the stuff of each, and what it is
Text call_garb_kind(const RShape *of);                                      // empty: it is none

// ---- what each gives a clip
/// The calls of acts.c and roams.c on a clip, which clip.c lists.
#define CALL_ON_CLIP(X) X(stance) X(idle) X(look) X(strike) X(block) X(dodge) X(jump) X(hurt) X(fall) X(gesture) X(overlap) X(arcs) X(exaggerate) X(alive) X(beat) X(ease) X(jerk) X(copy) X(blend) X(then) X(grip) X(hand) \
    X(express) X(say) X(hears) X(capture) X(blink) X(eyes) X(cue) X(stairs) X(climb) X(swim) X(fly) X(wield) X(crouch)
#define X(name) Val call_act_##name(CALL_ARGS);
CALL_ON_CLIP(X)
#undef X
// ---- acts.c: a set of clips by name, which locomotion() and moves() put together
typedef struct { Star *s; RSpan span; Text name; double walk; RRealOpt run; uint32_t ways; bool starts, turns, jump, root; CallManner how; uint32_t seed; RClipRecipes clips; RBlendSamples at; } CallMoves;
typedef struct { const char *n; double by; } CallWay;
extern const CallWay call_set_WAYS[8], call_set_TURNS[4];
Text call_set_name(CallMoves *w, const char *n);
void call_set_clip(CallMoves *w, Text name, bool looped, const RAct *acts, size_t n);
RAct call_set_play(CallMoves *w, RPlayWhat what, RRealOpt seconds, const char *kind);
RWalk call_set_walk(CallMoves *w, double speed, double way);
void call_set_sample(CallMoves *w, Text clip, double speed, double way);
double call_set_pace(double way, bool run);
bool call_set_given(CallMoves *w, RFigureRecipe *f);
Val call_hold_grip(CALL_ARGS), call_hold_hand(CALL_ARGS), call_locomotion(CALL_ARGS), call_moves(CALL_ARGS);       // of a figure
RRagdoll call_said_ragdoll(Star *s, const Val *a);                          // physics.c
void call_said_hung(Star *s, RFigureRecipe *f, bool worn, const Val *a);
