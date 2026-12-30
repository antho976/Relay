// What the files of c/folk say to each other of what they make.
#pragma once
#include "folk/ask.h"
#include "folk/like.h"
#include "fig/fig.h"
#include "fig/copy.h"
#include "rig/rig.h"

enum { FOLK_NEAR = 3 };                                            // so many makes of a piece, of fewer and fewer triangles; the last a person has is made of all he is
/// A piece as it was made, cut out of the figure it was made on, barefoot, on the bones everybody has, by their places in `folk_joints`.
typedef struct { Mesh mesh; Hangs skin; Ids tinted, sewn; FolkTies ties; size_t mop; } FolkThin;      // tinted: for each triangle which of its tints is on it, UINT32_MAX for none. sewn: the first of all
/// points that lie where each does, two sides of one seam. mop: from which triangle on it is what fills hair out under its strips
/// means: the mean colour under each of its tints, in linear light. lift: how thick its soles are. shut: a shoe that shows no toes. round: it goes round both legs; legs: it goes down each. waist: it starts there. want: how many pixels a side it wants of the sheet.
/// solid: of hair in a look, a shut shape without strips.
typedef struct { const FolkPiece *is; uint32_t base; FolkThin thin[FOLK_NEAR], solid[FOLK_NEAR]; D3s means, far; float lift, area; bool shut, shoe, round, legs, waist; FolkPic pic; Json look; size_t drawings; } FolkMakePiece;
LIST(FolkMakePiece, FolkMakePieces);

// ---- sheet.c: many pictures on one
/// A sheet of `most_` pixels a side, or half that or less where all of them go on it. masked: the colour says what is seen through. False: `why`.
bool folk_sheet(Mem *m, FolkPics of, uint32_t most_, bool masked, unsigned threads, FolkSheet *out, const char **why);
/// The mean colour, in linear light, that a picture has under these triangles of a mesh; false where they are on none of it. each: that of each triangle
/// there is, or NULL.
bool folk_mean(Mem *m, const Bytes *png, const Mesh *mesh, Flags on, D3 *out, D3s *each);

// ---- wear.c: one over another
/// What somebody has on, from the skin out. in: for a skin, so far under each point one looks out of it to tell whether it shows; FLT_MAX: never does. mop: from which triangle of hair on it is no strips; gone: how far it was lifted; sheets: which of what fills hair out would be a sheet over a shoulder.
/// face: of a skin, what is its face; up: how each point of it faces; under: the place of the skin below it. beard: hair that hangs on the face and on nothing under it. hair: it gives way to what is under it, and
/// hides nothing.
typedef struct { V3s at, up, under; Tris tris; Ids sewn; Hangs hang; Flags keep, face; Floats in, gone; Ids sheets; size_t mop; bool hair, beard, skin, round, waist; } FolkLayer;
LIST(FolkLayer, FolkLayers);
/// Which point stands for all that lie at the same place, `near` or closer.
Ids folk_places(Mem *m, V3s at, float near);
/// Presses each in under what is worn over it, and lays hair over what it falls on; then what never shows is not to be kept, and what lies under
/// something goes with the bones that go with that.
/// limb: what each bone is of (FolkLimb); top: how high the hips' joints are.
void folk_worn(Mem *m, FolkLayers *all, const Flags *limb, float top, unsigned threads);

// ---- skirt.c: what goes round both legs
enum { FOLK_COLUMNS = 8, FOLK_DOWN = 3 };
typedef enum { FOLK_REST, FOLK_HIPS, FOLK_BACK, FOLK_LEFT, FOLK_RIGHT, FOLK_SKIRT_TOP, FOLK_SKIRT } FolkLimb;
FolkLimb folk_limb(const char *bone);
const char *folk_skirt_bone(Mem *m, int column, int down);
/// A thing that goes round him as it lies on him. some: which of its points are not on his arms. round: which row of bones each belongs to.
typedef struct { V3s at; Ids corners, sewn; Flags some; Floats round; } FolkRound;
LIST(FolkRound, FolkRounds);
/// The bones for it on somebody: where each row starts and each bone ends, from the hips to the hem. first: the first of them, NO_BONE where nobody of
/// the crowd wears such a thing; is: whether this one does. leg: the bones of each from the hip to the toes, thick: how thick it is there.
typedef struct { size_t first; bool is; V3 mid, ring[FOLK_COLUMNS][FOLK_DOWN + 1]; float top, hem, thick[4]; Quat hips; size_t leg[2][4]; } FolkSkirt;
bool folk_goes_round(const Mesh *mesh, float hip);                 // whether it is such a thing, on who has his hips so high
/// lift: how far what is in `joints` is raised by his soles; no point that is asked for is.
FolkSkirt folk_skirt(Mem *m, const Words *bones, const Joints *joints, float lift, FolkRounds on);
void folk_skirt_joints(Mem *m, const FolkSkirt *s, const Words *bones, float lift, Joints *joints);
void folk_skirted(Mem *m, const FolkSkirt *s, const Words *bones, FolkRound *is, const FolkRound *over, Hangs *hang);
void folk_legs(FolkSkirt *s, const Words *bones, const Pose *stands, float lift, V3s at, const Hangs *hang);
float folk_skirt_walks(Mem *m, const FolkSkirt *s, const Joints *joints, size_t hips, Clip *clip);
void folk_skirt_chains(Mem *m, const FolkSkirt *s, const Words *bones, Figure *f);

// ---- tried.c: all of it once more, as he moves
/// Eases what his clips draw out and presses in what comes through in them. loose: which of his parts are hair; face: which points stay as they are; left: how far each part may go in; hems: how low each hangs, for one that goes round him, and very high for others; bones_each: how many of them may hold one point.
void folk_tried(Mem *m, Figure *f, const Flags *loose, const Flags *face, const Floats *left, const Floats *hems, size_t bones_each, unsigned threads);

// ---- walk.c: how it moves
/// What a clip of a gait is called on who walks for all of them (ready.star).
const char *folk_gait(Mem *m, const char *is, Text gait);
/// A clip of one on the bones of another of the same body: each bone turns as it did, and the hips go as much further as the legs are longer. lift: how
/// high he stands in his shoes; pace: how much quicker he steps; step: how long his steps are, of one that is as long as his legs would have it.
/// How far from its middle a body with all it has on goes to a side and before, every so many metres up; its arms are no part of it.
#define FOLK_SLICE 0.05f
typedef struct { Floats wide, deep; } FolkGirth;
/// girth: of who walks; his arms hang so far out that no hand goes through a skirt.
Clip folk_walk(Mem *m, const Clip *of, const Joints *from, const Joints *to, const FolkGirth *girth, float lift, float pace, float step, const char *name);
/// Looks at him as an export does, in each of his clips, and mends what is found: pressed in, held together, left out. hand: which points stay.
void folk_looked(Mem *m, Figure *f, const Flags *loose, const Flags *hand, const Floats *hems, size_t bones_each, unsigned threads);
