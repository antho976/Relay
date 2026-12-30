#include "stuff/orb.h"
#include "stuff/made.h"

static float f_(double x) { return (float)x; }
static V3 v_(D3 a) { return v3(f_(a.c[0]), f_(a.c[1]), f_(a.c[2])); }
GlobeEye stuff_globe(const RGlobes *o) {
    GlobeEye e = {.r = f_(o->r), .apex = f_(o->apex), .curve = f_(o->curve), .wide = f_(o->wide), .high = f_(o->high), .deep = f_(o->deep), .pupil = (GlobePupil)o->pupil, .open = f_(o->open), .narrow = f_(o->narrow),
        .color = v_(o->color), .inner = v_(o->inner), .white = v_(o->white), .far = v_(o->far_), .ring = f_(o->ring), .crypts = f_(o->crypts), .collar = f_(o->collar), .threads = f_(o->threads), .veins = f_(o->veins), .soft = f_(o->soft), .back = v_(o->back), .seed = o->seed};
    // eye() refuses what is none, but a recipe may come from outside: what its paint divides by, and counts with, is there.
    const float share[] = {e.apex, e.curve, e.deep, e.ring, e.crypts, e.collar, e.veins}, some[] = {e.r, e.wide, e.high, e.open, e.narrow, e.soft};
    bool whole = e.threads >= 2.f && e.threads < 1e4f && (uint32_t)e.pupil <= GLOBE_LEVEL;
    for (size_t i = 0; i < sizeof share / sizeof *share; i++) whole &= share[i] >= 0.f && share[i] < 100.f;
    for (size_t i = 0; i < sizeof some / sizeof *some; i++) whole &= some[i] > 1e-5f && some[i] < 100.f;
    if (!whole && !globe_kind("human", &e)) give_up("a man has no eye");
    return e;
}
RGlobes stuff_globes(Mem *m, const GlobeEye *e, const GlobeStand *at, size_t n) {
    RGlobes o = {.r = (double)e->r, .apex = (double)e->apex, .curve = (double)e->curve, .wide = (double)e->wide, .high = (double)e->high, .deep = (double)e->deep, .pupil = e->pupil, .open = (double)e->open, .narrow = (double)e->narrow,
        .color = wide(e->color), .inner = wide(e->inner), .white = wide(e->white), .far_ = wide(e->far), .ring = (double)e->ring, .crypts = (double)e->crypts, .collar = (double)e->collar, .threads = (double)e->threads, .veins = (double)e->veins, .soft = (double)e->soft, .back = wide(e->back), .seed = e->seed};
    for (size_t i = 0; i < n; i++) PUSH(m, o.stands, ((RGlobeStand){wide(at[i].at), wide(at[i].axes[0]), wide(at[i].axes[1]), wide(at[i].axes[2])}));
    return o;
}
RLayers stuff_globe_paint(Mem *m, const RGlobes *of) {
    RLayers all = {0}, *out = &all;
    const RPaint ink = {.is = PAINT_GLOBE, .globe = *of};
#define SEEN(what) MAYBE(((RField){.is = FIELD_GLOBE, .globe = {*of, GLOBE_IS_##what}}))
    COAT(.color = made_copy(m, &ink, 1, sizeof ink), .rough = SEEN(ROUGH), .metal = SEEN(PUPIL), .height = SEEN(RISE), .grain = made_grain("none", 1.));
#undef SEEN
    return all;
}
GlobeEye stuff_flesh_eye(RD3Opt color) {
    GlobeEye o;
    if (!globe_kind("human", &o)) give_up("a man has no eye");
    globe_dye(&o, narrow(color.is ? color.v : made_hex("#b98a1f")));
    o.far = v3(.45f, .10f, .06f); o.veins = 1.f;
    return o;
}
static Text kept_name(Mem *m, GlobeName n) { const size_t l = strlen(n.c); size_t cap = 0; char *o = mem_grow(m, NULL, &cap, l + 1, 1); memcpy(o, n.c, l + 1); return (Text){o, l}; }
static const char *grown_kind(const RGraftEye *e, char out[24]) { const size_t n = e->kind.n && e->kind.n < 24 ? e->kind.n : 0; copy(out, n ? e->kind.p : "human", n ? n : 6); if (n) out[n] = 0; return out; }
GlobeEye stuff_grown_eye(const RGraftEye *e) {
    char kind[24];
    GlobeEye o;
    if (!e->kind.n) return stuff_flesh_eye(e->color);
    if (!globe_kind(grown_kind(e, kind), &o)) give_up("an eye of a kind that is none");
    if (e->color.is) globe_dye(&o, narrow(e->color.v));
    return o;
}
Text stuff_grown_clear(Mem *m, const RGraftEye *e) { char kind[24]; const GlobeEye o = stuff_grown_eye(e); return kept_name(m, globe_clear_name(&o, grown_kind(e, kind))); }
RStuff stuff_cornea(Text name, D3 back, double deep, RSpan span) {
    return (RStuff){.name = name, .color = {true, d3(1., 1., 1.)}, .rough = {true, 0.}, .metal = {true, 0.}, .glass = 1., .ior = {true, 1.336}, .depth = {true, deep}, .back = {back.c[0] + back.c[1] + back.c[2] > 0., back}, .span = span};
}
