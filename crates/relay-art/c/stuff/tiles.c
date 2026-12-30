// src/tex/grain/tiles.rs in C: what each fine tile looks like, the last millimetre of a stuff at its true size.
#include "stuff/grain.h"
#include "stuff/plot.h"

#define EACH(name, x) float *name = plot_plane(p->mem); for (size_t i = 0; i < PLOT_ALL; i++) name[i] = (x)
/// Several planes as one, pixel by pixel: the height and the tone `by` times.
#define PUT(by, high, dark, dull) for (size_t i = 0; i < PLOT_ALL; i++) { p->h[i] = (by) * (high); p->tone[i] = (by) * (dark); p->rough[i] = (dull); }

/// The whole tile `by` times as strong as it was drawn.
static void stronger(Plot *p, float by) { for (size_t i = 0; i < PLOT_ALL; i++) { p->h[i] *= by; p->tone[i] *= by; } }
static Strokes lines(size_t n, float from, float to, float thin, float thick, float lean, uint32_t salt) { return (Strokes){n, from * MM, to * MM, thin * MM, thick * MM, lean, 0.03f, salt}; }
static Strokes bent(float by, Strokes s) { s.bend = by; return s; }
/// Dust and nicks in any way: what nearly every hard surface has, `n` of them.
static const float *hairs(const Plot *p, size_t n, float length, uint32_t salt) { return plot_strokes(p, lines(n, length * 0.15f, length, 0.02f, 0.09f, 9.f, salt), NULL); }
/// Which warp lies over which weft.
static bool plain(int32_t i, int32_t j) { return (i + j) % 2 == 0; }
static bool twilled(int32_t i, int32_t j) { return (i + j) % 4 < 2; }
static bool three(int32_t i, int32_t j) { return (i + j) % 3 != 0; }
static bool eight(int32_t i, int32_t j) { return (j + 3 * i) % 8 != 0; }

// ------------------------------------------------------------------ wood

static void oak(Plot *p) {
    // Wide pores lie in the wood of each spring, long dark grooves; between them close fibres and pale rays.
    const float *bands = plot_cloud(p, 90.f * MM, 5.f * MM, 2, 0.5f, 0.3f, 1);
    EACH(likely, 0.10f + 0.90f * plot_ease(-0.1f, 0.9f, bands[i]));
    const float *pores = plot_strokes(p, lines(1500, 3.f, 16.f, 0.14f, 0.36f, 0.012f, 2), likely);
    const float *small = plot_strokes(p, lines(2600, 1.f, 6.f, 0.08f, 0.16f, 0.015f, 3), NULL);
    const float *rays = plot_strokes(p, lines(420, 1.5f, 6.f, 0.12f, 0.30f, 0.03f, 4), NULL);
    const float *fibre = plot_cloud(p, 14.f * MM, 0.34f * MM, 3, 0.75f, 0.f, 5);
    const float *wool = plot_cloud(p, 3.f * MM, 0.8f * MM, 3, 0.6f, 0.2f, 6);
    PUT(1.f, -0.10f * MM * pores[i] - 0.03f * MM * small[i] + 0.0055f * MM * fibre[i] + 0.004f * MM * wool[i],
        -0.62f * pores[i] - 0.27f * small[i] + 0.16f * rays[i] + 0.060f * fibre[i] + 0.025f * wool[i] + 0.05f * fwithin(bands[i], -1.f, 1.f),
        0.16f * pores[i] + 0.05f * small[i] - 0.07f * rays[i] + 0.030f * fibre[i]);
    stronger(p, 1.7f);
}

static void fine_wood(Plot *p) {
    // Walnut, mahogany: short pores spread evenly, ribbons that shine one way and the other.
    const float *pores = plot_strokes(p, lines(2600, 1.5f, 7.f, 0.09f, 0.20f, 0.03f, 2), NULL);
    const float *fibre = plot_cloud(p, 10.f * MM, 0.22f * MM, 3, 0.75f, 0.f, 5);
    const float *ribbon = plot_cloud(p, 26.f * MM, 2.4f * MM, 3, 0.6f, 0.4f, 6);
    PUT(1.f, -0.07f * MM * pores[i] + 0.0035f * MM * fibre[i],
        -0.54f * pores[i] + 0.065f * fibre[i] + 0.05f * ribbon[i], 0.14f * pores[i] + 0.03f * fibre[i] - 0.03f * ribbon[i]);
    stronger(p, 1.7f);
}

static void pine(Plot *p) {
    // No pores: straight close fibres, the hard ones a little proud, a resin line here and there. Nothing in it is
    // both long and broad: where two pieces of a plank meet, such streaks would stop short.
    const float *fibre = plot_cloud(p, 11.f * MM, 0.24f * MM, 3, 0.74f, 0.f, 5);
    const float *hard = plot_cloud(p, 18.f * MM, 0.62f * MM, 2, 0.6f, 0.2f, 7);
    const float *resin = plot_strokes(p, lines(420, 0.8f, 4.5f, 0.06f, 0.13f, 0.01f, 8), NULL);
    const float *torn = plot_strokes(p, lines(460, 0.8f, 5.f, 0.05f, 0.15f, 0.03f, 9), NULL);
    PUT(1.f, 0.0045f * MM * fibre[i] + 0.006f * MM * fmost(hard[i], 0.f) - 0.03f * MM * torn[i],
        0.055f * fibre[i] - 0.030f * hard[i] - 0.24f * resin[i] - 0.13f * torn[i], 0.035f * fibre[i] - 0.03f * hard[i] + 0.10f * torn[i]);
    stronger(p, 1.7f);
}

static void weathered_wood(Plot *p) {
    // The soft wood washed out between hard ridges, checked along the grain.
    const float *ridge = plot_cloud(p, 60.f * MM, 1.1f * MM, 4, 0.72f, 0.25f, 1);
    const float *fibre = plot_cloud(p, 12.f * MM, 0.3f * MM, 3, 0.8f, 0.f, 2);
    const float *checks = plot_strokes(p, lines(520, 4.f, 30.f, 0.12f, 0.55f, 0.02f, 3), NULL);
    PUT(1.f, 0.055f * MM * ridge[i] + 0.010f * MM * fibre[i] - 0.30f * MM * checks[i],
        0.085f * ridge[i] + 0.055f * fibre[i] - 0.55f * checks[i], 0.04f * fibre[i] + 0.12f * checks[i]);
    stronger(p, 1.6f);
}

static void endgrain(Plot *p) {
    // Wood sawn across: open tubes in arcs, rays across them, the marks of the saw.
    const float *rings = plot_cloud(p, 60.f * MM, 2.6f * MM, 2, 0.5f, 0.3f, 1);
    EACH(likely, 0.40f + 0.60f * plot_ease(-0.4f, 0.9f, rings[i]));
    const float *holes = plot_strokes(p, lines(9000, 0.16f, 0.34f, 0.14f, 0.30f, 0.5f, 2), likely);
    Plot q = plot_new(p->mem, p->across, p->along, p->seed ^ 91u);
    const float *ray = plot_strokes(&q, lines(900, 2.f, 9.f, 0.05f, 0.13f, 0.03f, 3), NULL);
    EACH(up, ray[i % PLOT * PLOT + i / PLOT]);
    const float *cut = plot_cloud(&q, 40.f * MM, 0.5f * MM, 3, 0.7f, 0.1f, 4);
    EACH(saw, cut[i % PLOT * PLOT + i / PLOT]);
    const float *rough = plot_cloud(p, 0.35f * MM, 0.35f * MM, 3, 0.7f, 0.f, 6);
    PUT(1.f, -0.10f * MM * holes[i] + 0.012f * MM * saw[i] + 0.012f * MM * rough[i],
        -0.40f * holes[i] + 0.12f * up[i] - 0.03f * rings[i] + 0.04f * saw[i] + 0.05f * rough[i], 0.10f * holes[i] - 0.06f * up[i] + 0.03f * rough[i]);
}

