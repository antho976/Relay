#include "stuff/work.h"
#include "stuff/made.h"

static RField of(RSewnKind kind, RSewnIs is) { return (RField){.is = FIELD_SEWN, .sewn = {.kind = kind, .is_ = is}}; }
#define CLOTH(k) of(k, (RSewnIs){.is = SEWN_IS_CLOTH})
#define OFF(k) of(k, (RSewnIs){.is = SEWN_IS_OFF})
static RField thread(RSewnKind k, double by, double length, double gap, double wide_) {
    return of(k, (RSewnIs){.is = SEWN_IS_THREAD, .thread = {.by = by, .long_ = length, .gap = gap, .wide = wide_}});
}
RField sewn_loose(Mem *m) { return TURNED(CLOTH(SEWN_KIND_HEM)); }
RField sewn_handled(Mem *m) {
    RField near = MOST(STEPS(OFF(SEWN_KIND_HEM), 0.058, 0.015), STEPS(OFF(SEWN_KIND_EDGE), 0.04, 0.01));
    return MOST(sewn_loose(m), PLUS(BY(near, 0.8), NUM(0.2)));
}
/// One row of thread, in the line it is drawn into.
static void row(Mem *m, const SewnWork *w, RSewnKind k, double by, RLayers *out) {
    COAT(.height = MAYBE(BY(thread(k, by, 9., 0., 0.0036), -w->thick * 0.45)));
    COAT(.color = ONE(d3(0.45, 0.44, 0.43)), .mask = MAYBE(BY(thread(k, by, w->length, w->gap, w->wide * 2.2), 0.6)), .multiply = true);
    COAT(.color = ONE(w->thread), .rough = MAYBE(NUM(0.6)), .height = MAYBE(NUM(w->wide * 0.55)), .mask = MAYBE(STEPS(thread(k, by, w->length, w->gap, w->wide), 0., 0.45)));
}
void sewn_coats(Mem *m, const SewnWork *w, D3 dark, RLayers *out) {
    // Its turnings lie under a seam on both sides, twice as thick where they are stitched down; a hem is the cloth twice.
    COAT(.height = MAYBE(BY(STEPS(OFF(SEWN_KIND_SEAM), 0.0085, 0.006), w->thick * 0.35)));
    COAT(.height = MAYBE(BY(STEPS(of(SEWN_KIND_HEM, (RSewnIs){.is = SEWN_IS_IN}), -0.0008, 0.0006), w->thick * 0.8)));
    COAT(.height = MAYBE(BY(STEPS(OFF(SEWN_KIND_SEAM), 0.0022, 0.0002), -w->thick * 1.1)));
    static const RSewnKind KINDS[3] = {SEWN_KIND_SEAM, SEWN_KIND_HEM, SEWN_KIND_EDGE};
    for (int i = 0; i < 3; i++) {
        RField pucker = of(KINDS[i], (RSewnIs){.is = SEWN_IS_PUCKER, .pucker = {.size = w->size, .by = w->size * 1.5}});
        COAT(.height = MAYBE(BY(PLUS(pucker, NUM(-0.5)), w->pucker * 2. * (KINDS[i] == SEWN_KIND_EDGE ? 0.5 : 1.))));
    }
    for (size_t i = 0; i < w->rows; i++) row(m, w, SEWN_KIND_SEAM, w->seams[i], out);
    row(m, w, SEWN_KIND_HEM, 0., out);
    row(m, w, SEWN_KIND_EDGE, 0., out);
    if (w->second != 0.) {
        row(m, w, SEWN_KIND_HEM, -w->second, out);
        row(m, w, SEWN_KIND_EDGE, w->second, out);
    }
    // Dark in the groove, and rubbed on the ridge beside it and along an edge.
    COAT(.color = ONE(dark), .mask = MAYBE(BY(STEPS(OFF(SEWN_KIND_SEAM), 0.0013, 0.0002), 0.75)), .multiply = true);
    if (!(w->much > 0.)) return;
    RField ends = MOST(STEPS(OFF(SEWN_KIND_HEM), 0.0035, 0.0004), STEPS(OFF(SEWN_KIND_EDGE), 0.003, 0.0004));
    RField ridge = BY(TIMES(STEPS(OFF(SEWN_KIND_SEAM), 0.0052, 0.003), STEPS(OFF(SEWN_KIND_SEAM), 0.0012, 0.0024)), 0.8);
    RPattern worn = made_pattern(PATTERN_KIND_FBM, 0.012);
    worn.octaves = 0;
    worn.rough = 0.7;
    COAT(.color = ONE(w->pale), .mask = MAYBE(BY(TIMES(MOST(ends, ridge), STEPS(made_noise(worn), 0.35, 0.68)), w->much)));
}
