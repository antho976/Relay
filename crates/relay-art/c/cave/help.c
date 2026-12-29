// Answers to what c/call asks of a cave before it is made.
#include "cave/help.h"

static D3 large(V3 p) { return d3((double)p.c[0], (double)p.c[1], (double)p.c[2]); }
void cavern_help(Star *s, const RCave *c, CallCavern *out) {
    Mem *m = ((CallStore *)star_of(s))->m;
    const CavernPlan p = cavern_plan(m, c);
    *out = (CallCavern){0};
    for (size_t i = 0; i < p.seats.n; i++) { V3s lamps = {0}, ways = {0}; const uint32_t has_ = 1u | (uint32_t)cavern_dripping(m, &p, c, i) << CAVERN_DRIP | cavern_timbered(m, &p, c, i, &lamps, &ways); PUSH(m, out->parts, has_); for (size_t k = 0; k < lamps.n; k++) { PUSH(m, out->lamps, large(lamps.p[k])); PUSH(m, out->ways, large(ways.p[k])); } PUSH(m, out->seats, large(p.seats.p[i].at)); }
    if (c->water.is || c->pools > 0.) out->water = cavern_water(m, &p, c, 1).at.n > 0;
    const CavernTold t = cavern_told(m, &p);
    out->high = (double)t.high; out->wide = (double)t.wide; out->steep = (double)t.steep; out->length = (double)t.length; out->drop = (double)t.drop;
    out->low = large(t.low); out->narrow = large(t.narrow); out->steepest = large(t.steepest);
    for (size_t i = 0; i < t.ends.n; i++) PUSH(m, out->ends, large(t.ends.p[i]));
}