static void bark(Plot *p) {
    const float *flake = plot_cloud(p, 5.f * MM, 2.2f * MM, 5, 0.72f, 0.6f, 1);
    const float *cracks = plot_strokes(p, lines(700, 2.f, 14.f, 0.12f, 0.6f, 0.25f, 2), NULL);
    const float *dust = plot_cloud(p, 0.6f * MM, 0.4f * MM, 3, 0.8f, 0.f, 3);
    PUT(1.f, 0.14f * MM * flake[i] - 0.30f * MM * cracks[i] + 0.018f * MM * dust[i],
        0.09f * flake[i] - 0.40f * cracks[i] + 0.07f * dust[i], 0.05f * cracks[i] + 0.02f * dust[i]);
}

// ------------------------------------------------------------------ metal

static void brushed(Plot *p) {
    // Ground and drawn: lines all one way, no two as deep.
    const float *lie = plot_cloud(p, 70.f * MM, 0.16f * MM, 4, 0.8f, 0.f, 1);
    const float *cuts = plot_strokes(p, lines(1500, 6.f, 45.f, 0.03f, 0.12f, 0.012f, 2), NULL);
    const float *hair = hairs(p, 160, 11.f, 3);
    // The shine changes from line to line and never along one: short patches of it look like fur, the more so
    // in Unreal, which stops following reflections at a roughness of 0.4.
    const float *bands = plot_cloud(p, 100.f * MM, 0.7f * MM, 4, 0.72f, 0.f, 4);
    PUT(1.f, 0.0016f * MM * lie[i] - 0.0075f * MM * cuts[i] - 0.007f * MM * hair[i],
        0.018f * lie[i] - 0.05f * cuts[i] + 0.05f * hair[i], 0.022f * lie[i] + 0.08f * cuts[i] + 0.06f * hair[i] + 0.026f * bands[i]);
}

static void polished(Plot *p) {
    // Rubbed smooth by hands and cloth: hairlines every way, a faint haze, a nick or two.
    const float *hair = hairs(p, 1100, 9.f, 1);
    const float *fine = hairs(p, 3200, 4.f, 2);
    const float *haze = plot_cloud(p, 4.f * MM, 4.f * MM, 5, 0.66f, 0.15f, 3);
    const float *nicks = plot_pits(p, 90, 0.12f * MM, 0.45f * MM, 4);
    const float *soft = plot_cloud(p, 2.2f * MM, 2.2f * MM, 3, 0.55f, 0.3f, 5);
    PUT(1.f, -0.0055f * MM * hair[i] - 0.002f * MM * fine[i] - 0.030f * MM * nicks[i] + 0.0014f * MM * soft[i],
        0.022f * hair[i] - 0.22f * nicks[i] + 0.008f * haze[i], 0.05f * hair[i] + 0.025f * fine[i] + 0.12f * nicks[i] + 0.009f * haze[i]);
}

static void forged(Plot *p) {
    // Fire scale on beaten iron: a close grain, plates of scale with edges, pits where some fell out.
    const float *skin = plot_cloud(p, 1.5f * MM, 1.5f * MM, 5, 0.72f, 0.5f, 1);
    const float *warp = plot_cloud(p, 2.4f * MM, 2.4f * MM, 3, 0.6f, 0.f, 2);
    const PlotCell *plates = plot_cells(p, 3.2f * MM, 3.2f * MM, warp, skin, 0.22f, 3);
    const float *pits = plot_pits(p, 700, 0.14f * MM, 0.5f * MM, 4);
    const float *hair = hairs(p, 380, 8.f, 5);
    PUT(1.f, 0.017f * MM * skin[i] + 0.012f * MM * plot_ease(0.f, 0.10f, plates[i][1]) * (0.3f + plates[i][2]) - 0.075f * MM * pits[i] - 0.006f * MM * hair[i],
        0.050f * skin[i] + 0.10f * (plates[i][2] - 0.5f) - 0.30f * pits[i] + 0.17f * hair[i],
        -0.030f * skin[i] + 0.13f * (plates[i][2] - 0.5f) + 0.14f * pits[i] - 0.10f * hair[i]);
}

static void cast(Plot *p) {
    // The sand of the mould, all over it.
    const PlotCell *sand = plot_cells(p, 0.55f * MM, 0.55f * MM, NULL, NULL, 0.f, 1);
    const float *lumps = plot_cloud(p, 1.8f * MM, 1.8f * MM, 4, 0.65f, 0.3f, 2);
    const float *pits = plot_pits(p, 260, 0.3f * MM, 0.8f * MM, 4);
    PUT(1.f, 0.035f * MM * (1.f - sand[i][0]) * (0.4f + sand[i][2]) + 0.014f * MM * lumps[i] - 0.12f * MM * pits[i],
        0.12f * (0.5f - sand[i][0]) + 0.05f * (sand[i][2] - 0.5f) + 0.03f * lumps[i] - 0.30f * pits[i], 0.06f * (sand[i][0] - 0.5f) + 0.12f * pits[i]);
}

static void tarnish(Plot *p) {
    // Old brass and bronze: a film gone in specks and small stains, hairlines bright through it. Its cloud hardly touches the
    // shine: off a highlight a metal is as bright as its roughness to the fourth, and a faint cloud there is camouflage.
    const float *film = plot_cloud(p, 2.6f * MM, 2.6f * MM, 6, 0.72f, 0.25f, 1);
    const float *specks = plot_pits(p, 2600, 0.07f * MM, 0.30f * MM, 2);
    const float *hair = hairs(p, 700, 10.f, 3);
    const float *soft = plot_cloud(p, 1.7f * MM, 1.7f * MM, 3, 0.55f, 0.3f, 5);
    PUT(1.f, 0.0024f * MM * soft[i] - 0.014f * MM * specks[i] - 0.006f * MM * hair[i],
        0.030f * film[i] - 0.26f * specks[i] + 0.10f * hair[i], -0.010f * film[i] + 0.15f * specks[i] - 0.03f * hair[i]);
}

static void rust(Plot *p) {
    // Grown crust: grains on grains, dark holes between them, powder on what stands proud.
    const float *warp = plot_cloud(p, 1.1f * MM, 1.1f * MM, 4, 0.7f, 0.4f, 1);
    const float *warp2 = plot_cloud(p, 1.1f * MM, 1.1f * MM, 4, 0.7f, 0.4f, 2);
    const PlotCell *big = plot_cells(p, 1.15f * MM, 1.15f * MM, warp, warp2, 0.24f, 3);
    const PlotCell *small = plot_cells(p, 0.36f * MM, 0.36f * MM, warp2, warp, 0.30f, 4);
    const float *lumps = plot_cloud(p, 3.4f * MM, 3.4f * MM, 5, 0.7f, 0.6f, 5);
    const float *pits = plot_pits(p, 520, 0.2f * MM, 0.8f * MM, 6);
    const float *dust = plot_cloud(p, 0.3f * MM, 0.3f * MM, 2, 0.8f, 0.f, 7);
    EACH(grain, 0.55f * (1.f - big[i][0]) * (0.5f + big[i][2]) + 0.30f * (1.f - small[i][0]) * (0.4f + small[i][2]) + 0.11f * lumps[i] - 0.65f * pits[i]);
    PUT(1.f, 0.165f * MM * grain[i] + 0.007f * MM * dust[i],
        0.42f * (grain[i] - 0.38f) + 0.13f * (big[i][2] - 0.5f) + 0.14f * (small[i][2] - 0.5f) + 0.05f * dust[i] - 0.12f * pits[i], 0.06f * (grain[i] - 0.4f));
}

