// What a machine is put together of: plates with ground edges and lines cut into them, shells round a limb, turned joints, hoses, bolts,
// louvres, lenses and rams. Each lands on the bone and in the stuff that are at hand. src/mech/kit.rs in C; only c/mech asks for these.
// The kit is called `k` and its `Mem` is `m` wherever these are used, as the words of forge/lists.h want it.
#pragma once
#include "forge/lists.h"
#include "rig/rig.h"
#include "mech/mech.h"

V3s loft_even(Mem *m, V3s p, size_t n);                     // c/forge's: `n` places along a line, evenly
/// Where something is and how it is turned: x, y and z of its own, right-handed.
typedef struct { V3 o, x, y, z; } Fr;
static inline Fr fr_at(V3 o) { return (Fr){o, {{1.f, 0.f, 0.f}}, {{0.f, 1.f, 0.f}}, {{0.f, 0.f, 1.f}}}; }
/// Its z that way, its y as near `up` as can be: what lies on a side that looks to `way`.
static inline Fr fr_face(V3 o, V3 way, V3 up) { V3 z = unit(way), y = unit(sub(up, mul(z, dot(up, z)))); return (Fr){o, cross(y, z), y, z}; }
/// Along a limb: z from `a` to `b`, y to its front.
static inline Fr fr_along(V3 a, V3 b, V3 front) { return fr_face(a, sub(b, a), front); }
static inline V3 fr_v(Fr f, V3 p) { return add(mul(f.x, X(p)), add(mul(f.y, Y(p)), mul(f.z, Z(p)))); }
static inline V3 fr_p(Fr f, V3 p) { return add(f.o, fr_v(f, p)); }
static inline Fr fr_go(Fr f, V3 by) { f.o = fr_p(f, by); return f; }
Fr fr_turn(Fr f, int axis, float degrees);                  // about its own axis: 0 x, 1 y, 2 z
/// The one that looks to its +x, -x, +y, -y, from a place in it; its y goes along this one's z.
static inline Fr fr_side(Fr f, V3 way, V3 o) { return fr_face(fr_p(f, o), fr_v(f, way), f.z); }

typedef MechStuff Stuff;
typedef const char *KitName;
typedef struct { V3s pts; Tris tris; Floats used; } KitSkin;
/// Where a part goes: with a bone, or, a hose (`bone` NULL), with those nearest each place of it.
typedef struct { const char *bone; uint32_t free; } KitOn;
typedef struct { KitOn on; Stuff stuff; KitSkin skin; } KitPart;
LIST(KitPart, KitParts);
/// A section of a shell: how far along, and the outline there.
typedef struct { float z; V2s o; } Sec;
LIST(Sec, Secs);
typedef struct { float z; bool on; } SecOn;
typedef struct { float c[4]; } F4;
typedef struct { float c[5]; } F5;
LIST(F4, F4s);
LIST(F5, F5s);
#define SECS(...) KEPT(Secs, __VA_ARGS__)

/// A machine as it is built up.
typedef struct {
    Mem *m; const ForgeNeeds *needs;
    MechBones bones; KitParts parts;
    KitOn on; Stuff stuff;
    bool flip;                          // built on the left and put on the right
    float fine;                         // how round what is round is, and how much of the small work there is: 1 the usual
    float scale;
    float tall;                         // how high it stands, as it is drawn: what is round is as round as one sees from where all of it is seen
    float rub;
    float rod;                          // how long a ram's rod is, of the way between its ends: less for one that is pressed far in
    uint32_t hoses; V3 sink;
    bool clad; struct { Fr fr; Secs sec; V2 z, a; float t; } last;      // the last plate laid round something, to set studs on
    MechSoots soot;
} Kit;
enum { KIT_LINKS = 5 };                                     // how many bones lie along a hose

Kit kit_new(Mem *m, const ForgeNeeds *needs, float fine, float scale);
V2s kit_inset(Mem *m, V2s o, float d);                      // an outline moved inward by `d`, its corners mitred; it turns to the left
V2s kit_cut(Mem *m, float w, float h, float c);             // a rectangle with its corners cut off
V2s kit_corners(Mem *m, float w, float h, F4 c);            // the same, each corner by itself: right low, right high, left high, left low
V2s kit_sect(Mem *m, float w, float f, float b, float c, size_t n);     // across a limb: `w` to either side, `f` to its front, `b` to its back, corners taken off by `c`, `n` steps round each
V2s kit_ring(Mem *m, float r, size_t n);
V3s kit_bow(Mem *m, V3 a, V3 da, V3 b, V3 db, float long_, size_t n);   // a line of `n` places that leaves each end the way it is given and is so long: a hose
V2s kit_across(Mem *m, Secs sec, float z);                  // the section of a shell at `z`, between those it is given by
Secs kit_rounder(Kit *k, Secs sec);                         // with more sections between, on a curve through those it has
Fr kit_quad(Mem *m, const V3 p[4], V3 up, float gap, V2s *outline);     // the frame of a side by its four corners, and its outline in it, `gap` in all round
bool kit_hosed(const char *name, uint32_t *n, uint32_t *i); // which hose a bone lies along, and which of its bones it is
void kit_sorted(Secs s);                                    // by how far along
V2s kit_put_in(Mem *m, V2s l, size_t at, V2 p);
V2s kit_apart(V2s l);                                       // without those that are as the one before
size_t kit_faces(const Kit *k);

