// The kinds of shoes there are and their measures (src/rig/shoe/mod.rs `KINDS`), and the names of what can be said of them. Plain data: nothing
// of a figure or of a recipe is asked for here.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/// What a high heel is shaped like (post.rs).
typedef enum { SHOE_BLOCK, SHOE_STACKED, SHOE_STILETTO, SHOE_CONE, SHOE_WEDGE } ShoeShape;
/// How an upper is pieced together: quarters over the vamp, open in front; elastic let in at the sides; a vamp and a leg, a strip up the back and a
/// band round the top; one soft piece, a flap over the instep; one thin piece that ends under the ankle and over the toes; a smooth leg, shut by a zip
/// on its inner side; nothing but straps.
typedef enum { SHOE_LACED, SHOE_GUSSET, SHOE_TALL, SHOE_TURNED, SHOE_COURT, SHOE_SLEEK, SHOE_OPEN } ShoeCut;
/// What a kind is before a word of it is said again. Lengths are those of a foot of 26.5 cm.
typedef struct {
    const char *name, *also[3];                                      // other names it goes by, NULL after the last
    float high, sole, heel;                                          // how far up the leg it goes: 0 is the ankle, 1 the knee
    const char *toe;
    float room[2], loose, slouch, welt;
    bool laces;
    uint32_t straps;
    bool cap, lugs;
    ShoeCut cut;
    // How it is in a high heel: its shape, how thick what is under the ball is besides the sole, and how near to the foot its last is, 0 as an
    // ordinary one, 1 as thin leather is drawn over a foot.
    ShoeShape shape;
    float platform, slim;
    const char *of[3];                                               // its materials when none are said: sole, laces, metal; NULL: the upper's
} ShoeKind;
enum { SHOE_KINDS = 12, SHOE_SHAPES = 5, SHOE_TOES = 4 };
extern const ShoeKind shoe_KINDS[SHOE_KINDS];
extern const char *const shoe_SHAPES[SHOE_SHAPES], *const shoe_TOES[SHOE_TOES];      // the names of the shapes, by ShoeShape, and of those of a toe
/// The kind of that name, any of its names; NULL: there is none.
const ShoeKind *shoe_kind(const char *name);
/// How much higher than its ball a heel is, of a foot of 26.5 cm, before the foot stands up in it: a lower one is a boot's, which a foot lies
/// nearly flat in.
#define SHOE_HIGH 0.034f
static inline bool shoe_open(const ShoeKind *k) { return k->cut == SHOE_OPEN; }                      // whether the foot in it is seen
static inline bool shoe_tall(const ShoeKind *k) { return k->heel - k->sole > SHOE_HIGH; }            // one with a high heel, which no word of it says besides
static inline bool shoe_court(const ShoeKind *k) { return k->cut == SHOE_COURT; }                    // it ends under the ankle and over the toes
