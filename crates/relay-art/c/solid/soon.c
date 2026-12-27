#include "solid/in.h"
struct Shop { int none; };
Shop *shop_open(Mem *mem, unsigned threads) { (void)threads; size_t cap = 0; return mem_grow(mem, NULL, &cap, 1, sizeof(Shop)); }
void shop_close(Shop *s) { (void)s; }
Why shop_body(Shop *s, const Mesh *m, bool cutter, const char *what, Body *out) { (void)s; (void)m; (void)cutter; (void)what; (void)out; return "soon"; }
Why shop_mesh(Shop *s, Mem *mem, Body b, Mesh *out) { (void)s; (void)mem; (void)b; (void)out; return "soon"; }
Body shop_mix(Shop *s, Body a, Body b, BodyOp op) { (void)s; (void)b; (void)op; return a; }
Body shop_mix_all(Shop *s, const Body *of, size_t n, BodyOp op) { (void)s; (void)n; (void)op; return of[0]; }
Body shop_trim(Shop *s, Body b, D3 way, double at) { (void)s; (void)way; (void)at; return b; }
Bodies shop_apart(Shop *s, Mem *mem, Body b) { (void)s; (void)mem; (void)b; return (Bodies){0}; }
bool shop_empty(Shop *s, Body b) { (void)s; (void)b; return true; }
double shop_volume(Shop *s, Body b) { (void)s; (void)b; return 0.; }
Why solid_burst(Mem *mem, const Mesh *m, const Torn *how, unsigned threads, Mesh *out) { (void)mem; (void)m; (void)how; (void)threads; (void)out; return "soon"; }
Why solid_spill(Mem *mem, const Mesh *m, const Spill *how, unsigned threads, Mesh *out) { (void)mem; (void)m; (void)how; (void)threads; (void)out; return "soon"; }
Why sculpt_run(Mem *mem, const Sculpt *s, const Mesh *of, const Makers *by, Mesh *out) { (void)mem; (void)s; (void)of; (void)by; (void)out; return "soon"; }
