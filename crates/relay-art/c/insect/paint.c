// What an insect is painted with: horn that shines or is dull, its markings by the plates they lie on, wings with veins, eyes of many facets.
#include "insect/insect.h"
#include "stuff/made.h"

const char *const insect_PATTERNS[8] = {"plain", "bands", "stripes", "spots", "saddle", "leaf", "hourglass", "eyes"};
static D3 shade(D3 c, double by) { return d3(within(c.c[0] * by, 0., 1.), within(c.c[1] * by, 0., 1.), within(c.c[2] * by, 0., 1.)); }
static D3 warm(D3 c, double by) { return d3(within(c.c[0] * by * 1.12, 0., 1.), within(c.c[1] * by, 0., 1.), within(c.c[2] * by * 0.84, 0., 1.)); }
bool insect_clear(const InsectKind *k) { return k->is != IS_MOTH && k->is != IS_BUTTERFLY; }

typedef struct { Mem *m; const RInsect *r; const InsectKind *k; const InsectBuilt *b; const InsectCoat *c; double s; } Pot;       // s: metres its body is long
static RField noise_of(const Pot *p, RPatternKind kind, double share, double rough, double warp, uint32_t which) { RPattern n = made_pattern(kind, share * p->s); n.octaves = 0; n.rough = rough; n.warp = warp; n.seed = p->c->seed * 97u + which; return made_noise(n); }
#define FBM(share, rough, which) noise_of(p, PATTERN_KIND_FBM, share, rough, 0.3, which)
#define OFF(f) PLUS(f, NUM(-0.5))
#define ALONG MARKED("insect.along")
#define ACROSS MARKED("insect.across")
#define PLATE MARKED("insect.ring")
#define Z_AXIS ((RField){.is = FIELD_AXIS, .axis = 2})
#define GAZE ((RField){.is = FIELD_FACING, .facing = {{0., -0.93, 0.35}}})
#define Y_AXIS ((RField){.is = FIELD_AXIS, .axis = 1})
#define UPWARD ((RField){.is = FIELD_FACING, .facing = {{0., 0., 1.}}})
#define LAYER(...) PUSH(m, *v, ((RLayer){__VA_ARGS__}))
/// 1 within `w` of `at`, gone at twice that.
static RField line_at(Mem *m, RField f, double at, double w) { return UPTO(TIMES(STEPS(f, at - w * 2., at - w * 0.7), STEPS(f, at + w * 2., at + w * 0.7)), 1.); }

