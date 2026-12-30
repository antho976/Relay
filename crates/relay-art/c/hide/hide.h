// A skin's own detail, the C of src/hide: pores, the lines of joints and faces, veins, scars, warts, a skin drawn tight round a hole, what
// lies on it (blood, mud), and drawings on it. It is worked out on the finished figure and painted into its pictures: `hide_marked` is what
// c/stuff's marked.h asks for.
//
//   HideMarks marks;                                   // f.skin(..) and what a body has unasked
//   if (!hide_made(m, &ask, all, key, &marks, &span, &why)) ..
//   Marked say = hide_marked(&marks);
//
// Handed in, as they are another part's: the face of a head (`HideFace`, src/rig/human/head.rs), what a human() body has
// (`HidePerson`), places on bones (`PlaceAsk`, src/star_lines.rs), outlines made one, letters and SVG paths (`HidePen`, src/model/text.rs).
// Everything made lies in the call's Mem and is only read once it is made.
#pragma once
#include <pthread.h>
#include <stdatomic.h>
#include "stuff/said.h"
#include "stuff/marked.h"
#include "rig/rig.h"
#include "rig/mount.h"

// ---- marks.c: lines and spots found by place
/// Crease: cut in, with the skin puffed up on both sides; fold: softly, wider than deep; scar: a band that shines, drawn together across;
/// cut: open, its edges red; cord: raised along its length; run: something that ran down it; streak: wiped over it; ink: nothing to feel.
typedef enum { HIDE_LINE_CREASE, HIDE_LINE_FOLD, HIDE_LINE_VEIN, HIDE_LINE_SCAR, HIDE_LINE_CUT, HIDE_LINE_THREAD, HIDE_LINE_CORD, HIDE_LINE_RUN, HIDE_LINE_STREAK, HIDE_LINE_INK } HideLine;
typedef enum { HIDE_SPOT_MOLE, HIDE_SPOT_WART, HIDE_SPOT_PIT, HIDE_SPOT_BOIL, HIDE_SPOT_SORE, HIDE_SPOT_BUMP, HIDE_SPOT_FRECKLE, HIDE_SPOT_BLOTCH, HIDE_SPOT_PALE, HIDE_SPOT_BRUISE, HIDE_SPOT_DROP, HIDE_SPOT_NAIL } HideSpot;
/// A line over the surface: where it passes, and how wide (to one side) and tall it is there.
typedef struct { HideLine line; V3s at; Floats wide, deep; uint32_t seed; } HideStroke;
LIST(HideStroke, HideStrokes);
/// way: its longer way, `long_` times as long as wide.
typedef struct { HideSpot spot; V3 at, up, way; float long_, r, tall; uint32_t seed; } HideDot;
LIST(HideDot, HideDots);
/// A piece of a line. from: metres along the whole at `a`; long_: how long the whole is.
typedef struct { HideLine line; uint32_t whole; V3 a, b; float wide[2], deep[2], from, long_; uint32_t seed; } HideBit;
LIST(HideBit, HideBits);
typedef struct { uint64_t box; uint32_t from, to; } HideBox;
LIST(HideBox, HideBoxes);
/// A drawing as how far each place of it is within its lines, in metres; outside, less than 0.
typedef struct { float from[2], step; size_t size[2]; Floats far; } HideSheet;
/// A drawing laid on a mesh: where each of its points is on the sheet, NaN where it is not. How far on it is the same again: once `round` the
/// limb, and one of a band (`every`); soft: metres over which its edge goes.
typedef struct { V2s uv; float round, every, soft; HideSheet sheet; } HideChart;
LIST(HideChart, HideCharts);
/// Which marks each box holds: made by the first who asks for a place, for pictures that lie on the shelf ask for none. In order, where each one's
/// list begins in `held`. It has memory of its own, for whoever asks first is one of many threads.
typedef struct { _Atomic bool made; pthread_mutex_t lock; Mem mem; unsigned threads; HideBoxes boxes; Ids held; } HideGrid;
typedef struct {
    uint8_t key[32];                // what it was made from: two with one key are one
    HideBits bits;
    HideDots dots;
    float side;                     // of a box
    HideGrid *grid;                 // NULL for no marks
    MarkedHeres skin;
    float s;                        // how large the body is beside a man of 1.8 m
    HideCharts charts;
} HideMarks;
HideStroke hide_stroke(Mem *m, HideLine line, V3s at, float wide, float deep, uint32_t seed);      // thins out at both ends
HideStroke hide_even(Mem *m, HideLine line, V3s at, float wide, float deep, uint32_t seed);
V3s hide_smooth(Mem *m, V3s p, size_t times);           // points between the points, on a curve through them
HideMarks hide_marks(Mem *m, const uint8_t key[32], HideStrokes strokes, HideDots dots, unsigned threads);
void hide_marks_done(const HideMarks *h);               // what `hide_marks` or `hide_marks_unpack` made is asked nothing any more
void hide_run(const HideMarks *h, V3s p, V3s n, float px, float (*out)[MARKED_SAYS]);
/// disk.c: marks as bytes, but for drawings, and again, on a mesh of so many points; false when they are none.
bool hide_marks_pack(Mem *m, Bytes *to, const void *marks);
bool hide_marks_unpack(Mem *m, const Bytes *from, size_t points, unsigned threads, HideMarks *out);
void hide_boxed(Mem *m, HideMarks *h, unsigned threads);   // room for their boxes
bool hide_marks_few(const HideMarks *h);                   // whether what was read lies in no more boxes than there may be
Marked hide_marked(const HideMarks *h);                 // `h` is to stay where it is

