// Whatever is ready taken apart, changed by hand and put back: a leg out of a chair, a door off a car, a wolf's head on it a second time.
//
// What is taken out is one solid, whatever it is made of, and may be worked on as any other. It carries marks, as a model from outside does (c/adopt):
// each point says where on the body it came from it was. So when it goes back, every face finds the stuff, the place on the pictures, the bones and the
// face shapes it had, whether it was only moved, or cut, bent and sculpted since; what is new skin has none and is of a stuff of its own.
//
//   split.c   which faces are meant, and the skin cut where one bone's hold passes to the next
//   part.c    those faces as a closed solid with marks, and back from a solid to skin (`open_back`)
//   bones.c   where the joints of a changed part belong now; bones for a limb there is twice
//   join.c    one skin again: where it was cut, or sewn on anywhere
//   steps.c   what a recipe says of a figure (`f.take`, `f.put`), after it was painted, before it has clips
//   still.c   what does not move: the pieces of a kit, a solid or a file, named
#pragma once
#include "rig/rig.h"

struct ROpenPieces;                          // recipe/recipe.h
typedef const char *OpenWhy;                 // NULL: nothing is wrong

// ---- split.c
/// What is meant: bones with all that hangs on them, materials, pieces, or all there is; of that, only what lies in a box or a ball.
typedef struct {
    Words names;
    bool boxed; Box3 box;
    bool round; V3 at; float r;
    uint32_t parts;                          // what has this number in the "part" layer or a higher one was put on later and is not meant
    Ids pieces;                              // by face, which piece it is of, where names may be those of pieces; else none
    Words piece_names;
} OpenWhat;
/// Cuts triangles in two along where what is meant ends, all that the mesh and the figure have going along. `in`: by face, whether it is meant.
/// The figure's lists are its own after it. Wrong: a name there is not, or nothing is meant.
OpenWhy open_split(Mem *m, Figure *f, const OpenWhat *w, unsigned threads, Flags *in);
/// The bones that names of `w` mean, with all that hangs on them; a flag a joint.
Flags open_limb(Mem *m, const Figure *f, Words names);
/// Points in one place are one: for each the first of them.
Ids open_same(Mem *m, V3s at);
/// Where faces that are meant meet others: rings of places in `same`, those meant on their left as one looks at the skin from outside.
LIST(Ids, OpenRings);
OpenRings open_rings(Mem *m, const Mesh *mesh, Ids same, Flags in);
/// Where it ends though nothing was cut: the same of edges that only one face has.
OpenRings open_borders(Mem *m, const Mesh *mesh, Ids same);
/// The material a face is of, by its name: what it was before all of it was painted on one picture, if it was.
Words open_mats(const Figure *f, Ids *of);

// ---- part.c
/// The marks a part of `name` carries after so many steps: how much a point is of the old skin, and its place.
typedef struct { char is[4][32]; } OpenMarks;
OpenMarks open_marks(const char *name, size_t step);
enum { OPEN_ROOM = 64 };                     // metres a mark can tell, from -32 to 32: a number of four bytes tells it to 4 thousandths of a millimetre
/// The faces meant as a solid of its own, closed where it was cut (`inner` 1 on what closes it).
Mesh open_part(Mem *m, const Figure *f, Flags in, const OpenMarks *marks);
/// What a solid that was taken out of `from` is as a skin: with the layers `from` has, held by its bones, moved by its shapes. `was`: where each point
/// was on `from`; `own`: by point, whether it was there at all; `fresh`: by face, new skin. New skin has the last material, `from`'s number of them.
typedef struct { Mesh mesh; Hangs skin; Morphs morphs; V3s was; Flags own, fresh; } OpenSkin;
/// `by`: where it goes first; NULL: nowhere. `rings`: where it was cut, for one that goes back there: within `reach` of them (0: as far as each is wide) it is
/// drawn to where it was, so that it meets the skin it came out of.
OpenWhy open_back(Mem *m, const Mesh *solid, const Figure *from, const OpenMarks *marks, const Xf *by, const V3s *rings, size_t many, float reach, unsigned threads, OpenSkin *out);
/// Skin that was sculpted has a point for each fine thing that could be in it, a hundred times as many as a body can do with: it keeps those it needs
/// most, up to four times as many as the skin it was made of, `in` of `from`, had for as much of it.
OpenWhy open_thinned(Mem *m, const Mesh *from, Flags in, Mesh *solid);