/// Horn: tones over tones, rubbed where it stands out, dark where plates end, dull in its hollows.
static void horn(const Pot *p, RLayers *v, D3 c, double shine, uint32_t which, double grain) {
    Mem *m = p->m; const double s = p->s, rough = 0.66 - 0.50 * shine; double metal = p->k->is == IS_BUTTERFLY || p->k->is == IS_MOTH ? 0. : p->c->metal;       // of those only the wings are of metal
    RField tone = PLUS(PLUS(PLUS(NUM(0.44), BY(OFF(FBM(0.34, 0.55, which)), 0.55)), BY(OFF(FBM(0.045, 0.66, which + 1)), 0.45)), BY(OFF(FBM(0.008, 0.6, which + 2)), 0.20));
    // Darker along the ridge of its back, paler to its sides.
    tone = PLUS(tone, BY(OFF(STEPS(ACROSS, 0.05, 0.62)), 0.22));
    // Its fine relief: a net of cells no larger than a pore, over dents.
    RField net = noise_of(p, PATTERN_KIND_CELLS, 0.0085 * grain, 0.5, 0.25, which + 3), dents = FBM(0.05, 0.6, which + 4);
    LAYER(.color = RAMP(tone, warm(c, 0.46), warm(c, 0.72), c, shade(c, 1.20), shade(c, 1.55)), .rough = MAYBE(PLUS(PLUS(NUM(rough), BY(OFF(FBM(0.07, 0.65, which + 5)), 0.26)), BY(net, 0.06))), .metal = MAYBE(NUM(metal * 0.85)),
        .height = MAYBE(PLUS(BY(net, -0.00042 * s * grain), BY(dents, 0.0013 * s))));
    if (metal > 0.) {
        // As a jewel beetle: one colour on what looks up, another on what turns away.
        RField way = PLUS(BY(UPWARD, 0.5), PLUS(NUM(0.5), BY(OFF(FBM(0.4, 0.5, which + 6)), 0.30))); D3 turned = d3(c.c[2] * 0.8 + 0.05, c.c[0] * 0.6 + c.c[1] * 0.3, c.c[1] * 0.9 + 0.08);
        LAYER(.color = RAMP(way, shade(turned, 0.9), made_to(turned, c, 0.45), shade(c, 1.25), made_to(shade(c, 1.4), d3(0.55, 0.42, 0.10), 0.35)), .mask = MAYBE(NUM(metal * 0.75)));
    }
}
/// Pale where it is rubbed, dark in what no light reaches, dust on what lies flat.
static void lived(const Pot *p, RLayers *v, D3 c, uint32_t which) {
    Mem *m = p->m; const double s = p->s, wear = p->c->wear, dirt = p->c->dirt; RField edge = {.is = FIELD_EDGE, .edge = 0.006 * s}, ao = {.is = FIELD_AO, .ao = 0.05 * s}, cavity = {.is = FIELD_CAVITY, .cavity = 0.012 * s};
    LAYER(.color = ONE(made_to(shade(c, 1.7), d3(0.36, 0.29, 0.20), 0.30)), .rough = MAYBE(NUM(0.55)), .mask = MAYBE(BY(STEPS(PLUS(edge, BY(OFF(FBM(0.03, 0.72, which)), 0.8)), 0.42, 0.95), least(0.15 + 0.9 * wear, 0.85))));
    LAYER(.color = ONE(made_hex("#17100b")), .rough = MAYBE(NUM(0.80)), .metal = MAYBE(NUM(0.)), .mask = MAYBE(BY(STEPS(PLUS(MOST(BY(STEPS(TURNED(ao), 0.20, 0.85), 0.9), BY(cavity, 0.8)), BY(OFF(FBM(0.03, 0.66, which + 1)), 0.5)), 0.30, 0.95), 0.72)));
    if (dirt > 0.) LAYER(.color = RAMP(FBM(0.02, 0.6, which + 2), made_hex("#5f4c36"), made_hex("#8d7756")), .rough = MAYBE(NUM(0.92)), .metal = MAYBE(NUM(0.)), .mask = MAYBE(BY(TIMES(STEPS(UPWARD, 0.2, 0.9), STEPS(FBM(0.09, 0.68, which + 3), 0.46, 0.74)), 0.60 * dirt)));
}
static void shining(const Pot *p, RLayers *v, RField where) { Mem *m = p->m; if (p->c->has_glow) LAYER(.color = ONE(shade(p->c->glow, 0.8)), .glow = ONE(p->c->glow), .rough = MAYBE(NUM(0.4)), .mask = MAYBE(where)); }