// ---- a face, and where its lids and lips run on a head made from the cage
typedef struct { V2s lids[2], red[2], line; } HideRims;
typedef struct {
    V3 at; float cm; V3 eye; float ball, lid, open[3], tilt; V3 mouth[2]; float lips[2]; V3 nose; float nose_wide; V3 cheek, ear; float ear_size;
    V3 chin; V3s brow; V3 hinge; float jaw, iris; const HideRims *lines;
} HideFace;
V3 hide_cm(const HideFace *f, V3 p);                    // a place of the model in the head's centimetres (Face::cm_of)
float hide_lips_at(const HideFace *f, float x);
void hide_lip_high(const HideFace *f, float x, float out[2]);
float hide_hairline(const HideFace *f, V3 p);           // Face::above_hairline

// ---- ground.c: the skin as something to draw on
typedef struct { V3 at, to, axis; } HideBone;           // to: where it goes on to
typedef struct { const char *name; HideBone b; } HideBoneOf;
LIST(HideBoneOf, HideBones);
typedef struct { V3 at, up; uint32_t face; } HideFoot;
LIST(HideFoot, HideFeet);
typedef struct { const char *bone; float by; } HideHang;
LIST(HideHang, HideHangs);
typedef struct {
    const Mesh *mesh;
    Ids faces;                      // of skin, in the order the tree has them
    Bvh tree;
    V3s normals;
    Floats sums;                    // the areas of the faces, summed as they go
    HideBones bones;                // by name, in order
    Words names;                    // of the joints
    Hangs hangs;
    const HideFace *face;           // NULL: it has none
    float s;
} HideGround;
/// is: which faces of `mesh` are skin, empty for all; hangs: what each point of it hangs on, empty when that is not known.
HideGround hide_ground(Mem *m, const Figure *f, const Mesh *mesh, Hangs hangs, const HideFace *face, Flags is, unsigned threads);
static inline float hide_area(const HideGround *g) { return g->sums.n ? AT(g->sums, g->sums.n - 1) : 0.f; }
bool hide_near(const HideGround *g, V3 p, float most, HideFoot *out);
bool hide_out(const HideGround *g, V3 from, V3 way, float most, HideFoot *out);
bool hide_hole(const HideGround *g, V3 from, V3 way, HideFoot *out, float *rim);
bool hide_step(const HideGround *g, const HideFoot *f, V3 way, float by, HideFoot *out);
V3s hide_lay(Mem *m, const HideGround *g, V3s line, float most);
HideFoot hide_any(const HideGround *g, uint32_t seed, uint32_t k);
typedef struct { size_t v[3]; float by[3]; } HideShare;
HideShare hide_between(const HideGround *g, const HideFoot *f);
/// What a place hangs on, each name once; up to three corners of HANGS.
typedef struct { size_t n; HideHang c[3 * HANGS]; } HideHung;
void hide_hang(const HideGround *g, const HideFoot *f, HideHung *out);
void hide_held(Mem *m, const HideGround *g, const HideFoot *f, Shares *out);
const HideBone *hide_bone(const HideGround *g, const char *name);
const HideBone *hide_bone_of(const HideGround *g, const char *name, const char *end);               // of `name` with `end` after it
V3 hide_across(const HideGround *g, const HideFoot *f);
bool hide_on_face(const HideGround *g, V3 p, V3 up, V3 *way, float *deep);
float hide_of(const HideHung *h, const char *const *names, size_t n);
/// Something of every point of the skin, `size` bytes each: `f` writes it, what no face of skin has keeps what is there.
void hide_each(Mem *m, const HideGround *g, unsigned threads, void *into, size_t size, void (*f)(void *of, const HideFoot *f, void *out), void *of);

// ---- where.c: a word or a place on a bone
enum { HIDE_WORDS = 34 };
extern const char *const hide_WORDS[HIDE_WORDS];
bool hide_of_face(const char *w);
const char *hide_no_face(Mem *m, const char *call, const char *at, bool head);     // why such a word is no place on a body without a face; `head`: it has one
bool hide_back_of_hand(const HideGround *g, const char *side, V3 *out);
float hide_at_joint(const HideGround *g, const HideFoot *f, const char *bone, float r);
float hide_word(const HideGround *g, const char *w, const HideFoot *f, const HideHung *hang);
/// `word`, or where that is NULL round a place: thinning out to nothing at `r` metres from the rim of a hole, which is `rim` off its middle.
typedef struct { const char *word; V3 at, up; float r, rim; } HideWhere;
LIST(HideWhere, HideWheres);
float hide_on(const HideWhere *w, const HideGround *g, const HideFoot *f, const HideHung *hang);
float hide_most(HideWheres w, const HideGround *g, const HideFoot *f, const HideHung *hang);         // of any of them, 0 of none

