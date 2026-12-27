// What a body is made of for its contacts: convex pieces (hulls, balls and capsules, which are a point and a line with a round skin) and, for
// what never moves, a model's own triangles. src/physics/shape.rs and contact.rs in C. What is made is not changed again and may be shared:
// a piece moved elsewhere has the lists of rings and neighbours of the one it was.
#pragma once
#include "mesh/mesh.h"
#include "physics/m.h"

LIST(uint16_t, PhShorts);
LIST(uint64_t, PhLongs);
/// One flat side: its way out, how far along it, and its corners in turn, `many` from `from` on in `ring`.
typedef struct { D3 n; double d; uint32_t from, many; } ConvexSide;
LIST(ConvexSide, ConvexSides);
/// One point is a ball, two are a capsule, three a triangle, more a hull.
typedef struct {
    D3s p;
    ConvexSides sides;
    PhShorts ring;
    double r;                         // how thick its round skin is
    D3 middle; double reach;          // its middle, and how far it reaches from there, the skin counted
    Ids near_from; PhShorts near;     // for each corner those along its edges; empty when there are few
    Ids meets_from; PhShorts meets;   // and the sides that meet there
    D3 lo, hi;
} Convex;
LIST(Convex, Convexes);
typedef struct { D3 p[3]; } PhTri;
LIST(PhTri, PhTris);

Convex convex_ball(Mem *m, D3 at, double r);
Convex convex_capsule(Mem *m, D3 a, D3 b, double r);
Convex convex_block(Mem *m, D3 lo, D3 hi);
bool convex_hull(Mem *m, D3s points, Convex *out);          // of flat ones a slab a hair thick; false for no points
Convex convex_triangle(Mem *m, const D3 t[3]);
Convex convex_moved(Mem *m, const Convex *c, const DPose *by);
size_t convex_far(const Convex *c, D3 d, size_t from);      // the corner farthest along `d`, looked for from `from`
const ConvexSide *convex_side(const Convex *c, D3 d);       // the side that looks along `d` most; NULL for none
double convex_volume(const Convex *c);
void convex_fans(Mem *m, const Convex *c, PhTris *more);    // its surface as triangles, put behind what is there
bool convex_holds(const Convex *c, D3 p, double by);        // whether a point is in it, `by` or more under its surface
double convex_under(const Convex *c, const D33 *m, D3 x, double z, D3 *at);   // how much of it is under `z`, and the middle of that
void convex_bounds(D3s p, D3 *lo, D3 *hi);
D3 convex_on_line(D3 p, D3 a, D3 b);

/// A mesh's joined lumps, those of one part apart from another's: lump i has tri[from[i]] up to tri[from[i + 1]].
typedef struct { Ids from, tri; } PhLumps;
PhLumps convex_lumps(Mem *m, Tris tris, const Ids *part, V3s p);        // `part`: NULL for none
/// Triangles as convex pieces, `most` at most: lump i of them is of[from[i]] up to of[from[i + 1]].
Convexes convex_pieces(Mem *m, PhTris of, Ids from, size_t most, unsigned threads);

// ---- triangles that stay: met from outside only, and never at an edge that is flat or folds inward
typedef struct { D3 lo, hi; uint32_t from, count; } PhNode;
LIST(PhNode, PhNodes);
typedef struct { bool is[3]; D3 way[3]; } PhOver;           // over each edge the way out of the triangle there, where it bends outward
LIST(PhOver, PhOvers);
typedef struct { Convexes tris; PhOvers over; PhNodes nodes; Ids order; D3 lo, hi; } PhGround;
PhGround terrain_new(Mem *m, PhTris t);
void terrain_near(Mem *m, const PhGround *g, D3 lo, D3 hi, PhLongs *out);    // those whose box meets another, put behind what is there
/// Whether triangle `t` is truly met at `at` along `n` (out of it): not at an edge its neighbour covers.
bool terrain_under(Mem *m, const PhGround *g, D3 p, double *z);         // how high the ground is straight under a place
bool terrain_meets(const PhGround *g, size_t t, D3 at, D3 n);

// ---- contact.c: where two of them meet
/// How they stand to each other: apart by `d` (below zero: into each other), along `n` from the first to the second.
typedef struct { double d; D3 n, a, b; } PhGap;
/// What the last look at a pair found, to begin the next with.
typedef struct { D3 n; uint16_t a, b; } PhHint;
typedef struct { D3 at; double d; } PhPoint;                // half way between their surfaces, and how far apart they are there
LIST(PhPoint, PhPoints);
typedef struct { D3 n; PhPoint p[4]; size_t count; } PhMeeting;
/// Lists used again from one pair to the next.
typedef struct { D3s base, other, next; PhPoints found; } MeetRoom;
/// Where two pieces meet, or will within `most`, in the first's space; the second stands there at `turned`, `x`.
bool phmeet_pieces(Mem *m, MeetRoom *room, const Convex *a, const Convex *b, const D33 *turned, D3 x, PhHint *hint, double most, PhMeeting *out);
/// The same for a triangle of the ground, which pushes out on its own side only.
bool phmeet_side(Mem *m, MeetRoom *room, const Convex *t, const Convex *b, const D33 *turned, D3 x, double most, PhMeeting *out);
/// At most four, that hold as well as all: the deepest, and those that spread widest. `p` is put in another order.
size_t phmeet_few(PhPoints p, D3 n, PhPoint out[4]);
bool phmeet_gap(const Convex *a, const Convex *b, const D33 *turned, D3 x, PhHint *hint, double most, PhGap *out);
