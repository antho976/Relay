// What flies has much in common: a body drawn ring after ring and skinned with plates, wings with edges that move, propellers, legs that fold,
// a cockpit under glass. Each aeroplane is a table of numbers over these. Metres; it looks to -y, its left is +x.
#pragma once
#include "vehicle/parts.h"

struct FlyWing;
// ---- a body
/// Its cut at `y`: half its breadth, its top and its foot, how square it is above and below (2 an ellipse, more a box), at which share of its
/// height it is broadest.
typedef struct { double y, half, top, low, up, down, mid; } FlyRow;
LIST(FlyRow, FlyRows);
/// Places on it are metres round it from its top (0) down its left to its foot (`half`), less than 0 down its right; and metres along it.
typedef struct { Wrap w; double half; } FlyBody;
FlyBody fly_body(Mem *mem, FlyRows rows);
Surf fly_on(const FlyBody *b);
double fly_along(const FlyBody *b, double y);
D2 fly_side(const FlyBody *b, double y, double z);     // where on its left a place seen from the side is
D2 fly_top(const FlyBody *b, double x, double y);      // where on its back a place seen from above is
double fly_ridge(const FlyBody *b, double y);          // how high its back is
D2s fly_side_drawn(Mem *mem, const FlyBody *b, D2s yz, double step);   // an outline (y, z), closed, laid on its left
D2s fly_right(Mem *mem, D2s o);                        // the same on its right

/// Something painted flush in a plate; `in`: which of those before it lies round it, -1 for none.
typedef struct { D2s o; Stuff of; int in; } FlyMark;
LIST(FlyMark, FlyMarks);
/// How a surface is cut in plates: lines across and along, what each is of (NO_STUFF: none), openings and marks, each inside one plate; `shut`:
/// nobody sees behind them. Some neighbours are joined, by `seed`.
typedef struct { Reals u, v; Choice of; Outlines holes; FlyMarks marks; double step, gap, deep; bool shut, flip; size_t seed; } FlyPlates;
void fly_plates(Craft *b, const char *bone, Surf s, const FlyPlates *p);
/// A body skinned all round. `p.u` are shares of half the way round, the first and the last the edges of the strips on its back and its belly; `of`
/// is asked by strip (0 the back .. the last the belly) and plate. Holes on the left are made on the right too. `within`: a dark skin so
/// far under it, 0 for none; `lined`: then one that is seen from inside, so much deeper.
void fly_skin(Craft *b, const char *bone, const FlyBody *k, FlyPlates p, double within_, double lined);
FlyMarks fly_number(Mem *mem, FlyMarks to, D2 at, double high, const char *digits, bool left, Stuff of);
FlyMarks fly_rings(Mem *mem, FlyMarks to, D2 at, double r, Stuff outer, Stuff mid, Stuff inner);
FlyMarks fly_wing_rings(Mem *mem, const struct FlyWing *w, double u, double v, double r, Stuff outer, Stuff mid, Stuff inner);
/// Glass in an opening on both sides.
void fly_glaze(Craft *b, const char *bone, const FlyBody *k, D2s hole, double seal, bool both);
/// A body's open front: a lip so thick, a dark throat so deep that narrows to a share.
void fly_mouth(Craft *b, const char *bone, const FlyBody *k, double lip, double deep, double narrow, Stuff of);
/// Cloth over so many laths along a body, which sinks between them and between frames so far apart; and a piece of any surface laid as one skin.
typedef struct { const FlyBody *k; double rows, bays, sag; } FlyStrung;
D3 fly_strung(const void *of, D2 q);
void fly_cloth(Craft *b, const char *bone, Surf s, D2 from, D2 to, size_t nu, size_t nv, Stuff of);
/// A floor in it from `from` to `to` along it, which keeps so far within its sides all the way.
void fly_floor(Craft *b, const char *bone, const FlyBody *k, double from, double to, double z, double in, double thick, Stuff of);
/// A wall across it, which looks to the front, or back where it is less than nothing thick, so far inside its skin, with a doorway in it (x, z) if there is one.
void fly_wall(Craft *b, const char *bone, const FlyBody *k, double y, double in, double thick, D2s door, Stuff of);
/// A recess behind an opening: walls and a floor so deep along `up`, with frames across it.
void fly_bay(Craft *b, const char *bone, Surf s, D2s o, D3 up, double deep, Stuff of);
/// A lid with an inside, cut out of a surface, on a bone of its own that turns about the line from `a` to `e`, standing open by `deg`.
void fly_lid(Craft *b, const char *bone, const char *parent, Surf s, D2s o, Outlines glass, D3 a, D3 e, double deg, Stuff of, bool flip);

