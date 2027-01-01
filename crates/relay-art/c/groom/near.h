// What hair asked of the body and the clothes it grew on: a shoulder plate a little longer grows no brow anew. What grew once is known again
// by all that it could have met, in the room in which it looked (Groom.room). Whoever keeps grooms keeps with each its two keys. The C of
// src/groom/near.rs.
#pragma once
#include "groom/groom.h"
#include "paint/shelf.h"
#include "recipe/recipe.h"

/// What of a groom does not hang on what is worn. words: the tool's version and all that is asked, as text: the groom with the usual look, the person, the
/// bare body's materials. Only for one with no `on`, on a human: another may ask more of a figure than what is near it.
RecipeKey groom_near_key(Text words, const Figure *f, const Figure *bare);
/// All of a figure that is in a room: its points and how its face moves them, its faces and which of them are of one thing.
RecipeKey groom_near_within(const Figure *f, Box3 room, unsigned threads);
/// `what` on the whole of this figure: where all is and how its face moves it, and which of it is of one thing.
RecipeKey groom_near_on(const RecipeKey *what, const Figure *f);
/// The name of what was asked for, `of`, with that in its room.
RecipeKey groom_near_named(const RecipeKey *of, const RecipeKey *near);
/// One that grew before; the first of some, all of what is asked for now, that would grow just so on this figure, or NULL.
typedef struct { RecipeKey of, near; const Groom *groom; } GroomBefore;
LIST(GroomBefore, GroomBefores);
const GroomBefore *groom_near_again(GroomBefores kept, const Figure *f, unsigned threads);

// ---- disk.c: what grew, on the shelf that painted sheets lie on, for the next time this program starts
/// Writes down one that says where it looked, and that it grew in that room: of one groom the six last rooms are known.
void groom_near_write(Shelf *s, const GroomBefore *g);
/// What an earlier run wrote down of what is asked for now, that would grow just so on this figure.
bool groom_near_read(Mem *m, const Shelf *s, const RecipeKey *of, const Figure *f, unsigned threads, GroomBefore *out);
/// A groom as bytes, and again: false when they are none, or when it goes by what is not in it.
void groom_near_pack(Mem *m, Bytes *to, const Groom *g);
bool groom_near_unpack(Mem *m, const Bytes *from, Groom **out);
/// Whether all it hangs on is there, on a figure of so many bones.
bool groom_near_hung(const Groom *g, size_t bones);
