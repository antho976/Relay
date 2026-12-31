// The real hairs that lie beside a model's file, <name>_Groom.json and _Groom.abc (groom/abc.h writes them, m.strands(real=True) of the door asks for it), for a picture: an engine
// shows those near by, and the strips in the .glb only far off. Without this every picture of the file showed the strips, and a maker judged another coat than the game has.
//
//   HairsFile f; const char *why;
//   if (hairs_beside(&m, root, "dog/SM_Dog.glb", &f, &why)) {
//       const DrawModel *a = hairs_on(&m, root, model, &f, (HairsHow){.moves = true, .threads = 8}, &why);   // the same with its hairs by the strand and without the strips they stand for; or NULL
//       Given g = {.model = a, ..};                                    // draw_ask
//   }
#pragma once
#include "ask/draw.h"
#include "review/see.h"

/// What lies beside a file. `key`: another one once either of the two was written anew; `strips`: the materials of the strips they stand for.
typedef struct { const char *file; Json said; DrawNames strips; uint8_t key[32]; } HairsFile;
/// false: nothing does; or, where `why` is not NULL, it is no list of hairs.
bool hairs_beside(Mem *m, const char *root, const char *path, HairsFile *out, const char **why);
/// `moves`: it can be asked for at any moment of its clips, as `bare` can; else it stands. `now`: `bare`'s mesh at the one moment it is wanted at; NULL: at rest.
typedef struct { bool moves; const Mesh *now; unsigned threads; } HairsHow;
/// `bare` with its hairs. `bare` stays in use. A hair goes with the skin its root stands on, place and turn, stiff all along: as an engine carries hairs that do not swing. NULL: `why`.
const DrawModel *hairs_on(Mem *m, const char *root, const DrawModel *bare, const HairsFile *f, HairsHow how, const char **why);
size_t hairs_many(const DrawModel *a);
/// Where some of them are, for a camera that is to have all of it in: they reach out farther than its strips.
V3s hairs_ends(Mem *m, const DrawModel *a);
/// What an answer says of which of the two its pictures show. `a` NULL: `why` not; `strips`: those were asked for; `lit`: some of its pictures are.
const char *hairs_said(Mem *m, const DrawModel *a, const char *why, bool strips, bool lit);
#define HAIRS_WHICH "hair is real, what a game shows near by, or strips, what it shows far off"

/// A picture of it by the light and the camera of review/see.h, which draws no hair: the same lamps and the same room, by the path tracer, on the card where there is one.
typedef struct { const DrawKit *kit; const DrawModel *model; Materials mats; } HairsShot;
bool hairs_photo(Mem *m, const HairsShot *s, const SeeCam *cam, const size_t size[2], SeeLight light, SeePhoto *out, const char **why);

// ---- carry.c: a hair on the skin that moves under it
/// Each hair's triangle, its place in `corners`, three a triangle, and where on it the hair stands at rest.
typedef struct { Ids tri; V3s foot; } HairsHeld;
/// `lines`: `n` points a hair, root first. `keep`: the triangles that are skin.
HairsHeld hairs_held(Mem *m, const V3s *rest, const Ids *corners, const Flags *keep, const V3s *lines, size_t n, unsigned threads);
/// `lines`, `n` points for every `by`-th of the hairs, put where they are when the skin `rest` is as `now`. Which way is out of it there its corners' `normal` say, where both have them, else its triangles.
void hairs_carry(const HairsHeld *h, const Mesh *rest, const Mesh *now, V3s *lines, size_t n, size_t by, unsigned threads);
/// What is amiss with some of them there, `was` as at rest and `is` as they are: that they go in at one side of the skin and come out at another, sink under it so many at one place that it is bare, or stand on skin drawn out so far that it
/// shows between them. A line of it, or NULL. `tri`: what each stands on.
typedef struct { const V3s *rest, *now; const Ids *corners; const Flags *keep; V3s was, is; Ids tri; size_t n; } HairsSome;
const char *hairs_amiss(Mem *m, const HairsSome *s, unsigned threads);

// ---- read.c: lines out of the file, of the one form that groom_curves writes
/// Each line's number of points, and of what group; each point in metres, Z up; how thick there, across, metres; its colour. Lines that only guide others are left out.
typedef struct { Ids counts, group; V3s at, color; Floats wide; } HairsLines;
bool hairs_read(Mem *m, const uint8_t *p, size_t n, HairsLines *out, const char **why);