void kit_bone(Kit *k, const char *name, const char *parent, V3 at);
V3 kit_of(const Kit *k, const char *name);                  // where a bone is, as if this side were the left
void kit_on(Kit *k, const char *bone);
static inline void kit_stuff(Kit *k, Stuff s) { k->stuff = s; }
static inline void kit_glow(Kit *k, V3 into) { k->stuff = MECH_GLOW; k->sink = into; }      // what shines, and which way and how far it is drawn in when it goes out
static inline bool kit_right(const Kit *k) { return k->flip; }
static inline bool kit_small(const Kit *k) { return k->fine >= 0.6f; }                      // whether the small work of a size is worth its triangles
void kit_sooty(Kit *k, V3 at, float r);
size_t kit_seg(const Kit *k, float r);                      // how many sides something round of that radius has
/// The same on both sides: what is in it builds the left.
#define BOTH(k) for (int side_ = 0; side_ < 2 ? ((k)->flip = side_ != 0, true) : ((k)->flip = false); side_++)

void kit_rings(Kit *k, Rows rings, bool low, bool high);
void kit_steps(Kit *k, Fr fr, V2s outline, V2s steps);
void kit_plate(Kit *k, Fr fr, V2s outline, float t, float b);
void kit_panel(Kit *k, Fr fr, V2s outline, float t, float b, float rim, float lift);
void kit_block(Kit *k, Fr fr, V3 size, float b);
void kit_turned(Kit *k, Fr fr, V2s prof);
void kit_turned_by(Kit *k, Fr fr, V2s prof, size_t n);
void kit_drum(Kit *k, Fr fr, float r, float h, float b);
void kit_pipe(Kit *k, Fr fr, float out, float inn, float h, float b);
void kit_hub(Kit *k, Fr fr, float r, float h);
void kit_bolt(Kit *k, Fr fr, float r);
void kit_bolts(Kit *k, Fr fr, V2s at, float r);
void kit_shell(Kit *k, Fr fr, Secs sec, float b);
void kit_tub(Kit *k, Fr fr, Secs sec, float b, float wall, float deep);
void kit_lined(Kit *k, Fr fr, Secs sec, float b, Floats at, float w);
void kit_studs(Kit *k, V2s at, float r);
Fr kit_clad(Kit *k, Fr fr, Secs sec, V2 z, V2 a, float t, float b);
void kit_tube(Kit *k, V3s line, float r, float less, size_t n);         // as thick as `r - less * t` at `t` of its way
void kit_hose(Kit *k, const char *from, V3 a, V3 da, const char *to, V3 b, V3 db, float slack, float r);
void kit_nut(Kit *k, V3 p, V3 d, float r);
void kit_cable(Kit *k, V3s through, float r);
void kit_ram(Kit *k, const char *name, const char *from, V3 a, const char *to, V3 b, float r);
void kit_louvres(Kit *k, Fr fr, float w, float h, size_t n, float deep);
void kit_lens(Kit *k, Fr fr, float r, float deep);
void kit_letters(Kit *k, Fr fr, const char *what, float high);
void kit_print(Kit *k, Fr fr, const char *what, float high);
void kit_stripes(Kit *k, Fr fr, float w, float h, size_t n);
void kit_seam(Kit *k, Fr fr, V2s line, float w);
void kit_slots(Kit *k, Fr fr, float w, float h, size_t n);
void kit_hatch(Kit *k, Fr fr, float w, float h);
void kit_grab(Kit *k, Fr fr, float w, float off, float r);

// ---- the machines: drone.c, spider.c, android.c, walker.c
void kit_drone(Kit *k, const char *number);
void kit_spider(Kit *k, const char *number, uint32_t legs);
void kit_android(Kit *k, const char *number);
void kit_walker(Kit *k, const char *number);
Floats kit_ways(uint32_t legs);                             // which way each leg of a spider's left goes from the body, degrees from ahead
