// What goes on tracks, rails, spokes and pedals: what those vehicles share, and each of them drawn on an empty rig. As in car.c a
// vehicle looks to -y, its left is +x; what turns forward turns by more than 0 about x.
#pragma once
#include "vehicle/clips.h"
#include "vehicle/parts.h"

// ---- bow.c: a line of straights and true arcs, and walls that stand on one
/// One piece of it: straight from `a` to `b` where `r` is 0, else round `mid` from the angle `from` by `turn` (radians). It begins
/// `at` metres along the whole. `sag`: how far a straight hangs through in its middle.
typedef struct { D2 a, b, mid; double r, from, turn, at, long_, sag; } Arc;
LIST(Arc, Arcs);
typedef struct { Arcs of; double all; bool round; } Bow;
/// Through corners (x, y, how round), each rounded by an arc that touches both its sides; `round`: closed.
Bow bow_new(Mem *mem, D3s corners, bool round);
/// A belt round discs (x, y, how far from the middle it runs), counter-clockwise, outside all of them.
Bow bow_belt(Mem *mem, D3s discs);
D2 bow_at(const Bow *k, double s);
D2 bow_way(const Bow *k, double s);          // along it, one long
static inline D2 bow_out(const Bow *k, double s) { D2 w = bow_way(k, s); return d2(w.c[1], -w.c[0]); }   // to its right: out of what it goes round
double bow_where(const Bow *k, int axis, double v);   // the first place on it where x (0) or y (1) is `v`, else the nearest

/// Walls standing on a plan: the left half of the plan from the middle of the front to the middle of the back, the wall from its foot to
/// its head as (how far in, how high), and how much further back its front stands at a height: all of that at the very front, less and less until `deep` behind it, none there.
typedef struct { Bow plan, wall; double (*front)(double z); double deep; } Walls;
/// On it (metres round it from the middle of the front, less than 0 to the right, and past the middle of the back likewise; metres up it).
Surf bow_walls(const Walls *k);
D3 bow_wall_at(const Walls *k, D2 q);
double bow_side(const Walls *k, double y);   // how far round the left side is at `y`
double bow_face(const Walls *k, double x);   // how far round the front is at `x`
double bow_up(const Walls *k, double z);     // how far up a height is
static inline double bow_far(const Walls *k) { return k->plan.all; }                       // round to the middle of the back
/// The piece of the walls between two places round it and two heights, its corners rounded by `r`.
D2s bow_pane(Mem *mem, const Walls *k, D2 u, D2 z, double r);
/// The roof that closes them: bent upward by `crown` in its middle, its edge where the walls end.
void bow_roof(Craft *b, const char *bone, Stuff m, const Walls *k, double crown, double step, Outlines holes);
/// Where that roof is over a place.
D3 bow_roof_at(const Walls *k, double crown, D2 at);
/// A cab glazed all round on its own rig, its middle at x = 0: painted corners, a screen, side doors where they are wanted (each on a
/// bone `door_l`, `door_r` hung at its front edge, or at its back edge), a pane behind.
typedef struct { double half, y0, y1, foot, head, belt, sill, round; bool doors[2], behind; const char *bone; Stuff of; } Cab;
Walls bow_cab(Craft *b, const Cab *c);
/// A ram: its barrel on a bone at `from`, its rod on one at `to`, each turning about x at its own eye.
void bow_ram(Craft *b, const char *barrel, const char *on, D3 from, const char *rod, const char *off, D3 to, double r);
/// Little things that every one of them has.
void bow_box(Craft *b, const char *bone, Stuff m, D3 lo, D3 hi, double cut);
void bow_rod(Craft *b, const char *bone, Stuff m, D3 from, D3 to, double r);
void bow_pipe(Craft *b, const char *bone, Stuff m, D3s through, double r, bool curved);
/// A lamp with a cup behind it, for where one sees it from inside.
void bow_lamp(Craft *b, const char *bone, Stand f, double r, Stuff lit);
void bow_both(Craft *b, const Craft *half);  // craft_pair under a name that says it: what is on the left goes on both sides