/// Its markings on the plates of its body.
static void marked(const Pot *p, RLayers *v, D3 c) {
    Mem *m = p->m; const char *w = p->c->pattern; const double s = p->s, rough = 0.62 - 0.48 * p->c->shine; RField ragged = OFF(FBM(0.03, 0.62, 30)); D3 dark = shade(c, 0.8), light = shade(c, 1.15);
    RField behind = STEPS(Y_AXIS, 0.005 * s, 0.03 * s), where = NUM(0.); bool any = true;
    if (p->k->is == IS_DRAGONFLY) behind = STEPS(Y_AXIS, -0.07 * s, -0.05 * s);
    if (!strcmp(w, "bands")) {
        // Each plate ends in a band; a wasp's dips to a point in its middle.
        RField dip = BY(line_at(m, ACROSS, 0., 0.07), p->k->is == IS_WASP ? -0.24 : 0.);
        where = TIMES(STEPS(PLUS(PLUS(ALONG, dip), BY(ragged, 0.10)), 0.50, 0.57), behind);
        if (p->k->is == IS_WASP) where = MOST(where, TIMES(STEPS(Y_AXIS, -0.300 * s, -0.306 * s), STEPS(Z_AXIS, p->b->high * 1.10, p->b->high * 1.16)));
    } else if (!strcmp(w, "stripes")) {
        // Along its back, and gone where its sides begin; a fly has them on its fore part, and a dust of them behind.
        where = TIMES(STEPS(WAVES(PLUS(ACROSS, BY(ragged, 0.03)), 0.155), 0.50, 0.68), STEPS(PLUS(ACROSS, BY(ragged, 0.10)), 0.52, 0.36));
        if (p->k->is == IS_FLY) where = TIMES(TIMES(where, STEPS(Y_AXIS, -0.315 * s, -0.290 * s)), PLUS(NUM(0.10), BY(STEPS(Y_AXIS, 0.030 * s, 0.010 * s), 0.55)));
    }
    else if (!strcmp(w, "spots")) { RPattern n = made_pattern(PATTERN_KIND_SPOTS, (p->k->is == IS_CRAB ? 0.040 : 0.085) * s); n.seed = p->c->seed * 13u + 5; n.share = 0.75; if (p->k->is == IS_CRAB) { dark = made_to(p->c->color, c, 0.35); light = made_to(p->c->color, c, 0.75); } where = TIMES(STEPS(PLUS(made_noise(n), BY(ragged, 0.25)), 0.32, 0.46), STEPS(ACROSS, 0.62, 0.46)); }
    else if (!strcmp(w, "saddle")) where = STEPS(PLUS(PLUS(FBM(0.16, 0.6, 31), BY(line_at(m, ACROSS, 0., 0.10), 0.18)), BY(STEPS(ALONG, 0.75, 1.), 0.14)), 0.56, 0.66);
    else if (!strcmp(w, "leaf")) {
        // A leaf along the back with a toothed edge, light about it and a pale line down its middle.
        RField teeth = BY(OFF(WAVES(ALONG, 0.125)), 0.055), edge = PLUS(PLUS(ACROSS, teeth), PLUS(BY(ragged, 0.03), BY(ALONG, 0.06))); RField back = STEPS(Y_AXIS, -0.03 * s, 0.0);
        LAYER(.color = RAMP(FBM(0.03, 0.66, 33), shade(p->c->second, 0.75), p->c->second, shade(p->c->second, 1.2)), .rough = MAYBE(NUM(rough + 0.1)), .mask = MAYBE(BY(TIMES(back, STEPS(edge, 0.235, 0.27)), 0.80)));
        LAYER(.color = ONE(shade(c, 0.45)), .mask = MAYBE(BY(TIMES(back, line_at(m, edge, 0.245, 0.013)), 0.9)));
        where = TIMES(back, TIMES(line_at(m, PLUS(ACROSS, BY(OFF(WAVES(ALONG, 0.125)), 0.02)), 0., 0.022), STEPS(ALONG, 0.92, 0.80))); dark = shade(p->c->second, 1.1); light = shade(p->c->second, 1.5);
    } else if (!strcmp(w, "hourglass")) {
        // Two triangles tip to tip, on its back and larger under it.
        RField off = MOST(BY(PLUS(ALONG, NUM(-0.55)), 1.), BY(PLUS(ALONG, NUM(-0.55)), -1.)), belly = TURNED(ACROSS);
        where = TIMES(STEPS(Y_AXIS, -0.03 * s, 0.), MOST(TIMES(STEPS(PLUS(PLUS(belly, BY(off, -0.75)), BY(ragged, 0.02)), 0.055, 0.045), STEPS(off, 0.16, 0.15)), TIMES(STEPS(PLUS(PLUS(ACROSS, BY(off, -0.45)), BY(ragged, 0.02)), 0.040, 0.030), STEPS(off, 0.10, 0.09))));
    } else any = false;
    if (any) LAYER(.color = RAMP(FBM(0.05, 0.62, 32), dark, light), .rough = MAYBE(PLUS(NUM(rough), BY(OFF(FBM(0.05, 0.6, 34)), 0.2))), .mask = MAYBE(where));
}
/// The hind rim of each plate, thin and dark, and what glows between them.
static void rimmed(const Pot *p, RLayers *v, D3 c) {
    Mem *m = p->m; RField last = STEPS(PLUS(ALONG, BY(OFF(FBM(0.02, 0.6, 40)), 0.04)), 0.925, 0.985);
    LAYER(.color = ONE(shade(c, 0.35)), .mask = MAYBE(BY(last, 0.62)));
    shining(p, v, TIMES(STEPS(ALONG, 0.965, 0.995), STEPS(Y_AXIS, 0., 0.02 * p->s)));
}