static void verdigris(Plot *p) {
    // Copper's own crust: powdery, cracked into flakes, thin where it was rubbed.
    const float *a = plot_cloud(p, 0.9f * MM, 0.9f * MM, 5, 0.74f, 0.5f, 1);
    const float *b = plot_cloud(p, 0.9f * MM, 0.9f * MM, 5, 0.74f, 0.5f, 2);
    const PlotCell *flakes = plot_cells(p, 1.3f * MM, 1.3f * MM, a, b, 0.20f, 3);
    const PlotCell *grains = plot_cells(p, 0.26f * MM, 0.26f * MM, b, a, 0.2f, 4);
    const float *pits = plot_pits(p, 420, 0.14f * MM, 0.45f * MM, 6);
    PUT(1.f, 0.030f * MM * plot_ease(0.f, 0.22f, flakes[i][1]) + 0.026f * MM * a[i] + 0.032f * MM * (1.f - grains[i][0]) - 0.10f * MM * pits[i],
        0.10f * (plot_ease(0.f, 0.22f, flakes[i][1]) - 0.7f) + 0.075f * a[i] + 0.12f * (0.5f - grains[i][0]) + 0.12f * (flakes[i][2] - 0.5f) - 0.34f * pits[i], 0.03f * b[i]);
}

// ------------------------------------------------------------------ leather and cloth

static void leather(Plot *p) {
    // Pebbles of the hide, no two alike, with creases round them, finer lines on them and pores.
    const float *a = plot_cloud(p, 3.2f * MM, 3.2f * MM, 2, 0.45f, 0.f, 1);
    const float *b = plot_cloud(p, 3.2f * MM, 3.2f * MM, 2, 0.45f, 0.f, 2);
    const PlotCell *big = plot_cells(p, 1.00f * MM, 0.78f * MM, a, b, 0.28f, 3);
    const PlotCell *small = plot_cells(p, 0.44f * MM, 0.36f * MM, b, a, 0.28f, 4);
    const float *pores = plot_pits(p, 700, 0.10f * MM, 0.24f * MM, 5);
    const float *folds = plot_strokes(p, bent(0.10f, lines(130, 2.5f, 9.f, 0.14f, 0.34f, 0.8f, 6)), NULL);
    const float *grit = plot_cloud(p, 0.30f * MM, 0.30f * MM, 3, 0.7f, 0.f, 7);
    EACH(crease, plot_ease(0.f, 0.42f, big[i][1]));
    EACH(line, plot_ease(0.f, 0.30f, small[i][1]));
    PUT(1.f, 0.078f * MM * crease[i] * (0.75f + 0.5f * big[i][2]) + 0.020f * MM * line[i] + 0.018f * MM * a[i] - 0.06f * MM * pores[i] - 0.09f * MM * folds[i] + 0.0035f * MM * grit[i],
        0.17f * (crease[i] - 0.8f) + 0.05f * (line[i] - 0.8f) + 0.06f * (big[i][2] - 0.5f) - 0.16f * pores[i] - 0.12f * folds[i] + 0.015f * grit[i],
        -0.17f * (crease[i] - 0.8f) - 0.05f * (line[i] - 0.8f) + 0.10f * pores[i] + 0.025f * grit[i]);
}

static void suede(Plot *p) {
    // A nap: short fibres laid over in patches, this way and that.
    const float *nap = plot_strokes(p, bent(0.2f, lines(16000, 0.4f, 1.6f, 0.03f, 0.08f, 9.f, 1)), NULL);
    const float *lie = plot_cloud(p, 4.f * MM, 4.f * MM, 5, 0.68f, 0.6f, 2);
    const float *fuzz = plot_cloud(p, 0.4f * MM, 0.4f * MM, 3, 0.75f, 0.4f, 3);
    PUT(1.f, 0.040f * MM * nap[i] + 0.016f * MM * fuzz[i], 0.20f * (nap[i] - 0.3f) + 0.055f * lie[i] + 0.05f * fuzz[i], 0.02f * lie[i]);
}

/// Loose ends standing out of a thread.
static void fuzz(Plot *p, size_t n, float length, float bold) {
    const float *s = plot_strokes(p, bent(0.25f, lines(n, length * 0.3f, length, 0.018f, 0.035f, 9.f, 88)), NULL);
    for (size_t i = 0; i < PLOT_ALL; i++) { p->h[i] += bold * 0.03f * MM * s[i]; p->tone[i] += bold * 0.16f * s[i]; }
}

static void linen(Plot *p) {
    // Threads thick and thin, a little apart.
    plot_weave(p, &(Weave){{80, 80}, plain, {0.92f, 0.95f}, .deep = 0.17f * MM, .wild = 1.f, .twist = 0.5f, .fibre = 1.f, .warp = 0.02f });
    fuzz(p, 500, 3.f, 0.8f);
    stronger(p, 1.6f);
}

static void cotton(Plot *p) {
    plot_weave(p, &(Weave){{96, 96}, plain, {1.0f, 1.02f}, .deep = 0.10f * MM, .wild = 0.45f, .twist = 0.8f, .fibre = 0.9f, .warp = 0.01f });
    fuzz(p, 420, 1.8f, 0.6f);
    stronger(p, 1.6f);
}

static void canvas(Plot *p) {
    plot_weave(p, &(Weave){{44, 44}, plain, {1.0f, 1.04f}, .deep = 0.30f * MM, .wild = 0.65f, .twist = 0.9f, .fibre = 1.1f, .warp = 0.01f });
    fuzz(p, 420, 3.f, 1.f);
    stronger(p, 1.6f);
}

static void twill(Plot *p) {
    plot_weave(p, &(Weave){{84, 84}, twilled, {1.04f, 1.0f}, .deep = 0.13f * MM, .wild = 0.4f, .twist = 0.7f, .fibre = 0.9f, .warp = 0.02f });
    fuzz(p, 300, 2.f, 0.6f);
    stronger(p, 1.6f);
}

static void denim(Plot *p) {
    // Three over, one under: dyed warp, and the white weft seen between.
    plot_weave(p, &(Weave){{72, 81}, three, {1.06f, 0.98f}, .deep = 0.19f * MM, .wild = 0.7f, .twist = 0.6f, .fibre = 1.1f, .warp = -0.17f });
    fuzz(p, 420, 2.4f, 1.f);
    stronger(p, 1.6f);
}

static void wool(Plot *p) {
    plot_weave(p, &(Weave){{44, 44}, twilled, {1.15f, 1.12f}, .deep = 0.24f * MM, .wild = 0.9f, .twist = 0.8f, .fibre = 1.5f, .warp = 0.02f });
    fuzz(p, 5200, 5.f, 1.5f);
    stronger(p, 1.6f);
}

static void felt(Plot *p) {
    const float *a = plot_strokes(p, bent(0.3f, lines(12000, 2.f, 7.f, 0.04f, 0.10f, 9.f, 1)), NULL);
    const float *b = plot_cloud(p, 1.6f * MM, 1.6f * MM, 5, 0.7f, 0.6f, 2);
    PUT(1.f, 0.07f * MM * a[i] + 0.03f * MM * b[i], 0.22f * (a[i] - 0.45f) + 0.04f * b[i], 0.f);
}

static void satin(Plot *p) {
    // Long floats side by side: one lies over seven before it dives.
    plot_weave(p, &(Weave){{80, 160}, eight, {1.1f, 0.9f}, .deep = 0.030f * MM, .wild = 0.35f, .twist = 0.f, .fibre = 0.7f, .warp = 0.01f });
    for (size_t i = 0; i < PLOT_ALL; i++) p->tone[i] *= 0.45f;
}

static void silk(Plot *p) {
    // Reeled threads without twist, close and flat, and across them the slubs of thicker ones: long, thin, and each shines.
    plot_weave(p, &(Weave){{128, 104}, plain, {1.02f, 1.06f}, .deep = 0.035f * MM, .wild = 0.55f, .twist = 0.f, .fibre = 0.6f, .warp = 0.015f });
    const float *slubs = plot_strokes(p, bent(0.02f, lines(46, 4.f, 15.f, 0.12f, 0.34f, 0.03f, 7)), NULL);
    for (size_t i = 0; i < PLOT_ALL; i++) p->tone[i] *= 0.6f;
    for (size_t i = 0; i < PLOT_ALL; i++) p->h[i] += 0.05f * MM * slubs[i];
}

