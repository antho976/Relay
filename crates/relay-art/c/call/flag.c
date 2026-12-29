// `f.flag(..)`: a flag on a pole, a banner that hangs, washing on a line: a sheet, a straight row of bones along it that carries it (human/grow.c,
// by_row) and a clip in which waves run down it and meet their beginning. Bones alone, so any engine plays it; nothing is let fall for it.
#include "call/figure.h"

#define IS(text, word) recipe_is(text, word)
static const double ROUND_ = 6.283185307179586;
static double radians(double d) { return d * (ROUND_ / 360.); }
static double degrees(double r) { return r * (360. / ROUND_); }
const char *const call_FLAG[14] = {"mat", "at", "size", "shape", "hang", "way", "wind", "bones", "seconds", "clip", "name", "on", "thick", "seed"};
enum { ROWS = 14, FINER = 5 };                                              // points across it, and along it from one bone to the next

typedef struct { D3 at; double wide, tall, turn, thick; bool top; Text shape; int bones; } Flag;
/// `u`: how far from where it is fixed, `v`: how far across, from its upper or its left corner, both 0 to 1.
static D3 lies(const Flag *f, double u, double v, double out) {
    double x = f->top ? (v - 0.5) * f->wide : u * f->wide, z = f->top ? -u * f->tall : -v * f->tall; const double a = radians(f->turn), side = fabs(2. * v - 1.);
    if (IS(f->shape, "pennant")) { if (f->top) x *= 1. - 0.97 * u; else z = -f->tall * (0.5 + (v - 0.5) * (1. - 0.97 * u)); }
    if (IS(f->shape, "swallowtail")) { const double cut = 1. - 0.3 * (1. - side) * u; if (f->top) z *= cut; else x *= cut; }
    return d3(f->at.c[0] + x * cos(a) - out * sin(a), f->at.c[1] + x * sin(a) + out * cos(a), f->at.c[2] + z);
}
static RShapeMesh sheet(Star *s, const Flag *f) {
    RShapeMesh o = {0}; const uint32_t n = (uint32_t)f->bones * FINER, w = n + 1;
    #define POINT(side, i, k) ((side) * w * (ROWS + 1) + (k) * w + (i))
    for (int side = 0; side < 2; side++) for (uint32_t k = 0; k <= ROWS; k++) for (uint32_t i = 0; i <= n; i++) {
        const D3 p = lies(f, (double)i / n, (double)k / (double)ROWS, (side ? 0.5 : -0.5) * f->thick);
        ADD(o.positions, v3((float)p.c[0], (float)p.c[1], (float)p.c[2]));
    }
    // Its front looks to -Y when it is not turned; hung from above it is drawn the other way round.
    #define FACE(a, b, c) do { if (f->top) ADD(o.tris, ((Tri){{a, c, b}})); else ADD(o.tris, ((Tri){{a, b, c}})); } while (0)
    #define FOUR(a, b, c, d) do { FACE(a, b, c); FACE(a, c, d); } while (0)
    for (uint32_t k = 0; k < ROWS; k++) for (uint32_t i = 0; i < n; i++) {
        FOUR(POINT(0u, i, k + 1), POINT(0u, i + 1, k + 1), POINT(0u, i + 1, k), POINT(0u, i, k));
        FOUR(POINT(1u, i, k), POINT(1u, i + 1, k), POINT(1u, i + 1, k + 1), POINT(1u, i, k + 1));
    }
    for (uint32_t i = 0; i < n; i++) { FOUR(POINT(0u, i, 0u), POINT(0u, i + 1, 0u), POINT(1u, i + 1, 0u), POINT(1u, i, 0u)); FOUR(POINT(1u, i, (uint32_t)ROWS), POINT(1u, i + 1, (uint32_t)ROWS), POINT(0u, i + 1, (uint32_t)ROWS), POINT(0u, i, (uint32_t)ROWS)); }
    for (uint32_t k = 0; k < ROWS; k++) { FOUR(POINT(0u, 0u, k), POINT(1u, 0u, k), POINT(1u, 0u, k + 1), POINT(0u, 0u, k + 1)); FOUR(POINT(1u, n, k), POINT(0u, n, k), POINT(0u, n, k + 1), POINT(1u, n, k + 1)); }
    return o;
}

typedef struct { bool top; double wind, start; int runs; } Waves;
/// How the sheet stands at `u` of the way along it, `t` from 0 to 1 of the clip: degrees round its own length, in its own plane, and out of it.
static D3 stands(const Waves *w, double u, double t) {
    const double k = sqrt(w->wind), slack = 1. - least(w->wind, 1.);
    #define RUN(waves, times, from) sin(ROUND_ * ((waves) * u - (times) * t + (from) + w->start))
    if (w->top) return d3(u * 7. * k * RUN(0.5, 1., 0.2), 0., -7. * w->wind * (1. - 0.6 * u) + (3. + 9. * u) * k * RUN(0.8, w->runs, 0.) + 3. * u * k * RUN(1.7, w->runs + 1, 0.4));
    return d3(u * 20. * k * RUN(0.9, w->runs, 0.2), u * (5. + 16. * slack + 2.5 * k * RUN(1., 1., 0.)), (0.4 + 0.6 * u) * k * (32. * RUN(1.3, w->runs, 0.) + 10. * RUN(2.3, w->runs + 1, 0.28)));
    #undef RUN
}
/// Such a turn about the axes of a flag that lies along +X (hung: down), as turns about the model's, for a flag that is turned by `way`.
static D3 as_model(const Flag *f, D3 by) {
    const Xf own = f->top ? xf_at(d3(0., 0., 0.), d3(by.c[2], by.c[1], by.c[0])) : xf_at(d3(0., 0., 0.), by), to = xf_at(d3(0., 0., 0.), d3(0., 0., f->turn)), from = xf_at(d3(0., 0., 0.), d3(0., 0., -f->turn)), half = xf_after(&own, &from), all = xf_after(&to, &half);
    const double (*m)[4] = all.m;
    return d3(degrees(atan2(m[2][1], m[2][2])), degrees(-asin(within(m[2][0], -1., 1.))), degrees(atan2(m[1][0], m[0][0])));
}