static RMat wing(const Pot *p) {
    Mem *m = p->m; RLayers all = {0}, *v = &all; const double s = p->s; const InsectKind *k = p->k; const char *w = p->c->pattern;
    // Veins run from the root to the edge, closer to its front; between them a net, wide on a bee and fine on a dragonfly.
    int many = k->is == IS_DRAGONFLY || k->is == IS_LOCUST || k->is == IS_MANTIS ? 9 : k->is == IS_BUTTERFLY || k->is == IS_MOTH ? 8 : 6;
    RField across = PLUS(PLUS(ACROSS, BY(OFF(FBM(0.22, 0.4, 50)), 0.055)), BY(POWER(ALONG, 2.), 0.02)), long_ = STEPS(WAVES(across, 1. / many), 0.955, 0.995), front = MOST(STEPS(ACROSS, 0.055, 0.02), MOST(STEPS(ACROSS, 0.968, 0.988), STEPS(ALONG, 0.985, 0.995)));
    if (!insect_clear(k)) {
        // Scales laid as tiles, dusted over one another.
        RField tone = PLUS(PLUS(NUM(0.5), BY(OFF(FBM(0.12, 0.6, 51)), 0.9)), BY(OFF(noise_of(p, PATTERN_KIND_CELLS, 0.006, 0.5, 0., 52)), 0.35)), rim = MOST(MOST(STEPS(PLUS(ALONG, BY(OFF(WAVES(ACROSS, 0.125)), 0.03)), 0.80, 0.85), STEPS(ACROSS, 0.90, 0.94)), BY(STEPS(ACROSS, 0.06, 0.03), 0.8));
        D3 c = p->c->color, d = p->c->second;
        LAYER(.color = RAMP(tone, warm(c, 0.55), warm(c, 0.85), c, shade(c, 1.35)), .rough = MAYBE(NUM(0.62)), .metal = MAYBE(NUM(p->c->metal * 0.6)), .height = MAYBE(PLUS(BY(long_, 0.0011 * s), BY(noise_of(p, PATTERN_KIND_CELLS, 0.005, 0.5, 0., 53), -0.0002 * s))));
        LAYER(.color = ONE(warm(c, 0.42)), .mask = MAYBE(BY(STEPS(PLUS(ALONG, BY(OFF(FBM(0.05, 0.6, 54)), 0.12)), 0.30, 0.02), 0.6)));
        if (k->is == IS_MOTH) {
            // Lines across it that wave, dark on one side and light on the other.
            for (int i = 0; i < 2; i++) {
                RField at = PLUS(PLUS(ALONG, BY(OFF(WAVES(ACROSS, i ? 0.21 : 0.17)), 0.05)), BY(OFF(FBM(0.06, 0.6, 55u + (uint32_t)i)), 0.05)); double x = i ? 0.76 : 0.34;
                LAYER(.color = ONE(warm(c, 0.30)), .mask = MAYBE(BY(line_at(m, at, x, 0.014), 0.85))); LAYER(.color = ONE(d), .mask = MAYBE(BY(line_at(m, at, x + 0.036, 0.016), 0.8)));
            }
            LAYER(.color = ONE(made_to(d, c, 0.35)), .mask = MAYBE(BY(STEPS(PLUS(ALONG, BY(OFF(FBM(0.04, 0.6, 57)), 0.08)), 0.90, 0.97), 0.7)));
        } else {
            LAYER(.color = ONE(d), .rough = MAYBE(NUM(0.7)), .mask = MAYBE(MOST(STEPS(WAVES(across, 1. / many), 0.86, 0.95), rim)));
            RPattern n = made_pattern(PATTERN_KIND_SPOTS, 0.030 * s); n.seed = 7; n.share = 0.95;
            LAYER(.color = ONE(d3(0.86, 0.82, 0.72)), .mask = MAYBE(TIMES(STEPS(made_noise(n), 0.42, 0.52), TIMES(rim, STEPS(ACROSS, 0.08, 0.12)))));
        }
        if (!strcmp(w, "eyes")) for (size_t i = 0; i < p->b->spots.n; i++) {
            V3 a = p->b->spots.p[i]; double r = (double)p->b->spot_r.p[i]; RField ball = {.is = FIELD_BALL, .ball = {d3((double)a.c[0], (double)a.c[1], (double)a.c[2]), d3(r, r, r)}}; ball = PLUS(ball, BY(OFF(FBM(0.03, 0.6, 58)), 0.10));
            // Of two wings that lie over each other each has its own.
            RField on = i % 2 ? STEPS(PLATE, 0.4, 0.6) : STEPS(PLATE, 0.6, 0.4);
            const struct { double at; D3 c; } RINGS_[5] = {{1.00, warm(c, 0.22)}, {0.82, d}, {0.60, made_hex("#2b2a52")}, {0.44, made_hex("#0b0809")}, {0.13, made_hex("#e8e2d4")}};
            for (int j = 0; j < 5; j++) LAYER(.color = ONE(RINGS_[j].c), .rough = MAYBE(NUM(0.6)), .mask = MAYBE(TIMES(on, STEPS(ball, RINGS_[j].at, RINGS_[j].at - 0.05))));
        }
        shining(p, v, BY(STEPS(WAVES(across, 1. / many), 0.90, 0.98), 0.9));
        return (RMat){all};
    }
    RField net = k->is == IS_DRAGONFLY || k->is == IS_LOCUST || k->is == IS_MANTIS ? STEPS(noise_of(p, PATTERN_KIND_CRACKS, 0.024, 0.5, 0.1, 59), 0.13, 0.05) : TIMES(STEPS(noise_of(p, PATTERN_KIND_CRACKS, 0.17, 0.5, 0.15, 59), 0.032, 0.012), STEPS(ALONG, 0.86, 0.80));
    RField veins = UPTO(MOST(MOST(long_, BY(net, 0.9)), front), 1.);
    // A skin with the colours of oil in it, hardly there; veins that are.
    LAYER(.color = RAMP(PLUS(FBM(0.16, 0.45, 60), BY(ACROSS, 0.25)), made_hex("#b9c4b4"), made_hex("#cdbfa6"), made_hex("#c4a9b8"), made_hex("#a9b9cc"), made_hex("#c6cdb0")), .rough = MAYBE(NUM(0.14)), .metal = MAYBE(NUM(0.)),
        .height = MAYBE(PLUS(BY(veins, 0.0016 * s), BY(FBM(0.03, 0.5, 61), 0.0010 * s))), .alpha = MAYBE(PLUS(PLUS(NUM(k->is == IS_WASP ? 0.34 : 0.15), BY(OFF(FBM(0.1, 0.5, 62)), 0.10)), PLUS(BY(veins, 0.72), BY(STEPS(ALONG, 0.14, 0.02), 0.4)))));
    LAYER(.color = ONE(k->is == IS_WASP ? made_hex("#4a2a12") : made_hex("#2a1d14")), .rough = MAYBE(NUM(0.45)), .metal = MAYBE(NUM(0.)), .mask = MAYBE(veins));
    // The dark cell at the front of a dragonfly's wing, near its tip.
    if (k->is == IS_DRAGONFLY) LAYER(.color = ONE(made_hex("#3a1f10")), .alpha = MAYBE(NUM(0.92)), .metal = MAYBE(NUM(0.)), .mask = MAYBE(TIMES(TIMES(STEPS(ALONG, 0.79, 0.80), STEPS(ALONG, 0.885, 0.875)), STEPS(ACROSS, 0.15, 0.13))));
    shining(p, v, veins);
    return (RMat){all};
}