// ---- lines.c, veins.c
typedef struct { const HideGround *g; float old, much; uint32_t seed; HideWheres at; unsigned threads; } HideLines;      // at: only here, empty for all
typedef struct { V3 c[4]; } HideToe;
LIST(HideToe, HideToes);
void hide_joints(Mem *m, const HideLines *l, HideStrokes *out);
void hide_toes(Mem *m, const HideLines *l, HideToes toes, HideStrokes *out);
void hide_face_lines(Mem *m, const HideLines *l, HideStrokes *out);
void hide_fine(Mem *m, const HideLines *l, bool face, HideStrokes *out);
void hide_veins(Mem *m, const HideGround *g, float much, uint32_t seed, HideStrokes *out);
void hide_veins_at(Mem *m, const HideGround *g, const HideWhere *at, float much, const float *long_, const float *wide, uint32_t seed, HideStrokes *out);

// ---- motif.c: drawings by a word
LIST(D2s, HideLoops);
/// model::text: outlines made one, the outer ones and their holes one after another; those of an SVG's path; and letters 1 tall. What they
/// answer lies in `m`.
typedef struct {
    void *of;
    bool (*regions)(void *of, Mem *m, HideLoops loops, HideLoops *out);
    bool (*svg)(void *of, Mem *m, const char *path, HideLoops *out, const char **why);
    bool (*text)(void *of, Mem *m, const char *words, const char *font, HideLoops *out, const char **why);      // text(words, 1., font, 1., 0., 0.10)
} HidePen;
typedef struct { HideLoops loops; double every; } HideArt;      // every, of a band: how wide one of it is where it is 1 tall
enum { HIDE_FLAT = 12, HIDE_BANDS = 7, HIDE_FACES = 7 };
extern const char *const hide_FLAT[HIDE_FLAT], *const hide_BANDS[HIDE_BANDS], *const hide_FACES[HIDE_FACES];
bool hide_flat(Mem *m, const HidePen *pen, const char *name, HideArt *out);
bool hide_band(Mem *m, const HidePen *pen, const char *name, HideArt *out);
bool hide_written(Mem *m, const HidePen *pen, const char *words, const char *font, HideArt *out, const char **why);
bool hide_painted(Mem *m, const HidePen *pen, const char *name, const HideFace *f, HideLoops *out);          // paint for a face
void hide_bounds(HideLoops loops, D2 out[2]);
HideLoops hide_whole(Mem *m, HideLoops loops);

// ---- hide.c, stain.c, ink.c: the calls
typedef struct { const char *kind, *at; double much; } HideOwn;
LIST(HideOwn, HideOwns);
/// at: a place inside the digit under it; way: on to its edge; up: out of it; half its width and length.
typedef struct { V3 at, way, up; float wide, long_; } HideNail;
LIST(HideNail, HideNails);
/// What a human() body has. brute: it is one of rig/human/brute.rs, `own` what its hide has on it unasked. toes: of the left foot, by their
/// joints and end; nails: of its left hand, then of its left foot; both empty when it has no bones.
typedef struct { bool brute; HideOwns own; double age, weight, muscle, masc; bool boned; HideToes toes; HideNails nails; } HidePerson;
/// A figure and the mesh its pictures are made from; is: which of its faces are meant, empty for all. person: NULL when human() did not make it.
/// face: of that person, or as `hide_guessed` has it; NULL for none.
typedef struct { const Figure *f; const Mesh *mesh; Hangs hangs; const HidePerson *person; const HideFace *face; Flags is; const PlaceAsk *places; const HidePen *pen; unsigned threads; } HideOver;
/// Where a face is on a head nobody made here, by its bone and how high it stands over that: `own` the usual person's, `from` that one's head.
bool hide_guessed(Mem *m, const Figure *f, const HideFace *own, V3 from, HideFace *out);
bool hide_made(Mem *m, const HideOver *a, const RHideRecipes *all, const uint8_t key[32], HideMarks *out, RSpan *where, const char **why);
bool hide_stained(Mem *m, const HideOver *a, const RStainRecipe *h, const uint8_t key[32], HideMarks *out, RSpan *where, const char **why);
bool hide_inked(Mem *m, const HideOver *a, const RInkRecipe *h, const uint8_t key[32], HideMarks *out, RSpan *where, const char **why);
/// The materials that are a figure's skin; human: whether human() made it.
Words hide_skins(Mem *m, const RHideRecipes *hides, const RInkRecipes *inks, bool human, const Figure *f);
