// What the files of c/adopt share.
#pragma once
#include "adopt/adopt.h"
#include "ask/look.h"
#include "ask/thing.h"
#include "shown/shown.h"
#include "mesh/bvh.h"
#include <float.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

/// A picture and the same ever smaller. What no face shows is filled from what is beside it, so that no smaller one has the dark between the islands.
typedef struct { size_t wide, high; const Rgba *px; } AdoptPic;
LIST(AdoptPic, AdoptPics);
typedef struct { AdoptPics of; bool light; } AdoptSteps;            // light: the colours are a screen's
typedef struct { const AdoptSteps *of; float by[2][3]; } AdoptLaid;
typedef struct { const char *name; V3 color, emit; float rough, metal, bump; AdoptLaid color_map, orm_map, normal_map, emit_map; bool holes; } AdoptMat;
LIST(AdoptMat, AdoptMats);
struct AdoptFile {
    Mem *mem;                            // where it lies
    Mesh mesh;                           // triangles, z up, in the file's metres
    V3s normal;                          // by corner, each one long
    V2s uv;                              // v up, as the file's reader has them
    Rgbas tint; bool tinted, coded;             // by corner
    Ids mat;
    AdoptMats mats;
    Bvh tree;
    Box3 box;
    Linear linear;
    AdoptLook look;
    // light.c, at the first asking
    pthread_mutex_t *lock;
    bool *found;
    struct AdoptLight *light;
};
/// How bright a face is by its way: eight numbers, and by how deep it lies; `deep`: that, by point.
typedef struct AdoptLight { float by[9], share; Floats deep; } AdoptLight;
/// The logarithm of it at a place, its mean 0.
float adopt_shade(const AdoptFile *f, const AdoptSpot *s, V3 n);

typedef struct { const Mesh *mesh; const V2s *uv; const Ids *mat; const float (*by)[3]; const Flags *uses; } AdoptUses;
/// read.c: what every file has beside its look; card.c: a picture alone, as a model of it.
void adopt_lamp(Mem *m, AdoptFile *f);
bool adopt_is_card(const void *file, size_t n);
bool adopt_card(Mem *m, const void *file, size_t n, unsigned threads, AdoptFile *f, Why *why);
/// `uses`: which materials' faces show the picture. No faces: all of it is shown.
const AdoptSteps *adopt_steps(Mem *m, const Picture *p, bool light, const AdoptUses *uses, unsigned threads);
/// `lod`: how many times halved, 0 for the picture itself.
void adopt_look_at(const AdoptSteps *p, const Linear *l, float u, float v, float lod, float out[4]);
