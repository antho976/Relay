#include "stuff/orb.h"
#include "stuff/made.h"

static float f_(double x) { return (float)x; }
static V3 v_(D3 a) { return v3(f_(a.c[0]), f_(a.c[1]), f_(a.c[2])); }
GlobeEye stuff_globe(const RGlobes *o) {
    return (GlobeEye){.r = f_(o->r), .apex = f_(o->apex), .curve = f_(o->curve), .wide = f_(o->wide), .high = f_(o->high), .deep = f_(o->deep), .pupil = (GlobePupil)o->pupil, .open = f_(o->open), .narrow = f_(o->narrow),
        .color = v_(o->color), .inner = v_(o->inner), .white = v_(o->white), .far = v_(o->far_), .ring = f_(o->ring), .crypts = f_(o->crypts), .collar = f_(o->collar), .threads = f_(o->threads), .veins = f_(o->veins), .soft = f_(o->soft), .back = v_(o->back), .seed = o->seed};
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
RStuff stuff_cornea(Text name, D3 back, RSpan span) {
    return (RStuff){.name = name, .color = {true, d3(1., 1., 1.)}, .rough = {true, 0.}, .metal = {true, 0.}, .glass = 1., .ior = {true, 1.336}, .back = {back.c[0] + back.c[1] + back.c[2] > 0., back}, .span = span};
}