static void velvet(Plot *p) {
    const PlotCell *pile = plot_cells(p, 0.20f * MM, 0.20f * MM, NULL, NULL, 0.f, 1);
    const float *lie = plot_cloud(p, 5.f * MM, 5.f * MM, 5, 0.68f, 0.8f, 2);
    PUT(1.f, 0.020f * MM * (1.f - pile[i][0]), 0.20f * (0.45f - pile[i][0]) + 0.022f * lie[i] + 0.06f * (pile[i][2] - 0.5f), 0.f);
}

static void knit(Plot *p) {
    // Rows of Vs, each half a loop of two-ply yarn. Its ribs run along the tile.
    enum { ALONG = 16, ACROSS = 12 };
    for (size_t i = 0; i < PLOT_ALL; i++) {
        float x = ((float)(i % PLOT) + 0.5f) / 512.f * 16.f, y = ((float)(i / PLOT) + 0.5f) / 512.f * 12.f;
        float sway = 0.10f * noise_smooth(v3(x * 0.5f, y * 0.5f, 0.5f), p->seed ^ 5u, (Wrap){{ALONG / 2, ACROSS / 2, 0}});
        x = x + sway;
        y = y + 0.6f * sway;
        float across = y - floorf(y) - 0.5f, side = across < 0.f ? -1.f : 1.f, q = fabsf(across) * 2.f;
        // Each leg leans out from the middle of the V, and lies over the end of the one behind it.
        float best[3] = {0.f, 0.f, 0.f};
        for (int32_t back = 0; back < 4; back++) {
            float t = x - floorf(x) + (float)back - 1.f;
            int32_t own = to_i32(floorf(x)) - back + 1;
            if (!(t >= -0.2f && t < 1.25f)) continue;
            float s = (t + 0.2f) / 1.45f, line = 0.13f + 0.70f * s, k = (q - line) / 0.40f;
            float h = plot_dome(k) * (0.62f + 0.38f * plot_dome(s * 2.f - 1.f)) + 0.22f * (1.f - s) - 0.11f;
            if (h > best[0] && fabsf(k) < 1.f) {
                // Two plies twisted, and fibres in them.
                float turn = t * 2.6f + side * k * 0.85f, ply = turn - floorf(turn);
                ply = 4.f * ply * (1.f - ply);
                best[0] = h * (0.86f + 0.14f * ply);
                best[1] = ply;
                best[2] = noise_smooth(v3(t * 5.f + k * 3.f, k * 7.f + (float)own * 3.1f, floorf(y) * 5.7f + side), p->seed ^ 9u, (Wrap){{0, 0, 0}});
            }
        }
        float deep = plot_ease(0.f, 0.75f, best[0]);
        p->h[i] = 0.75f * MM * best[0] + 0.05f * MM * best[2];
        p->tone[i] = 0.42f * (deep - 0.75f) + 0.10f * (best[1] - 0.6f) + 0.10f * best[2];
        p->rough[i] = 0.f;
    }
    fuzz(p, 2600, 6.f, 1.6f);
}

/// Mail: each ring through the four next to it, a row leaning one way and the next the other, each shut with a rivet.
static void mail(Plot *p) {
    enum { ALONG = 6, ACROSS = 10 };
    float px = p->along / 6.f, py = p->across / 10.f;
    // Radius to the middle of the wire, half the wire, and how a ring leans: its cosine and sine. Each reaches well into the rows
    // above and below it: rings that only touch are a net of six-sided holes.
    const float big = 4.7f * MM, wire = 0.80f * MM, c = 0.90f, s = 0.436f;
    for (size_t i = 0; i < PLOT_ALL; i++) {
        float x = ((float)(i % PLOT) + 0.5f) / 512.f * p->along, y = ((float)(i / PLOT) + 0.5f) / 512.f * p->across;
        int32_t cx = to_i32(floorf(x / px)), cy = to_i32(floorf(y / py));
        float best[3] = {-3.0f * MM, -0.62f, 0.f};
        for (int32_t row = cy - 2; row <= cy + 2; row++) for (int32_t col = cx - 1; col <= cx + 1; col++) {
            uint32_t k = noise_hash(rest(col, ALONG), rest(row, ACROSS), 3, p->seed);
#define DIE(b) ((float)((k >> (b)) & 255) / 255.f - 0.5f)
            bool odd = rest(row, 2) == 1;
            float ax = ((float)col + (odd ? 1.f : 0.5f) + 0.05f * DIE(0)) * px, ay = ((float)row + 0.5f + 0.05f * DIE(8)) * py;
            float dx = x - ax, dy = y - ay, up = odd ? 1.f : -1.f, far = sqrtf(dx * dx + (dy / c) * (dy / c));
            // Flattened where its ends lap, with a rivet's head there.
            float lx = dx - big * 0.7f * (DIE(16) > 0.f ? 1.f : -1.f), ly = dy + big * 0.68f * c * up, lap = lx * lx + ly * ly;
            float w = wire * (1.f + 0.45f * plot_ease(1.5f * MM * MM * 1.6f, 0.f, lap)), q = (far - big) / w;
            if (fabsf(q) >= 1.f) continue;
            float head = 0.42f * MM * plot_ease(0.36f * MM * MM, 0.10f * MM * MM, lap);
            float h = up * s * dy / c + wire * plot_dome(q) + head + 0.12f * MM * DIE(4);
            if (h > best[0]) {
                best[0] = h;
                best[1] = 0.10f + 0.20f * plot_dome(q) - 0.10f * (1.f - plot_ease(-1.6f * MM, 1.2f * MM, h)) - 0.38f * powf(1.f - plot_dome(q), 1.5f) + 0.10f * DIE(20);
                best[2] = 0.05f * DIE(12);
            }
#undef DIE
        }
        p->h[i] = 0.8f * best[0];
        p->tone[i] = best[1];
        p->rough[i] = best[2];
    }
}

static void rope(Plot *p) {
    const float *a = plot_strokes(p, bent(0.05f, lines(3000, 8.f, 34.f, 0.06f, 0.20f, 0.10f, 1)), NULL);
    const float *b = plot_cloud(p, 24.f * MM, 0.5f * MM, 3, 0.7f, 0.1f, 2);
    PUT(1.f, 0.10f * MM * a[i] + 0.03f * MM * b[i], 0.30f * (a[i] - 0.5f) + 0.05f * b[i], 0.f);
    fuzz(p, 260, 9.f, 1.6f);
}

static void hair(Plot *p) {
    const float *a = plot_strokes(p, bent(0.02f, lines(2600, 20.f, 60.f, 0.07f, 0.16f, 0.03f, 1)), NULL);
    const float *b = plot_cloud(p, 50.f * MM, 0.5f * MM, 3, 0.7f, 0.1f, 2);
    PUT(1.f, 0.045f * MM * a[i] + 0.010f * MM * b[i], 0.26f * (a[i] - 0.55f) + 0.05f * b[i], -0.06f * (a[i] - 0.5f));
}

// ------------------------------------------------------------------ what lives