/// Leather of a wing that is no longer flown with: veins that stand out, a net between, thinner to its hind edge.
static RMat leaf_case(const Pot *p) {
    Mem *m = p->m; RLayers all = {0}, *v = &all; const double s = p->s; D3 c = p->c->color;
    RField across = PLUS(ACROSS, BY(OFF(FBM(0.2, 0.4, 70)), 0.05)), veins = MOST(STEPS(WAVES(across, 1. / 8.), 0.90, 0.99), BY(STEPS(noise_of(p, PATTERN_KIND_CRACKS, 0.020, 0.5, 0.1, 71), 0.16, 0.05), 0.55));
    horn(p, v, c, p->c->shine * 0.7, 72, 1.);
    LAYER(.color = ONE(made_to(shade(c, 1.35), d3(0.55, 0.50, 0.30), 0.3)), .height = MAYBE(NUM(0.0014 * s)), .fill = 0.2, .mask = MAYBE(BY(veins, 0.7)));
    if (!strcmp(p->c->pattern, "saddle") || !strcmp(p->c->pattern, "spots")) LAYER(.color = ONE(p->c->second), .mask = MAYBE(BY(STEPS(PLUS(FBM(0.07, 0.62, 73), BY(OFF(STEPS(ACROSS, 0.2, 0.7)), 0.08)), 0.56, 0.62), 0.85)));
    LAYER(.color = ONE(shade(c, 0.6)), .mask = MAYBE(BY(STEPS(ACROSS, 0.06, 0.02), 0.6)));
    lived(p, v, c, 75);
    return (RMat){all};
}

