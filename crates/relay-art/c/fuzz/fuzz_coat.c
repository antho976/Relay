// Hair by a maker's own numbers (groom/own.c), .npz or .glb: refused with a reason, or lists that go together.
#include "fuzz/fuzz.h"
#include "groom/own.h"
static void each(const Floats *l, size_t n) { if (l->n && l->n != n) give_up("not one for each point"); for (size_t i = 0; i < l->n; i++) if (!(AT(*l, i) >= 0.f) || !isfinite(AT(*l, i))) give_up("a number that is none"); }
static void ways(const V3s *l, size_t n) { if (l->n && l->n != n) give_up("not one for each point"); for (size_t i = 0; i < l->n; i++) for (int c = 0; c < 3; c++) if (!isfinite(AT(*l, i).c[c])) give_up("a way that is none"); }
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    GroomOwn o;
    const char *why = NULL;
    (void)groom_own_is(p, n);
    if (!groom_own_read(&m, p, n, "coat", &o, &why)) { if (!why || !*why) give_up("refused without a reason"); mem_close(&m); return 0; }
    const size_t all = o.points ? o.lines.n / o.points : o.at.n;
    if (!all || (o.points && (o.points < 2 || o.lines.n % o.points))) give_up("no hair at all");
    ways(&o.at, o.at.n);
    ways(&o.lines, o.lines.n);
    for (size_t i = 0; i < o.tris.n; i++) for (int k = 0; k < 3; k++) if (AT(o.tris, i).v[k] >= o.at.n) give_up("a triangle with no such point");
    if (!o.points && o.length.n != all) give_up("no lengths");
    const Floats *const F[] = {&o.length, &o.density, &o.clump, &o.curl, &o.stiff, &o.under, &o.wide, &o.lock};
    for (size_t i = 0; i < sizeof F / sizeof *F; i++) each(F[i], all);
    ways(&o.lie, all);
    ways(&o.root, all);
    ways(&o.tip, all);
    mem_close(&m);
    return 0;
}
