// Stands in for what c/solid does not have yet; weak, so that its own is taken once it is there.
#include "model/in.h"
#include "solid/hull.h"
#define SOON __attribute__((weak))
SOON float grid_cell_for(V3 lo, V3 hi, V3 pad, float cell) { (void)lo; (void)hi; (void)pad; return cell; }
SOON float grid_melt(float a, float b, float k) { (void)b; (void)k; return a; }
SOON Why grid_laid(Mem *mem, const Net *n, float cell, V3 lo, const size_t many[3], float band, unsigned threads, Grid *out) { (void)mem; (void)n; (void)cell; (void)lo; (void)many; (void)band; (void)threads; (void)out; return "soon"; }
SOON float grid_value(const Grid *g, V3 p) { (void)g; (void)p; return 0.f; }
SOON Net grid_net(Mem *mem, Grid *g, bool whole_, unsigned threads) { (void)mem; (void)g; (void)whole_; (void)threads; return (Net){0}; }
SOON bool hull_game(Mem *mem, V3s points, Hull *out) { (void)mem; (void)points; (void)out; return false; }
SOON Mesh *hull_pieces(Mem *mem, const Mesh *m, unsigned threads, size_t *n) { (void)mem; (void)m; (void)threads; *n = 0; return NULL; }
