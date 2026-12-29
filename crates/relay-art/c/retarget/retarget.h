// A body from elsewhere, bought, scanned or out of another program, made one that all here knows: its bones get our names, by what they are
// called or, where that says nothing, by where they stand; arms held out in a T are let down as ours are. What a file has of them, names,
// order and what hangs on what, is kept beside (`Figure.guest`) and given back when the figure is written, so that its own clips and its own
// skeleton in the game still fit. New here, there was no Rust before it.
//
//   RetargetWay way = retarget_way(m, &f);            // which way it looks and in what units it is
//   retarget_in(m, &f, map, true, threads, &why)      // `f` is ours to work with
//   Figure out = retarget_out(m, &f);                 // as its own file has it
//
// known.c: which bone is which. fit.c: bones for one that has none. guest.c: in and out. hands.c: hands that meet in one body's clip meet in the other's.
#pragma once
#include "rig/motion.h"

/// Our name for each joint, NULL where it is none of ours. `by_place`: how many were told by where they are. A leg and an arm on either side,
/// hips and a head, or it is nobody (`person` false) and nothing is said of it.
typedef struct { Words ours; Flags placed; size_t by_place; bool person; V2 ahead; bool looks; float tall, low; } RetargetKnown;
/// `map` says for sure: their name, ours.
RetargetKnown retarget_known(Mem *m, const Figure *f, Pair2s map);
/// Degrees about up that make it look to -Y as all do here, 0 when it does or nobody can tell; what makes its size a person's, 1 when it is one.
typedef struct { float turn, scale, tall; } RetargetWay;
RetargetWay retarget_way(Mem *m, const Figure *f, Pair2s map);
RetargetWay retarget_sized(float tall);
/// Puts our bones into a body that has none, and its skin on them. Where it says true and `way` a turn or a scale, nothing was done yet:
/// that first. NULL: it is turned and as large as it should be.
bool retarget_fit(Mem *m, Figure *f, unsigned threads, RetargetWay *way, const char **why);
/// Gives a person's bones our names in `f`, whose lists are not written into. Nothing changes for one that has them already in our order, but that an
/// arm held out is let down (`arms`). `why`: a map that names a bone there is not. What was told by place, and what it has not, goes to its notes.
bool retarget_in(Mem *m, Figure *f, Pair2s map, bool arms, unsigned threads, const char **why);
/// Whether a note says what was done here: that is told, and nothing to put right.
bool retarget_told(const char *note);
Figure retarget_out(Mem *m, const Figure *f);
/// What is told a game beside the file: bones in it by the names they have there.
struct Tree;
void retarget_worded(const Figure *f, struct Tree *v);
/// Of a clip moved from one body onto another, both by our names: where the two hands were near one another, or a hand near its own head or trunk, they
/// are as near again. In how many frames that was, and by how much the two hands still miss one another at worst, and when.
typedef struct { size_t together, near; float left, at; } RetargetHands;
void retarget_hands(const Figure *from, const Clip *was, const Figure *to, Clip *c, RetargetHands *said);
/// Which bones move in the clip of one and are not in the other, in words; NULL for none.
const char *retarget_lost(Mem *m, const Figure *from, const Clip *c, const Figure *to);