void call_flag(RFigureRecipe *f, Bound *b, RSpan at) {
    static const char *const SHAPES[] = {"plain", "pennant", "swallowtail"}, *const HANGS_[] = {"side", "top"};
    Star *s = b->s; Flag o = {.at = three(b, "at", d3(0., 0., 2.)), .turn = real(b, "way", 0.), .thick = real(b, "thick", 0.004), .shape = text(b, "shape", "plain")};
    const Text mat = text(b, "mat", ""), hang = text(b, "hang", "side"), clip = text(b, "clip", "Wave"), name = text(b, "name", "flag"), on = text(b, "on", "root"); D2 size = {{1.5, 1.}};
    if (has(b, "size") && !BAD) size = vec2(s, got(b, "size"), "flag() `size`");
    if (BAD || !WORD(o.shape, SHAPES, "flag() `shape`") || !WORD(hang, HANGS_, "flag() `hang`")) return;
    o.top = IS(hang, "top"); o.wide = size.c[0]; o.tall = size.c[1]; o.bones = (int)count(b, "bones", 9, 3);
    Waves w = {.top = o.top, .wind = real(b, "wind", 1.), .start = fmod((double)count(b, "seed", 1, 0) * 0.618, 1.)}; RRealOpt seconds = maybe(b, "seconds");
    if (BAD) return;
    if (!among(o.wide, 0.05, 40.) || !among(o.tall, 0.05, 40.)) { star_fail(s, "flag() `size` is (wide, high) in metres, 0.05 to 40, not (%g, %g)", o.wide, o.tall); return; }
    if (!among(w.wind, 0.1, 3.)) { star_fail(s, "flag() `wind` is 0.1 (it stirs) to 3 (a gale), 1 a breeze, not %g", w.wind); return; }
    if (o.bones > 24) { star_fail(s, "flag() `bones` is 3 to 24, not %i", (int64_t)o.bones); return; }
    if (!among(o.thick, 0.0005, 0.05)) { star_fail(s, "flag() `thick` is in metres, 0.0005 to 0.05, not %g", o.thick); return; }
    if (seconds.is && !among(seconds.v, 0.3, 30.)) { star_fail(s, "flag() `seconds` is 0.3 to 30, not %g", seconds.v); return; }
    // The bones, from where it is fixed.
    if (!f->bones.n && !f->human && !f->beast && !f->base) ADD(f->bones, (RBoneRecipe){.name = recipe_words("root"), .at = {.is = SPOT_AT}, .span = at});
    for (size_t i = 0; i < f->bones.n; i++) if (recipe_alike(f->bones.p[i].name, SAY("%.*s_01", TX(name)))) { star_fail(s, "flag(): %t has a flag of the name %q already; say name=\"flag2\"", f->name, name); return; }
    // In the middle of a plain one, whatever is cut out of it
    Flag plain = o; plain.shape = T("plain");
    for (int i = 0; i < o.bones; i++) {
        const D3 p = lies(&plain, (double)i / o.bones, 0.5, 0.);
        ADD(f->bones, (RBoneRecipe){.name = SAY("%.*s_%02d", TX(name), i + 1), .parent = {true, i ? SAY("%.*s_%02d", TX(name), i) : on}, .at = {.is = SPOT_AT, .at = p}, .span = at});
    }
    ADD(f->parts, (RWorn){.part = {.shape = {.is = SHAPE_MESH, .mesh = sheet(s, &o)}, .mat = mat, .xf = xf_scale(d3(1., 1., 1.)), .uv = UV_BOX, .uvscale = 1., .span = at}, .bone = {true, T("auto")}});
    if (!clip.n) return;
    // One clip for all that waves: another flag joins in, as long as the first.
    RClipRecipe *c = NULL;
    for (size_t i = 0; i < f->clips.n; i++) if (recipe_alike(f->clips.p[i].name, clip)) c = &f->clips.p[i];
    if (!c) { ADD(f->clips, (RClipRecipe){.name = clip, .seconds = {true, seconds.is ? seconds.v : o.top ? 4. : 2.}, .fps = 30., .looped = true, .span = at}); c = &f->clips.p[f->clips.n - 1]; }
    // A long flag's waves are slower, a gale's faster.
    const double lasts = c->seconds.is ? c->seconds.v : 2., long_ = o.top ? o.tall : o.wide;
    w.runs = (int)within(round(lasts * (o.top ? 0.4 : 1.) * sqrt(w.wind) / sqrt(most(long_ / 1.5, 0.3))), 1., 60.);
    const int steps = 10 * (w.runs + 1);
    for (int i = 0; i < o.bones; i++) {
        RActKey key = {.bone = SAY("%.*s_%02d", TX(name), i + 1)};
        for (int k = 0; k <= steps; k++) {
            const double t = (double)(k % steps) / steps; D3 now = stands(&w, (double)i / (o.bones - 1), t); const D3 up = i ? stands(&w, (double)(i - 1) / (o.bones - 1), t) : d3(0., 0., 0.);
            for (int x = 0; x < 3; x++) now.c[x] -= up.c[x];
            ADD(key.keys, (RKeyAt){.t = lasts * k / steps, .rot = {true, as_model(&o, now)}, .ease = EASE_LINEAR});
        }
        ADD(c->acts, ((RActNoSpan){.a = {.is = ACT_KEY, .key = key}, .b = {at}}));
    }
}