// ---- track.c: endless tracks
typedef enum { LINK_TANK, LINK_PLATE } Link;                          // cast with rubber pads and horns; a plate with ribs across
typedef struct { Bow way; double pitch, wide, x; size_t n; Link kind; const char *parent; } Tracks;
/// A belt of links round discs (y, z, how far out its pins run) on the left. The disc `loose` is moved along y until a whole number of
/// links goes round.
Tracks track_new(Mem *mem, D3s *discs, size_t loose, double pitch, double wide, double x, Link kind, const char *parent);
/// Its links, each on a bone `track_01_l` ..: the bone is at its first pin, the next one's at its other.
void track_lay(Craft *half, const Tracks *t);
/// A wheel with teeth that the track goes round: two rings of `teeth`, their tips between the links.
void track_sprocket(Craft *b, const char *bone, D3 at, double r, size_t teeth, double apart, double pitch);
/// A wheel it runs on: a pair of discs with a rim, of rubber or bare, bolted to a hub.
void track_wheel(Craft *b, const char *bone, D3 at, double r, double wide, double gap, bool rubber, Stuff of);
/// What the clip needs of them: a whole number of links passes in so many seconds, forward for more than 0.
void track_run(Clips *k, const char *side, double seconds, int links);

// ---- rail.c: what runs on rails, z = 0 at their top
#define RAIL_GAUGE 1.435
/// `spokes` 0: a disc. `size`: 1 as on a main line, less for a mine's.
typedef struct { double r, gauge; int spokes; double size; } RailWheel;
/// Two wheels and their axle on a bone of their own that turns about x.
void rail_pair(Craft *b, const char *bone, const char *parent, D3 at, RailWheel w, Stuff of);
typedef enum { BOGIE_OLD, BOGIE_FREIGHT, BOGIE_NEW } BogieKind;
/// A frame with two pairs on a pivot: `bogie_<name>`, its pairs `wheel_<name>_1` and `_2`.
void rail_bogie(Craft *b, const char *name, const char *parent, double y, double apart, double pivot, RailWheel w, BogieKind kind);
/// One wheel about a frame's z, which goes out of the vehicle, with a crank's boss `crank` metres out at the angle `at` (0: none).
void rail_wheel(Craft *b, const char *bone, Stand f, RailWheel w, Stuff of, double crank, double at);
/// Buffers, a hook and a screw coupling at an end; `to` -1 for the front.
void rail_buffers(Craft *b, const char *bone, double y, double z, double to);

/// The box an axle runs in, on the left, its lid outward.
void rail_box(Craft *half, const char *bone, D3 at);
/// The folds round a way from one wagon to the next.
void rail_bellows(Craft *b, const char *bone, double y, double to, double w, double z0, double z1, int folds);
/// Loose stuff heaped in a box, from corner to corner, `high` in its middle: coal, ore.
void rail_heap(Craft *b, const char *bone, Stuff m, D3 lo, D3 hi, double high, double lump, uint32_t seed);

// ---- wain.c: wheels with wooden spokes, and what a horse draws
typedef struct { double r, wide, nave, deep; int spokes; Stuff of, tyre; } WainWheel;
void wain_wheel(Craft *b, const char *bone, D3 at, WainWheel w);
void wain_carriage(Craft *b);
void wain_cart(Craft *b);

// ---- of carrier.c
/// A lid on its hinge at a frame's +y, with its handle; a plate of armour `t` thick, bolted every `bolts` metres (0: not).
void carrier_hatch(Craft *b, const char *bone, Stand f, double r, bool round_);
void carrier_plate(Craft *b, const char *bone, Stand f, D2s o, double t, double bolts);

// ---- rails.c: what they run on
/// Whether a kind is one of rails: "rails" on wood, "rails_new" on concrete, "rails_mine".
bool rails_kind(Text kind, int *which);
void rails_whole(Craft *b, int which, const D3 *line, size_t n, bool wrecked, uint64_t seed);

// ---- each by itself
void tank_whole(Craft *b);
void digger_whole(Craft *b);
D2 digger_heel(void);                        // where the bucket's link holds it, by (y, z)
#define STEAM_CRANK 0.33                     // how far out the pins are that drive the engine's wheels
void steam_engine(Craft *b);
void train_front(Craft *b);
void train_middle(Craft *b);
void wagon_coach(Craft *b);
void wagon_goods(Craft *b);
void wagon_mine(Craft *b);
void cycle_bicycle(Craft *b);
void tractor_whole(Craft *b);
void bus_whole(Craft *b);
/// Letters of lit dots, five wide and seven high, in the middle of a dark sign on a surface.
void bus_sign(Craft *b, const char *bone, Surf s, D2 mid, const uint8_t (*letters)[7], size_t n, double dot);

// ---- roll_moves.c, roll_wreck.c: their clips, and what becomes of them
void moves_rolling(Clips *k, const char *kind);
/// The bones of the digger's arm, each before what hangs on it, and how far each is turned (degrees) when boom, stick and bucket are.
extern const char *const DIGGER_ARM[13];
void digger_posed(const Craft *b, double boom, double stick, double bucket, double out[13]);
bool wreck_rolling(Craft *b, const char *kind, uint64_t seed);
Fires wreck_scorched(const char *kind);