static void skin(Plot *p) {
    // Fine furrows that cross and make small lozenges, finer ones in them, a pore where some meet.
    const float *a = plot_cloud(p, 3.f * MM, 3.f * MM, 4, 0.6f, 0.3f, 1);
    const float *b = plot_cloud(p, 3.f * MM, 3.f * MM, 4, 0.6f, 0.3f, 2);
    const PlotCell *big = plot_cells(p, 0.95f * MM, 0.70f * MM, a, b, 0.30f, 3);
    const PlotCell *small = plot_cells(p, 0.42f * MM, 0.36f * MM, b, a, 0.25f, 4);
    const float *pores = plot_pits(p, 1150, 0.12f * MM, 0.24f * MM, 5);
    const float *grit = plot_cloud(p, 0.22f * MM, 0.22f * MM, 2, 0.7f, 0.f, 7);
    EACH(one, plot_ease(0.f, 0.26f, big[i][1]));
    EACH(two, plot_ease(0.f, 0.24f, small[i][1]));
    PUT(1.f, 0.036f * MM * one[i] + 0.016f * MM * two[i] - 0.090f * MM * pores[i] + 0.0012f * MM * grit[i] + 0.006f * MM * a[i],
        0.045f * (one[i] - 0.8f) + 0.018f * (two[i] - 0.8f) - 0.24f * pores[i] + 0.02f * b[i], -0.22f * (one[i] - 0.8f) - 0.09f * (two[i] - 0.8f) + 0.22f * pores[i] + 0.04f * grit[i]);
}

static void bone(Plot *p) {
    // Along it: short fine canals, open where it dried, hairline cracks.
    const float *canals = plot_strokes(p, lines(3400, 0.3f, 2.4f, 0.05f, 0.14f, 0.10f, 1), NULL);
    const float *cracks = plot_strokes(p, bent(0.04f, lines(46, 6.f, 24.f, 0.04f, 0.10f, 0.07f, 2)), NULL);
    const float *soft = plot_cloud(p, 5.f * MM, 2.6f * MM, 3, 0.55f, 0.3f, 3);
    const float *holes = plot_pits(p, 120, 0.12f * MM, 0.28f * MM, 4);
    PUT(1.f, -0.018f * MM * canals[i] - 0.05f * MM * cracks[i] - 0.08f * MM * holes[i] + 0.010f * MM * soft[i],
        -0.17f * canals[i] - 0.34f * cracks[i] - 0.36f * holes[i] + 0.025f * soft[i], 0.09f * canals[i] + 0.08f * cracks[i] + 0.035f * soft[i]);
}

static void leaf(Plot *p) {
    const float *a = plot_cloud(p, 2.f * MM, 2.f * MM, 3, 0.6f, 0.2f, 1);
    const PlotCell *net = plot_cells(p, 1.5f * MM, 1.2f * MM, a, a, 0.1f, 2);
    const PlotCell *small = plot_cells(p, 0.36f * MM, 0.34f * MM, NULL, NULL, 0.f, 3);
    PUT(1.f, 0.040f * MM * plot_ease(0.f, 0.3f, net[i][1]) + 0.012f * MM * (1.f - small[i][0]),
        -0.12f * (plot_ease(0.f, 0.2f, net[i][1]) - 0.8f) + 0.05f * (0.5f - small[i][0]) + 0.05f * (net[i][2] - 0.5f), 0.05f * (small[i][0] - 0.5f));
}

static void moss(Plot *p) {
    const float *a = plot_strokes(p, bent(0.2f, lines(9000, 0.8f, 2.6f, 0.10f, 0.26f, 9.f, 1)), NULL);
    const float *b = plot_cloud(p, 2.4f * MM, 2.4f * MM, 4, 0.7f, 0.5f, 2);
    PUT(1.f, 0.28f * MM * a[i] + 0.10f * MM * b[i], 0.50f * (a[i] - 0.45f) + 0.07f * b[i], 0.f);
}

// ------------------------------------------------------------------ stone and earth

static void limestone(Plot *p) {
    // Small round grains stuck together, bits of shell, holes where some fell out.
    const float *a = plot_cloud(p, 1.6f * MM, 1.6f * MM, 5, 0.7f, 0.5f, 1);
    const float *b = plot_cloud(p, 1.6f * MM, 1.6f * MM, 5, 0.7f, 0.5f, 2);
    const PlotCell *grain = plot_cells(p, 0.62f * MM, 0.62f * MM, a, b, 0.16f, 3);
    const float *shell = plot_strokes(p, bent(0.22f, lines(260, 0.8f, 3.2f, 0.12f, 0.34f, 9.f, 4)), NULL);
    const float *pits = plot_pits(p, 520, 0.18f * MM, 0.8f * MM, 5);
    const float *large = plot_pits(p, 11, 0.7f * MM, 2.2f * MM, 7);
    EACH(holes, fmost(pits[i], large[i]));
    const float *dust = plot_cloud(p, 0.3f * MM, 0.3f * MM, 2, 0.8f, 0.f, 6);
    PUT(1.9f, 0.050f * MM * (1.f - grain[i][0]) * (0.4f + grain[i][2]) + 0.034f * MM * a[i] + 0.03f * MM * shell[i] - 0.20f * MM * holes[i] + 0.006f * MM * dust[i],
        0.11f * (grain[i][2] - 0.5f) + 0.10f * (0.5f - grain[i][0]) + 0.045f * a[i] + 0.12f * shell[i] - 0.34f * holes[i] + 0.03f * dust[i], 0.03f * b[i] - 0.10f * shell[i]);
}

static void sandstone(Plot *p) {
    // Sand, each grain of its own colour, some of them bright quartz.
    const float *a = plot_cloud(p, 2.f * MM, 1.2f * MM, 5, 0.7f, 0.4f, 1);
    const PlotCell *grain = plot_cells(p, 0.36f * MM, 0.36f * MM, NULL, NULL, 0.f, 3);
    const float *holes = plot_pits(p, 700, 0.2f * MM, 0.55f * MM, 5);
    PUT(1.7f, 0.085f * MM * plot_dome(grain[i][0] * 1.15f) * (0.55f + 0.6f * grain[i][2]) + 0.034f * MM * a[i] - 0.13f * MM * holes[i],
        0.26f * (grain[i][2] - 0.5f) + 0.16f * (0.45f - grain[i][0]) + 0.04f * a[i] - 0.26f * holes[i], (grain[i][2] > 0.93f ? -0.34f : 0.03f * a[i]));
}

static void granite(Plot *p) {
    // Crystals broken across: each a small flat face of its own lean, mica bright among them.
    const float *a = plot_cloud(p, 1.8f * MM, 1.8f * MM, 4, 0.65f, 0.3f, 1);
    const float *b = plot_cloud(p, 1.8f * MM, 1.8f * MM, 4, 0.65f, 0.3f, 2);
    const PlotCell *big = plot_cells(p, 2.7f * MM, 2.7f * MM, a, b, 0.18f, 3);
    const PlotCell *small = plot_cells(p, 0.95f * MM, 0.95f * MM, b, a, 0.18f, 4);
    const float *grit = plot_cloud(p, 0.35f * MM, 0.35f * MM, 3, 0.75f, 0.f, 5);
    EACH(mica, (small[i][2] > 0.86f ? plot_ease(0.f, 0.12f, small[i][1]) : 0.f));
    PUT(1.6f, 0.050f * MM * big[i][0] * (big[i][2] - 0.5f) * 2.f + 0.030f * MM * small[i][0] * (small[i][2] - 0.3f) + 0.016f * MM * plot_ease(0.f, 0.12f, big[i][1]) + 0.008f * MM * grit[i],
        0.24f * (big[i][2] - 0.5f) + 0.15f * (small[i][2] - 0.5f) + 0.06f * (plot_ease(0.f, 0.12f, big[i][1]) - 0.9f) - 0.30f * mica[i] + 0.02f * grit[i], 0.12f * (big[i][2] - 0.5f) - 0.34f * mica[i] + 0.02f * grit[i]);
}

static void marble(Plot *p) {
    // Sugar: small crystals that catch the light one by one, under a polish with hairlines.
    const float *a = plot_cloud(p, 1.4f * MM, 1.4f * MM, 4, 0.65f, 0.3f, 1);
    const float *b = plot_cloud(p, 1.4f * MM, 1.4f * MM, 4, 0.65f, 0.3f, 2);
    const PlotCell *grain = plot_cells(p, 0.70f * MM, 0.70f * MM, a, b, 0.20f, 3);
    const float *hair = hairs(p, 420, 9.f, 4);
    const float *nicks = plot_pits(p, 150, 0.10f * MM, 0.34f * MM, 5);
    PUT(1.f, 0.007f * MM * grain[i][0] * (grain[i][2] - 0.5f) * 2.f + 0.004f * MM * a[i] - 0.004f * MM * hair[i] - 0.05f * MM * nicks[i],
        0.055f * (grain[i][2] - 0.5f) + 0.05f * (plot_ease(0.f, 0.12f, grain[i][1]) - 0.9f) + 0.012f * a[i] - 0.16f * nicks[i], 0.10f * (grain[i][2] - 0.5f) + 0.06f * hair[i] + 0.10f * nicks[i] + 0.02f * a[i]);
}

