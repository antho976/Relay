// What vehicles have in common, and each kind of them drawn on an empty rig. The C of src/vehicle/gear.rs and of what the others
// have for each other.
#pragma once
#include "vehicle/hull.h"
#include "vehicle/rig.h"

typedef struct { D3 (*f)(const void *of, double t); const void *of; } Track;                    // a place along a line, 0 to 1
typedef struct { D2 (*f)(const void *of, double t); const void *of; } Trace;                    // the same on something flat
typedef struct { Stuff (*f)(const void *of, size_t i, size_t j); const void *of; } Choice;      // what each of many is of
typedef struct { double a, b; bool c; } Placed;
LIST(Placed, Placeds);

// ---- gear.c
typedef enum { TREAD_ROAD, TREAD_ROUGH, TREAD_TRUCK, TREAD_BIKE } Tread;
typedef enum { RIM_ALLOY, RIM_STEEL, RIM_TRUCK, RIM_SPOKES, RIM_CAST } Rim;
typedef struct { double r, wide; double rim; Tread tread; Rim kind; double disc; } Wheel;
/// A road wheel on `wheel_<name>`, which turns, on `hub_<name>`, which steers and springs. Its left: out is +x.
void gear_wheel(Rig *b, const char *name, D3 at, Wheel w, bool twin);
/// A coil spring round a damper, from its foot to its head.
void gear_strut(Shell *s, Shell *coil, D3 a, D3 b, double r, double wire, double turns);
/// Something stuffed: a block of a frame, `size` whole, rounder the more `k` (2 an egg, 6 a box).
void gear_cushion(Shell *s, Frame f, D3 size, double k, size_t n);
/// A seat that looks to -y, its cushion's middle at a frame's origin.
void gear_seat(Rig *b, const char *bone, Frame f, double w, bool bucket);
/// The face of a clock, seen from where its frame's z points, x to its right: marks round it, a needle, a small counter that is lit.
void gear_dial(Rig *b, const char *bone, Frame f, double r, double says);
/// A screen, half as wide and high as said: a dark pane, and on it lit lines, a ring, bars, a row of keys.
void gear_screen(Rig *b, const char *bone, Frame f, double w, double h);
/// A steering wheel on a bone of its own that it turns about: its face looks along a frame's z.
void gear_steering(Rig *b, const char *bone, Frame f, double r);
/// Round lamps behind a cover: a bright bowl with its lens, looking along a frame's z.
void gear_bowl(Rig *b, const char *bone, Frame f, double r, Stuff lit);
/// A pipe's mouth: hollow, dark inside.
void gear_mouth(Rig *b, const char *bone, Frame f, double r, double long_);
/// A door mirror to the left: its housing on a stalk from `at` out.
void gear_mirror(Rig *b, const char *bone, D3 at, double s, Stuff m);

// ---- car.c
/// What is inside a cabin.
typedef struct { double front, wide; double floor, dash; Placeds seats; bool bench; double back, drive; } Room;
/// Glass in an opening, with the black seal round it.
void car_glaze(Rig *b, const char *bone, Skin s, D2s hole, double seal, double step);
/// An outline on a surface drawn in by so many metres.
D2s car_drawn_in(Mem *mem, Skin s, D2s o, double by);
/// Bars across an opening, from side to side: lines of a surface, `inn` metres in.
void car_bars(Rig *b, const char *bone, Skin s, D2 x, Reals y, double inn, double h, Stuff m);
void car_hatchback(Rig *b);
/// A number plate with nothing on it, in its frame.
void car_plate(Rig *b, const char *bone, D3 at, D3 out, double k);
void car_cabin(Rig *b, const Room *r);
/// What one sees under it: a floor with its beams, an engine's sump, a pipe to the back.
void car_under(Rig *b, double z, D2 y, double w);
/// What is under the bonnet: an engine with its belts and pipes, a radiator, a battery, bottles. `y` from the radiator to the wall.
void car_motor(Rig *b, D2 y, D2 z, double w);
/// Four wheels with what they hang on: a hub that steers in front, an arm, a spring.
void car_axles(Rig *b, Wheel w, double x, D2 y);
/// Neighbours that are one place made one.
D2s car_dedup(Mem *mem, D2s o);
void car_pickup(Rig *b);

// ---- truck.c
void truck_lorry(Rig *b);
D2s truck_mirror_line(Mem *mem, D2s l);
/// Wipers lying at the foot of a screen: where each turns, along the screen, and how long it is.
void truck_wipers(Rig *b, const char *bone, Skin s, D2s at, double foot, double blade);

// ---- armour.c
void armour_carrier(Rig *b);
D3s armour_walked3(Mem *mem, D3s l, double step);
/// A fuel can standing on a frame, its broad side along x, with straps round it.
void armour_jerry(Rig *b, const char *bone, Frame f);
/// An open basket of rods.
void armour_basket(Rig *b, const char *bone, D3 at, D3 s);

// ---- boat.c
void boat_rowing(Rig *b);

// ---- hover.c
void hover_hovercraft(Rig *b);

// ---- bike.c
void bike_motorbike(Rig *b);

// ---- ship.c
Hull ship_hull(Mem *mem);
void ship_sailing(Rig *b);
/// Its inside where planks are gone: dark boards behind ribs.
void ship_liner(Rig *b);

// ---- space.c
void space_spaceship(Rig *b);

