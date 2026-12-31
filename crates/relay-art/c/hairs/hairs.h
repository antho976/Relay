// The real hairs that lie beside a model's file, <name>_Groom.json and _Groom.abc (groom/abc.h writes them, m.strands(real=True) of the door asks for it), for a picture: an engine
// shows those near by, and the strips in the .glb only far off. Without this every picture of the file showed the strips, and a maker judged another coat than the game has.
//
//   HairsFile f; const char *why;
//   if (hairs_beside(&m, root, "dog/SM_Dog.glb", &f, &why)) {
//       const DrawModel *a = hairs_on(&m, model, &f, 8, &why);         // the same with its hairs by the strand and without the strips they stand for; or NULL
//       Given g = {.model = a, ..};                                    // draw_ask
//   }
#pragma once
#include "ask/draw.h"
#include "review/see.h"

/// What lies beside a file. `key`: another one once either of the two was written anew; `strips`: the materials of the strips they stand for.
typedef struct { const char *file; Json said; DrawNames strips; uint8_t key[32]; } HairsFile;
/// false: nothing does; or, where `why` is not NULL, it is no list of hairs.
bool hairs_beside(Mem *m, const char *root, const char *path, HairsFile *out, const char **why);
/// `bare` standing, with its hairs. `bare` stays in use. NULL: `why`.
const DrawModel *hairs_on(Mem *m, const char *root, const DrawModel *bare, const HairsFile *f, unsigned threads, const char **why);
size_t hairs_many(const DrawModel *a);
/// Where some of them are, for a camera that is to have all of it in: they reach out farther than its strips.
V3s hairs_ends(Mem *m, const DrawModel *a);
/// What an answer says of which of the two its pictures show. `a` NULL: `why` not; `strips`: those were asked for; `lit`: some of its pictures are.
const char *hairs_said(Mem *m, const DrawModel *a, const char *why, bool strips, bool lit);
#define HAIRS_WHICH "hair is real, what a game shows near by, or strips, what it shows far off"

/// A picture of it by the light and the camera of review/see.h, which draws no hair: the same lamps and the same room, by the path tracer, on the card where there is one.
typedef struct { const DrawKit *kit; const DrawModel *model; Materials mats; } HairsShot;
bool hairs_photo(Mem *m, const HairsShot *s, const SeeCam *cam, const size_t size[2], SeeLight light, SeePhoto *out, const char **why);

// ---- read.c: lines out of the file, of the one form that groom_curves writes
/// Each line's number of points, and of what group; each point in metres, Z up; how thick there, across, metres; its colour. Lines that only guide others are left out.
typedef struct { Ids counts, group; V3s at, color; Floats wide; } HairsLines;
bool hairs_read(Mem *m, const uint8_t *p, size_t n, HairsLines *out, const char **why);