static void slate(Plot *p) {
    // Split along its layers: thin steps with sharp edges, a silk on each.
    const float *a = plot_cloud(p, 11.f * MM, 6.f * MM, 6, 0.62f, 0.7f, 1);
    EACH(steps, floorf(a[i] * 2.2f) + plot_ease(0.72f, 1.f, a[i] * 2.2f - floorf(a[i] * 2.2f)));
    const float *silk = plot_cloud(p, 2.6f * MM, 0.34f * MM, 4, 0.7f, 0.2f, 2);
    const float *grit = plot_cloud(p, 0.3f * MM, 0.3f * MM, 2, 0.8f, 0.f, 3);
    const float *hair = hairs(p, 160, 7.f, 4);
    PUT(1.5f, 0.055f * MM * steps[i] + 0.006f * MM * silk[i] + 0.004f * MM * grit[i],
        0.055f * (fabsf(steps[i] * 0.37f - truncf(steps[i] * 0.37f)) - 0.5f) + 0.035f * silk[i] + 0.02f * grit[i] + 0.12f * hair[i], -0.05f * silk[i] + 0.05f * hair[i]);
}

static void concrete(Plot *p) {
    // Cement and sand, round holes of trapped air, a hairline.
    const float *a = plot_cloud(p, 2.4f * MM, 2.4f * MM, 6, 0.72f, 0.5f, 1);
    const PlotCell *sand = plot_cells(p, 0.52f * MM, 0.52f * MM, NULL, NULL, 0.f, 2);
    const float *holes = plot_pits(p, 240, 0.3f * MM, 1.6f * MM, 3);
    EACH(round, plot_ease(0.f, 0.35f, holes[i]));
    const float *cracks = plot_strokes(p, bent(0.12f, lines(14, 8.f, 20.f, 0.05f, 0.12f, 9.f, 4)), NULL);
    PUT(1.7f, 0.026f * MM * a[i] + (sand[i][2] > 0.55f ? 0.05f * MM * plot_dome(sand[i][0] * 1.5f) : 0.f) - 0.24f * MM * round[i] - 0.05f * MM * cracks[i],
        0.050f * a[i] + (sand[i][2] > 0.55f ? 0.20f * (sand[i][2] - 0.78f) * plot_dome(sand[i][0] * 1.5f) : 0.f) - 0.28f * round[i] - 0.26f * cracks[i], 0.03f * a[i] + 0.06f * round[i]);
}

static void plaster(Plot *p) {
    // Trowelled lime: long soft sweeps, fine sand dragged under them, pinholes.
    const float *sweep = plot_cloud(p, 8.f * MM, 2.6f * MM, 4, 0.60f, 1.2f, 1);
    const float *sand = plot_cloud(p, 0.42f * MM, 0.42f * MM, 3, 0.78f, 0.2f, 2);
    const float *drag = plot_strokes(p, bent(0.06f, lines(300, 2.f, 12.f, 0.08f, 0.28f, 0.8f, 3)), NULL);
    const float *holes = plot_pits(p, 330, 0.12f * MM, 0.5f * MM, 4);
    PUT(1.4f, 0.020f * MM * sweep[i] + 0.012f * MM * sand[i] - 0.04f * MM * drag[i] - 0.12f * MM * holes[i],
        0.014f * sweep[i] + 0.036f * sand[i] - 0.05f * drag[i] - 0.22f * holes[i], -0.03f * sweep[i] + 0.02f * sand[i]);
}

static void brick(Plot *p) {
    // Fired clay: gritty, torn by the wire that cut it, bits of sand and burnt specks in it.
    const float *a = plot_cloud(p, 1.7f * MM, 1.7f * MM, 6, 0.74f, 0.6f, 1);
    const float *torn = plot_strokes(p, bent(0.04f, lines(420, 1.2f, 9.f, 0.14f, 0.5f, 0.10f, 2)), NULL);
    const float *holes = plot_pits(p, 620, 0.18f * MM, 0.8f * MM, 3);
    const PlotCell *sand = plot_cells(p, 0.6f * MM, 0.6f * MM, NULL, NULL, 0.f, 4);
    PUT(1.5f, 0.050f * MM * a[i] - 0.10f * MM * torn[i] - 0.24f * MM * holes[i] + (sand[i][2] > 0.8f ? 0.07f * MM * plot_dome(sand[i][0] * 1.6f) : 0.f),
        0.060f * a[i] - 0.09f * torn[i] - 0.28f * holes[i] + (sand[i][2] > 0.8f ? (sand[i][2] > 0.92f ? 0.30f : -0.30f) * plot_dome(sand[i][0] * 1.6f) : 0.f), 0.f);
}

static void earth(Plot *p) {
    // Crumbs of every size, bits of root.
    const float *a = plot_cloud(p, 2.f * MM, 2.f * MM, 5, 0.7f, 0.5f, 1);
    const float *b = plot_cloud(p, 2.f * MM, 2.f * MM, 5, 0.7f, 0.5f, 2);
    const PlotCell *big = plot_cells(p, 2.4f * MM, 2.4f * MM, a, b, 0.2f, 3);
    const PlotCell *small = plot_cells(p, 0.75f * MM, 0.75f * MM, b, a, 0.2f, 4);
    const float *roots = plot_strokes(p, bent(0.2f, lines(70, 2.f, 9.f, 0.08f, 0.2f, 9.f, 5)), NULL);
    PUT(1.f, 0.36f * MM * plot_ease(0.f, 0.55f, big[i][1]) * big[i][2] + 0.17f * MM * plot_ease(0.f, 0.45f, small[i][1]) * (0.3f + small[i][2]) + 0.04f * MM * a[i] + 0.10f * MM * roots[i],
        0.26f * (plot_ease(0.f, 0.4f, small[i][1]) * plot_ease(0.f, 0.3f, big[i][1]) - 0.6f) + 0.14f * (small[i][2] - 0.5f) + 0.10f * (big[i][2] - 0.5f) + 0.03f * a[i] + 0.16f * roots[i], 0.f);
}

static void clay(Plot *p) {
    // Thrown on a wheel and fired: the potter's fingers all round it, fine grit dragged along.
    const float *lines_ = plot_cloud(p, 90.f * MM, 0.75f * MM, 3, 0.6f, 0.f, 1);
    const float *a = plot_cloud(p, 0.9f * MM, 0.6f * MM, 4, 0.75f, 0.3f, 2);
    const float *drag = plot_strokes(p, bent(0.02f, lines(260, 1.f, 8.f, 0.08f, 0.26f, 0.02f, 3)), NULL);
    const float *holes = plot_pits(p, 360, 0.10f * MM, 0.4f * MM, 4);
    PUT(1.f, 0.013f * MM * lines_[i] + 0.013f * MM * a[i] - 0.05f * MM * drag[i] - 0.11f * MM * holes[i],
        0.020f * lines_[i] + 0.045f * a[i] - 0.09f * drag[i] - 0.24f * holes[i], 0.02f * a[i] - 0.02f * lines_[i]);
}

