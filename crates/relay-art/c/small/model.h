// A .glb taken apart into what a small one is made of: points that are drawn, what they are made of, bones and clips, and what a game bumps into. For the files of c/small.
#pragma once
#include "small/in.h"
#include "tree/tree.h"

/// All that tells two points apart, with no holes, for they are compared as bytes. `moves`: a sum of how the shapes of a face move it.
typedef struct { V3 at, way, tan; float hand; V2 uv; uint8_t color[4]; uint16_t joint[4]; float weight[4]; uint32_t mat, moves; } SlimPoint;
_Static_assert(sizeof(SlimPoint) == 84, "no holes");
LIST(SlimPoint, SlimPoints);
typedef enum { SLIM_BASE, SLIM_WAYS, SLIM_ORM, SLIM_SHADE, SLIM_GLOW, SLIM_MAPS } SlimMap;       // as a file has them; SHADE: what lies in the shade of itself, in the red
/// `p`: the picture's bytes in the file, NULL for none; `by`: what the file does to UVs before it looks there.
typedef struct { const uint8_t *p; size_t n; float by[2][3]; } SlimLaid;
typedef struct {
    const char *name;
    float color[4], metal, rough, bump, shade, glow[3], cut;             // colour and glow of light
    bool clear, holes, both;                                             // clear: one sees through it; holes: cut out at `cut`
    SlimLaid map[SLIM_MAPS];
    SlimLaid see; float glass, there;                                     // how much of it is glass where (red), and how much it lets by there; `there`: how much of it is there at all
    SlimLaid grain; float grain_metres, grain_strong;                    // the picture that says which fine tile lies where (stuff/grain.h)
} SlimMat;
LIST(SlimMat, SlimMats);
typedef struct { const char *name; Ids at; V3s by; float is; } SlimMorph;   // which points it moves, and by how much; `is`: how far it is on from the start
LIST(SlimMorph, SlimMorphs);
typedef struct { const char *name; uint32_t parent; float by[3], turn[4], size[3]; } SlimBone;
LIST(SlimBone, SlimBones);
typedef struct { uint32_t bone; Xf inverse; } SlimJoint;
LIST(SlimJoint, SlimJoints);
/// `what`: 0 where to, 1 turned, 2 how large, 3 shapes of a face (`of` the first of `each`).
typedef struct { uint32_t of; int what; size_t each; bool steps, curve; Floats times, values; } SlimTrack;
LIST(SlimTrack, SlimTracks);
typedef struct { const char *name; float from, to; SlimTracks tracks; } SlimClip;
LIST(SlimClip, SlimClips);
typedef struct { const char *name; V3s at; Ids corners; } SlimHull;
LIST(SlimHull, SlimHulls);
typedef struct {
    const char *name;
    SlimPoints points;
    Ids corners;
    SlimMats mats;
    SlimMorphs morphs;
    SlimBones bones;                 // none of what stands still
    SlimJoints joints;
    SlimClips clips;
    SlimHulls hulls;
    bool ways, tans, colors;         // whether the file has them
    bool ours;                       // written by this tool: what the points' colours say is wear and dirt
} SlimModel;
/// NULL, or why not. It points into the file, which has been said plainly (probe_plain).
const char *slim_model(Mem *m, const char *name, const uint8_t *file, size_t n, SlimModel *out);
/// Points that are alike made one, and none that no triangle has.
void slim_met(Mem *m, SlimPoints *points, Ids *corners, SlimMorphs *morphs);
/// Ropes and wires as tubes, the strands of a rope as one; true where there was one (cord.c).
bool slim_corded(Mem *m, SlimPoints *points, Ids *corners);

// ---- sheet.c: what many materials wear on one set of pictures
/// A material's own place on a sheet: which part of its pictures (`lo` to `hi` of its UVs), and where that lies there in pixels, with `edge` round it of the same once more.
typedef struct { uint32_t model, mat; bool flat, whole; float lo[2], hi[2]; double metres; uint32_t x, y, wide, high, edge; } SlimCell;
LIST(SlimCell, SlimCells);
/// All that is drawn at once: one material. `tiles`: one picture that is laid many times beside itself, as it was.
typedef struct { SlimCells cells; bool clear, tiles, holes, both, has[SLIM_MAPS], tinted; float cut, glow, factor[6]; uint32_t wide, high; const char *name; } SlimSheet;   // factor: colour, alpha, roughness, metal where it has no such picture
LIST(SlimSheet, SlimSheets);
LIST(SlimModel, SlimModels);
LIST(size_t, SlimWheres);
LIST(const char *, SlimNotes);
typedef struct { uint32_t side; bool ways, one; } SlimLay;                 // ways: with a picture of directions; one: nothing is seen through, so that it is one sheet
/// Which sheets there are, of `side` pixels at most. `sheet`: of each model's materials, SIZE_MAX of one no triangle has.
void slim_sheets(Mem *m, const SlimModels *all, const SlimLay *how, SlimSheets *out, SlimWheres *sheet, SlimWheres *cell);
/// One of its pictures at its full size; SLIM_ORM with SLIM_SHADE in the red. What could not be read is told in `notes`.
/// `tiles`: a GrainShelf, for what is finer than its pictures: that a small file has in them, as far as their pixels show it.
SlimPic slim_baked(Mem *m, const SlimModels *all, const SlimSheet *s, SlimMap map, void *tiles, unsigned threads, SlimNotes *notes);
void *slim_tiles(Mem *m);                                                  // a GrainShelf of one's own
void slim_tiles_gone(void *tiles);
/// Where a UV of a cell lies on its sheet.
V2 slim_put_on(const SlimSheet *s, const SlimCell *c, V2 uv);
SlimPic slim_half(Mem *m, const SlimPic *of, SlimIs is, bool clear);       // ktx.c

// ---- move.c
Xf slim_placed(const float by[3], const float turn[4], const float size[3]);    // model.c
void slim_at(const SlimTrack *t, float when, float *out);                       // `each` numbers
V3s slim_posed(Mem *m, const SlimModel *t, const SlimClip *c, float when);
void slim_fewer_keys(Mem *m, SlimModel *t, float metres, float fast);