static RMat eye(const Pot *p) {
    Mem *m = p->m; RLayers all = {0}, *v = &all; const double s = p->s; D3 c = p->c->eyes; InsectIs is = p->k->is; bool many = p->k->legs < 4 || is == IS_CRAB;
    // Facets of a size with the eye, too small to be counted; a spider's eyes are single and polished.
    RField net = noise_of(p, PATTERN_KIND_CELLS, 0.0062, 0.5, 0., 80), up = PLUS(NUM(0.5), BY(UPWARD, 0.5));
    if (many) LAYER(.color = RAMP(PLUS(up, BY(OFF(FBM(0.04, 0.5, 81)), 0.3)), shade(c, 0.35), shade(c, 0.8), shade(c, 1.2)), .rough = MAYBE(PLUS(NUM(0.14), BY(net, 0.16))), .metal = MAYBE(NUM(is == IS_FLY || is == IS_DRAGONFLY ? 0.25 : 0.10)), .height = MAYBE(BY(net, -0.0007 * s)));
    else LAYER(.color = ONE(c), .rough = MAYBE(NUM(0.05)), .metal = MAYBE(NUM(0.)));
    // The dark spot in a mantis's eye that seems to follow who looks at it.
    if (is == IS_MANTIS) LAYER(.color = ONE(d3(0.02, 0.015, 0.01)), .mask = MAYBE(BY(STEPS(GAZE, 0.90, 0.965), 0.9)));
    if (p->c->has_glow) shining(p, v, NUM(1.));
    return (RMat){all};
}