static void snow(Plot *p) {
    const PlotCell *a = plot_cells(p, 0.45f * MM, 0.45f * MM, NULL, NULL, 0.f, 1);
    const float *b = plot_cloud(p, 2.f * MM, 2.f * MM, 5, 0.7f, 0.4f, 2);
    PUT(1.f, 0.075f * MM * plot_ease(0.f, 0.5f, a[i][1]) * (0.4f + a[i][2]) + 0.05f * MM * b[i], 0.05f * (0.5f - a[i][0]) + 0.012f * b[i], (a[i][2] > 0.95f ? -0.40f : 0.f));
}

// ------------------------------------------------------------------ made smooth

static void paint(Plot *p) {
    // Brushed on: the hairs' lines gone soft as it ran together, a grain of dust under it.
    const float *brush = plot_cloud(p, 45.f * MM, 0.62f * MM, 3, 0.6f, 0.15f, 1);
    const float *peel = plot_cloud(p, 1.9f * MM, 1.9f * MM, 3, 0.5f, 0.3f, 2);
    const float *dust = plot_pits(p, 130, 0.10f * MM, 0.3f * MM, 3);
    const float *hair = hairs(p, 260, 8.f, 4);
    const float *haze = plot_cloud(p, 3.4f * MM, 3.4f * MM, 5, 0.68f, 0.5f, 5);
    PUT(1.f, 0.0085f * MM * brush[i] + 0.0075f * MM * peel[i] + 0.035f * MM * dust[i] - 0.004f * MM * hair[i],
        0.016f * brush[i] + 0.010f * haze[i] + 0.05f * hair[i], 0.025f * haze[i] + 0.09f * hair[i] - 0.015f * brush[i]);
}

static void sprayed(Plot *p) {
    // Blown on: it drew together in shallow dimples as it dried, the last of the mist dry on top, dust caught in it.
    const float *peel = plot_cloud(p, 1.7f * MM, 1.7f * MM, 2, 0.4f, 0.2f, 1);
    const float *mist = plot_cloud(p, 0.24f * MM, 0.24f * MM, 2, 0.6f, 0.f, 2);
    const float *dust = plot_pits(p, 110, 0.10f * MM, 0.26f * MM, 3);
    const float *hair = hairs(p, 240, 9.f, 4);
    const float *haze = plot_cloud(p, 3.4f * MM, 3.4f * MM, 5, 0.68f, 0.5f, 5);
    PUT(1.f, 0.0095f * MM * peel[i] + 0.0022f * MM * mist[i] + 0.03f * MM * dust[i] - 0.004f * MM * hair[i],
        0.008f * haze[i] + 0.006f * mist[i] + 0.05f * hair[i], 0.025f * haze[i] + 0.02f * mist[i] + 0.09f * hair[i]);
}

static void plastic(Plot *p) {
    // The mould's own grain, etched, and what a year of hands left on it.
    const float *etch = plot_cloud(p, 0.42f * MM, 0.42f * MM, 3, 0.6f, 0.3f, 1);
    const float *hair = hairs(p, 420, 9.f, 2);
    const float *haze = plot_cloud(p, 3.4f * MM, 3.4f * MM, 5, 0.68f, 0.5f, 3);
    PUT(1.f, 0.0085f * MM * etch[i] - 0.004f * MM * hair[i], 0.012f * etch[i] + 0.07f * hair[i], 0.02f * haze[i] + 0.10f * hair[i]);
}

static void rubber(Plot *p) {
    const float *grit = plot_cloud(p, 0.34f * MM, 0.34f * MM, 3, 0.72f, 0.3f, 1);
    const float *scuffs = plot_strokes(p, bent(0.06f, lines(420, 0.6f, 5.f, 0.06f, 0.24f, 9.f, 2)), NULL);
    const float *bloom = plot_cloud(p, 3.f * MM, 3.f * MM, 5, 0.7f, 0.6f, 3);
    const float *pits = plot_pits(p, 300, 0.10f * MM, 0.36f * MM, 4);
    PUT(1.f, 0.010f * MM * grit[i] - 0.012f * MM * scuffs[i] - 0.06f * MM * pits[i], 0.03f * grit[i] + 0.17f * scuffs[i] + 0.035f * bloom[i] - 0.16f * pits[i], 0.05f * scuffs[i] + 0.03f * bloom[i]);
}

static void wax(Plot *p) {
    const float *soft = plot_cloud(p, 3.4f * MM, 3.4f * MM, 2, 0.5f, 0.3f, 1);
    const float *hair = hairs(p, 260, 6.f, 2);
    const float *dust = plot_pits(p, 240, 0.07f * MM, 0.2f * MM, 3);
    PUT(1.f, 0.012f * MM * soft[i] - 0.008f * MM * hair[i], 0.012f * soft[i] - 0.16f * dust[i], 0.04f * soft[i] + 0.10f * hair[i] + 0.10f * dust[i]);
}

static void glaze(Plot *p) {
    // Glass over clay: a slow ripple, pinholes, hairlines of wear.
    const float *soft = plot_cloud(p, 3.2f * MM, 3.2f * MM, 3, 0.5f, 0.3f, 1);
    const float *pins = plot_pits(p, 150, 0.08f * MM, 0.24f * MM, 2);
    const float *hair = hairs(p, 420, 8.f, 3);
    const float *haze = plot_cloud(p, 2.4f * MM, 2.4f * MM, 5, 0.7f, 0.5f, 4);
    PUT(1.f, 0.0009f * MM * soft[i] - 0.05f * MM * pins[i] - 0.002f * MM * hair[i], -0.28f * pins[i] + 0.002f * haze[i], 0.05f * hair[i] + 0.10f * pins[i] + 0.002f * haze[i]);
}

static void dirt(Plot *p) {
    // What settles and is trodden on: grains, clots, a hair of lint.
    const float *a = plot_cloud(p, 1.5f * MM, 1.5f * MM, 6, 0.76f, 0.6f, 1);
    const PlotCell *grain = plot_cells(p, 0.5f * MM, 0.5f * MM, a, a, 0.15f, 2);
    const float *lint = plot_strokes(p, bent(0.25f, lines(80, 1.f, 5.f, 0.03f, 0.07f, 9.f, 3)), NULL);
    const float *clots = plot_pits(p, 360, 0.18f * MM, 0.7f * MM, 4);
    PUT(1.f, 0.040f * MM * a[i] + 0.030f * MM * (1.f - grain[i][0]) * grain[i][2] + 0.11f * MM * clots[i],
        0.080f * a[i] + 0.16f * (grain[i][2] - 0.5f) + 0.07f * (0.5f - grain[i][0]) - 0.14f * clots[i] + 0.22f * lint[i], 0.02f * a[i]);
}

/// A ground matted with a round punch, blow by blow, as goldsmiths and etchers do round what is to stand out.
static void matted(Plot *p) {
    const PlotCell *blow = plot_cells(p, 0.62f * MM, 0.62f * MM, NULL, NULL, 0.f, 1);
    const float *lumps = plot_cloud(p, 1.6f * MM, 1.6f * MM, 3, 0.6f, 0.3f, 2);
    EACH(bowl, plot_dome(at_most(blow[i][0] * 1.25f, 1.f)));
    PUT(1.f, 0.085f * MM * (0.45f - bowl[i]) * (0.75f + 0.5f * blow[i][2]) + 0.012f * MM * lumps[i], 0.10f * bowl[i] + 0.05f * lumps[i] - 0.04f, 0.10f * (0.5f - bowl[i]) + 0.03f * lumps[i]);
}

static void ground(Plot *p) {
    // Metal that was milled, then gone over with a fine belt and carried since: lines closer than an eye parts them, which only
    // draw the light out a little; a hairline now and then.
    const float *lie = plot_cloud(p, 30.f * MM, 0.10f * MM, 2, 0.6f, 0.f, 1);
    const float *cuts = plot_strokes(p, lines(2600, 3.f, 18.f, 0.05f, 0.10f, 0.010f, 2), NULL);
    const float *hair = hairs(p, 150, 6.f, 3);
    const float *haze = plot_cloud(p, 3.4f * MM, 3.4f * MM, 4, 0.66f, 0.4f, 4);
    PUT(1.f, 0.0009f * MM * lie[i] - 0.0016f * MM * cuts[i] - 0.004f * MM * hair[i],
        0.006f * lie[i] - 0.012f * cuts[i] + 0.03f * hair[i], 0.010f * lie[i] + 0.022f * cuts[i] + 0.06f * hair[i] + 0.012f * haze[i]);
}