// ---- bones.c
/// How each joint of a limb went, found from how the points it holds did: a turn, a size and a move from where it was. Of a joint that holds nothing the
/// one it hangs on tells it. One a joint, still where `limb` is 0.
Pose open_went(Mem *m, const Figure *from, const OpenSkin *s, Flags limb);
/// The limb's joints where they belong now, each clip the body brought put right for it.
void open_rest(Mem *m, Figure *f, Flags limb, Pose went);
/// A second set of the limb's joints, hung on `on` (NO_BONE: on what the first hangs on) and called `<bone><end>`; `to`: for each joint which it is there now.
/// They go as the first do in every clip, but where a clip turns them by name.
OpenWhy open_twice(Mem *m, Figure *f, const Figure *from, Flags limb, Pose went, size_t on, const char *end, Ats *to);
/// The bones of a second set where the first are, in a clip that does not say where they go.
void open_echo(Mem *m, const Figure *f, Clip *c);

// ---- moved.c
/// Skin that was moved since the body was made, for what goes by where a place on the body lies: how its coat grows.
/// set: which of the parts that went as one it is of, from 1 on; most: how many of those there are up to it.
typedef struct { Tri3 now, was; uint32_t set, most; } OpenShift;
LIST(OpenShift, OpenShifts);
/// `skin`: the faces as they are now; `of`: by face, 0 or 1 and which of `all` it went with.
const struct OpenMoved *open_moved(Mem *m, Tri3s skin, Ids of, OpenShifts all, unsigned threads);
void open_moved_of(const struct OpenMoved *o, Tri3s *skin, Ids *of, OpenShifts *all);           // what it was made of, for who writes it down
/// Where a place by the skin was; `x`, `y`, `z` of here are those of `was` there. False: it is where it was.
typedef struct { V3 at, here[3], there[3]; float large; } OpenThere;
bool open_there(const struct OpenMoved *o, V3 p, OpenThere *out);
/// The parts that went as one: how many, which the skin next to a place is of (0: none), and how that one went.
uint32_t open_sets(const struct OpenMoved *o);
uint32_t open_set_at(const struct OpenMoved *o, V3 p);
const OpenShift *open_set(const struct OpenMoved *o, uint32_t set);
bool open_shift(const OpenShift *s, V3 p, OpenThere *out);
V3 open_way_there(const OpenThere *t, V3 way);
V3 open_way_here(const OpenThere *t, V3 way);

// ---- join.c
/// Skin added to a figure as it is: its slots of materials are `f`'s already.
void open_added(Mem *m, Figure *f, const OpenSkin *s);
/// Sews a closed part into the skin it stands in: what of each lies in the other goes, and a band of new skin, `reach` wide and round, joins them.
/// `layer`: whole numbers by face, not 0 for what the part is made of; it goes along.
OpenWhy open_sewn(Mem *m, Figure *f, const char *layer, float reach, unsigned threads);
/// Where a part that went back does not end in the very points it was cut at, for it was made anew since, a band of skin along `rings` between the two.
OpenWhy open_bridged(Mem *m, Figure *f, const char *layer, const V3s *rings, size_t many, unsigned threads);

// ---- still.c
/// Which piece each face is of, all that hangs together being one: 0 the largest. `boxes`: of each piece.
LIST(Box3, OpenBoxes);
Ids open_shells(Mem *m, const Mesh *mesh, OpenBoxes *boxes);
/// The piece nearest to a place, by their boxes; of those it lies in the smallest.
size_t open_nearest(const OpenBoxes *boxes, V3 at);
/// These faces closed at `rings`, with the layers of what is beside; new faces have an `inner` of 1. `like`: by new point, which it is like.
Mesh open_lidded(Mem *m, const Mesh *mesh, const OpenRings *rings, Ids *like);
/// Of a solid the pieces in `which` (none: all), cut where `w` (NULL: nowhere) has a box or a ball, or (`rest`) all but that.
OpenWhy open_pieces(Mem *m, const Mesh *solid, Ids which, const OpenWhat *w, bool rest, unsigned threads, Mesh *out);
/// What a recipe says of that; and the boxes of all pieces, for a recipe that names them.
OpenWhy open_loose(Mem *m, const Mesh *solid, const struct ROpenPieces *p, unsigned threads, Mesh *out);
void open_bounds(Mem *m, const Mesh *of, V3s *lo, V3s *hi);