RTexture insect_texture(Mem *m, const RInsect *r, const InsectBuilt *b, const InsectCoat *c, RSpan span) {
    const Pot pot = {m, r, insect_of_kind(r), b, c, r->long_}, *p = &pot; RTextMats mats = {0}; const InsectIs is = pot.k->is; bool there[INSECT_STUFFS] = {0}; const double s = r->long_;
    for (size_t i = 0; i < b->parts.n; i++) SPOT(there, b->parts.p[i].stuff) = true;
#define MAT(what, ...) if (there[what]) PUSH(m, mats, ((RTextMat){recipe_words(insect_stuff_name(what)), __VA_ARGS__}))
    RLayers shell = {0}, *v = &shell; D3 body = c->color, dark = made_hex("#120c09");
    // Bees and wasps are dark, and banded with their colour; the others are of it, and marked with the other.
    bool turned = is == IS_BEE || is == IS_WASP || is == IS_BUTTERFLY; D3 base = turned ? c->second : body, mark = turned ? body : c->second;
    horn(p, v, base, c->shine, 1, 1.); marked(p, v, mark); rimmed(p, v, base); lived(p, v, base, 20);
    if (is == IS_WASP) {
        // Its face is of its colour too.
        RField face = TIMES(STEPS(Y_AXIS, -0.330 * s, -0.350 * s), STEPS(Z_AXIS, b->high * 1.28, b->high * 1.18)); LAYER(.color = RAMP(FBM(0.03, 0.6, 21), shade(body, 0.8), shade(body, 1.1)), .rough = MAYBE(NUM(0.4)), .mask = MAYBE(BY(face, 0.95)));
    }
    if (is == IS_BEETLE && !strcmp(c->pattern, "spots")) {
        // A ladybird's fore part and head are of its other colour, with a pale patch to either side.
        LAYER(.color = RAMP(FBM(0.05, 0.6, 23), shade(c->second, 0.8), shade(c->second, 1.3)));
        for (int i = 0; i < 2; i++) {
            RField ball = {.is = FIELD_BALL, .ball = {d3((i ? -0.175 : 0.175) * s, -0.268 * s, b->high + 0.075 * s), d3(0.062 * s, 0.066 * s, 0.085 * s)}};
            LAYER(.color = RAMP(FBM(0.03, 0.6, 24), d3(0.62, 0.56, 0.42), d3(0.80, 0.75, 0.62)), .mask = MAYBE(STEPS(PLUS(ball, BY(OFF(FBM(0.05, 0.5, 22)), 0.15)), 1., 0.93)));
        }
        lived(p, v, c->second, 20);
    }
    MAT(INSECT_SHELL, {shell});
    if (there[INSECT_CASE]) {
        if (is == IS_BEETLE) {
            RLayers o = {0}; v = &o; horn(p, v, body, c->shine, 5, 1.2);
            if (!strcmp(c->pattern, "spots")) {
                // Round ones, the same on both sides, as a ladybird's.
                static const double AT_[4][3] = {{0.105, 0.030, 0.062}, {0.165, 0.190, 0.058}, {0.070, 0.225, 0.055}, {0.110, 0.365, 0.048}};
                for (int i = 0; i < 8; i++) { const double *a = AT_[i / 2]; double x = a[0] * (i % 2 ? -1. : 1.) * s, h = b->high + 0.178 * s * sqrt(most(1. - a[0] * a[0] / 0.0605, 0.1)); RField ball = {.is = FIELD_BALL, .ball = {d3(x, a[1] * s, h * 0.97), d3(a[2] * s, a[2] * s, a[2] * s * 1.6)}}; LAYER(.color = ONE(c->second), .mask = MAYBE(STEPS(ball, 1.0, 0.94))); }
            } else if (strcmp(c->pattern, "plain") != 0) marked(p, v, c->second);
            RLayers *was = v; LAYER(.color = ONE(shade(body, 0.35)), .mask = MAYBE(BY(MOST(STEPS(ACROSS, 0.022, 0.006), STEPS(ACROSS, 0.525, 0.55)), 0.7))); lived(p, was, body, 25);
            MAT(INSECT_CASE, {o});
        } else MAT(INSECT_CASE, leaf_case(p));
    }
    if (there[INSECT_LIMB]) {
        RLayers o = {0}; v = &o; horn(p, v, c->limbs, c->shine * 0.85, 8, 0.8);
        // Darker at each joint; a spider's legs are ringed.
        LAYER(.color = ONE(shade(c->limbs, 0.45)), .mask = MAYBE(BY(MOST(STEPS(ALONG, 0.12, 0.03), STEPS(ALONG, 0.90, 0.98)), 0.75)));
        if (is == IS_SPIDER || is == IS_LOCUST || !strcmp(c->pattern, "bands")) if (!turned && strcmp(c->pattern, "hourglass") != 0) LAYER(.color = RAMP(FBM(0.03, 0.6, 41), shade(c->second, 0.8), shade(c->second, 1.15)), .mask = MAYBE(BY(TIMES(STEPS(PLUS(WAVES(ALONG, 0.46), BY(OFF(FBM(0.012, 0.66, 42)), 0.5)), 0.52, 0.66), STEPS(PLATE, 0.99, 0.9)), 0.85)));
        if (is == IS_TARANTULA) LAYER(.color = ONE(c->second), .mask = MAYBE(BY(TIMES(line_at(m, ACROSS, 0.09, 0.035), TIMES(STEPS(ALONG, 0.15, 0.3), STEPS(ALONG, 0.95, 0.8))), 0.55)));
        lived(p, v, c->limbs, 44); MAT(INSECT_LIMB, {o});
    }
    if (there[INSECT_UNDER]) { RLayers o = {0}; v = &o; D3 u = is == IS_MANTIS || is == IS_LOCUST || is == IS_CRAB ? made_to(body, c->second, 0.55) : made_to(body, dark, 0.55); horn(p, v, u, c->shine * 0.6, 11, 1.); if (is == IS_LOCUST) marked(p, v, shade(c->second, 0.9)); rimmed(p, v, u); lived(p, v, u, 46); MAT(INSECT_UNDER, {o}); }
    if (there[INSECT_FUZZ]) {
        // Under its hair the skin is seen at the roots, of the hair's own colour and darker.
        RLayers o = {0}; v = &o; D3 u = is == IS_BUTTERFLY ? c->second : body; horn(p, v, shade(u, 0.62), 0.15, 14, 1.); if (is == IS_SPIDER || is == IS_TARANTULA) marked(p, v, c->second); if (is == IS_BEE) { marked(p, v, dark); }
        lived(p, v, shade(u, 0.7), 48); MAT(INSECT_FUZZ, {o});
    }
    MAT(INSECT_WING, wing(p));
    if (there[INSECT_CLAW]) {
        RLayers o = {0}; v = &o; D3 nail = made_to(made_dim(c->limbs, 0.35), dark, 0.6);
        // Black at the point and red where it is thin.
        LAYER(.color = RAMP(PLUS(ALONG, BY(OFF(FBM(0.03, 0.6, 16)), 0.4)), made_to(nail, c->limbs, 0.45), nail, shade(nail, 0.5)), .rough = MAYBE(PLUS(NUM(0.24), BY(FBM(0.02, 0.6, 17), 0.16))), .metal = MAYBE(NUM(0.)), .height = MAYBE(BY(noise_of(p, PATTERN_KIND_FIBRES, 0.008, 0.5, 0., 18), 0.0004 * s)));
        lived(p, v, nail, 50); MAT(INSECT_CLAW, {o});
    }
    if (there[INSECT_JOINT]) { RLayers o = {0}; v = &o; horn(p, v, made_to(c->limbs, d3(0.30, 0.24, 0.17), 0.4), 0.2, 19, 0.7); MAT(INSECT_JOINT, {o}); }
    if (there[INSECT_BRISTLE]) {
        // Dark in the depth of it, pale at the tips, and banded as the skin it stands on.
        RLayers o = {0}; v = &o; bool eight = is == IS_SPIDER || is == IS_TARANTULA; D3 u = is == IS_BUTTERFLY ? c->second : body, tip = made_to(shade(u, eight ? 2.4 : 1.35), eight ? d3(0.42, 0.30, 0.20) : d3(0.85, 0.66, 0.38), eight ? 0.35 : 0.25);
        LAYER(.color = RAMP(PLUS(PLATE, BY(OFF(FBM(0.02, 0.6, 90)), 0.5)), shade(u, 0.40), shade(u, 0.85), tip), .rough = MAYBE(NUM(0.62)), .metal = MAYBE(NUM(0.)));
        if (is == IS_SPIDER) marked(p, v, c->second);
        if (is == IS_BEE) marked(p, v, dark);
        if (eight) LAYER(.color = RAMP(PLUS(PLATE, BY(OFF(FBM(0.02, 0.6, 91)), 0.4)), shade(c->limbs, 0.6), c->limbs, is == IS_TARANTULA ? made_to(c->second, tip, 0.3) : tip), .mask = MAYBE(STEPS(ACROSS, 1.4, 1.6)));
        MAT(INSECT_BRISTLE, {o});
    }
    MAT(INSECT_EYE, eye(p));
#undef MAT
    uint32_t px = c->size ? c->size : 2048;
    RTexture t = {.mats = mats, .size = px, .margin = px / 512 > 2 ? px / 512 : 2, .grain = 1., .green = GREEN_UNREAL, .out = TEX_OUT_GLB, .span = span};
    PUSH(m, t.dense, ((RTextReal){T("Eye"), 1.8})); PUSH(m, t.dense, ((RTextReal){T("Under"), 0.7}));
    return t;
}
RStuffs insect_stuffs(Mem *m, const RInsect *r, const InsectBuilt *b, RSpan span) {
    RStuffs all = {0};
#define REAL(x) ((RRealOpt){true, x})
    // Its picture says how much of it is there; one side is drawn, for it is a thin body and not a sheet.
    if (insect_clear(insect_of_kind(r)) && r->wings > 0.) PUSH(m, all, ((RStuff){.name = T("Wing"), .rough = REAL(0.16), .metal = REAL(0.), .sheer = 0.02, .two_sided = {true, false}, .span = span}));
#undef REAL
    // A hair is one face, seen from both its sides.
    for (size_t i = 0; i < b->parts.n; i++) if (b->parts.p[i].stuff == INSECT_BRISTLE) { PUSH(m, all, ((RStuff){.name = T("Bristle"), .two_sided = {true, true}, .span = span})); break; }
    return all;
}
const char *insect_plain(const char *n) { return !strcmp(n, "Eye") || !strcmp(n, "Claw") ? "bakelite" : !strcmp(n, "Wing") ? "leather" : !strcmp(n, "Fuzz") || !strcmp(n, "Bristle") ? "leather" : "enamel"; }