// ---- past GRAIN_FIRST

/// Thick yarn of many fine threads that are not twisted: flat, close and hard. Half a millimetre each, as the cloth of a backpack has it.
static void cordura(Plot *p) {
    plot_weave(p, &(Weave){{44, 44}, plain, {1.14f, 1.20f}, .deep = 0.19f * MM, .wild = 0.70f, .twist = 0.12f, .fibre = 1.25f, .warp = 0.015f });
    fuzz(p, 60, 1.2f, 0.6f);
    stronger(p, 1.5f);
}

/// A strap: cords along it that dive under every fourth thread, each a step on from the one beside it, so that they lie as Vs.
static bool strap(int32_t warp, int32_t weft) { static const int32_t STEP[6] = {0, 1, 2, 3, 2, 1}; return rest(weft + STEP[rest(warp, 6)], 4) != 0; }
static void webbing(Plot *p) {
    plot_weave(p, &(Weave){{36, 28}, strap, {1.26f, 0.72f}, .deep = 0.34f * MM, .wild = 0.30f, .twist = 0.35f, .fibre = 1.1f, .warp = 0.03f });
    fuzz(p, 60, 1.4f, 0.6f);
    stronger(p, 1.4f);
}

/// Pressed fibres, thicker and thinner clouds of them, and hardly any relief.
static void paper(Plot *p) {
    const float *a = plot_strokes(p, bent(0.25f, lines(14000, 0.8f, 2.6f, 0.018f, 0.045f, 9.f, 1)), NULL);
    const float *lie = plot_cloud(p, 2.6f * MM, 2.6f * MM, 4, 0.62f, 0.4f, 2), *grit = plot_cloud(p, 0.16f * MM, 0.16f * MM, 2, 0.6f, 0.2f, 3);
    PUT(1.f, 0.008f * MM * a[i] + 0.010f * MM * lie[i] + 0.003f * MM * grit[i], 0.022f * (a[i] - 0.4f) + 0.014f * lie[i] + 0.008f * grit[i], 0.02f * lie[i]);
}

/// The soft side of a hook-and-loop strip: loops of fine thread, brushed every way.
static void loops(Plot *p) {
    const float *low = plot_strokes(p, bent(0.55f, lines(5200, 1.0f, 2.4f, 0.07f, 0.13f, 9.f, 1)), NULL);
    const float *top = plot_strokes(p, bent(0.60f, lines(2600, 1.2f, 2.8f, 0.07f, 0.13f, 9.f, 2)), NULL);
    const float *lie = plot_cloud(p, 2.0f * MM, 2.0f * MM, 3, 0.6f, 0.5f, 3);
    PUT(1.f, 0.10f * MM * low[i] + 0.17f * MM * top[i] + 0.05f * MM * lie[i], 0.17f * (low[i] - 0.5f) + 0.20f * (top[i] - 0.35f) + 0.03f * lie[i], -0.04f * top[i]);
}

/// All there are. The number of one is its place here and one more; new ones go to the end.
const GrainTile grain_tiles[GRAIN_TILES] = {
    {"oak", {110.f, 50.f}, GRAIN_PART, oak},
    {"finewood", {80.f, 40.f}, GRAIN_PART, fine_wood},
    {"pine", {120.f, 50.f}, GRAIN_PART, pine},
    {"weathered", {110.f, 55.f}, GRAIN_PART, weathered_wood},
    {"endgrain", {45.f, 45.f}, GRAIN_ANY, endgrain},
    {"bark", {90.f, 60.f}, GRAIN_PART, bark},
    {"brushed", {100.f, 50.f}, GRAIN_PIECE, brushed},
    {"polished", {60.f, 60.f}, GRAIN_ANY, polished},
    {"forged", {60.f, 60.f}, GRAIN_ANY, forged},
    {"cast", {60.f, 60.f}, GRAIN_ANY, cast},
    {"tarnish", {60.f, 60.f}, GRAIN_ANY, tarnish},
    {"rust", {45.f, 45.f}, GRAIN_ANY, rust},
    {"verdigris", {45.f, 45.f}, GRAIN_ANY, verdigris},
    {"leather", {60.f, 60.f}, GRAIN_PIECE, leather},
    {"suede", {40.f, 40.f}, GRAIN_ANY, suede},
    {"linen", {44.f, 44.f}, GRAIN_PIECE, linen},
    {"cotton", {32.f, 32.f}, GRAIN_PIECE, cotton},
    {"canvas", {35.f, 35.f}, GRAIN_PIECE, canvas},
    {"twill", {42.f, 42.f}, GRAIN_PIECE, twill},
    {"denim", {45.f, 45.f}, GRAIN_PIECE, denim},
    {"wool", {44.f, 44.f}, GRAIN_PIECE, wool},
    {"felt", {50.f, 50.f}, GRAIN_ANY, felt},
    {"satin", {32.f, 32.f}, GRAIN_PIECE, satin},
    {"velvet", {40.f, 40.f}, GRAIN_PIECE, velvet},
    {"knit", {50.f, 48.f}, GRAIN_PIECE, knit},
    {"rope", {80.f, 40.f}, GRAIN_PART, rope},
    {"hair", {90.f, 40.f}, GRAIN_PART, hair},
    {"skin", {40.f, 40.f}, GRAIN_ANY, skin},
    {"bone", {70.f, 45.f}, GRAIN_PART, bone},
    {"leaf", {40.f, 40.f}, GRAIN_ANY, leaf},
    {"moss", {50.f, 50.f}, GRAIN_ANY, moss},
    {"limestone", {60.f, 60.f}, GRAIN_ANY, limestone},
    {"sandstone", {50.f, 50.f}, GRAIN_ANY, sandstone},
    {"granite", {60.f, 60.f}, GRAIN_ANY, granite},
    {"marble", {60.f, 60.f}, GRAIN_ANY, marble},
    {"slate", {80.f, 60.f}, GRAIN_PART, slate},
    {"concrete", {70.f, 70.f}, GRAIN_ANY, concrete},
    {"plaster", {80.f, 60.f}, GRAIN_ANY, plaster},
    {"brick", {70.f, 60.f}, GRAIN_PART, brick},
    {"earth", {60.f, 60.f}, GRAIN_ANY, earth},
    {"clay", {80.f, 50.f}, GRAIN_ANY, clay},
    {"snow", {40.f, 40.f}, GRAIN_ANY, snow},
    {"paint", {90.f, 60.f}, GRAIN_PIECE, paint},
    {"plastic", {50.f, 50.f}, GRAIN_ANY, plastic},
    {"rubber", {50.f, 50.f}, GRAIN_ANY, rubber},
    {"wax", {50.f, 50.f}, GRAIN_ANY, wax},
    {"glaze", {50.f, 50.f}, GRAIN_ANY, glaze},
    {"dirt", {50.f, 50.f}, GRAIN_ANY, dirt},
    {"mail", {43.2f, 41.6f}, GRAIN_PIECE, mail},
    {"matted", {20.f, 20.f}, GRAIN_ANY, matted},
    {"sprayed", {60.f, 60.f}, GRAIN_ANY, sprayed},
    {"silk", {32.f, 32.f}, GRAIN_PIECE, silk},
    {"machined", {44.f, 22.f}, GRAIN_PIECE, ground},
    {"cordura", {24.f, 24.f}, GRAIN_PIECE, cordura},
    {"webbing", {24.f, 24.f}, GRAIN_PIECE, webbing},
    {"paper", {40.f, 40.f}, GRAIN_ANY, paper},
    {"loop", {24.f, 24.f}, GRAIN_ANY, loops},
};
