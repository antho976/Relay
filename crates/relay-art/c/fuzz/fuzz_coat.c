// Hair by a maker's own numbers (groom/own.c), .npz or .glb: refused with a reason, or lists that go together.
#include "fuzz/fuzz.h"
#include "groom/own.h"
#include "groom/crop.h"
#include "groom/edge.h"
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
    const Floats *const F[] = {&o.length, &o.density, &o.clump, &o.curl, &o.stiff, &o.under, &o.wide, &o.lock, &o.often};
    for (size_t i = 0; i < sizeof F / sizeof *F; i++) each(F[i], all);
    ways(&o.lie, all);
    ways(&o.root, all);
    ways(&o.tip, all);
    ways(&o.other, all);
    if (!o.points && all <= 4000) {
        bool near_ = true;
        for (size_t i = 0; i < all; i++) near_ &= len(AT(o.at, i)) < 1e4f && AT(o.length, i) < 1e3f;
        GroomEdge e = {0};
        if (near_) groom_edge(&m, &o, n % 3 ? -1.f : 0.01f * (float)(n % 7), 1, &e);
        for (size_t i = 0; i < e.like.n; i++) if (AT(e.like, i) >= all || !isfinite(AT(e.in, i)) || !isfinite(AT(e.over, i))) give_up("an end that is none");
        each(&o.length, all); each(&o.density, all); each(&o.fade, all);
        ways(&o.lie, all);
    }
    // Lines of any kind, within a hundred metres as the door has them, as strips and single hairs.
    if (o.points && all <= 300 && o.points <= 24) {
        GroomHairs h = {.n = o.points, .at = o.lines};
        bool near_ = true;
        for (size_t i = 0; i < o.lines.n; i++) near_ &= len(AT(o.lines, i)) < 100.f;
        for (size_t i = 0; i < all && near_; i++) {
            if (n % 2) PUSH(&m, h.lock, n % 5 && i % 7 ? (uint32_t)(i * 5 / all) : UINT32_MAX);      // and as locks
            if (n % 7 > 2) PUSH(&m, h.ask, i % 3 ? 1.f : 2.2f);
            PUSH(&m, h.up, v3(0.f, 0.f, 1.f));
            PUSH(&m, h.wide, o.wide.n ? AT(o.wide, i) : 1e-4f);
            PUSH(&m, h.root, v3(0.1f, 0.1f, 0.1f));
            PUSH(&m, h.tip, v3(0.2f, 0.2f, 0.2f));
        }
        h.full = n % 3 ? 1.f : 0.f;
        const size_t tris = 1 + n % 200;
        // On a skin of whatever triangles their own points make, thin ones and points among them.
        V3s at = {0};
        Tris skin = {0};
        for (size_t i = 0; i < o.lines.n && i < 60; i++) PUSH(&m, at, AT(o.lines, i));
        for (uint32_t i = 0; i + 2 < at.n; i++) PUSH(&m, skin, ((Tri){{i, i + 1, i + 2}}));
        const Mesh on = mesh_of_tris(&m, at, skin);
        const GroomWefts w = near_ ? groom_crop(&m, &h, &(GroomWeftWith){.tris = tris, .seed = 1, .threads = 1, .skin = n % 4 ? &on : NULL}) : (GroomWefts){0};
        if (w.tris.n > tris) give_up("more triangles than were given");
        ways(&w.at, w.at.n);
        ways(&w.n, w.n.n);
    }
    mem_close(&m);
    return 0;
}
