// The skin of a thing as it is, for what it touches: a ring has its hole, a bowl its hollow, a chest its floor. A hull (shape.h) fills them.
// Made once for all that are of one mesh, never changed after that, and read by many threads at a time.
#pragma once
#include "physics/shape.h"

typedef struct { V3 lo, hi; uint32_t from, count; } SkinNode;     // a leaf's triangles from `from` on; else the left child comes next and the right one is `from`
LIST(SkinNode, SkinNodes);
/// A triangle, its way out, and the ways out over its edges and at its corners: which side of the skin a place is on hangs on those.
typedef struct { V3 p[3], n, edge[3], corner[3]; uint8_t open; } SkinTri;      // open: a bit for each edge that has no other side
LIST(SkinTri, SkinTris);
typedef struct { V3 lo, hi; uint32_t root; bool hollow; } SkinLump;         // hollow: a space shut in another lump
LIST(SkinLump, SkinLumps);
typedef struct { V3 p, half; } SkinSpot;                                      // half: from the middle of a bit of a sharp edge to its end, 0 of a corner
LIST(SkinSpot, SkinSpots);
typedef struct { V3 mid; float far; uint32_t from, count; } SkinLot;         // places of the skin that lie together
LIST(SkinLot, SkinLots);
typedef struct {
    SkinTris tris; SkinNodes nodes; SkinLumps lumps;
    SkinSpots spots; SkinLots lots;       // the corners and the sharp edges, bit by bit: what of it can touch something first
    Floats field; int side[3]; float cell; V3 first;     // how far each place of a coarse grid is from the skin, below 0 inside; none for a large one
    double sheet;                   // half as thick as it is taken to be, of what is not closed; 0: closed
    bool ground;                    // not closed, and only met from the side its triangles look to
    V3 lo, hi; double size;
    double thin;                    // how thick it is where it is thinnest, or nearly
} PhSkin;

typedef enum { SKIN_THING, SKIN_GROUND } SkinAs;
/// False for a mesh with nothing in it. `thick`: of a sheet that is not closed.
bool husk_new(Mem *m, PhTris t, SkinAs as, double thick, unsigned threads, PhSkin *out);
/// How far a place is from the skin, below 0 inside it, and the way out there. False beyond `most`: outside, that is; of a place deep inside it says how deep.
bool husk_near(const PhSkin *s, D3 p, double most, double *d, D3 *way);
/// How far its hull stands out of it, at worst: 0 for what is convex.
double husk_hollow(const PhSkin *s, const Convex *hull);
typedef struct { D3 at, n; double d; } SkinTouch;           // half way between the two skins, the way from the first to the second
LIST(SkinTouch, SkinTouches);
typedef struct { SkinTouches all, some; SkinSpots spots; PhPoints few; } SkinRoom;
enum { SKIN_WAYS = 6 };
/// Where two meet or will within `most`, in the first's space, as up to SKIN_WAYS sides of four places each, the deepest first; how many.
size_t husk_meet(Mem *m, SkinRoom *room, const PhSkin *a, const PhSkin *b, const D33 *turned, D3 x, double most, PhMeeting out[SKIN_WAYS]);
/// How deep one is in the other at worst; 0 where they do not meet. `gap`: how near they come, `far` when farther.
double husk_deep(const PhSkin *a, const PhSkin *b, const D33 *turned, D3 x, double far, double *gap);
