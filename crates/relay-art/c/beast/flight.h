// A beast's flight on its own wings: hovering, flapping, gliding, off the ground and down on it (src/rig/beast/motion.rs, `fly`). The rest of that
// file is motion/wings.c, whose Gear is what is asked for here, and limb_bend; neither is read here, as they are another part's.
//
//   FlightGear g = {.rest = gear.rest, .spine = gear.spine, .., .bend = limb_bend};
//   if (!flight_fly(m, &figure, &g, &clip, &roam, fresh, &why)) ..
#pragma once
#include "rig/rig.h"
#include "stuff/said.h"

typedef enum { FLIGHT_UPPER, FLIGHT_FORE, FLIGHT_FINGER, FLIGHT_TIP } FlightPart;       // numbered as motion's WingPart
typedef struct { size_t j; float side; FlightPart part; Quat folded; } FlightWing;      // the same as motion's Wing
LIST(FlightWing, FlightWings);
typedef struct {
    Pose rest;                  // rig_stands
    Ats spine, neck; size_t head; Ats tail; FlightWings wings;
    void (*bend)(const Figure *f, Pose p, const size_t limb[3], V3 to, const V3 *pole, float by, float soft);
} FlightGear;
extern const char *const flight_FLIES[5];
/// `fresh`: the clip begins with it; else it goes on from the clip's last frame. False: `why`, and the clip is as it was.
bool flight_fly(Mem *m, const Figure *f, const FlightGear *g, Clip *c, const RRoam *r, bool fresh, const char **why);