// ---- wings
/// A wing cut across: its front and its back edge there, how thick and how bent it is as shares of the way between them.
typedef struct { D3 lead, trail; double thick, bend; } FlyCut;
LIST(FlyCut, FlyCuts);
/// Its places are metres along it and shares from front to back, `side` 1 on its upper face, -1 on the lower. Cloth sinks by `sag` between ribs.
typedef struct FlyWing { FlyCuts cuts; Reals far; double chord, sag, rib; } FlyWing;
FlyWing fly_wing(Mem *mem, FlyCuts cuts);
D3 fly_wing_at(const FlyWing *w, double u, double v, double side);
double fly_wing_long(const FlyWing *w);
/// An edge that moves, between two places along it; it turns about its front, more is up.
typedef struct { const char *bone; double a, e; Stuff of; } FlyFlap;
LIST(FlyFlap, FlyFlaps);
typedef struct {
    Reals u, v;                 // lines along (metres) and across (shares, from the nose piece to the hinge)
    Choice of; FlyMarks up, down;   // marks on both faces, in metres along and metres of a middling chord
    FlyFlaps flaps;
    Stuff nose, trail, tip;     // what its edges are of
    double round;               // how far its tip goes on, rounded
    double well[4];             // an opening below: from, to along; from, to across; none when they are 0
    double step;
    bool cloth;                 // one skin over ribs and no plates
    size_t seed;
} FlyHow;
void fly_wing_draw(Craft *b, const char *bone, const FlyWing *w, const FlyHow *how);
D3 fly_wing_up(const FlyWing *w, double u);
/// A hollow sheet between a wing's upper face, which begins at the body's skin, and the body: so broad and high in front, and behind it.
void fly_fillet(Craft *b, const char *bone, const FlyBody *k, const FlyWing *w, double u, double front, double back, Stuff of);

// ---- what turns
typedef enum { FLY_WOOD, FLY_METAL, FLY_BROAD, FLY_FAN } FlyBlade;
/// Blades about a frame's z, which goes the way it pushes the air, on a bone of their own, with a spinner of this breadth and length before them.
void fly_propeller(Craft *b, const char *bone, const char *parent, Stand f, double r, size_t blades, FlyBlade kind, D2 spinner, Stuff nose);
/// One long blade of a rotor along a frame's x, turning to its y.
void fly_rotor_blade(Craft *b, const char *bone, Stand f, double from, double r, double wide, double droop, Stuff of, Stuff tip);

/// A jet's nozzle of leaves with fire in it, on a bone that turns; a frame's z goes the way the fire does.
void fly_nozzle(Craft *b, const char *bone, const char *parent, Stand f, double r, D3 about);
/// A wheel of thin blades in a throat, its hub before it.
void fly_fan(Craft *b, const char *bone, Stand f, double r, size_t blades);

// ---- legs
/// A leg from its hinge to its axle: a sprung strut, links, a wheel (or two), and what it turns about when it folds. `skid`: no strut before it.
typedef struct { D3 top, axle, about; double r; Wheel w; double off; bool twin, fork; Stuff of; } FlyLeg;
/// Bones gear_<n>, hub_<n> on it (steers) and wheel_<n> (rolls).
void fly_leg(Craft *b, const char *n, const char *parent, const FlyLeg *l);

