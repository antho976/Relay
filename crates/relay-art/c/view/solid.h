// What c/view/solid.c gives c/view/sheet.c: a mesh that stands still, as relay-solid pictures it.
#pragma once
#include "file/bytes.h"
#include "mesh/mesh.h"

typedef struct { int16_t c[3]; } SolidWay;
LIST(SolidWay, SolidWays);
LIST(uint16_t, SolidShorts);
/// Y is up. `piece`: of each triangle; `open`, by piece: seen from behind too. The rest is `solid_measure`'s.
typedef struct {
    V3s at;
    SolidWays facing;
    Rgbas color;
    Tris tris;
    Ids piece;
    Flags open;
    V3 low, high, middle;
    float reach, round;
} SolidMesh;
/// Where the light does not reach, and the dark on the floor under it: once for a mesh, whichever side it is seen from.
typedef struct { SolidShorts near; V3 across, up, middle; float reach, dark[4]; Bytes floor; } SolidShadows;
typedef enum { SOLID_FRONT, SOLID_SIDE, SOLID_TOP, SOLID_DEPTH } SolidSight;
#define SOLID_RAD 0.0174532925199432957692f

void solid_measure(SolidMesh *s);
SolidWay solid_pack(V3 n);
void solid_shadows(Mem *m, const SolidMesh *s, unsigned threads, SolidShadows *out);
/// Four bytes a pixel, the colour not times its alpha. `shade`: for SOLID_DEPTH. `across`, `up`: what a flat view shows, in the mesh's units.
Bytes solid_draw(Mem *m, const SolidMesh *s, const SolidShadows *shade, SolidSight sight, float turn, float tilt, uint32_t wide, uint32_t high, unsigned threads, float *across, float *up);