// ---- a cockpit
/// A bubble over a body's back between two places along it and so far to each side, risen by `rise` (share along, metres). Cut at `cuts`
/// (y); each piece is on the bone named for it. The last bone hinges or slides as its clip says.
typedef struct { double u; double front, back; D2s rise; double round, frame; Reals cuts; const char *const *bones; D3 hinge, about; Stuff of; bool bars; } FlyHood;
void fly_hood(Craft *b, const char *parent, const FlyBody *k, const FlyHood *h);
/// The hole under it, inside an outline on the body: a rim so thick, walls and a floor at a height.
void fly_tub(Craft *b, const char *bone, const FlyBody *k, D2s o, double floor, Stuff edge, double thick);
/// A board of dials, or of screens when it is new, its middle at a frame that looks to who sits there; half as wide and high as said.
void fly_board(Craft *b, const char *bone, Stand f, double w, double h, bool modern);
void fly_stick(Craft *b, const char *name, const char *parent, D3 at, double high);
void fly_throttle(Craft *b, const char *name, const char *parent, D3 at);
/// Belts over a seat's back.
void fly_belts(Craft *b, const char *bone, Stand f, Stuff of);

// ---- small things
/// One that lights the ground before it, in a case of its own.
void fly_headlamp(Craft *b, const char *bone, Stand f, double r);
void fly_lamp(Craft *b, const char *bone, D3 at, D3 out, double r, Stuff of);
/// A bar like a wing's cut, so broad and thick, from a place to another; `way`: along the wind.
void fly_strut(Craft *b, const char *bone, D3 a, D3 e, double wide, double thick, D3 way, Stuff of);
void fly_wire(Craft *b, const char *bone, D3 a, D3 e, double r);
/// Turned on a lathe with its front at the frame's -z: a tank, a bomb, a missile with fins.
void fly_store(Craft *b, const char *bone, Stand f, double r, double long_, size_t fins, Stuff of, Stuff nose);
/// All of another moved, its hinges with it.
void fly_put(Craft *b, const Craft *o, Stand f);
/// A frame that turns what is put in it about a line through a place.
Stand fly_about(D3 at, D3 way, double deg);

// ---- shared by those who draw them
typedef Stuff (*FlyOf)(size_t i, size_t j);
Stuff fly_by(const void *of, size_t i, size_t j);
Stuff fly_paint(size_t i, size_t j);
#define FLY_CHOSEN(f) ((Choice){fly_by, &(const FlyOf){f}})
/// A frame that looks at who sits behind it, leaning away.
Stand fly_to_pilot(D3 at, double back);
#define FLY_BACK(o) stand_along(o, d3(0., 1., 0.), d3(1., 0., 0.))
/// Its lines along a body, from places of `y`.
Reals fly_lines(Mem *mem, const FlyBody *k, Reals ys);
void fly_pedals(Craft *b, const char *bone, D3 at);

// ---- plane.c, jet.c, copter.c, afloat.c, drone.c
void plane_biplane(Craft *b);
void plane_fighter(Craft *b);
void plane_transport(Craft *b);
void jet_whole(Craft *b);
void copter_whole(Craft *b);
void lighter_airship(Craft *b);
void lighter_balloon(Craft *b);
D3s lighter_seam(Mem *mem, size_t i);
D3 lighter_foot(double round);
D3s lighter_wire(Mem *mem, size_t i);
void drone_whole(Craft *b);

// ---- what they do by themselves, what becomes of them
RClipRecipes fly_moves(Mem *mem, const Craft *b, const char *kind, RSpan span);
/// False: that is none of these kinds.
void fly_backs(Craft *b);                                                     // what is seen of its insides then gets another side
bool fly_wreck(Craft *b, const char *kind, uint64_t seed);
Fires fly_burnt(const char *kind);
/// So many triangles, the last of its sailcloth, are the inside of a balloon seen through its mouth.
enum { LIGHTER_LINING = 48 * 18 * 2 };
/// The rings and laths under an airship's cloth, which one sees only once that is torn.
void lighter_ribs(Craft *whole_);
/// Set down: its lowest point on the floor.
void fly_down(Craft *whole_, const Craft *b, Stand f);
size_t fly_sewn(Craft *b);                                                    // a last look: no sliver lies turned over; how many did
